/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <Windows.h>
#include <cstdint>

// Contract between GUnlocker.dll and GLauncher. GLauncher mirrors it in
// Core/Launch/UnlockerContract.cs; raise kApiVersion on any change.
namespace GUnlockerApi
{
    inline constexpr uint32_t kApiVersion = 1;

    enum class CheckResult : int32_t
    {
        Ok = 0,
        FileError = 1,
        NotGame = 2,
        UnsupportedBuild = 3,
        SignatureMismatch = 4
    };

    enum class State : int32_t
    {
        Pending = 0,
        Ready = 1,
        Failed = 2
    };

    // The launcher creates this section and event before injecting. Without them
    // the DLL stays inert, so it can be loaded by the launcher for its exports.
    inline constexpr wchar_t kSectionName[] = L"Local\\GUnlocker.Handshake.%lu";
    inline constexpr wchar_t kEventName[] = L"Local\\GUnlocker.Finished.%lu";

    struct Handshake
    {
        uint32_t size;
        uint32_t apiVersion;
        volatile LONG state;
        uint32_t reserved;
        wchar_t configPath[1024];
        wchar_t logPath[1024];
        wchar_t message[4096];
    };

    static_assert(sizeof(Handshake) == 16 + 2 * (1024 + 1024 + 4096));
}

extern "C"
{
    __declspec(dllexport) uint32_t __stdcall GUnlocker_GetApiVersion();

    // Checks a game executable on disk: build fingerprint and every signature.
    // Nothing is executed. message receives the reason if the check fails.
    __declspec(dllexport) int32_t __stdcall GUnlocker_CheckGame(const wchar_t* path, wchar_t* message,
                                                               int32_t messageLength);
}