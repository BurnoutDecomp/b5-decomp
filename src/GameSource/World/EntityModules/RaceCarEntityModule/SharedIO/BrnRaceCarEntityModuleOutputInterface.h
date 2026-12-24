#pragma once

// Race-car entity-module output interface. Member names/types and the EMessageType
// enum are from the DecFIGS DWARF (BrnRaceCarEntityModuleOutputInterface.h), X360-gated.
// Originally this header held only the AudioCarDataLoadedEvent payload; it now also
// homes the five output-interface support structs (the active/global race-car output
// interfaces, the player-reset interface, BoostOutputInfo, CarsInTheRaceData) and the
// EActiveRaceCarEngineState enum. All by-value members resolve to complete in-tree types:
//   RaceCarState        -> BrnVehicleEvents.h (complete 1120-byte struct)
//   RwRGBAReal          -> rw/core/base/ostypes.h (16-byte, 4 floats)
//   CgsWorld::WorldMap2D-> CgsWorldMap2D.h
//   BrnWorld::WorldRegion -> SharedClasses/World/BrnWorldRegion.h
//   EGlobalRaceCarIndex / EActiveRaceCarIndex -> GameSource/BurnoutConstants.h
//   BrnWorld::EBoostType-> RaceCarEntityModule/Boost/BrnBoostType.h
#include "types.hpp"                                                // s8/s32/u16/u32/f32
#include "BrnCommonTypes.h"                                         // CgsID, Vector3, Vector4, EntityId
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"    // CgsModule::Event
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT (the header-inline accessors below)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // the inline accessors' ARTIST assert lines
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// The original header's __FILE__ as ARTIST bakes it into its inline accessors (0x82003360).
#ifndef BRN_RCEMOI_H_ASSERT_FILE
#define BRN_RCEMOI_H_ASSERT_FILE \
    "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#endif
#include "GameShared/GameClasses/Containers/CgsArray.h"             // Array<T,N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"          // CgsContainers::BitArray<N>
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h" // CgsResource::ResourceHandle
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"  // CgsResource::ResourcePtr<T>
#include "GameShared/GameClasses/World/CgsWorldMap2D.h"             // CgsWorld::WorldMap2D
#include "SharedClasses/World/BrnWorldRegion.h"                     // BrnWorld::WorldRegion
#include "GameSource/BurnoutConstants.h"                            // EActiveRaceCarIndex, EGlobalRaceCarIndex
#include "GameSource/GameState/BrnGameStateSharedIO.h"              // BrnGameState::GameStateModuleIO::EPlayerScoringIndex (DWARF BrnGameStateSharedIO.h:145; the inline Set/GetActiveRaceCarIndex bodies below need it complete)
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostType.h" // BrnWorld::EBoostType
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"           // BrnPhysics::Vehicle::RaceCarState (complete)
#include "rw/core/base/ostypes.h"                                   // RwRGBAReal (complete 16-byte)
// LegacySrc: BrnRaceCar.h > BrnAIModuleIO.h > BrnTrafficAIInterfaces.h > BrnTrafficVehicle.h. ARTIST runs the triangle tolerance, the traffic
// tweak constants and KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR last (0x82CD0244..0x82CD0290).
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#define KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"  // ARTIST filename 0x82003360
namespace BrnResource { struct VehicleListEntry; }
namespace BrnPhysics { namespace Deformation { struct StreamedDeformationSpec; } }

namespace BrnWorld { struct RaceCar; }

namespace BrnWorld
{
namespace RaceCarEntityModuleIO
{
    // Output event: a race car's audio data has finished (un)loading, or a (un)load
    // has been requested. The owning queue is 16-capacity; the event carries no SIMD
    // members so it takes its natural 8-byte alignment (CgsID is 64-bit).
    class AudioCarDataLoadedEvent : public CgsModule::Event
    {
    public:
        enum EMessageType : s32
        {
            E_NONE                = 0,
            E_REQUEST_LOAD_DATA   = 1,
            E_DATA_IS_LOADED      = 2,
            E_REQUEST_UNLOAD_DATA = 3,
            E_DATA_IS_UNLOADED    = 4
        };

        // DWARF :138..:142 declares the five members private behind the getters below; the readers in
        // the Sound code still touch the members (BrnSoundLogicModule.cpp), so they stay public until
        // those use GetMessageType() / GetVehicleEntry() / GetAssetID() / GetCarIndex() / GetIsPlayer().
        EMessageType                         meMessageType;
        const BrnResource::VehicleListEntry* mpVehicleListEntry;
        CgsID                                mAssetID;
        u8                                   miActiveRaceCarIndex;
        bool                                 mbIsPlayer;

        // DWARF h:110 (five arguments) and h:117 (four arguments, no vehicle entry). ARTIST has no
        // standalone copy of either: the PS3 body of VehicleStateManager::OnAssetUnloaded builds the
        // event inline; the stores follow its line table h:1646..:1650 (index, vehicle entry (0 for the short
        // form), type, asset id, is-player). DWARF lists the parameter types only; the names are
        // ours (PROVISIONAL NAME: no DWARF/PS3/SDK name found).
        void Construct(u8 liActiveRaceCarIndex, const BrnResource::VehicleListEntry* lpVehicleListEntry,
                       CgsID lAssetID, EMessageType leMessageType, bool lbIsPlayer)
        {
            miActiveRaceCarIndex = liActiveRaceCarIndex;
            mpVehicleListEntry   = lpVehicleListEntry;
            meMessageType        = leMessageType;
            mAssetID             = lAssetID;
            mbIsPlayer           = lbIsPlayer;
        }

        void Construct(u8 liActiveRaceCarIndex, CgsID lAssetID, EMessageType leMessageType, bool lbIsPlayer)
        {
            miActiveRaceCarIndex = liActiveRaceCarIndex;
            mpVehicleListEntry   = 0;
            meMessageType        = leMessageType;
            mAssetID             = lAssetID;
            mbIsPlayer           = lbIsPlayer;
        }

