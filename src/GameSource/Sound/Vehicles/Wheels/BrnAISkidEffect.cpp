#include "GameSource/Sound/Vehicles/Wheels/BrnAISkidEffect.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"   // K_SKIDS_CONTENT_NAME
#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"   // K_ReverbSendName
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"
#include "GameSource/GameState/BrnGameEvents.h"   // VehicleImpactEvent
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#define CGS_ARTIST_BRNAISKIDEFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnAISkidEffect.cpp"
// =============================================================================
// BrnSound::Vehicles::Wheels::AISkidEffect -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
//   AISkidEffect::AISkidEffect      @ 0x826D0780 (export-set hole; ppcdis)
//   AISkidEffect::CreateObject      @ 0x826D0840
//   AISkidEffect::GetController     @ 0x82685D38 (ICF-folded with MusicEffect's)
//   AISkidEffect::AttachController  @ 0x82685D48
//   AISkidEffect::Attach            @ 0x826F4D20
//   AISkidEffect::UpdateParams      @ 0x826B8FD0
//   AISkidEffect::ProcessUpdate     @ 0x826E5F10 (export-set hole; ppcdis)
//   AISkidEffect::Detach            @ 0x826F4E98
//   AISkidEffect::ReceiveImpact     @ 0x826B93A0
//   AISkidEffect::Notify            @ 0x826D0920
//   AISkidEffect::GetTypeName       @ 0x82685D28
//   sTypeInfo registration          @ CRT init bank (desc 0x82F2F774)
//
// File-scope constants (DWARF BrnAISkidEffect.cpp): KF_SMALL_SKID_INTENSITY
// flt_82F2CDE0 = 1024, KF_SMALL_SKID_DURATION flt_82F2CDE4 = 1000,
// KF_LARGE_SKID_INTENSITY flt_82F2CDE8 = 1024, KF_LARGE_SKID_DURATION flt_82F2CDEC
// = 1500. The AEMS parameter names ParameterIndexes::AEMS_Skids_Traffic (bss
// table 0x8300A694, CRT thunk 0x82C647D8): AEMS_pitch, AEMS_volume, AEMS_azimuth,
// AEMS_drift, AEMS_size; the sends SendIndexes::AEMS_Skids_Traffic (0x8300865C,
// thunk 0x82C64064): Send01, ReverbSend.
// =============================================================================
#define CGS_ARTIST_BRNPHYSICSCONTROL_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/Engines/BrnPhysicsControl.h"
namespace BrnSound
{
namespace Vehicles
{
extern bool KI_DEBUG_PRINT_CLOSEST_AI_SKIDS; // byte_82FFB813
extern s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX; // dword_82F2CBD8, owned by AIVehicleStateManager
#define CGS_ARTIST_BRNRACECARENTITYMODULEOUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
namespace Wheels
{

// DWARF BrnAISkidEffect.cpp:37 / :38 / :41 / :42: four file-scope floats with external linkage (the dump prints `extern`,
// not const). ARTIST reads them from .data (0x82F2CDE0 / 0x82F2CDE4 / 0x82F2CDE8 / 0x82F2CDEC), not as folded literals.
f32 KF_SMALL_SKID_INTENSITY = 1024.0f;
f32 KF_SMALL_SKID_DURATION  = 1000.0f;
f32 KF_LARGE_SKID_INTENSITY = 1024.0f;
f32 KF_LARGE_SKID_DURATION  = 1500.0f;  // 0x82F2CDEC

namespace
{
const u32 KAU_AI_SKID_PARAMETERS[5] =
{
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_pitch" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_volume" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_azimuth" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_drift" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "AEMS_size" ) ),
};
const u32 KAU_AI_SKID_SENDS[2] =
{
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "Send01" ) ),
    static_cast<u32>( CgsSound::Playback::Name::MakeHash( "ReverbSend" ) ),
};
} // namespace

// @ 0x826D0780: the BrnEffectObject base construction (inlined), mpPhysicsControl = 0, the PathLine<2>
// constructor (ClearStages call, then the completed flag), VoiceWrapper::VoiceWrapper on mSkidsVoice, and
// mfDriftFactor = 0 AFTER that call (0x826D0814): a constructor-body store, not an initialiser (DWARF
// BrnAISkidEffect.h:99..:103 lists it before mSkidsVoice, so an initialiser would be stored before the call).
AISkidEffect::AISkidEffect()
    : BrnSound::Logic::BrnEffectObject()
    , mpPhysicsControl( 0 )
    , mDriftInterp()
    , mSkidsVoice()
{
    mfDriftFactor = 0.0f;
}

