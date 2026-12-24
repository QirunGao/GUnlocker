/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"

namespace
{
    using Switcher = Game::Layout::Cloud::Switcher;
    using Use = void (*)(void*, bool);

    Use g_Use = nullptr;
    Use g_UseByHeight = nullptr;
    FaultLimit g_Faults("VolumetricCloud");

    bool IsAlive(void* self, uint32_t field)
    {
        const auto object = Game::Field<void*>(self, field);
        return object && Game::Field<void*>(object, Game::Fields().cachedNativePointer);
    }

    // True for a cloud that is reserved for the PS5 and has everything it needs for drawing.
    bool IsUsablePs5Cloud(void* self, const Switcher& fields)
    {
        return Game::Field<bool>(self, fields.ps5Only) && IsAlive(self, fields.commandRenderer) &&
            (IsAlive(self, fields.sampler) || (fields.secondSampler && IsAlive(self, fields.secondSampler)));
    }

    bool ShouldUse(void* self, bool use, const Switcher& fields)
    {
        if (use || !Config::Get().EnableVolumetricCloud || g_Faults.Reached()) return use;
        if (!Guarded([&] { use = IsUsablePs5Cloud(self, fields); })) g_Faults.Add();
        return use;
    }

    void HookUse(void* self, bool use) { g_Use(self, ShouldUse(self, use, Game::Fields().cloud.normal)); }

    void HookUseByHeight(void* self, bool use)
    {
        g_UseByHeight(self, ShouldUse(self, use, Game::Fields().cloud.byHeight));
    }
}

void VolumetricCloud::Install()
{
    Hook::Install(Game::Target::CloudUse, HookUse, g_Use);
    Hook::Install(Game::Target::CloudUseByHeight, HookUseByHeight, g_UseByHeight);
}
