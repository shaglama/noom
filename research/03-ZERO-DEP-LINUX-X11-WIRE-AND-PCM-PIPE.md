# Research Note 03 — Zero-Dependency Linux Raw X11 / `MIT-SHM` / `WarpPointer` Wire Client & PCM Audio Pipe

**Project:** `noom` v1.1 (*The Quiet Ward: Director's Cut*)

## 1. Motivation: Zero `-lX11`, Zero `-lSDL2`, Zero `wildx`

Linking against `libX11` or `libSDL2` introduces two obstacles for Nitpick and `npkcee`:
1. In Nitpick, `--extra-picky=no-wildx` forbids `extern` C FFI (`wildx`), keeping all OS interaction inside Nitpick's audited `sys(...)` kernel syscall boundary.
2. When `npkcee` compiles `noom-c`, avoiding massive external headers (`<X11/Xlib.h>`, `<SDL2/SDL.h>`) lets `noom-c` build cleanly against minimal POSIX declarations with zero external shared libraries.

Because X11 is a stable binary wire protocol over a local UNIX domain socket (`/tmp/.X11-unix/X<display>`), both `npk/src/x11_linux.npk` and `c/src/x11_linux.c` speak X11 directly.

## 2. X11 Wire Protocol Lifecycle

1. **Display & `MIT-MAGIC-COOKIE-1` Discovery:**
   - Reads `/proc/self/environ` (`DISPLAY`, `XAUTHORITY`, `HOME`, and optional `NOOM_X11_SOCK` override).
   - Parses binary `~/.Xauthority` records (`uint16 family` big-endian, `addr`, `display_num`, `name == "MIT-MAGIC-COOKIE-1"`, `16`-byte cookie) matching the active display number.
2. **Connection Handshake:**
   - Opens `socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0)` and connects to `/tmp/.X11-unix/X<N>`.
   - Sends the little-endian (`0x6C` `'l'`) 12-byte `ConnectionSetup` header (`protocol-major = 11`, `protocol-minor = 0`, padded auth name & cookie).
   - Parses the server `Setup` reply (`status == 1`), extracting `resource_id_base`, `resource_id_mask` (stepping cleanly by the lowest set bit of `resource_id_mask` without unsigned underflow), `max_request_len`, and the first screen's `root_window`, `root_visual`, `root_depth` (`24` or `32`), and `black_pixel`.
3. **Window, GC, 1x1 Blank Cursor & `WM_DELETE_WINDOW` Creation:**
   - `CreateWindow` (`opcode 1`): `640x400` (`--scale 2`) to `1280x800` (`--scale 4`) `InputOutput` window subscribing to `KeyPress | KeyRelease | ButtonPress | ButtonRelease | PointerMotion | Exposure | StructureNotify` (`0x0002804F`).
   - `CreateGC` (`opcode 55`): default window graphics context.
   - **1x1 Blank Cursor Pipeline (`opcodes 53, 55, 70, 60, 93, 54`):** Allocates a `1x1` depth-1 pixmap, clears its single mask bit to `0` via `PolyFillRectangle`, creates a fully transparent `Cursor` XID via `CreateCursor`, and frees the temporary pixmap/GC.
   - `InternAtom` (`opcode 16`) + `ChangeProperty` (`opcode 18`): sets `WM_NAME` and registers `WM_DELETE_WINDOW` on `WM_PROTOCOLS`.
   - `MapWindow` (`opcode 8`).
4. **Raw X11 Mouse-Look, Mouse Buttons & `WarpPointer` Capture (`M` / `--grab-mouse`):**
   - `MotionNotify` (`event 6`): extracts signed 16-bit `event_x` (`bytes 24..25`) and `event_y` (`bytes 26..27`) and accumulates horizontal pointer deltas into `Bam12` camera turn increments (`(dx * 3) / scale`).
   - `ButtonPress` / `ButtonRelease` (`events 4, 5`): maps `Button1` (LMB) to Attack/Admit, `Button3` (RMB) to Use/Open, `Button2` (MMB) to Lucid Glimpse, and `Button4`/`Button5` (Wheel) to instrument cycling.
   - Toggling mouse capture (`M` `keycode 58` or `--grab-mouse`) sends `ChangeWindowAttributes` (`opcode 2`, `CWCursor = 0x4000`) to hide/restore the cursor and issues `WarpPointer` (`opcode 41`, 24 bytes) back to `(win_w / 2, win_h / 2)` whenever horizontal motion occurs, filtering out the synthetic re-center `MotionNotify` event.
5. **Zero-Copy `MIT-SHM` Frame Blit with Core `PutImage` Fallback:**
   - Queries `MIT-SHM` (`opcode 98`), attaches a System V SHM segment (`shmget` + `shmat` + immediate `IPC_RMID`), and blits upscaled `BGRX32` frames via 40-byte `MIT-SHM::PutImage` (`sub-opcode 3`), falling back automatically to horizontal strip `PutImage` (`opcode 72`) when `MIT-SHM` is disabled or unavailable.

## 3. Non-Blocking `22,050 Hz` 3-Voice PCM Audio Pipe

Each `35 Hz` gameplay tic synthesizes `630` stereo `int16_t` sample pairs (`630 * 35 == 22,050 Hz`, `2,520` bytes/tic) combining the 3-voice music-box/harpsichord/reed-organ score, 1 Hz grandfather clock tick, storm rain, and 6-voice polyphonic SFX:
- `--audio-fifo <path>` streams each tic's `2,520`-byte PCM slice via `O_WRONLY | O_NONBLOCK | O_CLOEXEC`.
- `--dump-wav <file.wav>` writes a canonical 44-byte RIFF `WAVE` file verified byte-for-byte across all compilers.
