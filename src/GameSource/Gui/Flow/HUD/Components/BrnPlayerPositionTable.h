#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/BurnoutConstants.h"                                       // EActiveRaceCarIndex
#include "GameSource/GameState/BrnGameStateSharedIO.h"                          // GameStateModuleIO::EPlayerTeam / EGameModeType
#include "GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionSingle.h"         // PlayerPositionSingleComponent + PlayerPositionSingleData + enums
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponent.h"   // BrnFlaptComponent (base)
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"                          // MovieClipRef (embedded x2)
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"                          // TextFieldRef (embedded x2)

// ============================================================================
// GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionTable.h
//
// BrnGui::PlayerPositionTableComponent - the in-race HUD player-position table:
// a fixed KI_MAX_BARS_NEEDED (9) array of PlayerPositionSingleComponent rows,
// fed from a parallel array of PlayerPositionSingleData records (both defined in
// BrnPlayerPositionSingle.h) that are (re)built each frame, sorted per game
// mode, then pushed into the rows.
//
// Class shape / member names / offsets from the DecFIGS DWARF
// (BrnPlayerPositionTable.h) gated on the X360 ledger. The PlayerPositionSingleData
// record and the PlayerTypes/RevengeStatus/AwardStatus/HeadsetStatus enums are
// NOT redeclared here -- they have a committed home in BrnPlayerPositionSingle.h,
// which this header includes. Every declared method is bodied in the .cpp except
// HandleFrameTrigger, which has no console body.
//
// X360 byte offsets (access BY NAME): vtable+base @0x00..0x0B,
// maPlayerComponents[9] @0x0C (stride 0xCC), mpCache @0x738,
// mpChallengeManager @0x73C, meGameMode @0x740, miCurrentBarsUsed @0x744,
// maPlayerSingleData[9] @0x748 (stride 0x38 == sizeof(PlayerPositionSingleData)),
// then meLastFrameSkillState / mbFreeburnChallengeRunning /
// miFreeburnChallengeCurrentData / meCurrentChallengeDataType + the title/skill
// clip & text refs.
// ============================================================================

namespace CgsGui { class StateInterface; }
namespace BrnFlapt { struct FileRef; }

namespace BrnGui
{
    class GuiCache;
    struct FreeburnChallengeManager;
    struct GuiEventRaceDistanceRemaining;

    static const s32 KI_MAX_BARS_NEEDED = 9;   // DWARF h:128

    // DWARF h:58 -- shared base (adds nothing over the flapt component base).
    struct BasePlayerPositionTableComponent : public BrnFlaptComponent
    {
    };

    struct PlayerPositionTableComponent : public BasePlayerPositionTableComponent
    {
        // Public surface.
        void Construct(const char* lacName, CgsGui::StateInterface* lpStateInterface,
                       const char* lacParentName);
        void Prepare(const char* lacName, const BrnFlapt::FileRef& lFile);
        void SetupGameMode();
        void UpdatePositionDetails(const GuiEventRaceDistanceRemaining* lpDistanceEvent);
        bool HandleFrameTrigger(const char* lacName, s32 liFrame);
        void SetCache(GuiCache* lpCache);   // @0x82473458 (this TU)

    private:
        static const char KAC_TITLE_TEXT_NAME[];   // h:154
        static const char KAC_SKILLZ_TEXT_NAME[];   // h:155
        static const char KAC_TITLE_TEXT_FIELD_NAME[];   // h:166
        static const char KAC_SKILLZ_TEXT_FIELD_NAME[];   // h:167
        static const char KAC_PAGE_ICON_NAME[];   // h:151

        // Private surface.
        void ClearStoredData();                                    // @0x8241EEF0 (this TU)
        void FillOutInActiveRaceCarOrder(const GuiEventRaceDistanceRemaining* lpDistanceEvent);
        void FillOutOnlineData(EActiveRaceCarIndex leCurrentActiveRaceCar);
        void FillOutOnlineValueData(EActiveRaceCarIndex leCurrentActiveRaceCar,
                                    const GuiEventRaceDistanceRemaining* lpDistanceEvent);
        void DisplayData();
        void SortData();
        void CountLinesAndAddTotal();
        void AddInvisibleTeamLine();                               // @0x82413BC8 (this TU)
        static s32 FunctionSortHighToLow(const void* lp1, const void* lp2);
        static s32 FunctionSortLowToHigh(const void* lp1, const void* lp2);
        static s32 FunctionSortLowToHighZeroInvalid(const void* lp1, const void* lp2);
        static s32 FunctionSortTeamLowToHigh(const void* lp1, const void* lp2);
        static s32 FunctionSortTeamHighToLow(const void* lp1, const void* lp2); // @0x82413A20 (this TU; asm-attested, not in DWARF method list)
        static s32 FunctionSortAlphabetical(const void* lp1, const void* lp2);
        void ProcessOnlineFreeburnTable();
        void SetTitleText(const char* lpcText);
        void SetSkillsText(const char* lpcText);
        void SetValuesDirty();

