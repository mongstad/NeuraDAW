# Design and research notes

## Platform and boundaries

NeuraDAW uses a C++20 engine and a native Qt Widgets editor. A Python/NumPy design would be convenient for algorithm experiments, but each supported host would need a compatible numerical stack and UI bindings. A web shell with Web Audio would simplify canvas drawing while adding a second execution environment for display-free exports. C++ lets the editor, tests, command line and renderer share the same sample code. [Qt Widgets](https://doc.qt.io/qt-6/qtwidgets-index.html) supplies native desktop controls, input methods and custom painting. It offers open-source licensing options including LGPLv3.

The project has four main boundaries.

| Source | Responsibility |
| --- | --- |
| `src/project.*`, `src/library.*` | Value objects, format validation, generator descriptors, references and starter presets |
| `src/audio/engine.*`, `analysis.*` | DSP, sample indexing, mix scope and spectral analysis. No GUI or device ownership |
| `src/audio/player.*`, `export.*` | Audio device and encoder adapters |
| `src/ui/`, `src/main.cpp` | Interaction, undo, views, launch and display-free commands |

The core links Qt Core for value types, file operations, dynamic loading and process control. GUI dependencies stay in the editor target. No network access is required. Project and library saves use [QSaveFile](https://doc.qt.io/qt-6/qsavefile.html) to avoid leaving a half-written file on an I/O error. Loaders validate the version, generator IDs, finite numeric bounds, counts and strings before replacing the active document. The project retains only synthesis parameters. The editor retains up to 100 undo states in memory.

## Sample model

`Engine` compiles a value snapshot into a list of voices. Each clip occupies a half-open interval with endpoints independently rounded to the nearest sample frame. This makes a shared boundary land on the same frame in both clips. Absolute signed 64-bit frame indices and double-precision time keep long seeks independent of earlier rendering. A block contains two interleaved float samples per frame. Memory grows with the clip count and working buffers, independent of the duration in frames.

For a linear glide from frequency f₀ to f₁ over T seconds, the cycle count at clip time t is

```text
cycles(t) = f₀ t + (f₁ − f₀) t² / (2 T)
```

Differentiating this expression yields the requested instantaneous frequency. The [chirp reference](https://docs.scipy.org/doc/scipy/reference/generated/scipy.signal.chirp.html) describes the phase integral. Carrier and beat trajectories use the same function.

- **Sine and sweep** use the same oscillator with different initial settings. Any pitched generator can glide. When the two endpoint values are equal, editing the start value also moves the end. Change the end value to separate them.
- **Triangle, square and sawtooth** sum a finite series. Triangle uses alternating odd terms with inverse-square weight. Square uses odd terms with inverse weight. Sawtooth uses all integer terms with inverse weight. The harmonic stack exposes 1–24 terms. Conventional waveforms are limited to 48 terms. The maximum endpoint frequency caps partials below 0.48 times the sample rate for the entire clip, preventing partials switching on and off mid-glide. This deliberately darkens low tones. The nonlinear gate and soft limiter can still introduce higher frequencies.
- **Binaural** routes the base oscillator left and base plus beat right. **Monaural** averages those two oscillators into both channels. The [auditory beat review](https://pmc.ncbi.nlm.nih.gov/articles/PMC4428073/) describes the stimulus construction. **Isochronic** uses a smooth periodic gate on a single tone. Extreme modulation settings are available for experimentation.
- **Noise** uses an integer hash of sample position and seed. White noise has independent stereo streams. Approximate pink noise adds 13 dyadic layers with linear interpolation. The octave distribution is a design choice and has no certified spectral tolerance. **Ocean surf** omits the fastest two layers and applies gently offset stereo swells.
- **Wind chimes** hash 2.5-second event slots into staggered onsets, pentatonic ratios and stereo positions. Attacks are rounded and the second partial decays faster. Only the four latest slots are evaluated. **Drifting pad** combines a root, a slowly phase-varying fifth and opposing detuned voices.
- **Evolution** applies sinusoidal amplitude modulation and a linear-in-decibels gain change. The clip's attack and release use cubic smoothstep curves, clamped to 5 ms through half the clip length. The stored request survives resizing. The crossfade command overlaps adjacent clips with complementary smoothstep amplitudes. This preserves equal in-phase signals. Unrelated signals can dip in perceived loudness.

Playback and export both apply clip gain, independent left/right balance attenuation at clip and track level, track gain and master gain. The mix is linear through magnitude 0.8. Beyond that, the magnitude is `0.8 + 0.18 tanh((|x| − 0.8) / 0.18)`. This continuous curve bounds PCM sample peaks at approximately 0.98. It can color a hot mix. It provides no guarantee about inter-sample peaks, lossy decoder overshoot or acoustic loudness. Reduce master gain if the soft-limit indicator appears.

## Device and export

A worker thread feeds 512-frame stereo blocks at 48 kHz via the [PortAudio v19 blocking API](https://portaudio.com/docs/v19-doxydocs/blocking_read_write.html). The adapter resolves a small [C API subset](https://files.portaudio.com/docs/v19-doxydocs/portaudio_8h.html) at runtime. This keeps the device optional during editing and offline rendering. PortAudio has a [permissive license](https://portaudio.com/license.html). Blocking output fits a first version focused on composition. It is sensitive to system scheduling and the output driver's buffering. The UI shows submitted frames, which may lead the speaker by the device latency.

Edits hand the worker a fresh plan through a mutex. While playing, the worker blends the old and new samples over one block at the same position. Moving playback outside a revised scope ends the audition. Playback volume changes, starting and stopping use short ramps. A rolling 8,192-frame buffer feeds the display. No GUI widgets run in the synthesis thread. Every block checks for shutdown, but a stalled device write can still delay stopping.

Export streams 8,192-frame native-endian float blocks to FFmpeg with bounded pending input. The encoder writes in a private temporary directory alongside the destination. A successful exit, nonempty file and final cancellation check precede a same-filesystem rename. On failure or cancellation the temporary directory is discarded. [FFmpeg's formats manual](https://ffmpeg.org/ffmpeg-formats.html) covers the PCM input and WAV/RF64 muxer. The application invokes the locally installed executable. Available codecs and [licensing depend on that build](https://ffmpeg.org/legal.html).

## Analysis and library context

Waveform thumbnails normalize stratified energy samples per clip and cache the result. They illustrate shape and timing. The analysis view applies a Hann window and a radix-2 FFT to 8,192 samples at 48 kHz. The two real channels are packed into one complex transform. Conjugate pairs provide combined magnitude without phase cancellation. Bin spacing is about 5.86 Hz. A three-bin log-magnitude interpolation estimates an isolated peak. Closely spaced beat components require a longer observation for precise measurement. The offline spectrogram samples 320 windows per scope and uses logarithmic frequency rows. Live history retains 640 display updates. Analysis workers discard stale results after edits.

The library separates the following kinds of references.

- **EEG bands** are approximate labels for measured electrical activity. Boundaries differ by convention, as illustrated by the [EEG atlas](https://www.ncbi.nlm.nih.gov/books/NBK390342/) and [a quantitative EEG review](https://pmc.ncbi.nlm.nih.gov/articles/PMC13478133/). The example ranges are working intervals for sound design. A chosen audio rate does not establish a brain state.
- **Schumann resonances** are electromagnetic modes. The library rounds representative values for synthesis. [Measurements archived by NASA](https://ntrs.nasa.gov/citations/19650019837) report modes near 7.8, 14.1, 20 and 26 Hz. The menu uses 7.83 Hz as a nominal first-mode preset.
- **Tuning** includes [ISO 16's A at 440 Hz](https://www.iso.org/standard/3601.html), related pitches and 432 Hz as an alternate musical choice.
- **Solfeggio and chakras** use a [documented modern symbolic mapping](https://www.cimatica.org/en/chakra-frequencies). Such mappings vary. The entries describe associations without clinical or physiological claims.

To add a generator, extend the kind enumeration and descriptor table, choose a default in `makeClip`, implement its frame evaluation and declare the relevant inspector controls. Preserve existing serialized IDs. Extend validation and round-trip tests whenever a stored field changes. Every kind is exercised by the block-independence tests.
