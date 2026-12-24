/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once

// Unity functions shared by several features. Call them on the game thread only.
namespace Unity
{
    // Finds an active object by name or path. Returns nullptr if there is none.
    void* FindObject(const char* path);
    // Return false if the object is no longer usable.
    bool GetActive(void* object, bool& active);
    bool SetActive(void* object, bool active);
    bool IsObjectActive(const char* path);
}
