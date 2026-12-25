#pragma once

// BrnTraffic::UpdateVehiclesJobParams (+ base BaseTrafficJobParams, JobProcess enum,
// JobParams union) -- the per-job parameter block handed to the traffic vehicle-update
// job (built by BrnTraffic::TrafficEntityModule::UpdateVehicles, consumed by the job).
//
// Layout + member NAMES are verbatim from the DecFIGS DWARF (TrafficCommon.h:52..182).
// Byte offsets are pinned by the X360 asm of UpdateVehiclesJobParams::Construct
// @ 0x82706E28 (store base = r31, displacement == true byte offset). The struct is
// non-polymorphic (first store is meProcess at +0; no vptr). mEffectRand is a
// by-value CgsNumeric::Random (sizeof 0x30, copied whole by the 6x ld/std loop).
// mBehaviourCentre is the native VectorIntrinsic register (stvx128 at +0x80).

#define CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\jobs\\traffic\\TrafficCommon.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"          // u32/u16/s8/f32/bool
#include "BrnCommonTypes.h"   // Vector4, Vector3, Matrix44Affine
#include "GameSource/BurnoutConstants.h"  // EActiveRaceCarIndex
#include "GameShared/GameClasses/Numeric/CgsRandom.h"  // CgsNumeric::Random

// All five pointee types live in namespace BrnTraffic (Vehicle / VehicleTypeRuntime are
// `class`), and UpdateVehiclesJob dereferences all five, so they come in by real include.
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"            // Param / ParamTransform
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"     // RaceCarStateData
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"          // Vehicle / VehicleAxles
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h" // VehicleTypeRuntime

// -- opaque peripheral type (used only as a pointer here) -------------------------
namespace CgsDev { class DebugRenderStreamReader; }

namespace BrnTraffic {

using CgsNumeric::Random;

struct Hull;
// The output physical-request list the traffic job fills; real home is
// BrnTrafficMiscRuntimeClasses.h (Array<PhysicalRequestInfo,25>). Forward-declared here
// (only used by-pointer).
struct PhysicalRequestInfoList;

// DWARF TrafficCommon.h:52
enum JobProcess
{
    E_JOBPROCESS_UPDATE_VEHICLES = 0,
    E_JOBPROCESS_COUNT           = 1,
};

// DWARF TrafficCommon.h:69 -- sizeof 8, no vptr.
struct BaseTrafficJobParams
{
    void Construct(JobProcess leProcess, CgsDev::DebugRenderStreamReader* lpDebugStream);

    JobProcess               meProcess;      // +0x00
    CgsDev::DebugRenderStreamReader*  mpDebugStream;  // +0x04
};

// DWARF TrafficCommon.h:95 -- offsets pinned by Construct @ 0x82706E28.
struct CGS_ALIGN(16) UpdateVehiclesJobParams : public BaseTrafficJobParams
{
    void Construct(
        u32                       luBeginVehicle,
        u32                       luEndVehicle,
        Hull**                    lpapHulls,
        u16                       luNumHulls,
        const Param*              lpaParams,
        const ParamTransform*     lpaParamTransforms,
        Vehicle*                  lpaVehicles,
        Matrix44Affine*           lpaVehicleTransforms,
        VehicleAxles*             lpaVehicleAxles,
        const VehicleTypeRuntime* lpaVehicleRuntimeData,
        const RaceCarStateData*   lpRaceCarState,
        f32                       lfSimTimeStep,
        f32                       lfSimTimeSinceLastDecision,
        const Random*             lpEffectRand,
        EActiveRaceCarIndex       leLocalPlayerIndex,
        bool                      lbGameModeAllowsHardcoreSwerving,
        bool                      lbGameModeAllowsSwerving,
        bool                      lbDEBUGStopTrafficMoving,
        Vector3                   lvBehaviourCentre,
        f32                       lfCrashSliderFinalValue,
        CgsDev::DebugRenderStreamReader*  lpDebugStream);

    void SetOutputs(PhysicalRequestInfoList* lpOutNewPhysicalRequests);

