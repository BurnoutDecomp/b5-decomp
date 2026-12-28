// Home of BrnWorld::NearMissData<A,B> -- the per-race-car near-miss /
// contact / crash / takedown / check bookkeeping. Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The member bodies stand here, in the order of their DWARF lines (cpp:44..:545). The two explicit instantiations are the two
// ARTIST holds:
//
//   NearMissData<4,7>  -- the race-car near-miss vein:
//     RememberNearMiss @0x822E4608  AddContacted @0x822E4780  AddCrashed @0x822E4868
//     AddTakenDown @0x822E4950      BackupNearArray @0x822E4BE8  UpdateTimers @0x822E4330
//     HasRecentlyCrashed @0x822E46F0  HasThereBeenARecentNearMiss @0x822C8988
//     IsRecentNearMiss @0x822E4AC8  IsRecentContacted @0x822E4B58  IsRecentlyTakeDown @0x822E4A38
//
//   NearMissData<4,8>  -- the 8-slot long-list sibling:
//     RememberNearMiss @0x822E3CC8  AddContacted @0x822E3E40  AddCrashed @0x822E3F28
//     AddChecked @0x822E4010        BackupNearArray @0x822E42A8  UpdateTimers @0x822E39F0
//     HasRecentlyCrashed @0x822E3DB0  IsRecentNearMiss @0x822E40F8  IsRecentContacted @0x822E4188
//     IsRecentTrafficCheck @0x822E4218
//
// The element-array accessors (Array<VehicleTimePair,{4,7,8}>::Append/Erase/operator[]) are the
// thin explicit instantiations already committed in the sibling Array_VehicleTimePair_{4,7,8}.cpp.
#include "GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissData.h"

namespace BrnWorld
{
    // Prepare -- declared at. Empties all seven lists: one `stw 0` into each count word
    // (+0x10, +0x24, +0x48, +0x6C and the three B-sized lists), emitted inline in
    // RaceCarEntityModule::Prepare through NearMissManager::Prepare. That call site
    // does not test the result.
    template <u32 A, u32 B>
    bool NearMissData<A, B>::Prepare()
    {
        mauCurrentFrameNearTraffic.Clear();
        mauPreviousFrameNearTraffic.Clear();
        maRecentTrafficNearMisses.Clear();
        maRecentTrafficContacted.Clear();
        maRecentlyCrashedTraffic.Clear();
        maRecentlyTakenDownTraffic.Clear();
        maRecentlyCheckedTraffic.Clear();
        return true;
    }

    // RememberNearMiss -- <4,7> @0x822E4608 / <4,8> @0x822E3CC8. Log luEntityId into the
    // near-miss list with a fresh 0.5s timer, de-duping any prior record and evicting the
    // oldest (front) when the list is full.
    template <u32 A, u32 B>
    void NearMissData<A, B>::RememberNearMiss(u32 luEntityId)
    {
        VehicleTimePair loRecord;
        loRecord.miEntityId = luEntityId;
        loRecord.mfTime     = KF_INFORMATION_REMEMBER_TIME_GENERAL;

        for (u32 luIndex = 0; luIndex < maRecentTrafficNearMisses.GetLength(); ++luIndex)
        {
            if (maRecentTrafficNearMisses[luIndex].miEntityId == luEntityId)
            {
                maRecentTrafficNearMisses.Erase(luIndex);
                break;
            }
        }
        if (maRecentTrafficNearMisses.GetLength() == A)
        {
            maRecentTrafficNearMisses.Erase(0);
        }
        maRecentTrafficNearMisses.Append(loRecord);
    }

    // HasRecentlyCrashed -- <4,7> @0x822E46F0 / <4,8> @0x822E3DB0.
    // Non-const (DWARF cpp:101): ARTIST calls the non-const operator[] instance
    // (<4,8> sub_822B0608, <4,7> sub_822B0A28, shared with UpdateTimers).
    template <u32 A, u32 B>
    bool NearMissData<A, B>::HasRecentlyCrashed(u32 luEntityId)
    {
        for (u32 luIndex = 0; luIndex < maRecentlyCrashedTraffic.GetLength(); ++luIndex)
        {
            if (luEntityId == maRecentlyCrashedTraffic[luIndex].miEntityId) { return true; }
        }
        return false;
    }

