#pragma once

// GameSource/Jobs/Traffic/Traffic.h -- what the traffic module and the traffic worker share.

#include "types.hpp"
#include "SDKs/EATech/eajobs/job_types.h"              // EA::Jobs::Param
#include "GameSource/Jobs/Traffic/TrafficCommon.h"     // BrnTraffic::JobParams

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

// The traffic vehicle-update worker entry (the local job function whose address is handed to
// EntryPoint::SetCode). X360 @0x829172E0; the JobParams arrive in the SECOND EA::Jobs::Param
// (`mr r29, r4` then `bl TrafficJob::Execute` with r4 == r29).
// Global scope: ARTIST's export names it `TrafficJobEntry`, unqualified (BrnTraffic::TrafficJob::Execute
// 0x829174B0 beside it is qualified), like every other job entry point (RadixSortEntry, ParticleRenderEntry, ...);
// TrafficJobStub::Execute 0x82752CB0 loads its address by that name (lis -0x7d6f / addi 0x72e0 = 0x829172E0),
// and Traffic.h's TrafficJobData and _binary_Traffic_elf_start are global in DWARF as well.
void TrafficJobEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);
