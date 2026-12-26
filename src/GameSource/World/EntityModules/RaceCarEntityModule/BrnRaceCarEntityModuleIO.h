// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCarEntityModuleIO.h
//
// "BrnWorld::RaceCarEntityModuleIO" is a NAMESPACE. The ledger functions are inline
// IOBuffer accessors spread across 10 per-frame IO-buffer structs (each derives
// CgsModule::IOBuffer), plus 2 per-index element accessors on the output interfaces
// (homed in BrnRaceCarEntityModuleOutputInterface.h) and 3 EventQueue template
// instantiations for the traffic-system events (homed in BrnRaceCarToTrafficInterface.h).
// Layout/signatures are X360-gated against the FULL DecFIGS DWARF for
// BrnRaceCarEntityModuleIO.h (buffers laid out at DWARF lines 118..652) and the two
// SharedIO headers.
//
// ACCESSOR SHAPE (X360 binary, authoritative): every Get*Interface()/Get*Queue() body
// asserts the buffer's lock bit then returns &member. Lock bit -> const-ness:
//   ">>3 &1" (eStatusLockedForWrite 0x08) => NON-const mutable getter;
//   ">>4 &1" (eStatusLockedForRead  0x10) => CONST getter.
// Offsets are NOT hardcoded -- bodies return &member, which lands the right byte offset
// once each sub-interface payload carries its real size in its own TU.
//
// SUB-INTERFACE PAYLOADS (this assemble pass): the ~27 sub-interface/queue payloads
// embedded BY VALUE are now COMPLETE types living in their CANONICAL homes/namespaces
// (the stub phase landed minimal-complete sized slices per the committed
// CheckpointData/OpponentData pattern). This header therefore #includes those homes and
// references each payload by its canonical fully-qualified name (per-buffer typedefs are
// retargeted to the canonical FQN, member types unchanged in spelling). The two
// BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_* payloads had no stub group, so a
// minimal-complete local slice is defined inline below (see RISK note in the assemble
// report); they are accessed only by-name, so byte-exact size is not required.
//
// CORRECTIONS baked in (verified punch-list):
//  (1) X360 0x8279E310 is the NON-const GetSceneInputInterface() of InputBuffer_PostPhysics
//      (write-lock; returns &mSceneInputInterface), NOT a non-const GetContactSpyInterface.
//  (2) There is NO non-const GetContactSpyInterface: InputBuffer_PostPhysics declares only
//      the const getter (:528) + SetContactSpyInterface (:529).
//  (3) EActiveRaceCarEngineState uses the full DWARF enumerators (in the OutputInterface header).
#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include <cstring>   // memset (partial-slice Constructs)                                                       // s8/s32/u8/u16/u32/f32
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT (per-race-car header-inline setters)
#include "GameShared/GameClasses/Development/CgsStrStream.h"                // the streamed lock asserts
#define CGS_ARTIST_FILE_RACECARIO_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\BrnRaceCarEntityModuleIO.h"
// The path ARTIST bakes into this header's inline asserts (0x82015620), one definition for every inline below.
#ifndef CGS_ARTIST_FILE_RACECARIO_H
#endif
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                      // CgsModule::IOBuffer base
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"    // CgsSystem::TimerStatusInterface (by value)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                    // CgsModule::EventQueue<T,N>
#include "BrnCommonTypes.h"                                                 // CgsID, Vector3, Vector4
#include "GameSource/BurnoutConstants.h"                                    // EActiveRaceCarIndex, EGlobalRaceCarIndex
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntity* interfaces, AudioCarDataLoadedEvent
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarToTrafficInterface.h"          // RaceCarToTrafficInterface + Create/Remove Rival events

// ---- Canonical homes of the sub-interface/queue payloads embedded by value ----------
// (Each was reconstructed as a minimal-complete sized slice in its DWARF home + namespace.
//  These replace the .ref's local namespace-scope forward declarations.)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"          // BrnPhysics::Vehicle::VehicleInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverInputInterface.h"    // BrnPhysics::Vehicle::VehicleDriverInputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"         // BrnPhysics::Vehicle::VehicleOutputInterface + VehicleManagerOutputInterface
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEffectsInputInterface.h"   // BrnPhysics::Vehicle::VehicleEffectsInputInterface
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleRaceCarIOInterfaces.h"      // BrnWorld::CrashIO::RaceCarOutputInterface (CrashInterface)
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h" // BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene (canonical 544B)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h" // BrnWorld::PlayerVehicleControls
#include "GameSource/World/AI/SharedIO/BrnRaceCarAIInterfaces.h"                          // BrnAI::AIModuleIO::RaceCarAIInterface + AIRaceCarInterface
#include "GameSource/World/AI/SharedIO/BrnAIModuleRequestInterface.h"                     // BrnAI::AIModuleIO::AIModuleRequestInterface
#include "GameSource/World/AI/SharedIO/BrnAIModuleResultInterface.h"                      // BrnAI::AIModuleIO::AIModuleResultInterface
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"            // CgsSceneManager::SceneManagerIO::InSceneUpdateInterface (SceneInputInterface)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_CoarseQuery.h"            // CgsSceneManager::SceneManagerIO::SceneCoarseQueryQueue
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModuleIO.h"                  // CgsSceneManager::SceneManagerIO::SceneFineLineTestQueue
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // BrnPhysics::Deformation::DeformationOutputInterface (+ ...ForEntityModules)
#include "GameSource/GameState/BrnGameStateSharedIO.h"                                    // BrnGameState::GameStateModuleIO::ScoringOutputInterface + OnlineScoringOutputInterface
#include "GameSource/Director/SharedIO/BrnDirectorVehicleInputInterface.h"                // BrnDirector::BrnDirectorVehicleInputInterface
#include "GameSource/Replays/BrnReplayStatusInterface.h"                                  // BrnReplays::ReplayIO::StatusInterface (ReplayStatusInterface)
#include "GameSource/Replays/BrnReplayRequestInterface.h"                                 // BrnReplays::ReplayIO::RequestInterface (OutputBuffer_PostPhysics::ReplayRequestInterface)
#include "GameSource/Director/Camera/Camera.h"                                            // BrnDirector::Camera::Camera
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"                       // BrnPhysics::ContactSpy::ContactSpyInterface
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleIOQueues.h" // local queue slices (GameActionQueue/GameEventQueue/PotentialContactQueue/SceneResultQueue/TakedownEventQueue/ResourceRequestInterface)

// EPaybackType used to be an opaque `enum EPaybackType : s32;` forward declaration here, which
// forced the "no dirty trick" sentinel in InputBuffer_PreScene::Construct to be spelled as a
// static_cast of the literal 3. Include the real home instead so the enumerator can be named.
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"   // BrnNetwork::EPaybackType (:32)
namespace CgsGraphics { class DispatchFrame; }   // class (matches CgsDispatcher.h:211; struct fwd-decl skewed MSVC mangling)
// RECONCILED 2026-07-24 (ODR fix, see BrnRendererModuleIO.h): BrnBlobbyShadowBuffer
// is a NESTED class of the real BrnBlobbyShadowManager CLASS -- include the home.
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"
// RECONCILED 2026-07-24 (ODR fix, see BrnRendererModuleIO.h): BrnSubmissionInterface is a
// NESTED class of the real BrnCoronaManager CLASS. The partial-class spelling that used to
// stand here re-declared the enclosing class and collided (C2011) with the real definition
// in every TU that saw both -- include the real home instead.
#include "GameSource/Graphics/BrnCoronaManager.h"   // BrnCoronaManager::BrnSubmissionInterface

namespace BrnWorld
{
struct ShadowMap;                                                          // :652 mpShadowMap target

namespace RaceCarEntityModuleIO
{
    // ---- Remaining locally-homed payloads -----------------------------------------
    // TimerStatusInterface (:254 member type): the DecFIGS DWARF for InputBuffer_PreScene
    // (BrnRaceCarEntityModuleIO.h:53) declares `TimerStatusInterface mTimerStatusInterface;`
    // -- a BY-VALUE member, NOT a pointer. The X360 getter (0x822B4A38) does
    // `addi r3, this, 0x5C` (returns &member), and the by-value member pins mCameraInput at
    // +0x90 (0x5C + 48, Camera 16-byte aligned); a pointer member would instead put
    // mCameraInput at +0x60, contradicting the 0x822B4AE0 getter's `addi r3, this, 0x90`.
    // It is not in the canonical type-map (its DWARF home was not dumped), so a
    // minimal-complete 48-byte slice is defined here in this namespace, mirroring the X360
    // CgsSystem::TimerStatusInterface payload (two 24-byte TimerStatus blocks, game then sim).
    // Accessed only by-name across homes, so the exact field spelling is not load-bearing;
    // the 48-byte size IS (it fixes mCameraInput's offset).
    // REAL as of the race-car streamer wave (2026-07-31): the 48-byte reserved blob is
    // retired in favour of the engine's own CgsSystem::TimerStatusInterface, which is
    // exactly the same 48 bytes (two 24-byte TimerStatus blocks, game then sim, align 4)
    // and carries the member NAMES. RaceCarEntityModule::PreSceneUpdate @0x8230D928 reads
    // `*(iface+28) * *(iface+32)` for the frame's sim step -- i.e. the SIM block's
    // mfBaseTimeStep * mfTimeStepMultiplier -- and with the blob that could only have been
    // spelled as a raw offset poke. Type alias, so the FQN and the 48-byte footprint (which
    // pins mCameraInput at +0x90) are unchanged.
    typedef CgsSystem::TimerStatusInterface TimerStatusInterface;   // :254 (by-value, 48B)

    // AudioCarLoadedDataQueue (homed in BrnRaceCarEntityModuleOutputInterface.h via the
    // AudioCarDataLoadedEvent element, which is in this namespace): EventQueue<...,16>.
    typedef CgsModule::EventQueue<AudioCarDataLoadedEvent, 16> AudioCarLoadedDataQueue; // OutputInterface.h

    // ---- BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_* --------------------------
    // TrafficToRaceCarInterface_PreScene now has a canonical byte-exact (544B) definition in
    // GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficToRaceCarInterface.h
    // (#included above), so the earlier inline 256-byte slice is deleted here to avoid an ODR
    // duplicate of that FQN and to make SetTrafficToRaceCarInterface_PreScene's memcpy copy the
    // full 0x220 (544) bytes at member offset +0xC0. TrafficToRaceCarInterface_PostScene has NO
    // canonical home yet (the traffic ledger only landed the PreScene type), so its DWARF-faithful
    // 1-byte muDUMMY slice remains defined inline below; it is embedded BY VALUE
    // (mTrafficToRaceCarInterface_PostScene :447) and accessed only by-name.
}
}

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // MINIMAL SLICE for the RaceCarEntityModuleIO IO-buffer unlock; full layout reconstructed
    // by its own TU (DWARF home BrnTrafficToRaceCarInterface.h:175). Size 1 (DWARF-faithful:
    // the real type is a single uint8_t muDUMMY placeholder, BrnTrafficToRaceCarInterface.h:187).
    // Natural alignment: no Vector*/Matrix*/SIMD/EventQueue member.
    struct TrafficToRaceCarInterface_PostScene
    {
        u8 muDUMMY;   // BrnTrafficToRaceCarInterface.h:187
    };
}
}

namespace BrnWorld
{
namespace RaceCarEntityModuleIO
{
    // ============================================================================
    // OutputBuffer_Prepare  (DWARF :118)
    // ============================================================================
    struct OutputBuffer_Prepare : public CgsModule::IOBuffer
    {
        typedef RaceCarEntityModuleIO::ResourceRequestInterface ResourceRequestInterface;  // :70
        // X360 0x822EA380 -- IOBuffer status then VariableEventQueue<8192,16>::Construct +
        // ::Clear on the embedded request ring. Now REAL: ResourceRequestInterface is the
        // live BrnResource::GameDataIO::RequestInterface<8192>, so the ring is brought up
        // by its own Construct/Clear exactly as the console does (the previous zero-fill
        // stood in for it while the member was a reserved-byte blob).
        // Out of line (DWARF BrnRaceCarEntityModuleIO.cpp:2, ARTIST 0x822EA380 in the entity-module unity): the
        // world unity's CreateIOBuffer<OutputBuffer_Prepare> 0x827B5BA0 calls it and cannot see the body.
        void Construct();
        const ResourceRequestInterface* GetResourceRequestInterface() const;              // :126 R  (0x8279CDF0)
        ResourceRequestInterface*       GetResourceRequestInterface();                     // :127 W  (0x822B4990)
    private:
        ResourceRequestInterface mResourceRequestInterface;                                // :131
    };

    // ============================================================================
    // InputBuffer_PreScene  (DWARF :146)  (0x8279D060 W GetGameActionQueue, assert :164)
    // ============================================================================
    struct InputBuffer_PreScene : public CgsModule::IOBuffer
    {
        typedef RaceCarEntityModuleIO::GameActionQueue          GameActionQueue;           // :98
        typedef BrnReplays::ReplayIO::StatusInterface           ReplayStatusInterface;     // :106
        typedef RaceCarEntityModuleIO::AudioCarLoadedDataQueue  AudioCarLoadedDataQueue;   // OutputInterface.h

        // X360 0x822EA3C0; DWARF BrnRaceCarEntityModuleIO.cpp:56 (out of line, bodied there).
        void Construct();
        const TimerStatusInterface*    GetTimerStatusInterface() const;                    // :154
        void                           SetTimerStatusInterface(const TimerStatusInterface*); // :155
        const BrnDirector::Camera::Camera* GetCameraInput() const;                         // :157
        void                           SetCameraInput(const BrnDirector::Camera::Camera*); // :158
        const BrnWorld::PlayerVehicleControls* GetPlayerVehicleControls() const;           // :160
        void                           SetPlayerVehicleControls(const BrnWorld::PlayerVehicleControls*); // :161
        const GameActionQueue*         GetGameActionQueue() const;                         // :163
        GameActionQueue*               GetGameActionQueue();                               // :164 W  (0x8279D060)
        BrnNetwork::EPaybackType       GetActivePaybackType() const;                       // :166
        void                           SetActivePaybackType(BrnNetwork::EPaybackType);     // :167
        EActiveRaceCarIndex            GetActivePaybackAggressor() const;                  // :169
        void                           SetActivePaybackAggressor(EActiveRaceCarIndex);     // :170
        const ReplayStatusInterface*   GetReplayStatusInterface() const;                   // :173
        void                           SetReplayStatusInterface(const ReplayStatusInterface*); // :174
        AudioCarLoadedDataQueue*       GetAudioCarLoadedDataQueue();                        // :176
        const AudioCarLoadedDataQueue* GetAudioCarLoadedDataQueue() const;                 // :177
        // DWARF :181, header-inline; PreSceneUpdate (ARTIST 0x8230DBA0..0x8230DBE0) expands it with these lines.
        bool GetReceivedNetworkDriverControls(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 674);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 675);
            return mabReceivedNetworkDriverControls[leActiveRaceCarIndex];
        }

