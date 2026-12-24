#ifndef BRN_PROGRESSION_DATA_H
#define BRN_PROGRESSION_DATA_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // CgsID
#include "SharedClasses/Progression/BrnRaceBalance.h"
#include "SharedClasses/Progression/BrnRaceEventData.h"   // EventRacerPersonality (complete: GetPersonality indexes the 16-byte table)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT (GetPersonality's :497 guard)
#include "SharedClasses/Progression/BrnTrophyUnlockData.h" // TrophyUnlockData complete: GetTrophyUnlock indexes the 16-byte table
#include "SharedClasses/Progression/BrnProgressionRankData.h" // ProgressionRankData complete: GetProgressionRankData indexes the 112-byte table
#include "SharedClasses/Progression/BrnRival.h"               // Rival complete: GetRival indexes the 56-byte table

// ARTIST's spelling of this header's path in the assert strings (0x82022A48).
#ifndef BRN_PROGRESSION_ARTIST_HEADER
#define BRN_PROGRESSION_ARTIST_HEADER "..\\..\\..\\SharedClasses\\Progression/BrnProgressionData.h"
#endif

#include "types.hpp"            // uintptr_t (the serialised 32-bit array-base slots below)

// =============================================================================
// BrnProgressionData.h  (OWNING HEADER for BrnProgression::ProgressionData)
//
// The track/career progression resource payload. This header is the real home of
// BrnProgression::ProgressionData; it supersedes the 2-method stub that formerly
// lived inline in SharedClasses/Progression/BrnProgressionResourceType.h (which now
// #includes this header and drops its local stub). The FixUp/FixDown(int) decls
// below preserve that caller contract verbatim.
//
// LAYOUT is X360-faithful and taken from the DecFIGS DWARF for this exact path
// (references/DecFIGS/dwarfdump/.../BrnProgressionData.h:249-277). The struct is a
// flat list of {pointer, count} pairs (4 bytes each on the PPC 32-bit ABI), so the
// DWARF source order lands every member at its console byte offset. This is a
// MINIMAL SLICE: only the three {pointer,count} pairs the TU's three accessors
// dereference are named (mpaProgressionRanks/muProgressionRankCount @0x10,
// mpaAIBalances/muAIBalanceCount @0x30, mpaTrophyUnlocks/muTrophyUnlockCount @0x40).
// The untouched DWARF members are represented by named explicit padding so the
// touched members keep their exact offsets WITHOUT pulling in the not-yet-committed
// element types. Grow in place: when a caller needs one of the padded slots, replace
// that pad with the real DWARF member -- do not fork a second definition.
//
// X360-vs-DWARF: the PS3 DWARF declares FixUp/FixDown as `void FixUp(MemoryResource)`.
// The committed X360 ProgressionResourceType.cpp forwards a load-base DELTA and treats
// them as `int FixUp(int)/int FixDown(int)`; the X360 binary is authoritative, so those
// signatures are kept here (declared-only; bodies are a separate TU).
// =============================================================================

namespace BrnProgression
{
// Per-rank tuning record (112-byte stride; proven by GetProgressionRankData's
// `112 * luIndex`). Real layout home: SharedClasses/Progression/BrnProgressionRankData.
// GetProgressionRankData only returns a pointer, so an incomplete type suffices here.
class ProgressionRankData;

// Per-trophy unlock record (16-byte stride; proven by GetTrophyUnlock's `16 * luIndex`).
// Real home: SharedClasses/Progression/BrnTrophyUnlockData.h. GetTrophyUnlock only returns
// a pointer, so an incomplete forward declaration is enough.
struct TrophyUnlockData;

// The remaining array element types. Held only by pointer in the layout below, so an
// incomplete forward declaration is enough here; the lookup/relocation TU that needs a
// complete one includes the element's owning header (BrnRival.h, BrnOpponentData.h,
// BrnRaceEventData.h). Real homes:
//   Rival                 -> SharedClasses/Progression/BrnRival.h
//   CarOpponentSet        -> SharedClasses/Progression/BrnOpponentData.h
//   EventJunction         -> SharedClasses/Progression/BrnRaceEventData.h
//   RaceEventData         -> SharedClasses/Progression/BrnRaceEventData.h
//   EventRacerPersonality -> SharedClasses/Progression/BrnRaceEventData.h
struct Rival;
struct CarOpponentSet;
struct EventJunction;
struct RaceEventData;
struct EventRacerPersonality;

struct ProgressionData
{
    static const uint32_t KU_VERSION_NUMBER = 43;   // DWARF :244; ARTIST 0x8267F350
    friend struct ProgressionDebugComponent;   // the progression debug HUD walks the car opponent sets
    // ---- Accessors reconstructed by this TU (X360 standalone symbols) ----------------------

    // X360 0x82311790 (ARTIST's out-of-line copy). Returns &mpaProgressionRanks[luIndex] (asserts the
    // bound). Header-inline: its assert line is this header's (:330) and the BrnProgressionData.cpp dump
    // has no entry for it; ARTIST expands it at ProgressionManager::GetTotalWinsForNextRank
    // 0x82370570..0x823705A4 (the :330 assert, `mulli 0x70`).
    const ProgressionRankData* GetProgressionRankData(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muProgressionRankCount, "luIndex < muProgressionRankCount",
                      BRN_PROGRESSION_ARTIST_HEADER, 330);
        return &GetProgressionRanks()[luIndex];
    }

    // ADDITIVE GROW: the rank-table length at +0x14. The X360 reads it inline --
    // ProgressionManager::GetProgressionRank @0x823701D8 clamps the player's cached rank with
    // `*(progressionData + 20)`, with no call. Defined inline here (same precedent as
    // GetRivalCount below); no layout change.
    u32 GetProgressionRankCount() const { return muProgressionRankCount; }

    // DWARF BrnProgressionData.h:150 (declaration), defined inline in the header: the bound assert's file is this
    // header and its line 302 (ARTIST 0x82389850 `li r5, 0x12E` in the OnTrophyUnlock expansion, 0x82356A20 in the
    // standalone copy 0x823569F0), and the _compile entries list it as a unity member with no .cpp home.
    // Returns &mpaTrophyUnlocks[luIndex].
    TrophyUnlockData* GetTrophyUnlock(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muTrophyUnlockCount, "luIndex < muTrophyUnlockCount",
                      BRN_PROGRESSION_ARTIST_HEADER, 302);
        return &GetTrophyUnlocks()[luIndex];
    }

    // The trophy table's length. The X360 has no standalone symbol -- ProgressionManager::
    // OnTrophyUnlock @0x82389740 inlines the read as `lwz r14, 0x44(r3)` right after the
    // operator-> -- so it is defined inline here, the same precedent as GetProgressionRankCount
    // and GetRivalCount. No layout change.
    u32 GetTrophyUnlockCount() const { return muTrophyUnlockCount; }

    // ⭐ [rival-spawn wave R, 2026-09-02] DWARF BrnProgressionData.h:171 `const EventRacerPersonality*
    // GetPersonality(uint32_t) const;`. INLINE ON PURPOSE (no standalone X360 symbol): the one
    // reconstructed consumer, ModeManager::SetupOpponentData @0x82329348, carries the body at the
    // call site -- `lwz r11, 0x3C(r27); cmplw; blt` then the assert whose baked line is
    // BrnProgressionData.h:497 ("luIndex < muPersonalityCount", `li r5, 0x1F1`), then
    // `lwz r9, 0x38(r27); slwi r10, r31, 4; add` == &personalities[luIndex] at the 16-byte stride.
    // Same precedent as GetTrophyUnlock above (which the X360 did emit out of line). The assert
    // is THIS body's; callers must not restate it. EventRacerPersonality is complete here because
    // its owning header is included below (the forward declaration above is kept for the
    // pointer-only readers that predate it).
    const EventRacerPersonality* GetPersonality(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muPersonalityCount, "luIndex < muPersonalityCount",
                      BRN_PROGRESSION_ARTIST_HEADER, 497);
        return &GetPersonalities()[luIndex];
    }

    // X360 0x82676820. Blends the ahead/behind graphs of two AI-balance entries and
    // returns the result by value (the catch-up cut-off ratio is left zeroed).
    OpponentBalanceData GetInterpolatedAIBalanceGraph(s32 liEasyIndex, s32 liHardIndex, f32 lfInterpolationValue) const;
    const OpponentBalanceData* GetAIBalanceGraph(u32 luIndex) const;

    // X360 0x82676B18. Finds the CarOpponentSet for a given player car id whose rank is the
    // closest match <= the player's race rank (exact rank wins immediately).
    CarOpponentSet* FindCarOpponentSet(CgsID lCarModelId, s32 liPlayerRaceRank) const;

    // X360 0x82676AC8. Returns the rival whose id matches lRivalId, or null if none.
    const Rival* FindRival(CgsID lRivalId) const;

    // X360 0x82676A90. Returns the index of the rival whose id matches lRivalId, or the rival
    // count if none matches.
    s32 FindRivalIndexFromId(CgsID lRivalId) const;

    // ADDITIVE GROW (StreetManager wave-C keystone; DWARF BrnProgressionData.h:111/:114/:117).
    // By-index rival iteration for StreetManager::FindRivalsByDistrict / SetupParRivals
    // (X360 0x82336360 / 0x8233F560 read mpaRivals/miRivalCount through these header-inlines).
    // GetRival owns the bounds assert the X360 bakes as BrnProgressionData.h:460
    // ("liIndex < miRivalCount") -- callers do NOT duplicate it. Header-inline: DWARF declares both overloads
    // (BrnProgressionData.h:111/:114) and the BrnProgressionData.cpp dump has no entry for them; ARTIST expands the
    // :460 assert at every caller (StreetManager::FindRivalsByDistrict 0x82336360, SetupParRivals 0x8233F560,
    // ProgressionManager::GetTrueNumberOfRivals 0x8236FB6C `li r5,0x1CC`) and keeps no out-of-line copy.
    s32 GetRivalCount() const { return miRivalCount; }
    const Rival* GetRival(s32 liIndex) const
    {
        CGS_ASSERT_AT(liIndex < miRivalCount, "liIndex < miRivalCount", BRN_PROGRESSION_ARTIST_HEADER, 460);
        return &GetRivals()[liIndex];
    }
    // The non-const overload's own assert is BrnProgressionData.h:468 (`li r5,0x1D4`): UpdateRivals 0x82396298,
    // UnlockRivals 0x8236F658, DefeatRivalAndUnlockCar 0x8237B1D0, OnPursuitWon 0x82389F40, RenderHUD 0x8238B340.
    // The const callers (0x1CC) stay on :460 above.
    Rival* GetRival(s32 liIndex)
    {
        CGS_ASSERT_AT(liIndex < miRivalCount, "liIndex < miRivalCount", BRN_PROGRESSION_ARTIST_HEADER, 468);
        return &GetRivals()[liIndex];
    }

    // ADDITIVE GROW (declare-only; bodies in the ProgressionData TU).
    // DriveThruManager::UnlockCarChallengeForCar walks the event-junction table.
    //   GetEventJunctionCount() -> muEventJunctionCount (count word +0x1C).
    //   GetEventJunction(i)     -> &mpaEventJunctions[i]  (base +0x18, 16-byte stride).
    // Header-inline: ARTIST has no copy of either (the count: 0x82382348 `lwz 0x1c`; the junction: this header's line 386 below).
    u32 GetEventJunctionCount() const { return muEventJunctionCount; }
    const EventJunction* GetEventJunction(u32 luEventJunctionIndex) const
    {
        CGS_ASSERT_AT(luEventJunctionIndex < GetEventJunctionCount(), "luEventJunctionIndex < GetEventJunctionCount()",
                      BRN_PROGRESSION_ARTIST_HEADER, 386);   // 0x823868F8, DriveThruManager::UnlockCarChallengeForCar
        return &GetEventJunctions()[luEventJunctionIndex];
    }
    // DWARF BrnProgressionData.h:99, header-inline: GameStateModule::CheckForAllEventsOfATypeFound carries its line 410 (0x82382388).
    const RaceEventData* GetOfflineEvent(u32 luEventJunctionIndex) const
    {
        CGS_ASSERT_AT(luEventJunctionIndex < GetEventJunctionCount(), "luEventJunctionIndex < GetEventJunctionCount()",
                      BRN_PROGRESSION_ARTIST_HEADER, 410);
        return GetEventJunctions()[luEventJunctionIndex].GetOfflineEvent();
    }

    // ---- Other X360-attested methods this header owns (bodies are separate TUs) ------------
    // lpBase is the resource's load base (ProgressionResourceType::FixUp 0x8267F490 passes the word at +0 of the
    // rw::Resource); both return nothing (0x8267F220 leaves r3 alone, PS3 symbol ProgressionData::FixDown(void*)).
    void FixUp(void* lpBase);
    void FixDown(void* lpBase);

    // ---- [progression wave: medals] ---------------------------------------------------------
    // Three accessors the licence/rank-up chain needs. All INLINE ON PURPOSE: the X360 emits no
    // standalone symbol for any of them (they are absent from scratch/func_index.tsv), and both
    // consumers carry them open-coded -- the same precedent as GetProgressionRankCount and
    // GetPersonality above. NO member is added and no layout moves.
    //
    // GetPlayerCarIdCount / GetPlayerCarId -- the rank-0 starting garage. ProgressionManager::
    // UnlockDefaultPlayerCars @0x8237BF98 reads muPlayerCarIdCount (+0x0C) as its loop bound and
    // `ldx` an 8-byte CgsID out of the +0x08 table TWICE per pass (@0x8237C020 and @0x8237C0AC),
    // which is exactly why the assert baked as BrnProgressionData.h:310 ("luIndex <
    // muPlayerCarIdCount", `li r5, 0x136`) appears twice per pass in that function's asm. THE
    // ASSERT IS THIS BODY'S -- callers must not restate it.
    //
    // FindOfflineEvent -- DWARF-attested (it is in the callee list the dwarfdump prints for
    // ProgressionManager::ClearMedalsOnRankUp, BrnProgressionManager.cpp:4247). That function
    // @0x823705D8 carries the whole scan open-coded at 0x823706AC..0x823706E4: count +0x1C, base
    // +0x18, 16-byte stride, `lwz 0(junction)` against the id, then `lwz 4(junction)` for the
    // OFFLINE event slot. It is a SCAN, not an indexed access, so it does not route through
    // GetEventJunction and carries no bound assert -- the console's does not either. A junction
    // whose offline slot is null answers null, and the caller owns the ":4372 lpEventData" assert.
    u32 GetPlayerCarIdCount() const { return muPlayerCarIdCount; }
    CgsID GetPlayerCarId(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muPlayerCarIdCount, "luIndex < muPlayerCarIdCount",
                      BRN_PROGRESSION_ARTIST_HEADER, 310);
        return TableFromSlot<CgsID>(muaPlayerCarIds)[luIndex];
    }
    const RaceEventData* FindOfflineEvent(u32 luEventID) const
    {
        // DWARF BrnProgressionData.h:427/:429: the loop index luIndex and a lpEventJunction local inside the loop.
        for (u32 luIndex = 0; luIndex < muEventJunctionCount; ++luIndex)
        {
            const EventJunction* lpEventJunction = &GetEventJunctions()[luIndex];
            if (lpEventJunction->GetID() == luEventID)
            {
                return lpEventJunction->GetOfflineEvent();
            }
        }
        return 0;
    }

    // DecFIGS BrnProgressionData.h:108. ARTIST 0x82501790–0x825017DC
    // uses the same junction scan and returns the online slot at +0x08.
    const RaceEventData* FindOnlineEvent(u32 luEventID) const
    {
        for (u32 luIndex = 0; luIndex < muEventJunctionCount; ++luIndex)
        {
            const EventJunction* lpEventJunction = &GetEventJunctions()[luIndex];
            if (lpEventJunction->GetID() == luEventID)
            {
                return lpEventJunction->GetOnlineEvent();
            }
        }
        return 0;
    }

private:
    // ========================================================================================
    // SERIALISED 32-BIT ARRAY-BASE SLOTS (corrected 2026-08-11).
    //
    // ProgressionData is the raw payload of PROGRESSION.DAT's single 0x1000E resource. Its nine
    // array bases are FILE-RELATIVE OFFSETS stored in FOUR-byte slots, which FixUp rebases by
    // adding the resource's 32-bit load base (CgsResource::GetLoadBase) -- so the record is
    // 0x50 bytes on the x64 host exactly as it is on the console. This is the same rule already
    // proven for VehicleListResource::muEntriesOffset / PlayerCarColours / the AttribSys vault.
    //
    // THE PREVIOUS DECLARATION WIDENED THEM TO HOST POINTERS AND WAS A LIVE CORRUPTION: it made
    // the record 0x98 bytes and moved every count word (muProgressionRankCount 0x14 -> 0x1C,
    // miRivalCount 0x2C -> 0x44, ...), so every accessor would have read a different field than
    // the one the shipped data holds.
    //
    // TWO INDEPENDENT PROOFS OF THE CONSOLE WIDTHS:
    //   * ProgressionData::FixDown @0x8267F220 reads the whole root as u32 WORDS -- `result[2]`,
    //     `result[4]`, `result[6]` ... `result[18]` are the nine bases and the odd words between
    //     them are the counts (20 words == 0x50).
    //   * tools/assets/bundles/progression_transcode.py ports the retail X360 bundle keeping every
    //     one of these widths, and its --verify contest reproduces EA's own little-endian port
    //     byte-for-byte over ~19.4 KB.
    //
    // Access is BY NAME through the private helpers below -- no raw offset arithmetic.
    // ========================================================================================
    u32 muVersionNumber;         // 0x00  (DWARF :249)  word 0
    u32 muSize;                  // 0x04  (DWARF :250)  word 1
    u32 muaPlayerCarIds;         // 0x08  (DWARF :252)  word 2   CgsID[]
    u32 muPlayerCarIdCount;      // 0x0C  (DWARF :253)  word 3

    u32 muaProgressionRanks;     // 0x10  (DWARF :255)  word 4   ProgressionRankData[]
    u32 muProgressionRankCount;  // 0x14  (DWARF :256)  word 5

    u32 muaEventJunctions;       // 0x18  (DWARF :258)  word 6   EventJunction[]
    u32 muEventJunctionCount;    // 0x1C  (DWARF :259)  word 7

    u32 muaEvents;               // 0x20  (DWARF :261)  word 8   RaceEventData[]
    u32 muEventCount;            // 0x24  (DWARF :262)  word 9

    u32 muaRivals;               // 0x28  (DWARF :264)  word 10  Rival[]
    s32 miRivalCount;            // 0x2C  (DWARF :265)  word 11

    u32 muaAIBalances;           // 0x30  (DWARF :267)  word 12  OpponentBalanceData[]
    u32 muAIBalanceCount;        // 0x34  (DWARF :268)  word 13

    u32 muaPersonalities;        // 0x38  (DWARF :270)  word 14  EventRacerPersonality[]
    u32 muPersonalityCount;      // 0x3C  (DWARF :271)  word 15

    u32 muaTrophyUnlocks;        // 0x40  (DWARF :273)  word 16  TrophyUnlockData[]
    u32 muTrophyUnlockCount;     // 0x44  (DWARF :274)  word 17

    u32 muaCarOpponentSet;       // 0x48  (DWARF :276)  word 18  CarOpponentSet[]
    u32 muCarOpponentsCount;     // 0x4C  (DWARF :277)  word 19

    // Serialised slot -> host address. Post-FixUp each slot holds the absolute address of its
    // table; the GameData heap is carved below 4 GB, which is the same guarantee
    // VehicleListResource::GetEntry and the ICE take dictionary already rely on.
    template <typename T>
    static T* TableFromSlot(u32 luSlot)
    {
        return reinterpret_cast<T*>(static_cast<uintptr_t>(luSlot));
    }

    ProgressionRankData*   GetProgressionRanks() const { return TableFromSlot<ProgressionRankData>(muaProgressionRanks); }
    EventJunction*         GetEventJunctions() const   { return TableFromSlot<EventJunction>(muaEventJunctions); }
    RaceEventData*         GetEvents() const           { return TableFromSlot<RaceEventData>(muaEvents); }
    Rival*                 GetRivals() const           { return TableFromSlot<Rival>(muaRivals); }
    OpponentBalanceData*   GetAIBalances() const       { return TableFromSlot<OpponentBalanceData>(muaAIBalances); }
    EventRacerPersonality* GetPersonalities() const    { return TableFromSlot<EventRacerPersonality>(muaPersonalities); }
    TrophyUnlockData*      GetTrophyUnlocks() const    { return TableFromSlot<TrophyUnlockData>(muaTrophyUnlocks); }
    CarOpponentSet*        GetCarOpponentSets() const  { return TableFromSlot<CarOpponentSet>(muaCarOpponentSet); }
};

// DecFIGS BrnProgressionData.h:482–483. ARTIST inlines the same range check at 0x8267686C and 0x8267689C.
inline const OpponentBalanceData* ProgressionData::GetAIBalanceGraph(u32 luIndex) const
{
    CGS_ASSERT_AT(luIndex < muAIBalanceCount, "luIndex < muAIBalanceCount",
                  "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\progression\\BrnProgressionData.h", 482);
    return &GetAIBalances()[luIndex];
}

// The 0x50 (80-byte) root ProgressionData::FixDown @0x8267F220 reads as 20 u32 words, and the
// root progression_transcode.py ports (SIZEOF['ROOT'] == 0x50). A host-pointer widening of any
// base slot breaks this.
CGS_STATIC_ASSERT((sizeof(ProgressionData) == 0x50), "BrnProgression::ProgressionData is an 0x50 serialised record");
}

#endif // BRN_PROGRESSION_DATA_H
