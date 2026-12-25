#pragma once

// Vehicle-physics constants/enums. Recovered from the DecFIGS DWARF.
#include "types.hpp"
#include "BrnCommonTypes.h"  // VecFloat
#include "GameSource/World/BrnWorldSharedConstants.h"   // as in LegacySrc; ARTIST's start-up order has its two constants just before this header's

namespace BrnPhysics
{
namespace Vehicle
{
    const u8 ku8MaxNumRaceCars = 8;   // DWARF BrnVehicleConstants.h:29

    // Surface-property bank (DecFIGS BrnVehicleConstants.h/.cpp; Breaker globals
    // byte_82FB7DF0, dword_82F2A10C, unk_82FB8DE0/8890/8BD0 and byte_82FB7DF4).
    // ReadSurfaceProperties replaces the three vector tables and water flags from the
    // live AttribSys surface list. Breaker statically seeds all vector lanes to zero and
    // the used-surface count to 20.
    const s32 KI_MAX_NUM_SURFACES = 32;
    extern bool     gbReadSurfaceProperties;
    extern s32      KI_NUM_USED_SURFACES;
    extern VecFloat KAVF_SURFACE_ROUGHNESS[KI_MAX_NUM_SURFACES];
    extern VecFloat KAVF_SURFACE_GRIP[KI_MAX_NUM_SURFACES];
    extern VecFloat KAVF_SURFACE_LINEAR_DRAG[KI_MAX_NUM_SURFACES];
    extern bool     KAB_SURFACE_IS_WATER[KI_MAX_NUM_SURFACES];

    // GRAVITY -- what actually accelerates a Burnout race car downward. [V] 2026-08-03.
    //
    // A race car is a BrnPhysics::ExternalPhysicsBody: the game integrates it ITSELF and only
    // publishes the pose to rw::physics. So the rw::physics SimulationParams::mGravity that
    // PhysicsModule::Prepare stage 3 builds -- (0, -9.81, 0) -- is NOT what moves it, and
    // ExternalPhysicsBody::CalculateNewVelocity @0x825A1B10 (which applies the force/impulse
    // accumulators) loads no constants at all. Gravity never enters the force accumulator.
    //
    // It is applied DIRECTLY to the body's linear velocity, once per car per frame, by
    // VehicleManager::ReadUpdatedBodies @0x82619A10, immediately before IntegrateTransform:
    //     lvx128    v0, r0, r15          ; r15 = &<this constant, splatted>
    //     vmulfp128 v13, v0, v127        ; g * dt
    //     lvx128    v0, r0, r10          ; r10 = &mBody.mLinearVelocity   (vehicle+0x50)
    //     vspltw    v0, v0, 1            ; .y
    //     vsubfp    v0, v0, v13          ; y - g*dt
    //     vrlimi128 v12, v0, 4, 0
    //     stvx128   v0, r0, r10
    //     bl        ExternalPhysicsBody::IntegrateTransform
    // i.e. **mLinearVelocity.y -= KF_GRAVITY * dt**, skipped entirely when the vehicle's frozen
    // byte (VehiclePhysics +0x70) is set. PhysicalTrafficManager::ReadUpdatedBodies @0x825EF608
    // does the identical thing for traffic. The same constant is also the suspension-stiffness
    // term: UpdateSuspensionSprings computes k = massOnSpring * g / restDisplacement, and the
    // DecFIGS DWARF names that local **lvfGravity** (VehiclePhysics.cpp:3202) -- which is what
    // identifies this slot by NAME and not merely by value.
    //
    // WHY FIVE WAVES OF LITERAL SCANS MISSED IT. On the X360 the value lives in a .data slot
    // (unk_82FB9160) that reads **all zeros in the image**; it is filled at static-init time by a
    // tiny unexported, IDA-unmarked initialiser at 0x82C5B128 that splats the .rdata scalar
    // flt_8208F83C. Read out of the IDB with headless IDA: flt_8208F83C == 0x411CF5C3 ==
    // 9.81000042f. No use site contains the literal, so "a scan of the export set for 9.81 finds
    // nothing in the vehicle chain" was a TRUE statement about the export set and a FALSE
    // conclusion about the game. (Console storage is a splatted VecFloat; the datum is the scalar.)
    // KF_GRAVITY / KVF_GRAVITY now live at their DWARF home, VehiclePhysics/VehiclePhysics.h:48 / :49.