        // ---- per-active-race-car latch SETTERS: X360 HEADER-INLINES -------------------
        // (bodied 2026-08-11, WorldBridgeInputToEntityModules mount). These six carry no
        // out-of-line symbol in the ARTIST image: WorldModule::BridgeInputToEntityModules
        // @0x827ADF88 has NO `bl` for them -- it inlines each one, and the inlined copies
        // are exactly the range-assert pair + the store(s) reproduced below, with the
        // X360-baked __LINE__ of THIS header on every assert (705/706, 760/761, 808/809,
        // 826/827, 845/846). The store offsets in that inlined code pin the leading arrays
        // one-for-one against the member list below (colour@+2, paint@+18, received@+34,
        // colourValid@+42, paintValid@+50, lost@+58, regained@+66, select@+74,
        // selectValid@+82). Modelled as header inlines to match the console, exactly as the
        // producing side's twins are in BrnWorldModuleIO.h.
        //
        // NOTE on the assert shape: unlike the WORLD buffer's combined-form guards, the
        // race-car side fires TWO SEPARATE asserts on every one of these (>= _INDEX_0 then
        // < _INDEX_COUNT), each its own BeginAssert/FireAssert/EndAssert in the asm --
        // including SetLostContact/SetRegainedContact, where the world twin uses one
        // combined assert. Reproduced faithfully.