    // IsRecentNearMiss -- <4,7> @0x822E4AC8 / <4,8> @0x822E40F8.
    template <u32 A, u32 B>
    bool NearMissData<A, B>::IsRecentNearMiss(u32 luEntityId) const
    {
        for (u32 luIndex = 0; luIndex < maRecentTrafficNearMisses.GetLength(); ++luIndex)
        {
            if (luEntityId == maRecentTrafficNearMisses[luIndex].miEntityId) { return true; }
        }
        return false;
    }

    // IsRecentContacted -- <4,7> @0x822E4B58 / <4,8> @0x822E4188.
    template <u32 A, u32 B>
    bool NearMissData<A, B>::IsRecentContacted(u32 luEntityId) const
    {
        for (u32 luIndex = 0; luIndex < maRecentTrafficContacted.GetLength(); ++luIndex)
        {
            if (luEntityId == maRecentTrafficContacted[luIndex].miEntityId) { return true; }
        }
        return false;
    }

    // IsRecentTrafficCheck -- <4,8> @0x822E4218. (maRecentlyCheckedTraffic, cap B.)
    template <u32 A, u32 B>
    bool NearMissData<A, B>::IsRecentTrafficCheck(u32 luEntityId) const
    {
        for (u32 luIndex = 0; luIndex < maRecentlyCheckedTraffic.GetLength(); ++luIndex)
        {
            if (luEntityId == maRecentlyCheckedTraffic[luIndex].miEntityId) { return true; }
        }
        return false;
    }

    // HasThereBeenARecentNearMiss -- <4,7> @0x822C8988. True iff the near-miss list is non-empty.
    template <u32 A, u32 B>
    bool NearMissData<A, B>::HasThereBeenARecentNearMiss() const
    {
        return maRecentTrafficNearMisses.GetLength() > 0;   // subfic/subfe at 0x822C89CC
    }

    // AddNear -- append luEntityId to the current-frame near-section working list (cap A).
    // The length<A guard silently drops the id when the working list is full. There is NO
    // assert in AddNear; the not-contained assert lives in the NearMissManager caller
    // (AddNearRaceCar/AddNearTraffic). (DWARF cpp:212)
    template <u32 A, u32 B>
    void NearMissData<A, B>::AddNear(u32 luEntityId)
    {
        if (mauCurrentFrameNearTraffic.GetLength() < A) { mauCurrentFrameNearTraffic.Append(luEntityId); }
    }

    // AddTakenDown -- <4,7> @0x822E4950. (maRecentlyTakenDownTraffic, cap B; the longer 10s timer.)
    template <u32 A, u32 B>
    void NearMissData<A, B>::AddTakenDown(u32 luEntityId)
    {
        VehicleTimePair loRecord;
        loRecord.miEntityId = luEntityId;
        loRecord.mfTime     = KF_INFORMATION_REMEMBER_TIME_TAKEDOWNS;
        for (u32 luIndex = 0; luIndex < maRecentlyTakenDownTraffic.GetLength(); ++luIndex)
        {
            if (maRecentlyTakenDownTraffic[luIndex].miEntityId == luEntityId)
            {
                maRecentlyTakenDownTraffic.Erase(luIndex);
                break;
            }
        }
        if (maRecentlyTakenDownTraffic.GetLength() == maRecentlyTakenDownTraffic.GetSize())
        {
            maRecentlyTakenDownTraffic.Erase(0);
        }
        maRecentlyTakenDownTraffic.Append(loRecord);
    }

