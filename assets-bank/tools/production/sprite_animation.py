"""Validate authored sprite timing and modular attachment metadata."""
import math
from copy import deepcopy


def animations(resolved, frame_ids):
    clips = deepcopy(resolved.get("animations", []))
    seen = set()
    for clip in clips:
        if clip["id"] in seen:
            raise ValueError("Duplicate animation")
        seen.add(clip["id"])
        steps = clip["steps"]
        if clip["mode"] == "hold":
            if len(steps) != 1 or "duration" in steps[0]:
                raise ValueError("A held pose has one frame and no duration")
        for step in steps:
            if step["frame"] not in frame_ids:
                raise ValueError("Animation references an unknown frame: " + step["frame"])
            if clip["mode"] != "hold":
                duration = step.get("duration")
                if type(duration) not in (float, int) or not math.isfinite(duration) or duration <= 0:
                    raise ValueError("Animation frame duration must be positive and finite")
    return clips


def attachment(resolved, frame_ids):
    value = resolved.get("attachment")
    if value and value["frame"] not in frame_ids:
        raise ValueError("Attachment references an unknown frame")
    for frame in resolved["frames"]:
        if "socket" in frame and not math.isfinite(frame["socket"].get("rotation", 0)):
            raise ValueError("Socket rotation must be finite")
    return deepcopy(value)
