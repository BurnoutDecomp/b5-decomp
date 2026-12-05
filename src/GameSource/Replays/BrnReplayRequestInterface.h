#pragma once

// Canonical home for BrnReplays::ReplayIO::RequestInterface.
// DWARF home: GameSource/Replays/BrnReplayRequestInterface.h:46.
//
// A replay-IO request interface: a fixed array of BaseSerialiser* slots, one per
// serialiser id. Mirrors the committed BrnReplays::ReplayIO::StatusInterface small
// struct pattern (see BrnReplayStatusInterface.h). Each per-frame IO buffer holds
// one of these; Append() merges another interface's registered serialisers into
// this one (OR of the pointer slots) and RegisterSerialiser() installs a serialiser
// into the slot keyed by its id.
//
// LAYOUT (X360 asm authoritative):
//   @0x00  BaseSerialiser* mapSerialisers[KI_MAX_SERIALISERS]   (KI_MAX_SERIALISERS == 11)
//   sizeof == 11 * 4 == 0x2C
//
// X360-vs-DWARF discrepancy (X360 asm wins per project rule):
//   * Array size / id count: the reference PS3 source (BrnReplayShared.h) declares
//     KI_MAX_SERIALISERS == E_ID_COUNT == 5 and mapSerialisers[5]. The X360 build
//     uses ELEVEN slots:
//       - Append @0x823A6868 initialises its loop counter to 11 (`li r21, 0xB`) and
//         predecrements once per slot, so it ORs exactly 11 pointer slots.
//       - RegisterSerialiser @0x821F34A0 range-asserts the serialiser id with
//         `cmpwi r11, 0xB` (the "meId < E_ID_COUNT" guard), i.e. E_ID_COUNT == 11.
//     The X360 ESerialiserId enum therefore grew six ids beyond the five named in
//     the LegacySrc reference (E_ID_RACECAR_ENTITY..E_ID_GAME_MODULE). The six extra ids
//     are NOT named in any recovered source; modelling the array as 11 slots is the
//     asm fact, the missing id names are HONEST gaps (see KI_MAX_SERIALISERS below).

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed index message

// ARTIST's assert string for this header (0x82002928): the relative path, single backslashes.
#define CGS_ARTIST_BRNREPLAYREQUESTINTERFACE_FILE "..\\..\\..\\GameSource\\Replays/BrnReplayRequestInterface.h"

namespace BrnReplays
{
    // Minimal owning forward-slice of BaseSerialiser for this TU. BaseSerialiser
    // has its own DWARF home (GameSource/Replays/BrnReplayBaseSerialiser.h) that is
    // not yet reconstructed in-tree; RequestInterface only stores its pointer and
    // reads its id via GetId(), so a minimal interface suffices here. When the full
    // BaseSerialiser TU lands it should own/replace this slice (do NOT fork it --
    // grow the canonical home and include it). The id accessor reads meId at +0x28
    // (X360 asm: `lwz r11, 0x28(r31)` in RegisterSerialiser).
    class BaseSerialiser;

    namespace ReplayIO
    {
        // X360 slot count. The X360 Append loop runs 11 iterations and
        // RegisterSerialiser asserts id < 11; the reference PS3 value is 5. X360 wins.
        // (Six of the eleven ids are unnamed X360 additions -- honest gap.)
        static const s32 KI_MAX_SERIALISERS = 11;

        // DWARF: BrnReplayRequestInterface.h:46
        struct RequestInterface
        {
            // ---- layout ----
            BaseSerialiser* mapSerialisers[KI_MAX_SERIALISERS]; // @0x00

            // ---- ledger methods owned by this TU ----

            // DWARF BrnReplayRequestInterface.h:50, defined in the header: ARTIST has no
            // out-of-line copy and its owners run this 11-slot null loop inline
            // (EffectsIO::OutputBuffer::Construct 0x822881F8..0x82288210, `li r10,0xB ; mtctr ;
            // stw r9,0(r11) ; addi r11,r11,4 ; bdnz`).
            void Construct()
            {
                for (s32 liSerialiser = 0; liSerialiser < KI_MAX_SERIALISERS; liSerialiser++)
                {
                    mapSerialisers[liSerialiser] = 0;
                }
            }

            // Append @ 0x823A6868 -- merges another request interface's registered
            // serialiser slots into this one: for each slot, asserts that the two
            // interfaces do not both have a serialiser registered ("only one of each
            // type"), then ORs the two slot pointers together.
            void Append(const RequestInterface* lpOther);

            // RegisterSerialiser @ 0x821F34A0 -- asserts the serialiser's id is in
            // range and that its slot is empty ("already registered"), then stores
            // the serialiser into mapSerialisers[id].
            void RegisterSerialiser(BaseSerialiser* lpSerialiser);

            // DWARF BrnReplayRequestInterface.h:62, defined in the header (its StrStream local sits at :112, the
            // assert line ARTIST bakes in). ARTIST keeps one out-of-line copy (0x8264B1A0, unnamed in the export)
            // that StoreSerialisers calls twice per slot.
            BaseSerialiser* GetSerialiser(s32 liIndex) const
            {
                CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < static_cast<s32>(KI_MAX_SERIALISERS),
                                     "Index " << liIndex << " is out of range\n",
                                     CGS_ARTIST_BRNREPLAYREQUESTINTERFACE_FILE, 112);
                return mapSerialisers[liIndex];
            }
        };
    }
}
