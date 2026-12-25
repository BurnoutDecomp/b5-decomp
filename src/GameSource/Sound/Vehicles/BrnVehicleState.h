#ifndef BRN_SOUND_VEHICLES_VEHICLE_STATE_H
#define BRN_SOUND_VEHICLES_VEHICLE_STATE_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include <cstring>   // strcmp (GetEngineComponentName's assert)

// ARTIST82FFB830: the Sound menu and both world/sound loading chains share this cell.
extern s32 KI_PRINT_CAR_LOADING_STATES;
#include "GameSource/Sound/Module/LogicModule/BrnState.h"                 // BrnState (the DWARF base)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"  // BrnPhysics::Vehicle::RaceCarState
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"                   // CgsSound::Utils::DataPoint<bool>
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attribute::Key
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // BoostOutputInfo

// =============================================================================
// BrnSound::Vehicles::VehicleState
//   GameSource/Sound/Vehicles/BrnVehicleState.h (DWARF home) +
//   GameSource/Sound/Vehicles/BrnVehicleState.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX + the DecFIGS DWARF.
//
// (2026-08-25, audio-faithfulness wave 5 RECONCILIATION): this header used to model
// VehicleState as a NAMESPACE hosting AttachInfo -- but the DWARF
// (BrnVehicleState.h:41) is unambiguous:
//   struct BrnSound::Vehicles::VehicleState : public BrnSound::Logic::BrnState
// with EEngineComponentType (:48) and AttachInfo (:137) NESTED, and
// GetEngineComponentName/GetEngineComponentKey as CONST MEMBERS (:191/:200). The
// same class also had a SECOND rival definition inside GameShared CgsState.h
// (struct : State direct, ctor-derived numeric member names). Both are folded
// here; the ctor-derived tail decodes EXACTLY onto the DWARF names:
//   +96    mVehiclePhysicsData   (ctor: RaceCarState::Clear @0x8229FFC8)
//   +1216  mAttachInfo           (the old mi1216/mi1220/mu1224 = asset/index/token)
//   +1232  mVehicleBoostInfo     (BoostOutputInfo, 36B -- untouched by the ctor)
//   +1268  mcaEngineComponentName[2][13] (ctor zeroes byte 1268 + 1281 = the two
//          strings' first chars)
//   +1296  mEngineComponentKey[2] (8-byte elements -- the old mu1296/mu1304; the
//          PhysicsControl (type+0xA2)*8 walk lands exactly here: 0xA2*8 == 0x510)
//   +1312  mfMaxRpm              (the old mf1312)
//   +1316  mbCollisionOccuredFlag
//   +1317  bIsRaceCarActive      (DataPoint<bool>, the old mu1317/mu1318 pair)
//
// LAYOUT NOTE (X360 32-bit vs host 64-bit): members are pinned BY NAME + SEQUENCE;
// the console offsets above are comments, not asserted.
// =============================================================================

namespace BrnResource { struct VehicleListEntry; }

namespace BrnSound
{
namespace Vehicles
{

// VehicleData is the sound-side name for the RaceCarState snapshot published by
// the vehicle manager. The X360 producer copies exactly that 1120-byte record and
// every sound consumer reads its named RaceCarState fields.
typedef BrnPhysics::Vehicle::RaceCarState VehicleData;

// DWARF BrnVehicleState.h:41. The per-vehicle engine-sound state.
struct VehicleState : public BrnSound::Logic::BrnState
{
    // DWARF BrnVehicleState.h:48 (nested). The engine-component selector.
    enum EEngineComponentType
    {
        E_ENGINE    = 0,
        E_EXHAUST   = 1,
        E_MAX_TYPES = 2,
    };

    // BrnVehicleState.h (assert-cited region). Upper bound for the active-race-car
    // index the attach path validates against (cmpwi r30, 8). The assert text is
    // "liVehicleIndex >= 0 && liVehicleIndex < static_cast<int32_t>(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)".
    static const s32 KI_MAX_ACTIVE_RACE_CARS = 8;

