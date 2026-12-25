/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "CameraOffset.h"
#include "../Config/Config.h"
#include "../Core/Input.h"
#include "../Game/Unity.h"
#include <algorithm>
#include <cmath>

namespace
{
    using CameraOffset::Rotation;
    using CameraOffset::Vector;

    constexpr double kTransitionSpeed = 8.0; // share of the remaining distance per second
    constexpr double kNegligible = 0.0005;

    bool g_Enabled = false;
    bool g_Allowed = false;
    Vector g_Current; // x right, y up, z backward
    Vector g_Right{1, 0, 0}; // horizontal direction to the right of the camera
    bool g_RightValid = false;

    bool IsNegligible(const Vector& v)
    {
        return std::abs(v.x) <= kNegligible && std::abs(v.y) <= kNegligible && std::abs(v.z) <= kNegligible;
    }

    void Reset()
    {
        g_Current = {};
        g_RightValid = false;
    }

    bool UpdateRight(const Rotation& q)
    {
        const double norm = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        if (!(norm >= 0.25 && norm <= 4.0)) return false; // also rejects NaN
        const double x = 1.0 - 2.0 * (q.y * q.y + q.z * q.z) / norm;
        const double z = 2.0 * (q.x * q.z - q.w * q.y) / norm;
        const double length = std::hypot(x, z);
        if (length < 0.001) return g_RightValid; // vertical: keep the last direction
        g_Right = {x / length, 0.0, z / length};
        g_RightValid = true;
        return true;
    }

    bool IsDialogueActive()
    {
        static ULONGLONG checked = 0;
        static bool active = false;
        const auto now = GetTickCount64();
        if (checked == 0 || now - checked >= 1000)
        {
            checked = now;
            active = Unity::IsObjectActive("TalkDialog") || Unity::IsObjectActive("TalkDialogV1") ||
                Unity::IsObjectActive("InLevelCutScenePage");
        }
        return active;
    }
}

void CameraOffset::UpdateEnabled()
{
    static bool option = false;
    static Keyboard::Hotkey hotkey;
    const auto& settings = Config::Get();
    if (option != settings.EnableCameraOffset) g_Enabled = option = settings.EnableCameraOffset;
    if (hotkey.Pressed(settings.CameraOffsetKey, option && GameWindow::IsForeground()))
    {
        g_Enabled = !g_Enabled;
        if (!g_Enabled) Suspend();
    }
}

bool CameraOffset::IsEnabled() { return g_Enabled; }

void CameraOffset::Suspend()
{
    g_Allowed = false;
    Reset();
}

void CameraOffset::UpdateEligibility()
{
    if (HasPending() && IsDialogueActive()) Suspend();
    else g_Allowed = true;
}

bool CameraOffset::HasPending() { return g_Enabled || !IsNegligible(g_Current); }

bool CameraOffset::Advance(double seconds, const Rotation& camera, Vector& worldOffset)
{
    if (!g_Allowed) return false;
    if (!std::isfinite(seconds) || !UpdateRight(camera))
    {
        Reset();
        return false;
    }

    const auto& settings = Config::Get();
    const Vector target = g_Enabled
                              ? Vector{settings.CameraOffsetX, settings.CameraOffsetY, settings.CameraOffsetZ}
                              : Vector{};
    const double blend = settings.DisableCameraBlend
                             ? 1.0
                             : 1.0 - std::exp(-kTransitionSpeed * std::clamp(seconds, 0.0, 0.1));
    g_Current.x += (target.x - g_Current.x) * blend;
    g_Current.y += (target.y - g_Current.y) * blend;
    g_Current.z += (target.z - g_Current.z) * blend;
    if (IsNegligible({g_Current.x - target.x, g_Current.y - target.y, g_Current.z - target.z})) g_Current = target;

    worldOffset = {
        g_Right.x * g_Current.x + g_Right.z * g_Current.z,
        g_Current.y,
        g_Right.z * g_Current.x - g_Right.x * g_Current.z
    };
    return !IsNegligible(worldOffset);
}
