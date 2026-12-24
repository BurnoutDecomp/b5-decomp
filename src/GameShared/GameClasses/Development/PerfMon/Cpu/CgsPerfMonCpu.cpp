#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/rwcore_structs.h"
#include "rw/math/fpu/scalar_operation.h"
#include <xtl.h>
#include <pix.h>
#include <ppcintrinsics.h>
#include <cstddef>
#include <cstring>

#ifdef AddMonitor
#undef AddMonitor
#endif

namespace CgsDev
{
    PerfMonCpuInstance* PerfMonCpu::mpMonitorsArray = 0;
    s32 PerfMonCpu::miMaxMonitorCount = 0;
    s32 PerfMonCpu::miMonitorCount = 0;
    PerfMonGameFrequency PerfMonCpu::meGameFrequency = E_PMF_60HZ;
    bool PerfMonCpu::mbResetAllValues = false;
    s32 PerfMonCpu::miNumIterations = 0;
    bool PerfMonCpu::mbIgnoreZeroCallsInAverage = false;
    s32 PerfMonCpu::miLibPerfMode = 0;

    namespace
    {
        // ARTIST83018F14, refreshed by StartProfiling's frequency query.
        static f32 gfCounterScale = 0.0f;   // file static: ARTIST hoists its load out of StopProfiling's loop (0x82825450)
#define CGS_ARTIST_PERFMON_CPU_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/PerfMon/Cpu/CgsPerfMonCpu.cpp"
        const char* const gpcSource = CGS_ARTIST_PERFMON_CPU_FILE;
        const char* const gpcX360Source = "..\\..\\..\\GameShared\\GameClasses\\Development/PerfMon/Cpu/X360/CgsPerfMonCpuX360.cpp";

        void MonitorAssert(const char* lpcExpression, const char* lpcFile, s32 liLine)
        {
            Assert::BeginAssert();
            Assert::FireAssert(lpcExpression, lpcFile, liLine);
            Assert::EndAssert();
        }
    }

    // ARTIST82824B10. The supplied allocator owns the registry's five-lane resource.
    bool PerfMonCpu::Construct(s32 liMaxMonitors, rw::IResourceAllocator* lpAllocator)
    {
        CGS_STATIC_ASSERT(sizeof(PerfMonCpuInstance) == 96, "ARTIST monitor stride");
        CGS_STATIC_ASSERT(offsetof(PerfMonCpuInstance, macName) == 28, "ARTIST monitor name");
        CGS_STATIC_ASSERT(offsetof(PerfMonCpuInstance, mbActive) == 60, "ARTIST monitor active");
        CGS_STATIC_ASSERT(offsetof(PerfMonCpuInstance, mePage) == 64, "ARTIST monitor page");
        CGS_STATIC_ASSERT(offsetof(PerfMonCpuInstance, mfCurrentValue) == 68, "ARTIST monitor value");
        CGS_STATIC_ASSERT(offsetof(PerfMonCpuInstance, miOrigLibPerfTraceId) == 88, "ARTIST monitor trace");
        CGS_STATIC_ASSERT(sizeof(PerfMonCpuMonitorData) == 44, "ARTIST monitor snapshot");
        miMaxMonitorCount = liMaxMonitors;
        mpMonitorsArray = static_cast<PerfMonCpuInstance*>(
            lpAllocator->AllocateMemoryResource(sizeof(PerfMonCpuInstance) * liMaxMonitors, 16, 0));
        CGS_ASSERT_AT(mpMonitorsArray != 0, "mpMonitorsArray", gpcSource, 71);
        miMonitorCount = 0;
        meGameFrequency = E_PMF_60HZ;
        mbResetAllValues = true;
        miNumIterations = 1;
        mbIgnoreZeroCallsInAverage = false;
        std::memset(mpMonitorsArray, 0, sizeof(PerfMonCpuInstance) * miMaxMonitorCount);
        return true;
    }

    void PerfMonCpu::SetGameFrequency(PerfMonGameFrequency leFrequency) { meGameFrequency = leFrequency; }
    void PerfMonCpu::SetNumIterationsTaken(s32 liNumIterations) { miNumIterations = liNumIterations; }
    s32 PerfMonCpu::GetMonitorCount() { return miMonitorCount; }
    s32 PerfMonCpu::GetMaxMonitorCount() { return miMaxMonitorCount; }
    void PerfMonCpu::ResetValuesInActiveMonitors() { mbResetAllValues = true; }

