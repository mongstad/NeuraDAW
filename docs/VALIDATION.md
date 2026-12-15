# Validation record

Tested locally on Fedora 45 x86-64 with GCC 16.2.1, Qt 6.12.1, PortAudio 19.7.0, FFmpeg 9.0.3 and CMake 4.3.0. Results describe this installation. The Linux desktop entry passed `desktop-file-validate`. The executable and desktop assets installed into a staging prefix. Both the launcher and the staged executable returned version 0.1.0.

## Automated checks

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

The ordinary test run uses Qt's offscreen platform for the editor and skips the optional device test. Codec tests require FFmpeg. On this Linux host we used an ALSA null sink to exercise PortAudio without audible playback.

```sh
ALSA_CONFIG_PATH="$PWD/tests/null.conf" NEURA_TEST_AUDIO=1 \
  NEURA_SCREENSHOTS="$PWD/build" ctest --test-dir build --output-on-failure
```

Only enable the audio test on a configured test output. The environment variable explicitly enables output on the PortAudio default device. The null profile applies to ALSA. Other host APIs can route differently.

All three checks passed with no skips. The counts below exclude Qt's initialization and cleanup hooks.

| Suite | Cases | Coverage |
| --- | ---: | --- |
| Core | 9 | Project and personal library round trips, invalid input, frequencies and channel separation, sweeps and fades, random access, complementary crossfades, mixer isolation and limiting, codecs, scoped WAV output, optional playback |
| Editor | 7 | Offline license viewer, offscreen layouts, spectrogram replacement during an edit, pitch editing and history, library use, project dialogs and selected-clip export, mouse resizing and inter-track dragging |
| License | 1 | SHA-256 of the official GNU text, version-only notice and full command-line license output |

- At 48 kHz, the 220 Hz left and 226 Hz right binaural test uses sinusoidal projections over one second. The measured linear amplitudes and rejected cross-component are checked to 0.000001. The FFT estimate for a single 220 Hz tone must be within 0.12 Hz.
- For every generator, two seconds starting 77,350.125 seconds into the timeline matched sample for sample between a single render and repeated 511-frame requests at 44.1, 48 and 96 kHz.
- The crossfade test verifies that in-phase tones retain their amplitude through a half-second transition. A heavily stacked mix exceeded unity before the soft knee and stayed below 0.981 afterwards.
- FFmpeg decoded WAV, FLAC, MP3 and Ogg. The tests check duration, dominant-tone amplitude and preservation of an existing destination when replacement is canceled. The 96 kHz 32-bit float WAV tests compared the entire sample payload of a track and a clip to the renderer on this little-endian host.
- The null device accepted a full two-second stream and an interrupted looping stream with an engine change. This verifies the output path and worker lifecycle. A null sink has no physical timing constraints.
- Qt's offscreen plugin emitted its usual size-hint warnings during modal dialogs. The test saved a modified project, created a blank one, reopened the saved file and exported a quarter-second clip. Captures at 1440×940 and 1060×700 were visually inspected.
- The [license audit](licensing/AUDIT.md) was reproduced in a fresh Ninja build. Its file and package inventories and Qt header notices matched byte for byte. The staged GPL, third-party notice document and 17 dependency texts also matched the repository copies.
- Before the license changes, a separate Clang build with `-fsanitize=address,undefined -fno-omit-frame-pointer -O1` passed both suites with the null sink and leak detection disabled. No leak-testing claim is made.

## Long-session check

With Python 3, FFmpeg and FFprobe available, run the following from the repository root. Reserve about 700 MB for temporary audio. The script removes its own temporary directory on completion.

```sh
/usr/bin/time -v python3 tests/hour.py build/neuradaw
```

The script creates a project from the built-in Stillwater demo, repeats its eight clips twelve times on four tracks, runs the headless renderer, checks stream metadata, then decodes the complete result with FFmpeg error detection enabled.

| Measurement | Observed |
| --- | ---: |
| FLAC | 48,000 Hz, 24-bit stereo |
| Frames | 172,800,000 |
| Duration | 3,600 seconds |
| Output | 670,589,641 bytes |
| Pre-limit sample peak | −11.0534 dBFS |
| End-to-end wall time including decode | 77.75 seconds |
| Maximum resident set size reported by GNU time | 74,884 KiB |

The memory figure is the maximum reported for the timed run. Concurrent processes can use additional aggregate memory. A separate render-only run through the core took 78.22 seconds and reported 73,892 KiB. The numbers are individual observations, with different system loads.

## Remaining checks

Real speakers and headphones, listening quality, hardware latency, device hot-plugging, sustained real-time playback under contention, assistive technology, non-Linux desktops and very large RF64 files were not tested. Long renders and deep seeks do not certify uninterrupted all-day playback. For a hardware listening pass, check the channel separation of the binaural clip, quiet clip boundaries, edited crossfades, live parameter changes, seek and loop behavior, and any underrun count reported in the status bar.
