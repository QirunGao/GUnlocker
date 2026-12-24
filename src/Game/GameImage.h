/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <Windows.h>

// The module all signatures are resolved against: the main module of the game
// process. Tests point it at an image that was mapped without being executed.
namespace GameImage
{
    inline HMODULE g_Handle = nullptr;

    inline HMODULE Handle()
    {
        return g_Handle ? g_Handle : GetModuleHandleW(nullptr);
    }
}