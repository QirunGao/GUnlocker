/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "../src/Api/GUnlockerApi.h"
#include "../src/Config/Config.h"
#include "../src/Game/GameImage.h"
#include "../src/Core/Hooks.h"
#include "../src/Core/Report.h"
#include <cstdio>

// Usage: ImageTest <game executable> <config.ini>
// Exit codes: 0 all hooks installed, 1 file check failed, 2 other failure.
int wmain(int argc, wchar_t** argv)
{
    if (argc != 3) return 2;
    wchar_t message[4096];
    const auto result = GUnlocker_CheckGame(argv[1], message, 4096);
    printf("CheckGame: %d\n", result);
    if (result != 0) return 1;

    // Maps the image with its section protections, without imports or entry point.
    GameImage::g_Handle = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!GameImage::g_Handle)
    {
        printf("LoadLibraryEx failed: %lu\n", GetLastError());
        return 2;
    }

    Config::SetPath(argv[2]);
    std::string error;
    if (!Config::Load(error))
    {
        printf("Config: %s\n", error.c_str());
        return 2;
    }
    const bool ready = Hooks::Init() && !Report::Failed();
    printf("Hooks::Init: %s\n", ready ? "OK" : Report::Failures().c_str());
    fflush(stdout);
    // Skip destructors: feature threads are still running.
    TerminateProcess(GetCurrentProcess(), ready ? 0 : 2);
}