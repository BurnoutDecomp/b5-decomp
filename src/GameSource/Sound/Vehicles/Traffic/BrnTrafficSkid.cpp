#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficSkid.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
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
// FLAG (replay serialiser not in this tree): while the sound serialiser plays back,
// the console's ProcessUpdate takes mfDriftFactor from the recorded traffic entity, and
// while it records it writes mfDriftFactor there. This tree's SoundLogicModule holds
// no SoundSerialiser, so the live drift factor is always used.
//
// Not carried: the KB_SKID_PRINT_INFO developer TTY lines in CalculateDriftParameter,
// gated on a switch that is zero in the image.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

namespace
{
const u32 KAU_TRAFFIC_SKID_PARAMETERS[5] =
{
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_pitch" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_volume" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_azimuth" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_drift" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_size" ) ),
};

const u32 KAU_TRAFFIC_SKID_SENDS[2] =
{
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "Send01" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "ReverbSend" ) ),
};

u32 guSkidVoiceWitnesses = 0;
u32 guSkidReleaseWitnesses = 0;
u32 guSkidFinishedWitnesses = 0;
} // namespace

// BrnTrafficSkid.cpp:47..53 (DWARF): the drift model's tuning values are plain (non-const)
// float32_t variables of namespace Traffic, so ARTIST reads them from .data (0x82F2CC00..
// 0x82F2CC14 = 12.0, 8.0, 1023.0, 4.0, 1.12060546875, 0.8408203125; e.g. lfs at 0x826F0D80,
// 0x82698AF4). The lateral and longitudinal wheel speeds each count 1.0 at these maxima, the
// drift parameter tops out at 1023, and the skid fades after 4 s physical; the pitch scale is
// for a car (class 0) and for anything bigger.
f32 KF_SKID_MAX_EXPECTED_LATERAL = 12.0f;
f32 KF_SKID_MAX_EXPECTED_LONG    = 8.0f;
f32 KF_SKID_MAX_DRIFT            = 1023.0f;
f32 KF_SKID_MAX_TIME             = 4.0f;
f32 KF_SKID_SMALL_PITCH          = 1.12060546875f;
f32 KF_SKID_LARGE_PITCH          = 0.8408203125f;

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
    mSkidFunctionPointer.Construct( this, &TrafficSkid::OnPostInitVoice );
    CgsSound::Logic::EffectBase::Attach();
    mfDriftFactor = 0.0f;
    mfTimeAsPhysical = 0.0f;

    CgsSound::Logic::StateManager* lpPlayerStateMan = GetLogicModule()->GetEnvironment().GetStateManager( 1 );
    CGS_ASSERT_AT( lpPlayerStateMan != 0, "lpPlayerStateMan", KAC_TRAFFIC_SKID_FILE, 166);
    const CgsSound::Playback::Name lSkidsContentName( "Skids.abi" );
    CgsSound::Logic::Content* lpSkidsContent = lpPlayerStateMan->GetContent( lSkidsContentName );
    CGS_ASSERT_AT( lpSkidsContent != 0, "lpSkidsContent", KAC_TRAFFIC_SKID_FILE, 169);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule        = GetLogicModule();
    lParams.mpOnPostInit         = &mSkidFunctionPointer;
    lParams.mFactoryName         = static_cast<u32>( CgsSound::Playback::AemsFactory::SK_NAME.GetValue() );
    lParams.mVoiceSpecName       = static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_Skids_Traffic" ) );
    lParams.mpContent            = lpSkidsContent;
    lParams.mContentSpecName     = 0;
    lParams.mSlotName            = static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_Slot" ) );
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
        mfTimeAsPhysical = 0.0f;
        mfDriftFactor = 0.0f;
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
    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTrafficSoundEntity = mpTrafficControl->GetTrafficEntity();
    CGS_ASSERT_AT( lpTrafficSoundEntity != 0, "lpTrafficSoundEntity", KAC_TRAFFIC_SKID_FILE, 277);

    const CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE leStageBefore = mSkidVoice.GetUpdateStage();
    mSkidVoice.Update();

    if ( !mSkidVoice.IsAlive() )
        return;

    const f32 lfVolume      = GetMixerOutputValue( 0, Nicotine::DMixIO::DMX_VOL );
    const f32 lfPitch       = GetMixerOutputValue( 1, Nicotine::DMixIO::DMX_PITCH );
    const f32 lfAzimuth     = GetMixerOutputValue( 2, Nicotine::DMixIO::DMX_AZIM );
    const f32 lfReverbSend  = GetRWACMixerOutputValue( 4, Nicotine::DMixIO::DMX_VOL );
    const f32 lfSizePitch   = ( lpTrafficSoundEntity->muVehicleClass != 0 ) ? KF_SKID_LARGE_PITCH : KF_SKID_SMALL_PITCH;

    mSkidVoice.SetParameter( 0, lfSizePitch * lfPitch, &KAU_TRAFFIC_SKID_PARAMETERS[0] );
    mSkidVoice.SetParameter( 1, lfVolume,              &KAU_TRAFFIC_SKID_PARAMETERS[1] );
    mSkidVoice.SetParameter( 2, lfAzimuth,             &KAU_TRAFFIC_SKID_PARAMETERS[2] );
    mSkidVoice.SetParameter( 3, mfDriftFactor,         &KAU_TRAFFIC_SKID_PARAMETERS[3] );
    mSkidVoice.SetGain( 0, 4.0f,         &KAU_TRAFFIC_SKID_SENDS[0] );
    mSkidVoice.SetGain( 1, lfReverbSend, &KAU_TRAFFIC_SKID_SENDS[1] );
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
f32 TrafficSkid::CalculateDriftParameter( const BrnPhysics::Vehicle::PhysicalTrafficState& lrPhysicalTrafficState )
{
    f32 lfDrift = 0.0f;
    f32 lfWheelsOnGround = 0.0f;

    if ( lrPhysicalTrafficState.mfSpeed > 0.0f )
    {
        for ( u32 luWheel = 0; luWheel < 4; ++luWheel )
        {
            const BrnPhysics::Vehicle::WheelLite& lrWheel = lrPhysicalTrafficState.maWheels[luWheel];
            if ( !lrWheel.mRoadContact.mbIsOnGround )
                continue;

            f32 lfLongitudinal = ( lrPhysicalTrafficState.mfSpeed
                                   - std::fabs( lrWheel.mfRadiansPerSecond ) * lrWheel.mfRadius )
                                 / KF_SKID_MAX_EXPECTED_LONG;
            const f32 lfLateral = rw::math::vpu::Dot( lrWheel.mVelocity, lrPhysicalTrafficState.mTransform.Right() )
                                  / KF_SKID_MAX_EXPECTED_LATERAL;
            lfLongitudinal = ( lfLongitudinal >= 0.0f ) ? lfLongitudinal : 0.0f;

            lfWheelsOnGround += 1.0f;
            lfDrift += std::fabs( lfLateral ) + lfLongitudinal;
        }

        if ( lfWheelsOnGround > 0.0f )
        {
            f32 lfScaled = ( lfDrift / lfWheelsOnGround ) * KF_SKID_MAX_DRIFT;
            lfScaled = ( -lfScaled >= 0.0f ) ? 0.0f : lfScaled;
            lfDrift = ( ( KF_SKID_MAX_DRIFT - lfScaled ) >= 0.0f ) ? lfScaled : KF_SKID_MAX_DRIFT;
        }
    }
    return lfDrift;
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound

#undef KAC_ARTIST_ASSERT_FILE