        // DWARF h:121 / :124 / :128 / :131 / :134.
        u8                                   GetCarIndex() const    { return miActiveRaceCarIndex; }
        EMessageType                         GetMessageType() const { return meMessageType; }
        const BrnResource::VehicleListEntry* GetVehicleEntry() const { return mpVehicleListEntry; }
        CgsID                                GetAssetID() const     { return mAssetID; }
        bool                                 GetIsPlayer() const    { return mbIsPlayer; }
    };

    // DWARF :71 -- the player car's engine running-state. Full DWARF enumerator names.
    enum EActiveRaceCarEngineState : s32
    {
        E_ACTIVE_RACE_CAR_ENGINE_STATE_OFF      = 0,
        E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING = 1,
        E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING  = 2,
        E_ACTIVE_RACE_CAR_ENGINE_STATE_STOPPING = 3,
        E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT    = 4
    };

    // DWARF :157 -- per-car boost-bar telemetry published to the HUD/audio. meBoostType
    // is BrnWorld::EBoostType (authoritative DWARF :177), NOT BrnNetwork::EBoostType.
    struct BoostOutputInfo
    {
        bool               mbIsBoosting;            // :159
        bool               mbIsInAir;               // :160
        bool               mbIsOncoming;            // :161
        bool               mbIsDrifting;            // :162
        bool               mbNearMiss;              // :163
        bool               mbIsBlueMode;            // :164
        bool               mbWasChainJustCompleted; // :165
        bool               mbHoldingBoostButton;    // :166
        bool               mbIsTailgating;          // :167
        bool               mbTrafficCheck;          // :168
        bool               mbAllowedToBoost;        // :169
        bool               mbJustLostBoostChunk;    // :170
        u32                muNumChained;            // :171
        f32                mfBoostAmount;           // :172
        f32                mfMaxBoost;              // :173
        f32                mfCurrentBoostingTime;   // :174
        bool               mbBoostIsFull;           // :175
        BrnWorld::EBoostType meBoostType;           // :177

        // :184, header-inline (ARTIST holds no symbol; AIVehicleState::Attach 0x826CAA14..0x826CAA50 inlines it). The
        // console clears the first seven flags, the tailgating and traffic-check flags, the chain count and the three
        // floats: mbHoldingBoostButton (+7), mbAllowedToBoost (+0xA), mbJustLostBoostChunk (+0xB), mbBoostIsFull (+0x1C)
        // and meBoostType (+0x20) are left as they were.
        void Construct()
        {
            mbIsBoosting = false;
            mbIsInAir = false;
            mbIsOncoming = false;
            mbIsDrifting = false;
            mbNearMiss = false;
            mbIsBlueMode = false;
            mbWasChainJustCompleted = false;
            mbIsTailgating = false;
            mbTrafficCheck = false;
            muNumChained = 0;
            mfBoostAmount = 0.0f;
            mfMaxBoost = 0.0f;
            mfCurrentBoostingTime = 0.0f;
        }
    };

    // ------------------------------------------------------------------------------------
    // The per-car flags word published into RCEntityActiveRaceCarOutputInterface::
    // maxRaceCarFlags[idx]. The ONLY producer is RaceCarEntityModule::UpdateOutputInterfaces
    // @0x822F5CF8, which builds it bit by bit (`ori r24, r24, <bit>`); the consumers are the
    // interface's own Is*() predicates.
    //
    // PROVEN: bit 0 (RaceCarEntityModule sets it on every attached slot; the out-of-line
    // IsRaceCarActive @0x82277B10 is `& 1`), bit 2 (IsRaceCarRival @0x82705690 is `>> 2 & 1`,
    // producer arm `muType == E_RACE_CAR_TYPE_AI`), bit 3 (IsRaceCarNetwork @0x82310140 is
    // `>> 3 & 1`, producer arm `muType == E_RACE_CAR_TYPE_NETWORK`).
    // PROVEN 2026-09-24 (crash parity FX-AIBUZZ): bit 1 -- IsRaceCarPlayer @0x82681DF0 (an export hole,
    // ppcdis) is `>> 1 & 1`, producer arm `muType == E_RACE_CAR_TYPE_PLAYER`; bodied in
    // BrnRCEntityActiveRaceCarOutputInterface.cpp.
    // FLAG (inferred, not proven): the remaining five names. The producer's CONDITIONS are
    // asm-attested exactly as written below; what is inferred is which declared Is*()
    // predicate reads each bit, because those predicates are header inlines with no export.
    // ------------------------------------------------------------------------------------
    enum ERaceCarOutputFlag : u32
    {
        E_RACE_CAR_OUTPUT_FLAG_IN_USE        = 0x0001, // set for every attached slot
        E_RACE_CAR_OUTPUT_FLAG_PLAYER        = 0x0002, // mpRaceCar->muType == E_RACE_CAR_TYPE_PLAYER
        E_RACE_CAR_OUTPUT_FLAG_RIVAL         = 0x0004, // mpRaceCar->muType == E_RACE_CAR_TYPE_AI
        E_RACE_CAR_OUTPUT_FLAG_NETWORK       = 0x0008, // mpRaceCar->muType == E_RACE_CAR_TYPE_NETWORK
        E_RACE_CAR_OUTPUT_FLAG_LOADED        = 0x0010, // ActiveRaceCar::IsActive()  (muState == E_STATE_ACTIVE)
        E_RACE_CAR_OUTPUT_FLAG_CONNECTING    = 0x0020, // meOnlineState == E_ONLINE_STATE_CONNECTING
        E_RACE_CAR_OUTPUT_FLAG_LOST_CONTACT  = 0x0040, // mbNotSendingNetworkUpdates
        E_RACE_CAR_OUTPUT_FLAG_DISCONNECTED  = 0x0080, // mbIsDisconnectedFromNetwork
        E_RACE_CAR_OUTPUT_FLAG_IN_SHOWTIME   = 0x0100  // mbIsInShowtime
    };

