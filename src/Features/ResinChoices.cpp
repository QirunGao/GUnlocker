/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#include "Features.h"
#include "../Config/Config.h"
#include "../Core/Guard.h"
#include "../Core/Hook.h"
#include "../Core/Report.h"
#include "../Game/GameModule.h"
#include "../Game/Unity.h"
#include <atomic>
#include <iterator>

namespace
{
    struct Choice
    {
        uint32_t item;
        bool Settings::* enabled;
    };

    // Each choice is one bit in the masks below.
    constexpr Choice kChoices[] = {
        {106, &Settings::ResinItem000106},
        {220007, &Settings::ResinItem220007},
        {107012, &Settings::ResinItem107012},
        {107009, &Settings::ResinItem107009},
        {201, &Settings::ResinItem000201},
    };

    // Everything that decides which choices the window shows.
    struct Snapshot
    {
        void* inventory = nullptr;
        void* view = nullptr;
        uint32_t available = 0;
        uint32_t enabled = 0;

        bool operator==(const Snapshot&) const = default;
    };

    struct Window
    {
        void* context = nullptr;
        void* klass = nullptr;
        Snapshot applied;
        bool valid = false; // applied describes the current list
        bool failed = false; // no more refreshes until the window is shown again
    };

    void (*g_SetupList)(void*) = nullptr;
    void (*g_Show)(void*, bool) = nullptr;
    void (*g_Disable)(void*) = nullptr;
    void (*g_InventoryChanged)(void*, uint32_t) = nullptr;

    // Fields of the window context, read from verified instructions.
    uint32_t g_ListField, g_ViewField, g_GameObjectField, g_InventorySlot;
    void** g_Modules = nullptr;

    // A refresh runs from the message queue of the UI thread, after the inventory change
    // or window setup that requested it has finished.
    UINT g_Message = 0;
    std::atomic<DWORD> g_UiThread{0};
    std::atomic<bool> g_Requested{false}, g_Forced{false}, g_Posted{false};

    // Used on the UI thread only.
    Window g_Window;
    bool g_Refreshing = false;

    uint32_t EnabledMask()
    {
        const auto& settings = Config::Get();
        uint32_t mask = 0;
        for (size_t i = 0; i < std::size(kChoices); ++i)
            if (settings.*kChoices[i].enabled) mask |= 1u << i;
        return mask;
    }

    // Entries hold an item number in their lower or upper half.
    uint32_t ChoiceMask(uint64_t entry)
    {
        for (size_t i = 0; i < std::size(kChoices); ++i)
            if (static_cast<uint32_t>(entry) == kChoices[i].item || entry >> 32 == kChoices[i].item) return 1u << i;
        return 0;
    }

    bool RemoveDisabledChoices(void* context)
    {
        const auto list = Game::Field<Il2Cpp::List<uint64_t>*>(context, g_ListField);
        if (!list || !list->array) return false;
        const uint32_t enabled = EnabledMask();
        for (int32_t i = list->size - 1; i >= 0; --i)
        {
            const uint32_t choice = ChoiceMask(list->array->items[i]);
            if (choice && !(enabled & choice)) list->RemoveAt(i);
        }
        return true;
    }

    // Returns the view of the window, or nullptr if it is not visible.
    void* VisibleView(void* context)
    {
        const auto isAlive = [](void* object)
        {
            return object && Game::Field<void*>(object, Game::Fields().cachedNativePointer);
        };
        const auto view = Game::Field<void*>(context, g_ViewField);
        const auto object = Game::Field<void*>(context, g_GameObjectField);
        bool active = false;
        return isAlive(view) && isAlive(object) && Unity::GetActive(object, active) && active ? view : nullptr;
    }

    bool TakeSnapshot(void* view, Snapshot& snapshot)
    {
        const auto inventory = *g_Modules ? Game::Field<void*>(*g_Modules, g_InventorySlot) : nullptr;
        if (!inventory) return false;
        snapshot = {inventory, view, 0, EnabledMask()};
        for (size_t i = 0; i < std::size(kChoices); ++i)
        {
            const auto count = Game::As<int64_t (*)(void*, uint32_t)>(Game::Target::ItemCount)(
                inventory, kChoices[i].item);
            if (count < 0) return false;
            if (count > 0) snapshot.available |= 1u << i;
        }
        return true;
    }

    void Post()
    {
        const DWORD thread = g_UiThread.load();
        if (!thread || g_Posted.exchange(true)) return;
        if (PostThreadMessageW(thread, g_Message, 0, 0)) return;
        g_Posted.store(false);
        Report::Log("[RUNTIME] ResinChoices: refresh request failed, error " + std::to_string(GetLastError()));
    }

    // An unforced request without a real change is dropped when the snapshots are compared.
    void RequestRefresh(bool forced)
    {
        if (forced) g_Forced.store(true);
        g_Requested.store(true);
        Post();
    }