    // DE-DUPLICATED HERE 2026-08-03 (task #113). The EntityId owner-type byte (bits 24..31) that
    // the traffic/articulation code asserts for physics-traffic ids ("...GetOwner() ==
    // BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", value 2). It was defined TWICE at BrnPhysics::Vehicle
    // namespace scope -- BrnPhysicalTrafficManager.h:272 and BrnArticulatedJoint.h:42 -- each with a
    // comment saying it mirrored the other. Harmless while the two headers could never meet; a hard
    // C2374/C2086 the moment the ArticulatedJointPool de-fork made them meet. One owner now, and
    // this is the header the DWARF already homes the vehicle constants in.
    // FLAG (unchanged from both old comments): the full BrnWorld::EEntityType enum is owned by the
    // World module; only the one value these TUs use is reproduced.
    const u32 KU_ENTITYTYPE_TRAFFIC_VEHICLE = 2;

    // Severity/kind of a vehicle-vs-vehicle impact.
    enum EImpactType : s32
    {
        E_IMPACT_NONE         = 0,
        E_IMPACT_TRADING_PAINT = 1,
        E_IMPACT_NUDGE        = 2,
        E_IMPACT_SLAM         = 3,
        E_IMPACT_SHUNT        = 4,
        E_IMPACT_BOOST_SLAM   = 5,
        E_IMPACT_BOOST_SHUNT  = 6,
        E_IMPACT_GRINDING     = 7,
        E_IMPACT_RUBBING      = 8,
        E_IMPACT_COUNT        = 9
    };

    // Who-hit-whom classification of a race-car-vs-race-car impact (DWARF BrnVehicleConstants.h).
    // Used by the takedown classifier (VehicleManager::RaceCarResponseInfo::meImpactSitutation).
    enum EImpactSituation
    {
        E_IMPACT_SITUATION_INVALID     = -1,
        E_IMPACT_SITUATION_PLAYER_ON_AI = 0,
        E_IMPACT_SITUATION_AI_ON_PLAYER = 1,
        E_IMPACT_SITUATION_AI_ON_AI    = 2,
        E_IMPACT_SITUATION_NETWORK     = 3,
        E_IMPACT_SITUATION_COUNT       = 4,
    };

    // Lifecycle state of a traffic vehicle.
    enum ETrafficType : s32
    {
        E_TRAFFIC_TYPE_POTENTIAL = 0,
        E_TRAFFIC_TYPE_CRASHING  = 1,
        E_TRAFFIC_TYPE_PHYSICAL  = 2,
        E_TRAFFIC_TYPE_SLAMMED   = 3,
        E_TRAFFIC_TYPE_COUNT     = 4
    };

    // How a traffic vehicle was made to crash. DWARF home BrnTrafficPhysicsConstants.h:32;
    // homed here additively alongside its sibling ETrafficType (the project already keeps
    // the vehicle traffic enums in BrnVehicleConstants.h rather than forking a new header).
    // ADDITIVE GROW (flagged by Vehicle-events group): new enum, no change to existing types.
    // Plain (un-fixed) enum per the DWARF; the X360 copies it as a 4-byte word. Top enumerator
    // 255 forces an int-width underlying type, matching the 4-byte field stride in
    // TrafficSlammedEvent.
    enum eCrashTrafficType
    {
        eCrashTrafficType_Standard    = 0,
        eCrashTrafficType_Checked     = 1,
        eCrashTrafficType_Spontaneous = 2,
        eCrashTrafficType_Slammed     = 3,
        eCrashTrafficType_Invalid     = 255
    };

