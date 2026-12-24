/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Core/Report.h"
#include "../Game/GameModule.h"
#include <intrin.h>

namespace
{
    constexpr int kDailyFight = 3; // dungeon type

    void (*g_SourceJump)(void*, uint32_t, void*) = nullptr;
    bool (*g_IsDungeonType)(int, void*) = nullptr;
    void* const* g_Modules = nullptr;
    void* g_DailyCaller = nullptr;
    thread_local bool g_InSourceJump = false;
    FaultLimit g_Faults("DomainMap");

    void* Child(void* object, uint32_t field) { return object ? Game::Field<void*>(object, field) : nullptr; }

    // True if a domain is fully loaded and no scene change is running.
    bool ReadStableDomain()
    {
        const auto& fields = Game::Fields().domainMap;
        const auto modules = *g_Modules;
        const auto scene = Child(Child(modules, fields.sceneSlot), fields.sceneRootToScene);
        const auto script = Child(scene, fields.sceneToScript);
        const auto transition = Child(Child(modules, fields.transitionSlot), fields.transitionRootToObject);
        const auto dungeon = Child(modules, fields.dungeonSlot);
        if (!script || !transition || !dungeon) return false;
        const auto id = Game::Field<uint32_t>(dungeon, fields.dungeonId);
        return Game::Field<int>(script, fields.scriptState) == 1 && Game::Field<int>(scene, fields.sceneState) == 4 &&
            Game::Field<int>(transition, fields.transitionState) == 10 && id != 0 &&
            id == Game::Field<uint32_t>(transition, fields.transitionDungeonId);
    }

    void HookSourceJump(void* self, uint32_t source, void* method)
    {
        const ScopedValue jump(g_InSourceJump, Config::Get().EnableDomainMap && source != 0);
        g_SourceJump(self, source, method);
    }

    // The jump guard refuses to open the map in a daily-fight domain. Only its own question
    // is answered with no; every other caller gets the real type.
    bool HookIsDungeonType(int type, void* method)
    {
        const auto caller = _ReturnAddress();
        const bool matches = g_IsDungeonType(type, method);
        if (!matches || type != kDailyFight || !g_InSourceJump || caller != g_DailyCaller || g_Faults.Reached())
            return matches;
        bool stable = false;
        if (!Guarded([&] { stable = ReadStableDomain(); })) g_Faults.Add();
        return !stable;
    }
}

bool DomainMap::IsInStableDomain()
{
    bool stable = false;
    Guarded([&] { stable = ReadStableDomain(); });
    return stable;
}

void DomainMap::Install()
{
    using enum Game::Target;
    const auto& code = Game::Fields().domainMap;
    const auto dailyCall = Game::Address(DailyFightCall) + code.dailyTypeCall;
    if (!Game::RequireCall(Game::Address(GuardCall), SourceGuard) || !Game::RequireCall(dailyCall, DungeonTypeCheck))
        return;
    const auto modules = Game::Relative(Game::Address(DungeonTypeCheck) + code.typeModulesLoad, 3, 7);
    if (modules != Game::Relative(Game::Address(SourceGuard) + code.guardModulesLoad, 3, 7))
    {
        Report::Fail("DomainMap: module table mismatch");
        return;
    }
    g_Modules = reinterpret_cast<void* const*>(modules);
    g_DailyCaller = dailyCall + 5; // the return address of the call
    Hook::Install(SourceEntry, HookSourceJump, g_SourceJump);
    Hook::Install(DungeonTypeCheck, HookIsDungeonType, g_IsDungeonType);
}
