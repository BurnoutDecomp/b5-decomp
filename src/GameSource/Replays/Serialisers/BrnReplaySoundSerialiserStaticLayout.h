#pragma once

// Canonical home for BrnReplays::SoundSerialiserStaticLayout.
//
// The sound module's replay "static layout" record: the per-replay block the sound
// serialiser persists/restores. This TU owns its Construct() initialiser
// (@0x826ADDA8, called by BrnSound::Module::SoundLogicModule::Update). The SAME class is
// the leaf static-layout the SoundSerialiser channel (BrnReplaySoundSerialiser.h) reaches
// through GetStaticLayout(); this header is the single definition to avoid ODR forks.
//
// LAYOUT (X360 asm authoritative; NO DWARF and NO LegacySrc source for this TU -- boot-trace
// only). ONLY the offsets Construct stores to + the record-count words the SoundSerialiser
// Add*/Read/Write paths reach are attested. The gaps between them are opaque reserved-byte
// storage with the named scalars pinned at their EXACT attested offsets.
//
//   +0x700  s32  miNumCollisions (Construct zeroes; AddCollision bumps)         (X360 stw)
//   +0x810  s32  miNumScrapes    (Construct zeroes; AddScrape bumps)            (X360 stw)
//   +0x814  VariableEventQueue<512,16> mEventQueue  (Construct()s; 0x210 -> +0xA24)
//   +0xA24  f32  mfA24           (Construct zeroes)
//   +0xC58  s32  miNumTrafficEntities (AddTrafficEntity bumps)
//   +0xC5C  f32  mfC5C           (Construct zeroes)
//   +0xE88  s32  muE88           (Construct zeroes)
//   +0xE8C  f32  mfE8C           (Construct zeroes)
//
// The collision array (+0x000, 8 x 224 B) is BrnSound::Logic::Collision::OutputCollision and the
// scrape array (+0x710, 4 x 48 B) is ScrapeInfo: sizes, field offsets and the default-constructed
// ScrapeInfo that Read stores (a 48-byte copy of a local whose only store is mbValid = false, +0x29)
// all match those recovered types (ARTIST SoundSerialiser::Read 0x826590E0..0x826592EC, Write
// 0x8265BDD0), and the scrape position array (+0x7D0, 4 x 16 B) follows it. The traffic entity
// records (+0xA30) stay opaque, reached by the KU_* byte offsets below.

#include "types.hpp"
#include <cstddef>   // offsetof (the layout pins at the bottom)

#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<512,16>
#include "GameSource/Sound/Collision/BrnCollisionDataStructures.h"  // OutputCollision, ScrapeInfo

namespace BrnReplays
{
    // Reconstructed from BURNOUT_X360_ARTIST.XEX. Sound-module replay static layout block.
    class SoundSerialiserStaticLayout
    {
    public:
        // GetStaticLayout @0x82682340 asserts the static buffer is at least this big.
        static const s32 KI_MIN_STATIC_BUFFER_SIZE = 3840; // 0xF00

        // --- collisions (AddCollision @0x82695AC8) ---
        static const s32 KI_MAX_COLLISIONS   = 8;       // assert `< 8`
        static const u32 KU_COLLISION_STRIDE = 224;     // 0xE0 memcpy Size, base +0

        // --- scrapes (AddScrape @0x826959B8) ---
        static const s32 KI_MAX_SCRAPES      = 4;       // assert `< 4`
        static const u32 KU_SCRAPE_DATA_BASE   = 0x710; // 1808 (AddScrape data anchor)
        static const u32 KU_SCRAPE_DATA_STRIDE = 48;    // 0x30 do-loop 6 qwords
        static const u32 KU_SCRAPE_VEC_BASE    = 0x7D0; // 2000
        static const u32 KU_SCRAPE_VEC_STRIDE  = 16;    // 0x10 stvx128