        // :185 -- latch "this car's network driver controls arrived this frame".
        // The only producer is WorldModule::CheckForNetworkDriverControlsReceived
        // @0x827A8C58 (a HOLE in the .ida-exports dump; the store `racecar byte[34 + idx]
        // = 1` is the PS3-asm-attested shape recorded on the bridge's own reconstruction),
        // and +34 is mabReceivedNetworkDriverControls -- the offset the surrounding
        // inlined per-car block independently pins.
        void SetReceivedNetworkDriverControls(EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 689);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 690);
            mabReceivedNetworkDriverControls[leActiveRaceCarIndex] = true;
        }
        // :190 -- X360 h:705/:706; stores the u16 at +2+2*idx then the valid flag at +42+idx.
        void SetRaceCarColourIndex(EActiveRaceCarIndex leActiveRaceCarIndex, u16 lu16ColourIndex)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 705);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 706);
            mau16RaceCarColourIndex[leActiveRaceCarIndex]    = lu16ColourIndex;
            mabRaceCarColourIndexValid[leActiveRaceCarIndex] = true;
        }
        // DWARF :194, header-inline like its setter; PreSceneUpdate (ARTIST 0x8230D928) expands it with these lines.
        u16 GetRaceCarColourIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 724);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 725);
            return mau16RaceCarColourIndex[leActiveRaceCarIndex];
        }
        // DWARF :198, header-inline like its setter; PreSceneUpdate (ARTIST 0x8230D928) expands it with these lines.
        bool IsRaceCarColourIndexValid(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 743);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 744);
            return mabRaceCarColourIndexValid[leActiveRaceCarIndex];
        }
        // :203 -- X360 h:760/:761; stores the u16 at +18+2*idx then the valid flag at +50+idx.
        void SetRaceCarPaintFinishIndex(EActiveRaceCarIndex leActiveRaceCarIndex, u16 lu16PaintIndex)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 760);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 761);
            mau16RaceCarPaintFinishIndex[leActiveRaceCarIndex]    = lu16PaintIndex;
            mabRaceCarPaintFinishIndexValid[leActiveRaceCarIndex] = true;
        }
        // DWARF :207, header-inline like its setter; PreSceneUpdate (ARTIST 0x8230D928) expands it with these lines.
        u16 GetRaceCarPaintFinishIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 779);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 780);
            return mau16RaceCarPaintFinishIndex[leActiveRaceCarIndex];
        }
        // DWARF :211, header-inline like its setter; PreSceneUpdate (ARTIST 0x8230D928) expands it with these lines.
        bool IsRaceCarPaintFinishIndexValid(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 798);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 799);
            return mabRaceCarPaintFinishIndexValid[leActiveRaceCarIndex];
        }
        // :215 -- X360 h:808/:809; `a5[idx + 58] = 1`.
        void SetLostContact(EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 808);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 809);
            mabLostContactThisFrame[leActiveRaceCarIndex] = true;
        }
        // :219 -- header inline like its setter: the two range asserts, then the byte at +58+idx
        // (UpdateDisconnectedPlayers inlines it).
        bool GetLostContact(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 817);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 818);
            return mabLostContactThisFrame[leActiveRaceCarIndex];
        }
        // :223 -- X360 h:826/:827; `a5[idx + 66] = 1`.
        void SetRegainedContact(EActiveRaceCarIndex leActiveRaceCarIndex)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 826);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 827);
            mabRegainedContactThisFrame[leActiveRaceCarIndex] = true;
        }
        // :227 -- header inline: the two range asserts, then the byte at +66+idx
        // (UpdateDisconnectedPlayers inlines it).
        bool GetRegainedContact(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 835);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 836);
            return mabRegainedContactThisFrame[leActiveRaceCarIndex];
        }
        // :232 -- X360 h:845/:846; `a5[idx + 74] = status` then `a5[idx + 82] = 1`.
        void SetCarSelectStatus(EActiveRaceCarIndex leActiveRaceCarIndex, bool lbStatus)
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 845);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 846);
            mabCarSelectStatus[leActiveRaceCarIndex]      = lbStatus;
            mabCarSelectStatusValid[leActiveRaceCarIndex] = true;
        }
        // :236 / :240 -- HEADER INLINES (crash parity G60-D6, 2026-09-24): no out-of-line symbol;
        // PreSceneUpdate's per-slot pass inlines both with this header's own range-assert pair --
        // IsCarSelectStatusValid h:866/:867 (0x8230E0E4 / 0x8230E104) then the byte at +0x52+i
        // (`lbz 0x20(r31)` @0x8230E118), GetCarSelectStatus h:856/:857 (0x8230E130 / 0x8230E150)
        // then the byte at +0x4A+i (`lbz r4, 0x4A(r11)` @0x8230E16C).
        bool GetCarSelectStatus(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 856);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 857);
            return mabCarSelectStatus[leActiveRaceCarIndex];
        }
        bool IsCarSelectStatusValid(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 866);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 867);
            return mabCarSelectStatusValid[leActiveRaceCarIndex];
        }
    private:
        u16                     mau16RaceCarColourIndex[8];                                // :244
        u16                     mau16RaceCarPaintFinishIndex[8];                           // :245
        bool                    mabReceivedNetworkDriverControls[8];                       // :246
        bool                    mabRaceCarColourIndexValid[8];                             // :247
        bool                    mabRaceCarPaintFinishIndexValid[8];                        // :248
        bool                    mabLostContactThisFrame[8];                                // :249
        bool                    mabRegainedContactThisFrame[8];                            // :250
        bool                    mabCarSelectStatus[8];                                     // :251
        bool                    mabCarSelectStatusValid[8];                                // :252
        TimerStatusInterface    mTimerStatusInterface;                                     // :254 (BY VALUE; DWARF :53, &member @+0x5C)
        BrnDirector::Camera::Camera mCameraInput;                                          // :255 (@+0x90)
        BrnWorld::PlayerVehicleControls mPlayerVehicleControls;                            // :256
        GameActionQueue         mGameActionQueue;                                          // :257  (0x8279D060 -> this)
        BrnNetwork::EPaybackType meActivePaybackType;                                      // :258
        EActiveRaceCarIndex     meActivePaybackAggressor;                                  // :259
        ReplayStatusInterface   mReplayStatusInterface;                                    // :260 (BY VALUE; DWARF :79, operator=-assigned @+0x3644)
        AudioCarLoadedDataQueue mAudioCarLoadedDataQueue;                                  // :261
    };

    // ============================================================================
    // OutputBuffer_PreScene  (DWARF :274)
    // ============================================================================
    struct OutputBuffer_PreScene : public CgsModule::IOBuffer
    {
        typedef BrnPhysics::Vehicle::VehicleInputInterface          VehicleInputInterface; // :72
        typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface SceneInputInterface; // :71
        typedef BrnAI::AIModuleIO::RaceCarAIInterface               RaceCarAIInterface;     // :81
        typedef RaceCarEntityModuleIO::AudioCarLoadedDataQueue      AudioCarLoadedDataQueue; // OutputInterface.h

        // X360 0x822EA4E0 -- IOBuffer status, VehicleInputInterface::Construct(+16),
        // InSceneUpdateInterface::Construct(+142192), the four RCEntity*OutputInterface::Clear
        // calls, a nine-slot zero fill, VariableEventQueue<16384,16>::Construct(+987512), then
        // EventQueue<AudioCarDataLoadedEvent,16>::Construct(+1004120)
        // [== mAudioCarLoadedDataQueue] and the eight-slot per-car clear.
        // PARTIAL SLICE for the same reason as the InputBuffer twin above: the audio streamer
        // appends its per-frame (un)load requests into this queue every frame, so it must be
        // Constructed. GROW as the other members' types land.
        // ⭐⭐ REORDERED + COMPLETED 2026-08-15 (IO-buffer zero-fill removal audit). The body is
        // now in the console's own call order, and THE FOUR RCEntity*OutputInterface::Clear CALLS
        // THE BANNER ABOVE ALWAYS TRANSCRIBED ARE ACTUALLY MADE. They were listed and never
        // emitted; that only ever worked because the old PC CreateIOBuffer<T> value-initialised
        // the whole buffer. With default-init the four interfaces arrive holding the previous
        // IO-stack tenant's bytes -- and these are the per-car "is active"/"is in current mode"/
        // per-index state tables the pre-scene pass publishes, so a stale byte re-animates a car
        // that is not in the race. RCEntityActiveRaceCarOutputInterface::Clear had ZERO callers
        // in this tree before this change (BrnRCEntityActiveRaceCarOutputInterface.cpp:151).
        void Construct()
        {
            CgsModule::IOBuffer::Construct();                 // X360 *a1 = 1
            // The console's own list names VehicleInputInterface::Construct(+16) FIRST and
            // the body never made it -- same omission as the OutputBuffer_PrePhysics twin
            // below (drivable wave 2026-08-01). Unreached today (nothing posts into the
            // PRE-SCENE copy of the interface) but it is the same fifteen un-Constructed
            // queues, so it is made here rather than left as a latent trap.
            mVehicleInputInterface.Construct();               // X360 +16
            // The console's InSceneUpdateInterface::Construct(+142192) on mSceneInputInterface.
            // Emitted as of cars step 1c (2026-08-17): the body exists (CgsSceneManagerIO_SceneUpdate
            // .cpp:276, X360 0x822E6550, 25 queue Constructs) and the ghost-car fix's
            // ActiveRaceCar::RemoveFromScene now posts into this very copy of the interface --
            // the first boot without this line died on "mpEvents != NULL" /
            // "mRemoveVolumeInstanceQueue too small" (never-Constructed queue, the IO-buffer trap).
            mSceneInputInterface.Construct();                 // X360 +142192
            // ---- the four Clears, in the console's order (0x822EA4E0) ----
            mActiveRaceCarOutputInterface.Clear();            // X360 +960960
            mGlobalRaceCarOutputInterface.Clear();            // X360 +971440
            mReplayActiveRaceCarOutputInterface.Clear();      // X360 +973856
            mReplayGlobalRaceCarOutputInterface.Clear();      // X360 +984336
            // RaceCarAIInterface::Construct is header-inline (DWARF BrnRaceCarAIInterfaces.h:64);
            // ARTIST 0x822EA53C..0x822EA578 inlines it over mRaceCarAIInterface (+986752): the nine
            // BitArray<8> sets (interface +0x2B0..+0x2F0 == this +987440..+987504), the management
            // queue's Construct (+987512, interface +0x2F8) and `mbPlayerDataSet = false` (+1003956,
            // interface +0x4334).
            // ⛔ WITHOUT the last store the second frame's SetPlayerActiveRaceCarData fires
            // "!mbPlayerDataSet" and the PC assert manager blocks the game until END.
            mRaceCarAIInterface.Construct();
            mAudioCarLoadedDataQueue.Construct();             // X360 +1004120
            mbRequestingRivalUpdate = false;                  // X360 +1004112
            // ARTIST 0x822EA5AC..0x822EA5D8 clears the eight replay-rendered flags in an
            // EActiveRaceCarIndex loop whose prefix operator++ carries the range assert
            // (BurnoutConstants.h:39: `cmpwi 8; ble` over BeginAssert/FireAssert/EndAssert).
            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex)
                mabReplayRaceCarRendered[leActiveRaceCarIndex] = false;
        }
        const VehicleInputInterface* GetVehicleInputInterface() const;                      // :282
        VehicleInputInterface*       GetVehicleInputInterface();                            // :283 W  (0x822B4ED0)
        const SceneInputInterface*   GetSceneInputInterface() const;                        // :285
        SceneInputInterface*         GetSceneInputInterface();                              // :286 W  (0x822B4F78)
        const RCEntityActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;        // :288
        RCEntityActiveRaceCarOutputInterface*       GetActiveRaceCarOutputInterface();              // :289
        const RCEntityGlobalRaceCarOutputInterface* GetGlobalRaceCarOutputInterface() const;        // :291
        RCEntityGlobalRaceCarOutputInterface*       GetGlobalRaceCarOutputInterface();              // :292
        const RCEntityActiveRaceCarOutputInterface* GetReplayActiveRaceCarOutputInterface() const;  // :294
        RCEntityActiveRaceCarOutputInterface*       GetReplayActiveRaceCarOutputInterface();        // :295
        const RCEntityGlobalRaceCarOutputInterface* GetReplayGlobalRaceCarOutputInterface() const;  // :297
        RCEntityGlobalRaceCarOutputInterface*       GetReplayGlobalRaceCarOutputInterface();        // :298
        const RaceCarAIInterface*    GetRaceCarAIInterface() const;                          // :300 R  (0x8279D6F8)
        RaceCarAIInterface*          GetRaceCarAIInterface();                                // :301
        bool                         IsRequestingRivalUpdate() const;                       // :303
        void                         SetRequestingRivalUpdate(bool);                        // :304
        // X360-only per-car replay-render publication, written by PreSceneUpdate.
        void SetReplayRaceCarRendered(EActiveRaceCarIndex leIndex)
        {
            CGS_ASSERT_AT(leIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 876);
            CGS_ASSERT_AT(leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 877);
            mabReplayRaceCarRendered[leIndex] = true;
        }

        // X360-only (no DWARF member). ARTIST inlines it into BridgeRaceCarEntityInfoToOutput_PreScene's loop
        // 0x827AF3C4..0x827AF404 with this header's own path and lines 886 / 887 (li r5,0x376 / 0x377).
        bool IsReplayRaceCarRendered(EActiveRaceCarIndex leIndex) const
        {
            CGS_ASSERT_AT(leIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE_RACECARIO_H, 886);
            CGS_ASSERT_AT(leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE_RACECARIO_H, 887);
            return mabReplayRaceCarRendered[leIndex];
        }

        AudioCarLoadedDataQueue*       GetAudioCarLoadedDataQueue();                         // :306
        const AudioCarLoadedDataQueue* GetAudioCarLoadedDataQueue() const;                  // :307
    private:
        VehicleInputInterface                mVehicleInputInterface;                        // :311
        SceneInputInterface                  mSceneInputInterface;                          // :312
        RCEntityActiveRaceCarOutputInterface mActiveRaceCarOutputInterface;                 // :313
        RCEntityGlobalRaceCarOutputInterface mGlobalRaceCarOutputInterface;                 // :314
        RCEntityActiveRaceCarOutputInterface mReplayActiveRaceCarOutputInterface;           // :315
        RCEntityGlobalRaceCarOutputInterface mReplayGlobalRaceCarOutputInterface;           // :316
        RaceCarAIInterface                   mRaceCarAIInterface;                           // :317
        bool                                 mbRequestingRivalUpdate;                       // :318
        AudioCarLoadedDataQueue              mAudioCarLoadedDataQueue;                      // :320
        bool                                 mabReplayRaceCarRendered[E_ACTIVE_RACE_CAR_INDEX_COUNT]; // ARTIST +0xF53E8
        static void AssertReplayRenderedLayout()
        {
            CGS_STATIC_ASSERT((offsetof(OutputBuffer_PreScene, mabReplayRaceCarRendered) == 0xF53E8),
                              "ARTIST replay-rendered output offset");
        }
    };

    // ============================================================================
    // InputBuffer_PostScene  (DWARF :335)  (0x822B5410 R GetCrashInterface -> +8,
    //                                       0x822B54B8 R GetTrafficToRaceCarInterface_PreScene -> +0xC0)
    // ============================================================================
    struct InputBuffer_PostScene : public CgsModule::IOBuffer
    {
        typedef BrnWorld::CrashIO::RaceCarOutputInterface                CrashInterface;                   // :92
        typedef BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PreScene TrafficToRaceCarInterface_PreScene; // :94
        void Construct();                                                                  // :340
        const CrashInterface* GetCrashInterface() const;                                   // :343 R (0x822B5410)
        void                  SetCrashInterface(const CrashInterface*);                    // :344
        const TrafficToRaceCarInterface_PreScene* GetTrafficToRaceCarInterface_PreScene() const; // :346 R (0x822B54B8)
        // :347 -- X360 0x827BAF30: header-inline (DWARF lists no .cpp body; ARTIST's copy sits in BrnWorldUnity's
        // range and its assert bakes this header's path with line 356 == 0x164). Publishes the pre-scene
        // traffic->racecar interface by value (memcpy dst this+0xC0, size 0x220 == 544 == sizeof). The body
        // must be visible to the units that call it: WorldModule::Update's local interface is only ever
        // copied out through this member (via EntityModulePostSceneUpdate), so the callee's memcpy-only use
        // lets its default-constructed Array counts die as dead stores, as in ARTIST.
        void SetTrafficToRaceCarInterface_PreScene(const TrafficToRaceCarInterface_PreScene* lpInterface)
        {
            CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 356);
            std::memcpy(&mTrafficToRaceCarInterface_PreScene, lpInterface,
                        sizeof(mTrafficToRaceCarInterface_PreScene));   // X360: 0x220 (544) bytes
        }
    private:
        CrashInterface                     mCrashInterface;                               // :351
        TrafficToRaceCarInterface_PreScene mTrafficToRaceCarInterface_PreScene;           // :352
    };

    // ============================================================================
    // OutputBuffer_PostScene  (DWARF :365)
    // ============================================================================
    struct OutputBuffer_PostScene : public CgsModule::IOBuffer
    {
        typedef CgsSceneManager::SceneManagerIO::SceneCoarseQueryQueue  SceneCoarseQueryQueue;  // :77
        typedef CgsSceneManager::SceneManagerIO::SceneFineLineTestQueue SceneFineLineTestQueue; // :78
        typedef BrnAI::AIModuleIO::AIModuleRequestInterface             AIModuleRequestInterface; // :83
        void Construct();                                                                  // :370
        const SceneCoarseQueryQueue*  GetSceneCoarseQueryQueue() const;                    // :373
        SceneCoarseQueryQueue*        GetSceneCoarseQueryQueue();                          // :374
        const SceneFineLineTestQueue* GetSceneFineLineTestQueue() const;                   // :376
        SceneFineLineTestQueue*       GetSceneFineLineTestQueue();                         // :377
        const AIModuleRequestInterface* GetAIModuleRequestInterface() const;               // :379
        AIModuleRequestInterface*       GetAIModuleRequestInterface();                     // :380 W (0x822B5608)
        const RaceCarToTrafficInterface* GetRaceCarToTrafficInterface() const;             // :382
        RaceCarToTrafficInterface*       GetRaceCarToTrafficInterface();                   // :383 W (0x822B56B0)
    private:
        SceneCoarseQueryQueue     mSceneCoarseQueryQueue;                                  // :387
        SceneFineLineTestQueue    mSceneFineLineTestQueue;                                 // :388
        AIModuleRequestInterface  mAIModuleRequestInterface;                              // :389
        RaceCarToTrafficInterface mRaceCarToTrafficInterface;                             // :390
    };

    // ============================================================================
    // InputBuffer_PrePhysics  (DWARF :404)
    // ============================================================================
    struct InputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
        typedef RaceCarEntityModuleIO::PotentialContactQueue          PotentialContactQueue;       // :89
        typedef RaceCarEntityModuleIO::SceneResultQueue               SceneResultQueue;            // :79
        typedef BrnAI::AIModuleIO::AIModuleResultInterface            AIModuleResultInterface;     // :84
        typedef RaceCarEntityModuleIO::TakedownEventQueue             TakedownEventQueue;          // :97
        typedef BrnGameState::GameStateModuleIO::ScoringOutputInterface       ScoringInterface;       // :100
        typedef BrnGameState::GameStateModuleIO::OnlineScoringOutputInterface OnlineScoringInterface; // :101
        typedef BrnTraffic::BrnTrafficIO::TrafficToRaceCarInterface_PostScene TrafficToRaceCarInterface_PostScene; // :95
        // X360 0x822EA6F0 (DWARF BrnRaceCarEntityModuleIO.cpp:153). Out of line: ARTIST keeps the body and every
        // CreateIOBuffer<InputBuffer_PrePhysics> instance calls it, so the .cpp defines it (the world unity must not see
        // the body). IOBuffer status, PotentialContact<2048>::Construct(+16), VariableEventQueue<32768,16>::Construct
        // (+163872), the AI result interface's two queue Constructs (+196656 / +202816), TakedownEvent<8>::Construct
        // (+208976), the 2736-byte scoring block zeroed, OnlineScoringOutputInterface::Clear and the two flag bytes.
        void Construct();
        const PotentialContactQueue* GetPotentialContactQueue() const;                     // :412
        void                         SetPotentialContactQueue(const PotentialContactQueue*); // :413
        // Caller: PlaceOnTrackManager::PrePhysicsUpdate, which takes the input buffer by const
        // pointer, as the console signature does.
        const SceneResultQueue* GetSceneResultQueue() const;                                // :415 R (0x822B5758, X360 line 424)
        // Caller: the scene->race-car pre-physics bridge.
        SceneResultQueue*       GetSceneResultQueue();                                    // :416 W (0x8279DB98, X360 line 425)
        const AIModuleResultInterface* GetAIModuleResultInterface() const;                // :418
        void                           SetAIModuleResultInterface(const AIModuleResultInterface*); // :419
        const TakedownEventQueue* GetTakedownEventQueue() const;                          // :421
        void                      SetTakedownEventQueue(const TakedownEventQueue*);        // :422
        const ScoringInterface* GetScoringInterface() const;                              // :424
        void                    SetScoringInterface(const ScoringInterface*);             // :425
        const OnlineScoringInterface* GetOnlineScoringInterface() const;                  // :427 R (0x822B59F8, X360 line 436)
        void                          SetOnlineScoringInterface(const OnlineScoringInterface*); // :428 W (0x8279DCF8, X360 line 437)
        const TrafficToRaceCarInterface_PostScene* GetTrafficToRaceCarInterface_PostScene() const; // :430 R (0x822B5A48, export hole)
        void                                       SetTrafficToRaceCarInterface_PostScene(const TrafficToRaceCarInterface_PostScene*); // :431
        bool GetControllerActive() const;                                                 // :433
        void SetControllerActive(bool);                                                   // :434
        bool GetInHardStopCamera() const;                                                 // :436
        void SetInHardStopCamera(bool);                                                   // :437
    private:
        PotentialContactQueue               mPotentialContactQueue;                       // :441
        SceneResultQueue                    mSceneResultQueue;                            // :442
        AIModuleResultInterface             mAIModuleResultInterface;                      // :443
        TakedownEventQueue                  mTakedownEventQueue;                          // :444
        ScoringInterface                    mScoringInterface;                            // :445
        // ⚠️ ADDRESS CORRECTED 2026-08-26 (resetpump wave): this member's accessor is
        // 0x822B59F8, not 0x822B5800. 0x822B5800 is the const GetAIModuleResultInterface
        // (it returns this+196656 == &mAIModuleResultInterface, which is exactly
        // mSceneResultQueue's end rounded up, and RCEM::ProcessResetOnTrackResultQueue calls
        // it for the reset-result ring). The .cpp corrected this on 2026-08-11 and this
        // annotation was left behind -- a stale banner is a measurement the next wave believes.
        OnlineScoringInterface              mOnlineScoringInterface;                       // :446  (0x822B59F8)
        TrafficToRaceCarInterface_PostScene mTrafficToRaceCarInterface_PostScene;         // :447  (0x822B5950)
        bool                                mbControllerActive;                           // :448
        bool                                mbInHardStopCamera;                           // :449
    };

    // ============================================================================
    // OutputBuffer_PrePhysics  (DWARF :462)
    // ============================================================================
    struct OutputBuffer_PrePhysics : public CgsModule::IOBuffer
    {
        typedef BrnPhysics::Vehicle::VehicleDriverInputInterface  VehicleDriverInputInterface;  // :73
        typedef BrnPhysics::Vehicle::VehicleEffectsInputInterface VehicleEffectsInputInterface; // :76
        typedef RaceCarEntityModuleIO::GameEventQueue             GameEventQueue;               // :99

        // X360 0x822EA7B0 -- the status byte, then
        //   VehicleInputInterface::Construct(+16)
        //   VehicleDriverInputInterface::Construct(+142192)
        //   CreateAirRamEvent<20>::Construct(+147488) / CreateSpinEvent<10>::Construct(+148784)
        //   the two counters at +147496/+148792 cleared
        //   VariableEventQueue<1536,16>::Construct + ::Clear (+149312)  [== mGameEventQueue]
        //   the 16-byte block at +149280 zeroed and the word at +149296 cleared
        //
        // ⛔ mVehicleInputInterface embeds fifteen EventQueues and every one must be
        // Constructed: without it the first ResetActiveRaceCar -> AddHandlingModel ->
        // CreateRaceCar fires "mpEvents != NULL" + "Reached Max length" and the process dies.
        // PARTIAL SLICE: the members whose committed types expose Construct run the REAL
        // call; the rest are an explicit list, not a silence.
        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mVehicleInputInterface.Construct();
            // ⭐⭐ 2026-08-10 (pre-physics bridge wave) -- ADDED, AND IT HAD BECOME MANDATORY.
            // The X360 Construct @0x822EA7B0 calls `VehicleDriverInputInterface::Construct(
            // this+142192)` as its SECOND act; the PC slice skipped it while the member was
            // unread. WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics @0x827AAEC0
            // now drains this interface's VariableEventQueue<5040,16> every frame
            // (GetFirstEvent/GetNextEvent), and that queue asserts "Not Constructed" -- and then
            // walks a NULL buffer -- if Construct never ran. Same defect class as the
            // mVehicleInputInterface line above, which cost a whole wave in 2026-08-01.
            mVehicleDriverInterface.Construct();
            // ⭐ 2026-08-06 (PhysicsModule::Update leaves wave): the air-ram/spin queues are no
            // longer sized-opaque -- VehicleEffectsInputInterface was promoted to its real DWARF
            // layout, so the real Construct (the two queue Constructs the old FLAG below already
            // attested the X360 runs here) is callable by name.
            mVehicleEffectsInterface.Construct();
            mGameEventQueue.Construct();
            mGameEventQueue.Clear();
            // The +149280 16-byte block and the +149296 word this Construct's list above names
            // ARE mPlayerResetInterface, and Clear() is exactly those two stores (rest position
            // vector + the this-frame flag byte). Mandatory now that
            // BridgeRaceCarModuleToTrafficModule_PrePhysics copies the whole interface into the
            // traffic pre-physics input buffer every frame: without it traffic reads a stale
            // reset position and a stale reset flag out of the previous tenant of this IO-stack
            // slot. [[unconstructed-buffer]]
            mPlayerResetInterface.Clear();
            // [FLAG] the two effects counters: redundant with the two queue Constructs above
            // (EventQueue::Construct clears miLength); the console emits them separately only
            // because it inlined both Constructs.
        }
        // ⚠️ THE :4xx NUMBERS BELOW ARE **PS3 DWARF** DECL LINES. The X360 bodies' baked
        // __LINE__ for the same five const accessors is +9 (479/482/485/488/491) -- do NOT use
        // the line to identify an export here, use the OFFSET IT RETURNS. Getting this wrong is
        // what put 0x8279E070 on GetGameEventQueue for months (corrected 2026-08-10; the full
        // offset table is in BrnRaceCarEntityModuleIO.cpp above the accessors).
        const OutputBuffer_PreScene::VehicleInputInterface* GetVehicleInputInterface() const; // :470 R (0x8279DFC8, +16)
        OutputBuffer_PreScene::VehicleInputInterface*       GetVehicleInputInterface();       // :471 W (0x822B5C00)
        const VehicleDriverInputInterface*  GetVehicleDriverInterface() const;             // :473 R (0x8279E070, +142192)
        VehicleDriverInputInterface*        GetVehicleDriverInterface();                   // :474
        const VehicleEffectsInputInterface* GetVehicleEffectsInterface() const;            // :476 R (0x8279E118, +147488)
        VehicleEffectsInputInterface*       GetVehicleEffectsInterface();                  // :477
        // Inline here, same disposition as the InputBuffer_PrePhysics::GetSceneResultQueue()
        // const twin above: read-lock tripwire + the member seat, the console's own accessor
        // shape. It had no out-of-line body anywhere in the tree.
        const RCEntityPlayerResetInterface* GetPlayerResetInterface() const                // :479 R (+149280)
        {
            // ARTIST 0x8279E1C0: the streamed lock assert (header line 488) keeps this body out of line.
            CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 488);
            return &mPlayerResetInterface;
        }
        RCEntityPlayerResetInterface*       GetPlayerResetInterface();                     // :480
        const GameEventQueue* GetGameEventQueue() const;                                   // :482 R (0x8279E268, +149312)
        GameEventQueue*       GetGameEventQueue();                                         // :483 W (0x822B5CA8)
    private:
        OutputBuffer_PreScene::VehicleInputInterface mVehicleInputInterface;               // :487
        VehicleDriverInputInterface  mVehicleDriverInterface;                              // :488
        VehicleEffectsInputInterface mVehicleEffectsInterface;                             // :489
        RCEntityPlayerResetInterface mPlayerResetInterface;                                // :490
        GameEventQueue               mGameEventQueue;                                      // :491
    };

    // ============================================================================
    // InputBuffer_PostPhysics  (DWARF :505)
    //   CORRECTION (1): 0x8279E310 (W,+29856) = the non-const GetSceneInputInterface()
    //                   (returns &mSceneInputInterface), NOT a non-const GetContactSpyInterface.
    //   CORRECTION (2): the DWARF declares ONLY the const GetContactSpyInterface() (:528) +
    //                   SetContactSpyInterface(:529) -- NO non-const getter overload exists.
    // ============================================================================
    struct InputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
        typedef BrnPhysics::Vehicle::VehicleOutputInterface        VehicleOutputInterface;        // :74
        typedef BrnPhysics::Vehicle::VehicleManagerOutputInterface VehicleManagerOutputInterface; // :75
        typedef BrnPhysics::Deformation::DeformationOutputInterfaceForEntityModules DeformationOutputInterfaceForEntityModules; // :87
        typedef BrnPhysics::Deformation::DeformationOutputInterface DeformationOutputInterface;   // :88
        typedef BrnPhysics::ContactSpy::ContactSpyInterface        ContactSpyInterface;           // :90
        typedef BrnAI::AIModuleIO::AIRaceCarInterface              AIRaceCarInterface;            // :82
        void Construct();                                                                  // :510
        // ⚠️ ADDRESS PIN. The six out-of-line const getters in the ARTIST image are, by the
        // offset each one returns:
        //     0x822B5F48 -> this+16      == &mVehicleOutputInterface
        //     0x822B5FF0 -> this+27680   == &mVehicleManagerOutputInterface
        //     0x822B6098 -> this+848624  == &mDeformationOutputInterfaceForEntityModules
        //     0x822B6140 -> this+868400  == &mDeformationOutputInterface
        //     0x822B61E8 -> this+879392  == &mContactSpyInterface
        //     0x822B6290 -> this+879408  == &mAIRaceCarInterface
        // Omitting 0x822B6098 or 0x822B61E8 shifts the other four. Three independent proofs:
        //   (a) +16 is the FIRST member after the 16-byte IOBuffer base, and
        //       ReadUpdatedActiveRaceCarDataFromPhysics @0x822E87B8 feeds 0x822B5F48's
        //       return value straight into VehicleOutputInterface::GetRaceCar;
        //   (b) 0x822B6098's return has muNumEntries@+0, maWheelStates@+0xF0 (stride 400),
        //       miNumSkinnedModels@+0x2CB0, miNumLocatorOutputs@+0x2D94 and
        //       mDetachedPartRenderQueue@+0x2E80 -- the DeformationOutputInterfaceFor-
        //       EntityModules layout exactly; 0x822B6140's has mpDeformationState@+0x70 and
        //       mGlassSmashOrCrackQueue@+0x1AF0 -- DeformationOutputInterface exactly;
        //   (c) the "Not locked for reading" asserts these getters fire carry THIS header's
        //       X360 __LINE__: 522 / 525 / 531 / 534 / 537 / 540 -- a perfectly regular
        //       3-line ladder with the missing rung at 528 (the const GetSceneInputInterface,
        //       which the X360 has no out-of-line body for; only its non-const twin
        //       @0x8279E310 survives). The DWARF declaration lines below are the PS3 header's
        //       and run a few lines earlier; the X360 assert lines are what pin the bodies.
        const VehicleOutputInterface* GetVehicleOutputInterface() const;                   // :513 R (0x822B5F48, +16)
        void                          SetVehicleOutputInterface(const VehicleOutputInterface*); // :514
        const VehicleManagerOutputInterface* GetVehicleManagerOutputInterface() const;     // :516 R (0x822B5FF0, +27680)
        void                                 SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface*); // :517
        const OutputBuffer_PreScene::SceneInputInterface* GetSceneInputInterface() const;  // :519 (no out-of-line body; X360 :528 rung is empty)
        OutputBuffer_PreScene::SceneInputInterface*       GetSceneInputInterface();        // :520 W (0x8279E310) [CORRECTION (1)]
        const DeformationOutputInterfaceForEntityModules* GetDeformationOutputInterfaceForEntityModules() const; // :522 R (0x822B6098, +848624)
        void SetDeformationOutputInterfaceForEntityModules(const DeformationOutputInterfaceForEntityModules*); // :523
        const DeformationOutputInterface* GetDeformationOutputInterface() const;           // :525 R (0x822B6140, +868400)
        void                              SetDeformationOutputInterface(const DeformationOutputInterface*); // :526
        const ContactSpyInterface* GetContactSpyInterface() const;                         // :528 R (0x822B61E8, +879392)
        void                       SetContactSpyInterface(const ContactSpyInterface*);     // :529 [CORRECTION (2): no non-const getter]
        const AIRaceCarInterface*  GetAIRaceCarInterface() const;                          // :531 R (0x822B6290, +879408)
        void                       SetAIRaceCarInterface(const AIRaceCarInterface*);       // :532
    private:
        VehicleOutputInterface                     mVehicleOutputInterface;               // :536
        VehicleManagerOutputInterface              mVehicleManagerOutputInterface;        // :537
        OutputBuffer_PreScene::SceneInputInterface mSceneInputInterface;                  // :538  (0x8279E310 -> +29856)
        DeformationOutputInterfaceForEntityModules mDeformationOutputInterfaceForEntityModules; // :539
        DeformationOutputInterface                 mDeformationOutputInterface;           // :540
        ContactSpyInterface                        mContactSpyInterface;                  // :541
        AIRaceCarInterface                         mAIRaceCarInterface;                   // :542
    };

    // ============================================================================
    // OutputBuffer_PostPhysics  (DWARF :555)
    // ============================================================================
    struct OutputBuffer_PostPhysics : public CgsModule::IOBuffer
    {
        typedef BrnDirector::BrnDirectorVehicleInputInterface DirectorVehicleInputInterface; // :103
        typedef BrnReplays::ReplayIO::RequestInterface ReplayRequestInterface;                // :107

        // X360 0x822EA8F8 -- IOBuffer status, then VariableEventQueue<8192,16>::Construct +
        // ::Clear on the resource-request ring at +4 (== mResourceRequestInterface.mRequestQueue),
        // InSceneUpdateInterface::Construct, NewVehicleEvent<50>::Construct, the four
        // RCEntity*OutputInterface::Clear calls, VariableEventQueue<1536,16>::Construct on the
        // game-event queue, an 11-word zero fill and VehicleInputInterface::Construct.
        // PARTIAL SLICE: only the request ring is brought up here -- it is the one this build
        // actually writes (RaceCarEntityModule::SendStreamerEvents Appends the five component
        // streamers' queues into it every frame; un-Constructed, it fires "Not Constructed"
        // once per frame).
        // GROW as the other members' types land.
        // ⭐⭐ COMPLETED 2026-08-15 (IO-buffer zero-fill removal audit) -- the four
        // RCEntity*OutputInterface::Clear calls the banner above always transcribed are now
        // actually made, in the console's order. Same defect and same reasoning as the
        // OutputBuffer_PreScene twin: they were listed and never emitted, and the removed PC
        // zero-fill was the only thing hiding it.
        void Construct()
        {
            CgsModule::IOBuffer::Construct();                    // X360 *a1 = 1
            mResourceRequestInterface.mRequestQueue.Construct();  // X360 +4
            mResourceRequestInterface.mRequestQueue.Clear();
            // The console's InSceneUpdateInterface::Construct(+8224) on mSceneInputInterface.
            // Emitted 2026-08-19 (wave Q5 round-2 integration): the body has existed since cars
            // step 1c (CgsSceneManagerIO_SceneUpdate.cpp:276, X360 0x822E6550, 25 queue
            // Constructs) and the wave-Q5 ActiveRaceCar::AddToScene now posts AddEntity /
            // AddDynamicVolume / AddVolumeInstance into THIS copy of the interface from
            // ProcessCreateVehicleEvents -- the first boot without this line died on
            // "mAddEntityQueue too small" + "mpEvents != NULL" (the never-Constructed-queue
            // IO-buffer trap, third sighting in this family).
            mSceneInputInterface.Construct();                    // X360 +8224
            // The "NewVehicleEvent<50>::Construct" leg named in the console note above. Its
            // producer is RaceCarEntityModule's new-vehicle publish, and an unconstructed
            // queue has mpEvents == NULL, which kills the process (see the
            // OutputBuffer_PrePhysics Construct note).
            mDirectorVehicleInputInterface.Construct();          // X360 +826992
            // ---- the four Clears, in the console's order (0x822EA8F8) ----
            mActiveRaceCarOutputInterface.Clear();               // X360 +827808
            mGlobalRaceCarOutputInterface.Clear();               // X360 +838288
            mReplayActiveRaceCarOutputInterface.Clear();         // X360 +840704
            mReplayGlobalRaceCarOutputInterface.Clear();         // X360 +851184
            mGameEventQueue.Construct();                         // X360 +853600 (VEQ<1536,16>)
            // The 11-word zero fill at +855152 is the replay request interface's inline Construct (its
            // eleven serialiser slots, ARTIST 0x822EA97C..0x822EA998), and +855200 is the vehicle
            // input interface (0x822EA99C). The two seats were unnamed while ReplayRequestInterface
            // was typedef'd to the resource-request ring (DWARF :107 names BrnReplays::ReplayIO::RequestInterface).
            mReplayRequestInterface.Construct();                 // X360 +855152
            mVehicleInputInterface.Construct();                  // X360 +855200
        }
        const ResourceRequestInterface* GetResourceRequestInterface() const;              // :563
        ResourceRequestInterface*       GetResourceRequestInterface();                     // :564
        const OutputBuffer_PreScene::SceneInputInterface* GetSceneInputInterface() const;  // :566
        OutputBuffer_PreScene::SceneInputInterface*       GetSceneInputInterface();        // :567 W (0x822B5D50)
        const DirectorVehicleInputInterface* GetDirectorVehicleInputInterface() const;     // :569
        DirectorVehicleInputInterface*       GetDirectorVehicleInputInterface();           // :570
        const RCEntityActiveRaceCarOutputInterface* GetActiveRaceCarOutputInterface() const;        // :572
        RCEntityActiveRaceCarOutputInterface*       GetActiveRaceCarOutputInterface();              // :573
        const RCEntityGlobalRaceCarOutputInterface* GetGlobalRaceCarOutputInterface() const;        // :575
        RCEntityGlobalRaceCarOutputInterface*       GetGlobalRaceCarOutputInterface();              // :576
        const RCEntityActiveRaceCarOutputInterface* GetReplayActiveRaceCarOutputInterface() const;  // :578 R (0x8279E678)
        RCEntityActiveRaceCarOutputInterface*       GetReplayActiveRaceCarOutputInterface();        // :579 W (0x822B6488)
        const RCEntityGlobalRaceCarOutputInterface* GetReplayGlobalRaceCarOutputInterface() const;  // :581
        RCEntityGlobalRaceCarOutputInterface*       GetReplayGlobalRaceCarOutputInterface();        // :582 W (0x822B6920)
        const GameEventQueue* GetGameEventQueue() const;                                   // :584
        GameEventQueue*       GetGameEventQueue();                                         // :585
        const ReplayRequestInterface* GetReplayRequestInterface() const;                   // :587
        ReplayRequestInterface*       GetReplayRequestInterface();                         // :588
        const OutputBuffer_PreScene::VehicleInputInterface* GetVehicleInputInterface() const; // :590 R (0x8279E9C0)
        OutputBuffer_PreScene::VehicleInputInterface*       GetVehicleInputInterface();       // :591 W (0x822B6878)
    private:
        ResourceRequestInterface             mResourceRequestInterface;                    // :595
        OutputBuffer_PreScene::SceneInputInterface mSceneInputInterface;                   // :596  (0x822B5D50 -> +147488)
        DirectorVehicleInputInterface        mDirectorVehicleInputInterface;               // :597
        RCEntityActiveRaceCarOutputInterface mActiveRaceCarOutputInterface;               // :598
        RCEntityGlobalRaceCarOutputInterface mGlobalRaceCarOutputInterface;               // :599
        RCEntityActiveRaceCarOutputInterface mReplayActiveRaceCarOutputInterface;         // :600  (0x822B6488/0x8279E678 -> +826992)
        RCEntityGlobalRaceCarOutputInterface mReplayGlobalRaceCarOutputInterface;         // :601  (0x822B6920 -> +855200)
        GameEventQueue                       mGameEventQueue;                              // :602
        ReplayRequestInterface               mReplayRequestInterface;                      // :603
        OutputBuffer_PreScene::VehicleInputInterface mVehicleInputInterface;               // :604  (0x822B6878/0x8279E9C0 -> +855152)
    };

    // ============================================================================
    // InputBuffer_GenerateDispatchLists  (DWARF :619)
    //
    // CORRECTED 2026-08-17 (coronas step 1). This block used to carry two INVENTED
    // members -- `bool mbDispatchFlagA/B` "at +8289/+8290" -- behind two getters that
    // claimed X360 0x822B6B20 / 0x822B6BD0. Both addresses are real and NEITHER is a byte
    // read; each is a 32-bit load of a trailing POINTER slot:
    //     0x822B6BBC  ori   r11, r11, 0x8184      0x822B6BC0  lwzx  r3, r28, r11
    //     0x822B6C6C  ori   r11, r11, 0x8188      0x822B6C70  lwzx  r3, r28, r11
    // i.e. this+0x8184 == mpBlobbyShadowBuffer and this+0x8188 == mpCoronaSubmissionInterface
    // -- exactly the two members whose DWARF-declared getters (:636 / :639) had NO definition
    // anywhere in this tree. The buffer's five getters are one 0xB0-apiece run over the camera
    // plus the four trailing pointer slots, and their assert line numbers step by 3 with the
    // DWARF declarations:
    //     0x822B69C8  GetCameraInput                this+0x0010   cpp line 639 (0x27F)
    //     0x822B6A70  GetDispatchFrame              this+0x8180   cpp line 642 (0x282)
    //     0x822B6B20  GetBlobbyShadowBuffer         this+0x8184   cpp line 645 (0x285)
    //     0x822B6BD0  GetCoronaSubmissionInterface  this+0x8188   cpp line 648 (0x288)
    //     0x822B6C80  GetShadowMap                  this+0x818C   cpp line 651 (0x28B)
    // The two placeholder members and their getters are DELETED (no reader existed anywhere:
    // `grep -rn "GetDispatchFlagA\|GetDispatchFlagB\|mbDispatchFlagA\|mbDispatchFlagB" src/`
    // matched only their own declaration + definition), and the two REAL getters are bodied in
    // the .cpp at those two addresses. RaceCarEntityModule::SubmitCoronasForRaceCar's call site
    // is the first consumer of GetCoronaSubmissionInterface.
    // ============================================================================
    struct InputBuffer_GenerateDispatchLists : public CgsModule::IOBuffer
    {
        // X360 0x822D3710 -- IOBuffer status, Camera::Construct(+16),
        // VariableEventQueue<32768,16>::Construct(+368) [== mSceneResultQueue] and the four
        // trailing pointer slots cleared. PARTIAL SLICE: the camera bring-up belongs to the
        // camera TU [marked deviation].
        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mCameraInput.Construct();          // ARTIST 0x822D3730 (Camera::Construct on +0x10)
            mSceneResultQueue.Construct();
            mpDispatchFrame            = 0;
            mpBlobbyShadowBuffer       = 0;
            mpCoronaSubmissionInterface = 0;
            mpShadowMap                = 0;
        }
        const BrnDirector::Camera::Camera* GetCameraInput() const;                         // :627 R (0x822B69C8)
        void          SetCameraInput(const BrnDirector::Camera::Camera*);                  // :628
        const SceneResultQueue* GetSceneResultQueue() const;                              // :630
        // Out of line: ARTIST keeps 0x827BAFE8 with the streamed write-lock assert (BrnRaceCarEntityModuleIO.cpp).
        SceneResultQueue*       GetSceneResultQueue();                                    // :631
        CgsGraphics::DispatchFrame* GetDispatchFrame() const;                             // :633
        void                        SetDispatchFrame(CgsGraphics::DispatchFrame*);        // :634
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* GetBlobbyShadowBuffer() const;     // :636
        void SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer*);       // :637
        BrnCoronaManager::BrnSubmissionInterface* GetCoronaSubmissionInterface() const;   // :639
        void SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface*);     // :640
        BrnWorld::ShadowMap* GetShadowMap() const;                                        // :642
        void                 SetShadowMap(BrnWorld::ShadowMap*);                          // :643
    private:
        BrnDirector::Camera::Camera  mCameraInput;                                        // :647
        SceneResultQueue             mSceneResultQueue;                                   // :648
        CgsGraphics::DispatchFrame*  mpDispatchFrame;                                     // :649
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* mpBlobbyShadowBuffer;              // :650
        BrnCoronaManager::BrnSubmissionInterface*      mpCoronaSubmissionInterface;       // :651
        BrnWorld::ShadowMap*         mpShadowMap;                                         // :652
    };

    // ============================================================================
    // Element accessors homed in BrnRaceCarEntityModuleOutputInterface.h (NOT here):
    //   0x8227D690 RCEntityActiveRaceCarOutputInterface::GetRaceCarState(EActiveRaceCarIndex) const
    //              (asserts + IsRaceCarActive gate; &maRaceCarStates[idx]).
    //   0x823101C0 RCEntityGlobalRaceCarOutputInterface::GetActiveCarDataElementAddress(EActiveRaceCarIndex) const
    //              (const void* into the parallel-array window; 36*idx + base + 528).
    //
    // Traffic-system event-queue template instantiations (own TUs):
    //   0x827A7AB8 CgsModule::BaseEventQueue<CreateRivalInTrafficSystemEvent>::Append(const&)  (stride 48)
    //   0x827A7BA8 CgsModule::BaseEventQueue<RemoveRivalFromTrafficSystemEvent>::Append(const&) (stride 1)
    //   0x822E3520 CgsModule::EventQueue<RemoveRivalFromTrafficSystemEvent,34>::Construct()     (capacity 34)
    // ============================================================================
}
}


