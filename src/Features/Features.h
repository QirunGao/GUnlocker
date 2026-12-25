/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once

// Install runs once before the game starts: it gets addresses from Game, installs hooks
// through Hook and records any problem through Report::Fail. Hooks are installed even while
// an option is off, except for options that need a restart. Every other function here is
// called on the game thread.

namespace AntiCensor { void Install(); }
namespace CameraCollision { void Install(); }
namespace CameraDistance { void Install(); }
namespace CameraTweaks { void Install(); }
namespace ClockSpeedup { void Install(); }
namespace RenderScale { void Install(); }
namespace TeamLoading { void Install(); }
namespace TransparentJitter { void Install(); }
namespace UnderwaterMask { void Install(); }
namespace VolumetricCloud { void Install(); }
namespace DamageText { void Install(); }

namespace GameLoop
{
    void Install();
    bool HasStarted(); // from any thread
}

namespace Scene
{
    void Install();
    // The map and wish pages position the camera themselves.
    bool IsCameraPageOpen();
}

namespace Interface
{
    void Install();
    void UpdateTitle(); // also called outside the camera update, limits its own rate
    void UpdateUid();
    void ApplyProfile();
}

namespace Shortcuts
{
    void Install();
    void Tick();
    void UpdateCraftRedirect();
}

namespace ResinChoices
{
    void Install();
    void SettingsChanged();
}

namespace TouchScreen
{
    void Install();
    void Tick();
}

namespace PaimonFollow
{
    void Install();
    void Tick();
}

namespace DomainMap
{
    void Install();
    bool IsInStableDomain();
}

namespace FreeCamera
{
    void Install();
    bool IsActive();
    void Tick();
    void Release(); // forgets the cameras, which the game may replace
}
