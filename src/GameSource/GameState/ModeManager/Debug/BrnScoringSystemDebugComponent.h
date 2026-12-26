#pragma once

#include "types.hpp"
#include "GameSource/BurnoutConstants.h"                                            // EActiveRaceCarIndex
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"   // CgsDev::DebugComponent (real base)
#include "GameShared/GameClasses/Core/CgsAssert.h"

// BrnGameState::ScoringSystemDebugComponent - the in-game "Scoring System" debug HUD overlay. Derives
// from the real CgsDev::DebugComponent: OnActivate registers a single "Show chainable stunts" bool
// tweakable with the debug menu, and DebugRenderChainableStunts draws the live chainable-stunt
// multiplier table (a column per player x a row per stunt-multiplier band) through the BUFFERED debug
// 2D renderer (a stack CgsDev::DebugInterface -> Get2dRender()). The owner (BrnGameState::ScoringSystem
// / the ModeManager) drives the render each frame from ModeManager::PreWorldUpdate. Recovered from the
// DecFIGS DWARF (GameState/ModeManager/Debug/BrnScoringSystemDebugComponent.h) and the X360 pseudocode/
// asm (GetName @0x82312470, OnActivate @0x82312490, GetChainableTableEntry @0x82329D60,
// DebugRenderChainableStunts @0x82337C38).
//
// Layout mirrors the sibling debug components (CrashScoreDebugComponent / ModeManagerDebugComponent):
// after the CgsDev::DebugComponent base, mpScoringSystem at +0x0C and mbShowChainableStunts at +0x10
// (the X360 asserts this+0xC "mpScoringSystem" and gates the render on *(this+0x10)).

// Forward declarations for the live state DebugRenderChainableStunts / GetChainableTableEntry reach;
// the full types are pulled in by the .cpp to keep this header's include surface small.
namespace BrnGameState { class ScoringSystem; }
namespace BrnNetwork { namespace BrnNetworkModuleIO { struct InGamePlayerStatusInterface; } }
namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }

namespace BrnGameState
{
    class ScoringSystemDebugComponent : public CgsDev::DebugComponent
    {
    public:
        ScoringSystemDebugComponent() {}

    public:
        // Bind the embedded scoring system and clear the overlay toggle before the component is registered.
        // Defined in BrnScoringSystemDebugComponent.cpp (the assert's file string, ARTIST 0x82022E88, names that
        // file, line 99): the unity inlines it into ModeManager::Construct.
        void Construct(ScoringSystem* lpScoringSystem);

        // No DecFIGS entry. ARTIST has no out-of-line copy: ModeManager::Destruct (0x823406E0) stores both members
        // through the component pointer (0x823406F8, 0x823406FC) and calls the base teardown (0x82340700).
        void Destruct();

        // Checks the two interfaces and draws the table.
        void PreWorldUpdate(const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                            const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface,
                            s32 liMaxMultiplier,
                            bool lbSimTimerAt50Hz);

        // @ 0x82337C38 - draw the live chainable-stunt multiplier table for the current mode. Asserts
        // mpScoringSystem is wired; only renders when mbShowChainableStunts is set AND the mode has at
        // least one car (ScoringSystem::muCarsInCurrentMode > 0). Acquires a stack DebugInterface,
        // draws a backing box + a (rows x columns) grid of labelled cells through the buffered 2D
        // renderer, then thread-safe-releases the manager.
        void DebugRenderChainableStunts(const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarOutput,
                                        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface,
                                        s32 liMaxMultiplier,
                                        bool lbSimTimerAt50Hz);

    protected:
        const char* GetName() const ;   // @ 0x82312470 ("Scoring System")
        // ARTIST vtable 0x820CDE0C, slot +0x10: original menu hierarchy.
        const char* GetPath() const  { return "Gameplay"; }
        void        OnActivate() ;       // @ 0x82312490

    private:
        friend class ModeManager;
        // @ 0x82329D60 - fill one table cell. Produces the cell text in lpcOutBuffer (200-byte) and the
        // cell colour in *lpOutColour for the (liColumn, liRow) cell. liColumn 0 = the row-header
        // column (a fixed label per row); liColumn>=1 = a player column (liColumn-1 indexes the network
        // player list). liRow 0 = the player-name header; liRow>=1 = a chainable-stunt-multiplier band.
        void GetChainableTableEntry(s32 liColumn, s32 liRow,
                                    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarOutput,
                                    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusInterface* lpPlayerStatusInterface,
                                    s32 liMaxMultiplier,
                                    bool lbSimTimerAt50Hz,
                                    char* lpcOutBuffer,
                                    CgsDev::RGBA* lpOutColour);

        // Layout (after the CgsDev::DebugComponent base): mpScoringSystem at +0x0C, mbShowChainableStunts
        // at +0x10.
        ScoringSystem* mpScoringSystem;       // +0x0C
        bool           mbShowChainableStunts; // +0x10
    };
}
