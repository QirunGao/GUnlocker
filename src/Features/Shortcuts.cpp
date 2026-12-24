/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Core/Input.h"
#include "../Core/Report.h"
#include "../Game/GameModule.h"
#include "../Game/Unity.h"
#include <algorithm>
#include <cstring>

namespace
{
    constexpr const char* kCraftPage = "SynthesisPage";
    constexpr const char* kPages[] = {kCraftPage, "CookingPage", "ExplorationPage"};
    constexpr ULONGLONG kOpeningTimeout = 5000;
    constexpr ULONGLONG kPageCheckInterval = 50;

    void (*g_ShowPage)(void*) = nullptr;
    void (*g_OpenCraftEntry)(void*) = nullptr;
    bool g_OpeningCookPage = false;

    void OpenCraftPage()
    {
        Report::Debug("[Hotkey] Opening the crafting page");
        Guarded([]
        {
            using OpenPage = bool (*)(Il2Cpp::String*, void*, void*, void*, void*);
            if (const auto name = Game::NewString(kCraftPage))
                Game::As<OpenPage>(Game::Target::CraftPartner)(name, nullptr, nullptr, nullptr, nullptr);
        });
    }

    // The game opens the page only for a cooking pot. Its handler has a branch without one,
    // which is entered by replacing the check for the pot during this call.
    void OpenCookPage()
    {
        Report::Debug("[Hotkey] Opening the cooking page");
        using enum Game::Target;
        const auto check = Game::Address(CookEntity);
        const auto& skipPot = Game::Fields().cooking.skipPotCode;
        constexpr size_t kPatchSize = 9;

        uint8_t original[kPatchSize];
        std::memcpy(original, check, sizeof(original));
        // The code of the module, then "jmp CookPage" and a nop.
        uint8_t patch[kPatchSize] = {
            static_cast<uint8_t>(skipPot[0]), static_cast<uint8_t>(skipPot[1]), static_cast<uint8_t>(skipPot[2]),
            0xE9, 0, 0, 0, 0, 0x90
        };
        const auto distance = static_cast<int32_t>(Game::Address(CookPage) - (check + 8));
        std::memcpy(patch + 4, &distance, sizeof(distance));

        if (!Hook::WriteCode(check, patch))
        {
            Report::Log("[RUNTIME] The cooking page could not be opened: code is not writable");
            return;
        }
        g_OpeningCookPage = true;
        Guarded([] { Game::As<bool (*)(void*, void*)>(CookHandler)(nullptr, nullptr); });
        g_OpeningCookPage = false;
        if (!Hook::WriteCode(check, original))
            Report::Log("[RUNTIME] The cooking code could not be restored");
    }

    void OpenExpeditionPage()
    {
        Report::Debug("[Hotkey] Opening the expedition page");
        // Without an identifier the game selects the default page.
        Guarded([] { Game::As<bool (*)(void*, void*)>(Game::Target::Expedition)(nullptr, nullptr); });
    }

    // Gives the cooking page the fire values that normally come from the pot.
    void HookShowPage(void* page)
    {
        if (g_OpeningCookPage)
        {
            g_OpeningCookPage = false;
            Guarded([&]
            {
                using enum Game::Target;
                const auto& fields = Game::Fields().cooking;
                const auto context = Game::Field<void*>(page, fields.pageContext);
                const auto fire = context ? Game::Field<void*>(context, fields.contextFire) : nullptr;
                if (!fire) return;
                const auto state = Game::Read<uint32_t>(Game::Address(CookFire) + fields.fireStateOperand);
                const auto parameter = Game::Read<uint32_t>(Game::Address(CookFireParam) + fields.fireParamOperand);
                Game::Field<float>(fire, state) = 1.0f;
                Game::Field<float>(fire, parameter) = 1.0f;
            });
        }
        g_ShowPage(page);
    }

    void HookOpenCraftEntry(void* self)
    {
        if (Config::Get().RedirectCraft) OpenCraftPage();
        else g_OpenCraftEntry(self);
    }

    bool CanOpenPage()
    {
        // The check of the game refuses some domains where the pages work.
        if (DomainMap::IsInStableDomain()) return true;
        bool allowed = false;
        Guarded([&] { allowed = Game::As<bool (*)()>(Game::Target::CheckCanEnter)(); });
        return allowed;
    }
}

void Shortcuts::Tick()
{
    static Keyboard::Hotkey craft, cook, expedition;
    static ULONGLONG requested = 0; // nonzero while a requested page has not appeared yet
    static ULONGLONG checked = 0;

    const auto& settings = Config::Get();
    const bool focused = GameWindow::IsForeground();
    // Update every key, also if an earlier one is pressed.
    const bool craftPressed = craft.Pressed(settings.CraftKey, settings.RedirectCraft && focused);
    const bool cookPressed = cook.Pressed(settings.AutoCookKey, settings.AutoCook && focused);
    const bool expeditionPressed = expedition.Pressed(settings.AutoExpeditionKey, settings.AutoExpedition && focused);
    const bool pressed = craftPressed || cookPressed || expeditionPressed;

    const auto now = GetTickCount64();
    if (!pressed && (requested == 0 || now - checked < kPageCheckInterval)) return;
    checked = now;
    const bool pageOpen = std::ranges::any_of(kPages, Unity::IsObjectActive);
    if (pageOpen || now - requested >= kOpeningTimeout) requested = 0;
    if (!pressed || pageOpen || requested != 0 || !CanOpenPage()) return;

    requested = now;
    if (craftPressed) OpenCraftPage();
    else if (cookPressed) OpenCookPage();
    else OpenExpeditionPage();
}

// Lets the crafting entry open the page everywhere by answering its map check with "no".
void Shortcuts::UpdateCraftRedirect()
{
    static constexpr uint8_t kReturnFalse[] = {0xB8, 0, 0, 0, 0}; // mov eax, 0
    static uint8_t original[sizeof(kReturnFalse)];
    static bool redirected = false;

    const bool wanted = Config::Get().RedirectCraft;
    if (redirected == wanted) return;
    const auto call = Game::Address(Game::Target::CheckCanOpenMap);
    if (wanted) std::memcpy(original, call, sizeof(original));
    if (Hook::WriteCode(call, wanted ? kReturnFalse : original)) redirected = wanted;
    else Report::Log("[RUNTIME] The crafting redirect could not be changed: code is not writable");
}

void Shortcuts::Install()
{
    using enum Game::Target;
    if (!Game::RequireCall(Game::Address(CookSubmit) + Game::Fields().cooking.submitCall, ShowPage) ||
        !Game::RequireCall(Game::Address(ExpeditionSubmit) + Game::Fields().expedition.submitCall, ShowPage))
        return;
    Hook::Install(ShowPage, HookShowPage, g_ShowPage);
    Hook::Install(CraftEntry, HookOpenCraftEntry, g_OpenCraftEntry);
}