    u16                       muBeginVehicle;                   // +0x08
    u16                       muEndVehicle;                     // +0x0A
    Hull**                    mpapHulls;                        // +0x0C
    u16                       muNumHulls;                       // +0x10
    const Param*              mpaParams;                        // +0x14
    const ParamTransform*     mpaParamTransforms;               // +0x18
    Vehicle*                  mpaVehicles;                      // +0x1C
    Matrix44Affine*           mpaVehicleTransforms;             // +0x20
    VehicleAxles*             mpaVehicleAxles;                  // +0x24
    const VehicleTypeRuntime* mpaVehicleRuntimeData;            // +0x28
    const RaceCarStateData*   mpRaceCarState;                   // +0x2C
    f32                       mfSimTimeStep;                    // +0x30
    f32                       mfSimTimeSinceLastDecision;       // +0x34
    // (+0x38..+0x3F padding to 16-align mEffectRand)
    Random                    mEffectRand;                      // +0x40 (sizeof 0x30)
    f32                       mfCrashSliderFinalValue;          // +0x70
    s8                        miLocalPlayerIndex;               // +0x74
    bool                      mbGameModeAllowsHardcoreSwerving; // +0x75
    bool                      mbGameModeAllowsSwerving;         // +0x76
    bool                      mbDEBUGStopTrafficMoving;         // +0x77
    // (+0x78..+0x7F padding to 16-align mBehaviourCentre)
    rw::math::vpu::VectorIntrinsic mBehaviourCentre;                 // +0x80 (16 bytes)
    PhysicalRequestInfoList*  mpOutNewPhysicalRequests;         // +0x90
};

// DWARF TrafficCommon.h:179
union JobParams
{
    JobProcess               meProcess;        // +0x00
    UpdateVehiclesJobParams  mUpdateVehicles;
};

// DWARF TrafficCommon.h:81, body at PS3 lines 202 / 203 (inlined into UpdateVehiclesJobParams::Construct).
inline void BaseTrafficJobParams::Construct(JobProcess leProcess, CgsDev::DebugRenderStreamReader* lpDebugStream)
{
    meProcess     = leProcess;
    mpDebugStream = lpDebugStream;
}

// BrnTraffic::UpdateVehiclesJobParams::Construct @ 0x82706E28. Fill the per-job
// parameter block for the traffic vehicle-update job (built by
// TrafficEntityModule::UpdateVehicles). Store-for-store from BURNOUT_X360_ARTIST.XEX:
// nine null-check asserts (in asm order) then the 24 field stores, with the union arm
// tagged E_JOBPROCESS_UPDATE_VEHICLES and the output-list pointer seeded null.

inline void UpdateVehiclesJobParams::Construct(
    u32                        luBeginVehicle,
    u32                        luEndVehicle,
    BrnTraffic::Hull**         lpapHulls,
    u16                        luNumHulls,
    const BrnTraffic::Param*   lpaParams,
    const BrnTraffic::ParamTransform* lpaParamTransforms,
    BrnTraffic::Vehicle*       lpaVehicles,
    Matrix44Affine*            lpaVehicleTransforms,
    BrnTraffic::VehicleAxles*  lpaVehicleAxles,
    const BrnTraffic::VehicleTypeRuntime* lpaVehicleRuntimeData,
    const BrnTraffic::RaceCarStateData*   lpRaceCarState,
    f32                        lfSimTimeStep,
    f32                        lfSimTimeSinceLastDecision,
    const BrnTraffic::Random*  lpEffectRand,
    EActiveRaceCarIndex        leLocalPlayerIndex,
    bool                       lbGameModeAllowsHardcoreSwerving,
    bool                       lbGameModeAllowsSwerving,
    bool                       lbDEBUGStopTrafficMoving,
    Vector3                    lvBehaviourCentre,
    f32                        lfCrashSliderFinalValue,
    CgsDev::DebugRenderStreamReader*   lpDebugStream)
{
    CGS_ASSERT_AT(lpapHulls,             "lpapHulls", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 237);
    CGS_ASSERT_AT(lpaParams,             "lpaParams", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 238);
    CGS_ASSERT_AT(lpaParamTransforms,    "lpaParamTransforms", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 239);
    CGS_ASSERT_AT(lpaVehicles,           "lpaVehicles", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 240);
    CGS_ASSERT_AT(lpaVehicleTransforms,  "lpaVehicleTransforms", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 241);
    CGS_ASSERT_AT(lpaVehicleAxles,       "lpaVehicleAxles", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 242);
    CGS_ASSERT_AT(lpaVehicleRuntimeData, "lpaVehicleRuntimeData", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 243);
    CGS_ASSERT_AT(lpRaceCarState,        "lpRaceCarState", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 244);
    CGS_ASSERT_AT(lpEffectRand,          "lpEffectRand", CGS_ARTIST_ABS_TRAFFICCOMMON_H_FILE, 245);

    BaseTrafficJobParams::Construct(E_JOBPROCESS_UPDATE_VEHICLES, lpDebugStream);

    muBeginVehicle                   = static_cast<u16>(luBeginVehicle);
    muEndVehicle                     = static_cast<u16>(luEndVehicle);
    mpapHulls                        = lpapHulls;
    muNumHulls                       = luNumHulls;

    mpaParams                        = lpaParams;
    mpaParamTransforms               = lpaParamTransforms;
    mpaVehicles                      = lpaVehicles;
    mpaVehicleTransforms             = lpaVehicleTransforms;
    mpaVehicleAxles                  = lpaVehicleAxles;
    mpaVehicleRuntimeData            = lpaVehicleRuntimeData;
    mpRaceCarState                   = lpRaceCarState;

    mfSimTimeStep                    = lfSimTimeStep;
    mfSimTimeSinceLastDecision       = lfSimTimeSinceLastDecision;

    mEffectRand                      = *lpEffectRand;

    miLocalPlayerIndex               = static_cast<s8>(leLocalPlayerIndex);
    mbGameModeAllowsHardcoreSwerving = lbGameModeAllowsHardcoreSwerving;
    mbGameModeAllowsSwerving         = lbGameModeAllowsSwerving;
    mbDEBUGStopTrafficMoving         = lbDEBUGStopTrafficMoving;
    // The X360 stores the whole 16-byte VMX register (stvx128 v127 @ +0x80); the source
    // behaviour-centre arrives in a vector register. Copy all four lanes (Vector3 and
    // Vector4 are both the 16-byte {x,y,z,w} VPU slot).
    mBehaviourCentre                 = lvBehaviourCentre.mV;
    mfCrashSliderFinalValue          = lfCrashSliderFinalValue;
    mpOutNewPhysicalRequests         = 0;
}

} // namespace BrnTraffic