AISkidEffect::~AISkidEffect()
{
}

// @ 0x826D0840: MemBase::operator new(200, "AISkidEffect", flavour) + ctor.
CgsSound::Logic::EffectObject* AISkidEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) AISkidEffect();
    else
        return new (sTypeInfo.typeName, true) AISkidEffect();
}

// Descriptor 0x82F2F774: {0x20040, "AISkidEffect", base BrnEffectObject (0x82F2E7FC),
// &CreateObject}.
// ARTIST 0x82F2F774: {0x20040, "AISkidEffect", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> AISkidEffect::sTypeInfo(
    131136, "AISkidEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &AISkidEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* AISkidEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* AISkidEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* AISkidEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// @ 0x82685D38: `subfic r11, r4, 0 ; subfe r3, r11, r11` == (slot == 0) ? 0 : -1
// -- one controller, effect id 0 (the AI physics control).
s32 AISkidEffect::GetController( s32 aiSlot )
{
    return aiSlot == 0 ? 0 : -1;
}

// @ 0x82685D48: `if ((ctl->miObjectId & 0x7F0) == 0) mpPhysicsControl = ctl`.
void AISkidEffect::AttachController( CgsSound::Logic::EffectBase* apController )
{
    if ( apController->GetEffectID() == 0 )
        mpPhysicsControl = static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>( apController );
}

