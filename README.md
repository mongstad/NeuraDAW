# NeuraDAW

NeuraDAW is a Linux-first desktop workstation for composing meditation audio. Every clip is an editable sound generator. Projects work offline, with no accounts, sample downloads or cloud services.

## License

Copyright (C) 2026 Johnny Mongstad

NeuraDAW is licensed under the GNU General
Public License v3.0 (GPL-3.0-only).


![Stillwater in the NeuraDAW editor](docs/workstation.png)


## License and your music

NeuraDAW is free and open-source software under the [GNU General Public License version 3 only](LICENSE) (`GPL-3.0-only`). The project provides every feature free of charge, without subscriptions or paid feature restrictions. This commitment leaves everyone’s GPL rights intact, including the right to sell copies. NeuraDAW comes without warranty.

**Your compositions and exported audio do not automatically inherit the GPL.** You choose the terms for your own original work. If you include someone else's material or copy protected material from the application, the rights in that material still apply. See [GPLv3 section 2](https://www.gnu.org/licenses/gpl-3.0.html#section2).

The license covers the project's original code, documentation, artwork and example project. Third-party components keep their own terms. NeuraDAW uses Qt 6 under LGPLv3. See [third-party notices](THIRD_PARTY_NOTICES.md) and the [dependency audit and owner review items](docs/licensing/AUDIT.md). FFmpeg stays external. The audited host build has a GPL/FDK AAC conflict and must stay out of distributions pending review.

Open **Project menu → About and licenses** for offline notices, or run `./build/neuradaw --license` to read the GPL.

## Run

From the repository directory, run `./run.sh`. The launcher configures CMake, builds the application and opens **Stillwater**, an editable five-minute composition. For subsequent launches, `./build/neuradaw` starts the built application directly. Pass a project path to either command to open it.

The build uses CMake 3.21+, a C++20 compiler, Qt 6.4+ Core, Widgets and Concurrent, and Qt Test for the test targets. Playback loads PortAudio v19 on demand. Export uses the installed FFmpeg executable with PCM, FLAC, libmp3lame and libvorbis encoders. Inter and Adwaita Mono are optional fonts.

