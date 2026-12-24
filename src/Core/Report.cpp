/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "Report.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>

namespace
{
    constexpr uintmax_t kMaxLogSize = 1024 * 1024;
    std::mutex g_Mutex;
    std::wstring g_LogPath;
    std::string g_Failures;

    void Write(const std::string& message)
    {
        std::cout << message << std::endl;
        if (g_LogPath.empty()) return;

        std::error_code error;
        const auto size = std::filesystem::file_size(g_LogPath, error);
        const auto mode = !error && size > kMaxLogSize ? std::ios::trunc : std::ios::app;
        std::ofstream file(std::filesystem::path(g_LogPath), mode);
        if (!file) return;

        SYSTEMTIME time;
        GetLocalTime(&time);
        char stamp[40];
        sprintf_s(stamp, "[%04d-%02d-%02d %02d:%02d:%02d] ", time.wYear, time.wMonth, time.wDay,
                  time.wHour, time.wMinute, time.wSecond);
        file << stamp << message << '\n';
    }
}

void Report::SetLogPath(const std::wstring& path)
{
    std::lock_guard lock(g_Mutex);
    g_LogPath = path;
}

void Report::Log(const std::string& message)
{
    std::lock_guard lock(g_Mutex);
    Write(message);
}

void Report::Debug(const std::string& message)
{
    std::lock_guard lock(g_Mutex);
    std::cout << message << std::endl;
}

void Report::Fail(const std::string& message)
{
    std::lock_guard lock(g_Mutex);
    if (!g_Failures.empty()) g_Failures += '\n';
    g_Failures += message;
    Write("[ERROR] " + message);
}

bool Report::Failed()
{
    std::lock_guard lock(g_Mutex);
    return !g_Failures.empty();
}

std::string Report::Failures()
{
    std::lock_guard lock(g_Mutex);
    return g_Failures;
}