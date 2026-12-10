"""Run one match regression in the packaged Unreal binary and check its actual automation report."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from windows_test_client import test_client


TESTS = {"couch": "Skirmball.Couch.Match", "exhibition": "Skirmball.Reference.Exhibition",
         "presentation": "Skirmball.Network.Presentation", "ball-gap": "Skirmball.Network.ConfirmedBallLaunch",
         "charge-gap": "Skirmball.Network.ConfirmedCharge", "rejoin": "Skirmball.Network.RemoteRunnerRejoin",
         "playout": "Skirmball.Network.ConfirmedPlayout", "input-clock": "Skirmball.Network.InputCadence",
         "wire": "Skirmball.Network.SnapshotPayload", "wire-reference": "Skirmball.Network.SnapshotReferenceFrames",
         "visibility": "Skirmball.Stadium.SpriteVisibility", "sheets": "Skirmball.Stadium.SpriteSheets",
         "lit-sprite": "Skirmball.Stadium.ChallengerSprite", "ground-discs": "Skirmball.Stadium.GroundDiscs",
         "combat-sprites": "Skirmball.Stadium.CombatSprites", "effect-raster": "Skirmball.Stadium.CapacityRaster",
         "lighting": "Skirmball.Stadium.LightDirection", "background": "Skirmball.Stadium.BackgroundScene",
         "assist": "Skirmball.Stadium.AssistMarkers", "result": "Skirmball.Couch.Results",
         "result-wide": "Skirmball.Couch.Results", "result-reference": "Skirmball.Couch.Results",
         "roster": "Skirmball.Couch.Roster", "roster-four": "Skirmball.Couch.Roster",
         "roster-team": "Skirmball.Couch.Roster"}


def verify(game: Path, folder: Path, case: str, raw_frames: bool = False, draw_offscreen: bool = False,
           reference_frames: Path | None = None, unlit_world: bool = False, font_hint: str = "default",
           separate_cells: bool = False, serial_sheets: bool = False, local_seats: int | None = None,
           roster_gamepad: str | None = None, v8_rig: bool = False) -> None:
    game = test_client(game)
    folder = folder.resolve()
    server = game.stem == "SkirmballServer"
    test = TESTS[case]
    result_screen = test == "Skirmball.Couch.Results"
    roster = test == "Skirmball.Couch.Roster"
    if (case == "roster-team") != (local_seats is not None):
        raise ValueError("Supply the local seat count for the single-team roster comparison")
    if roster_gamepad and case != "roster-team":
        raise ValueError("A controller roster requires a single-team roster capture")
    if server and (result_screen or roster or case in ("couch", "presentation", "assist", "visibility", "background", "sheets", "lit-sprite", "ground-discs", "combat-sprites", "effect-raster")):
        raise ValueError(f"{test} runs in the packaged client")
    if v8_rig and not server:
        raise ValueError("The V8 geometry comparison requires the Ubuntu referee")
    if case == "wire-reference" and not (reference_frames and reference_frames.is_file()):
        raise ValueError("wire-reference requires --reference-frames from an eight-connection layout-21 referee")
    folder.mkdir(parents=True, exist_ok=False)
    args = [str(game), "/Engine/Maps/Entry", "-unattended", "-NoGamepad", "-nosound",
            "-NoSplash", "-NoCrashDialog", "-stdout", f"-ExecCmds=Automation RunTests {test}; SoftQuit",
            f"-ReportExportPath={folder}", f"-abslog={folder/'game.log'}"]
    if v8_rig:
        args.append("-SkirmballV8Rig")
    if case == "wire-reference" and reference_frames:
        args.append(f"-SkirmballReferenceFrames={reference_frames.resolve()}")
    if separate_cells:
        args.append("-SkirmballSeparateRosterCells")
    if serial_sheets:
        args.append("-SkirmballSerialSpriteLoad")
    if font_hint == "legacy":
        args.append("-DPCVars=Slate.EnableLegacyFontHinting=1")
    elif font_hint != "default":
        args.append(f"-SkirmballFontHint={font_hint}")
    if unlit_world:
        args.append("-SkirmballUnlitWorld")
    if raw_frames:
        args.append("-SkirmballRawFrames")
    elif case == "wire":
        args.append("-SkirmballCompactFrames")
    if draw_offscreen:
        args.append("-SkirmballDrawOffscreen")
    rendered = case == "couch" or result_screen or roster
    if rendered:
        width, height = {"result-wide": (2560, 1440), "result-reference": (1600, 900)}.get(case, (1280, 900))
        if roster:
            width, height = 1600, 900
            option = "SkirmballRosterScreenshot"
            if case == "roster-four":
                args.append("-SkirmballFourSeats")
            elif case == "roster-team":
                args += [f"-SkirmballRosterSeats={local_seats}", "-SkirmballReviewOpening"]
                if roster_gamepad:
                    args.append(f"-SkirmballRosterPad={roster_gamepad}")
        else:
            option = "SkirmballCouchScreenshot" if case == "couch" else "SkirmballResultScreenshot"
        args += ["-windowed", f"-ResX={width}", f"-ResY={height}", "-ForceRes", f"-{option}={folder/(case+'.png')}"]
    elif case in ("visibility", "background", "lit-sprite", "ground-discs", "combat-sprites", "effect-raster"):
        args += ["-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes"]
        if case == "background":
            args.append(f"-SkirmballBackgroundEvidence={folder}")
        elif case == "lit-sprite":
            args.append(f"-SkirmballSpriteEvidence={folder}")
    elif case == "assist":
        args += ["-windowed", "-ResX=1280", "-ResY=900", "-ForceRes", f"-SkirmballAssistScreenshot={folder/'assist.png'}"]
    else:
        args.append("-nullrhi")
    args.append("-MULTIHOME=127.0.0.1")
    if server:
        args.append("-port=0")

    with (folder / "console.log").open("wb") as console:
        # The exhibition independently advances eight rigs on each of two clocks for a full match and overtime.
        timeout = 600 if case == "exhibition" else 240 if result_screen else 150
        result = subprocess.run(args, cwd=game.parent, stdout=console, stderr=subprocess.STDOUT, timeout=timeout)
    report = folder / "index.json"
    if not report.is_file():
        raise RuntimeError(f"No automation report for {test} (process {result.returncode}). See {folder/'console.log'}")
    tests = json.loads(report.read_text(encoding="utf-8-sig"))["tests"]
    if len(tests) != 1 or tests[0]["fullTestPath"] != test:
        raise RuntimeError(f"Expected exactly {test} in {report}")
    outcome = tests[0]
    for entry in outcome["entries"]:
        event = entry["event"]
        if event["type"] == "Error" or event["message"].startswith("Exhibition ended"):
            print(event["message"])
    if outcome["state"] != "Success" or outcome["errors"] or result.returncode:
        raise RuntimeError(f"{test} {outcome['state']} ({outcome['errors']} errors, process {result.returncode}). See {report}")
    if v8_rig and "Skirmball referee geometry runtime=V8" not in (folder / "game.log").read_text(encoding="utf-8-sig", errors="replace"):
        raise RuntimeError("The reference test did not use the requested geometry runtime")
    if rendered or case == "assist":
        log = (folder / "game.log").read_text(encoding="utf-8-sig", errors="replace")
        if any("M_StadiumLook" in line and "default material" in line.lower() for line in log.splitlines()):
            raise RuntimeError(f"The packaged stadium shader fell back to the default material. See {folder/'game.log'}")
    if (rendered or case == "assist") and not (folder / (case + ".png")).stat().st_size:
        raise RuntimeError("The gameplay viewport capture is empty")
    print(f"{test} passed. {report}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path, help="Native binary in Skirmball/Binaries/Win64 or Skirmball/Binaries/Linux")
    parser.add_argument("case", choices=TESTS)
    parser.add_argument("output", type=Path, help="A fresh directory for this single result")
    parser.add_argument("--v8-rig", action="store_true", help="Exercise the Ubuntu V8 geometry program")
    parser.add_argument("--raw-frames", action="store_true", help="Use the raw referee snapshot encoder for comparison")
    parser.add_argument("--draw-offscreen", action="store_true", help="Submit offscreen sprites for a viewport comparison")
    parser.add_argument("--reference-frames", type=Path, help="Input from a real layout-21 referee")
    parser.add_argument("--unlit-world", action="store_true", help="Compare the empty background scene lighting")
    parser.add_argument("--font-hint", choices=("default", "light", "auto", "none", "legacy"), default="default")
    parser.add_argument("--local-seats", type=int, choices=range(1, 5), help="Same-team seats for roster-team")
    parser.add_argument("--roster-gamepad", choices=("PlayStation", "Xbox"), help="Exercise shoulder selection on each local controller")
    parser.add_argument("--separate-cells", action="store_true", help="Draw all layers of one roster cell before the next")
    parser.add_argument("--serial-sheets", action="store_true", help="Import the sprite sheets sequentially for comparison")
    args = parser.parse_args()
    try:
        verify(args.executable, args.output, args.case, args.raw_frames, args.draw_offscreen, args.reference_frames, args.unlit_world,
               args.font_hint, args.separate_cells, args.serial_sheets, args.local_seats, args.roster_gamepad, args.v8_rig)
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as error:
        sys.exit(str(error))
