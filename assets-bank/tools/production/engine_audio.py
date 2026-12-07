"""Recipe-backed engine audio within the common bank preparation pipeline."""
from copy import deepcopy
from pathlib import Path
import math

from .files import contained, digest, identifier, read_json, write_json
from audio import engine_recording


def resolve(source, bank):
    bank = deepcopy(bank)
    required = {"kind", "preset", "idleRpm", "rpmAnchors", "recording"}
    if set(bank) != required or bank["kind"] != "engine":
        raise ValueError("An engine needs its complete recorded-bank definition")
    preset = bank["preset"]
    if not isinstance(preset, str) or not preset.replace("_", "").isalnum():
        raise ValueError("Invalid registered engine preset")
    anchors = bank["rpmAnchors"]
    if not isinstance(anchors, list) or not 2 <= len(anchors) <= 20 or any(
            type(v) not in (int, float) or not math.isfinite(v) or v <= 0 for v in anchors):
        raise ValueError("Engine RPM anchors must be finite and positive")
    if sorted(set(anchors)) != anchors or not isinstance(bank["idleRpm"], (int, float)) or not math.isfinite(bank["idleRpm"]) or bank["idleRpm"] <= 0:
        raise ValueError("Engine anchors must ascend and idle must be positive")
    data = {"audio": {"bank": bank}}
    dependencies = engine_recording.inputs(source.root, source.directory, data)
    dependencies.add(source.root / "assets-bank/tools/production/engine_audio.py")
    for path in dependencies:
        relative = path.relative_to(source.root).as_posix()
        source.inputs["@project/" + relative] = digest(contained(source.root, relative))
    protocol = read_json(contained(source.root, bank["recording"]["protocol"]))
    engine_recording.validate_protocol(protocol)
    sounds = []
    for state in protocol["states"]:
        for rpm in anchors:
            cycles = max(1, int(protocol["loop"]["targetSeconds"] * rpm / 120))
            sounds.append({"id": state["id"] + "-" + str(rpm), "role": "loop",
                           "frames": round(cycles * 120 / rpm * 48000), "rpm": rpm, "load": state["load"]})
    for role, event in protocol["events"].items():
        sounds.append({"id": role, "role": role, "frames": round(event["lastSeconds"] * 48000)
                       - round(event["firstSeconds"] * 48000), "rpm": 0, "load": 0})
    return {"engine": bank, "sounds": sounds}


def prepare(source, selection, output, work):
    bank = selection["engine"]
    directory = output / selection["id"] / "Resources/EngineAudio" / bank["preset"]
    directory.mkdir(parents=True, exist_ok=True)
    samples = engine_recording.render({"root": str(source.root), "sourceDirectory": str(source.directory),
        "output": str(directory), "work": str(work), "toolchain": read_json(source.root / "assets-bank/tools/toolchain.json"),
        "data": {"audio": {"bank": bank}}})
    expected = [{"file": sound["id"] + ".wav", **{key: sound[key] for key in ("role", "frames", "rpm", "load")}}
                for sound in selection["sounds"]]
    if samples != expected:
        raise ValueError("Recorded engine metadata differs from its declared capture protocol")
    write_json(directory / "preset.json", {"schema": 3, "preset": bank["preset"], "idleRpm": bank["idleRpm"],
        "rpmAnchors": bank["rpmAnchors"], "loops": [s for s in samples if s["role"] == "loop"],
        "events": [s for s in samples if s["role"] != "loop"]})
