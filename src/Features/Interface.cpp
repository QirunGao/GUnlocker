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

namespace
{
    constexpr const char* kUidWatermark = "/BetaWatermarkCanvas(Clone)/Panel/TxtUID";
    constexpr const char* kQuestBanner = "Canvas/Pages/InLevelMapPage/GrpMap/GrpPointTips/Layout/QuestBanner";
    constexpr const char* kProfileUid = "/Canvas/Pages/PlayerProfilePage/GrpProfile/Right/GrpPlayerCard/UID";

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

    // An element that a feature hides and shows again.
    class HideableElement
    {
        const char* path;
        void* object = nullptr; // kept because hidden objects cannot be found by path
        bool hidden = false;

    public:
        explicit HideableElement(const char* path) : path(path) {}

        void Apply(bool hide)
        {
            if (!hide && !hidden) return;
            const auto visible = Unity::FindObject(path); // nullptr while it is hidden or does not exist
            if (hide)
            {
                if (!visible) return;
                object = visible;
                hidden = Unity::SetActive(object, false);
                return;
            }
            // The game may have replaced the hidden object by a visible one.
            if (!visible) Unity::SetActive(object, true);
            hidden = false;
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

void Interface::UpdateUid()
{
    static Interval interval(2000);
    static HideableElement watermark(kUidWatermark);
    if (interval.Elapsed()) watermark.Apply(Config::Get().HideUID);
}

void Interface::ApplyProfile()
{
    static HideableElement uid(kProfileUid);
    uid.Apply(Config::Get().HideProfileUID);
}

void Interface::Install()
{
    Hook::Install(Game::Target::QuestBanner, HookSetupQuestBanner, g_SetupQuestBanner);
    Hook::Install(Game::Target::SetupPlayerProfilePage, HookSetupProfile, g_SetupProfile);
}
