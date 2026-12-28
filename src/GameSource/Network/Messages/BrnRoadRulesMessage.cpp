#include "types.hpp"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Messages/BrnRoadRulesMessage.cpp"   // ARTIST 0x820858B4
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations

#include "GameSource/Network/Messages/BrnRoadRulesMessage.h"
#include "SharedClasses/StreetData/BrnChallengeData.h"                                    // BrnStreetData::ScoreList::KAI_MIN/MAX_SCORES, E_SCORE_TYPE_COUNT
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"                             // CgsDev::StrStream (PrepareForSend asserts)
#include <xtl.h>     // XMemCpy (PrepareForSend, Retrieve 0x8257EA50)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::RoadRulesMessage::GetPackedMessageSize @ 0x8257B7C8
//   BrnNetwork::RoadRulesMessage::PackOrUnpack         @ 0x8257B808
//   BrnNetwork::RoadRulesMessage::Retrieve             @ 0x8257EA08
//   BrnNetwork::RoadRulesMessage::Construct / PrepareForSend
// (GetName is inline in the header.)
//
// A CgsNetwork::ReliableMessage subclass carrying a batch of up to 10 road-rules score
// records. Each RoadRulesMessageData (24 bytes, home BrnNetworkSharedIO.h) holds a pair
// of score values (maScores[2] @ rec+0x00/+0x04, one per BrnStreetData::ScoreType), a
// 64-bit road-rules id (mu64RoadRulesID @ rec+0x08, not packed by these funcs), and the
// challenge/road index (mChallengeIndex @ rec+0x10). The record array sits at +0x28, the
// live count (miNumRoadRulesScores) at +0x118, and the street-data version
// (miStreetDataVersion) at +0x11C.
//
// FLAGGED placeholder dependency: the per-score-type quantiser ranges
// (BrnStreetData::ScoreList::KAI_MIN_SCORES / KAI_MAX_SCORES, X360 .data @ 0x820A764C /
// 0x820A7654) are committed as the accepted over-permissive placeholders in
// BrnChallengeData.cpp. PackOrUnpack routes each record's scores through those ranges by
// name, so the wire range here inherits that placeholder until a .data dump pins the
// literals. (The same two tables back the score packing here and in the sibling
// RoadRulesPersonalBestMessage TU.)

namespace BrnNetwork
{
    // File-scope constants (DWARF BrnRoadRulesMessage.cpp:25-26). The X360 build packs the
    // record count in [0, 10] (10 == the fixed array capacity) and the per-record road
    // index in [0, 64], with the street-data version in [0, 50] and asserted == 5.
    const s32 KI_MIN_ROAD_RULES_MESSAGE_ENTRIES = 0;
    const s32 KI_MIN_ROAD_RULES_ROAD_INDEX      = 0;

    static const s32 KI_MAX_ROAD_RULES_MESSAGE_ENTRIES = 10;   // li r8,0xA / cap of maRoadRulesMessageData
    static const s32 KI_MAX_ROAD_RULES_ROAD_INDEX      = 64;   // li r6,0x40
    static const s32 KI_MIN_STREET_DATA_VERSION        = 0;
    static const s32 KI_MAX_STREET_DATA_VERSION        = 50;   // li r6,0x32
    static const s32 KI_EXPECTED_STREET_DATA_VERSION   = 5;    // cmpwi r11,5

    // The reliable message type the road-rules scores travel as.
    static const s32 KI_ROAD_RULES_MESSAGE_TYPE = 26;

    // The player ids go invalid, then the message base resets (the same body as every
    // two-player-id message's Construct).
    void RoadRulesMessage::Construct()
    {
        mSendingPlayerID = KI_INVALID_PLAYER_ID;
        mRecvingPlayerID = KI_INVALID_PLAYER_ID;
        CgsNetwork::Message::Construct();
    }

    // Arm the message with a batch of 1..10 score records unless a previous batch is still
    // pending in this slot; the batch is stamped with this build's street-data version.
    void RoadRulesMessage::PrepareForSend(u16 lu16Frame, s32 liNumRoadRulesScores,
                                          RoadRulesMessageData* lpRoadRulesMessageData)
    {
        if (IsMessageValid())
        {
            return;
        }

        // Streamed asserts through the shared assert buffer (ARTIST 0x8257B690 / 0x8257B6EC; the
        // first text has no newline).
        CGS_ASSERT_STREAM_AT(liNumRoadRulesScores > 0,
                             "Trying to send 0 or less road rules: " << liNumRoadRulesScores,
                             CGS_ARTIST_FILE, 71);
        CGS_ASSERT_STREAM_AT(liNumRoadRulesScores <= KI_MAX_ROAD_RULES_MESSAGE_ENTRIES,
                             "Trying to send too many road rules: " << liNumRoadRulesScores << "\n",
                             CGS_ARTIST_FILE, 72);

        miNumRoadRulesScores = liNumRoadRulesScores;
        XMemCpy(maRoadRulesMessageData, lpRoadRulesMessageData,
                    static_cast<u32>(liNumRoadRulesScores) * sizeof(RoadRulesMessageData));
        miStreetDataVersion = KI_EXPECTED_STREET_DATA_VERSION;

        CgsNetwork::ReliableMessage::PrepareForSend(KI_ROAD_RULES_MESSAGE_TYPE, lu16Frame);
        CGS_ASSERT_AT(IsReliable(), "IsReliable()", CGS_ARTIST_FILE, 84);
    }

    // BrnNetwork::RoadRulesMessage::GetPackedMessageSize @ 0x8257B7C8
    // Sizes for the worst case: the count is pinned to the array capacity (10) and every record is
    // cleared (the scores and the challenge index are zeroed, the 64-bit road-rules id is left
    // untouched, matching the asm's three stores per record), then the street-data version is zeroed,
    // before deferring to the bare-ReliableMessage size query (identically folded with
    // TestConnectionMessage::GetPackedMessageSize).
    // The loops are DWARF's (BrnRoadRulesMessage.cpp:139 liIndex and, nested at :145, liScoreIndex over
    // the score types): the XDK unrolls the inner loop into the two stores ARTIST anchors on the record's
    // last field (r11 = this + 0x38). The earlier form with two plain stores anchored on the middle one.
    s32 RoadRulesMessage::GetPackedMessageSize()
    {
        miNumRoadRulesScores = KI_MAX_ROAD_RULES_MESSAGE_ENTRIES;   // stw 10, +0x118

        for (s32 liIndex = 0; liIndex < miNumRoadRulesScores; ++liIndex)
        {
            for (s32 liScoreIndex = 0; liScoreIndex < BrnStreetData::E_SCORE_TYPE_COUNT; ++liScoreIndex)
            {
                maRoadRulesMessageData[liIndex].maScores[liScoreIndex] = 0;   // rec+0x00 / +0x04
            }
            maRoadRulesMessageData[liIndex].mChallengeIndex = 0;   // rec+0x10
        }

        miStreetDataVersion = 0;   // stw 0, +0x11C

        // Tail call to the reliable-base size probe.
        return CgsNetwork::ReliableMessage::GetPackedMessageSize();
    }

    // BrnNetwork::RoadRulesMessage::PackOrUnpack @ 0x8257B808
    // (De)serialises the base reliable id, then the record count ([0, 10]); for each live
    // record it packs the pair of scores (each routed through its per-type
    // KAI_MIN/MAX_SCORES range) and the challenge/road index ([0, 64]); finally the
    // street-data version ([0, 50]). Every per-field status is OR-accumulated (0 == all
    // succeeded). After unpacking it asserts the received street-data version matches this
    // build's (== 5), warning that the players are running mismatched game versions.
    CgsNetwork::PackOrUnpackResult RoadRulesMessage::PackOrUnpack()
    {
        CgsNetwork::PackOrUnpackResult lxResult = CgsNetwork::ReliableMessage::PackOrUnpack();

        lxResult |= CgsNetwork::Message::PackOrUnpack(&miNumRoadRulesScores,
                                               KI_MIN_ROAD_RULES_MESSAGE_ENTRIES,
                                               KI_MAX_ROAD_RULES_MESSAGE_ENTRIES);

        for (s32 liIndex = 0; liIndex < miNumRoadRulesScores; ++liIndex)
        {
            for (s32 liScoreIndex = 0; liScoreIndex < BrnStreetData::E_SCORE_TYPE_COUNT; ++liScoreIndex)
            {
                lxResult |= CgsNetwork::Message::PackOrUnpack(&maRoadRulesMessageData[liIndex].maScores[liScoreIndex],
                                                       BrnStreetData::ScoreList::KAI_MIN_SCORES[liScoreIndex],
                                                       BrnStreetData::ScoreList::KAI_MAX_SCORES[liScoreIndex]);
            }

            lxResult |= CgsNetwork::Message::PackOrUnpack(&maRoadRulesMessageData[liIndex].mChallengeIndex,
                                                   KI_MIN_ROAD_RULES_ROAD_INDEX,
                                                   KI_MAX_ROAD_RULES_ROAD_INDEX);
        }

        lxResult |= CgsNetwork::Message::PackOrUnpack(&miStreetDataVersion,
                                               KI_MIN_STREET_DATA_VERSION,
                                               KI_MAX_STREET_DATA_VERSION);

        CGS_ASSERT_STREAM_AT(miStreetDataVersion == KI_EXPECTED_STREET_DATA_VERSION,
                   "Received street data from player with different street data version. You need to play the same versions of the game!\n", CGS_ARTIST_FILE, 200);

        return lxResult;
    }

    // BrnNetwork::RoadRulesMessage::Retrieve @ 0x8257EA08
    // Hands back the received score batch iff a message is pending in this slot: copies the
    // live count out, then bulk-copies exactly that many 24-byte records, and consumes the
    // slot by clearing the VALID flag.
    bool RoadRulesMessage::Retrieve(s32* lpiNumRoadRulesScores, RoadRulesMessageData* lpRoadRulesMessageData)
    {
        // ARTIST 0x8257EA2C branches to a trailing `return false` (0x8257EAA4): the copy-out is the body
        // of the valid test.
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            *lpiNumRoadRulesScores = miNumRoadRulesScores;   // *a2 = +0x118

            // Copy out exactly the received records (count * 24 bytes; the X360 computes
            // count*24 as (count + count*2) << 3).
            XMemCpy(lpRoadRulesMessageData, maRoadRulesMessageData,
                        static_cast<u32>(miNumRoadRulesScores) * sizeof(RoadRulesMessageData));

            // Consume the slot: clear VALID, then assert it is now invalid.
            mx8Flags &= ~CgsNetwork::KX8_FLAGS_VALID;
            CGS_ASSERT_AT(!CgsNetwork::ReliableMessage::IsMessageValid(),
                "!CgsNetwork::ReliableMessage::IsMessageValid()",
                "..\\..\\..\\GameSource\\Network/Messages/BrnRoadRulesMessage.cpp", 115 /* ARTIST 0x8257EA84 */);
            return true;
        }
        return false;
    }
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
