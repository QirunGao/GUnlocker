/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once
#include <cstddef>
#include <cstdint>

namespace Game
{
    // Has no default value, so a module that omits a field does not compile.
    class Offset
    {
        uint32_t value;

    public:
        constexpr Offset(uint32_t value) : value(value) {}
        constexpr operator uint32_t() const { return value; }
    };

    // Object fields, table slots, structure sizes and positions inside verified code. "Operand" and "Call"
    // are relative to the named target; the other values are relative to an object.
    struct Layout
    {
        Offset cachedNativePointer; // of every managed Unity object

        struct Team
        {
            Offset iteratorOwner, iteratorState;
            Offset loadingDuration, loadingElapsed;
            Offset pageTransition, pageState;
        } team;

        struct Input
        {
            Offset managerSlot, modeField;
        } input;

        struct ViewInput
        {
            Offset bindingOwner, bindingTarget;
        } viewInput;

        // Positions in DispatchGate, DispatchConvert and ViewDispatch.
        struct ViewDispatch
        {
            Offset gateMinimumOperand, gateActiveOperand, gateBindingOperand;
            Offset eventOperand;
            Offset horizontalCall, horizontalDeltaCall, verticalCall, verticalDeltaCall, sendCall;
            Offset radiansLoad, timeBiasLoad;
            Offset hotfixCheck;
        } viewDispatch;

        struct Fog
        {
            Offset settingsSize; // of the structure that DisplayFog copies
        } fog;

        struct Blender
        {
            Offset duration, elapsed;
        } blender;

        struct CameraDistance
        {
            static constexpr size_t LimitCount = 7;
            Offset maximumFields[LimitCount];
            Offset stateMode, stateBlend, stateRadiusMode;
            Offset globalConfig, minimumDistance;
        } cameraDistance;

        struct CameraCollision
        {
            Offset desiredPosition, cameraMode, skipProtection, eventTarget; // unboxed input state
            Offset position, orientation, lookAt; // unboxed output pose
        } cameraCollision;

        struct Resin
        {
            Offset refreshViewOperand, gameObjectOperand;
            Offset inventorySlotOperand, inventoryCountCall;
            Offset listFieldOperand;
        } resin;

        struct DomainMap
        {
            Offset dailyTypeCall;
            Offset typeModulesLoad, guardModulesLoad;
            Offset sceneSlot, transitionSlot, dungeonSlot;
            Offset sceneRootToScene, sceneToScript, scriptState, sceneState;
            Offset transitionRootToObject, transitionState, transitionDungeonId;
            Offset dungeonId;
        } domainMap;

        struct Cooking
        {
            Offset pageContext, contextFire;
            Offset skipPotCode[3]; // instruction that selects the branch without a cooking pot
            Offset fireStateOperand, fireParamOperand, submitCall;
        } cooking;

        struct Expedition
        {
            Offset submitCall;
        } expedition;

        // Position in HideOtherPaimon.
        struct Paimon
        {
            Offset hideGateCheck;
        } paimon;

        struct AntiCensor
        {
            Offset selectBundleJump; // from AssetRegionCompare
        } antiCensor;

        struct Cloud
        {
            struct Switcher
            {
                Offset ps5Only, sampler, secondSampler, commandRenderer;
            };

            Switcher normal, byHeight;
        } cloud;

        struct TransparentJitter
        {
            Offset setterCall;
        } transparentJitter;

        struct RenderScale
        {
            Offset scale;
            Offset targetSizes; // two pairs of 32-bit values
        } renderScale;
    };
}
