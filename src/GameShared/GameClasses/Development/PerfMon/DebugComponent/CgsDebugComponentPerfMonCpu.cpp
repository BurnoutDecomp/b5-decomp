#include "GameShared/GameClasses/Development/PerfMon/DebugComponent/CgsDebugComponentPerfMonCpu.h"

#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"  // DrawBox
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                                            // CGS_ASSERT (LogBufferEnable)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                       // SPrintf / SnPrintf

#include <cstdio>
#include <cstring>

// ARTIST's assert path for this unity member (0x820DD728).
#define CGS_ARTIST_PERFMONCPU_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/PerfMon/DebugComponent/CgsDebugComponentPerfMonCpu.cpp"

// CgsDev::DebugComponentPerfMonCpu - the CPU performance overlay bodies. RenderHUD draws one row per
// registered CPU monitor (the on-screen "debug squares"): a dark track the full bar width, with a
// coloured value bar over it whose length is the monitor's current time scaled to mfMaxCpu - green
// under its CPU budget, red over. The data comes from the PerfMonCpu registry (GetMonitorCount /
// GetMonitorData / IsMonitorOverBudget). Drawn in the loading-screen Im2d pixel space (1280x720).
//
// Construct and OnActivate are recovered from the X360 chain. The Construct export is missing, but
// the raw body at 0x8282CC98 is reachable from DebugManager::Construct @0x828332C0 and calls
// PerfMonCpu::Construct @0x82824B10 plus optional LogBufferEnable @0x82826C20. The graph, page,
// reset/dump and tracing consumers remain separate methods in this component.

namespace CgsDev
{
    // Height of the graph's colour bar (pixels): ARTIST RenderPerformanceGraph loads 4.0f (0x82004EF4) from
    // memory at 0x828268B8 and 0x828269C8 through one shared address register, as it does for a named
    // static const (DWARF CgsDebugComponentPerfMonCpu.h:92).
    const f32 DebugComponentPerfMonCpu::KF_COLORBARHEIGHT = 4.0f;

    namespace
    {
        // KC_WHITE retired (no DWARF name): its 12 uses spell rw::RGBA(255, 255, 255, 255), the immediate the u32 constant gave
        // KC_OVER_BUDGET retired (no DWARF name): its 4 uses spell rw::RGBA(220, 150, 100, 255), the immediate the u32 constant gave
    }

    // Faithful port of PS3 DecFIGS Construct @0xB21C44 (X360 wrapper @0x8282CC98, called by
    // DebugManager::Construct with (count, logBuffer, logBufferSize)):
    //   - page list: maStringList[0] = {-1, "None"}, then [i+1] = {i, "Unused"} for the 24 pages
    //     (SetPageName renames the live ones later);
    //   - overlay state cleared (mfMaxCpu starts at 0 - the bar scale is grown by Update);
    //   - trace-mode option list {0,"Trace"} / {1,"XBPerf"} / terminator;
    //   - the PerfMonCpu REGISTRY constructed here, over the debug allocator
    //     (Internal::DebugInternal::GetAllocator());
    //   - the optional CPU-trace log buffer wired via LogBufferEnable (else mpLogBuffer = NULL;
    //     mpLogBufferEnd is only ever set by LogBufferEnable, as on the console).
    void DebugComponentPerfMonCpu::Construct( s16 liMaxMonitors, void* lpLogBuffer, u32 luLogBufferSize )
    {
        miCurrentPage = -1;
        maStringList[0].miValue = -1;
        maStringList[0].mpcName = "None";
        s32 liIndex;
        for (liIndex = 0; liIndex < E_PMP_MAX; ++liIndex)
        {
            maStringList[liIndex + 1].miValue = liIndex;
            maStringList[liIndex + 1].mpcName = "Unused";
        }
        maStringList[liIndex + 1].miValue = 0;
        maStringList[liIndex + 1].mpcName = 0;

        mfMaxCpu              = 0.0f;
        mbResetMonitors       = false;
        mbDisplayAsGraph      = false;
        mbEnableTracing       = false;
        miTraceMode           = 0;
        maTraceModeList[0].miValue = 0;
        maTraceModeList[0].mpcName = "Trace";
        maTraceModeList[1].miValue = 1;
        maTraceModeList[1].mpcName = "XBPerf";
        maTraceModeList[2].miValue = 0;
        maTraceModeList[2].mpcName = 0;
        PerfMonCpu::Construct(liMaxMonitors, GetAllocator());

        if (lpLogBuffer)
            LogBufferEnable(lpLogBuffer, static_cast<s32>(luLogBufferSize));
        else
            mpLogBuffer = 0;
    }

