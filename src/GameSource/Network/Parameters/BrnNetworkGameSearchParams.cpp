#include <xtl.h>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "BrnNetworkGameSearchParams.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                          // CgsCore::SPrintf
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceGameFlags.h" // KU_GAME_FLAGS_RANKED
#include "GameSource/Network/Parameters/BrnNetworkParameterData.h"             // SetUpContexts, MatchmakingContext
// Include the FULL LiveRevengeManager header FIRST: it defines the real
// BrnNetwork::LiveRevengeManager (struct) and sets BRNETWORK_LIVEREVENGEMANAGER_DEFINED,
// which suppresses BrnNetworkManager.h's minimal `class LiveRevengeManager` slice (a
// struct/class tag mismatch otherwise).
#include "GameSource/Network/Managers/BrnNetworkLiveRevengeManager.h"     // LiveRevengeManager / LiveRevengeProfile
#include "GameSource/Network/Managers/BrnNetworkLiveRevengeRelationship.h"// LiveRevengeRelationship::GetTotalTakedowns / GetRivalXUID
#include "GameSource/Network/BrnNetworkManager.h"                         // BrnNetworkManager::GetLiveRevengeManager
#include <string.h>
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/Parameters/BrnNetworkGameSearchParams.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::GameSearchParamsBase::operator=              @ 0x8255EA80
//   BrnNetwork::GameSearchParamsX360::AreRivalsInSameGame    @ 0x82590FC0
//   BrnNetwork::GameSearchParamsBase::Prepare

// XPresenceCreateEnumerator / XEnumerate / XONLINE_PRESENCE / MAX_PRESENCE come from <xonline.h> (via <xtl.h>).

namespace BrnNetwork
{
    // The presence record the enumerator fills is the XDK's XONLINE_PRESENCE (xonline.h, pack 1): xuid at
    // +0x00 and dwTitleID at +0x14, 164 bytes (ARTIST strides the array by 0xA4: XMemSet count 0xA028 ==
    // 250 * 164, XEnumerate cbBuffer == 164 * count, and the fold loop's `addi r29,r29,0xA4`).

    // The Burnout title id a peer must be present in for it to count as "in the same
    // game" (asm cmplw against 0x45410806).
    static const u32 KU_BURNOUT_TITLE_ID = 0x45410806u;

    // Enumerate at most MAX_PRESENCE (xonline.h: 100) peers per XPresenceCreateEnumerator call (ARTIST
    // clamps the count to 0x64).
    static const s32 KI_MAX_PEERS_PER_ENUMERATION = MAX_PRESENCE;


    // operator= (asm @ 0x8255EA80):
    //   bl  CgsNetwork__ServerInterfaceGameSearchParamsX360   -> base copy-assign
    //   memcpy(this+0x6C, rhs+0x6C, 0x2A0)                     -> bulk payload
    //   0x83-byte lbzx/stb loop over this+0x30C from rhs+0x30C -> trailing block
    GameSearchParamsBase& GameSearchParamsBase::operator=(const GameSearchParamsBase& lrhs)
    {
        // 1. Base subobject copy-assignment (the X360 search-params block).
        static_cast<CgsNetwork::ServerInterfaceGameSearchParams&>(*this) =
            static_cast<const CgsNetwork::ServerInterfaceGameSearchParams&>(lrhs);

        // 2. The search payload, copied whole.
        memcpy(&mSearchData, &lrhs.mSearchData, sizeof(mSearchData));

        // 3. The pattern string, copied one byte at a time.
        for (s32 li = 0; li < KI_PATTERN_SIZE; ++li)
            macPattern[li] = lrhs.macPattern[li];

        return *this;
    }

