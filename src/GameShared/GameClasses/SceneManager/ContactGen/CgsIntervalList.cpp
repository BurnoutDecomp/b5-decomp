// ===========================================================================
// CgsSceneManager::IntervalList — sweep-and-prune per-axis endpoint list.
//   Home: GameShared/GameClasses/SceneManager/ContactGen/CgsIntervalList.cpp
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. Eight bodies homed here:
//   AddObject / AddSentinelInterval / GetIntervalsAndRemoveObject / Prepare /
//   RemoveInterval / RemoveObject / RepairMappings / UpdateObject.
//
// Each object owns two Interval slots (a min-role and a max-role endpoint). The parallel
// ObjectToIntervalMap array records, per object, the two current slot indices so an object
// can be located/removed in O(1). The map is kept in sync by RemoveInterval / RepairMappings
// after any array move: the moved slot's owner is looked up by (mu16ObjectIndex), its role by
// (mu16Flags == 1 ? KI_MAX_INDEX : KI_MIN_INDEX), and its recorded slot is patched.
// ===========================================================================

#include "GameShared/GameClasses/SceneManager/ContactGen/CgsIntervalList.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsIntervalStack.h"  // IntervalStack (sweep scratch)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/fpu/scalar_operation.h"     // rw::math::fpu::IsZero (scalar box-extent tests)
#include "rw/math/vpu/vector3_operation.h"    // rw::math::vpu::IsValid (Vector3)

#include <algorithm>                          // std::sort (the console's own std::_Sort)
#define CGS_ARTIST_INTERVAL_LIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\ContactGen/CgsIntervalList.cpp"
#define CGS_ARTIST_ASSERT_FILE \
    CGS_ARTIST_INTERVAL_LIST_FILE

