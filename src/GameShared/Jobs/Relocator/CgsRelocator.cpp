#include "GameShared/Jobs/Relocator/CgsRelocator.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // Start/StopMonitor

#include "SDKs/EATech/eajobs/job_types.h"   // EA::Jobs::Param / JOB_ENVIRONMENT_LOCAL

// CgsMemory::Relocator. The copy body itself lives in the job TUs beside this one
// (RelocatorEntry -> RelocatorJob::Execute).

// The job entry point, declared at global scope the way the other job dispatchers in this
// tree declare theirs (the entry is homed in Relocator.cpp).
void RelocatorEntry(EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param, EA::Jobs::Param);

namespace CgsMemory
{
    s32 Relocator::_miExecutePerfMon = -1;
    s32 Relocator::_miUpdatePerfMon = -1;
    s32 Relocator::_miGPUCopyPerfMon = -1;

    // Reset both running latches.
    Relocator* Relocator::Construct()
    {
        mbRunningGPU = false;
        mbRunningJob = false;
        return this;
    }

    void Relocator::Execute(RelocationParams* lpParams)
    {
        CGS_ASSERT_STREAM_AT(!mbRunningGPU && !mbRunningJob, "Already running\n",
                             "..\\..\\..\\GameShared\\Jobs\\Relocator/CgsRelocator.cpp", 103);

        if (_miExecutePerfMon >= 0)
            CgsDev::PerfMonCpu::StartMonitor(_miExecutePerfMon);
        if (_miGPUCopyPerfMon >= 0)
            CgsDev::PerfMonCpu::StartMonitor(_miGPUCopyPerfMon);

        mJobData.mParams = *lpParams;
        mJobData.mpTestParams = 0;

        const s32 liNumOps = lpParams->miNumOps;

        if (_miGPUCopyPerfMon >= 0)
            CgsDev::PerfMonCpu::StopMonitor(_miGPUCopyPerfMon);

        if (liNumOps > 0)
        {
            mJob.Clear();
            mJob.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
                         reinterpret_cast<const void*>(&RelocatorEntry), 0);
            mJob.SetData(&mJobData, sizeof(mJobData));
            mJob.SetName("Relocator");

            mbRunningJob = true;

            // ARTIST 82868924..38 submits through the HardwareInit scheduler.
            CgsSystem::JobManager()->AddJobs(&mJob, 1);
        }

        if (_miExecutePerfMon >= 0)
            CgsDev::PerfMonCpu::StopMonitor(_miExecutePerfMon);
    }

    // Poll the copy job and report whether the engine has gone idle.
    bool Relocator::Update(bool lbDoneGPURefresh, bool lbWaitForMainMemCompletion)
    {
        if (_miUpdatePerfMon >= 0)
            CgsDev::PerfMonCpu::StartMonitor(_miUpdatePerfMon);

        if (lbDoneGPURefresh)
        {
            mbRunningGPU = false;
        }

        if (mbRunningJob)
        {
            if (mJob.IsDone())
            {
                mbRunningJob = false;
            }
            else if (lbWaitForMainMemCompletion)
            {
                mJob.WaitOn();
                mbRunningJob = false;
            }
            // Otherwise the job is still going and the latch stays set.
        }

        if (_miUpdatePerfMon >= 0)
            CgsDev::PerfMonCpu::StopMonitor(_miUpdatePerfMon);

        return !mbRunningGPU && !mbRunningJob;
    }
}