    // AddChecked -- <4,8> @0x822E4010. (maRecentlyCheckedTraffic, cap B.)
    template <u32 A, u32 B>
    void NearMissData<A, B>::AddChecked(u32 luEntityId)
    {
        VehicleTimePair loRecord;
        loRecord.miEntityId = luEntityId;
        loRecord.mfTime     = KF_INFORMATION_REMEMBER_TIME_GENERAL;
        for (u32 luIndex = 0; luIndex < maRecentlyCheckedTraffic.GetLength(); ++luIndex)
        {
            if (maRecentlyCheckedTraffic[luIndex].miEntityId == luEntityId)
            {
                maRecentlyCheckedTraffic.Erase(luIndex);
                break;
            }
        }
        if (maRecentlyCheckedTraffic.GetLength() == maRecentlyCheckedTraffic.GetSize())
        {
            maRecentlyCheckedTraffic.Erase(0);
        }
        maRecentlyCheckedTraffic.Append(loRecord);
    }

    // IsRecentlyTakeDown -- <4,7> @0x822E4A38. (maRecentlyTakenDownTraffic, cap B.)
    // Non-const (DWARF cpp:299): calls the non-const operator[] sub_822B0A28.
    template <u32 A, u32 B>
    bool NearMissData<A, B>::IsRecentlyTakeDown(u32 luEntityId)
    {
        for (u32 luIndex = 0; luIndex < maRecentlyTakenDownTraffic.GetLength(); ++luIndex)
        {
            if (luEntityId == maRecentlyTakenDownTraffic[luIndex].miEntityId) { return true; }
        }
        return false;
    }

    // AddContacted -- <4,7> @0x822E4780 / <4,8> @0x822E3E40. (maRecentTrafficContacted, cap A.)
    template <u32 A, u32 B>
    void NearMissData<A, B>::AddContacted(u32 luEntityId)
    {
        VehicleTimePair loRecord;
        loRecord.miEntityId = luEntityId;
        loRecord.mfTime     = KF_INFORMATION_REMEMBER_TIME_GENERAL;
        for (u32 luIndex = 0; luIndex < maRecentTrafficContacted.GetLength(); ++luIndex)
        {
            if (maRecentTrafficContacted[luIndex].miEntityId == luEntityId)
            {
                maRecentTrafficContacted.Erase(luIndex);
                break;
            }
        }
        if (maRecentTrafficContacted.GetLength() == maRecentTrafficContacted.GetSize())
        {
            maRecentTrafficContacted.Erase(0);
        }
        maRecentTrafficContacted.Append(loRecord);
    }

    // AddCrashed -- <4,7> @0x822E4868 / <4,8> @0x822E3F28. (maRecentlyCrashedTraffic, cap B.)
    template <u32 A, u32 B>
    void NearMissData<A, B>::AddCrashed(u32 luEntityId)
    {
        VehicleTimePair loRecord;
        loRecord.miEntityId = luEntityId;
        loRecord.mfTime     = KF_INFORMATION_REMEMBER_TIME_GENERAL;
        for (u32 luIndex = 0; luIndex < maRecentlyCrashedTraffic.GetLength(); ++luIndex)
        {
            if (maRecentlyCrashedTraffic[luIndex].miEntityId == luEntityId)
            {
                maRecentlyCrashedTraffic.Erase(luIndex);
                break;
            }
        }
        if (maRecentlyCrashedTraffic.GetLength() == maRecentlyCrashedTraffic.GetSize())
        {
            maRecentlyCrashedTraffic.Erase(0);
        }
        maRecentlyCrashedTraffic.Append(loRecord);
    }

