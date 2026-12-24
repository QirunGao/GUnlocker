/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Report.h"
#include "../Core/Guard.h"
#include "../Game/GameModule.h"
#include "../Game/Unity.h"
#include <iterator>

namespace
{
    constexpr ULONGLONG kSummonCooldown = 3000;
    constexpr const char* kPaimonPaths[] = {
        "/EntityRoot/OtherGadgetRoot/NPC_Guide_Paimon(Clone)",
        "/EntityRoot/OtherGadgetRoot/NPC_Guide_Paimon_Dive(Clone)",
        "/EntityRoot/OtherGadgetRoot/Beyd_NPC_Kanban_Paimon(Clone)",
    };

    // Set by the game when a hotfix replaces one of the two functions used here.
    const uint8_t* g_Hotfixes[2] = {};
    // Kept because the game cannot find an object by path while it is inactive.
    void* g_Paimons[std::size(kPaimonPaths)] = {};
    bool g_Found = false;

    bool FindPaimons()
    {
        for (size_t i = 0; i < std::size(kPaimonPaths); ++i)
            if (!(g_Paimons[i] = Unity::FindObject(kPaimonPaths[i]))) return false;
        return true;
    }
}

void PaimonFollow::Install()
{
    using enum Game::Target;
    if (!Game::RequireCall(Game::Address(PaimonHideCall), HideOtherPaimon)) return;
    g_Hotfixes[0] = Game::Relative(Game::Address(PaimonSummonGate), 2, 7);
    g_Hotfixes[1] = Game::Relative(Game::Address(HideOtherPaimon) + Game::Fields().paimon.hideGateCheck, 2, 7);
}

void PaimonFollow::Tick()
{
    if (!Config::Get().EnablePaimonFollow) return;
    if (*g_Hotfixes[0] || *g_Hotfixes[1])
    {
        static bool logged = false;
        if (!logged) Report::Log("[RUNTIME] PaimonFollow inactive: the game replaced its functions");
        logged = true;
        return;
    }

    if (!g_Found && !(g_Found = FindPaimons())) return;
    for (const auto paimon : g_Paimons)
    {
        bool active = false;
        g_Found = Unity::GetActive(paimon, active);
        if (!g_Found || active) return;
    }

    static ULONGLONG lastSummon = 0;
    const auto now = GetTickCount64();
    if (lastSummon != 0 && now - lastSummon < kSummonCooldown) return;
    lastSummon = now;
    Guarded([] { Game::As<void (*)(void*, void*, bool)>(Game::Target::AvatarPaimonAppear)(nullptr, nullptr, true); });
}
