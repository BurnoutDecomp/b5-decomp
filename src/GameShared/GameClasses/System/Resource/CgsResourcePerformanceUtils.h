#pragma once

#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

namespace CgsResource
{
    // CgsResourcePerformanceUtils.h:174 (DWARF: miMonitorID :188, constructor :176, destructor :182). The same scope
    // guard as PoolPerfMonHelper below: ARTIST's ResourceModule::Update starts each monitor behind `cmpwi id, -1 ; ble`
    // (0x82907974..0x82907980) and stops it the same way, once per scope.
    class ResourcePerfMonHelper
    {
    public:
        explicit ResourcePerfMonHelper(s32 liMonitorId) : miMonitorID(liMonitorId)
        {
            if (miMonitorID > -1)
                CgsDev::PerfMonCpu::StartMonitor(miMonitorID);
        }

        ~ResourcePerfMonHelper()
        {
            if (miMonitorID > -1)
                CgsDev::PerfMonCpu::StopMonitor(miMonitorID);
        }

    private:
        s32 miMonitorID;
    };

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
