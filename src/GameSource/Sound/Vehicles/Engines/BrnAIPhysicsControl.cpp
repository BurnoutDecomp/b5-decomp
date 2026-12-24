#include "GameSource/Sound/Vehicles/Engines/BrnAIPhysicsControl.h"
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/Vehicles/Brn3dCarPosition.h"                    // Car3DControl -> Cgs3dEffectControl upcast
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"          // RaceCarIsNowActive (message 18)
#include "GameSource/Sound/Passby/BrnPassbyStateManager.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehicleengineattribs.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include <cmath>
#include <cstring>
#define CGS_ARTIST_BRNAIPHYSICSCONTROL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnAIPhysicsControl.cpp"
// =============================================================================
// BrnSound::Vehicles::Engines::AIPhysicsControl -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
//   AIPhysicsControl::AIPhysicsControl        @ 0x826CE758
//   AIPhysicsControl::CreateObject            @ 0x826E4558
//   AIPhysicsControl::Attach                  @ 0x826CE860
//   AIPhysicsControl::UpdateParams            @ 0x826CE8D8
//   AIPhysicsControl::UpdateStartLineReving   @ 0x826CEC90
//   AIPhysicsControl::UpdateCollisionPassbys  @ 0x826B4DF8
//   AIPhysicsControl::UpdateAIPassbys         @ 0x826B4A98
//   AIPhysicsControl::PlayPassBy              @ 0x8269A4C0
//   AIPhysicsControl::Notify                  @ 0x8269A610
//   AIPhysicsControl::GetTypeName             @ 0x82685300
//   sTypeInfo registration                    @ 0x82C62560 (CRT init bank; desc 0x82F2F638)
//
// The file-scope constants (DWARF BrnAIPhysicsControl.cpp:34..52) with the values
// read out of the image (tools/re/x360rd.py) or out of their CRT init thunks
// (tools/re/findinit.py + ppcdis.py) where they live in .bss:
//   KF_MIN_THROTTLE_THRESHOLD        flt_82F2CD1C  = -1.0
//   KF_MAX_THROTTLE_THRESHOLD        flt_82F2CD20  = -0.5
//   KF_DECELERATION_COEFFICIENT /
//   KF_ACCCELERATION_COEFFICIENT     flt_82004E58  =  0.15   (one literal serves both)
//   KF_TIME_BETWEEN_AI_PASSBYS       flt_82F2CD24  =  2.0
//   KF_VOLUME_MODIFIER               flt_82F2CD28  =  2.5
//   KF_PASSBY_MIN_VELOCITY_THRESHOLD  unk_83005FC0 <- 0x82C62478: 40.0 mph * 0.44704
//   KF_NEARMISS_MIN_VELOCITY_THRESHOLD unk_830085C0 <- 0x82C624B0: 20.0 mph * 0.44704
//   KF_DISTANCE_TO_TRIGGER            unk_830080D0 <- 0x82C62510: 10.0
//   KF_NEARMISS_DISTANCE_TO_TRIGGER   unk_8300A6B0 <- 0x82C62538: 5.0
//   KB_DEBUG_AI_PASSYS                byte_82FFB86E
// =============================================================================
#define CGS_ARTIST_BRNSOUNDLOGICMODULE_H_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModule.h"
namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// DWARF BrnAIPhysicsControl.cpp:34..43 `extern float32_t` -- ARTIST keeps four of the six in .data (0x82F2CD1C..0x82F2CD28) and
// loads them from memory at every use. The two 0.15 coefficients have no .data slot there: UpdateParams loads one .rdata
// literal for both (0x82004E58, at 0x826CEACC and 0x826CEB7C), so they are constants in this build.
f32 KF_MIN_THROTTLE_THRESHOLD          = -1.0f;   // 0x82F2CD1C
f32 KF_MAX_THROTTLE_THRESHOLD          = -0.5f;   // 0x82F2CD20
const f32 KF_DECELERATION_COEFFICIENT  = 0.15f;   // 0x82004E58
const f32 KF_ACCCELERATION_COEFFICIENT = 0.15f;   // 0x82004E58
f32 KF_TIME_BETWEEN_AI_PASSBYS         = 2.0f;    // 0x82F2CD24
f32 KF_VOLUME_MODIFIER                 = 2.5f;    // 0x82F2CD28
bool KB_DEBUG_AI_PASSYS                = false;   // byte_82FFB86E

