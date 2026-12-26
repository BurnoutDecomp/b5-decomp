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
#include "GameSource/World/EntityModules/RaceCarEntityModule/BrnRaceCar.h" // BrnWorld::RaceCar (AddCarToRace)
#include "GameSource/GameState/BrnGameStateSharedIO.h"              // BrnGameState::GameStateModuleIO::EPlayerScoringIndex (DWARF BrnGameStateSharedIO.h:145; the inline Set/GetActiveRaceCarIndex bodies below need it complete)
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostType.h" // BrnWorld::EBoostType
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"           // BrnPhysics::Vehicle::RaceCarState (complete)
#include "rw/core/base/ostypes.h"                                   // RwRGBAReal (complete 16-byte)
// BrnRaceCar.h > BrnAIModuleIO.h > BrnTrafficAIInterfaces.h > BrnTrafficVehicle.h. ARTIST runs the triangle tolerance, the traffic tweak
// constants and KF_VEHICLE_UPDATE_MATRIX_OLD_UP_FACTOR last (0x82CD0244..0x82CD0290).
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
        const RaceCarState* GetRaceCarState(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        const RwRGBAReal&   GetRaceCarColour(EActiveRaceCarIndex) const;                      // :224 (own TU)
        u16  GetRaceCarAISection(EActiveRaceCarIndex) const;                                 // :228 (own TU)
        // :232 -- header-inline (PS3 body h:803..806): ARTIST expands it twice in GameStateModule::ProcessTakedownEvents
        // (0x8238FD0C, 0x8238FFC4) and emits the copy 0x82310050.
        CgsID GetRivalId(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        EGlobalRaceCarIndex GetGlobalRaceCarIndex(EActiveRaceCarIndex) const;                // :236 (own TU)
        CgsID GetCarModelId(EActiveRaceCarIndex) const;                                      // :240 (own TU)
        // :244 -- header-inline in the original: ARTIST inlines it (20 sites carry its h:854/855
        // asserts) and emits the out-of-line copy 0x82277B10. Bit 0 of the per-car flag halfword.
        bool IsRaceCarActive(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        // :248. Bit 4 (E_RACE_CAR_OUTPUT_FLAG_LOADED). No out-of-line export carries it; the
        // X360 inlines `(maxRaceCarFlags[idx] >> 4) & 1` at its readers (EffectsModule::
        // UpdateActiveRaceCars @0x8229DB30, twice). Inline here (additive, 2026-09-02).
        bool IsRaceCarLoaded(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        // :252 -- header-inline in the original: ARTIST's asserts name this header (lines 876 / 877) and
        // WorldModule::BridgeRaceCarModuleToWorldModule_PreScene 0x827A52B0 inlines it besides the out-of-line
        // copy 0x82705690. Bit 2 of the per-car flag halfword.
        bool IsRaceCarRival(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        bool IsRaceCarPlayer(EActiveRaceCarIndex) const;                                     // :256 (own TU)
        // :260 -- header-inline in the original: its asserts name this header (lines 898 / 899) and ARTIST inlines it
        // (StuntModeScoringOnline::UpdateCarLeapStunts 0x8232D5C0..0x8232D610) besides emitting the out-of-line
        // copy 0x82310140. Bit 3 of the per-car flag halfword.
        bool IsRaceCarNetwork(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        bool IsCarConnecting(EActiveRaceCarIndex) const;                                     // :264 (own TU)
        bool HaveWeLostContactWithThisCar(EActiveRaceCarIndex) const;                        // :268 (own TU)
        bool IsCarDisconnected(EActiveRaceCarIndex) const;                                   // :272 (own TU)
        // :276 -- header-inline: CrashModule::TickCrashes 0x827C6650..0x827C66A4 expands it with the asserts of
        // lines 938 / 939. Bit 8 of the per-car flag halfword.
        bool IsCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const;
        u32  GetActiveRaceCarColourIndex(EActiveRaceCarIndex) const;                         // :280 (own TU)
        s32  GetActiveRaceCarPaintFinishIndex(EActiveRaceCarIndex) const;                    // :284 (own TU)
        // :287 -- header-inline in the original (49 inlined copies of its h:967 assert; the
        // out-of-line copy is 0x82277B90). The -1 sentinel short-circuits mbIsPlayerCarActive.
        bool IsPlayerCarActive() const;
        // :290 -- header-inline in the original (55 inlined copies of its h:980 assert; the
        // out-of-line copy is 0x82277BF8, `cmpwi -1` then FireAssert).
        EActiveRaceCarIndex GetPlayerActiveRaceCarIndex() const;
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
        // DWARF :302 (body h:984..), inlined in ARTIST: BridgeWorldVehicleDataToGui 0x823E58CC..0x823E58E8.
        bool IsThePlayerDrivableFromCrash() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return false;
            return maRaceCarStates[mePlayerActiveRaceCarIndex].mbFullyDrivableFromCrash;
        }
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
        // :320 -- header-inline like IsPlayerEngineOn (ARTIST 0x823E48E8..0x823E4908, inside IsRaceCarEngineStarting).
        bool IsPlayerEngineStarting() const
        {
            if (mePlayerActiveRaceCarIndex == E_ACTIVE_RACE_CAR_INDEX_INVALID)
                return false;
            return mePlayerEngineState == E_ACTIVE_RACE_CAR_ENGINE_STATE_STARTING;
        }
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
            if (leActiveRaceCarIndex == mePlayerActiveRaceCarIndex)
                return IsPlayerEngineOn();   // ARTIST UpdateActiveRaceCars 0x8229E0CC..0x8229E100
            return true;
        }
        bool IsRaceCarEngineStarting(EActiveRaceCarIndex leActiveRaceCarIndex) const
        {
            if (leActiveRaceCarIndex == mePlayerActiveRaceCarIndex)
                return IsPlayerEngineStarting();
            return true;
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
        const BoostOutputInfo* GetBoostOutputInfoN(EActiveRaceCarIndex leActiveRaceCarIndex) const;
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

// ============================================================================
// X360 0x822B3F88 -- AddCarToRace. The build read the source RaceCar's position,
// previous position and (for the player type) velocity, plus its active-race-car
// index and type, packed them into a CarsInTheRaceData and appended it to
// maCarsInTheRace.
//
// ============================================================================
inline void RCEntityActiveRaceCarOutputInterface::AddCarToRace(BrnWorld::RaceCar* lpRaceCar,
                                                       EGlobalRaceCarIndex leGlobalRaceCarIndex)
{
    CarsInTheRaceData lCachedCar;
    lCachedCar.mPosition = lpRaceCar->GetPosition();
    lCachedCar.meActiveRaceCarIndex = lpRaceCar->GetActiveRaceCarIndex();
    CGS_ASSERT_AT((lCachedCar.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
               (lCachedCar.meActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT),
               "( lCachedCar.meActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && "
               "(lCachedCar.meActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 706);
    lCachedCar.meGlobalRaceCarIndex = leGlobalRaceCarIndex;
    lCachedCar.mPreviousPosition = lpRaceCar->GetPreviousPosition();
    CGS_ASSERT_AT(lpRaceCar->GetType() < E_RACE_CAR_TYPE_COUNT,
               "muType < E_RACE_CAR_TYPE_COUNT", BRN_RACECAR_H_ASSERT_FILE, 577);
    lCachedCar.mbIsPlayer = lpRaceCar->GetType() == E_RACE_CAR_TYPE_PLAYER;
    // if/else, not a ?: temporary: ARTIST keeps each arm's vector in v0 and shares one store
    // (lvx128 v0 after GetVelocity 0x822B405C / vspltisw v0 0x822B4064 -> stvx 0x822B4074).
    if (lCachedCar.mbIsPlayer)
    {
        lCachedCar.mDirection = lpRaceCar->GetVelocity();
    }
    else
    {
        lCachedCar.mDirection = Vector3(__vspltisw(0));
    }
    maCarsInTheRace.Append(lCachedCar);
}

// ============================================================================
// X360 0x8227D550 -- Clear. Resets the per-car arrays, the per-scoring-index
// active-car map and the player-scoped scalars to their cleared defaults:
//   mePlayerActiveRaceCarIndex = -1   (E_ACTIVE_RACE_CAR_INDEX_INVALID)
//   mePlayerEngineState        = E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT (4)
//   mbIsPlayerCarActive        = false
//   per car (an EActiveRaceCarIndex loop, BurnoutConstants.h:39 on each ++): AISection = 0x7FFF,
//            colour idx = 0, paint idx = 0, flags = 0, the deformation handle cleared; the
//            global-index and crashed-into-water arrays are left untouched
//   per scoring index (an EPlayerScoringIndex loop, ++ asserting at
//            BrnGameStateSharedEnums.h:155): SetActiveRaceCarIndex(i, E_ACTIVE_RACE_CAR_INDEX_COUNT)
//   ClearCarsInRace (the cars-in-race count, +0x200), then mbPlayerWrecked = false
// DWARF's call list (BrnRaceCarEntityModuleIO.cpp:93): Clear, ResourceHandle::Clear, operator++,
// SetActiveRaceCarIndex, GameStateModuleIO::operator++, ClearCarsInRace.
// ============================================================================
inline void RCEntityActiveRaceCarOutputInterface::Clear()
{
    mePlayerActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // -1 @+0x2858
    mbIsPlayerCarActive        = false;                            // @+0x2860
    mePlayerEngineState        = E_ACTIVE_RACE_CAR_ENGINE_STATE_COUNT; // 4 @+0x285C

    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         ++leActiveRaceCarIndex)
    {
        maxRaceCarFlags[leActiveRaceCarIndex]              = 0;                 // @+0x2780 (sets rival/network bits clear)
        maRivalIds[leActiveRaceCarIndex]                   = 0;                 // std 0, +0x2630 + 8*i
        maCarModelIds[leActiveRaceCarIndex]                = 0;                 // std 0, +0x2670 + 8*i
        mau16ActiveRaceCarAISections[leActiveRaceCarIndex] = 0x7FFF;            // @+0x26F0
        mauActiveRaceCarColourIndex[leActiveRaceCarIndex]  = 0;                 // @+0x26B0
        maiActiveRaceCarPaintFinishIndex[leActiveRaceCarIndex] = 0;             // @+0x26D0
        maDeformationModelResourceHandles[leActiveRaceCarIndex].Clear();        // stw 0, +0x2864/+0x2868 + 8*i
    }

    for (BrnGameState::GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex = BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         lePlayerScoringIndex < BrnGameState::GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT;
         lePlayerScoringIndex++)
    {
        SetActiveRaceCarIndex(lePlayerScoringIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT);   // 8 @+0x2838
    }

    // ClearCarsInRace inlined: the cars-in-race Array's live count (stw 0, +0x200).
    maCarsInTheRace.Clear();
    mbPlayerWrecked = false;   // @+0x28E0 (stb 0)
    // NOTE: mbCanDriveAwayFromCrash (@+0x28E1) is NOT touched by Clear -- only SetRaceCarState / the
    // copy ctor write it (asm Clear has no store at 0x28E1).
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

    // :220 -- header-inline (PS3 inlines it from h:769-773); ARTIST calls the COMDAT copy 0x8227D690.
    inline const RCEntityActiveRaceCarOutputInterface::RaceCarState* RCEntityActiveRaceCarOutputInterface::GetRaceCarState(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 790);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 791);
        CGS_ASSERT_AT(IsRaceCarActive(leActiveRaceCarIndex),
            "IsRaceCarActive( leActiveRaceCarIndex )", BRN_RCEMOI_H_ASSERT_FILE, 792);
        return &maRaceCarStates[leActiveRaceCarIndex];
    }

// ============================================================================
// X360 0x8227D740 -- GetRaceCarColour. Bounds-checks the index, gates on
// IsRaceCarActive, returns the per-car material colour by reference
// (maRaceCarMaterialColours[idx], stride 16). (Truncated export name: "Get".)
// ============================================================================
inline const RwRGBAReal& RCEntityActiveRaceCarOutputInterface::GetRaceCarColour(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // The header's own asserts (BrnRaceCarEntityModuleOutputInterface.h:802..:804, ARTIST 0x8227D778 / 0x8227D79C / 0x8227D7D0).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 802);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 803);
    CGS_ASSERT_AT(IsRaceCarActive(leActiveRaceCarIndex),                "IsRaceCarActive( leActiveRaceCarIndex )",
                  BRN_RCEMOI_H_ASSERT_FILE, 804);
    return maRaceCarMaterialColours[leActiveRaceCarIndex];
}

// X360 0x8230FFD8 -- GetRaceCarAISection (mau16ActiveRaceCarAISections[idx], u16 stride 2).
inline u16 RCEntityActiveRaceCarOutputInterface::GetRaceCarAISection(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // Header asserts :814 / :815 (ARTIST 0x82310010 / 0x82310034).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 814);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 815);
    return mau16ActiveRaceCarAISections[leActiveRaceCarIndex];
}

    // :232 -- header-inline (PS3 body h:803..806): ARTIST expands it twice in GameStateModule::ProcessTakedownEvents
    // (0x8238FD0C, 0x8238FFC4) and emits the copy 0x82310050.
    inline CgsID RCEntityActiveRaceCarOutputInterface::GetRivalId(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 824);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 825);
        return maRivalIds[leActiveRaceCarIndex];
    }

// X360 0x823100C8 -- GetGlobalRaceCarIndex (maGlobalRaceCarIndices[idx], stride 4).
// (Truncated export name: "GetGlob".)
inline EGlobalRaceCarIndex RCEntityActiveRaceCarOutputInterface::GetGlobalRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // The asserts bake the header's path and lines 834 / 835 (ARTIST 0x823100F4 / 0x82310118: li r5, 0x342 / 0x343).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 834);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 835);
    return maGlobalRaceCarIndices[leActiveRaceCarIndex];
}

// X360 0x82277A18 -- GetCarModelId (maCarModelIds[idx], CgsID stride 8).
inline CgsID RCEntityActiveRaceCarOutputInterface::GetCarModelId(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 844);
    CGS_ASSERT_STREAM_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
                         "Race car index is: " << static_cast<s32>(leActiveRaceCarIndex) << "\n",
                         KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 845);
    return maCarModelIds[leActiveRaceCarIndex];
}

    // :244 -- header-inline in the original: ARTIST inlines it (20 sites carry its h:854/855
    // asserts) and emits the out-of-line copy 0x82277B10. Bit 0 of the per-car flag halfword.
    inline bool RCEntityActiveRaceCarOutputInterface::IsRaceCarActive(EActiveRaceCarIndex leActiveRaceCarIndex) const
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
    inline bool RCEntityActiveRaceCarOutputInterface::IsRaceCarLoaded(EActiveRaceCarIndex leActiveRaceCarIndex) const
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
    inline bool RCEntityActiveRaceCarOutputInterface::IsRaceCarRival(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 876);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 877);
        return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 2) & 1) != 0;
    }

