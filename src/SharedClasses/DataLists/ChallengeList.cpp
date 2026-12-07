// ChallengeList.cpp
// BrnResource::ChallengeList -- Construct / Destruct.
//
// Reconstructed from the X360 ARTIST build:
//   ChallengeList::Construct @ 0x82677D00  (executed in the boot trace)
//   ChallengeList::Destruct  @ 0x82677D78
//
// Both bodies in the binary are pointer-walk loops (the compiler strength-reduced
// the indexed member access into a marching pointer); they are re-rolled here into
// clean indexed loops over named members, which is semantic parity. The X360
// "return" of each function is the last assignment result -- a fastcall register
// artifact, not a real return value; both methods are void.
//
// The X360 inlined BaseResourcePtr::CreateFromHandle(&maStaticDataLists[i],
// &sentinel) at each iteration; the DecFIGS DWARF for both bodies shows the
// pre-inline call as ResourcePtr<ChallengeListResource>::operator=(...), i.e. the
// source was `maStaticDataLists[i] = CgsResource::NULLResourcePtr;` (assign-from-ResourceHandle,
// which resets the ResourcePtr to that handle). That public assignment is the
// faithful source-level form and exactly the observable operation; reconstructed
// as such rather than calling the protected CreateFromHandle.

#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x82324DAC and 0x82678ECC use the relative header path.
#include "SharedClasses/DataLists/ChallengeList.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"  // CgsResource::ResourceHandle (used by value below)
#include "SharedClasses/DataLists/ChallengeListResourceType.h"          // ChallengeListResource
#include "SharedClasses/DataLists/ChallengeListEntry.h"                 // ChallengeListEntry (complete: mChallengeID, content-bought type)
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT + BeginAssert/FireAssert/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"            // CgsDev::StrStream (AddListResource's streamed overflow message)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"              // CgsDev::Log::gpDebugPrint + Message::gxMessageFilterFlags (the two post-load notices)
#include "GameSource/Resource/BrnDLCManager.h"  // shared owner of ARTIST DLC feature/availability state

namespace BrnResource
{

namespace
{
    // The console's baked assert file for this TU (it ships as part of the `unity` build,
    // hence the path shape). Used only by the ONE streamed message in AddListResource; the
    // plain-string asserts go through CGS_ASSERT, which supplies __FILE__/__LINE__ per this
    // project's convention.
    const char* const KAC_CHALLENGELIST_FILE =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
        "../../SharedClasses/DataLists/ChallengeList.cpp";

    // ⛔ X360/DWARF ENUM DRIFT -- BINARY AUTHORITATIVE, and the committed
    // ChallengeListEntryAction::ECombineActionType is deliberately NOT redefined (the same
    // call this family already made for EChallengeActionType; see ChallengeListEntry.h's
    // GetActionType note). AddListResource's post-load pass is the ONLY writer of the
    // combine byte in the whole image, and the values it tests and stores do not fit the
    // committed (PS3-DWARF) enum, which ends at E_COMBINE_ACTION_INDEPENDENT == 4 /
    // E_COMBINE_ACTION_COUNT == 5:
    //   * it logs "CHAIN ON LAST ACTION" for the byte value 0   -> CHAIN really is 0 in both;
    //   * it logs "SIMULTANEOUS ON LAST ACTION" for the value 4 -> SIMULTANEOUS is 4 on the
    //     X360, not the committed 3, so the X360 enum has one extra enumerator below it;
    //   * it propagates the value 5 across every action of a challenge whose FIRST action
    //     carries 5, and
    //   * it stores 6 into the LAST action in three separate arms.
    // MEASURED over the shipped build/game/ONLINECHALLENGES.BNDL the authored combine bytes
    // are {0: 197, 1: 3, 3: 14, 4: 22, 5: 275} -- so 5 is a live authored value and the
    // committed COUNT of 5 is simply wrong for this build. Named by their X360 role and
    // used as raw byte values; RE-EXPRESS them as enumerators the moment the X360 enum is
    // decoded (its owner is the challenge-manager TU family, not this one).
    const u8 KU_COMBINE_CHAIN_X360        = 0;
    const u8 KU_COMBINE_SIMULTANEOUS_X360 = 4;
    const u8 KU_COMBINE_PROPAGATE_X360    = 5;
    const u8 KU_COMBINE_TERMINATOR_X360   = 6;
}

// ChallengeListResource::GetNumChallenges -- the count word at +0x00 (X360 reads it through
// the truncated accessor BrnResource::ChallengeListRes(a2) inside AddListResource).
u32 ChallengeListResource::GetNumChallenges() const
{
    return muNumChallenges;
}

// ChallengeList::Construct @ 0x82677D00
void ChallengeList::Construct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle.
    for ( s32 liIndex = 0; liIndex < KI_MAX_CHALLENGE_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }

