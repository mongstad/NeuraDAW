# NeuraDAW license audit

Reviewed 15 December 2026 on Fedora 45 x86-64. The source baseline was `a9b5fe0`. The inventory includes the licensing changes, the new Qt resource and the maintenance script.

**Source decision.** The project adopts [GPL-3.0-only](../../LICENSE) for original NeuraDAW material. No incompatible third-party implementation, sample, font or other asset was found in the repository or its install payload. The reference executable uses shared system libraries. No confirmed GPLv3 conflict was found in that application link graph. The external encoder build presents a separate redistribution problem.

**Distribution decision.** This review covers the source and the local build described below. It gives no clearance to redistribute the host multimedia stack, a bundled runtime, an AppImage, a container or a release binary. No release was published. The following items require owner review before the affected components are distributed.

## Owner review

| Item | Evidence and decision |
| --- | --- |
| **Stop redistribution of the inspected FFmpeg and FFprobe build** | FFmpeg 9.0.3 reports GPLv3 or later. Its configuration includes `--enable-gpl`, `--enable-version3` and `--enable-libfdk-aac`. Its `libavcodec.so.63` has a direct dependency on `libfdk-aac.so.2`, supplied by `fdk-aac-free 2.0.3-3.fc45` under FDK-AAC. Both commands load it. [Upstream FFmpeg identifies FDK AAC as GPL-incompatible](https://ffmpeg.org/general.html#OpenCORE_002c-VisualOn_002c-and-Fraunhofer-libraries). The absence of a nonfree flag is insufficient evidence of compatibility. Keep these tools external. If an encoder is to be supplied, obtain a separately reviewed build without this conflict and recheck the actual binaries, configuration, licenses and sources. NeuraDAW has no AAC export path. |
| **Review any proposed codec bundle in full** | The system FFmpeg and FFprobe closures each include 201 packages. In addition to FDK, inspect DeckLink configuration and SDK provenance, OpenH264's particular binary distribution terms, legacy tags on game-music-emu, qrencode, lpcnetfreedv and libklvanc, AOM patent additions on rav1e and SVT-AV1, and mixed terms on Kerberos and NUMA packages. A package-wide GPL-2.0-only or BSD-4-Clause tag can cover files outside the loaded library. No clearance of those combinations, SDKs or patent rights is implied. See [FFmpeg licensing](https://ffmpeg.org/legal.html). |
| **Resolve metadata conflicts before copying system libraries** | The Fedora `bzip2-libs` tag says BSD-4-Clause. Its [installed terms](../../third_party/licenses/bzip2.txt) match the operative clauses of the [bzip2 license](https://spdx.org/licenses/bzip2-1.0.6.html). Credit is appreciated, with no mandatory advertising. [Qt Test's Valgrind page](https://doc.qt.io/qt-6/qttestlib-attribution-valgrind.html) likewise labels a four-clause text whose acknowledgement is optional. These differ from the [original BSD advertising clause](https://www.gnu.org/licenses/license-list.html#OriginalBSD). The local analysis follows the actual texts. Verify the exact sources before bundling either. Qt Test stays outside the installed application. |
| **Check any change of platform or packaging** | Reconcile upstream and distro license records for the actual copied files. In particular, the ICU RPM mentions Unicode-DFS-2016 while its installed license begins with Unicode v3 and includes dictionary-specific notices. GCC, glibc and the kernel headers have broad package-level license combinations. A different Qt build, desktop plugin, audio driver, statically linked dependency or font set needs its own check. Do not copy Arial from a host installation on the strength of this review. |

These findings do not require a codec or font to be added to the repository. NeuraDAW starts FFmpeg as an independent executable with ordinary arguments, sends raw stereo PCM through a pipe and receives a file and process status. It shares no FFmpeg data structures and links no libav libraries. FFprobe is used only for testing. The review treats this as use of separate programs based on the [GNU guidance on communication and aggregation](https://www.gnu.org/licenses/gpl-faq.html#MereAggregation). Reassess that conclusion if the integration changes.

## Evidence and coverage

[packages.tsv](packages.tsv) preserves the exact RPM package names, versions, architectures and license tags. [files.tsv](files.tsv) maps the 1,425 unique resolved file paths to those 265 packages and to each use. The file paths describe this reference host. Multiple scopes on one row mean shared use. Totals overlap.

| Scope | Files | Packages | What was inspected |
| --- | ---: | ---: | --- |
| `direct` | 10 | 7 | ELF DT_NEEDED names on the application matched to library SONAMEs |
| `app` | 42 | 34 | Full recursive loader resolution of the application including those ten and the ELF interpreter |
| `platform` | 73 | 49 | Offscreen, XCB and Wayland Qt platform libraries, selected graphics and shell plugins, and loader trace additions |
| `play` | 18 | 9 | PortAudio, ALSA PipeWire PCM plugin, JACK client, PipeWire modules and their observed dependencies |
| `ffmpeg`, `probe` | 323 each | 201 each | Independent encoder and inspection command closures |
| `header` | 995 | 6 | System compiler inputs from Ninja's dependency database, including 496 Qt headers |
| `startup` | 5 | 2 | GNU compiler and C runtime startup objects |
| `fonts` | 5 | 5 | Fontconfig matches for all named and generic UI font requests |
| `build` | 87 | 64 | Build tools and their loader dependencies, including supported local alternatives |
| `test` | 80 | 64 | Test executable dependencies, CTest and Python |
| `audit` | 68 | 55 | Python, RPM, Ninja, readelf, ldd, Bash, Fontconfig utilities and their native dependencies |

The union of the application, platform and playback scopes is **88 files from 55 packages**. The anonymous kernel vDSO has no RPM file. The executable's static NeuraDAW archives contain project code. CMake also compiles generated moc and resource objects. There are no submodules, dependency downloads, vendored source trees, separately packaged plugins or third-party static archives in the application link command. The recorded external packages are independently installed.

The review cross-checked the tracked tree, source includes, dynamic loading, commands, CMake configuration and install manifest against the loader results. A package license expression describes the entire RPM. It can include tools, documentation, tests, alternate licenses and exceptions. It cannot by itself identify every compiled-in source file. The report covers the enumerated system libraries and declared upstream component groups. It cannot establish a complete source bill of materials for opaque distro binaries, unexercised device backends or arbitrary plugins on other machines.

## Compatibility analysis

The [GNU license list](https://www.gnu.org/licenses/license-list.html) and [GNU compatibility guidance](https://www.gnu.org/licenses/gpl-faq.html#AllCompatibility) inform the following choices. The [third-party notices](../../THIRD_PARTY_NOTICES.md) and [license texts](../../third_party/licenses/) accompany the application.

### Direct links, headers and playback

| Component | Assessment for this build |
| --- | --- |
| Qt 6.12.1 Core, Gui, Widgets and Concurrent | Shared LGPL-3.0-only option. The same choice covers Qt DBus, Qt platform support and test modules used here. Of 496 Qt compiler inputs, 409 carry SPDX lines and all of those offer LGPLv3. The remainder include forwarding, aggregate and configuration headers from Qt Base. The build retains [header credits](../../third_party/licenses/qt-header-notices.txt), the [LGPL](../../third_party/licenses/LGPL-3.0-only.txt) and the GPL. The application displays Qt's copyright, identifies the license and keeps shared libraries replaceable. Observe LGPL sections 3 and 4, including modification and reverse-engineering rights. See [Qt's obligations](https://www.qt.io/development/open-source-lgpl-obligations). |
| libGLX, libOpenGL and their libglvnd dispatch and EGL dependencies | System graphics dispatch under MIT/BSD family conditions. [Upstream notices](../../third_party/licenses/libglvnd.txt) include the component acknowledgements. The package's Autoconf exception relates to build machinery. |
| libstdc++, libgcc_s and transitive libgomp | The GCC runtime license with the [GCC Runtime Library Exception 3.1](../../third_party/licenses/GCC-exception-3.1.txt) supports the ordinary eligible compiler build used here. See the [libstdc++ license](https://gcc.gnu.org/onlinedocs/libstdc++/manual/license.html). Keep the exception attached to qualifying material. |
| libc, libm, dynamic loader, glibc headers and startup files | System GNU C Library, principally LGPL-2.1-or-later with applicable exceptions and [additional notices](../../third_party/licenses/glibc-notices.txt). Linux UAPI inputs use syscall-note headers or forwarding includes. [Linux's syscall boundary](https://www.kernel.org/doc/html/latest/process/license-rules.html) applies to ordinary user-space use. No kernel implementation is incorporated. |
| PortAudio 19.7.0 | Optional shared library loaded with QLibrary. The local adapter declares a small ABI subset. The [PortAudio permission notice](../../third_party/licenses/PortAudio.txt) is retained. The permissive terms are compatible with GPLv3. |
| ALSA and PipeWire | ALSA uses LGPL-2.1-or-later. The reference JACK client is PipeWire's MIT implementation. PipeWire's [component exceptions](../../third_party/licenses/PipeWire-LICENSE.txt) distinguish the JACK server and SPA ALSA backend. The observed client path did not load libjackserver. The test used a null sink. |

### Remaining system libraries

- **Desktop and IPC.** X11, Xau, Xext, ICE, SM, XCB and its helpers, xkbcommon, Wayland client, cursor and EGL bindings use permissive X11, MIT and related notice variants. Retain attribution and non-endorsement terms if copied. For D-Bus use the GPL-2.0-or-later path with version 3 available. GLib and systemd libraries use LGPL-2.1-or-later with permissive portions. libffi, libuuid and libselinux have permissive or public-domain package terms.
- **Text and rendering.** Use the [FreeType License](../../third_party/licenses/FreeType.txt) option, including credit, and the LGPL-2.1-or-later option for Graphite2. HarfBuzz, Fontconfig, ICU, libxml2 and libpng use combinations of permissive software and data terms. Preserve bundled Unicode and dictionary notices if carrying ICU. No system font binary or color profile is embedded in NeuraDAW's screenshot.
- **Compression and utilities.** zlib-ng, Brotli, double-conversion and the PCRE2 libraries have permissive runtime terms. Use the BSD-3-Clause option for Zstandard, the CC0 or Apache-2.0 option for libb2, and Apache-2.0 for OpenSSL 4's libcrypto. Apache-2.0 is [compatible with GPLv3](https://www.gnu.org/licenses/license-list.html#apache2). The bzip2 label discrepancy is addressed above.
- **Inside Qt.** The [Qt 6.12 third-party register](https://doc.qt.io/qt-6/licenses-used-in-qt.html) also covers embedded components invisible to the ELF loader. Core lists Tika MIME data, BLAKE2, compression, number conversion, easing, hash implementations, PCRE2, TinyCBOR, Unicode data, forkfd and expected. GUI lists glyph data, FreeType, emoji segmentation, HarfBuzz, image codecs, Markdown, graphics headers, Pixman, [Imlib2-based scaling](https://doc.qt.io/qt-6/qtgui-attribution-smooth-scaling-algorithm.html), Vulkan, gradients, X11 helpers and an [ICC profile](https://doc.qt.io/qt-6/qtgui-attribution-icc-srgb-color-profile.html). The applicable options include permissive, public-domain, Apache-2.0, Unicode and FreeType terms. Preserve component-specific acknowledgements and modification conditions if Qt is supplied. D-Bus offers the GPLv2-or-later route. Qt Test lists Boost-licensed Catch2, MIT Cycle, Linux syscall-note headers and the Valgrind entry above. The upstream register includes other platforms and optional bundled alternatives. The exact enabled subset must be verified from the matching Qt build before copying it.

### Separate tools and assets

- **Export.** FFmpeg supplies the PCM WAV and FLAC encoders. MP3 uses LAME under LGPL terms. Ogg Vorbis uses Xiph's BSD-3-Clause libraries. The selected codec families present no identified conflict in this separate-process use. All other rows reached solely via `ffmpeg` or `probe` are external to NeuraDAW and remain on distribution hold with that build. No FFmpeg binary, headers, decoder or library is installed by this project.
- **Build and verification.** Bash, coreutils, Make, GNU binutils and GCC use GNU licenses with component-specific exceptions. CMake/CTest use BSD-family terms and other permissive components. Ninja uses Apache-2.0. Clang/LLVM offer Apache-2.0 with the LLVM exception or NCSA. Qt development utilities run at build time. Python uses PSF-family terms and the scripts import only the standard library. The RPM and loader audit tools are independent commands. The tool-only rows do not enter the install tree. Compiler runtime, Qt headers and startup objects are accounted for separately above.
- **Original material.** The SVG consists of project-drawn shapes. UI icons and plots use local drawing code. The desktop entry, screenshot, documentation, example JSON, synthesis algorithms and presets were inspected. Stillwater stores generator parameters and seeds, with no samples. The PNG contains image data and pixel-density metadata. The frequency library uses descriptive labels and numeric values with [research references](../ENGINE.md). No imported third-party code, icon set, recording, chart or copied research prose was found. Existing reference links remain intact.
- **Fonts.** Inter and Adwaita Mono use OFL-1.1. The reference machine resolves Noto Sans and generic sans to Noto Sans, DejaVu Sans Mono and generic mono to Noto Sans Mono, and Arial to Liberation Sans. These installed substitutes use OFL terms, including reserved names where applicable. Referencing a family does not ship it. [OFL guidance on artwork](https://openfontlicense.org/ofl-faq/) distinguishes rendered designs from copies of the fonts.

## Scope of the project license

The [unmodified GNU download](https://www.gnu.org/licenses/gpl-3.0.txt) has SHA-256 `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986`. The project's grant specifies **version 3 only**. The standard license's example text remains unchanged. Third-party grants remain independent.

Under [GPLv3 section 2](https://www.gnu.org/licenses/gpl-3.0.html#section2), creating a composition or rendering sound does not by itself place the output under the GPL. Users choose terms for their original work, subject to rights in any included material. See the [GNU output FAQ](https://www.gnu.org/licenses/gpl-faq.html#WhatCaseIsOutputGPL). No licensing field is inserted into user projects or exports.

The project provides the full application free of charge, without subscriptions or paid feature restrictions. This is a project commitment. GPLv3 section 4 permits charging for copies. The project adds no ban on resale or commercial use.

## Reproduction and distribution checks

Run on a trusted Fedora build with Ninja, Python 3.10+, RPM, Fontconfig, binutils and the reference tools installed. The inventory script runs `ldd` on the local binaries. Use a fresh build directory to avoid stale traces. The optional audio check should run only in an environment configured for a test output.

```sh
cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-review --parallel 4
mkdir -p build-review/legal
ALSA_CONFIG_PATH="$PWD/tests/null.conf" NEURA_TEST_AUDIO=1 \
  LD_DEBUG=libs LD_DEBUG_OUTPUT="$PWD/build-review/legal/play" build-review/test_core nullDevice
QT_QPA_PLATFORM=offscreen LD_DEBUG=libs LD_DEBUG_OUTPUT="$PWD/build-review/legal/gui" \
  build-review/test_ui appearance licenses
python3 tools/license_inventory.py build-review build-review/review
diff -u docs/licensing/packages.tsv build-review/review/packages.tsv
diff -u docs/licensing/files.tsv build-review/review/files.tsv
diff -u third_party/licenses/qt-header-notices.txt build-review/review/qt-header-notices.txt
readelf -d build-review/neuradaw
ffmpeg -hide_banner -L
ffmpeg -buildconf
ldd /usr/bin/ffmpeg
ldd /usr/bin/ffprobe
ctest --test-dir build-review --output-on-failure
cmake --install build-review --prefix "$PWD/build-review/stage"
cmp LICENSE build-review/stage/share/licenses/NeuraDAW/LICENSE
```

The [script](../../tools/license_inventory.py) records evidence, leaving license judgments to the reviewer. Inspect changes to the library graph, source inputs, assets and platform plugins when the build changes. Before distributing binaries, provide the matching Corresponding Source, build and installation scripts, license texts, notices and any applicable installation information under GPLv3 section 6. Determine which dependencies actually satisfy the section 1 System Library definition. An OS package alone does not establish that exception. Preserve LGPL replacement and debugging rights. A future bundle also needs a file-by-file review of what it actually carries, including license, source, attribution and patent obligations. Escalate unresolved cases to the owner before distribution.
