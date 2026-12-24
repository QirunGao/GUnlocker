/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include <cstring>

namespace
{
    void (*g_UpdateInnerTarget)(void*, void*) = nullptr;

    void HookUpdateInnerTarget(void* self, void* method)
    {
        const auto& settings = Config::Get();
        if (settings.LowRenderScale)
        {
            const auto& fields = Game::Fields().renderScale;
            Game::Field<float>(self, fields.scale) = settings.RenderScaleValue;
            // Without fixed sizes the game derives them from the scale.
            std::memset(&Game::Field<uint8_t>(self, fields.targetSizes), 0, 4 * sizeof(int32_t));
        }
        g_UpdateInnerTarget(self, method);
    }
}

void RenderScale::Install()
{
    if (Config::Get().LowRenderScale)
        Hook::Install(Game::Target::UpdateInnerTarget, HookUpdateInnerTarget, g_UpdateInnerTarget);
}
