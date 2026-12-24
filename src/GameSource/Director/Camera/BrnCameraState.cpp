// ============================================================================
// GameSource/Director/Camera/BrnCameraState.cpp
//
// Compilation home for the BrnDirector::Camera::CameraState dirty-flag double buffer:
//   - CameraState::SetFlag    @0x82204368  (set/clear a flag in the current bit set)
//   - CameraState::ClearFlag  @0x822044B0  (clear a flag in the current bit set)
//   - CameraState::HasChanged @0x8227D380  (current vs previous bit, per flag)
//
// Used by the camera behaviours to flag which camera outputs changed this frame
// (BehaviourGameplayExternal::Update sets/clears; EffectsModule::Update queries HasChanged).
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Camera/BrnCameraState.cpp"
#include "GameSource/Director/Camera/BrnCameraState.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Director/Camera/BrnCameraValidityAccount.h"   // sbFailFlagMaskSet / sFailFlagMask (Clear)
#include <cstddef>   // offsetof
#include <cstring>   // strcmp


namespace BrnDirector
{
namespace Camera
{

// The X360 places the two 64-bit bit fields at +0x08 (current) and +0x10 (previous):
// SetFlag/ClearFlag use `addi r,this,8` then a qword ldx/stdx; HasChanged reads the
// adjacent qword at +0x10 as the previous-frame comparand.

// X360 0x82CDA568: KAAC_FLAG_NAMES is the 30-pointer table indexed by EFlag.
// The pointer entries and strings were read from the ARTIST raw image (4-byte big-endian
// pointers); entry 0 and entry 29 were independently matched to the export and consistency
// assert. Preserve the retail spelling and capitalization, including "Racing GameplayCamera".
const char* CameraState::KAAC_FLAG_NAMES[CameraState::E_FLAG_COUNT] =
{
    "Widescreen",
    "Valid",
    "Hide Player",
    "Racing GameplayCamera",
    "Bumper Cam",
    "Super Wide",
    "New this frame",
    "Jump Camera",
    "Hard Stop Camera",
    "Tumbling Player Focused",
    "Crash Camera",
    "Takedown Camera",
    "Internal Car Camera",
    "Dont update scene space",
    "Is Picture Paradise",
    "Is Crash Stunt",
    "Small near clip",
    "Record Metrics",
    "Send Metrics",
    "Applying Race End Effect",
    "Jump Photo",
    "Junkyard Flash",
    "In Junkyard Camera",
    "Junkyard New Car Intro",
    "Online Race Intro Start",
    "Online Race Intro Rival",
    "Online Race Intro Finished",
    "Road following camera",
    "Showing online intro",
    "CONSISTENCY TEST"
};

// ----------------------------------------------------------------------------
// BrnDirector::Camera::CameraState::GetDebugFlagName @0x821F8440
//
// The r3-only PPC ABI makes this static: r3 is the EFlag and the selected string pointer
// returns in r3. The X360 asserts `leFlag < E_FLAG_COUNT`, checks the consistency-test
// table entry against its literal, then returns KAAC_FLAG_NAMES[leFlag].
// ----------------------------------------------------------------------------
const char* CameraState::GetDebugFlagName(EFlag leFlag)
{
    CGS_ASSERT_AT(leFlag < E_FLAG_COUNT, "leFlag < E_FLAG_COUNT", CGS_ARTIST_FILE, 175);
    CGS_ASSERT_AT(std::strcmp(KAAC_FLAG_NAMES[CONSISTENCY_TEST], "CONSISTENCY TEST") == 0,
               "!strcmp(KAAC_FLAG_NAMES[CONSISTENCY_TEST], \"CONSISTENCY TEST\")", CGS_ARTIST_FILE, 179);
    return KAAC_FLAG_NAMES[leFlag];
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::CameraState::SetFlag @0x82204368
//
// DWARF declares SetFlag / ClearFlag / HasChanged at BrnCameraState.h:114 / :118 / :122 with no .cpp entry
// (header-inline); ARTIST nevertheless keeps standalone copies of SetFlag and HasChanged that
// EffectsModule::Update (0x8229F4B0), BehaviourGameplayExternal::Update (0x822421BC / 0x822423F8) and
// 0x826944AC call, and the header-inline form made the XDK expand every site (measured: both copies
// vanished, SetFlag 0.0 / HasChanged missing), so the bodies stay here as the verified baseline.
// SetFlag is BitArray::SetBitToBool (CgsBitArray.h:250); ARTIST forms `this + 8` before the branch.
// ----------------------------------------------------------------------------
void CameraState::SetFlag(EFlag leFlag, bool lbValue)
{
    mFlags.SetBitToBool(static_cast<u32>(leFlag), lbValue);
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::CameraState::Clear @0x82220950 (destub wave 2026-07-26)
//
// Reset the state:
//   std 0 -> current (+0x08) and previous (+0x10) sets;
//   assert the ValidityAccount fail-flag mask was set up
//     ("sbFailFlagMaskSet", BrnCameraValidityAccount.h:193, non-gating);
//   head set (+0x00) &= sFailFlagMask (ARTIST loads the complete word at 0x82FAA5D0).
//   Set E_FLAG_WIDESCREEN on the current and previous sets.
// ----------------------------------------------------------------------------
void CameraState::Clear()
{
    // The ARTIST layout (SetFlag / ClearFlag use ddi r,this,8; HasChanged reads +0x08 and +0x10).
    CGS_STATIC_ASSERT((offsetof(CameraState, mFlags) == 0x08), "current flag set @ +0x08");
    CGS_STATIC_ASSERT((offsetof(CameraState, mPreviousFlags) == 0x10), "previous flag set @ +0x10");

    mFlags.UnSetAll();
    mPreviousFlags.UnSetAll();

    // ClearNonFailFlags is DWARF's header-inline member (BrnCameraValidityAccount.h:119); it carries the
    // "sbFailFlagMaskSet" assert at h:193 and the AND with sFailFlagMask.
    mValidityAccount.ClearNonFailFlags();

    mFlags.SetBit(E_FLAG_WIDESCREEN);
    mPreviousFlags.SetBit(E_FLAG_WIDESCREEN);
}

// ----------------------------------------------------------------------------
// BrnDirector::Camera::CameraState::Construct @0x82252348 (DRIVE wave 2026-07-26)
//
// Clear the three flag sets, initialize the validity mask, then check the
// class table's consistency-test entry before clearing the per-frame state.
// ----------------------------------------------------------------------------
void CameraState::Construct()
{
    mFlags.UnSetAll();     // a1[1] = 0
    mPreviousFlags.UnSetAll();    // a1[2] = 0
    mValidityAccount.Construct(); // *a1  = 0 (ARTIST stores +0x00 last, 0x82252368)

    ValidityAccount::SetupFailFlagMask();
    CGS_ASSERT_AT(std::strcmp(KAAC_FLAG_NAMES[CONSISTENCY_TEST], "CONSISTENCY TEST") == 0,
                  "!strcmp(KAAC_FLAG_NAMES[CONSISTENCY_TEST], \"CONSISTENCY TEST\")", CGS_ARTIST_FILE, 82);

    Clear();                      // the X360 tail call
}


// ----------------------------------------------------------------------------
// Interpolate @ 0x82220BC0   (170 asm lines, DWARF BrnCameraState.cpp:121)
//
// The flag-set half of a camera blend. CameraInterpolationController::Update @0x822513D8
// calls it once per frame and copies all three qwords back over the live camera's state.
//
// It merges, it does not interpolate: lfT only chooses between two modes.
//   lfT >= 1.0 : the result is lRhs (0x82220D40..0x82220D54).
//   otherwise  : the validity account is lLhs's; the current flags are the AND of both sides
//                (0x82220C44..0x82220C50), except E_FLAG_WIDESCREEN and E_FLAG_DONT_UPDATE_SCENESPACE, which are
//                the OR of both sides, set or cleared (0x82220C54..0x82220D3C); the previous flags become the same
//                merged set (both branches at 0x82220D2C / 0x82220D3C fall into the store to +0x10, 0x82220D54).
// E_FLAG_RACING_GAMEPLAY_CAMERA, E_FLAG_ROAD_FOLLOWING_CAM and E_FLAG_SHOWING_ONLINE_INTRO are raised afterwards
// when either side has them (0x82220D58..0x82220E50), on both arms.
// ----------------------------------------------------------------------------
CameraState CameraState::Interpolate(const CameraState& lLhs, const CameraState& lRhs, f32 lfT)
{
    CGS_ASSERT_AT(lfT >= 0.0f && lfT <= 1.0f, "lfT >= 0.0f && lfT <= 1.0f", CGS_ARTIST_FILE, 121);   // .cpp:121

    CameraState lResult = lLhs;   // DWARF .cpp:123

    if (lfT < 1.0f)
    {
        lResult.mFlags.ANDArrays(&lLhs.mFlags, &lRhs.mFlags);

        lResult.SetFlag(E_FLAG_WIDESCREEN, lLhs.IsFlagSet(E_FLAG_WIDESCREEN) || lRhs.IsFlagSet(E_FLAG_WIDESCREEN));
        lResult.SetFlag(E_FLAG_DONT_UPDATE_SCENESPACE,
                        lLhs.IsFlagSet(E_FLAG_DONT_UPDATE_SCENESPACE) || lRhs.IsFlagSet(E_FLAG_DONT_UPDATE_SCENESPACE));

        lResult.CopyFlagsToPrevious(lResult);
    }
    else
    {
        lResult = lRhs;
    }

    // Raised on both arms, never cleared.
    if (lLhs.IsFlagSet(E_FLAG_RACING_GAMEPLAY_CAMERA) || lRhs.IsFlagSet(E_FLAG_RACING_GAMEPLAY_CAMERA))
    {
        lResult.SetFlag(E_FLAG_RACING_GAMEPLAY_CAMERA, true);
    }
    if (lLhs.IsFlagSet(E_FLAG_ROAD_FOLLOWING_CAM) || lRhs.IsFlagSet(E_FLAG_ROAD_FOLLOWING_CAM))
    {
        lResult.SetFlag(E_FLAG_ROAD_FOLLOWING_CAM, true);
    }
    if (lLhs.IsFlagSet(E_FLAG_SHOWING_ONLINE_INTRO) || lRhs.IsFlagSet(E_FLAG_SHOWING_ONLINE_INTRO))
    {
        lResult.SetFlag(E_FLAG_SHOWING_ONLINE_INTRO, true);
    }

    return lResult;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