// ---------------------------------------------------------------------------
// AISkidEffect::Attach()  @ 0x826F4D20
//   EffectBase::Attach (the +0xE attach count / +0x24 detach stage, inlined);
//   playerMan = module->mEnvironment.mapStateManagers[1]     ; module+0x2958, assert "lpPlayerStateMan" (cpp:276)
//   skids = playerMan->GetContent(Name("Skids.abi"))         ; dword_82FFBF74, assert "lpSkidsContent" (cpp:279)
//   CreateParams{module, onPostInit 0, AemsFactory, "AEMS_Skids_Traffic", skids, spec 0,
//                "AEMS_Slot", "Send01", submix 1, "ReverbSend", reverb submix 2, sendIndex 0}
//   mSkidsVoice.Create(params); mSkidsVoice.Play(0); return 1;
// ---------------------------------------------------------------------------
bool AISkidEffect::Attach()
{
    // DWARF BrnAISkidEffect.cpp:265 / :266: function-local statics K_VOICE / K_SLOT (guard word 0x8300C780, bits 1 / 2), built ahead of
    // everything else; the skids bank name is the player state manager's K_SKIDS_CONTENT_NAME (0x82FFBF74), the send names are
    // CgsSubmixVoice.h's K_DefaultSendName (0x8300A6E0) and BrnSound::Logic::K_ReverbSendName (0x83008170).
    static const CgsSound::Playback::Name K_VOICE( "AEMS_Skids_Traffic" );
    static const CgsSound::Playback::Name K_SLOT( "AEMS_Slot" );

    if ( !CgsSound::Logic::EffectBase::Attach() )
        return false;

    CgsSound::Logic::StateManager* lpPlayerStateMan =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetEnvironment().GetStateManager( 1 );
    CGS_ASSERT_AT( lpPlayerStateMan != 0, "lpPlayerStateMan", CGS_ARTIST_BRNAISKIDEFFECT_FILE, 276);
    const CgsSound::Logic::Content* lpSkidsContent = lpPlayerStateMan->GetContent( K_SKIDS_CONTENT_NAME );
    CGS_ASSERT_AT( lpSkidsContent != 0, "lpSkidsContent", CGS_ARTIST_BRNAISKIDEFFECT_FILE, 279);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule       = GetLogicModule();
    lParams.mFactoryName        = static_cast<u32>( CgsSound::Playback::AemsFactory::SK_NAME.GetValue() );
    lParams.mVoiceSpecName      = static_cast<u32>( K_VOICE.GetValue() );
    lParams.mpContent           = lpSkidsContent;
    lParams.mSlotName           = static_cast<u32>( K_SLOT.GetValue() );
    lParams.mSendName           = static_cast<u32>( CgsSound::Playback::K_DefaultSendName.GetValue() );
    lParams.mSubMixVoiceID      = 1;
    lParams.mReverbSendName     = static_cast<u32>( BrnSound::Logic::K_ReverbSendName.GetValue() );
    lParams.mReverbSubMixVoiceID = 2;
    lParams.miSendIndex         = 0;
    mSkidsVoice.Create( lParams );
    mSkidsVoice.Play( 0 );
    return true;
}
// ---------------------------------------------------------------------------
// AISkidEffect::UpdateParams(f32)  @ 0x826B8FD0
//   <four lazily-hashed names AEMS_yaw/drift/reverse/speed (dword_8300C71C..728) are
//    computed here and never read by this body -- not carried>
//   raw = mpPhysicsControl->mpVehiclePhysicsData (assert, BrnPhysicsControl.h:475)
//   drift = raw->mfAbsDriftScale * 1024.0
//   if (IsCrashing.cur == 1 && IsCrashing.prev != cur)                   ; just started crashing
//       mDriftInterp.Initialize(current, KF_SMALL_SKID_INTENSITY, 100.0, LINEAR)
//       mDriftInterp.AddLinkedStage(0.0, KF_SMALL_SKID_DURATION, LINEAR)
//   mDriftInterp.Update(dt)
//   mfDriftFactor = max(mDriftInterp.current, drift)                     ; fsel @0x826B9184
//   SetMixerInputValue(0, clamp(mfDriftFactor * 32.0, 0, 32767))         ; 0x826B9190..0x826B91B4
//   <byte_82FFB813: nearest-state TTY detail plus world-space drift-factor text>
// ---------------------------------------------------------------------------
void AISkidEffect::UpdateParams( f32 lf32TimeStep )
{
    // DWARF BrnAISkidEffect.cpp:139..:142: four function-local Name objects nothing reads. ARTIST builds them behind one
    // guard word (bits 1 / 2 / 4 / 8, 0x826B8FF8..0x826B90A8) ahead of everything else in the function.
    static const CgsSound::Playback::Name K_YAW( "AEMS_yaw" );
    static const CgsSound::Playback::Name K_DRIFT( "AEMS_drift" );
    static const CgsSound::Playback::Name K_REVERSE( "AEMS_reverse" );
    static const CgsSound::Playback::Name K_SPEED( "AEMS_speed" );

    const BrnSound::Vehicles::Engines::PhysicsControl::PhysicsData& lPhysicsData = mpPhysicsControl->GetPhysicsData();
    const BrnSound::Vehicles::VehicleData* lpRawData = mpPhysicsControl->GetRawPhysicsData();
    // DWARF :149 `float lfDriftScale`; PS3 reads the raw drift scale on line :151, so the local is the constant.
    float lfDriftScale = 1024.0f;  // 0x820B1B68
    f32 lf32Drift = lpRawData->mfAbsDriftScale * lfDriftScale;

    if ( lPhysicsData.IsCrashing.HasChangedTo( true ) )
    {
        mDriftInterp.Initialize( mDriftInterp.GetValueFloat(), KF_SMALL_SKID_INTENSITY, 100.0f,  // 0x820049E0
                                 CgsSound::Utils::Curve::E_LINEAR );
        mDriftInterp.AddLinkedStage( 0.0f, KF_SMALL_SKID_DURATION, CgsSound::Utils::Curve::E_LINEAR );
    }
    mDriftInterp.Update( lf32TimeStep );

    mfDriftFactor = rw::math::fpu::Max( mDriftInterp.GetValueFloat(), lf32Drift );
    f32 lfMixerDucker = mfDriftFactor * 32.0f;  // 0x82013FA8
    SetMixerInputValue( 0, static_cast<s32>( rw::math::fpu::Clamp( lfMixerDucker, 0.0f, 32767.0f ) ) );  // 0x820AD310

    if ( KI_DEBUG_PRINT_CLOSEST_AI_SKIDS )
    {
        if ( GetInstanceId() == KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX )
        {
            if ( lPhysicsData.IsCrashing.HasChangedTo( true ) )
                BrnSound::Debug::DebugComponent::mLogCombined << "<<< AI IS CRASHING >>>\n";

            BrnSound::Debug::DebugComponent::mLogCombined
                << "lf32Drift: " << lf32Drift
                << "\tYAW: " << lPhysicsData.mYaw.GetCurrent()
                << "\tmDriftInterp: " << mDriftInterp.GetValueFloat()
                << "\tSpeed: " << static_cast<f32>( lPhysicsData.mSpeedMPH ) << "\n";  // DataPoint's conversion (PS3 reads mYaw by reference, not this one)
        }

        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
        rw::math::vpu::Vector3 lPositionToDraw =
            mpPhysicsControl->GetPhysicsData().mPosition3d.GetCurrent() + rw::math::vpu::Vector3( 0.0f, 2.0f, 0.0f );  // 0x82001D9C
        char lsSkidIntensity[32];
        CgsCore::SPrintf( lsSkidIntensity, static_cast<u32>( sizeof( lsSkidIntensity ) ), "%0.1f", mfDriftFactor );
        if ( rw::math::fpu::IsZero( mfDriftFactor ) )
            lDebugRender.DrawText( lPositionToDraw, lsSkidIntensity, 16.0f, rw::RGBA( 255, 255, 255, 255 ) );  // 0x82004000
        else
            lDebugRender.DrawText( lPositionToDraw, lsSkidIntensity, 16.0f, rw::RGBA( 255, 0, 0, 255 ) );  // 0x82004000
    }
}

