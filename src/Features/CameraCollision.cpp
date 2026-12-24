/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "CameraOffset.h"
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include <cmath>

namespace
{
    using CameraOffset::Vector;

    // The camera protector of the game: keeps the camera out of walls and ground.
    void (*g_Tick)(void*, double, void*, void*, void*, void*, void*) = nullptr;

    void Shift(Vector& position, const Vector& offset)
    {
        position = {position.x + offset.x, position.y + offset.y, position.z + offset.z};
    }

    bool IsFinite(const Vector& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

    // Moves the desired camera position and the point it looks at together, so angles and
    // distance stay as the game set them. The protector then resolves collisions itself.
    void ApplyOffset(void* input, void* output, double seconds)
    {
        const auto& fields = Game::Fields().cameraCollision;
        const double fov = Game::Field<double>(output, 0);
        if (!(fov > 30.0) || !std::isfinite(fov) || Game::Field<uint8_t>(input, fields.eventTarget) != 0)
        {
            CameraOffset::Suspend(); // aiming or a scripted camera
            return;
        }
        // Checked here too, so the offset returns without waiting for the next FOV update.
        CameraOffset::UpdateEligibility();
        Vector offset;
        if (!CameraOffset::Advance(seconds, Game::Field<CameraOffset::Rotation>(output, fields.orientation), offset))
            return;

        auto desired = Game::Field<Vector>(input, fields.desiredPosition);
        auto position = Game::Field<Vector>(output, fields.position);
        auto lookAt = Game::Field<Vector>(output, fields.lookAt);
        Shift(desired, offset);
        Shift(position, offset);
        Shift(lookAt, offset);
        if (!IsFinite(desired) || !IsFinite(position) || !IsFinite(lookAt)) return;
        Game::Field<Vector>(input, fields.desiredPosition) = desired;
        Game::Field<Vector>(output, fields.position) = position;
        Game::Field<Vector>(output, fields.lookAt) = lookAt;
    }

    // Returns the flag that skips the protection if it has to be set for this call.
    uint8_t* Prepare(void* input, void* output, double seconds)
    {
        const bool skipProtection = Config::Get().DisableCameraCollision;
        const bool offset = CameraOffset::HasPending();
        if (!skipProtection && !offset) return nullptr;

        const auto& fields = Game::Fields().cameraCollision;
        // Mode 0 is the follow camera, including combat, climbing and flying.
        if (!input || !output || FreeCamera::IsActive() || Scene::IsCameraPageOpen() ||
            Game::Field<int>(input, fields.cameraMode) != 0)
        {
            CameraOffset::Suspend();
            return nullptr;
        }
        if (offset) ApplyOffset(input, output, seconds);
        return skipProtection ? &Game::Field<uint8_t>(input, fields.skipProtection) : nullptr;
    }

    void HookTick(void* self, double seconds, void* input, void* output, void* extra, void* context, void* method)
    {
        uint8_t* skip = nullptr;
        Guarded([&] { skip = Prepare(input, output, seconds); });
        if (!skip) return g_Tick(self, seconds, input, output, extra, context, method);

        const ScopedValue<uint8_t> skipped(*skip, 1);
        g_Tick(self, seconds, input, output, extra, context, method);
    }
}

void CameraCollision::Install() { Hook::Install(Game::Target::CollisionTick, HookTick, g_Tick); }