namespace BrnWorld { namespace RaceCarEntityModuleIO {
// X360 0x8279CDF0 (R, :126) -- const resource-request accessor.
inline const OutputBuffer_Prepare::ResourceRequestInterface*
OutputBuffer_Prepare::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 126);
    return &mResourceRequestInterface;
}

// X360 0x822B4990 (W, :127) -- mutable resource-request accessor.
inline OutputBuffer_Prepare::ResourceRequestInterface*
OutputBuffer_Prepare::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 127);
    return &mResourceRequestInterface;
}

inline InputBuffer_PreScene::GameActionQueue*
InputBuffer_PreScene::GetGameActionQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 164);
    return &mGameActionQueue;
}

// X360 0x822B4C30 (R, :163) -- const game-action queue accessor (pairs with the mutable overload
// :164 at the identical member offset). Returns &mGameActionQueue (this+0x22C == 556).
inline const InputBuffer_PreScene::GameActionQueue*
InputBuffer_PreScene::GetGameActionQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 163);
    return &mGameActionQueue;
}

// DWARF BrnRaceCarEntityModuleIO.h -- const accessor for the per-car audio (un)load
// REPLY queue. RaceCarAudioStreamer::Update @0x822ECC00 reads it on the way in (the
// audio subsystem's "data loaded / data unloaded" answers) and writes the matching
// request queue on the OutputBuffer_PreScene below. Same member-address idiom as the
// game-action queue above.
inline const InputBuffer_PreScene::AudioCarLoadedDataQueue*
InputBuffer_PreScene::GetAudioCarLoadedDataQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 177);
    return &mAudioCarLoadedDataQueue;
}

