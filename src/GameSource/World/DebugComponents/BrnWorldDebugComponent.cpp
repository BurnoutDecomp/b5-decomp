#define CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/DebugComponents/BrnWorldDebugComponent.cpp"
#include "GameSource/World/DebugComponents/BrnWorldDebugComponent.h"

#include "GameSource/Director/Camera/Camera.h"
#include "GameSource/Director/Camera/Utils/BrnDebugController.h"
#include "GameSource/World/BrnWorldModule.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "rw/math/vpu/vector3_operation.h"

namespace BrnWorld
{
// DWARF cpp:31-41: the class-static constants, emitted by ARTIST in this order at 0x820CA5D8..0x820CA5F8.
const f32 WorldDebugComponent::KF_MPS_TO_MPH = 2.2369363f;   // object 0x820CA5D8 (0x400F29F7)
const f32 WorldDebugComponent::KF_MPH_TO_MPS = 0.44703999f;   // object 0x820CA5DC (FireGun 0x827B1C34)

const f32 WorldDebugComponent::KF_TEXT_POSITION_SCREEN_X = 30.0f;   // object 0x820CA5E0
const f32 WorldDebugComponent::KF_TEXT_POSITION_SCREEN_Y = 30.0f;   // object 0x820CA5E4
const f32 WorldDebugComponent::KF_TEXT_HEIGHT = 10.0f;   // object 0x820CA5E8
const f32 WorldDebugComponent::KF_TEXT_LINE_HEIGHT = 20.0f;   // object 0x820CA5EC

const f32 WorldDebugComponent::KF_VELOCITY_MIN = 0.0f;   // object 0x820CA5F0
const f32 WorldDebugComponent::KF_VELOCITY_MAX = 500.0f;   // object 0x820CA5F4
const f32 WorldDebugComponent::KF_VELOCITY_STEP = 10.0f;   // object 0x820CA5F8

namespace
{
    // KU_WHITE retired (no DWARF name): its 2 use(s) spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave

    const char KAC_INACTIVE_TEXT[2][255] =
    {
        "- Vehicle Cannon -",
        "Hold B or Circle to control cannnon"
    };

    char KAC_ACTIVE_TEXT[5][255] =
    {
        "Press right shoulder button to prime",
        "Press right trigger to fire",
        "Left shoulder/trigger to control velocity",
        "",
        "Press d-pad down to clear"
    };

    typedef BrnDirector::Camera::Utils::DebugController CameraDebugController;

