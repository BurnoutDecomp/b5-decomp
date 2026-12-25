#pragma once

// ============================================================================
// b5-decomp/src/GameSource/Network/Parameters/BrnNetworkRoadRulesData.h
// ============================================================================
// BrnNetwork::RoadRulesDownloadData and BrnNetwork::RoadRulesLocalPlayerDownloadedScores
// -- the two fixed-capacity road-rules score tables the server-download pipeline fills.
//
// SHAPE from DecFIGS DWARF (GameSource/Network/Parameters/BrnNetworkRoadRulesData.h)
// gated against the X360 binary. Both tables cap their score count at
// KI_MAX_DOWNLOAD_DATA == 40 (X360 asserts "liDownloadIndex < KI_MAX_DOWNLOAD_DATA" /
// "mData.miNumScores < KI_MAX_DOWNLOAD_DATA").
//
// X360 layout note: the DWARF spells RoadRulesDownloadData's player-name field as
// char[40][20] (a 20-byte PS3 name slot), but the X360 build addresses names at a
// 16-byte stride (`slwi r11,r31,4` == 16*index in GetRoadRulesDataForDownloadIndex
// @ 0x82541708 and SetDownloadedRoadRulesData @ 0x82580810). The X360 asm is
// authoritative, so the on-X360 name slot is 16 bytes (the same 16-vs-20 PlayerName
// width divergence seen elsewhere in this codebase). The two parallel int32 arrays then
// land at exactly 16*40 == 0x280 (maiScoreTypes) and 0x320 (maiQuantisedScore), and the
// count word miNumScores at +0x3C0 -- matching the X360 displacements
// (`4*(index+160)` == +0x280, `4*(index+200)` == +0x320, `lwz 0x3C0(rN)`).
// ============================================================================

#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // committed home of `typedef u64 CgsID`
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (inline row accessors)

// ARTIST's recorded path of this header (found through an include directory: ..\..\..\GameSource\...).
#define CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE "..\\..\\..\\GameSource\\Network/Parameters/BrnNetworkRoadRulesData.h"

namespace BrnNetwork
{
    // BrnNetworkRoadRulesData.h:31 -- max score rows the upload table holds.
    const s32 KI_MAX_UPLOAD_DATA = 15;

    // BrnNetworkRoadRulesData.h:32 -- max score rows either download table holds.
    const s32 KI_MAX_DOWNLOAD_DATA = 40;

    // BrnNetworkRoadRulesData.h:179 -- the fixed "is this real download data" stamp length.
    const s32 KI_DOWNLOAD_DATA_PATTERN_LENGTH = 123;

    // On-X360 fixed name slot width (16 bytes; the DWARF's 20 is the PS3 width).
    const s32 KI_ROAD_RULES_NAME_LENGTH = 16;

    // ------------------------------------------------------------------------
    // RoadRulesUploadData -- the local player's road-rules scores queued for upload:
    // up to KI_MAX_UPLOAD_DATA (15) {car-id, record-index, quantised-score} rows, plus
    // the 64-bit unique road-rules id. SHAPE from DecFIGS DWARF
    // (BrnNetworkRoadRulesData.h:47), with offsets confirmed against the X360 ARTIST asm
    // in BrnNetwork::ServerInterfaceCustomCommands::SetRoadRulesForLocalPlayer @ 0x8258F3E0:
    //   maCarIDs        u64[15] @ +0x00   (`ld r3, 0(r28)`, r28 strides +8)
    //   mu64RoadRulesID u64     @ +0x78   (`ld r30, 0x78(r25)` -> GetUniqueID)
    //   maiRecordIndices s32[15]@ +0x80   (`lwz r6, 0(r30)`, r30 = a2+0x80, strides +4)
    //   maiQuantisedScore s32[15]@ +0xBC  (`lwz r6, 0x3C(r30)`)
    //   miNumScores     s32     @ +0xF8   (`lwz r11, 0xF8(r25)` -> GetNumScores)
    // ------------------------------------------------------------------------
    class RoadRulesUploadData
    {
    public:
        // BrnNetworkRoadRulesData.h:53 -- reset the table and stamp the road-rules id.
        void Construct(u64 lu64RoadRulesID);

