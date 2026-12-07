"""Prepare runtime loops and events from original source-simulator recordings."""
import hashlib
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly
import soundfile as sf


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_take(space, record):
    path = (space / record["path"]).resolve()
    if not path.is_relative_to(space) or digest(path) != record["waveSha256"]:
        raise ValueError("Original recording escaped or changed")
    pcm, rate = sf.read(path)
    if rate == 44100:
        pcm = resample_poly(pcm, 160, 147)
    elif rate != 48000:
        raise ValueError("Unsupported original sample rate")
    if pcm.ndim != 1 or not np.isfinite(pcm).all():
        raise ValueError("Recordings must be finite mono audio")
    return pcm


def loop_segment(pcm, start, length, crossfade):
    first = round(start * 48000)
    frames = round(length * 48000)
    fade = round(crossfade * 48000)
    if first < 0 or first + frames + fade > len(pcm) or fade < 2 or fade >= frames:
        raise ValueError("Loop construction exceeds its original take")
    result = pcm[first:first + frames].copy()
    # Continue across the join, then merge into the beginning over an explicit overlap.
    weights = np.linspace(0, 1, fade)
    result[:fade] = pcm[first + frames:first + frames + fade] * (1 - weights) + result[:fade] * weights
    return result


def write_sample(folder, relative, pcm, role, rpm=0, load=0):
    if not len(pcm) or not np.isfinite(pcm).all() or np.max(np.abs(pcm)) >= .9999:
        raise ValueError("Invalid optimized recording: " + relative)
    path = folder / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    sf.write(path, pcm, 48000, subtype="PCM_16", format="WAV")
    decoded, rate = sf.read(path, dtype="int16")
    return {"file": relative, "role": role, "frames": len(decoded), "rpm": rpm, "load": load}



def prepare_engine(space, output, bank, protocol, takes, events):
    samples = []
    for state in protocol["states"]:
        for rpm in bank["rpmAnchors"]:
            pcm = read_take(space, takes[(state["id"], rpm)])
            settings = protocol["loop"]
            cycles = max(1, int(settings["targetSeconds"] * rpm / 120))
            loop = loop_segment(pcm, settings["firstSeconds"], cycles * 120 / rpm, settings["crossfadeSeconds"])
            samples.append(write_sample(output, f"{state['id']}-{rpm}.wav", loop, "loop", rpm, state["load"]))
    for role, settings in protocol["events"].items():
        pcm = read_take(space, events[role])
        pcm = pcm[round(settings["firstSeconds"] * 48000):round(settings["lastSeconds"] * 48000)].copy()
        start = min(round(protocol["eventFadeInSeconds"] * 48000), len(pcm) // 2)
        end = min(round(protocol["eventFadeOutSeconds"] * 48000), len(pcm) // 2)
        pcm[:start] *= np.linspace(0, 1, start)
        pcm[-end:] *= np.linspace(1, 0, end)
        samples.append(write_sample(output, role + ".wav", pcm, role))
    return samples
