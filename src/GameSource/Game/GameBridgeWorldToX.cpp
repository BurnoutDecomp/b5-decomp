// ============================================================================
// b5-decomp/src/GameSource/Game/GameBridgeWorldToX.cpp
//
// BrnGame::BrnGameModule::BridgeWorldToDirector  @ X360 0x823E3AB0
//
// ⭐ THE WORLD -> DIRECTOR SEAM. This is the ONLY caller of
// DirectorIO::InputBuffer::SetRaceCarInfo @0x823B2B30 anywhere in the image, i.e. the only
// way a race car's pose ever reaches the director's cameras. Until it existed, the director
// input's mRaceCarInfo[8] stayed at whatever DoUpdate_Director's zero-fill left, so every
// VehicleRef the camera behaviours resolve pointed at a zero transform -- an ORIGIN camera.
//
// SIGNATURE (recovered from the ASM, not from a stub -- the dropped-argument rule):
//   IDA's prototype claims sixteen parameters. The prologue @0x823E3AC8..0x823E3AD8 is
//   `mr r28,r3 / mr r26,r4 / mr r29,r5` and nothing in the body reads r6..r10; a9..a16 are
//   IDA's names for stack slots the body re-uses as locals ("local variable allocation has
//   failed" is printed above its own output). The caller DoUpdate_Director @0x823E8DE0
//   passes (this, a4, a7), and ITS caller DoUpdate @0x823F0AF8 supplies a4 = the
//   DirectorIO::InputBuffer created for this sub-step and a7 = the BrnWorldIO::
//   UpdateOutputBuffer -- which DoUpdate creates ONCE per sub-step and threads through
//   every leg. So: (InputBuffer* lpDirectorInput, const UpdateOutputBuffer* lpWorldOutput).
//
// CONSOLE BODY, in order:
//    1. mDirectorBridgeSerialiser.Lock()
//    2. mbPlayerCarCrashing = active->IsPlayerCarActive() && active->IsPlayerCarCrashing()
//    3. if (!active->IsPlayerCarActive())  { input->SetPlayerCarIndex(INVALID); }
//       else act on the replay state (see the body)
//    4. publish the traffic-director interface (one u16 + a 3588-byte block)
//    5. publish the world-entity status interface (5 bytes)
//    6. NewVehicleEvent<50>::Append(input->GetVehicleInputInterface(),
//                                   world->GetDirectorVehicleInputInterface())
//    7. input->AppendContacts(world->GetContactSpyInterface())
//    8. XMemCpy(input + 16, world->GetRaceCarGlobalOutputInterface(), 2416)
//    9. input->SetPlayerCarIndex(world->GetPlayerActiveRaceCarIndex())
//   10. FOR EACH of the 8 active slots that is active: build a stack VehicleInfo
//       (RaceCarState + AABB + hardest-impact + engine flag) and input->SetRaceCarInfo(i, it)
//       -- the hardest impact is the car's strongest contact-spy contact this frame (squared
//       |mNormalStress|, its normal and stress), which every gameplay camera shakes by
//   11. FOR EACH of the 8 slots: input->SetCrashingCentreOfMass(i, IDENTITY)
//   12. mfPlayerBoostPercentage = boost.mfBoostAmount / boost.mfMaxBoost  (0 if max ~= 0)
//   13. build the 48-byte PlayerCrashInfo block from the vehicle manager's crash queue
//   14. input->mbWorldWantsDebugControllerFocus = world output focus byte (all paths)
//   15. mDirectorBridgeSerialiser.Unlock()
//
// ⚠️ CONSOLE ODDITIES REPRODUCED, NOT FIXED:
//   * step 10 clears mbHasCrashingCenterOfMass in the staged VehicleInfo and step 11 then
//     sets it TRUE for all eight slots (SetCrashingCentreOfMass @0x823B2CA8 stores 1 at
//     element+0x4E5). So the flag is always true and the matrix is always identity unless
//     something else republishes it. That is what the console does.
//   * the console never writes mbHardestImpactIsAgainstWorld (VehicleInfo +0x4E4): the stack VehicleInfo's byte at that
//     offset is whatever was there before. Neither does this body.
//   * the console seeds mHardestNormalStressNormal from the .rdata vector at 0x82181510, which
//     x360rd reads as (0.0, 1.0, 0.0, 0.0) -- world up. (The old note here said the 16 bytes
//     "cannot be read"; they can, from the image, and the seed is now the console's.)
//
// ✅ RaceCarState +4 DRIFT -- SETTLED AND FIXED (2026-08-01, physics wave 1). The extra four
// bytes were mCarAssetAttribKey: it is EIGHT bytes, not four. Proof and the full corroborating
// field table live in BrnVehicleEvents.h's RaceCarState banner (the producer,
// VehicleOutputInterface::UpdateRaceCarState @0x825EC808, stores it with `std` at state+960 and
// then lands all fourteen following scalars exactly where the committed offsets now say).
// The committed member offsets below are therefore CONSOLE-EXACT as of that fix, and this
// function's own `*(state + 968)` entity-id reads are now literally mEntityId @968.
// The historical measurement that bounded it is kept for provenance:
//
// (HISTORICAL) This function's thirteen
// rw::math::IsValid asserts name the exact fields they check, so their X360 offsets pin the
// X360-vs-PS3 member drift the pose wave measured:
//     448 mAboveGroundTestResult.mIntersectionPosition   == committed 448  (no drift)
//     464 ...mIntersectionNormal                         == committed 464  (no drift)
//     480 ...mfVerticalDistance                          == committed 480  (no drift)
//     496 mTransform, 816 mLinearVelocity, 832 mAngularVelocity           (no drift)
//     988 mfUpShiftRPM   -> committed  984      \
//     992 mfDownShiftRPM -> committed  988       |
//     972 mfSpeedMPH     -> committed  968       | uniform +4
//     980 mfMaxBoostSpeedMPH -> committed 976    |
//    1020 mfAbsDriftScale -> committed 1016      |
//    1024 mfTimeDrifting -> committed 1020       |
//    1028 mfTimeInAir    -> committed 1024       |
//    1032 mfGas          -> committed 1028       |
//    1036 mfBrake        -> committed 1032       |
//    1044 mfSteering     -> committed 1040      /
// and this function's own `*(state + 968)` entity-id reads (the deformation + contact-spy
// lookups) are committed mEntityId @964, also +4. mHalfExtent @848 is read at 848 -- exact.
// ⇒ the extra four X360 bytes sit between mHalfExtent (848) and mEntityId (964), i.e. inside
// the mComOffset / mSlamEffect / mShuntEffect / mCarAssetAttribKey run. That OVERTURNS the
// pose wave's recorded bound ("between mfBrake @1032 and mi8Gear @1088"), which was only ever
// an upper bound. Nothing here depends on it: every access is by NAME.
// (END HISTORICAL -- the bound was correct and the culprit was the last name in that run.)
// ============================================================================

