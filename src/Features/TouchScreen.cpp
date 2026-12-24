/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Game/InputMode.h"
#include <Windows.h>
#include <atomic>

namespace
{
    HCURSOR (WINAPI*g_SetCursor)(HCURSOR) = nullptr;
    std::atomic<bool> g_TouchMode{false};
    std::atomic<HCURSOR> g_GameCursor{nullptr}; // the last one of the keyboard interface
    thread_local int g_ForcedVisible = 0; // extra ShowCursor(TRUE) calls to undo

    void RestoreVisibility()
    {
        for (; g_ForcedVisible > 0; --g_ForcedVisible) ShowCursor(FALSE);
    }

    void ForceVisible()
    {
        CURSORINFO info{sizeof(info)};
        if (!GetCursorInfo(&info) || info.flags & CURSOR_SHOWING) return;
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            ++g_ForcedVisible;
            if (ShowCursor(TRUE) >= 0) return;
        }
    }

    // The touch interface hides the mouse cursor; this keeps it visible.
    HCURSOR WINAPI HookSetCursor(HCURSOR cursor)
    {
        const bool touch = g_TouchMode.load(std::memory_order_relaxed);
        const HCURSOR arrow = LoadCursorW(nullptr, IDC_ARROW);
        const bool useSystemCursor = Config::Get().UseSystemCursor;
        if (!touch && cursor && !useSystemCursor && cursor != arrow) g_GameCursor.store(cursor);

        if (touch)
            if (const auto gameCursor = g_GameCursor.load()) cursor = gameCursor;
        if (cursor && useSystemCursor) cursor = arrow;

        const HCURSOR previous = g_SetCursor(cursor);
        if (!touch)
        {
            RestoreVisibility();
            return previous;
        }
        if (!cursor && previous) g_SetCursor(previous);
        if (cursor || previous) ForceVisible();
        return previous;
    }
}

void TouchScreen::Tick()
{
    const bool wanted = Config::Get().TouchScreen;
    if (g_TouchMode.load() == wanted || !InputMode::Switch(wanted)) return;
    g_TouchMode.store(wanted);
    if (!wanted) RestoreVisibility();
}

void TouchScreen::Install()
{
    Hook::CreateForExport(L"user32.dll", "SetCursor", reinterpret_cast<void*>(HookSetCursor),
                          reinterpret_cast<void**>(&g_SetCursor));
}
