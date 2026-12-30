# Linux display, input and audio

The [Nitpick client](../npk/src/x11_linux.npk) uses Linux x86-64 system calls. Its [C counterpart](../c/src/x11_linux.c) uses libc and system headers. Both implement the local X11 wire protocol directly. Headless operation bypasses the display connection entirely.

## Window and presentation

1. Read the display number from `DISPLAY` and connect to `/tmp/.X11-unix/X<number>`. The test harness uses `NOOM_X11_SOCK` to point at its own private socket. Remote TCP displays and native Wayland surfaces are outside the supported configuration.
2. Look for a matching MIT-MAGIC-COOKIE-1 entry in `XAUTHORITY` or `~/.Xauthority`. Exchange the little-endian X11 setup packets and read the first screen's root visual, depth, resource ID range and request limit. Use a standard 24-bit TrueColor display with 32-bit pixel storage.
3. Create a window, graphics context and transparent cursor. Register `WM_DELETE_WINDOW` on `WM_PROTOCOLS`. The integer scale ranges from 1 to 4, giving windows from 320×200 through 1280×800.
4. When available, attach a System V shared-memory segment with MIT-SHM. Mark the segment for removal after the attach attempt. Otherwise send core `PutImage` strips sized to the request limit. Set `NOOM_DISABLE_SHM=1` to force strips.
5. Convert the palette indices to scaled BGRX pixels. A `GetInputFocus` reply fences presentation. The client handles input events that arrive before the reply and detaches shared memory when closing.

## Input at 35 Hz

The client uses standard Linux X11 physical keycodes. It remembers both held inputs and presses since the last poll, so short clicks and taps survive a press and release within one tic. A focus loss clears the input state and releases mouse capture. Press M to capture again.

Capture hides the cursor and uses `WarpPointer` to return it to the window center. Horizontal motion accumulates differences between successive events. A synthetic center event resets the reference position. A single 30-pixel move and a pair of 15-pixel moves therefore produce the same turn. The turn is scaled by the window scale and capped at 180 angle units per tic before keyboard turning is added.

P pauses active play. The simulation stops advancing, the frame shows the objective and controls, and the mixer emits silence without advancing its phases. The frame loop continues to process events.

## PCM and recording

Each tic produces 630 stereo frames of signed 16-bit little-endian PCM at 22,050 Hz. The mixer combines three synthesized musical voices, a pendulum tick every half second, rain outside the morning ward and up to six effect voices.

- [play.sh](../scripts/play.sh) gives the game a private pipe through `/dev/fd/3` and starts `aplay` or `paplay`. Set `NOOM_BIN` to use another build. An explicit `--audio-fifo` bypasses the launcher’s player.
- For a custom player, create a named pipe, have the player read the raw format above and pass the pipe path to `--audio-fifo`. The engines retry a missing reader, reject regular files and reopen after a disconnect. A full pipe drops audio for that tic so rendering can continue.
- `--dump-wav` records the mixed stream independently of live playback. A 44-byte RIFF header precedes 2,520 bytes per tic. A complete demo produces 1,814,444 bytes. The game buffers the recording in memory until exit.

[The mock X11 server](../tests/test_x11_mock_server.py) validates the handshake, both presentation paths, input, paused PCM, disconnection and resumption of the audio stream, and window teardown without requiring a desktop.
