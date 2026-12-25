/*
Copyright (c) FufuLauncher Dev Team. All rights reserved.
Licensed under the AGPL-3.0 License.
*/
#pragma once

// Adds the configured offset to the follow camera. CameraCollision applies it.
namespace CameraOffset
{
    struct Vector
    {
        double x = 0, y = 0, z = 0;
    };

    struct Rotation
    {
        double x, y, z, w;
    };

    // Follows the option. While it is on, the hotkey turns the offset off and on without changing the option.
    void UpdateEnabled();
    bool IsEnabled();

    // Removes the offset at once.
    void Suspend();
    // Allows the offset, or suspends it during a dialogue or cutscene.
    void UpdateEligibility();

    // True while enabled and until the offset has moved back to zero.
    bool HasPending();
    // Moves the offset by one time step. Returns false if there is nothing to add.
    bool Advance(double seconds, const Rotation& camera, Vector& worldOffset);
}
