/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"

namespace
{
    void (*g_SetJitter)(void*, bool) = nullptr;

    void HookSetJitter(void* camera, bool value)
    {
        g_SetJitter(camera, value || Config::Get().EnableTransparentJitter);
    }
}

void TransparentJitter::Install()
{
    using enum Game::Target;
    const auto call = Game::Address(TransparentJitterCall) + Game::Fields().transparentJitter.setterCall;
    if (Game::RequireCall(call, TransparentJitterSetter))
        Hook::Install(TransparentJitterSetter, HookSetJitter, g_SetJitter);
}
