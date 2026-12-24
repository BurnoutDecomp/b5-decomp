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

}

#undef CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_FILE