    // The RaceCarTrafficImpactResponse bit flags
    // DecideOutcomeOfRaceCarTrafficContact @0x825C70A0 writes and
    // HandleRaceCarTrafficCarPotentialContact @0x8263FA50 dispatches on. The console's own
    // assert string at BrnVehicleManager.cpp:7836 names the family and the mask
    // ("E_RCTIR_CRASH_TRAFFIC", "E_RCTIR_TRAFFIC_MASK"); the VALUES are asm-literal:
    //     &1  (`clrlwi r11,r25,31` / `clrrwi`)            -> the RACE CAR crashes
    //     &2  (`rlwinm r24,r25,0,30,30`)                  -> the TRAFFIC car crashes
    //     &4  (`rlwinm r11,r25,0,29,29`)                  -> the TRAFFIC car is slammed
    //     &8  (`rlwinm r27,r25,0,28,28`)                  -> the TRAFFIC car is checked
    //     mask 0x1E (`rlwinm r11,r11,0,27,30`)            -> at most one traffic bit may be set
    // ADDITIVE GROW: the DWARF does not carry this enum (it is a BrnVehicleManager.cpp-local
    // family on PS3 too), so these are named constants rather than an invented enum type -- the
    // console stores the word as a plain uint32_t.
    const u32 KU_RCTIR_CRASH_RACECAR = 1u;
    const u32 KU_RCTIR_CRASH_TRAFFIC = 2u;
    const u32 KU_RCTIR_SLAM_TRAFFIC  = 4u;
    const u32 KU_RCTIR_CHECK_TRAFFIC = 8u;
    const u32 KU_RCTIR_TRAFFIC_MASK  = 0x1Eu;

    // DWARF BrnVehicleConstants.h:85..:96. ARTIST's second physics unity holds the eight its code names at 0x8208F628..0x8208F644.
    const f32 kfVehicleDefaultAngularDrag                  = 1.0e-5f;     // 0x8208F628
    const f32 kfVehicleDefaultLinearDrag                   = 1.0e-5f;     // 0x8208F62C
    const f32 kfVehicleDefaultMaxLinearVelocity            = 120000.0f;   // 0x8208F630
    const f32 kfVehicleDefaultMaxAngularVelocity           = 30.0f;       // 0x8208F634
    const f32 kfTrafficVehicleDefaultAngularDrag           = 0.0f;        // 0x8208F638
    const f32 kfTrafficVehicleDefaultLinearDrag            = 0.0f;        // 0x8208F63C
    const f32 kfTrafficVehicleDefaultMaxLinearDisplacement  = 2000.0f;    // 0x8208F640
    const f32 kfTrafficVehicleDefaultMaxAngularDisplacement = 5.0f;       // 0x8208F644

    // DWARF BrnVehicleConstants.h:81, padded onto a vehicle's half extent before its triangle-cache inner radius is
    // taken (VehicleManager::UpdateTriangleCache 0x82615D70, PhysicalTrafficManager::UpdateTriangleCache 0x825EE7E8,
    // both `vaddfp` with 0x82FB91D0). Filled by 0x82C5A470 (1.0f, 0x82001C98).
    const VecFloat kvfVehicleTriangleCachePadding(1.0f);

    // DWARF BrnVehicleConstants.h:101, the scale GetSurfaceRoughness 0x825D5328 applies (0x82FB9220). Filled by the next
    // initialiser in ARTIST's table (0x82CD1534), 0.2f.
    const VecFloat KVF_MAX_ROUGHNESS(0.2f);

    // KVF_MAX_BUCKLE_ANGLE_CRASHING, KVF_MAX_BUCKLE_ANGLE_DRIVING and KAVF_WHEEL_TWIST_DIRECTIONS are
    // BrnSimpleVehiclePhysics.cpp's own (DWARF BrnSimpleVehiclePhysics.cpp:642 / :643 / :644), not a header's.
}
}
