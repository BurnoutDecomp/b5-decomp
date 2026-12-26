// GameSource/Jobs/Traffic/TrafficJob.cpp -- BrnTraffic::TrafficJob, the worker's dispatch. Its asserts name this file
// (0x829174D4..0x82917528), and ARTIST runs six header constants for it (CRT slots 0x82CD3AB0..0x82CD3AC4).
#include "GameShared/Jobs/CgsJobAssert.h"   // first: the headers below assert in the job form
#include "GameSource/Jobs/Traffic/TrafficJob.h"

#include <cstddef>

namespace BrnTraffic
{

CGS_STATIC_ASSERT((sizeof(TrafficJob) == 0x500), "ARTIST traffic worker stride");
CGS_STATIC_ASSERT((offsetof(TrafficJob, mUpdateVehiclesJob) == 0x80), "ARTIST update worker offset");
CGS_STATIC_ASSERT((offsetof(TrafficJob, mau8Workspace) == 0x300), "ARTIST worker workspace offset");

#define CGS_ARTIST_TRAFFICJOB_CPP_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameSource\\Jobs\\Traffic\\TrafficJob.cpp"

// X360 @0x829174B0 (TrafficJob.cpp:51 / :69).
void TrafficJob::Execute(JobParams* lpData)
{
    if (!lpData)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 51, "lpData");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 51, "lpData");
        CGS_JOB_ASSERT_BREAK();
    }

    mpData = lpData;

    if (lpData->meProcess != E_JOBPROCESS_UPDATE_VEHICLES)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 69, "Invalid job process\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 69, "Invalid job process\n");
        CGS_JOB_ASSERT_BREAK();
        return;
    }

    ExecuteUpdateVehicles(lpData);
}

// ARTIST 0x82917420, with the workspace passed at 0x82917498.
void TrafficJob::ExecuteUpdateVehicles(JobParams* lpParams)
{
    if (!lpParams)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 89, "lpParams");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_TRAFFICJOB_CPP_FILE, 89, "lpParams");
        CGS_JOB_ASSERT_BREAK();
    }

    mUpdateVehiclesJob.Execute(&lpParams->mUpdateVehicles, mau8Workspace);
}

}
