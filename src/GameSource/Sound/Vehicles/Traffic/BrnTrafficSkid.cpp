#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficSkid.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficControl.h"
#include "GameSource/Sound/BrnDebugComponent.h"   // mLogCombined
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"   // K_SKIDS_CONTENT_NAME
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"   // PhysicalTrafficState
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// ARTIST 0x820AF0A8: the assert file (__FILE__) of this unity member, a literal.
#define KAC_ARTIST_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" \
    "../Sound/Vehicles/Traffic/BrnTrafficSkid.cpp"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "rw/math/vpu/vector3_operation.h"

#include <cmath>

// =============================================================================
// BrnSound::Logic::Traffic::TrafficSkid -- out-of-line bodies.
//
// The AEMS names are the console's CRT-hashed tables: ParameterIndexes::
// AEMS_Skids_Traffic (AEMS_pitch, AEMS_volume, AEMS_azimuth, AEMS_drift, AEMS_size) and
// SendIndexes::AEMS_Skids_Traffic (Send01, ReverbSend) -- the same tables AISkidEffect
// reads.
//
// While the sound serialiser plays back, the console's ProcessUpdate takes mfDriftFactor
// from the recorded traffic entity, and while it records it writes mfDriftFactor there
// (the SoundLogicModule's mSoundSerialiser, +0x13600).
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

// BrnTrafficSkid.cpp:47..53 (DWARF): the drift model's tuning values are plain (non-const)
// float32_t variables of namespace Traffic, so ARTIST reads them from .data (0x82F2CC00..
// 0x82F2CC14 = 12.0, 8.0, 1023.0, 4.0, 1.12060546875, 0.8408203125; e.g. lfs at 0x826F0D80,
// 0x82698AF4). The lateral and longitudinal wheel speeds each count 1.0 at these maxima, the
// drift parameter tops out at 1023, and the skid fades after 4 s physical; the pitch scale is
// for a car (class 0) and for anything bigger.
static f32 KF_SKID_MAX_EXPECTED_LATERAL = 12.0f;           // 0x82F2CC00
static f32 KF_SKID_MAX_EXPECTED_LONG    = 8.0f;            // 0x82F2CC04
static f32 KF_SKID_MAX_DRIFT            = 1023.0f;         // 0x82F2CC08
static f32 KF_SKID_MAX_TIME             = 4.0f;            // 0x82F2CC0C
static f32 KF_SKID_SMALL_PITCH          = 1.12060546875f;  // 0x82F2CC10
static f32 KF_SKID_LARGE_PITCH          = 0.8408203125f;   // 0x82F2CC14
static bool KB_SKID_PRINT_INFO = false;                           // 0x82FFB84A

#define KAC_TRAFFIC_SKID_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Traffic/BrnTrafficSkid.cpp"

// The console constructor inlines the BrnEffectObject base zero-inits and both leaf
// vtables, constructs mSkidVoice and installs the functor's vtable.
TrafficSkid::TrafficSkid()
    : BrnEffectObject()
    , mSkidVoice()
    , mSkidFunctionPointer()
{
}

// The scalar deleting destructor is fully inlined on the console: the voice wrapper
// destructor, then the BrnEffectObject settle.
// (~TrafficSkid is implicit: see the header.)

// MemBase::operator new(0xB0, "TrafficSkid", flavour) + the constructor; returns the
// EffectObject view (+0x04).
CgsSound::Logic::EffectObject* TrafficSkid::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficSkid();
    else
        return new (sTypeInfo.typeName, true) TrafficSkid();
}

// Descriptor {0x30020, "TrafficSkid", BrnEffectObject::sTypeInfo, &CreateObject}.
// ARTIST 0x82F2E8E0: {0x30020, "TrafficSkid", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TrafficSkid::sTypeInfo(
    196640, "TrafficSkid", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &TrafficSkid::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficSkid::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficSkid::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* TrafficSkid::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// One controller: control 0, the TrafficControl (identical code to
// MusicEffect::GetController).
s32 TrafficSkid::GetController( s32 liIndex )
{
    return liIndex == 0 ? 0 : -1;
}

void TrafficSkid::AttachController( CgsSound::Logic::EffectBase* lpController )
{
    if ( lpController->GetEffectID() == 0 )
        mpTrafficControl = static_cast<TrafficControl*>( lpController );
}

