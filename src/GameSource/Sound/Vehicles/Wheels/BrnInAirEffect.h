#ifndef BRN_SOUND_VEHICLES_WHEELS_IN_AIR_EFFECT_H
#define BRN_SOUND_VEHICLES_WHEELS_IN_AIR_EFFECT_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetWheelSuspensionHeight)
#include "GameSource/Sound/Module/LogicModule/BrnEffectObject.h"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameShared/GameClasses/Sound/Logic/CgsVoicePool.h"
#include "GameSource/AttribSys/Generated/classes/crashbin.h"
#include "GameSource/Sound/Global/BrnMusicEffect.h"

// ARTIST's assert in GetWheelSuspensionHeight names this header (0x826FE07C: line 411, path `..\..\..\GameSource\Sound/Vehicles/Wheels/BrnInAirEffect.h`).
#ifndef CGS_ARTIST_BRNINAIREFFECT_H_FILE
#define CGS_ARTIST_BRNINAIREFFECT_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/Wheels/BrnInAirEffect.h"
#endif

namespace BrnPhysics { namespace Vehicle { struct RaceCarState; } }
namespace BrnTraffic { namespace BrnTrafficIO { struct TrafficSoundEntity; } }

namespace BrnSound
{
namespace Logic { namespace Collision { class CollisionStateManager; enum ECollisionSpliceTags ; } }
namespace Vehicles
{
namespace Engines { struct PhysicsControl; }
namespace Environment { struct EnclosureControl; }
namespace Wheels
{
extern bool KB_DEBUG_SPEW_WHEEL_COMPRESSION;
extern bool KB_DEBUG_SPEW_RAMP_LAUNCH;
extern f32 gfFORCE_RAMP_LUNCH;
extern CgsSound::Utils::SlopeParams K_RAMP_LAUNCH_PARAMS;

struct WheelControl;

// Player/traffic/junkyard airborne, suspension-compression and landing audio.
// The declaration order is the DecFIGS BrnInAirEffect.h shape; ARTIST fixes the
// control ids, state transitions, sample-tag routing and voice parameters.
struct InAirEffect : public BrnSound::Logic::BrnEffectObject
{
    struct SuspensionStatus
    {
        enum eSuspensionLatchedState
        {
            E_NONE = 0,
            E_COMPRESSED = 1,
            E_UNCOMPRESSED = 2,
        };

        // No constructor (DWARF BrnInAirEffect.h:170 lists only Clear(), h:174): ARTIST's InAirEffect constructor 0x826F4088..0x826F40B8
        // runs just the Average<3, f32> member's default constructor over the four elements; Attach calls Clear().
        void Clear();

        f32 mfSuspensionHeight;
        eSuspensionLatchedState meSuspensionLatchedState;
        CgsSound::Utils::Average<3u, f32> mSuspensionDelta;
    };

    struct InAirPhysicsData
    {
        // No constructor (DWARF BrnInAirEffect.h:223): ARTIST's InAirEffect constructor expands the DataPoint members' constructors
        // (0x826F40CC..0x826F40F8) and leaves the other fields to UpdatePhysicsData.
        CgsSound::Utils::DataPoint<bool> mIsOnGround;
        CgsSound::Utils::DataPoint<bool> maWheelOnGround[4];
        f32 mafSuspensionHeights[4];
        CgsSound::Utils::DataPoint<f32> mfTimeInAir;
        f32 mfTimeSinceReset;
        bool mbIsCrashing;
    };

    InAirEffect();
    virtual ~InAirEffect();
    virtual CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();
    static CgsSound::Logic::EffectObject* CreateObject(u32 luAllocator);
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F6F0)

    const char* GetTypeName() const ;
    s32 GetController(s32 aiSlot) ;
    void AttachController(CgsSound::Logic::EffectBase* apController) ;
    void SetupLoadData() ;
    bool Attach() ;
    void UpdateParams(f32 lf32TimeStep) ;
    void ProcessUpdate() ;
    bool Detach() ;

protected:
    virtual void UpdatePhysicsData(f32 afTimeStep);
    void UpdateWheelLandings(f32 lfTimeStep);
    void UpdateSuspensionSqueeks(f32 lfTimeStep);
    void PlayInAir();
    void PlayLanding(BrnSound::Logic::Collision::ECollisionSpliceTags aeTag,
                     f32 afVolumeModifier);
    void PlayJumpCamLanding();
    BrnSound::Logic::BrnEffectObject::SampleTag GetSampleLandingId(
        BrnSound::Logic::Collision::ECollisionSpliceTags leSampleType);

