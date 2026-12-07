"""Own one hidden headless browser/profile inside an active temporary space."""
import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import time
import urllib.request

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "temporary-tool"))
from temporary_spaces import TemporarySpaces, write_json


def process_record(pid):
    command = f"Get-CimInstance Win32_Process -Filter 'ProcessId = {int(pid)}' | Select-Object ProcessId,CreationDate,ExecutablePath | ConvertTo-Json -Compress"
    result = subprocess.run(["powershell", "-NoProfile", "-Command", command], capture_output=True,
                            text=True, creationflags=subprocess.CREATE_NO_WINDOW)
    return json.loads(result.stdout) if result.stdout.strip() else None


def run(action, identifier, software_raster=False):
    space, _ = TemporarySpaces().read(identifier, active_only=True)
    receipt = space / "runtime/browser.json"
    if action == "stop":
        if receipt.exists():
            record = json.loads(receipt.read_text())
            current = process_record(record["pid"])
            if current and current["CreationDate"] == record["created"] and current["ExecutablePath"] == record["executable"]:
                subprocess.run(["powershell", "-NoProfile", "-Command", f"Stop-Process -Id {record['pid']} -ErrorAction Stop"],
                               check=True, creationflags=subprocess.CREATE_NO_WINDOW)
            receipt.unlink()
        profile = space / "browser"
        if profile.exists():
            if profile.resolve().parent != space.resolve():
                raise ValueError("Browser profile escaped its owner")
            for attempt in range(15):
                try:
                    shutil.rmtree(profile)
                    break
                except OSError:
                    time.sleep(.2)
            else:
                raise RuntimeError("Browser profile cleanup did not complete")
        return {"ok": True, "stopped": True, "profile_removed": not profile.exists()}
    if receipt.exists():
        raise RuntimeError("Inspect/stop the existing owned browser before starting again")
    (space / "runtime").mkdir(exist_ok=True)
    with socket.socket() as stream:
        stream.bind(("127.0.0.1", 0))
        port = stream.getsockname()[1]
    executable = Path(os.environ["LOCALAPPDATA"]) / "Programs/ChromeForTesting/chrome-headless-shell-win64/chrome-headless-shell.exe"
    if not executable.is_file():
        raise FileNotFoundError(f"Install the ILS test browser as documented in documentation/temporary-space-contract.md: {executable}")
    graphics_flags = ["--disable-gpu"] if software_raster else ["--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
    command = [str(executable), "--remote-debugging-address=127.0.0.1",
               "--remote-debugging-port=" + str(port), "--user-data-dir=" + str(space / "browser"),
               "--window-size=1440,1100", *graphics_flags, "about:blank"]
    with (space / "runtime/browser.log").open("wb") as log:
        process = subprocess.Popen(command, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                                   creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
    current = process_record(process.pid)
    write_json(receipt, {"pid": process.pid, "created": current["CreationDate"], "executable": current["ExecutablePath"], "port": port})
    for attempt in range(100):
        try:
            with urllib.request.urlopen(f"http://127.0.0.1:{port}/json/version", timeout=2) as response:
                json.load(response)
            return {"ok": True, "port": port, "pid": process.pid}
        except Exception:
            time.sleep(.1)
    raise RuntimeError("The owned browser did not become ready")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["start", "stop"])
    parser.add_argument("--space-id", required=True)
    parser.add_argument("--software-raster", action="store_true", help="Use CPU raster for desktop layout and reload checks")
    args = parser.parse_args()
    print(json.dumps(run(args.action, args.space_id, args.software_raster)))
