/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#include "GUnlockerApi.h"
#include "../Game/GameModule.h"
#include <algorithm>
#include <memory>
#include <span>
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

    // The game file mapped like a loaded program, but never executable. Windows has checked its headers.
    class GameImageView
    {
        const uint8_t* base;
        const IMAGE_NT_HEADERS64* nt;

    public:
        explicit GameImageView(const uint8_t* base) :
            base(base),
            nt(reinterpret_cast<const IMAGE_NT_HEADERS64*>(
                base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew)) {}

        bool IsX64() const
        {
            return nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
                nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        }

        const Game::Module* FindModule() const
        {
            return Game::FindModule(nt->OptionalHeader.SizeOfImage, nt->FileHeader.TimeDateStamp);
        }

        const uint8_t* At(uint32_t rva, size_t length) const
        {
            const size_t size = nt->OptionalHeader.SizeOfImage;
            return rva <= size && length <= size - rva ? base + rva : nullptr;
        }

        bool IsFunctionStart(uint32_t rva) const
        {
            const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
            const auto table = reinterpret_cast<const RUNTIME_FUNCTION*>(At(directory.VirtualAddress, directory.Size));
            if (!table) return false;
            const std::span functions(table, directory.Size / sizeof(RUNTIME_FUNCTION));
            return std::ranges::binary_search(functions, rva, {}, &RUNTIME_FUNCTION::BeginAddress);
        }
    };

    bool SiteMatches(const GameImageView& image, const Game::Site& site)
    {
        const auto bytes = image.At(site.rva, site.Length());
        return bytes && site.Matches(bytes) && (site.kind != Game::Kind::Function || image.IsFunctionStart(site.rva));
    }

    CheckResult NotGame(std::wstring& message)
    {
        message = L"文件不是 64 位 Windows 程序。";
        return CheckResult::NotGame;
    }

    CheckResult Inspect(const uint8_t* base, std::wstring& message)
    {
        const GameImageView image(base);
        if (!image.IsX64()) return NotGame(message);
        const auto* module = image.FindModule();
        if (!module)
        {
            const auto supported = Game::SupportedModules();
            message = L"游戏版本与插件不匹配，插件只支持：" + std::wstring(supported.begin(), supported.end()) + L"。";
            return CheckResult::UnsupportedBuild;
        }

        std::wstring names;
        for (const auto& site : module->sites)
        {
            if (SiteMatches(image, site)) continue;
            if (!names.empty()) names += L", ";
            const std::string name = Game::Name(site.target);
            names.append(name.begin(), name.end());
        }
        if (names.empty()) return CheckResult::Ok;
        message = L"游戏文件特征不匹配：" + names;
        return CheckResult::SignatureMismatch;
    }

    // A damaged or removed file can raise an in-page error while it is mapped.
    CheckResult InspectGuarded(const uint8_t* base, std::wstring& message)
    {
        __try { return Inspect(base, message); }
        __except (GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return CheckResult::FileError;
        }
    }

    // Errors of mapping a file that is empty, no program, or a program for another processor.
    bool IsNoProgram(DWORD error)
    {
        return error == ERROR_FILE_INVALID || error == ERROR_BAD_EXE_FORMAT || error == ERROR_EXE_MACHINE_TYPE_MISMATCH;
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
        const std::unique_ptr<HANDLE, HandleCloser> mapping(
            CreateFileMappingW(file.get(), nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr));
        if (!mapping) return IsNoProgram(GetLastError()) ? NotGame(message) : failed();
        const std::unique_ptr<const uint8_t, ViewCloser> view(
            static_cast<const uint8_t*>(MapViewOfFile(mapping.get(), FILE_MAP_READ, 0, 0, 0)));
        if (!view) return failed();

        const auto result = InspectGuarded(view.get(), message);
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