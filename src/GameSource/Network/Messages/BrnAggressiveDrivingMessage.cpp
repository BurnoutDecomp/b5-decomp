#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations

#include "GameSource/Network/Messages/BrnAggressiveDrivingMessage.h"
#include "GameSource/Network/BrnNetworkManager.h"          // BrnNetworkManager::PackOrUnpack (NetworkPlayerID field primitive)
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h" // CgsNetwork::Message + field primitives
#include "GameShared/GameClasses/Core/CgsAssert.h"         // CGS_ASSERT

#include <xtl.h>                                            // XMemCpy (Retrieve 0x8257E478)

// ARTIST's assert file string for this source (0x82086468).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Messages/BrnAggressiveDrivingMessage.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::AggressiveDrivingMessage::Construct            @ 0x82579CC8
//   BrnNetwork::AggressiveDrivingMessage::PackOrUnpack         @ 0x8257A8C0
//   BrnNetwork::AggressiveDrivingMessage::GetPackedMessageSize @ 0x8257AB20
//   BrnNetwork::AggressiveDrivingMessage::PrepareForSend       @ 0x8257E2D8
//   BrnNetwork::AggressiveDrivingMessage::Retrieve             @ 0x8257E430
// (GetName @ 0x827DE0A8 is inline in the header.)
//
// A CgsNetwork::Message subclass carrying up to KI_MAX_AGGRESSIVE_MOVES aggressive-move
// records (takedown/slam/shunt/etc.). Each record is 80 bytes (the mDirection Vector3 is
// 16-byte aligned), starting at +0x30 right after the miNumberOfAggressiveMoves count at
// +0x20. See the header for the record + message layout.

namespace BrnNetwork
{
    // Wire type id stamped onto the send (CgsNetwork::Message::PrepareForSend leType arg;
    // li r10, 0x11 -> mi8Type in the X360 PrepareForSend body).
    static const s32 KI_AGGRESSIVE_DRIVING_MESSAGE_TYPE = 17;

    // Record-count / per-field wire ranges (all inlined immediates in the X360 PackOrUnpack).
    static const s32 KI_MIN_AGGRESSIVE_MOVES      = 0;    // count range [0, KI_MAX_AGGRESSIVE_MOVES]
    static const s32 KI_MIN_AGGRESSIVE_MOVE_TYPE  = 0;    // move-type range [0, KI_MAX_AGGRESSIVE_MOVE_TYPE]

    // The direction vector quantises to 8 bits/axis with a magnitude bound of 1.01 (it is a
    // near-unit impact direction): r5 / r6 / r8 == 8, f1 == 1.01f (0x8201FDA0).
    static const s32 KI_AGGRESSIVE_DIRECTION_BITS       = 8;

    // muImpactScore quantises over the full byte range.
    static const s32 KI_MIN_IMPACT_SCORE = 0;
    static const s32 KI_MAX_IMPACT_SCORE = 255;

    void AggressiveDrivingMessage::Construct()
    {
        // Pure tail-call to the base initialiser (the X360 body is a single `b` -- no member
        // seeding of its own).
        CgsNetwork::Message::Construct();
    }

    s32 AggressiveDrivingMessage::GetPackedMessageSize()
    {
        // The X360 build sizes for the worst case: it pins the count to the array capacity and
        // clears each record's leading fields (move type -> TAKE_DOWN, takedown -> NONE(-1),
        // both player ids -> 0, both flags -> false), then defers to the base packer. Only the
        // six leading fields are written (the asm stores exactly rec+0x00/+0x04/+0x08/+0x0C and
        // the two bytes +0x10/+0x11); the remaining fields are not touched here.
        miNumberOfAggressiveMoves = KI_MAX_AGGRESSIVE_MOVES;

        for (s32 liIndex = 0; liIndex < miNumberOfAggressiveMoves; ++liIndex)
        {
            maAggressiveMoveDataArray[liIndex].meAggressiveMoveType      = E_AGGRESSIVE_MOVE_TAKE_DOWN;   // 0
            maAggressiveMoveDataArray[liIndex].meTakedownType            = BrnGameState::E_TAKEDOWN_NONE; // -1
            maAggressiveMoveDataArray[liIndex].mAggressorNetworkPlayerID = 0;
            maAggressiveMoveDataArray[liIndex].mVictimNetworkPlayerID    = 0;
            maAggressiveMoveDataArray[liIndex].mbMarkedMan               = false;
            maAggressiveMoveDataArray[liIndex].mbSettledScore            = false;
        }

        return CgsNetwork::Message::GetPackedMessageSize();
    }

