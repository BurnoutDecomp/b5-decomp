#ifndef BRN_SOUND_VEHICLES_WHEELS_WHEEL_CONTROL_H
#define BRN_SOUND_VEHICLES_WHEELS_WHEEL_CONTROL_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetSingleWheelStatus)
#include "GameSource/Sound/Module/LogicModule/BrnEffectControl.h"   // committed BrnEffectControl dual base (BY NAME)
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnShiftControl.h"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"
#include "rw/math/fpu/scalar_operation.h"   // Lerp / Clamp / Abs (LerpedNormalise, DWARF h:306 `using namespace rw::math::fpu`)

// =============================================================================
// BrnSound::Vehicles::Wheels::WheelControl  (+ leaf AIWheelControl)
//   GameSource/Sound/Vehicles/Wheels/BrnWheelControl.{h,cpp}  (DWARF home)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// WheelControl is the per-car wheel/skid sound CONTROL. DWARF
// (BrnWheelControl.h:129): AIWheelControl : public WheelControl, and WheelControl
// derives from the committed BrnEffectControl (its X360 ctor installs the same
// dual-vptr pair -- primary EffectControl @ this+0, IResourceRequester sub-object
// @ this+4 -- plus a third IShiftingActivator sub-object vptr @ +0x38).
//
// This home still defers the road-noise/skid producer surface, but materialises the
// DWARF-named in-air modifiers consumed directly by EngineControl. Keeping that
// boundary typed prevents the engine selector from silently bypassing authored
// in-air RPM/throttle/volume data while the rest of WheelControl is recovered.
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): members are pinned BY NAME + SEQUENCE;
// absolute offsets are NOT static_asserted across pointer members on the 64-bit host.
// =============================================================================

#ifndef CGS_ARTIST_BRNWHEELCONTROL_H_FILE
#define CGS_ARTIST_BRNWHEELCONTROL_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/Wheels/BrnWheelControl.h"
#endif

namespace BrnSound
{
namespace Vehicles
{
struct RightSide3dControl;
struct LeftSide3dControl;
namespace Engines
{
struct PhysicsControl;
struct EngineControl;
}
namespace Wheels
{

// BrnWheelControl.h (DWARF). The wheel/skid sound control base. Reuses the committed
// BrnEffectControl dual base BY NAME.
struct WheelControl : public BrnSound::Logic::BrnEffectControl,
                      public BrnSound::Vehicles::Engines::ShiftControl::IShiftingActivator
{
    enum EWheelSide
    {
        E_LEFT_HAND_SIDE = 0,
        E_RIGHT_HAND_SIDE = 1,
        E_MAX_SIDES = 2,
    };

    enum EInAirRevState
    {
        E_IN_AIR_REV_STATE_NONE = 0,
        E_IN_AIR_REV_STATE_ASCENDING = 1,
        E_IN_AIR_REV_STATE_DESCENDING = 2,
        E_IN_AIR_REV_STATE_MERGING = 3,
    };

    struct WheelSide
    {
        WheelSide() { Construct(); }
        void Construct()
        {
            mbIsOnGround.Flush(false);
            mfPeel = mfBrake = mfLateral = 0.0f;
            mfPeelNormalized = mfBrakeNormalized = mfLateralNormalized = 0.0f;
            muRoadnoiseLoop = 0;
        }

        CgsSound::Utils::DataPoint<bool> mbIsOnGround;
        f32 mfPeel;
        f32 mfBrake;
        f32 mfLateral;
        f32 mfPeelNormalized;
        f32 mfBrakeNormalized;
        f32 mfLateralNormalized;
        s32 muRoadnoiseLoop;
    };

    struct WheelData
    {
        WheelData() { Construct(); }
        void Construct()
        {
            maSide[0].Construct();
            maSide[1].Construct();
            mfDrift.Flush(0.0f);
            mbReverse = false;
        }

        WheelSide maSide[E_MAX_SIDES];
        CgsSound::Utils::DataPoint<f32> mfDrift;
        bool mbReverse;
    };

    // DWARF BrnWheelControl.h:132: the six ranges are the scalar rw::math::fpu Vector2
    // (vector2.h:123 `typedef Vector2Template<float> Vector2`, 8 bytes), not the 16-byte vpu
    // vector: ARTIST's ctor (0x826CFC80) writes them at +0x3C..+0x68 and WheelData starts at
    // +0x80 (addi r3,r31,0x80), mpPhysicsControl at +0xD8 (AttachController 0x82685C34).
    struct WheelAttribs
    {
        rw::math::fpu::Vector2Template<f32> mPeelSlow;
        rw::math::fpu::Vector2Template<f32> mPeelFast;
        rw::math::fpu::Vector2Template<f32> mLateralSlow;
        rw::math::fpu::Vector2Template<f32> mLateralFast;
        rw::math::fpu::Vector2Template<f32> mBrakeSlow;
        rw::math::fpu::Vector2Template<f32> mBrakeFast;
        f32 mafSideRightLateralMultipler[E_MAX_SIDES];
        f32 mafSideLeftLateralMultipler[E_MAX_SIDES];
        f32 mfSlowFastThreshold;
    };

    struct SingleWheelStatus
    {
        CgsSound::Utils::DataPoint<bool> mIsOnGround;
        CgsSound::Utils::DataPoint<u8> mSurfaceType;
    };

    WheelControl();
    virtual ~WheelControl();   // anchor for the vector deleting destructor @ 0x826D00A0
    virtual CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetTypeInfo() const;
    virtual const char* GetTypeName() const;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetStaticTypeInfo();
    static CgsSound::Logic::EffectControl* CreateObject(u32 luAllocator);
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F740)

