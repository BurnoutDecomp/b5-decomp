#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h
// ============================================================================
// Real home (DWARF + X360 assert strings, e.g.
// "..\\..\\..\\GameSource\\World/AI/SharedIO/BrnAICarOutputInterface.h") of
// BrnAI::AIModuleIO::AICarOutputInterface -- the per-frame AI output the AI
// module publishes for the rest of the game (the player route, plus per-race-car
// distance-to-checkpoint and AI-section snapshots). Embedded BY VALUE in the
// PostWorldInputBuffer of both BrnGameState and BrnAI module-IO, and dereferenced
// by BrnGameState::ScoringSystem::UpdateRacePositions to read each car's
// distance-to-checkpoint (GetAICarDistanceToCheckpoint).
//
// Layout SHAPE from DecFIGS DWARF (BrnAICarOutputInterface.h:47-96). Member byte
// offsets verified against the X360 spine:
//   GetAISectionIndex            @0x8230F888  -> *(2*(idx+2636)+this)  => mauAISections @ +5272 (u16 stride 2)
//   SetAICarDistanceToCheckpoint @0x827644F0  -> *&this[idx+1283] = f  => mafDistanceToCheckpoint @ +5132 (f32 stride 4)
//   UpdateRacePositions read     @0x8232A668  -> *(4*(idx+1283)+iface) => GetAICarDistanceToCheckpoint(idx)
// mafDistanceToCheckpoint @ +5132 ends at +5272 (== mauAISections start), so the
// leading by-value Route member is exactly 5132 bytes on the X360 spine -- which
// the DWARF Route layout (RouteNode[320]=5120 + miNodeCount + miDefaultStartNode
// + Status enum) reproduces exactly.
//
// MINIMAL SLICE: the leading `Route mPlayerRoute` is an own-TU type whose real
// home (GameSource/World/AI/Route/BrnRoute.h) is not yet reconstructed. The AICar
// accessors only ever return &mPlayerRoute (const Route*), never touch its
// internals, so a complete byte-exact-sized Route slice keeps mafDistanceToChe-
// ckpoint / mauAISections pinned at their true offsets. Replace the slice with
// the real BrnRoute.h type (without moving anything) when that TU lands.

#include "types.hpp" // s32/u16/u8/f32
#include <cfloat>    // FLT_MAX (Construct's per-car distance seed)
#include "GameShared/GameClasses/Core/CgsAssert.h" // CGS_ASSERT
#define CGS_ARTIST_FILE_BRNAICAROUTPUTINTERFACE_H "..\\..\\..\\GameSource\\World/AI/SharedIO/BrnAICarOutputInterface.h"

namespace BrnWorld
{
    // The out-of-range AI-car table cap the AICarOutputInterface arrays are sized
    // by; the X360 asserts spell the name "BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS"
    // and gate the index with `< 35`. Homed here additively (no committed home yet).
    const s32 KI_MAX_OUT_OF_RANGE_RACE_CARS = 35;
}

namespace BrnAI
{
namespace AIModuleIO
{
    // ------------------------------------------------------------------------
    // Minimal complete slice of BrnAI::Route (DWARF BrnRoute.h:141). Real home
    // GameSource/World/AI/Route/BrnRoute.h (not yet reconstructed). Byte-exact at
    // 5132 so the by-value member below pins the AICar arrays to their X360
    // offsets; AICarOutputInterface only returns &mPlayerRoute by pointer.
    // ------------------------------------------------------------------------
    struct AICarOutputInterfaceRouteSlice
    {
        u8 maOpaque[5132]; // NOMINAL contents -- exact size; full layout grown by BrnRoute.h's own TU
    };

