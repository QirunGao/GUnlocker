/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include <Windows.h>
#include <psapi.h>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>

#include "../Api/GUnlockerApi.h"
#include "../Config/Config.h"
#include "../Features/Features.h"
#include "Hooks.h"
#include "Input.h"
#include "Report.h"
#include "Text.h"

#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "user32.lib")

using namespace GUnlockerApi;

namespace
{
    HANDLE g_Section = nullptr;
    HANDLE g_Finished = nullptr;

    // Diagnostic only: lists the modules that do not belong to Windows.
    void LogForeignModules()
    {
        HMODULE modules[1024];
        DWORD needed = 0;
        if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &needed))
        {
            Report::Log("Module enumeration failed, error " + std::to_string(GetLastError()));
            return;
        }

        wchar_t windows[MAX_PATH];
        const UINT length = GetSystemWindowsDirectoryW(windows, MAX_PATH);
        const size_t count = (std::min)(static_cast<size_t>(needed / sizeof(HMODULE)), std::size(modules));
        std::string text = "Non-system modules:";
        for (size_t i = 0; i < count; ++i)
        {
            wchar_t path[MAX_PATH];
            if (modules[i] == GetModuleHandleW(nullptr) || !GetModuleFileNameW(modules[i], path, MAX_PATH) ||
                _wcsnicmp(path, windows, length) == 0)
                continue;
            text += "\n  " + ToUtf8(path);
        }
        Report::Log(text);
    }

    LONG WINAPI CrashHandler(EXCEPTION_POINTERS* info)
    {
        std::cout << "\n\n[!] CRASH DETECTED\nException Code: 0x" << std::hex
            << info->ExceptionRecord->ExceptionCode << std::endl;
        return EXCEPTION_CONTINUE_SEARCH;
    }

    void OpenConsole()
    {
        if (!AllocConsole())
        {
            Report::Fail("Debug console could not be opened, error " + std::to_string(GetLastError()));
            return;
        }
        FILE* stream;
        freopen_s(&stream, "CONOUT$", "w", stdout);
        freopen_s(&stream, "CONOUT$", "w", stderr);
        freopen_s(&stream, "CONIN$", "r", stdin);
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleTitleW(L"GUnlocker");
        SetUnhandledExceptionFilter(CrashHandler);
    }

    bool Initialize(const Handshake& handshake)
    {
        if (handshake.size != sizeof(Handshake) || handshake.apiVersion != kApiVersion)
        {
            Report::Fail("The launcher uses a different interface version");
            return false;
        }
        Report::SetLogPath(handshake.logPath);
        Report::Log("=== GUnlocker loaded ===");

        Config::SetPath(handshake.configPath);
        std::string error;
        if (!Config::Load(error))
        {
            Report::Fail(error);
            return false;
        }
        if (Config::Get().DebugConsole) OpenConsole();
        return Hooks::Init() && !Report::Failed();
    }

    void ReloadConfig()
    {
        std::string error;
        if (!Config::Load(error))
        {
            Report::Log("[RUNTIME] Configuration not reloaded: " + error);
            return;
        }
        Report::Debug("[*] Configuration reloaded");
    }

    [[noreturn]] void WatchConfig()
    {
        const std::filesystem::path path(Config::GetPath());
        std::error_code error;
        auto lastWrite = std::filesystem::last_write_time(path, error);
        bool modulesLogged = false;
        Keyboard::Hotkey reload;
        while (true)
        {
            Sleep(100);
            if (!modulesLogged && GameLoop::HasStarted())
            {
                modulesLogged = true;
                LogForeignModules();
            }

            if (reload.Pressed(Config::Get().ToggleKey, GameWindow::IsForeground())) ReloadConfig();

            const auto write = std::filesystem::last_write_time(path, error);
            if (!error && write != lastWrite)
            {
                lastWrite = write;
                Sleep(100);
                ReloadConfig();
            }
        }
    }

    DWORD WINAPI MainWorker(LPVOID)
    {
        const auto handshake = static_cast<Handshake*>(
            MapViewOfFile(g_Section, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, sizeof(Handshake)));
        if (!handshake) return 1; // The launcher times out and ends the game.

        const bool ready = Initialize(*handshake);
        if (!ready)
        {
            const auto reason = Report::Failures();
            wcsncpy_s(handshake->message, ToWide(reason.empty() ? "Unknown initialization error" : reason).c_str(),
                      _TRUNCATE);
        }
        else Report::Log("Initialization complete, all hooks active");

        InterlockedExchange(&handshake->state, static_cast<LONG>(ready ? State::Ready : State::Failed));
        SetEvent(g_Finished);
        UnmapViewOfFile(handshake);
        CloseHandle(g_Finished);
        CloseHandle(g_Section);
        if (!ready) return 1;
        WatchConfig();
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(module);

    wchar_t name[64];
    swprintf_s(name, kSectionName, GetCurrentProcessId());
    g_Section = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
    if (!g_Section) return TRUE; // Loaded for its exports only.
    swprintf_s(name, kEventName, GetCurrentProcessId());
    g_Finished = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (!g_Finished) return FALSE;

    const HANDLE worker = CreateThread(nullptr, 0, MainWorker, nullptr, 0, nullptr);
    if (!worker) return FALSE;
    CloseHandle(worker);
    return TRUE;
}

// 感谢项目 https://github.com/SnapHutaoRemasteringProject/Snap.Hutao.Remastered.UnlockerIsland
// 和其开发者对原项目 FufuLauncher.UnlockerIsland 的帮助。