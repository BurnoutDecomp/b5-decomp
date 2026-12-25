#pragma once

// ===================================================================================
// BrnGui::GuiEventOnlinePostEvent  -- owning header
//   b5-decomp/src/GameSource/Gui/Events/BrnGuiEventOnlinePostEvent.h
//
// The online post-event GUI event: the snapshot the online "instant results" screen
// consumes (BrnGui::OnlineInstantResultsState, BrnOnlineInstantResults.h). It carries
// a small fixed header, an array of eight per-result records (each holding a result
// time and a block of scalar/flag fields -- the screen's name/time table cells are
// populated from these by OnlineInstantResultsState::PopulateNameAndTimeTableCells),
// the six awards handed out (maOnlineAwards: award id, the awarded car, the award's
// variable -- OnlineInstantResultsState::FillOutTicker reads them), and the three counts
// (players in the event, players who finished, awards given).
//
// Layout proven store-for-store from BURNOUT_X360_ARTIST.XEX:
//   * Clear     @0x82481EA0 - zero/seed loop. r3+0x28 anchor (== record[0]+4),
//                stride 0x38 (56 bytes), 8 reps; per record writes index@+0x00 = -1,
//                f32@+0x04 = 0, a CgsSystem::Time@+0x08 via Time::SetFloatVal(0.0),
//                f32@+0x10 = 0, words@+0x18/+0x1C/+0x20/+0x24/+0x28 = 0 and
//                bytes@+0x34/+0x35/+0x36 = 0 (it leaves +0x14/+0x2C/+0x30 untouched).
//                Then a second loop (r3+0x1E8 anchor, stride 0x0C, 6 reps) writes each
//                award {-1, -1, 0}, and finally zeroes the three counts
//                @+0x22C/+0x230/+0x234.
//   * operator= @0x82489D28 - member-wise copy of the whole 0x238-byte object: the
//                9-word header (+0x00..+0x20), the eight 56-byte records (anchors
//                +0x24, +0x5C, +0x94, +0xCC, +0x104, +0x13C, +0x174, +0x1AC; each copied
//                word@0, f32@4, word@8, f32@0xC, f32@0x10, words@0x14..0x30,
//                bytes@0x34/0x35/0x36), the six 12-byte awards (+0x1E4, +0x1F0, +0x1FC,
//                +0x208, +0x214, +0x220) and the three counts (+0x22C/+0x230/+0x234).
//
// The records' inner field roles beyond width/offset are not recovered from the asm;
// fields are named by their observed width/role (the +0x08 CgsSystem::Time is the result
// time, set with Time::SetFloatVal in Clear). All members are accessed by name. The
// committed CgsSystem::Time value type is reused by name.
// ===================================================================================

#include "types.hpp"
#include "GameShared/GameClasses/System/Timer/CgsTime.h"   // CgsSystem::Time

namespace BrnGui
{
    class GuiEventOnlinePostEvent
    {
    public:
        // Number of per-result records (X360 Clear loop = 8 reps, stride 0x38).
        static const s32 KI_NUM_RECORDS = 8;
        // Number of awards (maOnlineAwards[6]; Clear's second loop = 6 reps, stride 0x0C).
        static const s32 KI_NUM_ONLINE_AWARDS = 6;

        // AddGuiEvent<GuiEventOnlinePostEvent> @0x823D1240 -> AddEvent(&event, 318, 568).
        s32 GetEventType() const { return 318; }

        // One per-result record (56 bytes; X360 stride 0x38). Offsets are relative to the
        // record base. Clear seeds meActiveRaceCarIndex = -1, mfFinishingTime = 0, mFinishingTime = 0 and mfDistanceFromFinish = 0
        // plus the trailing scalar/byte fields; the copy proves the full 0x37-byte extent.
        struct Record
        {
            // Names/types: DWARF GuiEventOnlinePostEvent::OnlinePlayer (BrnGuiEventTypeDefs.h:2276-
            // 2291), each corroborated by the producer's getter (GameBridgeGameStateToX) and the
            // consumers' assert texts ("lpOnlinePlayer->meActiveRaceCarIndex >= ..."). +0x14 has no
            // PS3 counterpart (the producer stores GetOnlineStuntScore there); the +0x28..+0x30 words
            // are read by SetAptData as landmarks reached, landmarks left and the running total.
            s32             meActiveRaceCarIndex;   // +0x00  DWARF :2278 (Clear -> -1)
            f32             mfFinishingTime;        // +0x04  DWARF :2279 (Clear -> 0.0f)
            CgsSystem::Time mFinishingTime;         // +0x08  DWARF :2280 (Clear -> SetFloatVal(0.0f))
            f32             mfDistanceFromFinish;   // +0x10  DWARF :2281 (Clear -> 0.0f)
            u32             muValue14;              // +0x14  X360-only (copied by operator=; Clear leaves it)
            s32             miPointsFromThisRound;  // +0x18  DWARF :2282 (Clear -> 0)
            s32             miResultsTablePosition; // +0x1C  DWARF :2283 (Clear -> 0; signed: cmpw @0x82483DB8)
            s32             miTotalPoints;          // +0x20  DWARF :2284 (Clear -> 0)
            s32             miEliminations;         // +0x24  DWARF :2285 (Clear -> 0)
            s32             miLandmarksVisited;           // +0x28  DWARF :2286 (Clear -> 0; signed: cmpwi @0x8248AAD8)
            s32             miLandmarksNotVisited;        // +0x2C  DWARF :2287 (cmpwi @0x8248AA80; copied by operator=; Clear leaves it)
            s32             miCumulativeLandmarksVisited; // +0x30  DWARF :2288 (copied by operator=; Clear leaves it)
            bool            mbHasTimedOut;          // +0x34  DWARF :2289 (Clear -> 0)
            bool            mbHasDisconnected;      // +0x35  DWARF :2290 (Clear -> 0)
            bool            mbWasEliminated;        // +0x36  DWARF :2291 (Clear -> 0)
        };

