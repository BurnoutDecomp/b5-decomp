#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficControl.h"
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficEngine.h"          // Traffic3DControl
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficStateManager.h"    // TrafficClassToSize
#include "GameSource/Sound/Traffic/BrnTrafficState.h"
#include "GameSource/Sound/Passby/BrnPassbyStateManager.h"               // PassbyStateManager::Passby / PostPassby
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector3_operation.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
#define CGS_ARTIST_BRNTRAFFICCONTROL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Traffic/BrnTrafficControl.cpp"
// ARTIST 0x820AF128: the assert file (__FILE__) of this unity member, a literal.
#define KAC_ARTIST_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" \
    "../Sound/Vehicles/Traffic/BrnTrafficControl.cpp"

// =============================================================================
// BrnSound::Logic::Traffic::TrafficControl -- out-of-line bodies.
//
// The passby threshold and distance decisions retain the original developer log.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

static s32 KI_SPEW_TRAFFIC_PASS_CULLS = 0; // ARTIST dword_82FFB850

// DWARF BrnTrafficControl.cpp:27..29 `VecFloat KF_..` (non-const, no `extern`: internal linkage) the CRT fills (ARTIST
// 0x82C61E40..0x82C61EA0): 0.25 s to the passby apex, and a relative speed window of 40 mph
// (KF_MPH_TO_MPS * 40.0, 0x82F31928 / 0x82004D0C) to 500.
static VecFloat KF_TRAFFIC_PASSBY_TIME_TO_APEX( 0.25f );                                   // 0x83006040
static VecFloat KF_TRAFFIC_PASSBY_MIN_VELOCITY_THRESHOLD( CgsCore::KF_MPH_TO_MPS * 40.0f ); // 0x830080E0
static VecFloat KF_TRAFFIC_PASSBY_MAX_VELOCITY_THRESHOLD( 500.0f );                        // 0x830083D0

// The scalar deleting destructor settles the BrnEffectControl members (detach state,
// resources-ready byte, attach state) through the base destructor chain.
TrafficControl::~TrafficControl()
{
}

// MemBase::operator new(0x44, "TrafficControl", flavour) with the BrnEffectControl base
// construction inlined; returns the EffectControl view (+0x04).
CgsSound::Logic::EffectControl* TrafficControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficControl();
    else
        return new (sTypeInfo.typeName, true) TrafficControl();
}

// Descriptor {0x30000, "TrafficControl", BrnEffectControl::sTypeInfo, &CreateObject}.
// FLAG: BrnEffectControl's own descriptor is not homed, so the chain starts at
// EffectControl's (the CollisionControl precedent).
// ARTIST 0x82F2E910: {0x30000, "TrafficControl", BrnEffectControl, CreateObject}, registered
// by its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> TrafficControl::sTypeInfo(
    196608, "TrafficControl", &BrnSound::Logic::BrnEffectControl::sTypeInfo, &TrafficControl::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* TrafficControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}


CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* TrafficControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* TrafficControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// One controller: control 1, the Traffic3DControl (identical code to
// CollisionControl::GetController).
s32 TrafficControl::GetController( s32 liIndex )
{
    return liIndex == 0 ? 1 : -1;
}

void TrafficControl::AttachController( CgsSound::Logic::EffectBase* lpController )
{
    if ( lpController->GetEffectID() == 1 )
        mpTraffic3dControl = static_cast<Traffic3DControl*>( lpController );
}

// The EffectBase attach (detach state cleared, attach count bumped), then the state's
// traffic entity, and the 3D emitter pointed at the entity's position.
bool TrafficControl::Attach()
{
    CgsSound::Logic::EffectBase::Attach();

    TrafficState* lpState = static_cast<TrafficState*>( GetStateBase() );
    CGS_ASSERT_AT( lpState != 0, "lpState", KAC_ARTIST_ASSERT_FILE, 154 );
    mpTrafficEntity = lpState->GetTrafficEntity();
    mbPassbyTriggered = false;   // ARTIST 0x82698C98: stored after the entity load
    mpTraffic3dControl->AttachEmitterPosition( &mpTrafficEntity->mLocalTransform.Pos() );
    return true;
}

