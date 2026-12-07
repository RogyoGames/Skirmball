"""Assemble the private side-by-side review from independently captured game frames."""
import argparse
import csv
import json
import shutil
import struct
from pathlib import Path
from PIL import Image

HERE = Path(__file__).parent


def read_csv(path: Path) -> list[dict[str,str]]:
    with path.open(encoding="utf-8-sig") as file:
        return list(csv.DictReader(file))


def save_arena_shot(source: Path, target: Path) -> None:
    with Image.open(source) as frame:
        frame.thumbnail((1120, 700))
        frame.convert("RGB").save(target, quality=91)


def assemble_poses(poses: Path, destination: Path) -> None:
    rows=read_csv(poses/"comparison.csv")
    sequences={}
    for row in rows:
        sequences.setdefault(row["case"], []).append(row)
    items = ("rifle", "sniper", "grenade", "turret", "parry", "pistol", "drone", "shield", "heal", "boost")
    player_sockets = {row["frame"]: row for row in read_csv(poses / "unity-sockets.csv")}
    for key, frames in sequences.items():
        if not key.endswith("-belt"):
            continue
        ticks = list(struct.iter_unpack("<33f", (poses / (key + ".states")).read_bytes()))
        for frame in frames:
            tick = int(frame["name"].rsplit("-", 1)[1])
            expected = int(ticks[tick][14])
            actual = int(player_sockets[frame["name"]]["capacity"])
            if expected != actual:
                raise ValueError(f"Different equipped capacities at {key}, tick {tick}")
            frame["equipped"] = items[expected]
        if len({frame["equipped"] for frame in frames}) != 5:
            raise ValueError("Missing equipment change in " + key)
    dimensions = save_sheets(poses, destination, sequences)
    for name in ("comparison.csv", "comparison.png", "travel.csv"):
        shutil.copy2(poses / name, destination / name)
    ui_fields = ("name", "case", "iou", "alpha_iou", "muzzle_px", "equipped")
    data = {"frames": [{field: row[field] for field in ui_fields if field in row} for row in rows],
            "dimensions": dimensions}
    (destination / "results.js").write_text("window.results=" + json.dumps(data, ensure_ascii=False, separators=(",", ":")) + ";\n", encoding="utf-8")


def save_sheets(poses: Path, destination: Path, sequences: dict[str, list[dict[str, str]]]) -> dict[str, list[int]]:
    dimensions = {}
    for key, frames in sequences.items():
        visible = [frame for frame in frames if int(frame["right"]) > int(frame["left"])]
        region = (min(int(frame["left"]) for frame in visible), min(int(frame["top"]) for frame in visible),
                  max(int(frame["right"]) for frame in visible), max(int(frame["bottom"]) for frame in visible))
        tile_width, tile_height = region[2] - region[0], region[3] - region[1]
        columns, group_size = 6, 48
        for side in ("web", "unity"):
            target = destination / side
            target.mkdir(exist_ok=True)
            with Image.open(poses / side / (frames[0]["name"] + ".png")) as first:
                width, height = first.size
            dimensions[key] = [width, height, region[0], region[1], tile_width, tile_height, columns, group_size]
            for start in range(0, len(frames), group_size):
                group = frames[start:start + group_size]
                atlas = Image.new("RGBA", (columns * tile_width, ((len(group) + columns - 1) // columns) * tile_height))
                for i, frame in enumerate(group):
                    with Image.open(poses / side / (frame["name"] + ".png")) as image:
                        atlas.paste(image.crop(region), (i % columns * tile_width, i // columns * tile_height))
                suffix = "" if start == 0 else "-" + str(start // group_size)
                atlas.save(target / (key + suffix + ".webp"), lossless=True, method=1)
    return dimensions


def assemble_runs(work: Path, runs: Path, destination: Path) -> None:
    copies = {"performance.csv":runs/"performance.csv","fleet-delivery.csv":work/"fleet-delivery.csv","gpu-atlases.csv":work/"gpu-review/gpu-atlases.csv",
              "fleet-exposures.csv":work/"gpu-review/fleet-exposures.csv","effects.csv":work/"ordnance-review/gpu-comparison.csv"}
    for name, source in copies.items():
        shutil.copy2(source,destination/name)
    for name in ("index.html","review.js","review.css"):
        shutil.copy2(HERE/name,destination/name)
    actions = runs / "recovery-capacities-actions"
    action_rows = read_csv(actions / "capacity-actions.csv")
    if len(action_rows) != 10 or any(row[key] != "True" for row in action_rows for key in ("equipped", "action", "world_state")):
        raise ValueError("The ten capacities must each have an observed action and world state.")
    shutil.copy2(actions / "capacity-actions.csv", destination / "capacities.csv")
    shutil.copy2(runs / "final-capacities-actions/capacity-actions.csv", destination / "capacities-four.csv")
    shots = destination / "arena"
    shots.mkdir(exist_ok=True)
    for row in action_rows:
        name = row["capacity"] + "-world"
        save_arena_shot(actions / (name + ".png"), shots / (name + ".jpg"))
    final_wave = runs / "delivery-wave-10-actors"
    fleet_models = sorted(image.stem for image in final_wave.glob("*.png"))
    if len(fleet_models) != 9:
        raise ValueError("The last wave must include captures for all nine fleet models.")
    for model in fleet_models:
        save_arena_shot(final_wave / (model + ".png"), shots / (model + ".jpg"))
    fleet=[]
    for wave in range(1,11):
        encounter=runs/f"delivery-wave-{wave}-actors"/"encounter.csv"
        fleet.extend(read_csv(encounter))
    if fleet:
        with (destination/"encounters.csv").open("w",encoding="utf-8",newline="") as file:
            table=csv.DictWriter(file,fieldnames=("wave","time_s","model","phase"))
            table.writeheader()
            table.writerows(fleet)
    data = {"actions": action_rows, "fleet": fleet_models}
    (destination / "arena.js").write_text("window.arenaReview=" + json.dumps(data, ensure_ascii=False, separators=(",", ":")) + ";\n", encoding="utf-8")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work",type=Path)
    parser.add_argument("destination",type=Path)
    parser.add_argument("--poses", type=Path, help="Directory holding the full-rate pose comparison")
    parser.add_argument("--runs", type=Path, help="Directory holding the final standalone playtests")
    parser.add_argument("--only", choices=("poses", "runs"), help="Rebuild one independent part of the review")
    args = parser.parse_args()
    args.destination.mkdir(parents=True, exist_ok=True)
    if args.only != "runs":
        assemble_poses(args.poses or args.work / "continuous-review", args.destination)
    if args.only != "poses":
        assemble_runs(args.work, args.runs or args.work, args.destination)