    // ARTIST82817238 leaves the last displayed current value and active flag intact.
    void PerfMonCpu::PrepareActiveMonitorsForUpdate()
    {
        for (s32 liIndex = 0; liIndex < miMonitorCount; ++liIndex)
        {
            mpMonitorsArray[liIndex].miFrameCounter = 0;
            mpMonitorsArray[liIndex].mu64Value = 0;
            mpMonitorsArray[liIndex].mu64StartValue = 0;
            mpMonitorsArray[liIndex].mfAverageValue = 0.0f;
            mpMonitorsArray[liIndex].mfMinMaxValue = 0.0f;
            mpMonitorsArray[liIndex].miNumCalls = 0;
            mpMonitorsArray[liIndex].mfAverageAccumulator = 0.0f;
            mpMonitorsArray[liIndex].miMaxCalls = 0;
        }
    }

    // ARTIST82824C30. Assertions report errors without replacing the append policy.
    s32 PerfMonCpu::AddMonitor(const char* lpcString, PerfMonCpuPage lePage,
                               bool lbRecordMinNotMax, f32 lfCpuBudget, bool lbScaled)
    {
        CGS_ASSERT_AT(miMonitorCount < miMaxMonitorCount, "miMonitorCount < miMaxMonitorCount",
                      CGS_ARTIST_PERFMON_CPU_FILE, 264);
        CGS_ASSERT_AT(lpcString != NULL, "lpcString != NULL", CGS_ARTIST_PERFMON_CPU_FILE, 267);
        CGS_ASSERT_AT(strlen(lpcString) <= (KI_PERFMONCPU_MAXSTRINGLENGTH-1),
                      "strlen(lpcString) <= (KI_PERFMONCPU_MAXSTRINGLENGTH-1)", CGS_ARTIST_PERFMON_CPU_FILE, 268);
        for (s32 liCount = 0; liCount < miMonitorCount; ++liCount)
            CGS_ASSERT_AT(strcmp(mpMonitorsArray[liCount].macName, lpcString) != 0,
                          "strcmp(mpMonitorsArray[liCount].macName, lpcString) != 0", CGS_ARTIST_PERFMON_CPU_FILE, 274);
        memset(&mpMonitorsArray[miMonitorCount], 0, sizeof(PerfMonCpuInstance));
        CgsCore::StrnCpy(mpMonitorsArray[miMonitorCount].macName, lpcString, KI_PERFMONCPU_MAXSTRINGLENGTH);
        mpMonitorsArray[miMonitorCount].mePage = lePage;
        mpMonitorsArray[miMonitorCount].mbMinimum = lbRecordMinNotMax;
        mpMonitorsArray[miMonitorCount].mfCpuBudget = lfCpuBudget;
        mpMonitorsArray[miMonitorCount].mbScaled = lbScaled;
        mpMonitorsArray[miMonitorCount].miLibPerfTraceId = -1;
        mpMonitorsArray[miMonitorCount].miOrigLibPerfTraceId = -1;
        mpMonitorsArray[miMonitorCount].miLibPerfTraceId = mpMonitorsArray[miMonitorCount].miOrigLibPerfTraceId;
        return miMonitorCount++;
    }

#undef CGS_ARTIST_PERFMON_CPU_FILE

    // ARTIST821F1198 checks the allocated capacity, rather than the registered count.
#define CGS_ARTIST_PERFMON_CPU_X360_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/PerfMon/Cpu/X360/CgsPerfMonCpuX360.h"

    void PerfMonCpu::StartMonitor(s32 liMonitorID)
    {
        CGS_ASSERT_AT(liMonitorID >= 0 && liMonitorID < miMaxMonitorCount,
                      "liMonitorID >= 0 && liMonitorID < miMaxMonitorCount",
                      CGS_ARTIST_PERFMON_CPU_X360_FILE, 61);
        CGS_ASSERT_STREAM_AT(!mpMonitorsArray[liMonitorID].mbActive,
                             "Monitor already started: " << mpMonitorsArray[liMonitorID].macName << "\n",
                             CGS_ARTIST_PERFMON_CPU_X360_FILE, 64);
        LARGE_INTEGER lNow;
        QueryPerformanceCounter(&lNow);
        u64 lu64Counter = lNow.QuadPart;
        // ARTIST 0x821F12D0-0x821F12FC reloads the array for each update.
        mpMonitorsArray[liMonitorID].mbActive = true;
        mpMonitorsArray[liMonitorID].mu64StartValue = lu64Counter;
        ++mpMonitorsArray[liMonitorID].miNumCalls;
    }