// X360 0x82681DF0 -- IsRaceCarPlayer: bit 1 of the per-car flags word (maxRaceCarFlags[idx]),
// E_RACE_CAR_OUTPUT_FLAG_PLAYER -- the bit RaceCarEntityModule::UpdateOutputInterfaces raises for the
// muType == E_RACE_CAR_TYPE_PLAYER car. ADDITIVE (crash parity FX-AIBUZZ, 2026-09-24): it was
// declaration-only, so its two callers carried stand-ins. Export hole, read with ppcdis: the header's
// two index asserts (lines 0x377 / 0x378, strings 0x8200FB50 / 0x8200FB84), then
// `addi r11, idx, 0x13C0 ; slwi r11, r11, 1 ; lhzx r11, r11, this` (the element at +0x2780)
// `; srwi r11, r11, 1 ; clrlwi r3, r11, 31` (0x82681E54..0x82681E64). Callers (image scan of every
// `bl 0x82681DF0`): CollisionStateManager::FindEntity 0x826A055C and
// TrafficEntityModule::UpdateParams_DoTimeSlicedLogic 0x827441AC.
inline bool RCEntityActiveRaceCarOutputInterface::IsRaceCarPlayer(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 887);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 888);
    return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 1) & 1) != 0;
}

    // :260 -- header-inline in the original: its asserts name this header (lines 898 / 899) and ARTIST inlines it
    // (StuntModeScoringOnline::UpdateCarLeapStunts 0x8232D5C0..0x8232D610) besides emitting the out-of-line
    // copy 0x82310140. Bit 3 of the per-car flag halfword.
    inline bool RCEntityActiveRaceCarOutputInterface::IsRaceCarNetwork(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 898);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 899);
        return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 3) & 1) != 0;
    }

    // :276 -- header-inline: CrashModule::TickCrashes 0x827C6650..0x827C66A4 expands it with the asserts of
    // lines 938 / 939. Bit 8 of the per-car flag halfword.
    inline bool RCEntityActiveRaceCarOutputInterface::IsCarInShowtime(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 938);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 939);
        return ((maxRaceCarFlags[leActiveRaceCarIndex] >> 8) & 1) != 0;
    }