// ---------------------------------------------------------------------------
// AISkidEffect::ProcessUpdate()  @ 0x826E5F10  (export-set hole, read with ppcdis)
//   mSkidsVoice.Update();
//   if (stage != 7 && stage != 0) {                                     ; wrapper +0x48
//     pitch   = DMix(1, DMX_PITCH); volume = DMix(0, DMX_VOL); azimuth = DMix(2, DMX_AZIM)
//     reverb  = GetRWACMixerOutputValue(4, DMX_VOL)
//     if (voice live) SetParameter(0 AEMS_pitch, pitch) ; (1 AEMS_volume, volume) ;
//                     (2 AEMS_azimuth, azimuth) ; (3 AEMS_drift, mfDriftFactor)
//     if (voice live) SetGain(0 Send01, 4.0) ; SetGain(1 ReverbSend, reverb) }
// ---------------------------------------------------------------------------
void AISkidEffect::ProcessUpdate()
{
    mSkidsVoice.Update();
    const s32 liStage = mSkidsVoice.GetState();
    if ( liStage == 7 || liStage == 0 )
        return;

    const f32 lfVolume  = GetMixerOutputValue( 0, Nicotine::DMixIO::DMX_VOL );
    const f32 lfPitch   = GetMixerOutputValue( 1, Nicotine::DMixIO::DMX_PITCH );
    const f32 lfAzimuth = GetMixerOutputValue( 2, Nicotine::DMixIO::DMX_AZIM );
    const f32 lfReverb  = GetRWACMixerOutputValue( 4, Nicotine::DMixIO::DMX_VOL );

    if ( mSkidsVoice.HasLiveVoice() )
    {
        mSkidsVoice.SetParameter( 0, lfPitch,       &KAU_AI_SKID_PARAMETERS[0] );
        mSkidsVoice.SetParameter( 1, lfVolume,      &KAU_AI_SKID_PARAMETERS[1] );
        mSkidsVoice.SetParameter( 2, lfAzimuth,     &KAU_AI_SKID_PARAMETERS[2] );
        mSkidsVoice.SetParameter( 3, mfDriftFactor, &KAU_AI_SKID_PARAMETERS[3] );
        mSkidsVoice.SetGain( 0, 4.0f,     &KAU_AI_SKID_SENDS[0] );
        mSkidsVoice.SetGain( 1, lfReverb, &KAU_AI_SKID_SENDS[1] );
    }
}

