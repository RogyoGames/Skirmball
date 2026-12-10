"""Give the isolated gamepad test window foreground input and verify its owner."""
import ctypes
from ctypes import wintypes
import sys
import time

from movement.record_window import client_window


def focus(pid: int) -> None:
    user = ctypes.windll.user32
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    user.GetForegroundWindow.restype = wintypes.HWND
    user.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user.SetForegroundWindow.argtypes = [wintypes.HWND]
    user.BringWindowToTop.argtypes = [wintypes.HWND]
    user.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
    user.WindowFromPoint.argtypes = [wintypes.POINT]
    user.WindowFromPoint.restype = wintypes.HWND
    until = time.monotonic() + 25

    def owner(window: int) -> int:
        value = wintypes.DWORD()
        user.GetWindowThreadProcessId(window, ctypes.byref(value))
        return value.value

    while time.monotonic() < until:
        window = client_window(pid)
        if window:
            if user.GetForegroundWindow() == window:
                return
            current = ctypes.windll.kernel32.GetCurrentThreadId()
            threads = {user.GetWindowThreadProcessId(user.GetForegroundWindow(), None),
                       user.GetWindowThreadProcessId(window, None)} - {0, current}
            attached = [thread for thread in threads if user.AttachThreadInput(current, thread, True)]
            try:
                user.BringWindowToTop(window)
                user.SetForegroundWindow(window)
            finally:
                for thread in attached:
                    user.AttachThreadInput(current, thread, False)
            if user.GetForegroundWindow() == window:
                return
            # A title-bar click gives focus without selecting an in-game action.
            bounds = wintypes.RECT()
            user.GetWindowRect(window, ctypes.byref(bounds))
            point = wintypes.POINT((bounds.left + bounds.right) // 2, bounds.top + 13)
            if owner(user.WindowFromPoint(point)) == pid:
                user.SetCursorPos(point.x, point.y)
                user.mouse_event(2, 0, 0, 0, 0)
                user.mouse_event(4, 0, 0, 0, 0)
                if user.GetForegroundWindow() == window:
                    return
        time.sleep(.15)
    raise TimeoutError("The test game could not obtain the Windows foreground.")


def maintain(pid: int) -> None:
    kernel = ctypes.windll.kernel32
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    process = kernel.OpenProcess(0x00100000, False, pid)  # SYNCHRONIZE
    if not process:
        raise OSError("Could not monitor the match client")
    try:
        # A foreground change invalidates the in-game frame interval; reacquire for a fresh interval.
        while kernel.WaitForSingleObject(process, 500) == 258:  # WAIT_TIMEOUT
            try:
                focus(pid)
            except TimeoutError as error:
                # The game discards interrupted intervals and needs a fresh foreground interval.
                print(error, file=sys.stderr, flush=True)
    finally:
        kernel.CloseHandle(process)


if __name__ == "__main__":
    if "--hold" in sys.argv:
        maintain(int(sys.argv[1]))
    else:
        focus(int(sys.argv[1]))
