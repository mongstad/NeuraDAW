# Third-party notices

NeuraDAW is licensed under the GNU General Public License version 3 only (GPL-3.0-only). The application uses **Qt 6 under GNU LGPL version 3**. The GPL is in `LICENSE`. The LGPL and other notices below are in `third_party/licenses/`. The installed copies are under `share/licenses/NeuraDAW/` by default. The project menu also provides offline access to these texts.

The accompanying notices retain their own terms. They document independently installed components and material that may enter object code through headers and runtime startup files. NeuraDAW ships no third-party library, program, plugin, sample pack or font. The notices here do not authorize redistribution of any particular system image or codec build.

## Application and playback

- **Qt 6** — Copyright (C) The Qt Company Ltd. and other contributors. The application uses Core, Gui, Widgets and Concurrent, with platform plugins and other modules supplied by the system. Tests use Qt Test. Qt and the Qt logo are trademarks of The Qt Company Ltd. The library and its use here are covered by the GNU Lesser General Public License version 3. See `LGPL-3.0-only.txt`, the accompanying `LICENSE`, and `qt-header-notices.txt` for the individual header credits from this build. Qt remains dynamically replaceable. NeuraDAW imposes no restriction on modifying Qt or reverse engineering for debugging such modifications. See [Qt third-party attributions](https://doc.qt.io/qt-6/licenses-used-in-qt.html).
- **PortAudio** — Copyright (c) 1999-2006 Ross Bencina and Phil Burk. Playback loads the PortAudio v19 shared library. See `PortAudio.txt` for its permission notice, disclaimer and non-binding requests. [PortAudio](https://portaudio.com/) provides the audio I/O API.
- **ALSA and PipeWire** — The Linux playback path can use ALSA and PipeWire, including PipeWire's JACK client implementation. See `LGPL-2.1.txt`, `PipeWire-COPYING.txt` and `PipeWire-LICENSE.txt` for the library terms and component exceptions.
- **GNU runtime** — The reference build uses GCC, libstdc++ and libgcc from the GNU Compiler Collection, and the GNU C Library. Copyright Free Software Foundation, Inc. and other contributors. See `GCC-exception-3.1.txt`, `LICENSE`, `LGPL-2.1.txt` and `glibc-notices.txt`. The GCC exception applies to qualifying runtime material.
- **Graphics** — GLX and OpenGL dispatch use libglvnd. See `libglvnd.txt` for the upstream acknowledgements and component notices, including NVIDIA Corporation, X.Org, Mesa and uthash. Qt's image scaling uses work by Daniel M. Duley based on Imlib2 by Carsten Haitzler, Willem Monsuwe and contributors. See the [Qt smooth scaling attribution](https://doc.qt.io/qt-6/qtgui-attribution-smooth-scaling-algorithm.html). Portions of the graphics stack are copyright © 2026 The FreeType Project (https://freetype.org). All rights reserved. See `FreeType.txt`. The linked libbzip2 library is copyright (C) 1996-2019 Julian R Seward. See `bzip2.txt`.
- **Fonts** — The interface requests Inter by The Inter Project Authors and Adwaita Mono by The Inter Project Authors, Renzhi Li, Jamie Gravendeel and Florian Müllner. See `Inter.txt` and `Adwaita-Mono.txt` for the complete credits and SIL Open Font License 1.1. System fallbacks vary. The documentation screenshot contains rendered pixels.

## External audio tools

NeuraDAW runs [FFmpeg](https://ffmpeg.org/) as a separate command. FFprobe is used for validation. Both are copyright the FFmpeg developers and other contributors. The executable's licensing depends on its build. Check its configuration and the [FFmpeg licensing guide](https://ffmpeg.org/legal.html) before considering redistribution. **The FFmpeg build examined for this project is excluded from redistribution pending owner review.**

- WAV and FLAC use FFmpeg's PCM and FLAC encoders.
- MP3 uses the [LAME MP3 encoder](https://lame.sourceforge.io/) through FFmpeg. See `LAME-COPYING.txt` and `LAME-LICENSE.txt`.
- Ogg Vorbis uses the [Xiph.Org Foundation](https://xiph.org/) libraries through FFmpeg. Ogg is copyright (c) 2002, Xiph.org Foundation. Vorbis is copyright (c) 2002-2020 Xiph.org Foundation. See `Ogg.txt` and `Vorbis.txt` for the complete conditions and disclaimers.

The repository's dependency audit in `docs/licensing/AUDIT.md` identifies the reference system packages, exceptions, unresolved questions and boundaries of this review.