    // ARTIST 0x82677D50-0x82677D58 writes the entry, list, then bought flag.
    for ( s32 liIndex = 0; liIndex < KI_MAX_FREEBURN_CHALLENGES; ++liIndex )
    {
        maSlots[ liIndex ].miEntryIndex = -1;
        maSlots[ liIndex ].miListIndex  = -1;
        maSlots[ liIndex ].mbBought     = false;
    }

    // X360: a1[3256] = 0; a1[3257] = 0;
    miCount     = 0;
    miListCount = 0;
}

// ChallengeList::Destruct @ 0x82677D78
void ChallengeList::Destruct()
{
    // X360: 32x reset of each static-data-list ResourcePtr to the invalid handle.
    for ( s32 liIndex = 0; liIndex < KI_MAX_CHALLENGE_LISTS; ++liIndex )
    {
        maStaticDataLists[ liIndex ] = CgsResource::NULLResourcePtr;
    }
}

// ============================================================================================
// ⭐ ChallengeList::AddListResource @ 0x8267B598 -- THE ONE FUNCTION THAT MAKES THE FREEBURN
// CHALLENGE TABLE REAL. Its only caller is GameDataModule::PrepareFreeburnChallengeList
// @0x8266C088 (Prepare stage 10). Two halves:
//
//   (1) REGISTRATION -- the same three steps the VehicleList/WheelList siblings do: bounds,
//       store the resource in the next list slot, then register one slot per challenge
//       (entry index = challenge ordinal, list index = this list) and bump the counts.
//       X360 offsets: `12*(miCount+86) + this` == &maSlots[miCount].miEntryIndex (because
//       12*(miCount+86) == 0x400 + 12*miCount + 8) and `12*miCount + this + 0x404` ==
//       &maSlots[miCount].miListIndex. mbBought is left untouched (only Construct zeroes it).
//
//   (2) POST-LOAD FIXUP -- what the two siblings do NOT have, and what makes landing the
//       reply handler without this function a lie: a pass over EVERY registered challenge
//       that (a) republishes muNumPlayers into both nibbles and (b) normalises the per-action
//       combine bytes, terminating the last action. The console runs it inside
//       AddListResource, so the data every consumer reads is ALREADY normalised; a table
//       registered without it would be subtly different data wearing the same shape.
//
// ⚠️ THE PASS WRITES INTO THE LOADED RESOURCE. That is the console's own behaviour -- it
// reads each record back through the CONST GetChallengeData and stores through the returned
// pointer -- so the const is stripped here at the one site, deliberately and visibly, rather
// than forking a non-const accessor the DWARF does not declare.
//
// ⚠️ The X360 bumps miCount BEFORE reading a challenge back through GetChallengeData (that
// accessor asserts index < miCount), exactly as VehicleList::AddListResource does.
// ============================================================================================
void ChallengeList::AddListResource( CgsResource::ResourcePtr<ChallengeListResource>& lrResource )
{
    // X360 @0x8267B5B0: if (miListCount >= 32) fire assert (ChallengeList.cpp:797).
    CGS_ASSERT( miListCount < KI_MAX_CHALLENGE_LISTS, "No space for more challenge lists\n" );

    const u32 luNumChallenges = lrResource->GetNumChallenges();

    // X360 @0x8267B60C: if (numChallenges + miCount > 1000) fire assert (ChallengeList.cpp:798).
    // This one is STREAMED, so it is built into a local assert buffer and fired directly --
    // the BrnGuiWorldDataController.cpp precedent for a streamed console message (the X360
    // streams into the global CgsDev::Assert::gpcMessageBuffer; a stack buffer is
    // behaviourally identical).
    if ( static_cast<s32>( luNumChallenges ) + miCount > KI_MAX_FREEBURN_CHALLENGES )
    {
        char lacMessageBuffer[ CgsDev::Assert::KI_MESSAGEBUFFERSIZE ];
        CgsDev::StrStream lStream( lacMessageBuffer, CgsDev::Assert::KI_MESSAGEBUFFERSIZE );
        lStream << "Not enough space for " << static_cast<s32>( luNumChallenges )
                << " more challenges. Already have " << miCount << "\n";
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert( lacMessageBuffer, CGS_ASSERT_LOCATION(KAC_CHALLENGELIST_FILE, 798) );
        CgsDev::Assert::EndAssert();
    }

    // X360 @0x8267B6E0: CreateFromHandle(&maStaticDataLists[miListCount], a2 + 0x14) -- the
    // inlined ResourcePtr copy-assign. Restored as the source-level operator=.
    maStaticDataLists[ miListCount ] = lrResource;

    // X360 @0x8267B6F4..0x8267B72C: one slot per challenge in this resource.
    for ( u32 luChallenge = 0; luChallenge < luNumChallenges; ++luChallenge )
    {
        maSlots[ miCount ].miEntryIndex = static_cast<s32>( luChallenge );
        maSlots[ miCount ].miListIndex  = miListCount;
        ++miCount;
    }

    // X360 @0x8267B738: ++miListCount, BEFORE the post-load pass (which resolves every slot
    // through maStaticDataLists, so the list must already be registered).
    ++miListCount;

    // ---- (2) the post-load fixup pass, over every registered challenge -------------------
    for ( s32 liChallenge = 0; liChallenge < miCount; ++liChallenge )
    {
        // X360: `result = GetChallengeData(this, liChallenge); if (!result) continue;`
        ChallengeListEntry* lpEntry =
            const_cast<ChallengeListEntry*>( GetChallengeData( liChallenge ) );
        if ( lpEntry == 0 )
        {
            continue;
        }

        // X360: read the LOW nibble, range-check it, store 17*n back -- i.e.
        // SetNumPlayers(GetNumPlayers()), which publishes the authored count into BOTH
        // nibbles. Both guards live in ChallengeListEntry.h (lines 874 / 876) and are
        // carried by the SetNumPlayers inline.
        const s32 liNumActions = lpEntry->GetNumActions();
        lpEntry->SetNumPlayers( lpEntry->GetNumPlayers() );

        // X360 `if (v24 == 1)`: a single-action challenge has nothing to chain, so its one
        // action is terminated outright.
        if ( liNumActions == 1 )
        {
            lpEntry->GetAction( 0 )->SetCombineAction(
                static_cast<ChallengeListEntryAction::ECombineActionType>(
                    KU_COMBINE_TERMINATOR_X360 ) );
            continue;
        }

        // X360 `if (*(entry + 3) == 5)`: when the FIRST action carries the propagate value,
        // every action of the challenge is forced to it.
        if ( static_cast<u8>( lpEntry->GetAction( 0 )->GetCombineAction() )
                 == KU_COMBINE_PROPAGATE_X360 )
        {
            for ( s32 liAction = 0; liAction < liNumActions; ++liAction )
            {
                lpEntry->GetAction( liAction )->SetCombineAction(
                    static_cast<ChallengeListEntryAction::ECombineActionType>(
                        KU_COMBINE_PROPAGATE_X360 ) );
            }
        }

        // X360: the last action may not be left CHAIN or SIMULTANEOUS -- there is nothing
        // after it to chain to / run simultaneously with. Each arm reports the offending
        // challenge id and then terminates the action. Both notices are gated on the
        // console's own `CgsDev::Message::gxMessageFilterFlags & 1`.
        const s32 liLastAction = liNumActions - 1;

        if ( static_cast<u8>( lpEntry->GetAction( liLastAction )->GetCombineAction() )
                 == KU_COMBINE_CHAIN_X360 )
        {
            if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) && CgsDev::Log::gpDebugPrint != 0 )
            {
                *CgsDev::Log::gpDebugPrint
                    << "CHAIN ON LAST ACTION: Challenge ID: " << lpEntry->GetChallengeID() << "\n";
            }
            lpEntry->GetAction( liLastAction )->SetCombineAction(
                static_cast<ChallengeListEntryAction::ECombineActionType>(
                    KU_COMBINE_TERMINATOR_X360 ) );
        }

        if ( static_cast<u8>( lpEntry->GetAction( liLastAction )->GetCombineAction() )
                 == KU_COMBINE_SIMULTANEOUS_X360 )
        {
            if ( ( CgsDev::Message::gxMessageFilterFlags & 1 ) && CgsDev::Log::gpDebugPrint != 0 )
            {
                *CgsDev::Log::gpDebugPrint
                    << "SIMULTANEOUS ON LAST ACTION: Challenge ID: " << lpEntry->GetChallengeID()
                    << "\n";
            }
            lpEntry->GetAction( liLastAction )->SetCombineAction(
                static_cast<ChallengeListEntryAction::ECombineActionType>(
                    KU_COMBINE_TERMINATOR_X360 ) );
        }
    }
}

