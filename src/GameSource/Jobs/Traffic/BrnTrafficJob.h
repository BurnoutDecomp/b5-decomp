#pragma once

// GameSource/Jobs/Traffic/BrnTrafficJob.h
//
// BrnTraffic::TrafficJobStub -- the per-frame traffic vehicle-update job wrapper. It owns
// an EA::Jobs::Job by value, a snapshot of the job parameters (TrafficJobData), and the
// output physical-request list the worker fills; TrafficEntityModule::UpdateVehicles fills a
// JobParams block and calls Execute, which wires + submits the job to the process-wide
// scheduler. Layout / member NAMES from the DecFIGS DWARF (BrnTrafficJob.h:50), byte offsets
// pinned by Execute @0x82752CB0:
//   +0x000 mbRunningJob         (bool)                       -- h:76
//   +0x010 mJob                 (EA::Jobs::Job, 848B)        -- h:77
//   +0x380 mJobData             (TrafficJobData, 160B live in a 256B reserved slot) -- h:78
//   +0x480 mNewPhysicalRequests (PhysicalRequestInfoList)    -- h:81
// (X360 32-bit member offsets are NOT preserved on the 64-bit PC compile; the embedded
//  Job/list widen -- shape-faithful, matching the committed Job header policy.)

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/eajobs/job.h"                    // EA::Jobs::Job (embedded by value, mEntryPoint public)
#include "SDKs/EATech/eajobs/job_types.h"              // EA::Jobs::Param
#include "GameShared/GameClasses/Numeric/CgsRandom.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficParam.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficRaceCarCache.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"
#include "GameSource/Jobs/Traffic/Traffic.h"           // TrafficJobData, TrafficJobEntry
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h" // BrnTraffic::PhysicalRequestInfoList

namespace BrnTraffic {

// DWARF BrnTrafficJob.h:50.
struct TrafficJobStub
{
public:
    // DWARF BrnTrafficJob.h:50 declares no constructor: it is implicit, so ARTIST's TrafficEntityModule constructor
    // (0x827E48E0..0x827E4914) default-constructs mJob and the request list and writes neither mbRunningJob nor anything else.
    void Construct();                                       // h:55
    void Destruct();                                        // h:59
    // @0x82752CB0 -- wire the embedded job at TrafficJobEntry over a snapshot of lpParams and
    // submit it to the scheduler.
    void Execute(JobParams* lpParams);                     // h:63
    void WaitOn();                                          // h:67
    // DWARF h:71. ARTIST inlines the assert at 0x8274C598, 0x8274C5F0 and 0x8274C658.
    PhysicalRequestInfoList* GetNewPhysicalRequests()
    {
        CGS_ASSERT_AT(!mbRunningJob, "!mbRunningJob", "..\\..\\..\\GameSource\\Jobs/Traffic/BrnTrafficJob.h", 97);
        return &mNewPhysicalRequests;
    }

private:
    bool                    mbRunningJob;          // +0x000  h:76
    // (padding to 16-align the embedded Job)
    EA::Jobs::Job           mJob;                  // +0x010  h:77
    TrafficJobData          mJobData;              // +0x380  h:78 (160B live / 256B slot)
    PhysicalRequestInfoList mNewPhysicalRequests;  // +0x480  h:81
};

} // namespace BrnTraffic