    // DWARF :189 -- minimal per-car snapshot held in the active interface's race list.
    struct CarsInTheRaceData
    {
        Vector3             mPosition;            // :191
        Vector3             mPreviousPosition;    // :192
        Vector3             mDirection;           // :193
        EActiveRaceCarIndex meActiveRaceCarIndex; // :194
        EGlobalRaceCarIndex meGlobalRaceCarIndex; // :195
        bool                mbIsPlayer;           // :196
    };

    // DWARF :208 -- the per-active-race-car output interface (the player + up to 7 rivals).
    // maRaceCarStates is the real BrnPhysics::Vehicle::RaceCarState[8] (complete 1120-byte
    // type, by value). maRaceCarMaterialColours is the real RwRGBAReal[8] (by value). All
    // GetRaceCarState is implemented in its owning .cpp (ARTIST 0x8227D690).
    struct RCEntityActiveRaceCarOutputInterface
    {
        typedef BrnPhysics::Vehicle::RaceCarState RaceCarState;   // :61

        // DWARF :415 -- public live race-car list.
        CgsContainers::Array<CarsInTheRaceData, 8u> maCarsInTheRace;             // :415

        // X360 0x826BB258 is the compiler-generated copy constructor (DWARF lists no constructor of this struct):
        // memcpy of maCarsInTheRace and maBoostOutputInfo, the per-element RaceCarState copy, then the flat arrays.
        // ARTIST emits it out of line from its one caller, HUDEffect::UpdateSlipStreaming 0x82701DD8.
        RCEntityActiveRaceCarOutputInterface() {}

