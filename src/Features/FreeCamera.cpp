/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Input.h"
#include "../Core/Report.h"
#include "../Game/GameModule.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>

namespace
{
    // The game sets up its own raw input during this time.
    constexpr DWORD kInputSetupDelay = 15000;
    constexpr ULONGLONG kCameraRefreshInterval = 2000;
    constexpr float kRadiansPerDegree = 0.0174532925f;

    struct Vector
    {
        float x, y, z;
    };

    struct Rotation
    {
        float x, y, z, w;
    };

    // Written by the input thread, read by the game and window threads.
    std::atomic<bool> g_Active{false}, g_Locked{false};
    std::atomic<LONG> g_MouseX{0}, g_MouseY{0}; // movement not yet applied

    struct
    {
        std::mutex mutex;
        Vector position{};
        float yaw = 0, pitch = 0; // degrees
        bool hasPosition = false; // false until the game thread copied the real position
    } g_Pose;

    // ---- Game thread: writes the pose to the cameras ----

    // The two cameras that draw the scene, or nullptr.
    std::array<void*, 2> g_Transforms{};
    ULONGLONG g_LastRefresh = 0;

    void FindCameras()
    {
        const auto now = GetTickCount64();
        if (now - g_LastRefresh <= kCameraRefreshInterval) return;
        g_LastRefresh = now;
        g_Transforms = {};
        Guarded([]
        {
            using enum Game::Target;
            const auto current = Game::As<void* (*)()>(CameraCurrent)();
            const auto cameras = Game::As<Il2Cpp::Array<void*>* (*)()>(AllCameras)();
            if (!current || !cameras) return;
            size_t found = 0;
            for (size_t i = 0; i < cameras->length && found < g_Transforms.size(); ++i)
            {
                const auto camera = cameras->items[i];
                if (!camera || camera == current) continue;
                const auto transform = Game::As<void* (*)(void*)>(ComponentTransform)(camera);
                if (transform && transform != g_Transforms[0]) g_Transforms[found++] = transform;
            }
        });
    }

    Rotation ToRotation(float yaw, float pitch)
    {
        const float y = yaw * kRadiansPerDegree / 2, x = pitch * kRadiansPerDegree / 2;
        return {std::cos(y) * std::sin(x), std::sin(y) * std::cos(x), -std::sin(y) * std::sin(x),
                std::cos(y) * std::cos(x)};
    }

    // ---- Input thread and window procedure ----

    enum class KeyState { Up, Forwarded, Suppressed };

    std::array<KeyState, 256> g_Keys{}; // used by the input thread only
    WNDPROC g_GameWindowProc = nullptr;

    bool IsFlying()
    {
        return g_Active.load(std::memory_order_relaxed) && !g_Locked.load(std::memory_order_relaxed);
    }

    // While flying, the game receives no key presses except the two that control this feature.
    bool IsFlightKey(DWORD key)
    {
        const auto& settings = Config::Get();
        return IsFlying() && key != static_cast<DWORD>(settings.FreeCamKey) &&
            key != static_cast<DWORD>(settings.FreeCamLockKey);
    }

    LRESULT CALLBACK OnKey(int code, WPARAM message, LPARAM parameter)
    {
        const auto& event = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(parameter);
        if (code == HC_ACTION && event.vkCode < g_Keys.size())
        {
            auto& state = g_Keys[event.vkCode];
            const bool released = (event.flags & LLKHF_UP) != 0;
            // Repeats and the release are treated like the first press.
            if (!released && state == KeyState::Up)
                state = IsFlightKey(event.vkCode) && GameWindow::IsForeground()
                            ? KeyState::Suppressed
                            : KeyState::Forwarded;
            const bool suppress = state == KeyState::Suppressed;
            if (released) state = KeyState::Up;
            if (suppress) return 1;
        }
        return CallNextHookEx(nullptr, code, message, parameter);
    }

    // A suppressed key does not reach the key state of Windows.
    bool IsHeld(int key) { return g_Keys[key] == KeyState::Suppressed || Keyboard::IsDown(key); }

