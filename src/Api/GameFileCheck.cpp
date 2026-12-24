/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "GUnlockerApi.h"
#include "../Game/GameModule.h"
#include <memory>
#include <string>

using namespace GUnlockerApi;

namespace
{
    struct HandleCloser
    {
        using pointer = HANDLE;
        void operator()(HANDLE handle) const { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    };

    struct ViewCloser
    {
        void operator()(const void* view) const { UnmapViewOfFile(view); }
    };

    class GameFile
    {
        const uint8_t* data;
        size_t size;
        const IMAGE_NT_HEADERS64* nt = nullptr;
        const IMAGE_SECTION_HEADER* sections = nullptr;

    public:
        GameFile(const uint8_t* data, size_t size) : data(data), size(size)
        {
            if (size < sizeof(IMAGE_DOS_HEADER)) return;
            const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(data);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 ||
                static_cast<size_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) > size) return;
            const auto headers = reinterpret_cast<const IMAGE_NT_HEADERS64*>(data + dos->e_lfanew);
            if (headers->Signature != IMAGE_NT_SIGNATURE ||
                headers->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
                headers->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return;
            const auto first = IMAGE_FIRST_SECTION(headers);
            const auto end = reinterpret_cast<const uint8_t*>(first + headers->FileHeader.NumberOfSections);
            if (static_cast<size_t>(end - data) > size) return;
            nt = headers;
            sections = first;
        }

        bool IsValid() const { return nt != nullptr; }

        const Game::Module* FindModule() const
        {
            return Game::FindModule(nt->OptionalHeader.SizeOfImage, nt->FileHeader.TimeDateStamp);
        }

        const uint8_t* At(uint32_t rva, size_t length) const
        {
            for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
            {
                const auto& section = sections[i];
                if (rva < section.VirtualAddress) continue;
                const size_t offset = rva - section.VirtualAddress;
                if (offset + length > section.SizeOfRawData) continue;
                const size_t position = section.PointerToRawData + offset;
                return position + length <= size ? data + position : nullptr;
            }
            return nullptr;
        }

        bool IsFunctionStart(uint32_t rva) const
        {
            const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
            const auto table = reinterpret_cast<const RUNTIME_FUNCTION*>(At(directory.VirtualAddress, directory.Size));
            if (!table) return false;
            size_t low = 0, high = directory.Size / sizeof(RUNTIME_FUNCTION);
            while (low < high)
            {
                const auto middle = low + (high - low) / 2;
                if (table[middle].BeginAddress == rva) return true;
                if (table[middle].BeginAddress < rva) low = middle + 1;
                else high = middle;
            }
            return false;
        }
    };

    bool SiteMatches(const GameFile& file, const Game::Site& site)
    {
        const auto bytes = file.At(site.rva, site.Length());
        return bytes && site.Matches(bytes) && (site.kind != Game::Kind::Function || file.IsFunctionStart(site.rva));
    }

    CheckResult Inspect(const uint8_t* data, size_t size, std::wstring& message)
    {
        const GameFile file(data, size);
        if (!file.IsValid())
        {
            message = L"文件不是 64 位 Windows 程序。";
            return CheckResult::NotGame;
        }
        const auto* module = file.FindModule();
        if (!module)
        {
            const auto supported = Game::SupportedModules();
            message = L"游戏版本与插件不匹配，插件只支持：" + std::wstring(supported.begin(), supported.end()) + L"。";
            return CheckResult::UnsupportedBuild;
        }

        std::wstring names;
        for (const auto& site : module->sites)
        {
            if (SiteMatches(file, site)) continue;
            if (!names.empty()) names += L", ";
            const std::string name = Game::Name(site.target);
            names.append(name.begin(), name.end());
        }
        if (names.empty()) return CheckResult::Ok;
        message = L"游戏文件特征不匹配：" + names;
        return CheckResult::SignatureMismatch;
    }

    // A damaged or removed file can raise an in-page error while it is mapped.
    CheckResult InspectGuarded(const uint8_t* data, size_t size, std::wstring& message)
    {
        __try { return Inspect(data, size, message); }
        __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return CheckResult::FileError;
        }
    }

    CheckResult Check(const wchar_t* path, std::wstring& message)
    {
        const auto failed = [&message]
        {
            message = L"无法读取游戏文件，错误代码 " + std::to_wstring(GetLastError()) + L"。";
            return CheckResult::FileError;
        };
        const std::unique_ptr<HANDLE, HandleCloser> file(CreateFileW(
            path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr));
        if (file.get() == INVALID_HANDLE_VALUE) return failed();
        LARGE_INTEGER size;
        if (!GetFileSizeEx(file.get(), &size)) return failed();
        if (size.QuadPart == 0)
        {
            message = L"游戏文件是空文件。";
            return CheckResult::NotGame;
        }
        const std::unique_ptr<HANDLE, HandleCloser> mapping(
            CreateFileMappingW(file.get(), nullptr, PAGE_READONLY, 0, 0, nullptr));
        if (!mapping) return failed();
        const std::unique_ptr<const uint8_t, ViewCloser> view(
            static_cast<const uint8_t*>(MapViewOfFile(mapping.get(), FILE_MAP_READ, 0, 0, 0)));
        if (!view) return failed();

        const auto result = InspectGuarded(view.get(), static_cast<size_t>(size.QuadPart), message);
        if (result == CheckResult::FileError) message = L"读取游戏文件时发生磁盘错误。";
        return result;
    }
}

uint32_t __stdcall GUnlocker_GetApiVersion() { return kApiVersion; }

int32_t __stdcall GUnlocker_CheckGame(const wchar_t* path, wchar_t* message, int32_t messageLength)
{
    std::wstring text;
    const auto result = path ? Check(path, text) : CheckResult::FileError;
    if (message && messageLength > 0) wcsncpy_s(message, messageLength, text.c_str(), _TRUNCATE);
    return static_cast<int32_t>(result);
}