        // DWARF :213, header-inline: neither ARTIST nor the PS3 build has an out-of-line copy, and
        // every ARTIST assignment site is the flat XMemCpy of the whole 0x28F0-byte object
        // (e.g. BrnTrafficIO::InputBuffer_PreScene::SetActiveRaceCarOutputInterface 0x8279FC84..90).
        void operator=(const RCEntityActiveRaceCarOutputInterface& lRhs)
        {
            XMemCpy(this, &lRhs, sizeof(RCEntityActiveRaceCarOutputInterface));
        }
        void Clear();                                                                        // :216 (own TU)
        // :220 -- header-inline (PS3 inlines it from h:769-773); ARTIST calls the COMDAT copy 0x8227D690.
        const RaceCarState* GetRaceCarState(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 790);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 791);
            CGS_ASSERT_AT(IsRaceCarActive(leActiveRaceCarIndex),
                "IsRaceCarActive( leActiveRaceCarIndex )", BRN_RCEMOI_H_ASSERT_FILE, 792);
            return &maRaceCarStates[leActiveRaceCarIndex];
        }
        const RwRGBAReal&   GetRaceCarColour(EActiveRaceCarIndex) const;                      // :224 (own TU)
        u16  GetRaceCarAISection(EActiveRaceCarIndex) const;                                 // :228 (own TU)
        // :232 -- header-inline (PS3 body h:803..806): ARTIST expands it twice in GameStateModule::ProcessTakedownEvents
        // (0x8238FD0C, 0x8238FFC4) and emits the copy 0x82310050.
        CgsID GetRivalId(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 824);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 825);
            return maRivalIds[leActiveRaceCarIndex];
        }
        EGlobalRaceCarIndex GetGlobalRaceCarIndex(EActiveRaceCarIndex) const;                // :236 (own TU)
        CgsID GetCarModelId(EActiveRaceCarIndex) const;                                      // :240 (own TU)
        // :244 -- header-inline in the original: ARTIST inlines it (20 sites carry its h:854/855
        // asserts) and emits the out-of-line copy 0x82277B10. Bit 0 of the per-car flag halfword.
        bool IsRaceCarActive(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 854);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 855);
            return (maxRaceCarFlags[leActiveRaceCarIndex] & 1) != 0;
        }
        // :248. Bit 4 (E_RACE_CAR_OUTPUT_FLAG_LOADED). No out-of-line export carries it; the
        // X360 inlines `(maxRaceCarFlags[idx] >> 4) & 1` at its readers (EffectsModule::
        // UpdateActiveRaceCars @0x8229DB30, twice). Inline here (additive, 2026-09-02).
        bool IsRaceCarLoaded(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 865);
            CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 866);
            return (maxRaceCarFlags[leActiveRaceCarIndex] & E_RACE_CAR_OUTPUT_FLAG_LOADED) != 0;
        }
        // :252 -- header-inline in the original: ARTIST's asserts name this header (lines 876 / 877) and
        // WorldModule::BridgeRaceCarModuleToWorldModule_PreScene 0x827A52B0 inlines it besides the out-of-line
        // copy 0x82705690. Bit 2 of the per-car flag halfword.
        bool IsRaceCarRival(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 876);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 877);
            return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 2) & 1) != 0;
        }
        bool IsRaceCarPlayer(EActiveRaceCarIndex) const;                                     // :256 (own TU)
        // :260 -- header-inline in the original: its asserts name this header (lines 898 / 899) and ARTIST inlines it
        // (StuntModeScoringOnline::UpdateCarLeapStunts 0x8232D5C0..0x8232D610) besides emitting the out-of-line
        // copy 0x82310140. Bit 3 of the per-car flag halfword.
        bool IsRaceCarNetwork(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 898);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 899);
            return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 3) & 1) != 0;
        }
        bool IsCarConnecting(EActiveRaceCarIndex) const;                                     // :264 (own TU)
        bool HaveWeLostContactWithThisCar(EActiveRaceCarIndex) const;                        // :268 (own TU)
        bool IsCarDisconnected(EActiveRaceCarIndex) const;                                   // :272 (own TU)
        // :276 -- header-inline: CrashModule::TickCrashes 0x827C6650..0x827C66A4 expands it with the asserts of
        // lines 938 / 939. Bit 8 of the per-car flag halfword.
        bool IsCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 938);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 939);
            return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 8) & 1) != 0;
        }
        u32  GetActiveRaceCarColourIndex(EActiveRaceCarIndex) const;                         // :280 (own TU)
        s32  GetActiveRaceCarPaintFinishIndex(EActiveRaceCarIndex) const;                    // :284 (own TU)
        // :287 -- header-inline in the original (49 inlined copies of its h:967 assert; the
        // out-of-line copy is 0x82277B90). The -1 sentinel short-circuits mbIsPlayerCarActive.
        bool IsPlayerCarActive() const
        {
            CGS_ASSERT_AT(mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 967);
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                return false;
            }
            return mbIsPlayerCarActive;
        }
        // :290 -- header-inline in the original (55 inlined copies of its h:980 assert; the
        // out-of-line copy is 0x82277BF8, `cmpwi -1` then FireAssert).
        EActiveRaceCarIndex GetPlayerActiveRaceCarIndex() const
        {
            CGS_ASSERT_AT(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                "Player car index hasn't been set", BRN_RCEMOI_H_ASSERT_FILE, 980);
            return mePlayerActiveRaceCarIndex;
        }
        CgsSceneManager::EntityId GetPlayerRaceCarEntityId() const;                                           // :293 (own TU)
        // X360 0x8259BB58 -- returns the player car's current speed (mfSpeedMPH @968 inside the
        // player's RaceCarState). Asserts the player index has been set, like GetPlayerRaceCarState.
        // Not in the committed declaration set; added additively (definition in this TU's .cpp).
        f32  GetPlayerSpeedMPH() const;
        // :296 -- HEADER INLINE (no out-of-line symbol in the image). Recovered from its
        // inlined call site at the top of BrnGameModule::BridgeWorldToDirector @0x823E3AB0:
        //   `v25 = mePlayerActiveRaceCarIndex;
        //    v25 == -1 ? 0 : *(1120*v25 + iface + 1914)`
        // 1914 - 816 (maRaceCarStates) == element +1098, which is exactly where the committed
        // RaceCarState puts mbCrashing (BrnVehicleEvents.h: mabWheelExists[4] +1094..+1097,
        // mbCrashing +1098) -- no drift on this member. Note it does NOT bounds-assert -- only the -1 sentinel is
        // tested; the "< E_ACTIVE_RACE_CAR_INDEX_COUNT" assert at that call site belongs to
        // the IsPlayerCarActive() inline that guards it.
        bool IsPlayerCarCrashing() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return false;
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mbCrashing;
        }
        // [drive-thru wave 2026-08-27] HEADER INLINE, same precedent and same shape as
        // IsPlayerCarCrashing() directly above: the image has no out-of-line symbol, and the one
        // consumer reaches the member through an inlined element adjust. Recovered from
        // DriveThruManager::Update @0x8239EEF0, which computes its "the player may use a
        // drive-thru" gate as
        //     v43 = *(a6 + 10328);                              // mePlayerActiveRaceCarIndex
        //     v45 = (v43 != -1) ? (*(1120*v43 + a6 + 1908) == 0) : 0;
        // 1908 - 816 (maRaceCarStates base) == element +1092 == RaceCarState::mi8Gear
        // (BrnVehicleEvents.h:138), read as a plain byte. Like IsPlayerCarCrashing it does NOT
        // bounds-assert -- only the -1 sentinel is tested -- so the sentinel returns 0.
        s8 GetPlayerGear() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return 0;
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mi8Gear;
        }
        bool IsPlayerCarDeforming() const;                                                   // :299 (own TU)
        bool IsThePlayerDrivableFromCrash() const;                                           // :302 (own TU)
        // :305 -- HEADER INLINE. UpdateFrameInformation @0x826B0040 expands this
        // as the same sentinel-guarded element read as IsPlayerCarCrashing above,
        // but from RaceCarState::mbIsFatalyCrashing (element +1099).
        bool IsPlayerCarFatalyCrashing() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return false;
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mbIsFatalyCrashing;
        }
        // :308 -- HEADER INLINE: ARTIST has no out-of-line copy and expands it at every caller (CrashModeScoring::Update
        // 0x823209E4..0x82320A18 `lwz 0x2858 ; cmpwi -1 ; mulli 0x460 ; lfs 0x734 ; fcmpu 0.0`, UpdateAirStunts); DWARF's
        // BrnGameStateScoringAndModesUnity compile unit lists it among the inlined bodies. Sentinel -1 gives false;
        // element +1028 (maRaceCarStates 816 + 1028 = 1844 = 0x734) is RaceCarState::mfTimeInAir.
        bool IsPlayerInAir() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                return false;
            }
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mfTimeInAir > 0.0f;
        }
        // :311 -- HEADER INLINE: the universe holds no ARTIST function of the name, and DWARF's per-file dump of
        // the interface's .cpp has no body for it (its _compile entry sits in BrnGameStateUnity.cpp). The callers
        // expand the same sentinel-guarded element read as IsPlayerInAir above (RumbleManager::Update 0x82386B3C..0x82386B54
        // `lwz 0x2858 ; cmpwi -1 ; mulli 0x460 ; lfs 0x734`), the zero on the -1 arm being the `0.0` literal 0x82001CC0.
        f32  TimePlayerInAir() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                return 0.0f;
            }
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mfTimeInAir;   // element +1028
        }
        // :314 -- HEADER INLINE, for the same two reasons (no ARTIST function of the name; no .cpp body in DWARF's
        // dump). UpdateDrivingStunts expands it: sentinel arm false, else `lbz +0x774 ; extsb ; cntlzw ; extrwi`
        // (RaceCarState::mi8Gear == 0, element +1092).
        bool IsPlayerInReverseGear() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                return false;
            }
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mi8Gear == 0;   // element +1092
        }
        // [drive-thru wave 2026-08-27] BODIED AS A HEADER INLINE. It was marked "own TU", but there
        // is no out-of-line symbol for it anywhere in the ARTIST image (no entry in
        // progress/identity.json) -- the console inlines it, so a header inline IS the faithful
        // form, not a shortcut. The expression is the no-index specialisation of the
        // IsRaceCarEngineOn pair below, whose combined form is asm-attested at
        // BridgeWorldToDirector @0x823E3AB0: for the player's own slot the `idx != player` arm
        // drops out and only the RUNNING(2) test remains. Its consumer is
        // DriveThruManager::Update @0x8239EEF0, which gates the "drive-thru discovered" HUD post on
        // the player being active AND the engine running (the console's `engine state == 2` test).
        // The sentinel test comes first and returns false, as the sibling accessors above do: the
        // inlined copies in ProgressionManager::PreWorldUpdate 0x823A5074, DriveThruManager::Update
        // 0x8239F284 and TakedownManager::Update 0x8239FCF0 materialise the bool with a `cntlzw`
        // compare in the not-sentinel arm and a plain zero in the sentinel arm.
        bool IsPlayerEngineOn() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return false;
            return mePlayerEngineState == E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING;
        }
        bool IsPlayerEngineStarting() const;                                                 // :320 (own TU)
        // :323 -- HEADER INLINE (no out-of-line symbol in the image). The PS3 line table puts the guard in the
        // accessor's own body (BrnRaceCarEntityModuleOutputInterface.h:1106 `li 4 ; lwz +0x2858 ; cmpwi -1`, :1112
        // `lwz +0x285C`), and SweetenersEffect::UpdateParams 0x826FD174..0x826FD18C expands exactly that: no assert, the
        // COUNT value (4) when no player car is set, otherwise the stored state.
        EActiveRaceCarEngineState GetPlayerEngineState() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT;
            return mePlayerEngineState;
        }
        // :327 / :331 -- HEADER INLINES (no out-of-line symbols). Recovered from the pair
        // BrnGameModule::BridgeWorldToDirector @0x823E3AB0 inlines and ORs together to fill
        // VehicleInfo::mbEngineOn:
        //   engine-on(idx)       = (idx != mePlayerActiveRaceCarIndex)
        //                       || (mePlayerActiveRaceCarIndex != -1 && engineState == RUNNING)
        //   engine-starting(idx) = (idx != mePlayerActiveRaceCarIndex)
        //                       || (mePlayerActiveRaceCarIndex != -1 && engineState == STARTING)
        // i.e. only the PLAYER's engine state is tracked here; every other slot reports "on".
        // The split of the single recovered expression into these two declared predicates is
        // the DWARF's own naming (the compared enumerators are RUNNING(2) and STARTING(1));
        // that split is INFERRED, the combined expression is asm-attested.
        bool IsRaceCarEngineOn(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            if (leActiveRaceCarIndex != mePlayerActiveRaceCarIndex)
                return true;
            return mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                   mePlayerEngineState == E_ACTIVE_RACE_CAR_ENGINE_STATE_RUNNING;
        }
        bool IsRaceCarEngineStarting(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            if (leActiveRaceCarIndex != mePlayerActiveRaceCarIndex)
                return true;
            return mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                   mePlayerEngineState == E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING;
        }
        // :337 -- HEADER INLINE (DWARF's BrnGameStateScoringAndModesUnity compile unit lists it among the inlined bodies;
        // the PS3 line table puts its body at this header's :1129..:1137). CrashModeScoring::Update 0x823209A0..0x823209BC
        // expands it twice (the two reads of the record are two calls of GetBoostOutputInfoN, `lwz r4, 0x2858(r30)` the
        // player index straight from the member, no index assert of its own).
        const BoostOutputInfo& GetBoostOutputInfo() const
        {
            return *GetBoostOutputInfoN(mePlayerActiveRaceCarIndex);
        }
        void SetBoostOutputInfoN(EActiveRaceCarIndex, const BoostOutputInfo&);               // :342 (own TU)
        // :346 -- HEADER INLINE (no out-of-line symbol). BridgeWorldToDirector's inlined copy
        // carries this header's OWN assert lines (:1157 / :1158) and then indexes
        // `36*idx + this + 528` -- the 36-byte BoostOutputInfo stride at maBoostOutputInfo.
        const BoostOutputInfo* GetBoostOutputInfoN(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
                "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1157);
            CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1158);
            return &maBoostOutputInfo[leActiveRaceCarIndex];
        }
        // ⚠️ PARAMETER ORDER (asm-attested, 2026-08-01): the console passes
        //   r9 = luFlags, r10 = lu16AISection, stack+0x54 = luColourIndex,
        //   stack+0x5C = liPaintFinishIndex
        // (X360 0x822CC080: `sthx r25(r9)` -> maxRaceCarFlags[idx] @2*(idx+0x13C0);
        //  `sthx r24(r10)` -> mau16ActiveRaceCarAISections[idx] @2*(idx+0x1378);
        //  `stwx arg_54` -> mauActiveRaceCarColourIndex[idx] @4*(idx+0x9AC);
        //  `stwx arg_5C` -> maiActiveRaceCarPaintFinishIndex[idx] @4*(idx+0x9B4)).
        // The u32 pair FLAGS/COLOUR-INDEX used to be transcribed the other way round here;
        // it was latent because the function had no caller. Corrected -- see the .cpp.
        void SetRaceCarState(EActiveRaceCarIndex, EGlobalRaceCarIndex, CgsID, CgsID,
                             const RaceCarState*, u32 /*luFlags*/, u16, u32 /*luColourIndex*/,
                             s32, Vector4, Vector3, bool, bool);                             // :362 (own TU)
        void SetPlayerActiveRaceCarData(EActiveRaceCarIndex, EActiveRaceCarEngineState);     // :367 (own TU)
        // :370 / :374 -- HEADER INLINES, not own-TU functions (crash parity FX-RCEM4 2026-09-24,
        // reviewer C): the image has no out-of-line symbol for either, same as SetPlayerWrecked
        // below. The setter's one caller, RaceCarEntityModule::UpdateStreaming @0x822FEFE0, is a bare
        // `stb r24, 0x2861(r3)` (0x822FF210) on GetActiveRaceCarOutputInterface(); the getter's one
        // reader, HUDMessageLogic::GenerateLeaderMessages @0x82394110, a bare `lbz r11, 0x2861(r28)`
        // (0x8239419C) gating the race-leader HUD messages. The DWARF spells the getter
        // GetAllActiveCarsRead [sic].
        bool GetAllActiveCarsRead() const { return mbAllActiveCarsReady; }                  // @+0x2861
        void SetAllActiveCarsReady(bool lbAllReady) { mbAllActiveCarsReady = lbAllReady; }  // @+0x2861
        CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>
             GetDeformationModelResourcePtr(EActiveRaceCarIndex) const;                      // :378 (own TU)
        void SetDeformationModelResourcePtr(EActiveRaceCarIndex,
             const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>&); // :383 (own TU)
        // :386 -- HEADER INLINE, not an own-TU function (the SetPlayerWrecked precedent 14 lines
        // down, same header, same reason): the image has NO out-of-line GetWorldMap2D symbol at
        // all -- the compiler folded every read into a bare adjust. Two independent folds, both
        // dumped 2026-08-26, land on the SAME byte and pin the member:
        //   GameStateModule::ProcessGameEvents @0x823A3700  addis r3, this, 4 / addi r3, r3, -0x3F70
        //   ModeManager::SetupCheckpointDistricts @0x82329740  the identical pair
        // == GameStateModule + 245904 (0x3C090), handed straight to CgsWorld::WorldMap2D::GetValue
        // as `this` (0x823A3718 / 0x82329830). GameStateModule embeds mLastActiveRaceCarInterface
        // at +235488 spanning 10480 bytes (BrnGameStateModule.h / .cpp:1085), so 245904 is
        // interface+10416 == 0x28B0 -- and mbPlayerWrecked below is pinned at interface+0x28E0 by
        // its own console store, exactly 48 bytes later, which is sizeof(WorldMap2D) rounded to
        // its Vector2 alignment (40 -> 48). mWorldMap2D is the member immediately before it, so
        // the fold is &mWorldMap2D and nothing else.
        // (Landed for GameStateModule::GetDistrictMap; it also un-blocks
        // BrnChallengeManager_wC_04.cpp:178, the only other caller in the tree.)
        const CgsWorld::WorldMap2D* GetWorldMap2D() const { return &mWorldMap2D; }
        void SetWorldMap2D(const CgsWorld::WorldMap2D*);                                     // :390 (own TU)
        const RaceCarState* GetPlayerRaceCarState() const;                                   // :393 (own TU)
        Vector3 GetPlayerPosition() const;                                                   // :396 (own TU)
        Vector3 GetPlayerDirection() const;                                                  // :399 (own TU)
        Vector3 GetPlayerLinearVelocity() const;                                             // :402 (own TU)
        // :405, header-inline (no ARTIST copy; BridgeWorldVehicleDataToGui 0x823E5900 loads +0x28E1).
        bool GetCanDriveAwayFromCrash() const { return mbCanDriveAwayFromCrash; }
        void ClearCarsInRace();                                                              // :408 (own TU)
        void AddCarToRace(BrnWorld::RaceCar*, EGlobalRaceCarIndex);                           // :413 (own TU)
        void SetActiveRaceCarIndex(BrnGameState::GameStateModuleIO::EPlayerScoringIndex, EActiveRaceCarIndex); // :420 (inline, defined below)
        EActiveRaceCarIndex GetActiveRaceCarIndex(BrnGameState::GameStateModuleIO::EPlayerScoringIndex) const; // :424 (inline, defined below)
        // :428 -- HEADER INLINE, not an own-TU function: the image has no out-of-line
        // SetPlayerWrecked symbol at all, and its only caller (RaceCarEntityModule::
        // UpdateOutputInterfaces @0x822F5CF8) reaches the member with a bare `stb r11, 0x28E0`.
        // (The batch annotation on the block above marked every declaration "own TU"; this one
        // is a plain store and is bodied where the DWARF declares it.)
        void SetPlayerWrecked(bool lbWrecked) { mbPlayerWrecked = lbWrecked; }   // @+0x28E0
        // :431, header-inline (no ARTIST copy; StuntModeScoring::UpdateStunts 0x8233899C and
        // WorldModule::BridgeRaceCarModuleToPropModule_PreScene 0x827A5510 load +0x28E0 in place).
        bool IsPlayerWrecked() const { return mbPlayerWrecked; }
        Vector3 GetCurrentInAirRotations(EActiveRaceCarIndex) const;                         // :435 (own TU)
        bool HasCrashedIntoWater(EActiveRaceCarIndex) const;                                 // :440 (own TU)

        // X360-only NON-const per-index element getter (X360 0x8227D690). DISTINCT from the
        // const GetRaceCarState(:220); routed to this header's .cpp. Returns &maRaceCarStates[idx].

    private:
        BoostOutputInfo           maBoostOutputInfo[8];                  // :443
        RaceCarState              maRaceCarStates[8];                    // :444 (by value; base +816, stride 1120)
        CgsID                     maRivalIds[8];                         // :445
        CgsID                     maCarModelIds[8];                      // :446
        u32                       mauActiveRaceCarColourIndex[8];        // :447
        s32                       maiActiveRaceCarPaintFinishIndex[8];   // :448
        u16                       mau16ActiveRaceCarAISections[8];       // :449
        RwRGBAReal                maRaceCarMaterialColours[8];           // :450 (by value)
        u16                       maxRaceCarFlags[8];                    // :451
        Vector3                   maCurrentInAirRotations[8];            // :452
        bool                      mbHasCrashedIntoWater[8];              // :453
        EGlobalRaceCarIndex       maGlobalRaceCarIndices[8];             // :454
        EActiveRaceCarIndex       maeActiveRaceCarIndex[8];              // :455
        EActiveRaceCarIndex       mePlayerActiveRaceCarIndex;            // :456
        EActiveRaceCarEngineState mePlayerEngineState;                   // :457
        bool                      mbIsPlayerCarActive;                   // :458
        bool                      mbAllActiveCarsReady;                  // :459
        CgsResource::ResourceHandle maDeformationModelResourceHandles[8];// :460
        CgsWorld::WorldMap2D      mWorldMap2D;                           // :461 (by value)
        bool                      mbPlayerWrecked;                       // :462
        bool                      mbCanDriveAwayFromCrash;               // :463
    };

    // DWARF :476 -- the global race-car output interface: a STRUCT OF PARALLEL 35-ELEMENT
    // ARRAYS (the player + up to 34 rivals/traffic racers). Member accessors are declared-only
    // (own TUs); only GetActiveCarDataElementAddress is routed to this header's .cpp (0x823101C0).
    struct RCEntityGlobalRaceCarOutputInterface
    {
        // DWARF :483, header-inline: no out-of-line copy in ARTIST or the PS3 build; every ARTIST
        // assignment site is the flat XMemCpy of the whole 0x970-byte object (e.g.
        // BrnTrafficIO::InputBuffer_PreScene::SetGlobalRaceCarOutputInterface 0x8279FCA0).
        void operator=(const RCEntityGlobalRaceCarOutputInterface& lRhs)
        {
            XMemCpy(this, &lRhs, sizeof(RCEntityGlobalRaceCarOutputInterface));
        }
        void Clear();                                                   // :486 (own TU)
        void SetPlayerGlobalRaceCarIndex(EGlobalRaceCarIndex);          // :490 (own TU)
        void SetRaceCarData(Vector3, Vector3, BrnWorld::WorldRegion, CgsID, CgsID, f32, u16,
                            EGlobalRaceCarIndex, s8, EActiveRaceCarIndex,
                            bool, bool, bool, bool, bool, bool);        // :509 (own TU)
        EGlobalRaceCarIndex GetPlayerGlobalRaceCarIndex() const;        // :512 (body below, h:1444)
        Vector3 GetRaceCarPosition(EGlobalRaceCarIndex) const;          // :516 (own TU)
        Vector3 GetRaceCarAt(EGlobalRaceCarIndex) const;                // :520 (own TU)
        BrnWorld::WorldRegion GetWorldRegion(EGlobalRaceCarIndex) const;// :524 (own TU)
        CgsID GetRivalId(EGlobalRaceCarIndex) const;                    // :528 (own TU)
        CgsID GetCarModelId(EGlobalRaceCarIndex) const;                 // :532 (own TU)
        f32  GetRaceCarSpeed(EGlobalRaceCarIndex) const;                // :536 (own TU)
        EActiveRaceCarIndex GetActiveRaceCarIndex(EGlobalRaceCarIndex) const; // :540 (own TU)
        EGlobalRaceCarIndex GetGlobalRaceCarIndex(EActiveRaceCarIndex) const; // :544 (own TU)
        s16  GetAISectionIndex(EGlobalRaceCarIndex) const;              // :548 (own TU)
        bool IsPlayer(EGlobalRaceCarIndex) const;                       // :552 (own TU)
        bool IsRivalAI(EGlobalRaceCarIndex) const;                      // :556 (own TU)
        s8   GetRivalIndex(EGlobalRaceCarIndex) const;                  // :560 (own TU)
        bool IsNetwork(EGlobalRaceCarIndex) const;                      // :564 (own TU)
        bool IsInCurrentMode(EGlobalRaceCarIndex) const;                // :568 (own TU)
        bool IsDispersing(EGlobalRaceCarIndex) const;                   // :572 (own TU)
        bool IsInRange(EGlobalRaceCarIndex) const;                      // :576 (own TU)
        CgsContainers::BitArray<35u> GetGlobalRaceCarBitArray() const;  // :579 (own TU)

        // X360-only element-address accessor (X360 0x823101C0); routed to this header's .cpp.
        const void* GetActiveCarDataElementAddress(EActiveRaceCarIndex) const;

    private:
        Vector3               maRaceCarPositions[35];     // :583
        Vector3               maRaceCarAts[35];           // :584
        BrnWorld::WorldRegion maRaceCarWorldRegions[35];  // :585
        CgsID                 maRivalIds[35];             // :586
        CgsID                 maCarModelIds[35];          // :587
        f32                   mafRaceCarSpeeds[35];       // :589
        EActiveRaceCarIndex   maeActiveRaceCarIndices[35];// :590
        s8                    maiRivalIndices[35];        // :591
        u16                   mauAISectionIndices[35];    // :592
        CgsContainers::BitArray<35u> mGlobalRaceCarIndices;   // :593
        CgsContainers::BitArray<35u> mIsPlayerFlags;         // :594
        CgsContainers::BitArray<35u> mIsRivalAIFlags;        // :595
        CgsContainers::BitArray<35u> mIsNetworkFlags;        // :596
        CgsContainers::BitArray<35u> mIsInCurrentModeFlags;  // :597
        CgsContainers::BitArray<35u> mIsDispersingFlags;     // :598
        CgsContainers::BitArray<35u> mIsInRangeFlags;        // :599
        EGlobalRaceCarIndex   mePlayerGlobalRaceCarIndex; // :600
    };

    // DWARF :612 -- the player-reset interface (rest position + this-frame reset flag).
    struct RCEntityPlayerResetInterface
    {
        // The four accessors are header-inline on the console (no X360 symbol, no ledger row);
        // every reconstructed caller so far had them inlined. Clear() is the form
        // BrnTrafficIO::InputBuffer_PrePhysics::Construct @0x827615F8 inlines at 0x8276163C..
        // 0x82761658 (`vspltisw v0,0 ; stvx128 v0 -> mRestPos ; stb 0 -> mbPlayerResetThisFrame`),
        // landed 2026-08-19 (wave Q5 round-3 integration). The other three stay declaration-only
        // until a caller needs them.
        void Clear()                                        // :615
        {
            // One splatted zero (vspltisw + stvx128, ARTIST 0x822EA81C/0x822EA828 and
            // 0x8276163C..0x82761658), not four float stores.
            mRestPos.SetZero();
            mbPlayerResetThisFrame = false;
        }
        // :619 -- BODIED 2026-08-26 (resetpump wave). The console has no out-of-line symbol
        // for it either; RCEM::ProcessResetOnTrackResultQueue inlines exactly this pair at
        // 0x822F471C/0x822F4720 (`stvx128 v127, r0, r3` then `stb 1, 0x10(r3)`) right after
        // fetching this interface off the pre-physics output buffer. Both stores, not just the
        // position: the flag IS the signal, and writing the vector alone would leave the
        // consumer reading last frame's answer.
        void SetPlayerResetPos(Vector3 lPos)                // :619
        {
            mRestPos               = lPos;
            mbPlayerResetThisFrame = true;
        }
        bool PlayerHasRestThisFrame() const;                // :622
        Vector3 GetPlayerResetPos() const;                  // :625

    private:
        Vector3 mRestPos;                                   // :629
        bool    mbPlayerResetThisFrame;                     // :630
    };

    // DWARF :512, body in this header (its tripwire bakes h:1444; no ARTIST or PS3 out-of-line copy:
    // every caller inlines it, e.g. BrnWorldIO::UpdateOutputBuffer::GetPlayerGlobalRaceCarIndex 0x823B6EF8).
    inline EGlobalRaceCarIndex RCEntityGlobalRaceCarOutputInterface::GetPlayerGlobalRaceCarIndex() const
    {
        CGS_ASSERT_AT(mePlayerGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID,
            "Player car index hasn't been set", BRN_RCEMOI_H_ASSERT_FILE, 1444);
        return mePlayerGlobalRaceCarIndex;   // @+0x968
    }

    // DWARF :540, body in this header (asserts baked at h:1512 / :1513). ARTIST inlines it into
    // RaceCarEntityModule::UpdateActiveToAICarLookup 0x822BD480 (asserts at 0x822BD508 / 0x822BD528) and
    // keeps one out-of-line copy for the callers that decline to (0x821F46C8, 120 B).
    inline EActiveRaceCarIndex RCEntityGlobalRaceCarOutputInterface::GetActiveRaceCarIndex(
            EGlobalRaceCarIndex leGlobalRaceCarIndex) const
    {
        CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0",
                      BRN_RCEMOI_H_ASSERT_FILE, 1512);
        CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT",
                      BRN_RCEMOI_H_ASSERT_FILE, 1513);
        return maeActiveRaceCarIndices[leGlobalRaceCarIndex];
    }

    // DWARF :420, body in this header (asserts baked at h:769 / :771). ARTIST keeps no out-of-line copy:
    // RCEntityActiveRaceCarOutputInterface::Clear 0x8227D550 inlines it with the constant slot value (the
    // :771 value assert folds away there) and RaceCarEntityModule::CopyActiveRaceCarToPlayerScoringMappingToOutput
    // 0x822A3918 inlines both asserts (0x822A398C..0x822A39DC, `li r5,0x301` / `0x303`); both name the
    // header by file string 0x82003360 and the messages at 0x8200FA90 / 0x8200FA20.
    inline void RCEntityActiveRaceCarOutputInterface::SetActiveRaceCarIndex(
            BrnGameState::GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex,
            EActiveRaceCarIndex leActiveRaceCarIndex)
    {
        CGS_ASSERT_AT((lePlayerScoringIndex >= BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0)
                          && (lePlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                      "(lePlayerScoringIndex>=BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (lePlayerScoringIndex<BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT)",
                      BRN_RCEMOI_H_ASSERT_FILE, 769);
        CGS_ASSERT_AT((leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID)
                          && (leActiveRaceCarIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex<=E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      BRN_RCEMOI_H_ASSERT_FILE, 771);
        maeActiveRaceCarIndex[lePlayerScoringIndex] = leActiveRaceCarIndex;
    }

    // DWARF :424, body in this header (one compound assert at h:781, message 0x8200FA90). ARTIST inlines it
    // into ModeManager::PostWorldUpdate (0x8234AAE8..0x8234AB10, `li r5,0x30d`) and keeps no out-of-line copy.
    inline EActiveRaceCarIndex RCEntityActiveRaceCarOutputInterface::GetActiveRaceCarIndex(
            BrnGameState::GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex) const
    {
        CGS_ASSERT_AT((lePlayerScoringIndex >= BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0)
                          && (lePlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                      "(lePlayerScoringIndex>=BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (lePlayerScoringIndex<BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT)",
                      BRN_RCEMOI_H_ASSERT_FILE, 781);
        return maeActiveRaceCarIndex[lePlayerScoringIndex];
    }
}
}
