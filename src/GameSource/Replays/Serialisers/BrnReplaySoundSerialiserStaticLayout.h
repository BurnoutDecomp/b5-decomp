#pragma once

// Canonical home for BrnReplays::SoundSerialiserStaticLayout.
//
// The sound module's replay "static layout" record: the per-replay block the sound
// serialiser persists/restores. This TU owns its Construct() initialiser
// (@0x826ADDA8, called by BrnSound::Module::SoundLogicModule::Update). The SAME class is
// the leaf static-layout the SoundSerialiser channel (BrnReplaySoundSerialiser.h) reaches
// through GetStaticLayout(); this header is the single definition to avoid ODR forks.
//
// LAYOUT (X360 asm authoritative; NO DWARF and NO LegacySrc source for this TU --
// boot-trace only). Offsets Construct stores to and the arrays / counts the SoundSerialiser
// Add* / Read / Write paths reach:
//
//   +0x000  OutputCollision maCollisions[8]            (8 x 0xE0)
//   +0x700  s32  miNumCollisions (Construct zeroes; AddCollision bumps)         (X360 stw)
//   +0x710  ScrapeInfo maScrapes[4]                    (4 x 0x30)
//   +0x7D0  Vector3 maScrapePositions[4]               (4 x 0x10)
//   +0x810  s32  miNumScrapes    (Construct zeroes; AddScrape bumps)            (X360 stw)
//   +0x814  VariableEventQueue<512,16> mEventQueue  (Construct()s; 0x210 -> +0xA24)
//   +0xA24  f32  mfA24           (Construct zeroes)
//   +0xA30  SoundSerialiserFrame mCurrentFrame         (0x230: the traffic entities; count +0xC58, time step +0xC5C)
//   +0xC60  SoundSerialiserFrame mLastKeyFrame         (0x230: count +0xE88, time step +0xE8C)
//
// The collision array (+0x000, 8 x 224 B) is BrnSound::Logic::Collision::OutputCollision and the
// scrape array (+0x710, 4 x 48 B) is ScrapeInfo: sizes, field offsets and the default-constructed
// ScrapeInfo that Read stores (a 48-byte copy of a local whose only store is mbValid = false, +0x29)
// all match those recovered types (ARTIST SoundSerialiser::Read 0x826590E0..0x826592EC, Write
// 0x8265BDD0), and the scrape position array (+0x7D0, 4 x 16 B) follows it. The two frames are
// SoundSerialiserFrame (BrnReplaySoundSerialiserFrame.h): Construct zeroes each one's count and
// time step (+0xC58 / +0xC5C and +0xE88 / +0xE8C), and Read's key-frame path copies the current frame over
// the last key frame (SoundSerialiserFrame::operator=, ARTIST 0x8264CA58).

#include "types.hpp"
#include <cstddef>   // offsetof (the layout pins at the bottom)

#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<512,16>
#include "GameSource/Sound/Collision/BrnCollisionDataStructures.h"  // OutputCollision, ScrapeInfo
#include "GameSource/Replays/Serialisers/BrnReplaySoundSerialiserFrame.h"   // SoundSerialiserFrame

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

        // @0x826ADDA8 -- zero control fields + construct the embedded event queue.
        void Construct();

        s32 GetNumCollisions() const       { return miNumCollisions; }
        s32 GetNumScrapes() const          { return miNumScrapes; }
        s32 GetNumTrafficEntities() const  { return mCurrentFrame.miNumTrafficEntities; }

    public:
        BrnSound::Logic::Collision::OutputCollision maCollisions[KI_MAX_COLLISIONS]; // +0x000 (8 x 0xE0)
        s32                                    miNumCollisions;                // +0x700
        u8                                     maReserved0x704[0x710 - 0x704]; // +0x704 (alignment gap before the 16-aligned scrapes)
        BrnSound::Logic::Collision::ScrapeInfo maScrapes[KI_MAX_SCRAPES];      // +0x710 (4 x 0x30)
        ::Vector3                              maScrapePositions[KI_MAX_SCRAPES]; // +0x7D0 (4 x 0x10)
        s32                                    miNumScrapes;                   // +0x810
        CgsModule::VariableEventQueue<512, 16> mEventQueue;                    // +0x814 (0x210 -> +0xA24)
        f32                                    mfA24;                          // +0xA24
        u8                                     maReserved0xA28[0xA30 - 0xA28]; // +0xA28 (alignment gap before the 16-aligned frame)
        // PROVISIONAL NAMES: no DWARF/PS3/SDK name found; ARTIST 0x826590E0 (Read copies the first over the second
        // on a key frame; the update-frame asserts call the second "last key frame").
        SoundSerialiserFrame                   mCurrentFrame;                  // +0xA30 (0x230)
        SoundSerialiserFrame                   mLastKeyFrame;                  // +0xC60 (0x230)
    };

    // Offset pins (added 2026-08-25, audio-faithfulness wave 4): the layout is HOST-STABLE
    // (no pointers; VariableEventQueue<512,16> == 1 + 512 -> pad 516 + 3*s32 == 0x210 on both
    // widths), and the serialiser reaches the frame records by name; every named anchor is
    // static_asserted to catch any drift.
    CGS_STATIC_ASSERT((sizeof(CgsModule::VariableEventQueue<512, 16>) == 0x210),
                  "VariableEventQueue<512,16> must serialise at 0x210 bytes");
    CGS_STATIC_ASSERT((sizeof(BrnSound::Logic::Collision::OutputCollision) == 0xE0), "OutputCollision is the 224-byte collision record");
    CGS_STATIC_ASSERT((sizeof(BrnSound::Logic::Collision::ScrapeInfo) == 0x30), "ScrapeInfo is the 48-byte scrape record");
    CGS_STATIC_ASSERT((sizeof(SoundSerialiserTrafficEntityState) == 0xC), "the per-entity state record is 12 bytes");
    CGS_STATIC_ASSERT((sizeof(SoundSerialiserFrame) == 0x230), "SoundSerialiserFrame::operator= (0x8264CA58) spans 0x230");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, miNumCollisions)      == 0x700), "miNumCollisions @ +0x700");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, maScrapes)            == 0x710), "maScrapes @ +0x710");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, maScrapePositions)    == 0x7D0), "maScrapePositions @ +0x7D0");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, miNumScrapes)         == 0x810), "miNumScrapes @ +0x810");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mEventQueue)          == 0x814), "mEventQueue @ +0x814");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mfA24)                == 0xA24), "mfA24 @ +0xA24");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mCurrentFrame)        == 0xA30), "mCurrentFrame @ +0xA30");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserFrame, maTrafficEntityStates)       == 0x1E0), "frame states @ +0x1E0");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserFrame, miNumTrafficEntities)        == 0x228), "miNumTrafficEntities @ frame +0x228 (static +0xC58)");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserFrame, mfTimeStep)                  == 0x22C), "mfTimeStep @ frame +0x22C (static +0xC5C)");
    CGS_STATIC_ASSERT((offsetof(SoundSerialiserStaticLayout, mLastKeyFrame)        == 0xC60), "mLastKeyFrame @ +0xC60");
    CGS_STATIC_ASSERT((sizeof(SoundSerialiserStaticLayout) == 0xE90),
                  "SoundSerialiserStaticLayout spans 0xE90 (<= the 0xF00 static buffer)");
}
