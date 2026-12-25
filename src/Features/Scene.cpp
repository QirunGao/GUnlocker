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
#include <algorithm>
#include <cstring>
#include <string_view>

namespace
{
    constexpr size_t kMaximumFogSettings = 1024;
    constexpr std::wstring_view kGrassAreas[] = {
        L"Area_Ndkl_", L"Area_Nt_", L"Area_Fd_", L"Area_Xm_", L"Area_Ly_", L"Stages_M", L"BigWorld_",
    };

    struct Page
    {
        std::wstring_view name;
        void* object = nullptr; // while open
    };

    Page g_CameraPages[] = {{L"InLevelMapPage"}, {L"InLevelGachaPage"}};

    void (*g_SetActive)(void*, bool) = nullptr;
    int64_t (*g_DisplayFog)(void*, const void*) = nullptr;
    void (*g_SetCharacterOpacity)(void*, float, void*) = nullptr;
    bool (*g_MoveEventCamera)(void*, void*) = nullptr;

    std::wstring_view GetName(void* object)
    {
        std::wstring_view name;
        Guarded([&]
        {
            const auto text = Game::As<Il2Cpp::String* (*)(void*)>(Game::Target::GetName)(object);
            if (text) name = {text->chars, static_cast<size_t>(text->length)};
        });
        return name;
    }

    bool IsGrass(std::wstring_view name, bool any)
    {
        const auto contains = [name](std::wstring_view part) { return name.find(part) != std::wstring_view::npos; };
        if (any) return contains(L"Grass") && !contains(L"Eff") && !contains(L"Monster");
        return contains(L"_Grass_") && std::ranges::any_of(kGrassAreas, contains);
    }

    void HookSetActive(void* object, bool active)
    {
        std::wstring_view name;
        if (active)
        {
            name = GetName(object);
            const auto& settings = Config::Get();
            if (settings.HideGrass && IsGrass(name, settings.HideGrassIndiscriminate)) return;
        }
        // Compared before the call, which may release the name.
        Page* opened = nullptr;
        for (auto& page : g_CameraPages)
            if (active && name == page.name) opened = &page;

        g_SetActive(object, active);

        if (opened) opened->object = object;
        if (active || !object) return;
        for (auto& page : g_CameraPages)
            if (page.object == object) page.object = nullptr;
    }

    int64_t HookDisplayFog(void* target, const void* settings)
    {
        if (!Config::Get().DisableFog || !settings) return g_DisplayFog(target, settings);
        alignas(16) uint8_t copy[kMaximumFogSettings];
        std::memcpy(copy, settings, Game::Fields().fog.settingsSize);
        copy[0] = 0; // enabled
        return g_DisplayFog(target, copy);
    }

    void HookSetCharacterOpacity(void* self, float opacity, void* method)
    {
        g_SetCharacterOpacity(self, Config::Get().DisableCharFade ? 1.0f : opacity, method);
    }

    bool HookMoveEventCamera(void* self, void* event)
    {
        return Config::Get().DisableCameraMove || g_MoveEventCamera(self, event);
    }
}

bool Scene::IsCameraPageOpen()
{
    return std::ranges::any_of(g_CameraPages, [](const Page& page) { return page.object != nullptr; });
}

void Scene::Install()
{
    if (Game::Fields().fog.settingsSize > kMaximumFogSettings)
    {
        Report::Fail("Scene: the fog settings are too large");
        return;
    }
    Hook::Install(Game::Target::SetActive, HookSetActive, g_SetActive);
    Hook::Install(Game::Target::DisplayFog, HookDisplayFog, g_DisplayFog);
    Hook::Install(Game::Target::PlayerPerspective, HookSetCharacterOpacity, g_SetCharacterOpacity);
    Hook::Install(Game::Target::EventCamera, HookMoveEventCamera, g_MoveEventCamera);
}