    // Returns true if the input belongs to the flight and must not reach the game.
    bool TakeRawInput(HRAWINPUT handle)
    {
        RAWINPUT input;
        UINT size = sizeof(input);
        if (GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1))
            return false;
        if (input.header.dwType == RIM_TYPEKEYBOARD)
            return !(input.data.keyboard.Flags & RI_KEY_BREAK) && IsFlightKey(input.data.keyboard.VKey);
        if (input.header.dwType != RIM_TYPEMOUSE || input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) return false;
        g_MouseX.fetch_add(input.data.mouse.lLastX);
        g_MouseY.fetch_add(input.data.mouse.lLastY);
        return true;
    }

    // Key releases always pass: a key that was held when the flight began would otherwise stay down for the game.
    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wide, LPARAM parameter)
    {
        if (IsFlying())
        {
            switch (message)
            {
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
                if (IsFlightKey(static_cast<DWORD>(wide))) return 0;
                break;
            case WM_INPUT:
                if (TakeRawInput(reinterpret_cast<HRAWINPUT>(parameter)))
                    return DefWindowProcW(window, message, wide, parameter); // releases the input
                break;
            }
        }
        return CallWindowProcW(g_GameWindowProc, window, message, wide, parameter);
    }

    bool ConnectWindow(HWND window)
    {
        g_GameWindowProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
        if (!g_GameWindowProc ||
            !SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc)))
        {
            Report::Log("[RUNTIME] FreeCamera: window connection failed, error " + std::to_string(GetLastError()));
            return false;
        }
        // Generic desktop page: mouse and keyboard, only while the window has the focus.
        const RAWINPUTDEVICE devices[] = {{0x01, 0x02, 0, window}, {0x01, 0x06, 0, window}};
        if (!RegisterRawInputDevices(devices, 2, sizeof(RAWINPUTDEVICE)))
        {
            Report::Log("[RUNTIME] FreeCamera: raw input failed, error " + std::to_string(GetLastError()));
            return false;
        }
        return true;
    }

    void SetFlight(bool active, bool locked)
    {
        static bool cursorHidden = false; // ShowCursor counts its calls
        if (active && !g_Active.load())
        {
            std::lock_guard lock(g_Pose.mutex);
            g_Pose.hasPosition = false;
        }
        g_MouseX.store(0);
        g_MouseY.store(0);
        g_Locked.store(locked);
        g_Active.store(active);
        const bool hide = active && !locked;
        if (hide != cursorHidden) ShowCursor(!hide);
        cursorHidden = hide;
    }

    void Move(float seconds)
    {
        const auto& settings = Config::Get();
        std::lock_guard lock(g_Pose.mutex);
        g_Pose.yaw += static_cast<float>(g_MouseX.exchange(0)) * settings.FreeCamMouseSensitivity;
        g_Pose.pitch = std::clamp(
            g_Pose.pitch + static_cast<float>(g_MouseY.exchange(0)) * settings.FreeCamMouseSensitivity, -89.0f, 89.0f);

        const bool sprint = IsHeld(VK_LSHIFT) || IsHeld(VK_RSHIFT);
        const float step = settings.FreeCamMoveSpeed * (sprint ? settings.FreeCamSprintMult : 1.0f) * seconds;
        const auto direction = [step](bool positive, bool negative)
        {
            return step * (static_cast<float>(positive) - static_cast<float>(negative));
        };
        const float forward = direction(IsHeld('W'), IsHeld('S'));
        const float right = direction(IsHeld('D'), IsHeld('A'));
        const float up = direction(IsHeld(VK_SPACE), IsHeld(VK_LCONTROL) || IsHeld(VK_RCONTROL));

        const float yaw = g_Pose.yaw * kRadiansPerDegree, pitch = g_Pose.pitch * kRadiansPerDegree;
        g_Pose.position.x += forward * std::sin(yaw) * std::cos(pitch) + right * std::cos(yaw);
        g_Pose.position.y += up - forward * std::sin(pitch);
        g_Pose.position.z += forward * std::cos(yaw) * std::cos(pitch) - right * std::sin(yaw);
    }

    void HandleKeys()
    {
        static Keyboard::Hotkey toggle, lock;
        const auto& settings = Config::Get();
        const bool focused = GameWindow::IsForeground();
        if (toggle.Pressed(settings.FreeCamKey, focused)) SetFlight(!g_Active.load(), false);
        if (lock.Pressed(settings.FreeCamLockKey, focused) && g_Active.load()) SetFlight(true, !g_Locked.load());
    }

    // Runs while the option is on. The keyboard hook exists only during that time and
    // needs a thread with a message loop.
    void RunInput()
    {
        for (int key = 0; key < static_cast<int>(g_Keys.size()); ++key)
            g_Keys[key] = Keyboard::IsDown(key) ? KeyState::Forwarded : KeyState::Up;
        const HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, OnKey, GetModuleHandleW(nullptr), 0);
        if (!hook)
            Report::Log("[RUNTIME] FreeCamera: keyboard hook failed, error " + std::to_string(GetLastError()));

        using Clock = std::chrono::steady_clock;
        auto previous = Clock::now();
        while (Config::Get().EnableFreeCam)
        {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
            MSG message;
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);

            const auto now = Clock::now();
            const float seconds = (std::min)(std::chrono::duration<float>(now - previous).count(), 0.1f);
            previous = now;
            HandleKeys();
            if (IsFlying() && GameWindow::IsForeground()) Move(seconds);
        }
        SetFlight(false, false);
        if (hook) UnhookWindowsHookEx(hook);
    }

    DWORD WINAPI InputThread(void*)
    {
        HWND window;
        while (!(window = GameWindow::Find())) Sleep(500);
        Sleep(kInputSetupDelay);

        while (!Config::Get().EnableFreeCam) Sleep(100);
        if (!ConnectWindow(window)) return 0;
        while (true)
        {
            RunInput();
            while (!Config::Get().EnableFreeCam) Sleep(100);
        }
    }
}

bool FreeCamera::IsActive() { return g_Active.load(std::memory_order_relaxed); }

void FreeCamera::Release()
{
    g_Transforms = {};
    g_LastRefresh = 0;
}

void FreeCamera::Tick()
{
    using enum Game::Target;
    FindCameras();
    if (!g_Transforms[0]) return;

    std::lock_guard lock(g_Pose.mutex);
    if (!g_Pose.hasPosition)
    {
        g_Pose.hasPosition = Guarded([]
        {
            Game::As<void (*)(Vector*, void*)>(GetPosition)(&g_Pose.position, g_Transforms[0]);
        });
        if (!g_Pose.hasPosition) return;
    }
    Vector position = g_Pose.position;
    Rotation rotation = ToRotation(g_Pose.yaw, g_Pose.pitch);
    for (const auto transform : g_Transforms)
        if (transform)
            Guarded([&]
            {
                Game::As<void (*)(void*, Vector*)>(SetPosition)(transform, &position);
                Game::As<void (*)(void*, Rotation*)>(SetRotation)(transform, &rotation);
            });
}

void FreeCamera::Install()
{
    if (const HANDLE thread = CreateThread(nullptr, 0, InputThread, nullptr, 0, nullptr)) CloseHandle(thread);
    else Report::Fail("FreeCamera input thread failed, error " + std::to_string(GetLastError()));
}