    virtual s32 GetController(s32 aiSlot) ;
    virtual void AttachController(CgsSound::Logic::EffectBase* apController) ;
    virtual bool Attach() ;
    virtual void UpdateParams(f32 afTimeStep) ;

    bool IsActive() const { return meInAirRevState != E_IN_AIR_REV_STATE_NONE; }
    const WheelData& GetWheelData() const { return mWheelData; }
    f32 GetAudioRPM() const { return mfAudioRPM; }
    CgsSound::Utils::DataPoint<bool> IsOnGround() const { return mIsOnGround; }
    // DWARF BrnWheelControl.h:489, header-inline: ARTIST's callers expand it with this assert (UpdatePhysicsData 0x826CFB8C:
    // line 491, path `..\..\..\GameSource\Sound/Vehicles/Wheels/BrnWheelControl.h`).
    SingleWheelStatus GetSingleWheelStatus(s32 liWheelNumber) const
    {
        CGS_ASSERT_AT(liWheelNumber >= 0 && liWheelNumber < 4, "liWheelNumber >= 0 && liWheelNumber < 4",
                      CGS_ARTIST_BRNWHEELCONTROL_H_FILE, 491);
        return mWheelStatus[liWheelNumber];
    }
    f32 GetTimeInAir() const { return mfTimeInAir; }
    f32 GetTimeSinceLanding() const { return mfTimeSinceLanding; }
    f32 GetModifiedRpm() const { return mInAirRevRpmInterpolate.GetValueFloat(); }
    f32 GetModifiedThrottle() const { return mInAirRevThrottlePath.mfCurrentValue; }
    f32 GetModifiedVolume() const { return mInAirRevVolumeInterpolate.GetValueFloat(); }
    void SetRoadnoiseLoop(s32 liLoop, u8 luiSide)
    {
        CGS_ASSERT_AT(luiSide < E_MAX_SIDES, "luiSide < E_MAX_SIDES", CGS_ARTIST_BRNWHEELCONTROL_H_FILE, 471);   // ARTIST 0x826E5D04
        mWheelData.maSide[luiSide].muRoadnoiseLoop = liLoop;
    }

