// ============================================================================
// SDKs/Packages/ICE/ICEDataICETake.cpp
//
// ICE::ICETake -- the camera-take EDITOR methods (the class:ICE::ICETake TU),
// separate from the runtime/eval ICETake methods that live in ICEData.cpp. This
// file holds the interval-bracket queries and the sub-take channel mark; the
// undo stack, element insert/delete/copy/paste, key harden/soften and resize
// operations are reconstructed in companion rounds.
// ============================================================================

#include "SDKs/Packages/ICE/ICEData.hpp"           // ICETake, ICEChannel, ICE_INVALID_INTERVAL
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"  // CGS_ASSERT
#include "SDKs/Packages/ICE/ICEMemory.hpp"          // ICE::spICEMemory (GetMemory / mEditHeap.Free)
#include "rw/core/stdc/stdc.h"                       // rw::core::stdc::MemCopy / MemCompare
#define CGS_ARTIST_FILE_ICEDATA_CPP "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp"

namespace ICE
{

    // ICETake::GetIntervalKey / GetIntervalBracket / GetIntervalStart / GetIntervalEnd / GetIntervalSize /
    // GetIntervalParameter / GetCurrentInterval / IsHardCut: header-inline forwarders in ICEData.hpp (DWARF ICEData.hpp:289..:294;
    // ARTIST's standalone copies of the first two are the XDK's out-of-line instances of those inlines).

    // ------------------------------------------------------------------------
    // ICETake::MarkChannelFromSubTake -- flag a channel as sourced from the
    // sub-take rather than the primary take, by setting its bit in the sub-take
    // channel mask. SetDataPointers uses this in edit mode for channels with no
    // primary-take data.
    // ------------------------------------------------------------------------
    void ICETake::MarkChannelFromSubTake(s32 liChannel)
    {
        CGS_ASSERT_AT(liChannel < 32,
            "liChannel<32",
                "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\ice\\ICEData.hpp",
                336 /* ARTIST 0x8252ADB4 */);
        mxSubTakeChannels |= (1 << liChannel);
    }

    // ------------------------------------------------------------------------
    // ICETake::FlushUndo -- drop every snapshot. Walk the intrusive undo list from
    // the head; for each node, splice it out of the ring and free it back to the
    // edit heap. The head is the self-linked sentinel (&mUndoList): when its Next
    // points back at itself the list is empty. mUndoList[0] is Next, mUndoList[1]
    // is Prev; each node's node[0]/node[1] are its own Next/Prev.
    // ------------------------------------------------------------------------
    void ICETake::FlushUndo()
    {
        while (!mUndoList.IsEmpty())
        {
            spICEMemory->mEditHeap.Free(mUndoList.RemoveHead());
        }
        muUndoUsedBytes = 0;
    }

    // ------------------------------------------------------------------------
    // ICETake::DiscardUndo -- drop only the newest snapshot (the head node) without
    // restoring it: unlink it, subtract its size from the running total, free it.
    // ------------------------------------------------------------------------
    void ICETake::DiscardUndo()
    {
        if (!mUndoList.IsEmpty())
        {
            ICETakeData* lpUndo = mUndoList.RemoveHead();
            muUndoUsedBytes -= lpUndo->ComputeActualSize();
            spICEMemory->mEditHeap.Free(lpUndo);
        }
    }

