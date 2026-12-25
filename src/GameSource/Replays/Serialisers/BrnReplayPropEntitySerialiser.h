#pragma once

// ============================================================================
// b5-decomp/src/GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h
//
// BrnReplays::PropEntitySerialiser -- the prop-entity replay serialiser (DWARF home:
// GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h).
//
// HOMED 2026-08-12 (prop-spawn wave): this class declaration previously lived INSIDE
// BrnReplayPropEntitySerialiser.cpp, so no other TU could call it. The prop cell manager
// needs it -- the shipped X360 PropCellManager::AddPropToScene / RemovePropFromScene /
// AddPropPartsToScene / RemovePropPartsFromScene all take a PropEntitySerialiser* and
// call SetPropAddedToScene on it when not playing back -- so per the project rule
// ("reconstruct includes; don't fake them; never locally re-declare a type that has a
// real home") the declaration moved here and the .cpp now includes it. No member,
// signature or body changed.
#include "types.hpp"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"

namespace BrnReplays
{
    // 128-byte class alignment, as RaceCarEntitySerialiser (x360 9170d78da): ARTIST's
    // PropEntityModule::Construct 0x822FA188 constructs the serialiser at module+0xD3180,
    // the first 128-byte boundary after mPropGraphicsManager ends (+0xD21C4 + 500 * 8 =
    // +0xD3164), and the next member meStreamingMode sits at +0xD3200 (Construct 0x822FA08C,
    // ResetProps), i.e. sizeof rounded from 0x60 up to 0x80. One annotation closes both
    // gaps; the exact original attribute spelling is not retained.
    class CGS_ALIGN(128) PropEntitySerialiser : public BaseSerialiser
    {
    public:
        // @0x8264C6C0
        void Construct();
        // @0x822A4090 -- returns the static-layout buffer, asserting it is big enough.
        PropSerialiserStaticLayout* GetStaticLayout();

        // @0x8265A8E8 / @0x8265AA40 -- playback / record one frame.
        // Both return BaseSerialiser::Unlock()'s bool unchanged (ARTIST 0x8265AA34 / 0x8265AB9C: no result
        // normalisation after the call).
        bool Read(PropSerialiserStaticLayout* lpStaticLayout);
        bool Write(PropSerialiserStaticLayout* lpStaticLayout);
        // @0x822CD650 -- lazily clear the previous frame on the first frame after a
        // (re)start, then mark it initialised.
        void CheckPreviousFrameCleared();
        // @0x822E7738 / @0x822CD5B8 / @0x822CD790 -- zone bookkeeping (record-side only).
        PropLoadedZoneRecord* AddLoadedZone(s32 liZoneId);
        void RemoveLoadedZone(s32 liZoneId);
        void RemoveAllLoadedZones();
        // @0x822CD700 -- forward a prop's scene-membership change to the live frame.
        void SetPropAddedToScene(s32 liArg2, u32 luArg3, s32 liArg4);
        // ARTIST has this helper only inlined (PropEntityModule::PostPhysicsUpdate 0x823033E8); no build gives its name.
        void SetPropsPreviouslyHit(s32 liZoneId, const CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsPreviouslyHit);

    private:
        // True once the previous-frame slot has been cleared for this recording/playback
        // session. X360: byte at this+0x5C, cleared by Construct, set by
        // CheckPreviousFrameCleared. (BaseSerialiser occupies this+0x00..0x5A.)
        bool mbPreviousFrameInitialized; // @0x5C
    };