static VecFloat Splat( f32 afValue )
{
    VecFloat lValue(afValue);
    return lValue;
}

// DWARF BrnAIPhysicsControl.cpp:45..50 `VecFloat KF_..` (non-const, no `extern`: internal linkage) the CRT fills (ARTIST
// 0x82C62478..0x82C62538); the mph products read KF_MPH_TO_MPS (0x82F31928) from memory.
static VecFloat KF_PASSBY_MIN_VELOCITY_THRESHOLD( CgsCore::KF_MPH_TO_MPS * 40.0f );    // 0x83005FC0, 0x82004D0C
static VecFloat KF_NEARMISS_MIN_VELOCITY_THRESHOLD( CgsCore::KF_MPH_TO_MPS * 20.0f );  // 0x830085C0, 0x820AD410
static VecFloat KF_RAFFIC_PASSBY_TIME_TO_APEX( 0.25f );                                // 0x82FFBDF0, from 0x82003F40 (no reader: DWARF order only)
static VecFloat KF_DISTANCE_TO_TRIGGER( 10.0f );                                       // 0x830080D0, from 0x82004A20
static VecFloat KF_NEARMISS_DISTANCE_TO_TRIGGER( 5.0f );                               // 0x8300A6B0, from 0x820ABCD8

// ---------------------------------------------------------------------------
// AIPhysicsControl::AIPhysicsControl()  @ 0x826CE758
//   PhysicsControl::PhysicsControl(); install off_820AF4B4 / off_820AF480;
//   zero the four Average windows (their samples, cursors and means); Engine::
//   Construct(&mPhysicsEngine). The passby / occlusion tail is not seeded here
//   (Attach @0x826CE860 zeroes it).
// ---------------------------------------------------------------------------
AIPhysicsControl::AIPhysicsControl()
    : PhysicsControl()
    , mAverageRPM()
    , mAverageWheelVel()
    , mAverageVelocity()
    , mAverageSpeedMps()
    , mPhysicsEngine()
{
    mPhysicsEngine.Construct();
}

AIPhysicsControl::~AIPhysicsControl()
{
}

// @ 0x826E4558: MemBase::operator new(1264, "AIPhysicsControl", flavour) + ctor.
CgsSound::Logic::EffectControl* AIPhysicsControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) AIPhysicsControl();
    else
        return new (sTypeInfo.typeName, true) AIPhysicsControl();
}

// Descriptor 0x82F2F638: {0x20000, "AIPhysicsControl", base PhysicsControl
// (0x82F2F578), &CreateObject}.
// ARTIST 0x82F2F638: {0x20000, "AIPhysicsControl", PhysicsControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> AIPhysicsControl::sTypeInfo(
    131072, "AIPhysicsControl", &BrnSound::Vehicles::Engines::PhysicsControl::sTypeInfo, &AIPhysicsControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIPhysicsControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

// CRT init bank @0x82C62560: `addi r3, r11, 82F2F638 ; b EffectControl::AddToClassTypeInfoArray`.

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* AIPhysicsControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

// @ 0x82685300: returns off_82F2F63C == the descriptor's name.
const char* AIPhysicsControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// AIPhysicsControl::Attach()  @ 0x826CE860  (sub-object vtable +0x14)
//   if (!PhysicsControl::Attach()) return 0;
//   mfPassbyTriggered = 0; mfNearMissPassby = 0; mu8NotOccludedCount = 0;
//   mbIsCurrentlyOccluded = mbEnableOcclusion = mbInsideRadius = 0; return 1;
// ---------------------------------------------------------------------------
bool AIPhysicsControl::Attach()
{
    if ( !PhysicsControl::Attach() )
        return false;
    // ARTIST 0x826CE8AC..0x826CE8C0 stores the flags from mbInsideRadius back to the count.
    mfPassbyTriggered     = 0.0f;
    mfNearMissPassby      = 0.0f;
    mbIsCurrentlyOccluded = mbEnableOcclusion = mbInsideRadius = false;
    mu8NotOccludedCount   = 0;

    return true;
}