    // ------------------------------------------------------------------------
    // ICETake::PushUndo -- snapshot the live editable take onto the undo list.
    // No-op if there is no take data. Otherwise evict the OLDEST snapshots (the
    // tail = head's Prev) until the new snapshot fits the ICE_MAX_UNDO_SIZE budget,
    // then allocate a snapshot of ComputeActualSize() bytes from the edit heap, copy
    // the whole take into it, and link it at the HEAD. The take's 8-byte node base
    // doubles as the intrusive Next/Prev linkage.
    // ------------------------------------------------------------------------
    void ICETake::PushUndo()
    {
        if (mpTakeData == 0)
            return;

        const u32 luNewSize = mpTakeData->ComputeActualSize();

        // Evict oldest snapshots (the list's tail) until the new one fits.
        while (!mUndoList.IsEmpty())
        {
            if (luNewSize + muUndoUsedBytes <= ICE_MAX_UNDO_SIZE)
                break;

            ICETakeData* lpOldest = mUndoList.RemoveTail();
            muUndoUsedBytes -= lpOldest->ComputeActualSize();
            spICEMemory->mEditHeap.Free(lpOldest);
        }

        if (luNewSize + muUndoUsedBytes <= ICE_MAX_UNDO_SIZE)
        {
            const ICETakeData* lpData = mpTakeData;
            const u32 luSnapshotSize = lpData->ComputeActualSize();
            ICETakeData* lpSnapshot = static_cast<ICETakeData*>(spICEMemory->GetMemory(luSnapshotSize));
            if (lpSnapshot != 0)
            {
                rw::core::stdc::MemCopy(lpSnapshot, lpData, luSnapshotSize);
                mUndoList.AddHead(lpSnapshot);
                muUndoUsedBytes += luNewSize;
            }
        }
    }

    // ------------------------------------------------------------------------
    // ICETake::PopUndo -- restore the newest snapshot onto the live take. No-op
    // (false) if the list is empty. Otherwise the take must be editable: unlink the
    // head snapshot, subtract its size, assign it onto the live take data (copies the
    // payload, not the node base), free the node, rebind the runtime pointers over
    // the restored data and re-seed the playback parameter.
    // ------------------------------------------------------------------------
    bool ICETake::PopUndo()
    {
        if (!mUndoList.IsEmpty())
        {
            CGS_ASSERT_AT(this->IsEditable(), "this->IsEditable()", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 765);
            ICETakeData* lpData = mpTakeData;
            ICETakeData* lpUndo = mUndoList.RemoveHead();

            muUndoUsedBytes -= lpUndo->ComputeActualSize();
            *lpData = *lpUndo;             // ICETakeData::operator=
            spICEMemory->mEditHeap.Free(lpUndo);

            const f32 lfParameter = mfParameter;
            SetDataPointers(lpData, false);
            SetParameter(lfParameter, true, false);
            return true;
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // ICETake::DataChanged -- true if the live editable take differs from its newest
    // undo snapshot: false when there is no snapshot (the list is empty: ARTIST 0x82534104
    // returns 0), true when the serialised sizes differ or the payloads past the 8-byte
    // node base differ. `0 == MemCompare(...)`: ARTIST's `addi r11,r3,0 ; cntlzw` form.
    // ------------------------------------------------------------------------
    bool ICETake::DataChanged() const
    {
        return !mUndoList.IsEmpty() && !(*mpTakeData == *mUndoList.GetHead());
    }

    // ------------------------------------------------------------------------
    // ICETake::CopyKeyElement -- copy one element value from a source take/key into
    // this take at a destination key. The destination key must lie within the
    // destination channel's key count; the value is read from the source take via
    // GetValue and written here via SetValue. liElement is the element-description
    // index (the GetValue/SetValue first-arg convention); liChannel bounds the key.
    // ------------------------------------------------------------------------
    void ICETake::CopyKeyElement(s32 liChannel, u16 lu16DestKey, s32 liElement,
                                const ICETake* lpSrc, u16 lu16SrcKey)
    {
        CGS_ASSERT_AT(lu16DestKey <= mChannels[liChannel].GetNumKeys(),
            "( dest_key) <= channel.GetNumKeys()",
            "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp",
            1655);

        SetValue(liElement, lu16DestKey, lpSrc->GetValue(liElement, lu16SrcKey));
    }

    // ------------------------------------------------------------------------
    // ICETake::MoveParameter -- move an interval-boundary parameter, keeping a
    // minimum spacing of one 30fps frame from each neighbouring boundary, then
    // re-enforce spacing across the channel. liDelta offsets lu16Interval to select
    // the boundary moved; lfParameter is the requested parameter shift. Returns
    // whether the boundary parameter actually changed.
    // ------------------------------------------------------------------------
    bool ICETake::MoveParameter(s32 liChannel, u16 lu16Interval, s32 liDelta,
                                f32 lfParameter)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 2078);

        ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        const s32 liBoundary = lu16Interval + liDelta;
        if (liBoundary < 0 || liBoundary >= lrChannel.GetNumIntervals())
            return false;

        // One frame at 30 fps over the take length, in unit-interval parameter space.
        const f32 lfMinSpacing = 1.0f / (mpTakeData->GetLength() * 30.0f);

        // Every interval before the boundary keeps at least one frame, and so does every interval after it
        // (0x8252C890..0x8252C8E0).
        const f32 lfCurrent = lrChannel.GetIntervalParameter(liBoundary);
        const f32 lfNew = ICEMath::Clamp(lfCurrent + lfParameter,
                                         liBoundary * lfMinSpacing,
                                         1.0f - (lrChannel.GetNumIntervals() - liBoundary) * lfMinSpacing);

        lrChannel.SetIntervalParameter(liBoundary, lfNew);
        lrChannel.EnforceSpacing(liBoundary, lfMinSpacing);

        return lfCurrent != lfNew;
    }

