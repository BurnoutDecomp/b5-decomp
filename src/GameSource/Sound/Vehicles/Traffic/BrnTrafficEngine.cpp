#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficEngine.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficControl.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficStateManager.h"
#include "GameSource/Sound/Traffic/BrnTrafficState.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"

// =============================================================================
// BrnSound::Logic::Traffic::Traffic3DControl / TrafficEngine -- out-of-line bodies.
//
// The AEMS names are the console's CRT-hashed tables: ParameterIndexes::
// AEMS_TrafficEngineClass (AEMS_azimuth, AEMS_velocity, AEMS_surface_Type,
// AEMS_car_Type, AEMS_pitch, AEMS_volume_Engine, AEMS_volume_RoadNoise) and
// SendIndexes::AEMS_TrafficEngineClass (Send01, ReverbSend).
//
// ProcessUpdate also posts the original DrawSphere message and writes the engine
// mixer values to the Sound debug log when their developer switches are enabled.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

u32 KI_SPEW_TRAFFIC = 0; // ARTIST dword_82FFB840
u32 KI_DRAW_ATTACHED = 0; // ARTIST dword_82FFB844

// ---------------------------------------------------------------------------
// Traffic3DControl
// ---------------------------------------------------------------------------

// The vector deleting destructor tears mEngineDataAtrib and the base members down
// through the Brn3DEffectControl destructor chain.
// (~Traffic3DControl is implicit: see the header.)

// MemBase::operator new(0xD0, "Traffic3DControl", flavour), Brn3DEffectControl(), leaf vtable.
CgsSound::Logic::EffectControl* Traffic3DControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) Traffic3DControl();
    else
        return new (sTypeInfo.typeName, true) Traffic3DControl();
}

// Descriptor {0x30010, "Traffic3DControl", Brn3DEffectControl::sTypeInfo, &CreateObject}.
// FLAG: Brn3DEffectControl's own descriptor is not homed, so the chain starts at
// EffectControl's (the Passby3DControl precedent); 0x30010 has no rival to tie-break.
// ARTIST 0x82F2E8AC: {0x30010, "Traffic3DControl", Brn3DEffectControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> Traffic3DControl::sTypeInfo(
    196624, "Traffic3DControl", &BrnSound::Logic::Brn3DEffectControl::sTypeInfo, &Traffic3DControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Traffic3DControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* Traffic3DControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* Traffic3DControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// TrafficEngine
// ---------------------------------------------------------------------------

// The console constructor inlines the BrnEffectObject base zero-inits and both leaf
// vtables, clears the three members and constructs the voice wrapper.
TrafficEngine::TrafficEngine()
    : BrnEffectObject()
    , mu16AemsPatchTrafficIndex( 0 )
    , mpTrafficControl( 0 )
    , mpTraffic3DControl( 0 )
    , mTrafficEngineVoice()
{
}

TrafficEngine::~TrafficEngine()
{
}

// MemBase::operator new(0x94, "TrafficEngine", flavour) + the constructor; returns the
// EffectObject view (+0x04).
CgsSound::Logic::EffectObject* TrafficEngine::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficEngine();
    else
        return new (sTypeInfo.typeName, true) TrafficEngine();
}

// Descriptor {0x30000, "TrafficEngine", BrnEffectObject::sTypeInfo, &CreateObject}.
// ARTIST 0x82F2E8BC: {0x30000, "TrafficEngine", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TrafficEngine::sTypeInfo(
    196608, "TrafficEngine", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &TrafficEngine::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficEngine::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficEngine::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* TrafficEngine::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// Two controllers: slot 0 is control 1 (Traffic3DControl), slot 1 is control 0
// (TrafficControl) -- identical code to RoadnoiseEffect::GetController.
s32 TrafficEngine::GetController( s32 liIndex )
{
    if ( liIndex == 0 )
        return 1;
    if ( liIndex == 1 )
        return 0;
    return -1;
}

