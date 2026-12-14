#include "GameSource/Gui/Flow/Screen/Components/BrnLeaderboardTableComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnLeaderboardTableComponent.cpp"
#include <cstdlib>   // std::atof
#include <cstring>   // std::memcpy

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"                       // CgsUnicode::CgsUtf8
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsID / CgsIDCompress / CgsIDConvertToString
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface / GuiAccessPointers
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // GuiAccessPointers::GetGuiCache
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiWorldDataController.h"                     // BrnGui::WorldDataController::GetVehicleList
#include "SharedClasses/DataLists/VehicleList.h"                          // BrnResource::VehicleList
#include "SharedClasses/DataLists/VehicleListEntry.h"                     // BrnResource::VehicleListEntry

// BrnGui::LeaderboardTableComponent -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (8 ledger functions, debug-info primary file
// GameSource/Gui/Flow/Screen/Components/BrnLeaderboardTableComponent.cpp):
//   LeaderboardTableComponent::Construct            @0x824190B0
//   LeaderboardTableComponent::SetupScoreboard      @0x8243BBD0
//   LeaderboardTableComponent::DrawScoreboard       @0x82436188
//   LeaderboardTableComponent::SetCell              @0x824346C8
//   LeaderboardTableComponent::LocaliseTextInCell   @0x82426938
//   LeaderboardTableComponent::GetHighlightedScore  @0x82419368
//   LeaderboardTableComponent::SetTargetGamertag    @0x82436580
//   LeaderboardTableComponent::GetHighlightedGamertag

namespace BrnGui
{
    const char LeaderboardTableComponent::KAC_COLUMN_NAME_TEMPLATE[10] = "Column_%d";

    const char* LeaderboardTableComponent::KAPC_COLUMN_STRINGS[KI_MAX_COLUMNS] =
    {
        "apt_Pos_0", "apt_Pos_1", "apt_Pos_2", "apt_Pos_3", "apt_Pos_4",
        "apt_Pos_5", "apt_Pos_6", "apt_Pos_7", "apt_Pos_8", "apt_Pos_9",
    };

    // @ 0x824190B0
    void LeaderboardTableComponent::Construct(const char* lpacName,
                                              CgsGui::StateInterface* lpStateInterface,
                                              const char* lpacParentName)
    {
        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        // Construct each child column as "Column_<n>", parented under this component's name and
        // sharing its state interface (the X360 calls the column's virtual Construct through its
        // vtable; each maColumns[n] is a concrete LeaderboardColumnComponent).
        for (s32 liColumn = 0; liColumn < KI_MAX_COLUMNS; ++liColumn)
        {
            char lacColumnName[128];
            CgsCore::SPrintf(lacColumnName, 64, KAC_COLUMN_NAME_TEMPLATE, liColumn);
            lacColumnName[63] = 0;
            maColumns[liColumn].Construct(lacColumnName, mpStateInterface, macName);
        }

        miColumnsUsed = 0;
        miRowsUsed    = 0;
        miHighlight   = -1;
        miLocalPlayer = -1;

        // Walk state interface -> access pointers -> gui cache -> world-data controller and cache
        // the vehicle list. The X360 inlines each accessor's non-null assert into this body.
        CgsGui::GuiAccessPointers* lpAccessPointers = mpStateInterface->GetAccessPointers();
        CGS_ASSERT(lpAccessPointers != 0, "mpAccessPointers != NULL");

        BrnGui::GuiCache* lpGuiCache = lpAccessPointers->GetGuiCache();
        CGS_ASSERT(lpGuiCache != 0, "mpGuiCache");

        BrnGui::WorldDataController* lpWorldDataController = lpGuiCache->GetWorldDataController();
        CGS_ASSERT(lpWorldDataController != 0, "mpWorldDataController");

        mpVehicleList = lpWorldDataController->GetVehicleList();
        CGS_ASSERT_AT(mpVehicleList != 0, "mpVehicleList", CGS_ARTIST_FILE, 71);
    }

    // @ 0x8243BBD0
    void LeaderboardTableComponent::SetupScoreboard(const BrnNetwork::Scoreboard* lpScoreboard)
    {
        // The null arm comes first (ARTIST 0x8243BBEC: bne to the copy, Construct falls through).
        if (lpScoreboard == 0)
            mScoreboard.Construct();
        else
            std::memcpy(&mScoreboard, lpScoreboard, sizeof(BrnNetwork::Scoreboard));

        miColumnsUsed = mScoreboard.GetNumberOfColumns();
        miRowsUsed    = mScoreboard.GetNumberOfRows();
        miLocalPlayer = -1;

        DrawScoreboard();
    }

    // @ 0x82436188
    void LeaderboardTableComponent::DrawScoreboard()
    {
        s32 liColumn;
        s32 liRow;
        s32 liWidth = 0;
        s32 liCurrentPosition;
        s32 liCurrentHalfWidth;
        char lacColumnPosition[8];
        char lacColumnCount[8];

        // apt_Used <- the number of columns in use.
        CgsCore::SPrintf(lacColumnCount, 8, "%d", miColumnsUsed);
        lacColumnCount[7] = 0;
        AddOutputAptViewState("apt_Used", lacColumnCount, false);

        // apt_Selection <- "invisible" when nothing is highlighted, else "Row<highlight>".
        {
            char lacHighlight[8];
            if (miHighlight == -1)
            {
                AddOutputAptViewState("apt_Selection", "invisible", false);
            }
            else
            {
                CgsCore::SPrintf(lacHighlight, 8, "Row%d", static_cast<s32>(miHighlight));
                lacHighlight[7] = 0;
                AddOutputAptViewState("apt_Selection", lacHighlight, false);
            }
        }

        // Total width across the used columns.
        for (liColumn = 0; liColumn < miColumnsUsed; ++liColumn)
            liWidth += mScoreboard.GetColumn(liColumn)->GetWidth();

        // Lay the table out symmetrically about its centre: the running position starts at the
        // left edge (-liWidth/2) and walks right by each column's full width.
        liCurrentPosition = -(liWidth / 2);
        CgsCore::SPrintf(lacColumnPosition, 8, "%d", liCurrentPosition);
        lacColumnPosition[7] = 0;
        AddOutputAptViewState("apt_SelectionPos", lacColumnPosition, false);

        for (liColumn = 0; liColumn < miColumnsUsed; ++liColumn)
        {
            const BrnNetwork::ScoreboardColumn* lpCurrentColumn = mScoreboard.GetColumn(liColumn);
            liCurrentHalfWidth = lpCurrentColumn->GetWidth() / 2;
            liCurrentPosition += liCurrentHalfWidth;

            // apt_Pos_<n> <- this column's centre position.
            CgsCore::SPrintf(lacColumnPosition, 8, "%d", liCurrentPosition);
            lacColumnPosition[7] = 0;
            AddOutputAptViewState(KAPC_COLUMN_STRINGS[liColumn], lacColumnPosition, false);

            // Drive the column header, then fill its cells from the scoreboard rows.
            maColumns[liColumn].Init(lpCurrentColumn->GetTitle(), miHighlight, miLocalPlayer, liCurrentHalfWidth);
            for (liRow = 0; liRow < miRowsUsed; ++liRow)
                SetCell(liRow, liColumn, lpCurrentColumn->GetType());

            // apt_CellsUsed on the column <- how many cells it now holds.
            maColumns[liColumn].FinaliseColumn();

            liCurrentPosition += liCurrentHalfWidth;
        }

        CGS_ASSERT_AT(liCurrentPosition == liWidth / 2, "liCurrentPosition == liWidth / 2", CGS_ARTIST_FILE, 211);

        // Blank the unused columns: an empty title, the current highlight / local-player markers and
        // a zero cell count (Init's body, expanded here by ARTIST: 0x824364C4 .. 0x8243653C).
        for (; liColumn < KI_MAX_COLUMNS; ++liColumn)
        {
            // FLAG: X360 rodata &unk_820046A7 -- reconstructed as the empty string (blank title).
            maColumns[liColumn].Init("", miHighlight, miLocalPlayer, 0);
            maColumns[liColumn].FinaliseColumn();
        }
    }

