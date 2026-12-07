// ============================================================================
// SDKs/Packages/ICE/ICEAuthorKeyElementOps.cpp
//
// ICE::ICEAuthor -- the key-element-ops + state-machine group of the in-game ICE
// camera-take editor. Reconstructed against the frozen layout in ICEAuthor.hpp.
// THIS TU bodies one fan-out group of ICEAuthor (the declarations are in
// ICEAuthor.hpp; the foundational subset -- Construct / state getters / interval
// delegators / IsEndKeyState / GetIntervalKey / GetIntervalBracket / AdjustZoomRange
// -- is bodied in ICEAuthor.cpp). The per-TU `cl /c` gate does not link, so the
// un-bodied declarations from the other groups are fine.
//
// Group bodies:
//   ToggleKey, CopyKeyElements, PasteKeyElements, SetKeyElementValue,
//   SetKeyElementValueChange, GetElementIndexByTag, SetState.
//
// The editor edits the live take (mEditTake) and a clipboard/scratch take
// (mScratchTake); per element it caches the edited value in the 28-wide
// value/widget side-table (ElementValueCache(), base @0xEA4) and gates copy/paste
// on the 28-wide per-element enable bytes (mabElementEnabled). The element schema
// is the shared ICEElementDescriptions[48] table (ICEDataEnums.hpp); two file-local
// data tables (a per-channel copy plan and the per-channel-filtered SetState sweep)
// are reconstructed here -- FLAGGED below where their contents are not recoverable.
// ============================================================================

#include "SDKs/Packages/ICE/ICEAuthor.hpp"
#include "SDKs/Packages/ICE/ICEData.hpp"            // ICE::ICETake editor ops / ICEElementDescription / ICEValue
#include "SDKs/Packages/ICE/ICEMemory.hpp"          // ICE::ICEPointers (pulled by the layout)
#include "rw/core/stdc/stdc.h"                       // rw::core::stdc::StringCompare

namespace ICE
{

// ---------------------------------------------------------------------------
// ToggleKey
//
// Flip the current channel's current-interval boundary between a soft join and a
// hard cut for the active key edge. The active edge is the end key in the end-key
// states (resolved through the SELECT_COPY_MODE indirection) and the start key
// otherwise. If the boundary is currently soft, harden it (insert a key); if it is
// already a hard cut, soften it (remove the key). Operates on the live edit take's
// current channel / current interval.
// ---------------------------------------------------------------------------
void ICEAuthor::ToggleKey()
{
    const bool lbEndKey = IsEndKeyState(-1);

    // The current interval of the current channel (the channel's own cached
    // current-interval) is the boundary being toggled.
    const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);

    // A hard cut at this boundary for the active edge -> soften it; a soft boundary
    // -> harden it. ICEChannel::IsHardCut takes the edge offset (0 start / 1 end).
    if (mEditTake.IsHardCut(miCurrentChannel, lbEndKey))
    {
        mEditTake.Soften(miCurrentChannel, lu16Interval, lbEndKey);
    }
    else
    {
        mEditTake.Harden(miCurrentChannel, lu16Interval, lbEndKey);
    }
}