        // --- traffic entities (AddTrafficEntity / GetTrafficEnt) ---
        static const u32 KU_TRAFFIC_RECORD_BASE   = 0xA30; // 2608
        static const u32 KU_TRAFFIC_RECORD_STRIDE = 80;    // 0x50
        static const u32 KU_TRAFFIC_KEY_BASE      = 0xA70; // 2672 (record+0x40 match key)
        static const u32 KU_TRAFFIC_SLOT_BASE     = 0xC18; // 3096 (AddTrafficEntity 0.0 slot)
        static const u32 KU_TRAFFIC_SLOT_STRIDE   = 12;    // 0x0C
        static const u32 KU_TRAFFIC_ENT_BASE      = 0xC10; // 3088 (GetTrafficEnt result)
        static const u32 KU_TRAFFIC_ENT_STRIDE    = 12;    // 0x0C

        // @0x826ADDA8 -- zero control fields + construct the embedded event queue.
        void Construct();

        s32 GetNumCollisions() const       { return miNumCollisions; }
        s32 GetNumScrapes() const          { return miNumScrapes; }
        s32 GetNumTrafficEntities() const  { return miNumTrafficEntities; }

    public:
        // Named count / control words at their attested byte offsets; the record arrays
        // between them are opaque and reached by the KU_* offsets above.
        BrnSound::Logic::Collision::OutputCollision maCollisions[KI_MAX_COLLISIONS]; // +0x000 (8 x 0xE0)
        s32                                    miNumCollisions;                // +0x700
        u8                                     maReserved0x704[0x710 - 0x704]; // +0x704 (alignment gap before the 16-aligned scrapes)
        BrnSound::Logic::Collision::ScrapeInfo maScrapes[KI_MAX_SCRAPES];      // +0x710 (4 x 0x30)
        ::Vector3                              maScrapePositions[KI_MAX_SCRAPES]; // +0x7D0 (4 x 0x10)
        s32                                    miNumScrapes;                   // +0x810
        CgsModule::VariableEventQueue<512, 16> mEventQueue;                    // +0x814 (0x210 -> +0xA24)
        f32                                    mfA24;                          // +0xA24
        u8                                     maReserved0xA28[0xC58 - 0xA28]; // +0xA28 (opaque; traffic records live here)
        s32                                    miNumTrafficEntities;           // +0xC58
        f32                                    mfC5C;                          // +0xC5C
        u8                                     maReserved0xC60[0xE88 - 0xC60]; // +0xC60 (opaque; previous-frame copy)
        u32                                    muE88;                          // +0xE88
        f32                                    mfE8C;                          // +0xE8C
    };

    // Offset pins (added 2026-08-25, audio-faithfulness wave 4): the layout is HOST-STABLE
    // (no pointers; VariableEventQueue<512,16> == 1 + 512 -> pad 516 + 3*s32 == 0x210 on both
    // widths), and the Read/Write bodies reach the record arrays by absolute byte offsets over
    // the reserved spans -- so every named anchor is static_asserted to catch any drift.
    CGS_STATIC_ASSERT((sizeof(CgsModule::VariableEventQueue<512, 16>) == 0x210),
                  "VariableEventQueue<512,16> must serialise at 0x210 bytes");
    CGS_STATIC_ASSERT((sizeof(BrnSound::Logic::Collision::OutputCollision) == 0xE0), "OutputCollision is the 224-byte collision record");
    CGS_STATIC_ASSERT((sizeof(BrnSound::Logic::Collision::ScrapeInfo) == 0x30), "ScrapeInfo is the 48-byte scrape record");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, miNumCollisions)      == 0x700), "miNumCollisions @ +0x700");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, maScrapes)            == 0x710), "maScrapes @ +0x710");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, maScrapePositions)    == 0x7D0), "maScrapePositions @ +0x7D0");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, miNumScrapes)         == 0x810), "miNumScrapes @ +0x810");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mEventQueue)          == 0x814), "mEventQueue @ +0x814");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mfA24)                == 0xA24), "mfA24 @ +0xA24");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, miNumTrafficEntities) == 0xC58), "miNumTrafficEntities @ +0xC58");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mfC5C)                == 0xC5C), "mfC5C @ +0xC5C");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, muE88)                == 0xE88), "muE88 @ +0xE88");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mfE8C)                == 0xE8C), "mfE8C @ +0xE8C");
    CGS_STATIC_ASSERT((sizeof(SoundSerialiserStaticLayout) == 0xE90),
                  "SoundSerialiserStaticLayout spans 0xE90 (<= the 0xF00 static buffer)");
}