#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Game/GameBridgeWorldToX.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                            // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"           // DirectorIO::InputBuffer
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"                // Camera::VehicleInfo
#include "GameSource/World/BrnWorldModuleIO.h"                                // BrnWorldIO::UpdateOutputBuffer
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.h"  // EffectsIO::DispatchInputBuffer (BridgeWorldToEffects_Dispatch)
#include "GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.h"                  // BrnWorldIO::DispatchOutputBuffer (same)
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"                     // Io::RootInputBuffer (BridgeWorldToSound; phase C3b)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"      // RaceCarState

#include <cstring>   // std::memcpy
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"         // VecFloat, MaskScalar, IsValid(VecFloat), Select
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"          // ContactSpyInterface / RaceCarContactQueue / BaseContact (the hardest-impact leg)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h" // VehicleManagerOutputInterface::RaceCarCrashEventQueue (step 13)
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"          // VolumeInstanceId entity-word geometry (step 13)
#include "GameSource/World/BrnEntityTypes.h"                                  // E_ENTITYTYPE_* (step 13 owner switch)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // mpDeformationState (the deformed-AABB arm)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"          // DeformationState::GetCarStateFromEntityId / CarState
#include "rw/math/vpu/vector3_operation.h"       // rw::math::vpu::IsValid / IsZero / operator- / MagnitudeSquared
#include "rw/math/vpu/matrix44affine_operation.h"// rw::math::vpu::IsValid(Matrix44Affine)
#include "rw/math/fpu/scalar_operation.h"        // rw::math::fpu::IsValid(float)
// [gateui] BridgeWorldToGameState's destination buffer + the AI-car interface it copies.
#include "GameSource/GameState/BrnGameStateModuleIO.h"                          // GameStateModuleIO::PostWorldInputBuffer
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h"               // BrnAI::AIModuleIO::AICarOutputInterface

#define CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeWorldToX.cpp"

namespace BrnGame
{

