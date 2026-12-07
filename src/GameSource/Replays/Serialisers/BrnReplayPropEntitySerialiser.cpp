// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (BrnReplays::PropEntitySerialiser)
//
// The prop-entity replay serialiser: records / plays back the prop world's
// per-frame state. Like its sibling serialisers it derives from BaseSerialiser
// and forwards record/playback work to a PropSerialiserFrame held in the static
// layout buffer.
//
// Source-of-truth ladder: every signature, branch, constant and store below is
// taken from the X360 ASM (see scratchpad postmortem packet). Highlights:
//   * Construct @0x8264C6C0 -> BaseSerialiser::Construct(6,0,0x4000,0x7480,
//     "PropEntity",1); then `stb 0,0x5C(this)` clears mbPreviousFrameInitialized.
//   * The mode guards are BaseSerialiser's own accessors (IsPlaying / IsStalled / IsPreparing / IsRestoring and
//     IsRecording), which ARTIST expands into materialised bools; the asserts carry the file's own path and
//     ARTIST's lines (CGS_ASSERT_AT).
//   * mbIsKeyFrame is read at *(this+0x50) to pick the key-frame vs delta path.
//   * The static layout buffer (GetStaticLayout) holds the previous frame at +0 and
//     the live frame at +0x3A20 (14880); record/playback drive the live frame then
//     copy it onto the previous frame (operator=).
//
// Callee declarations (BaseSerialiser, PropSerialiserFrame) live in their own TUs;
// included here for the compile-only gate.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"
// The class declaration moved to its DWARF home so other TUs (PropCellManager) can
// call it; this TU keeps the bodies. See the header banner.
#include "GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h"
#define CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.cpp"
namespace BrnReplays
{
    // -------------------------------------------------------------------------

    void PropEntitySerialiser::Construct()
    {
        BaseSerialiser::Construct(static_cast<ESerialiserId>(6), E_CONTEXT_NORMAL,
                                 0x4000, 0x7480, "PropEntity", true);
        mbPreviousFrameInitialized = false;
    }

