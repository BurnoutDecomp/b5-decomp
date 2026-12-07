// Bodies for the online scoreboard browser debug component, reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                     @ 0x82585858
//   Prepare                       @ 0x825858D8
//   Release                       @ 0x82585918
//   GetName                       @ 0x82585958 -> "Scoreboards"
//   GetIndexes (static cb)        @ 0x82585968   (Category changed -> select indexes)
//   GetVariations (static cb)     @ 0x825859C0   (Index changed    -> select variations)
//   GetScoreboard (static cb)     @ 0x82585A28   (Variation changed-> show scoreboard)
//   HandleScoreboardHeadingEvent  @ 0x82585A88
//   OnActivate                    @ 0x8258AE08
//   HandleScoreboardEvent         @ 0x8258AE38
//
// The component implements a Category -> Index -> Variation -> Scoreboard drill-down inside the debug
// menu. When a downloaded heading list arrives (HandleScoreboardHeadingEvent), it (re)builds the matching
// drop-down: copies each heading name into its char buffer, fills the parallel DebugUI::StringList option
// table, resets the selection int to 0, unregisters the now-stale downstream variables, then registers the
// variable with its change/select callbacks, range and option list. Changing a selection fires the matching
// static callback, which dispatches a freshly built NetworkInSelectScoreboardEvent through the manager to
// pull the next level down.
//
// The names are copied through CgsCore::StrnCpy (CgsStringUtils.h:55; ARTIST inlines it with its "String
// too long: <name>" assert at 0x82585C8C / 0x82585E30 / 0x82585FE0). The decompiler's
// sub_8282D720 is DebugComponent::RegisterVariable(s32*, name); sub_8282F598 is DebugComponent::SetRange.

#include "GameSource/Network/Debug Components/BrnNetworkScoreboardDebugComponent.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#include "GameSource/Network/Managers/BrnNetworkScoreboardManager.h"   // ScoreboardManager::HandleScoreboardEvent
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT_AT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"       // CgsCore::StrnCpy
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Debug Components/BrnNetworkScoreboardDebugComponent.cpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h" // original streamed assert messages
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint (PrintScoreboard)
#include <cstring>                                    // std::strlen / std::strncpy

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Debug Components/BrnNetworkScoreboardDebugComponent.cpp".

namespace BrnNetwork
{
    using CgsDev::DebugUI::StringList;
    namespace IO = BrnNetwork::BrnNetworkModuleIO;

    // ----------------------------------------------------------------------------------------------
    // Construct / lifecycle
    // ----------------------------------------------------------------------------------------------

    // @ 0x82585858. Cache the manager back-pointer, build the working scoreboard, reset the three
    // selections to "none" and register the component with the debug menu.
    void ScoreboardDebugComponent::Construct(ScoreboardManager* lpScoreboardManager)
    {
        CGS_ASSERT_AT(lpScoreboardManager != 0,
            "lpScoreboardManager", CGS_ARTIST_FILE, 45 /* ARTIST 0x82585884 */);
        mpScoreboardManager = lpScoreboardManager;

        mScoreboard.Construct();

        miCategory  = KI_NONE_SELECTED;
        miIndex     = KI_NONE_SELECTED;
        miVariation = KI_NONE_SELECTED;

        Register();
    }

    // @ 0x825858D8. Re-prepare: reset selections to "none" and rebuild the scoreboard. Note the X360
    // body calls Scoreboard::Construct (not Prepare) here, matching Construct.
    bool ScoreboardDebugComponent::Prepare()
    {
        miCategory  = KI_NONE_SELECTED;
        miIndex     = KI_NONE_SELECTED;
        miVariation = KI_NONE_SELECTED;

        mScoreboard.Construct();
        return true;
    }

    // @ 0x82585918. Reset selections to "none" and tear down the scoreboard.
    bool ScoreboardDebugComponent::Release()
    {
        miCategory  = KI_NONE_SELECTED;
        miIndex     = KI_NONE_SELECTED;
        miVariation = KI_NONE_SELECTED;

        mScoreboard.Destruct();
        return true;
    }

    // @ 0x82585958.
    const char* ScoreboardDebugComponent::GetName() const
    {
        return "Scoreboards";
    }

    // @ 0x8258AE08. When the debug menu opens this component, kick off the browse at the top level:
    // dispatch a "get headings" select event (meSelectType == 1). The X360 builds the 16-byte event on
    // the stack and writes ONLY the +0xC discriminator; the three value fields are left uninitialised
    // (they are not consumed by the top-level request).
    void ScoreboardDebugComponent::OnActivate()
    {
        IO::NetworkInSelectScoreboardEvent lEvent;
        lEvent.GetCategories();   // top-level: select category list / download headings (EState GETTING_HEADINGS)
        mpScoreboardManager->HandleScoreboardEvent(&lEvent);
    }

    // ----------------------------------------------------------------------------------------------
    // Menu-change callbacks (static; lpUserData is the component). Each commits the current selection
    // for its level by dispatching the matching select event, but only once every higher level has
    // been chosen (the -1 guards). The leading lpValue (the changed variable) is unused.
    // ----------------------------------------------------------------------------------------------

    // @ 0x82585968. Category changed -> request the index list for that category.
    void ScoreboardDebugComponent::GetIndexes(void* /*lpValue*/, void* lpUserData)
    {
        ScoreboardDebugComponent* lpThis = static_cast<ScoreboardDebugComponent*>(lpUserData);
        if (lpThis->miCategory != KI_NONE_SELECTED)
        {
            lpThis->UnregisterVariable(&lpThis->miIndex);
            IO::NetworkInSelectScoreboardEvent lEvent;
            lEvent.GetIndexes(lpThis->miCategory);
            lpThis->mpScoreboardManager->HandleScoreboardEvent(&lEvent);
        }
    }

    // @ 0x825859C0. Index changed -> request the variation list (needs both category and index set).
    void ScoreboardDebugComponent::GetVariations(void* /*lpValue*/, void* lpUserData)
    {
        ScoreboardDebugComponent* lpThis = static_cast<ScoreboardDebugComponent*>(lpUserData);
        if (lpThis->miCategory != KI_NONE_SELECTED && lpThis->miIndex != KI_NONE_SELECTED)
        {
            lpThis->UnregisterVariable(&lpThis->miVariation);
            IO::NetworkInSelectScoreboardEvent lEvent;
            lEvent.GetVariations(lpThis->miIndex);
            lpThis->mpScoreboardManager->HandleScoreboardEvent(&lEvent);
        }
    }

    // @ 0x82585A28. Variation changed -> show the scoreboard (needs all three levels set).
    void ScoreboardDebugComponent::GetScoreboard(void* /*lpValue*/, void* lpUserData)
    {
        ScoreboardDebugComponent* lpThis = static_cast<ScoreboardDebugComponent*>(lpUserData);
        if (lpThis->miCategory != KI_NONE_SELECTED && lpThis->miIndex != KI_NONE_SELECTED &&
            lpThis->miVariation != KI_NONE_SELECTED)
        {
            IO::NetworkInSelectScoreboardEvent lEvent;
            lEvent.GetScoreboard(lpThis->miVariation);
            lpThis->mpScoreboardManager->HandleScoreboardEvent(&lEvent);
        }
    }

    // ----------------------------------------------------------------------------------------------
    // Heading-list ingest
    // ----------------------------------------------------------------------------------------------

