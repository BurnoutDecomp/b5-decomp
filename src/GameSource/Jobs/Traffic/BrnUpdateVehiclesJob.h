#ifndef BRN_UPDATE_VEHICLES_JOB_H
#define BRN_UPDATE_VEHICLES_JOB_H

// GameSource/Jobs/Traffic/UpdateVehiclesJob.h -- BrnTraffic::UpdateVehiclesJob, the per-vehicle
// kinematic driving worker. TrafficEntityModule::UpdateVehicles @0x82744F58 splits the param
// pool across TrafficJobStubs; each stub runs TrafficJobEntry @0x829172E0 -> TrafficJob::Execute
// @0x829174B0 -> UpdateVehiclesJob::Execute @0x8291DCC8, which walks
// [mpParams->muBeginVehicle, muEndVehicle) and drives each live vehicle one step.
//
// LAYOUT IS ASM-ONLY. The class is absent from the DecFIGS DWARF (on PS3 it is an SPU ELF,
// Traffic.h:52 _binary_Traffic_elf_start). Every member below is pinned by the X360 console
// displacements in Initialise @0x82919AD0 and MoveToNextVehicle @0x8291A1D0:
//   +0x000 mpParams          stw r30,0(r31)                      @0x82919B50
//   +0x004 mpCurrentVehicle             stw r10,4(r31)           @0x8291A4F8
//   +0x008 mpCurrentVehicleAxles        stw r11,8(r31)           @0x8291A564
//   +0x00C mpCurrentVehicleTypeRuntime  stw r10,0xC(r31)         @0x8291A590
//   +0x010 mpCurrentParam               stw r10,0x10(r31)        @0x8291A59C
//   +0x014 mpCurrentParamTransform      stw r11,0x14(r31)        @0x8291A5A8
//   +0x018 muCurrentVehicle  sth (u16!)                          @0x82919B70 / @0x8291A46C
//   +0x020 mCurrentVehicleTransform  four lanes copied in        @0x8291A518
//   +0x060 mEffectRand       6x ld/std from lpParams+0x40        @0x82919B9C
//   +0x090 muEffectTickRate  stb (u8)(mfSimTimeStep * 5000)      @0x82919B94
//   +0x0A0/0x0E0/0x120/0x160 four FuzzyEnvelopeSet4              @0x82919BB4..
//   +0x1A0..+0x210 eight tuning Vector4s                         @0x8291A070..@0x8291A1BC
// HOST-NATIVE: the console is 32-bit, so every cached pointer widens here. No console byte
// offset is reused as a host offset and nothing pins sizeof.
//
// The console's baked assert strings cite GameSource/Jobs/Traffic/UpdateVehiclesJob.cpp; the
// member order and the declaration order below follow those line numbers (GetHull :54,
// GetSection :94, GetCurrentParam :195, GetCurrentParamPlan :209, GetCurrentParamTransform
// :216, GetCurrentVehicle :230/:244, GetCurrentVehicleTransform :258, SetCurrentVehicleTransform
// :270, GetCurrentVehicleAxles :281, GetCurrentVehicleTypeRuntime :295, Initialise :360,
// MoveToNextVehicle :493, WriteBackCurrentVehicle :590, UpdateVehicle :633,
// FindInterestingRaceCar :796, CalcSwerveAmount :826, GetObjectEstimated... :996,
// ProcessSwervingRules :1081, UpdateSwerveState :1123, CalcTargetPos :1283, MoveToTarget :1341,
// PlaceVehicleOnRoad :1517, RequestNewPhysicalVehicle :1668).

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/Jobs/Traffic/TrafficCommon.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "SharedClasses/Traffic/BrnTrafficFuzzyEnvelopeSet.h"
#include "SharedClasses/Traffic/BrnTrafficHull.h"
#include "SharedClasses/Traffic/BrnTrafficSection.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

namespace BrnTraffic
{

class UpdateVehiclesJob
{
public:
    // ARTIST 0x8291DCC8 receives the workspace in r5.
    void Execute(UpdateVehiclesJobParams* lpParams, void* lpWorkspace);

