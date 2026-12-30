# Reproducing the five-build replay

The comparison covers Nitpick at two optimization levels, and the C17 implementation built by Clang, GCC and npkcee. The [hosted workflow](../.github/workflows/ci.yml) runs on Ubuntu 24.04 x86-64 for pull requests and pushes to main. It needs no X server or sound device.

## Reproduce CI

Start in the repository root with Bash, Python 3, Git, curl, GNU core utilities, GCC, Linux development headers and GCC's AddressSanitizer and UndefinedBehaviorSanitizer runtimes installed. Use a dedicated tools directory outside the checkout. The [setup script](../.github/ci/setup-tools.sh) replaces subdirectories there and uses sudo to install pinned LLVM and Clang packages with apt.

```bash
bash .github/ci/setup-tools.sh "$HOME/noom-tools"
source "$HOME/noom-tools/env.sh"
ulimit -n 1024
bash scripts/ci_lockstep.sh
```

If LLVM 20.1.8 is already installed, prefix the first command with `NOOM_CI_SKIP_APT=1`. This still downloads and verifies the packages but skips installation. Set `LLVM_BIN` to the directory with `llc`, `opt`, `ld.lld` and `clang` if needed. See [pins.env](../.github/ci/pins.env) for the compiler commits and checksums.

The generated environment allows a missing NIKOS installation, as on GitHub Actions. To require the local analysis, make `llvm-extract`, `ikos-pp`, `ikos-analyzer` and `ikos-report` available and run `NOOM_ALLOW_NO_NIKOS=0 bash scripts/ci_lockstep.sh`. This is also the default when running without the generated environment.

For an existing toolchain, [build.sh](../scripts/build.sh) finds the programs on your path. Set `NPKC`, `NPKRT_O`, `LLC`, `OPT`, `LLD` and `CLANG` to override individual paths. GCC and npkcee are optional for local builds. Set `GCC` and `NPKCEE` to their executable paths to include them. Check the actual build count in the log.

## What each check covers

1. **Source audit.** Check required files and license text. Scan engine and test sources for floating point, forbidden FFI tokens and external graphics, audio and math headers.
2. **Builds.** Produce `noom-npk-o0`, `noom-npk`, `noom-c-clang`, `noom-c-gcc`, `noom-c-npkcee` and the Nitpick test executable. The launcher alias `noom-c` is a copy of the Clang binary.
3. **Linkage.** Check that the Nitpick executable is static. Look for X11, XCB, SDL, ALSA, PulseAudio or libm dependencies in each C binary.
4. **Gameplay.** Run [Nitpick unit checks](../tests/test_noom_core.npk). With GCC, run [C regressions](../tests/test_gameplay.c) under ASan and UBSan, including 20,000 combat tics and 12,000 mixed inputs.
5. **NIKOS.** Extract `nikos_proof_harness` and its callees, lower the LLVM instructions and analyze that harness. Require a nonzero safe check count, zero unsafe checks and zero warnings. A pass applies to the harness only. A missing analyzer is reported as a skip when allowed.
6. **Replay and exports.** Compare every trace row, all eight keyframes, the final PPM and the WAV byte for byte with optimized Nitpick. [Export tests](../tests/test_exports.py) independently check the transition schedule, output formats, direct starts, option precedence and error handling.
7. **Window and PCM.** A [local mock X11 server](../tests/test_x11_mock_server.py) runs each engine with MIT-SHM and with core PutImage. It checks authentication, pixels, input, mouse capture, pause and resume, FIFO reconnection and clean shutdown.

Each run prints a fresh `build/lockstep.XXXXXX/` directory containing results by executable. Set `BUILD_DIR` to change the output root. Builds overwrite generated binaries and intermediate files. Replay directories from earlier runs are kept.

## Expected replay

```bash
./build/noom-npk --headless --demo --bench
```

Look for `tics=720 final_act=4 awakened=1 complete=1 secrets=1 journals=1 digest=5135e68678f9937c`. The timing fields vary by host. The replay is just over 20 seconds at the normal 35 Hz.

| First tic | Screen | Mode |
| ---: | --- | ---: |
| 0 | Title | 0 |
| 19 | Admissions | 1 |
| 266 | First ledger | 2 |
| 289 | Gallery | 1 |
| 362 | Second ledger | 2 |
| 394 | Panopticon | 1 |
| 455 | Conservatory | 1 |
| 655 | Discharge | 3 |

Mode 4 is pause and is exercised separately. Keyframes come from tics 12, 198, 240, 280, 316, 416, 580 and 700. The final frame comes from tic 719. To regenerate the README captures after the [recording example](../README.md#run-and-record), use ImageMagick.

```bash
for frame in 0316 0416; do
  convert "build/tour/frame_$frame.ppm" -strip "docs/frame_$frame.png"
done
```

## Investigating differences

Compare the two `hashes.tsv` files with `diff -u`. Find the first differing tic and identify which of the [three hashes](../research/01-FIXED-POINT-Q16-LOCKSTEP-AND-NPKCEE-SUBSET.md) changed. To inspect a frame at tic 105, run each affected binary with `--headless --demo --tics 106 --dump-ppm` followed by a distinct filename.

If a change is intentional, inspect the images, sound and campaign transitions before updating the expected digest in [ci_lockstep.sh](../scripts/ci_lockstep.sh), this guide and the README. Adjust transition expectations only when the route changes. Run the entire suite again.

For timing comparisons, use the same host, compiler versions and CPU affinity. Alternate the order of the two builds and report the median `elapsed_us` over several runs without file exports. This measures simulation, rendering, synthesis and hashing. Live play remains paced at 35 Hz.
