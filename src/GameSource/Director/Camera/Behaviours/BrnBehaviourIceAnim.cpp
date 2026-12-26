#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"            // CgsDev::Assert (BeginAssert/FireAssert/EndAssert)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"        // CgsGraphics::Camera (IsLookingAtTarget)
#include "vendor/renderware/collision/Frustum.hpp"            // rw::collision::Frustum::IsBoxInFrustum
#include "rw/math/vpu/matrix44affine_operation.h"             // rw::math::vpu::SLerp (X360 0x82216858), the heading blend
#include "GameSource/Director/Camera/Utils/CameraUtils.h"     // Camera::Utils::CreateLookAt (the real home)
#include "SDKs/Packages/ICE/ICECameraSpaceHandler.hpp"        // ICE::CameraSpaceHandler (the real home)
#include "SDKs/Packages/ICE/ICEAuthor.hpp"                    // ICE::ICEAuthor::FindEditedTakeFromGuid --
                                                              //   THE home (2026-07-31). The header's own
                                                              //   `class ICEAuthor` slice is retired; the
                                                              //   real one is a `struct`, which mangles
                                                              //   differently, so this include is what makes
                                                              //   the two calls below link.
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"
                                                              // BrnDirector::Camera::VehicleInfo -- the
                                                              //   real pointee of what VehicleRef::Get
                                                              //   hands back (its mRaceCarState.mTransform
                                                              //   IS the +0x1F0 the two heading-space
                                                              //   helpers below form on the console).
#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h"
                                                              // BrnDirector::DebugPrinter -- THE home
                                                              //   (2026-08-01). Same story as ICEAuthor
                                                              //   above: this file's own DebugPrinter slice
                                                              //   declared ActualPrint as a STATIC 3-arg
                                                              //   function, which is a different mangled
                                                              //   symbol from the real non-static 2-arg
                                                              //   member. See the RETIRED note below.

// ============================================================================
// GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.cpp
//
// The seven free-function bodies of BrnDirector::Camera::BehaviourIceAnim
// (Construct, Prepare, Update, SetParameters, ChangeMovie, SetupTweaker, GetName)
// plus the class TU (the ctor, GetCollisionPolicy, GetTimeRemaining, HasFinishedOrFailed)
// -- one class spanning the two ledger entries, kept together in this .cpp.
//
// Reconstructed behaviour-faithful: members are reached BY NAME and helpers are called by
// their reconstructed names. The reference-space rows and look/eye transforms are copied
// as the named transform/vector assignments they perform.
// ============================================================================

// ----------------------------------------------------------------------------
// FLAG: minimal slices of the remaining Update-only helpers that have no reconstructed
//   home yet. Each is declared with exactly the named operation the Update body invokes,
//   accessed BY NAME; bodies land with the helpers' own Camera TUs (the per-TU `cl /c`
//   gate does not link). Replace with their real homes when those TUs are reconstructed.
// ----------------------------------------------------------------------------
// ============================================================================
// RETIRED (2026-07-31) -- the `BrnDirector::Camera::IceAnimCameraOps` namespace.
//
// Ten bodyless free functions used to sit here as a NAMING DEVICE for camera writes the
// original compiler inlined into Update. Every one of them was real code, but the naming
// was wrong in ways that mattered, so all ten are gone and each write now goes through the
// API that actually owns it:
//
//   CopyTransformFrom      -> `mLastCamera = lrCamera;`  (Camera::operator= -- a
//                             WHOLE-camera memberwise copy, not a transform copy)
//   SetEyeSpaceRows        -> CollisionPolicyAttachedToVehicle::SetVehicleRef.  It never
//                             touched a Camera: the four-word copy lands at behaviour +0x480
//                             == the attached-to-car POLICY's +0x220 (policy base +0x260).
//   SetMotionBlurAmount  \
//   EnableMotionBlur     /  -> ONE call, `Camera::RequestMotionBlur(amount, 1.0f)` -- the two
//                             ops are the two halves of that one operation (amount at
//                             mEffects +0x44, blend 1.0f at +0x48, both enables at +0x4C/+0x4D).
//   SetDepthOfField        -> `lrCamera.GetDepthOfField().SetParams(...)` directly on the
//                             SHARED camera (there is no local DepthOfField and no copy), with
//                             the blurriness lane taken from mLastCamera's own band.
//   SetFOV / GetFOV        -> `lrCamera.SetFOV(mLastCamera.GetFOV())` (the getter was a
//                             single inlined field load).
//   RunLooker              -> Looker::Parameters::Construct on a stack block, 11
//                             named overrides, then Utils::Looker::Update.
//   RunShake               -> Utils::CameraShake::Update over the camera's own
//                             transform, with a stack CameraShake::Parameters.
//   RequestSeeThrough      -> `SetCantSwitchToMeNow(lrCamera, 16)`. Nothing "see-through" is
//                             written: the two stores are the validity-account bit 16 at
//                             camera +0x138 plus `mbCanSwitchToMeNow = false`, which is
//                             exactly Behaviour::SetCantSwitchToMeNow's body. This is that
//                             method's first attested call site.
//
// The set also MISSED a real write, restored below: the orientation-only copy of
// mLastCamera's transform rows 0..2 into the shared camera, immediately before the
// depth-of-field call in the look-space-11 arm. (Row 3, the position, is deliberately not
// copied -- that is what the console does.)
// ============================================================================

namespace BrnDirector
{
namespace Camera
{

    // ------------------------------------------------------------------------
    // IsLookingAtTarget -- true when the produced camera's frustum still contains
    // the target's oriented bounding box.
    //
    // ⚠️ THE PARAMETER NAMES ARE MISLEADING and are corrected here. They were inherited from
    // a retired fork that read the pair as "eye target / look target"; the attested accesses
    // say otherwise.
    // The second argument is read at +0x00/+0x10/+0x20/+0x30 -- four rows, i.e. a
    // Matrix44Affine -- and the third at +0x00/+0x10 only, i.e. an {min,max} box. They are the
    // TARGET's world transform and the TARGET's local bounds. The caller passes the shared
    // info's mPlayerInfo.mRaceCarState.mTransform (info +0x250) and mPlayerInfo.mAABB (info
    // +0x500), which independently confirms both types.
    // ⭐ NOW PROPERLY TYPED (2026-08-01): BehaviourSharedInfo::GetEyeTarget/GetLookTarget
    // return the real sub-objects of the embedded mPlayerInfo, so the untyped `const void*`
    // pair the retired fork forced is gone.
    // DECLARATION-ONLY; body below.
    bool IsLookingAtTarget(const Camera& lrCamera,
                           const rw::math::vpu::Matrix44Affine& lrTargetTransform,
                           const AABBox& lrTargetBounds);

    // ------------------------------------------------------------------------
    // IsLookingAtTarget -- BODIED 2026-08-01. The attested sequence is:
    //   CopyToCgsCamera(camera, &lCgsCamera)
    //   CgsGraphics::Camera::GetFrustumPerspective(&lCgsCamera, &lFrustum, false)
    //   load the scale constant K and splat it across all four lanes
    //   read lrTargetBounds.mMin (+0x00) and lrTargetBounds.mMax (+0x10)
    //   read transform.xAxis / .yAxis / .zAxis / .wAxis (+0x00 / +0x10 / +0x20 / +0x30)
    //   lHi = max * K ; lLo = min * K   (whole 4-lane multiply, w lane included)
    //   eight corners = wAxis + xAxis*sel.x + yAxis*sel.y + zAxis*sel.z
    //   rw::collision::Frustum::IsBoxInFrustum(&lFrustum, laCorners)
    //   return (result != 0)
    //
    // ⭐ K == 0x3F400000 == 0.75f. This value had ONE witness and a prior wave flagged it
    // "get a second before shipping" -- correctly, because the reader that produced it had
    // silently drifted (its own sanity check fails today). Recalibrated this wave: the constant
    // mapping was off by 1594 bytes; the new calibration is agreed by NINE independent function
    // prologues and reproduces two known 1.0f / 0.0f constants plus five constants this
    // subsystem had already derived by other means. 0.75f confirmed.
    // The box is therefore SHRUNK to three quarters before the test -- the target has to be
    // comfortably inside the frustum, not merely clipping its edge.
    //
    // ⚠️ TRANSCRIPTION TRAP: the fused multiply-add in the corner loop is printed by the
    // disassembler in raw field order, not operand order. Read literally it says
    // "row0 * position + splat(x)", which is nonsense; the real operation is
    // xAxis*splat(sel.x) + wAxis. That misreading is what makes this function look
    // unrecoverable.
    // ------------------------------------------------------------------------
    bool IsLookingAtTarget(const Camera& lrCamera,
                           const rw::math::vpu::Matrix44Affine& lrTargetTransform,
                           const AABBox& lrTargetBounds)
    {
        // DWARF Camera.h:256..:265 (sfBoxScale, laCorners); the corner order is ARTIST's (0x82233318..0x82233350).
        CgsGraphics::Camera lCgsCamera;
        lrCamera.CopyToCgsCamera(&lCgsCamera);

        rw::collision::Frustum lFrustum;
        lCgsCamera.GetFrustumPerspective(lFrustum, false);

        static f32 sfBoxScale = 0.75f;   // 0x82CDAD44
        const AABBox lAABB(lrTargetBounds.mMin * sfBoxScale, lrTargetBounds.mMax * sfBoxScale);
        const rw::math::vpu::Matrix44Affine lTransform = lrTargetTransform;

        rw::math::vpu::Vector3 laCorners[8];
        laCorners[0] = lTransform.wAxis + lTransform.xAxis * lAABB.mMax.X() + lTransform.yAxis * lAABB.mMax.Y() + lTransform.zAxis * lAABB.mMax.Z();
        laCorners[1] = lTransform.wAxis + lTransform.xAxis * lAABB.mMax.X() + lTransform.yAxis * lAABB.mMax.Y() + lTransform.zAxis * lAABB.mMin.Z();
        laCorners[2] = lTransform.wAxis + lTransform.xAxis * lAABB.mMax.X() + lTransform.yAxis * lAABB.mMin.Y() + lTransform.zAxis * lAABB.mMax.Z();
        laCorners[3] = lTransform.wAxis + lTransform.xAxis * lAABB.mMin.X() + lTransform.yAxis * lAABB.mMax.Y() + lTransform.zAxis * lAABB.mMax.Z();
        laCorners[4] = lTransform.wAxis + lTransform.xAxis * lAABB.mMin.X() + lTransform.yAxis * lAABB.mMin.Y() + lTransform.zAxis * lAABB.mMax.Z();
        laCorners[5] = lTransform.wAxis + lTransform.xAxis * lAABB.mMin.X() + lTransform.yAxis * lAABB.mMax.Y() + lTransform.zAxis * lAABB.mMin.Z();
        laCorners[6] = lTransform.wAxis + lTransform.xAxis * lAABB.mMax.X() + lTransform.yAxis * lAABB.mMin.Y() + lTransform.zAxis * lAABB.mMin.Z();
        laCorners[7] = lTransform.wAxis + lTransform.xAxis * lAABB.mMin.X() + lTransform.yAxis * lAABB.mMin.Y() + lTransform.zAxis * lAABB.mMin.Z();

        // 0x82233354: the member IsBoxInFrustum 0x82BA7FA0 on the six planes .
        return lFrustum.IsBoxInFrustum(laCorners) != 0;
    }

} // namespace Camera

// ============================================================================
// RETIRED (2026-08-01): the private
//     struct DebugPrinter { static void ActualPrint(void* lpSink, const char*, s32); };
// slice that used to sit here is GONE, and the two Update call sites now go through the real
// home (DirectorModule/BrnDirectorModuleDebugPrinter.h, included above).
//
// ⚠️ IT WAS AN ARITY + STATICNESS FORK, the species that only ever surfaces as LNK2019.
// The real one is a NON-static, PRIVATE member `void DebugPrinter::ActualPrint(const
// char*, CgsDev::RGBA)`; the implicit first argument at those two call sites is the printer
// itself, not an explicit parameter. Spelling it `static ActualPrint(void*, const char*, s32)` minted a
// completely different mangled symbol that no TU in the tree could ever define -- it would
// have stayed unresolved for ever while looking, in the source, like a call that just needed
// its home mounted. The faithful spelling is the PUBLIC forwarder
// `DebugPrinter::Print(text, colour)`, which the console inlines to exactly that direct
// ActualPrint call (the forwarder is now bodied in the home header for that reason).
// ============================================================================

} // namespace BrnDirector

namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// File-scope constants.
// ----------------------------------------------------------------------------
// The heading-space-to-look SLerp blend amount: 0.2 a frame. The console's is the class-static
// `const VecFloat BehaviourIceAnim::KF_HEADING_SPACE_2_SLERP_AMOUNT` (DWARF BrnBehaviourIceAnim.h:181, defined at
// BrnBehaviourIceAnim.cpp:21) -- the .bss splat unk_82FAA6F0, which its CRT dynamic initializer 0x82C49580 fills from
// flt_82004744 (0x3E4CCCCD): lfs, stfs, lvlx, vspltw 0, stvx128. Update loads it into v127 at 0x82247334 and passes it
// as SLerp's v1 at 0x82247340; SLerp reads its lanes as the one scalar amount.
const ::VecFloat BehaviourIceAnim::KF_HEADING_SPACE_2_SLERP_AMOUNT(0.2f);

// The BYSTANDER look space's Looker block (Update 0x82247714..0x82247760): the tracking / distance-from-target
// tolerance and the screen-offset scale (f31 = flt_82004014 == 0x3DCCCCCD), the FOV velocity band
// (flt_820054CC == 20.0, flt_8200544C == 130.0), the distance-from-ideal tolerance (flt_8200426C == 5.0) and the
// subject size (flt_82001DA0 == 0.5).

// The source path string the asserts report.
static const char* const KPC_SOURCE_FILE =
    "..\\..\\..\\GameSource\\Director/Camera/Behaviours/BrnBehaviourIceAnim.cpp";

// ============================================================================
// Construct
// ----------------------------------------------------------------------------
// Reset every owned field to its empty/default state, then construct the embedded camera
// and the attached-to-car collision policy. Mirrors the zero/seed sweep.
// ============================================================================
void BehaviourIceAnim::Construct()
{
    // ARTIST 0x82256100 (392 B) stores in this order: the inlined Behaviour::Construct (+4 / +8..+0xC /
    // +0x10, 0x82256130..0x82256150), the three anchor references (0x82256154..0x82256188), the
    // controller's playback reset (0x82256190..0x822561A0), the looker's Construct
    // (0x822561A4..0x822561C8), THEN `bl Camera::Construct` on mLastCamera (0x822561CC), the free
    // visibility policy's Construct (0x822561F0..0x8225625C), `bl CollisionPolicyAttachedToVehicle::
    // Construct` (0x82256260) and the two policy flags, the four behaviour-mode flags last. Nothing
    // stores miAnimGuid (+0xE20) or mpSourceShot (+0xE24) here: SetParameters owns them.
    Behaviour::Construct();

    // ------------------------------------------------------------------------
    // THE THREE ANCHOR VEHICLE REFERENCES (their absence is why every ICE-anim camera produced
    // nothing; RESTORED 2026-08-01). Update opens with `IsValid(mPrimaryVehicleRef)` /
    // `IsValid(mSecondaryVehicleRef)` and fails out on either; VehicleRef::IsValid tests mbSet first.
    // DWARF BrnBehaviourIceAnim.cpp lists the three calls the console inlines here:
    // VehicleRef::SetToPlayer, VehicleRef::SetToRaceCarNearestPlayer, VehicleRef::SetToPlayer
    // (BrnVehicleRef.h:76 / :87). Each reference is Construct (mbSet = 0) then its Set* (mbSet = 1):
    //     mPrimaryVehicleRef    0 then 1 -> +0xDFC ; 0 -> +0xDF0 ; 0 -> +0xDF8 ; -1 -> +0xDF4
    //     mSecondaryVehicleRef  0 then 1 -> +0xE0C ; 2 -> +0xE00 ; -1 -> +0xE04 ; 1 -> +0xE08
    //     mBystanderRef         0 then 1 -> +0xE1C ; 0 -> +0xE10 ; 0 -> +0xE18 ; -1 -> +0xE14
    // i.e. the EYE and BYSTANDER anchors are the player's car and the LOOK-AT anchor is the nearest
    // race car at rank 1 (E_RACE_CAR_NEAREST_PLAYER, ordinal 1).
    // ------------------------------------------------------------------------
    mPrimaryVehicleRef.Construct();
    mPrimaryVehicleRef.SetToPlayer();

    mSecondaryVehicleRef.Construct();
    mSecondaryVehicleRef.SetToRaceCarNearestPlayer(1u);

    mBystanderRef.Construct();
    mBystanderRef.SetToPlayer();

    // --- the embedded controller's playback reset ---
    // The console re-bases onto the controller (+0x680) and stores 0.0f -> +0x760
    // (mfPlaybackTimer) + 0 -> the four playback flags. The previous slice mis-homed this as
    // a fabricated behaviour-level "reset block" at +0xDE0; see ResetPlayback's banner.
    mKeyAnimController.ResetPlayback();

    // --- the embedded camera shake (+0x650): CameraShake::Construct inlined, the four 0.0f wobble
    // stores at 0x822561A4..0x822561B0 (DWARF member mShake, BrnBehaviourIceAnim.h:165). ---
    mShake.Construct();

    // --- the embedded looker (+0x660): its whole Construct, inlined by the console (0.0 slerp,
    // 0.2 assessment time, first-frame / assessing / constructed latches set, force-zoom clear).
    mLooker.Construct();

    // --- the produced camera (a call: 0x82255E68) ---
    mLastCamera.Construct();

    // --- the free visibility policy: its WHOLE Construct, inlined by the console ---
    // 0x822561F0..0x8225625C writes the base latch (+0x04), the geometry predictor
    // (+0x80/+0x90/+0xE4), the vehicle predictor (+0x70), the visibility test (+0xF0..+0x1A2), the
    // volume box (+0x1B0), the ground constraint (+0x1C0/+0x210), the two timeouts (+0x234 = 1.5 /
    // +0x238 = 0.5), mbCanFail = 1 (+0x08), the velocity (+0x220), mbFirstFrame = 1 (+0x09),
    // mbTargetSet = 0 (+0x0A) and mbUseGroundConstraint = 0 (+0x23C): store for store the set
    // BehaviourGyroCam::Construct inlines.
    mCollisionPolicy.Construct();

    // --- the attached-to-car collision policy (a call: 0x82224890) and its two flags ---
    mAttachedToCarCollisionPolicy.Construct(0);
    mAttachedToCarCollisionPolicy.SetTestAgainstWorldOnly(true);  // 0x82256264: this+0x4AC
    mAttachedToCarCollisionPolicy.SetUseFrustrumResolver(true);    // 0x82256268: this+0x4AD

    // --- the four behaviour-mode flags (+0xE28..+0xE2B, 0x8225626C..0x82256278) ---
    mbUseCollisionPolicy = false;
    mbUseAttachedToCarCollisionPolicy = false;
    mbForceHeadingSpaceToBeLooseHeadingSpace = false;
    mbForceMotionBlurEverything = false;
}

// ============================================================================
// SetParameters
// ----------------------------------------------------------------------------
// Assert the shot reference is non-null and carries the iceanim class key, RESOLVE it into
// a live attribute instance, read the take guid out of that instance's layout block, and
// store the reference + guid.
//
// ⭐ THE DECODE, WHICH WAS WRONG UNTIL 2026-08-01. lpParameters is one element of a
// shotgroup's ShotList -- a raw 24-byte Attrib::RefSpec {mClassKey, mCollectionKey,
// mpCollectionPtr}. It is NOT an already-constructed Attrib::Instance, so the take guid is
// not reachable off it directly. The console makes that explicit:
//
//     construct a STACK Attrib::Gen::iceanim over the RefSpec, owner 0   ; resolve the ref
//     read the temporary's +0x4 (mpAttributeData), then that block's +0xC ; the take guid
//     store mpSourceShot = lpParameters                                  ; behaviour +0xE24
//     store miAnimGuid   = that guid                                     ; behaviour +0xE20
//     destroy the temporary iceanim                                      ; drops the handle's ref
//
// i.e. the guid is at the RESOLVED LAYOUT block +0xC, reached through a temporary instance
// built over the ref -- never at RefSpec+0xC and never at RefSpec+4. The previous
// reconstruction called GetAnimGuid() straight on the parameter, which took RefSpec+4 (the
// high half of mCollectionKey) for mpAttributeData and dereferenced it: a garbage take guid
// -- a camera behaviour that links and boots and plays nothing. The class-key assert below
// did NOT catch it: a RefSpec's class key IS its leading qword, so the check passed for the
// wrong reason.
//
// The temporary is a real ref-counted handle and is destroyed at the end of the statement,
// exactly as the console destroys its stack copy. It is deliberately NOT cached: mpSourceShot
// keeps the REFERENCE (whose lifetime is the shot group's), and Prepare/ChangeMovie re-resolve
// from miAnimGuid.
// ============================================================================
void BehaviourIceAnim::SetParameters(ShotReference* lpParameters)
{
    if (!lpParameters)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpParameters != NULL", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 325));
        CgsDev::Assert::EndAssert();
    }

    // The class-key test compares the reference's STORED class key (its leading 8-byte tag,
    // read from the RefSpec's +0x0) against the generated iceanim class key.
    if (static_cast<s64>(lpParameters->GetClassKey()) != Attrib::Gen::iceanim::ClassKey())
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "lpParameters->GetClassKey()==Attrib::Gen::iceanim::ClassKey()", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 326));
        CgsDev::Assert::EndAssert();
    }

    // Resolve the reference into a live iceanim instance and read the guid off its layout
    // block. The instance is a scoped temporary, as on the console.
    const Attrib::Gen::iceanim lShot(*lpParameters, 0);

    miAnimGuid   = lShot.GetAnimGuid();   // ARTIST loads the guid before the mpSourceShot store (0x8220F654)
    mpSourceShot = lpParameters;
}

// ============================================================================
// ChangeMovie
// ----------------------------------------------------------------------------
// Re-take the parameters, reset the per-take camera/collision state, re-prepare the
// controller, then resolve the take data (editor-edited take first, then the ICE list by
// guid) and bind it.
// ============================================================================
void BehaviourIceAnim::ChangeMovie(ShotReference* lpParameters,
                                   const DirectorResourceManager& lrResourceManager)
{
    SetParameters(lpParameters);

    // ⭐ Reset the embedded controller's playback state for the NEW take (the console
    // re-bases onto the controller at +0x680, then stores 0.0f -> controller +0x760
    // mfPlaybackTimer and 0 -> the four playback flags). It does NOT touch the behaviour-mode
    // flags at +0xE28..+0xE2B. THIS REWIND IS THE GAME-INTRO REVEAL (2026-08-05): the
    // previous slice zeroed a fabricated behaviour-level block instead, so a take changed
    // after the long-held 40 s intro shot inherited a saturated timer, clamped to the new
    // length on its first Update, and reported HasFinished() immediately -- the authored
    // junkyard reveal collapsed to one frozen top-down frame.
    mKeyAnimController.ResetPlayback();

    if (!mKeyAnimController.Prepare(lrResourceManager, miAnimGuid))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mKeyAnimController.Prepare(lResourceManager, miAnimGuid)", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 347));
        CgsDev::Assert::EndAssert();
    }

    // Editor-edited take first, then the on-disk ICE list keyed by guid.
    // DirectorResourceManager::GetKeyAnimFromGuid (DWARF BrnDirectorResourceManager.h:264, ARTIST 0x821F69A8) is that
    // pair of lookups; the unity expands it here and holds the guid in one register (0x8220F6E8).
    const ICE::ICETakeData* lpTakeData = lrResourceManager.GetKeyAnimFromGuid(miAnimGuid);

    if (!lpTakeData)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpTakeData != NULL", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 351));
        CgsDev::Assert::EndAssert();
    }

    // The behaviour is named after the take (ICETakeData::GetName, +0xC): the base's +0x10 slot, as
    // BehaviourFailsafe::Prepare's 0x8220F574 and this class's Prepare (0x821FACD4) store it.
    SetDebugParametersName(lpTakeData->GetName());
}

// ============================================================================
// GetName
// ============================================================================
const char* BehaviourIceAnim::GetName() const
{
    return "BehaviourIceAnim";
}

// ============================================================================
// SetupTweaker
// ----------------------------------------------------------------------------
// Tail-call into the camera-utils tweaker's Construct on the supplied tweaker.
// ============================================================================
void BehaviourIceAnim::SetupTweaker(Utils::Tweaker& lrTweaker)
{
    // The console calls Tweaker::Construct with the tweaker as its only argument; the
    // canonical home (Utils/BrnCameraTweaker.h) declares it as a MEMBER, so that
    // one-argument call IS this member call on lrTweaker.
    lrTweaker.Construct();
}

// ============================================================================
// Prepare
// ----------------------------------------------------------------------------
// Assert the shared-info resource manager is present, prepare the controller for the
// current guid, resolve the take data (edited-first, then by guid), bind it, and clear the
// produced-camera flag. Always returns true.
// ============================================================================
bool BehaviourIceAnim::Prepare(const BehaviourSharedPrepareReleaseInfo& lrInfo)
{
    if (!lrInfo.mpDirectorResourceManager)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lSharedInfo.mpDirectorResourceManager", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 80));
        CgsDev::Assert::EndAssert();
    }

    if (!mKeyAnimController.Prepare(*lrInfo.mpDirectorResourceManager, miAnimGuid))
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "mKeyAnimController.Prepare(*lSharedInfo.mpDirectorResourceManager, miAnimGuid)",
            CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 81));
        CgsDev::Assert::EndAssert();
    }

    const ICE::ICETakeData* lpTakeData =                                                      // DWARF :84
        lrInfo.mpDirectorResourceManager->GetKeyAnimFromGuid(miAnimGuid);   // 0x821FAC78..0x821FACA0 inlines 0x821F69A8

    if (!lpTakeData)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpTakeData != NULL", CGS_ASSERT_LOCATION(KPC_SOURCE_FILE, 85));
        CgsDev::Assert::EndAssert();
    }

    // DWARF's call list for this function: Behaviour::SetNotPrepared, Behaviour::SetDebugParametersName; the name is
    // the take's (ICETakeData::GetName, +0xC), as BehaviourFailsafe::Prepare 0x8220F55C does.
    SetDebugParametersName(lpTakeData->GetName());
    SetNotPrepared();
    return true;
}

// ============================================================================
// Update
// ----------------------------------------------------------------------------
// Advance the take and produce the camera. Control flow:
//   1. If either anchor ref is invalid -> raise "give up following" flags and bail.
//   2. (Optionally) re-prepare the controller, then raise the "follow" flag.
//   3. Build the heading-space look-at, SLerp it against the take's heading space.
//   4. Run the controller (its vtable Update) to evaluate the take into the camera.
//   5. Seed the produced camera once; pick the eye space (heading / look-at vehicle);
//      pick the look space; set the motion-blur amount + enable.
//   6. When the look space is the dedicated "11" space, drive depth-of-field, FOV, the
//      looker and the camera shake.
//   7. Gate the see-through collision flag, mark "can't switch from me now" until finished,
//      and print the visibility result.
// ============================================================================
bool BehaviourIceAnim::Update(Camera& lrCamera, const BehaviourSharedInfo& lrSharedInfo)
{
    // ARTIST 0x82247108. Statement order and scopes: DWARF BrnBehaviourIceAnim.cpp:122..:210 and the PS3 lines :106..:313.
    if (!mPrimaryVehicleRef.IsValid(*lrSharedInfo.mpAllVehicleData) || !mSecondaryVehicleRef.IsValid(*lrSharedInfo.mpAllVehicleData))
    {
        Fail(lrCamera, ValidityAccount::E_FAILED_INVALID_VEHICLE_REF);
        return true;
    }

    if (lrSharedInfo.mbIceDataBeingEdited)
    {
        CGS_ASSERT_AT(mKeyAnimController.Prepare(*lrSharedInfo.mpDirectorResourceManager, miAnimGuid),
                      "mKeyAnimController.Prepare(*lrSharedInfo.mpDirectorResourceManager, miAnimGuid)", KPC_SOURCE_FILE, 116);
    }

    lrCamera.GetState().SetFlag(CameraState::E_FLAG_VALID, true);

    ShotContext lShotContext;
    lShotContext.mpAllVehicleData = lrSharedInfo.mpAllVehicleData;

    // The free policy watches the player: transform 0x82247208, bounds 0x82247200, entity id 0x822471F8.
    mCollisionPolicy.SetTarget(lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform, lrSharedInfo.mPlayerInfo.mAABB,
                               lrSharedInfo.mPlayerInfo.mRaceCarState.mEntityId);

    if (!IsPrepared())
    {
        const rw::math::vpu::Matrix44Affine& lCar2ToWorld = mSecondaryVehicleRef.GetTransform(lrSharedInfo);
        rw::math::vpu::Vector3 lFlatZ(lCar2ToWorld.GetZ().GetX(), rw::math::vpu::GetVecFloat_Zero(), VecFloat(lCar2ToWorld.GetZ().GetZ()));
        mHeadingSpaceTransform = Utils::CreateLookAt(lCar2ToWorld.GetW(), lCar2ToWorld.GetW() + lFlatZ);
    }

    // The secondary car's heading space eases after it: its position at once, its turn by the slerp (0x82247354).
    const rw::math::vpu::Matrix44Affine& lCar2ToWorld = mSecondaryVehicleRef.GetTransform(lrSharedInfo);
    mHeadingSpaceTransform.GetW() = lCar2ToWorld.GetW();
    VecFloat lUnused;
    rw::math::vpu::Vector3 lFlatZ(lCar2ToWorld.GetZ().GetX(), rw::math::vpu::GetVecFloat_Zero(), VecFloat(lCar2ToWorld.GetZ().GetZ()));
    mHeadingSpaceTransform = rw::math::vpu::SLerp(mHeadingSpaceTransform,
                                                  Utils::CreateLookAt(lCar2ToWorld.GetW(), lCar2ToWorld.GetW() + lFlatZ),
                                                  KF_HEADING_SPACE_2_SLERP_AMOUNT, lUnused);

    // The take reads its spaces from a copy of the shared handler with this behaviour's cars put in (0x82247384..0x82247488).
    ICE::CameraSpaceHandler lSpaceHandler(*lrSharedInfo.mpCameraSpaceHandler);
    lSpaceHandler.SetCarToWorld(mPrimaryVehicleRef.GetTransform(lrSharedInfo));
    lSpaceHandler.SetCar2ToWorld(mSecondaryVehicleRef.GetTransform(lrSharedInfo));
    lSpaceHandler.SetHeading2ToWorld(mHeadingSpaceTransform);
    lShotContext.mpCameraSpaceHandler = &lSpaceHandler;
    lShotContext.mpTimestep           = &lrSharedInfo.mTimestep;
    if (mbForceHeadingSpaceToBeLooseHeadingSpace)
    {
        lSpaceHandler.SetHeadingToWorld(lrSharedInfo.mpAllVehicleData->GetPlayerLooseHeadingSpace());
    }

    static_cast<ShotController&>(mKeyAnimController).Update(lShotContext, &lrCamera);

    if (!IsPrepared())
    {
        mLastCamera = lrCamera;
        SetPrepared();
    }

    bool lbAttachedToCar;
    if (mKeyAnimController.GetEyeSpace() == ICE::eICE_CAR_SPACE
        || mKeyAnimController.GetEyeSpace() == ICE::eICE_HEADING_SPACE
        || mKeyAnimController.GetEyeSpace() == ICE::eICE_LOOSE_HEADING_SPACE
        || mKeyAnimController.GetEyeSpace() == ICE::eICE_HYBRID_SPACE
        || mKeyAnimController.GetEyeSpace() == ICE::eICE_TAKEDOWN_SPACE
        || mKeyAnimController.GetEyeSpace() == ICE::eICE_GAMEPLAY_SPACE)
    {
        lbAttachedToCar = true;
        mAttachedToCarCollisionPolicy.SetVehicleRef(mPrimaryVehicleRef);
        mbUseAttachedToCarCollisionPolicy = true;
    }
    else if (mKeyAnimController.GetEyeSpace() == ICE::eICE_CAR2_SPACE
             || mKeyAnimController.GetEyeSpace() == ICE::eICE_REVERSE_TAKEDOWN_SPACE
             || mKeyAnimController.GetEyeSpace() == ICE::eICE_HEADING2_SPACE)
    {
        lbAttachedToCar = true;
        mAttachedToCarCollisionPolicy.SetVehicleRef(mSecondaryVehicleRef);
        mbUseAttachedToCarCollisionPolicy = true;
    }
    else
    {
        lbAttachedToCar = false;
        mbUseAttachedToCarCollisionPolicy = false;
    }

    bool lbLookingAtCar = mKeyAnimController.GetLookSpace() == ICE::eICE_CAR_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_HEADING_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_LOOSE_HEADING_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_HYBRID_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_TAKEDOWN_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_GAMEPLAY_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_CAR2_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_REVERSE_TAKEDOWN_SPACE
        || mKeyAnimController.GetLookSpace() == ICE::eICE_HEADING2_SPACE;

    if ((lbAttachedToCar || lbLookingAtCar) && !mbForceMotionBlurEverything)
    {
        lrCamera.GetEffects().mMotionBlurData.Set(true, true, 0.0f, MotionBlurData::KF_DEFAULT_WORLD_BLEND_AMOUNT);
    }
    else
    {
        lrCamera.GetEffects().mMotionBlurData.Set(true, true, MotionBlurData::KF_DEFAULT_CAR_BLEND_AMOUNT, MotionBlurData::KF_DEFAULT_WORLD_BLEND_AMOUNT);
    }

    if (mKeyAnimController.GetLookSpace() == ICE::eICE_BYSTANDER_SPACE)
    {
        // The bystander look keeps last frame's orientation, focus and field of view and lets the looker aim (0x822476AC..0x82247888).
        lrCamera.mTransform.xAxis = mLastCamera.mTransform.xAxis;
        lrCamera.mTransform.yAxis = mLastCamera.mTransform.yAxis;
        lrCamera.mTransform.zAxis = mLastCamera.mTransform.zAxis;
        lrCamera.GetDepthOfField().SetParams(0.1f, 0.2f, 0.3f, 0.4f, mLastCamera.GetDepthOfField().GetBlurriness());
        lrCamera.SetFOV(mLastCamera.GetFOV());

        Utils::Looker::Parameters lLookerParams;
        lLookerParams.Construct();
        lLookerParams.mbUseZoom                        = true;
        lLookerParams.mfTrackingTolerance              = 0.1f;
        lLookerParams.mfMinFOVVelocity                 = 20.0f;
        lLookerParams.mfMaxFOVVelocity                 = 130.0f;
        lLookerParams.mfToleranceForDistanceFromIdeal  = 5.0f;
        lLookerParams.mfToleranceForDistanceFromTarget = 0.1f;
        lLookerParams.meZoomType                       = Utils::Looker::Parameters::E_ZOOM_SCREEN_REGION;
        lLookerParams.mfTargetSubjectXSize             = 0.5f;
        lLookerParams.mfTargetSubjectYSize             = 0.5f;
        lLookerParams.mfTargetSubjectXScreenOffset     = mKeyAnimController.GetLookPos().GetX() * 0.1f;
        lLookerParams.mfTargetSubjectYScreenOffset     = mKeyAnimController.GetLookPos().GetY() * 0.1f;

        const f32 lfTimestep = lrSharedInfo.mTimestep.Get(GetTimestepType());
        mLooker.Update(lfTimestep, *lrSharedInfo.mpRandom, lLookerParams, lrCamera,
                       mBystanderRef.GetVehicle(lrSharedInfo).mRaceCarState.mTransform,
                       mBystanderRef.GetVehicle(lrSharedInfo).mRaceCarState.mLinearVelocity,
                       mBystanderRef.GetVehicle(lrSharedInfo).mAABB);
    }

    mLastCamera = lrCamera;

    if (mKeyAnimController.GetLookSpace() == ICE::eICE_BYSTANDER_SPACE)
    {
        Utils::CameraShake::Parameters lShakeParams;
        lShakeParams.Construct();
        lShakeParams.mfXYShakeMagnitudeDegs  = 0.0f;
        lShakeParams.mfWobbleCenteringFactor = 0.25f;   // 0x82003F40
        lShakeParams.mfXYWobbleMagnitudeDegs = 1.0f;
        const f32 lfTimestep = lrSharedInfo.mTimestep.Get(GetTimestepType());
        mShake.Update(lrCamera.mTransform, lShakeParams, *lrSharedInfo.mpRandom, lfTimestep, 1.0f);
    }

    if (mbUseCollisionPolicy)
    {
        if (mCollisionPolicy.IsVisibilityInterrupted())
        {
            SetCantSwitchToMeNow(lrCamera, ValidityAccount::E_NOCUTTO_SUBJECT_LEFT_FRAME);
        }
    }

    if (!HasFinishedOrFailed() && !HasFailed())
    {
        SetCantSwitchFromMeNow(lrCamera, ValidityAccount::E_NOCUTFROM_ICE_MOVIE_NOT_FINISHED);
    }

    if (IsLookingAtTarget(lrCamera, lrSharedInfo.mPlayerInfo.mRaceCarState.mTransform, lrSharedInfo.mPlayerInfo.mAABB))
    {
        lrSharedInfo.mpDebugPrinter->Print("Can see player", static_cast<CgsDev::RGBA>(rw::RGBA(240, 255, 240, 255)));
    }
    else
    {
        lrSharedInfo.mpDebugPrinter->Print("Can't see player", static_cast<CgsDev::RGBA>(rw::RGBA(255, 240, 240, 255)));
    }

    return true;
}

} } // namespace BrnDirector::Camera

// ============================================================================
// The class TU (class:BrnDirector::Camera::BehaviourIceAnim): ctor + the three
// const/leaf accessors. Same class, second ledger entry -- kept in this same .cpp.
// ============================================================================
namespace BrnDirector
{
namespace Camera
{

// ----------------------------------------------------------------------------
// GetCollisionPolicy  (ledger name "GetCollisio" -- truncated)
// ----------------------------------------------------------------------------
// No policy when collision is off; the attached-to-car policy when its flag is set;
// otherwise the free visibility policy.
// ----------------------------------------------------------------------------
CollisionPolicy* BehaviourIceAnim::GetCollisionPolicy()
{
    if (mbUseCollisionPolicy)
    {
        if (mbUseAttachedToCarCollisionPolicy)
            return &mAttachedToCarCollisionPolicy;
        return &mCollisionPolicy;
    }
    return 0;
}

// ----------------------------------------------------------------------------
// GetTimeRemaining
// ----------------------------------------------------------------------------
// The un-played fraction of the parametric time times the bound take's length (0 length
// when no take is bound).
// ----------------------------------------------------------------------------
f32 BehaviourIceAnim::GetTimeRemaining()
{
    const ICE::ICETakeData* lpTakeData = mKeyAnimController.GetTake().GetData();
    f32 lfLength = (lpTakeData == 0) ? 0.0f : lpTakeData->GetLength();   // ARTIST 0x822197A0
    return (1.0f - mKeyAnimController.GetParametricTime0To1()) * lfLength;
}

// ----------------------------------------------------------------------------
// HasFinishedOrFailed
// ----------------------------------------------------------------------------
// Finished when the controller has finished, or failed when the base failure flag is set.
// ----------------------------------------------------------------------------
bool BehaviourIceAnim::HasFinishedOrFailed() const
{
    return mKeyAnimController.HasFinished() || HasFailed();
}

// ----------------------------------------------------------------------------
// SetSecondaryVehicleRefToRaceCar
// ----------------------------------------------------------------------------
// ⭐ ADDED 2026-08-29 (crash-camera wave). The de-inlined form of the console's
//     VehicleRef::SetToRaceCar(behaviour + 0xE00, raceCarIndex)
// -- one real out-of-line call, emitted by ArbStateCrashing::Update when the player
// is taken down mid-crash, so the takedown ICE camera anchors on the killer's car. The member is
// private, so the setter lives here rather than letting the arbitrator state form the offset.
// ----------------------------------------------------------------------------
void BehaviourIceAnim::SetSecondaryVehicleRefToRaceCar(EActiveRaceCarIndex leRaceCar)
{
    mSecondaryVehicleRef.SetToRaceCar(leRaceCar);
}

// ----------------------------------------------------------------------------
// SetPrimaryVehicleRefToRaceCar
// ----------------------------------------------------------------------------
// The PRIMARY-ref sibling of the setter above, for mPrimaryVehicleRef (+0xDF0). The de-inlined
// form of the shipped build's VehicleRef::SetToRaceCar(behaviour + 0xDF0, raceCarIndex) -- one
// real out-of-line call, emitted twice by the rank-up arbitrator state (ArbStateRankUp::Prepare
// seeds the first rival's take, ArbStateRankUp::Update re-anchors every time the game moves to
// the next rival), so the rank-up ICE camera frames that rival's car. Same distinction as the
// secondary setter: this is the real out-of-line VehicleRef method (bodied in
// Utils/BrnVehicleRef.cpp), NOT the inlined four-word {kind=1, index, 0, valid=1} seed that
// SetPrimaryVehicleRefToRaceCarIndex models. The member is private, so the setter lives here
// rather than letting the arbitrator state form the offset.
// ----------------------------------------------------------------------------
void BehaviourIceAnim::SetPrimaryVehicleRefToRaceCar(EActiveRaceCarIndex leRaceCar)
{
    mPrimaryVehicleRef.SetToRaceCar(leRaceCar);
}


// ----------------------------------------------------------------------------
// SetPrimaryVehicleRefToRaceCarIndex / SetSecondaryVehicleRefToRaceCarIndex
// ----------------------------------------------------------------------------
// BODIED 2026-09-12 (were declaration-only). The online-race-intro "show" takes anchor both the
// primary (eye) and the secondary (look) reference of a rival take onto that rival's race car.
// The shipped build inlines the four-field race-car seed into
// ArbStateOnlineRaceIntro::SetupRivalMovie, twice, once per ref:
//     ref kind word = 1 (a race-car reference) ; index word = liRaceCarIndex ;
//     nearest-player ref word = 0 ; set-flag byte = 1
// which is exactly VehicleRef::SetToRaceCar -- so each setter is the one named call, with the
// race-car-index tripwire the console fires right after the stores (BrnVehicleRef.h:222,
// non-gating like every folded assert here). The refs are private, so the setters live in this
// behaviour's own TU rather than letting the arbitrator state form the offsets.
// ----------------------------------------------------------------------------
void BehaviourIceAnim::SetPrimaryVehicleRefToRaceCarIndex(s32 liRaceCarIndex)
{
    mPrimaryVehicleRef.SetToRaceCar(static_cast<EActiveRaceCarIndex>(liRaceCarIndex));
    CGS_ASSERT(liRaceCarIndex < 8, "meRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars");
}

void BehaviourIceAnim::SetSecondaryVehicleRefToRaceCarIndex(s32 liRaceCarIndex)
{
    mSecondaryVehicleRef.SetToRaceCar(static_cast<EActiveRaceCarIndex>(liRaceCarIndex));
    CGS_ASSERT(liRaceCarIndex < 8, "meRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars");
}

// ----------------------------------------------------------------------------
// SetBystanderRefToRaceCarIndex
// ----------------------------------------------------------------------------
// BODIED (was declaration-only tree-wide, and its only call site was parked because of that).
// The simple-ICE takedown take anchors BOTH its secondary (look) reference and its BYSTANDER
// reference onto the SAME race car -- the car the player just took down. The shipped build
// inlines the four-field race-car seed into SimpleIceTakedownPlayer::Prepare twice in a row,
// once per ref, reading the index out of the shared context both times:
//     mSecondaryVehicleRef (+0xE00) : kind word = 1 ; index word = the race car ;
//                                     nearest-player ref word = 0 ; set-flag byte = 1
//     mBystanderRef        (+0xE10) : the identical four stores, 0x10 further on
// with the race-car-index tripwire fired after each seed (non-gating, like every folded assert
// here). Those four fields ARE VehicleRef::SetToRaceCar, so this setter is the one named call
// plus the trailing tripwire -- byte-for-byte the sibling above, on the bystander ref instead
// of the secondary one. The ref is private, so the setter lives in this behaviour's own TU
// rather than letting the arbitrator state form the offset.
// ----------------------------------------------------------------------------
void BehaviourIceAnim::SetBystanderRefToRaceCarIndex(s32 liRaceCarIndex)
{
    mBystanderRef.SetToRaceCar(static_cast<EActiveRaceCarIndex>(liRaceCarIndex));
    CGS_ASSERT(liRaceCarIndex < 8, "meRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars");
}


} } // namespace BrnDirector::Camera
