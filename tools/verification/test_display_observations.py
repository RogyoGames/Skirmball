"""Regression for a flip-model stream with two presents per display refresh."""
import csv
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from check_display import summarize


class DisplayObservationsTest(unittest.TestCase):
    def test_two_presents_per_refresh_keep_the_entire_clock_span(self) -> None:
        with TemporaryDirectory() as output:
            path = Path(output) / "display.csv"
            with path.open("w", newline="") as stream:
                writer = csv.writer(stream)
                writer.writerow(("game_frame_ms", "referee_tick", "robots", "projectiles", "present_id", "present_refresh", "hud_time_100ns"))
                for i in range(9001):
                    writer.writerow((4, 1 + i*60//250, 1, 0, 100+i, 100+i//2, 1_000_000+i*40_000))
            result = summarize(path)
        monitor = result["dxgiDisplayObservations"]
        self.assertEqual(monitor["validObservationSeconds"], 36.)
        self.assertEqual(monitor["observedChangesPerSecond"], 125.)
        self.assertEqual(monitor["meanRefreshHzAcrossObservedSpan"], 125.)
        self.assertEqual(result["fullInterval"]["averageFps"], 250.)


if __name__ == "__main__":
    unittest.main()
