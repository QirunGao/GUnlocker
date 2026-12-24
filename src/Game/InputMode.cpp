/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "InputMode.h"
#include "GameModule.h"
#include "../Core/Guard.h"

namespace
{
    constexpr int kKeyboardMouse = 2;

    // nullptr until the game has created it.
    void* Manager()
    {
        const auto root = Game::Relative(Game::Address(Game::Target::InputRoot), 3, 7);
        const auto modules = Game::Field<void*>(root, 0);
        return modules ? Game::Field<void*>(modules, Game::Fields().input.managerSlot) : nullptr;
    }
}

bool InputMode::IsKeyboardMouse()
{
    int mode = 0;
    Guarded([&] { if (const auto manager = Manager()) mode = Game::Field<int>(manager, Game::Fields().input.modeField); });
    return mode == kKeyboardMouse;
}

bool InputMode::Switch(bool touch)
{
    // Platform and input device: mobile (0) with touch (0), or PC (1) with keyboard and mouse (2).
    bool switched = false;
    Guarded([&]
    {
        const auto switchInput = Game::As<bool (*)(void*, int, int, void*)>(Game::Target::SwitchInput);
        const auto manager = Manager();
        switched = manager && switchInput(manager, touch ? 0 : 1, touch ? 0 : kKeyboardMouse, nullptr);
    });
    return switched;
}
