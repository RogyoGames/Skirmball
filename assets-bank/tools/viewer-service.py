"""Start/status/stop only the hidden shared Skirmball viewer processes."""
import argparse
from datetime import datetime, timezone
import json
from pathlib import Path
import secrets
import socket
import subprocess
import sys
from typing import Any
import time
import urllib.request

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "temporary-tool"))
from temporary_spaces import write_json
RUNTIME = ROOT / "local/viewer/runtime"
RECEIPT = RUNTIME / "processes.json"
ENDPOINT = None


def process_record(pid):
    command = f"Get-CimInstance Win32_Process -Filter 'ProcessId = {int(pid)}' | Select-Object ProcessId,CreationDate,ExecutablePath | ConvertTo-Json -Compress"
    result = subprocess.run(["powershell", "-NoProfile", "-Command", command],
                            capture_output=True, text=True, creationflags=subprocess.CREATE_NO_WINDOW)
    if result.returncode:
        raise RuntimeError("Viewer process identity could not be inspected.")
    current = json.loads(result.stdout) if result.stdout.strip() else None
    if current and (not current.get("CreationDate") or not current.get("ExecutablePath")):
        raise RuntimeError("Viewer process identity is incomplete; no process changed.")
    return current


def same_process(record):
    current = process_record(record["pid"])
    return current and current["CreationDate"] == record["created"] and current["ExecutablePath"] == record["executable"]


def get_json(url):
    with urllib.request.urlopen(url, timeout=8) as response:
        return json.load(response)