    virtual f32 GetStartRPM() ;
    virtual f32 GetTargetRPM() ;
    virtual f32 GetRiseFromRPM() ;

private:
    void UpdateDriftingRPM();
    void UpdatePeelRPM(f32 afTimeStep);
    void UpdateWheelsInAirRPM(f32 afTimeStep);
    void UpdateWheelStatus(f32 afTimeStep);
    void UpdateSkidValues(f32 afTimeStep);
    // DWARF BrnWheelControl.h:289 and :304: both LerpedNormalise overloads are header-inline members (no .cpp
    // definition, no ARTIST out-of-line copy: UpdateSkidValues 0x826B78A0 expands them three times). The
    // Vector2 form hands X() and Y() of the slow and fast pairs to the six-float form, which interpolates the
    // range (rw::math::fpu::Lerp), takes its width and clamps |value| - min into it.
    f32 LerpedNormalise(const rw::math::fpu::Vector2Template<f32>& lSmall,
                        const rw::math::fpu::Vector2Template<f32>& lLarge,
                        f32 lfValue, f32 lfT)
    {
        return LerpedNormalise(lSmall.X(), lLarge.X(), lSmall.Y(), lLarge.Y(), lfValue, lfT);
    }
    f32 LerpedNormalise(f32 lfMinSmall, f32 lfMinLarge, f32 lfMaxSmall, f32 lfMaxLarge, f32 lfValue, f32 lfT)
    {
        using namespace rw::math::fpu;
        f32 lfMin = Lerp(lfMinSmall, lfMinLarge, lfT);     // h:308
        f32 lfMax = Lerp(lfMaxSmall, lfMaxLarge, lfT);     // h:309
        f32 lfD = lfMax - lfMin;                           // h:310
        f32 lfResult = 0.0f;                               // h:312
        if (lfD > 0.0f)
        {
            lfResult = Clamp(Abs(lfValue) - lfMin, 0.0f, lfD) / lfD;
        }
        return lfResult;
    }

    WheelAttribs mWheelAttribs;
    WheelData mWheelData;
    SingleWheelStatus mWheelStatus[4];
    BrnSound::Vehicles::Engines::PhysicsControl* mpPhysicsControl;
    BrnSound::Vehicles::Engines::ShiftControl* mpShiftControl;
    BrnSound::Vehicles::Engines::EngineControl* mpEngineControl;
    BrnSound::Vehicles::RightSide3dControl* mpRight3dControl;
    BrnSound::Vehicles::LeftSide3dControl* mpLeft3dControl;
    EInAirRevState meInAirRevState;
    CgsSound::Utils::DataPoint<bool> mIsOnGround;
    f32 mfAudioRPM;
    f32 mfRPMDueToDrift;
    f32 mfDriftingRPMFactor;
    f32 mfDriftingShiftOccured;
    bool mbPerformedDriftShift;
    bool mbIsDriftUpShift;
    f32 mfRPMDueToPeel;
    f32 mfPeelingRPMFactor;
    CgsSound::Utils::InterpolateLine mPeelOscillator;
    CgsNumeric::Random mRandomGenerator;
    CgsSound::Utils::PathLine<3u> mInAirRevThrottlePath;
    CgsSound::Utils::InterpolateLine mInAirRevRpmInterpolate;
    CgsSound::Utils::InterpolateLine mInAirRevVolumeInterpolate;
    f32 mfTimeInAir;
    f32 mfTimeSinceLanding;
};

// BrnWheelControl.h:129 (DWARF): AIWheelControl : public WheelControl. Adds no data
// members of its own; the three leaf vptr installs (primary/EffectControl @+0,
// IResourceRequester sub-object @+4, IShiftingActivator sub-object @+0x38) are
// produced structurally by the WheelControl base spine + the virtual ~AIWheelControl.
struct AIWheelControl : public WheelControl
{
    AIWheelControl();                 // @ 0x826E55A8
    // No user-declared destructor: DWARF declares ~AIWheelControl without a line (implicit); ARTIST's
    // deleting destructor stores no AIWheelControl vftable.
    virtual CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetTypeInfo() const;
    virtual const char* GetTypeName() const;
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>* GetStaticTypeInfo();
    static CgsSound::Logic::EffectControl* CreateObject(u32 luAllocator);
    static CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> sTypeInfo;   // DWARF static data member (ARTIST 0x82F2F750)

    virtual s32 GetController(s32 aiSlot) ;   // @ 0x82685CD0 (vtable slot 0x820B5CAC)
};

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound

#endif // BRN_SOUND_VEHICLES_WHEELS_WHEEL_CONTROL_H
