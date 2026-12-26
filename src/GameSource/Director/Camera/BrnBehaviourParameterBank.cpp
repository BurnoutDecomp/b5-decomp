// ============================================================================
// GameSource/Director/Camera/BrnBehaviourParameterBank.cpp
//
// BrnDirector::Camera::BehaviourParameterBank -- Construct, the bank's serialiser walks, SaveParameters / LoadParameters, the
// SerialiseBehaviourParameters type-tag dispatch and the two bank-only serialisers' visitors.
// ============================================================================

#include "GameSource/Director/Camera/BrnBehaviourParameterBank.h"

#include "GameSource/Director/Camera/Behaviours/Serialisation.h"                  // the five serialisers + SerialiseBehaviourParameters
#include "GameSource/Director/Arbitrator/States/BrnArbStateTestbed.h"             // ArbStateTestbed::GenericActivateCam (TestbedSetupSerialiser)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugCompononent.h" // DebugComponent::RegisterFunction (TestbedSetupSerialiser)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"                     // CgsDev::StrStream (the unknown-tag message)

namespace BrnDirector
{

namespace Camera
{

// ----------------------------------------------------------------------------
// BehaviourParameterBank::Serialise<T> -- stamp the current file version, hand the version word
// to the serialiser (a read replaces it with the file's), then walk the block list that version
// carries. A serialiser whose version leaf is a no-op (testbed, naming) always walks version 5.
// ----------------------------------------------------------------------------
template<class T>
void BehaviourParameterBank::Serialise(T& lrSerialiser)
{
    const u32 luCurrentVersion = 5;
    muVersion.muVersion = luCurrentVersion;
    lrSerialiser.Serialise("Version Number (dont change)", muVersion);

    switch (muVersion.muVersion)
    {
    case 5:
        SerialiseBehaviourParameters("Aftertouch", mNamedParameters.mAftertouchCamDefault, lrSerialiser);
        SerialiseBehaviourParameters("Aftertouch Crash", mNamedParameters.mAftertouchCrashParams, lrSerialiser);
        SerialiseBehaviourParameters("Crash Debug", mNamedParameters.mCrashDebugParams, lrSerialiser);
        SerialiseBehaviourParameters("HeliCam Default", mNamedParameters.mHeliCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default", mNamedParameters.mGyroCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Front", mNamedParameters.mGyroCamTruckFront, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Left", mNamedParameters.mGyroCamDefaultSideTruckingLeftParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Right", mNamedParameters.mGyroCamDefaultSideTruckingRightParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Follow", mNamedParameters.mGyroCamFollow, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Always Low", mNamedParameters.mGyroCamAlwaysLowParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown", mNamedParameters.mGyroCamTakedownParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown Zoomed Out", mNamedParameters.mGyroCamTakedownZoomedOutParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam High", mNamedParameters.mGyroCamHighParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Helicam", mNamedParameters.mGyroCamHelicamParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam DriveBy L", mNamedParameters.mGyroCamDriveByLParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam DriveBy R", mNamedParameters.mGyroCamDriveByRParams, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Close", mNamedParameters.mBystanderCloseParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far", mNamedParameters.mBystanderFarParameters, lrSerialiser);
        SerialiseBehaviourParameters("Rig Bonnet Low Right", mNamedParameters.mRigBonnetLowRight, lrSerialiser);
        SerialiseBehaviourParameters("Rig Rear Q Fwd", mNamedParameters.mRigRearQFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd", mNamedParameters.mRigFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Bwd", mNamedParameters.mRigFrontQBwd, lrSerialiser);
        SerialiseBehaviourParameters("Failsafe", mNamedParameters.mFailsafe, lrSerialiser);
        SerialiseBehaviourParameters("Fixed Cam Default", mNamedParameters.mFixedDefault, lrSerialiser);
        SerialiseBehaviourParameters("Rotate About Vehicle Default", mNamedParameters.maLookAroundCarCamParameters, lrSerialiser);
        SerialiseBehaviourParameters("Spiralling Deathcam Default", mNamedParameters.maSpirallingDeathcamParameters, lrSerialiser);
        SerialiseBehaviourParameters("Road Runner Default", mNamedParameters.mRoadRunnerDefault, lrSerialiser);
        break;
    case 4:
        SerialiseBehaviourParameters("Aftertouch", mNamedParameters.mAftertouchCamDefault, lrSerialiser);
        SerialiseBehaviourParameters("Aftertouch Crash", mNamedParameters.mAftertouchCrashParams, lrSerialiser);
        SerialiseBehaviourParameters("Crash Debug", mNamedParameters.mCrashDebugParams, lrSerialiser);
        SerialiseBehaviourParameters("HeliCam Default", mNamedParameters.mHeliCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default", mNamedParameters.mGyroCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Front", mNamedParameters.mGyroCamTruckFront, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Left", mNamedParameters.mGyroCamLeft, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Right", mNamedParameters.mGyroCamRight, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Left", mNamedParameters.mGyroCamDefaultSideTruckingLeftParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Right", mNamedParameters.mGyroCamDefaultSideTruckingRightParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Follow", mNamedParameters.mGyroCamFollow, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Always Low", mNamedParameters.mGyroCamAlwaysLowParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown", mNamedParameters.mGyroCamTakedownParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam High", mNamedParameters.mGyroCamHighParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Helicam", mNamedParameters.mGyroCamHelicamParams, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump Left", mNamedParameters.mBystanderJumpLeftParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump2", mNamedParameters.mBystanderJumpParameters2, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump From Behind", mNamedParameters.mBystanderJumpFromBehindParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Close", mNamedParameters.mBystanderCloseParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Medium", mNamedParameters.mBystanderMediumParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far", mNamedParameters.mBystanderFarParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far Tall", mNamedParameters.mBystanderFarTallParameters, lrSerialiser);
        SerialiseBehaviourParameters("Rig Bonnet Low Right", mNamedParameters.mRigBonnetLowRight, lrSerialiser);
        SerialiseBehaviourParameters("Rig Rear Q Fwd", mNamedParameters.mRigRearQFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd", mNamedParameters.mRigFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Bwd", mNamedParameters.mRigFrontQBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Rearview", mNamedParameters.mRigFrontRearview, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot View Fwd ", mNamedParameters.mRigBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Low Bwd", mNamedParameters.mRigFrontQLowBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Roof Fwd", mNamedParameters.mRigRoofFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot Fwd", mNamedParameters.mRigBootFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd 2", mNamedParameters.mRigFrontQCuFwd2, lrSerialiser);
        SerialiseBehaviourParameters("Rig Underbelly", mNamedParameters.mRigUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Underbelly", mNamedParameters.mRigDropUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Front Q Cu Fwd", mNamedParameters.mRigDropFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Boot Q Cu Fwd", mNamedParameters.mRigDropBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Failsafe", mNamedParameters.mFailsafe, lrSerialiser);
        SerialiseBehaviourParameters("Passenger", mNamedParameters.mPassengerDefault, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown1", mNamedParameters.mLooseAttachmentTakedown1, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown2", mNamedParameters.mLooseAttachmentTakedown2, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown3", mNamedParameters.mLooseAttachmentTakedown3, lrSerialiser);
        SerialiseBehaviourParameters("Fixed Cam Default", mNamedParameters.mFixedDefault, lrSerialiser);
        break;
    case 3:
        SerialiseBehaviourParameters("Aftertouch", mNamedParameters.mAftertouchCamDefault, lrSerialiser);
        SerialiseBehaviourParameters("Aftertouch Crash", mNamedParameters.mAftertouchCrashParams, lrSerialiser);
        SerialiseBehaviourParameters("HeliCam Default", mNamedParameters.mHeliCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default", mNamedParameters.mGyroCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Front", mNamedParameters.mGyroCamTruckFront, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Left", mNamedParameters.mGyroCamLeft, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Right", mNamedParameters.mGyroCamRight, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Left", mNamedParameters.mGyroCamDefaultSideTruckingLeftParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Truck Right", mNamedParameters.mGyroCamDefaultSideTruckingRightParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Follow", mNamedParameters.mGyroCamFollow, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Always Low", mNamedParameters.mGyroCamAlwaysLowParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown", mNamedParameters.mGyroCamTakedownParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam High", mNamedParameters.mGyroCamHighParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Helicam", mNamedParameters.mGyroCamHelicamParams, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump Left", mNamedParameters.mBystanderJumpLeftParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump2", mNamedParameters.mBystanderJumpParameters2, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump From Behind", mNamedParameters.mBystanderJumpFromBehindParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Close", mNamedParameters.mBystanderCloseParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Medium", mNamedParameters.mBystanderMediumParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far", mNamedParameters.mBystanderFarParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far Tall", mNamedParameters.mBystanderFarTallParameters, lrSerialiser);
        SerialiseBehaviourParameters("Rig Bonnet Low Right", mNamedParameters.mRigBonnetLowRight, lrSerialiser);
        SerialiseBehaviourParameters("Rig Rear Q Fwd", mNamedParameters.mRigRearQFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd", mNamedParameters.mRigFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Bwd", mNamedParameters.mRigFrontQBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Rearview", mNamedParameters.mRigFrontRearview, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot View Fwd ", mNamedParameters.mRigBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Low Bwd", mNamedParameters.mRigFrontQLowBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Roof Fwd", mNamedParameters.mRigRoofFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot Fwd", mNamedParameters.mRigBootFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd 2", mNamedParameters.mRigFrontQCuFwd2, lrSerialiser);
        SerialiseBehaviourParameters("Rig Underbelly", mNamedParameters.mRigUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Underbelly", mNamedParameters.mRigDropUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Front Q Cu Fwd", mNamedParameters.mRigDropFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Boot Q Cu Fwd", mNamedParameters.mRigDropBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Failsafe", mNamedParameters.mFailsafe, lrSerialiser);
        SerialiseBehaviourParameters("Passenger", mNamedParameters.mPassengerDefault, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown1", mNamedParameters.mLooseAttachmentTakedown1, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown2", mNamedParameters.mLooseAttachmentTakedown2, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown3", mNamedParameters.mLooseAttachmentTakedown3, lrSerialiser);
        SerialiseBehaviourParameters("Fixed Cam Default", mNamedParameters.mFixedDefault, lrSerialiser);
        break;
    case 2:
        SerialiseBehaviourParameters("Aftertouch", mNamedParameters.mAftertouchCamDefault, lrSerialiser);
        SerialiseBehaviourParameters("Aftertouch Crash", mNamedParameters.mAftertouchCrashParams, lrSerialiser);
        SerialiseBehaviourParameters("HeliCam Default", mNamedParameters.mHeliCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default", mNamedParameters.mGyroCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default Truck Left", mNamedParameters.mGyroCamDefaultSideTruckingLeftParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default Truck Right", mNamedParameters.mGyroCamDefaultSideTruckingRightParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Follow", mNamedParameters.mGyroCamFollow, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Always Low", mNamedParameters.mGyroCamAlwaysLowParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown", mNamedParameters.mGyroCamTakedownParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam High", mNamedParameters.mGyroCamHighParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Helicam", mNamedParameters.mGyroCamHelicamParams, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump Left", mNamedParameters.mBystanderJumpLeftParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump2", mNamedParameters.mBystanderJumpParameters2, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump From Behind", mNamedParameters.mBystanderJumpFromBehindParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Close", mNamedParameters.mBystanderCloseParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Medium", mNamedParameters.mBystanderMediumParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far", mNamedParameters.mBystanderFarParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far Tall", mNamedParameters.mBystanderFarTallParameters, lrSerialiser);
        SerialiseBehaviourParameters("Rig Bonnet Low Right", mNamedParameters.mRigBonnetLowRight, lrSerialiser);
        SerialiseBehaviourParameters("Rig Rear Q Fwd", mNamedParameters.mRigRearQFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd", mNamedParameters.mRigFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Bwd", mNamedParameters.mRigFrontQBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Rearview", mNamedParameters.mRigFrontRearview, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot View Fwd ", mNamedParameters.mRigBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Low Bwd", mNamedParameters.mRigFrontQLowBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Roof Fwd", mNamedParameters.mRigRoofFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot Fwd", mNamedParameters.mRigBootFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd 2", mNamedParameters.mRigFrontQCuFwd2, lrSerialiser);
        SerialiseBehaviourParameters("Rig Underbelly", mNamedParameters.mRigUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Underbelly", mNamedParameters.mRigDropUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Front Q Cu Fwd", mNamedParameters.mRigDropFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Drop Boot Q Cu Fwd", mNamedParameters.mRigDropBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Failsafe", mNamedParameters.mFailsafe, lrSerialiser);
        SerialiseBehaviourParameters("Passenger", mNamedParameters.mPassengerDefault, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown1", mNamedParameters.mLooseAttachmentTakedown1, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown2", mNamedParameters.mLooseAttachmentTakedown2, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown3", mNamedParameters.mLooseAttachmentTakedown3, lrSerialiser);
        SerialiseBehaviourParameters("Fixed Cam Default", mNamedParameters.mFixedDefault, lrSerialiser);
        break;
    case 1:
        SerialiseBehaviourParameters("Aftertouch", mNamedParameters.mAftertouchCamDefault, lrSerialiser);
        SerialiseBehaviourParameters("Aftertouch Crash", mNamedParameters.mAftertouchCrashParams, lrSerialiser);
        SerialiseBehaviourParameters("HeliCam Default", mNamedParameters.mHeliCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Default", mNamedParameters.mGyroCamDefaultParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Always Low", mNamedParameters.mGyroCamAlwaysLowParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Takedown", mNamedParameters.mGyroCamTakedownParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam High", mNamedParameters.mGyroCamHighParams, lrSerialiser);
        SerialiseBehaviourParameters("GyroCam Helicam", mNamedParameters.mGyroCamHelicamParams, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Jump", mNamedParameters.mBystanderJumpLeftParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Close", mNamedParameters.mBystanderCloseParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Medium", mNamedParameters.mBystanderMediumParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far", mNamedParameters.mBystanderFarParameters, lrSerialiser);
        SerialiseBehaviourParameters("Bystander Far Tall", mNamedParameters.mBystanderFarTallParameters, lrSerialiser);
        SerialiseBehaviourParameters("Rig Bonnet Low Right", mNamedParameters.mRigBonnetLowRight, lrSerialiser);
        SerialiseBehaviourParameters("Rig Rear Q Fwd", mNamedParameters.mRigRearQFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd", mNamedParameters.mRigFrontQCuFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Bwd", mNamedParameters.mRigFrontQBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Rearview", mNamedParameters.mRigFrontRearview, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot View Fwd ", mNamedParameters.mRigBootViewFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Low Bwd", mNamedParameters.mRigFrontQLowBwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Roof Fwd", mNamedParameters.mRigRoofFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Boot Fwd", mNamedParameters.mRigBootFwd, lrSerialiser);
        SerialiseBehaviourParameters("Rig Front Q Cu Fwd 2", mNamedParameters.mRigFrontQCuFwd2, lrSerialiser);
        SerialiseBehaviourParameters("Rig Underbelly", mNamedParameters.mRigUnderbelly, lrSerialiser);
        SerialiseBehaviourParameters("Failsafe", mNamedParameters.mFailsafe, lrSerialiser);
        SerialiseBehaviourParameters("Passenger", mNamedParameters.mPassengerDefault, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown1", mNamedParameters.mLooseAttachmentTakedown1, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown2", mNamedParameters.mLooseAttachmentTakedown2, lrSerialiser);
        SerialiseBehaviourParameters("Loose Attachment Takedown3", mNamedParameters.mLooseAttachmentTakedown3, lrSerialiser);
        break;
    default:
        break;
    }
}

// ----------------------------------------------------------------------------
// TestbedSetupSerialiser / BehaviourParameterNamingSerialiser visitors: register the block's
// testbed activation under its debug name / give the block its walk name.
// ----------------------------------------------------------------------------
template<class T>
void TestbedSetupSerialiser::Serialise(const char* /*lpcName*/, T& lrParams)
{
    mpDebugComponent->RegisterFunction(&ArbStateTestbed::GenericActivateCam, &lrParams, "Testbed",
                                       lrParams.GetDebugName());
}

template<class T>
void BehaviourParameterNamingSerialiser::Serialise(const char* lpcName, T& lrParams)
{
    lrParams.SetDebugName(lpcName);
}

// ----------------------------------------------------------------------------
// SerialiseBehaviourParameters<TSerialiser> -- dispatch one bank block on its type tag to
// lrSerialiser.Serialise(lpcName, <the block as its concrete Parameters type>).
// ----------------------------------------------------------------------------
template<class TSerialiser>
void SerialiseBehaviourParameters(const char* lpcName, Behaviour::Parameters& lrParameters,
                                  TSerialiser& lrSerialiser)
{
    switch (lrParameters.GetType())
    {
    case eBehaviourGameplayExternal:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourGameplayExternal::Parameters&>(lrParameters));
        break;
    case eBehaviourGameplayBumper:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourGameplayBumper::Parameters&>(lrParameters));
        break;
    case eBehaviourRig:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourRig::Parameters&>(lrParameters));
        break;
    case eBehaviourBystanderCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourBystanderCam::Parameters&>(lrParameters));
        break;
    case eBehaviourHeliCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourHeliCam::Parameters&>(lrParameters));
        break;
    case eBehaviourPassengerCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourPassengerCam::Parameters&>(lrParameters));
        break;
    case eBehaviourGyroCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourGyroCam::Parameters&>(lrParameters));
        break;
    case eBehaviourAftertouchCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourAftertouchCam::Parameters&>(lrParameters));
        break;
    case eBehaviourAftertouchCrash:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourAftertouchCrash::Parameters&>(lrParameters));
        break;
    case eBehaviourFailsafe:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourFailsafe::Parameters&>(lrParameters));
        break;
    case eBehaviourLooseAttachment:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourLooseAttachment::Parameters&>(lrParameters));
        break;
    case eBehaviourFixedCam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourFixedCam::Parameters&>(lrParameters));
        break;
    case 18:   // eBehaviourRotateAboutVehicle
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourRotateAboutVehicle::Parameters&>(lrParameters));
        break;
    case BehaviourSpirallingDeathcam::eBehaviourSpirallingDeathcam:
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourSpirallingDeathcam::Parameters&>(lrParameters));
        break;
    case 16:   // eBehaviourRoadRunner
        lrSerialiser.Serialise(lpcName, static_cast<BehaviourRoadRunner::Parameters&>(lrParameters));
        break;
    default:
        CGS_FAIL_STREAM_AT("Params type needs to be added to Serialise: " << lrParameters.GetDebugName(),
                           "..\\..\\..\\GameSource\\Director/Camera/Behaviours/Serialisation.h", 958);
        break;
    }
}

