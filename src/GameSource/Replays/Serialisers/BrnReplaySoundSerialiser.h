#ifndef GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H
#define GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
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
// There is no DWARF for this class (the PS3 build has no sound serialiser): the static layout's
// collision and scrape arrays are the sound module's OutputCollision / ScrapeInfo, and its two frames
// are SoundSerialiserFrame (BrnReplaySoundSerialiserFrame.h), whose entities are DWARF's
// TrafficSoundEntity. The names that are not DWARF's are marked PROVISIONAL where they are declared.
// ============================================================================

namespace BrnReplays
{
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


        // @0x82682340 -- returns the static-layout buffer, asserting it is big enough.
        SoundSerialiserStaticLayout* GetStaticLayout();

        s32 GetNumCollisions()      { return GetStaticLayout()->GetNumCollisions(); }
        s32 GetNumScrapes()         { return GetStaticLayout()->GetNumScrapes(); }
        s32 GetNumTrafficEntities() { return GetStaticLayout()->GetNumTrafficEntities(); }

        // PROVISIONAL NAMES (X360-only class, no DWARF): the playback leg of CollisionStateManager::UpdateParams reads each
        // recorded scrape behind its own GetStaticLayout call (ARTIST 0x82704790 / 0x827047B0), and its operand order needs
        // the two reads in inline helpers.
        ::Vector3 GetScrapePosition(s32 liIndex) { return GetStaticLayout()->maScrapePositions[liIndex]; }
        const BrnSound::Logic::Collision::ScrapeInfo& GetScrape(s32 liIndex) { return GetStaticLayout()->maScrapes[liIndex]; }

        // @0x82695AC8 / @0x826959B8 / @0x82695B88 -- record one event into the static layout.
        SoundSerialiserStaticLayout* AddCollision(const void* lpCollision);
        SoundSerialiserStaticLayout* AddScrape(const BrnSound::Logic::Collision::ScrapeInfo& lrScrape, ::Vector3 lvPosition);
        SoundSerialiserStaticLayout* AddTrafficEntity(const BrnTraffic::BrnTrafficIO::TrafficSoundEntity& lrEntity);

        // @0x82682488 -- find the per-entity state record for a recorded traffic id.
        // @ 0x826823E0 (unnamed in the export; called by CollisionStateManager::FindEntity 0x826A046C): the recorded entity
        // of a traffic index, or null.
        const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* GetTrafficEntityByTrafficIndex(u16 lu16TrafficIndex);

        SoundSerialiserTrafficEntityState* GetTrafficEnt(u32 luEntityId);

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

        // @0x82653608 / @0x826594E8 -- playback / record one traffic entity key-frame record.
        void ReadKeyFrame(BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpEntity);
        void WriteKeyFrame(BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpEntity);

        // @0x826536C0 / @0x826595D0 -- playback / record one delta update frame.
        void ReadUpdateFrame(s32 liIndex, SoundSerialiserFrame* lpCurrent, SoundSerialiserFrame* lpPrevious);
        s32  WriteUpdateFrame(s32 liIndex, SoundSerialiserFrame* lpCurrentFrame, SoundSerialiserFrame* lpKeyFrame);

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

#ifndef CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE
#define CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplaySoundSerialiser.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnReplays {
    // @ 0x82682340 -- return the serialiser's static buffer viewed as the structured
    // SoundSerialiser static layout (asserting the buffer is large enough).
    inline SoundSerialiserStaticLayout* SoundSerialiser::GetStaticLayout()
    {
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= SoundSerialiserStaticLayout::KI_MIN_STATIC_BUFFER_SIZE, "Static buffer size is too small\n", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 294);

        return reinterpret_cast<SoundSerialiserStaticLayout*>(GetStaticBuffer());
    }

    // @ 0x82695AC8 -- append one collision record (224 bytes) at index GetNumCollisions() into
    // the static layout's collision array (record base +0, stride 224), then bump the count.
    inline SoundSerialiserStaticLayout* SoundSerialiser::AddCollision(const void* lpCollision)
    {
        CGS_ASSERT_AT(GetNumCollisions() >= 0,
            "GetNumCollisions() >= 0",
                CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 375 /* ARTIST 0x82695AFC */);

        CGS_ASSERT_AT(GetNumCollisions() < SoundSerialiserStaticLayout::KI_MAX_COLLISIONS,
            "GetNumCollisions() < SoundSerialiserStaticLayout::KI_MAX_COLLISIONS",
                CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 376 /* ARTIST 0x82695B2C */);


        const s32 liIndex = GetStaticLayout()->GetNumCollisions();

        u8* lpDest = reinterpret_cast<u8*>(GetStaticLayout())
                   + SoundSerialiserStaticLayout::KU_COLLISION_STRIDE * liIndex;
        std::memcpy(lpDest, lpCollision, SoundSerialiserStaticLayout::KU_COLLISION_STRIDE);

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->miNumCollisions;
        return lpResult;
    }

    // @ 0x826959B8 -- append one scrape (a ScrapeInfo, copied as ARTIST's 48-byte doubleword loop at
    // 0x82695A74) into the scrape array (base +0x710, stride 48), plus its position into the parallel
    // position array (base +0x7D0, stride 16; the vector arrives in v1 and is stored with one stvx128),
    // then bump the count.
    inline SoundSerialiserStaticLayout* SoundSerialiser::AddScrape(const BrnSound::Logic::Collision::ScrapeInfo& lrScrape, ::Vector3 lvPosition)
    {
        CGS_ASSERT_AT(GetNumScrapes() >= 0, "GetNumScrapes() >= 0", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 317);
        CGS_ASSERT_AT(GetNumScrapes() < SoundSerialiserStaticLayout::KI_MAX_SCRAPES,
                   "GetNumScrapes() < SoundSerialiserStaticLayout::KI_MAX_SCRAPES", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 318);

        const s32 liIndex = GetStaticLayout()->GetNumScrapes();

        GetStaticLayout()->maScrapes[liIndex] = lrScrape;
        GetStaticLayout()->maScrapePositions[liIndex] = lvPosition;

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->miNumScrapes;
        return lpResult;
    }

    // @ 0x82695B88 -- append one traffic entity into the current frame's entity array (frame +0, stride
    // 0x50, so +0xA30 of the layout), reset that entity's state float (+0xC18, stride 12) to 0.0, then
    // bump the frame's count. The entity is the DWARF TrafficSoundEntity (BrnTrafficSoundInterfaces.h:46):
    // ARTIST copies it member by member (0x82695C1C..0x82695CA4), the form of its implicit operator=.
    inline SoundSerialiserStaticLayout* SoundSerialiser::AddTrafficEntity(const BrnTraffic::BrnTrafficIO::TrafficSoundEntity& lrEntity)
    {
        CGS_ASSERT_AT(GetNumTrafficEntities() >= 0, "GetNumTrafficEntities() >= 0", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 411);
        CGS_ASSERT_AT(GetNumTrafficEntities() < SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES,
                   "GetNumTrafficEntities() < SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES", CGS_ARTIST_BRNREPLAYSOUNDSERIALISER_H_FILE, 412);

        const s32 liIndex = GetStaticLayout()->GetNumTrafficEntities();

        GetStaticLayout()->mCurrentFrame.maTrafficEntities[liIndex] = lrEntity;
        GetStaticLayout()->mCurrentFrame.maTrafficEntityStates[liIndex].mfDriftFactor = 0.0f;

        SoundSerialiserStaticLayout* lpResult = GetStaticLayout();
        ++lpResult->mCurrentFrame.miNumTrafficEntities;
        return lpResult;
    }
}

#endif // GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYSOUNDSERIALISER_H
