#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficHorn.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficControl.h"
#include "GameSource/Sound/Traffic/BrnTrafficState.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#define CGS_ARTIST_BRNTRAFFICHORN_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Traffic/BrnTrafficHorn.cpp"
// =============================================================================
// BrnSound::Logic::Traffic::TrafficHorn -- out-of-line bodies.
//
// The AEMS names are the console's CRT-hashed tables: ParameterIndexes::
// AEMS_class_horns (AEMS_type, AEMS_horn_pitch, AEMS_horn_volume, AEMS_horn_azimuth,
// AEMS_alarm_volume, AEMS_beep_on_off, AEMS_mode) and SendIndexes::AEMS_class_horns
// (Send01, ReverbSend).
//
// ARTIST 0x826F07AC..0x826F08C0: the two Horn-page switches enqueue the traffic size
// and alarm-kind labels in the buffered world-space DebugRender queue.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

// DWARF BrnTrafficHorn.cpp:36 / :42 (no xtern in the dump: internal linkage). ARTIST 0x82FFB848 /
// 0x82FFB849; BrnDebugComponent registers them from the same unity.
static bool KB_HORN_DRAW_CAR_SIZES = false;
static bool KB_HORN_DRAW_CAR_HOOTING = false;

// DWARF BrnTrafficHorn.cpp:37 / :39 / :46 (file-scope, no `extern` in the dump: internal linkage).
// KF_HORN_TEXT_DRAW_SIZE: ARTIST 0x820AA53C holds 25.0f; K_HORN_TEXT_DRAW_COLOUR: the packed
// ABGR word at 0x82F2E8CC is 0xFFFFA000 (red 0, green 160, blue 255, alpha 255); gapcSizeNames:
// the non-const pointer table at 0x82F2CBF0 ("Small", "Medium", "Large", "Unknown").
static const f32 KF_HORN_TEXT_DRAW_SIZE = 25.0f;
// PROVISIONAL NAME: ARTIST's block holds four more words here (0, 0, 1, 1), before BrnTrafficStateManager.cpp's KAE_TRAFFIC_SIZES
// (0x820AA4DC). Nothing reads them and neither DWARF nor the PS3 build has them.
extern const f32 KAF_UNREAD_820AA4CC[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
static const CgsDev::RGBA K_HORN_TEXT_DRAW_COLOUR = rw::RGBA(0, 160, 255, 255);
static const char* gapcSizeNames[4] = { "Small", "Medium", "Large", "Unknown" };

// The console constructor inlines the BrnEffectObject base zero-inits and both leaf
// vtables, constructs mHornVoice and installs the functor's vtable.
TrafficHorn::TrafficHorn()
    : BrnEffectObject()
    , mHornVoice()
    , mHornFunctionPointer()
{
}

// The voice wrapper destructor, then the BrnEffectObject settle.
TrafficHorn::~TrafficHorn()
{
}

// MemBase::operator new(0xB0, "TrafficHorn", flavour) + the constructor; returns the
// EffectObject view (+0x04).
CgsSound::Logic::EffectObject* TrafficHorn::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficHorn();
    else
        return new (sTypeInfo.typeName, true) TrafficHorn();
}

// Descriptor {0x30010, "TrafficHorn", BrnEffectObject::sTypeInfo, &CreateObject}.
// ARTIST 0x82F2E8D0: {0x30010, "TrafficHorn", BrnEffectObject, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> TrafficHorn::sTypeInfo(
    196624, "TrafficHorn", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &TrafficHorn::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficHorn::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* TrafficHorn::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* TrafficHorn::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// One controller: control 0, the TrafficControl (identical code to
// MusicEffect::GetController).
s32 TrafficHorn::GetController( s32 liIndex )
{
    return liIndex == 0 ? 0 : -1;
}

// Identical code to TrafficSkid::AttachController.
void TrafficHorn::AttachController( CgsSound::Logic::EffectBase* lpController )
{
    if ( lpController->GetEffectID() == 0 )
        mpTrafficControl = static_cast<TrafficControl*>( lpController );
}

// Mixer input 0 carries the horn state of the last processed frame.
void TrafficHorn::UpdateParams( f32 /*lfTimeStep*/ )
{
    SetMixerInputValue( 0, mbPrevHornState ? 0x7FFF : 0 );
}