// ----------------------------------------------------------------------------
// BehaviourParameterBank::Construct @0x8223DC90 -- the latched car key, the two gameplay blocks and every named
// block, the authored re-tunes, then the naming pass that gives every block of the current walk its debug name.
// ----------------------------------------------------------------------------
void BehaviourParameterBank::Construct()
{
    // PS3 gives one statement a line (:34..:336); every value is the one ARTIST stores (0x8223DCCC..0x8223E6C8).
    mxGameplayCameraCarAttribsKey = 0;
    mGameplayExternalCameraParamsForCar.Construct();
    mGameplayBumperCameraParamsForCar.Construct();

    mNamedParameters.mAftertouchCamDefault.Construct();
    mNamedParameters.mAftertouchCrashParams.Construct();
    mNamedParameters.mCrashDebugParams.Construct();
    mNamedParameters.mHeliCamDefaultParams.Construct();
    mNamedParameters.mGyroCamDefaultParams.Construct();
    mNamedParameters.mGyroCamTruckFront.Construct();
    mNamedParameters.mGyroCamLeft.Construct();
    mNamedParameters.mGyroCamRight.Construct();
    mNamedParameters.mGyroCamDefaultSideTruckingLeftParams.Construct();
    mNamedParameters.mGyroCamDefaultSideTruckingRightParams.Construct();
    mNamedParameters.mGyroCamFollow.Construct();
    mNamedParameters.mGyroCamAlwaysLowParams.Construct();
    mNamedParameters.mGyroCamTakedownParams.Construct();
    mNamedParameters.mGyroCamTakedownZoomedOutParams.Construct();
    mNamedParameters.mGyroCamHighParams.Construct();
    mNamedParameters.mGyroCamHelicamParams.Construct();
    mNamedParameters.mGyroCamDriveByLParams.Construct();
    mNamedParameters.mGyroCamDriveByRParams.Construct();
    mNamedParameters.mBystanderJumpLeftParameters.Construct();
    mNamedParameters.mBystanderJumpParameters2.Construct();
    mNamedParameters.mBystanderJumpFromBehindParameters.Construct();
    mNamedParameters.mBystanderCloseParameters.Construct();
    mNamedParameters.mBystanderMediumParameters.Construct();
    mNamedParameters.mBystanderFarParameters.Construct();
    mNamedParameters.mBystanderFarTallParameters.Construct();
    mNamedParameters.mRigBonnetLowRight.Construct();
    mNamedParameters.mRigRearQFwd.Construct();
    mNamedParameters.mRigFrontQCuFwd.Construct();
    mNamedParameters.mRigFrontQBwd.Construct();
    mNamedParameters.mRigFrontRearview.Construct();
    mNamedParameters.mRigBootViewFwd.Construct();
    mNamedParameters.mRigUnderbelly.Construct();
    mNamedParameters.mRigFrontQLowBwd.Construct();
    mNamedParameters.mRigRoofFwd.Construct();
    mNamedParameters.mRigBootFwd.Construct();
    mNamedParameters.mRigFrontQCuFwd2.Construct();
    mNamedParameters.mRigDropUnderbelly.Construct();
    mNamedParameters.mRigDropFrontQCuFwd.Construct();
    mNamedParameters.mRigDropBootViewFwd.Construct();
    mNamedParameters.mFailsafe.Construct();
    mNamedParameters.mPassengerDefault.Construct();
    mNamedParameters.mLooseAttachmentTakedown1.Construct();
    mNamedParameters.mLooseAttachmentTakedown2.Construct();
    mNamedParameters.mLooseAttachmentTakedown3.Construct();
    mNamedParameters.mFixedDefault.Construct();
    mNamedParameters.maLookAroundCarCamParameters.Construct();
    mNamedParameters.maSpirallingDeathcamParameters.Construct();
    mNamedParameters.mRoadRunnerDefault.Construct();

    mNamedParameters.mGyroCamDefaultParams.mLookerParams.mbInitialiseToLookingAtTarget = true;
    mNamedParameters.mGyroCamDefaultParams.mLookerParams.mfTrackingTolerance = 0.1f;
    mNamedParameters.mGyroCamDefaultParams.mLookerParams.mbUseZoom = false;
    mNamedParameters.mGyroCamDefaultParams.mShakeParams.mfWobbleCenteringFactor = 1.0f;
    mNamedParameters.mGyroCamDefaultParams.mfSlowDistance = 3.5f;
    mNamedParameters.mGyroCamDefaultParams.mfSlowPitch = -4.0f;

    mNamedParameters.mGyroCamDefaultSideTruckingLeftParams = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamDefaultSideTruckingLeftParams.mbUseTruck = true;
    mNamedParameters.mGyroCamDefaultSideTruckingLeftParams.mbUseSideVector = true;

    mNamedParameters.mGyroCamDefaultSideTruckingRightParams = mNamedParameters.mGyroCamDefaultSideTruckingLeftParams;
    mNamedParameters.mGyroCamDefaultSideTruckingRightParams.mbInvertVector = true;

    mNamedParameters.mGyroCamFollow = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamFollow.mbInvertVector = true;

    mNamedParameters.mGyroCamAlwaysLowParams = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamAlwaysLowParams.mfFastDistance = 9.0f;
    mNamedParameters.mGyroCamAlwaysLowParams.mfSlowDistance = 9.0f;
    mNamedParameters.mGyroCamAlwaysLowParams.mfFastHeight = 0.2f;
    mNamedParameters.mGyroCamAlwaysLowParams.mfSlowHeight = 0.2f;
    mNamedParameters.mGyroCamAlwaysLowParams.mfFastPitch = -4.0f;
    mNamedParameters.mGyroCamAlwaysLowParams.mfSlowPitch = -4.0f;

    mNamedParameters.mGyroCamTakedownParams.mLookerParams.mbInitialiseToLookingAtTarget = true;
    mNamedParameters.mGyroCamTakedownParams.mLookerParams.mfTrackingTolerance = 0.1f;
    mNamedParameters.mGyroCamTakedownParams.mLookerParams.mbUseZoom = false;
    mNamedParameters.mGyroCamTakedownParams.mShakeParams.mfWobbleCenteringFactor = 1.0f;
    mNamedParameters.mGyroCamTakedownParams.mShakeParams.mfXYShakeMagnitudeDegs = 0.15f;
    mNamedParameters.mGyroCamTakedownParams.mShakeParams.mfZShakeMagnitudeDegs = 0.05f;
    mNamedParameters.mGyroCamTakedownParams.mShakeParams.mfXYWobbleMagnitudeDegs = 4.0f;
    mNamedParameters.mGyroCamTakedownParams.mfSlowDistance = 4.0f;
    mNamedParameters.mGyroCamTakedownParams.mfFastDistance = 8.0f;
    mNamedParameters.mGyroCamTakedownParams.mfSlowPitch = -1.0f;
    mNamedParameters.mGyroCamTakedownParams.mfSlowHeight = 1.0f;
    mNamedParameters.mGyroCamTakedownParams.mfFastHeight = 1.5f;
    mNamedParameters.mGyroCamTakedownParams.mbStickToGround = false;

    mNamedParameters.mGyroCamTakedownZoomedOutParams = mNamedParameters.mGyroCamTakedownParams;
    mNamedParameters.mGyroCamTakedownZoomedOutParams.mfSlowDistance = 8.0f;
    mNamedParameters.mGyroCamTakedownZoomedOutParams.mfFastDistance = 8.0f;

    mNamedParameters.mGyroCamHighParams.mLookerParams.mbInitialiseToLookingAtTarget = true;
    mNamedParameters.mGyroCamHighParams.mLookerParams.mfTrackingTolerance = 0.1f;
    mNamedParameters.mGyroCamHighParams.mLookerParams.mbUseZoom = false;
    mNamedParameters.mGyroCamHighParams.mShakeParams.mfWobbleCenteringFactor = 1.0f;
    mNamedParameters.mGyroCamHighParams.mfSlowHeight = 5.0f;
    mNamedParameters.mGyroCamHighParams.mfSlowDistance = 9.0f;
    mNamedParameters.mGyroCamHighParams.mfFastHeight = 5.0f;
    mNamedParameters.mGyroCamHighParams.mfFastDistance = 18.0f;
    mNamedParameters.mGyroCamHighParams.mbStickToGround = false;

    mNamedParameters.mGyroCamHelicamParams.mLookerParams.mbInitialiseToLookingAtTarget = true;
    mNamedParameters.mGyroCamHelicamParams.mLookerParams.mfTrackingTolerance = 0.1f;
    mNamedParameters.mGyroCamHelicamParams.mLookerParams.mbUseZoom = false;
    mNamedParameters.mGyroCamHelicamParams.mfSlowHeight = 20.0f;
    mNamedParameters.mGyroCamHelicamParams.mfFastHeight = 20.0f;
    mNamedParameters.mGyroCamHelicamParams.mbStickToGround = false;

    mNamedParameters.mGyroCamDriveByLParams = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamDriveByLParams.mbUseTruck = true;
    mNamedParameters.mGyroCamDriveByLParams.mbUseSideVector = true;
    mNamedParameters.mGyroCamDriveByLParams.mAttachmentTruckParams.mfConvergenceTimeSecs = 0.125f;
    mNamedParameters.mGyroCamDriveByLParams.mAttachmentTruckParams.mfInitialOffsetDistance = -4.0f;

    mNamedParameters.mGyroCamDriveByRParams = mNamedParameters.mGyroCamDriveByLParams;
    mNamedParameters.mGyroCamDriveByRParams.mbInvertVector = true;

    mNamedParameters.mBystanderJumpLeftParameters.mLookerParams.mfDesiredPerceivedDistance = 5.0f;
    mNamedParameters.mBystanderJumpLeftParameters.mLookerParams.mbUseZoom = false;
    mNamedParameters.mBystanderJumpLeftParameters.mbUseTargetSpaceInsteadOfPositionFinder = true;
    mNamedParameters.mBystanderJumpLeftParameters.mfDistanceForFailKM = 0.0125f;
    mNamedParameters.mBystanderJumpLeftParameters.mbUseRangeTesting = false;
    mNamedParameters.mBystanderJumpLeftParameters.mfTargetSpaceX = 4.0f;   // replaced below (PS3 :161, :189); ARTIST keeps the last store
    mNamedParameters.mBystanderJumpLeftParameters.mfTargetSpaceY = -2.0f;
    mNamedParameters.mBystanderJumpLeftParameters.mfTargetSpaceZ = 4.0f;
    mNamedParameters.mBystanderJumpLeftParameters.mLookerParams.mfTrackingTolerance = 0.2f;
    mNamedParameters.mBystanderJumpLeftParameters.mLookerParams.mfTrackingSpeed = 0.1f;

    mNamedParameters.mBystanderJumpParameters2.mLookerParams.mfDesiredPerceivedDistance = 5.0f;
    mNamedParameters.mBystanderJumpParameters2.mLookerParams.mbUseZoom = false;
    mNamedParameters.mBystanderJumpParameters2.mbUseTargetSpaceInsteadOfPositionFinder = true;
    mNamedParameters.mBystanderJumpParameters2.mfDistanceForFailKM = 0.0125f;
    mNamedParameters.mBystanderJumpParameters2.mbUseRangeTesting = false;
    mNamedParameters.mBystanderJumpParameters2.mfTargetSpaceX = 0.0f;
    mNamedParameters.mBystanderJumpParameters2.mfTargetSpaceY = -2.0f;
    mNamedParameters.mBystanderJumpParameters2.mfTargetSpaceZ = 4.0f;
    mNamedParameters.mBystanderJumpParameters2.mLookerParams.mfTrackingTolerance = 0.2f;
    mNamedParameters.mBystanderJumpParameters2.mLookerParams.mfTrackingSpeed = 0.1f;

    mNamedParameters.mBystanderJumpFromBehindParameters.mLookerParams.mfDesiredPerceivedDistance = 5.0f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mLookerParams.mbUseZoom = false;
    mNamedParameters.mBystanderJumpFromBehindParameters.mbUseTargetSpaceInsteadOfPositionFinder = true;
    mNamedParameters.mBystanderJumpFromBehindParameters.mfDistanceForFailKM = 0.0125f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mbUseRangeTesting = false;
    mNamedParameters.mBystanderJumpFromBehindParameters.mfTargetSpaceX = 1.1f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mfTargetSpaceY = -0.78f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mfTargetSpaceZ = -3.31f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mLookerParams.mfTrackingTolerance = 0.2f;
    mNamedParameters.mBystanderJumpFromBehindParameters.mLookerParams.mfTrackingSpeed = 0.1f;

    mNamedParameters.mBystanderJumpLeftParameters.mfTargetSpaceX = 2.0f;

    mNamedParameters.mBystanderMediumParameters.mLookerParams.mfDesiredPerceivedDistance = 5.0f;
    mNamedParameters.mBystanderMediumParameters.mfVelocityInfluenceOnPosition = 0.5f;
    mNamedParameters.mBystanderMediumParameters.mfMaxInitialDistanceKM = 0.03f;
    mNamedParameters.mBystanderMediumParameters.mfDistanceForFailKM = 0.06f;

    mNamedParameters.mBystanderFarParameters.mLookerParams.mfDesiredPerceivedDistance = 8.0f;
    mNamedParameters.mBystanderFarParameters.mLookerParams.mfTrackingTolerance = 0.5f;
    mNamedParameters.mBystanderFarParameters.mLookerParams.mfMinFOVVelocity = 120.0f;
    mNamedParameters.mBystanderFarParameters.mLookerParams.mfMaxFOVVelocity = 130.0f;
    mNamedParameters.mBystanderFarParameters.mLookerParams.mfToleranceForDistanceFromIdeal = 20.0f;
    mNamedParameters.mBystanderFarParameters.mLookerParams.mfToleranceForDistanceFromTarget = 0.1f;

    mNamedParameters.mBystanderFarParameters.mfMaxInitialDistanceKM = 0.04f;
    mNamedParameters.mBystanderFarParameters.mfDistanceForFailKM = 0.06f;
    mNamedParameters.mBystanderFarParameters.mfVelocityInfluenceOnPosition = 0.75f;

    mNamedParameters.mBystanderCloseParameters = mNamedParameters.mBystanderFarParameters;
    mNamedParameters.mBystanderCloseParameters.mLookerParams.mfDesiredPerceivedDistance = 4.0f;

    mNamedParameters.mBystanderFarTallParameters.mLookerParams.mfDesiredPerceivedDistance = 4.0f;

    mNamedParameters.mBystanderFarTallParameters.mfMaxInitialDistanceKM = 0.06f;
    mNamedParameters.mBystanderFarTallParameters.mfDistanceForFailKM = 1.2f;
    mNamedParameters.mBystanderFarTallParameters.mfHeight = 2.5f;
    mNamedParameters.mBystanderFarTallParameters.mfVelocityInfluenceOnPosition = 0.75f;

    mNamedParameters.mRigBonnetLowRight.mbUseAccelSpring = false;
    mNamedParameters.mRigBonnetLowRight.mRigParams = Utils::CameraRig::ParamsBonnetLow;
    mNamedParameters.mRigBonnetLowRight.mbUseShake = false;

    mNamedParameters.mRigRearQFwd.mbUseAccelSpring = false;
    mNamedParameters.mRigRearQFwd.mRigParams = Utils::CameraRig::ParamsRearQFwd;
    mNamedParameters.mRigRearQFwd.mPositionLagParams.mfXResponse = 0.5f;
    mNamedParameters.mRigRearQFwd.mPositionLagParams.mfYResponse = 0.5f;
    mNamedParameters.mRigRearQFwd.mPositionLagParams.mfZResponse = 0.5f;
    mNamedParameters.mRigRearQFwd.mOrientationLagParams.mfSlerpSpring = 0.15f;
    mNamedParameters.mRigRearQFwd.mbUseOrientationLag = true;
    mNamedParameters.mRigRearQFwd.mbUsePositionLag = true;

    mNamedParameters.mRigFrontQCuFwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigFrontQCuFwd.mRigParams = Utils::CameraRig::ParamsFrontQCuFwd;

    mNamedParameters.mRigFrontQBwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigFrontQBwd.mRigParams = Utils::CameraRig::ParamsRigFrontQBwd;

    mNamedParameters.mRigFrontRearview = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigFrontRearview.mRigParams = Utils::CameraRig::ParamsFrontRearview;

    mNamedParameters.mRigBootViewFwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigBootViewFwd.mRigParams = Utils::CameraRig::ParamsBootViewFwd;

    mNamedParameters.mRigFrontQLowBwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigFrontQLowBwd.mbUseAccelSpring = false;

    mNamedParameters.mRigRoofFwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigRoofFwd.mRigParams = Utils::CameraRig::ParamsRoofFwd;

    mNamedParameters.mRigBootFwd = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigBootFwd.mbUseAccelSpring = false;

    mNamedParameters.mRigFrontQCuFwd2 = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigFrontQCuFwd2.mRigParams = Utils::CameraRig::ParamsFrontQCuFwd2;

    mNamedParameters.mRigUnderbelly = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigUnderbelly.mRigParams = Utils::CameraRig::ParamsUnderbelly;

    mNamedParameters.mRigDropUnderbelly = mNamedParameters.mRigRearQFwd;
    mNamedParameters.mRigDropUnderbelly.mRigParams = Utils::CameraRig::ParamsUnderbelly;
    mNamedParameters.mRigDropUnderbelly.mShakeParams.mfXYShakeMagnitudeDegs = 0.0f;
    mNamedParameters.mRigDropUnderbelly.mShakeParams.mfWobbleCenteringFactor = 0.11f;
    mNamedParameters.mRigDropUnderbelly.mShakeParams.mfXYWobbleMagnitudeDegs = 1.15f;

    mNamedParameters.mRigDropFrontQCuFwd = mNamedParameters.mRigDropUnderbelly;
    mNamedParameters.mRigDropFrontQCuFwd.mRigParams = Utils::CameraRig::ParamsFrontQCuFwd;

    mNamedParameters.mRigDropBootViewFwd = mNamedParameters.mRigDropUnderbelly;
    mNamedParameters.mRigDropBootViewFwd.mRigParams = Utils::CameraRig::ParamsBootViewFwd;

    mNamedParameters.mLooseAttachmentTakedown1.mImpact.mShakeParams.mfXYShakeMagnitudeDegs = 0.1f;
    mNamedParameters.mLooseAttachmentTakedown1.mImpact.mShakeParams.mfXYWobbleMagnitudeDegs = 0.0f;
    mNamedParameters.mLooseAttachmentTakedown1.mImpact.mfShakeDecayFactor = 0.15f;
    mNamedParameters.mLooseAttachmentTakedown1.mImpact.mfShakeMagnitude = 45.0f;
    mNamedParameters.mLooseAttachmentTakedown1.mImpact.mfShakeFrequencyScale = 2.5f;
    mNamedParameters.mLooseAttachmentTakedown1.mfDutch = 10.0f;
    mNamedParameters.mLooseAttachmentTakedown1.mfField54 = 90.0f;
    mNamedParameters.mLooseAttachmentTakedown1.mfDistance = 6.0f;
    mNamedParameters.mLooseAttachmentTakedown1.mfHeight = 0.25f;
    mNamedParameters.mLooseAttachmentTakedown1.mbLookFromTarget = true;

    mNamedParameters.mLooseAttachmentTakedown2.mImpact.mShakeParams.mfXYShakeMagnitudeDegs = 0.1f;
    mNamedParameters.mLooseAttachmentTakedown2.mImpact.mShakeParams.mfXYWobbleMagnitudeDegs = 0.0f;
    mNamedParameters.mLooseAttachmentTakedown2.mImpact.mfShakeDecayFactor = 0.15f;
    mNamedParameters.mLooseAttachmentTakedown2.mImpact.mfShakeMagnitude = 45.0f;
    mNamedParameters.mLooseAttachmentTakedown2.mImpact.mfShakeFrequencyScale = 2.5f;
    mNamedParameters.mLooseAttachmentTakedown2.mfDutch = 20.0f;
    mNamedParameters.mLooseAttachmentTakedown2.mfField54 = 60.0f;
    mNamedParameters.mLooseAttachmentTakedown2.mfDistance = 5.0f;
    mNamedParameters.mLooseAttachmentTakedown2.mfHeight = 0.25f;
    mNamedParameters.mLooseAttachmentTakedown2.mbLookFromTarget = true;

    mNamedParameters.mLooseAttachmentTakedown3.mImpact.mShakeParams.mfXYShakeMagnitudeDegs = 0.1f;
    mNamedParameters.mLooseAttachmentTakedown3.mImpact.mShakeParams.mfXYWobbleMagnitudeDegs = 0.0f;
    mNamedParameters.mLooseAttachmentTakedown3.mImpact.mfShakeDecayFactor = 0.15f;
    mNamedParameters.mLooseAttachmentTakedown3.mImpact.mfShakeMagnitude = 45.0f;
    mNamedParameters.mLooseAttachmentTakedown3.mImpact.mfShakeFrequencyScale = 2.5f;
    mNamedParameters.mLooseAttachmentTakedown3.mfDutch = 30.0f;
    mNamedParameters.mLooseAttachmentTakedown3.mfField54 = 40.0f;
    mNamedParameters.mLooseAttachmentTakedown3.mfDistance = 5.0f;
    mNamedParameters.mLooseAttachmentTakedown3.mfHeight = 0.25f;
    mNamedParameters.mLooseAttachmentTakedown3.mbLookFromTarget = true;

    mNamedParameters.mGyroCamTruckFront = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamTruckFront.mAttachmentTruckParams.mfInitialOffsetDistance = 7.5f;
    mNamedParameters.mGyroCamTruckFront.mAttachmentTruckParams.mfConvergenceTimeSecs = 2.0f;
    mNamedParameters.mGyroCamTruckFront.mbUseTruck = true;

    mNamedParameters.mGyroCamLeft = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamLeft.mbUseSideVector = true;

    mNamedParameters.mGyroCamRight = mNamedParameters.mGyroCamDefaultParams;
    mNamedParameters.mGyroCamRight.mbUseSideVector = true;
    mNamedParameters.mGyroCamRight.mbInvertVector = true;

    mNamedParameters.mAftertouchCrashParams.mfFastHeight = 0.5f;
    mNamedParameters.mAftertouchCrashParams.mfSlowHeight = 0.5f;

    mNamedParameters.mCrashDebugParams.mfSlowDistance = 3.75f;
    mNamedParameters.mCrashDebugParams.mfFastDistance = 15.0f;
    mNamedParameters.mCrashDebugParams.mfSlowHeight = 1.875f;
    mNamedParameters.mCrashDebugParams.mfFastHeight = 7.5f;
    mNamedParameters.mCrashDebugParams.mfFOV = 50.0f;
    mNamedParameters.mCrashDebugParams.mfPitch = 25.0f;

    mNamedParameters.maLookAroundCarCamParameters.mLookerParams.mfTargetSubjectXScreenOffset = 0.125f;
    mNamedParameters.maLookAroundCarCamParameters.mLookerParams.mfTargetSubjectXSize = 0.75f;
    mNamedParameters.maLookAroundCarCamParameters.mLookerParams.mfTargetSubjectYScreenOffset = -0.125f;
    mNamedParameters.maLookAroundCarCamParameters.mLookerParams.mfTargetSubjectYSize = 0.75f;

    BehaviourParameterNamingSerialiser lSerialiser;
    Serialise(lSerialiser);
}