// X360 0x8279D308 (:176 W) -- MUTABLE per-car audio (un)load REPLY queue accessor. The
// console body is the write-lock assert citing this header then `return a1 + 15456`. Its only
// caller is WorldModule::BridgeActionsToRaceCarModule (it Appends the world input's own queue
// into this one).
inline InputBuffer_PreScene::AudioCarLoadedDataQueue*
InputBuffer_PreScene::GetAudioCarLoadedDataQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 176);
    return &mAudioCarLoadedDataQueue;
}

// X360 0x822B5368 (W, DWARF :306) -- mutable per-car audio (un)load REQUEST queue accessor. The audio
// streamer appends its own per-frame queue onto this one at the end of Update.
inline RaceCarEntityModuleIO::AudioCarLoadedDataQueue*
OutputBuffer_PreScene::GetAudioCarLoadedDataQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 306);
    return &mAudioCarLoadedDataQueue;
}

// X360 0x8279D850 (R, :307) -- const per-car audio (un)load REQUEST queue
// accessor. WorldModule::BridgeRaceCarEntityInfoToOutput_PreScene reads this queue
// after RaceCarAudioStreamer has filled it for the frame.
inline const RaceCarEntityModuleIO::AudioCarLoadedDataQueue*
OutputBuffer_PreScene::GetAudioCarLoadedDataQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 307);
    return &mAudioCarLoadedDataQueue;
}

// X360 0x822B4ED0 (W, :283) -- mutable vehicle-input accessor.
inline OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PreScene::GetVehicleInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 283);
    return &mVehicleInputInterface;
}

// X360 0x822B4F78 (W, :286) -- mutable scene-input accessor.
inline OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PreScene::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 286);
    return &mSceneInputInterface;
}

// ⭐ X360 0x8279D458 (R, :285) -- the CONST scene-input accessor, the read-locked twin of
// the :286 writer above. BODIED 2026-08-19 (wave Q5 cluster F3). Its per-address JSON was an
// export-run gap, closed with a targeted headless-IDA run on a private .i64 copy
// (scratchpad/waveQ5/ida_f3/); everything below is off that dump, not inferred:
//   * `lbz r11,0(r28); extrwi r11,r11,1,27` -- bit 4 of the status byte
//     (eStatusLockedForRead) => IsBufferLockedForReading(), i.e. the CONST overload;
//   * the baked assert cites BrnRaceCarEntityModuleIO.h line 0x11D == 285, which is exactly
//     this declaration's DWARF line. The whole OutputBuffer_PreScene read ladder lands on its
//     DWARF lines with NO skew -- 282 (+16 mVehicleInputInterface) / 285 (+142192, here) /
//     288 (+960960) / 291 (+971440) / 294 (+973856) / 300 (+986752) -- so the slot is pinned
//     by two independent facts, not by position alone. (The +9 X360-vs-DWARF line skew this
//     header records applies to InputBuffer_PostPhysics and later, not here.)
//   * epilogue `addis r3,r28,2 ; addi r3,r3,0x2B70` == this + 0x22B70 == 142192, the same
//     displacement OutputBuffer_PreScene::Construct names for the
//     InSceneUpdateInterface::Construct(+142192) leg. Reproduced BY NAME as
//     &mSceneInputInterface, never as an offset.
// SOLE caller: WorldModule::BridgeEntityModulesToSceneModule_PreScene @0x827AB490 (the
// race-car leg, `bl sub_8279D458` at 0x827AB590) -- which is why nothing needed it before.
inline const OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PreScene::GetSceneInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 285);
    return &mSceneInputInterface;
}

// X360 0x8279D6F8 (R, :300) -- const race-car AI interface accessor.
inline const OutputBuffer_PreScene::RaceCarAIInterface*
OutputBuffer_PreScene::GetRaceCarAIInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 300);
    return &mRaceCarAIInterface;
}

// X360 0x822B5020 (W, :289) -- mutable active-race-car output accessor. Pairs with the
// const overload :288 (homed in BrnRaceCarEntityModuleIO_PreSceneAccessors.cpp, X360 0x8279D500).
// Returns &mActiveRaceCarOutputInterface (this+0xEAA40 == 960960).
inline RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PreScene::GetActiveRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 289);
    return &mActiveRaceCarOutputInterface;
}

// ⭐ BODIED 2026-08-01 (car-select hand-off wave) -- the three mutable siblings of the
// accessor above (DWARF :292 / :295 / :298). All three ARE in the export set, just UNNAMED;
// they were recovered together from RaceCarEntityModule::PreSceneUpdate @0x8230D928, which
// fetches all four output interfaces off its OutputBuffer_PreScene in reverse declaration
// order immediately before its UpdateOutputInterfaces call:
//     0x8230E410  bl sub_822B5218  -> replayGlobal   (this + 0xF0000 + 0x0510 == +0xF0510)
//     0x8230E41C  bl sub_822B5170  -> replayActive   (this + 0xF0000 - 0x23E0 == +0xEDC20)
//     0x8230E428  bl sub_822B50C8  -> global         (this + 0xF0000 - 0x2D50 == +0xED2B0)
//     0x8230E434  bl <0x822B5020>  -> active         (this + 0xEAA40, the accessor above)
// Each body is the identical "Not locked for writing" tripwire + `addis/addi this + member`
// pair this whole file is made of, and the four displacements land in the header's member
// DECLARATION ORDER (active < global < replayActive < replayGlobal), which is what pins the
// binding. They are four consecutive functions on a regular 0xA8 stride.
inline RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PreScene::GetGlobalRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 292);
    return &mGlobalRaceCarOutputInterface;
}

inline RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PreScene::GetReplayActiveRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 295);
    return &mReplayActiveRaceCarOutputInterface;
}

inline RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PreScene::GetReplayGlobalRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 298);
    return &mReplayGlobalRaceCarOutputInterface;
}

// X360 0x822B54B8 (R, :346) -- const PreScene traffic->racecar accessor: read-lock tripwire (line
// 0x163), then `addi r3, r28, 0xC0`. Its callers are ProcessLeapedAndStompedCars,
// ProcessPowerParking and UpdateTrafficAndRaceCarNearMisses. (This line used to cite 0x822B5410,
// which is the +8 twin, GetCrashInterface -- corrected 2026-09-24, FX-SCENEMGR item 4.)
inline const InputBuffer_PostScene::TrafficToRaceCarInterface_PreScene*
InputBuffer_PostScene::GetTrafficToRaceCarInterface_PreScene() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 355);
    return &mTrafficToRaceCarInterface_PreScene;
}

// (R, :373) -- read-lock tripwire ("Not locked for reading") then return the member seat
// (console +4). Sole consumer: WorldModule::BridgeRaceCarModuleToSceneModule_PostScene.
inline const OutputBuffer_PostScene::SceneCoarseQueryQueue*
OutputBuffer_PostScene::GetSceneCoarseQueryQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 382);
    return &mSceneCoarseQueryQueue;
}

// X360 0x822B5608 (W, :380) -- mutable AI module-request accessor.
inline OutputBuffer_PostScene::AIModuleRequestInterface*
OutputBuffer_PostScene::GetAIModuleRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 389);
    return &mAIModuleRequestInterface;
}

// X360 0x8279DA48 (R, :379) -- the const read-lock twin of the accessor above. LANDED
// 2026-08-26 (resetpump wave): WorldModule::BridgeRaceCarModuleToAIModule_PostScene @0x827AD688
// calls exactly this (`mr r3, r29 ; bl sub_8279DA48`) and hands the result to
// AIModuleIO::InputBuffer::AppendAIModuleRequestInterface. It had no body; the bridge was the
// first caller in the tree.
inline const OutputBuffer_PostScene::AIModuleRequestInterface*
OutputBuffer_PostScene::GetAIModuleRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 388);
    return &mAIModuleRequestInterface;
}