For example, on Fedora with the development packages for Qt 6 Base and a compatible FFmpeg build installed, these commands build and check the project.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/neuradaw examples/Stillwater.neura
```

An optional `cmake --install build --prefix "$HOME/.local"` installs the executable, Linux desktop entry and icon. The desktop entry expects `neuradaw` on the desktop session's PATH.

## First session

1. Press **Space** to play. Listening volume starts at 35%. The **Master** gain also affects exports. Use headphones to hear the separate left and right tones in a binaural clip.
2. Click **Theta drift**. Its carrier is 180 Hz and the beat rate is 6 Hz, so the left channel plays 180 Hz and the right channel 186 Hz. In **Inspector**, change the end beat to 10 Hz to make the difference rise gradually. Click the small play icon above the clip name to preview the clip. Choose **Full mix** to return to the composition.
3. Choose **Library → Frequencies → EEG bands → Alpha**. Set the destination to **Beat rate** and apply it. Ranges use the midpoint, with a separate low-to-high sweep option for pitch. The library labels research conventions, geophysical measurements, tuning choices and spiritual associations separately. These labels provide creative references and carry no promised health outcomes.
4. Click the ruler to seek. Select a track header, then use **+ Clip** to add a sound at the playhead. Double-click an empty lane to create a sine tone there. Choose **+ Track** to make a separate layer.
5. Drag a clip to move it, including between tracks. Drag either edge to resize. Hold **Shift** to bypass snapping. Overlaps get separate lanes and play together. Resizing resynthesizes the clip over the new duration. For exact placement, edit **Start** and **Duration** in seconds.
6. Right-click a clip to duplicate, repeat, preview or export it. **Crossfade from previous clip** moves it to overlap the end of the nearest earlier clip on that track and sets matching fades. Undo restores both clips.
7. Select a track header to edit its name, color, mute, solo, gain and pan. Click a clip name in the inspector to rename it. The bookmark button saves its generator settings and duration as a preset. Library presets insert a new clip at the playhead. **Custom frequency** accepts a single frequency or range and a collection name.
8. Click the project name in the top bar to rename, create, open or save a project. **New project** starts empty. **Save as** keeps the original file. A dot next to the title indicates unsaved changes. Save before leaving the workstation, as undo history is session-local and there is no crash recovery.

## Listen and inspect

- **Full mix** honors mute and solo and includes time from zero. Mute wins over solo. **Track** and **Clip** audition the chosen source independently of those flags, with track gain, balance and master gain intact. Isolated playback and export trim surrounding timeline silence to the selected source's bounds. The loop button repeats the playback scope.
- **Waveform** shows a 40 ms stereo detail, scaled to its local peak. Timeline shapes are normalized samples of the clip's energy. Use the L/R meters and RMS readout to judge level.
- **Spectrum** shows stereo energy on a logarithmic frequency axis from 20 Hz to 20 kHz. The frequency readout estimates the strongest peak. Two close tones may merge visually.
- **Spectrogram** scans the selected span in the background when stopped. It switches to a rolling history during playback. Warmer colors indicate stronger levels. A sampled overview can miss short events.
- At the start or end, the stopped detail preview moves inside the selection to avoid sampling a silent fade. Its timestamp is shown next to the readout. Stopped previews use pre-monitor audio. Live readouts include listening volume.

## Export

**Export audio** renders the selected source in the background. The output replaces a confirmed existing file only after encoding succeeds. Canceling leaves the earlier file intact. A temporary file requires enough free space on the destination filesystem for the new recording.

| Format | Quality 0 | Quality 1 (default) | Quality 2 |
| --- | --- | --- | --- |
| WAV | 16-bit PCM | 24-bit PCM | 32-bit float |
| FLAC | 16-bit | 24-bit | — |
| MP3 | 128 kbps | 192 kbps | 320 kbps |
| Ogg Vorbis | Q3 | Q6 | Q9 |

Available rates are 44.1 kHz, 48 kHz and 96 kHz. MP3 is limited to 44.1 and 48 kHz. A different render rate changes the sampling of procedural noise and the set of allowed overtones. Use 48 kHz for the closest match to playback. Large WAV files use RF64 when necessary.

The command line also supports display-free rendering of the full mix. Without a project it uses the demo. Existing output paths require an explicit `--force` to overwrite.

```sh
./build/neuradaw --demo my-session.neura
./build/neuradaw my-session.neura --render my-session.flac
./build/neuradaw my-session.neura --render my-session.wav --rate 96000 --quality 2
```

## Shortcuts

| Action | Keys |
| --- | --- |
| Play or pause, return to scope start | Space, Home |
| Seek with the timeline focused | Left / Right |
| Add track, add a sine clip | Ctrl+T, Ctrl+I |
| Previous or next clip | Ctrl+[ / Ctrl+] |
| Duplicate, repeat, delete | Ctrl+D, Ctrl+R, Delete |
| Undo, redo | Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y |
| Zoom, move freely | Ctrl+wheel, Shift+drag |
| New, open, save, save as | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S |
| Export | Ctrl+E |

## Project data and troubleshooting

Projects are versioned UTF-8 JSON files with the `.neura` extension. They contain all parameters and seeds required for synthesis. Presets are copied into projects so changes to the library leave existing sessions intact. Personal collections and presets live in Qt's application data directory, normally `~/.local/share/NeuraDAW/library.json` on Linux.

If playback fails, check that PortAudio can open the default stereo output at 48 kHz. Check `ffmpeg -encoders` if an export fails. Device selection follows the host default. The app currently supports procedural clips, up to 24 hours, 128 tracks and 10,000 clips. Actual live polyphony depends on the host and the generators used.

See [engine design and research](docs/ENGINE.md) and [validation results and repeatable checks](docs/VALIDATION.md).