// ----------------------------------------------------------------------------
// The camera tweaker's "Save" / "Load" actions: the whole bank to / from "d:\\camera.txt".
// ----------------------------------------------------------------------------
void BehaviourParameterBank::LoadParameters(void* lpVoid)
{
    BehaviourParameterBank* lpBehaviourParameterBank = static_cast<BehaviourParameterBank*>(lpVoid);

    TextFileReadSerialiser lrSerialiser;
    lrSerialiser.Construct("d:\\camera.txt");
    lpBehaviourParameterBank->Serialise(lrSerialiser);
    lrSerialiser.Destruct();
}

void BehaviourParameterBank::SaveParameters(void* lpVoid)
{
    BehaviourParameterBank* lpBehaviourParameterBank = static_cast<BehaviourParameterBank*>(lpVoid);

    TextFileWriteSerialiser lrSerialiser;
    lrSerialiser.Construct("d:\\camera.txt");
    lpBehaviourParameterBank->Serialise(lrSerialiser);
    lrSerialiser.Destruct();
}

template void SerialiseBehaviourParameters<DebugMenuSerialiser>(const char*, Behaviour::Parameters&, DebugMenuSerialiser&);
template void SerialiseBehaviourParameters<TextFileReadSerialiser>(const char*, Behaviour::Parameters&, TextFileReadSerialiser&);
template void SerialiseBehaviourParameters<TextFileWriteSerialiser>(const char*, Behaviour::Parameters&, TextFileWriteSerialiser&);
template void SerialiseBehaviourParameters<TestbedSetupSerialiser>(const char*, Behaviour::Parameters&, TestbedSetupSerialiser&);
template void SerialiseBehaviourParameters<BehaviourParameterNamingSerialiser>(const char*, Behaviour::Parameters&, BehaviourParameterNamingSerialiser&);
template void BehaviourParameterBank::Serialise<TextFileReadSerialiser>(TextFileReadSerialiser&);
template void BehaviourParameterBank::Serialise<TextFileWriteSerialiser>(TextFileWriteSerialiser&);
template void BehaviourParameterBank::Serialise<TestbedSetupSerialiser>(TestbedSetupSerialiser&);
template void BehaviourParameterBank::Serialise<BehaviourParameterNamingSerialiser>(BehaviourParameterNamingSerialiser&);

} // namespace Camera
} // namespace BrnDirector