        // BrnNetworkRoadRulesData.h:60 -- append one {record-index, score, car-id} row.
        bool SetScoreData(s32 liRecordIndex, s32 liQuantisedScore, CgsID lCarID);

        // Header-inline accessors: no standalone console body. The inlined copies in
        // ServerInterfaceCustomCommands::SetRoadRulesForLocalPlayer read the members directly and
        // fire the "liIndex < miNumScores" range assert before each per-row read.
        s32 GetNumScores() { return miNumScores; }

        // The asserts read the lines ARTIST records for them (SetRoadRulesForLocalPlayer 0x8258F3E0:
        // 269 / 289 / 309, the header's own path); the PS3 DWARF places the accessors at :69 / :74 / :79.
        s32 GetScoreValue(s32 liIndex)
        {
            CGS_ASSERT_AT(liIndex < miNumScores, "liIndex < miNumScores",
                          CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE, 269);
            return maiQuantisedScore[liIndex];
        }

        s32 GetRecordIndex(s32 liIndex)
        {
            CGS_ASSERT_AT(liIndex < miNumScores, "liIndex < miNumScores",
                          CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE, 289);
            return maiRecordIndices[liIndex];
        }

        CgsID GetCarID(s32 liIndex)
        {
            CGS_ASSERT_AT(liIndex < miNumScores, "liIndex < miNumScores",
                          CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE, 309);
            return maCarIDs[liIndex];
        }

        // The unique road-rules id stamped at Construct.
        u64 GetUniqueID() { return mu64RoadRulesID; }

    private:
        CgsID maCarIDs[KI_MAX_UPLOAD_DATA];           // +0x00
        u64   mu64RoadRulesID;                        // +0x78
        s32   maiRecordIndices[KI_MAX_UPLOAD_DATA];   // +0x80
        s32   maiQuantisedScore[KI_MAX_UPLOAD_DATA];  // +0xBC
        s32   miNumScores;                            // +0xF8
    };
    CGS_STATIC_ASSERT((sizeof(RoadRulesUploadData) >= 0xFC),
                  "RoadRulesUploadData must cover miNumScores @ +0xF8");

    // ------------------------------------------------------------------------
    // RoadRulesDownloadData -- the leaderboard rows downloaded for one road: up to 40
    // {player-name, score-type, quantised-score} rows. sizeof(mData) == 0x3C4; the
    // owning struct then carries a 123-byte validity pattern. Names are stored as a
    // fixed 16*40 block; the two score arrays are 40 int32 words each.
    // ------------------------------------------------------------------------
    class RoadRulesDownloadData
    {
    public:
        // BrnNetworkRoadRulesData.h:120 -- build the fixed validity pattern and empty the
        // table (the custom-commands HandleIncomingMessage constructs one on the stack
        // before the fill).
        void Construct();

        // DownloadData mirrors the DWARF nested struct (BrnNetworkRoadRulesData.h:166).
        struct DownloadData
        {
            char maPlayerNames[KI_MAX_DOWNLOAD_DATA][KI_ROAD_RULES_NAME_LENGTH]; // +0x000 (16*40 == 0x280)
            s32  maiScoreTypes[KI_MAX_DOWNLOAD_DATA];                            // +0x280
            s32  maiQuantisedScore[KI_MAX_DOWNLOAD_DATA];                        // +0x320
            s32  miNumScores;                                                    // +0x3C0
        };

        // X360 0x82541708 -- read row liDownloadIndex out into the caller's score-type /
        // quantised-score words and copy its name (<=16 chars) into lpName. Asserts the
        // index is in [0, KI_MAX_DOWNLOAD_DATA) and < miNumScores, and that the stored
        // name fits the 16-byte slot.
        void GetRoadRulesDataForDownloadIndex(s32 liDownloadIndex, char* lpName,
                                              s32* lpScoreType, s32* lpQuantisedScore);