    const CameraDebugController* AsCameraDebugController(
        const BrnWorldIO::DebugController* lpController)
    {
        CGS_STATIC_ASSERT((sizeof(BrnWorldIO::DebugController) == sizeof(CameraDebugController)),
                      "the world IO controller is the director debug-controller snapshot");
        return reinterpret_cast<const CameraDebugController*>(lpController);
    }
}

// @0x827B1828.
void WorldDebugComponent::Construct(WorldModule* lpWorldModule)
{
    CgsDev::DebugComponent::Construct();   // ARTIST 0x827B1844 (folded at 0x8284CB38)
    CGS_ASSERT_AT(lpWorldModule != 0, "lpWorldModule != NULL", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 75);

    mpWorldModule = lpWorldModule;
    mfVehicleVelocity = 100.0f;
    mbShowTarget = false;
    mbHaveDebugController = false;
    mbVehicleGunIsPrimed = false;
    mVehiclePosition.SetZero();
    mVehicleDirection.SetZero();
    // mbAIDrivesPlayer (+0x44) is not written here: ARTIST's Construct ends with the two vector
    // stores (0x827B1898/0x827B18A0).
}

// @0x827DD1F0.
const char* WorldDebugComponent::GetName() const
{
    return "World Module";
}

bool WorldDebugComponent::IsSimple() const
{
    return false;
}

// @0x827BF4A8.
void WorldDebugComponent::OnActivate()
{
    CgsDev::DebugComponent::OnActivate();

    RegisterVariable(&mbAIDrivesPlayer, "AI Drives Player");
    SetChangeCallback(&mbAIDrivesPlayer, &WorldDebugComponent::AIDrivesPlayerChanged, this);

    RegisterVariable(&mbShowTarget, "Vehicle Cannon", "Activate Cannon");
    RegisterVariable(&mfVehicleVelocity, "Vehicle Cannon/Controls", "Velocity (mph)");
    SetRange(&mfVehicleVelocity, KF_VELOCITY_MIN, KF_VELOCITY_MAX);
    SetStep(&mfVehicleVelocity, KF_VELOCITY_STEP);
    RegisterFunction(&WorldDebugComponent::PrimeGunCallback, this, "Vehicle Cannon/Controls", "Prime");
    RegisterFunction(&WorldDebugComponent::FireGunCallback, this, "Vehicle Cannon/Controls", "Fire");
    RegisterFunction(&WorldDebugComponent::UnPrimeGunCallback, this, "Vehicle Cannon/Controls", "Clear");

    RegisterVariable(&mpWorldModule->mbStoreKBEachFrame, "", "Store data each frame");
    RegisterVariable(&mpWorldModule->mnDEBUGKBToStoreEachFrame, "", "KB to dump each frame");
    RegisterFunction(&WorldDebugComponent::ClearStoredFile, this, "Dumped file to hd", "Delete");

    RegisterFunction(&WorldDebugComponent::TriggerCollWorldInvalidate, this, "Collision", "Invalidate");
    RegisterFunction(&WorldDebugComponent::TriggerCollWorldValidate, this, "Collision", "Validate");

    RegisterVariable(&mpWorldModule->mb30hzEnvironmentMap, "Graphics", "Render environment map at 30hz");
    RegisterVariable(&mpWorldModule->mbForceOnlyBackdrops, "Graphics", "Force only backdrops");
    RegisterVariable(&mpWorldModule->mbRenderBackdrops, "Graphics", "Enable backdrop rendering");

    RegisterVariable(&mpWorldModule->mfCarKeyLightMultiplier, "Graphics", "Vehicle key light multiplier");
    SetRange(&mpWorldModule->mfCarKeyLightMultiplier, 0.0f, 10.0f);
    SetStep(&mpWorldModule->mfCarKeyLightMultiplier, 0.025f);
    RegisterVariable(&mpWorldModule->mfCarAmbientLightMultiplier, "Graphics", "Vehicle ambient light multiplier");
    SetRange(&mpWorldModule->mfCarAmbientLightMultiplier, 0.0f, 10.0f);
    SetStep(&mpWorldModule->mfCarAmbientLightMultiplier, 0.025f);

    RegisterVariable(&mpWorldModule->mShaderLodInfo.mbUseShaderLod, "Graphics/ShaderLOD", "Use shader LOD");
    RegisterVariable(&mpWorldModule->mShaderLodInfo.mfShaderLod1NearDistance,
                     "Graphics/ShaderLOD", "LOD1 distance thresh");
    RegisterVariable(&mpWorldModule->mShaderLodInfo.miEnvMapTechnique,
                     "Graphics/ShaderLOD", "Env map technique");
    RegisterVariable(&mpWorldModule->mShaderLodInfo.miOverrideTechnique,
                     "Graphics/ShaderLOD", "Override technique");
}

void WorldDebugComponent::OnRegister()
{
    CgsDev::DebugComponent::OnRegister();
}

// @0x827BF818.
void WorldDebugComponent::Update(const BrnWorldIO::DebugController* lpDebugControls)
{
    if (mbAIDrivesPlayer)
    {
        const EActiveRaceCarIndex lePlayerARCIndex = mpWorldModule->meLocalPlayerActiveRaceCarIndex;
        CGS_ASSERT_AT(lePlayerARCIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                   "lePlayerARCIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 166);
        CGS_ASSERT_AT(lePlayerARCIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                   "lePlayerARCIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 167);
        // ARTIST 0x827BF894..0x827BF8AC performs the store after the asserts.
        mpWorldModule->maeCarControls[lePlayerARCIndex] = BrnWorld::E_CAR_CONTROL_AI_MODULE;
    }

    mbHaveDebugController = AsCameraDebugController(lpDebugControls)->GetIsPressed(CameraDebugController::E_CONTROL_RIGHT_BUTTON);
    if (!mbHaveDebugController)
        return;

    if (AsCameraDebugController(lpDebugControls)->GetJustPressed(CameraDebugController::E_CONTROL_LOWER_TRIGGER_LEFT))
    {
        mfVehicleVelocity += KF_VELOCITY_STEP;
        if (mfVehicleVelocity > KF_VELOCITY_MAX)
            mfVehicleVelocity = KF_VELOCITY_MAX;
    }
    if (AsCameraDebugController(lpDebugControls)->GetJustPressed(CameraDebugController::E_CONTROL_UPPER_TRIGGER_LEFT))
    {
        mfVehicleVelocity -= KF_VELOCITY_STEP;
        if (mfVehicleVelocity < KF_VELOCITY_MIN)
            mfVehicleVelocity = KF_VELOCITY_MIN;
    }
    if (AsCameraDebugController(lpDebugControls)->GetJustPressed(CameraDebugController::E_CONTROL_UPPER_TRIGGER_RIGHT))
        PrimeGun();
    if (AsCameraDebugController(lpDebugControls)->GetJustPressed(CameraDebugController::E_CONTROL_LOWER_TRIGGER_RIGHT))
        FireGun();
    if (AsCameraDebugController(lpDebugControls)->GetJustPressed(CameraDebugController::E_CONTROL_DOWN_DPAD))
        UnPrimeGun();
}

void WorldDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
{
    if (mbVehicleGunIsPrimed)
        DrawVehicleGun(lpDisplay);
    if (mbShowTarget)
        DrawTarget(lpDisplay);
}

// @0x827BFAA8.
void WorldDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpDisplay)
{
    if (mbShowTarget == true)
        DrawInactiveMessage(lpDisplay);
    if (mbHaveDebugController == true)
        DrawActiveMessage(lpDisplay);
}

// @0x827B18C0.
void WorldDebugComponent::DrawVehicleGun(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    // ARTIST 0x827B1968..0x827B1998 / 0x827B1A58..0x827B1A7C: splat(velocity) * direction, then the
    // SDK Vector3 / float reciprocal (vrefp + two Newton steps), i.e. (direction * velocity) / n.
    u32 luCount;
    Vector3 lCirclePosition;
    const Vector3 lCirclePositionIncremement = mVehicleDirection * mfVehicleVelocity / 100.0f;
    f32 lCircleRadius;
    for (luCount = 0; luCount <= 10; ++luCount)
    {
        lCirclePosition = mVehiclePosition + lCirclePositionIncremement * static_cast<f32>(luCount);
        lCircleRadius = 0.1f - static_cast<f32>(luCount) * 0.0080000004f;   // 0.1f 0x82004014, 0.008f 0x82057448
        lpDisplay->DrawHollowSphere(lCirclePosition, lCircleRadius, rw::RGBA(255, 255, 255, 255));
    }

    lpDisplay->DrawLine(mVehiclePosition, mVehiclePosition + mVehicleDirection * mfVehicleVelocity / 10.0f,   // 10.0f 0x82004A20
                        rw::RGBA(255, 255, 255, 255));
}

void WorldDebugComponent::DrawTarget(CgsDev::Debug3DImmediateRender* lpDisplay) const
{
    const BrnDirector::Camera::Camera* lpCamera = &mpWorldModule->mLastCameraInput;
    lpDisplay->DrawHollowSphere(lpCamera->GetTransform().Pos() + lpCamera->GetTransform().At(),
                                0.01f, rw::RGBA(255, 255, 255, 255));
}

// @0x827B1AA8.
void WorldDebugComponent::DrawInactiveMessage(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    u8  luCount;
    f32 lfScreenY = KF_TEXT_POSITION_SCREEN_Y;
    for (luCount = 0; luCount < 2; ++luCount)
    {
        lpDisplay->DrawText(KAC_INACTIVE_TEXT[luCount], KF_TEXT_POSITION_SCREEN_X,
                            lfScreenY, KF_TEXT_HEIGHT, rw::RGBA(255, 255, 255, 255));
        lfScreenY += KF_TEXT_LINE_HEIGHT;
    }
}

// @0x827B1B30.
void WorldDebugComponent::DrawActiveMessage(CgsDev::Debug2DImmediateRender* lpDisplay) const
{
    CgsCore::SPrintf(KAC_ACTIVE_TEXT[3], 255, "Velocity: %.1f", mfVehicleVelocity);
    // DWARF :381-382 locals; ARTIST pools the text constants as literals (30.0f 0x820CA5E4,
    // 10.0f 0x82004A20, 20.0f 0x820CA5A8, 70.0f 0x820051BC) instead of reading the KF_ objects.
    u8  luCount;
    f32 lfScreenY = 70.0f;
    for (luCount = 0; luCount < 5; ++luCount)
    {
        lpDisplay->DrawText(KAC_ACTIVE_TEXT[luCount], KF_TEXT_POSITION_SCREEN_X,
                            lfScreenY, KF_TEXT_HEIGHT, rw::RGBA(255, 255, 255, 255));
        lfScreenY += KF_TEXT_LINE_HEIGHT;
    }
}

void WorldDebugComponent::PrimeGun()
{
    mbVehicleGunIsPrimed = true;
    // DecFIGS :412 records the transform copy. ARTIST 0x827B1DA4-0x827B1DB0
    // loads both rows before updating the two vehicle vectors.
    rw::math::vpu::Matrix44Affine lCameraToWorldTransform;
    lCameraToWorldTransform = mpWorldModule->mLastCameraInput.GetTransform();
    mVehicleDirection = lCameraToWorldTransform.At();
    mVehiclePosition = lCameraToWorldTransform.Pos();
}

void WorldDebugComponent::UnPrimeGun()
{
    mbVehicleGunIsPrimed = false;
    mpWorldModule->mRaceCarEntityModule.DEBUG_mbCleanDebugRaceCarThisFrame = true;
}

// @0x827B1BD0. ARTIST publishes the named race-car-module request but has no
// reader for it in the final image; preserve that shipped producer exactly.
void WorldDebugComponent::FireGun()
{
    if (!mbVehicleGunIsPrimed)
        return;

    mpWorldModule->mRaceCarEntityModule.DEBUG_mbSpawnDebugRaceCarThisFrame = true;
    mpWorldModule->mRaceCarEntityModule.DEBUG_mDebugRaceCarPosition = mVehiclePosition;
    mpWorldModule->mRaceCarEntityModule.DEBUG_mDebugRaceCarDirection = mVehicleDirection;
    mpWorldModule->mRaceCarEntityModule.DEBUG_mfDebugRaceCarVelocity = mfVehicleVelocity * KF_MPH_TO_MPS;
}

void WorldDebugComponent::ClearStoredFile(void*)
{
    // Empty in ARTIST (folded with the shared empty-function body).
}

void WorldDebugComponent::UnPrimeGunCallback(void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 477);
    static_cast<WorldDebugComponent*>(lpThis)->UnPrimeGun();
}

void WorldDebugComponent::PrimeGunCallback(void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback",
                         CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 493);
    static_cast<WorldDebugComponent*>(lpThis)->PrimeGun();
}

void WorldDebugComponent::FireGunCallback(void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 509);
    static_cast<WorldDebugComponent*>(lpThis)->FireGun();
}

void WorldDebugComponent::TriggerCollWorldValidate(void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 525);
    static_cast<WorldDebugComponent*>(lpThis)->mpWorldModule->mWorldEntityModule.mbDebugTriggerValidate = true;
}

void WorldDebugComponent::TriggerCollWorldInvalidate(void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 541);
    static_cast<WorldDebugComponent*>(lpThis)->mpWorldModule->mWorldEntityModule.mbDebugTriggerInvalidate = true;
}

// @0x827B1FC0.
void WorldDebugComponent::AIDrivesPlayerChanged(void*, void* lpThis)
{
    CGS_ASSERT_STREAM_AT(lpThis != 0, "Invalid data in the callback",
                         CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 562);

    WorldDebugComponent* lpWorldDebugComponent = static_cast<WorldDebugComponent*>(lpThis);
    const EActiveRaceCarIndex lePlayerARCIndex = lpWorldDebugComponent->mpWorldModule->meLocalPlayerActiveRaceCarIndex;
    CGS_ASSERT_AT(lePlayerARCIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "lePlayerARCIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 567);
    CGS_ASSERT_AT(lePlayerARCIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "lePlayerARCIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_UNITY_BRNWORLDDEBUGCOMPONENT_CPP_FILE, 568);
    // ARTIST 0x827B20AC branches on mbAIDrivesPlayer after the index assertions.
    if (lpWorldDebugComponent->mbAIDrivesPlayer)
    {
        lpWorldDebugComponent->mpWorldModule->maeCarControls[lePlayerARCIndex] = BrnWorld::E_CAR_CONTROL_AI_MODULE;
        lpWorldDebugComponent->mpWorldModule->mAIModule.mbAIPlayerInvulnerable = false;
    }
    else
    {
        lpWorldDebugComponent->mpWorldModule->maeCarControls[lePlayerARCIndex] = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
        lpWorldDebugComponent->mpWorldModule->mAIModule.mbAIPlayerInvulnerable = true;
    }
}

// [PC HARNESS, NOT X360] -- see the header. The debug menu's toggle, driven from the harness:
// the member store the menu would make, then the console's own callback.
void WorldDebugComponent::HarnessSetAIDrivesPlayer(bool lbEnabled)
{
    mbAIDrivesPlayer = lbEnabled;
    AIDrivesPlayerChanged(0, this);
}
}
