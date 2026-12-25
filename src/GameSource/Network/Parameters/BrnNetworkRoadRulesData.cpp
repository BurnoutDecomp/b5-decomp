// ============================================================================
// b5-decomp/src/GameSource/Network/Parameters/BrnNetworkRoadRulesData.cpp
// ============================================================================
// BrnNetwork::RoadRulesDownloadData / RoadRulesLocalPlayerDownloadedScores accessors.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (gated against the DWARF shape). Each
// accessor is a bounds/precondition-checked read or append over the fixed score tables;
// every X360 store is reproduced store-for-store at its exact offset (16-byte name slot,
// 4-byte score words, the +0x3C0 / +0x148 count words).
//
//   RoadRulesDownloadData::GetRoadRulesDataForDownloadIndex  @ 0x82541708
//   RoadRulesDownloadData::SetDownloadedRoadRulesData        @ 0x82580810
//   RoadRulesLocalPlayerDownloadedScores::GetRoadRulesDataForDownloadIndex @ 0x825418B0
//   RoadRulesLocalPlayerDownloadedScores::SetDownloadedRoadRulesData       @ 0x82580978
//
// The X360 name copy is a manual strlen loop + a "String too long" precondition assert
// (the inlined CgsStringUtils CopyString guard, CgsStringUtils.h:55) followed by a plain
// strncpy(dest, src, 16); reproduced faithfully here.

#include "GameSource/Network/Parameters/BrnNetworkRoadRulesData.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                  // CgsCore::SPrintf (Construct's pattern)
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"   // BrnGameState::KI_MAX_CHALLENGES
#include "SharedClasses/StreetData/BrnChallengeData.h"                   // BrnStreetData::E_SCORE_TYPE_COUNT

#include <cstring>  // std::strlen / std::strncpy (the name copy) / std::strncat (Construct)
#define CGS_ARTIST_BRNNETWORKROADRULESDATA_H_FILE "..\\..\\..\\GameSource\\Network/Parameters/BrnNetworkRoadRulesData.h"
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Parameters/BrnNetworkRoadRulesData.h".

static const char KAC_ARTIST_ASSERT_SOURCE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/Parameters/BrnNetworkRoadRulesData.cpp";

namespace BrnNetwork
{

// Build the validity pattern (one "16s" per name slot, then "l*") and empty the table.
void RoadRulesDownloadData::Construct()
{
    macPattern[0] = 0;
    for (s32 liIndex = 0; liIndex < KI_MAX_DOWNLOAD_DATA; ++liIndex)
    {
        char lacField[4];
        CgsCore::SPrintf(lacField, sizeof(lacField), "%ds", KI_ROAD_RULES_NAME_LENGTH);
        std::strncat(macPattern, lacField, KI_DOWNLOAD_DATA_PATTERN_LENGTH);
    }
    std::strncat(macPattern, "l*", KI_DOWNLOAD_DATA_PATTERN_LENGTH);
    mData.miNumScores = 0;
}

// Stamp the batch with its road-rules id and empty it.
void RoadRulesUploadData::Construct(u64 lu64RoadRulesID)
{
    mu64RoadRulesID = lu64RoadRulesID;
    miNumScores     = 0;
}

// Append one {record-index, score, car-id} row; returns true once the batch is full.
bool RoadRulesUploadData::SetScoreData(s32 liRecordIndex, s32 liQuantisedScore, CgsID lCarID)
{
    CGS_ASSERT_AT(liRecordIndex >= 0,
        "liRecordIndex >= 0", KAC_ARTIST_ASSERT_SOURCE, 61 /* ARTIST 0x82584964 */);
    CGS_ASSERT_AT(liRecordIndex < BrnGameState::KI_MAX_CHALLENGES * BrnStreetData::E_SCORE_TYPE_COUNT,
        "liRecordIndex < BrnGameState::KI_MAX_CHALLENGES * BrnStreetData::E_SCORE_TYPE_COUNT",
            KAC_ARTIST_ASSERT_SOURCE, 62 /* ARTIST 0x82584988 */);

    CGS_ASSERT_AT(miNumScores >= 0,
        "miNumScores >= 0", KAC_ARTIST_ASSERT_SOURCE, 63 /* ARTIST 0x825849B0 */);
    CGS_ASSERT_AT(miNumScores < KI_MAX_UPLOAD_DATA,
        "miNumScores < KI_MAX_UPLOAD_DATA",
            KAC_ARTIST_ASSERT_SOURCE, 64 /* ARTIST 0x825849D8 */);


    maiRecordIndices[miNumScores]  = liRecordIndex;
    maiQuantisedScore[miNumScores] = liQuantisedScore;
    maCarIDs[miNumScores]          = lCarID;
    ++miNumScores;

    return miNumScores == KI_MAX_UPLOAD_DATA;
}

}