// DWARF BrnAIPhysicsControl.cpp:149, locals lfMaxWheelVelocity :154, lfVehicleZSpeedMPS :159, lfAverageWheelVel :163,
// lfAverageSpeedMps :164, lfThrottle :165, lbOccluded :211. ARTIST 0x826CE8D8: an AI car's rpm, gear and velocity come from
// its own engine model, fed with smoothed wheel and car speeds; they are written into the state's vehicle data before
// the shared update runs, then the throttle is ramped and the occlusion input (slot 9) driven.
void AIPhysicsControl::UpdateParams( f32 lf32TimeStep )
{
    f32 lfMaxWheelVelocity = rw::math::fpu::Min( mpVehiclePhysicsData->maWheels[2].mfRadiansPerSecond,
                                                 mpVehiclePhysicsData->maWheels[3].mfRadiansPerSecond );
    mAverageWheelVel.Record( lfMaxWheelVelocity );                                          // :157
    f32 lfVehicleZSpeedMPS = rw::math::vpu::Dot( mpVehiclePhysicsData->mTransform.At(), mpVehiclePhysicsData->mLinearVelocity );
    mAverageSpeedMps.Record( rw::math::fpu::Abs( lfVehicleZSpeedMPS ) );                    // :161

    f32 lfAverageWheelVel = mAverageWheelVel.GetAverage();
    f32 lfAverageSpeedMps = mAverageSpeedMps.GetAverage();
    f32 lfThrottle = mProcessedPhysicsData.mThrottle.GetCurrent();
    mPhysicsEngine.ForceClutch( 1.0f );                                                     // :167
    mPhysicsEngine.AllowToChangeUpGear( true );
    mPhysicsEngine.AllowToChangeDownGear( true );
    mPhysicsEngine.Update( lfAverageWheelVel, lfThrottle, rw::math::fpu::ZERO_FLOAT, false, rw::math::fpu::ZERO_FLOAT,
                           mpVehiclePhysicsData->maWheels[2].mfRadius,
                           false, lfAverageSpeedMps, lf32TimeStep );                        // :178

    mAverageVelocity.Record( mpVehiclePhysicsData->mLinearVelocity );                       // :180
    mAverageRPM.Record( mPhysicsEngine.GetRPM() );                                          // :185
    mpVehiclePhysicsData->mfRPM = mAverageRPM.GetAverage();
    mpVehiclePhysicsData->mi8Gear = static_cast<s8>( mPhysicsEngine.GetGear() );
    mpVehiclePhysicsData->mLinearVelocity = mAverageVelocity.GetAverage();                  // :188
    PhysicsControl::UpdateParams( lf32TimeStep );                                           // :190

    // The shared update pushed the raw gas; the last ramped value goes back in and moves by one step a frame, towards zero
    // while the car slows down and towards one while it speeds up.
    mProcessedPhysicsData.mThrottle.Update( mProcessedPhysicsData.mThrottle.GetPrevious() );
    if ( !rw::math::fpu::IsZero( mProcessedPhysicsData.mThrottle.GetCurrent() )
         && mProcessedPhysicsData.mAccelerationMagnitude.GetCurrent() < KF_MIN_THROTTLE_THRESHOLD )   // :196
    {
        mProcessedPhysicsData.mThrottle =                                                   // :199 .. :202
            ( rw::math::vpu::Abs( 0.0f - mProcessedPhysicsData.mThrottle.GetCurrent() ) > KF_DECELERATION_COEFFICIENT )
                ? mProcessedPhysicsData.mThrottle.GetCurrent()
                      + rw::math::fpu::Sgn( 0.0f - mProcessedPhysicsData.mThrottle.GetCurrent() ) * KF_DECELERATION_COEFFICIENT
                : 0.0f;
    }
    else if ( !rw::math::fpu::IsSimilar( mProcessedPhysicsData.mThrottle.GetCurrent(), 1.0f )
              && mProcessedPhysicsData.mAccelerationMagnitude.GetCurrent() > KF_MAX_THROTTLE_THRESHOLD )
    {
        mProcessedPhysicsData.mThrottle =                                                   // :204 .. :207
            ( rw::math::vpu::Abs( 1.0f - mProcessedPhysicsData.mThrottle.GetCurrent() ) > KF_ACCCELERATION_COEFFICIENT )
                ? mProcessedPhysicsData.mThrottle.GetCurrent()
                      + rw::math::fpu::Sgn( 1.0f - mProcessedPhysicsData.mThrottle.GetCurrent() ) * KF_ACCCELERATION_COEFFICIENT
                : 1.0f;
    }

    bool lbOccluded = mbIsCurrentlyOccluded;                                                // :211
    if ( lbOccluded )                                                                       // :222
    {
        if ( mu8NotOccludedCount < 4 )                                                      // :225
        {
            SetMixerInputValue( 9, 0x7FFF );
            ++mu8NotOccludedCount;
        }
        else
        {
            mbIsCurrentlyOccluded = false;
            SetMixerInputValue( 9, 0 );
        }
    }
    else
    {
        SetMixerInputValue( 9, 0 );                                                         // :238
    }

    mProcessedPhysicsData.mDeltaThrottle.Flush(
        mProcessedPhysicsData.mThrottle.GetCurrent() - mProcessedPhysicsData.mThrottle.GetPrevious() );   // :242
    mProcessedPhysicsData.mfRotation = 0.0f;                                                // :244
    mProcessedPhysicsData.mIsAccelerating.Update( mProcessedPhysicsData.mIsAccelerating.GetPrevious() );
    mProcessedPhysicsData.mIsAccelerating.Update( mProcessedPhysicsData.mThrottle.GetCurrent() > 0.5f );   // :249
    UpdateAIPassbys( lf32TimeStep );                                                        // :253
}