    // @ 0x824346C8
    void LeaderboardTableComponent::SetCell(s32 liRow, s32 liColumn,
                                            BrnNetwork::ScoreboardColumn::EDataType leType)
    {
        const char* lpcData = mScoreboard.GetRow(liRow)->GetData(liColumn);

        // The case groups follow ARTIST's layout (jump table 0x82434718: arms at 0x8243473C, 0x82434760,
        // 0x8243477C, 0x824347D8, 0x824347F4, 0x82434810, 0x8243482C, default 0x824348D8), which is the
        // source order; DWARF's locals (lfDistance :257, lCarId :288, lStrStream :315) sit in that order.
        switch (leType)
        {
            case BrnNetwork::ScoreboardColumn::E_DATATYPE_NAME:     // 2
            case BrnNetwork::ScoreboardColumn::E_DATATYPE_STRING:   // 3
                maColumns[liColumn].SetCell(lpcData);
                break;

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_NUMBER:   // 0
            case BrnNetwork::ScoreboardColumn::E_DATATYPE_COUNT:    // 8
                LocaliseTextInCell(liRow, liColumn, lpcData,
                                   CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
                break;

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_TIME:     // 5
            {
                // DWARF :257 lfDistance / :260 lacText: the cell's value in thousandths (ARTIST
                // 0x8243479C loads 0.001f from 0x82013F90).
                f32 lfDistance = static_cast<f32>(std::atof(lpcData)) * 0.001f;
                char lacText[128];
                CgsCore::SPrintf(lacText, 128, "%f", lfDistance);
                lacText[127] = 0;
                LocaliseTextInCell(liRow, liColumn, lacText,
                                   CgsLanguage::LanguageManager::E_FORMAT_MINUTES_SECONDS_HUNDREDTHS);
                break;
            }

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_PERCENT:  // 1
                LocaliseTextInCell(liRow, liColumn, lpcData,
                                   CgsLanguage::LanguageManager::E_FORMAT_PERCENTAGE);
                break;

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_DISTANCE: // 6
                LocaliseTextInCell(liRow, liColumn, lpcData,
                                   CgsLanguage::LanguageManager::E_FORMAT_SMALL_DISTANCE);
                break;

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_CURRENCY: // 7
                LocaliseTextInCell(liRow, liColumn, lpcData,
                                   CgsLanguage::LanguageManager::E_FORMAT_MONEY);
                break;

            case BrnNetwork::ScoreboardColumn::E_DATATYPE_CAR_CGS_ID:  // 4
            {
                CgsID lCarId = CgsIDCompress(lpcData);
                const BrnResource::VehicleListEntry* lpVehicleData =
                    mpVehicleList->GetVehicleData(lCarId);
                CGS_ASSERT_AT(lpVehicleData != 0, "lpVehicleData", CGS_ARTIST_FILE, 295);

                // A derived/livery variant displays under its parent car's id.
                if (lpVehicleData->GetLiveryType() != 2 && lpVehicleData->GetParentId() != 0)
                    lCarId = lpVehicleData->GetParentId();

                char lacCarID[13];
                CgsIDConvertToString(lCarId, lacCarID);
                char lacText[128];
                CgsCore::SPrintf(lacText, 128, "CAR_%s", lacCarID);
                lacText[127] = 0;
                LocaliseTextInCell(liRow, liColumn, lacText,
                                   CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);
                break;
            }

            default:
                maColumns[liColumn].SetCell(lpcData);
                // X360 streams "Unhandled cell type : " << leType << "\n" into the assert buffer.
                CGS_FAIL_STREAM_AT("Unhandled cell type : " << leType << "\n", CGS_ARTIST_FILE, 319);
                break;
        }
    }

    // @ 0x82426938
    void LeaderboardTableComponent::LocaliseTextInCell(
            s32 liRow, s32 liColumn, const char* lpcText,
            CgsLanguage::LanguageManager::ParameterFormatType leTextType)
    {
        CGS_ASSERT_STREAM_AT(mpStateInterface != 0,
    "Invalid state interface in TextField::SetLocalisedText", CGS_ARTIST_FILE, 341);

        // DWARF BrnLeaderboardTableComponent.cpp:339..:341: lpcString (the UTF-8 view of the buffer),
        // char lacBuffer[1024], char lacStringID[128]. ARTIST keeps the buffer's address in one register
        // across the FormatText and AddString calls (0x82426A00 addi r31, r1, 0xe0).
        // Build a unique "$"-sigil localisation reference for this cell.
        char lacStringID[128];
        CgsCore::SPrintf(lacStringID, 128, "$LEADERBOARD_%d_%d", liRow, liColumn);
        lacStringID[127] = 0;

        // Resolve the raw cell data through the requested format into a local buffer, then
        // register it in the localisation database under the key WITHOUT its '$' sigil.
        char lacBuffer[1024];
        CgsUnicode::CgsUtf8* lpcString = reinterpret_cast<CgsUnicode::CgsUtf8*>(lacBuffer);
        mpStateInterface->GetLanguageManager()->FormatText(lacBuffer, 1024, lpcText, leTextType);

        mpStateInterface->GetLanguageManager()->AddString(lacStringID + 1, lpcString);

        // Point the column cell at the "$"-sigil reference so the display layer resolves it.
        maColumns[liColumn].SetCell(lacStringID);
    }

    // @ 0x82419368
    s32 LeaderboardTableComponent::GetHighlightedScore() const
    {
        // Scan the used columns for the first score-bearing data type (a plain number, a time,
        // or a currency); the scoreboard's own GetColumn asserts the per-column index bounds.
        s32 liColumn = 0;
        while (liColumn < miColumnsUsed)
        {
            const BrnNetwork::ScoreboardColumn::EDataType leType =
                mScoreboard.GetColumn(liColumn)->GetType();
            if (leType == BrnNetwork::ScoreboardColumn::E_DATATYPE_NUMBER ||
                leType == BrnNetwork::ScoreboardColumn::E_DATATYPE_TIME ||
                leType == BrnNetwork::ScoreboardColumn::E_DATATYPE_CURRENCY)
                break;
            ++liColumn;
        }
        CGS_ASSERT_AT(liColumn < miColumnsUsed, "liColumn < miColumnsUsed", CGS_ARTIST_FILE, 431);

        // Read that column's cell for the currently-highlighted row and parse it as an integer
        // (GetRow asserts the row-index bounds against the scoreboard's row count).
        const char* lpcData = mScoreboard.GetRow(miHighlight)->GetData(liColumn);
        return std::atoi(lpcData);
    }

    // @ 0x82436580
    void LeaderboardTableComponent::SetTargetGamertag(const char* lpacPlayerName)
    {
        CGS_ASSERT_AT(lpacPlayerName != 0, "lpPlayerName", CGS_ARTIST_FILE, 459);

        // An empty target clears the local-player highlight and redraws.
        if (*lpacPlayerName == 0)
        {
            miLocalPlayer = -1;
            DrawScoreboard();
            return;
        }

        // Find the name column (GetColumn asserts the per-column index bounds).
        s32 liColumn = 0;
        while (liColumn < miColumnsUsed)
        {
            if (mScoreboard.GetColumn(liColumn)->GetType() ==
                BrnNetwork::ScoreboardColumn::E_DATATYPE_NAME)
                break;
            ++liColumn;
        }

        // No name column: nothing to match against, so clear the highlight and redraw.
        if (liColumn >= miColumnsUsed)
        {
            miLocalPlayer = -1;
            DrawScoreboard();
            return;
        }

        // Walk the used rows, matching each row's name cell against the target gamertag;
        // miLocalPlayer doubles as the row cursor and lands on the matching index.
        for (miLocalPlayer = 0; miLocalPlayer < miRowsUsed; miLocalPlayer = miLocalPlayer + 1)
        {
            const char* lpcName = mScoreboard.GetRow(miLocalPlayer)->GetData(liColumn);
            if (std::strcmp(lpcName, lpacPlayerName) == 0)
                break;
        }

        // Running off the end means no row matched: clear the highlight.
        if (miLocalPlayer >= miRowsUsed)
            miLocalPlayer = -1;

        DrawScoreboard();
    }

    // ------------------------------------------------------------ GetHighlightedGamertag
    // The highlighted row's player name: find the first used column holding names, then
    // build the name from that row's cell.
    void LeaderboardTableComponent::GetHighlightedGamertag(CgsNetwork::PlayerName* lpPlayerName)
    {
        s32 liColumn = 0;
        for (; liColumn < miColumnsUsed; ++liColumn)
        {
            if (mScoreboard.GetColumn(liColumn)->GetType() == BrnNetwork::ScoreboardColumn::E_DATATYPE_NAME)
                break;
        }
        CGS_ASSERT_AT(liColumn < miColumnsUsed, "liColumn < miColumnsUsed", CGS_ARTIST_FILE, 391);

        lpPlayerName->Construct(mScoreboard.GetRow(miHighlight)->GetData(liColumn));
    }
}
