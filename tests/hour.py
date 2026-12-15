# SPDX-License-Identifier: GPL-3.0-only
"""Optional end-to-end check with a real 60-minute, 24-bit FLAC export."""
import json
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

app = Path(sys.argv[1] if len(sys.argv) > 1 else "build/neuradaw").resolve()
with TemporaryDirectory(dir=app.parent) as directory:
    folder = Path(directory)
    source, output = folder / "hour.neura", folder / "hour.flac"
    subprocess.run([app, "--demo", source], check=True)
    project = json.loads(source.read_text())
    for track in project["tracks"]:
        track["clips"] = [
            dict(clip, start=clip["start"] + i * 300)
            for i in range(12)
            for clip in track["clips"]
        ]
    source.write_text(json.dumps(project))
    subprocess.run([app, source, "--render", output], check=True)
    probe = subprocess.check_output([
        "ffprobe", "-v", "error", "-show_streams", "-of", "json", output
    ])
    stream, = json.loads(probe)["streams"]
    for key, expected in {
        "codec_name": "flac",
        "duration_ts": 3600 * 48000,
        "sample_rate": "48000",
        "channels": 2,
        "bits_per_raw_sample": "24",
    }.items():
        if stream[key] != expected:
            raise RuntimeError(f"{key} was {stream[key]!r}, expected {expected!r}")
    subprocess.run([
        "ffmpeg", "-v", "error", "-xerror", "-i", output, "-f", "null", "-"
    ], check=True)
    print(f"Decoded {stream['duration_ts']} frames from {output.stat().st_size} bytes")
