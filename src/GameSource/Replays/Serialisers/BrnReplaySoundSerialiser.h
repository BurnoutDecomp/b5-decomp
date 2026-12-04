#ifndef GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H
#define GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H

#include "types.hpp"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplaySoundSerialiserFrame.h"
#include "GameSource/Replays/Serialisers/BrnReplaySoundSerialiserStaticLayout.h"

// ============================================================================
// GameSource/Replays/Serialisers/BrnReplaySoundSerialiser.h
//
// BrnReplays::SoundSerialiser -- the replay serialiser channel for the sound system. It
// records / plays back the per-frame sound world (collisions, scrapes, traffic-entity
// sound sources) into the >= 0xF00-byte SoundSerialiserStaticLayout (whose canonical home /
// Construct live in BrnReplaySoundSerialiserStaticLayout.h). Like its sibling serialisers it
// derives from BaseSerialiser and reaches into a leaf-typed static layout returned by
// GetStaticLayout().
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Every offset/stride/count is X360-attested:
//   GetStaticLayout   @0x82682340   AddCollision @0x82695AC8   AddScrape  @0x826959B8
//   AddTrafficEntity  @0x82695B88   GetTrafficEnt@0x82682488   Read       @0x826590E0
//   Write             @0x8265BDD0   ReadAsQuatPos@0x826534E0   WriteAsQuatPos @0x82658EC8
//   ReadKeyFrame      @0x82653608   WriteKeyFrame@0x826594E8   ReadUpdateFrame @0x826536C0
//   WriteUpdateFrame  @0x826595D0
//
// The static-layout record TYPES are not recovered; sub-records are reached by attested byte
// offsets (KU_* on SoundSerialiserStaticLayout). Only the count words + the 80-byte traffic
// record get named surface. GROW into named fields if a DWARF layout is recovered.
// ============================================================================

namespace BrnReplays
{
    // Opaque 16-byte position vector, passed by value into AddScrape (X360 receives it in a
    // vector register). Held as a raw byte block; no lane layout is asserted.
    struct CGS_ALIGN(16) SoundVec128
    {
        u8 mau8[16];
    };

    // The 80-byte (0x50) traffic-entity record (AddTrafficEntity @0x82695B88 stride). Only the
    // fields the delta path (WriteUpdateFrame) reads by name are decoded; the rest is a byte tail.
    struct SoundSerialiserTrafficEntityRecord
    {
        u8  maHead[0x40];   // +0x00 (quat+pos transform + leading state; opaque here)
        u32 muId;           // +0x40 identity word (match key / Write ,4)
        f32 mfField44;      // +0x44 float (Read/Write(f32&))
        u16 muField48;      // +0x48 half (Write ,2)
        u8  maTail[6];      // +0x4A .. +0x4F : flags + trailing byte
    };                      // sizeof == 0x50 (80)

    // The 12-byte per-traffic-entity state record that follows the six 80-byte records in a frame
    // (frame +0x1E0, so +0xC10 in the static layout). Read decodes one packed byte into the five
    // flags and then the float (ARTIST SoundSerialiser::Read 0x82659438..0x8265947C); Write packs
    // them back (0x8265C118..0x8265C1A0); AddTrafficEntity 0x82695B88 zeroes the float (+8).
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found for the type or its members; ARTIST 0x82659438.
    struct SoundSerialiserTrafficEntityState
    {
        bool mabFlags[4];   // +0x00 .. +0x03 (bits 0..3 of the packed byte)
        bool mbFlag4;       // +0x04 (bit 4)
        u8   mu8Pad[3];     // +0x05 .. +0x07
        f32  mfValue;       // +0x08
    };                      // sizeof == 0xC (12)

    class SoundSerialiser : public BaseSerialiser
    {
    public:
        // ARTIST8264C9F8, called on SoundLogicModule's native13600 member.
        void Construct();