    // @ 0x82585A88. A heading list arrived from the server; rebuild the matching debug-menu drop-down.
    // DWARF (BrnNetworkUnity): a switch on GetHeadingType() (ARTIST inlines it with its
    // BrnNetworkOutEventTypeDefs.h:1778 assert and calls it out of line inside the default arm's
    // streamed message), one loop per list (liCategoryIndex / liIndexIndex / liVariationIndex,
    // cpp:285/313/337), each name copied through CgsCore::StrnCpy from GetHeading(li).
    void ScoreboardDebugComponent::HandleScoreboardHeadingEvent(
        IO::NetworkOutScoreboardHeadingList* lpHeadingEvent)
    {
        CGS_ASSERT_AT(lpHeadingEvent, "lpHeadingEvent", CGS_ARTIST_FILE, 279);

        switch (lpHeadingEvent->GetHeadingType())
        {
        case IO::E_HEADING_CATEGORY:
        {
            for (s32 liCategoryIndex = 0; liCategoryIndex < lpHeadingEvent->miLength; ++liCategoryIndex)
            {
                CgsCore::StrnCpy(maacCategories[liCategoryIndex], lpHeadingEvent->GetHeading(liCategoryIndex), KI_NAME_LENGTH);
                maCategoryList[liCategoryIndex].miValue = liCategoryIndex;
                maCategoryList[liCategoryIndex].mpcName = maacCategories[liCategoryIndex];
            }

            miCategory = 0;
            UnregisterVariable(&miIndex);
            UnregisterVariable(&miVariation);
            RegisterVariable(&miCategory, "Category");
            SetChangeCallback(&miCategory, &GetIndexes, this);
            SetSelectCallback(&miCategory, &GetIndexes, this);
            SetRange(&miCategory, 0, lpHeadingEvent->miLength - 1);
            SetOptions(&miCategory, maCategoryList);
            break;
        }

        case IO::E_HEADING_INDEX:
        {
            for (s32 liIndexIndex = 0; liIndexIndex < lpHeadingEvent->miLength; ++liIndexIndex)
            {
                CgsCore::StrnCpy(maacIndexes[liIndexIndex], lpHeadingEvent->GetHeading(liIndexIndex), KI_NAME_LENGTH);
                maIndexList[liIndexIndex].miValue = liIndexIndex;
                maIndexList[liIndexIndex].mpcName = maacIndexes[liIndexIndex];
            }

            miIndex = 0;
            UnregisterVariable(&miVariation);
            RegisterVariable(&miIndex, "Index");
            SetChangeCallback(&miIndex, &GetVariations, this);
            SetSelectCallback(&miIndex, &GetVariations, this);
            SetRange(&miIndex, 0, lpHeadingEvent->miLength - 1);
            SetOptions(&miIndex, maIndexList);
            break;
        }

        case IO::E_HEADING_VARIATION:
        {
            for (s32 liVariationIndex = 0; liVariationIndex < lpHeadingEvent->miLength; ++liVariationIndex)
            {
                CgsCore::StrnCpy(maacVariations[liVariationIndex], lpHeadingEvent->GetHeading(liVariationIndex), KI_NAME_LENGTH);
                maVariationList[liVariationIndex].miValue = liVariationIndex;
                maVariationList[liVariationIndex].mpcName = maacVariations[liVariationIndex];
            }

            miVariation = 0;
            RegisterVariable(&miVariation, "Variation");
            SetChangeCallback(&miVariation, &GetScoreboard, this);
            SetSelectCallback(&miVariation, &GetScoreboard, this);
            SetRange(&miVariation, 0, lpHeadingEvent->miLength - 1);
            SetOptions(&miVariation, maVariationList);
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Unhandled scoreboard event type: " << lpHeadingEvent->GetHeadingType() << "\n",
                               CGS_ARTIST_FILE, 359);
            break;
        }
    }

    // @ 0x8258AE38. A downloaded scoreboard arrived; copy it into the working scoreboard and (re)render
    // it. The X360 memcpy's the whole 0xB6C-byte Scoreboard payload, then calls PrintScoreboard(this).
    void ScoreboardDebugComponent::HandleScoreboardEvent(const Scoreboard* lpScoreboard)
    {
        CGS_ASSERT_AT(lpScoreboard != 0,
            "lpScoreboardEvent", CGS_ARTIST_FILE, 378 /* ARTIST 0x8258AE64 */);
        mScoreboard = *lpScoreboard;   // X360: memcpy(this+0xC, src, 0xB6C) -- whole Scoreboard payload
        PrintScoreboard(this);         // render the freshly copied scoreboard (ARTIST 0x8258AE90: mr r3,r31 ; bl PrintScoreboard)
    }

    // Dump the working scoreboard to the debug log: a title banner, the tab-separated
    // column titles, then one tab-separated line per row. A debug callback: the void* is the
    // component (DWARF _compile/BrnNetworkUnity.cpp:10653 gives the four locals below, taken in
    // that order; ARTIST 0x825860B0 reads the scoreboard through a pointer to the member, +0xC, and
    // expands the header-inline Scoreboard::GetColumn / GetRow, asserts included).
    void ScoreboardDebugComponent::PrintScoreboard(void* lpData)
    {
        ScoreboardDebugComponent* lpScoreboardDebugComponent = static_cast<ScoreboardDebugComponent*>(lpData);
        const Scoreboard* lpScoreboard = &lpScoreboardDebugComponent->mScoreboard;
        s32 liRowIndex;
        s32 liColumnIndex;

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "************************************ ";
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << lpScoreboard->GetTitle();
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "******************************************\n";
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";

        for (liColumnIndex = 0; liColumnIndex < lpScoreboard->GetNumberOfColumns(); ++liColumnIndex)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << lpScoreboard->GetColumn(liColumnIndex)->GetTitle();
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\t";
        }
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";

        for (liRowIndex = 0; liRowIndex < lpScoreboard->GetNumberOfRows(); ++liRowIndex)
        {
            for (liColumnIndex = 0; liColumnIndex < lpScoreboard->GetNumberOfColumns(); ++liColumnIndex)
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << lpScoreboard->GetRow(liRowIndex)->GetData(liColumnIndex);
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\t";
            }
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "\n";
        }
    }
}
