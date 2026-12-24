/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once

// The input and interface mode of the game. Call these functions on the game thread only.
namespace InputMode
{
    bool IsKeyboardMouse();
    // Switches between the touch and the keyboard interface. Returns false if the game is not ready.
    bool Switch(bool touch);
}
