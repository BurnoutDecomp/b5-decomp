#ifndef BRN_WORLD_PLACE_ON_TRACK_MANAGER_H
#define BRN_WORLD_PLACE_ON_TRACK_MANAGER_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector4
#include "GameSource/BurnoutConstants.h"   // EActiveRaceCarIndex
#include "GameShared/GameClasses/Numeric/CgsRandom.h"   // CgsNumeric::Random mRandom (DWARF :69)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_LineTestFineResult.hpp"   // OutEventLineTestFineResult / LineTestIntersection
#include "GameShared/GameClasses/SceneManager/CgsSceneQueryId.h"   // CgsSceneManager::SceneQueryId (the result's +0x00)

// =============================================================================
// BrnWorld::PlaceOnTrackManager
//   GameSource/World/BrnPlaceOnTrackManager.{h,cpp}
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The ONE recovered function is
// ComputeBestPlaceOnT @ 0x822BE238 — given a query point and a list of candidate
// "place on track" nodes, it selects the nearest node, optionally restricted to nodes
// that pass a height test.
//
// LAYOUT NOTE / FLAG (modelled from the access pattern, no DWARF): the candidate list
// and node types have NO DWARF/reference home. Their shape is recovered ENTIRELY from the
// X360 access pattern in ComputeBestPlaceOnT:
//   * the list (`a2`) holds a node count at +0x04 and an inline node array at +0x10;
//   * each node is 64 bytes (`_R11 += 0x40` per iteration);
//   * node+0x00 is the position (a 16-byte vector, read with `lvx128`);
//   * node+0x30 holds a 16-bit flag word; bit 14 (`>> 14 & 1`) is the height-filter
//     gate (when the `a3` filter is on, a node is considered only if bit 14 is clear).
// These offsets are X360-attested by the loads; the FIELD NAMES are descriptive (the
// source names are unknown). Absolute offsets are NOT static_asserted (host vs X360
// pointer/vector widths differ); the 64-byte node stride is reproduced via the array
// element type. FLAG: PlaceOnTrackCandidate / PlaceOnTrackCandidateList are modelled
// minimally from the access pattern — grow them additively when their own TU lands.
// =============================================================================

// =============================================================================
// ⛔⛔ CORRECTION 2026-08-01 (drivable wave) -- WHAT THIS FILE MODELS.
//
// The banner above says the candidate list/node shapes were "recovered ENTIRELY from the
// X360 access pattern" with "NO DWARF/reference home". Both halves are now identified, and the
// identification is exact:
//
//   ComputeBestPlaceOnT @0x822BE238  ==  PlaceOnTrackManager::ComputeBestPlaceOnTrackIntersection
//        (DWARF BrnPlaceOnTrackManager.h:65, 3 args: the line-test result, the query
//         position, and a bool the LegacySrc tree calls lbIgnoreFatal)
//   PlaceOnTrackCandidateList        ==  CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult
//   PlaceOnTrackCandidate            ==  CgsSceneManager::LineTestIntersection
//   muFlags bit 14                   ==  a CollisionTag bit (the "fatal surface" gate the
//                                        LegacySrc body reads through CollisionTag)
//
// ⚠️ AND THE IDENTIFICATION EXPOSES A CONFLICT WITH A COMMITTED SIBLING. This header puts
// the intersection array at result+0x10; CgsSceneManagerIO_LineTestFineResult.hpp:62 puts
// it at result+0x38, and BOTH claim X360 attestation. The ARTIST asm of
// PlaceOnTrackManager::PrePhysicsUpdate @0x822F6DF8 settles it: the walk starts at word
// index 4 (`v21 = v4 + 4`, i.e. +0x10) and strides 16 words (64 bytes). **+0x10 is right**
// and the sibling's +0x38 is wrong -- it was fitted from ProcessLineTestFineResult
// @0x822D9FF8 alone. NOT changed here (the sibling is another group's file and its only
// consumer, the trigger module, is itself stubbed); recorded so the next wave to touch the
// scene fine-query round trip fixes ONE of the two rather than inventing a third.
//
// The two shapes are deliberately NOT merged into the CgsSceneManager types this wave: the
// whole fine-line-test round trip is severed in five places (nothing produces an
// OutEventLineTestFineResult on PC at all), so merging would only propagate the disputed
// offset. Merge when the round trip lands.
// ⭐ 2026-09-24 (crash parity FX-SCENEMGR / FX-GEOMETRIC): the disputed offset is SETTLED (the
// sibling now reads +0x10 too, b5044a9d) and the round trip is LIVE -- PostSceneUpdate below
// produces the query, the scene answers it (ProcessLineTestFine -> CollideLineAgainstPolySoupList,
// 94bcd871) and PrePhysicsUpdate consumes it. The merge into the CgsSceneManager types is the
// remaining cleanup (MERGE-WHEN someone owns both headers).
// =============================================================================

namespace BrnWorld
{
class RaceCarEntityModule;
class ActiveRaceCar;
namespace RaceCarEntityModuleIO
{
    struct InputBuffer_PrePhysics;
    struct OutputBuffer_PrePhysics;
    struct OutputBuffer_PostScene;
}

class PlaceOnTrackManager
{
public:
    // @ 0x822BE238 (ARTIST's exported name is cut). DWARF BrnPlaceOnTrackManager.cpp:283.
    const CgsSceneManager::LineTestIntersection* ComputeBestPlaceOnTrackIntersection(
        const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult* lpLineTestResult, Vector3 lPosition, bool lbIgnoreFatal );

    // ------------------------------------------------------------------------
    // Construct @ 0x822EA188 -- store the owning module, then seed mRandom
    // through CgsNumeric::Random::Construct.
    // ------------------------------------------------------------------------
    void Construct(RaceCarEntityModule* lpRaceCarEntityModule);

    // ------------------------------------------------------------------------
    // PostSceneUpdate @ 0x822D3168 (DWARF BrnPlaceOnTrackManager.h:49; PS3 0x14A31C) -- the
    // PRODUCER: for every attached car with a pending RequestPlaceOnTrack, post a 100 m vertical
    // world-only fine line test through the request position (query id Set(KI_LINE_TEST_OWNER,
    // slot)) into the module's post-scene output. The scene answers it the same frame and
    // PrePhysicsUpdate below places the car on the best intersection. Called from
    // RaceCarEntityModule::PostSceneUpdate (0x822FE58C). Landed 2026-09-24 (FX-GEOMETRIC).
    // ------------------------------------------------------------------------
    void PostSceneUpdate(RaceCarEntityModuleIO::OutputBuffer_PostScene* lpOutput);

    // ------------------------------------------------------------------------
    // PrePhysicsUpdate @ 0x822F6DF8 -- drain the scene-result queue, and for every
    // fine-line-test result whose query owner is KI_LINE_TEST_OWNER, place that car.
    // This is the ONLY caller of RaceCarEntityModule::ResetActiveRaceCar, which in turn
    // is the ONLY writer of ActiveRaceCar::E_STATE_ACTIVE in the whole XEX.
    // ------------------------------------------------------------------------
    void PrePhysicsUpdate(const RaceCarEntityModuleIO::InputBuffer_PrePhysics* lpInput,
                          RaceCarEntityModuleIO::OutputBuffer_PrePhysics* lpOutput);

private:
    // DWARF BrnPlaceOnTrackManager.h:57..59 (RaceCarEntityModule/PlaceOnTrack/), defined
    // at cpp:28..30. Image: 0x8201494C == 50.0f, 0x82014950 == 1.0f.
    static const f32 KF_LINE_TEST_LENGTH;
    static const f32 KF_Y_OFFSET;
    static const u8  KI_LINE_TEST_OWNER = 5;

    // BrnPlaceOnTrackManager.h:67 (DWARF). Set by Construct.
    RaceCarEntityModule* mpRaceCarEntityModule;

    // GetValuesForCarSelect @0x822D3470 (DWARF BrnPlaceOnTrackManager.cpp:359) -- the
    // car-select DROP pose: when the module's meCarSelectResetType is 1 or 2 the reset
    // position becomes the authored anchor (mPlaceOnTrackPosition, above the yard floor), the
    // normal is tilted by KA_CAR_SELECT_NORMAL_ADD[type], spun by a random angle about the
    // ground normal and jittered by KA_CAR_SELECT_NORMAL_RANDOMISE[type]; type 2 also points
    // the car along Normalize(Cross(normal, K_CAR_SELECT_DROP_WORLD_RIGHT)). Landed 2026-09-18.
    void GetValuesForCarSelect(const CgsSceneManager::LineTestIntersection* lpBestIntersection,
                               const ActiveRaceCar* lpActiveRaceCar,
                               Vector3& lResetPosition,
                               Vector3& lResetNormal,
                               Vector3& lResetDirection);

    // BrnPlaceOnTrackManager.h:69 (DWARF) -- CgsNumeric::Random mRandom (X360 this+16, 48
    // bytes: the 8-float ring, the u64 seed, the cursor). Construct @0x822EA188 seeds it
    // through Random::Construct; GetValuesForCarSelect draws from it.
    CgsNumeric::Random mRandom;
};

// BrnPlaceOnTrackManager.cpp:418 (DWARF) -- BrnWorld::GetRandomVector @0x822BE358:
// lrOut = lrIn + (RandomFloat(-range.x, +range.x), RandomFloat(-range.y, +range.y),
// RandomFloat(-range.z, +range.z)). lrOut and lrIn may be the same object.
void GetRandomVector(CgsNumeric::Random& lrRandom, Vector3& lrOut,
                     const Vector3& lrIn, const Vector3& lrRange);

// BrnPlaceOnTrackManager.h:57..59 (DWARF). The line test runs KF_LINE_TEST_LENGTH metres
// up and the same distance down through the requested position; KI_LINE_TEST_OWNER is the
// SceneQueryId owner byte PrePhysicsUpdate filters on (`BYTE1(*event) != 5`).
//
// ⛔ CORRECTED 2026-08-02 (car-placement wave): this was 1000.0f, which no consumer ever
// read, so nothing caught it. The console's value is the rodata float flt_820138DC that
// PlaceOnTrackManager::PostSceneUpdate @0x822D3168 splats into the .y lane of the two
// stack vectors it adds to / subtracts from mPlaceOnTrackPosition:
//     0x822D3244  lfs  f0, flt_820138DC@l(r27)
//     0x822D3250  stfs f0, var_12C(r1)      ; lineStart.y offset
//     0x822D3270  stfs f0, var_13C(r1)      ; lineEnd.y   offset
//     0x822D3290  vaddfp128 v127, v0, v13   ; mLineStart = pos + (0, +len, 0)
//     0x822D32A8  vsubfp128 v126, v0, v12   ; mLineEnd   = pos - (0, +len, 0)
// flt_820138DC == 50.0f, cross-checked at four unrelated call sites that print it as a
// literal (PropCollisions::UpdateLocatorVfx, BoostBurnout5::Prepare,
// ModeManagerDebugComponent::RenderHUD, RaceCarEntityModuleDebugComponent::
// RenderTrafficRelated). So the console's place-on-track line is 100 m long, not 2 km.

} // namespace BrnWorld

#endif // BRN_WORLD_PLACE_ON_TRACK_MANAGER_H