// The EffectBase attach, then the skid voice created (not played) on the PLAYER state
// manager's Skids.abi.
bool TrafficSkid::Attach()
{
    CgsSound::Logic::EffectBase::Attach();
    mSkidFunctionPointer.Construct( this, &TrafficSkid::OnPostInitVoice );
    mfDriftFactor = 0.0f;
    mfTimeAsPhysical = 0.0f;

    CgsSound::Logic::StateManager* lpPlayerStateMan = GetLogicModule()->GetEnvironment().GetStateManager( 1 );
    CGS_ASSERT_AT( lpPlayerStateMan != 0, "lpPlayerStateMan", KAC_TRAFFIC_SKID_FILE, 166);
    // ARTIST 0x826F0B8C..0x826F0B9C: the skids content name is the file-scope Name object 0x82FFBF74.
    const CgsSound::Logic::Content* lpSkidsContent = lpPlayerStateMan->GetContent( BrnSound::Vehicles::K_SKIDS_CONTENT_NAME );
    CGS_ASSERT_AT( lpSkidsContent != 0, "lpSkidsContent", KAC_TRAFFIC_SKID_FILE, 169);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule        = GetLogicModule();
    lParams.mpOnPostInit         = &mSkidFunctionPointer;
    lParams.mFactoryName         = static_cast<u32>( CgsSound::Playback::AemsFactory::SK_NAME.GetValue() );
    lParams.mVoiceSpecName       = static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_Skids_Traffic" ) );
    lParams.mSlotName            = static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_Slot" ) );
    lParams.mpContent            = lpSkidsContent;
    lParams.mSendName            = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());
    lParams.mSubMixVoiceID       = 1;
    lParams.mReverbSendName      = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F0C34)
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex          = 0;
    mSkidVoice.Create( lParams );
    return true;
}

// Only a physical car skids: the time as a physical body accumulates, the voice is
// (re)started, and the drift parameter is read from the car's PhysicalTrafficState --
// fading to zero over the two seconds after KF_SKID_MAX_TIME.
void TrafficSkid::UpdateParams( f32 lf32TimeStep )
{
    // DWARF locals BrnTrafficSkid.cpp:212 / 230 / 233 / 236 / 245; asserts on ARTIST's lines
    // 213 and 231 (0x826F0C90, 0x826F0D34).
    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTrafficSoundEntity = mpTrafficControl->GetTrafficEntity();
    CGS_ASSERT_AT( lpTrafficSoundEntity != 0,
                 "lpTrafficSoundEntity", KAC_TRAFFIC_SKID_FILE, 213  );

    if ( !lpTrafficSoundEntity->mbIsPhysical )
    {
        mfDriftFactor = 0.0f;
        mfTimeAsPhysical = 0.0f;
        return;
    }

    mfTimeAsPhysical += lf32TimeStep;
    if ( mSkidVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING )
    {
        mSkidVoice.Play( 0 );
    }

    BrnSound::Module::Io::LogicInputBuffer* lpInputBuffer =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetBrnInputStructure();
    CGS_ASSERT_AT( lpInputBuffer != 0,  "lpInputBuffer", KAC_TRAFFIC_SKID_FILE, 231  );
    const BrnSound::Module::Io::RootInputBuffer::PhysicalTrafficStateQueue* lpPhysicalTrafficStates =
        lpInputBuffer->GetPhysicalTrafficStates();

    const s32 liPhysicalIndex = FindPhysicalTrafficState( lpPhysicalTrafficStates, lpTrafficSoundEntity->mEntityId );
    if ( liPhysicalIndex != -1 )
    {
        mfDriftFactor = CalculateDriftParameter( lpPhysicalTrafficStates->GetEvent( liPhysicalIndex ) );
        if ( mfTimeAsPhysical > KF_SKID_MAX_TIME )
        {
            // Fade to zero over the two seconds after KF_SKID_MAX_TIME (rw::math::fpu::Max, fsel).
            const f32 lfDriftFactorScale =
                rw::math::fpu::Max<float>( ( KF_SKID_MAX_TIME + 2.0f ) - mfTimeAsPhysical, 0.0f ) * 0.5f;
            mfDriftFactor = lfDriftFactorScale * mfDriftFactor;
        }
    }
}