    // Header members of the original: their asserts name this header (lines 411, 619, 620, 632, 689, 733) and ARTIST lays them out
    // in BrnEntityModuleUnity's range (0x822A4090, 0x822CD650..), beside their callers in the prop module.
    inline PropSerialiserStaticLayout* PropEntitySerialiser::GetStaticLayout()
    {
        // asm: `lwz 0x24(this)` (miStaticBufferSize) compared `< 0x7480`; the named
        // member access is what matters on the 64-bit host.
        // ARTIST 0x822A4090: one streamed assert on the header's line 411 (`li r5,0x19b`, file string 0x82016290,
        // the header's relative path), no pointer test.
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= 0x7480, "Static buffer size is too small\n",
                   CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 411);
        return reinterpret_cast<PropSerialiserStaticLayout*>(mpStaticBuffer);
    }

    // ARTIST 0x822CD650 returns nothing (no `li r3` before the epilogue) and calls GetStaticLayout() afresh for
    // the null test, the loaded-zone reset, the eight length resets (one call, one base register), the live
    // frame's address and the previous frame's: no layout local. GetStaticLayout asserts on a too-small buffer;
    // the guard on its (non-null) result comes before any work.
    inline void PropEntitySerialiser::CheckPreviousFrameCleared()
    {
        if (GetStaticLayout() != 0 && !mbPreviousFrameInitialized)
        {
            // Reset the live frame's per-sub-array "added to scene" flags, then snapshot
            // the cleared live frame into the previous-frame slot.
            // static 0x4008 == frame 0x5E8 == the loaded-zone array's live count (see
            // BrnReplayPropSerialiserFrame.h): "no zones loaded" is count 0.
            GetStaticLayout()->mLiveFrame.maLoadedZones.muLength = 0;
            // FAKEMATCH: PropEntitySerialiser is an X360-only class (no DWARF dump covers it, so no local list
            // exists to check), and `lrLive` is a reference local no source names. ARTIST 0x822CD6A0..0x822CD6C0
            // reaches the eight length bytes through ONE GetStaticLayout() call and one base register (r11:
            // `mr r3,r30 / bl GetStaticLayout / stb r31,0x5010(r11) ... stb r31,0x4020(r11)`); written with a fresh
            // `GetStaticLayout()->mLiveFrame.` per store the function drops from exact to 42.2 (a call per store).
            // Kept as the verified baseline until a supported form passes both checks.
            PropSerialiserFrame& lrLive = GetStaticLayout()->mLiveFrame;
            // [2026-08-18, wave Q round 2] The eight `mbAddedFlagNNNN` placeholders were never
            // flags: each IS one sub-array's muLength byte. The frame is now nine real
            // BrnReplayArray members (BrnReplayPropSerialiserFrame.h), so these nine stores
            // read as what the console actually does -- "reset every record array to empty".
            // Same nine zero bytes, same order, same offsets (pinned by _AssertLayout).
            lrLive.maPropPositions.muLength    = 0; // static 0x5010 -> frame 0x15F0
            lrLive.maPropOrientations.muLength = 0; // static 0x6000 -> frame 0x25E0
            lrLive.maTypes.muLength            = 0; // static 0x620C -> frame 0x27EC
            lrLive.maPartPositions.muLength    = 0; // static 0x6A10 -> frame 0x2FF0
            lrLive.maPartOrientations.muLength = 0; // static 0x7220 -> frame 0x3800
            lrLive.maPartTypes.muLength        = 0; // static 0x7330 -> frame 0x3910
            lrLive.maPartIds.muLength          = 0; // static 0x7432 -> frame 0x3A12
            lrLive.maRecordedCells.muLength    = 0; // static 0x4020 -> frame 0x0600

            GetStaticLayout()->mPreviousFrame = GetStaticLayout()->mLiveFrame;
            mbPreviousFrameInitialized = true;
        }
    }

    inline PropLoadedZoneRecord* PropEntitySerialiser::AddLoadedZone(s32 liZoneId)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 619);

        CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 620);

        PropSerialiserFrame* lpFrame = &GetStaticLayout()->mLiveFrame;
        PropLoadedZoneRecord* lpRecord = lpFrame->AllocateLoadedZoneRecord();
        // asm: store the zone id, then zero the 160-byte trailing payload as TWO 0x50-byte
        // runs of `std 0` -- which is exactly "clear both 600-bit arrays", 10 u64 fields each.
        lpRecord->miZoneId = liZoneId;
        lpRecord->maPropsAddedToScene.UnSetAll();
        lpRecord->maPropsPreviouslyHit.UnSetAll();
        return lpRecord;
    }

    inline void PropEntitySerialiser::RemoveLoadedZone(s32 liZoneId)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 632);

        GetStaticLayout()->mLiveFrame.RemoveLoadedZone(liZoneId);
    }

    inline void PropEntitySerialiser::SetPropAddedToScene(s32 liArg2, u32 luArg3, s32 liArg4)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 689);

        GetStaticLayout()->mLiveFrame.SetPropAddedToScene(liArg2, luArg3, liArg4);
    }

    inline void PropEntitySerialiser::RemoveAllLoadedZones()
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 733);

        // asm: `stb 0,0x4008(staticBase)` -- the live frame's loaded-zone COUNT (frame +0x5E8).
        // One byte drops all nine records because the array is count-terminated.
        GetStaticLayout()->mLiveFrame.maLoadedZones.muLength = 0;
    }

    inline void PropEntitySerialiser::SetPropsPreviouslyHit(s32 liZoneId,
        const CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsPreviouslyHit)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 746);

        GetStaticLayout()->mLiveFrame.SetPropsPreviouslyHit(liZoneId, lrPropsPreviouslyHit);
    }
}