// X360 0x82542348 -- GetActiveRaceCarColourIndex (mauActiveRaceCarColourIndex[idx], stride 4).
inline u32 RCEntityActiveRaceCarOutputInterface::GetActiveRaceCarColourIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // Header asserts :948 / :949 (ARTIST 0x82542380 / 0x825423A4).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 948);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 949);
    return mauActiveRaceCarColourIndex[leActiveRaceCarIndex];
}

// X360 0x825423C0 -- GetActiveRaceCarPaintFinishIndex (maiActiveRaceCarPaintFinishIndex[idx], stride 4).
inline s32 RCEntityActiveRaceCarOutputInterface::GetActiveRaceCarPaintFinishIndex(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // Header asserts :958 / :959 (ARTIST 0x825423F8 / 0x8254241C).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 958);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 959);
    return maiActiveRaceCarPaintFinishIndex[leActiveRaceCarIndex];
}

    // :287 -- header-inline in the original (49 inlined copies of its h:967 assert; the
    // out-of-line copy is 0x82277B90). The -1 sentinel short-circuits mbIsPlayerCarActive.
    inline bool RCEntityActiveRaceCarOutputInterface::IsPlayerCarActive() const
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
    inline EActiveRaceCarIndex RCEntityActiveRaceCarOutputInterface::GetPlayerActiveRaceCarIndex() const
    {
        CGS_ASSERT_AT(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
            "Player car index hasn't been set", BRN_RCEMOI_H_ASSERT_FILE, 980);
        return mePlayerActiveRaceCarIndex;
    }

// X360 0x8259BB58 (30 insns) -- GetPlayerRaceCarEntityId (DWARF
// BrnRaceCarEntityModuleOutputInterface.h:293). The player car's HANDLING entity id, read out of
// its RaceCarState. Statement for statement from the asm:
//     lwz  r11, 0x2858(this)                    ; mePlayerActiveRaceCarIndex
//     cmpwi r11, -1 ; bne -> skip
//       FireAssert("Player car index hasn't been set", <this header>, 0x3DB == 987)
//     lwz  r11, 0x2858(this)                    ; re-read, exactly as shipped
//     mulli r11, r11, 0x460 ; add r11, r11, this ; lwz r11, 0x6F8(r11)
//     stw  r11, 0(sret)
// Its sole console caller is PhysicsModule::PostSceneUpdate @0x825ABC10, which feeds the result to
// DeformationManager::FindModelIndexByEntityID.
inline CgsSceneManager::EntityId RCEntityActiveRaceCarOutputInterface::GetPlayerRaceCarEntityId() const
{
    CGS_ASSERT_AT(mePlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                  "Player car index hasn't been set", BRN_RCEMOI_H_ASSERT_FILE, 987);   // this header :987 (0x8259BB98)
    return maRaceCarStates[mePlayerActiveRaceCarIndex].mEntityId;
}

// X360 0x822A10D8 -- SetBoostOutputInfoN: store the 9-word BoostOutputInfo payload
// into maBoostOutputInfo[idx] (the asm copies 9 dwords == sizeof(BoostOutputInfo)).
inline void RCEntityActiveRaceCarOutputInterface::SetBoostOutputInfoN(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                               const BoostOutputInfo& lrBoostOutputInfo)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
            BRN_RCEMOI_H_ASSERT_FILE, 1141 /* ARTIST 0x822A1108 */);

    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
            BRN_RCEMOI_H_ASSERT_FILE, 1142 /* ARTIST 0x822A112C */);

    maBoostOutputInfo[leActiveRaceCarIndex] = lrBoostOutputInfo;
}

    // :346 -- HEADER INLINE (no out-of-line symbol). BridgeWorldToDirector's inlined copy
    // carries this header's OWN assert lines (:1157 / :1158) and then indexes
    // `36*idx + this + 528` -- the 36-byte BoostOutputInfo stride at maBoostOutputInfo.
    inline const BoostOutputInfo* RCEntityActiveRaceCarOutputInterface::GetBoostOutputInfoN(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
            "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1157);
        CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1158);
        return &maBoostOutputInfo[leActiveRaceCarIndex];
    }

