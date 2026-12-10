"""Close the fixed-step rules loop with actual completed poses from the port's drawing library."""
import argparse
import ctypes
import subprocess

from compare_drawings import ROOT, SportDrawing


def replay(command: list[str]) -> int:
    library = ROOT / "unreal/ThirdParty/ChallengerDrawing/Win64"
    program = ROOT / "unreal/Content/StadiumMedia/Challenger.txt"
    actors = [SportDrawing(library, program) for _ in range(4)]
    previous_case = ""
    count = 0
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1) as rules:
        assert rules.stdin is not None and rules.stdout is not None
        try:
            for row in rules.stdout:
                case, step, seat, *channels = row.split()
                if case != previous_case:
                    if count % (190 * len(actors)):
                        raise ValueError(f"Incomplete scenario {previous_case}")
                    for actor in actors:
                        actor.start_clip()
                    previous_case = case
                if (int(step), int(seat)) != divmod(count % (190 * len(actors)), len(actors)) or len(channels) != 32:
                    raise ValueError(f"Unexpected pose at {case} {step} {seat}")
                pose = (ctypes.c_float * 32)(*map(float, channels))
                _, sockets = actors[int(seat)].draw(pose)
                values = [*sockets[:6], sockets[7], int(sockets[8])]
                rules.stdin.write(" ".join(map(str, values)) + "\n")
                rules.stdin.flush()
                count += 1
        finally:
            rules.stdin.close()
            for actor in actors:
                actor.finish_clip()
        if rules.wait():
            raise RuntimeError(f"Native replay exited with code {rules.returncode}")
    if not count or count % (190 * len(actors)):
        raise ValueError(f"Incomplete native replay ({count} poses)")
    return count


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", nargs=argparse.REMAINDER, help="Native match-checks --ball-geometry SCENARIOS OUTPUT or the same command under WSL")
    args = parser.parse_args()
    print(f"Completed {replay(args.command)} Challenger poses from the native rules")
