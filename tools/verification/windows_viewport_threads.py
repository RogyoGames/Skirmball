"""Read the start module, name and OS CPU time of an already-running game viewport's threads."""
import ctypes
from ctypes import wintypes
from contextlib import ExitStack
from pathlib import PureWindowsPath


class ThreadEntry(ctypes.Structure):
    _fields_ = [(name, wintypes.DWORD) for name in
                ("size", "usage", "thread_id", "owner_pid", "base_priority", "delta_priority", "flags")]


class ViewportThreads:
    def __init__(self, pid: int, stack: ExitStack) -> None:
        kernel = self.kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
        kernel.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
        for walk in (kernel.Thread32First, kernel.Thread32Next):
            walk.argtypes = [wintypes.HANDLE, ctypes.POINTER(ThreadEntry)]
        kernel.OpenThread.restype = kernel.OpenProcess.restype = wintypes.HANDLE
        kernel.OpenThread.argtypes = kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        kernel.CloseHandle.argtypes = [wintypes.HANDLE]
        kernel.GetThreadTimes.argtypes = [wintypes.HANDLE, *([ctypes.POINTER(wintypes.FILETIME)] * 4)]
        kernel.GetThreadDescription.argtypes = [wintypes.HANDLE, ctypes.POINTER(ctypes.c_void_p)]
        kernel.LocalFree.argtypes = [ctypes.c_void_p]
        kernel.K32GetMappedFileNameW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, wintypes.LPWSTR, wintypes.DWORD]
        query = ctypes.WinDLL("ntdll").NtQueryInformationThread
        query.argtypes = [wintypes.HANDLE, wintypes.ULONG, ctypes.c_void_p, wintypes.ULONG, ctypes.c_void_p]
        self.threads: list[tuple[int, int, str, str, float]] = []
        process = kernel.OpenProcess(0x410, False, pid)  # Query executable module names in the game we launched.
        if process:
            stack.callback(kernel.CloseHandle, process)
        with ExitStack() as enumeration:
            snapshot = kernel.CreateToolhelp32Snapshot(4, 0)  # TH32CS_SNAPTHREAD
            if snapshot == ctypes.c_void_p(-1).value:
                return
            enumeration.callback(kernel.CloseHandle, snapshot)
            entry = ThreadEntry()
            entry.size = ctypes.sizeof(entry)
            found = kernel.Thread32First(snapshot, ctypes.byref(entry))
            while found:
                if entry.owner_pid == pid:
                    handle = kernel.OpenThread(0x0040, False, entry.thread_id)  # THREAD_QUERY_INFORMATION
                    if handle:
                        stack.callback(kernel.CloseHandle, handle)
                        start = ctypes.c_void_p()
                        path = ctypes.create_unicode_buffer(1024)
                        if process and query(handle, 9, ctypes.byref(start), ctypes.sizeof(start), None) == 0:
                            kernel.K32GetMappedFileNameW(process, start, path, len(path))
                        raw = ctypes.c_void_p()
                        name = ""
                        # Successful HRESULTs can carry an NT status bit on this Windows build.
                        if kernel.GetThreadDescription(handle, ctypes.byref(raw)) >= 0 and raw.value:
                            name = ctypes.wstring_at(raw.value)
                            kernel.LocalFree(raw)
                        self.threads.append((entry.thread_id, handle, PureWindowsPath(path.value).name, name, self.time(handle)))
                entry.size = ctypes.sizeof(entry)
                found = kernel.Thread32Next(snapshot, ctypes.byref(entry))

    def time(self, handle: int) -> float:
        born, ended, system, user = (wintypes.FILETIME() for _ in range(4))
        if not self.kernel.GetThreadTimes(handle, ctypes.byref(born), ctypes.byref(ended),
                                          ctypes.byref(system), ctypes.byref(user)):
            raise ctypes.WinError(ctypes.get_last_error())
        return sum((v.dwHighDateTime << 32) + v.dwLowDateTime for v in (system, user)) / 10_000_000

    def result(self, elapsed: float) -> list[dict]:
        rows = [{"id": tid, "startModule": module, "name": label, "meanCores": (self.time(handle)-before)/elapsed}
                for tid, handle, module, label, before in self.threads]
        return sorted(rows, key=lambda row: row["meanCores"], reverse=True)
