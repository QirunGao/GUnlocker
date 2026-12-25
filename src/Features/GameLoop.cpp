/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "CameraOffset.h"
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include <atomic>

namespace
{
    constexpr int kSlowTickInterval = 100;
    constexpr float kMaximumAimFov = 30.0f;

    int32_t (*g_GetFrameCount)() = nullptr;
    void (*g_ChangeFov)(void*, float) = nullptr;
    std::atomic<bool> g_Started{false};

    // The game closes itself if it sees an unusual frame rate.
    int32_t HookGetFrameCount()
    {
        Interface::UpdateTitle();
        const int32_t rate = g_GetFrameCount();
        if (!Config::Get().PreventDetectionPopup) return rate;
        for (const int32_t usual : {60, 45, 30})
            if (rate >= usual) return usual;
        return rate;
    }

    void UpdateCamera(bool aiming)
    {
        static bool wasFree = false;
        CameraOffset::UpdateEnabled();

        const bool free = FreeCamera::IsActive();
        const bool leftFree = wasFree && !free;
        wasFree = free;
        if (leftFree || ((free || CameraOffset::IsEnabled()) && Scene::IsCameraPageOpen()))
        {
            CameraOffset::Suspend();
            FreeCamera::Release();
        }
        else if (free)
        {
            CameraOffset::Suspend();
            FreeCamera::Tick();
        }
        else if (aiming) CameraOffset::Suspend();
        else CameraOffset::UpdateEligibility();
    }

    // The game calls this for every camera update, which makes it the clock of all features.
    void HookChangeFov(void* camera, float fov)
    {
        g_Started.store(true, std::memory_order_relaxed);
        const auto& settings = Config::Get();

        // Every successful load creates a new settings object.
        static const Settings* applied = &settings;
        if (applied != &settings)
        {
            applied = &settings;
            Interface::ApplyProfile();
            ResinChoices::SettingsChanged();
        }

        static int ticks = 0;
        if (++ticks >= kSlowTickInterval)
        {
            ticks = 0;
            Interface::UpdateUid();
            Shortcuts::UpdateCraftRedirect();
            PaimonFollow::Tick();
        }

        Shortcuts::Tick();
        TouchScreen::Tick();
        if (settings.VSync) Game::As<void (*)(int32_t)>(Game::Target::SetSyncCount)(0);
        if (settings.FpsUnlock) Game::As<void (*)(int32_t)>(Game::Target::SetFrameCount)(settings.TargetFps);

        const bool aiming = fov <= kMaximumAimFov;
        const bool replaceFov = settings.FovUnlock && !(settings.FovLimitCheck && aiming);
        g_ChangeFov(camera, replaceFov ? settings.FovValue : fov);
        UpdateCamera(aiming);
    }
}

void GameLoop::Install()
{
    Hook::Install(Game::Target::GetFrameCount, HookGetFrameCount, g_GetFrameCount);
    Hook::Install(Game::Target::ChangeFOV, HookChangeFov, g_ChangeFov);
}

bool GameLoop::HasStarted() { return g_Started.load(std::memory_order_relaxed); }
