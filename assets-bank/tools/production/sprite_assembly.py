"""Validate optional independently articulated sprite parts and named anchors."""
from copy import deepcopy
import math


def assembly(resolved, frame_ids):
    value = deepcopy(resolved["assembly"])
    parts = {part["id"] for part in value["parts"]}
    if len(parts) != len(value["parts"]):
        raise ValueError("Duplicate assembly part")
    if any(part["frame"] not in frame_ids for part in value["parts"]):
        raise ValueError("Assembly part references a missing frame")
    channels = set()
    controlled = set()
    for channel in value["channels"]:
        if channel["id"] in channels or channel["part"] not in parts or channel["part"] in controlled:
            raise ValueError("Duplicate or unknown assembly channel target")
        channels.add(channel["id"])
        controlled.add(channel["part"])
        numbers = [channel[key] for key in ("minimum", "maximum", "rest", "seconds")]
        if not all(math.isfinite(v) for v in numbers) or not channel["minimum"] <= channel["rest"] <= channel["maximum"]:
            raise ValueError("Invalid assembly channel limits")
        if channel["kind"] == "visibility" and (channel["minimum"], channel["maximum"]) != (0, 1):
            raise ValueError("Visibility channels must be binary")
    if len({point["id"] for point in value["points"]}) != len(value["points"]):
        raise ValueError("Duplicate assembly anchor")
    return value