// ---------------------------------------------------------------------------
// AIPhysicsControl::UpdateCollisionPassbys(f32)  @ 0x826B4DF8  (primary vtable +8)
//   a bare tail-call into PhysicsControl::UpdateCollisionPassbys @0x826B2628.
// ---------------------------------------------------------------------------
void AIPhysicsControl::UpdateCollisionPassbys( f32 afTimeStep )
{
    PhysicsControl::UpdateCollisionPassbys( afTimeStep );
}

// DWARF BrnAIPhysicsControl.cpp:511, locals lpLogicModule :513, lpGameModeInterface :516, leState :520, lEngineRevEntry :544
// and :558, lfUnityRpm / lfNomalized :560 / :561 and :572 / :573. ARTIST 0x826CEC90: PhysicsControl's start-line machine with
// the AI's own engine rpm for the live value, and the rpm average refilled from the pattern.
void AIPhysicsControl::UpdateStartLineReving( f32 lf32TimeStep )
{
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    CGS_ASSERT_AT( lpLogicModule != 0, "lpLogicModule", CGS_ARTIST_BRNAIPHYSICSCONTROL_FILE, 514 );
    const BrnSound::Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    CGS_ASSERT_AT( lpGameModeInterface != 0, "lpGameModeInterface", CGS_ARTIST_BRNAIPHYSICSCONTROL_FILE, 517 );
    BrnGameState::GameStateModuleIO::EGameModeState leState = lpGameModeInterface->GetCurrentState()->GetGameModeState();

    switch ( meIntroRevingState )                                                           // :522
    {
    case E_NIS_REVING_STATE_OFF:
        meIntroRevingState = E_NIS_REVING_STATE_OFF;
        if ( leState == 1 || leState == 0 )                                                 // :527
        {
            mEngineDataSet = GetRandomEngineDataSet();                                      // :530
            meIntroRevingState = E_NIS_REVING_STATE_STARTLINE;                              // :531
        }
        break;

    case E_NIS_REVING_STATE_STARTLINE:
    {
        meIntroRevingState = E_NIS_REVING_STATE_STARTLINE;
        if ( mEngineDataSet.IsFinished() )                                                  // :539
            mEngineDataSet = GetRandomEngineDataSet();
        EngineRevEntry lEngineRevEntry = mEngineDataSet.GetEntry( lf32TimeStep );           // :544
        mAverageRPM.Flush( lEngineRevEntry.mfRpm );                                         // :546

        mProcessedPhysicsData.mThrottle.Update( mProcessedPhysicsData.mThrottle.GetPrevious() );
        mProcessedPhysicsData.mNormalizedRpm.Update( mProcessedPhysicsData.mNormalizedRpm.GetPrevious() );
        mProcessedPhysicsData.mThrottle = lEngineRevEntry.mfThrottle;
        mProcessedPhysicsData.mDeltaThrottle.Flush(
            mProcessedPhysicsData.mThrottle.GetCurrent() - mProcessedPhysicsData.mThrottle.GetPrevious() );   // :552
        mProcessedPhysicsData.mNormalizedRpm = lEngineRevEntry.mfRpm;
        mProcessedPhysicsData.mGear.Flush( 1 );

        if ( !( leState == 1 || leState == 0 ) )                                            // :556
        {
            EngineRevEntry lEngineRevEntry = mEngineDataSet.GetEntry( lf32TimeStep );       // :558
            f32 lfUnityRpm = UnityPhysicsRpm( mPhysicsEngine.GetRPM() );                    // :560
            f32 lfNomalized = lfUnityRpm * 9000.0f + 1000.0f;                               // :561
            mEngineStartLineRPM.Initialize( lEngineRevEntry.mfRpm, lfNomalized, KF_ENGINE_REVING_RESUME_TIME,
                                            CgsSound::Utils::Curve::E_EQ_PWR_SQ );          // :563
            meIntroRevingState = E_NIS_REVING_STATE_RESUMING;                               // :564
        }
        break;
    }

    case E_NIS_REVING_STATE_RESUMING:
        if ( !mEngineStartLineRPM.IsFinished() )                                            // :570
        {
            f32 lfUnityRpm = UnityPhysicsRpm( mPhysicsEngine.GetRPM() );                    // :572
            f32 lfNomalized = lfUnityRpm * 9000.0f + 1000.0f;                               // :573
            mEngineStartLineRPM.Update( lf32TimeStep, lfNomalized );                        // :575
            mProcessedPhysicsData.mNormalizedRpm.Update( mProcessedPhysicsData.mNormalizedRpm.GetPrevious() );
            mProcessedPhysicsData.mNormalizedRpm = mEngineStartLineRPM.GetValueFloat();
        }
        else
        {
            meIntroRevingState = E_NIS_REVING_STATE_OFF;                                    // :582
        }
        break;
    }
}

