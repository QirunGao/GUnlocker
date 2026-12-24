/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include <cmath>

namespace
{
    constexpr int kWaiting = 1; // coroutine state
    constexpr int kPageReady = 3;

    bool (*g_OpenTeam)(void*, void*) = nullptr;

    // Returns the loading time if it can be skipped now. The game drops the request unless the
    // in-level page is ready, so its own wait must run until page transitions are finished.
    float* FindSkippableDuration(void* iterator)
    {
        const auto& fields = Game::Fields().team;
        const auto owner = Game::Field<void*>(iterator, fields.iteratorOwner);
        if (!owner || Game::Field<int>(iterator, fields.iteratorState) != kWaiting ||
            Game::Field<int>(owner, fields.pageTransition) != 0 ||
            Game::Field<int>(owner, fields.pageState) != kPageReady)
            return nullptr;
        auto& duration = Game::Field<float>(owner, fields.loadingDuration);
        const float elapsed = Game::Field<float>(owner, fields.loadingElapsed);
        const bool plausible = std::isfinite(duration) && duration >= 0 && std::isfinite(elapsed) && elapsed >= 0;
        return plausible ? &duration : nullptr;
    }

    bool HookOpenTeam(void* iterator, void* method)
    {
        float* duration = nullptr;
        if (Config::Get().RemoveTeamAnim) Guarded([&] { duration = FindSkippableDuration(iterator); });
        if (!duration) return g_OpenTeam(iterator, method);

        const ScopedValue skipped(*duration, 0.0f);
        return g_OpenTeam(iterator, method);
    }
}

void TeamLoading::Install() { Hook::Install(Game::Target::OpenTeam, HookOpenTeam, g_OpenTeam); }