        // One award (OnlineAward, BrnGuiEventTypeDefs.h; the six +0x1E4.. blocks
        // in operator=). Clear seeds {-1, -1, 0}.
        struct OnlineAward
        {
            s32 meOnlineAwardID;              // +0x00  BrnGameState::EOnlineAwardID (Clear -> -1, none)
            s32 mePlayerActiveRaceCarIndex;   // +0x04  EActiveRaceCarIndex of the winner (Clear -> -1)
            s32 miAwardVariable;              // +0x08  the award's count/value (Clear -> 0)
        };

        // 9-word header (X360 +0x00..+0x20). Not touched by Clear; copied by
        // operator=. Its field breakdown is not recovered from the asm, so it is modelled
        // as the nine words the copy moves (honest placeholder -- the words are the X360
        // fact; the inner names are not).
        u32         maHeader[9];                        // +0x00 .. +0x23

        Record      maRecords[KI_NUM_RECORDS];          // +0x24 .. +0x1E3 (8 * 0x38)

        OnlineAward maOnlineAwards[KI_NUM_ONLINE_AWARDS];   // +0x1E4 .. +0x22B (6 * 0x0C)

        // BrnGuiEventTypeDefs.h, zeroed by Clear and copied by operator=.
        s32         miNumPlayersInEvent;                // +0x22C
        s32         miNumPlayersFinishedEvent;          // +0x230
        s32         miNumAwardsGiven;                   // +0x234

        // @0x82481EA0 - zero/seed the event: per record set index = -1, the two floats and
        // the result time to 0 and the scalar/flag tail to 0; seed each award to
        // {-1, -1, 0}; zero the three counts.
        void Clear();
    };

    // Layout pins from the X360 store/copy sequence (object is 0x238 bytes).
    CGS_STATIC_ASSERT((sizeof(GuiEventOnlinePostEvent::Record) == 0x38),
                  "GuiEventOnlinePostEvent::Record must be 56 bytes (X360 stride 0x38)");
    CGS_STATIC_ASSERT((sizeof(GuiEventOnlinePostEvent::OnlineAward) == 0x0C),
                  "GuiEventOnlinePostEvent::OnlineAward must be 12 bytes (console stride 0x0C)");
    CGS_STATIC_ASSERT((sizeof(GuiEventOnlinePostEvent) == 0x238),
                  "GuiEventOnlinePostEvent must be 0x238 bytes (X360 layout)");
}


namespace BrnGui {
    // @0x82481EA0
    inline void GuiEventOnlinePostEvent::Clear()
    {
        // DWARF BrnGuiEventTypeDefs.h:2319 lists ONE local, liIndex, for both loops (no record reference). ARTIST zeroes
        // the three counts first (0x82481EC8..0x82481ED4), then walks the records: r3+0x28 anchor
        // (== maRecords[0].mfFinishingTime), stride 0x38, 8 reps. Per record the binary writes index@+0x00 = -1,
        // f32@+0x04 = 0, the CgsSystem::Time @+0x08 via Time::SetFloatVal(0.0f), f32@+0x10 = 0, the words
        // @+0x18/+0x1C/+0x20/+0x24/+0x28 = 0 and the bytes @+0x34/+0x35/+0x36 = 0. It leaves +0x14/+0x2C/+0x30
        // untouched, so those are not reset here.
        miNumPlayersInEvent       = 0;  // +0x22C
        miNumPlayersFinishedEvent = 0;  // +0x230
        miNumAwardsGiven          = 0;  // +0x234

        s32 liIndex;
        for (liIndex = 0; liIndex < KI_NUM_RECORDS; ++liIndex)
        {
            maRecords[liIndex].meActiveRaceCarIndex   = -1;     // +0x00  (stw r28=-1)
            maRecords[liIndex].mfFinishingTime = 0.0f;   // +0x04  (stfs f31=0.0)
            maRecords[liIndex].mFinishingTime.SetFloatVal(0.0f); // +0x08 (CgsSystem::Time::SetFloatVal)
            maRecords[liIndex].mfDistanceFromFinish = 0.0f;   // +0x10  (stfs f31=0.0)
            maRecords[liIndex].miPointsFromThisRound = 0;      // +0x18  (stw r30=0)
            maRecords[liIndex].miResultsTablePosition = 0;      // +0x1C  (stw r30=0)
            maRecords[liIndex].miTotalPoints = 0;      // +0x20  (stw r30=0)
            maRecords[liIndex].mbHasTimedOut  = 0;      // +0x34  (stb r30=0)
            maRecords[liIndex].mbHasDisconnected  = 0;      // +0x35  (stb r30=0)
            maRecords[liIndex].miEliminations = 0;      // +0x24  (stw r30=0)
            maRecords[liIndex].mbWasEliminated  = 0;      // +0x36  (stb r30=0)
            maRecords[liIndex].miLandmarksVisited = 0;      // +0x28  (stw r30=0)
        }

        // Second loop: anchored at +0x1E8 (== maOnlineAwards[0].mePlayerActiveRaceCarIndex),
        // stride 0x0C, 6 reps. Per award writes {id = -1, car = -1, variable = 0}.
        for (liIndex = 0; liIndex < KI_NUM_ONLINE_AWARDS; ++liIndex)
        {
            maOnlineAwards[liIndex].meOnlineAwardID            = -1;  // +0x00
            maOnlineAwards[liIndex].mePlayerActiveRaceCarIndex = -1;  // +0x04
            maOnlineAwards[liIndex].miAwardVariable            = 0;   // +0x08
        }
    }
}