// Const race-car->traffic accessor; the post-scene traffic bridge reads through it.
inline const RaceCarToTrafficInterface*
OutputBuffer_PostScene::GetRaceCarToTrafficInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 391);
    return &mRaceCarToTrafficInterface;
}

// X360 0x822B56B0 (W, :383) -- mutable race-car->traffic accessor.
inline RaceCarToTrafficInterface*
OutputBuffer_PostScene::GetRaceCarToTrafficInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 392);
    return &mRaceCarToTrafficInterface;
}

// X360 0x822B5800 (R, :418) -- const AI-module result accessor (this + 196656 ==
// &mAIModuleResultInterface; 196656 is mSceneResultQueue's end rounded to 16). LANDED
// 2026-08-26 (resetpump wave). It was declaration-only, and its first caller is
// RaceCarEntityModule::ProcessResetOnTrackResultQueue @0x822F4580, which reaches BOTH of the
// interface's rings through it -- the reset-on-track results at +0 and the place-on-track
// requests at +0x1810 (== 0x10 + 128*48, i.e. the second member).
// This is the address that used to be cited on GetOnlineScoringInterface (corrected
// 2026-08-11); the header's member annotation still carried the stale citation until this wave.
inline const InputBuffer_PrePhysics::AIModuleResultInterface*
InputBuffer_PrePhysics::GetAIModuleResultInterface() const
{
    // X360 0x822B5800, baked line 427 (0x822B5890).
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 427);
    return &mAIModuleResultInterface;
}

// X360 0x822B5758 (R, DWARF :415 / X360 baked line 424) -- const scene-result-queue accessor (X360 tail
// `addis r3, r28, 3 ; addi r3, r3, -0x7FE0` == this + 163872 == &mSceneResultQueue; its console caller is
// PlaceOnTrackManager::PrePhysicsUpdate 0x822F6DF8, which takes the buffer by const pointer). Out of line in
// ARTIST with a streamed read-lock assert (the +9 DWARF-vs-baked line skew of this buffer, as above).
inline const InputBuffer_PrePhysics::SceneResultQueue*
InputBuffer_PrePhysics::GetSceneResultQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 424);
    return &mSceneResultQueue;
}

// X360 0x8279DB98 (W, DWARF :416 / X360 baked line 425) -- the mutable twin (the same +163872), with a streamed
// write-lock assert (0x8279DC28); the scene->race-car pre-physics bridge calls it.
inline InputBuffer_PrePhysics::SceneResultQueue*
InputBuffer_PrePhysics::GetSceneResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 425);
    return &mSceneResultQueue;
}

// X360 0x822B59F8 (R, DWARF :427 / X360 baked line 436) -- const online-scoring accessor
// (X360 tail `return this + 212048` == &mOnlineScoringInterface, the same 164-byte block
// SetOnlineScoringInterface @0x8279DCF8 memcpys into).
// ⚠️ ADDRESS CORRECTED 2026-08-11 (was 0x822B5800, which is the const
// GetAIModuleResultInterface -- line 427, returns +196656): the PS3-DWARF-line vs
// X360-baked-line skew (+9 in this buffer) had slid this buffer's read-lock run one slot.
// Bodies were always right (by-name &member); the citations were not.
inline const InputBuffer_PrePhysics::OnlineScoringInterface*
InputBuffer_PrePhysics::GetOnlineScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 436);   // 0x822B5A88
    return &mOnlineScoringInterface;
}

// X360 0x822B5C00 (W, :471) -- mutable vehicle-input accessor.
inline OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PrePhysics::GetVehicleInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 480);
    return &mVehicleInputInterface;
}

// X360 0x8279DFC8 (R) -- const vehicle-input accessor (this + 16). ⭐ NEW 2026-08-10: the READ
// end of the create-event pipe. WorldModule::BridgeEntityModulesToPhysicsModule_PrePhysics
// @0x827AAEC0 calls this, and PlaceOnTrackManager::PrePhysicsUpdate ->
// RaceCarEntityModule::ResetActiveRaceCar -> ActiveRaceCar::AddHandlingModel ->
// VehicleInputInterface::CreateRaceCar is what fills the interface it returns.
inline const OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PrePhysics::GetVehicleInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 479);
    return &mVehicleInputInterface;
}

// X360 0x8279E070 (R) -- const vehicle-driver accessor (this + 142192).
inline const OutputBuffer_PrePhysics::VehicleDriverInputInterface*
OutputBuffer_PrePhysics::GetVehicleDriverInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 482);
    return &mVehicleDriverInterface;
}

// X360 0x8279E118 (R) -- const vehicle-effects accessor (this + 147488).
inline const OutputBuffer_PrePhysics::VehicleEffectsInputInterface*
OutputBuffer_PrePhysics::GetVehicleEffectsInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 485);
    return &mVehicleEffectsInterface;
}

// X360 0x8279E268 (R, :482) -- const game-event queue accessor (this + 149312).
inline const OutputBuffer_PrePhysics::GameEventQueue*
OutputBuffer_PrePhysics::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 491);
    return &mGameEventQueue;
}

// ⭐ X360 0x822B5CA8 (W, DWARF :474 / X360 baked line 483) -- mutable vehicle-driver accessor
// (X360 tail `addis r3, r28, 2 ; addi r3, r3, 0x2B70` == this + 142192 ==
// &mVehicleDriverInterface). LANDED 2026-08-11 (player-input wave); it was declaration-only and
// RaceCarEntityModule::ProcessPlayerVehicleInput @0x82300148/0x82300704 is its caller -- both
// the per-stompee AddTargetAssist loop and the final
// AddEvent<BrnPlayerDriverControls> go through it.
//
// ⛔ ANNOTATION DEBT PAID: the "X360 0x822B5CA8 (W, :483)" line used to sit on the NON-CONST
// GetGameEventQueue() below. Same +9 skew the READ-lock block above documents in full: baked
// 483 - 9 == DWARF :474, which is this function, not :483. The returned offset settles it --
// 142192 is mVehicleDriverInterface (the offset this class's own Construct comment names),
// while mGameEventQueue is at +149312.
inline OutputBuffer_PrePhysics::VehicleDriverInputInterface*
OutputBuffer_PrePhysics::GetVehicleDriverInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 483);
    return &mVehicleDriverInterface;
}

// X360 (W, :477) -- the mutable vehicle-EFFECTS accessor, the write half of the pair whose read
// half is 0x8279E118 (+147488) above. LANDED 2026-08-29 (crash-play wave): it was
// declaration-only, and CrashPlayManager::UpdateTrafficStomp is its first caller -- the console
// inlines VehicleEffectsInputInterface::CreateAirRam there and reaches this interface's air-ram
// queue directly (`bl RaceCarEntityModuleIO::OutputBuffer @0x822F9150` then
// BaseEventQueue<CreateAirRamEvent>::AddEventSafe).
inline BrnPhysics::Vehicle::VehicleEffectsInputInterface*
OutputBuffer_PrePhysics::GetVehicleEffectsInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 486);
    return &mVehicleEffectsInterface;
}

// X360 sub_822B5DF8 (W, :480) -- the mutable player-reset accessor (write-lock bit 3; tail
// `addis r3, r28, 2 ; addi r3, r3, 0x4720` == this + 149280 == &mPlayerResetInterface).
// LANDED 2026-08-26 (resetpump wave): RaceCarEntityModule::ProcessResetOnTrackResultQueue calls
// it (`bl sub_822B5DF8` at 0x822F4718) and then stores the placed car's position and raises
// mbPlayerResetThisFrame -- i.e. SetPlayerResetPos, which the console inlines there.
inline RCEntityPlayerResetInterface*
OutputBuffer_PrePhysics::GetPlayerResetInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 489);
    return &mPlayerResetInterface;
}

// X360 sub_822B5EA0 (W, :483) -- ATTRIBUTED 2026-08-29 (crash-play wave). It was carrying
// "X360 address NOT ATTRIBUTED (W)". The address is settled by the two things that identify any
// accessor in this class: the OFFSET IT RETURNS and the assert it fires. sub_822B5EA0 ends
// `return a1 + 149312` -- mGameEventQueue, exactly this function -- behind
// `if (((*a1 >> 3) & 1) == 0)` firing "Not locked for writing" at BrnRaceCarEntityModuleIO.h:492,
// which is the write-lock bit-3 test IsBufferLockedForWriting() compiles to. It is reached as
// `bl sub_822B5EA0` from all three CrashPlayManager event posters (UpdateCarLeaping @0x822F91F8,
// UpdateNewRoad @0x822F9254/0x822F9284, SetBouncePromptNeeded @0x822F92DC), each time with
// lpOutput in r3 and the result handed straight to VariableEventQueue<1536,16>::AddEvent.
// It is NOT 0x822B5CA8 -- that address returns +142192 and belongs to GetVehicleDriverInterface
// above. The body is unchanged and was always right (by-name &member); only the citation moved.
inline OutputBuffer_PrePhysics::GameEventQueue*
OutputBuffer_PrePhysics::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 492);
    return &mGameEventQueue;
}

// X360 0x8279E310 (W, :520) -- CORRECTION (1): the NON-const GetSceneInputInterface().
// Write-lock (status>>3 &1) => mutable getter; returns &mSceneInputInterface (this+29856).
// (This is the function the byfile's line-1006 FN mislabeled as GetContactSpyInterface.)
inline OutputBuffer_PreScene::SceneInputInterface*
InputBuffer_PostPhysics::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 529);
    return &mSceneInputInterface;
}

// X360 0x822B5F48 (R, :513 / X360 h:522, +16) -- const vehicle-output accessor. This is the
// interface ReadUpdatedActiveRaceCarDataFromPhysics reads every race car's published
// RaceCarState out of.
inline const InputBuffer_PostPhysics::VehicleOutputInterface*
InputBuffer_PostPhysics::GetVehicleOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 522);
    return &mVehicleOutputInterface;
}

// X360 0x822B5FF0 (R, :516 / X360 h:525, +27680) -- const vehicle-manager-output accessor.
inline const InputBuffer_PostPhysics::VehicleManagerOutputInterface*
InputBuffer_PostPhysics::GetVehicleManagerOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 525);
    return &mVehicleManagerOutputInterface;
}

// X360 0x822B6098 (R, :522 / X360 h:531, +848624) -- const per-entity-module
// deformation-output accessor.
inline const InputBuffer_PostPhysics::DeformationOutputInterfaceForEntityModules*
InputBuffer_PostPhysics::GetDeformationOutputInterfaceForEntityModules() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 531);
    return &mDeformationOutputInterfaceForEntityModules;
}

// X360 0x822B6140 (R, :525 / X360 h:534, +868400) -- const deformation-output accessor.
inline const InputBuffer_PostPhysics::DeformationOutputInterface*
InputBuffer_PostPhysics::GetDeformationOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 534);
    return &mDeformationOutputInterface;
}

// X360 0x822B61E8 (R, :528 / X360 h:537, +879392) -- const contact-spy accessor.
// CORRECTION (2): this is the ONLY GetContactSpyInterface getter (no non-const overload).
inline const InputBuffer_PostPhysics::ContactSpyInterface*
InputBuffer_PostPhysics::GetContactSpyInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 537);
    return &mContactSpyInterface;
}

// X360 0x822B6290 (R, :531 / X360 h:540, +879408) -- const AI race-car accessor (last member).
inline const InputBuffer_PostPhysics::AIRaceCarInterface*
InputBuffer_PostPhysics::GetAIRaceCarInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 540);
    return &mAIRaceCarInterface;
}

// X360 0x8279E528 (R, :563).
inline const RaceCarEntityModuleIO::ResourceRequestInterface*
OutputBuffer_PostPhysics::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 572);
    return &mResourceRequestInterface;
}

// X360 0x822B6338 (W, :564). RaceCarEntityModule::SendStreamerEvents hands it to RaceCarStreamer::AppendGameDataRequests.
inline RaceCarEntityModuleIO::ResourceRequestInterface*
OutputBuffer_PostPhysics::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 573);
    return &mResourceRequestInterface;
}

// X360 0x8279E5D0 (R, :566): the accessor the car's whole scene registration hangs off
// (WorldModule::BridgeEntityModulesToScene_PostPhysics 0x827AB608 calls it at 0x827AB6E0).
inline const OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PostPhysics::GetSceneInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 575);
    return &mSceneInputInterface;
}

// X360 0x822B63E0 (W, :567).
inline OutputBuffer_PreScene::SceneInputInterface*
OutputBuffer_PostPhysics::GetSceneInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 576);
    return &mSceneInputInterface;
}

// X360 0x8279E678 (R, :569): the new-vehicle event interface RaceCarEntityModule publishes to the director.
inline const OutputBuffer_PostPhysics::DirectorVehicleInputInterface*
OutputBuffer_PostPhysics::GetDirectorVehicleInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 578);
    return &mDirectorVehicleInputInterface;
}

// X360 0x822B6488 (W, :570).
inline OutputBuffer_PostPhysics::DirectorVehicleInputInterface*
OutputBuffer_PostPhysics::GetDirectorVehicleInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 579);
    return &mDirectorVehicleInputInterface;
}

// X360 0x8279E720 (R, :572) / 0x822B6530 (W, :573) -- the LIVE active-race-car output accessors.
inline const RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 581);
    return &mActiveRaceCarOutputInterface;
}

inline RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetActiveRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 582);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x8279E7C8 (R, :575) / 0x822B65D8 (W, :576) -- the LIVE global-race-car output accessors.
inline const RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetGlobalRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 584);
    return &mGlobalRaceCarOutputInterface;
}

inline RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetGlobalRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 585);
    return &mGlobalRaceCarOutputInterface;
}

// X360 0x8279E870 (R, :578) / 0x822B6680 (W, :579) -- the replay copy of the active-race-car interface.
inline const RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetReplayActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 587);
    return &mReplayActiveRaceCarOutputInterface;
}

inline RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetReplayActiveRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 588);
    return &mReplayActiveRaceCarOutputInterface;
}

// X360 0x822B6728 (W, :582) -- the replay copy of the global-race-car interface. ARTIST keeps no out-of-line copy of
// the read overload (:581), so it is not defined here.
inline RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PostPhysics::GetReplayGlobalRaceCarOutputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 591);
    return &mReplayGlobalRaceCarOutputInterface;
}