    // ========================================================================
    // BrnAI::AIModuleIO::AICarOutputInterface  (DWARF BrnAICarOutputInterface.h:47)
    // ========================================================================
    struct AICarOutputInterface
    {
        // DWARF BrnAICarOutputInterface.h:53, header-inline: the dump has no .cpp entry for the
        // interface and ARTIST keeps no out-of-line copy. It is the 35-iteration loop inlined into
        // OutputBuffer::Construct (0x8278AD30..0x8278AD7C), GameStateModule::ClearData (0x8236B444..
        // 0x8236B478): per car
        // `stfs f0, 0(r10) ; sth r8, 0(r9)` with f0 = FLT_MAX (0x7F7FFFFF; the image holds it at
        // 0x82CDB9AC for ClearData and 0x82F302F4 for OutputBuffer::Construct) and r8 = 0x7FFF, over +0x140C (mafDistanceToCheckpoint) and +0x1498
        // (mauAISections). mPlayerRoute / miPlayerRouteNodeIndex / mbPlayerIsInShortcut are not written.
        void Construct()
        {
            for (s32 liAICarIndex = 0; liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS; ++liAICarIndex)
            {
                mafDistanceToCheckpoint[liAICarIndex] = FLT_MAX;
                mauAISections[liAICarIndex]           = 0x7FFF;
            }
        }

        // X360 0x827644F0 ("liAICarIndex >= 0 && liAICarIndex < KI_MAX_OUT_OF_RANGE_RACE_CARS"
        //                  + "The lfDistToRouteEnd is less than 0! Mental!"). Out-of-line in the
        // X360 build -> defined in BrnAICarOutputInterface.cpp (this type's .cpp home).
        void SetAICarDistanceToCheckpoint(s32 liAICarIndex, f32 lfDistanceToCheckpoint);

        // X360 (companion getter; read by UpdateRacePositions @0x8232A668 as
        // *(4*(idx+1283)+iface), with the same index-bound assert). Self-contained.
        f32 GetAICarDistanceToCheckpoint(s32 liAICarIndex) const
        {
            CGS_ASSERT_AT(liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                       "liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_BRNAICAROUTPUTINTERFACE_H, 131);
            return mafDistanceToCheckpoint[liAICarIndex];
        }

        // X360 0x8230F888 ("liAICarIndex >= 0 && liAICarIndex < KI_MAX_OUT_OF_RANGE_RACE_CARS",
        //                  return *(2*(idx+2636)+this)). Out-of-line in the X360 build -> defined
        // in BrnAICarOutputInterface.cpp (this type's .cpp home).
        u16 GetAISectionIndex(s32 liAICarIndex) const;

        // Companion setter (DWARF BrnAICarOutputInterface.h:71). Self-contained.
        void SetAISectionIndex(s32 liAICarIndex, u16 luAISectionIndex)
        {
            CGS_ASSERT_AT(liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                       "liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_FILE_BRNAICAROUTPUTINTERFACE_H, 245);
            mauAISections[liAICarIndex] = luAISectionIndex;
        }

        // Player-route accessors (DWARF BrnAICarOutputInterface.h:74-89). Return the
        // embedded route by pointer; the Route slice is opaque-but-complete here.
        const AICarOutputInterfaceRouteSlice* GetPlayerRoute() const { return &mPlayerRoute; }
        s32  GetPlayerRouteNodeIndex() const { return miPlayerRouteNodeIndex; }
        void SetPlayerInShortcut(bool lbInShortcut) { mbPlayerIsInShortcut = lbInShortcut; }
        bool IsPlayerInShortcut() const { return mbPlayerIsInShortcut; }

        // ---- DECLARE-ONLY (bodies live in this type's own TU, not self-contained) ----
        void SetPlayerRoute(const AICarOutputInterfaceRouteSlice* lpPlayerRoute, s32 liPlayerRouteNodeIndex);

    private:
        // --- data members at the DWARF-attested order; offsets X360-verified -----
        AICarOutputInterfaceRouteSlice mPlayerRoute;                                  // +0x0000 (5132B)
        f32                            mafDistanceToCheckpoint[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS]; // +5132 (35*4)
        u16                            mauAISections[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS];          // +5272 (35*2)
        s32                            miPlayerRouteNodeIndex;                                // +5344
        bool                           mbPlayerIsInShortcut;                                  // +5348
    };
}
}

#undef CGS_ARTIST_FILE_BRNAICAROUTPUTINTERFACE_H
