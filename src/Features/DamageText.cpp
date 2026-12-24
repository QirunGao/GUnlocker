/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Hook.h"
#include "../Game/GameModule.h"
#include <Windows.h>
#include <iterator>

namespace
{
    struct Color
    {
        float r, g, b, a;
    };

    constexpr Color kPalette[] = {
        {0.2f, 0.9f, 0.1f, 1.0f},
        {1.0f, 0.3f, 0.3f, 1.0f},
        {0.3f, 0.5f, 1.0f, 1.0f},
        {1.0f, 0.85f, 0.1f, 1.0f},
        {0.8f, 0.2f, 1.0f, 1.0f},
        {0.0f, 1.0f, 1.0f, 1.0f},
        {1.0f, 0.5f, 0.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f},
    };
    constexpr int kFixedColor = 1;
    constexpr ULONGLONG kMillisecondsPerColor = 2000;

    using ShowText = void (*)(void*, int, int, int, float, void*, void*, void*, int, bool, float, bool, bool, float,
                              void*);
    ShowText g_ShowText = nullptr;

    void HookShowText(void* self, int a, int b, int c, float d, void* text, void* e, void* f, int g, bool h, float i,
                      bool j, bool k, float l, void* method)
    {
        if (!Config::Get().DisableDamageText) g_ShowText(self, a, b, c, d, text, e, f, g, h, i, j, k, l, method);
    }

    const Color& CurrentColor(const Settings& settings)
    {
        const auto index = settings.RainbowDamageMode == kFixedColor
                               ? static_cast<ULONGLONG>(settings.RainbowFixedColorIdx)
                               : GetTickCount64() / kMillisecondsPerColor;
        return kPalette[index % std::size(kPalette)];
    }

    // The game has several functions that select a color. All return it through their first argument.
    template <Game::Target Target, typename... Arguments>
    struct ColorHook
    {
        static inline Color* (*original)(Color*, void*, Arguments...) = nullptr;

        static Color* Detour(Color* result, void* self, Arguments... arguments)
        {
            original(result, self, arguments...);
            const auto& settings = Config::Get();
            if (settings.EnableRainbowDamage) *result = CurrentColor(settings);
            return result;
        }

        static void Install() { Hook::Install(Target, Detour, original); }
    };
}

void DamageText::Install()
{
    using enum Game::Target;
    Hook::Install(Game::Target::DamageText, HookShowText, g_ShowText);
    ColorHook<DamageColorA, void*, int, void*>::Install();
    ColorHook<DamageColorB, void*, int, void*>::Install();
    ColorHook<DamageColor1, int, void*>::Install();
    ColorHook<DamageColor3, int, void*>::Install();
}