    // ------------------------------------------------------------------------
    // ICETake::ChangeSize -- resize one channel's key/interval storage by building
    // a fresh max-sized edit buffer, splicing the channel's key-index and interval-
    // parameter tables across the inserted/removed run, carrying every element's
    // values across, snapshotting the prior take for undo, then copying the rebuilt
    // take back over the live one and rebinding.
    //
    // liKeyDelta/liIntervalDelta grow (>0) or shrink (<0) the channel's key/interval
    // counts; liKeyAt/liIntervalAt position the run; liLeftHardCut/liRightHardCut
    // bias the inserted interval-index run. A resize whose resulting count would
    // leave the editable range [0,100]/[0,99] is REJECTED (returns false) -- the
    // clamp only detects the out-of-range case. Returns true if resized.
    //
    // FLAG: the inserted interval-index value (loop C) is built from liKeyAt with a
    //       per-interval stride of liLeftHardCut plus the constant liRightHardCut;
    //       the operands are certain but which of the two is the stride vs the bias
    //       is reconstructed by intent (constrained, not fully pinned, by the
    //       Insert/Soften/Harden call sites).
    // FLAG: the per-element value-carry head/tail bounds follow the same insertion
    //       structure as the index/parameter rebuild (head before the gap, tail
    //       shifted by the delta, gap default-filled); the interval-element path is
    //       solid, the key-element path mirrors it by intent (the key-branch arg
    //       wiring was not bit-confirmable from the packed value-carry path).
    // ------------------------------------------------------------------------
    bool ICETake::ChangeSize(s32 liChannel, s32 liKeyDelta, u16 lu16KeyAt,
                             s32 liIntervalDelta, u16 lu16IntervalAt,
                             s32 liLeftHardCut, s32 liRightHardCut)
    {
        if (liKeyDelta == 0 && liIntervalDelta == 0)
            return true;

        const s32 liNewKeys      = mChannels[liChannel].GetNumKeys()      + liKeyDelta;
        const s32 liNewIntervals = mChannels[liChannel].GetNumIntervals() + liIntervalDelta;

        // Reject (do not clamp) a resize that would leave the editable range.
        if (liNewKeys != ICEMath::Clamp(liNewKeys, 0, ICE_MAX_EDIT_KEYS - 1))
            return false;
        if (liNewIntervals != ICEMath::Clamp(liNewIntervals, 0, ICE_MAX_EDIT_INTERVALS - 1))
            return false;

        // A fresh edit buffer: this take's 100-byte header with the channel's new counts.
        ICETakeData* lpNewData = (ICETakeData*)spICEMemory->GetMemory(ICETakeData::ComputeEditSize());
        rw::core::stdc::MemCopy(lpNewData, mpTakeData, 100);
        lpNewData->mElementCounts[liChannel].mu16Intervals = liNewIntervals;
        lpNewData->mElementCounts[liChannel].mu16Keys      = liNewKeys;

        ICETake lNewTake;
        lNewTake.Construct(mpResourceManager);
        lNewTake.SetDataPointers(lpNewData, false);

        const s32 liIntervalEnd = lu16IntervalAt + ICEMath::Max(0, liIntervalDelta);

        for (s32 liCh = 0; liCh < 12; ++liCh)
        {
            ICEChannel&       lrDst = lNewTake.mChannels[liCh];
            const ICEChannel& lrSrc = mChannels[liCh];

            if (liChannel == liCh)
            {
                // The intervals before the run keep their place.
                for (s32 liInterval = 0; liInterval < lu16IntervalAt; ++liInterval)
                {
                    const u16 lu16Key = lrSrc.GetKeyIndex(liInterval);
                    lrDst.SetIntervalParameter(liInterval, lrSrc.GetIntervalParameter(liInterval));
                    lrDst.SetIntervalKey(liInterval, lu16Key + (lu16Key >= lu16KeyAt ? liKeyDelta : 0));
                }

                // The intervals after it shift by the interval delta.
                for (s32 liInterval = liIntervalEnd; liInterval < lrDst.GetNumIntervals(); ++liInterval)
                {
                    const u16 lu16Key = lrSrc.GetKeyIndex(liInterval - liIntervalDelta);
                    lrDst.SetIntervalParameter(liInterval, lrSrc.GetIntervalParameter(liInterval - liIntervalDelta));
                    lrDst.SetIntervalKey(liInterval, lu16Key + (lu16Key >= lu16KeyAt ? liKeyDelta : 0));
                }

                // The inserted run starts at the playback parameter.
                for (s32 liRun = 0; liRun < liIntervalDelta; ++liRun)
                {
                    lrDst.SetIntervalParameter(lu16IntervalAt + liRun, mfParameter);
                    lrDst.SetIntervalKey(lu16IntervalAt + liRun, lu16KeyAt + liRun * liLeftHardCut + liRightHardCut);
                }

                // A removal keeps the old boundary when its key lies before the removed keys.
                if (lu16IntervalAt < lrDst.GetNumIntervals() && liIntervalDelta < 0)
                {
                    if (lu16KeyAt > lrSrc.GetKeyIndex(lu16IntervalAt))
                        lrDst.SetIntervalParameter(lu16IntervalAt, lrSrc.GetIntervalParameter(lu16IntervalAt));
                }
            }
            else
            {
                for (s32 liInterval = lrSrc.GetNumIntervals() - 1; liInterval >= 0; --liInterval)
                {
                    lrDst.SetIntervalKey(liInterval, lrSrc.GetKeyIndex(liInterval));
                    lrDst.SetIntervalParameter(liInterval, lrSrc.GetIntervalParameter(liInterval));
                }
            }
        }

        for (s32 liElement = 0; liElement < eICE_NUM_ELEMENTS; ++liElement)
        {
            const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];
            const s32  liElementChannel = lrDesc.miChannelNumber;
            bool lbIsKey;   // assigned, not initialised: it decides the operand order of the mullw at 0x8253C1F8
            lbIsKey = liElement < 28;
            const s32  liCount = lbIsKey ? lpNewData->GetNumKeys(liElementChannel)
                                         : lpNewData->GetNumIntervals(liElementChannel);

            if (liChannel == liElementChannel)
            {
                const s32 liAt    = lbIsKey ? lu16KeyAt : lu16IntervalAt;
                const s32 liDelta = lbIsKey ? liKeyDelta : liIntervalDelta;
                const s32 liEnd   = lbIsKey ? lu16KeyAt + ICEMath::Max(0, liKeyDelta) : liIntervalEnd;

                for (s32 liIndex = 0; liIndex < liAt; ++liIndex)
                    lNewTake.SetValue(liElement, liIndex, GetValue(liElement, liIndex));

                for (s32 liIndex = liEnd; liIndex < liCount; ++liIndex)
                    lNewTake.SetValue(liElement, liIndex, GetValue(liElement, liIndex - liDelta));

                // The inserted run takes the current value.
                const ICEValue lCurrent = GetValue(liElement);
                const s32 liRunAt  = lbIsKey ? lu16KeyAt : lu16IntervalAt;
                const s32 liRunEnd = liRunAt + (lbIsKey ? liKeyDelta : liIntervalDelta);
                for (s32 liIndex = liRunAt; liIndex < liRunEnd; ++liIndex)
                    lNewTake.SetValue(liElement, liIndex, lCurrent);
            }
            else
            {
                rw::core::stdc::MemCopy(lNewTake.mpElementData[liElement], mpElementData[liElement],
                                        lrDesc.GetDataSize(liCount));
            }
        }

