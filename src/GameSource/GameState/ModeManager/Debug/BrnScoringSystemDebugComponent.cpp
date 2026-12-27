#include "GameSource/GameState/ModeManager/Debug/BrnScoringSystemDebugComponent.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/Debug/BrnScoringSystemDebugComponent.cpp"
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"                          // BrnGameState::ScoringSystem / CarData / CarScoreData
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"            // BrnNetworkModuleIO::InGamePlayerStatusInterface
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface
#include "GameShared/GameClasses/Containers/CgsArray.h"                                          // Array<ChainableMultiplierInfo,8>
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"          // CgsDev::DebugInterface (+ DebugManager)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"                // CgsDev::DebugRender / RGBA / Vector2
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                          // CgsCore::StrCpy / SPrintf
#include "GameShared/GameClasses/Core/CgsAssert.h"                                               // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/vector3_operation.h"
#include "SDKs/XboxMath/XMVectorCos.h"                                                          // XMVectorCos @0x821F06B0 (the leap cone, a start-up value)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The "Scoring System" chainable-stunt-multiplier debug
// table. OnActivate registers the single "Show chainable stunts" bool tweakable; GetName returns the
// menu label; DebugRenderChainableStunts draws a labelled (rows x columns) grid through the buffered
// debug 2D renderer; GetChainableTableEntry fills one cell's text + colour.
//
// The X360 inlines all the per-cell helpers (string-copy-with-overflow-assert, the per-car record
// lookups, the array element accessors). They are expressed here through the recovered named APIs:
//   * the cell-string copy = CgsCore::StrCpy(dest, 200, src)  (the inlined 200-byte CgsStringUtils copy)
//   * the per-car record    = mpScoringSystem->GetCarData(idx)->GetScoreData()  (X360 sub_8231DCD0 + +0)
//   * the chainable gather   = CarScoreData::GetChainableStuntMultipliers(...) into Array<...,8>
//   * the player record      = InGamePlayerStatusInterface::GetPlayerStatusData(idx)  (X360 ...::In)

namespace BrnGameState
{
    // ARTIST has no out-of-line copy: ModeManager::Construct (0x8234005C..0x82340088) holds the check
    // (`li r5,0x63` against the file string 0x82022E88) and the two stores.
    void ScoringSystemDebugComponent::Construct(ScoringSystem* lpScoringSystem)
    {
        CGS_ASSERT_AT(lpScoringSystem != 0, "lpScoringSystem", CGS_ARTIST_FILE, 99);
        mpScoringSystem = lpScoringSystem;
        mbShowChainableStunts = false;
    }

    void ScoringSystemDebugComponent::Destruct()
    {
        mpScoringSystem = 0;
        mbShowChainableStunts = false;
        CgsDev::DebugComponent::Destruct();
    }

    typedef GameStateModuleIO::CarScoreData                         CarScoreData;
    typedef GameStateModuleIO::ChainableMultiplierInfo                   ChainableMultiplierInfo;
    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveCarOutput;
    typedef BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface PlayerStatusInterface;

    namespace
    {
        // The table layout and the leap radius: ARTIST's .rdata run 0x82020F3C..0x82020F50, in this order, right before
        // the row table below (0x82020F54). PROVISIONAL NAMES: the class is X360-only. The box width (600.0f) and the row
        // pitch (24.0f, 0x82025D50) are not in the run: literals at their uses.
        const f32 KF_TABLE_ORIGIN_X        = 50.0f;       // 0x82020F3C
        const f32 KF_TABLE_ORIGIN_Y        = 300.0f;      // 0x82020F40
        const f32 KF_TEXT_SCALE            = 20.0f;       // 0x82020F44
        const f32 KF_ROW_GAP               = 4.0f;        // 0x82020F48
        const f32 KF_COLUMN_GAP            = 8.0f;        // 0x82020F4C
        const f32 KF_LEAP_CAR_RADIUS_SQ    = 102400.0f;   // 0x82020F50, 320 m squared

        // The fixed row-header labels (X360 off_82CDB6FC[]). Row 0 is the player-name header column,
        // rows 1..6 are the chainable-stunt-multiplier bands. The leading "PLAYERS" is the column-0
        // header for the name row.
        const char* KAPC_ROW_HEADERS[7] =   // ARTIST .data 0x82CDB6FC: the pointers are not const
        {
            "PLAYERS", "BIG AIR", "SPINS", "ROLLS", "JUMPS", "BILLBOARD", "LEAP CARS",
        };

        // Exact ARTIST dword_82020F54 table, indexed by rows 1..6.
        const s32 KAI_ROW_BIT_INDEX[6] = { 2, 0, 1, 4, 6, 16 };

        // Exact ARTIST words at dword_82CDB878 / _87C / _880.
        const CgsDev::RGBA KU_BOX_COLOUR(0, 0, 0, 128);
        const CgsDev::RGBA KU_CELL_DEFAULT_COLOUR(255, 255, 255, 255);
        const CgsDev::RGBA KU_CELL_ACTIVE_COLOUR(255, 0, 80, 255);

        // The leap cone's cosine: ARTIST's slot 0x82CD0590 (initialiser 0x82C4CBD8, .bss 0x82FADAE0) takes the XMVectorCos of the
        // 0.785f at 0x820298E4 at start-up, right after BrnModeManagerDebugComponent.cpp's K_TEMP_TIMER_POS_TARGET.
        // PROVISIONAL NAME: no DWARF/PS3/SDK name found.
        const f32 KF_LEAP_CAR_MIN_COS_ANGLE = XboxMath::XMVectorCos(0.785f);
    }

    // @ 0x82312470
    const char* ScoringSystemDebugComponent::GetName() const
    {
        return "Scoring System";
    }

    // @ 0x82312490 - register the local "Show chainable stunts" toggle with the debug menu. The X360
    // tail-calls DebugUI::VariableManager::RegisterVariable(&mbShowChainableStunts, "Show chainable
    // stunts"); the base RegisterVariable(bool*, const char*) is that path.
    void ScoringSystemDebugComponent::OnActivate()
    {
        RegisterVariable(&mbShowChainableStunts, "Show chainable stunts");
    }

    // ARTIST has no copy of its own: ModeManager::PreWorldUpdate holds the two checks (0x82353F9C..0x82353FE4, this file's
    // lines 135 and 136) before the call. PROVISIONAL NAME: the class is X360-only.
    void ScoringSystemDebugComponent::PreWorldUpdate(const ActiveCarOutput* lpActiveCarInterface,
                                                     const PlayerStatusInterface* lpPlayerStatusInterface,
                                                     s32 liMaxMultiplier,
                                                     bool lbSimTimerAt50Hz)
    {
        CGS_ASSERT_AT(lpActiveCarInterface != 0, "lpActiveCarInterface", CGS_ARTIST_FILE, 135);
        CGS_ASSERT_AT(lpPlayerStatusInterface != 0, "lpPlayerStatusInterface", CGS_ARTIST_FILE, 136);
        DebugRenderChainableStunts(lpActiveCarInterface, lpPlayerStatusInterface, liMaxMultiplier, lbSimTimerAt50Hz);
    }

