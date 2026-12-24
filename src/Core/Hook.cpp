/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "Hook.h"
#include "Report.h"
#include "../Game/GameModule.h"
#include "../MinHook/MinHook.h"
#include <bitset>
#include <cstring>

namespace
{
    std::bitset<Game::TargetCount> g_Installed;

    bool Check(MH_STATUS status, const std::string& action)
    {
        if (status == MH_OK) return true;
        Report::Fail(action + " failed: " + MH_StatusToString(status));
        return false;
    }
}

bool Hook::Initialize() { return Check(MH_Initialize(), "MinHook initialization"); }

bool Hook::Create(Game::Target target, void* detour, void** original)
{
    const std::string name = Game::Name(target);
    if (!Check(MH_CreateHook(Game::Address(target), detour, original), "Hook " + name)) return false;
    g_Installed.set(static_cast<size_t>(target));
    return true;
}

bool Hook::CreateForExport(const wchar_t* library, const char* function, void* detour, void** original)
{
    return Check(MH_CreateHookApi(library, function, detour, original), std::string("Hook ") + function);
}

bool Hook::EnableAll() { return Check(MH_EnableHook(MH_ALL_HOOKS), "Enabling hooks"); }

bool Hook::IsInstalled(Game::Target target) { return g_Installed.test(static_cast<size_t>(target)); }

bool Hook::WriteCode(uint8_t* address, std::span<const uint8_t> bytes)
{
    DWORD protection = 0;
    if (!VirtualProtect(address, bytes.size(), PAGE_EXECUTE_READWRITE, &protection)) return false;
    std::memcpy(address, bytes.data(), bytes.size());
    FlushInstructionCache(GetCurrentProcess(), address, bytes.size());
    VirtualProtect(address, bytes.size(), protection, &protection);
    return true;
}
