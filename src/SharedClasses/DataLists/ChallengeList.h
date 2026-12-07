#pragma once

// BrnResource::ChallengeList aggregates loaded challenge-list resources
// and tracks per-challenge state in its slot table.

#include "types.hpp"                                                        // s32, bool widths
#include "SharedClasses/DataLists/ChallengeListEntry.h"
#include "BrnCommonTypes.h"                                                 // CgsID (typedef u64)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"          // CgsResource::ResourcePtr<T>, BaseResourcePtr, ResourceHandle

namespace BrnResource
{

struct ChallengeListResource;

// ChallengeList.h:49 -- one per-challenge runtime slot. POD; DWARF offsets:
// mbBought @+0, miListIndex @+4, miEntryIndex @+8. Namespace-scope sibling of
// ChallengeList (DWARF qualifies it BrnResource::ChallengeSlot, not nested).
struct ChallengeSlot
{
    bool mbBought;       // :51  @+0
    s32  miListIndex;    // :52  @+4
    s32  miEntryIndex;   // :53  @+8
};

// ChallengeList.h:65
class ChallengeList
{
public:
    static const s32 KI_MAX_CHALLENGE_LISTS     = 32;   // :70
    static const s32 KI_MAX_FREEBURN_CHALLENGES = 1000; // :73
    static const s32 KI_MAX_PROFILE_CHALLENGES  = 2000; // :74

    void Construct();   // :77  RECONSTRUCTED
    void Destruct();    // :80  RECONSTRUCTED

    // :92  RECONSTRUCTED @0x8267B598 (challenge-list wave 2026-08-27) -- registration +
    // the console's post-load fixup pass. Its only caller is
    // BrnResource::GameDataModule::PrepareFreeburnChallengeList @0x8266C088 (Prepare stage 10).
    void                       AddListResource(CgsResource::ResourcePtr<ChallengeListResource>& lrResource);
    // :95  RECONSTRUCTED (X360-inlined; replaces the return-0 gate that lived in
    // BrnFriendsListLinkGates.cpp until this wave made the table real).
    s32                        GetChallengeCount() const { return miCount; }

    const ChallengeListEntry*  GetChallengeData(s32 liIndex) const;                  // :98
    const ChallengeListEntry*  GetChallengeData(CgsID lID) const
    {
        const s32 liIndex = GetChallengeIndex(lID);
        if (liIndex >= 0)
            return GetChallengeData(liIndex);
        return 0;
    }
    // DecFIGS ChallengeList.h:202. ARTIST retains a callable copy at 0x82326168.
    s32 GetChallengeIndex(CgsID lId) const
    {
        for (s32 liIndex = 0; liIndex < miCount; ++liIndex)
        {
            if (GetChallengeData(liIndex)->GetChallengeID() == lId)
            {
                return liIndex;
            }
        }
        return -1;
    }
    bool                       IsChallengeInList(CgsID lID) const;                   // :107
    bool                       IsChallengeContentBought(s32 liIndex) const;          // :110
    bool                       IsChallengeContentBought(CgsID lID) const;            // :113
    void                       SetChallengeContentBought(s32 liIndex, bool lbBought); // :116
    void                       SetChallengeContentBought(CgsID lID, bool lbBought);   // :119

private:
    // ---- layout (DWARF offsets) ----
    CgsResource::ResourcePtr<ChallengeListResource> maStaticDataLists[KI_MAX_CHALLENGE_LISTS]; // :124
    ChallengeSlot                                   maSlots[KI_MAX_FREEBURN_CHALLENGES];       // :125
    s32                                             miCount;                                   // :126
    s32                                             miListCount;                               // :127
};

} // namespace BrnResource
