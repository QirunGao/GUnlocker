/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include "Report.h"
#include <Windows.h>
#include <atomic>
#include <utility>

// Runs code that reads game objects or calls the game outside its own control flow.
// Returns false if it raised an access violation or a game exception.
template <typename Action>
bool Guarded(Action&& action)
{
    __try
    {
        action();
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// Changes a value until the end of the scope, also when a game exception passes through.
template <typename T>
class ScopedValue
{
    T& target;
    T previous;

public:
    ScopedValue(T& target, T value) : target(target), previous(std::exchange(target, value)) {}
    ~ScopedValue() { target = previous; }
    ScopedValue(const ScopedValue&) = delete;
    ScopedValue& operator=(const ScopedValue&) = delete;
};

// Tells a feature to stop after repeated faults and logs that once.
class FaultLimit
{
    static constexpr int kMaximum = 3;
    const char* feature;
    std::atomic<int> count{0};

public:
    explicit FaultLimit(const char* feature) : feature(feature) {}
    bool Reached() const { return count.load(std::memory_order_relaxed) >= kMaximum; }

    void Add()
    {
        if (count.fetch_add(1, std::memory_order_relaxed) + 1 == kMaximum)
            Report::Log(std::string("[RUNTIME] ") + feature + " stopped after repeated faults");
    }
};
