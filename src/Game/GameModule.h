/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include "Il2Cpp.h"
#include "Layout.h"
#include "Targets.h"
#include <cstring>
#include <span>
#include <string>

namespace Game
{
    enum class Kind
    {
        Function, // must also start at an x64 unwind boundary
        Code // leaf functions and instructions inside a function
    };

    // Expected bytes at a fixed address, as space-separated two-digit hex numbers.
    struct Site
    {
        Target target;
        Kind kind;
        uint32_t rva;
        const char* bytes;

        constexpr size_t Length() const { return (std::char_traits<char>::length(bytes) + 1) / 3; }
        bool Matches(const uint8_t* data) const;
    };

    inline constexpr size_t TargetCount = static_cast<size_t>(Target::Count);

    // Everything that differs between game executables. Add a build by adding a file
    // to Modules and listing it in GameModule.cpp.
    struct Module
    {
        const char* name;
        // Size and link timestamp identify one exact build.
        uint32_t imageSize;
        uint32_t timestamp;
        std::span<const Site, TargetCount> sites; // in the order of Target
        Layout layout;
    };

    // Compile-time check for the site table of a module.
    consteval bool IsComplete(std::span<const Site> sites)
    {
        if (sites.size() != TargetCount) return false;
        for (size_t i = 0; i < sites.size(); ++i)
        {
            const auto& site = sites[i];
            const auto length = std::char_traits<char>::length(site.bytes);
            if (site.target != static_cast<Target>(i) || !site.rva || !length || length % 3 != 2) return false;
            for (size_t j = 0; j < length; ++j)
            {
                const char c = site.bytes[j];
                const bool hex = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F');
                if (j % 3 == 2 ? c != ' ' : !hex) return false;
            }
        }
        return true;
    }

    // Returns nullptr for an unknown build.
    const Module* FindModule(uint32_t imageSize, uint32_t timestamp);
    std::string SupportedModules();

    // Selects the module of the running game and verifies all of its sites in memory.
    // Failures are recorded through Report::Fail. Must succeed before the functions below.
    bool SelectModule();

    const Layout& Fields();
    uint8_t* Address(Target target);

    // Target of a RIP-relative operand.
    uint8_t* Relative(uint8_t* instruction, size_t operand, size_t length);

    // Records a failure unless the call or jump (one opcode byte) at the instruction leads to the target.
    bool RequireCall(uint8_t* instruction, Target callee);

    template <typename Function>
    Function As(Target target) { return reinterpret_cast<Function>(Address(target)); }

    // Copies bytes of verified code or data, such as an operand.
    template <typename T>
    T Read(const uint8_t* address)
    {
        T value;
        std::memcpy(&value, address, sizeof(value));
        return value;
    }

    // A field of a game object. An invalid object raises an access violation, see Guarded.
    template <typename T>
    T& Field(void* object, uint32_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Il2Cpp::String* NewString(const char* text);
}