    // Faithful port of X360 LogBufferEnable @0x82826C20: wire the CPU-trace log region. The usable
    // size is the supplied size minus the registry's max monitor count (asserted positive); the
    // write cursor starts at the buffer base.
    // DWARF (CgsDebugComponentPerfMonCpu.h:122) names the parameters lpLogBuffer / liLogBufferSize and lists no
    // local: the assert text "liLogBufferSize > 0" (0x82826C80) is the parameter itself, reduced by the monitor
    // count (0x82826C54 subf r29,r11,r5) before the check.
    void DebugComponentPerfMonCpu::LogBufferEnable( void* lpLogBuffer, s32 liLogBufferSize )
    {
        if (!lpLogBuffer)
        {
            mpLogBuffer = 0;
            return;
        }

        liLogBufferSize -= PerfMonCpu::GetMaxMonitorCount();
        if (liLogBufferSize <= 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "liLogBufferSize > 0",
                CGS_ASSERT_LOCATION(CGS_ARTIST_PERFMONCPU_FILE,
                681));
            CgsDev::Assert::EndAssert();
        }

        mpLogBuffer             = lpLogBuffer;
        mpLogBufferEnd          = static_cast<u8*>(lpLogBuffer) + liLogBufferSize;
        mpau16LogBufferWritePtr = static_cast<u16*>(lpLogBuffer);
        mbLogBufferOverflow     = false;
    }

    void DebugComponentPerfMonCpu::Destruct() {}

    // ARTIST 0x82831DC8. Register the complete Paradise CPU-monitor menu surface.
    void DebugComponentPerfMonCpu::OnActivate()
    {
        RegisterVariable(&miCurrentPage, "Page");
        SetRange(&miCurrentPage, -1, E_PMP_MAX - 1);
        SetOptions(&miCurrentPage, maStringList);
        RegisterVariable(&mbDisplayAsGraph, "Draw As Graph");
        RegisterVariable(&PerfMonCpu::mbIgnoreZeroCallsInAverage,
                         "Don't avg zero-called perfmons");
        RegisterFunction(&DebugCallbackResetCounters, this, "Reset CPU Monitors");
        if (mpLogBuffer)
            RegisterFunction(&DebugCallbackDumpLogFile, this, "Dump CPU Log Files");
    }

    // ARTIST 0x8282CDA0. The UI callback defers reset until the perfmon frame boundary.
    void DebugComponentPerfMonCpu::Update()
    {
        if (mbResetMonitors)
        {
            PerfMonCpu::ResetValuesInActiveMonitors();
            mbResetMonitors = false;
        }
        LogBufferUpdate();
    }

    // X360 RenderHUD (CgsDebugComponentPerfMonCpu.cpp:246): draw the active page. Bounded to the table
    // (bar) view; the graph view is the follow-on.
    void DebugComponentPerfMonCpu::RenderHUD( Debug2DImmediateRender* lpDebug2DRender )
    {
        if (mbDisplayAsGraph)
            RenderPerformanceGraph( lpDebug2DRender );
        else
            RenderPerformanceTable( lpDebug2DRender );
    }

    // ARTIST 0x82826368. Text table laid out from the DebugUI metrics and the six data-section
    // column offsets recovered from ARTIST (0,270,340,410,510,580).
    void DebugComponentPerfMonCpu::RenderPerformanceTable( Debug2DImmediateRender* lpDebug2DRender )
    {
        if (miCurrentPage == -1)
            return;

        // DWARF CgsDebugComponentPerfMonCpu.cpp:282..:286.
        f32 lrDrawPositionX = GetUI().GetMetrics().mfScreenBorderLeft;
        f32 lrDrawPositionY = GetUI().GetMetrics().mfScreenBorderTop;
        f32 lrFontSize = GetUI().GetMetrics().mfTextSize;
        RGBA lColourNormal = rw::RGBA(255, 255, 255, 255);
        RGBA lColourOverBudget = rw::RGBA(220, 150, 100, 255);

        // DWARF CgsDebugComponentPerfMonCpu.cpp:288: a function-local float32_t[9]; ARTIST holds it in
        // .data (0x82F32E84: 0, 270, 340, 410, 510, 580, 670, 780, 890), so a non-const static.
        static f32 KAF_COLUMN_OFFSETS[9] = { 0.0f, 270.0f, 340.0f, 410.0f, 510.0f, 580.0f, 670.0f, 780.0f, 890.0f };

        lpDebug2DRender->DrawText(maStringList[miCurrentPage + 1].mpcName,
                                  lrDrawPositionX + KAF_COLUMN_OFFSETS[0],
                                  lrDrawPositionY - lrFontSize * 1.5f, lrFontSize * 1.5f, lColourNormal);   // 1.5f 0x82004D04
        lpDebug2DRender->DrawText("Current", lrDrawPositionX + KAF_COLUMN_OFFSETS[1],
                                  lrDrawPositionY - lrFontSize, lrFontSize, lColourNormal);
        lpDebug2DRender->DrawText("Average", lrDrawPositionX + KAF_COLUMN_OFFSETS[2],
                                  lrDrawPositionY - lrFontSize, lrFontSize, lColourNormal);
        lpDebug2DRender->DrawText("Min/Max", lrDrawPositionX + KAF_COLUMN_OFFSETS[3],
                                  lrDrawPositionY - lrFontSize, lrFontSize, lColourNormal);
        lpDebug2DRender->DrawText("Calls", lrDrawPositionX + KAF_COLUMN_OFFSETS[4],
                                  lrDrawPositionY - lrFontSize, lrFontSize, lColourNormal);
        lpDebug2DRender->DrawText("Max Calls", lrDrawPositionX + KAF_COLUMN_OFFSETS[5],
                                  lrDrawPositionY - lrFontSize, lrFontSize, lColourNormal);

        for (s32 liMonitorId = 0; liMonitorId < PerfMonCpu::GetMonitorCount(); ++liMonitorId)
        {
            if (PerfMonCpu::GetMonitorPage(liMonitorId) == miCurrentPage)
            {
                PerfMonCpuMonitorData lMonitorData;
                char lacBuffer[32];
                PerfMonCpu::GetMonitorData(liMonitorId, &lMonitorData);
                if (lMonitorData.mfAverageValue > lMonitorData.mfCpuBudget)
                {
                    lpDebug2DRender->DrawText(lMonitorData.mpcName, lrDrawPositionX + KAF_COLUMN_OFFSETS[0], lrDrawPositionY, lrFontSize, lColourOverBudget);
                }
                else
                {
                    lpDebug2DRender->DrawText(lMonitorData.mpcName, lrDrawPositionX + KAF_COLUMN_OFFSETS[0], lrDrawPositionY, lrFontSize, lColourNormal);
                }
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%.03f", lMonitorData.mfCurrentValue);
                if (lMonitorData.mfCurrentValue > lMonitorData.mfCpuBudget)
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[1], lrDrawPositionY, lrFontSize, lColourOverBudget);
                }
                else
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[1], lrDrawPositionY, lrFontSize, lColourNormal);
                }
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%.03f", lMonitorData.mfAverageValue);
                if (lMonitorData.mfAverageValue > lMonitorData.mfCpuBudget)
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[2], lrDrawPositionY, lrFontSize, lColourOverBudget);
                }
                else
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[2], lrDrawPositionY, lrFontSize, lColourNormal);
                }
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%.03f", lMonitorData.mfMinMaxValue);
                if (lMonitorData.mfMinMaxValue > lMonitorData.mfCpuBudget)
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[3], lrDrawPositionY, lrFontSize, lColourOverBudget);
                }
                else
                {
                    lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[3], lrDrawPositionY, lrFontSize, lColourNormal);
                }
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d", lMonitorData.miNumCalls);
                lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[4], lrDrawPositionY, lrFontSize, lColourNormal);
                CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%d", lMonitorData.miMaxCalls);
                lpDebug2DRender->DrawText(lacBuffer, lrDrawPositionX + KAF_COLUMN_OFFSETS[5], lrDrawPositionY, lrFontSize, lColourNormal);
                lrDrawPositionY += lrFontSize;
            }
        }
    }

    // ARTIST 0x82826820. Paradise's graph is a single fixed strip for the selected page's
    // "Update cost" and "Render cost" monitors; it is not a history graph.
    void DebugComponentPerfMonCpu::RenderPerformanceGraph( Debug2DImmediateRender* lpDebug2DRender )
    {
        if (miCurrentPage == -1)
            return;

        f32 lfTotalCpu = 0.0f;
        f32 lfDrawPositionX = 32.0f;   // 32.0f 0x82013FA8
        lpDebug2DRender->DrawFrame(32.0f, 408.0f, 608.0f, 412.0f,
                                   rw::RGBA(0, 0, 0, 255), 2.0f);
        // ARTIST 0x828268B4-0x828268E8 and 0x828269E4-0x82826A00 inline the corner-based DrawBox:
        // size.x = (x0 + width) - x0 (fmadds / fadds then fsubs), size.y = KF_COLORBARHEIGHT loaded from memory (0x82004EF4).
        lpDebug2DRender->DrawBox(32.0f, 408.0f, 32.0f + mfMaxCpu * 2.8799999f, 408.0f + KF_COLORBARHEIGHT,
                                 rw::RGBA(37, 37, 37, 255));

        for (s32 liMonitorId = 0; liMonitorId < PerfMonCpu::GetMonitorCount(); ++liMonitorId)
        {
            if (PerfMonCpu::GetMonitorPage(liMonitorId) != miCurrentPage)
                continue;

            PerfMonCpuMonitorData lMonitorData;
            PerfMonCpu::GetMonitorData(liMonitorId, &lMonitorData);
            if (std::strcmp(lMonitorData.mpcName, "Update cost") != 0 &&
                std::strcmp(lMonitorData.mpcName, "Render cost") != 0)
                continue;

            const f32 lfScaledValue = lMonitorData.mfCurrentValue * 2.8800001f;   // 0x820DC614
            lpDebug2DRender->DrawBox(lfDrawPositionX, 408.0f, lfDrawPositionX + lfScaledValue, 408.0f + KF_COLORBARHEIGHT, rw::RGBA(204, 89, 204, 255));   // 408.0f 0x820DD6F8, 412.0f 0x820DD700
            lfDrawPositionX += lfScaledValue;
            lfTotalCpu += lMonitorData.mfCurrentValue;
        }

        if (mfMaxCpu < lfTotalCpu)
        {
            mfMaxCpu = lfTotalCpu;
            if (lfTotalCpu > 200.0f)   // 200.0f 0x8201A1F0
                mfMaxCpu = 200.0f;   // 0x8201A1F0
        }
    }

    void DebugComponentPerfMonCpu::SetPageName(s32 liPage, const char* lpcPageName)
    {
        CGS_ASSERT_AT(liPage >= 0 && liPage < E_PMP_MAX,
                      "liPage >= 0 && liPage < E_PMP_MAX", CGS_ARTIST_PERFMONCPU_FILE, 568);
        maStringList[liPage + 1].mpcName = lpcPageName;
    }

    void DebugComponentPerfMonCpu::GetCurrentPage(s32* lpiPage, char* lpcName, s32 liNameLen)
    {
        *lpiPage = miCurrentPage;
        if (miCurrentPage < 0 || miCurrentPage >= E_PMP_MAX)
        {
            lpcName[0] = '\0';
            return;
        }

        // DWARF (_compile/CgsDevelopmentUnity.cpp:2332): CgsCore::StrnCpy, its streamed assert inlined
        // (CgsStringUtils.h:55, ARTIST 0x82826BE0).
        CgsCore::StrnCpy(lpcName, maStringList[miCurrentPage + 1].mpcName, liNameLen);
    }

    bool DebugComponentPerfMonCpu::SetFirstPage()
    {
        miCurrentPage = 0;
        return true;
    }

    bool DebugComponentPerfMonCpu::SetNextPage()
    {
        ++miCurrentPage;
        if (static_cast<u32>(miCurrentPage) > static_cast<u32>(E_PMP_MAX - 1))
        {
            SetNoPage();
            return false;
        }
        return true;
    }

    void DebugComponentPerfMonCpu::SetNoPage()
    {
        miCurrentPage = -1;
    }

    void DebugComponentPerfMonCpu::DebugCallbackResetCounters(void* lpUserData)
    {
        static_cast<DebugComponentPerfMonCpu*>(lpUserData)->mbResetMonitors = true;
    }

    void DebugComponentPerfMonCpu::DebugCallbackDumpLogFile(void* lpUserData)
    {
        static_cast<DebugComponentPerfMonCpu*>(lpUserData)->LogBufferDump("d:\\PM_Log");
    }

    // ARTIST 0x82826CB0. One frame record is a u16 monitor count followed by one 10-bit
    // fixed-point u16 value per registered monitor.
    void DebugComponentPerfMonCpu::LogBufferUpdate()
    {
        if (!mpLogBuffer)
            return;

        *mpau16LogBufferWritePtr = static_cast<u16>(PerfMonCpu::GetMonitorCount());
        ++mpau16LogBufferWritePtr;
        for (s32 liIndex = 0; liIndex < PerfMonCpu::GetMonitorCount(); ++liIndex)
        {
            PerfMonCpuMonitorData lData;
            PerfMonCpu::GetMonitorData(liIndex, &lData);
            *mpau16LogBufferWritePtr = static_cast<u16>(lData.mfCurrentValue * 1024.0f);
            ++mpau16LogBufferWritePtr;
        }

        if (reinterpret_cast<u8*>(mpau16LogBufferWritePtr) >= static_cast<u8*>(mpLogBufferEnd))
        {
            mpau16LogBufferWritePtr = static_cast<u16*>(mpLogBuffer);
            mbLogBufferOverflow = true;
        }
    }

    // ARTIST 0x82826D70. Dump one CSV per perfmon page, preserving the circular-record order.
    void DebugComponentPerfMonCpu::LogBufferDump(char* lpFileName)
    {
        if (!mpLogBuffer)
            return;

        for (s32 liPageID = 0; liPageID < E_PMP_MAX; ++liPageID)
        {
            char lacFullFilename[256];
            // ARTIST 0x82826E14 passes the whole StringList slot. The pointer
            // is the low word of the X360 variadic argument slot.
            CgsCore::SnPrintf(lacFullFilename, sizeof(lacFullFilename), "%s_%s.csv", lpFileName,
                              maStringList[liPageID + 1]);
            std::FILE* fp = std::fopen(lacFullFilename, "w");
            if (!fp)
                break;

            s32 liMonitorId;
            for (liMonitorId = 0; liMonitorId < PerfMonCpu::GetMonitorCount(); ++liMonitorId)
            {
                if (PerfMonCpu::GetMonitorPage(liMonitorId) == liPageID)
                {
                    PerfMonCpuMonitorData lMonitorData;
                    PerfMonCpu::GetMonitorData(liMonitorId, &lMonitorData);
                    std::fprintf(fp, "%s, ", lMonitorData.mpcName);
                }
            }
            std::fprintf(fp, "\n");

            u16* lpBuffer = mbLogBufferOverflow
                ? mpau16LogBufferWritePtr : static_cast<u16*>(mpLogBuffer);
            u16* lpBufferEnd = mpau16LogBufferWritePtr;
            do
            {
                u16 lu16NumMonitors = *lpBuffer++;
                for (liMonitorId = 0; liMonitorId < lu16NumMonitors; ++liMonitorId)
                {
                    if (PerfMonCpu::GetMonitorPage(liMonitorId) == liPageID)
                    {
                        std::fprintf(fp, "%.03f, ",
                                     static_cast<f32>(lpBuffer[liMonitorId]) * 0.0009765625f); // ARTIST 0x820DD7D0
                    }
                }
                std::fprintf(fp, "\n");
                lpBuffer += lu16NumMonitors;

                if (lpBuffer >= mpLogBufferEnd)
                {
                    CGS_ASSERT_AT(mbLogBufferOverflow, "mbLogBufferOverflow", CGS_ARTIST_PERFMONCPU_FILE, 810);
                    lpBuffer = static_cast<u16*>(mpLogBuffer);
                }
            }
            while (lpBuffer != lpBufferEnd);

            std::fclose(fp);
        }
    }
}
#undef CGS_ARTIST_PERFMONCPU_FILE
