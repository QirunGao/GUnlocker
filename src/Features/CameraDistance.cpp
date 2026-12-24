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
    constexpr size_t kLimitCount = Game::Layout::CameraDistance::LimitCount;
    constexpr float kNativeMaximum = 6.0f;

    void (*g_Collect)(void*, double, void*, void*, void*, void*) = nullptr;
    void (*g_InitializeRadius)(void*, double, void*, void*, void*) = nullptr;

    // Raises the distance limits of the follow camera during one native call. The config
    // object is never kept between calls, because the game can replace it.
    class RaisedLimits
    {
        void* config = nullptr;
        float previous[kLimitCount];

        void Raise(void* self, void* state)
        {
            const auto& fields = Game::Fields().cameraDistance;
            // Leaves other camera modes and scripted distance changes alone.
            const auto isRadiusMode = Game::As<bool (*)(const void*, int, void*)>(Game::Target::IsRadiusMode);
            if (Game::Field<int>(state, fields.stateMode) != 0 || Game::Field<int>(state, fields.stateBlend) != 0 ||
                !isRadiusMode(&Game::Field<uint8_t>(state, fields.stateRadiusMode), 0, nullptr))
                return;

            const auto global = Game::Field<void*>(self, fields.globalConfig);
            if (!global) return;
            const float minimum = Game::Field<float>(global, fields.minimumDistance);
            if (!(minimum > 0.0f && minimum < kNativeMaximum)) return;
            for (size_t i = 0; i < kLimitCount; ++i)
            {
                previous[i] = Game::Field<float>(global, fields.maximumFields[i]);
                if (!(previous[i] >= minimum && previous[i] <= 100.0f)) return;
            }
            config = global;
            for (const auto field : fields.maximumFields)
                Game::Field<float>(global, field) = Config::Get().CameraMaxDistance;
        }

    public:
        RaisedLimits(void* self, void* state)
        {
            if (!Config::Get().EnableCameraDistance || FreeCamera::IsActive() || Scene::IsCameraPageOpen()) return;
            Guarded([&] { Raise(self, state); });
        }

        ~RaisedLimits()
        {
            if (!config) return;
            const auto& fields = Game::Fields().cameraDistance;
            for (size_t i = 0; i < kLimitCount; ++i) Game::Field<float>(config, fields.maximumFields[i]) = previous[i];
        }

        RaisedLimits(const RaisedLimits&) = delete;
        RaisedLimits& operator=(const RaisedLimits&) = delete;
    };

    void HookCollect(void* self, double seconds, void* state, void* extra, void* context, void* method)
    {
        const RaisedLimits limits(self, state);
        g_Collect(self, seconds, state, extra, context, method);
    }

    void HookInitializeRadius(void* self, double seconds, void* state, void* extra, void* method)
    {
        const RaisedLimits limits(self, state);
        g_InitializeRadius(self, seconds, state, extra, method);
    }
}

void CameraDistance::Install()
{
    Hook::Install(Game::Target::DistanceCollect, HookCollect, g_Collect);
    Hook::Install(Game::Target::InitializeRadius, HookInitializeRadius, g_InitializeRadius);
}
