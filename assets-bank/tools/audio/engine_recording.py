"""Compile the pinned offline tool and reconstruct one engine bank from its recipe."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import hashlib
import importlib.metadata
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import wave

from production.files import contained, read_json, digest as sha256, write_json


def source_file(root, source, relative):
    if relative != "assets-bank/shared/audio/engine-recording.json":
        raise ValueError("Unknown shared recording protocol")
    return contained(root, relative)
from .capture_engines import capture
from .capture_events import capture_event
from .prepare_recordings import prepare_engine


def simulator_sources(root):
    directory = root / "assets-bank/tools/audio/offline-simulator"
    return {p for p in directory.rglob("*") if p.is_file()
            and (p.suffix in {".cpp", ".h", ".hpp"} or p.name == "CMakeLists.txt")}


def script_inputs(assets, script):
    pending = [(assets / script).resolve()]
    found = set()
    while pending:
        path = pending.pop()
        if not path.is_relative_to(assets) or not path.is_file():
            raise ValueError("Missing or escaped engine script: " + str(path))
        if path in found:
            continue
        found.add(path)
        text = re.sub(r"/\*.*?\*/|//[^\n]*", "", path.read_text(encoding="utf-8-sig"), flags=re.S)
        for relative in re.findall(r'\bimport\s+"([^"]+)"', text):
            candidates = [(path.parent / relative).resolve(), (assets / "es" / relative).resolve(),
                          (assets / relative).resolve()]
            target = next((p for p in candidates if p.is_relative_to(assets) and p.is_file()), None)
            if target is None:
                raise ValueError("Unresolved original script import: " + relative)
            pending.append(target)
        for relative in re.findall(r'"([^"\n]+\.wav)"', text):
            target = (path.parent / relative).resolve()
            if not target.is_relative_to(assets) or not target.is_file():
                raise ValueError("Unresolved original acoustic response: " + relative)
            found.add(target)
    return found


def inputs(root, source, data):
    bank = data["audio"]["bank"]
    recording = bank["recording"]
    protocol = source_file(root, source, recording["protocol"])
    assets = root / "assets-bank/tools/audio/offline-simulator/assets"
    if Path(recording["script"]).is_absolute():
        raise ValueError("Engine scripts are relative to the retained simulator assets")
    tools = root / "assets-bank/tools/audio"
    return simulator_sources(root) | script_inputs(assets, recording["script"]) | {protocol,
        root / "assets-bank/tools/requirements.txt", root / "assets-bank/tools/toolchain.json",
        *(tools / name for name in ("engine_recording.py", "capture_engines.py", "capture_events.py", "prepare_recordings.py"))}


def validate_protocol(protocol):
    # The retained model and runtime blend currently support these exact formats/states.
    if protocol["schema"] != 1 or protocol["sampleRate"] != 44100 or protocol["outputSampleRate"] != 48000:
        raise ValueError("Recording needs original 44.1 kHz and delivered 48 kHz PCM")
    states = [(s["id"], s["load"]) for s in protocol["states"]]
    if states != [("overrun", -1), ("light", .2), ("loaded", 1)] or list(protocol["events"]) != ["start", "stop", "lift"]:
        raise ValueError("Recording states/events differ from the runtime bank contract")
    if not 0 < protocol["durationSeconds"] <= 30 or not 0 <= protocol["warmupSeconds"] <= 30 or not 0 < protocol["volume"] <= 1:
        raise ValueError("Invalid recording duration, warmup or gain")
    for state in protocol["states"]:
        if not 0 <= state["pedal"] <= 1:
            raise ValueError("Invalid original pedal operating point")
    loop = protocol["loop"]
    if not 0 <= loop["firstSeconds"] < protocol["durationSeconds"] or not 0 < loop["crossfadeSeconds"] < loop["targetSeconds"]:
        raise ValueError("Invalid loop editing interval")
    for event in protocol["events"].values():
        if not 0 <= event["firstSeconds"] < event["lastSeconds"] <= protocol["durationSeconds"]:
            raise ValueError("Event edit exceeds its original capture")
    if not 0 < protocol["eventFadeInSeconds"] < 1 or not 0 < protocol["eventFadeOutSeconds"] < 1:
        raise ValueError("Invalid event boundary fades")


def recorder(root, owner, toolchain, profile):
    config = toolchain["engineRecorder"]
    cmake = config["cmake"]["executable"]
    actual = subprocess.check_output([cmake, "--version"], text=True).splitlines()[0].split()[-1]
    if actual != config["cmake"]["version"] or config["configuration"] != "Release":
        raise ValueError("The pinned CMake and Release configuration are required")
    compiler = Path(config["compilerExecutable"])
    if not compiler.is_file():
        raise ValueError("Install the pinned MSVC toolset: " + config["toolset"])
    content = {"sources": {p.relative_to(root).as_posix(): sha256(p) for p in sorted(simulator_sources(root))},
               "compiler": sha256(compiler), "settings": config, "profile": profile}
    fingerprint = hashlib.sha256(json.dumps(content, sort_keys=True).encode()).hexdigest()
    destination = root / "builds/tools/engine-recorder" / profile
    executable = destination / "engine-recorder.exe"
    receipt = destination / "build-receipt.json"
    previous = read_json(receipt) if receipt.is_file() else {}
    if previous.get("fingerprint") == fingerprint and executable.is_file() and sha256(executable) == previous.get("sha256"):
        return executable
    build = owner / ("compiler-" + profile)
    target = "engine-recorder" if profile == "steady" else "engine-event-recorder"
    runtime = config["steadyRuntime"] if profile == "steady" else config["eventRuntime"]
    source = root / "assets-bank/tools/audio/offline-simulator"
    commands = [[cmake, "-S", str(source), "-B", str(build), "-G", config["generator"],
                 "-A", config["platform"], "-T", "v143,version=" + config["toolset"],
                 "-DCMAKE_SYSTEM_VERSION=" + config["windowsSdk"], "-DBCT_RECORDER_RUNTIME=" + runtime],
                [cmake, "--build", str(build), "--config", "Release", "--target", target, "--parallel", "4"]]
    with (owner / ("compiler-" + profile + ".log")).open("w", encoding="utf-8") as log:
        for command in commands:
            subprocess.run(command, cwd=owner, stdout=log, stderr=subprocess.STDOUT, check=True)
    compiler_record = next(build.glob("CMakeFiles/*/CMakeCXXCompiler.cmake"))
    version = re.search(r'set\(CMAKE_CXX_COMPILER_VERSION "([^"]+)"\)', compiler_record.read_text())[1]
    if version != config["compilerVersion"]:
        raise ValueError("The actual compiler version differs from the pinned recorder")
    destination.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(build / "Release" / (target + ".exe"), executable)
    write_json(receipt, {"schema": 1, "fingerprint": fingerprint, "sha256": sha256(executable),
                         "compilerVersion": version, "runtime": runtime})
    return executable


def pcm_fingerprint(directory):
    values = []
    for path in sorted(directory.glob("*.wav")):
        with wave.open(str(path)) as stream:
            values.append([path.name, stream.getnframes(), hashlib.sha256(stream.readframes(stream.getnframes())).hexdigest()])
    return hashlib.sha256(json.dumps(values, separators=(",", ":")).encode()).hexdigest()


def render(request):
    root, source, output = (Path(request[key]).resolve() for key in ("root", "sourceDirectory", "output"))
    bank = request["data"]["audio"]["bank"]
    protocol = read_json(source_file(root, source, bank["recording"]["protocol"]))
    validate_protocol(protocol)
    requirements = dict(line.split("==") for line in (root / "assets-bank/tools/requirements.txt").read_text().splitlines() if "==" in line)
    for name in ("numpy", "soundfile", "scipy"):
        if importlib.metadata.version(name) != requirements[name]:
            raise ValueError("Install the pinned offline audio dependency: " + name)
    if ".".join(map(str, sys.version_info[:2])) != request["toolchain"]["python"]:
        raise ValueError("Use the pinned Python major/minor version")
    sys.path.insert(0, str(root / "temporary-tool"))
    from temporary_spaces import TemporarySpaces
    spaces = TemporarySpaces(root)
    owner = Path(request["work"]).resolve()
    owner.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    try:
        steady = recorder(root, owner, request["toolchain"], "steady")
        scenario = recorder(root, owner, request["toolchain"], "events")
        assets = root / "assets-bank/tools/audio/offline-simulator/assets"
        takes, events = {}, {}
        reversed_takes = set(bank["recording"].get("reverseExhaustFor", []))
        identities = {state["id"] + "-" + str(rpm) for state in protocol["states"] for rpm in bank["rpmAnchors"]}
        if reversed_takes - identities - set(protocol["events"]):
            raise ValueError("Channel-order override names an absent recording")
        with ThreadPoolExecutor(max_workers=6) as workers:
            pending = {}
            for state in protocol["states"]:
                for rpm in bank["rpmAnchors"]:
                    task = workers.submit(capture, owner, assets, steady, bank["recording"]["script"],
                                          state["id"] + "-" + str(rpm), rpm, state["pedal"], protocol,
                                          options=("--reverse-exhaust",) if state["id"] + "-" + str(rpm) in reversed_takes else ())
                    pending[task] = (state["id"], rpm)
            for role in protocol["events"]:
                pending[workers.submit(capture_event, owner, assets, scenario, bank, protocol, role)] = role
            for task in as_completed(pending):
                key = pending[task]
                if isinstance(key, tuple):
                    takes[key] = task.result()
                else:
                    role, record = task.result()
                    events[role] = record
        samples = prepare_engine(owner, output, bank, protocol, takes, events)
        actual = pcm_fingerprint(output)
        if actual != bank["recording"]["referencePcmSha256"]:
            raise ValueError("Reconstructed PCM differs from the retained voice reference; do not replace its hash silently")
        write_json(output / "build-report.json", {"schema": 1, "preset": bank["preset"],
                   "referencePcmSha256": actual, "seconds": time.monotonic() - started,
                   "takes": [{"state": state, **{k: v for k, v in record.items() if k != "path"}}
                             for (state, rpm), record in sorted(takes.items())],
                   "events": {role: {k: v for k, v in record.items() if k != "path"} for role, record in events.items()}})
    except Exception as error:
        raise RuntimeError(str(error) + "; owned recording work retained at " + str(owner)) from error
    return samples
