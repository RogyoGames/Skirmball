"""Capture the same assisted pass, shot and six scoring-light phases in both packaged Windows players."""
import argparse
import json
import os
from pathlib import Path
import re

import cv2
import numpy as np
from PIL import Image

from focused_sequence import record_focused_game


PHASES = ("neutral-0", "neutral-1", *(f"goal-{index}" for index in range(6)))
AGE_SECONDS = (.15, .55, 1.1, 1.9, 2.6, 4.0)


def record(game: Path, folder: Path, engine: str, team: str, final: bool) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    environment = dict(os.environ)
    log = folder / "game.log"
    if engine == "unity":
        environment.update(SKIRMBALL_SCENARIO="solo-final-wide" if final else "solo-score-wide", SKIRMBALL_REVIEW=str(folder),
                           SKIRMBALL_REVIEW_SCORING_TEAM=team, SKIRMBALL_REVIEW_SECONDS="13")
        arguments = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080", "-logFile", str(log)]
    else:
        arguments = ["/Engine/Maps/Entry?TeamSize=2", "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes",
                     "-SkirmballOverview", "-SkirmballHidePerformance", "-SkirmballAudioProbe", "-NoGamepad", "-NoSplash",
                     f"-SkirmballGoalSequence={folder}", f"-abslog={log}"]
        if team == "coral":
            arguments.append("-SkirmballCoralGoal")
        if final:
            arguments.append("-SkirmballFinalGoal")

    record_focused_game(game, arguments, environment, folder / "goal-5.png", engine == "unity")
    for phase in PHASES:
        with Image.open(folder / f"{phase}.png") as shot:
            if shot.size != (1920, 1080):
                raise ValueError(f"{engine} {team} {phase} has viewport size {shot.size}")


def replay_button(path: Path) -> list[int]:
    with Image.open(path) as picture:
        image = np.asarray(picture.convert("RGB"), dtype=np.int16)
    mask = (np.abs(image - [247, 194, 117]).max(axis=2) < 16).astype(np.uint8)
    mask[:image.shape[0] * 6 // 10] = 0
    mask[:, :image.shape[1] // 2] = 0
    _, _, stats, _ = cv2.connectedComponentsWithStats(mask)
    eligible = [row for row in stats[1:].tolist() if row[2] > 100 and row[3] > 30 and row[4] > 4000]
    if len(eligible) != 1:
        raise ValueError(f"Expected the visible replay button in {path}")
    return eligible[0][:4]


def compare(folder: Path, team: str, final: bool = False) -> dict:
    match = re.search(r"Scorer (\d+), assistant (\d+), winner (-?\d+)", (folder / "unity" / "goal.txt").read_text(encoding="utf-8-sig"))
    passer = 0 if team == "aqua" else 2
    winner = (0 if team == "aqua" else 1) if final else -1
    if not match or tuple(map(int, match.groups())) != (passer + 1, passer, winner):
        raise ValueError(f"Different or absent assisted reference goal for {team}")
    log = (folder / "unreal" / "game.log").read_text(encoding="utf-8-sig", errors="replace")
    states = re.findall(r"Skirmball goal sequence goal-(\d) time=[\d.]+ age=([\d.]+) score=(\d-\d) impact=[-\d.]+ scorer=(\d+) assist=(\d+)", log)
    if final and len(re.findall(r"Skirmball goal sequence goal-\d[^\r\n]*finished=1", log)) != len(AGE_SECONDS):
        raise ValueError(f"The native {team} goal did not end the match")
    goal_voices = len(re.findall(r"Skirmball voice sound=crowd_swell ", log))
    if goal_voices != 1:
        raise ValueError(f"Expected one crowd celebration for the {team} goal, heard {goal_voices}")
    expected_score = "1-0" if team == "aqua" else "0-1"
    if len(states) != 6:
        raise ValueError(f"Missing native goal phases for {team}")
    for index, (phase, age, score, finisher, assist) in enumerate(states):
        if (int(phase), score, int(finisher), int(assist)) != (index, expected_score, passer + 1, passer):
            raise ValueError(f"Different assisted goal for {team} at phase {index}")
        if not AGE_SECONDS[index] <= float(age) < AGE_SECONDS[index] + .1:
            raise ValueError(f"Late screenshot for {team} phase {index} at {age}")

    court_height = 918  # both players reserve the bottom 15% for the interactive roster
    previous: dict[str, np.ndarray] = {}
    report = {}
    ends = ((slice(369, 549), slice(519, 610)), (slice(369, 549), slice(1310, 1401)))
    ink: list[np.ndarray] = []
    strip = Image.new("RGB", (960, 8 * 230))
    for row, phase in enumerate(PHASES):
        images = {}
        for column, engine in enumerate(("unity", "unreal")):
            with Image.open(folder / engine / f"{phase}.png") as image:
                court = image.convert("RGB").crop((0, 0, 1920, court_height))
                strip.paste(court.resize((480, 230), Image.Resampling.BOX), (480 * column, 230 * row))
                images[engine] = np.asarray(court, dtype=np.int16)
        # Identify actual painted pixels on the neutral Unity frame. Keep the same pixels through both shows.
        if not ink:
            aqua, coral = (images["unity"][area] for area in ends)
            ink = [(aqua[:, :, 1] > 177) & (aqua[:, :, 1] - aqua[:, :, 0] > 30),
                   (coral[:, :, 0] > 196) & (coral[:, :, 0] - coral[:, :, 1] > 50)]
            if any(mask.sum() < 400 for mask in ink):
                raise ValueError("The goal-line reference marks do not fit the expected overview")
        difference = np.abs(images["unity"] - images["unreal"])
        metrics: dict[str, object] = {"mean_abs_rgb": round(float(difference.mean()), 3),
                   "within_3_per_channel_percent": round(100 * float((difference.max(axis=2) <= 3).mean()), 2)}
        metrics["end_markings"] = {name: {"pixels": int(mask.sum()),
            "mean_abs_rgb": round(float(difference[area][mask].mean()), 3),
            "unity_mean": images["unity"][area][mask].mean(axis=0).round(2).tolist(),
            "unreal_mean": images["unreal"][area][mask].mean(axis=0).round(2).tolist()}
            for name, area, mask in zip(("aqua", "coral"), ends, ink, strict=True)}
        if previous:
            reference_change = images["unity"] - previous["unity"]
            candidate_change = images["unreal"] - previous["unreal"]
            metrics["mean_abs_change_difference"] = round(float(np.abs(reference_change-candidate_change).mean()), 3)
        report[phase] = metrics
        previous = images
    strip.save(folder / "goal-sequence.jpg", quality=91)
    result_button = {engine: replay_button(folder / engine / "goal-5.png") for engine in ("unity", "unreal")} if final else None
    return {"scorer": passer + 1, "assistant": passer, "score": expected_score, "winner": winner, "replay_button": result_button,
            "goal_voices": goal_voices, "unreal_goal_ages": [float(state[1]) for state in states], "phases": report}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--final", action="store_true", help="Capture the deciding goal and transition to the scoreboard")
    args = parser.parse_args()
    output = args.output.resolve()
    for side in ("aqua", "coral"):
        destination = output / side
        for program in ("unity", "unreal"):
            record(getattr(args, program).resolve(), destination / program, program, side, args.final)
        results = compare(destination, side, args.final)
        (destination / "comparison.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
        print(side, results["score"], destination / "comparison.json", flush=True)