// X360 0x822CC080 -- SetRaceCarState: publish a full per-car snapshot. Stores (by name, at
// the asm-proven slots): global index, rival id, car model id, the 1120-byte RaceCarState
// payload, the flags word, the AI-section, colour & paint indices, the material colour
// (Vector4 arg -> RwRGBAReal slot), the in-air rotations (Vector3 arg), the crashed-into-water
// flag and the can-drive-away flag. Float/SIMD args arrive in fp/vector registers (Vector4
// lrMaterialColour, Vector3 lrInAirRotations); the bool tail args are the water/drive flags.
//
// ⚠️ PARAMETER ORDER CORRECTED 2026-08-01. The X360 argument registers/slots are
//   r4=index r5=globalIndex r6=rivalId r7=carModelId r8=state
//   r9  = FLAGS      -> `sthx r25, 2*(idx+0x13C0)+this` == maxRaceCarFlags[idx]
//   r10 = AI section -> `sthx r24, 2*(idx+0x1378)+this` == mau16ActiveRaceCarAISections[idx]
//   +0x54 = COLOUR IX-> `stwx r3,  4*(idx+0x9AC)+this`  == mauActiveRaceCarColourIndex[idx]
//   +0x5C = paint ix -> `stwx r10, 4*(idx+0x9B4)+this`  == maiActiveRaceCarPaintFinishIndex[idx]
//   v1 = material colour (shadow-spilled to caller+0x60 and re-read as four `lfs`),
//   v2 = in-air rotations, +0x87 = hasCrashedIntoWater, +0x8F = canDriveAwayFromCrash.
// The two u32s (flags / colour index) were transcribed the other way round. The STORES were
// always right, so the defect was invisible: this function had no caller in the tree until
// RaceCarEntityModule::UpdateOutputInterfaces landed (2026-08-01).
inline void RCEntityActiveRaceCarOutputInterface::SetRaceCarState(
        EActiveRaceCarIndex leActiveRaceCarIndex,
        EGlobalRaceCarIndex leGlobalRaceCarIndex,
        CgsID               lRivalId,
        CgsID               lCarModelId,
        const RaceCarState* lpRaceCarState,
        u32                 luFlags,
        u16                 lu16AISection,
        u32                 luColourIndex,
        s32                 liPaintFinishIndex,
        Vector4             lMaterialColour,
        Vector3             lInAirRotations,
        bool                lbHasCrashedIntoWater,
        bool                lbCanDriveAwayFromCrash)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1179);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1180);

    maGlobalRaceCarIndices[leActiveRaceCarIndex] = leGlobalRaceCarIndex;          // 4*(idx+2566)+this
    maRivalIds[leActiveRaceCarIndex]             = lRivalId;                      // 8*(idx+1222)+this
    maCarModelIds[leActiveRaceCarIndex]          = lCarModelId;                   // 8*(idx+1230)+this
    // DWARF's call list names RaceCarState::operator=: the 1120-byte struct assignment (ARTIST's
    // XMemCpy at 0x822CC148, not a memcpy).
    maRaceCarStates[leActiveRaceCarIndex] = *lpRaceCarState;                      // 1120*idx+this+816
    maxRaceCarFlags[leActiveRaceCarIndex]              = static_cast<u16>(luFlags);        // 2*(idx+5056)+this
    mau16ActiveRaceCarAISections[leActiveRaceCarIndex] = lu16AISection;                    // 2*(idx+4984)+this
    mauActiveRaceCarColourIndex[leActiveRaceCarIndex]  = luColourIndex;                    // 4*(idx+2476)+this
    maiActiveRaceCarPaintFinishIndex[leActiveRaceCarIndex] = liPaintFinishIndex;           // 4*(idx+2484)+this
    // The material colour reaches the 16-byte RwRGBAReal slot channel by channel (0x822CC160..0x822CC1C4:
    // four lfs from the Vector4's spill slot, four stfs), not as a block copy.
    maRaceCarMaterialColours[leActiveRaceCarIndex].red   = lMaterialColour.GetX();         // 16*(idx+624)+this
    maRaceCarMaterialColours[leActiveRaceCarIndex].green = lMaterialColour.GetY();
    maRaceCarMaterialColours[leActiveRaceCarIndex].blue  = lMaterialColour.GetZ();
    maRaceCarMaterialColours[leActiveRaceCarIndex].alpha = lMaterialColour.GetW();
    maCurrentInAirRotations[leActiveRaceCarIndex]  = lInAirRotations;                      // 16*(idx+633)+this
    mbHasCrashedIntoWater[leActiveRaceCarIndex]    = lbHasCrashedIntoWater;                // idx+this+10256
    mbCanDriveAwayFromCrash                        = lbCanDriveAwayFromCrash;              // this+10465
}

inline void RCEntityActiveRaceCarOutputInterface::SetWorldMap2D(const CgsWorld::WorldMap2D* lpWorldMap2D)
{
    mWorldMap2D = *lpWorldMap2D;
}