// DWARF BrnAIPhysicsControl.cpp:268, locals lMicrophone :274, lMicPos :277, lMicVel :278, lLocalTransform :281,
// lVehicleVelocity :283, lRelativeVelocity :284, lfRelativeVelocityMagnitude :285, lDelta :287, lfDistance :288 and the debug
// block's :295..:303. ARTIST 0x826B4A98.
void AIPhysicsControl::UpdateAIPassbys( f32 lf32TimeStep )
{
    mfPassbyTriggered -= lf32TimeStep;                                                      // :271
    mfNearMissPassby -= lf32TimeStep;

    const CgsSound::Logic::MicrophoneSystem::Microphone& lMicrophone =
        *GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER, CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 );
    Vector3 lMicPos = lMicrophone.GetCurPosition();
    Vector3 lMicVel = lMicrophone.GetVelocity();
    Matrix44Affine lLocalTransform = mProcessedPhysicsData.mTransform;
    Vector3 lVehicleVelocity = mProcessedPhysicsData.mVelocity3d.GetCurrent();
    Vector3 lRelativeVelocity = lVehicleVelocity - lMicVel;
    VecFloat lfRelativeVelocityMagnitude = rw::math::vpu::Magnitude( lRelativeVelocity );
    Vector3 lDelta = lLocalTransform.Pos() - lMicPos;
    VecFloat lfDistance = rw::math::vpu::Magnitude( lDelta );

    if ( KB_DEBUG_AI_PASSYS )                                                               // :293
    {
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
        Vector3 lDrawPos = mProcessedPhysicsData.mPosition3d.GetCurrent();                  // :299
        lDrawPos.SetY( lDrawPos.GetY() + 1.5f );                                            // 0x82004D04
        char lacDstPath[64];                                                                // :303
        CgsCore::SPrintf( lacDstPath, 64, "V%0.1f", lfRelativeVelocityMagnitude.GetFloat() );   // :304
        lDebugRender.DrawText( lDrawPos, lacDstPath, 8.0f, rw::RGBA( 255, 255, 255, 255 ) );   // 0x82004C88
        lDrawPos.SetY( lDrawPos.GetY() + 0.35f );                                           // 0x8203A470
        CgsCore::SPrintf( lacDstPath, 64, "D%0.1f", lfDistance.GetFloat() );       // :311
        lDebugRender.DrawText( lDrawPos, lacDstPath, 8.0f, rw::RGBA( 255, 255, 255, 255 ) );
    }

    if ( lfRelativeVelocityMagnitude >= KF_PASSBY_MIN_VELOCITY_THRESHOLD )                  // :320
    {
        if ( lfDistance < KF_DISTANCE_TO_TRIGGER && mfPassbyTriggered < 0.0f )              // :324 / :326
            PlayPassBy( lfRelativeVelocityMagnitude.GetFloat(), false );
    }

    if ( lfDistance < KF_NEARMISS_DISTANCE_TO_TRIGGER )                                     // :334
    {
        if ( lfRelativeVelocityMagnitude >= KF_NEARMISS_MIN_VELOCITY_THRESHOLD && !mbInsideRadius )   // :336 / :338
            PlayPassBy( lfRelativeVelocityMagnitude.GetFloat(), true );
        mbInsideRadius = true;                                                              // :343
    }
    else
    {
        mbInsideRadius = false;
    }
}