        // Empty, as its DWARF siblings GameModuleSerialiser::Destruct / RaceCarEntitySerialiser::
        // Destruct (public, out of line; PS3 0x7B6864 / 0x7B6858 are a bare blr). ARTIST
        // SoundLogicModule::Destruct calls it on mSoundSerialiser (0x82697870, r3 = this+0x13600);
        // the body is ICF-folded into the shared blr 0x8284CB38.
        void Destruct();

        // The count guards test `> N` (unsigned), i.e. valid range [0, N]. The rodata assert
        // strings name SoundSerialiserStaticLayout::KI_MAX_COLLISIONS/KI_MAX_SCRAPES and
        // SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES; the comparison values are 8 / 4 / 6.
        static const u32 KU_MAX_TRAFFIC_ENTITIES = 6;

        // @0x82682340 -- returns the static-layout buffer, asserting it is big enough.
        SoundSerialiserStaticLayout* GetStaticLayout();

        s32 GetNumCollisions()      { return GetStaticLayout()->GetNumCollisions(); }
        s32 GetNumScrapes()         { return GetStaticLayout()->GetNumScrapes(); }
        s32 GetNumTrafficEntities() { return GetStaticLayout()->GetNumTrafficEntities(); }

        // @0x82695AC8 / @0x826959B8 / @0x82695B88 -- record one event into the static layout.
        SoundSerialiserStaticLayout* AddCollision(const void* lpCollision);
        SoundSerialiserStaticLayout* AddScrape(const void* lpScrape, SoundVec128 lvPosition);
        SoundSerialiserStaticLayout* AddTrafficEntity(const void* lpEntity);

        // @0x82682488 -- find the 12-byte per-entity record for a recorded traffic id.
        void* GetTrafficEnt(u32 luEntityId);

        // The frame-level Read/Write below overload the base's byte-transfer Read(void*,s32) /
        // Write(const void*,s32); re-expose those so the frame bodies can call both by name.
        using BaseSerialiser::Read;
        using BaseSerialiser::Write;

        // @0x826590E0 / @0x8265BDD0 -- playback / record one whole sound frame.
        bool Read(SoundSerialiserStaticLayout* lpStatic);
        bool Write(SoundSerialiserStaticLayout* lpStatic);

        // @0x826534E0 / @0x82658EC8 -- read / write a 12-byte quantised quat+pos record into /
        // out of the 64-byte transform at the head of a key-frame record.
        void ReadAsQuatPos(void* lpTransform);
        void WriteAsQuatPos(const void* lpTransform);

        // @0x82653608 / @0x826594E8 -- playback / record one 80-byte key-frame record.
        void ReadKeyFrame(u8* lpKeyFrame);
        void WriteKeyFrame(u8* lpKeyFrame);

        // @0x826536C0 / @0x826595D0 -- playback / record one delta update frame.
        void ReadUpdateFrame(s32 liIndex, u8* lpCurrent, u8* lpPrevious);
        s32  WriteUpdateFrame(s32 liIndex, u8* lpCurrent, u8* lpPrevious);

    private:
        // this+0x5C (the FIRST derived member -- BaseSerialiser's tail bools end at +0x5B).
        // The sound channel's accumulated frame time: Read/Write do `+= <staticLayout
        // +0xC5C frame delta>` on it every non-key frame (asm lfs/stfs 0x5C(r31)), and
        // ReadUpdateFrame @0x826536C0 scales the position extrapolation by it.
        // (2026-08-25 wave 4: an earlier revision MISBOUND these accesses to the base's
        // mfTime @+0x54, which the asm never touches in this class. FLAG: the member
        // NAME is neutral/un-attested; the accumulate/consume behaviour is asm-pinned.)
        f32 mfAccumulatedFrameTime;

        // X360-extension bool at this+0x60 (past the DWARF BaseSerialiser layout): the
        // active-delta-chain flag (set on a key frame; cleared by the skip-mode path).
        bool mbExtraFlag;
    };
}

#endif // GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H
