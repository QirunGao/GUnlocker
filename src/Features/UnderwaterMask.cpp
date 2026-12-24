/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"

namespace
{
    FaultLimit g_Faults("UnderwaterMask");

    // Replaces a pass that draws the mask by the function that clears it.
    template <Game::Target Pass>
    struct MaskPass
    {
        static inline void (*original)(void*, float) = nullptr;

        static void Detour(void* self, float seconds)
        {
            if (Config::Get().DisableUnderwaterMask && !g_Faults.Reached())
            {
                if (Guarded([&] { Game::As<void (*)(void*)>(Game::Target::UnderwaterClear)(self); })) return;
                g_Faults.Add();
            }
            original(self, seconds);
        }

        static void Install() { Hook::Install(Pass, Detour, original); }
    };
}

void UnderwaterMask::Install()
{
    if (!Config::Get().DisableUnderwaterMask) return;
    MaskPass<Game::Target::UnderwaterPre>::Install();
    MaskPass<Game::Target::UnderwaterMain>::Install();
    MaskPass<Game::Target::UnderwaterPost>::Install();
}
