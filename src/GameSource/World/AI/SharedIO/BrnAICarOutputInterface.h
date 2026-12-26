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

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp" // s32/u16/u8/f32
#include "GameSource/World/BrnWorldSharedConstants.h" // BrnWorld::KF_INVALID_DISTANCE
#include "GameShared/GameClasses/Core/CgsAssert.h" // CGS_ASSERT
#include "GameSource/World/AI/Route/BrnRoute.h"      // BrnAI::Route (mPlayerRoute, DWARF BrnAICarOutputInterface.h:92)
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
    // ========================================================================
    // BrnAI::AIModuleIO::AICarOutputInterface  (DWARF BrnAICarOutputInterface.h:47)
    // ========================================================================
    struct AICarOutputInterface
    {
        // DWARF BrnAICarOutputInterface.h:53, header-inline: the dump has no .cpp entry for the
        // interface and ARTIST keeps no out-of-line copy. It is the 35-iteration loop inlined into
        // OutputBuffer::Construct (0x8278AD30..0x8278AD7C), GameStateModule::ClearData (0x8236B444..
        // 0x8236B478): per car
        // `stfs f0, 0(r10) ; sth r8, 0(r9)` with f0 = BrnWorld::KF_INVALID_DISTANCE (each unit's .data copy: 0x82CDB9AC
        // for ClearData, 0x82F302F4 for OutputBuffer::Construct, 0x82F2E758 for the sound input buffer) and r8 = 0x7FFF, over +0x140C (mafDistanceToCheckpoint) and +0x1498
        // (mauAISections). mPlayerRoute / miPlayerRouteNodeIndex / mbPlayerIsInShortcut are not written.
        void Construct()
        {
            for (s32 liAICarIndex = 0; liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS; ++liAICarIndex)
            {
                mafDistanceToCheckpoint[liAICarIndex] = BrnWorld::KF_INVALID_DISTANCE;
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
        // embedded route by pointer.
        const Route* GetPlayerRoute() const { return &mPlayerRoute; }
        s32  GetPlayerRouteNodeIndex() const { return miPlayerRouteNodeIndex; }
        void SetPlayerInShortcut(bool lbInShortcut) { mbPlayerIsInShortcut = lbInShortcut; }
        bool IsPlayerInShortcut() const { return mbPlayerIsInShortcut; }

        // DWARF BrnAICarOutputInterface.h:82, header-inline: ARTIST keeps no out-of-line copy. AIModule::
        // ExportCarData inlines it as the out-of-line Route::Construct call (0x8276EC5C, 0x82767B28) on the
        // embedded route, then `stw r5, 0x14E0(r28)` (miPlayerRouteNodeIndex).
        void SetPlayerRoute(const Route* lpPlayerRoute, s32 liPlayerRouteNodeIndex)
        {
            mPlayerRoute.Construct(lpPlayerRoute);
            miPlayerRouteNodeIndex = liPlayerRouteNodeIndex;
        }

    private:
        // --- data members at the DWARF-attested order; offsets X360-verified -----
        Route                          mPlayerRoute;                                  // +0x0000 (5132B)
        f32                            mafDistanceToCheckpoint[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS]; // +5132 (35*4)
        u16                            mauAISections[BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS];          // +5272 (35*2)
        s32                            miPlayerRouteNodeIndex;                                // +5344
        bool                           mbPlayerIsInShortcut;                                  // +5348
    };
}
}

#undef CGS_ARTIST_FILE_BRNAICAROUTPUTINTERFACE_H

#ifndef CGS_ARTIST_BRNAICAROUTPUTINTERFACE_H_FILE
#define CGS_ARTIST_BRNAICAROUTPUTINTERFACE_H_FILE "..\\..\\..\\GameSource\\World/AI/SharedIO/BrnAICarOutputInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnAI { namespace AIModuleIO {
    inline u16 AICarOutputInterface::GetAISectionIndex(s32 liAICarIndex) const
    {
        CGS_ASSERT_AT(liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
            "liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS",
                "..\\..\\..\\GameSource\\World/AI/SharedIO/BrnAICarOutputInterface.h", 229 /* ARTIST 0x8230F8BC */);

        return mauAISections[liAICarIndex];
    }

    inline void AICarOutputInterface::SetAICarDistanceToCheckpoint(s32 liAICarIndex, f32 lfDistanceToCheckpoint)
    {
        CGS_ASSERT_AT(liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS,
                   "liAICarIndex >= 0 && liAICarIndex < BrnWorld::KI_MAX_OUT_OF_RANGE_RACE_CARS", CGS_ARTIST_BRNAICAROUTPUTINTERFACE_H_FILE, 212);
        // `fcmpu d, 0.0 ; bge -> skip` @0x82764548/0x8276454C is taken on an unordered compare, so
        // a NaN distance skips the assert (FX-AINAN2); `d >= 0` fired it -- every frame, per car.
        CGS_ASSERT_STREAM_AT(!(lfDistanceToCheckpoint < 0.0f),
                   "The lfDistToRouteEnd  is less than 0! Mental!\n", CGS_ARTIST_BRNAICAROUTPUTINTERFACE_H_FILE, 213);
        mafDistanceToCheckpoint[liAICarIndex] = lfDistanceToCheckpoint;
    }
}}
