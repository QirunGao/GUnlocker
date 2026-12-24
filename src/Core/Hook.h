/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include "../Game/Targets.h"
#include <cstdint>
#include <span>

// The only place that changes game code. Hooks are created disabled and enabled together
// once every feature is ready. A failure is recorded through Report::Fail, which makes
// the launcher end the game, so features do not need to undo anything.
namespace Hook
{
    bool Initialize();
    bool Create(Game::Target target, void* detour, void** original);
    bool CreateForExport(const wchar_t* library, const char* function, void* detour, void** original);
    bool EnableAll();
    bool IsInstalled(Game::Target target);

    template <typename Function>
    bool Install(Game::Target target, Function* detour, Function*& original)
    {
        return Create(target, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original));
    }

    // Overwrites instructions while the game runs. Only for code of the calling game thread.
    bool WriteCode(uint8_t* address, std::span<const uint8_t> bytes);
}