    // DWARF BrnInAirEffect.h:345 / :361 / :376 / :390 / :406: header-inline accessors of mPhysicsData
    // (ARTIST holds no out-of-line copy of any; UpdateWheelLandings and UpdateSuspensionSqueeks expand them).
    const CgsSound::Utils::DataPoint<bool> IsWheelOnGround(s32 liWheelIndex)
    {
        return mPhysicsData.maWheelOnGround[liWheelIndex];
    }
    CgsSound::Utils::DataPoint<bool> IsOnGround()
    {
        return mPhysicsData.mIsOnGround;
    }
    f32 GetTimeSinceReset() const
    {
        return mPhysicsData.mfTimeSinceReset;
    }
    CgsSound::Utils::DataPoint<f32> GetTimeInAir()
    {
        return mPhysicsData.mfTimeInAir;
    }
    f32 GetWheelSuspensionHeight(s32 liWheelIndex)
    {
        CGS_ASSERT_AT(liWheelIndex < BrnPhysics::Vehicle::eNumDrivenWheels, "liWheelIndex < BrnPhysics::Vehicle::eNumDrivenWheels",
                      CGS_ARTIST_BRNINAIREFFECT_H_FILE, 411);
        return mPhysicsData.mafSuspensionHeights[liWheelIndex];
    }

    WheelControl* mpWheelControl;
    BrnSound::Vehicles::Engines::PhysicsControl* mpPhysicsControl;
    BrnSound::Vehicles::Environment::EnclosureControl* mpEnclosureControl;
    CgsSound::Logic::VoiceWrapper mInAirVoice;
    CgsSound::Logic::VoicePool<4> mLandingVoices;
    CgsSound::Logic::VoiceWrapper mHardLandingVoice;
    CgsSound::Logic::VoiceWrapper mJunkyardLandingSweetnerVoice;
    CgsSound::Logic::VoiceWrapper mJumpCamLandingVoice;
    CgsSound::Logic::VoiceWrapper::FunctorPointer<InAirEffect> mLaunchFunctionPointer;
    f32 mfHardLandingVoiceSecondGain;
    f32 mfJumpCamLandingVoiceSecondGain;
    f32 mfJunkyardLandingSweetnerVoiceSecondGain;
    f32 mfSuspensionSensitivity;
    f32 mfSuspensionThreshold;
    Attrib::Gen::crashbin mBin;
    u32 muRoundRobin;
    SuspensionStatus mSuspensionStatus[4];
    BrnSound::Logic::Collision::CollisionStateManager* mpCollisionMgr;
    f32 mfTimeSinceJumpCamera;
    InAirPhysicsData mPhysicsData;
};

struct TrafficInAir : public InAirEffect
{
    // TrafficInAir() is implicit (DWARF: BrnInAirEffect.h:273 is the class line, `void TrafficInAir() {}` carries no
    // initialiser): ARTIST's CreateObject 0x826FDC60 calls InAirEffect::InAirEffect and then stores only the two vftable words;
    // mpTrafficEntity is first written by Attach.
    // No user-declared destructor: DWARF lists ~TrafficInAir without a declaration line and
    // places its body on the class's closing line (BrnInAirEffect.h:273), the compiler's implicit
    // one; ARTIST's scalar deleting destructor 0x826FDD18 calls the base destructor without
    // restoring the vftable pointer(s).
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F710)

    static CgsSound::Logic::EffectObject* CreateObject(u32 luType);
    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();

    bool Attach() ;
    void ProcessUpdate() ;

protected:
    void UpdatePhysicsData(f32 afTimeStep) ;
    void Clear();

    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* mpTrafficEntity;
};

struct JunkyardInAirEffect : public InAirEffect
{
    // JunkyardInAirEffect() is implicit (DWARF: the class line BrnInAirEffect.h:247); ARTIST 0x826F4200
    // constructs InAirEffect and the DataPoint<bool>, and leaves meJunkyardAmbience to Attach.
    // The destructor is implicit too (DWARF lists none): ARTIST's deleting destructor 0x826FDBD8 calls
    // InAirEffect::~InAirEffect without resetting the vtable pointers an explicit body would store.
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F700)

    static CgsSound::Logic::EffectObject* CreateObject(u32 luType);
    CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetTypeInfo() const ;
    const char* GetTypeName() const ;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* GetStaticTypeInfo();

    bool Attach() ;
    void Notify(const CgsSound::Io::MessageHeader* apkMessage) ;

protected:
    void UpdatePhysicsData(f32 afTimeStep) ;
    void FlushData(const BrnPhysics::Vehicle::RaceCarState* apkVehicleData);

    CgsSound::Utils::DataPoint<bool> mbIsVehicleValid;
    BrnSound::Logic::MusicEffect::EJunkyardAmbience meJunkyardAmbience;
};

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound

#endif
