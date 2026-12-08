"""Check paired local match steps for contact, damage, ordnance and deployables."""
import json
from pathlib import Path
import sys


def compare(reference: Path, port: Path, report: Path) -> bool:
    results = {}
    with reference.open() as a, port.open() as b:
        for left_line, right_line in zip(a, b, strict=True):
            left, right = left_line.split(), right_line.split()
            name, number = left[:2]
            if left[:2] != right[:2]:
                raise ValueError(f"Unpaired steps at {name} {number}")
            step = int(number)
            stats = results.setdefault(name, {"steps": 0, "mismatches": 0, "first": None})
            if step != stats["steps"]:
                raise ValueError(f"Missing step at {name} {number}")
            stats["steps"] += 1
            issues = [(i, u, v) for i, (u, v) in enumerate(zip(left[2:], right[2:])) if abs(float(u)-float(v)) > .0001]
            if len(left) != len(right) or issues:
                stats["mismatches"] += 1
                if stats["first"] is None:
                    stats["first"] = {"step": step, "channels": issues[:4], "field_count": [len(left), len(right)]}
    if not results:
        raise ValueError("No matching cases")
    report.write_text(json.dumps(results, indent=2))
    for name, result in results.items():
        print(f"{name}: {result['mismatches']}/{result['steps']} differ", result["first"] or "")
    return all(r["mismatches"] == 0 for r in results.values())


if __name__ == "__main__":
    raise SystemExit(0 if compare(*map(Path, sys.argv[1:4])) else 1)