// @ 0x826F4E98: the four-stage detach switch (0/1: Release; 2; 3: BrnEffectObject::
// Detach; return 1) falls straight through in one call; each state is stored as it is
// passed (InAirEffect::Detach's form) and an out-of-range state returns false (0x826F4F28).
bool AISkidEffect::Detach()
{
    switch (meDetachState)
    {
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN;
        mSkidsVoice.Release();
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED;
        BrnSound::Logic::BrnEffectObject::Detach();
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// AISkidEffect::ReceiveImpact(EImpactType, bool)  @ 0x826B93A0
//   scale = hitByPlayer ? 2.0 : 1.0
//   types 1,2:   Initialize(current, KF_SMALL_SKID_INTENSITY, 100, LINEAR); AddLinkedStage(0, KF_SMALL_SKID_DURATION * scale, LINEAR)
//   types 3..6:  Initialize(current, KF_LARGE_SKID_INTENSITY, 100, LINEAR); AddLinkedStage(0, KF_LARGE_SKID_DURATION * scale, LINEAR)
// ---------------------------------------------------------------------------
void AISkidEffect::ReceiveImpact( BrnPhysics::Vehicle::EImpactType leImpactType, bool lbIsVictem )
{
    f32 lfVictemMultiplier = lbIsVictem ? 2.0f : 1.0f;  // 0x82001D9C / 0x82001C98

    // ARTIST 0x826B93D4..0x826B93F4 lays the impact types out as a six-entry jump table (types 1 and 2 share the small
    // skid, 3..6 the large one).
    switch ( leImpactType )
    {
    case BrnPhysics::Vehicle::E_IMPACT_TRADING_PAINT:
    case BrnPhysics::Vehicle::E_IMPACT_NUDGE:
        mDriftInterp.Initialize( mDriftInterp.GetValueFloat(), KF_SMALL_SKID_INTENSITY, 100.0f,  // 0x820049E0
                                 CgsSound::Utils::Curve::E_LINEAR );
        mDriftInterp.AddLinkedStage( 0.0f, KF_SMALL_SKID_DURATION * lfVictemMultiplier, CgsSound::Utils::Curve::E_LINEAR );
        break;
    case BrnPhysics::Vehicle::E_IMPACT_SLAM:
    case BrnPhysics::Vehicle::E_IMPACT_SHUNT:
    case BrnPhysics::Vehicle::E_IMPACT_BOOST_SLAM:
    case BrnPhysics::Vehicle::E_IMPACT_BOOST_SHUNT:
        mDriftInterp.Initialize( mDriftInterp.GetValueFloat(), KF_LARGE_SKID_INTENSITY, 100.0f,  // 0x820049E0
                                 CgsSound::Utils::Curve::E_LINEAR );
        mDriftInterp.AddLinkedStage( 0.0f, KF_LARGE_SKID_DURATION * lfVictemMultiplier, CgsSound::Utils::Curve::E_LINEAR );
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// AISkidEffect::Notify(const MessageHeader*)  @ 0x826D0920
//   if (id == 19 RACE_CAR_IMPACT) {
//     player = module->GetBrnInputStructure()->GetVehicleInterface()->GetPlayerActiveRaceCarIndex()
//              (assert "Player car index hasn't been set")
//     if (player == carA) { if (myIndex == carB) ReceiveImpact(type, true);
//                           if (myIndex == carA) ReceiveImpact(type, false); } }
// ---------------------------------------------------------------------------
void AISkidEffect::Notify( const CgsSound::Io::MessageHeader* lpMessageHeader )
{
    if ( lpMessageHeader->GetEventId() == BrnSound::E_SOUNDMESSAGE_RACE_CAR_IMPACT )
    {
        const CgsSound::Io::Message<const BrnGameState::GameStateModuleIO::VehicleImpactEvent>* lMessage =
            static_cast<const CgsSound::Io::Message<const BrnGameState::GameStateModuleIO::VehicleImpactEvent>*>(
                lpMessageHeader );

        // The player-index assert (BrnRaceCarEntityModuleOutputInterface.h:980, 0x826D0988) is the header-inline
        // GetPlayerActiveRaceCarIndex's own.
        if ( static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )
                 ->GetBrnInputStructure()->GetVehicleInterface().GetPlayerActiveRaceCarIndex()
             == lMessage->mData.meAggressorActiveRaceCarIndex )
        {
            // GetAttachInfo returns the 16-byte AttachInfo by value (DWARF BrnVehicleState.h:156): ARTIST copies it to the
            // stack before each of the two index tests (0x826D09C4..0x826D09D4, 0x826D09F0..0x826D0A08).
            const BrnSound::Vehicles::VehicleState* lpVehicleState =
                static_cast<const BrnSound::Vehicles::VehicleState*>( GetStateBase() );
            if ( lpVehicleState->GetAttachInfo().miVehicleIndex == lMessage->mData.meVictimActiveRaceCarIndex )
                ReceiveImpact( static_cast<BrnPhysics::Vehicle::EImpactType>( lMessage->mData.meImpactType ), true );
            if ( lpVehicleState->GetAttachInfo().miVehicleIndex == lMessage->mData.meAggressorActiveRaceCarIndex )
                ReceiveImpact( static_cast<BrnPhysics::Vehicle::EImpactType>( lMessage->mData.meImpactType ), false );
        }
    }
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
