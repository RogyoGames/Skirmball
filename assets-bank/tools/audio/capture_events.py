"""Record original start, shutdown and pedal-lift scenarios from the resolved recipe."""
from .capture_engines import capture


def capture_event(space, assets, renderer, recipe, protocol, role):
    event = protocol["events"][role]
    rpm = recipe["recording"]["liftRpm"] if role == "lift" else recipe["idleRpm"]
    pedal = recipe["recording"]["startPedal"] if role == "start" else event.get("pedal", 0)
    if role == "start":
        options = ("--natural-startup", "--starter-seconds", str(event["starterSeconds"]),
                   "--measurement-start", str(event["measurementStartSeconds"]))
    else:
        options = ("--event", "shutdown" if role == "stop" else "lift")
    if role in recipe["recording"].get("reverseExhaustFor", []):
        options += ("--reverse-exhaust",)
    record = capture(space, assets, renderer, recipe["recording"]["script"], role, rpm, pedal, protocol,
                     options=options, warmup=event.get("warmupSeconds", protocol["warmupSeconds"]))
    return role, record