    // Seed the platform search block, build the pattern (forty 16-char rival names, then the
    // search fields), store the search fields, ask for ranked games only when lbIsRanked, fill
    // in the rival names and publish the matchmaking contexts. The ranked byte of the payload
    // is not written here.
    bool GameSearchParamsBase::Prepare(s32 leGameSearchGameMode, EBrnGameState leGameState, u32 luSkillLevel,
                                       s32 leOpponentType, bool lbIsRanked, bool lbIsFreeburn,
                                       u32 luRequiredSlots, CgsNetwork::EFirewallSettings leFirewallSettings,
                                       BrnNetworkManager* lpNetworkManager, u32 luField29C)
    {
        CGS_ASSERT_AT(lpNetworkManager,
            "lpNetworkManager",
            CGS_ARTIST_FILE, 58 /* ARTIST 0x82593778 */);

        if (!CgsNetwork::ServerInterfaceGameSearchParams::Prepare())
        {
            return false;
        }

        macPattern[0] = 0;
        for (s32 liIndex = 0; liIndex < SearchData::KI_MAX_PLAYERS_UPLOAD; ++liIndex)
        {
            char lacField[10];
            CgsCore::SPrintf(lacField, sizeof(lacField), "%ds", SearchData::KI_MAX_PLAYER_NAME_LENGTH);
            strncat(macPattern, lacField, KI_PATTERN_SIZE);
            mSearchData.macPlayerNames[liIndex][0] = 0;
        }
        strncat(macPattern, "llllllbbwl", KI_PATTERN_SIZE);

        mSearchData.meGameSearchGameMode = leGameSearchGameMode;
        mSearchData.meGameState          = leGameState;
        mSearchData.muSkillLevel         = luSkillLevel;
        mSearchData.meOpponentType       = leOpponentType;
        mSearchData.muRequiredSlots      = luRequiredSlots;
        mSearchData.mbIsFreeburn         = lbIsFreeburn;
        mSearchData.mu16Field29A         = 0;
        mSearchData.muField29C           = luField29C;

        muGameFlagsMask  = CgsNetwork::KU_GAME_FLAGS_RANKED;
        muGameFlagsValue = lbIsRanked ? CgsNetwork::KU_GAME_FLAGS_RANKED : 0;

        mSearchData.meFirewallSettings = leFirewallSettings;
        FillInRivals(lpNetworkManager);

        // The platform context list is { id, value } pairs with the count after it; the
        // context helper takes it as a MatchmakingContext array and an s32 count.
        SetUpContexts(leGameSearchGameMode, lbIsRanked,
                      reinterpret_cast<s32*>(&muX360Field_68),
                      reinterpret_cast<MatchmakingContext*>(maX360Payload));
        return true;
    }

    // The pattern Prepare built.
    const char* GameSearchParamsBase::GetPattern() const
    {
        return macPattern;
    }

    // The pattern buffer's length.
    s32 GameSearchParamsBase::GetPatternLength() const
    {
        return KI_PATTERN_SIZE;
    }

    // The replicated payload's size (0x2A0).
    u32 GameSearchParamsBase::GetDataSize() const
    {
        return sizeof(mSearchData);
    }

    // The replicated payload. The const overload shares the body.
    void* GameSearchParamsBase::GetData()
    {
        return &mSearchData;
    }

    const void* GameSearchParamsBase::GetData() const
    {
        return &mSearchData;
    }

    // No custom-flag filtering: the console body of both slots is a bare `return 0`
    // (shared by identical code folding with other such functions).
    u32 GameSearchParamsBase::GetCustomFlagsMask() const
    {
        return 0;
    }

    u32 GameSearchParamsBase::GetCustomFlagsValue() const
    {
        return 0;
    }

    // ========================================================================
    // GameSearchParamsX360::AreRivalsInSameGame  @ 0x82590FC0
    //
    // For every stored live-revenge rival with a non-zero takedown history, ask
    // Xbox LIVE presence whether that rival is currently present in a Burnout
    // title, and write the yes/no answer into lpbRivalInSameGame in relationship
    // order.
    // ========================================================================
    void GameSearchParamsX360::AreRivalsInSameGame(bool* lpbRivalInSameGame,
                                                   BrnNetworkManager* lpNetworkManager)
    {
        CGS_ASSERT_AT(lpbRivalInSameGame, "lpbRivalInSameGame", CGS_ARTIST_FILE, 356 /* ARTIST 0x82590FF8 */);
        CGS_ASSERT_AT(lpNetworkManager, "lpNetworkManager", CGS_ARTIST_FILE, 357 /* ARTIST 0x8259101C */);

        LiveRevengeManager* lpLiveRevengeManager = lpNetworkManager->GetLiveRevengeManager();

        // Local scratch, matching the X360 stack frame (asserted names: laXUIDs, laPresence, liNumPeers,
        // liNumPeersRetrieved, liNumPeersToRetrieve, lBufferSize, lEnumerationHandle).
        u64 laXUIDs[LiveRevengeProfile::KI_MAX_REVENGE_HISTORY];      // one per relationship
        XONLINE_PRESENCE laPresence[LiveRevengeProfile::KI_MAX_REVENGE_HISTORY];

        // ---- Pass 1: collect the XUID of every rival with a takedown history. ----
        s32 liNumPeers = 0;
        for (s32 liIndex = 0;
             liIndex < lpLiveRevengeManager->GetNumberOfRelationships();
             ++liIndex)
        {
            if (lpLiveRevengeManager->GetRevengeRelationshipByIndex(liIndex)->GetTotalTakedowns() > 0)
            {
                laXUIDs[liNumPeers] = lpLiveRevengeManager->GetRevengeRelationshipByIndex(liIndex)->GetRivalXUID();
                ++liNumPeers;
            }
        }

        // ---- Pass 2: batch-query LIVE presence for those peers. ----
        XMemSet(laPresence, 0, sizeof(laPresence));   // 250 * 164 == 0xA028
        for (s32 liNumPeersRetrieved = 0; liNumPeers > 0; )
        {
            // ARTIST compares liNumPeers itself (0x82591164 `cmpwi r30,0x64`) before copying it (`mr r31,r30`).
            s32 liNumPeersToRetrieve = (liNumPeers < KI_MAX_PEERS_PER_ENUMERATION) ? liNumPeers : KI_MAX_PEERS_PER_ENUMERATION;

            DWORD lBufferSize;
            HANDLE lEnumerationHandle;
            CGS_ASSERT_AT(
                XPresenceCreateEnumerator(0, static_cast<u32>(liNumPeers), laXUIDs,
                                          static_cast<u32>(liNumPeersRetrieved),
                                          static_cast<u32>(liNumPeersToRetrieve),
                                          &lBufferSize, &lEnumerationHandle) == 0,
                "XPresenceCreateEnumerator( 0, liNumPeers, laXUIDs, liNumPeersRetrieved, liNumPeersToRetrieve, &lBufferSize, &lEnumerationHandle ) == ERROR_SUCCESS",
                CGS_ARTIST_FILE, 387 /* ARTIST 0x825911AC */);

            DWORD liItemsReturned;

            XEnumerate(lEnumerationHandle, &laPresence[liNumPeersRetrieved],
                       static_cast<u32>(sizeof(XONLINE_PRESENCE) * liNumPeersToRetrieve),
                       &liItemsReturned, 0);

            liNumPeers          -= liNumPeersToRetrieve;
            liNumPeersRetrieved += liNumPeersToRetrieve;
        }

        // ---- Pass 3: fold the presence results back into lpbRivalInSameGame. ----
        // ARTIST resets the count before this pass: the first laPresence record is addressed from the
        // frame with no read of liNumPeers (0x82591208 `addi r29,r1,0x844`), and
        // the assert at :402 names laPresence[ liNumPeers ].
        liNumPeers = 0;
        bool* lpbOut = lpbRivalInSameGame;
        for (s32 liIndex = 0; liIndex < lpLiveRevengeManager->GetNumberOfRelationships(); ++liIndex)
        {
            if (lpLiveRevengeManager->GetRevengeRelationshipByIndex(liIndex)->GetTotalTakedowns() > 0)
            {
                CGS_ASSERT_AT(
                    laPresence[liNumPeers].xuid ==
                        lpLiveRevengeManager->GetRevengeRelationshipByIndex(liIndex)->GetRivalXUID(),
                    "laPresence[ liNumPeers ].xuid == lpNetworkManager->GetLiveRevengeManager()->GetRevengeRelationshipByIndex( liIndex )->GetRivalXUID()",
                    CGS_ARTIST_FILE, 402 /* ARTIST 0x825912D4 */);

                *lpbOut = (laPresence[liNumPeers].dwTitleID == KU_BURNOUT_TITLE_ID);
                ++lpbOut;
                ++liNumPeers;

            }
        }

    }