    // DWARF BrnVehicleState.h:137 (NESTED -- the old namespace-hosted copy folded
    // in; :275/:276 assert sites). The per-attach record.
    struct AttachInfo
    {
        // BY NAME. The vehicle asset being attached (asserted non-null @:276;
        // DWARF :149 `const VehicleListEntry*`, held opaque). 4-byte pointer on
        // X360; widened on host.
        const BrnResource::VehicleListEntry* mpVehicleAsset;

        // The active-race-car index (asserted [0, KI_MAX_ACTIVE_RACE_CARS) @:275). DWARF :150 int32_t.
        s32 miVehicleIndex;

        // The 64-bit attach token (std-store; full 8 bytes on X360; DWARF :151 CgsID).
        CgsID mAssetID;

        // @ 0x82681FC8 -- validate the index and asset, then store all three fields.
        // DWARF BrnVehicleState.h:143: Construct(CgsID, const VehicleListEntry *, int32_t), returns void
        // (ARTIST leaves r3 alone).
        void Construct( CgsID lVehicleID, const BrnResource::VehicleListEntry* lpVehicleAsset, s32 liVehicleIndex );

        // DWARF BrnVehicleState.h:146 (no out-of-line ARTIST symbol; inlined into
        // VehicleState::Clear, whose stores run +4, +8, +0 at 0x826982F0..0x826982F8 -- the
        // same order Construct stores in).
        void Clear()
        {
            miVehicleIndex = 0;
            mAssetID   = 0;
            mpVehicleAsset = 0;
        }
    };

    // @ 0x826C9E70 (was homed in the GameShared CgsState.cpp rival). Clears the
    // physics blob via RaceCarState::Clear and seeds the tail fields. Bodied in
    // BrnVehicleState.cpp.
    VehicleState();

    // BrnVehicleState.cpp:238/62/254.  Attach is the base State forwarder;
    // UpdateParams refreshes the live vehicle/boost snapshots and watches for a
    // streamed-asset replacement; Detach performs the console's attached-only
    // transition before clearing the vehicle-specific payload.
    virtual void Attach(void* apvAttachment);
    virtual void UpdateParams(f32 af32DeltaTime);
    virtual bool Detach();

    // DWARF :191, header-inline: ARTIST has an out-of-line copy (0x82681F38) whose assert names this header at
    // line 193 (the XDK's inlined strcmp loop against the empty string, 0x82681F60..0x82681F88); the name is
    // the 13-byte row (mulli 0xD) of mcaEngineComponentName.
    const char* GetEngineComponentName( EEngineComponentType aeComponentType ) const
    {
        CGS_ASSERT_AT(strcmp(&mcaEngineComponentName[aeComponentType][0], "") != 0,
            "strcmp(&mcaEngineComponentName[leComponentType][0],\"\") != 0",
            "..\\..\\..\\GameSource\\Sound/Vehicles/BrnVehicleState.h", 193);
        return &mcaEngineComponentName[aeComponentType][0];
    }

    // DWARF :200, header-inline: ARTIST has no out-of-line copy; PhysicsControl::GetEngineComponentKey
    // 0x82682D10 inlines it with this header's assert at line 202 (0x82682D64) on the array address
    // (`addic. r11,r31,0x510`), then the 8-byte indexed load.
    u64 GetEngineComponentKey( EEngineComponentType aeComponentType ) const
    {
        CGS_ASSERT_AT(mEngineComponentKey != 0, "mEngineComponentKey != 0",
            "..\\..\\..\\GameSource\\Sound/Vehicles/BrnVehicleState.h", 202);
        return mEngineComponentKey[aeComponentType];
    }