namespace CgsSceneManager
{
    CGS_STATIC_ASSERT(sizeof(Interval) == 0x18, "Native interval stride");
    CGS_STATIC_ASSERT(offsetof(Interval, mfXInterval) == 0x00, "Native interval X offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mfZMinInterval) == 0x04, "Native interval Z minimum offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mfMinusZMaxInterval) == 0x08, "Native interval negative Z maximum offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mfYMinInterval) == 0x0C, "Native interval Y minimum offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mfMinusYMaxInterval) == 0x10, "Native interval negative Y maximum offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mu16ObjectIndex) == 0x14, "Native interval object index offset");
    CGS_STATIC_ASSERT(offsetof(Interval, mu16Flags) == 0x16, "Native interval flags offset");
    CGS_STATIC_ASSERT(sizeof(ObjectToIntervalMap) == 4, "Native interval mapping stride");

    // DWARF CgsIntervalList.cpp:28 / :29. The float is at 0x820F27C4, right after CgsLooseOctree.cpp's KF_MIN_Y (0x820F27C0).
    const u16 KU_SENTINEL_OBJECT_INDEX = 65535;
    const f32 KF_SENTINEL_INTERVAL = 10000000.0f;

    // CgsIntervalList.cpp:92 @ 0x828B4658
    //
    // Binds the caller-owned interval + object-map backing storage into the list and resets
    // its live count. Always returns true (the X360 body has no failure path).
    bool IntervalList::Prepare(Interval* lpaIntervalsMem,
                               ObjectToIntervalMap* lpaObjectToIntervalMapMem,
                               u32 luMaxNumIntervals)
    {
        CGS_ASSERT_AT(lpaIntervalsMem != NULL,
            "lpaIntervalsMem != NULL", CGS_ARTIST_ASSERT_FILE, 94 /* ARTIST 0x828B468C */);

        CGS_ASSERT_AT(lpaObjectToIntervalMapMem != NULL,
            "lpaObjectToIntervalMapMem != NULL", CGS_ARTIST_ASSERT_FILE, 95 /* ARTIST 0x828B46B0 */);


        mpaIntervals           = lpaIntervalsMem;
        mpaObjectToIntervalMap = lpaObjectToIntervalMapMem;
        muMaxNumIntervals      = luMaxNumIntervals;
        muNumIntervals         = 0;
        return true;
    }

    // CgsIntervalList.cpp:134 (DWARF home; declared CgsIntervalList.h:54 of the dump). No
    // out-of-line X360 symbol: SceneSweeper's Construct carries it inlined three times
    // (0x828B57DC..0x828B5804), through CgsSceneManagerUnity (members 13 and 18).
    void IntervalList::Clear()
    {
        mpaIntervals = NULL;
        mpaObjectToIntervalMap = NULL;
        muNumIntervals = 0;
    }

    // CgsIntervalList.cpp:156 @ 0x828B46E8
    //
    // Adds one swept object: consumes TWO interval slots (a min-endpoint interval and a
    // max-endpoint interval), copies the caller's pre-built Interval records into them, and
    // records the two slot indices in the object->interval map. Asserts capacity, then that
    // the box has non-zero width/height/depth (per-lane |diff| > epsilon, folded to a Vector3
    // IsZero test of the axis-diff vector).
    void IntervalList::AddObject(u16 luObjectIndex, const Interval& lrMin, const Interval& lrMax)
    {
        const u32 luNewObjectMin = muNumIntervals++;
        CGS_ASSERT_AT(luNewObjectMin < muMaxNumIntervals, "luNewObjectMin < muMaxNumIntervals", CGS_ARTIST_ASSERT_FILE, 162);

        const u32 luNewObjectMax = muNumIntervals++;
        CGS_ASSERT_AT(luNewObjectMax < muMaxNumIntervals, "luNewObjectMax < muMaxNumIntervals", CGS_ARTIST_ASSERT_FILE, 164);

        // Per-axis extent = |min-endpoint bound - max-endpoint bound|; asserted non-degenerate.
        //   width  =  lrMin.mfXInterval        - lrMax.mfXInterval
        //   height = -lrMax.mfMinusYMaxInterval - lrMin.mfYMinInterval
        //   depth  = -lrMax.mfMinusZMaxInterval - lrMin.mfZMinInterval
        // ARTIST 0x828B4780..0x828B48F0: each extent is a float subtraction (fsubs) splatted into a VecFloat
        // (the VecFloat(float) constructor DWARF lists, through the stack) and tested with rw::math::vpu::IsZero.
        // ARTIST's operand order at 0x828B4980 / 0x828B4988 needs the VecFloat of this first test written out (the three tests do not
        // construct the same number of temporaries; DWARF's call list has the constructor before the first IsZero too).
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(VecFloat(lrMin.mfXInterval - lrMax.mfXInterval)), "Bounding box added with zero width", CGS_ARTIST_ASSERT_FILE, 167);

        CGS_ASSERT_AT(!rw::math::vpu::IsZero(-lrMax.mfMinusYMaxInterval - lrMin.mfYMinInterval), "Bounding box added with zero height", CGS_ARTIST_ASSERT_FILE, 168);

        CGS_ASSERT_AT(!rw::math::vpu::IsZero(-lrMax.mfMinusZMaxInterval - lrMin.mfZMinInterval), "Bounding box added with zero depth", CGS_ARTIST_ASSERT_FILE, 169);

        // Copy the two 24-byte Interval records into their slots (the X360 6-dword copy loops).
        mpaIntervals[luNewObjectMin] = lrMin;
        mpaIntervals[luNewObjectMax] = lrMax;

        mpaObjectToIntervalMap[luObjectIndex].SetIntervalIndex(KI_MIN_INDEX, static_cast<u16>(luNewObjectMin));
        mpaObjectToIntervalMap[luObjectIndex].SetIntervalIndex(KI_MAX_INDEX, static_cast<u16>(luNewObjectMax));
    }

    // CgsIntervalList.cpp:196 @ 0x828B49A0 (DWARF CgsIntervalList.h:108; callers SceneSweeper::AddObject 0x828B5958 and
    // SceneSweeper::UpdateObject 0x828B6160). Builds the two endpoint records from the box's corners.
    void IntervalList::AddObject(u16 luObjectIndex, Vector3 lMin, Vector3 lMax)
    {
        const u32 luNewObjectMin = muNumIntervals++;
        CGS_ASSERT_STREAM_AT(luNewObjectMin < muMaxNumIntervals, "Too many intervals: " << luNewObjectMin, CGS_ARTIST_ASSERT_FILE, 202);
        const u32 luNewObjectMax = muNumIntervals++;
        CGS_ASSERT_STREAM_AT(luNewObjectMax < muMaxNumIntervals, "Too many intervals: " << luNewObjectMax, CGS_ARTIST_ASSERT_FILE, 204);

        CGS_ASSERT_AT(rw::math::vpu::IsValid(lMin), "rw::math::IsValid( lMin )", CGS_ARTIST_ASSERT_FILE, 207);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lMax), "rw::math::IsValid( lMax )", CGS_ARTIST_ASSERT_FILE, 208);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lMax.X() - lMin.X()), "Bounding box added with zero width", CGS_ARTIST_ASSERT_FILE, 209);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lMax.Y() - lMin.Y()), "Bounding box added with zero height", CGS_ARTIST_ASSERT_FILE, 210);
        CGS_ASSERT_AT(!rw::math::vpu::IsZero(lMax.Z() - lMin.Z()), "Bounding box added with zero depth", CGS_ARTIST_ASSERT_FILE, 211);

        mpaIntervals[luNewObjectMin].SetObjectIndex(luObjectIndex);
        mpaIntervals[luNewObjectMin].SetIntervals(lMin.GetX(), lMin, lMax);
        mpaIntervals[luNewObjectMin].SetMin();

        mpaIntervals[luNewObjectMax].SetObjectIndex(luObjectIndex);
        mpaIntervals[luNewObjectMax].SetIntervals(lMax.GetX(), lMin, lMax);
        mpaIntervals[luNewObjectMax].SetMax();

        mpaObjectToIntervalMap[luObjectIndex].SetIntervalIndex(KI_MIN_INDEX, static_cast<u16>(luNewObjectMin));
        mpaObjectToIntervalMap[luObjectIndex].SetIntervalIndex(KI_MAX_INDEX, static_cast<u16>(luNewObjectMax));
    }

    // CgsIntervalList.cpp:240 @ 0x828AB088
    //
    // Compacts one interval slot out of the array. If the removed slot is not already the last
    // live slot, the last slot is copied over it (24-byte record move) and the moved record's
    // owner map entry is patched to point at the vacated index. muNumIntervals is decremented.
    // The moved slot's role selector is (mu16Flags == 1) -> KI_MAX_INDEX else KI_MIN_INDEX.
    void IntervalList::RemoveInterval(u16 luIntervalIndex)
    {
        CGS_ASSERT_AT(luIntervalIndex < muNumIntervals, "luIntervalIndex < muNumIntervals", CGS_ARTIST_ASSERT_FILE, 242);

        if (luIntervalIndex == muNumIntervals - 1)
        {
            --muNumIntervals;
        }
        else
        {
            // DWARF CgsIntervalList.cpp:251 / :252. The source is the last live slot (ARTIST 0x828AB0DC..0x828AB100) and
            // 0x828AB120 re-reads the base and the moved slot for its flags and object index.
            u32 luMinMaxIndex;
            u32 luIntervalToMove = muNumIntervals - 1;
            mpaIntervals[luIntervalIndex] = mpaIntervals[luIntervalToMove];

            if (mpaIntervals[luIntervalIndex].mu16Flags == 1)
            {
                luMinMaxIndex = KI_MAX_INDEX;
            }
            else
            {
                luMinMaxIndex = KI_MIN_INDEX;
            }
            mpaObjectToIntervalMap[mpaIntervals[luIntervalIndex].mu16ObjectIndex].SetIntervalIndex(static_cast<u8>(luMinMaxIndex), luIntervalIndex);

            --muNumIntervals;
        }
    }

    // CgsIntervalList.cpp:285 @ 0x828AB168
    //
    // Removes both of an object's intervals (min-role then max-role), asserting each recovered
    // slot still names this object, then resets the object's map entry to the empty sentinel.
    void IntervalList::RemoveObject(u16 luObjectIndex)
    {
        u16 luRemoveInterval = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MIN_INDEX);
        CGS_ASSERT_AT(mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex,
                   "mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex", CGS_ARTIST_INTERVAL_LIST_FILE, 289);
        RemoveInterval(luRemoveInterval);

        luRemoveInterval = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MAX_INDEX);
        CGS_ASSERT_AT(mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex,
                   "mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex", CGS_ARTIST_INTERVAL_LIST_FILE, 294);
        RemoveInterval(luRemoveInterval);

        mpaObjectToIntervalMap[luObjectIndex].Construct();
    }

    // CgsIntervalList.cpp:316 @ 0x828AB258
    //
    // Copies the object's two live Interval records out to the caller, removes both from the
    // list (compacting via RemoveInterval), and resets the object's map entry to empty.
    void IntervalList::GetIntervalsAndRemoveObject(u16 luObjectIndex,
                                                   Interval* lpMinIntervalOut,
                                                   Interval* lpMaxIntervalOut)
    {
        CGS_ASSERT_AT(lpMinIntervalOut != NULL, "lpMinIntervalOut != NULL", CGS_ARTIST_ASSERT_FILE, 318);
        CGS_ASSERT_AT(lpMaxIntervalOut != NULL, "lpMaxIntervalOut != NULL", CGS_ARTIST_ASSERT_FILE, 319);

        u16 luRemoveInterval = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MIN_INDEX);
        CGS_ASSERT_AT(mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex,
                   "mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex", CGS_ARTIST_ASSERT_FILE, 323);
        *lpMinIntervalOut = mpaIntervals[luRemoveInterval];
        RemoveInterval(luRemoveInterval);

        luRemoveInterval = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MAX_INDEX);
        CGS_ASSERT_AT(mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex,
                   "mpaIntervals[luRemoveInterval].GetObjectIndex() == luObjectIndex", CGS_ARTIST_ASSERT_FILE, 331);
        *lpMaxIntervalOut = mpaIntervals[luRemoveInterval];
        RemoveInterval(luRemoveInterval);

        mpaObjectToIntervalMap[luObjectIndex].Construct();
    }

    // CgsIntervalList.cpp:356 @ 0x828B4F10
    //
    // Rewrites both of an object's interval endpoint bounds in place from fresh min/max
    // vectors (used by the sweeper when a body moves without changing slot ownership). Both
    // slots share the Z-min / Y-min / -Z-max / -Y-max bounds; they differ only in mfXInterval
    // (min-role stores lMin.x, max-role stores lMax.x). Asserts both input vectors are valid.
    void IntervalList::UpdateObject(u16 luObjectIndex, const Vector3 lMin, const Vector3 lMax)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lMin), "rw::math::IsValid( lMin )", CGS_ARTIST_ASSERT_FILE, 360);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lMax), "rw::math::IsValid( lMax )", CGS_ARTIST_ASSERT_FILE, 361);

        s32 liIntervalIndex = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MIN_INDEX);
        mpaIntervals[liIntervalIndex].SetIntervals(lMin.GetX(), lMin, lMax);
        liIntervalIndex = mpaObjectToIntervalMap[luObjectIndex].GetIntervalIndex(KI_MAX_INDEX);
        mpaIntervals[liIntervalIndex].SetIntervals(lMax.GetX(), lMin, lMax);
    }

    // CgsIntervalList.cpp:682 @ 0x828AB3E8
    //
    // Rebuilds every ObjectToIntervalMap entry from the (freshly sorted) interval array: for
    // each live slot, patch the owning object's [role] slot index to that slot's array index.
    void IntervalList::RepairMappings()
    {
        // The signed loop index is declared in DecFIGS at line 684. ARTIST uses
        // cmpwi/cmpw against the interval count at 0x828AB3F0 and 0x828AB43C.
        for (s32 liCurrentInterval = 0; liCurrentInterval < static_cast<s32>(muNumIntervals); ++liCurrentInterval)
        {
            const Interval& lrInterval = mpaIntervals[liCurrentInterval];
            const u8 luMinMax = (lrInterval.mu16Flags == 1) ? KI_MAX_INDEX : KI_MIN_INDEX;
            const s32 liCurrentObjectIndex = lrInterval.mu16ObjectIndex;
            mpaObjectToIntervalMap[liCurrentObjectIndex].SetIntervalIndex(
                luMinMax, static_cast<u16>(liCurrentInterval));
        }
    }

    // CgsIntervalList.cpp:382 (DWARF home; declared CgsIntervalList.h:121). No out-of-line X360
    // symbol: SceneSweeper::SortLists @0x828D5980 carries it inlined three times (0x828D599C,
    // 0x828D59F0, 0x828D5A44), `std::_Sort<Interval*,int>` then AddSentinelInterval then
    // RepairMappings. Both sit in CgsSceneManagerUnity (members 13 and 18), so that inlining is
    // the unity build's (D1); compiled alone, SortLists calls this body.
    // Inlining directive, verified baseline (D19 amendment 2026-12-04). ARTIST holds no out-of-line
    // IntervalList::Sort and carries its body at the three SortLists sites above; in the unity TU
    // the XDK keeps the plain-inline body out of line (a call per site). The body stays in its DWARF
    // home file; the directive acts inside CgsSceneManagerUnity only. Satisfies SceneSweeper::SortLists
    // 0x828D5980. Replace by a faithful form once one passes both checks.
    __forceinline void IntervalList::Sort()
    {
        std::sort(mpaIntervals, mpaIntervals + muNumIntervals);
        AddSentinelInterval();
        RepairMappings();
    }

    // CgsIntervalList.cpp:400 @ 0x828B5178
    //
    // Appends a single terminating sentinel interval at slot muNumIntervals (NOT incremented
    // here — the caller appends it transiently), so the sweep walk always hits a guaranteed
    // endpoint. Sentinel object index is 0xFFFF and its bounds are +/-KF_SENTINEL_INTERVAL.
    void IntervalList::AddSentinelInterval()
    {
        Vector3 lSentinelMinVector;
        Vector3 lSentinelMaxVector;
        const u32 luNewObjectMax = muNumIntervals;
        CGS_ASSERT_AT(luNewObjectMax < muMaxNumIntervals, "luNewObjectMax < muMaxNumIntervals", CGS_ARTIST_INTERVAL_LIST_FILE, 408);

        lSentinelMinVector.Set(-KF_SENTINEL_INTERVAL, -KF_SENTINEL_INTERVAL, -KF_SENTINEL_INTERVAL);
        lSentinelMaxVector.Set(KF_SENTINEL_INTERVAL, KF_SENTINEL_INTERVAL, KF_SENTINEL_INTERVAL);

        mpaIntervals[luNewObjectMax].SetObjectIndex(KU_SENTINEL_OBJECT_INDEX);
        mpaIntervals[luNewObjectMax].SetIntervals(KF_SENTINEL_INTERVAL, lSentinelMinVector, lSentinelMaxVector);
        mpaIntervals[luNewObjectMax].SetMax();
    }


    // ================================================================================
    // IntervalList::SweepIntervals @ 0x828C1328 (DWARF CgsIntervalList.cpp:433)
    //
    // One walk over this list's sorted end points: a min point is tested against the open intervals on the stack in Y and Z and
    // joins them, a max point takes its interval off. The stacks and the interval cursors are __restrict: ARTIST keeps the stack's
    // length (0x828C14EC) and both end points (f30 / f31 at 0x828C1598 / 0x828C15A0) in registers across the stores to the stacks.
    void IntervalList::SweepIntervals(OverlapPairQueue* lpOverlappingPairQueue,
                                      IntervalStack* __restrict lpDynamicStack) const
    {
        u32 luNumDynamicIntervals = GetNumIntervals();                       // :435
        u32 luCurrentDynamicInterval;                                        // :436
        const Interval* __restrict lpDynamicInterval = GetInterval(0);                  // :437
        u32 liStackLength;                                                   // :438

        for (luCurrentDynamicInterval = 0; luCurrentDynamicInterval < luNumDynamicIntervals; ++luCurrentDynamicInterval)
        {
            if (lpDynamicInterval->IsMin())
            {
                const Interval& lCurrentIntervalData = *lpDynamicInterval;   // :447
                lpDynamicStack->CheckOverlappingAndAddToQueue(lCurrentIntervalData, lpOverlappingPairQueue);
                liStackLength = lpDynamicStack->Push(lCurrentIntervalData);
            }
            else
            {
                liStackLength = lpDynamicStack->Pop(lpDynamicInterval->GetObjectIndex());
            }

            ++lpDynamicInterval;
        }
    }

    // ================================================================================
    // IntervalList::SweepAgainstList @ 0x828C1520 (DWARF CgsIntervalList.cpp:480)
    //
    // Two sorted lists merged on their X end points. Stack A holds this list's open intervals and stack B the other list's; a min
    // point is tested against the other list's stack and joins its own. The sweep ends with the shorter list.
    void IntervalList::SweepAgainstList(const IntervalList& lSortedListToSweep,
                                        OverlapPairQueue* lpOverlappingPairQueue,
                                        IntervalStack* __restrict lpStaticStackA,
                                        IntervalStack* __restrict lpStaticStackB) const
    {
        u32 luNumStaticIntervalsA = GetNumIntervals();                       // :482
        u32 luNumStaticIntervalsB = lSortedListToSweep.GetNumIntervals();    // :483
        u32 luCurrentStaticIntervalA = 0;                                    // :484
        u32 luCurrentStaticIntervalB = 0;                                    // :485
        const Interval* __restrict lpStaticIntervalA;                                   // :486
        const Interval* __restrict lpStaticIntervalB;                                   // :487
        u32 luStackALength;                                                  // :488
        u32 luStackBLength;                                                  // :489

        if (luNumStaticIntervalsA == 0 || luNumStaticIntervalsB == 0)
        {
            return;
        }

        lpStaticIntervalA = GetInterval(0);
        lpStaticIntervalB = lSortedListToSweep.GetInterval(0);

        for (;;)
        {
            while (lpStaticIntervalA->GetInterval() < lpStaticIntervalB->GetInterval())
            {
                const Interval& lCurrentIntervalData = *lpStaticIntervalA;   // :511
                if (lCurrentIntervalData.IsMin())
                {
                    lpStaticStackB->CheckOverlappingAndAddToQueue(lCurrentIntervalData, lpOverlappingPairQueue);
                    luStackALength = lpStaticStackA->Push(lCurrentIntervalData);
                }
                else
                {
                    luStackALength = lpStaticStackA->Pop(lpStaticIntervalA->GetObjectIndex());
                }

                ++luCurrentStaticIntervalA;
                if (luCurrentStaticIntervalA >= luNumStaticIntervalsA)
                {
                    return;
                }
                ++lpStaticIntervalA;
            }

            while (lpStaticIntervalB->GetInterval() <= lpStaticIntervalA->GetInterval())
            {
                const Interval& lCurrentIntervalData = *lpStaticIntervalB;   // :539
                if (lCurrentIntervalData.IsMin())
                {
                    lpStaticStackA->CheckOverlappingAndAddToQueue(lCurrentIntervalData, lpOverlappingPairQueue);
                    luStackBLength = lpStaticStackB->Push(lCurrentIntervalData);
                }
                else
                {
                    luStackBLength = lpStaticStackB->Pop(lpStaticIntervalB->GetObjectIndex());
                }

                ++luCurrentStaticIntervalB;
                if (luCurrentStaticIntervalB >= luNumStaticIntervalsB)
                {
                    return;
                }
                ++lpStaticIntervalB;
            }
        }
    }
}

#undef CGS_ARTIST_INTERVAL_LIST_FILE
#undef CGS_ARTIST_ASSERT_FILE