// ---------------------------------------------------------------------------
// AIPhysicsControl::PlayPassBy(f32, bool)  @ 0x8269A4C0  (DWARF cpp:362)
//
//   assert(mpLogicModule, "lpLogicModule");                                  ; cpp:366
//   passbys = module->mEnvironment.mapStateManagers[4];                     ; module+0x2964
//   Passby p = { staticPos = 0, mp3dControl = mp3dCarControl (this+0x220),
//                relVel = speed, type = nearMiss ? TrafficSmall(3) : TrafficLarge(5),
//                volume = KF_VOLUME_MODIFIER (2.5), suppressBoostBys = 1 };
//   if (passbys->PostPassby(p))                                             ; (count+1) < 8
//       nearMiss ? mfNearMissPassby = 2.0 : mfPassbyTriggered = 2.0;        ; KF_TIME_BETWEEN_AI_PASSBYS
// ---------------------------------------------------------------------------
void AIPhysicsControl::PlayPassBy( f32 lfRelativeVelocity, bool lbNearMiss )
{
    BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();
    CGS_ASSERT_AT( lpLogicModule != 0, "lpLogicModule", CGS_ARTIST_BRNAIPHYSICSCONTROL_FILE, 366);
    // No null test on the manager: ARTIST 0x8269A518 loads module +0x2964 and posts through it unconditionally.
    BrnSound::Logic::Passby::PassbyStateManager* lpPassbyStateMgr =
        static_cast<BrnSound::Logic::Passby::PassbyStateManager*>(
            lpLogicModule->GetEnvironment().GetStateManager( 4 ) );

    const BrnSound::Logic::Passby::PassbyStateManager::Passby::EePassbyTypes lPassbyTypeToPlay =
        lbNearMiss ? AttribSys::Enums::ePassbyTypes::TrafficSmall
                   : AttribSys::Enums::ePassbyTypes::TrafficLarge;
    const BrnSound::Logic::Passby::PassbyStateManager::Passby lPassBy(
        static_cast<const CgsSound::Logic::Cgs3dEffectControl*>( mp3dCarControl ),
        lfRelativeVelocity,
        lPassbyTypeToPlay,
        true,
        KF_VOLUME_MODIFIER );
    if ( lpPassbyStateMgr->PostPassby( lPassBy ) )
    {
        if ( !lbNearMiss )
            mfPassbyTriggered = KF_TIME_BETWEEN_AI_PASSBYS;
        else
            mfNearMissPassby = KF_TIME_BETWEEN_AI_PASSBYS;
    }
}

