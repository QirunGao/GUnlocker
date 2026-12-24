/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include "../Game/InputMode.h"
#include <bit>
#include <cmath>

namespace
{
    // A two-dimensional mouse movement, passed in one register.
    struct Movement
    {
        float x, y;
    };

    void (*g_BlenderTick)(void*, float) = nullptr;
    void (*g_ViewInput)(void*, uint64_t, bool, bool, void*) = nullptr;
    void (*g_ViewDispatch)(void*, uint64_t, void*) = nullptr;
    thread_local bool g_KeepSmallMovement = false;

    // Values that the game code itself uses, read from its verified instructions.
    struct
    {
        uint32_t active, binding, event; // fields of the view-input object
        float minimumSquared, radians, timeBias;
        const uint8_t* hotfix;
    } g_Dispatch;

    float ReadConstant(uint8_t* instruction, size_t operand, size_t length)
    {
        return Game::Read<float>(Game::Relative(instruction, operand, length));
    }

    bool ResolveDispatch()
    {
        using enum Game::Target;
        const auto& code = Game::Fields().viewDispatch;
        const auto gate = Game::Address(DispatchGate);
        const auto convert = Game::Address(DispatchConvert);
        if (!Game::RequireCall(convert + code.horizontalCall, HorizontalSensitivity) ||
            !Game::RequireCall(convert + code.verticalCall, VerticalSensitivity) ||
            !Game::RequireCall(convert + code.horizontalDeltaCall, DeltaTime) ||
            !Game::RequireCall(convert + code.verticalDeltaCall, DeltaTime) ||
            !Game::RequireCall(convert + code.sendCall, SendEvent))
            return false;

        g_Dispatch = {
            .active = Game::Read<uint32_t>(gate + code.gateActiveOperand),
            .binding = Game::Read<uint32_t>(gate + code.gateBindingOperand),
            .event = Game::Read<uint32_t>(convert + code.eventOperand),
            .minimumSquared = ReadConstant(gate, code.gateMinimumOperand, 8),
            .radians = ReadConstant(convert + code.radiansLoad, 5, 9),
            .timeBias = ReadConstant(convert + code.timeBiasLoad, 5, 9),
            .hotfix = Game::Relative(Game::Address(ViewDispatch) + code.hotfixCheck, 2, 7),
        };
        return true;
    }

    void HookViewInput(void* self, uint64_t input, bool smooth, bool sensitivity, void* method)
    {
        const bool direct = Config::Get().DisableCameraSmooth && InputMode::IsKeyboardMouse();
        const ScopedValue keep(g_KeepSmallMovement, direct);
        g_ViewInput(self, input, smooth && !direct, sensitivity, method);
    }

    bool IsRejectedAsSmall(Movement movement)
    {
        return (movement.x != 0 || movement.y != 0) &&
            movement.x * movement.x + movement.y * movement.y < g_Dispatch.minimumSquared;
    }

    // The same conditions as in the game: no hotfix replaces the function and the binding is alive.
    bool CanDispatch(void* self)
    {
        bool result = false;
        Guarded([&]
        {
            const auto& fields = Game::Fields().viewInput;
            const auto binding = Game::Field<void*>(self, g_Dispatch.binding);
            result = !*g_Dispatch.hotfix && binding && Game::Field<void*>(binding, fields.bindingOwner) &&
                Game::Field<void*>(binding, fields.bindingTarget);
        });
        return result;
    }

    // Does what the game does for larger movements, with the same order of float operations.
    void DispatchSmallMovement(void* self, Movement movement)
    {
        using enum Game::Target;
        using Sensitivity = float (*)(void*, void*);
        const auto convert = [](float value, float sensitivity)
        {
            return -value * sensitivity * g_Dispatch.radians / (Game::As<float (*)()>(DeltaTime)() + g_Dispatch.timeBias);
        };
        Game::Field<uint8_t>(self, g_Dispatch.active) = 1;
        Game::Field<double>(self, g_Dispatch.event + 8) =
            convert(movement.x, Game::As<Sensitivity>(HorizontalSensitivity)(self, nullptr));
        Game::Field<double>(self, g_Dispatch.event + 16) =
            convert(movement.y, Game::As<Sensitivity>(VerticalSensitivity)(self, nullptr));
        Game::As<void (*)(void*, void*, void*)>(SendEvent)(
            self, &Game::Field<uint8_t>(self, g_Dispatch.event), nullptr);
    }

    void HookViewDispatch(void* self, uint64_t input, void* method)
    {
        const auto movement = std::bit_cast<Movement>(input);
        if (g_KeepSmallMovement && IsRejectedAsSmall(movement) && CanDispatch(self))
            DispatchSmallMovement(self, movement);
        else g_ViewDispatch(self, input, method);
    }

    // Marks the blend between two cameras as finished.
    void HookBlenderTick(void* self, float seconds)
    {
        if (Config::Get().DisableCameraBlend && seconds >= 0.0f)
            Guarded([&]
            {
                const auto& fields = Game::Fields().blender;
                const float duration = Game::Field<float>(self, fields.duration);
                if (std::isfinite(duration) && duration > 0.0f) Game::Field<float>(self, fields.elapsed) = duration;
            });
        g_BlenderTick(self, seconds);
    }
}

void CameraTweaks::Install()
{
    if (!ResolveDispatch()) return;
    Hook::Install(Game::Target::ViewDispatch, HookViewDispatch, g_ViewDispatch);
    Hook::Install(Game::Target::ViewInput, HookViewInput, g_ViewInput);
    Hook::Install(Game::Target::BlenderTick, HookBlenderTick, g_BlenderTick);
}
