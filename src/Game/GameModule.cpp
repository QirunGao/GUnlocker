/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "GameModule.h"
#include "GameImage.h"
#include "../Core/Report.h"
#include <Windows.h>

namespace Game
{
    extern const Module GenshinImpact73;

    namespace
    {
        constexpr const Module* kModules[] = {&GenshinImpact73};
        const Module* g_Module = nullptr;
        uint8_t* g_Base = nullptr;

        int Digit(char c) { return c <= '9' ? c - '0' : c - 'A' + 10; }

        const IMAGE_NT_HEADERS64* Headers(const uint8_t* base)
        {
            const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            return reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        }

        bool IsExecutable(const uint8_t* address, size_t length)
        {
            constexpr DWORD kExecutable = PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            for (const auto end = address + length; address < end;)
            {
                MEMORY_BASIC_INFORMATION memory{};
                if (!VirtualQuery(address, &memory, sizeof(memory)) || memory.State != MEM_COMMIT ||
                    (memory.Protect & PAGE_GUARD) || !(memory.Protect & kExecutable))
                    return false;
                address = static_cast<const uint8_t*>(memory.BaseAddress) + memory.RegionSize;
            }
            return true;
        }

        bool IsFunctionStart(const uint8_t* address)
        {
            DWORD64 imageBase = 0;
            const auto function = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &imageBase, nullptr);
            return function && imageBase + function->BeginAddress == reinterpret_cast<DWORD64>(address);
        }
    }

    const char* Name(Target target)
    {
        static constexpr const char* names[] = {
#define X(name) #name,
            GAME_TARGETS(X)
#undef X
        };
        return names[static_cast<size_t>(target)];
    }

    bool Site::Matches(const uint8_t* data) const
    {
        for (size_t i = 0, length = Length(); i < length; ++i)
            if (data[i] != Digit(bytes[i * 3]) * 16 + Digit(bytes[i * 3 + 1])) return false;
        return true;
    }

    const Module* FindModule(uint32_t imageSize, uint32_t timestamp)
    {
        for (const auto* module : kModules)
            if (module->imageSize == imageSize && module->timestamp == timestamp) return module;
        return nullptr;
    }

    std::string SupportedModules()
    {
        std::string names;
        for (const auto* module : kModules)
        {
            if (!names.empty()) names += ", ";
            names += module->name;
        }
        return names;
    }

    bool SelectModule()
    {
        const auto base = reinterpret_cast<uint8_t*>(GameImage::Handle());
        const auto headers = Headers(base);
        const auto* module = FindModule(headers->OptionalHeader.SizeOfImage, headers->FileHeader.TimeDateStamp);
        if (!module)
        {
            Report::Fail("Unsupported game build, supported: " + SupportedModules());
            return false;
        }

        bool valid = true;
        for (const auto& site : module->sites)
        {
            const auto address = base + site.rva;
            if (site.rva < module->imageSize && site.Length() <= module->imageSize - site.rva &&
                IsExecutable(address, site.Length()) && site.Matches(address) &&
                (site.kind != Kind::Function || IsFunctionStart(address)))
                continue;
            Report::Fail(std::string("Signature mismatch: ") + Name(site.target));
            valid = false;
        }
        if (!valid) return false;
        g_Module = module;
        g_Base = base;
        return true;
    }

    const Layout& Fields() { return g_Module->layout; }

    uint8_t* Address(Target target)
    {
        return g_Base + g_Module->sites[static_cast<size_t>(target)].rva;
    }

    uint8_t* Relative(uint8_t* instruction, size_t operand, size_t length)
    {
        return instruction + length + Read<int32_t>(instruction + operand);
    }

    bool RequireCall(uint8_t* instruction, Target callee)
    {
        if (Relative(instruction, 1, 5) == Address(callee)) return true;
        Report::Fail(std::string("Unexpected call target instead of ") + Name(callee));
        return false;
    }

    Il2Cpp::String* NewString(const char* text) { return As<Il2Cpp::String* (*)(const char*)>(Target::StringNew)(text); }
}
