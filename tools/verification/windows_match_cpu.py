"""Measure Windows client and UDP relay CPU over one shared foreground match interval."""
import argparse
import ctypes
from ctypes import wintypes
from contextlib import ExitStack
from pathlib import PureWindowsPath
import json
import sys
import time

from windows_viewport_threads import ViewportThreads


def measure(seconds: float, pids: dict[str, int]) -> dict:
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.GetProcessTimes.argtypes = [wintypes.HANDLE, *([ctypes.POINTER(wintypes.FILETIME)] * 4)]
    kernel.GetProcessTimes.restype = wintypes.BOOL

    kernel.GetSystemTimes.argtypes = [ctypes.POINTER(wintypes.FILETIME)] * 3
    kernel.GetSystemTimes.restype = wintypes.BOOL

    def as_seconds(value: wintypes.FILETIME) -> float:
        return ((value.dwHighDateTime << 32) + value.dwLowDateTime) / 10_000_000

    def host_times() -> tuple[float, float]:
        idle, total_kernel, user = (wintypes.FILETIME() for _ in range(3))
        if not kernel.GetSystemTimes(ctypes.byref(idle), ctypes.byref(total_kernel), ctypes.byref(user)):
            raise ctypes.WinError(ctypes.get_last_error())
        idle_seconds = as_seconds(idle)
        return idle_seconds, as_seconds(total_kernel) - idle_seconds + as_seconds(user)

    def cpu(handle: int) -> float:
        born, ended, system, user = (wintypes.FILETIME() for _ in range(4))
        if not kernel.GetProcessTimes(handle, ctypes.byref(born), ctypes.byref(ended),
                                      ctypes.byref(system), ctypes.byref(user)):
            raise ctypes.WinError(ctypes.get_last_error())
        if ended.dwHighDateTime or ended.dwLowDateTime:
            raise RuntimeError("One of the measured processes exited during the capture")
        return as_seconds(system) + as_seconds(user)

    kernel.K32EnumProcesses.argtypes = [ctypes.POINTER(wintypes.DWORD), wintypes.DWORD, ctypes.POINTER(wintypes.DWORD)]
    kernel.K32EnumProcesses.restype = wintypes.BOOL
    kernel.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    kernel.QueryFullProcessImageNameW.restype = wintypes.BOOL

    def other_cpu() -> dict[tuple[int, int, str], float]:
        count = 512
        while True:
            identifiers = (wintypes.DWORD * count)()
            used = wintypes.DWORD()
            if not kernel.K32EnumProcesses(identifiers, ctypes.sizeof(identifiers), ctypes.byref(used)):
                raise ctypes.WinError(ctypes.get_last_error())
            if used.value < ctypes.sizeof(identifiers):
                break
            count *= 2
        readings = {}
        for pid in identifiers[:used.value // ctypes.sizeof(wintypes.DWORD)]:
            if not pid or pid in pids.values():
                continue
            handle = kernel.OpenProcess(0x1000, False, pid)
            if not handle:
                continue
            try:
                born, ended, system, user = (wintypes.FILETIME() for _ in range(4))
                path = ctypes.create_unicode_buffer(1024)
                size = wintypes.DWORD(len(path))
                if (kernel.QueryFullProcessImageNameW(handle, 0, path, ctypes.byref(size)) and
                        kernel.GetProcessTimes(handle, ctypes.byref(born), ctypes.byref(ended), ctypes.byref(system), ctypes.byref(user))):
                    identity = (pid, (born.dwHighDateTime << 32) + born.dwLowDateTime, PureWindowsPath(path.value).name)
                    readings[identity] = as_seconds(system) + as_seconds(user)
            finally:
                kernel.CloseHandle(handle)
        return readings

    with ExitStack() as stack:
        handles = {}
        for role, pid in pids.items():
            handle = kernel.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
            if not handle:
                raise ctypes.WinError(ctypes.get_last_error())
            stack.callback(kernel.CloseHandle, handle)
            handles[role] = handle
        threads = ViewportThreads(pids["viewport"], stack) if "viewport" in pids else None
        before = {role: cpu(handle) for role, handle in handles.items()}
        outside_before = other_cpu()
        idle_before, busy_before = host_times()
        started = time.monotonic()
        time.sleep(seconds)
        idle_after, busy_after = host_times()
        spent = {role: cpu(handle) - before[role] for role, handle in handles.items()}
        elapsed = time.monotonic() - started
        outside_after = other_cpu()
        viewport_threads = threads.result(elapsed) if threads else []
    covered = sorted((((value - outside_before[key]) / elapsed, key[0], key[2])
                      for key, value in outside_after.items() if key in outside_before), reverse=True)
    return {"elapsedSeconds": elapsed, "viewportThreadsPresentAtStart": viewport_threads,
            "otherWindowsProcesses": [{"name": name, "pid": pid, "meanCores": rate}
                                      for rate, pid, name in covered[:12] if rate >= .03],
            "windowsHost": {"meanIdleCores": (idle_after - idle_before) / elapsed,
                            "meanBusyCores": (busy_after - busy_before) / elapsed}, "processes": {
        role: {"pid": pids[role], "cpuSeconds": value, "meanCores": value / elapsed}
        for role, value in spent.items()}}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=float, required=True)
    args = parser.parse_args()
    if not 1 <= args.seconds <= 600:
        parser.error("Choose an interval of 1–600 seconds")
    line = sys.stdin.readline()
    if line:
        print(json.dumps(measure(args.seconds, json.loads(line))))
