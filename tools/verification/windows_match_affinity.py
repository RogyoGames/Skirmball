"""Leave physical cores available to Ubuntu in a single-PC, eight-client match."""
import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path


class ProcessorInfo(ctypes.Structure):
    # The largest union member of SYSTEM_LOGICAL_PROCESSOR_INFORMATION is Reserved[2] (ULONGLONG).
    _fields_ = [("mask", ctypes.c_size_t), ("relationship", wintypes.DWORD), ("data", ctypes.c_ulonglong * 2)]


def core_masks(kernel: ctypes.WinDLL) -> list[int]:
    kernel.GetActiveProcessorGroupCount.restype = wintypes.WORD
    if kernel.GetActiveProcessorGroupCount() != 1:
        raise RuntimeError("The single-PC affinity comparison requires one Windows processor group")
    kernel.GetLogicalProcessorInformation.argtypes = [ctypes.POINTER(ProcessorInfo), ctypes.POINTER(wintypes.DWORD)]
    size = wintypes.DWORD()
    if kernel.GetLogicalProcessorInformation(None, ctypes.byref(size)) or ctypes.get_last_error() != 122:
        raise ctypes.WinError(ctypes.get_last_error())
    rows = (ProcessorInfo * (size.value // ctypes.sizeof(ProcessorInfo)))()
    if not kernel.GetLogicalProcessorInformation(rows, ctypes.byref(size)):
        raise ctypes.WinError(ctypes.get_last_error())
    return sorted(row.mask for row in rows if row.relationship == 0)


def configure(executable: Path, pid: int, reserve: int) -> dict:
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    physical = core_masks(kernel)
    if not 0 < reserve <= len(physical) - 2:
        raise ValueError(f"Cannot reserve {reserve} of {len(physical)} physical cores")
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    kernel.GetProcessAffinityMask.argtypes = [wintypes.HANDLE, ctypes.POINTER(ctypes.c_size_t), ctypes.POINTER(ctypes.c_size_t)]
    kernel.SetProcessAffinityMask.argtypes = [wintypes.HANDLE, ctypes.c_size_t]
    handle = kernel.OpenProcess(0x0400 | 0x0200, False, pid)  # QUERY_INFORMATION | SET_INFORMATION
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        path = ctypes.create_unicode_buffer(32768)
        size = wintypes.DWORD(len(path))
        if not kernel.QueryFullProcessImageNameW(handle, 0, path, ctypes.byref(size)):
            raise ctypes.WinError(ctypes.get_last_error())
        if Path(path.value).resolve() != executable.resolve() or executable.name.lower() != "skirmball.exe":
            raise ValueError("The selected process is not this packaged Skirmball client")
        previous, system = ctypes.c_size_t(), ctypes.c_size_t()
        if not kernel.GetProcessAffinityMask(handle, ctypes.byref(previous), ctypes.byref(system)):
            raise ctypes.WinError(ctypes.get_last_error())
        # Preserve any existing affinity restrictions and keep both SMT siblings of each reserved core together.
        reserved = 0
        for mask in physical[-reserve:]:
            reserved |= mask
        selected = previous.value & ~reserved
        if not selected or not kernel.SetProcessAffinityMask(handle, selected):
            raise RuntimeError(f"Could not assign client CPU mask {selected:#x} (Windows error {ctypes.get_last_error()})")
        checked = ctypes.c_size_t()
        if not kernel.GetProcessAffinityMask(handle, ctypes.byref(checked), ctypes.byref(system)) or checked.value != selected:
            raise RuntimeError("Windows did not apply the requested match affinity")
        return {"pid": pid, "physicalMasks": physical, "previousMask": previous.value, "clientMask": checked.value,
                "reservedMask": reserved}
    finally:
        kernel.CloseHandle(handle)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("pid", type=int)
    parser.add_argument("reserve", type=int)
    args = parser.parse_args()
    print(json.dumps(configure(args.game, args.pid, args.reserve)))