    void BrnGameModule::BridgeWorldToDirector(
            BrnDirector::DirectorIO::InputBuffer* lpDirectorInputBuffer,
            const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
    {
        using namespace BrnWorld::RaceCarEntityModuleIO;
        using namespace BrnPhysics::ContactSpy;

        mDirectorBridgeSerialiser.Lock();

        if (lpWorldOutput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive()
            && lpWorldOutput->GetActiveRaceCarOutputInterface()->IsPlayerCarCrashing())
        {
            mbPlayerCarCrashing = true;
        }
        else
        {
            mbPlayerCarCrashing = false;
        }

        if (!lpWorldOutput->GetActiveRaceCarOutputInterface()->IsPlayerCarActive())
        {
            lpDirectorInputBuffer->SetPlayerCarIndex(E_ACTIVE_RACE_CAR_INDEX_INVALID);
        }
        else if (mDirectorBridgeSerialiser.GetMode() == BrnReplays::BaseSerialiser::E_MODE_IDLE
                 || mDirectorBridgeSerialiser.IsRecording())
        {
            const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface =
                lpWorldOutput->GetActiveRaceCarOutputInterface();
            EActiveRaceCarIndex lePlayerCarIndex = lpWorldOutput->GetPlayerActiveRaceCarIndex();
            CGS_ASSERT_AT(lpActiveRaceCarInterface->IsPlayerCarActive(), "Player race car index not active",
                          CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 66);

            lpDirectorInputBuffer->SetTrafficOutputInterface(lpWorldOutput->GetTrafficDirectorOutputInterface());
            lpDirectorInputBuffer->SetWorldStatusInterface(*lpWorldOutput->GetWorldEntityStatusInterface());
            lpDirectorInputBuffer->GetVehicleInputInterface()->Append(lpWorldOutput->GetDirectorVehicleInputInterface());
            lpDirectorInputBuffer->AppendContacts(lpWorldOutput->GetContactSpyInterface());

            const RCEntityGlobalRaceCarOutputInterface* lpGlobalRaceCarInterface =
                lpWorldOutput->GetRaceCarGlobalOutputInterface();
            lpDirectorInputBuffer->SetGlobalRaceCarInterface(lpGlobalRaceCarInterface);

            lpDirectorInputBuffer->SetPlayerCarIndex(lePlayerCarIndex);
            mDirectorBridgeSerialiser.WriteActivePlayerIndex(lePlayerCarIndex);

            const ContactSpyData::RaceCarContactQueue* lpCarContacts = NULL;
            if (lpWorldOutput->GetContactSpyInterface()->IsValid())
            {
                lpCarContacts = lpWorldOutput->GetContactSpyInterface()->GetRaceCarContacts();
            }

            const BrnWorldIO::UpdateOutputBuffer::DeformationOutputInterface* lpDeformationOutputInterface =
                lpWorldOutput->GetDeformationOutputInterface();

            EActiveRaceCarIndex leActiveRaceCarIndex;
            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                bool lbIsActive = lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex);
                mDirectorBridgeSerialiser.WriteVehicleActive(leActiveRaceCarIndex, lbIsActive);

                if (lbIsActive)
                {
                    BrnDirector::Camera::VehicleInfo lVehicleInfo;

                    const BrnPhysics::Vehicle::RaceCarState* lpState =
                        lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex);
                    CGS_ASSERT_AT(lpState != NULL, "lpState != NULL", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 110);

                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpState->mTransform), "rw::math::IsValid(lpState->mTransform)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 112);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpState->mLinearVelocity), "rw::math::IsValid(lpState->mLinearVelocity)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 113);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpState->mAngularVelocity), "rw::math::IsValid(lpState->mAngularVelocity)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 114);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfSpeedMPH)), "rw::math::IsValid(lpState->mfSpeedMPH)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 115);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfMaxBoostSpeedMPH)), "rw::math::IsValid(lpState->mfMaxBoostSpeedMPH)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 116);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfAbsDriftScale)), "rw::math::IsValid(lpState->mfAbsDriftScale)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 117);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpState->mAboveGroundTestResult.mIntersectionNormal), "rw::math::IsValid(lpState->mAboveGroundTestResult.mIntersectionNormal)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 118);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(lpState->mAboveGroundTestResult.mIntersectionPosition), "rw::math::IsValid(lpState->mAboveGroundTestResult.mIntersectionPosition)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 119);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mAboveGroundTestResult.mfVerticalDistance)), "rw::math::IsValid(lpState->mAboveGroundTestResult.mfVerticalDistance)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 120);

                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfGas)), "rw::math::IsValid(lpState->mfGas)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 122);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfBrake)), "rw::math::IsValid(lpState->mfBrake)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 123);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfSteering)), "rw::math::IsValid(lpState->mfSteering)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 124);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfTimeInAir)), "rw::math::IsValid(lpState->mfTimeInAir)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 125);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfTimeDrifting)), "rw::math::IsValid(lpState->mfTimeDrifting)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 126);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfDownShiftRPM)), "rw::math::IsValid(lpState->mfDownShiftRPM)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 127);
                    CGS_ASSERT_AT(rw::math::vpu::IsValid(VecFloat(lpState->mfUpShiftRPM)), "rw::math::IsValid(lpState->mfUpShiftRPM)", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 128);

                    lVehicleInfo.mfHardestImpact = 0.0f;
                    lVehicleInfo.mHardestNormalStressNormal = rw::math::vpu::GetVector3_YAxis();
                    lVehicleInfo.mHardestNormalStress.SetZero();
                    lVehicleInfo.mbEngineOn = lpActiveRaceCarInterface->IsRaceCarEngineOn(leActiveRaceCarIndex)
                                           || lpActiveRaceCarInterface->IsRaceCarEngineStarting(leActiveRaceCarIndex);

                    // The deformed box while the deformation module knows the car, its undamaged extents otherwise.
                    CgsGeometric::AxisAlignedBox lBox;
                    if (lpDeformationOutputInterface->GetDeformationState()
                        && lpDeformationOutputInterface->GetDeformationState()->GetCarStateFromEntityId(lpState->mEntityId))
                    {
                        lBox = *lpDeformationOutputInterface->GetDeformationState()->GetCarStateFromEntityId(lpState->mEntityId)->GetDeformedBBox();
                    }
                    else
                    {
                        lBox.Set(-lpState->mHalfExtent, lpState->mHalfExtent);
                    }
                    lVehicleInfo.mAABB.Set(lBox.GetMin(), lBox.GetMax());
                    CGS_ASSERT_AT(!rw::math::vpu::IsZero(lVehicleInfo.mAABB.Max() - lVehicleInfo.mAABB.Min()),
                                  "!rw::math::IsZero(lVehicleInfo.mAABB.Max() - lVehicleInfo.mAABB.Min())", CGS_ARTIST_UNITY_GAMEBRIDGEWORLDTOX_CPP_FILE, 148);

                    // The car's hardest contact of the frame, by the squared length of its normal stress.
                    const ContactSpyRunData* lpRunData;
                    if (lpWorldOutput->GetContactSpyInterface()->IsValid())
                    {
                        lpRunData = lpWorldOutput->GetContactSpyInterface()->GetRaceCarContactRunList()->GetRunDataWithEntityID(lpState->mEntityId);
                        if (lpRunData)
                        {
                            s32 liIndex;
                            VecFloat lvHardestImpactSq = rw::math::vpu::GetVecFloat_Zero();
                            for (liIndex = 0; liIndex < lpRunData->GetRunLength(); liIndex++)
                            {
                                const BaseContact* lpContact = lpCarContacts->GetBaseContact(lpRunData->GetStartIndex() + liIndex);
                                VecFloat lvImpactMagnitudeSq = rw::math::vpu::MagnitudeSquared(lpContact->mNormalStress);
                                rw::math::vpu::MaskScalar lMask = rw::math::vpu::CompGreaterThan(lvImpactMagnitudeSq, lvHardestImpactSq);

                                lVehicleInfo.mHardestNormalStressNormal = rw::math::vpu::Select(lMask, lpContact->mNormal, lVehicleInfo.mHardestNormalStressNormal);
                                lVehicleInfo.mHardestNormalStress = rw::math::vpu::Select(lMask, lpContact->mNormalStress, lVehicleInfo.mHardestNormalStress);
                                lvHardestImpactSq = rw::math::vpu::Select(lMask, lvImpactMagnitudeSq, lvHardestImpactSq);
                            }
                            lVehicleInfo.mfHardestImpact = lvHardestImpactSq;
                        }
                    }

                    lVehicleInfo.mRaceCarState = *lpState;
                    lVehicleInfo.mbHasCrashingCenterOfMass = false;
                    lpDirectorInputBuffer->SetRaceCarInfo(leActiveRaceCarIndex, lVehicleInfo);
                    mDirectorBridgeSerialiser.WriteVehicleInfo(leActiveRaceCarIndex, &lVehicleInfo);
                }
            }

            Matrix44Affine laCentreOfMassTransforms[E_ACTIVE_RACE_CAR_INDEX_COUNT];
            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                laCentreOfMassTransforms[leActiveRaceCarIndex].SetIdentity();
            }
            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                lpDirectorInputBuffer->SetCrashingCentreOfMass(leActiveRaceCarIndex, laCentreOfMassTransforms[leActiveRaceCarIndex]);
                mDirectorBridgeSerialiser.WriteCentreOfMassTransform(leActiveRaceCarIndex, laCentreOfMassTransforms[leActiveRaceCarIndex]);
            }

            const BoostOutputInfo& lBoostInfo = lpWorldOutput->GetActiveRaceCarOutputInterface()->GetBoostOutputInfo();
            f32 lfBoostPercentage = 0.0f;
            if (!rw::math::fpu::IsZero(lBoostInfo.mfMaxBoost))
            {
                lfBoostPercentage = lBoostInfo.mfBoostAmount / lBoostInfo.mfMaxBoost;
            }
            lpDirectorInputBuffer->SetPlayerBoostPercentage(lfBoostPercentage);
            mDirectorBridgeSerialiser.WritePlayerBoostPercentage(lfBoostPercentage);

            BrnDirector::Camera::PlayerCrashInfo lPlayerCrashInfo;
            lPlayerCrashInfo.Construct();
            lPlayerCrashInfo.mbWrecked = lpActiveRaceCarInterface->IsPlayerWrecked();
            lPlayerCrashInfo.mbHitWater =
                lpActiveRaceCarInterface->HasCrashedIntoWater(lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex());

            // The last crash event of the player's car gives the speed and the contact; the two hard-stop flags add up.
            u32 luLoop;
            const BrnPhysics::Vehicle::VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpCrashEventQueue =
                lpWorldOutput->GetVehicleManagerOutputInterface()->GetRaceCarCrashEventQueue();
            u32 luNumCrashEvents = lpCrashEventQueue->GetLength();
            for (luLoop = 0; luLoop < luNumCrashEvents; luLoop++)
            {
                const BrnPhysics::Vehicle::RaceCarCrashEvent& lCrashEvent = lpCrashEventQueue->GetEvent(luLoop);

                if (lCrashEvent.mRaceCarVolumeInstanceID.GetEntityId() == lpActiveRaceCarInterface->GetRaceCarState(lePlayerCarIndex)->mEntityId)
                {
                    lPlayerCrashInfo.mvCollisionNormal = lCrashEvent.mCollisionNormal;
                    lPlayerCrashInfo.mvContactPoint = lCrashEvent.mContactPoint;
                    lPlayerCrashInfo.mfSpeedMPH = lCrashEvent.mfSpeedMPH;

                    if (lCrashEvent.mCrasherEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD)
                    {
                        lPlayerCrashInfo.mbHardstopVsWall = true;
                    }
                    else if (lCrashEvent.mCrasherEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
                    {
                        lPlayerCrashInfo.mbHardStopVsAI = true;
                    }
                    else if (lCrashEvent.mCrasherEntityID.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
                    {
                        lPlayerCrashInfo.mbHardStopVsAI = true;
                    }
                }
            }
            lpDirectorInputBuffer->SetPlayerCrashInfo(&lPlayerCrashInfo);
            mDirectorBridgeSerialiser.WriteCrashInfo(&lPlayerCrashInfo);
        }
        else if (mDirectorBridgeSerialiser.IsPreparing()
                 || mDirectorBridgeSerialiser.GetMode() == BrnReplays::BaseSerialiser::E_MODE_RESTORING)
        {
            mDirectorBridgeSerialiser.SetDataReady(lpWorldOutput->GetWorldEntityStatusInterface()->GetAllStreamed());
            mDirectorBridgeSerialiser.SetDataRestored(lpWorldOutput->GetWorldEntityStatusInterface()->GetAllStreamed());
        }
        else if (mDirectorBridgeSerialiser.IsPlaying())
        {
            lpDirectorInputBuffer->SetPlayerCarIndex(
                static_cast<EActiveRaceCarIndex>(mDirectorBridgeSerialiser.GetActivePlayerIndex()));

            EActiveRaceCarIndex leActiveRaceCarIndex;
            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                if (mDirectorBridgeSerialiser.GetVehicleActive(leActiveRaceCarIndex))
                {
                    lpDirectorInputBuffer->SetRaceCarInfo(leActiveRaceCarIndex, *mDirectorBridgeSerialiser.GetVehicleInfo(leActiveRaceCarIndex));
                }
            }
            for (leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 leActiveRaceCarIndex++)
            {
                lpDirectorInputBuffer->SetCrashingCentreOfMass(leActiveRaceCarIndex, *mDirectorBridgeSerialiser.GetCentreOfMassTransform(leActiveRaceCarIndex));
            }
            lpDirectorInputBuffer->SetPlayerBoostPercentage(mDirectorBridgeSerialiser.ReadPlayerBoostPercentage());
            lpDirectorInputBuffer->SetPlayerCrashInfo(mDirectorBridgeSerialiser.ReadCrashInfo());

            mDirectorBridgeSerialiser.SetDataReady(lpWorldOutput->GetWorldEntityStatusInterface()->GetAllStreamed());
            mDirectorBridgeSerialiser.SetDataRestored(lpWorldOutput->GetWorldEntityStatusInterface()->GetAllStreamed());
        }

        lpDirectorInputBuffer->SetWorldWantsDebugControllerFocus(lpWorldOutput->GetWorldWantsDebugControllerFocus());
        mDirectorBridgeSerialiser.Unlock();
    }

    // ========================================================================================
    // BrnGame::BrnGameModule::BridgeWorldToGameState
    //
    // The world -> game-state hand-off: every per-frame world product the post-world half of the
    // game state reads is copied into the post-world input buffer here. Sole caller:
    // DoUpdate_GameStatePostWorld, inside its LockBuffersForIO bracket (the post-world input
    // write-locked, the world update output read-locked) and only when update-set bit 0x20 is
    // clear. `this` is never read.
    //
    // Ten legs, in console order:
    //    1  the physics race-car crash events (the vehicle-manager output's +0x3A0 queue) appended
    //       onto the buffer's crash-event queue
    //    2  the world's game events appended onto the buffer's game-event queue
    //    3  the traffic-type responses appended onto the buffer's own queue
    //    4  the contact-spy handle copied
    //    5  the active race-car output interface copied (console XMemCpy of 0x28F0 bytes)
    //    6  the global race-car output interface copied (console XMemCpy of 0x970 bytes)
    //    7  the trigger-entity output interface copied (console memcpy of 0x410 bytes)
    //    8  the AI-car output interface copied (console memcpy of 0x14E8 bytes)
    //    9  the vehicle output interface copied with its own operator=
    //   10  every route answer the mode manager asked for becomes game event 174 on the buffer's
    //       game-event queue, after the world's own events from leg 2
    // Legs 4-8 copy by assignment: the console byte counts are console sizes, and the host
    // layouts of the active race-car interface and the contact-spy handle are wider.
    // ========================================================================================
    void BrnGameModule::BridgeWorldToGameState(
            BrnGameState::GameStateModuleIO::PostWorldInputBuffer* lpGameStateInput,
            const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
    {
        // ---- leg 1: the race-car crash events ------------------------------------------------
        lpGameStateInput->GetRaceCarCrashEventQueue()->Append(
            *lpWorldOutput->GetVehicleManagerOutputInterface()->GetRaceCarCrashEventQueue());

        // ---- leg 2: the game-event transfer ----------------------------------------------------
        // Source read-locked (`GetGameEventQueue() const`), destination write-locked
        // (`GetGameEventQueue()`). Both ends are CgsModule::VariableEventQueue<1536,16> (the game
        // state's GameEventQueue derives from it), so this is the queue's own bulk Append.
        lpGameStateInput->GetGameEventQueue()->Append(*lpWorldOutput->GetGameEventQueue());

        // ---- leg 3: the traffic-type responses ---------------------------------------------------
        lpGameStateInput->AppendTrafficTypeResponseQueue(lpWorldOutput->GetTrafficTypeResponseQueue());

        // ---- legs 4-7: the contact-spy handle and the race-car / trigger interfaces --------------
        *lpGameStateInput->GetContactSpyInterface()           = *lpWorldOutput->GetContactSpyInterface();
        *lpGameStateInput->GetActiveRaceCarOutputInterface()  = *lpWorldOutput->GetActiveRaceCarOutputInterface();
        *lpGameStateInput->GetGlobalRaceCarOutputInterface()  = *lpWorldOutput->GetRaceCarGlobalOutputInterface();
        *lpGameStateInput->GetTriggerEntityOutputInterface()  = *lpWorldOutput->GetTriggerEntityOutputInterface();

        // ---- leg 8: the AI car output interface ----------------------------------------------------
        // Both ends are the same type (BrnAI::AIModuleIO::AICarOutputInterface -- BrnWorldModuleIO.h
        // and BrnGameStateModuleIO.h both typedef it), so the member-wise copy is exact.
        *lpGameStateInput->GetAICarOutputInterface() = *lpWorldOutput->GetAICarOutputInterface();

        // ---- leg 9: the vehicle output interface -----------------------------------------------------
        *lpGameStateInput->GetVehicleOutputInterface() = *lpWorldOutput->GetVehicleOutputInterface();

        // ---- leg 10: the mode manager's route answers --------------------------------------------
        // The response count is read once; each response record is copied whole, and only those
        // owned by the mode manager (+0x140C == 2) are forwarded as { the response's event id
        // (+0x140E), the route's distance or 0.0f with no nodes }. Same write-locked destination
        // queue as leg 2 (legs 3-9 never touch it), so the world's events come first.
        const BrnAI::RouteMapModuleIO::RouteResponseQueue* lpRouteResponseOutput = lpWorldOutput->GetRouteResponseQueue();
        CGS_ASSERT_AT(lpRouteResponseOutput != 0, "lpRouteResponseOutput", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeWorldToX.cpp", 505);

        // DWARF GameBridgeWorldToX.cpp:482..514 names liIndex, liLength, lRouteReponse (sic),
        // lpRoute and lRouteInfoEvent. ARTIST stores the distance (0x823E5528) before the event
        // id (0x823E552C).
        s32 liIndex;
        const s32 liLength = lpRouteResponseOutput->GetLength();
        for (liIndex = 0; liIndex < liLength; ++liIndex)
        {
            const BrnAI::RouteMapModuleIO::RouteResponse lRouteReponse = lpRouteResponseOutput->GetEvent(liIndex);
            if (lRouteReponse.GetOwnerId() == BrnAI::RouteMapModuleIO::E_OWNER_MODE_MANAGER)
            {
                const BrnAI::Route* lpRoute = lRouteReponse.GetRoute();
                BrnGameState::GameStateModuleIO::ModeManagerRouteInfoEvent lRouteInfoEvent;
                lRouteInfoEvent.mfRouteDistance = lpRoute->GetDistance();
                lRouteInfoEvent.miEventId       = static_cast<s32>(lRouteReponse.GetEventId());
                lpGameStateInput->GetGameEventQueue()->AddGameEvent(lRouteInfoEvent);   // console size 8

            }
        }

    }
    // @ 0x823CD580 (bodied 2026-08-25, faithful-audio-engine phase C3b). The
    // world -> sound input bridge, console step-for-step (the caller holds the
    // world output's read lock + the sound input's write lock):
    //   [1] SetVehicleData from the ACTIVE race-car output interface -- or the
    //       REPLAY one when the update set carries bit 0x100 (replay playback).
    //   [2] the seven interface installs (contact spy / traffic / the physical-
    //       traffic block at vehicle-output +9760 / deformation / world-load /
    //       AI car).
    //   [3] the four queue appends (audio-car-loaded, the 1536 game events, the
    //       prop-became-physical events, the prop-update notifications).
    // The cross-namespace casts view each opaque record through its twin: both
    // sides model the SAME console record (the spans match member-for-member);
    // the typed side wins where one exists.
    void BrnGameModule::BridgeWorldToSound(BrnSound::Module::Io::RootInputBuffer* lpSoundInputBuffer,
                                           const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
                                           BrnUpdateSet leUpdateSet)
    {
        typedef BrnSound::Module::Io::RootInputBuffer RootIn;

        // [1] the vehicle data (bit 0x100 == the replay-source select).
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpVehicleData =
            ((leUpdateSet & 0x100) != 0)
                ? lpWorldOutputBuffer->GetReplayActiveRaceCarOutputInterface()
                : lpWorldOutputBuffer->GetActiveRaceCarOutputInterface();
        lpSoundInputBuffer->SetVehicleData(*lpVehicleData);

        // [2] the interface installs (each opaque view cast onto its twin).
        lpSoundInputBuffer->SetContactSpyQueueInterface(
            lpWorldOutputBuffer->GetContactSpyInterface());
        lpSoundInputBuffer->SetTrafficOutputInterface(
            reinterpret_cast<const RootIn::TrafficSoundOutputInterface*>(
                lpWorldOutputBuffer->GetTrafficSoundOutputInterface()));
        // The physical-traffic block rides INSIDE the vehicle output interface at +0x2620 --
        // mTrafficStateQueue, the member the console reaches inline here and at the traffic
        // entity module's own consumer. Read it through the typed accessor, exactly as the
        // effects path does; the cast is only the cross-namespace view onto the sound twin.
        lpSoundInputBuffer->SetPhysicalTrafficStates(
            reinterpret_cast<const RootIn::PhysicalTrafficStateQueue*>(
                lpWorldOutputBuffer->GetVehicleOutputInterface()->GetTrafficStateQueue()));
        lpSoundInputBuffer->SetDeformationInterface(
            reinterpret_cast<const RootIn::DeformationInterface*>(
                lpWorldOutputBuffer->GetDeformationOutputInterface()));
        lpSoundInputBuffer->SetWorldLoadInterface(
            reinterpret_cast<const RootIn::SoundWorldLoadInterface*>(
                lpWorldOutputBuffer->GetSoundWorldLoadInterface()));
        lpSoundInputBuffer->SetAICarOutputInterface(
            reinterpret_cast<const RootIn::AICarOutputInterface*>(
                lpWorldOutputBuffer->GetAICarOutputInterface()));

        // [3] the queue appends.
        lpSoundInputBuffer->GetAudioCarLoadedDataQueue()->Append(
            *lpWorldOutputBuffer->GetAudioCarLoadedDataQueue());
        // Both game-event ends are VariableEventQueue<1536,16> (the console append
        // symbol pins both); the root side's nominal 4-byte tag is viewed through
        // the real queue type over its attested +0x6494..+0x6AB0 span.
        reinterpret_cast<CgsModule::VariableEventQueue<1536, 16>*>(
            lpSoundInputBuffer->GetGameEventQueue())->Append(
                *reinterpret_cast<const CgsModule::VariableEventQueue<1536, 16>*>(
                    lpWorldOutputBuffer->GetGameEventQueue()));
        // The prop pairs: the world side owns the typed queues; the root side's
        // attested-width storage is viewed through the same types.
        reinterpret_cast<BrnWorldIO::UpdateOutputBuffer::PropBecamePhysicalEventQueue*>(
            lpSoundInputBuffer->GetPropBecamePhysicalEventQueue())->Append(
                *lpWorldOutputBuffer->GetPropBecamePhysicalEventQueue());
        reinterpret_cast<BrnWorldIO::UpdateOutputBuffer::PropUpdateNotificationQueue*>(
            lpSoundInputBuffer->GetPropUpdateNotificationQueue())->Append(
                *lpWorldOutputBuffer->GetPropUpdateNotificationQueue());
    }

// =================================================================================================
// BrnGameModule::BridgeWorldToEffects_Dispatch  @ X360 0x823C11F8
//
// THE WORLD -> EFFECTS DISPATCH BRIDGE. Four legs, all read out of the world's dispatch OUTPUT
// buffer and written into the effects dispatch INPUT buffer: key-light direction, key-light
// colour, average irradiance colour, and the WHITE LEVEL.
//
// ⛔⛔ THIS IS THE FUNCTION THREE COMMITS CALLED "BridgeRendererToEffects @0x823C1168", AND THE
// DISTINCTION IS THE WHOLE POINT. The two are adjacent in the image and both are called exactly
// once, from DoDispatch @0x823DC458, but they carry different payloads:
//     0x823C1168 BridgeRendererToEffects        -- GetDispatchFrame -> in+0x10, GetBaseEffectsFrame,
//                                                  GetFXEventsEffectsFrame(0..1), SetEnvironmentMap.
//                                                  22 instructions, NOT ONE OF THEM A FLOAT.
//     0x823C11F8 BridgeWorldToEffects_Dispatch   -- THIS. Its last two calls are
//                                                     bl BrnWorldIO::DispatchOutputBuffer::GetWhiteLevel
//                                                     bl BrnEffects::EffectsIO::DispatchInputBuffer::SetWhiteLevel
// and SetWhiteLevel @0x823BAB40's xrefs_to list has exactly ONE entry: this function. So this is
// the only path by which a white level ever reaches the effects side, i.e. the only producer of
// the particle pass's colourScale. (See the banner in EffectsModule::GenerateDispatchLists for
// what that cost: the particles ran at 1.0 while the rest of the frame ran at 0.5.)
//
// SIGNATURE, from the asm rather than the pseudocode. The prologue is
//     0x823C120C  mr r30, r5      ; the world DispatchOutputBuffer
//     0x823C1210  mr r31, r4      ; the effects DispatchInputBuffer
// and r3 (`this`) is overwritten by the very next instruction (`addi r3, r1, var_40`, the first
// getter's return slot) and never read again. So the method genuinely does not touch its own
// object -- it is a static-shaped member, exactly like its BridgeRendererToEffects neighbour.
//
// THE THREE VECTOR LEGS ARE BARE STORES, NOT SETTER CALLS:
//     li r10, 0x20 / lvx128 v0, r0, r11 / stvx128 v0, r31, r10      -- mKeyLightDirection
//     li r10, 0x30 / lvx128 v0, r0, r11 / stvx128 v0, r31, r10      -- mKeyLightColour
//     li r10, 0x40 / lvx128 v0, r0, r11 / stvx128 v0, r31, r10      -- mAverageIrradianceColour
// with no write-lock assert, while the fourth leg goes through the out-of-line SetWhiteLevel
// (which DOES assert the lock). That is the compiler inlining three header setters and not the
// fourth -- and the X360 ledger agrees: SetWhiteLevel has a row, the three vector setters do not.
// They are therefore spelled as the inline setters added to the effects header, not as offset
// pokes. (The getters take a 16-byte return slot in r3 and the buffer in r4; the `lvx128` reads
// that slot straight back, so by value here.)
//
// ⚠ NO CALLER ON THIS BUILD, AND THE REASON IS AN OBJECT, NOT A FUNCTION. DoDispatch would call
// this immediately after BridgeRendererToEffects, but neither IO buffer exists on PC: no
// BrnEffects::EffectsIO::DispatchInputBuffer is ever created, and the only
// BrnWorldIO::DispatchOutputBuffer in the tree is the file-static bring-up stand-in
// gWorldDispatchOutputBringUp inside BrnWorldModule.cpp. Until that buffer set is real,
// EffectsModule::GenerateDispatchLists' documented null arm stands in for this function's WHITE
// LEVEL leg, reading the same number out of gBrnWorldShaderConstantsFrameBringUp -- which
// WorldModule::SetupShaderConstantsBeforeRendering @0x827D1410 fills from the same environment
// manager, in the same call, as the DispatchOutputBuffer word this reads (BrnWorldModule.cpp:4958
// vs :4970). DELETE-WHEN the dispatch IO buffer set is real: wire this in DoDispatch and drop
// that arm.
// =================================================================================================
void BrnGameModule::BridgeWorldToEffects_Dispatch(
        BrnEffects::EffectsIO::DispatchInputBuffer* lpEffectsInputBuffer,
        const BrnWorldIO::DispatchOutputBuffer*     lpWorldOutputBuffer )
{
    lpEffectsInputBuffer->SetKeyLightDirection( lpWorldOutputBuffer->GetKeyLightDirection() );
    lpEffectsInputBuffer->SetKeyLightColour( lpWorldOutputBuffer->GetKeyLightColour() );
    lpEffectsInputBuffer->SetAverageIrradianceColour(
        lpWorldOutputBuffer->GetAverageIrradianceColour() );
    lpEffectsInputBuffer->SetWhiteLevel( lpWorldOutputBuffer->GetWhiteLevel() );
}

}

// FOLDED FROM GameBridgeWorldToX_wBT_01.cpp
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameSource/Resource/BrnGameDataModuleIO.h"                      // BrnResource::GameDataIO::InputBuffer
#include "GameSource/World/BrnWorldModuleIO.h"                            // BrnWorldIO::UpdateOutputBuffer

// GameBridgeWorldToX partfile (blocked-TU wave), beside its home GameBridgeWorldToX.cpp.

namespace BrnGame
{
    // DWARF BrnGameModule.h:709: the scene manager's answers go back to the director. Expanded in DoUpdate_Director
    // (ARTIST 0x823E90C4..0x823E90D4).
    void BrnGameModule::BridgeWorldToDirectorPostSceneQueries(
        const CgsSceneManager::SceneManagerIO::OutputBuffer* lpSceneOutputBuffer,
        BrnDirector::DirectorIO::SceneQueryInputBuffer* lpDirectorSceneQueryInputBuffer)
    {
        lpDirectorSceneQueryInputBuffer->GetResultsQueue()->Append(*lpSceneOutputBuffer->GetResultsQueue());
    }

    // GameBridgeWorldToX.cpp. Carry the world's per-frame resource requests (the
    // streamer's bundle loads) and its AttribSys vault requests into the GameData input.
    void BrnGameModule::BridgeWorldToResource(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                              const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
    {
        lpGDMInput->AppendRequestInterface(lpWorldOutput->GetResourceRequestResourceInterface());
        lpGDMInput->GetAttribSysRequestInterface()->Append(
            lpWorldOutput->GetAttribSysVaultRequestInterface());
    }
}
