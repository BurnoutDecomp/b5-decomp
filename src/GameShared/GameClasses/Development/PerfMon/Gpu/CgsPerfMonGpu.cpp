#include "GameShared/GameClasses/Development/PerfMon/Gpu/CgsPerfMonGpu.h"

#include <cstring>

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#define CGS_ARTIST_CGSPERFMONGPU_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/PerfMon/Gpu/CgsPerfMonGpu.cpp"
namespace CgsDev
{
    namespace
    {
        // ARTIST 0x82F32E7C / 0x82F32E80 hold the white and red callback colours.
        const rw::RGBA K_TOTALCOLOUR(255, 255, 255, 255);
        const rw::RGBA K_REMAINDERCOLOUR(255, 0, 0, 255);
    }

    PerfMonGpuInstance PerfMonGpu::maMonitors[KI_PERFMONGPUMAXMONITORS + 1];
    s32 PerfMonGpu::miMaxMonitor = 0;
    PerfMonGameFrequency PerfMonGpu::meGameFrequency = E_PMF_60HZ;
    bool PerfMonGpu::mbProfilingRunning = false;
    bool PerfMonGpu::mbActiveMonitor = false;
    // ARTIST 0x83018260 holds 0 in the image and no CRT initializer writes it: Construct (0x82825BC8) stores 0
    // and StartMonitor (0x82825E78) stores the started id.
    s32 PerfMonGpu::miActiveMonitorID = 0;

    s32 PerfMonGpu::AddMonitor(const char* lpcString, const rw::RGBA& lColour,
                               f32 lfGPUBudget)
    {
        CGS_ASSERT_AT(miMaxMonitor < KI_PERFMONGPUMAXMONITORS,
                   "miMaxMonitor < KI_PERFMONGPUMAXMONITORS", CGS_ARTIST_CGSPERFMONGPU_FILE, 74);
        CGS_ASSERT_AT(lpcString != NULL, "lpcString != NULL", CGS_ARTIST_CGSPERFMONGPU_FILE, 77);
        CGS_ASSERT_AT(std::strlen(lpcString) <= KI_PERFMONGPUMAXSTRINGLENGTH - 1,
                   "strlen(lpcString) <= (KI_PERFMONGPUMAXSTRINGLENGTH-1)", CGS_ARTIST_CGSPERFMONGPU_FILE, 78);

        for (s32 liCount = 0; liCount < miMaxMonitor; ++liCount)
            CGS_ASSERT_AT(std::strcmp(maMonitors[liCount].macName, lpcString) != 0,
                          "strcmp(maMonitors[liCount].macName, lpcString) != 0", CGS_ARTIST_CGSPERFMONGPU_FILE, 84);

        std::memset(&maMonitors[miMaxMonitor], 0, sizeof(PerfMonGpuInstance));
        CgsCore::StrCpy(maMonitors[miMaxMonitor].macName, KI_PERFMONGPUMAXSTRINGLENGTH, lpcString);
        maMonitors[miMaxMonitor].mfGPUBudget = lfGPUBudget;
        maMonitors[miMaxMonitor].mColour = lColour;
        return miMaxMonitor++;
    }

    void PerfMonGpu::ReportMonitors(FPerfMonGpuReportCallback* lfpReportCallback,
                                    void* lpUserData, bool lbReportTotal)
    {
        f32 lfValue;
        f32 lfTotal = 0.0f;
        f32 lfRemainder;
        s32 liIndex;
        for (liIndex = 0; liIndex < miMaxMonitor; ++liIndex)
        {
            lfValue = ComputeValueFromTimer(liIndex);
            lfTotal += lfValue;

            PerfMonGpuMonitorData lCallbackParameters;
            lCallbackParameters.mpcName = maMonitors[liIndex].macName;
            lCallbackParameters.mfCurrentValue = lfValue;
            lCallbackParameters.mColour = maMonitors[liIndex].mColour;
            lCallbackParameters.mbOverBudget = false;
            if (lfValue > maMonitors[liIndex].mfGPUBudget)
                lCallbackParameters.mbOverBudget = true;
            lfpReportCallback(lCallbackParameters, lpUserData);
        }

        if (lbReportTotal)
        {
            PerfMonGpuMonitorData lCallbackParameters;
            lCallbackParameters.mpcName = "TOTAL MONITORED";
            lCallbackParameters.mfCurrentValue = lfTotal;
            lCallbackParameters.mColour = K_TOTALCOLOUR;
            lCallbackParameters.mbOverBudget = false;
            lfpReportCallback(lCallbackParameters, lpUserData);
        }

        lfValue = ComputeValueFromTimer(KI_PERFMONGPUMAXMONITORS);
        lfRemainder = lfValue - lfTotal;
        if (lfRemainder > 0.0f)
        {
            PerfMonGpuMonitorData lCallbackParameters;
            lCallbackParameters.mpcName = "UNMONITORED";
            lCallbackParameters.mfCurrentValue = lfRemainder;
            lCallbackParameters.mColour = K_REMAINDERCOLOUR;
            lCallbackParameters.mbOverBudget = false;
            lfpReportCallback(lCallbackParameters, lpUserData);
        }

        if (lbReportTotal)
        {
            // ARTIST 0x8282CB70 reads the total again after the unmonitored callback.
            PerfMonGpuMonitorData lCallbackParameters;
            lCallbackParameters.mfCurrentValue = ComputeValueFromTimer(KI_PERFMONGPUMAXMONITORS);
            lCallbackParameters.mColour = K_TOTALCOLOUR;
            lCallbackParameters.mbOverBudget = false;
            lCallbackParameters.mpcName = "TOTAL RENDERED";
            lfpReportCallback(lCallbackParameters, lpUserData);
        }
    }

    f32 PerfMonGpu::GetLastTotal()
    {
        f32 lfTotal = 0.0f;
        for (s32 liIndex = 0; liIndex < miMaxMonitor; ++liIndex)
            lfTotal += ComputeValueFromTimer(liIndex);
        return lfTotal;
    }

    f32 PerfMonGpu::GetLastMonitorValue(s32 liMonitorId)
    {
        CGS_ASSERT_AT(liMonitorId < miMaxMonitor, "liMonitorId < miMaxMonitor", CGS_ARTIST_CGSPERFMONGPU_FILE, 231);
        return ComputeValueFromTimer(liMonitorId);
    }
}
