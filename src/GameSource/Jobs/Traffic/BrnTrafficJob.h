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
#include "GameSource/Jobs/Traffic/TrafficCommon.h"     // BrnTraffic::JobParams / UpdateVehiclesJobParams
#include "GameSource/Jobs/Traffic/BrnUpdateVehiclesJob.h" // BrnTraffic::UpdateVehiclesJob (embedded by value)
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficMiscRuntimeClasses.h" // BrnTraffic::PhysicalRequestInfoList

// DWARF Traffic.h:28. The snapshot of the job parameter block the worker reads. On the X360
// it lives in a fixed 256-byte reserved slot (SetData is handed 0x100); the live UpdateVehicles
// arm is 160 bytes (== sizeof(UpdateVehiclesJobParams)).
// Global scope: the DWARF dump of Traffic.h prints `struct TrafficJobData` with no namespace, beside the
// header's global `_binary_Traffic_elf_start` / `_size` declarations (:52 / :53), while the dumps of
// BrnTrafficJob.h print `struct BrnTraffic::TrafficJobStub`.
struct CGS_ALIGN(128) TrafficJobData
{
    BrnTraffic::JobParams mParams;    // Traffic.h:31
};

namespace BrnTraffic {

// GameSource/Jobs/Traffic/TrafficJob.cpp -- the per-worker job object. TrafficJobEntry picks
// one out of a fixed table by worker id and calls Execute on it. Layout from the X360:
// mpData at +0 (`stw r30, 0(r28)` @0x8291752C) and the embedded UpdateVehiclesJob at +0x80
// (`addi r3, r29, 0x80` @0x829174A0); the console record is 1280 bytes (TrafficJobEntry
// strides the table by 1280 @0x829172E0). ExecuteUpdateVehicles passes the
// workspace at +0x300 even though the current ARTIST worker does not read it.
struct CGS_ALIGN(128) TrafficJob
{
    void Execute(JobParams* lpData);                  // @0x829174B0 (TrafficJob.cpp:51/:69)
    void ExecuteUpdateVehicles(JobParams* lpParams);  // @0x82917420 (TrafficJob.cpp:89)

    JobParams* mpData;                                  // +0x000
    CGS_ALIGN(128) UpdateVehiclesJob mUpdateVehiclesJob; // +0x080
    CGS_ALIGN(128) u8 mau8Workspace[0x200];              // +0x300
};

// TrafficJobEntry @0x829172E0 asserts the worker id is < 6 ("SPU Id out of range: ",
// Traffic.cpp:57) and indexes a fixed table of that many TrafficJobs (X360 unk_831B9C80).
static const u32 KU_MAX_TRAFFIC_JOB_WORKERS = 6;

// X360 unk_831B9C80 -- the worker-indexed TrafficJob table. Defined in BrnTrafficJob.cpp.
extern TrafficJob gaTrafficJobs[KU_MAX_TRAFFIC_JOB_WORKERS];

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

// The traffic vehicle-update worker entry (the local job function whose address is handed to
// EntryPoint::SetCode). X360 @0x829172E0; the JobParams arrive in the SECOND EA::Jobs::Param
// (`mr r29, r4` then `bl TrafficJob::Execute` with r4 == r29).
// Global scope: ARTIST's export names it `TrafficJobEntry`, unqualified (BrnTraffic::TrafficJob::Execute
// 0x829174B0 beside it is qualified), like every other job entry point (RadixSortEntry, ParticleRenderEntry, ...);
// TrafficJobStub::Execute 0x82752CB0 loads its address by that name (lis -0x7d6f / addi 0x72e0 = 0x829172E0),
// and Traffic.h's TrafficJobData and _binary_Traffic_elf_start are global in DWARF as well.
void TrafficJobEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);