    // UpdateTimers -- <4,7> @0x822E4330 / <4,8> @0x822E39F0. Age every remembered record
    // by lfDeltaTime across all five VehicleTimePair lists (in declared order) and drop any
    // whose timer has fallen below zero (Erase + re-visit the shifted-down successor).
    template <u32 A, u32 B>
    void NearMissData<A, B>::UpdateTimers(f32 lfDeltaTime)
    {
        for (u32 luIndex = 0; luIndex < maRecentTrafficNearMisses.GetLength(); ++luIndex)
        {
            maRecentTrafficNearMisses[luIndex].mfTime -= lfDeltaTime;
            if (maRecentTrafficNearMisses[luIndex].mfTime < 0.0f) { maRecentTrafficNearMisses.Erase(luIndex); --luIndex; }
        }
        for (u32 luIndex = 0; luIndex < maRecentTrafficContacted.GetLength(); ++luIndex)
        {
            maRecentTrafficContacted[luIndex].mfTime -= lfDeltaTime;
            if (maRecentTrafficContacted[luIndex].mfTime < 0.0f) { maRecentTrafficContacted.Erase(luIndex); --luIndex; }
        }
        for (u32 luIndex = 0; luIndex < maRecentlyCrashedTraffic.GetLength(); ++luIndex)
        {
            maRecentlyCrashedTraffic[luIndex].mfTime -= lfDeltaTime;
            if (maRecentlyCrashedTraffic[luIndex].mfTime < 0.0f) { maRecentlyCrashedTraffic.Erase(luIndex); --luIndex; }
        }
        for (u32 luIndex = 0; luIndex < maRecentlyTakenDownTraffic.GetLength(); ++luIndex)
        {
            maRecentlyTakenDownTraffic[luIndex].mfTime -= lfDeltaTime;
            if (maRecentlyTakenDownTraffic[luIndex].mfTime < 0.0f) { maRecentlyTakenDownTraffic.Erase(luIndex); --luIndex; }
        }
        for (u32 luIndex = 0; luIndex < maRecentlyCheckedTraffic.GetLength(); ++luIndex)
        {
            maRecentlyCheckedTraffic[luIndex].mfTime -= lfDeltaTime;
            if (maRecentlyCheckedTraffic[luIndex].mfTime < 0.0f) { maRecentlyCheckedTraffic.Erase(luIndex); --luIndex; }
        }
    }

    // BackupNearArray -- <4,7> @0x822E4BE8 / <4,8> @0x822E42A8. Snapshot the live
    // near-section list into the backup (clear backup first), then clear the live list.
    // Both are Array<u32,A> (AISectionId lists), distinct from the VehicleTimePair lists.
    template <u32 A, u32 B>
    void NearMissData<A, B>::BackupNearArray()
    {
        mauPreviousFrameNearTraffic.Clear();
        for (u32 luIndex = 0; luIndex < mauCurrentFrameNearTraffic.GetLength(); ++luIndex)
        {
            mauPreviousFrameNearTraffic.Append(mauCurrentFrameNearTraffic.GetItem(luIndex));
        }
        mauCurrentFrameNearTraffic.Clear();
    }

    // IsContainedInNearArray -- is luEntityId already in the current-frame near-section list?
    // Array<u32,A>::Contains on mauCurrentFrameNearTraffic. Non-const per DWARF (cpp:516).
    template <u32 A, u32 B>
    bool NearMissData<A, B>::IsContainedInNearArray(u32 luEntityId)
    {
        return mauCurrentFrameNearTraffic.Contains(luEntityId);
    }

    template <u32 A, u32 B>
    u32 NearMissData<A, B>::GetPreviousFrameNearElement(u32 luIndex)
    {
        return mauPreviousFrameNearTraffic.GetItem(luIndex);
    }

    // GetNumPreviousFrameNearElements / GetPreviousFrameNearElement -- read back the
    // previous frame's near-section working list (the mauPreviousFrameNearTraffic snapshot that
    // BackupNearArray populated). NearMissManager::Update iterates these to replay each
    // remembered vehicle. The X360 inlines both as mauPreviousFrameNearTraffic.GetLength()/GetItem
    // (count @ +0x24, GetItem on the +0x14 array) -- see NearMissManager::Update.
    // Non-const per DWARF (cpp:531/545): ARTIST's NearMissManager::Update calls the
    // non-const Array<u32,4>::GetItem (0x822B02F0, asserts CgsArray.h:556/557).
    template <u32 A, u32 B>
    u32 NearMissData<A, B>::GetNumPreviousFrameNearElements()
    {
        return mauPreviousFrameNearTraffic.GetLength();
    }

    template class NearMissData<4, 7>;
    template class NearMissData<4, 8>;
}