    // @0x829177A0 (:54) / @0x829178A8 (:94)
    Hull* GetHull(u32 luHull) const;
    const Section* GetSection(const Hull* lpHull, u32 luHull, u32 luSection) const;   // r5 is the hull index (0x8291B560), unused in the body

    // @0x82917B18 (:195) / @0x82917C78 (:209) / @0x82917D18 (:216)
    const Param* GetCurrentParam() const;
    const ParamPlan* GetCurrentParamPlan(u32 luPlan) const;
    const ParamTransform* GetCurrentParamTransform() const;

    // Inline accessor without an ARTIST symbol: FindInterestingRaceCar reloads both pointers at each of its seven uses.
    const RaceCarStateData* GetRaceCarState() const { return mpParams->mpRaceCarState; }

    // @0x82917E78 (:230) and its const overload @0x82917FD8 (:244), which IDA leaves unnamed
    // as sub_82917FD8.
    Vehicle* GetCurrentVehicle();
    const Vehicle* GetCurrentVehicle() const;

    // @0x82919488 (:258) returns BY VALUE through an sret buffer, after asserting
    // IsValid(mCurrentVehicleTransform). @0x829197A8 (:270) asserts IsValid(lTransform).
    Matrix44Affine GetCurrentVehicleTransform() const;
    void SetCurrentVehicleTransform(const Matrix44Affine& lTransform);

    // @0x82918138 (:281) / @0x82918298 (:295, IDA name truncated to GetCurrentVehicleRunti)
    VehicleAxles* GetCurrentVehicleAxles() const;
    const VehicleTypeRuntime* GetCurrentVehicleTypeRuntime() const;

    void Initialise(UpdateVehiclesJobParams* lpParams);   // @0x82919AD0 (:360)
    bool MoveToNextVehicle();                             // @0x8291A1D0 (:493)
    void WriteBackCurrentVehicle();                       // @0x82918468 (:590)

    void UpdateVehicle();                                 // @0x8291D810 (:633)

    // @0x8291B258 (:796). Five out-parameters in r4..r8, in the console's register order.
    // Returns false (and seeds lrfOutDistanceSq with mTuneLimits.x == MAX_FLOAT) when the
    // cached race-car list is empty.
    bool FindInterestingRaceCar(Vector3& lrOutPosition,
                                Vector3& lrOutLinearVelocity,
                                Vector3& lrOutDirection,
                                VecFloat& lrOutSpeed,
                                VecFloat& lrOutDistanceSq) const;

    // @0x8291CF18 (:826/:827). The bool out-parameter names are the console's baked assert
    // strings; they arrive in r4 / r5 with the four vectors in v1..v4.
    f32 CalcSwerveAmount(Vector3 lRaceCarPosition,
                         Vector3 lRaceCarVelocity,
                         Vector3 lRaceCarDirection,
                         VecFloat lfRaceCarSpeed,
                         bool* lpbOutIsExtreme,
                         bool* lpbOutIsNormalPhysical) const;

    // @0x8291B508 (:996).
    f32 GetObjectEstimatedDistanceToLaneCenterAccordingToParam(Vector3 lObjectPos,
                                                                    Vector3& lrOutPredictedPos) const;

    // @0x82918748 (:1081). r4 is a TWO-element output array; r5 / r6 are the two bools; the
    // four scores arrive in v1..v4 and are matched to the distance, closing speed, lane position
    // and angle envelopes (0x8291880C..0x82918888).
    void ProcessSwervingRules(VecFloat* lpafOutputs,
                              VecFloat lfDistance,
                              VecFloat lfClosingSpeed,
                              VecFloat lfLanePos,
                              VecFloat lfAngleDot,
                              bool lbIsExtremeSwerving,
                              bool lbAllowsHardcoreSwerving) const;

    // @0x8291B870 (:1123/:1124). The race-car position arrives in v1, the two out-parameters
    // in r4 / r5; both names are baked assert strings.
    void UpdateSwerveState(Vector3 lRaceCarPosition,
                           f32* lpfUpdatedSwerveAmount,
                           bool* lpbUpdatedExtremeSwerve);

