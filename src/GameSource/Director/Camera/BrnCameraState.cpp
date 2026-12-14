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
// BrnDirector::Camera::CameraState::HasChanged @0x8227D380
//
// The current flag's bit (qword at this+0x08) against the previous frame's (this+0x10), each read with
// the index-bound assert of CgsBitArray.h:203.
// ----------------------------------------------------------------------------
bool CameraState::HasChanged(EFlag leFlag) const
{
    return mFlags.IsBitSet(static_cast<u32>(leFlag)) != mPreviousFlags.IsBitSet(static_cast<u32>(leFlag));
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
// IT IS A MERGE, NOT AN INTERPOLATION -- lfT only chooses between two merge modes:
//   lfT >= 1.0 : the result IS lrTo, wholesale (all three fields).
//   otherwise  : head = lrFrom's; current = lrFrom.current AND lrTo.current; and previous is
//                set to that same merged current, NOT carried from either input's previous.
// The AND is the conservative choice for a blend: a flag only one endpoint asserts is not
// true of the in-between camera.
//
// FIVE BITS ARE OR-ed INSTEAD, and none is arbitrary -- every one is a VALIDITY bit, where
// "either endpoint says so" is the safe direction:
//   bit 0  (mask 0x1)         within ValidityAccount's FAILED range   [0, 14)
//   bit 3  (mask 0x8)         within the FAILED range
//   bit 13 (mask 0x2000)      the last of the FAILED range
//   bit 27 (mask 0x8000000)   == ValidityAccount::E_FIRST_NOCUTFROM_FLAG
//   bit 28 (mask 0x10000000)  within the NOCUTFROM range [27, 31)
// Bits 0 and 13 are merged INSIDE the `lfT < 1` arm (asm 0x82220C48 / 0x82220C88, each with
// a matching else-branch that CLEARS the bit); bits 3, 27 and 28 are OR-ed AFTER the
// if/else, so they apply on the `lfT >= 1` path too (0x82220CC0 / 0x82220CE8 / 0x82220D10,
// no clear branch). That asymmetry is the console's, which is why this is two groups.
//
// THE MASKS MAP STRAIGHT TO BIT INDICES. The console reads them from `*(state + 12)` -- the
// LOW dword of the 8-byte field on big-endian PPC -- and CgsBitArray's own bit math is
// `1 << index` into a u64, so mask 0x8000000 is index 27, not 27+32. That the two highest
// land exactly on E_FIRST_NOCUTFROM_FLAG and its neighbour is the cross-check.
// ----------------------------------------------------------------------------
CameraState CameraState::Interpolate(const CameraState& lrFrom, const CameraState& lrTo, f32 lfT)
{
    CGS_ASSERT_AT(lfT >= 0.0f && lfT <= 1.0f, "lfT >= 0.0f && lfT <= 1.0f", CGS_ARTIST_FILE, 121);   // .cpp:121

    // The FAILED-range bits merged inside the `lfT < 1` arm (set OR clear).
    static const u32 KAU_MERGED_IN_ARM[2] = { 0u, 13u };
    // The bits OR-ed unconditionally, on both arms.
    static const u32 KAU_MERGED_ALWAYS[3] =
        { 3u, static_cast<u32>(ValidityAccount::E_FIRST_NOCUTFROM_FLAG), 28u };

    CameraState lResult = lrFrom;   // asm 0x82220C00: all three qwords seeded from lrFrom

    if (lfT >= 1.0f)
    {
        lResult = lrTo;
    }
    else
    {
        for (u32 luIndex = 0; luIndex < KU_NUM_FLAGS; ++luIndex)
        {
            if (lrFrom.mFlags.IsBitSet(luIndex) && lrTo.mFlags.IsBitSet(luIndex))
            {
                lResult.mFlags.SetBit(luIndex);
            }
            else
            {
                lResult.mFlags.UnSetBit(luIndex);
            }
        }

        for (u32 luSlot = 0; luSlot < 2; ++luSlot)
        {
            const u32 luIndex = KAU_MERGED_IN_ARM[luSlot];
            if (lrFrom.mFlags.IsBitSet(luIndex) || lrTo.mFlags.IsBitSet(luIndex))
            {
                lResult.mFlags.SetBit(luIndex);
            }
            else
            {
                lResult.mFlags.UnSetBit(luIndex);
            }
        }

        // asm `a1[2] = v13` with v13 == the merged current: the PREVIOUS set is overwritten
        // with the merged CURRENT one, not carried from either input.
        lResult.mPreviousFlags = lResult.mFlags;
    }

    // The three that apply on both arms -- OR only, never cleared.
    for (u32 luSlot = 0; luSlot < 3; ++luSlot)
    {
        const u32 luIndex = KAU_MERGED_ALWAYS[luSlot];
        if (lrFrom.mFlags.IsBitSet(luIndex) || lrTo.mFlags.IsBitSet(luIndex))
        {
            lResult.mFlags.SetBit(luIndex);
        }
    }

    return lResult;
}

} // namespace Camera
} // namespace BrnDirector

#undef CGS_ARTIST_FILE
