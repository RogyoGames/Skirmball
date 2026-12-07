"""Record one original offline operating point; the common asset builder owns orchestration."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import wave

import numpy as np


def recording_directory(space, identity):
    if Path(identity).name != identity or identity in (".", ".."):
        raise ValueError("A recording needs one safe directory name")
    base = space.resolve(strict=True)
    parent = base / "capture"
    parent.mkdir(exist_ok=True)
    parent = parent.resolve(strict=True)
    if parent.parent != base:
        raise ValueError("Recording parent escaped its owned work area")
    work = parent / identity
    work.mkdir(exist_ok=True)
    work = work.resolve(strict=True)
    if work.parent != parent:
        raise ValueError("Recording escaped its owned work area")
    return work


def capture(space, assets, renderer, script, identity, rpm, pedal, protocol, *, options=(), warmup=None):
    work = recording_directory(space, identity)
    output = work / "original.wav"
    report = work / "operating-point.json"
    command = [str(renderer), "--assets", str(assets), "--script", script,
               "--output", str(output), "--rpm-report", str(report), "--rpm", str(rpm),
               "--speed-control", str(pedal), "--duration", str(protocol["durationSeconds"]),
               "--warmup", str(protocol["warmupSeconds"] if warmup is None else warmup),
               "--volume", str(protocol["volume"]), "--sample-rate", str(protocol["sampleRate"]),
               "--no-edge-fade", *options]
    with (work / "capture.log").open("w", encoding="utf-8") as log:
        result = subprocess.run(command, cwd=work, env=dict(os.environ, TEMP=str(work), TMP=str(work)),
                                stdout=log, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError("Original engine capture failed; inspect " + str(work / "capture.log"))
    with wave.open(str(output)) as audio:
        expected = (protocol["sampleRate"], 1, 2, round(protocol["sampleRate"] * protocol["durationSeconds"]))
        if (audio.getframerate(), audio.getnchannels(), audio.getsampwidth(), audio.getnframes()) != expected:
            raise ValueError("Unexpected original engine recording format")
        pcm = np.frombuffer(audio.readframes(audio.getnframes()), dtype="<i2")
    measured = json.loads(report.read_text())
    if "--natural-startup" not in options and "shutdown" not in options:
        if abs(measured["mean_rpm"] - rpm) > max(10, rpm * .01):
            raise ValueError("Original engine did not hold the requested RPM")
    elif "--natural-startup" in options and measured["mean_rpm"] < 300:
        raise ValueError("Original engine failed to catch")
    peak = float(np.max(np.abs(pcm.astype(np.float64))) / 32768)
    if peak >= .9999 or not np.any(pcm):
        raise ValueError("Clipped or silent original engine recording")
    return {"path": output.relative_to(space).as_posix(), "waveSha256": hashlib.sha256(output.read_bytes()).hexdigest(),
            "rpm": rpm, "measured": measured, "peak": peak,
            "controls": {"pedal": pedal, "warmupSeconds": protocol["warmupSeconds"] if warmup is None else warmup,
                         "options": list(options)}}