    // @0x8291A5E0 (:1283). lfSwerve arrives in v1.
    void CalcTargetPos(VecFloat lfSwerve, Vector3& lrOutTargetPos, bool lbIsSwerving) const;

    // @0x8291BEE0 (:1341). Bodied on its own in BrnUpdateVehiclesJob_MoveToTarget.cpp.
    // lTargetPos arrives in v1, lbPartialUpdate in r4.
    void MoveToTarget(Vector3 lTargetPos, bool lbPartialUpdate);

    void PlaceVehicleOnRoad();                            // @0x82918A20 (:1517)

    // @0x8291CE48 (:1668). GATED -- no reader of GetNewPhysicalRequests() exists yet.
    void RequestNewPhysicalVehicle(u16 luVehicle, PhysicalReason leReason, CgsSceneManager::EntityId lTargetEntityId);

    // @0x8291A8C0 (:1625).
    void UpdateEffects(const Param* lpParam);

    // @0x829179A8 (368 B). Four arguments after `this` (r4 lpHull, r5 lpSection, r6 the hull index, r7 the section
    // index: GetObjectEstimatedDistanceToLaneCenterAccordingToParam 0x8291B5A8..0x8291B5C4 loads them from the
    // param's own hull and section bytes). The body is three asserts, one of them `lpHull->GetSection( luSection ) ==
    // lpSection`, then Hull::GetRungLengthsForSection(luSection).
    const f32* GetRungLengthsForSection(const Hull* lpHull, const Section* lpSection, u32 luHull, u32 luSection) const;

private:
    UpdateVehiclesJobParams*  mpParams;                     // +0x000
    Vehicle*                  mpCurrentVehicle;             // +0x004
    VehicleAxles*             mpCurrentVehicleAxles;        // +0x008
    const VehicleTypeRuntime* mpCurrentVehicleTypeRuntime;  // +0x00C
    const Param*              mpCurrentParam;               // +0x010
    const ParamTransform*     mpCurrentParamTransform;      // +0x014
    u16                       muCurrentVehicle;             // +0x018 (sth, not stw)
    Matrix44Affine            mCurrentVehicleTransform;     // +0x020
    CgsNumeric::Random        mEffectRand;                  // +0x060
    u8                        muEffectTickRate;             // +0x090
    // Each envelope set scores one input of ProcessSwervingRules @0x82918748 (0x8291880C..0x82918888).
    FuzzyEnvelopeSet4         mClosingSpeedEnvelopes;       // +0x0A0
    FuzzyEnvelopeSet4         mLanePosEnvelopes;            // +0x0E0
    FuzzyEnvelopeSet4         mDistanceEnvelopes;           // +0x120
    FuzzyEnvelopeSet4         mAngleEnvelopes;              // +0x160
    // The constants Initialise packs into vectors (0x8291A070..0x8291A1BC); every reader takes one lane by index.
    Vector4                   mTuneLimits;                  // +0x1A0 { MAX_FLOAT, TWO_PI, 4.0, 0.1 }
    Vector4                   mTuneSwerve;                  // +0x1B0 { 1.25, 0.5, 2.0, 2.0 }
    Vector4                   mTuneLane;                    // +0x1C0 { 2.5, 0.4, 4.5, 0.0 }
    Vector4                   mTuneAngles;                  // +0x1D0 { sin 10deg, sin 35deg, 0.2, 0.025 }
    Vector4                   mTuneLaneCentre;              // +0x1E0 { 0.7, 0.9, 0.25, 1.3 }
    Vector4                   mTuneFilters;                 // +0x1F0 { recip roll speed min, -0.1, dt*dt*360, 0.2 }
    Vector4                   mTuneTime;                    // +0x200 { 0.95, 0.05, mfSimTimeStep, mfSimTimeSinceLastDecision }
    Vector4                   mTuneMove;                    // +0x210 { 0.15, 0.0, 0.125, 15.0 }
};

} // namespace BrnTraffic

#endif // BRN_UPDATE_VEHICLES_JOB_H