    CgsNetwork::PackOrUnpackResult AggressiveDrivingMessage::PackOrUnpack()
    {
        // DWARF BrnAggressiveDrivingMessage.cpp:133 / :134 (liIndex, lxResult) and :140 / :141 (the two enum
        // temporaries). Each field status is OR-ed in by its own statement (PS3 lines 136..160). The float ranges
        // are literals: ARTIST loads them from the shared pool and keeps them in f23..f31 across the loop
        // (0x8257A914..0x8257A95C).
        s32 liIndex;
        CgsNetwork::PackOrUnpackResult lxResult;

        lxResult = CgsNetwork::Message::PackOrUnpack();
        lxResult |= CgsNetwork::Message::PackOrUnpack(&miNumberOfAggressiveMoves,
                                                      KI_MIN_AGGRESSIVE_MOVES, KI_MAX_AGGRESSIVE_MOVES);

        for (liIndex = 0; liIndex < miNumberOfAggressiveMoves; ++liIndex)
        {
            s32 liAggressiveMoveType;
            s32 liTakedownType;

            // The two enum fields go through the int primitive via a temporary, written back after it.
            liAggressiveMoveType = maAggressiveMoveDataArray[liIndex].meAggressiveMoveType;
            lxResult |= CgsNetwork::Message::PackOrUnpack(&liAggressiveMoveType,
                                                          KI_MIN_AGGRESSIVE_MOVE_TYPE, KI_MAX_AGGRESSIVE_MOVE_TYPE);
            maAggressiveMoveDataArray[liIndex].meAggressiveMoveType = static_cast<EAggressiveMoveType>(liAggressiveMoveType);

            liTakedownType = maAggressiveMoveDataArray[liIndex].meTakedownType;
            lxResult |= CgsNetwork::Message::PackOrUnpack(&liTakedownType,
                                                          BrnGameState::E_TAKEDOWN_NONE,
                                                          BrnGameState::E_TAKEDOWN_INTO_BUS);
            maAggressiveMoveDataArray[liIndex].meTakedownType = static_cast<BrnGameState::ETakedownType>(liTakedownType);

            // Aggressor / victim player ids through the NetworkPlayerID primitive.
            lxResult |= BrnNetworkManager::PackOrUnpack(this, &maAggressiveMoveDataArray[liIndex].mAggressorNetworkPlayerID);
            lxResult |= BrnNetworkManager::PackOrUnpack(this, &maAggressiveMoveDataArray[liIndex].mVictimNetworkPlayerID);

            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mbMarkedMan);
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mbSettledScore);

            // Impact direction (8 bits/axis, magnitude bound 1.01).
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mDirection,
                                                          KI_AGGRESSIVE_DIRECTION_BITS,
                                                          KI_AGGRESSIVE_DIRECTION_BITS,
                                                          1.01f /* 0x8201FDA0 */,
                                                          KI_AGGRESSIVE_DIRECTION_BITS);

            // Quantised scalar fields.
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mfMagnitude,
                                                          0.0f, 400000.0f /* 0x82085750 */, 10.0f);
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mfDuration,
                                                          0.0f, 15.0f, 0.05f);
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mfSteeringDirection,
                                                          -1.0f, 1.0f, 0.1f);
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].mfRecoveryTime,
                                                          0.0f, 10.0f, 0.1f);

            // Impact score (full byte range).
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maAggressiveMoveDataArray[liIndex].muImpactScore,
                                                          KI_MIN_IMPACT_SCORE, KI_MAX_IMPACT_SCORE);
        }

        return lxResult;
    }

    void AggressiveDrivingMessage::PrepareForSend(u16 lu16Frame, s32 liNumberOfAggressiveMoves,
                                                  AggressiveMoveData* lpMoves)
    {
        // Only stamp an unclaimed slot (the send pump re-queues by clearing VALID first).
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            return;
        }

        CGS_ASSERT_AT(liNumberOfAggressiveMoves >= 0, "liNumberOfAggressiveMoves >= 0", CGS_ARTIST_FILE, 76);
        CGS_ASSERT_AT(liNumberOfAggressiveMoves <= KI_MAX_AGGRESSIVE_MOVES,
                      "liNumberOfAggressiveMoves <= KI_MAX_AGGRESSIVE_MOVES", CGS_ARTIST_FILE, 77);

        miNumberOfAggressiveMoves = liNumberOfAggressiveMoves;   // stw +0x20

        // Copy in exactly the supplied records (X360: the 10 x 8-byte inner move per record).
        for (s32 liIndex = 0; liIndex < miNumberOfAggressiveMoves; ++liIndex)
        {
            maAggressiveMoveDataArray[liIndex] = lpMoves[liIndex];
        }

        // Stamp the message type (17) + send frame + mark valid through the base (the base
        // PrepareForSend body -- inlined here in the X360 image -- fires the KU16_INVALID_FRAME
        // assert at CgsMessage.h:594).
        CgsNetwork::Message::PrepareForSend(KI_AGGRESSIVE_DRIVING_MESSAGE_TYPE, lu16Frame);

        // This is an unreliable message: the X360 build asserts it never went reliable.
        CGS_ASSERT_AT(!IsReliable(), "!IsReliable()", CGS_ARTIST_FILE, 87);
    }

    bool AggressiveDrivingMessage::Retrieve(s32* lpiNumberOfAggressiveMoves, AggressiveMoveData* lpMoves)
    {
        // Nothing to hand back unless a received message is pending in this slot.
        // ARTIST 0x8257E454 branches to a trailing `return false` (0x8257E4CC): the copy-out is the body
        // of the valid test.
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            *lpiNumberOfAggressiveMoves = miNumberOfAggressiveMoves;   // *a2 = +0x20

            // Copy out exactly the received records (count * 80 bytes; the X360 computes count*80
            // as (count + count*4) << 4).
            XMemCpy(lpMoves, maAggressiveMoveDataArray,
                   static_cast<u32>(miNumberOfAggressiveMoves) * sizeof(AggressiveMoveData));

            // Consume the slot: clear VALID, then assert it is now invalid.
            mx8Flags &= ~CgsNetwork::KX8_FLAGS_VALID;
            CGS_ASSERT_AT(!IsMessageValid(),
                "!IsMessageValid()",
                CGS_ARTIST_FILE, 222 /* ARTIST 0x8257E4AC */);
            return true;
        }
        return false;
    }
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