// While the voice is alive: pitch (the mixer pitch scaled by the car's size), volume,
// azimuth and the drift factor; Send01 at 4.0 and the reverb send from mixer output 4.
void TrafficSkid::ProcessUpdate()
{
    // ARTIST 0x826E32CC..0x826E32D8 forms the serialiser address (module + 0x13600) once, before the entity is read, and keeps it
    // in a register for both replay tests (X360-only: the PS3 DWARF has no sound serialiser, so lrSerialiser and lpState
    // have no DWARF entry; the same shape as TrafficInAir::ProcessUpdate).
    BrnReplays::SoundSerialiser& lrSerialiser =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetSoundSerialiser();
    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTrafficSoundEntity = mpTrafficControl->GetTrafficEntity();
    CGS_ASSERT_AT( lpTrafficSoundEntity != 0, "lpTrafficSoundEntity", KAC_TRAFFIC_SKID_FILE, 277);

    // ARTIST 0x826E3304..0x826E3398: while the replay sound serialiser plays back (modes 4 / 5 / 6) mfDriftFactor comes from
    // the recorded entity state, while it records (modes 1 / 2 / 3) the live value is written there.
    if ( lrSerialiser.IsPlaying() )
    {
        BrnReplays::SoundSerialiserTrafficEntityState* lpState = lrSerialiser.GetTrafficEnt( lpTrafficSoundEntity->mEntityId );
        if ( lpState )
            mfDriftFactor = lpState->mfDriftFactor;
    }
    else if ( lrSerialiser.IsRecording() )
    {
        BrnReplays::SoundSerialiserTrafficEntityState* lpState = lrSerialiser.GetTrafficEnt( lpTrafficSoundEntity->mEntityId );
        if ( lpState )
            lpState->mfDriftFactor = mfDriftFactor;
    }

    mSkidVoice.Update();

    if ( !mSkidVoice.IsAlive() )
        return;

    const f32 lfSkidVolume  = GetMixerOutputValue( 0, Nicotine::DMixIO::DMX_VOL );
    f32 lfSkidPitch         = GetMixerOutputValue( 1, Nicotine::DMixIO::DMX_PITCH );
    const f32 lfSkidAzimuth = GetMixerOutputValue( 2, Nicotine::DMixIO::DMX_AZIM );
    const f32 lfSkidReverb  = GetRWACMixerOutputValue( 4, Nicotine::DMixIO::DMX_VOL );

    using namespace BrnSound::ParameterIndexes::AEMS_Skids_Traffic;
    using namespace BrnSound::SendIndexes::AEMS_Skids_Traffic;
    // ARTIST 0x826E3488: the entity is read again through the control for the size pitch.
    // PS3 :282 / :284 / :288: an if / else scales the pitch in place; the four SetParameter lines follow (:291..:294). The XDK
    // merges the two products (0x826E34AC), ahead of the first SetParameter's voice test.
    if ( mpTrafficControl->GetTrafficEntity()->muVehicleClass == 0 )
    {
        lfSkidPitch *= KF_SKID_SMALL_PITCH;
    }
    else
    {
        lfSkidPitch *= KF_SKID_LARGE_PITCH;
    }
    mSkidVoice.SetParameter( 0, lfSkidPitch,    gaAEMS_Skids_TrafficParameterNames[0] );
    mSkidVoice.SetParameter( 1, lfSkidVolume,   gaAEMS_Skids_TrafficParameterNames[1] );
    mSkidVoice.SetParameter( 2, lfSkidAzimuth,  gaAEMS_Skids_TrafficParameterNames[2] );
    mSkidVoice.SetParameter( 3, mfDriftFactor,  gaAEMS_Skids_TrafficParameterNames[3] );
    mSkidVoice.SetGain( 0, 4.0f,        gaAEMS_Skids_TrafficSendNames[0] );   // 0x82004EF4 (0x826E3574)
    mSkidVoice.SetGain( 1, lfSkidReverb, gaAEMS_Skids_TrafficSendNames[1] );
}

// A staged detach over meDetachState: release the voice, then the BrnEffectObject
// detach, then finished.
bool TrafficSkid::Detach()
{
    switch ( meDetachState )
    {
    case E_DETACH_STATE_NONE:
    case E_DETACH_STATE_BEGIN:
        meDetachState = E_DETACH_STATE_BEGIN;

        mSkidVoice.Release();
        // fall through
    case E_DETACH_STATE_UPDATING:
        meDetachState = E_DETACH_STATE_UPDATING;
        if ( !BrnSound::Logic::BrnEffectObject::Detach() )
            return false;
        // fall through
    case E_DETACH_STATE_FINISHED:
        meDetachState = E_DETACH_STATE_FINISHED;
        return true;
    default:
        return false;
    }
}

