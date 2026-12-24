// BrnChallengeListComponent.cpp
// BrnGui::ChallengeListComponent -- the GUI "view challenges" list component over a runtime
// BrnResource::ChallengeList. See BrnChallengeListComponent.h for the recovered layout and
// the PATH NOTE (single owning home).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   GetChallengeStyle                  @ 0x8248FB58  (pre-existing)
//   Construct                          @ 0x8242D9A0
//   GetFilteredChallenge               @ 0x8242DA38
//   GetHighlightedChallengeID          @ 0x82435040
//   HandleEveryPlayerCompletionStatus  @ 0x8241B618
//   Setup                              @ 0x82441170
//
#include "GameSource/Gui/BrnChallengeListComponent.h"
#include "GameSource/Gui/BrnGuiCache.h"                     // BrnGui::GuiCache::GetFreeburnChallengeList
#include "SharedClasses/DataLists/ChallengeList.h"          // BrnResource::ChallengeList (complete)
#include "SharedClasses/DataLists/ChallengeListEntry.h"     // BrnResource::ChallengeListEntry (complete)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"     // CgsCore::SnPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnChallengeListComponent.cpp"
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"
#include <cstring>                                          // memcpy (X360 whole-block copy)

namespace BrnGui
{

// GetChallengeStyle @ 0x8248FB58
// Resolves lID to its entry through the embedded list and forwards to the entry's style
// accessor. Call signatures settled from the call-site register setup (Hex-Rays dropped the
// index arg of GetChallengeData; the asm leaves the GetChallengeIndex result live in r4):
//   0x8248FB68  lwz r31, 0x130(r3)              ; v2 = this->mpChallengeList
//   0x8248FB70  bl  ChallengeList::GetChallengeIndex   ; (v2, r4 == lID)
//   0x8248FB74  mr  r4, r3                       ; r4 = index
//   0x8248FB7C  blt cr6, loc_8248FB8C            ; index < 0 -> entry = 0
//   0x8248FB84  bl  ChallengeList::GetChallengeData    ; (v2, r4 == index)
//   0x8248FB90  bl  ChallengeListEntry::GetChallengeStyle   ; (entry)  -- @0x823542A0
s32 ChallengeListComponent::GetChallengeStyle( CgsID lID ) const
{
    const BrnResource::ChallengeList* lpList = mpChallengeList;

    const s32 liIndex = lpList->GetChallengeIndex( lID );

    // ARTIST 0x8248FB7C `blt` over the data call to `li r3,0`: the found arm is laid out first.
    const BrnResource::ChallengeListEntry* lpEntry;
    if ( liIndex >= 0 )
    {
        lpEntry = lpList->GetChallengeData( liIndex );
    }
    else
    {
        lpEntry = 0;
    }

    return static_cast<s32>( lpEntry->GetChallengeStyle() );
}

// Construct @ 0x8242D9A0
// Chains the base GuiComponent::Construct (this + the same three args), fills the per-slot
// apt-state name buffers ("apt_state_%d" -> maacAptState, "apt_text_%d" -> maacAptStateText),
// clears the cache/list pointers and the window/dirty/show-button state, and Constructs the
// embedded every-player completion-status block.
void ChallengeListComponent::Construct( const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                        const char* lpacParentName )
{
    GuiComponent::Construct( lpacName, lpStateInterface, lpacParentName );

    // DWARF cpp:58 liIndex; the two formats are DWARF's class statics KAC_APT_STATE_FORMAT / KAC_APT_STATE_TEXT_FORMAT
    // (cpp:23 / :24).
    s32 liIndex;
    for ( liIndex = 0; liIndex < KI_MAX_DISPLAYABLE_CHALLENGES; ++liIndex )
    {
        CgsCore::SnPrintf( maacAptState[ liIndex ],     KI_MAX_STATE_STRING_LENGTH, KAC_APT_STATE_FORMAT,      liIndex );
        CgsCore::SnPrintf( maacAptStateText[ liIndex ], KI_MAX_STATE_STRING_LENGTH, KAC_APT_STATE_TEXT_FORMAT, liIndex );
    }

    mpGuiCache            = 0;
    mpChallengeList       = 0;
    miNumPlayers          = 0;
    miNumChallenges       = 0;
    miStartChallengeIndex = 0;
    miHighlightedIndex    = 0;
    mbDirty               = false;
    mbShowButton          = false;

    mEveryPlayerCompletionStatus.Construct();
}

// GetFilteredChallenge @ 0x8242DA38
// Walks the challenge list, keeping only challenges whose original player count matches
// miNumPlayers, and returns the liWantedIndex-th such challenge. When found it optionally
// reports the raw list index and returns the entry only if its content has been bought
// (otherwise 0). Returns 0 if fewer than liWantedIndex+1 matching challenges exist.
//
// (X360 reads the match key as `entry->muNumPlayers >> 4`, i.e. the ORIGINAL player-count
// nibble -- accessed here through GetOriginalNumPlayers(). FLAG: the >>4 accessor is
// GetOriginalNumPlayers rather than GetNumPlayers per the Set/Reset/original-vs-current
// nibble packing; both accessors are declared-only, so this maps the X360 shift to the
// original-count getter.)
const BrnResource::ChallengeListEntry*
ChallengeListComponent::GetFilteredChallenge( s32 liWantedIndex, s32* lpiOutIndex ) const
{
    // DWARF cpp:337..:339: lpChallengeEntry, liChallengeIndex, liFoundChallenges. The list pointer and its count are
    // read per use (ARTIST re-loads 0x130(this) for the loop test and the data call, 0x8242DA94 / 0x8242DAC4).
    const BrnResource::ChallengeListEntry* lpChallengeEntry;
    s32 liChallengeIndex;
    s32 liFoundChallenges = 0;

    for ( liChallengeIndex = 0; liChallengeIndex < mpChallengeList->GetChallengeCount(); ++liChallengeIndex )
    {
        lpChallengeEntry = mpChallengeList->GetChallengeData( liChallengeIndex );
        if ( lpChallengeEntry->GetOriginalNumPlayers() != miNumPlayers )
        {
            continue;
        }

        if ( liFoundChallenges == liWantedIndex )
        {
            if ( lpiOutIndex )
            {
                *lpiOutIndex = liChallengeIndex;
            }

            if ( !mpChallengeList->IsChallengeContentBought( liChallengeIndex ) )
            {
                return 0;
            }
            return lpChallengeEntry;
        }
        ++liFoundChallenges;
    }

    return 0;
}

// GetHighlightedChallengeID @ 0x82435040
// The CgsID of the currently highlighted challenge, or 0 when the list is empty or the
// highlighted slot resolves to no bought challenge.
CgsID ChallengeListComponent::GetHighlightedChallengeID() const
{
    // ARTIST lays the lookup out first and the `return 0` epilogue last (0x82435088): the positive tests.
    if ( miNumChallenges > 0 )
    {
        // FAKEMATCH: DWARF's variable hints for this function list no local (only the inlined
        // ChallengeListEntry::GetChallengeID), yet ARTIST calls GetFilteredChallenge once (0x82435070 tests its
        // result, then the inlined body reads it). The two-call form (no local) scores 64.3 (132 vs 92 B); the
        // stored pointer is the verified baseline until a supported form passes both checks.
        const BrnResource::ChallengeListEntry* lpEntry =
            GetFilteredChallenge( miStartChallengeIndex + miHighlightedIndex, 0 );
        if ( lpEntry )
        {
            return lpEntry->GetChallengeID();
        }
    }

    return 0;
}

// HandleEveryPlayerCompletionStatus @ 0x8241B618
// Whole-block copy of the incoming every-player completion status into the embedded block,
// then mark the view dirty. The X360 memcpy length (0x838 == 2104) is exactly
// sizeof the completion-status block.
void ChallengeListComponent::HandleEveryPlayerCompletionStatus(
    const BrnGameState::GameStateModuleIO::FburnChallengeEveryPlayerStatusData* lpStatus )
{
    memcpy( &mEveryPlayerCompletionStatus, lpStatus, sizeof( mEveryPlayerCompletionStatus ) );
    mbDirty = true;
}

// Setup @ 0x82441170
// Bind the component to a GuiCache's freeburn challenge list for a given player count. Counts
// how many challenges match liNumPlayers (their original player-count nibble), resets the
// window state, decides whether the select button shows, and refreshes the ticker.
void ChallengeListComponent::Setup( GuiCache* lpGuiCache, s32 liNumPlayers, bool lbShowButton )
{
    CGS_ASSERT_AT( lpGuiCache != 0, "lpGuiCache" , CGS_ARTIST_FILE, 283);

    miNumPlayers    = liNumPlayers;
    mpGuiCache      = lpGuiCache;
    mpChallengeList = lpGuiCache->GetFreeburnChallengeList();

    miNumChallenges       = 0;
    miStartChallengeIndex = 0;
    miHighlightedIndex    = 0;
    mbDirty               = true;

    // DWARF cpp:271 / :272: liChallengeIndex, lpChallengeEntry; the count is re-read from the list per test
    // (0x82441218 reloads 0x130(this) and 0x32E0).
    s32 liChallengeIndex;
    const BrnResource::ChallengeListEntry* lpChallengeEntry;
    for ( liChallengeIndex = 0; liChallengeIndex < mpChallengeList->GetChallengeCount(); ++liChallengeIndex )
    {
        lpChallengeEntry = mpChallengeList->GetChallengeData( liChallengeIndex );
        if ( lpChallengeEntry->GetOriginalNumPlayers() == liNumPlayers )
        {
            ++miNumChallenges;
        }
    }

    mbShowButton = ( lbShowButton && miNumChallenges > 0 );

    ShowDescriptionInTicker();
}

// ARTIST 0x8243D930, including the original four identical ticker posts.
void ChallengeListComponent::ShowDescriptionInTicker()
{
    // DWARF cpp:389..:399: lpChallenge, liActualChallengeIndex, lClearTicker, lTickerMessage. ARTIST posts the
    // message four times in a row (four inlined OutputGuiEvent copies, 0x8243DA20..0x8243DAE8) and passes the
    // string count per arm (`li r5, 2` / `li r5, 1`).
    const BrnResource::ChallengeListEntry* lpChallenge;
    s32 liActualChallengeIndex;
    GuiEventTickerClearMessages lClearTicker;
    GuiEventTickerCustomMessage lTickerMessage;

    lClearTicker.mbForceFadeOut = false;
    lClearTicker.mbDeleteChallengeMessages = true;
    mpStateInterface->OutputGuiEvent(lClearTicker);
    lpChallenge = GetFilteredChallenge(miStartChallengeIndex + miHighlightedIndex, &liActualChallengeIndex);
    lTickerMessage.Construct(true, false, true, false);
    lTickerMessage.AddString("%1", 1);
    if (lpChallenge != 0)
    {
        lTickerMessage.AddString(lpChallenge->GetDescriptionStringID(), 2);
    }
    else
    {
        lTickerMessage.AddString("No Challenges Available", 1);
    }
    mpStateInterface->OutputGuiEvent(lTickerMessage);
    mpStateInterface->OutputGuiEvent(lTickerMessage);
    mpStateInterface->OutputGuiEvent(lTickerMessage);
    mpStateInterface->OutputGuiEvent(lTickerMessage);
}

// ARTIST 0x82440F90.
bool ChallengeListComponent::HighlightPrevious()
{
    // ARTIST lays the body out first and the `return false` epilogue last (0x82441060): the positive test.
    if (miStartChallengeIndex + miHighlightedIndex > 0)
    {
        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:197
        lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
        if (miHighlightedIndex == 0) --miStartChallengeIndex;
        else --miHighlightedIndex;
        mbDirty = true;
        ShowDescriptionInTicker();
        return true;
    }
    return false;
}

// ARTIST 0x82441078.
bool ChallengeListComponent::HighlightNext()
{
    if (miStartChallengeIndex + miHighlightedIndex < miNumChallenges - 1)
    {
        GuiAudioTriggerEvent lAudioTrigger;   // DWARF cpp:235
        lAudioTrigger.Construct(7, "", "MenuToggleDefault", "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
        if (miHighlightedIndex == 4) ++miStartChallengeIndex;
        else ++miHighlightedIndex;
        mbDirty = true;
        ShowDescriptionInTicker();
        return true;
    }
    return false;
}

const char* ChallengeListComponent::KAC_STATE_NAMES[3] = { "invisible", "unCompleted", "completed" };
const char ChallengeListComponent::KAC_APT_STATE_FORMAT[13]      = "apt_state_%d";   // DWARF cpp:23
const char ChallengeListComponent::KAC_APT_STATE_TEXT_FORMAT[12] = "apt_text_%d";    // DWARF cpp:24

// ARTIST 0x82434CC8. Skip unowned content while filling the five visible slots.
// DWARF cpp:96..:103 / :138: lpChallenge, liChallengeIndex; liIndex, liActualChallengeIndex, lacBuffer[16];
// lacText[64], lacStringID[64]. liChallengeIndex = miStartChallengeIndex + liIndex (PS3 :119). ARTIST counts the
// row separately (X360 only: the second counter at 0x82434D74): a position with no challenge repeats the row
// (decremented before the loop's increment, 0x82434FE8), a position past the end hides the row.
void ChallengeListComponent::Update()
{
    const BrnResource::ChallengeListEntry* lpChallenge;
    s32 liChallengeIndex;

    if (mbDirty)
    {
        s32 liIndex;
        s32 liActualChallengeIndex;
        char lacBuffer[16];

        CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "%d", miHighlightedIndex);
        AddOutputAptViewState("apt_HighlightedIndex", lacBuffer, false);
        if (mbShowButton)
        {
            AddOutputAptViewState("apt_show_button", "1", false);
        }
        else
        {
            AddOutputAptViewState("apt_show_button", "0", false);
        }

        liIndex = 0;
        for (s32 liRow = 0; liRow < KI_MAX_DISPLAYABLE_CHALLENGES; ++liRow, ++liIndex)
        {
            liChallengeIndex = miStartChallengeIndex + liIndex;
            if (liChallengeIndex >= miNumChallenges)
            {
                AddOutputAptViewState(maacAptState[liRow], KAC_STATE_NAMES[0], false);
            }
            else
            {
                lpChallenge = GetFilteredChallenge(liChallengeIndex, &liActualChallengeIndex);
                if (lpChallenge != 0)
                {
                    // FastBitArray<2000>::IsBitSet inlined with its own range assert (CgsFastBitArray.h:396,
                    // ARTIST 0x82434E1C..0x82434EF8); there is no separate index check.
                    if (mEveryPlayerCompletionStatus.GetLocalPlayerCompletionStatus()->IsBitSet(liActualChallengeIndex))
                    {
                        AddOutputAptViewState(maacAptState[liRow], KAC_STATE_NAMES[2], false);
                    }
                    else
                    {
                        AddOutputAptViewState(maacAptState[liRow], KAC_STATE_NAMES[1], false);
                    }

                    char lacText[64];
                    char lacStringID[64];
                    CgsCore::SnPrintf(lacStringID, sizeof(lacStringID), "$CHALLENGE_COMP_DESC_%d", liRow);
                    lacStringID[63] = 0;
                    CgsCore::SnPrintf(lacText, sizeof(lacText), "%d", liChallengeIndex + 1);
                    lacText[63] = 0;
                    if (mpStateInterface->GetLanguageManager()->GetCurrentLanguage() != 10)
                    {
                        mpStateInterface->GetLanguageManager()->FormatAndAddText(
                            lacStringID + 1, "%1: %2",
                            CgsLanguage::LanguageManager::E_FORMAT_TEXT, 2,
                            lacText, CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                            lpChallenge->GetTitleStringID(), CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    }
                    else
                    {
                        mpStateInterface->GetLanguageManager()->FormatAndAddText(
                            lacStringID + 1, "%1 : %2",
                            CgsLanguage::LanguageManager::E_FORMAT_TEXT, 2,
                            lacText, CgsLanguage::LanguageManager::E_FORMAT_INTEGER,
                            lpChallenge->GetTitleStringID(), CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                    }
                    AddOutputAptViewState(maacAptStateText[liRow], lacStringID, false);
                }
                else
                {
                    --liRow;
                }
            }
        }
        mbDirty = false;
    }
}

} // namespace BrnGui
