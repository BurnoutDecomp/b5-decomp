#pragma once
#define CGS_ARTIST_BRNTRAFFICVEHICLE_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "BrnCommonTypes.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficTweakConstants.h"   // ARTIST: its constants run before this header's in every unity
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // asserts at their ARTIST header lines
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"
#include "GameSource/World/Traffic/BrnVehicleSoaData.h"
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h"   // PhysicalReason
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficConstants.h"   // KU_INVALID_VEHICLE
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"   // GetCabPivotDistance
#include "rw/math/vpu/matrix44affine_operation.h"   // IsValid(Matrix44Affine)

namespace CgsNumeric { class Random; }

namespace BrnTraffic
{
struct Hull;   // struct, not class: BrnTrafficHull.h defines it as a struct and MSVC mangles the key
class Param;
class VehicleTypeRuntime;
struct LaneRung;
struct VehicleTraits;

// DWARF BrnTrafficVehicle.h:53, the weight of the old up vector in Vehicle::UpdateMatrix 0x82757768 (0x8300D190). ARTIST
// 0x82C67830 splats 20.0f (0x820054CC).
const VecFloat KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR(20.0f);

struct Axle
{
    Vector3Plus mPosAndWheelRadius;
    Vector3Plus mUpAndDebug;

    void Initialise();

    bool TryIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1);
    void ForceIntersectWithLane(const LaneRung& lRung0, const LaneRung& lRung1);

    void SetUp(Vector3 lUp) { mUpAndDebug.SetVector3(lUp); }
    Vector3 GetUp() const { return mUpAndDebug.GetVector3(); }

    static void _AssertLayout();   // never called; body in the .cpp
};

struct VehicleAxles
{
    Axle mFrontAxle;
    Axle mBackAxle;

    void UpdateRearAxleForRoadCollision(const Param* lpParam, Hull** lpapHulls);

    // DWARF BrnTrafficVehicle.h:148 -- X360 @0x82756738. Seats both axles straight off a
    // finished vehicle transform, with no lane intersection.
    void SetFromVehicleTransform(Matrix44Affine::InParam lTransform,
                                 const VehicleTypeRuntime* lpVehicleTypeRuntime,
                                 const VehicleTypeUpdateData* lpVehicleTypeUpdate);

    static void _AssertLayout();   // never called; body in the .cpp
};

class Vehicle
{
public:
    enum Flags
    {
        E_FLAG_ALIVE         = 0x01,
        E_FLAG_HASENTITY     = 0x02,
        E_FLAG_COLLIDABLE    = 0x04,
        E_FLAG_PHYSICAL      = 0x08,
        E_FLAG_FROZEN        = 0x10,
        E_FLAG_ORPHAN        = 0x20,
        E_FLAG_LEFT_SLAMMED  = 0x40
    };

    enum Species
    {
        E_SPECIES_STANDARD = 0,
        E_SPECIES_STATIC   = 1,
        E_SPECIES_TRAILER  = 2
    };

    enum Manoeuvre
    {
        E_MANOEUVRE_NONE = 0,
        E_MANOEUVRE_EXTREME_SWERVE,
        E_MANOEUVRE_3_POINT_TURN,
        E_MANOEUVRE_GIVE_UP,
        E_MANOEUVRE_STUCK_REVERSE,
        E_MANOEUVRE_COUNT
    };

    enum SympatheticCrashState
    {
        E_SYMPATHETIC_NONE = 0,
        E_SYMPATHETIC_HEADON,
        E_SYMPATHETIC_ACCELERATE,
        E_SYMPATHETIC_HANDBRAKE,
        E_SYMPATHETIC_LOCKUP
    };

    void Construct(VehicleAxles* lpAxles, Matrix44Affine& lOutMatrix);

    // The driving-car constructor. DWARF BrnTrafficVehicle.h:259, X360 @0x8275F3A0.
    // Register/stack split from the prologue: r3 this, r4 lpAxles, r5 lOutMatrix, r6 lpParam,
    // f1 lfRandomVal (r7 reserved by the PPC float-arg GPR skip), r8 lpapHulls,
    // r9 luVehicleType, r10 lpVehicleTypeRuntime, then the 8-byte right-justified stack slots
    // arg_54 lpVehicleTypeUpdate, arg_5C lpVehicleTraits, f2 lfDistAcrossLane, f3 lfSpeed,
    // v1 lParamPos, v2 lParamDirection, arg_94 luVehicle, arg_9C lVehicleSoaData,
    // arg_A6 luTrailerIndex. Sixteen parameters, exactly the DWARF list.
    void InitialiseAsStandard(
        VehicleAxles* lpAxles,
        Matrix44Affine& lOutMatrix,
        const Param* lpParam,
        f32 lfRandomVal,
        Hull** lpapHulls,
        u32 luVehicleType,
        const VehicleTypeRuntime* lpVehicleTypeRuntime,
        const VehicleTypeUpdateData* lpVehicleTypeUpdate,
        const VehicleTraits* lpVehicleTraits,
        f32 lfDistAcrossLane,
        f32 lfSpeed,
        Vector3 lParamPos,
        Vector3 lParamDirection,
        u32 luVehicle,
        VehicleSoaData& lVehicleSoaData,
        u16 luTrailerIndex);

    // The parked-car constructor. DWARF BrnTrafficVehicle.h:272, X360 @0x827567F0.
    // Parameter order and width come from the prologue, not the pseudocode: r3 this,
    // r4 lpAxles, r5 lOutMatrix, f1 lfRandomVal (its GPR slot r6 is reserved and unused, the
    // PPC float-arg GPR skip), r7 luVehicleType, r8 lpVehicleTypeRuntime,
    // r9 lpVehicleTypeUpdate, r10 lTransform, then two 8-byte right-justified stack slots,
    // luVehicle and &lVehicleSoaData. Nine parameters, exactly the DWARF list.
    // lTransform is DWARF's `Matrix44Affine` (the dump prints Matrix44Affine::InParam's class; the
    // PS3 mangling is by value because its InParam is). On the X360 InParam is `const Matrix44Affine&`
    // (rw/math/vpu/types.h): ARTIST's caller StaticVehicles_CreateNewVehicles (0x82722ED8) passes
    // r10 = the address of its own lTransform (0x90(r1)) with no copy, which a by-value parameter
    // cannot produce in this compiler (it copies the rows to a temporary at the call).
    void InitialiseAsStatic(
        VehicleAxles* lpAxles,
        Matrix44Affine& lOutMatrix,
        f32 lfRandomVal,
        u32 luVehicleType,
        const VehicleTypeRuntime* lpVehicleTypeRuntime,
        const VehicleTypeUpdateData* lpVehicleTypeUpdate,
        Matrix44Affine::InParam lTransform,   // DWARF prints the by-value class; see the comment above
        u32 luVehicle,
        VehicleSoaData& lVehicleSoaData);

    void InitialiseAsTrailer(
        VehicleAxles* lpAxles,
        Matrix44Affine& lOutMatrix,
        const Param* lpParam,
        f32 lfRandomVal,
        Hull** lpapHulls,
        u32 luVehicleType,
        const VehicleTypeRuntime* lpVehicleTypeRuntime,
        const VehicleTypeUpdateData* lpVehicleTypeUpdate,
        const Vehicle* lpCabVehicle,
        Matrix44Affine::InParam lCabTransform,   // as InitialiseAsStatic's lTransform: ARTIST passes the cab's own transform in place (0x8273AE08)
        const VehicleTypeUpdateData* lpCabVehicleTypeUpdate,
        const VehicleTypeRuntime* lpCabVehicleTypeRuntime,
        u32 luVehicle,
        VehicleSoaData& lVehicleSoaData,
        u16 luCabIndex);

    void OnPhysical(BrnPhysics::Vehicle::eCrashTrafficType leCrashTrafficType);

    // DWARF BrnTrafficVehicle.h:302, X360 @0x82756D48. Per-frame headlight-flash / indicator /
    // bulb-warmth tick.
    void UpdateEffects(f32 lfTimeDelta, s32 liBulbWarmthDelta, CgsNumeric::Random* lpRand);

