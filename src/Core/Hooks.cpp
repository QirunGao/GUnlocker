/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Hooks.h"
#include "Hook.h"
#include "Report.h"
#include "../Config/Config.h"
#include "../Features/Features.h"
#include "../Game/GameImage.h"
#include "../Game/GameModule.h"
#include <filesystem>
#include <fstream>

namespace
{
    struct Feature
    {
        const char* name;
        void (*install)();
    };

    constexpr Feature kFeatures[] = {
        {"AntiCensor", AntiCensor::Install},
        {"GameLoop", GameLoop::Install},
        {"Scene", Scene::Install},
        {"Interface", Interface::Install},
        {"DamageText", DamageText::Install},
        {"TeamLoading", TeamLoading::Install},
        {"TouchScreen", TouchScreen::Install},
        {"Shortcuts", Shortcuts::Install},
        {"ClockSpeedup", ClockSpeedup::Install},
        {"ResinChoices", ResinChoices::Install},
        {"DomainMap", DomainMap::Install},
        {"PaimonFollow", PaimonFollow::Install},
        {"FreeCamera", FreeCamera::Install},
        {"CameraTweaks", CameraTweaks::Install},
        {"CameraDistance", CameraDistance::Install},
        {"CameraCollision", CameraCollision::Install},
        {"UnderwaterMask", UnderwaterMask::Install},
        {"VolumetricCloud", VolumetricCloud::Install},
        {"TransparentJitter", TransparentJitter::Install},
        {"RenderScale", RenderScale::Install},
    };

    void DumpOffsets()
    {
        std::ofstream file(std::filesystem::path(Config::GetPath()).replace_filename(L"offsets.txt"), std::ios::trunc);
        const auto base = reinterpret_cast<const uint8_t*>(GameImage::Handle());
        for (size_t i = 0; i < Game::TargetCount; ++i)
        {
            const auto target = static_cast<Game::Target>(i);
            file << Game::Name(target) << " = 0x" << std::hex << std::uppercase << Game::Address(target) - base
                << (Hook::IsInstalled(target) ? " [hook]" : "") << '\n';
        }
        if (!file.flush()) Report::Log("[RUNTIME] offsets.txt could not be written");
    }
}

bool Hooks::Init()
{
    if (!Game::SelectModule() || !Hook::Initialize()) return false;

    for (const auto& feature : kFeatures)
    {
        const auto failures = Report::Failures().size();
        feature.install();
        if (Report::Failures().size() != failures) Report::Log(std::string("Feature not ready: ") + feature.name);
    }
    // Never run with a partial feature set: the launcher ends the game instead.
    if (Report::Failed()) return false;

    if (Config::Get().DumpOffsets) DumpOffsets();
    return Hook::EnableAll();
}