// ---------------------------------------------------------------------------
// AIPhysicsControl::Notify(const MessageHeader*)  @ 0x8269A610  (sub-object vtable +0x24)
//
//   id = msg->mi16EventId (+8);
//   18 (E_SOUNDMESSAGE_RACE_CAR_IS_ACTIVE): key = *(u64*)(msg + 0x18)     ; ld r4, 0x18(r4)
//       burnoutcarasset car(key, 0); physicsvehiclehandling h(car.PhysicsVehicleHandling
//       refspec (+0x158) collection); physicsvehicleengineattribs e(h.PhysicsVehicleEngine
//       Attribs refspec (+0x30) collection); EngineAttribs a; a.Construct();
//       a.InitializeFromAttribs(&e); mPhysicsEngine.Prepare(&a); mPhysicsEngine.Reset(0);
//   39 (E_SOUNDMESSAGE_ENABLE_OCCLUSION): mbEnableOcclusion = *(u8*)(msg + 0x10);
// ---------------------------------------------------------------------------
void AIPhysicsControl::Notify( const CgsSound::Io::MessageHeader* apkMessage )
{
    switch ( apkMessage->GetEventId() )
    {
    case BrnSound::E_SOUNDMESSAGE_RACE_CAR_IS_ACTIVE:
    {
        const CgsSound::Io::Message<BrnSound::RaceCarIsNowActive>* lpMessage =
            static_cast<const CgsSound::Io::Message<BrnSound::RaceCarIsNowActive>*>( apkMessage );
        Attrib::Gen::burnoutcarasset lBurnoutcarasset( lpMessage->mData.mAttribKey, 0 );
        // ARTIST 0x8269A668..0x8269A680 passes the collection from the generated
        // reference accessor to the handling constructor, whose API takes Collection*.
        Attrib::Gen::physicsvehiclehandling lHandling(
            const_cast<Attrib::Collection*>( lBurnoutcarasset.PhysicsVehicleHandlingAsset().GetCollection() ), 0 );
        Attrib::Gen::physicsvehicleengineattribs lEngineAttribs(
            const_cast<Attrib::Collection*>( lHandling.PhysicsVehicleEngineAttribs().GetCollection() ), 0 );

        BrnPhysics::Vehicle::VehicleAttribs::EngineAttribs lEngineAttributes;
        lEngineAttributes.Construct();
        lEngineAttributes.InitializeFromAttribs( lEngineAttribs );
        mPhysicsEngine.Prepare( &lEngineAttributes );
        mPhysicsEngine.Reset( Splat( 0.0f ) );
        break;
    }
    case BrnSound::E_SOUNDMESSAGE_ENABLE_OCCLUSION:
    {
        const CgsSound::Io::Message<bool>* lpMessage =
            static_cast<const CgsSound::Io::Message<bool>*>( apkMessage );
        mbEnableOcclusion = lpMessage->mData;
        break;
    }
    }
}

// ---------------------------------------------------------------------------
// [DIAG] NOT IN THE X360 BINARY -- BRN_AI_SOUND_DIAG.
// One line per second of game time per attached AI car: the simulated engine feed.
// ---------------------------------------------------------------------------

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
