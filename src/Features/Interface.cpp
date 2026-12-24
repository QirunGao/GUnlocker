/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Core/Input.h"
#include "../Core/Text.h"
#include "../Game/Unity.h"
#include <span>

namespace
{
    constexpr const char* kUidWatermark = "/BetaWatermarkCanvas(Clone)/Panel/TxtUID";
    constexpr const char* kQuestBanner = "Canvas/Pages/InLevelMapPage/GrpMap/GrpPointTips/Layout/QuestBanner";
    constexpr const char* kProfileUid[] = {
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/UID",
    };
    constexpr const char* kProfileBirthday[] = {
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/BirthDay",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/BirthdaySlot",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/GrpBirthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpPlayerInfo/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpPlayerInfo/BirthdaySlot",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpBaseInfo/Birthday",
        "/Canvas/Pages/PlayerProfilePage/GrpProfile/Left/GrpBaseInfo/BirthdaySlot",
        "Birthday",
        "BirthDay",
        "BirthdaySlot",
        "Birthdate",
        "BirthDate",
        "GrpBirthday",
    };

    void (*g_SetupQuestBanner)(void*) = nullptr;
    void (*g_SetupProfile)(void*) = nullptr;

    // True at most once per interval.
    class Interval
    {
        ULONGLONG length, last = 0;

    public:
        explicit Interval(ULONGLONG milliseconds) : length(milliseconds) {}

        bool Elapsed()
        {
            const auto now = GetTickCount64();
            if (now - last < length) return false;
            last = now;
            return true;
        }
    };

    bool Hide(const char* path)
    {
        const auto object = Unity::FindObject(path);
        return object && Unity::SetActive(object, false);
    }

    // An element of the profile page that this feature hides and shows again.
    class ProfileElement
    {
        std::span<const char* const> paths; // reduced to the one that exists once it is known
        void* object = nullptr; // kept because hidden objects cannot be found by path
        bool hidden = false;

        void Find()
        {
            for (size_t i = 0; i < paths.size(); ++i)
            {
                const auto found = Unity::FindObject(paths[i]);
                if (!found) continue;
                object = found;
                paths = paths.subspan(i, 1);
                return;
            }
        }

    public:
        explicit ProfileElement(std::span<const char* const> paths) : paths(paths) {}

        void Apply(bool hide)
        {
            if (!hide && !hidden) return;
            Find();
            if (object && Unity::SetActive(object, !hide)) hidden = hide;
        }
    };

    void HookSetupProfile(void* page)
    {
        g_SetupProfile(page);
        Interface::ApplyProfile();
    }

    void HookSetupQuestBanner(void* page)
    {
        static Interval interval(500);
        static bool hidden = false;
        if (!Config::Get().HideQuestBanner) hidden = false;
        else if (interval.Elapsed()) hidden = Hide(kQuestBanner);
        if (!hidden) g_SetupQuestBanner(page);
    }
}

void Interface::UpdateTitle()
{
    static Interval interval(500);
    const auto& settings = Config::Get();
    if (!settings.EnableCustomTitle || !interval.Elapsed()) return;
    if (const HWND window = GameWindow::Find()) SetWindowTextW(window, ToWide(settings.CustomTitleText).c_str());
}

void Interface::HideUid()
{
    static Interval interval(2000);
    if (Config::Get().HideUID && interval.Elapsed()) Hide(kUidWatermark);
}

void Interface::ApplyProfile()
{
    static ProfileElement uid(kProfileUid), birthday(kProfileBirthday);
    const auto& settings = Config::Get();
    uid.Apply(settings.HideProfileUID);
    birthday.Apply(settings.HideProfileBirthday);
}

void Interface::Install()
{
    Hook::Install(Game::Target::QuestBanner, HookSetupQuestBanner, g_SetupQuestBanner);
    Hook::Install(Game::Target::SetupPlayerProfilePage, HookSetupProfile, g_SetupProfile);
}
