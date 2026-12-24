/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "Input.h"

namespace
{
    bool IsOwn(HWND window)
    {
        DWORD process = 0;
        return window && GetWindowThreadProcessId(window, &process) && process == GetCurrentProcessId();
    }
}

HWND GameWindow::Find()
{
    HWND window = nullptr;
    while ((window = FindWindowExW(nullptr, window, L"UnityWndClass", nullptr)))
        if (IsOwn(window)) return window;
    return nullptr;
}

bool GameWindow::IsForeground() { return IsOwn(GetForegroundWindow()); }

bool Keyboard::IsDown(int key) { return key > 0 && key < 256 && (GetAsyncKeyState(key) & 0x8000) != 0; }

bool Keyboard::Hotkey::Pressed(int currentKey, bool allowed)
{
    const bool down = IsDown(currentKey);
    const bool pressed = currentKey == key && down && !wasDown;
    key = currentKey;
    wasDown = down;
    return pressed && allowed;
}
