/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Config.h"
#include <atomic>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string_view>

namespace
{
    const Settings g_Initial;
    std::atomic<const Settings*> g_Current{&g_Initial};
    std::wstring g_Path;

    using Values = std::map<std::string, std::string, std::less<>>;

    std::string_view Trim(std::string_view text)
    {
        const auto first = text.find_first_not_of(" \t\r");
        if (first == std::string_view::npos) return {};
        return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
    }

    // Collects the "Value" entry of every section.
    Values Parse(std::string_view rest)
    {
        Values values;
        if (rest.starts_with("\xEF\xBB\xBF")) rest.remove_prefix(3);
        std::string section;
        while (!rest.empty())
        {
            const auto end = rest.find('\n');
            const auto line = Trim(rest.substr(0, end));
            rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
            if (line.empty() || line.front() == ';' || line.front() == '#') continue;
            if (line.front() == '[' && line.back() == ']')
            {
                section = Trim(line.substr(1, line.size() - 2));
                continue;
            }
            const auto separator = line.find('=');
            if (separator != std::string_view::npos && Trim(line.substr(0, separator)) == "Value")
                values[section] = Trim(line.substr(separator + 1));
        }
        return values;
    }

    template <typename Number>
    bool Convert(const std::string& text, Number& value)
    {
        const auto end = text.data() + text.size();
        const auto [stop, code] = std::from_chars(text.data(), end, value);
        return code == std::errc{} && stop == end && std::isfinite(static_cast<double>(value));
    }

    bool Convert(const std::string& text, bool& value)
    {
        value = text == "1";
        return value || text == "0";
    }

    bool Convert(const std::string& text, std::string& value)
    {
        value = text;
        return true;
    }

    template <typename T>
    void Read(const Values& values, const char* section, T& value, std::string& error)
    {
        if (!error.empty()) return;
        const auto item = values.find(section);
        if (item == values.end()) error = std::string("Missing setting [") + section + "]";
        else if (!Convert(item->second, value))
            error = std::string("Invalid value in [") + section + "]: " + item->second;
    }
}

const Settings& Config::Get() { return *g_Current.load(std::memory_order_acquire); }

void Config::SetPath(const std::wstring& path) { g_Path = path; }
const std::wstring& Config::GetPath() { return g_Path; }

bool Config::Load(std::string& error)
{
    std::ifstream stream(std::filesystem::path(g_Path), std::ios::binary);
    if (!stream)
    {
        error = "Cannot open the configuration file";
        return false;
    }
    const std::string content{std::istreambuf_iterator<char>(stream), {}};
    const auto values = Parse(content);

    auto next = std::make_unique<Settings>();
    error.clear();
#define X(type, name) Read(values, #name, next->name, error);
    GUNLOCKER_OPTIONS(X)
#undef X
    if (!error.empty()) return false;

    // The previous settings are never freed, because a hook may still be reading them.
    // This costs a few hundred bytes for each change made by the user.
    g_Current.store(next.release(), std::memory_order_release);
    return true;
}