void TrafficEngine::AttachController( CgsSound::Logic::EffectBase* lpController )
{
    // ARTIST 0x82684118: a two-case switch (cmplwi 1; blt case 0; bnelr), no default.
    switch ( lpController->GetEffectID() )
    {
    case 0:
        mpTrafficControl = static_cast<TrafficControl*>( lpController );
        break;
    case 1:
        mpTraffic3DControl = static_cast<Traffic3DControl*>( lpController );
        break;
    }
}

// The EffectBase attach, then -- only for a car whose engine runs -- the engine voice
// on the manager's engine bank, played at once, and the car's size class as the AEMS
// patch index.
bool TrafficEngine::Attach()
{
    CgsSound::Logic::EffectBase::Attach();

    TrafficState* lpTrafficState = static_cast<TrafficState*>( GetStateBase() );
    static const CgsSound::Playback::Name K_TRAFFIC_ENGINE_CLASS( "AEMS_TrafficEngineClass" );
    static const CgsSound::Playback::Name K_SLOT( "AEMS_Slot" );
    static const CgsSound::Playback::Name K_SEND( "Send01" );

    if ( lpTrafficState->GetTrafficEntity()->mbIsEngineOn )
    {
        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule        = GetLogicModule();
        lParams.mFactoryName         = static_cast<u32>( CgsSound::Playback::AemsFactory::SK_NAME.GetValue() );
        lParams.mVoiceSpecName       = static_cast<u32>( K_TRAFFIC_ENGINE_CLASS.GetValue() );
        lParams.mSlotName            = static_cast<u32>( K_SLOT.GetValue() );
        lParams.mpContent            = &lpTrafficState->GetTrafficStateManager()->GetEngineAemsBank();
        lParams.mContentSpecName     = 0;
        lParams.mSendName            = static_cast<u32>( K_SEND.GetValue() );
        lParams.miSendIndex          = 0;
        lParams.mSubMixVoiceID       = 1;
        lParams.mReverbSendName      = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F03EC)
        lParams.mReverbSubMixVoiceID = 2;
        mTrafficEngineVoice.Create( lParams );
        mTrafficEngineVoice.Play( 0 );
        mu16AemsPatchTrafficIndex = static_cast<u16>(
            TrafficStateManager::TrafficClassToSize( mpTrafficControl->GetTrafficEntity()->muVehicleClass ) );
    }
    return true;
}

// Empty on the console (the slot holds the shared empty body).
void TrafficEngine::UpdateParams( f32 /*lfTimeStep*/ )
{
}