        // X360 0x82580810 -- append a downloaded row (name + score-type + quantised
        // score) at miNumScores and bump the count. Asserts there is room
        // (miNumScores < KI_MAX_DOWNLOAD_DATA) and that the name fits the 16-byte slot.
        void SetDownloadedRoadRulesData(char* lpName, s32 liScoreType, s32 liQuantisedScore);

        // Header-inline: the road-rules download callback reads the row count directly.
        s32 GetNumScores() { return mData.miNumScores; }

    private:
        DownloadData mData;                                  // +0x000
        char         macPattern[KI_DOWNLOAD_DATA_PATTERN_LENGTH]; // +0x3C4
    };
    CGS_STATIC_ASSERT((sizeof(RoadRulesDownloadData) >= 0x3C4 + KI_DOWNLOAD_DATA_PATTERN_LENGTH),
                  "RoadRulesDownloadData must cover mData (0x3C4) + macPattern (123)");

    // ------------------------------------------------------------------------
    // RoadRulesLocalPlayerDownloadedScores -- the local player's own downloaded scores
    // for one road-rules id: two parallel int32[40] arrays (score, score-type), the
    // 64-bit road-rules id, and the live row count. miNumScores lands at +0x148
    // (DWORD index 82) -- matching the X360 `lwz 0x148(rN)`; the 8 bytes at +0x140 are
    // the mu64RoadRulesID, which is why miNumScores is two dwords past the second array.
    // ------------------------------------------------------------------------
    class RoadRulesLocalPlayerDownloadedScores
    {
    public:
        // BrnNetworkRoadRulesData.h:200 -- stamp the table with its road-rules id and reset
        // the row count to 0. Inlined where the custom-commands HandleIncomingMessage stamps
        // a stack instance with the parsed id before the fill.
        void Construct(u64 lu64RoadRulesID)
        {
            miNumScores     = 0;
            mu64RoadRulesID = lu64RoadRulesID;
        }

        // X360 0x825418B0 -- read row liDownloadIndex out into the caller's score-type
        // and score words. Asserts the index is in [0, KI_MAX_DOWNLOAD_DATA) and
        // < miNumScores.
        void GetRoadRulesDataForDownloadIndex(s32 liDownloadIndex, s32* lpScoreType,
                                              s32* lpScore);

        // X360 0x82580978 -- append a downloaded row (score-type + score) at miNumScores
        // and bump the count. Asserts there is room (miNumScores < KI_MAX_DOWNLOAD_DATA).
        void SetDownloadedRoadRulesData(s32 liScoreType, s32 liScore);

        // Header-inline accessors: the local download callback reads the members directly.
        s32 GetNumScores() { return miNumScores; }
        u64 GetRoadRulesID() { return mu64RoadRulesID; }

    private:
        s32 maiScores[KI_MAX_DOWNLOAD_DATA];      // +0x000
        s32 maiScoreTypes[KI_MAX_DOWNLOAD_DATA];  // +0x0A0
        u64 mu64RoadRulesID;                       // +0x140
        s32 miNumScores;                           // +0x148
    };
    CGS_STATIC_ASSERT((sizeof(RoadRulesLocalPlayerDownloadedScores) == 0x150),
                  "RoadRulesLocalPlayerDownloadedScores layout (miNumScores @ +0x148)");
}

#undef CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE

#ifndef CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2
#define CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2 "..\\..\\..\\GameSource\\Network/Parameters/BrnNetworkRoadRulesData.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnNetwork {
// X360 0x82541708.
inline void RoadRulesDownloadData::GetRoadRulesDataForDownloadIndex(s32 liDownloadIndex, char* lpName,
                                                             s32* lpScoreType, s32* lpQuantisedScore)
{
    // Three index preconditions (the X360 fires each independently before any read).
    CGS_ASSERT_AT(liDownloadIndex >= 0, "liDownloadIndex >= 0", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 400);
    CGS_ASSERT_AT(liDownloadIndex < KI_MAX_DOWNLOAD_DATA, "liDownloadIndex < KI_MAX_DOWNLOAD_DATA", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 401);
    CGS_ASSERT_AT(liDownloadIndex < mData.miNumScores, "liDownloadIndex < mData.miNumScores", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 402);

    // Score words first (the X360 stores *a4/*a5 before the name copy):
    //   *lpScoreType      = maiScoreTypes[index]     (+0x280 array)
    //   *lpQuantisedScore = maiQuantisedScore[index] (+0x320 array)
    *lpScoreType      = mData.maiScoreTypes[liDownloadIndex];
    *lpQuantisedScore = mData.maiQuantisedScore[liDownloadIndex];

    // Name copy: assert the stored name fits the 16-byte slot, then strncpy 16 bytes.
    char* lpStored = mData.maPlayerNames[liDownloadIndex];
    CgsCore::StrnCpy(lpName, lpStored, KI_ROAD_RULES_NAME_LENGTH);   // CgsStringUtils.h:55 (ARTIST 0x82541890)
}

// X360 0x82580810.
inline void RoadRulesDownloadData::SetDownloadedRoadRulesData(char* lpName, s32 liScoreType, s32 liQuantisedScore)
{
    // Room precondition.
    CGS_ASSERT_AT(mData.miNumScores < KI_MAX_DOWNLOAD_DATA, "mData.miNumScores < KI_MAX_DOWNLOAD_DATA", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 425);

    // The X360 computes the name-slot pointer (16 * miNumScores + base) BEFORE the
    // strlen/assert; the strncpy of the incoming name happens before the score stores.
    char* lpSlot = mData.maPlayerNames[mData.miNumScores];
    CgsCore::StrnCpy(lpSlot, lpName, KI_ROAD_RULES_NAME_LENGTH);   // CgsStringUtils.h:55

    // Score stores into the two parallel arrays at the current count, then bump it.
    mData.maiScoreTypes[mData.miNumScores]     = liScoreType;
    mData.maiQuantisedScore[mData.miNumScores] = liQuantisedScore;
    ++mData.miNumScores;
}

// X360 0x825418B0.
inline void RoadRulesLocalPlayerDownloadedScores::GetRoadRulesDataForDownloadIndex(s32 liDownloadIndex,
                                                                            s32* lpScoreType, s32* lpScore)
{
    CGS_ASSERT_AT(liDownloadIndex >= 0,
        "liDownloadIndex >= 0", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 481 /* ARTIST 0x825418E4 */);
    CGS_ASSERT_AT(liDownloadIndex < KI_MAX_DOWNLOAD_DATA,
        "liDownloadIndex < KI_MAX_DOWNLOAD_DATA", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 482 /* ARTIST 0x82541908 */);

    CGS_ASSERT_AT(liDownloadIndex < miNumScores,
        "liDownloadIndex < miNumScores", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 483 /* ARTIST 0x82541930 */);


    // *lpScoreType = maiScoreTypes[index] (the +0xA0 array == v5[index+40]);
    // *lpScore     = maiScores[index]     (the +0x00 array == v5[index]).
    *lpScoreType = maiScoreTypes[liDownloadIndex];
    *lpScore     = maiScores[liDownloadIndex];
}

// X360 0x82580978.
inline void RoadRulesLocalPlayerDownloadedScores::SetDownloadedRoadRulesData(s32 liScoreType, s32 liScore)
{
    CGS_ASSERT_AT(miNumScores < KI_MAX_DOWNLOAD_DATA,
        "miNumScores < KI_MAX_DOWNLOAD_DATA", CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE2, 503 /* ARTIST 0x825809A4 */);


    // v3[v3[82]+40] = a2 -> maiScoreTypes[miNumScores] = liScoreType;
    // v3[v3[82]++]  = a3 -> maiScores[miNumScores]     = liScore; then bump the count.
    maiScoreTypes[miNumScores] = liScoreType;
    maiScores[miNumScores]     = liScore;
    ++miNumScores;
}
}