    // Put the rivals the search should look for into the payload's name slots: for a rivals
    // search (with or without friends), every rival with a takedown history who is in the same
    // title right now, up to the slot count. Other searches leave the slots empty.
    void GameSearchParamsBase::FillInRivals(BrnNetworkManager* lpNetworkManager)
    {
        CGS_ASSERT_AT(lpNetworkManager, "lpNetworkManager", CGS_ARTIST_FILE, 287);

        s32  liPlayerNameIndex = 0;
        bool lbRivalInSameGame[LiveRevengeProfile::KI_MAX_REVENGE_HISTORY];
        AreRivalsInSameGame(lbRivalInSameGame, lpNetworkManager);

        switch (mSearchData.meOpponentType)
        {
        case E_SEARCH_OPPONENT_TYPES_FRIENDS_AND_RIVALS:
        case E_SEARCH_OPPONENT_TYPES_RIVALS:
        {
            LiveRevengeManager* lpLiveRevengeManager = lpNetworkManager->GetLiveRevengeManager();
            s32 liValidRivalIndex = 0;
            for (s32 liRivalIndex = 0;
                 liRivalIndex < lpLiveRevengeManager->GetNumberOfRelationships()
                     && liPlayerNameIndex < SearchData::KI_MAX_PLAYERS_UPLOAD;
                 ++liRivalIndex)
            {
                if (lpLiveRevengeManager->GetRevengeRelationshipByIndex(liRivalIndex)->GetTotalTakedowns() > 0)
                {
                    if (lbRivalInSameGame[liValidRivalIndex])
                    {
                        const char* lpcRivalName =
                            lpLiveRevengeManager->GetRevengeRelationshipByIndex(liRivalIndex)->GetRivalName()->GetPlayerName();
                        // CgsCore::StrnCpy (CgsStringUtils.h:55; ARTIST 0x82590F64).
                        CgsCore::StrnCpy(mSearchData.macPlayerNames[liPlayerNameIndex], lpcRivalName,
                                         SearchData::KI_MAX_PLAYER_NAME_LENGTH);
                        ++liPlayerNameIndex;
                    }
                    ++liValidRivalIndex;
                }
            }
            break;
        }

        case E_SEARCH_OPPONENT_TYPES_ANY:
        case E_SEARCH_OPPONENT_TYPES_FRIENDS:
            break;

        default:
            CGS_FAIL_AT("Invalid opponent type", CGS_ARTIST_FILE, 332);
            break;
        }
    }
}
