#pragma once

#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

namespace CgsResource
{
    // CgsResourcePerformanceUtils.h:206. A negative monitor ID disables the scope.
    class PoolPerfMonHelper
    {
    public:
        explicit PoolPerfMonHelper(s32 liMonitorId) : miMonitorID(liMonitorId)
        {
            if (miMonitorID > -1)
                CgsDev::PerfMonCpu::StartMonitor(miMonitorID);
        }

        ~PoolPerfMonHelper()
        {
            if (miMonitorID > -1)
                CgsDev::PerfMonCpu::StopMonitor(miMonitorID);
        }

    private:
        s32 miMonitorID;
    };
}