// ============================================================================
// X360 0x822B4088 -- Clear. Resets the parallel per-car arrays to their cleared
// defaults and the player-global index to E_GLOBAL_RACE_CAR_INDEX_INVALID:
//   per car: speed = -1.0f, active-index = NAN-pattern (-1 stored as a word, the
//            X360 stw of 0xFFFFFFFF / `*v5++ = NAN`), AI-section = 0x7FFF.
//   The seven 35-bit BitArrays (global/player/rivalAI/network/in-current-mode/
//   dispersing/in-range) are zeroed (the std r23,+0x930..+0x960 64-bit clears).
//   mePlayerGlobalRaceCarIndex = -1 (stw r27,+0x968).
// NOTE: the X360 loop stores a per-car speed of -1.0f, a 0xFFFFFFFF word into the
// active-index slot (E_ACTIVE_RACE_CAR_INDEX_INVALID) and 0x7FFF into the AI section,
// for all 35 entries; the seven BitArray fields and the player-global scalar are the
// trailing 64-bit / word clears.
// ============================================================================
inline void RCEntityGlobalRaceCarOutputInterface::Clear()
{
    typedef RCEntityGlobalRaceCarOutputInterface T;
    CGS_STATIC_ASSERT((offsetof(T, maRaceCarPositions)        == 0),    "maRaceCarPositions @+0");
    CGS_STATIC_ASSERT((offsetof(T, maRaceCarAts)              == 560),  "maRaceCarAts @+0x230");
    CGS_STATIC_ASSERT((offsetof(T, maRaceCarWorldRegions)     == 1120), "maRaceCarWorldRegions @+0x460");
    CGS_STATIC_ASSERT((offsetof(T, maRivalIds)                == 1400), "maRivalIds @+0x578");
    CGS_STATIC_ASSERT((offsetof(T, maCarModelIds)             == 1680), "maCarModelIds @+0x690");
    CGS_STATIC_ASSERT((offsetof(T, mafRaceCarSpeeds)          == 1960), "mafRaceCarSpeeds @+0x7A8");
    CGS_STATIC_ASSERT((offsetof(T, maeActiveRaceCarIndices)   == 2100), "maeActiveRaceCarIndices @+0x834");
    CGS_STATIC_ASSERT((offsetof(T, maiRivalIndices)           == 2240), "maiRivalIndices @+0x8C0");
    CGS_STATIC_ASSERT((offsetof(T, mauAISectionIndices)       == 2276), "mauAISectionIndices @+0x8E4");
    CGS_STATIC_ASSERT((offsetof(T, mGlobalRaceCarIndices)     == 2352), "mGlobalRaceCarIndices @+0x930");
    CGS_STATIC_ASSERT((offsetof(T, mIsPlayerFlags)            == 2360), "mIsPlayerFlags @+0x938");
    CGS_STATIC_ASSERT((offsetof(T, mIsRivalAIFlags)           == 2368), "mIsRivalAIFlags @+0x940");
    CGS_STATIC_ASSERT((offsetof(T, mIsNetworkFlags)           == 2376), "mIsNetworkFlags @+0x948");
    CGS_STATIC_ASSERT((offsetof(T, mIsInCurrentModeFlags)     == 2384), "mIsInCurrentModeFlags @+0x950");
    CGS_STATIC_ASSERT((offsetof(T, mIsDispersingFlags)        == 2392), "mIsDispersingFlags @+0x958");
    CGS_STATIC_ASSERT((offsetof(T, mIsInRangeFlags)           == 2400), "mIsInRangeFlags @+0x960");
    CGS_STATIC_ASSERT((offsetof(T, mePlayerGlobalRaceCarIndex)== 2408), "mePlayerGlobalRaceCarIndex @+0x968");

    const f32 lfClearedSpeed = -1.0f;
    // The enum walk through the inlined operator++(EGlobalRaceCarIndex&, int) (BurnoutConstants.h:84,
    // li r5,0x54 at 0x822B40F0).
    for (EGlobalRaceCarIndex leIndex = E_GLOBAL_RACE_CAR_INDEX_0; leIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; leIndex++)
    {
        mafRaceCarSpeeds[leIndex]        = lfClearedSpeed;                 // -1.0f @+0x7A8
        maeActiveRaceCarIndices[leIndex] = E_ACTIVE_RACE_CAR_INDEX_INVALID; // -1 (0xFFFFFFFF) @+0x834
        mauAISectionIndices[leIndex]     = 0x7FFF;                        // @+0x8E4
    }

    mGlobalRaceCarIndices.UnSetAll();   // @+0x930
    mIsPlayerFlags.UnSetAll();          // @+0x938
    mIsRivalAIFlags.UnSetAll();         // @+0x940
    mIsNetworkFlags.UnSetAll();         // @+0x948
    mIsInCurrentModeFlags.UnSetAll();   // @+0x950
    mIsDispersingFlags.UnSetAll();      // @+0x958
    mIsInRangeFlags.UnSetAll();         // @+0x960

    mePlayerGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_INVALID; // -1 @+0x968
}

// X360 0x822A1180 -- SetPlayerActiveRaceCarData: latch the player's active-race-car index
// and engine state, and mark the player car active.
inline void RCEntityActiveRaceCarOutputInterface::SetPlayerActiveRaceCarData(EActiveRaceCarIndex leActiveRaceCarIndex,
                                                                     EActiveRaceCarEngineState leEngineState)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 1206 /* ARTIST 0x822A11B0 */);

    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 1207 /* ARTIST 0x822A11D4 */);

    mePlayerActiveRaceCarIndex = leActiveRaceCarIndex;   // @+0x2858
    mePlayerEngineState        = leEngineState;          // @+0x285C
    mbIsPlayerCarActive        = true;                   // @+0x2860 (stb 1)
}

// X360 0x82287998 -- GetDeformationModelResourcePtr: const per-index deformation-model
// resource-ptr accessor. Bounds-checks the EActiveRaceCarIndex in [0,8), then returns a
// ResourcePtr bound from maDeformationModelResourceHandles[idx] (X360 default-constructs a
// BaseResourcePtr in the return slot, then CreateFromHandle(&handle)). The equivalent public
// path -- matching the X360 default-construct-then-bind-from-handle sequence -- is the
// ResourcePtr(const ResourceHandle&) constructor (CgsResourcePtr.h; CreateFromHandle is protected,
// callable only from the ResourcePtr ctor, not this non-derived class). handle ptr ==
// 8*idx + this + 10340 == &maDeformationModelResourceHandles[idx]. Pairs with the committed
// SetDeformationModelResourcePtr (X360 0x822A1200).
inline CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>
RCEntityActiveRaceCarOutputInterface::GetDeformationModelResourcePtr(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // Header asserts :1231 / :1232 (ARTIST 0x822879D4 / 0x822879F8).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 1231);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 1232);
    return CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>(
        maDeformationModelResourceHandles[leActiveRaceCarIndex]);
}

// X360 0x822A1200 -- SetDeformationModelResourcePtr: copy the source ResourcePtr's embedded
// ResourceHandle (its two id words at +20/+24) into maDeformationModelResourceHandles[idx]
// (8-byte ResourceHandle, stride 8). Done by-name via GetResourceHandle().
inline void RCEntityActiveRaceCarOutputInterface::SetDeformationModelResourcePtr(
        EActiveRaceCarIndex leActiveRaceCarIndex,
        const CgsResource::ResourcePtr<BrnPhysics::Deformation::StreamedDeformationSpec>& lrResourcePtr)
{
    // Header asserts :1243 / :1244 (ARTIST 0x822A123C / 0x822A1260).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  BRN_RCEMOI_H_ASSERT_FILE, 1243);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  BRN_RCEMOI_H_ASSERT_FILE, 1244);
    maDeformationModelResourceHandles[leActiveRaceCarIndex] = lrResourcePtr.GetResourceHandle();
}