// Every frame: the voice wrapper advances, then the seven AEMS parameters (mixer
// azimuth / pitch / engine and road-noise volumes, the car's speed in metres per
// second, surface type 0, the size class) and the two sends (Send01 at 1.0, the
// reverb send from mixer output 5).
void TrafficEngine::ProcessUpdate()
{
    const f32 lfParams_AEMS_velocity        = mpTrafficControl->GetTrafficEntity()->mfSpeed * CgsCore::KF_MPH_TO_MPS;
    const f32 lfParams_AEMS_surface_Type    = 0.0f;
    const f32 lfParams_AEMS_car_Type        = static_cast<f32>( mu16AemsPatchTrafficIndex );
    const f32 lfParams_AEMS_azimuth         = GetMixerOutputValue( 3, Nicotine::DMixIO::DMX_AZIM );
    const f32 lfParams_AEMS_pitch           = GetMixerOutputValue( 2, Nicotine::DMixIO::DMX_PITCH );
    const f32 lfParams_AEMS_volume_Engine   = GetMixerOutputValue( 0, Nicotine::DMixIO::DMX_VOL );
    const f32 lfParams_AEMS_volume_RoadNoise = GetMixerOutputValue( 1, Nicotine::DMixIO::DMX_VOL );
    const f32 lfReverbSend                  = GetRWACMixerOutputValue( 5, Nicotine::DMixIO::DMX_VOL );

    mTrafficEngineVoice.Update();

    using namespace BrnSound::ParameterIndexes::AEMS_TrafficEngineClass;
    using namespace BrnSound::SendIndexes::AEMS_TrafficEngineClass;
    mTrafficEngineVoice.SetParameter( 0, lfParams_AEMS_azimuth,          gaAEMS_TrafficEngineClassParameterNames[0] );
    mTrafficEngineVoice.SetParameter( 1, lfParams_AEMS_velocity,         gaAEMS_TrafficEngineClassParameterNames[1] );
    mTrafficEngineVoice.SetParameter( 2, lfParams_AEMS_surface_Type,     gaAEMS_TrafficEngineClassParameterNames[2] );
    mTrafficEngineVoice.SetParameter( 3, lfParams_AEMS_car_Type,         gaAEMS_TrafficEngineClassParameterNames[3] );
    mTrafficEngineVoice.SetParameter( 4, lfParams_AEMS_pitch,            gaAEMS_TrafficEngineClassParameterNames[4] );
    mTrafficEngineVoice.SetParameter( 5, lfParams_AEMS_volume_Engine,    gaAEMS_TrafficEngineClassParameterNames[5] );
    mTrafficEngineVoice.SetParameter( 6, lfParams_AEMS_volume_RoadNoise, gaAEMS_TrafficEngineClassParameterNames[6] );
    mTrafficEngineVoice.SetGain( 1, lfReverbSend, gaAEMS_TrafficEngineClassSendNames[1] );
    mTrafficEngineVoice.SetGain( 0, 1.0f,         gaAEMS_TrafficEngineClassSendNames[0] );

    if ( KI_DRAW_ATTACHED )
    {
        // ARTIST 0x826F00A0..0x826F0100: the payload is written into the message itself and AddEvent takes it directly.
        CgsSound::Io::Message<Brn3DEffectControl::DrawSphere> lMessage;
        lMessage.Construct( 1, 3, static_cast<u16>( ( GetId() >> 11 ) & 0x1F ), 1,
                            CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL );
        lMessage.mData.mfHeightOffset = 1.0f;
        lMessage.mData.mfRadius = 1.0f;
        lMessage.mData.mfDurationVisible = 0.1f;   // 0x820ABB14 (0x826F00E4)
        lMessage.mData.mpDebugString = 0;
        GetLogicModule()->PostMessage( lMessage );
    }

    if ( KI_SPEW_TRAFFIC && ( GetId() & 0xF800 ) == 0 )
    {
        // Each value and each separator is its own stream operand (ARTIST calls operator<< for "]\t" after every value).
        BrnSound::Debug::DebugComponent::mLogCombined
            << "Idx[ " << static_cast<s32>( mpTrafficControl->GetTrafficEntity()->mu16EntityIndex ) << "]\t"
            << "Azi[ " << lfParams_AEMS_azimuth << "]\t"
            << "Vel[ " << lfParams_AEMS_velocity << "]\t"
            << "Srf[ " << lfParams_AEMS_surface_Type << "]\t"
            << "Car[ " << lfParams_AEMS_car_Type << "]\t"
            << "Pit[ " << lfParams_AEMS_pitch << "]\t"
            << "VRn[ " << lfParams_AEMS_volume_RoadNoise << "]\t"
            << "VEn[ " << lfParams_AEMS_volume_Engine << "]\t"
            << "DCr[ " << mpTraffic3DControl->GetMixerInputValue( 13 ) << "]\t"
            << "DCa[ " << mpTraffic3DControl->GetMixerInputValue( 14 ) << "]\n";
    }
}

bool TrafficEngine::Detach()
{
    if ( !BrnSound::Logic::BrnEffectObject::Detach() )
        return false;

    mTrafficEngineVoice.Release();
    return true;
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound
