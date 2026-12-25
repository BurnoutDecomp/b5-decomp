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
        const f32 KF_CELL_CHAR_WIDTH       = 4.0f;        // 0x82020F48, per-character advance estimate
        const f32 KF_CELL_GAP_X            = 8.0f;        // 0x82020F4C, gap after the widest cell of a column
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

        inline u32 StringLength(const char* lpcString)
        {
            u32 luLen = 0;
            while (lpcString[luLen] != '\0')
                ++luLen;
            return luLen;
        }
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

        // Only render when the toggle is on AND the mode has at least one car.
        if (!mbShowChainableStunts)
            return;
        const u32 luNumCars = mpScoringSystem->GetNumberOfActiveCars();
        if (luNumCars == 0)
            return;

        // The number of table columns = the header column + one column per car (X360 muCarsInCurrentMode
        // + 1). The X360 forwards its own received maxMultiplier (a6) and 30fps display flag (a7) to
        // every GetChainableTableEntry call unchanged (saved r22/r21 at 0x82337C68-6C).
        const s32 liNumColumns = static_cast<s32>(luNumCars) + 1;

        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lRender = lDebugInterface.Get2dRender();

        // Backing box: from the table origin, 600 wide x (columns * row pitch) tall.
        const Vector2 lv2BoxMin = Vector2(KF_TABLE_ORIGIN_X, KF_TABLE_ORIGIN_Y);
        const Vector2 lv2BoxSize = Vector2(600.0f,   // 0x82021128
                                               static_cast<f32>(liNumColumns) * 24.0f);   // 0x82025D50
        lRender.Draw2DBox(lv2BoxMin, lv2BoxSize, KU_BOX_COLOUR);

        char lacCell[280];

        // Walk the grid column-major (the X360 outer loop is the 7 rows, inner is the columns), tracking
        // an x pen that advances by the widest cell drawn in each column so columns stay aligned.
        f32 lfPenX = KF_TABLE_ORIGIN_X;
        for (s32 liRow = 0; liRow < 7; ++liRow)
        {
            f32 lfMaxCellWidth = 0.0f;
            f32 lfPenY = KF_TABLE_ORIGIN_Y;
            for (s32 liColumn = 0; liColumn < liNumColumns; ++liColumn)
            {
                CgsDev::RGBA luCellColour = KU_CELL_DEFAULT_COLOUR;
                GetChainableTableEntry(liColumn, liRow, lpActiveCarOutput,
                                       lpPlayerStatusInterface, liMaxMultiplier, lbSimTimerAt50Hz,
                                       lacCell, &luCellColour);

                const Vector2 lv2CellPos = Vector2(lfPenX, lfPenY);
                lRender.Draw2DText(lacCell, lv2CellPos, KF_TEXT_SCALE, luCellColour);

                const f32 lfCellWidth = static_cast<f32>(StringLength(lacCell)) * KF_CELL_CHAR_WIDTH;
                if (lfCellWidth > lfMaxCellWidth)
                    lfMaxCellWidth = lfCellWidth;

                lfPenY += 24.0f;   // 0x82025D50
            }
            lfPenX += lfMaxCellWidth + KF_CELL_GAP_X;
        }

    }
}

#undef CGS_ARTIST_FILE
