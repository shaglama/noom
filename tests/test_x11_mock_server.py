#!/usr/bin/env python3
"""test_x11_mock_server.py — Live AF_UNIX X11 + MIT-SHM + PutImage + Mouse-Look/WarpPointer + Audio FIFO Test
Exercises BOTH pure-Nitpick (`noom-npk`) and ISO C17 (`noom-c`) v1.1 interactive shells over a private
AF_UNIX socket in the test's own temporary folder (NOOM_X11_SOCK), without requiring Xorg/Xvfb or any external X11 libraries.
"""
from __future__ import annotations

import ctypes
import os
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import wave
from pathlib import Path

COOKIE_BYTES = b"\x4e\x4f\x4f\x4d\x51\x55\x49\x45\x54\x57\x41\x52\x44\x31\x31\x21"
ATOM_WM_PROTOCOLS = 301
ATOM_WM_DELETE_WINDOW = 302
SHM_MAJOR_OPCODE = 130

libc = ctypes.CDLL("libc.so.6")
libc.shmat.argtypes = [ctypes.c_int, ctypes.c_void_p, ctypes.c_int]
libc.shmat.restype = ctypes.c_void_p
libc.shmdt.argtypes = [ctypes.c_void_p]
libc.shmdt.restype = ctypes.c_int


def write_xauthority(path: Path, disp_num: int) -> None:
    host = b"localhost"
    dstr = str(disp_num).encode("ascii")
    name = b"MIT-MAGIC-COOKIE-1"
    rec = (
        struct.pack(">HH", 256, len(host)) + host +
        struct.pack(">H", len(dstr)) + dstr +
        struct.pack(">H", len(name)) + name +
        struct.pack(">H", len(COOKIE_BYTES)) + COOKIE_BYTES
    )
    path.write_bytes(rec)


def recv_exact(conn: socket.socket, n: int) -> bytes:
    out = bytearray()
    while len(out) < n:
        chunk = conn.recv(n - len(out))
        if not chunk:
            raise EOFError("socket closed early")
        out.extend(chunk)
    return bytes(out)


def make_reply(seq: int, data1: int = 0, word2: int = 0, payload20: bytes = b"") -> bytes:
    p = payload20.ljust(20, b"\x00")[:20]
    return struct.pack("<BBHII", 1, data1, seq & 0xFFFF, 0, word2) + p


def make_key_event(ev_type: int, keycode: int, seq: int, wid: int) -> bytes:
    return struct.pack("<BBHIIIIhhhhHBx", ev_type, keycode, seq & 0xFFFF, 1, 1, wid, 0, 0, 0, 0, 0, 0, 1)


def make_button_event(ev_type: int, button: int, seq: int, wid: int, ex: int, ey: int) -> bytes:
    return struct.pack("<BBHIIIIhhhhHBx", ev_type, button, seq & 0xFFFF, 2, 1, wid, 0, ex, ey, ex, ey, 0, 1)


def make_motion_event(seq: int, wid: int, ex: int, ey: int) -> bytes:
    return struct.pack("<BBHIIIIhhhhHBx", 6, 0, seq & 0xFFFF, 3, 1, wid, 0, ex, ey, ex, ey, 0, 1)


def make_wm_delete_event(seq: int, wid: int) -> bytes:
    return struct.pack("<BBHIII", 33, 32, seq & 0xFFFF, wid, ATOM_WM_PROTOCOLS, ATOM_WM_DELETE_WINDOW) + (b"\x00" * 16)


