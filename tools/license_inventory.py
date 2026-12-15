# SPDX-License-Identifier: GPL-3.0-only
"""Reproduce the Fedora/Ninja license inventory on a trusted local build.

This reads loader and package metadata. It does not download, copy or clear
dependencies for distribution. Run only on binaries you trust (uses ldd).
"""
import argparse
import collections
import os
from pathlib import Path
import re
import shutil
import subprocess


def run(*args):
    return subprocess.check_output(args, text=True, encoding="utf-8", env={**os.environ, "LC_ALL": "C.UTF-8"}).strip()


def executable(name):
    path = shutil.which(name)
    if not path:
        raise SystemExit(f"Required audit tool missing: {name}")
    return Path(path).resolve(strict=True)


def dependencies(root):
    rows = run("ldd", root).splitlines()
    for line in rows:
        if "not found" in line:
            raise SystemExit(f"{root}: {line}")
        parts = line.split("=>")[-1].strip().split()
        if parts and parts[0].startswith("/"):
            yield Path(parts[0]).resolve(strict=True)
        elif "linux-vdso" not in line:
            raise SystemExit(f"Unrecognized loader output: {line}")


def collect(build):
    files = collections.defaultdict(set)
    qt = Path("/usr/lib64/qt6")
    # Treat plugin candidates separately from the executable's link graph.
    roots = {
        "app": [build / "neuradaw"],
        "play": [Path("/usr/lib64/libportaudio.so.2")],
        "platform": [qt / f"plugins/platforms/libq{name}.so" for name in ("offscreen", "wayland", "xcb")],
        "ffmpeg": [executable("ffmpeg")],
        "probe": [executable("ffprobe")],
        "audit": [executable(cmd) for cmd in ("python3", "readelf", "rpm", "fc-match", "ninja", "bash")],
        "test": [build / "test_core", build / "test_ui", executable("ctest"), executable("python3")],
        "build": [executable(cmd) for cmd in (
            "env", "bash", "dirname", "cmake", "ninja", "make", "c++", "as", "ld", "ar", "ranlib", "clang++"
        )] + [qt / "libexec" / tool for tool in ("moc", "uic", "rcc", "cmake_automoc_parser")]
        + [Path(run("c++", f"-print-prog-name={tool}")) for tool in ("cc1plus", "collect2")],
    }
    for pattern in ("xcbglintegrations/*.so", "wayland-shell-integration/libxdg-shell.so",
                    "wayland-graphics-integration-client/libqt-plugin-wayland-egl.so"):
        roots["platform"].extend((qt / "plugins").glob(pattern))
    roots["play"].extend(Path("/usr/lib64/alsa-lib").glob("*pcm_pipewire.so"))
    files[executable("ldd")].add("audit")  # Bash script on Fedora.
    for scope, entries in roots.items():
        for root in entries:
            root = root.resolve(strict=True)
            if not root.is_relative_to(build):
                files[root].add(scope)
            direct = set()
            if scope == "app":
                direct = set(re.findall(r"\(NEEDED\).*?\[(.*?)\]", run("readelf", "-d", root)))
            for dep in dependencies(root):
                files[dep].add(scope)
                if direct:
                    soname = re.search(r"\(SONAME\).*?\[(.*?)\]", run("readelf", "-d", dep))
                    if soname and soname.group(1) in direct:
                        files[dep].add("direct")
                        direct.remove(soname.group(1))
            if direct:
                raise SystemExit(f"Unaccounted direct libraries: {direct}")
    # Keep test harness libraries separate from the plugins observed during its runs.
    harness = {"play": set(dependencies(build / "test_core")), "gui": set(dependencies(build / "test_ui"))}
    for key, scope in (("play", "play"), ("gui", "platform")):
        logs = list((build / "legal").glob(key + ".*"))
        if not logs:
            raise SystemExit(f"Missing {key} loader trace. See docs/licensing/AUDIT.md")
        for log in logs:
            for raw in re.findall(r"calling init: (/\S+)", log.read_text()):
                path = Path(raw).resolve(strict=True)
                if path not in harness[key]:
                    files[path].add(scope)
    for font in ("Inter", "Adwaita Mono", "Noto Sans", "Arial", "DejaVu Sans Mono", "sans-serif", "monospace"):
        files[Path(run("fc-match", "-f", "%{file}", font)).resolve(strict=True)].add("fonts")
    headers = run("ninja", "-C", build, "-t", "deps")
    for name in re.findall(r"^    (/usr/(?:include/|lib/gcc/).+)$", headers, re.M):
        files[Path(name).resolve(strict=True)].add("header")
    for obj in ("Scrt1.o", "crti.o", "crtn.o", "crtbeginS.o", "crtendS.o"):
        files[Path(run("c++", f"-print-file-name={obj}")).resolve(strict=True)].add("startup")
    return files


def inventory(files, output):
    output.mkdir(parents=True, exist_ok=True)
    packages = collections.defaultdict(set)
    notices = set()
    index = ["path\tpackage\tscopes"]
    paths = sorted(files)
    for start in range(0, len(paths), 100):
        batch = paths[start:start + 100]
        query = "%{NAME}\\t%{VERSION}-%{RELEASE}.%{ARCH}\\t%{LICENSE}\\n"
        results = run("rpm", "-qf", "--qf", query, *batch).splitlines()
        for path, metadata in zip(batch, results, strict=True):
            name, version, license_tag = metadata.split("\t")
            packages[(name, version, license_tag)].update(files[path])
            index.append(f"{path}\t{name}\t{','.join(sorted(files[path]))}")
            if "header" in files[path] and path.is_relative_to("/usr/include/qt6"):
                for line in path.read_text().splitlines():
                    if line.startswith("// Copyright"):
                        notices.add(line[3:])
                    if "SPDX-License-Identifier:" in line and "LGPL-3.0-only" not in line:
                        raise SystemExit(f"Review license on {path}")
    rows = ["package\tversion\tscopes\trpm_license"]
    for (name, version, tag), scopes in sorted(packages.items()):
        rows.append(f"{name}\t{version}\t{','.join(sorted(scopes))}\t{tag}")
    for name, lines in (("packages.tsv", rows), ("files.tsv", index), ("qt-header-notices.txt", sorted(notices))):
        (output / name).write_text("\n".join(lines) + "\n")
    print(f"Recorded {len(paths)} files and {len(packages)} packages. Review differences manually.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    inventory(collect(args.build.resolve(strict=True)), args.output)
