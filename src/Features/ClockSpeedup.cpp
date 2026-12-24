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
    void (*g_Confirm)(void*) = nullptr;

    // Finishes the clock animation and leaves the page right after the new time is confirmed.
    void HookConfirm(void* page)
    {
        g_Confirm(page);
        if (!Config::Get().ClockSpeedup) return;
        Guarded([&]
        {
            Game::As<void (*)(void*)>(Game::Target::ClockPageFinish)(page);
            Game::As<void (*)(void*, void*)>(Game::Target::ClockPageBack)(page, nullptr);
        });
    }
}

void ClockSpeedup::Install() { Hook::Install(Game::Target::ClockPageOk, HookConfirm, g_Confirm); }