// The X360 ChallengeList consumer and DLCDebugComponent::OnActivate share the same
// DLCFeatureAvailability block. Content-bought types 1 and 2 select feature slots 0 and 1.
// Keep this reader on that owner so the registered enable flags and pack mask stay connected.

// ChallengeList::GetChallengeData(s32) @ 0x82326080
// ARTIST logs an out-of-range index at ChallengeList.h:162, then resolves the entry as
//   &maStaticDataLists[ maSlots[liIndex].miListIndex ]->mpEntries[ maSlots[liIndex].miEntryIndex ]
// The list ResourcePtr is dereferenced through operator-> (the X360 BrnResource::ChallengeL
// helper @0x82324D20 == ResourcePtr<ChallengeListResource>::operator-> const, baked assert
// CgsResourcePtr.h:563), and the entry is reached by indexing mpEntries (216-byte stride).
const ChallengeListEntry* ChallengeList::GetChallengeData( s32 liIndex ) const
{
    // ARTIST 0x82326080 continues to the slot lookup after the streamed assert.
    CGS_ASSERT_STREAM_AT( liIndex >= 0 && liIndex < miCount, "Index out of range\n",
        "..\\..\\..\\SharedClasses\\DataLists/ChallengeList.h", 162 );

    return &maStaticDataLists[ maSlots[ liIndex ].miListIndex ]->mpEntries[ maSlots[ liIndex ].miEntryIndex ];
}

// ChallengeList::IsChallengeContentBought(s32) @ 0x8267BC08
// ARTIST uses feature slots 0 and 1 for content-bought types 1 and 2. The same table is
// registered by DLCDebugComponent::OnActivate; IsFeatureEnabled performs the original
// required-pack-mask test followed by the matching +0x80/+0x81 enable-byte read.
bool ChallengeList::IsChallengeContentBought( s32 liIndex ) const
{
    const u8 luType = GetChallengeData( liIndex )->GetContentBoughtType();

    if ( luType == ChallengeListEntry::E_CONTENT_BOUGHT_DLC_A )
        return g_DLCFeatureAvailability.IsFeatureEnabled( 0 );

    if ( luType == ChallengeListEntry::E_CONTENT_BOUGHT_DLC_B )
        return g_DLCFeatureAvailability.IsFeatureEnabled( 1 );

    return true;
}

} // namespace BrnResource
