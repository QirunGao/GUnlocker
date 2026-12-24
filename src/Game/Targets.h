/*
Part of GUnlocker, derived from FufuLauncher.UnlockerIsland.
Licensed under the AGPL-3.0 License.
*/
#pragma once

// Every position in the game that GUnlocker reads, calls or hooks. Features name a
// target; the module of the running executable knows where it is.
// Targets that no feature names are verified only: they confirm the object layout or the
// register use that a feature relies on.
#define GAME_TARGETS(X) \
    X(GetFrameCount) \
    X(SetFrameCount) \
    X(SetSyncCount) \
    X(ChangeFOV) \
    X(DisplayFog) \
    X(FindGameObject) \
    X(SetActive) \
    X(GetActive) \
    X(GetName) \
    X(StringNew) \
    X(QuestBanner) \
    X(SetupPlayerProfilePage) \
    X(UpdateInnerTarget) \
    X(PlayerPerspective) \
    X(EventCamera) \
    X(AvatarPaimonAppear) \
    X(HideOtherPaimon) \
    X(PaimonSummonGate) \
    X(PaimonHideCall) \
    X(InputRoot) \
    X(SwitchInput) \
    X(CameraCurrent) \
    X(AllCameras) \
    X(ComponentTransform) \
    X(GetPosition) \
    X(SetPosition) \
    X(SetRotation) \
    X(CheckCanEnter) \
    X(OpenTeam) \
    X(TeamTimers) \
    X(TeamReady) \
    X(CraftPartner) \
    X(CraftEntry) \
    X(CheckCanOpenMap) \
    X(ClockPageOk) \
    X(ClockPageFinish) \
    X(ClockPageBack) \
    X(DamageText) \
    X(DamageColorA) \
    X(DamageColorB) \
    X(DamageColor1) \
    X(DamageColor3) \
    X(SetupResinList) \
    X(ResinListRead) \
    X(RefreshResinList) \
    X(RefreshView) \
    X(SetupCall) \
    X(ResinSetupView) \
    X(ViewObject) \
    X(ViewStore) \
    X(RefreshJump) \
    X(ResinContextShow) \
    X(ResinContextDisable) \
    X(InventoryChanged) \
    X(BagSlotUpdate) \
    X(InventoryRead) \
    X(ItemCount) \
    X(SourceEntry) \
    X(GuardCall) \
    X(SourceGuard) \
    X(DungeonTypeCheck) \
    X(DailyFightCall) \
    X(ViewInput) \
    X(InputFilter) \
    X(ViewDispatch) \
    X(DispatchGate) \
    X(DispatchConvert) \
    X(HorizontalSensitivity) \
    X(VerticalSensitivity) \
    X(DeltaTime) \
    X(SendEvent) \
    X(BlenderTick) \
    X(BlendTimers) \
    X(CollisionTick) \
    X(CollisionGuard) \
    X(CollisionLookAt) \
    X(DistanceCollect) \
    X(DistanceConfig) \
    X(DistanceWrite) \
    X(InitializeRadius) \
    X(RadiusWrite) \
    X(IsRadiusMode) \
    X(UnderwaterPre) \
    X(UnderwaterMain) \
    X(UnderwaterPost) \
    X(UnderwaterClear) \
    X(CookHandler) \
    X(CookEntity) \
    X(CookPage) \
    X(CookFire) \
    X(CookFireParam) \
    X(CookSubmit) \
    X(ShowPage) \
    X(Expedition) \
    X(ExpeditionParse) \
    X(ExpeditionSubmit) \
    X(AssetReader) \
    X(HashRead) \
    X(RegionDecision) \
    X(AssetRegionCompare) \
    X(ResourceIdentifier) \
    X(PackResource) \
    X(CloudUse) \
    X(CloudUseByHeight) \
    X(TransparentJitterSetter) \
    X(TransparentJitterCall)

namespace Game
{
    enum class Target
    {
#define X(name) name,
        GAME_TARGETS(X)
#undef X
        Count
    };

    const char* Name(Target target);
}