    // ARTIST821F1308 performs no capacity/count guard on this path.
    void PerfMonCpu::StopMonitor(s32 liMonitorID)
    {
        CGS_ASSERT_AT(mpMonitorsArray[liMonitorID].mbActive == true,
                      "mpMonitorsArray[liMonitorID].mbActive == true", CGS_ARTIST_PERFMON_CPU_X360_FILE, 97);
        LARGE_INTEGER lNow;
        QueryPerformanceCounter(&lNow);
        // ARTIST reads the start value (0x821F1378) ahead of clearing the flag (0x821F137C).
        u64 lu64Counter = lNow.QuadPart - mpMonitorsArray[liMonitorID].mu64StartValue;
        mpMonitorsArray[liMonitorID].mbActive = false;
        mpMonitorsArray[liMonitorID].mu64Value += lu64Counter;
    }

#undef CGS_ARTIST_PERFMON_CPU_X360_FILE

    // ARTIST828251D0 queries the timer frequency on every profiling frame.
    void PerfMonCpu::StartProfiling()
    {
        if (mbResetAllValues)
        {
            PrepareActiveMonitorsForUpdate();
            for (s32 liIndex = 0; liIndex < miMonitorCount; ++liIndex)
            {
                if (mpMonitorsArray[liIndex].mbMinimum)
                    mpMonitorsArray[liIndex].mfMinMaxValue = 100.0f;
                else
                    mpMonitorsArray[liIndex].mfMinMaxValue = 0.0f;
                mpMonitorsArray[liIndex].miMaxCalls = 0;
            }
            mbResetAllValues = false;
        }
        for (s32 liIndex = 0; liIndex < miMonitorCount; ++liIndex)
        {
            mpMonitorsArray[liIndex].mu64Value = 0;
            mpMonitorsArray[liIndex].miNumCalls = 0;
        }
        LARGE_INTEGER lFrequency;
        if (!QueryPerformanceFrequency(&lFrequency))
            MonitorAssert("QueryPerformanceFrequency(&lFrequency)", CGS_ASSERT_LOCATION(gpcX360Source, 87));
        const f32 lfFrequency = static_cast<f32>(static_cast<double>(static_cast<u64>(lFrequency.QuadPart)));
        gfCounterScale = 100.0f / lfFrequency;
    }

    // DecFIGS CgsPerfMonCpuPS3.cpp:93-164 lists the counter, loop index,
    // reciprocal and Min/Max calls. ARTIST 0x82825364 passes a LARGE_INTEGER
    // to the X360 timer API and 0x828253A8-0x82825400 selects the refresh rate.
    void PerfMonCpu::StopProfiling()
    {
        s32 liIndex;
        f32 lfRecipNumIterations;
        LARGE_INTEGER lNow;
        QueryPerformanceCounter(&lNow);
        f32 lfGameFrequency;
        switch (meGameFrequency)
        {
        case E_PMF_25HZ: lfGameFrequency = 25.0f; break; // ARTIST 0x82004FD8
        case E_PMF_30HZ: lfGameFrequency = 29.97f; break; // ARTIST 0x820DD488
        case E_PMF_50HZ: lfGameFrequency = 50.0f; break; // ARTIST 0x820138DC
        default:
            CGS_FAIL_AT("invalid game frequency", gpcX360Source, 137);
        case E_PMF_60HZ:
            lfGameFrequency = 59.94f; // ARTIST 0x820DD46C
            break;
        }
        lfRecipNumIterations = 1.0f / static_cast<f32>(miNumIterations); // ARTIST 0x82001C98
        for (liIndex = 0; liIndex < miMonitorCount; ++liIndex)
        {
            // ARTIST 0x82825460-0x82825560 rereads the array between updates.
            if (mpMonitorsArray[liIndex].miNumCalls > mpMonitorsArray[liIndex].miMaxCalls)
                mpMonitorsArray[liIndex].miMaxCalls = mpMonitorsArray[liIndex].miNumCalls;
            // ARTIST 0x82825490-0x828254A0 rounds the Xbox 360 value to f32.
            f32 lfValue = static_cast<f32>(static_cast<double>(mpMonitorsArray[liIndex].mu64Value))
                          * gfCounterScale * lfGameFrequency;
            if (mpMonitorsArray[liIndex].mbScaled)
            {
                mpMonitorsArray[liIndex].miNumCalls /= miNumIterations;
                mpMonitorsArray[liIndex].mfCurrentValue = lfValue * lfRecipNumIterations;
            }
            else
                mpMonitorsArray[liIndex].mfCurrentValue = lfValue;
            mpMonitorsArray[liIndex].mfAverageAccumulator += mpMonitorsArray[liIndex].mfCurrentValue;
            if (!mbIgnoreZeroCallsInAverage || mpMonitorsArray[liIndex].mfCurrentValue > 0.0f) // ARTIST 0x82001CC0
                ++mpMonitorsArray[liIndex].miFrameCounter;
            if (mpMonitorsArray[liIndex].miFrameCounter > 0)
                mpMonitorsArray[liIndex].mfAverageValue = mpMonitorsArray[liIndex].mfAverageAccumulator /
                    static_cast<f32>(mpMonitorsArray[liIndex].miFrameCounter);
            mpMonitorsArray[liIndex].mfMinMaxValue = mpMonitorsArray[liIndex].mbMinimum
                ? rw::math::fpu::Min(mpMonitorsArray[liIndex].mfMinMaxValue, mpMonitorsArray[liIndex].mfCurrentValue)
                : rw::math::fpu::Max(mpMonitorsArray[liIndex].mfMinMaxValue, mpMonitorsArray[liIndex].mfCurrentValue);
        }
    }