    // @ 0x82329D60 - fill one table cell (text + colour).
    void ScoringSystemDebugComponent::GetChainableTableEntry(s32 liColumn, s32 liRow,
                                                             const ActiveCarOutput* lpActiveCarOutput,
                                                             const PlayerStatusInterface* lpPlayerStatusInterface,
                                                             s32 liMaxMultiplier,
                                                             bool lbSimTimerAt50Hz,
                                                             char* lpcOutBuffer,
                                                             CgsDev::RGBA* lpOutColour)
    {
        CGS_ASSERT_AT(mpScoringSystem != 0, "mpScoringSystem", CGS_ARTIST_FILE, 267);
        CGS_ASSERT_AT(lpPlayerStatusInterface != 0, "lpPlayerStatusInterface", CGS_ARTIST_FILE, 268);

        // Default: an empty cell drawn in the default (white) colour.
        *lpOutColour = KU_CELL_DEFAULT_COLOUR;
        CgsCore::StrCpy(lpcOutBuffer, 200, "");

        if (liColumn == 0)
        {
            // Column 0 = the fixed row-header label.
            CgsCore::StrCpy(lpcOutBuffer, 200, KAPC_ROW_HEADERS[liRow]);
            return;
        }

        if (liRow == 0)
        {
            // Player columns: liColumn-1 indexes the network player list.
            const s32 liPlayerIndex = liColumn - 1;
            // Row 0 = the player-name header for this column.
            if (liPlayerIndex < lpPlayerStatusInterface->GetNumPlayers())
            {
                const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData =
                    lpPlayerStatusInterface->GetPlayerStatusData(liPlayerIndex);
                if (lpPlayerData != 0)
                    CgsCore::StrCpy(lpcOutBuffer, 200, lpPlayerData->mPlayerName.macName);
            }
            return;
        }

        // Rows 1..6 = a chainable-stunt-multiplier band for this player.
        CGS_ASSERT_AT(mpScoringSystem != 0, "mpScoringSystem", CGS_ARTIST_FILE, 300);
        const s32 liPlayerIndex = liColumn - 1;
        if (liPlayerIndex >= lpPlayerStatusInterface->GetNumPlayers())
            return;

        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerData =
            lpPlayerStatusInterface->GetPlayerStatusData(liPlayerIndex);
        if (lpPlayerData == 0)
            return;

        // meActiveRaceCarIndex is the BrnNetwork degenerate enum (s32-wide); the ScoringSystem car
        // lookup keys off the game-wide ::EActiveRaceCarIndex. The X360 treats both as the same s32.
        if (lpPlayerData->meActiveRaceCarIndex == -1)
            return;

        CarData* lpCarData = mpScoringSystem->GetCarData(static_cast<EActiveRaceCarIndex>(static_cast<s32>(lpPlayerData->meActiveRaceCarIndex)));
        if (lpCarData == 0)
            return;

        // Gather this car's chainable-multiplier table for the current band, then test the band's bit.
        const CarScoreData* lpScoreData = lpCarData->GetScoreData();
        CgsContainers::Array<ChainableMultiplierInfo, 8> laMultiplierInfo;
        laMultiplierInfo.Clear();
        lpScoreData->GetChainableStuntMultipliers(liMaxMultiplier, -1, &laMultiplierInfo);

        if (laMultiplierInfo.GetLength() == 0)
            return;

        const s32 liStuntRow = liRow - 1;
        if ((1u << KAI_ROW_BIT_INDEX[liStuntRow]) !=
            (laMultiplierInfo.GetItem(0).mMultiplierInfo.muMultiplierStuntTypes & (1u << KAI_ROW_BIT_INDEX[liStuntRow])))
            return;

        const BrnPhysics::Vehicle::RaceCarState* lpLocalPlayersCarState =
            lpActiveCarOutput->GetPlayerRaceCarState();
        CGS_ASSERT_AT(lpLocalPlayersCarState != 0, "lpLocalPlayersCarState", CGS_ARTIST_FILE, 339);

        const EActiveRaceCarIndex leRaceCarIndex =
            static_cast<EActiveRaceCarIndex>(static_cast<s32>(lpPlayerData->meActiveRaceCarIndex));
        if (!lpActiveCarOutput->IsRaceCarActive(leRaceCarIndex))
            return;
        if (lpActiveCarOutput->GetPlayerActiveRaceCarIndex() == leRaceCarIndex)
            return;

        const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
            lpActiveCarOutput->GetRaceCarState(leRaceCarIndex);
        if (lpRaceCarState == 0)
            return;

        // ARTIST loads the two transform positions at RaceCarState+0x220 and the local
        // player's linear velocity at +0x330. A cell is shown only for another car less
        // than 320 units away and inside the cone of the player's current motion.
        // Both vectors are normalised before the dot product, exactly as the VMX body does.
        const Vector3 lToRaceCar =
            lpRaceCarState->mTransform.Pos() - lpLocalPlayersCarState->mTransform.Pos();
        if (!(rw::math::vpu::MagnitudeSquared(lToRaceCar) < KF_LEAP_CAR_RADIUS_SQ))
            return;

        const f32 lfMotionDot = rw::math::vpu::Dot(
            rw::math::vpu::Normalize(lpLocalPlayersCarState->mLinearVelocity),
            rw::math::vpu::Normalize(lToRaceCar));
        if (lfMotionDot < KF_LEAP_CAR_MIN_COS_ANGLE)
            return;

        // Timer text: the band's remaining-window in seconds. The X360 derives the frame count from the
        // gathered entry's supplied/field deltas (+300 frames) and scales by the frame period (1/50 at
        // 30fps display, 1/60 otherwise), formatting "%.3fs". An armed band under 1s flips to the active
        // colour.
        const s32 liFrames = (laMultiplierInfo.GetItem(0).miMultiplier - liMaxMultiplier) + 300;
        const f32 lfSeconds = lbSimTimerAt50Hz ? static_cast<f32>(liFrames) * 0.02f : static_cast<f32>(liFrames) * 0.016666668f;
        CgsCore::SPrintf(lpcOutBuffer, 200, "%.3fs", static_cast<f64>(lfSeconds));
        if (lfSeconds <= 1.0f)
            *lpOutColour = KU_CELL_ACTIVE_COLOUR;
    }

    // @ 0x82337C38 - draw the live chainable-stunt multiplier table.
    void ScoringSystemDebugComponent::DebugRenderChainableStunts(const ActiveCarOutput* lpActiveCarOutput,
                                                                 const PlayerStatusInterface* lpPlayerStatusInterface,
                                                                 s32 liMaxMultiplier,
                                                                 bool lbSimTimerAt50Hz)
    {
        CGS_ASSERT_AT(mpScoringSystem != 0, "mpScoringSystem", CGS_ARTIST_FILE, 195);

        if (mbShowChainableStunts && mpScoringSystem->GetNumberOfActiveCars() > 0)
        {
            CgsDev::DebugInterface lDebugInterface;

            // Backing box: 600 (0x82021128) wide, one row per player and the header row high.
            Vector2 lv2Position(KF_TABLE_ORIGIN_X, KF_TABLE_ORIGIN_Y);
            lDebugInterface.Get2dRender().Draw2DBox(
                lv2Position,
                Vector2(600.0f, static_cast<f32>(mpScoringSystem->GetNumberOfActiveCars() + 1) * (KF_TEXT_SCALE + KF_ROW_GAP)),
                KU_BOX_COLOUR);

            // The text starts 3 (0x82020F90) units right of and 2 (0x820211CC) below the box's corner (0x82337DC8, 0x82337DE0).
            lv2Position = Vector2(lv2Position.GetX() + 3.0f, lv2Position.GetY() + 2.0f);

            // Seven columns, each as wide as its longest entry.
            for (s32 liColumn = 0; liColumn < 7; ++liColumn)
            {
                f32 lfColumnWidth = 0.0f;
                for (s32 liRow = 0; liRow < static_cast<s32>(mpScoringSystem->GetNumberOfActiveCars() + 1); ++liRow)
                {
                    char lacText[200];
                    CgsDev::RGBA lColour;
                    GetChainableTableEntry(liRow, liColumn, lpActiveCarOutput, lpPlayerStatusInterface, liMaxMultiplier,
                                           lbSimTimerAt50Hz, lacText, &lColour);
                    lDebugInterface.Get2dRender().Draw2DText(lacText, lv2Position, KF_TEXT_SCALE, lColour);
                    lfColumnWidth = rw::math::fpu::Max(lfColumnWidth, static_cast<f32>(strlen(lacText)) * (KF_TEXT_SCALE * 0.5f));
                    lv2Position.SetY(lv2Position.GetY() + KF_TEXT_SCALE + KF_ROW_GAP);
                }
                lv2Position = Vector2(lv2Position.GetX().GetFloat() + lfColumnWidth + KF_COLUMN_GAP, KF_TABLE_ORIGIN_Y);
            }
        }
    }
}

#undef CGS_ARTIST_FILE