    BrnPhysics::Vehicle::RaceCarState* GetVehicleData() { return &mVehiclePhysicsData; }
    const BrnPhysics::Vehicle::RaceCarState* GetVehicleData() const { return &mVehiclePhysicsData; }
    const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* GetBoostInfo() const { return &mVehicleBoostInfo; }
    u64 GetAttribKey() const { return mVehiclePhysicsData.mCarAssetAttribKey; }
    u8 GetVehicleIndex() const { return static_cast<u8>(mAttachInfo.miVehicleIndex); }
    f32 GetMaxRPM() const { return mfMaxRpm; }
    void SetCollisionOccured(bool abOccurred) { mbCollisionOccuredFlag = abOccurred; }
    bool GetCollisionOccured() const { return mbCollisionOccuredFlag; }
    AttachInfo GetAttachInfo() const { return mAttachInfo; }
    virtual bool IsAttachedToThis(void* apvAttachment);

    // ---- members (DWARF order/names; console offsets in the banner) ----
protected:
    // DWARF :169 `VehicleData mVehiclePhysicsData` -- modelled as its leading
    // RaceCarState (see the VehicleData FLAG above).
    BrnPhysics::Vehicle::RaceCarState mVehiclePhysicsData;   // +96

    // DWARF :171.
    AttachInfo mAttachInfo;                                  // +1216

    // DWARF :173 `BoostInfo mVehicleBoostInfo` (BoostInfo = BoostOutputInfo,
    // BrnSoundLogicSharedIO.h:49): the world's 36-byte record, whose Construct ARTIST inlines into the attach paths.
    BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo mVehicleBoostInfo;   // +1232

    // DWARF :175. The two component-name strings (engine / exhaust).
    char mcaEngineComponentName[2][13];                      // +1268

    // DWARF :176 `Attribute::Key[2]`: the console elements stride 8 (keys at +1296 / +1304), read whole
    // by ARTIST (PhysicsControl::GetEngineComponentKey 0x82682D84 `ldx`, the two std stores of
    // VehicleState::Clear 0x826982C0), so each element is the 64-bit key.
    u64 mEngineComponentKey[2];                              // +1296

    // DWARF :177.
    f32 mfMaxRpm;                                            // +1312

private:
    // DWARF :181.
    bool mbCollisionOccuredFlag;                             // +1316

    // DWARF :183.
    CgsSound::Utils::DataPoint<bool> bIsRaceCarActive;       // +1317

    void Clear();
};

} // namespace Vehicles
} // namespace BrnSound

#ifndef CGS_ARTIST_BRNVEHICLESTATE_H_FILE
#define CGS_ARTIST_BRNVEHICLESTATE_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/BrnVehicleState.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnSound { namespace Vehicles {
// The original body is a header inline (its asserts name BrnVehicleState.h:275/276); ARTIST
// stores the index, the token, then the asset (0x8268203C..0x82682044).
inline void VehicleState::AttachInfo::Construct(
    CgsID lVehicleID, const BrnResource::VehicleListEntry* lpVehicleAsset, s32 liVehicleIndex )
{
    // Signed bounds check -- the X360 compares as a signed int (blt/cmpwi).
    CGS_ASSERT_AT(
        liVehicleIndex >= 0 && liVehicleIndex < static_cast<s32>(KI_MAX_ACTIVE_RACE_CARS),
        "liVehicleIndex >= 0 && liVehicleIndex < static_cast<int32_t>(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)",
            CGS_ARTIST_BRNVEHICLESTATE_H_FILE, 275);


    CGS_ASSERT_AT(lpVehicleAsset != 0, "lpVehicleAsset", CGS_ARTIST_BRNVEHICLESTATE_H_FILE, 276);

    miVehicleIndex = liVehicleIndex; // stw r30, 0x04
    mAssetID       = lVehicleID;     // std r27, 0x08
    mpVehicleAsset = lpVehicleAsset; // stw r28, 0x00
}
}}

#endif // BRN_SOUND_VEHICLES_VEHICLE_STATE_H