    // ARTIST82824FF8. Trace values are zero in this build, independently of tag state.
    void PerfMonCpu::GetMonitorData(s32 liMonitorID, PerfMonCpuMonitorData* lpResult)
    {
        CGS_ASSERT_AT(lpResult != 0, "lpResult", gpcSource, 315);
        CGS_ASSERT_AT(liMonitorID >= 0 && liMonitorID < miMonitorCount,
                      "liMonitorID >= 0 && liMonitorID < miMonitorCount", gpcSource, 316);
        lpResult->mpcName = mpMonitorsArray[liMonitorID].macName;
        lpResult->mfCurrentValue = mpMonitorsArray[liMonitorID].mfCurrentValue;
        lpResult->mfAverageValue = mpMonitorsArray[liMonitorID].mfAverageValue;
        lpResult->mfMinMaxValue = mpMonitorsArray[liMonitorID].mfMinMaxValue;
        lpResult->miMaxCalls = mpMonitorsArray[liMonitorID].miMaxCalls;
        lpResult->mfCpuBudget = mpMonitorsArray[liMonitorID].mfCpuBudget;
        lpResult->miNumCalls = mpMonitorsArray[liMonitorID].miNumCalls;
        lpResult->mbTraced = false;
        lpResult->mfCurrentTraceValue = 0.0f;
        lpResult->mfAverageTraceValue = 0.0f;
        lpResult->mfMinMaxTraceValue = 0.0f;
    }

    // ARTIST82825148 (export hole), raw instructions attest the page-filtered callback.
    void PerfMonCpu::ReportMonitors(FPerfMonCpuReportCallback* lpDisplayCallback,
                                    void* lpUserData, PerfMonCpuPage lePage)
    {
        for (s32 liIndex = 0; liIndex < miMonitorCount; ++liIndex)
            if (lePage == E_PMP_MAX || mpMonitorsArray[liIndex].mePage == lePage)
            {
                PerfMonCpuMonitorData lCallbackParameters;
                GetMonitorData(liIndex, &lCallbackParameters);
                lpDisplayCallback(lCallbackParameters, lpUserData);
            }
    }

    PerfMonCpuPage PerfMonCpu::GetMonitorPage(s32 liMonitorHandle)
    { return mpMonitorsArray[liMonitorHandle].mePage; }

    // ARTIST828172E8 uses the real SDK named-counter API with the monitor name as its format.
    void PerfMonCpu::AddPIXCounters()
    {
        for (s32 liIndex = 0; liIndex < miMonitorCount; ++liIndex)
        {
            if (mpMonitorsArray[liIndex].macName)   // 0x82817318
                PIXAddNamedCounter(mpMonitorsArray[liIndex].mfCurrentValue, mpMonitorsArray[liIndex].macName);
        }
    }
}