// Mixer input 0 carries the crash flag. Until this attachment has posted its passby:
// the car's velocity (its At axis times its speed) relative to the player microphone
// must lie in [min, max); when that speed times the time to apex exceeds the distance
// to the microphone, one passby of the car's size class goes to the PassbyStateManager.
void TrafficControl::UpdateParams( f32 /*lfTimeStep*/ )
{
    SetMixerInputValue( 0, mpTrafficEntity->mbIsCrashed );
    if ( !mbPassbyTriggered )
    {
        const CgsSound::Logic::MicrophoneSystem::Microphone& lMicrophone =                      // :191
            *GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 );
        const Matrix44Affine& lLocalTransform = mpTrafficEntity->mLocalTransform;               // :194
        Vector3 lTrafficVelocity = lLocalTransform.At() * mpTrafficEntity->mfSpeed;             // :196
        Vector3 lRelativeVelocity = lTrafficVelocity - lMicrophone.GetVelocity();               // :197
        VecFloat lfRelativeVelocityMagnitude = rw::math::vpu::Magnitude( lRelativeVelocity );   // :198

        if ( lfRelativeVelocityMagnitude >= KF_TRAFFIC_PASSBY_MIN_VELOCITY_THRESHOLD
             && lfRelativeVelocityMagnitude < KF_TRAFFIC_PASSBY_MAX_VELOCITY_THRESHOLD )        // :200
        {
            Vector3 lDelta = lLocalTransform.Pos() - lMicrophone.GetCurPosition();              // :203
            VecFloat lfDistance = rw::math::vpu::Magnitude( lDelta );                           // :204
            VecFloat lfDistanceToTrigger = lfRelativeVelocityMagnitude * KF_TRAFFIC_PASSBY_TIME_TO_APEX;   // :206
            if ( KI_SPEW_TRAFFIC_PASS_CULLS )                                                   // :208
                BrnSound::Debug::DebugComponent::mLogCombined << "[Passby] VelocityThreshold [PASS]\t";

            if ( lfDistance < lfDistanceToTrigger )                                             // :214
            {
                BrnSound::Module::SoundLogicModule* lpLogicModule = GetBrnLogicModule();        // :216
                CGS_ASSERT_AT( lpLogicModule != 0, "lpLogicModule", CGS_ARTIST_BRNTRAFFICCONTROL_FILE, 217);
                Passby::PassbyStateManager* lpPassbyStateMgr =                                  // :219
                    static_cast<Passby::PassbyStateManager*>( lpLogicModule->GetEnvironment().GetStateManager( 4 ) );
                ETrafficSize leSize =                                                           // :224
                    TrafficStateManager::TrafficClassToSize( mpTrafficEntity->muVehicleClass );
                Passby::PassbyStateManager::Passby lPassBy(                                     // :229
                    mpTraffic3dControl,
                    lfRelativeVelocityMagnitude.GetFloat(),   // ARTIST 0x82698DA8 / 0x82698EC8: read from its own slot
                    static_cast<Passby::PassbyStateManager::Passby::EePassbyTypes>(
                        AttribSys::Enums::ePassbyTypes::TrafficSmall + leSize ),
                    false,
                    1.0f );
                if ( KI_SPEW_TRAFFIC_PASS_CULLS )                                               // :234
                    BrnSound::Debug::DebugComponent::mLogCombined << "Distance [PASS] \tGROOVEY! \n";
                mbPassbyTriggered = lpPassbyStateMgr->PostPassby( lPassBy );                    // :239
            }
            else if ( KI_SPEW_TRAFFIC_PASS_CULLS )                                              // :243
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "Distance [FAIL!]\n";
            }
        }
    }
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound

#undef KAC_ARTIST_ASSERT_FILE