// Unless the voice is already playing: an alarm (either flavour) plays with patch
// mode 3 every frame, a horn plays with mode 0 on the frame it starts. Then the voice
// advances and takes the mixer outputs, the beep flag and the two sends.
void TrafficHorn::ProcessUpdate()
{
    using namespace BrnSound::ParameterIndexes::AEMS_class_horns;
    using namespace BrnSound::SendIndexes::AEMS_class_horns;

    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTrafficEntity = mpTrafficControl->GetTrafficEntity();
    const bool lbCurHornState = lpTrafficEntity->mbIsHooting;

    if ( mHornVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING )
    {
        if ( lpTrafficEntity->GetAlarmType() == BrnTraffic::BrnTrafficIO::TrafficSoundEntity::E_ALARM_CLASSIC
             || lpTrafficEntity->GetAlarmType() == BrnTraffic::BrnTrafficIO::TrafficSoundEntity::E_ALARM_HORN )
        {
            // 3.0f: ARTIST 0x82004270 (loaded once at entry into f24, also the Up scale below)
            mfAemsPatchMode = 3.0f;
            SetAemsTypeParameter();
            mHornVoice.Play( 0 );
        }
        else if ( lbCurHornState != mbPrevHornState && lbCurHornState )
        {
            mfAemsPatchMode = 0.0f;
            SetAemsTypeParameter();
            mHornVoice.Play( 0 );
        }
    }

    mbPrevHornState = lbCurHornState;
    mHornVoice.Update();

    const f32 lfAemsHornOnOff   = lbCurHornState ? 1.0f : 0.0f;
    const f32 lfAemsHornPitch   = GetMixerOutputValue( 1, Nicotine::DMixIO::DMX_PITCH );
    const f32 lfAemsHornVolume  = GetMixerOutputValue( 0, Nicotine::DMixIO::DMX_VOL );
    const f32 lfAemsAlarmVolume = GetMixerOutputValue( 5, Nicotine::DMixIO::DMX_VOL );
    const f32 lfAemsHornAzimuth = GetMixerOutputValue( 2, Nicotine::DMixIO::DMX_AZIM );
    const f32 lfAemsHornCutoff  = GetMixerOutputValue( 3, Nicotine::DMixIO::DMX_FREQ );
    const f32 lfReverbSend      = GetRWACMixerOutputValue( 4, Nicotine::DMixIO::DMX_VOL );
    mHornVoice.SetParameter( 1, lfAemsHornPitch,   gaAEMS_class_hornsParameterNames[1] );
    mHornVoice.SetParameter( 2, lfAemsHornVolume,  gaAEMS_class_hornsParameterNames[2] );
    mHornVoice.SetParameter( 4, lfAemsAlarmVolume, gaAEMS_class_hornsParameterNames[4] );
    mHornVoice.SetParameter( 3, lfAemsHornAzimuth, gaAEMS_class_hornsParameterNames[3] );
    mHornVoice.SetParameter( 5, lfAemsHornOnOff,   gaAEMS_class_hornsParameterNames[5] );
    mHornVoice.SetGain( 1, lfReverbSend, gaAEMS_class_hornsSendNames[1] );
    mHornVoice.SetGain( 0, 1.0f,         gaAEMS_class_hornsSendNames[0] );

    // ARTIST 0x826F07AC..0x826F0824: the size label of the Horn debug page (flag byte
    // 0x82FFB848), drawn at the entity position with gapcSizeNames (.data 0x82F2CBF0).
    if ( KB_HORN_DRAW_CAR_SIZES )
    {
        const char* lpcString = ( meTrafficSize < 3 ) ? gapcSizeNames[meTrafficSize] : gapcSizeNames[3];
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
        lDebugRender.DrawText( mpTrafficControl->GetTrafficEntity()->mLocalTransform.Pos(), lpcString,
                               KF_HORN_TEXT_DRAW_SIZE, K_HORN_TEXT_DRAW_COLOUR );
    }

    // ARTIST 0x826F0828..0x826F08D4: the alarm-kind label (flag byte 0x82FFB849) of a playing
    // voice, three units along the entity's Up axis.
    if ( KB_HORN_DRAW_CAR_HOOTING &&
         mHornVoice.GetUpdateStage() == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING )
    {
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
        // Up scale 3.0f: ARTIST 0x82004270 (the f24 loaded at entry, splatted for vmaddfp).
        rw::math::vpu::Vector3 lPositionToDraw = lpTrafficEntity->mLocalTransform.Pos() + lpTrafficEntity->mLocalTransform.Up() * 3.0f;
        const char* lpcString;
        switch ( lpTrafficEntity->GetAlarmType() )
        {
        case BrnTraffic::BrnTrafficIO::TrafficSoundEntity::E_ALARM_CLASSIC:
            lpcString = "Classic";
            break;
        case BrnTraffic::BrnTrafficIO::TrafficSoundEntity::E_ALARM_HORN:
            lpcString = "Beeper";
            break;
        default:
            lpcString = "Horn";
            break;
        }
        lDebugRender.DrawText( lPositionToDraw, lpcString, KF_HORN_TEXT_DRAW_SIZE, K_HORN_TEXT_DRAW_COLOUR );
    }
}

