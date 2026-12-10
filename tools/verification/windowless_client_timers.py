"""Honor Unreal's existing Windows timer request in the windowless clients of a local match."""
import ctypes
from ctypes import wintypes
from pathlib import Path
import sys


class PowerThrottling(ctypes.Structure):
    _fields_ = [("version", wintypes.ULONG), ("control", wintypes.ULONG), ("state", wintypes.ULONG)]


def honor_timers(executable: Path, pids: list[int]) -> None:
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.GetProcessInformation.argtypes = kernel.SetProcessInformation.argtypes = [
        wintypes.HANDLE, ctypes.c_int, ctypes.POINTER(PowerThrottling), wintypes.DWORD]
    kernel.QueryFullProcessImageNameW.argtypes = [
        wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    power_throttling = 4
    ignore_timer_resolution = 4
    for pid in pids:
        handle = kernel.OpenProcess(0x1000 | 0x0200, False, pid)  # QUERY_LIMITED_INFORMATION | SET_INFORMATION
        if not handle:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            path = ctypes.create_unicode_buffer(32768)
            size = wintypes.DWORD(len(path))
            if not kernel.QueryFullProcessImageNameW(handle, 0, path, ctypes.byref(size)):
                raise ctypes.WinError(ctypes.get_last_error())
            if Path(path.value).resolve() != executable:
                raise ValueError(f"PID {pid} is not the expected windowless game")
            current = PowerThrottling(1, 0, 0)
            if not kernel.GetProcessInformation(handle, power_throttling, ctypes.byref(current), ctypes.sizeof(current)):
                raise ctypes.WinError(ctypes.get_last_error())
            current.control |= ignore_timer_resolution
            current.state &= ~ignore_timer_resolution
            if not kernel.SetProcessInformation(handle, power_throttling, ctypes.byref(current), ctypes.sizeof(current)):
                raise ctypes.WinError(ctypes.get_last_error())
        finally:
            kernel.CloseHandle(handle)


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit("Supply the packaged client executable and its launched windowless process IDs")
    honor_timers(Path(sys.argv[1]).resolve(strict=True), [int(pid) for pid in sys.argv[2:]])