    // ---- inline state predicates (X360 inlines these flag/species reads at every
    // call site; the bodies below assert against them by NAME). ----
    bool IsAlive() const;
    bool IsPhysical() const;
    // ADDITIVE. The console inlines this read everywhere rather than calling it, but it names
    // the predicate itself: RemoveVehicle @0x8272E370 bakes the assert string
    // "!lpVehicle->IsOrphan()" (BrnTrafficEntityModule.cpp:4270) two instructions after
    // `lbz r11,5(r30) ; rlwinm r11,r11,0,26,26` -- bit 26 counted from the MSB is 1<<5 ==
    // E_FLAG_ORPHAN. Same read gates that function's whole first arm (0x8272E3DC).
    bool IsOrphan() const { return (mxFlags & E_FLAG_ORPHAN) != 0; }
    bool IsOfTrailerSpecies() const;
    // DriveTowardsTarget @0x8273E080 / @0x8273E0C4 (`lbz r11,4(this) ; clrlwi r11,r11,28`).
    bool IsOfStandardSpecies() const;
    // The third member of the same inlined family, same byte read and same nibble mask.
    // Attested by TrafficEntityModule::ProcessNearbyTrafficSceneQueryResults, whose sound leg
    // switches a parked car off the engine/horn path and onto the alarm path on this test.
    bool IsOfStaticSpecies() const;
    // DWARF h:359, header-inline (ReturnPhysicalVehicleToTraffic 0x8273DF18..0x8273DF44).
    bool IsCab() const { return muOtherHalfIndex != KU_INVALID_VEHICLE && !IsOfTrailerSpecies(); }
    // Named by SetHasEntity's baked assert strings (BrnTrafficVehicle.h:979/:980). The console
    // inlines it as `(mxFlags >> 1) & 1`, e.g. 0x8270EB44 `lbz r11,5(r3) ; extrwi r11,r11,1,30`.
    bool HasEntity() const { return (mxFlags & E_FLAG_HASENTITY) != 0; }
    // DWARF BrnTrafficVehicle.h:436 / :437. The top bit of muSpecies: ARTIST UpdateVehiclesJob::UpdateVehicle 0x8291D9E4..0x8291DA00.
    bool WasPartiallyUpdated() const { return (muSpecies & 0x80) != 0; }
    void SetWasPartiallyUpdated(bool lbPartialUpdate)
    {
        if (lbPartialUpdate)
        {
            muSpecies |= 0x80;
        }
        else
        {
            muSpecies &= 0x7F;
        }
    }
    Manoeuvre GetCurrentManoeuvre() const;

    // DWARF BrnTrafficVehicle.h:339, X360 @0x8270E4C8: IsOfTrailerSpecies() assert (baked at
    // BrnTrafficVehicle.h:778) then `lhz r3,2(this)`.
    // The return is 16 bits (`lhz`, not `lbz`): callers compare it against
    // KU_INVALID_VEHICLE == 0xFFFF, which a u8 could never hold.
    u16 GetCabIndex() const
    {
        CGS_ASSERT_AT(IsOfTrailerSpecies(), "IsOfTrailerSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 778);
        return muOtherHalfIndex;
    }

    // DWARF BrnTrafficVehicle.h:338, X360 @0x8270E468 -- GetCabIndex's twin, over the SAME
    // halfword, with the mirrored assert: `lbz r11,4(this) ; clrlwi r11,r11,28 ; cmplwi 0` then
    // IsOfStandardSpecies() baked at BrnTrafficVehicle.h:770 (0x302), then `lhz r3,2(this)`.
    // ⚠️ NOTE THE POLARITY: the console asserts the species byte's low nibble is ZERO, i.e.
    // E_SPECIES_STANDARD -- only a CAB may ask for its trailer, exactly as only a TRAILER may
    // ask for its cab. Three park notes in this cluster (_wT3_01.cpp, _wT3_04.cpp, _wT2_01.cpp)
    // name this accessor as their blocker; it is 23 instructions.
    // Header-inline: ReturnPhysicalVehicleToTraffic carries its assert (0x8273DF48..0x8273DF78).
    u16 GetTrailerIndex() const
    {
        CGS_ASSERT_AT(IsOfStandardSpecies(), "IsOfStandardSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 770);
        return muOtherHalfIndex;
    }

    // The UNASSERTED read of the same halfword. ADDITIVE GROW: the console reaches
    // it this way where the species is not yet known -- ReturnPhysicalVehicleToTraffic
    // @0x8273DF18 is a bare `lhz r11, 2(r24)` with no assert before it, and the species test
    // comes AFTER. GetCabIndex asserts IsOfTrailerSpecies() and so cannot serve that site.
    // KU_INVALID_VEHICLE (0xFFFF) means "no other half".
    u16 GetOtherHalfIndex() const { return muOtherHalfIndex; }

    // The UNASSERTED read of muCrashTrafficType, on the same grounds as GetOtherHalfIndex
    // above. IsRecoveringFromSlam() tests the same byte but also asserts IsPhysical(), and
    // EnsureVehicleRemovedFromCrashModule @0x8271FBE8 is a bare `lbz r11,1(this) ; cmplwi 3`
    // with no such assert -- it runs on a vehicle that is being taken OUT of the physics
    // module, so IsPhysical() is exactly the thing it may not require. Using the predicate
    // there would add an assert the console does not have.
    // eCrashTrafficType_Invalid (255) means "not registered with the crash module".
    u8 GetCrashTrafficTypeRaw() const { return muCrashTrafficType; }
    // DWARF h:432; body :1831 / :1832 (ARTIST 0x8272BB48..0x8272BB78, inlined).
    void SetCrashTrafficType(BrnPhysics::Vehicle::eCrashTrafficType leType)
    {
        CGS_ASSERT_AT(IsAlive() || leType == BrnPhysics::Vehicle::eCrashTrafficType_Invalid,
            "IsAlive() || leType == BrnPhysics::Vehicle::eCrashTrafficType_Invalid", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1831);
        muCrashTrafficType = static_cast<u8>(leType);
    }

    // ---- per-frame state / identity accessors (out-of-line, bodied in the .cpp) ----
    VecFloat GetSpeed() const;
    void SetSpeed(VecFloat lfSpeed);
    VecFloat GetSwerveAmount() const;
    VecFloat GetDistAcrossLane() const;
    VecFloat GetSteering() const;
    VecFloat GetWheelRot() const;
    Vector4 GetPitch_Roll_Steering_WheelRot() const;
    Vector3 GetTargetPos() const;
    Vector3 GetLinearVelocity() const;
    f32 GetSwerveTime() const;
    f32 GetRandomVal() const;
    // Vehicle+0x44 / +0x60. DriveTowardsTarget @0x8273E27C reads mfPhysicalTime against 5.0
    // and @0x8273E664 against 3.0; GenerateDriverInputs @0x827492A8 accumulates both.
    // These five have no ARTIST function of their own: header-inline, so every includer inlines them (the loads at
    // 0x8273E864 in UpdateRecoveringFromSlam, the accumulate in GenerateDriverInputs). Defined out of line in the
    // Vehicle .cpp they stayed `bl` calls in the TrafficEntityModule unity.
    f32 GetPhysicalTime() const { return mfPhysicalTime; }
    // DWARF ResetPhysicalTime(float). ARTIST 0x827249E4 stores directly to Vehicle +0x44.
    void ResetPhysicalTime(f32 lfNewTime) { mfPhysicalTime = lfNewTime; }
    f32 GetManoeuvreTime() const { return mfManoeuvreTime; }
    void AddPhysicalTime(f32 lfDelta) { mfPhysicalTime += lfDelta; }
    void AddManoeuvreTime(f32 lfDelta) { mfManoeuvreTime += lfDelta; }
    // DWARF BrnTrafficVehicle.h:484. Inlined by UpdateStuckReverseManoeuvre @0x82719430 as the
    // `stfs 0.0, 0x60(vehicle)` at 0x8271984C (Vehicle+0x60 == mfManoeuvreTime).
    void ResetManoeuvreTime(f32 lfTime) { mfManoeuvreTime = lfTime; }
    s32 GetPhysicalReason() const;
    s8 GetCurrentManoeuvrePhase() const;   // DWARF h:351 int8_t; ARTIST callers extend it (0x8273EC58)
    CgsSceneManager::EntityId GetSympatheticCrashTarget() const;
    f32 GetHeadlightWarmth() const;
    f32 GetIndicatorBulbWarmth() const;

    bool IsHornOn() const;
    bool IsAlarmOn() const;
    // DWARF BrnTrafficVehicle.h:459. Bit 1 of mxEffectState, the partner of the bit-2
    // IsRightIndicatorOn below. EXPORT HOLE: no per-function JSON; UpdateEffects @0x82756D48
    // calls it by name.
    bool IsLeftIndicatorOn() const;
    bool IsRightIndicatorOn() const;
    bool IsIndicatingLeft() const;
    bool IsIndicatingRight() const;
    bool IsFlashingHeadlights() const;
    bool AreHeadlightsFlashed() const;
    bool AreBrakelightsOn() const;
    bool IsCrashing() const;
    // DWARF BrnTrafficVehicle.h:393. EXPORT HOLE (UpdateEffects @0x82756D48 and
    // GenerateDriverInputs @0x82748E78 call it by name); body reasoned, see the .cpp FLAG.
    bool IsSympatheticallyCrashing() const;
    // E_FLAG_FROZEN, attested by GenerateSceneUpdateEvents @0x8273C17C
    // (`lbz r11,5(this) ; rlwinm r11,r11,0,27,27` == mxFlags & 0x10).
    bool IsFrozen() const { return (mxFlags & E_FLAG_FROZEN) != 0; }
    bool IsRecoveringFromSlam() const;
    bool IsExtremeSwerving() const;
    bool IsBeingChecked() const;
    bool IsNormalPhysical() const;
    // DWARF BrnTrafficVehicle.h:387 `bool IsSympatheticCrasher() const`. No out-of-line body in
    // the X360 or the PS3 image; its one use, TrafficEntityModule::GenerateSympatheticCrasherOutput,
    // reads the latched target RAW after IsCrashing(): X360 0x82715C80 `lwz r11,0(r30)` (r30 =
    // vehicle + 0x40, mSympCrashTarget) `; cmpwi cr6,r11,-1 ; bne -> crasher`, PS3 0x92E378
    // `*(vehicle + 0x40) == -1 -> not`. So the predicate is the target's validity WITHOUT
    // GetSympatheticCrashTarget()'s "mSympCrashTarget.IsValid()" assert (that accessor may only be
    // asked of a car that has a target; this one is asked of every crashing car).
    bool IsSympatheticCrasher() const { return static_cast<u32>(mSympCrashTarget) != 0xFFFFFFFFu; }

    void SetSteering(VecFloat lfValue);
    void SetWheelRot(VecFloat lfValue);
    void SetSwerveAmount(VecFloat lfValue);
    void SetSwerveTime(f32 lfValue);
    void SetTargetPos(Vector3 lTargetPos);
    void SetLinearVelocity(Vector3 lLinearVelocity);
    void SetPitch_Roll_Steering_WheelRot(Vector4 lValues);

    void SetHornOn(bool lbOn);
    void SetAlarmOn(bool lbOn);   // @0x8270FC10
    void SetHeadlightsFlashed(bool lbOn);
    void SetLeftIndicatorOn(bool lbOn);
    void SetRightIndicatorOn(bool lbOn);
    void ToggleLeftIndicatorOn();
    void ToggleRightIndicatorOn();
    void SetBrakelightsOn(bool lbOn);
    void SetIndicatingLeft(bool lbOn);
    void SetIndicatingRight(bool lbOn);
    void SetFlashingHeadlights(bool lbOn, CgsNumeric::Random* lpRand);

    void SetPhysicalReason(PhysicalReason leReason);   // DWARF h:426; body :1798
    void SetSympatheticCrashTarget(CgsSceneManager::EntityId lEntityId);
    void SetOrphan();
    void SetFrozen(bool lbFrozen);
    void SetCurrentManoeuvre(Manoeuvre leManoeuvre);
    void SetCurrentManoeuvrePhase(s8 liPhase);
    // DWARF h:346, header-inline: ARTIST calls GetCurrentManoeuvre and compares (0x8273EB34..0x8273EB50).
    bool WantsToExtremeSwerve() const { return GetCurrentManoeuvre() == E_MANOEUVRE_EXTREME_SWERVE; }
    void SetWantsToExtremeSwerve(bool lbWants);
    // ADDITIVE -- the two sympathetic-crash fields UpdateExtremeSwerving
    // @0x8273EB08/@0x8273EB14/@0x8273EB24 writes INLINE (`stfs f0,0x4C(r30)` then
    // `stw r10,0x48(r30)`); the console emits no call, so these are header inlines, not
    // out-of-line accessors. No layout change: both members already exist.
    void SetSympCrashTime(f32 lfTime) { mfSympCrashTime = lfTime; }
    // DWARF h:396; body :1357 / :1358: a new state restarts the state timer.
    void SetSympatheticCrashState(SympatheticCrashState leState) { meSympCrashState = leState; mfSympCrashTime = 0.0f; }
    // DWARF h:411 / h:531 / h:534 (body :1890): the state and its timer, inlined in UpdateSympatheticCrashing (0x8273D560..0x8273D578).
    SympatheticCrashState GetSympatheticCrashState() const { return meSympCrashState; }
    f32  GetSympatheticTime() const { return mfSympCrashTime; }
    void AddSympatheticTime(f32 lfTime) { mfSympCrashTime += lfTime; }
    void StartGiveUpManoeuvre();
    void CopyEffectsFromCab(const Vehicle* lpCab);

    // X360 @0x8270F6C8 (151 insns), DWARF BrnTrafficVehicle.h:1079/:1080 for its two asserts.
    // Breaks a cab/trailer pair: clears muOtherHalfIndex and drops the vehicle's bit out of
    // lSoaData.mArticulatedVehicles (`a3 + 320` == the 4th 80-byte set). r4 is the vehicle's
    // own index, r5 the SoA. Body in BrnTrafficVehicle.cpp.
    void DetachArticulation(u32 luVehicle, VehicleSoaData& lSoaData);

    void SetPhysical(s8 liPartsIndex, u32 luVehicle, VehicleSoaData& lSoaData);
    void SetNotPhysical(u32 luVehicle, VehicleSoaData& lSoaData);
    void SetDead(u32 luVehicle, VehicleSoaData& lSoaData);

    // X360 @0x8270EB38. progress/identity.json files this under a CgsStrStream.h primary_file,
    // but its four baked assert strings all cite BrnTrafficVehicle.h (:979/:980/:984/:985) and
    // it reads/writes mxFlags at this+5, so it is a Vehicle member.
    //
    // Signature from DWARF BrnTrafficVehicle.h:373, confirmed in the ARTIST prologue:
    //   r3 this, r4 lbHasEntity (`clrlwi r17,r4,24`), r5 luVehicle, r6 &lSoaData.
    // The soa reference must be NON-const: the body stores through it (`stdx r10, r11, r15`
    // with r15 == r6+0x50 == &mVehiclesWithEntities). The `_compile` dwarfdump's
    // `const VehicleSoaData &` for this one function is a dumper artifact.
    void SetHasEntity(bool lbHasEntity, u32 luVehicle, VehicleSoaData& lSoaData);

    // X360 @0x8271BB30 -- SetHasEntity's collision twin, and the ONE blocker that kept
    // TrafficEntityModule::UpdateCollidableVehicles @0x827302C8 out of the tree.
    //
    // ARITY, settled off the export (the dropped-argument trap):
    // the prototype is `SetCollidable(this, char, int, int)` and the ONE call site passes
    // `li r4,1 ; addi r5,r1,var_880 ; addis r6,module,3 ; addi r6,r6,-0x7D30` -- r6 is
    // &mVehicleSoaData (module+0x282D0) and r5 is a STACK-RESIDENT
    // FastBitArray<600>::Iterator, not a bare index: the body reads `lwz r11,0(r5)` (miIndex,
    // bounds-asserted against 0x258) and `ld ...,8(r5)` (mxMask), and ORs / ANDCs that mask
    // into `soa + 160 + 8*(miIndex>>6)` == mCollidableVehicles' bit field. Passing a bare u32
    // would compile and silently desync the SoA bit from the flag on the 64-bit boundary.
    //
    // Both stores are the console's: `*(this+5) |= 4` / `&= ~4` (E_FLAG_COLLIDABLE) AND the
    // SoA bit. DEBUGValidateSoaData @0x82714A60 pins them equal.
    void SetCollidable(bool lbCollidable,
                       const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lrVehicleIt,
                       VehicleSoaData& lSoaData);

    // The predicate the SetCollidable / DEBUGValidateSoaData assert strings name
    // ("GetVehicle( luVehicle )->IsCollidable() == mCollidableVehicles",
    // BrnTrafficEntityModule_wT2_02.cpp:293 already quotes it). mxFlags bit 2, the same read
    // the console folds inline as `lbz r11,5(rN) ; extrwi r11,r11,1,29` (0x8273228C).
    bool IsCollidable() const { return (mxFlags & E_FLAG_COLLIDABLE) != 0; }

    Vector3 CalcTowBarPos(Matrix44Affine::InParam lTransform,
                          const VehicleTypeRuntime* lpVehicleTypeRuntime) const;
    Vector3 CalcFrontAxlePos(Matrix44Affine::InParam lTransform,
                            Vector3 lArticulationPoint,
                            const VehicleTypeRuntime* lpVehicleTypeRuntime) const;
    void UpdateMatrix(const VehicleAxles* lpAxles,
                      Matrix44Affine& lOutMatrix,
                      const VehicleTypeRuntime* lpVehicleTypeRuntime,
                      Vector3 lOldUp);

    // Read by BrnReplays::TrafficEntitySerialiser::SetVehicleData @0x82714060.
    u8  GetFlags() const { return mxFlags; }
    u32 DEBUG_GetFlags() const { return mxFlags; }   // DWARF h:417, read by KillParam's assert (0x827220F4)

    // ARTIST 0x82713ECC diagnoses an inactive vehicle when reading this type byte.
    u8 GetVehicleType() const
    {
        CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 786);
        return muVehicleType;
    }
    u8  GetEffectState() const { return mxEffectState; }  // @+7

    // X360 @0x8270F928: DWARF h:387 `int8_t GetPhysicalPartsIndex() const`. The callee returns
    // the byte as loaded (lbz @0x8270F99C) and the caller sign-extends it
    // (GetTrafficPhysicsInfoForVehicle 0x827145C4 extsb), the XDK's convention for a char return.
    // Its asserts carry the original header's lines h:1091/h:1092 (li r5,0x443/0x444).
    s8 GetPhysicalPartsIndex() const
    {
        CGS_ASSERT_AT(IsPhysical(), "IsPhysical()",
            CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1091);
        CGS_ASSERT_AT(miPhysicalPartsIndex >= 0, "miPhysicalPartsIndex >= 0",
            CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1092);
        return miPhysicalPartsIndex;
    }

    // Never called; defined in the .cpp so offsetof() reaches the private members below.
    static void _AssertLayout();

private:
    friend class DebugComponent;

    u8 muVehicleType;
    u8 muCrashTrafficType;
    u16 muOtherHalfIndex;
    u8 muSpecies;
    u8 mxFlags;
    s8 miPhysicalPartsIndex;
    u8 mxEffectState;
    f32 mfSwerveTime;
    u8 muHeadlightWarmth;
    u8 muIndicatorBulbWarmth;
    u8 muHeadlightFlashPattern;
    u8 muHeadlightFlashState;
    Vector4 mSpeed_DistAcrossLane_SwerveAmount_W;
    Vector4 mPitch_Roll_Steering_WheelRot;
    f32 mfHeadlightTimeToFlash;
    f32 mfIndicatorTimeToFlash;
    s8 miBrakelightState;
    s8 miPhysicalReason;
    s8 miManoeuvre;
    s8 miManoeuvrePhase;
    f32 mfRandomVal;
    CgsSceneManager::EntityId mSympCrashTarget;
    f32 mfPhysicalTime;
    SympatheticCrashState meSympCrashState;
    f32 mfSympCrashTime;
    Vector3 mLinearVelocity;
    f32 mfManoeuvreTime;
    Vector3 mTargetPos;
};

// BrnTraffic::GetVehicleSpecies @0x821F4648. Classifies a GLOBAL traffic-vehicle index into
// the three pools the module lays out back to back, purely by range, with no per-vehicle read:
//     [0, 400)    -> E_SPECIES_STANDARD   (TrafficEntityModule::KU_MAX_STANDARD_TRAFFIC)
//     [400, 599)  -> E_SPECIES_STATIC     (400 + KU_MAX_STATIC_TRAFFIC(199) == 599)
//     599         -> E_SPECIES_TRAILER    (the single trailer slot)
// The X360 spells the last two arms branchlessly (`li r11,0x257 ; subfc ; subfe ; addi
// r11,r11,2`); de-optimised back to the range ladder. The console defines it in this header
// (its baked assert cites BrnTrafficVehicle.h:578) and also emitted an out-of-line copy, so
// header-inline matches both. The console's return type is a plain int.
inline Vehicle::Species GetVehicleSpecies(u32 luIndex)
{
    // BrnTrafficVehicle.h:578 -- the pool-wide bound (TrafficEntityModule::KU_MAX_TOTAL_TRAFFIC).
    CGS_ASSERT_AT(luIndex < 0x258u, "luIndex < KU_MAX_TOTAL_TRAFFIC",
        CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 578);

    if (luIndex < 0x190u)        // < 400
        return Vehicle::E_SPECIES_STANDARD;
    if (luIndex < 0x257u)        // < 599
        return Vehicle::E_SPECIES_STATIC;
    return Vehicle::E_SPECIES_TRAILER;
}

// The accessors, in the order of their header lines: every assert below names this header, and ARTIST emits the bodies from the
// first unit that calls them (BrnTrafficUnity 0x82704A70..0x8270FE28, the vehicle jobs 0x829176C0..0x8291B1F8).

// Packed lanes:
//   mSpeed_DistAcrossLane_SwerveAmount_W = { Speed, DistAcrossLane, SwerveAmount, - }
//   mPitch_Roll_Steering_WheelRot        = { Pitch, Roll, Steering, WheelRot }
// Getters broadcast one lane (vspltw); setters insert one lane (vrlimi), others intact.
// The four lane getters read through the SDK's VecFloatRef (ARTIST GetSpeed 0x8270DCC4:
// addi rX,this,0x10; lvx128; vspltw), with the header's assert lines baked in.
inline VecFloat Vehicle::GetSpeed() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 619 /* ARTIST 0x8270DCAC */);
    return mSpeed_DistAcrossLane_SwerveAmount_W.GetX();
}

inline VecFloat Vehicle::GetDistAcrossLane() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 626);
    return mSpeed_DistAcrossLane_SwerveAmount_W.GetY();
}

inline VecFloat Vehicle::GetSwerveAmount() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 633 /* ARTIST 0x827533E4 */);
    return mSpeed_DistAcrossLane_SwerveAmount_W.GetZ();
}

inline VecFloat Vehicle::GetSteering() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 654 /* ARTIST 0x8270DD24 */);
    return mPitch_Roll_Steering_WheelRot.GetZ();
}

inline VecFloat Vehicle::GetWheelRot() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 661 /* ARTIST 0x8270DD9C */);
    return mPitch_Roll_Steering_WheelRot.GetW();
}

// Vehicle::SetSpeed. DWARF BrnTrafficVehicle.h:321; EXPORT HOLE (no per-function JSON), so
// the lane comes from the committed GetSpeed pair: mSpeed_DistAcrossLane_SwerveAmount_W lane
// 0. Its hot caller is the per-vehicle driving update, not the trailer path.
inline void Vehicle::SetSpeed(VecFloat lfSpeed)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 668);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfSpeed), "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 669);
    mSpeed_DistAcrossLane_SwerveAmount_W.SetX(lfSpeed);
}

inline void Vehicle::SetSwerveAmount(VecFloat lfValue)   // DWARF BrnTrafficVehicle.h:323
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 684);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfValue), "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 685);
    mSpeed_DistAcrossLane_SwerveAmount_W.SetZ(lfValue);
}

inline void Vehicle::SetSteering(VecFloat lfValue)   // DWARF BrnTrafficVehicle.h:324
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 692);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfValue), "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 693);
    mPitch_Roll_Steering_WheelRot.SetZ(lfValue);
}

inline void Vehicle::SetWheelRot(VecFloat lfValue)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 700);
    // ARTIST @0x8270DFBC: rw::math::vpu::IsValid (vcmpeqfp128. lfValue,lfValue, all-true bit).
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lfValue),
        "RwMath::IsValid( lfValue )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 701);
    mPitch_Roll_Steering_WheelRot.SetW(lfValue);
}

inline void Vehicle::SetPitch_Roll_Steering_WheelRot(Vector4 lValues)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 708);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lValues), "RwMath::IsValid( lValues )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 709);
    mPitch_Roll_Steering_WheelRot = lValues;
}

inline Vector4 Vehicle::GetPitch_Roll_Steering_WheelRot() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 717 /* ARTIST 0x8270E054 */);
    return mPitch_Roll_Steering_WheelRot;
}

inline f32 Vehicle::GetRandomVal() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 725 /* ARTIST 0x8270E0C4 */);
    return mfRandomVal;
}

inline void Vehicle::SetTargetPos(Vector3 lTargetPos)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 734);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTargetPos), "IsValid( lTargetPos )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 735);
    mTargetPos = lTargetPos;
}

inline Vector3 Vehicle::GetTargetPos() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 743 /* ARTIST 0x8270E234 */);
    return mTargetPos;
}

inline void Vehicle::SetLinearVelocity(Vector3 lLinearVelocity)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 752);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lLinearVelocity), "IsValid( lLinearVelocity )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 753);
    mLinearVelocity = lLinearVelocity;
}

inline Vector3 Vehicle::GetLinearVelocity() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 761);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(mLinearVelocity), "IsValid( mLinearVelocity )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 762);
    return mLinearVelocity;
}

inline void Vehicle::SetSwerveTime(f32 lfValue)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 795);
    mfSwerveTime = lfValue;
}

inline f32 Vehicle::GetSwerveTime() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 803);
    return mfSwerveTime;
}

inline Vehicle::Manoeuvre Vehicle::GetCurrentManoeuvre() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 849 /* ARTIST 0x8270E5B8 */);
    CGS_ASSERT_AT(miManoeuvre >= E_MANOEUVRE_NONE,
        "miManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 850 /* ARTIST 0x8270E5E0 */);
    CGS_ASSERT_AT(miManoeuvre < E_MANOEUVRE_COUNT,
        "miManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 851 /* ARTIST 0x8270E60C */);
    return static_cast<Manoeuvre>(miManoeuvre);
}

// DWARF BrnTrafficVehicle.h:348 (ARTIST 0x8271BA80, in BrnTrafficUnity).
inline void Vehicle::StartGiveUpManoeuvre()
{
    SetCurrentManoeuvre(E_MANOEUVRE_GIVE_UP);   // expanded at 0x8271BA94..0x8271BAF4, with its own assert (line 860)
    mfIndicatorTimeToFlash = 0.4f;   // 0x8200473C: units with this header hold no word for the named constant
    SetHeadlightsFlashed(false);
    SetLeftIndicatorOn(false);
    SetRightIndicatorOn(false);
}

// BrnTrafficVehicle.h:860..:873. Inlined in Update3PointTurnManoeuvre (ARTIST 0x8271928C) and UpdateStuckReverseManoeuvre
// (0x82719720); the out-of-line copy is 0x8270E648.
inline void Vehicle::SetCurrentManoeuvre(Manoeuvre leManoeuvre)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 860);
    CGS_ASSERT_AT(static_cast<s32>(leManoeuvre) >= E_MANOEUVRE_NONE,
               "(int32_t)leManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 861);
    CGS_ASSERT_AT(static_cast<s32>(leManoeuvre) < E_MANOEUVRE_COUNT,
               "(int32_t)leManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 862);
    // ARTIST 0x8270E6D8..E0: the sign-extended int8_t member against the whole enum (no extsb
    // of the argument).
    if (miManoeuvre != leManoeuvre)
    {
        miManoeuvrePhase = 0;
    }
    miManoeuvre = static_cast<s8>(leManoeuvre);
    mfManoeuvreTime = 0.0f;
}

inline s8 Vehicle::GetCurrentManoeuvrePhase() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 879 /* ARTIST 0x8270E740 */);
    CGS_ASSERT_AT(miManoeuvre >= E_MANOEUVRE_NONE,
        "miManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 880 /* ARTIST 0x8270E768 */);

    CGS_ASSERT_AT(miManoeuvre < E_MANOEUVRE_COUNT,
        "miManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 881 /* ARTIST 0x8270E794 */);

    return miManoeuvrePhase;
}

inline void Vehicle::SetCurrentManoeuvrePhase(s8 liPhase)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 890 /* ARTIST 0x8270E7FC */);
    CGS_ASSERT_AT(miManoeuvre >= E_MANOEUVRE_NONE,
        "miManoeuvre >= E_MANOEUVRE_NONE", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 891 /* ARTIST 0x8270E824 */);

    CGS_ASSERT_AT(miManoeuvre < E_MANOEUVRE_COUNT,
        "miManoeuvre < E_MANOEUVRE_COUNT", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 892 /* ARTIST 0x8270E850 */);

    miManoeuvrePhase = liPhase;
}

inline void Vehicle::SetDead(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 956);
    CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                  "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 957);

    mxFlags &= 0xDE;
    lSoaData.mAliveVehicles.UnSetBit(luVehicle);
}

inline void Vehicle::SetOrphan()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 968 /* ARTIST 0x8270EAFC */);
    mxFlags |= E_FLAG_ORPHAN;
}

// Vehicle::SetHasEntity @0x8270EB38 -- the scene-entity twin of SetPhysical/SetDead above.
// Store map off the asm: mxFlags at this+0x05 (`ori 2` / `andi. 0xFD`), and the mutated
// array is lSoaData + 0x50 == mVehiclesWithEntities, the second FastBitArray<601> member.
//
// The first assert's polarity is the opposite of what the branch looks like: the console
// branches around FireAssert on `bne` @0x8270EB68, so the condition is the baked string's
// `HasEntity() != lbHasEntity`. Transcribing the branch instead inverts it.
//
// The four "Index N is out of range (max bits: 600)" asserts the asm carries
// (CgsFastBitArray.h:396/:431/:452) are the container's own inlined bounds checks, which this
// tree's FastBitArray deliberately does not reproduce. No behaviour is dropped.
inline void Vehicle::SetHasEntity(bool lbHasEntity, u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(HasEntity() != lbHasEntity, "HasEntity() != lbHasEntity",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 979);
    CGS_ASSERT_AT(lSoaData.mVehiclesWithEntities.IsBitSet(luVehicle) == HasEntity(),
                  "lSoaData.mVehiclesWithEntities.IsBitSet( luVehicle ) == HasEntity()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 980);

    if (lbHasEntity)
    {
        CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 984);
        CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                      "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 985);

        mxFlags |= E_FLAG_HASENTITY;
        lSoaData.mVehiclesWithEntities.SetBit(luVehicle);
    }
    else
    {
        // `andi. r11, r11, 0xFD` clears only bit 1. Unlike SetDead / SetNotPhysical above,
        // this arm touches no other flag.
        mxFlags &= static_cast<u8>(~static_cast<u8>(E_FLAG_HASENTITY));
        lSoaData.mVehiclesWithEntities.UnSetBit(luVehicle);
    }
}

// DWARF BrnTrafficVehicle.h:374 (ARTIST 0x8271BB30, in BrnTrafficUnity): the flag and the vehicle's bit change together.
inline void Vehicle::SetCollidable(bool lbCollidable,
                                   const CgsContainers::FastBitArray<VehicleSoaData::KU_MAX_VEHICLES>::Iterator& lItVehicle,
                                   VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(lSoaData.mCollidableVehicles.IsBitSet(lItVehicle) == IsCollidable(),
                  "lSoaData.mCollidableVehicles.IsBitSet( lItVehicle ) == IsCollidable()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1004);

    if (lbCollidable)
    {
        CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1008);
        CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(lItVehicle), "lSoaData.mAliveVehicles.IsBitSet( lItVehicle )",
                      CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1009);
        mxFlags |= E_FLAG_COLLIDABLE;
        lSoaData.mCollidableVehicles.SetBit(lItVehicle);
    }
    else
    {
        mxFlags &= ~E_FLAG_COLLIDABLE;
        lSoaData.mCollidableVehicles.UnSetBit(lItVehicle);
    }
}

// Physical-state transitions. Each keeps an mxFlags bit and the matching FastBitArray bit in
// the shared VehicleSoaData in lockstep, which is what the paired asserts enforce.
// The asserts are the header's own lines (ARTIST's assert file and lines, BrnTrafficVehicle.h).
inline void Vehicle::SetPhysical(s8 liPartsIndex, u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1027);
    CGS_ASSERT_AT(!IsPhysical(), "!IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1028);
    CGS_ASSERT_AT(lSoaData.mAliveVehicles.IsBitSet(luVehicle),
                  "lSoaData.mAliveVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1029);
    CGS_ASSERT_AT(lSoaData.mPhysicalVehicles.IsBitSet(luVehicle) == IsPhysical(),
                  "lSoaData.mPhysicalVehicles.IsBitSet( luVehicle ) == IsPhysical()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1030);
    CGS_ASSERT_AT(liPartsIndex >= 0, "liPartsIndex >= 0", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1031);

    mxFlags |= E_FLAG_PHYSICAL;
    lSoaData.mPhysicalVehicles.SetBit(luVehicle);
    miPhysicalPartsIndex = liPartsIndex;
}

inline void Vehicle::SetNotPhysical(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(IsPhysical(), "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1044);
    CGS_ASSERT_AT(lSoaData.mPhysicalVehicles.IsBitSet(luVehicle) == IsPhysical(),
                  "lSoaData.mPhysicalVehicles.IsBitSet( luVehicle ) == IsPhysical()",
                  CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1045);
    CGS_ASSERT_AT(miPhysicalPartsIndex >= 0, "miPhysicalPartsIndex >= 0", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1046);

    mxFlags &= 0xE7;
    lSoaData.mPhysicalVehicles.UnSetBit(luVehicle);
    miPhysicalPartsIndex = -1;
    miPhysicalReason = -1;
    muCrashTrafficType = static_cast<u8>(-1);
}

inline void Vehicle::SetFrozen(bool lbFrozen)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1061 /* ARTIST 0x8270F654 */);
    CGS_ASSERT_AT(IsPhysical(),
        "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1062 /* ARTIST 0x8270F680 */);
    if (lbFrozen)
    {
        mxFlags |= E_FLAG_FROZEN;
    }
    else
    {
        mxFlags &= 0xEF;
    }
}

// Vehicle::DetachArticulation @0x8270F6C8 (151 insns). Breaks a cab/trailer pair. The 151
// instructions are almost entirely the two inlined CgsFastBitArray range asserts (h:396 for
// the IsBitSet and h:452 for the UnSetBit, each streaming "Index N is out of range (max bits:
// 600)"); the work is four lines. `a3 + 320` is lSoaData + 0x140 == mArticulatedVehicles, the
// fourth 80-byte set. Landed 2026-08-28 -- it is the third and last named blocker on
// TrafficEntityModule::RemoveVehicle @0x8272E370, the junction-FUP relief valve; it is also
// cited by _wT1_01.cpp, _wT2_01.cpp and BrnTrafficEntityModule_KillDyingVehicleEntities.cpp.
// No live caller yet, so this changes nothing today.
inline void Vehicle::DetachArticulation(u32 luVehicle, VehicleSoaData& lSoaData)
{
    CGS_ASSERT_AT(muOtherHalfIndex != static_cast<u16>(KU_INVALID_VEHICLE),
                  "muOtherHalfIndex != KU_INVALID_VEHICLE", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1079);
    CGS_ASSERT_AT(lSoaData.mArticulatedVehicles.IsBitSet(luVehicle),
                  "lSoaData.mArticulatedVehicles.IsBitSet( luVehicle )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1080);

    muOtherHalfIndex = static_cast<u16>(KU_INVALID_VEHICLE);   // `li r11,-1 ; sth r11,2(r15)`
    lSoaData.mArticulatedVehicles.UnSetBit(luVehicle);
}

inline bool Vehicle::IsOfStandardSpecies() const
{
    return (muSpecies & 0xF) == E_SPECIES_STANDARD;
}

inline bool Vehicle::IsOfStaticSpecies() const
{
    return (muSpecies & 0xF) == E_SPECIES_STATIC;
}

inline bool Vehicle::IsOfTrailerSpecies() const
{
    return (muSpecies & 0xF) == E_SPECIES_TRAILER;
}

// h:1122 (the PS3 line table). It stands behind the accessors above: ARTIST emits those only in a later pass (0x8270DC78 on),
// and the ones below at once (0x82704A70 on).
inline bool Vehicle::IsAlive() const
{
    return (mxFlags & E_FLAG_ALIVE) != 0;
}

// The other predicates stand here too: GetTrailerIndex, GetCabIndex (h:768, h:776) and GetPhysicalPartsIndex (h:1089) come out in the later
// pass (0x8270E468, 0x8270E4C8, 0x8270F928), IsCrashing and its neighbours (h:1183 on) in the first.
inline bool Vehicle::IsPhysical() const
{
    return (mxFlags & E_FLAG_PHYSICAL) != 0;
}

inline bool Vehicle::IsCrashing() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1183 /* ARTIST 0x82704AA8 */);
    if (muCrashTrafficType == 0)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1186 /* ARTIST 0x82704AE0 */);
        return true;
    }
    return false;
}

// muCrashTrafficType (+0x01, `lbz r11,1`); IsExtremeSwerving/IsNormalPhysical test
// miPhysicalReason (+0x39). The IsPhysical() assert fires only on the hit path. ----
// =================================================================================================
// Vehicle::IsSympatheticallyCrashing  @0x82704B18 (52 insns) -- NOW ATTESTED, and the previous
// body read THE WRONG MEMBER.
//
// ⛔ THE FLAG THAT USED TO SIT HERE ("EXPORT HOLE -- the body is REASONED, not attested ...
// meSympCrashState is the only sympathetic-crash state field") EXPIRED, AND ITS GUESS WAS WRONG.
// 0x82704B18 has no per-function .json in .ida-exports (a real export hole), but the function IS
// in the image and GenerateDriverInputs' own `xrefs_from` names it, so its address is known and
// the bytes read straight out of ARTIST with tools/re/x360rd.py:
//
//   82704B30  lbz    r11, 5(r30)      \  mxFlags bit 0
//   82704B34  clrlwi r11, r11, 31      >  CGS_ASSERT( IsAlive() )        BrnTrafficVehicle.h:1202
//   82704B44  bne    -> 82704B64      /   (li r5,0x4B2; "IsAlive()" @0x820BA9C4)
//   82704B64  lbz    r11, 0x39(r30)   -- miPhysicalReason  <<-- THE MEMBER IT ACTUALLY READS
//   82704B68  cmplwi cr6, r11, 3      -- == E_PHYSICALREASON_SYMPATHETIC_CRASHING
//   82704B6C  bne    -> 82704BCC (li r3,0)
//   82704B70  lbz    r11, 5(r30) ; rlwinm 0,28,28   CGS_ASSERT( IsPhysical() )            .h:1205
//   82704B9C  lwz    r11, 0x40(r30) ; cmpwi -1      CGS_ASSERT( mSympCrashTarget.IsValid() ) .h:1206
//   82704BC4  li     r3, 1
//
// So it is the EXACT twin of IsExtremeSwerving (reason == 4) and IsNormalPhysical (reason == 5)
// twenty lines below, with one extra assert on the latched target at +0x40. Attested three ways:
// the immediate (`cmplwi 3`), the member offset (+0x39, matching this file's own static_assert),
// and all three baked assert strings read back out of .rdata --
// 0x820BA9C4 "IsAlive()", 0x820BA9B4 "IsPhysical()", 0x820BA9D0 "mSympCrashTarget.IsValid()",
// against the file string 0x820032A0 ".../BrnTrafficVehicle.h".
//
// ⭐⭐ WHY THIS MATTERED: this predicate is the FIRST test in GenerateDriverInputs' manoeuvre-NONE
// ladder (@0x82749584), so it decides every frame whether a physical car re-enters
// UpdateSympatheticCrashing. Reading meSympCrashState made it a LATCH -- nothing on any path
// clears that member (not the give-up arm, not StopVehicleBeingPhysical, not SetNotPhysical;
// only Vehicle::Construct seeds it) -- so a car that gave up re-entered the arm EVERY FRAME
// forever (measured: 629 consecutive frames for one car), and its SetTrafficNotCrashing re-posted
// an event every one of them. That is the "15,641 events in one drive" number: re-entry, not
// throughput.
// Reading miPhysicalReason makes the console's own three writes the state transitions they are:
//   UpdateExtremeSwerving / SafeRequestMakeVehiclePhysical  reason := 3  -> the arm ENGAGES
//   the give-up arm            (@0x8273D5EC)                reason := 5  -> falls through to
//                                                                          IsNormalPhysical ->
//                                                                          UpdateNormalPhysical ->
//                                                                          DriveTowardsTarget ->
//                                                                          ReturnPhysicalVehicleToTraffic
//   CrashVehicleForSympatheticCrashState (@0x8272BAC0)      reason := 0  -> the CRASHED early-send
// i.e. BOTH exits of the state machine already existed and both were unreachable.
// =================================================================================================
inline bool Vehicle::IsSympatheticallyCrashing() const
{
    // Same shape as IsExtremeSwerving below: `if (x == v) { asserts; return true; } return false;`
    // with the header's lines baked in (ARTIST 0x82704B50/0x82704B88/0x82704BB0).
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1202 /* ARTIST 0x82704B50 */);
    if (miPhysicalReason == 3)   // E_PHYSICALREASON_SYMPATHETIC_CRASHING
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1205 /* ARTIST 0x82704B88 */);
        CGS_ASSERT_AT(static_cast<u32>(mSympCrashTarget) != 0xFFFFFFFFu,
            "mSympCrashTarget.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1206 /* ARTIST 0x82704BB0 */);
        return true;
    }
    return false;
}

inline bool Vehicle::IsExtremeSwerving() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1222 /* ARTIST 0x82704C20 */);
    if (miPhysicalReason == 4)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1225 /* ARTIST 0x82704C58 */);
        return true;
    }
    return false;
}

inline void Vehicle::SetWantsToExtremeSwerve(bool lbWants)
{
    if (lbWants)
    {
        if (GetCurrentManoeuvre() != E_MANOEUVRE_NONE)
        {
            return;
        }
        miManoeuvre = E_MANOEUVRE_EXTREME_SWERVE;
    }
    else
    {
        if (GetCurrentManoeuvre() != E_MANOEUVRE_EXTREME_SWERVE)
        {
            return;
        }
        miManoeuvre = E_MANOEUVRE_NONE;
    }
}

inline bool Vehicle::IsRecoveringFromSlam() const
{
    if (muCrashTrafficType == 3)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1243 /* ARTIST 0x82704CC4 */);
        return true;
    }
    return false;
}

inline bool Vehicle::IsBeingChecked() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1258 /* ARTIST 0x82704D38 */);
    if (muCrashTrafficType == 1)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1261 /* ARTIST 0x82704D70 */);
        return true;
    }
    return false;
}

inline bool Vehicle::IsNormalPhysical() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1288 /* ARTIST 0x82704DE0 */);
    if (miPhysicalReason == 5)
    {
        CGS_ASSERT_AT(IsPhysical(),
            "IsPhysical()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1291 /* ARTIST 0x82704E18 */);
        return true;
    }
    return false;
}

// CopyEffectsFromCab (X360 @0x82704E50): a trailer mirrors its cab's effect
// state byte and brakelight counter so its lights stay in sync.
inline void Vehicle::CopyEffectsFromCab(const Vehicle* lpCab)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1419 /* ARTIST 0x82704E84 */);
    CGS_ASSERT_AT(IsOfTrailerSpecies(),
        "IsOfTrailerSpecies()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1420 /* ARTIST 0x82704EB0 */);
    CGS_ASSERT_AT(lpCab != 0,
        "lpCab", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1421 /* ARTIST 0x82704ED4 */);

    mxEffectState = lpCab->mxEffectState;
    miBrakelightState = lpCab->miBrakelightState;
}

inline void Vehicle::SetHornOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1483 /* ARTIST 0x82704F34 */);
    if (lbOn)
    {
        mxEffectState |= 0x01;
    }
    else
    {
        mxEffectState &= 0xFE;
    }
}

// DWARF BrnTrafficVehicle.h:1496 (ARTIST 0x8270FC10): any change clears the flash, the indicators and the horn.
inline void Vehicle::SetAlarmOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1498);
    if (IsAlarmOn() != lbOn)
    {
        if (lbOn)
        {
            mxEffectState |= 0x10;
            mfIndicatorTimeToFlash = 0.4f;   // 0x8200473C: units with this header hold no word for the named constant
            SetHeadlightsFlashed(false);
            SetLeftIndicatorOn(false);
            SetRightIndicatorOn(false);
            SetHornOn(false);
        }
        else
        {
            mxEffectState &= 0xEF;
            SetHeadlightsFlashed(false);
            SetLeftIndicatorOn(false);
            SetRightIndicatorOn(false);
            SetHornOn(false);
        }
    }
}

inline void Vehicle::SetLeftIndicatorOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1533 /* ARTIST 0x82704FBC */);
    if (lbOn)
    {
        mxEffectState |= 0x02;
    }
    else
    {
        mxEffectState &= 0xFD;
    }
}

inline void Vehicle::ToggleLeftIndicatorOn()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1548 /* ARTIST 0x8274F264 */);
    mxEffectState ^= 0x02;
}

inline void Vehicle::SetRightIndicatorOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1557 /* ARTIST 0x82705044 */);
    if (lbOn)
    {
        mxEffectState |= 0x04;
    }
    else
    {
        mxEffectState &= 0xFB;
    }
}

inline void Vehicle::ToggleRightIndicatorOn()
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1572 /* ARTIST 0x8274F2CC */);
    mxEffectState ^= 0x04;
}

inline void Vehicle::SetHeadlightsFlashed(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1581 /* ARTIST 0x827050CC */);
    if (lbOn)
    {
        mxEffectState |= 0x08;
    }
    else
    {
        mxEffectState &= 0xF7;
    }
}

// Brakelight state is a signed [-6,6] hysteresis counter.
inline void Vehicle::SetBrakelightsOn(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1597);
    if (lbOn)
    {
        miBrakelightState = static_cast<s8>(miBrakelightState + 1);
        if (miBrakelightState > 0)
        {
            miBrakelightState = 6;
        }
    }
    else
    {
        miBrakelightState = static_cast<s8>(miBrakelightState - 1);
        if (miBrakelightState < 0)
        {
            miBrakelightState = -6;
        }
    }
}

inline void Vehicle::SetIndicatingLeft(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1654 /* ARTIST 0x8270FCF8 */);
    CGS_ASSERT_AT(!IsIndicatingRight() || lbOn == false,
        "!IsIndicatingRight() || lbOn == false", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1655);
    if (IsIndicatingLeft() != lbOn)
    {
        if (lbOn)
        {
            mfIndicatorTimeToFlash = 0.2f;
            mxEffectState |= 0x20;
            SetLeftIndicatorOn(true);
        }
        else
        {
            mxEffectState &= 0xDF;
            SetLeftIndicatorOn(false);
        }
    }
}

inline void Vehicle::SetIndicatingRight(bool lbOn)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1684 /* ARTIST 0x8270FE28 */);
    CGS_ASSERT_AT(!IsIndicatingLeft() || lbOn == false,
        "!IsIndicatingLeft() || lbOn == false", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1685);
    if (IsIndicatingRight() != lbOn)
    {
        if (lbOn)
        {
            mfIndicatorTimeToFlash = 0.2f;
            mxEffectState |= 0x40;
            SetRightIndicatorOn(true);
        }
        else
        {
            mxEffectState &= 0xBF;
            SetRightIndicatorOn(false);
        }
    }
}

//   bit0 = horn, bit1 = left-indicator, bit2 = right-indicator, bit3 = headlights-flashed,
//   bit4 = alarm, bit5 = indicating-left, bit6 = indicating-right, bit7 = flashing-headlights
inline bool Vehicle::IsHornOn() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1715 /* ARTIST 0x8270514C */);
    return (mxEffectState & 0x01) != 0;
}

// ARTIST reuses these checked effect predicates in the traffic replay snapshot.
inline bool Vehicle::IsAlarmOn() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1722);
    return ((mxEffectState >> 4) & 1) != 0;
}

inline bool Vehicle::IsLeftIndicatorOn() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1729);
    return ((mxEffectState >> 1) & 1) != 0;
}

inline bool Vehicle::IsRightIndicatorOn() const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1736);
    return ((mxEffectState >> 2) & 1) != 0;
}

inline bool Vehicle::AreHeadlightsFlashed() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1743 /* ARTIST 0x8274F334 */);
    return ((mxEffectState >> 3) & 1) != 0;
}

inline bool Vehicle::AreBrakelightsOn() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1750 /* ARTIST 0x827052CC */);
    return miBrakelightState > 0;
}

inline bool Vehicle::IsFlashingHeadlights() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1757 /* ARTIST 0x8274F394 */);
    return ((mxEffectState >> 7) & 1) != 0;
}

inline bool Vehicle::IsIndicatingLeft() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1764 /* ARTIST 0x82705344 */);
    return ((mxEffectState >> 5) & 1) != 0;
}

inline bool Vehicle::IsIndicatingRight() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1771 /* ARTIST 0x827053A4 */);
    return ((mxEffectState >> 6) & 1) != 0;
}

inline void Vehicle::SetSympatheticCrashTarget(CgsSceneManager::EntityId lEntityId)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1779 /* ARTIST 0x8270540C */);
    CGS_ASSERT_AT(static_cast<u32>(lEntityId) != 0xFFFFFFFF,
        "lEntityId.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1780 /* ARTIST 0x82705430 */);
    mSympCrashTarget = lEntityId;
}

inline CgsSceneManager::EntityId Vehicle::GetSympatheticCrashTarget() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1788 /* ARTIST 0x82705484 */);
    CGS_ASSERT_AT(static_cast<u32>(mSympCrashTarget) != 0xFFFFFFFF,
        "mSympCrashTarget.IsValid()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1789 /* ARTIST 0x827054AC */);

    return mSympCrashTarget;
}

// BrnTrafficVehicle.h:1798 / :1800. Inlined in CrashVehicleForSympatheticCrashState (ARTIST 0x8272BA84..0x8272BAC0); the
// out-of-line copy 0x827054D8 serves the other callers.
inline void Vehicle::SetPhysicalReason(PhysicalReason leReason)
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1798);
    miPhysicalReason = static_cast<s8>(leReason);
}

// BrnTrafficVehicle.h:1806 and :860 .. :862, inlined in TrafficEntityModule::GenerateDriverInputs (0x8274937C, 0x827497BC).
inline s32 Vehicle::GetPhysicalReason() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1806 /* ARTIST 0x8270556C */);
    return miPhysicalReason;
}

// Warmth is a u8 [0,255]; the asm returns the byte times 1/255 (0.0039215689f).
inline f32 Vehicle::GetHeadlightWarmth() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1814 /* ARTIST 0x827055CC */);
    return muHeadlightWarmth * (1.0f / 255.0f);
}

inline f32 Vehicle::GetIndicatorBulbWarmth() const
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1822 /* ARTIST 0x82705644 */);
    return muIndicatorBulbWarmth * (1.0f / 255.0f);
}

// DWARF BrnTrafficVehicle.h:510 / :1373..:1378 (locals lLocalPos, lWorldPos): At * the cab pivot + Pos. One ARTIST copy, 0x8270F9B8,
// beside the traffic module's own header inlines; UpdateTrailers_MoveToCab keeps the cab's rows in registers across the call.
inline Vector3 Vehicle::CalcTowBarPos(Matrix44Affine::InParam lTransform, const VehicleTypeRuntime* lpVehicleTypeRuntime) const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1373);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1374);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_BRNTRAFFICVEHICLE_FILE, 1375);

    const Vector3 lLocalPos = lTransform.At() * lpVehicleTypeRuntime->GetCabPivotDistance();
    const Vector3 lWorldPos = lTransform.Pos() + lLocalPos;
    return lWorldPos;
}

}

#undef CGS_ARTIST_BRNTRAFFICVEHICLE_FILE

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNTRAFFICVEHICLE_H_BODY "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"

namespace BrnTraffic
{
// Front-axle position bridge (X360 @0x82753428): one vmaddfp pushing the articulation point
// forward along At() by (forward axle offset - trailer pivot), after a per-row NaN check.
inline Vector3 Vehicle::CalcFrontAxlePos(Matrix44Affine::InParam lTransform,
                                  Vector3 lArticulationPoint,
                                  const VehicleTypeRuntime* lpVehicleTypeRuntime) const
{
    CGS_ASSERT_AT(IsAlive(), "IsAlive()", CGS_BRNTRAFFICVEHICLE_H_BODY, 1398);
    CGS_ASSERT_AT(lpVehicleTypeRuntime != 0, "lpVehicleTypeRuntime", CGS_BRNTRAFFICVEHICLE_H_BODY, 1399);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_BRNTRAFFICVEHICLE_H_BODY, 1400);

    const f32 lfReach = lpVehicleTypeRuntime->GetForwardAxleOffset()
                        - lpVehicleTypeRuntime->GetTrailerPivotDistance();
    return lArticulationPoint + lTransform.At() * lfReach;
}
}

#undef CGS_BRNTRAFFICVEHICLE_H_BODY

#ifndef CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE
#define CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnTraffic {
// DWARF BrnTrafficVehicle.h:1440, ARTIST 0x82757768: rebuild the transform from the two axles.
inline void Vehicle::UpdateMatrix(const VehicleAxles* lpAxles,
                           Matrix44Affine& lOutMatrix,
                           const VehicleTypeRuntime* lpVehicleTypeRuntime,
                           Vector3 lOldUp)
{
    Vector3 lAt;
    Vector3 lUp;
    Vector3 lRight;
    Vector3 lPos;

    CGS_ASSERT_AT(lpAxles != 0, "lpAxles", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1447);
    CGS_ASSERT_AT(rw::math::vpu::IsValid(lOldUp), "IsValid(lOldUp)", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1448);

    const Vector3& lFrontAxlePos = lpAxles->mFrontAxle.mPosAndWheelRadius.GetVector3();
    const Vector3& lBackAxlePos = lpAxles->mBackAxle.mPosAndWheelRadius.GetVector3();
    lAt = lFrontAxlePos - lBackAxlePos;
    CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lAt),
                         "Bad AT vector in traffic. Vehicle type = " << muVehicleType << ", front axle = " << lFrontAxlePos
                             << ", back axle = " << lBackAxlePos,
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1454);

    lAt = rw::math::vpu::Normalize(lAt);
    const Vector3 lFrontAxleDiff = lAt * lpVehicleTypeRuntime->GetForwardAxleOffset();
    lPos = lFrontAxlePos - lFrontAxleDiff;

    lUp = rw::math::vpu::Normalize(lpAxles->mFrontAxle.GetUp() + lpAxles->mBackAxle.GetUp()
                                   + lOldUp * KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR);
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lUp),
                         "Invalid UP calculating traffic matrix: " << lUp << " (front axle UP = " << lpAxles->mFrontAxle.GetUp()
                             << ", rear axle UP = " << lpAxles->mBackAxle.GetUp() << " )",
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1461);

    lRight = rw::math::vpu::Normalize(rw::math::vpu::Cross(lUp, lAt));
    lUp = rw::math::vpu::Normalize(rw::math::vpu::Cross(lAt, lRight));
    lOutMatrix.Set(lRight, lUp, lAt, lPos);
    CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(lOutMatrix), "Invalid traffic vehicle transform: " << lOutMatrix,
                         CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1470);

    mLinearVelocity = lAt * GetSpeed();
}
}


namespace BrnTraffic {
// SetFlashingHeadlights (X360 @0x827536D0). The asm inlines
// CgsNumeric::Random::RandomUInt() (muSeed >> 32, then muSeed = muSeed * 0x5851F42D4C957F2D
// + 1 @0x827537D0..E4) and the unsigned %3 reduction (mulhwu 0xAAAAAAAB @0x827537E8). The
// IsAlive assert inside the inlined IsFlashingHeadlights() is baked at header line 0x6DD.
inline void Vehicle::SetFlashingHeadlights(bool lbOn, CgsNumeric::Random* lpRand)
{
    CGS_ASSERT_AT(IsAlive(),
        "IsAlive()", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1622 /* ARTIST 0x8275370C */);
    CGS_ASSERT_AT(lpRand != 0,
        "lpRand", CGS_ARTIST_BRNTRAFFICVEHICLE_H_FILE, 1623 /* ARTIST 0x82753730 */);

    if (IsFlashingHeadlights() != lbOn)
    {
        if (lbOn)
        {
            mfHeadlightTimeToFlash = 0.0f;
            mxEffectState |= 0x80;
            muHeadlightFlashState = 0;
            muHeadlightFlashPattern = static_cast<u8>(lpRand->RandomUInt() % 3);
            SetHeadlightsFlashed(false);
        }
        else
        {
            mxEffectState &= 0x7F;
            SetHeadlightsFlashed(false);
        }
    }
}
}
