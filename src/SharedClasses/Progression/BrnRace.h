#ifndef BRN_RACE_H
#define BRN_RACE_H

#include "types.hpp"
#include "SharedClasses/Progression/BrnBaseRace.h"   // BrnProgression::BaseRace (base class)
#include "SharedClasses/World/BrnCollisionTag.h"     // BrnWorld::KI_INVALID_SECTION_INDEX
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/GameState/BrnGameStateTypes.h"  // BrnGameState::LandmarkIndex (sizeof 2)

// =============================================================================
// BrnRace.h  (OWNING HEADER for BrnProgression::Race)
//
// DWARF home: SharedClasses/Progression/BrnRace.h. Race extends BaseRace with the ordered
// list of landmark indices that define the route plus the per-landmark AI section index.
// This is a MINIMAL OWNING SLICE: the full DWARF data members (so the byte layout the X360
// Construct writes lines up by name) plus only the methods this batch bodies. The rest of
// the attested API (Get/Set/Add/RemoveLandmark, ...) is declared-only; bodies land with
// later TUs. Single owner -- grow here, do not fork.
//
// LAYOUT is X360-faithful (DWARF BrnRace.h:44). BaseRace occupies 0x00..0x2F; the derived
// members start at 0x30: maLandmarkIndices[16] (0x30, LandmarkIndex stride 2),
// mauAiSectionIndices[16] (0x50) and muNumLandmarks (0x70).
// =============================================================================

namespace BrnProgression
{

// LandmarkIndex's owning home is GameSource/GameState/BrnGameStateTypes.h (BrnGameState scope).
typedef BrnGameState::LandmarkIndex LandmarkIndex;

struct Race : public BaseRace
{
    // X360 0x826767D8. Brings the race up to its default state: empty name, default id,
    // cleared flags/rank/laps (the inlined BaseRace bring-up) and every landmark slot set
    // to the invalid-landmark sentinel with the landmark count zeroed.
    void Construct();

    // ---- Remaining X360-attested API (bodies in their own TUs; declaration-only here) ----
    u8                   GetNumLandmarks() const;
    LandmarkIndex        GetLandmarkIndex(u8 luIndex) const;
    const LandmarkIndex* GetLandmarkIndexArray() const;
    void                 SetLandmarkIndex(u8 luIndex, LandmarkIndex lIndex);
    LandmarkIndex        GetStartLandmarkIndex() const;
    LandmarkIndex        GetFinishLandmarkIndex() const;
    void                 ClearLandmarks();
    void                 AddLandmark(LandmarkIndex lIndex, u16 luAiSectionIndex);
    void                 RemoveLastLandmark();
    const u16*           GetAiSectionIndexArray() const;

    // Number of landmark slots (matches the DWARF array extents).
    static const s32 KI_MAX_LANDMARKS = 16;

private:
    LandmarkIndex maLandmarkIndices[KI_MAX_LANDMARKS];   // 0x30 (DWARF BrnRace.h:100)
    u16           mauAiSectionIndices[KI_MAX_LANDMARKS]; // 0x50 (DWARF :103)
    u8            muNumLandmarks;                         // 0x70 (DWARF :105)
};

#define CGS_ARTIST_BRNRACE_H_FILE "..\\..\\..\\SharedClasses\\Progression/BrnRace.h"

inline void Race::AddLandmark(LandmarkIndex lId, u16 luAiSectionIndex)
{
    // ARTIST 0x823546A0 and 0x82354720, called at 0x82359BDC.
    CGS_ASSERT_AT(luAiSectionIndex != BrnWorld::KI_INVALID_SECTION_INDEX,
                  "luAiSectionIndex != BrnWorld::KI_INVALID_SECTION_INDEX", CGS_ARTIST_BRNRACE_H_FILE, 169);
    CGS_ASSERT_STREAM_AT(muNumLandmarks < KI_MAX_LANDMARKS, "Too many landmarks added to preset race.",
                         CGS_ARTIST_BRNRACE_H_FILE, 170);

    maLandmarkIndices[muNumLandmarks]   = lId;
    mauAiSectionIndices[muNumLandmarks] = luAiSectionIndex;
    ++muNumLandmarks;
}

// DWARF BrnRace.h:72 / :73 declare the two route-end getters and the dump has no BrnRace.cpp entry for
// either: they are header-inline, their assert lines (:144 / :152) are this header's. ARTIST keeps
// an out-of-line copy of each (0x823545F0 / 0x824EA988) and expands the body at its callers
// (ProgressionManager::GetRacesAtLandmark 0x8236F8A4..0x8236F8BC: lbz 0x70, cmplwi 2, the :144 assert).
inline LandmarkIndex Race::GetStartLandmarkIndex() const
{
    CGS_ASSERT_AT(muNumLandmarks >= 2,
        "Need at least two landmarks for a race", CGS_ARTIST_BRNRACE_H_FILE, 144 /* ARTIST 0x82354620 */);

    return maLandmarkIndices[0];
}

inline LandmarkIndex Race::GetFinishLandmarkIndex() const
{
    CGS_ASSERT_AT(muNumLandmarks >= 2,
        "Need at least two landmarks for a race", CGS_ARTIST_BRNRACE_H_FILE, 152 /* ARTIST 0x824EA9B8 */);

    return maLandmarkIndices[muNumLandmarks - 1];
}

// ---- [p0 map-event wave, 2026-09-08] ADDITIVE: three bodies, NO layout change -----------------
// The three route readers have no standalone symbol -- they exist only inlined, so the owning
// header is their only possible home. Their first reconstructed callers are
// BrnGui::CrashNavMapEvent::{SetTracker, SetEventData}, which read them straight off the race:
//   * GetNumLandmarks       -- the count byte at +0x70 (the loop trip count / posted count)
//   * GetLandmarkIndexArray -- the u16 array at +0x30 (the cursor the fill loop strides)
//   * GetAiSectionIndexArray-- the u16 array at +0x50 (the second copy's source)
// GROW this header when a Race TU lands; do not fork.
inline u8
Race::GetNumLandmarks() const
{
    return muNumLandmarks;
}

inline const LandmarkIndex*
Race::GetLandmarkIndexArray() const
{
    return maLandmarkIndices;
}

inline const u16*
Race::GetAiSectionIndexArray() const
{
    return mauAiSectionIndices;
}

// The console's own stride for this record: GuiCache::GetPresetRace indexes its preset-race
// array as `120 * (index + 170) + cache`, and every producer/consumer memcpy of a whole race
// is a 120-byte one. Pin the host size to it.
CGS_STATIC_ASSERT((sizeof(Race) == 120), "BrnProgression::Race is the 120-byte race record");

}

#endif // BRN_RACE_H
