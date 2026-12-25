#ifndef BRN_WORLD_SHARED_CONSTANTS_H
#define BRN_WORLD_SHARED_CONSTANTS_H

#include "types.hpp"
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"   // VecFloat (KVF_BLURRED_WHEEL_VELOCITY)
#include "rw/math/fpu/constants.h"   // rw::math::fpu::MAX_FLOAT (KF_INVALID_DISTANCE)

// =============================================================================
// BrnWorldSharedConstants.h  (OWNING HEADER for the BrnWorld race-car population limits)
//
// DWARF home: GameSource/World/BrnWorldSharedConstants.h (references/DecFIGS/dwarfdump/...,
// :32-:35). MINIMAL OWNING SLICE, landed 2026-09-02 (rival-spawn wave R) because
// RaceEventData::GetStartGridSlot's console assert names KI_MAX_RIVALS_IN_MODE verbatim
// ("muStartGridCount <= (uint32_t)KI_MAX_RIVALS_IN_MODE", BrnRaceEventData.h:1166, compared
// as `cmplwi r11, 7` @0x823294B4) and GameModeParams' start-location accessors name
// KI_MAX_ACTIVE_RACE_CARS ("liOpponentIndex >= 0 && liOpponentIndex <
// BrnWorld::KI_MAX_ACTIVE_RACE_CARS", BrnGameModeParams.h:1177/:1185, `cmpwi r30, 8`).
//
// [!] ONLY THE TWO CONSTANTS NOTHING ELSE OWNS ARE DEFINED HERE. The DWARF file's neighbours
// KI_MAX_ACTIVE_RACE_CARS (:32, == 8) and KI_MAX_OUT_OF_RANGE_RACE_CARS (:35, == 35) were
// already defined in namespace BrnWorld by earlier slices -- GameSource/World/CrashModule/
// SharedIO/BrnCrashModuleNetworkIOInterfaces.h:15 and GameSource/World/AI/SharedIO/
// BrnAICarOutputInterface.h:40 respectively -- and redefining them here is a C2374 in any TU
// that sees both. Consolidating those two into this owner is a separate, cross-TU move; until
// then they stay where they are. The remaining DWARF constants (KI_INVALID_OPPONENT,
// KU_MAX_LAPS, ...) grow here when a caller needs them. Single owner -- do not fork.
// =============================================================================

namespace BrnWorld
{
    const s32 KI_MAX_RIVALS_IN_MODE  = 7;    // DWARF :33 -- Array<OpponentData,7> / the start-grid table width
    const s32 KI_MAX_RIVALS_IN_WORLD = 34;   // DWARF :34
    const s32 KI_INVALID_RIVAL       = -1;   // DWARF :38

    // DWARF :48 (PS3 value FLT_MAX). Initialised from rwmath's MAX_FLOAT (the LegacySrc idiom,
    // `RwMath::MAX_FLOAT`): the XDK folds the value but places a const initialised from another
    // const in the TU's .data, read directly -- ARTIST's AI unity loads it from .data 0x82F302F4
    // (AICar::Construct 0x827926F0, OnModeStart, OnReachedCheckpoint 0x8278A6C0), not from a
    // literal pool.
    const f32 KF_INVALID_DISTANCE    = rw::math::fpu::MAX_FLOAT;
    const f32 KF_RACE_CAR_POST_RESET_INVULNERABLE_TIME = 2.0f;   // DWARF :53, 0x820C3B74

    // DWARF :83/:84. The wheel spin (rad/s) at which the blurred wheel is fully shown, and its reciprocal. ARTIST
    // 0x82C4B160 splats 30.0f (0x8201499C); 0x82C4B188 reads that vector back, divides 1.0f by its x and splats it.
    const rw::math::vpu::VecFloat KVF_BLURRED_WHEEL_VELOCITY(30.0f);
    const rw::math::vpu::VecFloat KVF_BLURRED_WHEEL_VELOCITY_RECIP(1.0f / static_cast<f32>(KVF_BLURRED_WHEEL_VELOCITY));
    const f32 KF_MIN_SPEED_FOR_AIR_MPH = 2.0f;   // DWARF :87, 0x82014644

    // [takedown wave 2026-09-02] Who drives an active race car. DWARF BrnWorldSharedConstants.h:101.
    // X360-attested by the SetPlayerCarDriverAction producers: DriveThruManager::SetPlayerCarDriver
    // @0x823867A0 posts 1 for "player driving" / 2 otherwise, and RaceCarEntityModule::HandleGameActions
    // @0x8230BE08 case 7 tests `== 1` for the entity-module (player) arm.
    enum CarControl
    {
        E_CAR_CONTROL_NONE          = 0,
        E_CAR_CONTROL_ENTITY_MODULE = 1,
        E_CAR_CONTROL_AI_MODULE     = 2,
    };
}

#endif // BRN_WORLD_SHARED_CONSTANTS_H