// ---------------------------------------------------------------------------
// CopyKeyElements
//
// Copy the enabled elements of the current channel's current interval OUT of the
// live edit take into the scratch/clipboard take (direction: mEditTake ->
// mScratchTake). Walks the channel's copy plan; for each planned element that is
// enabled (mabElementEnabled), copies it at the active key edge offset (end-key 1 /
// start-key 0). Stops and returns false if any copy fails; returns true when the
// whole plan copies (or the channel has no plan).
// ---------------------------------------------------------------------------
bool ICEAuthor::CopyKeyElements()
{
    const ICEElementChannel& lrChannel = gaICEElementChannels[miCurrentChannel];
    // The count is read once (ARTIST 0x82531A20 keeps it in a register across the PasteElement / IsEndKeyState calls);
    // the editor has no DWARF, so no local list covers this.
    const s32 liNumKeyElements = lrChannel.miNumKeyElements;
    for (s32 liIndex = 0; liIndex < liNumKeyElements; ++liIndex)
    {
        const s32 liElement = lrChannel.maiKeyElements[liIndex];
        if (ElementEnabled(liElement))
        {
            if (!mEditTake.CopyElement(&mScratchTake, miCurrentChannel, IsEndKeyState(-1), liElement))
            {
                return false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// PasteKeyElements
//
// Paste the enabled elements of the current channel back INTO the live edit take
// from the scratch/clipboard take (direction: mScratchTake -> mEditTake). Same plan
// walk and enable gating as CopyKeyElements, but pastes at the active key edge
// offset. Stops and returns false if any paste fails; returns true when the whole
// plan pastes (or the channel has no plan).
// ---------------------------------------------------------------------------
bool ICEAuthor::PasteKeyElements()
{
    const ICEElementChannel& lrChannel = gaICEElementChannels[miCurrentChannel];
    // The count is read once (ARTIST 0x82531A20 keeps it in a register across the PasteElement / IsEndKeyState calls);
    // the editor has no DWARF, so no local list covers this.
    const s32 liNumKeyElements = lrChannel.miNumKeyElements;
    for (s32 liIndex = 0; liIndex < liNumKeyElements; ++liIndex)
    {
        const s32 liElement = lrChannel.maiKeyElements[liIndex];
        if (ElementEnabled(liElement))
        {
            if (!mEditTake.PasteElement(&mScratchTake, miCurrentChannel, IsEndKeyState(-1), liElement))
            {
                return false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// SetKeyElementValue
//
// Set element liElement to an absolute value on the live edit take, at the active
// key edge of the current channel's current interval. The destination key is the
// current interval's bracket key (0 when the channel has no current interval) plus
// the edge offset (end-key 1 / start-key 0). The edited value is cached in the
// per-element value cache (ElementValueCache, the widget side-table) before writing
// it through to the take.
// ---------------------------------------------------------------------------
void ICEAuthor::SetKeyElementValue(s32 liElement, f32 lfValue)
{
    // Bracket key of the current channel's current interval (its own cached
    // current-interval): interval 0 -> key 0, an interior interval -> its stored
    // boundary key, the final interval -> the last key.
    const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);
    const s16 li16BracketKey = GetIntervalKey(lu16Interval);
    const bool lbEndKey = IsEndKeyState(-1);
    const u16 lu16Key = static_cast<u16>(li16BracketKey + lbEndKey);

    // Cache the edited value (the widget side-table doubles as the f32 value cache).
    ElementValueCache()[liElement] = lfValue;

    mEditTake.SetValue(liElement, lu16Key, ICEValue(lfValue));
}

// ---------------------------------------------------------------------------
// SetKeyElementValueChange
//
// Apply a relative value delta to element liElement on the live edit take. No-op
// when the delta is zero. Adds lfDelta to the cached element value, clamps the
// result to the element's [mMin, mMax] range (the description's min/max fields at
// +0x18/+0x1C), re-caches it, then writes the clamped value through to the take at
// the active key edge -- same key-edge resolution as SetKeyElementValue. liChange is
// the schema-token disambiguator carried by callers.
// ---------------------------------------------------------------------------
void ICEAuthor::SetKeyElementValueChange(s32 liElement, s32 /*liChange*/, f32 lfDelta)
{
    if (lfDelta == 0.0f)
    {
        return;
    }

    const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);
    const s16 li16BracketKey = GetIntervalKey(lu16Interval);
    const bool lbEndKey = IsEndKeyState(-1);
    const u16 lu16Key = static_cast<u16>(li16BracketKey + lbEndKey);

    // The element-description min/max bounds clamp the accumulated value (stride 0x58
    // per description): lower-bound max(val, mMin) then upper-bound min(val, mMax),
    // applied to (cachedValue + delta). mMin/mMax are ICEValue, read as their f32 view.
    const f32 lfLow  = ICEElementDescriptions[liElement].mMin.GetFloat();   // low clamp bound  (description +0x18)
    const f32 lfHigh = ICEElementDescriptions[liElement].mMax.GetFloat();   // high clamp bound (description +0x1C)

    // ICEMath::Clamp (Max then Min: fsel, ARTIST 0x8252DF2C..0x8252DF38), not a compare-and-branch pair.
    const f32 lfValue = ICEMath::Clamp(ElementValueCache()[liElement] + lfDelta, lfLow, lfHigh);

    ElementValueCache()[liElement] = lfValue;

    mEditTake.SetValue(liElement, lu16Key, ICEValue(lfValue));
}

// ---------------------------------------------------------------------------
// GetElementIndexByTag
//
// Find the element-description index whose channel matches the current channel and
// whose display name matches lpcTag. Scans the element schema from index 28 (the
// editor's tag-searchable region begins past the 28 fixed widget elements); returns
// the absolute element index on a match, -1 if none.
//
// NOTE (name vs field): despite the "ByTag" name the scan compares the element's
// DISPLAY NAME field (mpDisplayName, +0x04) against lpcTag, not mpTag (+0x00). The
// scan base is the +0x04 field of ICEElementDescriptions[28] and walks at stride 0x58;
// the string compare reads that +0x04 field (mpDisplayName) and the equality gate
// reads the following +0x08 field (miChannelNumber). Reconstructed with the named
// members that resolve to those same offsets.
// ---------------------------------------------------------------------------
s32 ICEAuthor::GetElementIndexByTag(const char* lpcTag) const
{
    for (s32 liIndex = 0; liIndex < eICE_NUM_ELEMENTS - KI_ICE_AUTHOR_ELEMENTS; ++liIndex)
    {
        const s32 liElement = KI_ICE_AUTHOR_ELEMENTS + liIndex;
        const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];
        if (lrDesc.miChannelNumber == miCurrentChannel
            && rw::core::stdc::StringCompare(lrDesc.mpDisplayName, lpcTag) == 0)
        {
            return liElement;
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// SetState
//
// The editor state-machine transition (ARTIST 0x8253CD78, 1,052 B). The editor has no PS3 counterpart and no DWARF
// dump, so the signature and the shape come from ARTIST alone: the function takes the new state and NOTHING else (the
// first float register use is `lfs f1,0xF18(r31)`, the saved parameter; IsEndKeyState receives miPrevState, 0x8253CEEC),
// the two key-selected state groups carry their own copy of the element sweep (jump table 0x8253CF84: 12 and 13 share
// 0x8253CFD4, 14 and 15 share 0x8253D094, two identical instruction streams), and the interval bracket's two outputs
// are declared without an initialiser. No-op when the target state equals the current state. Otherwise:
//   1. Save the current state as the previous state.
//   2. LEAVE-from-key (current state > INTERVAL_SETTINGS): restore the live take to the saved playback parameter and
//      restore the saved play range.
//   3. Per-old-state cleanup (switch on the still-current state):
//        OFF (0)        -> reset channel/play/zoom ranges, new edit buffer
//        ASSEMBLY_MARK(8)-> reset zoom range to [0,1]
//        ASSEMBLY_EDIT(9)-> reset the sub-parameter
//        INTERVAL_SETTINGS..EDIT_END_KEY (11..15) -> if the take is unchanged from its newest undo snapshot, discard
//                          that snapshot
//   4. Commit the new state.
//   5. ENTER-to-key (new state > INTERVAL_SETTINGS): snapshot the play range, move the take parameter onto the active
//      key edge of the current interval bracket, and re-fit the zoom window.
//   6. Per-new-state setup (switch on the new state):
//        OFF (0)        -> free the edit buffer
//        ASSEMBLY_MARK(8)-> select assembly channel 0, bind the sub-take
//        ASSEMBLY_EDIT(9)/ASSEMBLY_EDIT_PLAYING(10) -> select assembly channel 10 (9 only), move the take parameter to
//                          the current parameter
//        INTERVAL_SETTINGS(11) -> push an undo snapshot
//        START/END_KEY_SELECTED (12/13) and EDIT_START/END_KEY (14/15) -> reload the per-element value cache from the
//                          take at the resolved key edge (over the current channel's elements), then push an undo
//                          snapshot
// ---------------------------------------------------------------------------
void ICEAuthor::SetState(s32 liState)
{
    if (miState == liState)
    {
        return;
    }

    miPrevState = miState;

    // ---- 2. LEAVE-from-key: restore parameter + play range ----
    if (miState > E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS)
    {
        mEditTake.SetParameter(mfSavedParameter, false, false);
        mfRangeLo = mfSavedRangeLo;
        mfRangeHi = mfSavedRangeHi;
    }

    // ---- 3. per-old-state cleanup (state still == the old state here) ----
    switch (miState)
    {
        case E_ICE_AUTHOR_STATE_OFF:
            miCurrentChannel = 0;
            mfRangeLo = 0.0f;
            mfZoomLo  = 0.0f;
            mfRangeHi = 1.0f;
            mfZoomHi  = 1.0f;
            mEditTake.NewEditBuffer();
            break;

        case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:
        case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:
        case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:
        case E_ICE_AUTHOR_STATE_EDIT_START_KEY:
        case E_ICE_AUTHOR_STATE_EDIT_END_KEY:
            if (!mEditTake.DataChanged())
            {
                mEditTake.DiscardUndo();
            }
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:
            mfZoomLo = 0.0f;
            mfZoomHi = 1.0f;
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:
            mEditTake.SetSubParameter(0.0f);
            break;

        default:
            break;
    }

    // ---- 4. commit the new state ----
    miState = liState;

    // ---- 5. ENTER-to-key: snapshot range, seek to the key edge, re-fit zoom ----
    if (liState > E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS)
    {
        mfSavedParameter = mEditTake.GetParameter();
        mfSavedRangeLo   = mfRangeLo;
        mfSavedRangeHi   = mfRangeHi;

        const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);

        const bool lbEndKey = IsEndKeyState(-1);

        f32 lfStart;
        f32 lfEnd;
        GetIntervalBracket(lu16Interval, &lfStart, &lfEnd);

        const f32 lfTarget = lbEndKey ? lfEnd : lfStart;
        mEditTake.SetParameter(lfTarget, true, false);
        AdjustZoomRange();
    }

    // ---- 6. per-new-state setup ----
    switch (miState)
    {
        case E_ICE_AUTHOR_STATE_OFF:
            mEditTake.FreeEditBuffer();
            break;

        // The element sweep below is in the original twice (0x8253CFD4 and 0x8253D094): the key is the current
        // interval's bracket key plus one on an end-key state (the state test reads miState again, ARTIST
        // 0x8253CFD8 / 0x8253D098), and every element whose description names the current channel has its value
        // read from the take at that key into the value cache (ICEElementDescriptions rows, 28 of them).
        case E_ICE_AUTHOR_STATE_START_KEY_SELECTED:
        case E_ICE_AUTHOR_STATE_END_KEY_SELECTED:
        {
            const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);
            const bool lbEndKey = IsEndKeyState(-1);
            const u16 lu16Key = static_cast<u16>(GetIntervalKey(lu16Interval)) + lbEndKey;
            f32* lpfCache = ElementValueCache();
            for (s32 liElement = 0; liElement < KI_ICE_AUTHOR_ELEMENTS; ++liElement)
            {
                if (ICEElementDescriptions[liElement].miChannelNumber == miCurrentChannel)
                {
                    lpfCache[liElement] = mEditTake.GetValueFloat(liElement, lu16Key);
                }
            }
            mEditTake.PushUndo();
            break;
        }

        case E_ICE_AUTHOR_STATE_EDIT_START_KEY:
        case E_ICE_AUTHOR_STATE_EDIT_END_KEY:
        {
            const u16 lu16Interval = mEditTake.GetCurrentInterval(miCurrentChannel);
            const bool lbEndKey = IsEndKeyState(-1);
            const u16 lu16Key = static_cast<u16>(GetIntervalKey(lu16Interval)) + lbEndKey;
            f32* lpfCache = ElementValueCache();
            for (s32 liElement = 0; liElement < KI_ICE_AUTHOR_ELEMENTS; ++liElement)
            {
                if (ICEElementDescriptions[liElement].miChannelNumber == miCurrentChannel)
                {
                    lpfCache[liElement] = mEditTake.GetValueFloat(liElement, lu16Key);
                }
            }
            mEditTake.PushUndo();
            break;
        }

        case E_ICE_AUTHOR_STATE_INTERVAL_SETTINGS:
            mEditTake.PushUndo();
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_MARK:
            miCurrentChannel = 0;
            mEditTake.SetSubTake(mpSubTakeData, true);
            break;

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT:
            miCurrentChannel = 10;
            // falls through: ASSEMBLY_EDIT_PLAYING moves the parameter the same way (jump table 0x8253CF84, entry 10)

        case E_ICE_AUTHOR_STATE_ASSEMBLY_EDIT_PLAYING:
            mEditTake.SetParameter(mEditTake.GetParameter(), true, false);
            break;

        default:
            break;
    }
}

} // namespace ICE