        // Keep the old take for undo, copy the rebuilt one over it, rebind and re-seed the parameter.
        PushUndo();
        rw::core::stdc::MemCopy(mpTakeData, lpNewData, lpNewData->ComputeActualSize());

        const f32 lfParameter = mfParameter;
        SetDataPointers(mpTakeData, false);
        SetParameter(lfParameter, true, false);
        return true;
    }

    // ------------------------------------------------------------------------
    // ICETake::SetSize -- set channel liChannel to exactly liNumKeys keys /
    // liNumIntervals intervals by converting each target count into a delta from the
    // channel's current count and delegating to ChangeSize (run at 0, no hard-cut).
    // ------------------------------------------------------------------------
    bool ICETake::SetSize(s32 liChannel, s32 liNumKeys, s32 liNumIntervals)
    {
        return ChangeSize(liChannel,
                          liNumKeys - (s32)mChannels[liChannel].GetNumKeys(), 0,
                          liNumIntervals - (s32)mChannels[liChannel].GetNumIntervals(), 0,
                          0, 0);
    }

    // ------------------------------------------------------------------------
    // ICETake::Insert -- insert a key (and its interval) into liChannel at the
    // current playback parameter (mfParameter). With keys present, the current
    // interval and the lbAfter bias choose the run position and hard-cut flags; on an
    // empty channel the parameter is bracketed against 0.0/1.0. If the parameter
    // already coincides with an existing boundary the insert is a no-op. The deltas/
    // positions are forwarded to ChangeSize.
    // ------------------------------------------------------------------------
    bool ICETake::Insert(s32 liChannel, u8 lbAfter)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 1850);

        const ICEChannel& lrChannel = mChannels[liChannel];

        s32 liKeyDelta;
        s32 liIntervalDelta;
        s32 liKeyAt      = 0;
        s32 liIntervalAt = 0;
        const bool lbHasData = lrChannel.HasData();
        if (lbHasData)
        {
            // No insert within one frame of an existing boundary.
            const f32 lfMinSpacing = 1.0f / (mpTakeData->GetLength() * 30.0f);
            for (u16 lu16Interval = 0; lu16Interval <= lrChannel.GetNumIntervals(); ++lu16Interval)
            {
                const f32 lfBoundary = lrChannel.GetIntervalParameter(lu16Interval);
                if (mfParameter == ICEMath::Clamp(mfParameter, lfBoundary - lfMinSpacing, lfBoundary + lfMinSpacing))
                    return false;
            }

            liIntervalDelta = 1;
            liIntervalAt    = lrChannel.GetCurrentInterval() + 1;
            liKeyDelta      = (lbAfter != 0) + 1;
            liKeyAt         = lrChannel.GetKeyIndex(liIntervalAt - 1) + 1;
        }
        else
        {
            const ICEParameter lParameter(mfParameter);
            if (lParameter == ICEParameter(0.0f) || lParameter == ICEParameter(1.0f))
            {
                liKeyDelta      = 2;
                liIntervalDelta = 1;
            }
            else
            {
                liIntervalDelta = 2;
                liKeyDelta      = (lbAfter != 0) + 3;
            }
        }

        const s32 liLeftHardCut  = (lbAfter != 0) + 1;
        const s32 liRightHardCut = (lbAfter && lbHasData) ? 1 : 0;
        return ChangeSize(liChannel, liKeyDelta, liKeyAt, liIntervalDelta, liIntervalAt, liLeftHardCut, liRightHardCut);
    }

    // ------------------------------------------------------------------------
    // ICETake::Delete -- delete the current interval of liChannel. No-op (false) if
    // the channel has no intervals. Brackets the current interval, tests its right
    // (offset +1) and left (offset 0) boundaries for hard cuts, and removes one or
    // two keys: two when both probed boundaries cut, one otherwise (or when only one
    // side cuts and the parameter favours the start edge). Positioned at the current
    // interval's left key.
    // ------------------------------------------------------------------------
    bool ICETake::Delete(s32 liChannel)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 1917);

        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        f32 lfStart;
        f32 lfEnd;
        lrChannel.GetIntervalBracket(&lfStart, &lfEnd);

        const u16 lu16Interval = lrChannel.GetCurrentInterval();
        u16 lu16Key = lrChannel.GetKeyIndex(lu16Interval);

        const bool lbRightHardCut = lrChannel.IsHardCut(lu16Interval, 1);
        const bool lbLeftHardCut  = lrChannel.IsHardCut(lu16Interval, 0);
        const bool lbNearerEnd    = ICEMath::Abs(mfParameter - lfEnd) <= ICEMath::Abs(mfParameter - lfStart);

        // The key of the end edge goes when only the start edge is a hard cut, or neither is and the end is nearer
        // (0x8253C66C..0x8253C6AC).
        if ((!lbLeftHardCut && !lbRightHardCut && lbNearerEnd) || (lbLeftHardCut && !lbRightHardCut))
            ++lu16Key;

        // Two hard cuts take both keys of the interval.
        return ChangeSize(liChannel, (lbLeftHardCut && lbRightHardCut) ? -2 : -1, lu16Key, -1, lu16Interval, 0, 0);
    }

    // ------------------------------------------------------------------------
    // ICETake::DeleteLeftSideKey -- delete the key on the left side of liChannel's
    // current interval (one key for a soft boundary, two for a hard cut). No-op
    // (false) when the channel has no intervals or the current interval is 0.
    // ------------------------------------------------------------------------
    bool ICETake::DeleteLeftSideKey(s32 liChannel)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 1952);

        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        const u16 lu16Interval = lrChannel.GetCurrentInterval();
        if (lu16Interval == 0)
            return false;

        const u16 lu16Key = lrChannel.GetKeyIndex(lu16Interval);
        const s32 liKeyDelta = lrChannel.IsHardCut(0) ? -2 : -1;
        return ChangeSize(liChannel, liKeyDelta, lu16Key, -1, lu16Interval, 0, 0);
    }

    // ------------------------------------------------------------------------
    // ICETake::DeleteAssemblySoftKeys -- collapse the soft-key run spanning intervals
    // (liFirst, lu16Last) of the assembly channel (channel 10) to a single interval.
    // No-op (false) unless both bounds lie inside the assembly channel's key count
    // and span more than one interval.
    // ------------------------------------------------------------------------
    bool ICETake::DeleteAssemblySoftKeys(u16 lu16First, u16 lu16Last)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 1981);

        const u16 lu16Count = mChannels[KI_ICE_ASSEMBLY_CHANNEL].GetNumKeys();

        bool lbChanged = false;

        if (lu16First < lu16Count && lu16Last < lu16Count)
        {
            const s32 liSpan = lu16Last - lu16First;
            if (liSpan > 1)
            {
                const s32 liNumSoftKeys = liSpan - 1;
                lbChanged = ChangeSize(KI_ICE_ASSEMBLY_CHANNEL, -liNumSoftKeys, lu16First + 1, -liNumSoftKeys, lu16First, 0, 0);
            }
        }
        return lbChanged;
    }

    // ------------------------------------------------------------------------
    // ICETake::Harden -- split a soft interval boundary into a hard cut by inserting
    // one key. No-op (false) when the channel has no intervals or the boundary is
    // already a hard cut for this element. The interval's bracket (left-edge) key,
    // offset by liElement, is the insertion point.
    // ------------------------------------------------------------------------
    bool ICETake::Harden(s32 liChannel, u16 lu16Interval, s32 liElement)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 2036);

        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        if (lrChannel.IsHardCut(lu16Interval, liElement))
            return false;

        const u16 lu16Key = lrChannel.GetKeyIndex(lu16Interval);
        return ChangeSize(liChannel, 1, lu16Key + liElement, 0, lu16Interval, 0, 0);
    }

    // ------------------------------------------------------------------------
    // ICETake::Soften -- merge a hard-cut boundary back into a soft one by removing
    // one key. No-op (false) when the channel has no intervals, the boundary is not a
    // hard cut, the partner-boundary index is out of range, or the duplicated key
    // pair (elements 30/31) does not match across the cut. The partner boundary index
    // is (2*liElement + liInterval - 1); the removal is at its bracket key offset by
    // (liElement ^ 1).
    // ------------------------------------------------------------------------
    bool ICETake::Soften(s32 liChannel, u16 lu16Interval, s32 liElement)
    {
        CGS_ASSERT_AT(IsEditable(), "IsEditable()", CGS_ARTIST_FILE_ICEDATA_CPP, 2005);

        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        if (!lrChannel.IsHardCut(lu16Interval, liElement))
            return false;

        const u16 lu16Neighbour = 2 * liElement + lu16Interval - 1;
        if (lu16Neighbour != ICEMath::Clamp(lu16Neighbour, 0, lrChannel.GetNumIntervals() - 1))
            return false;

        // The eye and look spaces (elements 30 / 31) must agree across the cut.
        if (GetValue(30, lu16Neighbour) != GetValue(30, lu16Interval))
            return false;
        if (GetValue(31, lu16Neighbour) != GetValue(31, lu16Interval))
            return false;

        const u16 lu16Key = lrChannel.GetKeyIndex(lu16Neighbour);
        return ChangeSize(liChannel, -1, lu16Key + (liElement ^ 1), 0, lu16Neighbour, 0, 0);
    }

    // ------------------------------------------------------------------------
    // ICETake::CopyElement -- copy this take's current-interval element into a
    // destination take. No-op (false) when this channel has no intervals or no
    // current interval, or the destination resize is rejected. Sizes the destination
    // channel to one 2-key/1-interval span, then copies this take's bracket-key
    // (offset by liOffset) element value into destination key 0. Direction: this
    // (source) -> lpDest.
    // ------------------------------------------------------------------------
    bool ICETake::CopyElement(ICETake* lpDest, s32 liChannel, s32 liOffset, s32 liElement)
    {
        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        const u16 lu16Interval = (u16)lrChannel.GetCurrentInterval();
        if (lu16Interval == ICE_INVALID_INTERVAL)
            return false;

        if (!lpDest->SetSize(liChannel, 2, 1))
            return false;

        const u16 lu16SrcKey = (u16)(GetIntervalKey(liChannel, lu16Interval) + liOffset);
        lpDest->CopyKeyElement(liChannel, 0, liElement, this, lu16SrcKey);
        return true;
    }

    // ------------------------------------------------------------------------
    // ICETake::PasteElement -- paste a source take's element (its key 0) into this
    // take at the current interval's bracket key (offset by liOffset). No-op
    // (false) when this channel has no intervals or no current interval, or the
    // source channel has no keys / intervals. Direction: lpSrc (source) -> this.
    // ------------------------------------------------------------------------
    bool ICETake::PasteElement(ICETake* lpSrc, s32 liChannel, s32 liOffset, s32 liElement)
    {
        const ICEChannel& lrChannel = mChannels[liChannel];

        if (!lrChannel.HasData())
            return false;

        const u16 lu16Interval = (u16)lrChannel.GetCurrentInterval();
        if (lu16Interval == ICE_INVALID_INTERVAL)
            return false;

        if (lpSrc->GetNumKeys(liChannel) < 1)
            return false;

        if (lpSrc->GetNumIntervals(liChannel) < 1)
            return false;

        const u16 lu16DestKey = (u16)(GetIntervalKey(liChannel, lu16Interval) + liOffset);
        CopyKeyElement(liChannel, lu16DestKey, liElement, lpSrc, 0);
        return true;
    }
}

#undef CGS_ARTIST_FILE_ICEDATA_CPP