// X360 0x8279E918 (R, :584) / 0x822B67D0 (W, :585) -- the game-event queue.
inline const RaceCarEntityModuleIO::GameEventQueue*
OutputBuffer_PostPhysics::GetGameEventQueue() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 593);
    return &mGameEventQueue;
}

inline RaceCarEntityModuleIO::GameEventQueue*
OutputBuffer_PostPhysics::GetGameEventQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 594);
    return &mGameEventQueue;
}

// X360 0x8279E9C0 (R, :587) / 0x822B6878 (W, :588) -- the replay request interface RaceCarEntityModule::PostPhysicsUpdate
// registers its serialiser on (the 11-slot table at +855152, between the game-event queue and the vehicle input).
inline const OutputBuffer_PostPhysics::ReplayRequestInterface*
OutputBuffer_PostPhysics::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 596);
    return &mReplayRequestInterface;
}

inline OutputBuffer_PostPhysics::ReplayRequestInterface*
OutputBuffer_PostPhysics::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 597);
    return &mReplayRequestInterface;
}

// X360 0x822B6920 (W, :591) -- mutable vehicle-input accessor (+855200). ARTIST keeps no out-of-line copy of the read
// overload (:590; the line is its :590 + 9 = 599).
inline const OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PostPhysics::GetVehicleInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 599);
    return &mVehicleInputInterface;
}

inline OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PostPhysics::GetVehicleInputInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 600);
    return &mVehicleInputInterface;
}

// X360 0x822B69C8 (R, :627) -- const camera-input accessor.
inline const BrnDirector::Camera::Camera*
InputBuffer_GenerateDispatchLists::GetCameraInput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 636);
    return &mCameraInput;
}

// X360 0x822B6B20 (R, DWARF :636) -- const blobby-shadow-buffer accessor. Returns the POINTER
// VALUE stored at this+0x8184 == mpBlobbyShadowBuffer, the member SetBlobbyShadowBuffer
// @0x8279EB18 writes:
//     0x822B6BBC  ori   r11, r11, 0x8184
//     0x822B6BC0  lwzx  r3, r28, r11
// (This body replaces the invented `GetDispatchFlagA` -- see the header banner.)
inline BrnBlobbyShadowManager::BrnBlobbyShadowBuffer*
InputBuffer_GenerateDispatchLists::GetBlobbyShadowBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 645);
    return mpBlobbyShadowBuffer;
}

// X360 0x822B6BD0 (R, DWARF :639) -- const corona-submission-interface accessor. Returns the
// POINTER VALUE stored at this+0x8188 == mpCoronaSubmissionInterface, the member
// SetCoronaSubmissionInterface @0x8279EBC8 writes (on the console seeded from the renderer's
// output buffer through GameBridgeRendererToX -> BrnWorldIO::DispatchInputBuffer; on this build
// BrnWorldModule::GenerateDispatchListsBringUp seeds it every frame beside SetShadowMap):
//     0x822B6C6C  ori   r11, r11, 0x8188
//     0x822B6C70  lwzx  r3, r28, r11
// (This body replaces the invented `GetDispatchFlagB` -- see the header banner.)
inline BrnCoronaManager::BrnSubmissionInterface*
InputBuffer_GenerateDispatchLists::GetCoronaSubmissionInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 648);
    return mpCoronaSubmissionInterface;
}

// X360 0x822B4A38 (R, :154) -- const timer-status accessor (IDA truncates the
// mangled name to "Ge"). Returns &mTimerStatusInterface (this+0x5C); member held
// BY VALUE (DWARF BrnRaceCarEntityModuleIO.h dump :53).
inline const TimerStatusInterface*
InputBuffer_PreScene::GetTimerStatusInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 154);
    return &mTimerStatusInterface;
}

// X360 0x822B4CD8 (R, :166) -- const active-payback-type accessor (IDA
// "GetActivePaybackTy"). Returns the enum value meActivePaybackType (this+0x363C).
inline BrnNetwork::EPaybackType
InputBuffer_PreScene::GetActivePaybackType() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 166);
    return meActivePaybackType;
}

// X360 0x822B4D80 (R, :169) -- const active-payback-aggressor accessor. Returns
// the enum value meActivePaybackAggressor (this+0x3640).
inline EActiveRaceCarIndex
InputBuffer_PreScene::GetActivePaybackAggressor() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 169);
    return meActivePaybackAggressor;
}

// X360 0x822B4B88 (R, :160) -- const player vehicle-controls accessor. The console body is
// exactly this shape: the read-lock assert (`(*a1 >> 4) & 1`, message "Not locked for reading",
// citing BrnRaceCarEntityModuleIO.h:160 -- which is the line the header annotates this getter
// with) and then `return a1 + 496`, i.e. &mPlayerVehicleControls at this+0x1F0. 496 == 0x1F0
// confirms the member independently of the declaration order.
//
// ⛔ IT WAS DECLARE-ONLY, and the setter right below it was not. That asymmetry is why the
// player's pad state could be written into this buffer and never read back out of it: the one
// console caller of this getter is PreSceneUpdate @0x8230D928's `memcpy(a1 + 99240, v56, 60)`,
// the store that fills RaceCarEntityModule::mPlayerVehicleControls. Only a LINK found it.
inline const BrnWorld::PlayerVehicleControls*
InputBuffer_PreScene::GetPlayerVehicleControls() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 160);
    return &mPlayerVehicleControls;
}

// X360 0x8279CFA8 (W, :161) -- copy player vehicle-controls into the buffer
// (memcpy 60 bytes; this+0x1F0). PlayerVehicleControls is a 60-byte POD.
inline void
InputBuffer_PreScene::SetPlayerVehicleControls(const BrnWorld::PlayerVehicleControls* pControls)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 161);
    mPlayerVehicleControls = *pControls;
}

// X360 0x8279D258 (W, :174) -- snapshot the replay status interface into the
// buffer (StatusInterface::operator= into mReplayStatusInterface at this+0x3644).
// Member held BY VALUE (DWARF BrnRaceCarEntityModuleIO.h dump :79).
inline void
InputBuffer_PreScene::SetReplayStatusInterface(const InputBuffer_PreScene::ReplayStatusInterface* pStatus)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 174);
    mReplayStatusInterface = *pStatus;
}

// X360 0x8279CE98 (W, :155) -- snapshot the frame's timer status into the buffer.
// The console copies FIELD-FOR-FIELD in two 6-field blocks at member+0 and member+0x18
// (v2[23]=*a2 ... v2[34]=*(a2+44), base = this+0x5C) -- i.e. CgsSystem::
// TimerStatusInterface::operator= over its two 24-byte TimerStatus sub-blocks, NOT a
// flat 48-byte memcpy (which would drag each block's trailing bool pad). Same call
// shape as the traffic twin @0x8279FAD8. Member held BY VALUE (DWARF :53).
inline void
InputBuffer_PreScene::SetTimerStatusInterface(const TimerStatusInterface* lpTimerStatusInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 155);
    mTimerStatusInterface = *lpTimerStatusInterface;
}

// X360 0x827A9790 (W, :158) -- latch the director's camera for the frame. The console
// tail is a single `BrnDirector::Camera::Camera::operator=(this + 144, src)` -- the
// committed Camera's own copy-assignment -- and +144 (0x90) is mCameraInput, the offset
// the const twin @0x822B4AE0 returns. Sole producer: BridgeInputToEntityModules
// @0x827ADF88, which passes WorldModule::GetLastCameraInput().
inline void
InputBuffer_PreScene::SetCameraInput(const BrnDirector::Camera::Camera* lpCameraInput)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 158);
    mCameraInput = *lpCameraInput;
}

// X360 0x8279D108 (W, :167) -- store the active payback type (console `v2[3471] = a2`
// == the word at this+0x363C == meActivePaybackType, the member the const getter
// @0x822B4CD8 reads).
inline void
InputBuffer_PreScene::SetActivePaybackType(BrnNetwork::EPaybackType lePaybackType)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 167);
    meActivePaybackType = lePaybackType;
}

// X360 0x8279D1B0 (W, :170) -- store the active payback aggressor (console
// `v2[3472] = a2` == this+0x3640 == meActivePaybackAggressor, read back by
// @0x822B4D80).
inline void
InputBuffer_PreScene::SetActivePaybackAggressor(EActiveRaceCarIndex leAggressor)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 170);
    meActivePaybackAggressor = leAggressor;
}

// X360 0x827ACA40 (W, :344) -- publishes the crash module's race-car crash-complete
// events into this buffer's CrashInterface. The X360 body write-asserts, INLINES
// RaceCarOutputInterface::Clear() (miLength = 0 on the first-member event queue) and
// calls the de-inlined BaseEventQueue<RaceCarCrashCompleteEvent>::Append (0x827A7D70,
// the committed instantiation) to block-copy the source's live events. CrashInterface
// (BrnWorld::CrashIO::RaceCarOutputInterface) is carried as an opaque sized slice here;
// its queue is the interface's first member, so &mCrashInterface aliases &(its queue),
// matching the X360 `addi r3, this, 8` used as both the Clear target and Append `this`.
inline void
InputBuffer_PostScene::SetCrashInterface(const CrashInterface* lpCrashInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 353);

    typedef CgsModule::EventQueue<BrnWorld::CrashIO::RaceCarCrashCompleteEvent, 10>
        RaceCarCrashCompleteEventQueue;
    RaceCarCrashCompleteEventQueue& lrDestQueue =
        *reinterpret_cast<RaceCarCrashCompleteEventQueue*>(&mCrashInterface);
    const RaceCarCrashCompleteEventQueue& lrSourceQueue =
        *reinterpret_cast<const RaceCarCrashCompleteEventQueue*>(lpCrashInterface);

    lrDestQueue.Clear();                 // inlined RaceCarOutputInterface::Clear() -> miLength = 0
    lrDestQueue.Append(lrSourceQueue);   // 0x827A7D70 BaseEventQueue<...>::Append
}

// (DWARF :343) -- the READ side of the pair above. [crash exit 2026-08-25] declared since this
// buffer landed and never defined, because until this wave NOTHING READ IT: the crash module's
// RaceCarCrashCompleteEvent ring arrived here every frame and was dropped on the floor.
// Its first consumer is RaceCarEntityModule::ProcessRaceCarCrashCompleteEvents.
// The console reaches it from that caller as `bl InputBuffer_Po` @0x822F3FFC, i.e. X360 0x822B5410:
// a read-lock tripwire (line 0x160) plus `addi r3, r28, 8` == &mCrashInterface, the exact mirror of
// SetCrashInterface's write side. (Its only caller; the +0xC0 twin at 0x822B54B8 is
// GetTrafficToRaceCarInterface_PreScene -- address pair re-read 2026-09-24, FX-SCENEMGR item 4.)
inline const InputBuffer_PostScene::CrashInterface*
InputBuffer_PostScene::GetCrashInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 352);
    return &mCrashInterface;
}

// X360 0x822B5AA0 (R, :433) -- const controller-active flag accessor (byte at +212213).
inline bool
InputBuffer_PrePhysics::GetControllerActive() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 442);
    return mbControllerActive;
}

// X360 0x822B5B50 (R, :436) -- const hard-stop-camera flag accessor (byte at +212214).
inline bool
InputBuffer_PrePhysics::GetInHardStopCamera() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 445);
    return mbInHardStopCamera;
}

// X360 0x827ACAF8 (W, :419) -- empties both of the member interface's event rings
// (mResetPosResultEventQueue, then mPlaceOnTrackRequestQueue) and Appends the source
// interface's matching rings onto them.
inline void
InputBuffer_PrePhysics::SetAIModuleResultInterface(const AIModuleResultInterface* lpAIModuleResultInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 428);
    // The interface's own member-wise copy: each ring's EventQueue::operator= (DWARF CgsEventQueue.h:194) is Clear then Append.
    mAIModuleResultInterface = *lpAIModuleResultInterface;
}

// X360 0x827A9840 (W, :413) -- drops the standing potential-contact queue (miLength = 0)
// then Appends the caller's queue onto the freshly-emptied member ring.
inline void
InputBuffer_PrePhysics::SetPotentialContactQueue(const PotentialContactQueue* lpPotentialContactQueue)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 422);
    mPotentialContactQueue = *lpPotentialContactQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194)
}

// X360 0x8279DDB0 (W, :431) -- single-byte copy of the source
// TrafficToRaceCarInterface_PostScene (a 1-byte muDUMMY payload) into the member
// (this+0x33CF4 == &mTrafficToRaceCarInterface_PostScene).
inline void
InputBuffer_PrePhysics::SetTrafficToRaceCarInterface_PostScene(const TrafficToRaceCarInterface_PostScene* lpTrafficToRaceCarInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 440);
    mTrafficToRaceCarInterface_PostScene = *lpTrafficToRaceCarInterface;
}

// X360 0x827A98F8 (W, :431) -- replace the standing takedown-event queue with the
// caller's. The console body is `*(_DWORD *)(this + 208984) = 0` (== member+8 ==
// BaseEventQueue::miLength, i.e. the inlined Clear()) followed by
// `BrnGameState::TakedownEvent_::Append(this + 208976, src)` -- the committed
// CgsModule::EventQueue<BrnGameState::TakedownEvent,8> (== BaseEventQueue<TakedownEvent>)
// instantiation's own Append merge, called here by name. (The member was a 256-byte
// opaque blob until this wave -- see the GROWN note in BrnRaceCarEntityModuleIOQueues.h;
// Appending through the blob would have overrun into mScoringInterface.)
inline void
InputBuffer_PrePhysics::SetTakedownEventQueue(const TakedownEventQueue* lpTakedownEventQueue)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 431);
    mTakedownEventQueue = *lpTakedownEventQueue;   // EventQueue::operator= (DWARF CgsEventQueue.h:194)
}

// DecFIGS declares this const accessor at BrnRaceCarEntityModuleIO.h:421.  It
// is inlined into ARTIST's RaceCarEntityModule::UpdateBoost, where the returned
// queue is immediately consumed through BaseEventQueue::GetEvent; the same
// read-lock assertion shape is emitted by the neighbouring const accessors.
inline const InputBuffer_PrePhysics::TakedownEventQueue*
InputBuffer_PrePhysics::GetTakedownEventQueue() const
{
    // X360 0x822B58A8 (R, DWARF :421 / baked line 430, 0x822B5938): ARTIST keeps an out-of-line copy as well.
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 430);
    return &mTakedownEventQueue;
}