// ----------------------------------------------------------------------------
// X360 sub_82310240 -- GetPlayerRaceCarState (DWARF :435). Statement for statement:
//     lwz   r11, 0x2858(this) ; cmpwi 8 ; blt -> skip
//       FireAssert("mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", <hdr>, 0x3C7 == 967)
//     lwz   r11, 0x2858(this) ; cmpwi -1 ; r11 = (idx == -1) ? 0 : lbz 0x2860(this)
//     cmplwi r11, 0 ; bne -> skip
//       FireAssert("IsPlayerCarActive()", <hdr>, 0x4F2 == 1266)
//     lwz   r11, 0x2858(this) ; mulli r11, r11, 0x460 ; add r11, r11, this
//     addi  r3, r11, 0x330                       ; return &maRaceCarStates[idx]
// Returned in r3 as a plain pointer (no sret), which is why this one is the odd
// single-argument member of the four.
// ----------------------------------------------------------------------------
inline const RCEntityActiveRaceCarOutputInterface::RaceCarState*
RCEntityActiveRaceCarOutputInterface::GetPlayerRaceCarState() const
{
    // The h:967 bound assert is the inlined IsPlayerCarActive()'s own.
    CGS_ASSERT_AT(IsPlayerCarActive(), "IsPlayerCarActive()", BRN_RCEMOI_H_ASSERT_FILE, 1266);
    return &maRaceCarStates[mePlayerActiveRaceCarIndex];
}

// ----------------------------------------------------------------------------
// X360 0x823102F0 (41 insns; IDA leaves it `sub_823102F0`, so it is absent from the
// ledger -- identified by its two baked assert strings and its single caller set).
// GetPlayerPosition, DWARF BrnRaceCarEntityModuleOutputInterface.h:396. Returned by
// value through an sret pointer in r3 (`stvx128 v0, r0, r29`), which is why Hex-Rays
// renders it as the two-argument sub_823102F0(out, this).
// Statement for statement:
//     lwz   r11, 0x2858(this)                     ; mePlayerActiveRaceCarIndex
//     cmpwi r11, 8 ; blt -> skip
//       FireAssert("mePlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
//                  <this header>, 0x3C7 == 967)
//     lwz   r11, 0x2858(this) ; cmpwi -1 ; r11 = (idx == -1) ? 0 : lbz 0x2860(this)
//     cmplwi r11, 0 ; bne -> skip
//       FireAssert("IsPlayerCarActive()", <this header>, 0x4F9 == 1273)
//     lwz   r11, 0x2858(this) ; mulli r11,r11,0x460 ; add r11,r11,this
//     lvx128 v0, r11, 0x550                       ; +1360
//     stvx128 v0, r0, sret
// The second guard is the INLINED IsPlayerCarActive() (identical shape to the
// out-of-line 0x82277B90 bodied above: the -1 sentinel short-circuits mbIsPlayerCarActive
// @+0x2860), so it is written as the call. 1360 == maRaceCarStates(816) + idx*1120 + 544,
// and 544 == RaceCarState::mTransform(496) + 48 == Matrix44Affine::wAxis -- the
// translation row, i.e. mTransform.Pos(). Both asserts are NON-gating tripwires: the
// console reads the element regardless.
// ----------------------------------------------------------------------------
inline Vector3 RCEntityActiveRaceCarOutputInterface::GetPlayerPosition() const
{
    // The h:967 bound assert is the inlined IsPlayerCarActive()'s own.
    CGS_ASSERT_AT(IsPlayerCarActive(), "IsPlayerCarActive()", BRN_RCEMOI_H_ASSERT_FILE, 1273);
    return maRaceCarStates[mePlayerActiveRaceCarIndex].mTransform.Pos();
}

// ----------------------------------------------------------------------------
// X360 sub_82310398 -- GetPlayerDirection (DWARF :441). Same two tripwires (the second
// at 0x500 == 1280), then a single 16-byte vector move returned through the sret
// pointer in r3:
//     lwz    r11, 0x2858(this) ; li r10, 0x540 ; mulli r11, r11, 0x460 ; add r11, r11, this
//     lvx128 v0, r11, r10 ; stvx128 v0, r0, r29
// 0x540 == 1344 == maRaceCarStates(816) + 528, and 528 == mTransform(496) + 32 ==
// Matrix44Affine::At() -- the zAxis / forward row of the car's world transform.
// ----------------------------------------------------------------------------
inline Vector3 RCEntityActiveRaceCarOutputInterface::GetPlayerDirection() const
{
    // The h:967 bound assert is the inlined IsPlayerCarActive()'s own.
    CGS_ASSERT_AT(IsPlayerCarActive(), "IsPlayerCarActive()", BRN_RCEMOI_H_ASSERT_FILE, 1280);
    return maRaceCarStates[mePlayerActiveRaceCarIndex].mTransform.At();
}

// ----------------------------------------------------------------------------
// X360 sub_82310440 -- GetPlayerLinearVelocity (DWARF :444). Identical shape (second
// tripwire at 0x507 == 1287); the displacement is 0x660 == 1632 == maRaceCarStates(816)
// + 816, and element +816 is RaceCarState::mLinearVelocity (BrnVehicleEvents.h).
// ⓘ RAW m/s, NOT normalised: StuntModeScoring_StuntTypes' own console arm normalises the
// result itself before dotting it with GetPlayerDirection(), so normalising here would
// double-apply.
// ----------------------------------------------------------------------------
inline Vector3 RCEntityActiveRaceCarOutputInterface::GetPlayerLinearVelocity() const
{
    // The h:967 bound assert is the inlined IsPlayerCarActive()'s own.
    CGS_ASSERT_AT(IsPlayerCarActive(), "IsPlayerCarActive()", BRN_RCEMOI_H_ASSERT_FILE, 1287);
    return maRaceCarStates[mePlayerActiveRaceCarIndex].mLinearVelocity;
}

// ----------------------------------------------------------------------------
// GetCurrentInAirRotations (DWARF :435) -- X360 sub_823104E8. The accumulated per-axis
// rotation the indexed car has racked up during its current jump (the spin / barrel-roll
// counters StuntModeScoring rates on landing). Body:
//     <assert idx >= E_ACTIVE_RACE_CAR_INDEX_0>        this header :1314
//     <assert idx <  E_ACTIVE_RACE_CAR_INDEX_COUNT>    this header :1315
//     addi   r11, idx, 0x279 ; slwi r11, r11, 4        ; 16 * (idx + 633) == 0x2790 + 16*idx
//     lvx128 v0, r11, itf ; stvx128 v0, r0, sret       ; one 16-byte vector move
// 0x2790 is maCurrentInAirRotations' base in this committed layout: the array runs
// 0x2790..0x280F, then mbHasCrashedIntoWater[8] @0x2810, maGlobalRaceCarIndices[8] @0x2818,
// maeActiveRaceCarIndex[8] @0x2838 and mePlayerActiveRaceCarIndex @0x2858 -- the last of which
// is the offset every caller in this TU already pins, so the base is corroborated, not assumed.
// Both asserts are non-gating tripwires (the console reads the element regardless).
// ----------------------------------------------------------------------------
inline Vector3 RCEntityActiveRaceCarOutputInterface::GetCurrentInAirRotations(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1314);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1315);
    return maCurrentInAirRotations[leActiveRaceCarIndex];
}

// X360 0x823A7BC8 -- HasCrashedIntoWater (mbHasCrashedIntoWater[idx], byte stride 1).
inline bool RCEntityActiveRaceCarOutputInterface::HasCrashedIntoWater(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", BRN_RCEMOI_H_ASSERT_FILE, 1325 /* ARTIST 0x823A7BF4 */);

    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", BRN_RCEMOI_H_ASSERT_FILE, 1326 /* ARTIST 0x823A7C18 */);

    return mbHasCrashedIntoWater[leActiveRaceCarIndex];
}

// ============================================================================
// [hud H3b tracking slice 2026-08-25] the two flag predicates the 207 producer reads
// (declared :264/:272). Same shape as IsRaceCarActive above; the bit senses are the
// producer's own (UpdateOutputInterfaces): 0x20 == E_RACE_CAR_OUTPUT_FLAG_CONNECTING,
// 0x80 == E_RACE_CAR_OUTPUT_FLAG_DISCONNECTED.
// ============================================================================
inline bool RCEntityActiveRaceCarOutputInterface::IsCarConnecting(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 908);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 909);
    return (maxRaceCarFlags[leActiveRaceCarIndex] & E_RACE_CAR_OUTPUT_FLAG_CONNECTING) != 0;
}

inline bool RCEntityActiveRaceCarOutputInterface::IsCarDisconnected(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 928);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 929);
    return (maxRaceCarFlags[leActiveRaceCarIndex] & E_RACE_CAR_OUTPUT_FLAG_DISCONNECTED) != 0;
}

// ============================================================================
// X360 0x822A1290 -- SetPlayerGlobalRaceCarIndex(EGlobalRaceCarIndex). Bounds-checks
// the index in [0,35) and latches it into mePlayerGlobalRaceCarIndex (stw,+0x968).
// ============================================================================
inline void RCEntityGlobalRaceCarOutputInterface::SetPlayerGlobalRaceCarIndex(EGlobalRaceCarIndex leGlobalRaceCarIndex)
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
        "lePlayerGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1368 /* ARTIST 0x822A12BC */);

    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT,
        "lePlayerGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1369 /* ARTIST 0x822A12E0 */);

    mePlayerGlobalRaceCarIndex = leGlobalRaceCarIndex;   // @+0x968
}

// ============================================================================
// X360 0x822B4138 -- SetRaceCarData. Publishes a full per-car global snapshot at the
// given EGlobalRaceCarIndex (asm asserts it in [0,35), and the embedded active index
// in [0,8)). The args (declared order in the home) map to the asm stores:
//   lPosition  (Vector3, v1) -> maRaceCarPositions[idx]   (stvx128, 16*idx)
//   lAt        (Vector3, v2) -> maRaceCarAts[idx]         (stvx128, 16*(idx+35))
//   lWorldRegion (8B, r4)    -> maRaceCarWorldRegions[idx] (stdx, 8*(idx+140))
//   lRivalId   (CgsID, r5)   -> maRivalIds[idx]           (stdx, 8*(idx+175))
//   lCarModelId(CgsID, r6)   -> maCarModelIds[idx]        (stdx, 8*(idx+210))
//   lfSpeed    (f32, f1)     -> mafRaceCarSpeeds[idx]     (stfsx, 4*(idx+490))
//   lu16AISection (u16, r8)  -> mauAISectionIndices[idx]  (sthx, 2*(idx+1138))
//   <global idx, r9>         == the array index itself
//   liRivalIndex (s8, r10)   -> maiRivalIndices[idx]      (stb, idx+0x8C0)
//   leActiveRaceCarIndex     -> maeActiveRaceCarIndices[idx] (stwx, 4*(idx+525))
//   then the six bool flags conditionally SET their BitArray bit; mGlobalRaceCarIndices
//   is set UNCONDITIONALLY (the @+0x930 or-store has no preceding bool test).
// The asm only ever SETS bits here (never clears) -- the publish path runs after Clear
// has zeroed the arrays, so set-on-true is the faithful reconstruction.
// ============================================================================
inline void RCEntityGlobalRaceCarOutputInterface::SetRaceCarData(
        Vector3               lPosition,
        Vector3               lAt,
        BrnWorld::WorldRegion lWorldRegion,
        CgsID                 lRivalId,
        CgsID                 lCarModelId,
        f32                   lfSpeed,
        u16                   lu16AISection,
        EGlobalRaceCarIndex   leGlobalRaceCarIndex,
        s8                    liRivalIndex,
        EActiveRaceCarIndex   leActiveRaceCarIndex,
        bool                  lbIsPlayer,
        bool                  lbIsRivalAI,
        bool                  lbIsNetwork,
        bool                  lbIsInCurrentMode,
        bool                  lbIsDispersing,
        bool                  lbIsInRange)
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,     "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1393);
    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1394);
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1395);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT,   "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1396);

    // Indexed by the enum itself and the ids stored before the world region: ARTIST stores
    // lRivalId/lCarModelId (stdx 0x822B424C/58) before lWorldRegion (0x822B426C).
    maRaceCarPositions[leGlobalRaceCarIndex]      = lPosition;            // 16*idx          @+0
    maRaceCarAts[leGlobalRaceCarIndex]            = lAt;                  // 16*(idx+35)     @+0x230
    maRivalIds[leGlobalRaceCarIndex]              = lRivalId;             // 8*(idx+175)     @+0x578
    maCarModelIds[leGlobalRaceCarIndex]           = lCarModelId;          // 8*(idx+210)     @+0x690
    maRaceCarWorldRegions[leGlobalRaceCarIndex]   = lWorldRegion;         // 8*(idx+140)     @+0x460
    mafRaceCarSpeeds[leGlobalRaceCarIndex]        = lfSpeed;              // 4*(idx+490)     @+0x7A8
    maeActiveRaceCarIndices[leGlobalRaceCarIndex] = leActiveRaceCarIndex; // 4*(idx+525)     @+0x834
    maiRivalIndices[leGlobalRaceCarIndex]         = liRivalIndex;         // idx+0x8C0       @+0x8C0
    mauAISectionIndices[leGlobalRaceCarIndex]     = lu16AISection;        // 2*(idx+1138)    @+0x8E4

    // Unconditional: mark this global slot occupied.
    mGlobalRaceCarIndices.SetBit(leGlobalRaceCarIndex);                  // @+0x930

    // Conditional per-flag bit sets (the asm tests each bool, sets only when true).
    if (lbIsPlayer)        { mIsPlayerFlags.SetBit(leGlobalRaceCarIndex); }        // @+0x938
    if (lbIsRivalAI)       { mIsRivalAIFlags.SetBit(leGlobalRaceCarIndex); }       // @+0x940
    if (lbIsNetwork)       { mIsNetworkFlags.SetBit(leGlobalRaceCarIndex); }       // @+0x948
    if (lbIsInCurrentMode) { mIsInCurrentModeFlags.SetBit(leGlobalRaceCarIndex); } // @+0x950
    if (lbIsDispersing)    { mIsDispersingFlags.SetBit(leGlobalRaceCarIndex); }    // @+0x958
    if (lbIsInRange)       { mIsInRangeFlags.SetBit(leGlobalRaceCarIndex); }       // @+0x960
}

    // DWARF :512, body in this header (its tripwire bakes h:1444; no ARTIST or PS3 out-of-line copy:
    // every caller inlines it, e.g. BrnWorldIO::UpdateOutputBuffer::GetPlayerGlobalRaceCarIndex 0x823B6EF8).
    inline EGlobalRaceCarIndex RCEntityGlobalRaceCarOutputInterface::GetPlayerGlobalRaceCarIndex() const
    {
        CGS_ASSERT_AT(mePlayerGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID,
            "Player car index hasn't been set", BRN_RCEMOI_H_ASSERT_FILE, 1444);
        return mePlayerGlobalRaceCarIndex;   // @+0x968
    }

