/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <Windows.h>

namespace GameWindow
{
    // The Unity window of this process, or nullptr before it exists.
    HWND Find();
    bool IsForeground();
}

namespace Keyboard
{
    bool IsDown(int key);

    // Reports a key once per press. Call it regularly, also while the press is not
    // allowed: a key that was already held then, or while it was assigned, does not count.
    class Hotkey
    {
        int key = 0;
        bool wasDown = false;

    public:
        bool Pressed(int currentKey, bool allowed);
    };
}