// X360 0x8279DC40 (W, :434) -- copy the frame's scoring output block into the buffer
// (console memcpy of the 2736-byte interface into this+209312 == &mScoringInterface).
// [EVIDENCE NOTE] 0x8279DC40 is a HOLE in the .ida-exports dump. It is the middle member
// of this buffer's uniform 0xB8-stride setter run -- 0x8279DB98 (the write-lock
// GetSceneResultQueue, X360 line 425) + 0xA8, and 0x8279DC40 + 0xB8 == 0x8279DCF8
// (SetOnlineScoringInterface) -- and the 2736-byte block it must fill is exactly the gap
// the two bracketing offsets leave (212048 - 209312). Shape taken from its immediate
// sibling below, which is the same memcpy-of-a-flat-interface body.
inline void
InputBuffer_PrePhysics::SetScoringInterface(const ScoringInterface* lpScoringInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 434);
    XMemCpy(&mScoringInterface, lpScoringInterface, sizeof(mScoringInterface));   // ARTIST 0x8279DCEC (0xAB0 bytes)
}

// X360 0x8279DCF8 (W, :437) -- copy the frame's online-scoring output block into the
// buffer. Console: `addis r3,r28,3 / addi r3,r3,0x3C50` == this+0x33C50 (212048) ==
// &mOnlineScoringInterface, `li r5,0xA4` == 164 bytes == sizeof the committed
// BrnGameState::GameStateModuleIO::OnlineScoringOutputInterface.
inline void
InputBuffer_PrePhysics::SetOnlineScoringInterface(const OnlineScoringInterface* lpOnlineScoringInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 437);
    std::memcpy(&mOnlineScoringInterface, lpOnlineScoringInterface,
                sizeof(mOnlineScoringInterface));   // X360: 0xA4 (164) bytes
}

// X360 0x8279DE68 (W, :443) -- single byte store at this+212213 == mbControllerActive
// (the flag the const getter @0x822B5AA0 reads back).
inline void
InputBuffer_PrePhysics::SetControllerActive(bool lbControllerActive)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 443);
    mbControllerActive = lbControllerActive;
}

// X360 0x8279DF18 (W, :446) -- single byte store at this+212214 == mbInHardStopCamera
// (read back by @0x822B5B50). The bridge feeds it bit 0x100 of the last camera input's
// state-flag word.
inline void
InputBuffer_PrePhysics::SetInHardStopCamera(bool lbInHardStopCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 446);
    mbInHardStopCamera = lbInHardStopCamera;
}

// X360 0x8279E3B8 (W, :529) -- single-word store of the source into mContactSpyInterface
// (this+0xD6B20). ContactSpyInterface is a 4-byte type; the store is the whole copy.
inline void
InputBuffer_PostPhysics::SetContactSpyInterface(const ContactSpyInterface* lpContactSpyInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 538);
    mContactSpyInterface = *lpContactSpyInterface;
}

// X360 0x827A9A68 (W, :526) -- DeformationOutputInterface::operator= on this+0xD4030
// (mDeformationOutputInterface).
inline void
InputBuffer_PostPhysics::SetDeformationOutputInterface(const DeformationOutputInterface* lpDeformationOutputInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 535);
    mDeformationOutputInterface = *lpDeformationOutputInterface;
}

// X360 0x827ACC78 (W, :517) -- VehicleManagerOutputInterface::operator= on this+0x6C20
// (mVehicleManagerOutputInterface).
inline void
InputBuffer_PostPhysics::SetVehicleManagerOutputInterface(const VehicleManagerOutputInterface* lpVehicleManagerOutputInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 526);
    mVehicleManagerOutputInterface = *lpVehicleManagerOutputInterface;
}

// X360 0x827ACBC8 (W, :514) -- VehicleOutputInterface::operator= on this+0x10
// (mVehicleOutputInterface).
inline void
InputBuffer_PostPhysics::SetVehicleOutputInterface(const VehicleOutputInterface* lpVehicleOutputInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 523);
    mVehicleOutputInterface = *lpVehicleOutputInterface;
}

// X360 0x827A99B0 (W, :523) -- DeformationOutputInterfaceForEntityModules::operator= on
// this+0xCF3B0 (mDeformationOutputInterfaceForEntityModules). ADDED 2026-08-24 (deform-land
// wave, P1(b)) -- it was declaration-only while bridge leg 3 was parked.
inline void
InputBuffer_PostPhysics::SetDeformationOutputInterfaceForEntityModules(
        const DeformationOutputInterfaceForEntityModules* lpDeformationOutputInterfaceForEntityModules)
{
    // ARTIST 0x827A99B0 (export hole): streamed write-lock assert at header line 532.
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
        "Not locked for writing\n",
        CGS_ARTIST_FILE_RACECARIO_H, 532);
    mDeformationOutputInterfaceForEntityModules = *lpDeformationOutputInterfaceForEntityModules;
}

// X360 0x827BAFE8 (W, :631) -- write-lock; return the scene-result queue
// (this+0x170). The assert is `li r5, 0x280` (0x827BB06C) = line 640 of the header, with the
// header's own path (0x82015620).
inline SceneResultQueue*
InputBuffer_GenerateDispatchLists::GetSceneResultQueue()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 640);
    return &mSceneResultQueue;
}

// X360 0x822B6A70 (R, :633) -- const dispatch-frame accessor (returns the pointer VALUE
// stored at this+0x8180 == mpDispatchFrame).
inline CgsGraphics::DispatchFrame*
InputBuffer_GenerateDispatchLists::GetDispatchFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 642);
    return mpDispatchFrame;
}

// X360 0x822B6C80 (R, :642) -- const shadow-map accessor (returns the pointer VALUE stored
// at this+0x818C == mpShadowMap). IDA 'GetShad' truncation == GetShadowMap.
inline BrnWorld::ShadowMap*
InputBuffer_GenerateDispatchLists::GetShadowMap() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 651);
    return mpShadowMap;
}

// X360 0x8279EB18 (W, :637) -- write-lock store of the blobby-shadow buffer pointer
// (this+0x8184 == mpBlobbyShadowBuffer).
inline void
InputBuffer_GenerateDispatchLists::SetBlobbyShadowBuffer(
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBlobbyShadowBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 646);
    mpBlobbyShadowBuffer = lpBlobbyShadowBuffer;
}

// X360 0x827A9BF8 (W, :628) -- write-lock copy-assign of the camera input (this+0x10 ==
// mCameraInput) via BrnDirector::Camera::Camera::operator=.
inline void
InputBuffer_GenerateDispatchLists::SetCameraInput(const BrnDirector::Camera::Camera* lpCameraInput)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 637);
    mCameraInput = *lpCameraInput;
}

// X360 0x8279EBC8 (W, :640) -- write-lock store of the corona submission interface pointer
// (this+0x8188 == mpCoronaSubmissionInterface).
inline void
InputBuffer_GenerateDispatchLists::SetCoronaSubmissionInterface(
        BrnCoronaManager::BrnSubmissionInterface* lpCoronaSubmissionInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 649);
    mpCoronaSubmissionInterface = lpCoronaSubmissionInterface;
}

// X360 0x8279EA68 (W, :634) -- write-lock store of the dispatch frame pointer (this+0x8180
// == mpDispatchFrame; same offset GetDispatchFrame @0x822B6A70 reads).
inline void
InputBuffer_GenerateDispatchLists::SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 643);
    mpDispatchFrame = lpDispatchFrame;
}

// X360 0x8279EC78 (W, :643) -- RECOVERED FROM AN EXPORT HOLE, not from a named export.
// The four setters of this buffer are emitted as one 0xB0-byte-apiece run:
//   0x8279EA68 SetDispatchFrame            (last insn 0x8279EB14)
//   0x8279EB18 SetBlobbyShadowBuffer       (last insn 0x8279EBC4)
//   0x8279EBC8 SetCoronaSubmissionInterface(last insn 0x8279EC74)
//   0x8279EC78 <hole>                      -- next export is 0x8279ED28, exactly 0xB0 on
// so the run has a fourth member the .ida-exports set does not carry. It is SetShadowMap:
// the DWARF declares the four in exactly this order (:634, :637, :640, :643), and
// GetShadowMap @0x822B6C80 reads the very member left unwritten (this+0x818C). The body
// is the same two statements as its three neighbours.
inline void
InputBuffer_GenerateDispatchLists::SetShadowMap(BrnWorld::ShadowMap* lpShadowMap)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 652);
    mpShadowMap = lpShadowMap;
}
}}


namespace BrnWorld { namespace RaceCarEntityModuleIO {
// X360 0x822B52C0 (W, :301) -- mutable race-car AI interface accessor (IDA "G").
// Pairs with the const overload at the identical +986752 offset (homed in the
// catch-all BrnRaceCarEntityModuleIO.cpp, X360 0x8279D6F8, :300).
inline OutputBuffer_PreScene::RaceCarAIInterface*
OutputBuffer_PreScene::GetRaceCarAIInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE_RACECARIO_H, 301);
    return &mRaceCarAIInterface;
}

// X360 0x8279D7A0 (R, :303) -- const "is the producer requesting a rival update?"
// flag read (mbRequestingRivalUpdate; X360 byte read at +1004112). The matching
// setter SetRequestingRivalUpdate(bool) (:304) is a separate (inlined) TU.
inline bool
OutputBuffer_PreScene::IsRequestingRivalUpdate() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 303);
    return mbRequestingRivalUpdate;
}

// X360 0x8279D500 (R, :288) -- const active-race-car output-interface accessor of
// OutputBuffer_PreScene. Read-lock ((status>>4)&1, eStatusLockedForRead) =>
// IsBufferLockedForReading(). X360 epilogue == this + 0xEA9C0 (960960); reproduced
// by-name as &mActiveRaceCarOutputInterface. Pairs with the non-const overload (:289,
// X360 0x822B5020) at the identical member offset (in the catch-all IO.cpp).
inline const RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PreScene::GetActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_FILE_RACECARIO_H, 288);
    return &mActiveRaceCarOutputInterface;
}

// X360 0x8279D5A8 (R, :291) -- const GLOBAL race-car output-interface accessor of
// OutputBuffer_PreScene. Read-lock (`lbz status; extrwi ...,1,27` == bit 4,
// eStatusLockedForRead) => IsBufferLockedForReading(), "Not locked for reading" assert,
// then returns &mGlobalRaceCarOutputInterface by name, not by offset. Its one caller is
// BridgeRaceCarModuleToTrafficModule_PreScene @0x827A50E0 (`bl sub_8279D5A8`).
// Pairs with the non-const overload (:292) in the catch-all IO.cpp.
inline const RCEntityGlobalRaceCarOutputInterface*
OutputBuffer_PreScene::GetGlobalRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_FILE_RACECARIO_H, 291);
    return &mGlobalRaceCarOutputInterface;
}

// X360 0x8279D650 (R, :294) -- const REPLAY active-race-car output-interface accessor of
// OutputBuffer_PreScene. Same shape as the :288 accessor above, one member along.
// BODIED 2026-08-12 (prop-spawn link-closure pass): it became the last unresolved external
// in the build the moment agent B6's WorldBridgeRaceCarToPropModule.cpp was mounted -- that
// bridge is its only caller (`bl 0x8279D650`), which is why nothing needed it before.
//
// Everything about it is pinned by its own asm:
//   * read-lock tripwire -- `lbz r11,0(r28); extrwi r11,r11,1,27` is bit 4 of the status
//     byte (eStatusLockedForRead) => IsBufferLockedForReading(), i.e. CONST, not the
//     write-lock its non-const twin (sub_822B5170) uses.
//   * the baked assert cites BrnRaceCarEntityModuleIO.h line 0x126 == 294, which is exactly
//     the DWARF line of this declaration -- that is what distinguishes it from the three
//     neighbouring interface accessors, whose bodies are otherwise identical.
//   * epilogue `addis r3,r28,0xF; addi r3,r3,-0x23E0` == this + 0xEDC20 (973856), the same
//     displacement the mutable twin returns; reproduced by-name as
//     &mReplayActiveRaceCarOutputInterface, NOT as an offset.
inline const RCEntityActiveRaceCarOutputInterface*
OutputBuffer_PreScene::GetReplayActiveRaceCarOutputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 294);
    return &mReplayActiveRaceCarOutputInterface;
}

// X360 0x8279D3B0 (R, :282) -- const vehicle-input-interface accessor of
// OutputBuffer_PreScene. Read-lock ((status>>4)&1, eStatusLockedForRead) =>
// IsBufferLockedForReading(). X360 epilogue == `addi r3, r28, 0x10` (this+16);
// reproduced by-name as &mVehicleInputInterface. Pairs with the non-const overload
// (:283, X360 0x822B4ED0) at the identical member offset (in the catch-all IO.cpp).
// The DecFIGS PS3 build inlines this accessor into
// WorldModule::BridgeEntityModulesToPhysicsModule_PreScene and its baked assert cites
// BrnRaceCarEntityModuleIO.h:282 -- the same line the declaration carries here.
// SOLE caller: that bridge (X360 0x827AADB8), which merges this interface into the
// physics module input buffer's own VehicleInputInterface.
inline const OutputBuffer_PreScene::VehicleInputInterface*
OutputBuffer_PreScene::GetVehicleInputInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
        "Not locked for reading\n",
        CGS_ARTIST_FILE_RACECARIO_H, 282);
    return &mVehicleInputInterface;
}

// X360 0x822B5950 (R, DWARF :424 / X360 baked line 433) -- const scoring-output interface
// accessor of InputBuffer_PrePhysics. Read-lock ((status>>4)&1, eStatusLockedForRead) =>
// IsBufferLockedForReading(). X360 epilogue == this + 0x33180 (209312); reproduced
// by-name as &mScoringInterface. Caller: BrnWorld::PlaceOnTrackManager::PrePhysicsUpdate.
// ⚠️ ADDRESS CORRECTED 2026-08-11: this body previously cited 0x822B5758/+163872. That
// address is the CONST GetSceneResultQueue (X360 line 424, returns +163872 ==
// mSceneResultQueue) -- the PS3-DWARF-line-vs-X360-baked-line skew this header warns about
// (+9 for this buffer) had slid the whole read-lock run one slot. The body itself was and
// is correct (it returns &member by name); only the citation was wrong. Proven: 0x822B58A8
// (line 430) -> +208976 mTakedownEventQueue, 0x822B5950 (line 433) -> +209312
// mScoringInterface, 0x822B59F8 (line 436) -> +212048 mOnlineScoringInterface, 0x822B5AA0
// (line 442) -> byte 212213 mbControllerActive.
inline const InputBuffer_PrePhysics::ScoringInterface*
InputBuffer_PrePhysics::GetScoringInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE_RACECARIO_H, 433);
    return &mScoringInterface;
}
}}