def start():
    RUNTIME.mkdir(parents=True, exist_ok=True)
    if RECEIPT.exists():
        receipt = json.loads(RECEIPT.read_text())
        processes = receipt.get("processes", [])
        matching = [same_process(record) for record in processes]
        if any(matching):
            if not all(matching) or not valid_processes(processes):
                raise RuntimeError("An incomplete process receipt exists; inspect status and stop owned processes first.")
            health = get_json(f"http://127.0.0.1:{receipt['port']}/health")
            if health.get("service") != "skirmball-viewer":
                raise RuntimeError("The existing viewer API did not confirm its identity.")
            config = json.loads((RUNTIME / "service.json").read_text())
            return complete_start(config, receipt, reused=True)
        # A reboot leaves a receipt but no matching processes. Reused Windows
        # PIDs belong to other work and must never be stopped for this recovery.
        RECEIPT.unlink()
    config_path = RUNTIME / "service.json"
    config: dict[str, Any] = json.loads(config_path.read_text()) if config_path.exists() else {
        "token": secrets.token_urlsafe(32), "admin_token": secrets.token_urlsafe(32)}
    # Keep the configured loopback port stable for the host's Nginx route.
    port = config.get("port", 11766)
    if not isinstance(port, int) or not 1024 <= port <= 65535:
        raise RuntimeError("The viewer loopback port is invalid.")
    with socket.socket() as stream:
        stream.bind(("127.0.0.1", port))
    config.update(port=port, origins=["https://apps.d.ewspace.in", "https://preview.d.ewspace.in",
                                    f"http://127.0.0.1:{port}", f"http://localhost:{port}"])
    write_json(config_path, config)
    processes = []
    receipt = {"port": port, "processes": processes}
    commands = [
        ("api", [sys.executable, "-B", str(ROOT / "assets-bank/viewer/backend/server.py")])]
    for kind, command in commands:
        log_path = RUNTIME / (kind + ".log")
        with log_path.open("wb") as log:
            process = subprocess.Popen(command, cwd=ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                                       creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
        current = process_record(process.pid)
        if not current:
            raise RuntimeError("Viewer child exited before its identity was recorded: " + kind)
        processes.append({"kind": kind, "pid": process.pid, "created": current["CreationDate"],
                          "executable": current["ExecutablePath"]})
        write_json(RECEIPT, receipt)
    return complete_start(config, receipt)


def valid_processes(records):
    return len(records) == 1 and records[0]["kind"] == "api"


def complete_start(config, receipt, reused=False):
    """Verify the direct host route before publishing it."""
    if ENDPOINT is None:
        raise RuntimeError("The installed app endpoint is missing.")
    for attempt in range(30):
        try:
            if (get_json(f"http://127.0.0.1:{receipt['port']}/health").get("service") == "skirmball-viewer" and
                    get_json(ENDPOINT + "/health").get("service") == "skirmball-viewer"):
                break
        except Exception:
            pass
        time.sleep(.25)
    else:
        raise RuntimeError("Skirmball HTTPS route did not become ready; inspect private runtime logs.")
    config["endpoint"] = ENDPOINT
    write_json(RUNTIME / "service.json", config)
    write_json(ROOT / "builds/viewer/connection.json",
               {"endpoint": ENDPOINT, "token": config["token"], "schema": 1})
    receipt.update(endpoint=ENDPOINT, ready_at=datetime.now(timezone.utc).isoformat())
    write_json(RECEIPT, receipt)
    return {"ok": True, "running": True, "reused": reused, "endpoint": ENDPOINT, "port": receipt["port"]}


def stop():
    if not RECEIPT.exists():
        return {"ok": True, "stopped": True, "already_absent": True}
    receipt = json.loads(RECEIPT.read_text())
    for record in reversed(receipt["processes"]):
        if same_process(record):
            subprocess.run(["powershell", "-NoProfile", "-Command",
                            f"Stop-Process -Id {record['pid']} -ErrorAction Stop"], check=True,
                           creationflags=subprocess.CREATE_NO_WINDOW)
    RECEIPT.unlink()
    return {"ok": True, "stopped": True}


def reload_api():
    """Load backend changes while retaining the stable loopback port and host route."""
    receipt = json.loads(RECEIPT.read_text())
    config = json.loads((RUNTIME / "service.json").read_text())
    records = receipt["processes"]
    if not valid_processes(records):
        raise RuntimeError("A complete owned viewer receipt is required for API reload.")
    api = next(record for record in records if record["kind"] == "api")
    if not all(same_process(record) for record in records):
        raise RuntimeError("All owned viewer processes are required; no process changed.")
    if get_json(f"http://127.0.0.1:{receipt['port']}/health").get("service") != "skirmball-viewer":
        raise RuntimeError("The existing API did not confirm its identity; no process changed.")
    if not same_process(api):
        raise RuntimeError("The API identity changed before reload; no process changed.")
    subprocess.run(["powershell", "-NoProfile", "-Command",
                    f"Stop-Process -Id {api['pid']} -ErrorAction Stop"], check=True,
                   creationflags=subprocess.CREATE_NO_WINDOW)
    with (RUNTIME / "api.log").open("wb") as log:
        process = subprocess.Popen([sys.executable, "-B", str(ROOT / "assets-bank/viewer/backend/server.py")],
                                   cwd=ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                                   creationflags=subprocess.CREATE_NO_WINDOW | subprocess.CREATE_NEW_PROCESS_GROUP)
    current = process_record(process.pid)
    if not current:
        raise RuntimeError("The reloaded viewer API exited before its identity was recorded.")
    receipt["processes"] = [record for record in records if record["kind"] != "api"] + [
        {"kind": "api", "pid": process.pid, "created": current["CreationDate"], "executable": current["ExecutablePath"]}]
    write_json(RECEIPT, receipt)
    result = complete_start(config, receipt, reused=True)
    result["api_reloaded"] = True
    return result


def status():
    if not RECEIPT.exists():
        return {"ok": True, "running": False}
    receipt = json.loads(RECEIPT.read_text())
    return {"ok": True, "running": valid_processes(receipt["processes"]) and all(same_process(record) for record in receipt["processes"]),
            "endpoint": receipt.get("endpoint"), "port": receipt["port"]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["start", "status", "stop", "reload-api"])
    parser.add_argument("--endpoint", help="Confirmed installed CMT app URL; retained in private configuration")
    args = parser.parse_args()
    config_file = RUNTIME / "service.json"
    settings = json.loads(config_file.read_text()) if config_file.exists() else {}
    if args.endpoint:
        from urllib.parse import urlsplit
        endpoint = args.endpoint.rstrip("/")
        parts = urlsplit(endpoint)
        if parts.scheme != "https" or parts.netloc != "apps.d.ewspace.in" or parts.query or parts.fragment or not parts.path.strip("/"):
            raise SystemExit("Confirmed CMT app endpoint required")
        settings["endpoint"] = endpoint
        settings.setdefault("token", secrets.token_urlsafe(32))
        settings.setdefault("admin_token", secrets.token_urlsafe(32))
        write_json(config_file, settings)
    ENDPOINT = settings.get("endpoint")
    if args.action in ("start", "reload-api") and not ENDPOINT:
        raise SystemExit("Set --endpoint to the installed app URL first")
    try:
        result = {"start": start, "status": status, "stop": stop,
                  "reload-api": reload_api}[args.action]()
    except Exception as error:
        result = {"ok": False, "error": str(error)}
    print(json.dumps(result))
    raise SystemExit(0 if result["ok"] else 1)
