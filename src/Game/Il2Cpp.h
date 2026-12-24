/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <cstddef>
#include <cstdint>

// Memory layout of managed objects.
namespace Il2Cpp
{
    struct Object
    {
        void* klass;
        void* monitor;
    };

    struct String : Object
    {
        int32_t length;
        wchar_t chars[1];
    };

    template <typename T>
    struct Array : Object
    {
        void* bounds;
        uintptr_t length;
        T items[1];
    };

    template <typename T>
    struct List : Object
    {
        Array<T>* array;
        int32_t size;
        int32_t version;

        void RemoveAt(int32_t index)
        {
            for (int32_t i = index; i + 1 < size; ++i) array->items[i] = array->items[i + 1];
            array->items[--size] = T{};
            ++version;
        }
    };

    static_assert(sizeof(Object) == 0x10 && sizeof(Array<void*>) == 0x28 && sizeof(List<void*>) == 0x20);
}
