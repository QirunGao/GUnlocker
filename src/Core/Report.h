/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <string>

namespace Report
{
    void SetLogPath(const std::wstring& path);

    // Written to the log file and to the debug console if it is open.
    void Log(const std::string& message);
    // Only to the debug console.
    void Debug(const std::string& message);

    // Records a fatal problem. Any failure during initialization makes the
    // launcher end the game before its first instruction runs.
    void Fail(const std::string& message);
    bool Failed();
    std::string Failures();
}