        PlayerPositionSingleComponent maPlayerComponents[KI_MAX_BARS_NEEDED]; // +0x0C  (DWARF h:131, stride 0xCC)
        GuiCache*                     mpCache;                    // +0x738 (DWARF h:134)
        const FreeburnChallengeManager* mpChallengeManager;       // +0x73C (DWARF h:135)
        BrnGameState::GameStateModuleIO::EGameModeType meGameMode; // +0x740 (DWARF h:137)
        s32                           miCurrentBarsUsed;          // +0x744 (DWARF h:138)
        PlayerPositionSingleData      maPlayerSingleData[KI_MAX_BARS_NEEDED]; // +0x748 (DWARF h:142, stride 0x38)
        // FLAG: the two enum fields below are raw s32 here (both enums are s32-width): their
        // homes (BurnoutSkillzData::EBurnoutSkillType / ChallengeListEntryAction::EChallengeDataType)
        // pull in heavy game-state/challenge headers. The challenge data type also runs to 24
        // on the console (the caption table and the Construct seed), past the committed enum.
        s32                           meLastFrameSkillState;      // (DWARF h:144, EBurnoutSkillType)
        bool                          mbFreeburnChallengeRunning; // (DWARF h:145)
        s32                           miFreeburnChallengeCurrentData; // (DWARF h:146)
        s32                           meCurrentChallengeDataType; // (DWARF h:148, EChallengeDataType)
        BrnFlapt::MovieClipRef        mTitleBarMCR;               // (DWARF h:169)
        BrnFlapt::TextFieldRef        mTitleText;                 // (DWARF h:171)
        BrnFlapt::TextFieldRef        mSkillzText;                // (DWARF h:172)
        BrnFlapt::MovieClipRef        mPageIconMCR;               // (DWARF h:174)
    };

    // ClearStoredData @ 0x8241EEF0 -- declared in the header (DWARF h:180) with no definition in the .cpp dump and no PS3 function of its own
    // (the PS3 build inlined it into every caller); ARTIST keeps one standalone copy and reloads r3 after it, the effect of an
    // inline-defined callee (no register footprint). Defined here after the class.
    // Reset every row of maPlayerSingleData to the invisible default and clear the
    // used-bar count. (9x inlined PlayerPositionSingleData::Clear().)
    inline void PlayerPositionTableComponent::ClearStoredData()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            PlayerPositionSingleData& lData = maPlayerSingleData[liIndex];
            lData.mPlayerName.Clear();
            lData.meNameType           = 0;
            lData.mfTableValue         = 0.0f;
            lData.mePlayerType         = E_PLAYERTYPES_INVISIBLE;
            lData.meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(-1);
            lData.meHeadsetStatus      = E_HEADSETSTATUS_INVISIBLE;
            lData.meRevengeStatus      = E_REVENGESTATUS_INVISIBLE;
            lData.meAwardState         = E_AWARDSTATUS_NONE;
            lData.meTeam               = BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE;
            // E_GUI_PLAYER_COLOURS_NONE == 0 (DWARF BrnGuiShared.h). mePlayerColour is a raw
            // s32 in the committed record (EGuiPlayerColours enum not yet committed); store the
            // literal 0 -- store-for-store faithful until the enum lands.
            lData.mePlayerColour       = 0;
            lData.miHoldingSlot        = -1;
        }

        miCurrentBarsUsed = 0;
    }
}

#ifndef CGS_ARTIST_BRNPLAYERPOSITIONTABLE_H_FILE
#define CGS_ARTIST_BRNPLAYERPOSITIONTABLE_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnPlayerPositionTable.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // ------------------------------------------------ SetCache @ 0x82473458
    // Latch the GuiCache into the table and every row component, then cache the freeburn
    // challenge manager pointer out of it.
    inline void PlayerPositionTableComponent::SetCache(GuiCache* lpCache)
    {
        // ARTIST 0x82473470: the assert's file is BrnPlayerPositionTable.h, line 306 (a header-inline member in
        // DWARF, h:123); the row SetCache below is the header-inline of BrnPlayerPositionSingle.h:316.
        CGS_ASSERT_AT(lpCache != NULL, "lpCache != NULL", CGS_ARTIST_BRNPLAYERPOSITIONTABLE_H_FILE, 306);
        mpCache = lpCache;

        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            maPlayerComponents[liIndex].SetCache(lpCache);
        }

        mpChallengeManager = mpCache->GetFreeburnChallengeManager();
    }
}