class MockX11Server:
    def __init__(self, disp_num: int, sock_path: Path, enable_shm: bool, fifo: Path) -> None:
        self.fifo = fifo
        self.pcm = bytearray()
        self.disp_num = disp_num
        self.enable_shm = enable_shm
        # The socket lives in the caller's own temporary folder, never under /tmp/.X11-unix,
        # so the test cannot remove another X server's socket.
        self.sock_path = sock_path
        self.srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.srv.bind(str(self.sock_path))
        self.srv.listen(1)
        self.srv.settimeout(8.0)

        self.auth_verified = False
        self.created_window = False
        self.pointer_mask_verified = False
        self.blank_cursor_created = False
        self.cursor_hidden_verified = False
        self.warp_pointer_count = 0
        self.mapped_window = False
        self.shm_put_count = 0
        self.core_put_count = 0
        self.nonzero_pixels_verified = False
        self.clean_destroy = False
        self.error: str | None = None

    def serve_one(self) -> None:
        # Drain at frame fences so a fast benchmark cannot outrun the reader.
        reader = os.open(self.fifo, os.O_RDONLY | os.O_NONBLOCK)
        shm_addr: int | None = None
        shm_size = 640 * 400 * 4
        try:
            conn, _ = self.srv.accept()
            conn.settimeout(8.0)
            with conn:
                hdr = recv_exact(conn, 12)
                byte_order, _, major, minor, nlen, dlen, _ = struct.unpack("<cBHHHHH", hdr)
                assert byte_order == b"l" and major == 11 and minor == 0
                npad = (4 - (nlen & 3)) & 3
                dpad = (4 - (dlen & 3)) & 3
                aname = recv_exact(conn, nlen + npad)[:nlen]
                adata = recv_exact(conn, dlen + dpad)[:dlen]
                if aname == b"MIT-MAGIC-COOKIE-1" and adata == COOKIE_BYTES:
                    self.auth_verified = True
                else:
                    raise AssertionError(f"Xauthority mismatch: {aname!r} / {adata!r}")

                vendor = b"NOOMMOCK"
                fmt = struct.pack("<BBB5x", 24, 32, 32)
                screen = struct.pack(
                    "<IIIIIHHHHHHIBBBB",
                    0x00000050,
                    0x00000020,
                    0x00FFFFFF,
                    0x00000000,
                    0,
                    1280, 800, 320, 200, 1, 1,
                    0x00000021,
                    0, 0,
                    24,
                    1,
                )
                body = struct.pack(
                    "<IIIIHHBBBBBB6x",
                    1,
                    0x02000000,
                    0x001FFFFF,
                    0,
                    len(vendor),
                    16384,
                    1,
                    1,
                    0, 0, 32, 32
                ) + vendor + fmt + screen
                assert len(body) == 88
                setup_hdr = struct.pack("<BBHHH", 1, 0, 11, 0, len(body) // 4)
                conn.sendall(setup_hdr + body)

                seq = 0
                wid = 0
                ww, wh = 640, 400
                frames_presented = 0
                sent_quit = False

                while True:
                    try:
                        rh = recv_exact(conn, 4)
                    except EOFError:
                        break
                    seq += 1
                    opcode, data1, req_words = struct.unpack("<BBH", rh)
                    rem_bytes = (req_words * 4) - 4
                    payload = recv_exact(conn, rem_bytes) if rem_bytes > 0 else b""

                    if opcode == 1:  # CreateWindow
                        wid = struct.unpack("<I", payload[:4])[0]
                        ww, wh = struct.unpack("<HH", payload[12:16])
                        ev_mask = struct.unpack("<I", payload[32:36])[0]
                        if (ev_mask & 0x20004C) == 0x20004C:
                            self.pointer_mask_verified = True
                        shm_size = ww * wh * 4
                        self.created_window = True
                    elif opcode == 2:  # ChangeWindowAttributes (CWCursor)
                        vmask, cid = struct.unpack("<II", payload[4:12])
                        if (vmask & 0x4000) != 0 and cid != 0:
                            self.cursor_hidden_verified = True
                    elif opcode == 41:  # WarpPointer
                        self.warp_pointer_count += 1
                    elif opcode == 93:  # CreateCursor
                        self.blank_cursor_created = True
                    elif opcode in (18, 53, 54, 55, 60, 70, 95):
                        pass
                    elif opcode == 16:  # InternAtom
                        nlen_a = struct.unpack("<H", payload[:2])[0]
                        atom_name = payload[4:4 + nlen_a].decode("ascii", "replace")
                        aid = ATOM_WM_PROTOCOLS if atom_name == "WM_PROTOCOLS" else (
                            ATOM_WM_DELETE_WINDOW if atom_name == "WM_DELETE_WINDOW" else 399
                        )
                        conn.sendall(make_reply(seq, 0, aid))
                    elif opcode == 98:  # QueryExtension
                        nlen_e = struct.unpack("<H", payload[:2])[0]
                        ext = payload[4:4 + nlen_e]
                        if ext == b"MIT-SHM" and self.enable_shm:
                            conn.sendall(make_reply(seq, 0, (SHM_MAJOR_OPCODE << 8) | 1))
                        else:
                            conn.sendall(make_reply(seq, 0, 0))
                    elif opcode == SHM_MAJOR_OPCODE:
                        if data1 == 1:  # ShmAttach
                            _, shmid = struct.unpack("<II", payload[:8])
                            ptr = libc.shmat(shmid, None, 0)
                            if ptr and ptr != ctypes.c_void_p(-1).value:
                                shm_addr = ptr
                        elif data1 == 3:  # ShmPutImage
                            self.shm_put_count += 1
                            if shm_addr is not None:
                                sample = ctypes.string_at(shm_addr, min(4096, shm_size))
                                if any(b != 0 for b in sample):
                                    self.nonzero_pixels_verified = True
                        elif data1 == 2:  # ShmDetach
                            if shm_addr is not None:
                                libc.shmdt(ctypes.c_void_p(shm_addr))
                                shm_addr = None
                    elif opcode == 8:  # MapWindow
                        self.mapped_window = True
                    elif opcode == 72:  # Core PutImage
                        self.core_put_count += 1
                        pix = payload[20:]
                        if any(b != 0 for b in pix[:1024]):
                            self.nonzero_pixels_verified = True
                    elif opcode == 4:  # DestroyWindow
                        self.clean_destroy = True
                    elif opcode == 43:  # GetInputFocus (sync fence)
                        if self.mapped_window and (self.shm_put_count > 0 or self.core_put_count > 0):
                            frames_presented += 1
                            # Exercise a disconnected reader on frame 3. The next tic must reconnect.
                            if frames_presented == 3:
                                reader = os.open(self.fifo, os.O_RDONLY | os.O_NONBLOCK)
                            else:
                                self.pcm.extend(os.read(reader, 2520))
                            if frames_presented == 1:
                                # A tap can begin and end between polls. Wheel up selects Ward II.
                                conn.sendall(make_button_event(4, 1, seq, wid, ww // 2, wh // 2))
                                conn.sendall(make_button_event(5, 1, seq, wid, ww // 2, wh // 2))
                                conn.sendall(make_motion_event(seq, wid, (ww // 2) + 42, wh // 2))
                                conn.sendall(make_button_event(4, 4, seq, wid, ww // 2, wh // 2))
                            elif frames_presented == 2:
                                os.close(reader)
                                reader = -1
                                for key in (25, 50, 24, 41, 23):  # W, Shift+Q, F and Tab
                                    conn.sendall(make_key_event(2, key, seq, wid))
                                # Coalesced and split motion must turn the same amount.
                                if self.enable_shm:
                                    conn.sendall(make_motion_event(seq, wid, ww // 2 - 15, wh // 2))
                                conn.sendall(make_motion_event(seq, wid, ww // 2 - 30, wh // 2))
                            elif frames_presented == 3:
                                if self.enable_shm:
                                    conn.sendall(struct.pack("<BBHI24x", 10, 0, seq, wid))  # FocusOut
                                else:
                                    for key in (25, 50, 24, 41, 23):
                                        conn.sendall(make_key_event(3, key, seq, wid))
                            if frames_presented in (3, 5):
                                conn.sendall(make_key_event(2, 33, seq, wid))  # P
                                conn.sendall(make_key_event(3, 33, seq, wid))
                            if frames_presented >= 8 and not sent_quit:
                                conn.sendall(make_wm_delete_event(seq, wid))
                                sent_quit = True
                        conn.sendall(make_reply(seq, 1, wid))
        except Exception as exc:
            self.error = f"{type(exc).__name__}: {exc}"
        finally:
            if reader >= 0:
                os.close(reader)
            if shm_addr is not None:
                libc.shmdt(ctypes.c_void_p(shm_addr))
            self.srv.close()
            if self.sock_path.exists():
                self.sock_path.unlink()


def run_case(exe: Path, disp_num: int, enable_shm: bool) -> bytes:
    with tempfile.TemporaryDirectory(prefix="noom_x11_") as td:
        tdir = Path(td)
        xauth = tdir / "Xauthority"
        write_xauthority(xauth, disp_num)
        fifo = tdir / "audio.pcm"
        os.mkfifo(fifo)

        trace = tdir / "live.tsv"
        recording = tdir / "live.wav"
        sock_path = tdir / f"X{disp_num}"
        if len(os.fsencode(str(sock_path))) > 107:
            raise RuntimeError(f"socket path too long for AF_UNIX (use a shorter TMPDIR): {sock_path}")
        mock = MockX11Server(disp_num, sock_path, enable_shm, fifo)
        st = threading.Thread(target=mock.serve_one, daemon=True)
        st.start()

        # Only what the game needs; nothing of the caller's environment is passed on.
        env = {
            "DISPLAY": f":{disp_num}.0",
            "XAUTHORITY": str(xauth),
            "NOOM_X11_SOCK": str(sock_path),
        }
        if not enable_shm:
            env["NOOM_DISABLE_SHM"] = "1"
        proc = subprocess.run(
            [str(exe), "--scale", "2", "--grab-mouse", "--audio-fifo", str(fifo), "--bench",
             "--trace-hashes", str(trace), "--dump-wav", str(recording)],
            env=env,
            capture_output=True,
            text=True,
            timeout=10.0,
        )
        st.join(timeout=3.0)

        mode_name = "MIT-SHM" if enable_shm else "Core-PutImage"
        if mock.error:
            raise RuntimeError(f"MockX11Server ({exe.name}, {mode_name}) error: {mock.error} | stderr={proc.stderr}")
        if proc.returncode != 0:
            raise RuntimeError(f"{exe.name} ({mode_name}) exited {proc.returncode}: {proc.stderr}")
        assert mock.auth_verified, f"{exe.name} ({mode_name}): MIT-MAGIC-COOKIE-1 not verified"
        assert mock.created_window and mock.mapped_window, f"{exe.name} ({mode_name}): window not mapped"
        assert mock.pointer_mask_verified, f"{exe.name}: PointerMotion/ButtonPress mask missing on CreateWindow"
        assert mock.blank_cursor_created and mock.cursor_hidden_verified, f"{exe.name}: 1x1 blank X11 cursor not applied"
        assert mock.warp_pointer_count >= 2, f"{exe.name}: expected >=2 WarpPointer requests, got {mock.warp_pointer_count}"
        if enable_shm:
            assert mock.shm_put_count >= 5, f"{exe.name}: expected >=5 ShmPutImage calls, got {mock.shm_put_count}"
        else:
            assert mock.core_put_count >= 5, f"{exe.name}: expected >=5 PutImage strips, got {mock.core_put_count}"
        assert mock.nonzero_pixels_verified, f"{exe.name} ({mode_name}): zero pixels in framebuffer!"
        assert mock.clean_destroy, f"{exe.name} ({mode_name}): DestroyWindow not sent on WM_DELETE_WINDOW"
        rows = [line.split("\t") for line in trace.read_text().splitlines()[1:]]
        assert [int(r[1]) for r in rows] == [0, 1, 1, 4, 4, 1, 1, 1], rows
        assert all(r[2] == "2" for r in rows[1:]), rows
        assert rows[3][3:] == rows[4][3:], "state, pixels or audio changed during pause"
        with wave.open(str(recording)) as wav:
            pcm = wav.readframes(wav.getnframes())
        assert len(pcm) == 8 * 2520
        assert pcm[3 * 2520:5 * 2520] == bytes(2 * 2520), "paused audio was not silent"
        assert any(pcm[6 * 2520:]), "sound never resumed"
        assert mock.pcm == pcm[:2 * 2520] + pcm[3 * 2520:], "FIFO did not reconnect cleanly"
        print(
            f"  [OK] {exe.name:14s} | {mode_name:13s} | cookie=OK | warps={mock.warp_pointer_count} "
            f"| shm_frames={mock.shm_put_count} | put_strips={mock.core_put_count} | fifo_pcm={len(mock.pcm)}B | WM_DELETE=OK"
        )
        return trace.read_bytes()


def main() -> int:
    if len(sys.argv) < 3:
        print("Usage: test_x11_mock_server.py <path/to/noom-npk> <path/to/noom-c>", file=sys.stderr)
        return 2
    npk_exe = Path(sys.argv[1]).resolve()
    c_exe = Path(sys.argv[2]).resolve()
    base_disp = 77 + (os.getpid() % 17)
    reference = run_case(npk_exe, base_disp, enable_shm=True)
    for offset, (exe, shm) in enumerate(((npk_exe, False), (c_exe, True), (c_exe, False)), 1):
        trace = run_case(exe, base_disp + offset, enable_shm=shm)
        assert trace == reference, f"{exe.name} input trace diverged with MIT-SHM={shm}"
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