    PropSerialiserStaticLayout* PropEntitySerialiser::GetStaticLayout()
    {
        // asm: `lwz 0x24(this)` (miStaticBufferSize) compared `< 0x7480`; the named
        // member access is what matters on the 64-bit host.
        // ARTIST 0x822A4090: one streamed assert on the header's line 411 (`li r5,0x19b`, file string 0x82016290,
        // the header's relative path), no pointer test.
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= 0x7480, "Static buffer size is too small\n",
                   "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.h", 411);
        return reinterpret_cast<PropSerialiserStaticLayout*>(mpStaticBuffer);
    }

    // The record-side entry points (AddLoadedZone / RemoveLoadedZone / RemoveAllLoadedZones / SetPropAddedToScene)
    // carry no static-layout gate: ARTIST dereferences GetStaticLayout()'s result directly (0x822CD790 `stb 0,0x4008(r3)`
    // right after the call), and the PC-only HasStaticLayout() guard that stood here is retired with them.

    // ARTIST 0x8265A8E8 / 0x8265AA40: no DWARF (the class is X360-only), so the shape is read from the asm.
    // Both return Unlock()'s bool untouched (`bl Unlock` then the epilogue, no `cntlzw` normalisation), the
    // asserts are the file's plain-string form with ARTIST's lines, and the mode gate is the BaseSerialiser
    // accessors ARTIST expands into its materialised `li 0 / li 1 / clrlwi / cmplwi` bools:
    // IsPlaying() && !IsStalled() && !IsPreparing() && !IsRestoring() (0x8265A92C..0x8265A9A4, the same
    // sequence GuiModuleSerialiser::Read uses) and IsRecording() (0x8265AA84..0x8265AAB0).
    bool PropEntitySerialiser::Read(PropSerialiserStaticLayout* lpStaticLayout)
    {
        Lock();
        CGS_ASSERT_AT(lpStaticLayout != 0, "lpStaticLayout", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 68);

        if (IsPlaying() && !IsStalled() && !IsPreparing() && !IsRestoring())
        {
            if (mbIsKeyFrame)
            {
                CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized",
                              CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 77);
                lpStaticLayout->mLiveFrame.KeyFrameRead(this);
            }
            else
            {
                CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized",
                              CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 84);
                lpStaticLayout->mLiveFrame.Read(this);
            }
            // Copy the freshly-read live frame onto the previous-frame slot.
            lpStaticLayout->mPreviousFrame = lpStaticLayout->mLiveFrame;
        }

        return Unlock();
    }

    bool PropEntitySerialiser::Write(PropSerialiserStaticLayout* lpStaticLayout)
    {
        Lock();
        CGS_ASSERT_AT(lpStaticLayout != 0, "lpStaticLayout", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 100);

        if (IsRecording())
        {
            // asm passes r5 = lpStaticLayout (== &mPreviousFrame, the static base).
            if (mbIsKeyFrame)
            {
                CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized",
                              CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 107);
                lpStaticLayout->mLiveFrame.KeyFrameWrite(this, &lpStaticLayout->mPreviousFrame);
            }
            else
            {
                CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized",
                              CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE, 114);
                lpStaticLayout->mLiveFrame.Write(this, &lpStaticLayout->mPreviousFrame);
            }
            // Copy the freshly-written live frame onto the previous-frame slot.
            lpStaticLayout->mPreviousFrame = lpStaticLayout->mLiveFrame;
        }

        return Unlock();
    }

    // ARTIST 0x822CD650 returns nothing (no `li r3` before the epilogue) and calls GetStaticLayout() afresh for
    // the null test, the loaded-zone reset, the eight length resets (one call, one base register), the live
    // frame's address and the previous frame's: no layout local. GetStaticLayout asserts on a too-small buffer;
    // the guard on its (non-null) result comes before any work.
    void PropEntitySerialiser::CheckPreviousFrameCleared()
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

    PropLoadedZoneRecord* PropEntitySerialiser::AddLoadedZone(s32 liZoneId)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_FILE, 619);

        CGS_ASSERT_AT(mbPreviousFrameInitialized, "mbPreviousFrameInitialized", CGS_ARTIST_FILE, 620);

        PropSerialiserFrame* lpFrame = &GetStaticLayout()->mLiveFrame;
        PropLoadedZoneRecord* lpRecord = lpFrame->AllocateLoadedZoneRecord();
        // asm: store the zone id, then zero the 160-byte trailing payload as TWO 0x50-byte
        // runs of `std 0` -- which is exactly "clear both 600-bit arrays", 10 u64 fields each.
        lpRecord->miZoneId = liZoneId;
        lpRecord->maPropsAddedToScene.UnSetAll();
        lpRecord->maPropsPreviouslyHit.UnSetAll();
        return lpRecord;
    }

    void PropEntitySerialiser::RemoveLoadedZone(s32 liZoneId)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_FILE, 632);

        GetStaticLayout()->mLiveFrame.RemoveLoadedZone(liZoneId);
    }

    void PropEntitySerialiser::RemoveAllLoadedZones()
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_FILE, 733);

        // asm: `stb 0,0x4008(staticBase)` -- the live frame's loaded-zone COUNT (frame +0x5E8).
        // One byte drops all nine records because the array is count-terminated.
        GetStaticLayout()->mLiveFrame.maLoadedZones.muLength = 0;
    }

    void PropEntitySerialiser::SetPropAddedToScene(s32 liArg2, u32 luArg3, s32 liArg4)
    {
        CGS_ASSERT_AT(!IsPlaying(), "!IsPlaying()", CGS_ARTIST_FILE, 689);

        GetStaticLayout()->mLiveFrame.SetPropAddedToScene(liArg2, luArg3, liArg4);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE
