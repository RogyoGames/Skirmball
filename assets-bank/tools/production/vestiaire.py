"""Adapt the authored Challenger programs and court media to the browser workspace."""
import os
import subprocess
from .files import ROOT


def study_resources():
    media = ROOT / "unreal/Content/StadiumMedia"
    for filename in ("Court.png", "Ball.png", "CapacityIcons.png", "Console.png", "Court.json",
                     "Fonts/Barlow-SemiBold.ttf", "Fonts/BarlowCondensed-Bold.ttf",
                     "Locker20.png", "Locker21.png"):
        yield "vestiaire/media/" + filename.split("/")[-1], (media / filename).read_bytes()

    rules = ROOT / "builds/vestiaire-rules/match.wasm"
    if not rules.is_file():
        command = ["bash", "tools/vestiaire/build-rules.sh"]
        if os.name == "nt":
            command = ["wsl", "--cd", str(ROOT), "--", *command]
        subprocess.run(command, cwd=ROOT, check=True)
    yield "vestiaire/match.wasm", rules.read_bytes()
    effects = (media / "ChallengerEffects.txt").read_text(encoding="utf-8")
    art, marker, _ = effects.partition("/* A small Canvas path sink")
    if not marker or art.count("globalThis.ArenaEffects=") != 1:
        raise ValueError("Challenger effects entry point changed")
    art = art.replace("(() => {", "export const arenaEffects = (() => {", 1)
    yield "vestiaire/effects.js", art.replace("globalThis.ArenaEffects=", "return ").encode()
    geometry = (ROOT / "unreal/Content/StadiumRules/ChallengerGeometry.js").read_text(encoding="utf-8")
    binding = "globalThis.createChallengerGeometry = function("
    if geometry.count(binding) != 1:
        raise ValueError("Challenger geometry entry point changed")
    yield "vestiaire/geometry.js", geometry.replace(binding, "export function createChallengerGeometry(").encode()
    ink = (media / "Challenger.txt").read_text(encoding="utf-8").rstrip()
    start = "(()=>{\n const f=new Float32Array(drawingState)"
    draw = "globalThis.drawChallenger=function(){"
    if ink.count(start) != 1 or ink.count(draw) != 1 or not ink.endswith("})();"):
        raise ValueError("Challenger drawing entry point changed")
    ink = ink[:-5].replace(start, "export function createDrawing(drawingState,beginInk,putInk){\n const f=new Float32Array(drawingState)")
    yield "vestiaire/ink.js", (ink.replace(draw, "return function(){") + "}\n").encode()