// The index of the LAST queued physical-traffic state whose entity id matches, or -1.
s32 TrafficSkid::FindPhysicalTrafficState(
    const BrnSound::Module::Io::RootInputBuffer::PhysicalTrafficStateQueue* lpPhysicalTrafficStates,
    CgsSceneManager::EntityId lEntityId )
{
    CGS_ASSERT_AT( lpPhysicalTrafficStates != 0,
        "lpPhysicalTrafficStates", KAC_ARTIST_ASSERT_FILE,
            413 /* ARTIST 0x826989E4 */ );
    s32 liFound = -1;
    for ( s32 liIndex = 0; liIndex < lpPhysicalTrafficStates->GetLength(); ++liIndex )
    {
        if ( static_cast<u32>(lEntityId) == static_cast<u32>(lpPhysicalTrafficStates->GetEvent( liIndex ).mEntityID) )
            liFound = liIndex;
    }
    return liFound;
}

// Empty on the console (the functor's target is the shared empty body).
void TrafficSkid::OnPostInitVoice( CgsSound::Logic::VoiceWrapper& /*lrVoice*/ )
{
}

// For a moving car: over the wheels on the ground, the lateral wheel speed (its
// velocity along the car's right axis) and the longitudinal slip (car speed minus the
// wheel's rolling speed, never negative), each normalised; their mean scaled to
// KF_SKID_MAX_DRIFT and clamped to [0, KF_SKID_MAX_DRIFT].
// DWARF BrnTrafficSkid.cpp:411, locals lfDriftParam :415, lfNumWheelsOnGround :416, liWheel :420, lWheelLite :423,
// lfLateral :426, lfWheelSpeed :430, lfLong :432. ARTIST 0x82698A48.
f32 TrafficSkid::CalculateDriftParameter( const BrnPhysics::Vehicle::PhysicalTrafficState& lPhysicalState )
{
    f32 lfDriftParam = 0.0f;
    f32 lfNumWheelsOnGround = 0.0f;

    if ( lPhysicalState.mfSpeed > 0.0f )                                                    // :418
    {
        for ( s32 liWheel = 0; liWheel < 4; ++liWheel )
        {
            const BrnPhysics::Vehicle::WheelLite& lWheelLite = lPhysicalState.maWheels[liWheel];
            if ( lWheelLite.mRoadContact.mbIsOnGround )                                     // :424
            {
                f32 lfLateral = rw::math::vpu::Dot( lWheelLite.mVelocity, lPhysicalState.mTransform.Right() );   // :426
                lfLateral = lfLateral / KF_SKID_MAX_EXPECTED_LATERAL;                       // :427
                f32 lfWheelSpeed = rw::math::fpu::Abs( lWheelLite.mfRadiansPerSecond ) * lWheelLite.mfRadius;    // :430
                f32 lfLong = rw::math::fpu::Max( ( lPhysicalState.mfSpeed - lfWheelSpeed ) / KF_SKID_MAX_EXPECTED_LONG, 0.0f );   // :432

                if ( KB_SKID_PRINT_INFO )                                                   // :435
                    BrnSound::Debug::DebugComponent::mLogCombined << "La=" << lfLateral << ",Lo=" << lfLong << ", ";

                lfDriftParam += rw::math::fpu::Abs( lfLateral ) + lfLong;                   // :440
                lfNumWheelsOnGround += 1.0f;
            }
        }

        if ( lfNumWheelsOnGround > 0.0f )                                                   // :445
        {
            lfDriftParam = lfDriftParam / lfNumWheelsOnGround;
            lfDriftParam = rw::math::fpu::Clamp( lfDriftParam * KF_SKID_MAX_DRIFT, 0.0f, KF_SKID_MAX_DRIFT );   // :447
        }
    }

    if ( KB_SKID_PRINT_INFO )                                                               // :452
        BrnSound::Debug::DebugComponent::mLogCombined << "[Total=" << lfDriftParam << "], [Speed=" << lPhysicalState.mfSpeed << "]\n";

    return lfDriftParam;                                                                    // :457
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound

#undef KAC_ARTIST_ASSERT_FILE