    void Refresh()
    {
        g_Posted.store(false);
        if (g_Refreshing) return; // The running refresh posts again.
        const bool forced = g_Forced.exchange(false);
        if (!g_Requested.exchange(false) || !g_Window.context || g_Window.failed) return;

        const auto context = g_Window.context;
        if (Game::Field<void*>(context, 0) != g_Window.klass) return;
        const auto view = VisibleView(context);
        if (!view) return;
        Snapshot snapshot;
        if (!TakeSnapshot(view, snapshot))
        {
            g_Window.valid = false;
            return;
        }
        if (!forced && g_Window.valid && snapshot == g_Window.applied) return;

        // The game rebuilds the list, which passes through HookSetupList.
        g_Refreshing = true;
        const bool refreshed = Guarded([&]
        {
            Game::As<void (*)(void*, bool)>(Game::Target::RefreshResinList)(context, false);
        });
        g_Refreshing = false;
        if (g_Window.context == context)
        {
            g_Window.valid = refreshed;
            g_Window.failed = !refreshed;
            if (refreshed) g_Window.applied = snapshot;
        }
        if (!refreshed) Report::Log("[RUNTIME] ResinChoices: refresh failed, waiting for the window to reopen");
        if (g_Requested.load()) Post();
    }

    LRESULT CALLBACK OnMessage(int code, WPARAM removal, LPARAM parameter)
    {
        if (code == HC_ACTION && removal == PM_REMOVE &&
            reinterpret_cast<const MSG*>(parameter)->message == g_Message && !Guarded(Refresh))
            g_Window = {};
        return CallNextHookEx(nullptr, code, removal, parameter);
    }

    bool ReceiveMessages()
    {
        const DWORD current = GetCurrentThreadId();
        if (const DWORD thread = g_UiThread.load()) return thread == current;
        if (!SetWindowsHookExW(WH_GETMESSAGE, OnMessage, nullptr, current)) return false;
        g_UiThread.store(current);
        return true;
    }

    void Track(void* context, bool shown)
    {
        if (g_Refreshing) return;
        const auto view = VisibleView(context);
        if (!view || !ReceiveMessages()) return;
        if (g_Window.context != context || (g_Window.valid && g_Window.applied.view != view))
            g_Window = {context, Game::Field<void*>(context, 0)};
        if (shown) g_Window.failed = false;
        RequestRefresh(shown || !g_Window.valid);
    }

    void HookSetupList(void* context)
    {
        g_SetupList(context);
        Guarded([&] { if (RemoveDisabledChoices(context)) Track(context, false); });
    }

    void Forget(void* context)
    {
        if (g_Window.context == context) g_Window = {};
    }

    void HookShow(void* context, bool shown)
    {
        if (!shown) Forget(context);
        g_Show(context, shown);
        if (shown) Guarded([&] { Track(context, true); });
    }

    void HookDisable(void* context)
    {
        Forget(context); // before the game releases the view
        g_Disable(context);
    }

    // Runs after a batch of inventory changes is complete.
    void HookInventoryChanged(void* inventory, uint32_t store)
    {
        g_InventoryChanged(inventory, store);
        RequestRefresh(false);
    }
}

void ResinChoices::SettingsChanged() { RequestRefresh(false); }

void ResinChoices::Install()
{
    using enum Game::Target;
    const auto& code = Game::Fields().resin;
    const auto inventory = Game::Address(InventoryRead);
    if (!Game::RequireCall(Game::Address(SetupCall), SetupResinList) ||
        !Game::RequireCall(Game::Address(RefreshJump), RefreshResinList) ||
        !Game::RequireCall(inventory + code.inventoryCountCall, ItemCount))
        return;
    g_ListField = Game::Read<uint32_t>(Game::Address(ResinListRead) + code.listFieldOperand);
    g_ViewField = Game::Read<uint32_t>(Game::Address(RefreshResinList) + code.refreshViewOperand);
    g_GameObjectField = Game::Read<uint32_t>(Game::Address(ResinSetupView) + code.gameObjectOperand);
    g_InventorySlot = Game::Read<uint32_t>(inventory + code.inventorySlotOperand);
    g_Modules = reinterpret_cast<void**>(Game::Relative(inventory, 3, 7));

    g_Message = RegisterWindowMessageW(L"GUnlocker.ResinChoices.Refresh");
    if (!g_Message)
    {
        Report::Fail("ResinChoices: window message registration failed");
        return;
    }
    Hook::Install(SetupResinList, HookSetupList, g_SetupList);
    Hook::Install(ResinContextShow, HookShow, g_Show);
    Hook::Install(ResinContextDisable, HookDisable, g_Disable);
    Hook::Install(InventoryChanged, HookInventoryChanged, g_InventoryChanged);
}
