/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <string>

// Every option GUnlocker reads, named like its section in config.ini. Defaults, limits
// and texts exist only there; the launcher validates the values and writes all of them.
#define GUNLOCKER_OPTIONS(X) \
    X(bool, FpsUnlock) \
    X(int, TargetFps) \
    X(bool, PreventDetectionPopup) \
    X(bool, VSync) \
    X(bool, LowRenderScale) \
    X(float, RenderScaleValue) \
    X(bool, EnableTransparentJitter) \
    X(bool, EnableVolumetricCloud) \
    X(bool, DisableFog) \
    X(bool, HideGrass) \
    X(bool, HideGrassIndiscriminate) \
    X(bool, DisableUnderwaterMask) \
    X(bool, FovUnlock) \
    X(float, FovValue) \
    X(bool, FovLimitCheck) \
    X(bool, DisableCameraSmooth) \
    X(bool, DisableCameraBlend) \
    X(bool, DisableCameraMove) \
    X(bool, DisableCameraCollision) \
    X(bool, EnableCameraDistance) \
    X(float, CameraMaxDistance) \
    X(bool, EnableCameraOffset) \
    X(int, CameraOffsetKey) \
    X(float, CameraOffsetX) \
    X(float, CameraOffsetY) \
    X(float, CameraOffsetZ) \
    X(bool, EnableFreeCam) \
    X(int, FreeCamKey) \
    X(int, FreeCamLockKey) \
    X(float, FreeCamMoveSpeed) \
    X(float, FreeCamSprintMult) \
    X(float, FreeCamMouseSensitivity) \
    X(bool, DisableCharFade) \
    X(bool, EnableAntiCensor) \
    X(bool, EnablePaimonFollow) \
    X(bool, DisableDamageText) \
    X(bool, EnableRainbowDamage) \
    X(int, RainbowDamageMode) \
    X(int, RainbowFixedColorIdx) \
    X(bool, HideUID) \
    X(bool, HideProfileUID) \
    X(bool, HideProfileBirthday) \
    X(bool, HideQuestBanner) \
    X(bool, RemoveTeamAnim) \
    X(bool, TouchScreen) \
    X(bool, UseSystemCursor) \
    X(bool, EnableCustomTitle) \
    X(std::string, CustomTitleText) \
    X(bool, RedirectCraft) \
    X(int, CraftKey) \
    X(bool, EnableDomainMap) \
    X(bool, ClockSpeedup) \
    X(bool, AutoCook) \
    X(int, AutoCookKey) \
    X(bool, AutoExpedition) \
    X(int, AutoExpeditionKey) \
    X(bool, ResinItem000106) \
    X(bool, ResinItem000201) \
    X(bool, ResinItem107009) \
    X(bool, ResinItem107012) \
    X(bool, ResinItem220007) \
    X(int, ToggleKey) \
    X(bool, DebugConsole) \
    X(bool, DumpOffsets)

struct Settings
{
#define X(type, name) type name{};
    GUNLOCKER_OPTIONS(X)
#undef X
};

namespace Config
{
    // The settings of the last successful Load. They never change and stay valid, so
    // any thread can use them; keep the reference to see one consistent state.
    const Settings& Get();

    // Keeps the active settings and describes the first problem if a value is missing or malformed.
    bool Load(std::string& error);

    void SetPath(const std::wstring& path);
    const std::wstring& GetPath();
}