// ⭐ [hud H3b tracking slice 2026-08-25] the five per-index READ accessors the satnav 199
// producer (GameBridgeWorldToGui.cpp) walks. Same declared-only ledger entries as their
// siblings above (:516/:520/:524/:532/:536); each is the interface's bounds-checked array
// read, the inlined asm shape the bridge's X360 caller carries at its call sites
// (lvx128 16*idx / stdx 8*idx / lfsx 4*idx with the paired range asserts).
// GetRaceCarPosition, GetRaceCarAt and GetWorldRegion: ARTIST expands every call (all in BridgeWorldVehicleDataToGui 0x823E5768) and has no copy.
__forceinline Vector3 RCEntityGlobalRaceCarOutputInterface::GetRaceCarPosition(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1452);
    CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1453);
    return maRaceCarPositions[leGlobalRaceCarIndex];        // 16*idx @+0
}

inline f32 RCEntityGlobalRaceCarOutputInterface::GetRaceCarSpeed(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1502);
    CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1503);
    return mafRaceCarSpeeds[leGlobalRaceCarIndex];          // 4*(idx+490) @+0x7A8
}

inline CgsID RCEntityGlobalRaceCarOutputInterface::GetRivalId(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1472);
    CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1473);
    return maRivalIds[leGlobalRaceCarIndex];                // 8*(idx+175) @+0x578
}

inline CgsID RCEntityGlobalRaceCarOutputInterface::GetCarModelId(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,
        "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1482 /* ARTIST 0x823A7C6C */);

    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT,
        "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1483 /* ARTIST 0x823A7C90 */);

    return maCarModelIds[leGlobalRaceCarIndex];             // 8*(idx+210) @+0x690
}

// The bit-array copy accessor (:579): the 199 producer's set-bit walk reads through it.
inline CgsContainers::BitArray<35u> RCEntityGlobalRaceCarOutputInterface::GetGlobalRaceCarBitArray() const
{
    return mGlobalRaceCarIndices;                           // @+0x930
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

// ============================================================================
// X360 0x82310570 -- GetGlobalRaceCarIndex(EActiveRaceCarIndex). Bounds-checks the
// active index in [0,8), then linearly scans maeActiveRaceCarIndices for the first
// entry equal to the requested active index, returning that slot's global index (the
// loop counter) -- or E_GLOBAL_RACE_CAR_INDEX_INVALID(-1) if none of the 35 slots
// match. (Truncated export name: "GetGlob".)
// ============================================================================
inline EGlobalRaceCarIndex RCEntityGlobalRaceCarOutputInterface::GetGlobalRaceCarIndex(
        EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    // Header asserts :1522 / :1523 (ARTIST 0x82310594 / 0x823105B8); the loop's `++` is DWARF's header-inline
    // enum operator (BurnoutConstants.h:84, its own assert after the increment).
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,     "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1522);
    CGS_ASSERT_AT(leActiveRaceCarIndex <  E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1523);

    for (EGlobalRaceCarIndex leGlobalRaceCarIndex = E_GLOBAL_RACE_CAR_INDEX_0;
         leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT; ++leGlobalRaceCarIndex)
    {
        if (maeActiveRaceCarIndices[leGlobalRaceCarIndex] == leActiveRaceCarIndex)
        {
            return leGlobalRaceCarIndex;
        }
    }
    return E_GLOBAL_RACE_CAR_INDEX_INVALID;
}

__forceinline Vector3 RCEntityGlobalRaceCarOutputInterface::GetRaceCarAt(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1462);
    CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1463);
    return maRaceCarAts[leGlobalRaceCarIndex];              // 16*(idx+35) @+0x230
}

__forceinline BrnWorld::WorldRegion RCEntityGlobalRaceCarOutputInterface::GetWorldRegion(
        EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0, "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1492);
    CGS_ASSERT_AT(leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1493);
    return maRaceCarWorldRegions[leGlobalRaceCarIndex];     // 8*(idx+140) @+0x460
}

// ============================================================================
// X360 0x823B1F78 -- IsPlayer(EGlobalRaceCarIndex). Bounds-checks the global index in
// [0,35) and returns the per-car bit out of mIsPlayerFlags (BitArray<35> @+0x938).
// The asm's inlined `(1 << (idx & 63)) & field[idx>>6]` is BitArray::IsBitSet.
// ============================================================================
inline bool RCEntityGlobalRaceCarOutputInterface::IsPlayer(EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,     "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1558);
    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1559);
    return mIsPlayerFlags.IsBitSet(static_cast<u32>(leGlobalRaceCarIndex));
}

// X360 0x823B20C8 -- IsRivalAI(EGlobalRaceCarIndex): per-car bit of mIsRivalAIFlags (@+0x940).
inline bool RCEntityGlobalRaceCarOutputInterface::IsRivalAI(EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,     "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1568);
    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1569);
    return mIsRivalAIFlags.IsBitSet(static_cast<u32>(leGlobalRaceCarIndex));
}

// X360 0x823B2218 -- IsNetwork(EGlobalRaceCarIndex): per-car bit of mIsNetworkFlags (@+0x948).
inline bool RCEntityGlobalRaceCarOutputInterface::IsNetwork(EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,     "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1589);
    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1590);
    return mIsNetworkFlags.IsBitSet(static_cast<u32>(leGlobalRaceCarIndex));
}

// X360 0x8231CAF8 -- IsInRange(EGlobalRaceCarIndex): per-car bit of mIsInRangeFlags (@+0x960).
inline bool RCEntityGlobalRaceCarOutputInterface::IsInRange(EGlobalRaceCarIndex leGlobalRaceCarIndex) const
{
    CGS_ASSERT_AT(leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0,     "leGlobalRaceCarIndex >= E_GLOBAL_RACE_CAR_INDEX_0", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1620);
    CGS_ASSERT_AT(leGlobalRaceCarIndex <  E_GLOBAL_RACE_CAR_INDEX_COUNT, "leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT", KAC_BRN_RACE_CAR_ENTITY_MODULE_OUTPUT_INTERFACE_ASSERT_FILE, 1621);
    return mIsInRangeFlags.IsBitSet(static_cast<u32>(leGlobalRaceCarIndex));
}
}
}
