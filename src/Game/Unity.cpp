/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Unity.h"
#include "GameModule.h"
#include "Il2Cpp.h"
#include "../Core/Guard.h"

void* Unity::FindObject(const char* path)
{
    void* object = nullptr;
    Guarded([&]
    {
        if (const auto name = Game::NewString(path))
            object = Game::As<void* (*)(Il2Cpp::String*)>(Game::Target::FindGameObject)(name);
    });
    return object;
}

bool Unity::GetActive(void* object, bool& active)
{
    return Guarded([&] { active = Game::As<bool (*)(void*)>(Game::Target::GetActive)(object); });
}

bool Unity::SetActive(void* object, bool active)
{
    return Guarded([&] { Game::As<void (*)(void*, bool)>(Game::Target::SetActive)(object, active); });
}

bool Unity::IsObjectActive(const char* path)
{
    const auto object = FindObject(path);
    bool active = false;
    return object && GetActive(object, active) && active;
}