// The EffectBase attach, then the horn voice created (not played) on the manager's horn
// bank, and the car's size class kept for the AEMS type parameter.
bool TrafficHorn::Attach()
{
    mHornFunctionPointer.Construct( this, &TrafficHorn::OnPostInitVoice );
    if (!CgsSound::Logic::EffectBase::Attach())
    {
        return false;
    }
    mfAemsPatchMode = 0.0f;
    mbPrevHornState = false;

    TrafficState* lpTrafficState = static_cast<TrafficState*>( GetStateBase() );
    CGS_ASSERT_AT( lpTrafficState != 0, "lpTrafficState", CGS_ARTIST_BRNTRAFFICHORN_FILE, 335);
    CGS_ASSERT_AT( lpTrafficState->GetTrafficStateManager() != 0, "lpTrafficState->GetTrafficStateManager()", CGS_ARTIST_BRNTRAFFICHORN_FILE, 336);
    CGS_ASSERT_AT( mpTrafficControl != 0, "mpTrafficControl", CGS_ARTIST_BRNTRAFFICHORN_FILE, 338);
    CGS_ASSERT_AT( mpTrafficControl->GetTrafficEntity() != 0, "mpTrafficControl->GetTrafficEntity()", CGS_ARTIST_BRNTRAFFICHORN_FILE, 339);

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    lParams.mpLogicModule        = GetLogicModule();
    lParams.mpOnPostInit         = &mHornFunctionPointer;
    lParams.mFactoryName         = static_cast<u32>( CgsSound::Playback::AemsFactory::SK_NAME.GetValue() );
    lParams.mVoiceSpecName       = static_cast<u32>( CgsSound::Playback::Name( "AEMS_class_horns" ).GetValue() );
    lParams.mContentSpecName     = 0;
    lParams.mSlotName            = static_cast<u32>( CgsSound::Playback::Name( "AEMS_Slot" ).GetValue() );
    lParams.mpContent            = &lpTrafficState->GetTrafficStateManager()->GetHornAemsBank();
    lParams.mSendName            = static_cast<u32>( CgsSound::Playback::Name( "Send01" ).GetValue() );
    lParams.miSendIndex          = 0;
    lParams.mSubMixVoiceID       = 1;
    lParams.mReverbSendName      = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());  // 0x83008170 (0x826F0A64)
    lParams.mReverbSubMixVoiceID = 2;
    mHornVoice.Create( lParams );

    meTrafficSize = TrafficStateManager::TrafficClassToSize( mpTrafficControl->GetTrafficEntity()->muVehicleClass );
    return true;
}

bool TrafficHorn::Detach()
{
    if ( !BrnSound::Logic::BrnEffectObject::Detach() )
        return false;

    mHornVoice.Release();
    return true;
}

// Empty on the console (the functor's target is the shared empty body).
void TrafficHorn::OnPostInitVoice( CgsSound::Logic::VoiceWrapper& /*lrVoice*/ )
{
}

// AEMS_type takes the size class, AEMS_mode the patch mode.
void TrafficHorn::SetAemsTypeParameter()
{
    mHornVoice.SetParameter( 0, static_cast<f32>( meTrafficSize ),
                             BrnSound::ParameterIndexes::AEMS_class_horns::gaAEMS_class_hornsParameterNames[0] );
    mHornVoice.SetParameter( 6, mfAemsPatchMode,
                             BrnSound::ParameterIndexes::AEMS_class_horns::gaAEMS_class_hornsParameterNames[6] );
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound
