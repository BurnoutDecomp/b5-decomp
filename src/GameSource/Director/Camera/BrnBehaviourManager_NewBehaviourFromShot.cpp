// ============================================================================
// GameSource/Director/Camera/BrnBehaviourManager_NewBehaviourFromShot.cpp
//
// BrnDirector::Camera::BehaviourManager::NewBehaviour  @0x82267418 (DWARF BrnBehaviourManager.cpp:619,
// `NewBehaviour(const Attrib::RefSpec& lParametersRef, BehaviourHandle<Behaviour>* lpHandle,
// const ArbitratorState* lpDebugStateOwner, const Moment* lpDebugMomentOwner, int32_t liRefLimit)`).
// The ATTRIBUTE-DRIVEN behaviour factory: unlike the `NewBehaviour<TBehaviour>` family (@0x822580F8
// and its 15 byte-identical siblings, bodied out-of-line in BrnBehaviourManager.h), the concrete
// behaviour type is not pinned at the call site: the caller hands over a shot's Attrib::RefSpec
// and this body reads the RefSpec's class key to decide which behaviour to allocate. Every
// authored-shot camera comes into existence through it -- the drive-thru shop cameras
// (ArbStateDriveThru::Prepare @0x8226E938) and the hard-stop moment's rig cameras
// (MomentHardStop::Update @0x82271438).
//
// ISOLATED TU (the same reason BrnBehaviourManager_AllocateBehaviour_IceAnim.cpp exists): the
// IceAnim arm needs the REAL Behaviours/BrnBehaviourIceAnim.h, which derives the Camera::Behaviour
// base and pulls the real BrnLooker / BrnCollisionPolicy / BrnCameraTweaker headers. Those
// mutually collide with the local re-declarations in the flat-slice behaviour headers
// BrnBehaviourManager.cpp includes, so this body cannot live in that group TU.
//
// SOURCE OF TRUTH: BURNOUT_X360_ARTIST.XEX asm @0x82267418..0x82267C3C, read directly. The
// console's own assert line numbers (BrnBehaviourManager.cpp :623/:625/:627/:628/:629/:630,
// :655/:666/:679/:686/:693/:700/:707 and BrnBehaviourManager.h :654/:665) are reproduced as
// written, and they are what identifies each statement below.
//
// ⓘ THE PROLOGUE IS THE SAME PROLOGUE as NewBehaviour<TBehaviour> in the header, with ONE
// extra assert: this body also checks !mBehaviourNeedsReleasingFlags.IsBitSet(lHelperID)
// (:628), which the templated family does not. The line numbers differ because the two
// bodies live in different files (.cpp here, .h there) -- they are NOT the same function.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/BrnBehaviourManager.cpp"
#include "GameSource/Director/Camera/BrnBehaviourManager.h"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourIceAnim.h"
#include "GameSource/Director/Camera/Behaviours/BrnBehaviourAftertouchCam.h"
#include "GameSource/AttribSys/Generated/classes/iceanim.h"          // Attrib::Gen::iceanim::ClassKey()
#include "GameSource/AttribSys/Generated/classes/aftertouchcam.h"    // KU_AFTERTOUCHCAM_CLASS_KEY
#include "GameSource/AttribSys/Generated/classes/proceduralshot.h"   // Attrib::Gen::proceduralshot::ClassKey()
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT + CgsDev::Log::gpDebugPrint
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
namespace BrnDirector
{
namespace Camera
{
    // ------------------------------------------------------------------------
    // NewBehaviour @0x82267418
    //
    //   r3 = this, r4 = &lParametersRef (the shot's Attrib::RefSpec), r5 = lpHandle,
    //   r6 = lpDebugStateOwner, r7 = lpDebugMomentOwner, r8 = liRefLimit.
    //
    // The class-key dispatch, verbatim from the asm (each id is built by the same
    // lis/ori/insrdi pair the generated class headers already record, so the constants are
    // taken from those headers and never re-spelled here):
    //   0x75E62FC1632388D6  aftertouchcam   -> BehaviourAftertouchCam        @0x822678C8
    //   0x4644E379A997C1EE  iceanim         -> BehaviourIceAnim              @0x82267970
    //   0x9B2E3C86E02737B0  proceduralshot  -> BehaviourGyroCam, sub-typed   @0x822679E4
    //   anything else       -> "Unsupported Behavour Type" (:707) -- the console's own
    //                          spelling, typo included, and NO behaviour is allocated.
    //
    // The read is `ld r11, 0(r15)` -- RefSpec::GetClassKey, the RefSpec's leading qword.
    // ------------------------------------------------------------------------
    void BehaviourManager::NewBehaviour(const Attrib::RefSpec& lParametersRef,
                                        BehaviourHandle<Behaviour>* lpHandle,
                                        const ArbitratorState* lpDebugStateOwner,
                                        const Moment* lpDebugMomentOwner, s32 liRefLimit)
    {
        // ---- the shared prologue: reserve a helper slot and book-keep it -----------------
        const BehaviourHelperIndex lHelperID = mBehaviourHelperPool.AllocateObject();

        CGS_ASSERT_AT(static_cast<s32>(lHelperID) >= 0, "lHelperID >= 0", CGS_ARTIST_FILE, 623);                   // :623
        CGS_ASSERT_AT(liRefLimit >= 0, "liRefLimit >= 0", CGS_ARTIST_FILE, 625);                                   // :625
        CGS_ASSERT_AT(!mBehaviourNeedsPreparingFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourNeedsPreparingFlags.IsBitSet(lHelperID)", CGS_ARTIST_FILE, 627);                 // :627
        CGS_ASSERT_AT(!mBehaviourNeedsReleasingFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourNeedsReleasingFlags.IsBitSet(lHelperID)", CGS_ARTIST_FILE, 628);                 // :628
        CGS_ASSERT_AT(!mBehaviourUsedByHandleFlags.IsBitSet(static_cast<u32>(lHelperID)),
                   "!mBehaviourUsedByHandleFlags.IsBitSet(lHelperID)", CGS_ARTIST_FILE, 629);                   // :629
        CGS_ASSERT_AT(mBehaviourRefCounts[static_cast<u32>(lHelperID)] == 0,
                   "mBehaviourRefCounts[lHelperID] == 0", CGS_ARTIST_FILE, 630);                                // :630

        mBehaviourNeedsPreparingFlags.SetBit(static_cast<u32>(lHelperID));
        mBehaviourUpdateDuringPauseFlags.UnSetBit(static_cast<u32>(lHelperID));

        mBehaviourHelperIndexArray.Append(lHelperID);

        mDebugBehaviourRefCountLimits[static_cast<u32>(lHelperID)]   = liRefLimit;
        mDebugBehaviourRefCountIndexLog[static_cast<u32>(lHelperID)].Clear();

        BehaviourHelper& lrHelper = mBehaviourHelperPool[lHelperID];

        // ---- the class-key dispatch -------------------------------------------------------
        const u64 luShotClassKey = lParametersRef.GetClassKey();

        if (luShotClassKey == Attrib::Gen::aftertouchcam::KU_AFTERTOUCHCAM_CLASS_KEY)
        {
            // The aftertouch-cam arm (DWARF :653 `aftertouchcam lParameters`, :656 `lpBehaviour`). The
            // shot's attribute block is opened as a generated aftertouchcam instance FIRST -- before the
            // behaviour is allocated -- and the instance is a scope local, destroyed on the way out of this
            // arm after it has been assigned into the behaviour.
            Attrib::Gen::aftertouchcam lParameters(lParametersRef, 0);

            CGS_ASSERT_AT(lrHelper.Prepare(AllocateBehaviour<BehaviourAftertouchCam>()),
                       "lrHelper.Prepare(AllocateBehaviour<BehaviourAftertouchCam>())", CGS_ARTIST_FILE, 655);  // :655

            // The helper's first word -- the pooled object -- then the bank's FIRST named
            // block (bank +0x10 == the named-parameter record +0) and the source shot.
            BehaviourAftertouchCam* const lpBehaviour =
                static_cast<BehaviourAftertouchCam*>(lrHelper.GetPoolHandle().Get());
            lpBehaviour->SetParameters(
                &GetBehaviourParameterBank().GetNamedParameters().GetAftertouchCamParameters());
            lpBehaviour->SetParameters(lParameters);
        }
        else if (luShotClassKey == static_cast<u64>(Attrib::Gen::iceanim::ClassKey()))
        {
            // @0x8226798C..0x822679E0. The authored-ICE-take camera: this is the arm every
            // drive-thru shop shot, every shotgroup take and every ICE moment shot lands on.
            CGS_ASSERT_AT(lrHelper.Prepare(AllocateBehaviour<BehaviourIceAnim>()),
                       "lrHelper.Prepare(AllocateBehaviour<BehaviourIceAnim>())", CGS_ARTIST_FILE, 666);        // :666

            // X360 `lwz r3, 0(r31)` -- the helper's first word, i.e. the pooled object -- then
            // SetParameters(behaviour, lParametersRef). The parameter block IS the RefSpec.
            BehaviourIceAnim* const lpBehaviour =
                static_cast<BehaviourIceAnim*>(lrHelper.GetPoolHandle().Get());
            lpBehaviour->SetParameters(
                static_cast<BehaviourIceAnim::ShotReference*>(const_cast<Attrib::RefSpec*>(&lParametersRef)));
        }
        else if (luShotClassKey == static_cast<u64>(Attrib::Gen::proceduralshot::ClassKey()))
        {
            // The procedural-shot arm -- the crash/moment shot selector's output (ShotSelector::GetCrashShot
            // builds this very class key). DWARF :673 `proceduralshot lProceduralShot`; the shot's attribute
            // block is opened as a generated instance FIRST, exactly like the aftertouch arm above, and the
            // instance is a scope local destroyed on the way out of whichever branch is taken. Every branch
            // allocates a BehaviourGyroCam (DWARF :680 / :687 / :694 `lpBehaviour`); what the shot type
            // selects is WHICH named gyro block the behaviour adopts, and the three the console names here
            // are three of the seven consecutive gyro blocks the parameter bank's Construct seeds:
            //     type 5 -> mGyroCamLeft    (record +888)                               :679
            //     type 6 -> mGyroCamRight   (record +1092)                              :686
            //     type 3 -> mGyroCamFollow  (record +1704)                              :693
            //     default -> "Unsupported Procedural Shot Type"                         :700
            Attrib::Gen::proceduralshot lProceduralShot(lParametersRef, 0);

            // The selector word off the instance's resolved layout block (+0x04), switched on.
            switch (lProceduralShot.ShotType())
            {
            case 5:
            {
                CGS_ASSERT_AT(lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>()),
                           "lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>())", CGS_ARTIST_FILE, 679);    // :679
                BehaviourGyroCam* const lpBehaviour = static_cast<BehaviourGyroCam*>(lrHelper.GetPoolHandle().Get());
                lpBehaviour->SetParameters(&GetBehaviourParameterBank().GetNamedParameters().mGyroCamLeft);
                break;
            }
            case 6:
            {
                CGS_ASSERT_AT(lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>()),
                           "lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>())", CGS_ARTIST_FILE, 686);    // :686
                BehaviourGyroCam* const lpBehaviour = static_cast<BehaviourGyroCam*>(lrHelper.GetPoolHandle().Get());
                lpBehaviour->SetParameters(&GetBehaviourParameterBank().GetNamedParameters().mGyroCamRight);
                break;
            }
            case 3:
            {
                CGS_ASSERT_AT(lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>()),
                           "lrHelper.Prepare(AllocateBehaviour<BehaviourGyroCam>())", CGS_ARTIST_FILE, 693);    // :693
                BehaviourGyroCam* const lpBehaviour = static_cast<BehaviourGyroCam*>(lrHelper.GetPoolHandle().Get());
                lpBehaviour->SetParameters(&GetBehaviourParameterBank().GetNamedParameters().mGyroCamFollow);
                break;
            }
            default:
                CGS_FAIL_AT("Unsupported Procedural Shot Type", CGS_ARTIST_FILE, 700);                          // :700
                break;
            }
        }
        else
        {
            CGS_FAIL_AT("Unsupported Behavour Type", CGS_ARTIST_FILE, 707);                                    // :707
        }

        // ---- bind the caller's handle to the slot and record the two debug owners ---------
        // @0x82267BA0..0x82267C34: Behaviour_::Prep(handle, lHelperID, &pool, this), then the
        // helper is RE-RESOLVED from the handle for each of the two owner stores (+0x170 /
        // +0x174), each behind the handle's own IsAllocated assert (BrnBehaviourManager.h :654 / :665).
        lpHandle->Prepare(lHelperID, &mBehaviourHelperPool, this);

        lpHandle->SetDebugArbitratorStateOwner(lpDebugStateOwner);   // .h:654
        lpHandle->SetDebugMomentOwner(lpDebugMomentOwner);           // .h:665
    }
}
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
