#include "GameSource/Game/BrnAutoTestManager.h"
#include "GameSource/Game/BrnLUACall.h"                                       // LUACall (ScriptStateRunning)
#include "GameShared/GameClasses/Core/CgsID.h"                                 // CgsIDUnCompress / KI_CGSID_STRING_LEN
#include "GameSource/Game/BrnGameModule.hpp"                                   // gpBurnoutGame / GetGameTimer / GetGameDataModule
#include "GameSource/Resource/BrnGameDataModule.h"                             // GameDataModule::DebugReportPools
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                        // CgsCore::StrCpy / StrCat
#include "GameShared/GameClasses/System/CgsHardwareInit.h"                     // HardwareInit::GetFOPENDirectory
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h"              // InputIO::ActionInfo
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"            // CgsResource::PoolStats
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/PerfMon/Gpu/CgsPerfMonGpu.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/BrnAutoTestManager.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
    typedef int (*AutoTestLuaFunction)(lua_State*);
    lua_State* lua_newstate(void* (*)(void*, void*, size_t, size_t), void*);
    void lua_pushcclosure(lua_State*, AutoTestLuaFunction, int);
    void lua_pushstring(lua_State*, const char*);
    void lua_call(lua_State*, int, int);
    void lua_setfield(lua_State*, int, const char*);
    void lua_settop(lua_State*, int);
    int luaopen_base(lua_State*);
    int luaopen_package(lua_State*);
    int luaopen_table(lua_State*);
    int luaopen_io(lua_State*);
    int luaopen_string(lua_State*);
    int luaopen_math(lua_State*);
    int luaopen_debug(lua_State*);
    int luaL_loadfile(lua_State*, const char*);
    int lua_load(lua_State*, const char* (*)(lua_State*, void*, size_t*), void*, const char*);
}

// Lua 5.1 luaconf.h: the globals table's pseudo-index (ARTIST passes -0x2712 to lua_setfield / lua_getfield).
static const int LUA_GLOBALSINDEX = -10002;

// BrnGame::AutoTestManager::AutoTestManager @ 0x827DB4C0 (BURNOUT_X360_ARTIST.XEX).
//
// The X360 constructor is nothing but member sub-object construction of the three log streams, in
// declaration order (the buffer/pointer members before them are left for Init()):
//
//   this+0x3C04  mAutoTestLogFile    -> StrStreamBase() (vtable off_82000D00, mePrintMode=0),
//                                       miFile = -1 (INVALID_HANDLE_VALUE), then LogFile vtable
//                                       off_820CDC9C.
//   this+0x3C10  mAutoTestLogChannel -> StrStreamBase(), miChannel = -1, then LogChannelOutput
//                                       vtable off_82014B8C.
//   this+0x3C1C  mAutoTestLog        -> StrStreamBase(), mapStreams[0..3] = 0, then LogCombined
//                                       vtable off_820AB7AC.
//
// Each member's own default constructor reproduces its vtable store + value-init, so the body is
// empty; the trailing zeroes the asm writes at 0x3C24..0x3C30 are LogCombined's four mapStreams
// slots. No other member is touched by the constructor (Hex-Rays' "BasePriorityQueue::Clear" calls
// are the misnamed StrStreamBase base ctor at each embedded log object).

namespace BrnGame
{
    // DWARF BrnAutoTestManager.cpp:70 / :72. ARTIST keeps the name pointer in .data (0x82CDBF3C, "gamestate.xml" 0x82034CC0).
    static const char* gacGameStateDumpFile = "gamestate.xml";
    const s32 KI_DUMP_FRAMES_COUNT = 600;

    // ARTIST 823C0438. The log sinks are already constructed by the constructor.
    void AutoTestManager::Init(BrnGameModule* lpGameModule)
    {
        mpGameModule = lpGameModule;
        miFramesSinceLastGameStateSave = 0;
        miNumScriptsLoaded = 0;
        mpLuaHandle = 0;
        meScriptState = eScriptLoading;
        mbControlPad = true;
        mAutoTestLogChannel.SetChannel(static_cast<CgsDev::Log::LogChannelOutput::EUserChannel>(0));
        mAutoTestLog.AddStream(&mAutoTestLogFile);
        mAutoTestLog.AddStream(&mAutoTestLogChannel);
        for (s32 i = 0; i < 61; ++i)
            maActions[i] = 0.0f;
        LoadScripts();
    }

    // ARTIST @0x823A95B8. While the test harness owns the controller, publish its
    // 61 values into the value half of the port's ActionInfo table; status words are untouched.
    void AutoTestManager::FillKeyBindings(CgsInput::InputIO::ActionInfo* lpBindingInfo)
    {
        if (!mbControlPad)
            return;

        for (s32 lnCount = 0; lnCount < 61; ++lnCount)
        {
            lpBindingInfo[lnCount].SetValue(maActions[lnCount]);
        }
    }

    // BrnAutoTestManager.cpp:88, ARTIST 0x823A9150: base library first, then each entry of the library table
    // (ARTIST .rdata 0x82035274: package, table, io, string, math, debug, then {0, 0}) is opened by pushing its
    // opener, the library name, and calling it with one argument and no results.
    void OpenLUALibs(lua_State* lpLuaHandle)
    {
        struct LuaLibrary { const char* mpcName; AutoTestLuaFunction mpFunction; };
        static const LuaLibrary kaLibraries[] = {
            { "package", luaopen_package }, { "table", luaopen_table },
            { "io", luaopen_io }, { "string", luaopen_string },
            { "math", luaopen_math }, { "debug", luaopen_debug }, { 0, 0 }
        };

        luaopen_base(lpLuaHandle);
        for (const LuaLibrary* lpLibrary = kaLibraries; lpLibrary->mpFunction; ++lpLibrary)
        {
            lua_pushcclosure(lpLuaHandle, lpLibrary->mpFunction, 0);
            lua_pushstring(lpLuaHandle, lpLibrary->mpcName);
            lua_call(lpLuaHandle, 1, 0);
        }
    }

    void* AutoTestManager::LuaAllocator(void*, void* lpPtr, size_t, size_t luNewSize)
    {
        if (luNewSize == 0)
        {
            free(lpPtr);
            return 0;
        }
        return realloc(lpPtr, luNewSize);
    }

    // BrnAutoTestManager.cpp:163, ARTIST 0x823A9218: "<FOPEN dir>TESTINGSCRIPTS<last char of the dir><script>" with
    // any CR / LF the script list carried cut off. The directory getter is called once per use (three calls,
    // evaluated right to left: the length, the last character, then the `%s` argument).
    void GetScriptName(char* lpcName, s32 liBufferSize, const char* lpcScriptName)
    {
        if (CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile())
        {
            CgsCore::SPrintf(lpcName, liBufferSize, "%sTESTINGSCRIPTS%c%s",
                CgsSystem::HardwareInit::GetFOPENDirectory(),
                CgsSystem::HardwareInit::GetFOPENDirectory()[strlen(CgsSystem::HardwareInit::GetFOPENDirectory()) - 1],
                lpcScriptName);

            const s32 liLength = static_cast<s32>(strlen(lpcName));
            for (s32 liIndex = 0; liIndex < liLength; ++liIndex)
            {
                if (lpcName[liIndex] == '\r' || lpcName[liIndex] == '\n')
                {
                    lpcName[liIndex] = 0;
                }
            }
        }
    }

    void AutoTestManager::LoadScripts()
    {
        if (CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile())
        {
            char lacLine[1024];
            char lacFileName[1024];
            GetScriptName(lacFileName, sizeof(lacFileName), CgsSystem::HardwareInit::GetAutoScriptToRun());

            FILE* lpFile = fopen(lacFileName, "r");
            if (lpFile)
            {
                memset(macScript, 0, sizeof(macScript));
                while (!feof(lpFile))
                {
                    fgets(lacLine, sizeof(lacLine), lpFile);
                    if (!feof(lpFile))
                    {
                        CgsCore::StrCat(macScript, sizeof(macScript), lacLine);
                    }
                }
                fclose(lpFile);
                ++miNumScriptsLoaded;
                mpLuaHandle = lua_newstate(&AutoTestManager::LuaAllocator, 0);
                OpenLUALibs(mpLuaHandle);
                CGS_ASSERT_AT(mpLuaHandle, "mpLuaHandle", CGS_ARTIST_FILE, 238);
            }

            struct LuaCallback { const char* mpcName; AutoTestLuaFunction mpFunction; };
            static const LuaCallback kaCallbacks[] = {
                { "CallDebugFunction", &AutoTestManager::LUACBCallDebugFunction },
                { "RecordLog", &AutoTestManager::LUACBRecordLog },
                { "PressButton", &AutoTestManager::LUACBPressButton },
                { "AcquirePad", &AutoTestManager::LUACBAcquirePad },
                { "RelinquishPad", &AutoTestManager::LUACBRelinquishPad },
                { "ActivateDebugComponent", &AutoTestManager::LUACBActivateDebugComponent },
                { "DeactivateDebugComponent", &AutoTestManager::LUACBDeactivateDebugComponent },
                { 0, 0 }
            };
            for (const LuaCallback* lpCallback = kaCallbacks; lpCallback->mpcName; ++lpCallback)
            {
                CGS_ASSERT_AT(mpLuaHandle, "mpLuaHandle", CGS_ARTIST_FILE, 245);
                lua_pushcclosure(mpLuaHandle, lpCallback->mpFunction, 0);
                lua_setfield(mpLuaHandle, LUA_GLOBALSINDEX, lpCallback->mpcName);
                lua_settop(mpLuaHandle, 0);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Registered function " << lpCallback->mpcName << "\n";
            }
        }
    }

    // BrnAutoTestManager.cpp:265..:273, expanded in Update (ARTIST 0x823CBDA4..0x823CBDDC): the id of the screen flow's
    // current state, "NOSCREEN" while it has none.
    void AutoTestManager::GetCurrentGameState()
    {
        mnCurrentGuiPage = 0x9B6215DFD1DE2000ull;   // "NOSCREEN"; ARTIST 0x823CBDA4..0x823CBDB4
        if (gpBurnoutGame->GetGuiModule().GetScreenFlow()->GetStateMachine().GetCurrentState())
        {
            mnCurrentGuiPage = gpBurnoutGame->GetGuiModule().GetScreenFlow()->GetStateMachine().GetCurrentState()->GetId();
        }
    }

    // BrnAutoTestManager.cpp:334, ARTIST 0x823CBD80.
    void AutoTestManager::Update()
    {
        if (CgsSystem::HardwareInit::HasDetectedAutomatedTestingFile())
        {
            GetCurrentGameState();
            UpdateScriptFSM();
        }
    }

    // BrnAutoTestManager.cpp:363, expanded in Update (ARTIST 0x823CBE20): a finished script is loaded again.
    void AutoTestManager::ScriptStateFinished()
    {
        meScriptState = eScriptLoading;
    }

    // BrnAutoTestManager.cpp:443, ARTIST 0x823A9650: lua_load's reader hands over the whole script on the first
    // call and nothing after (mbLoadComplete, set by ScriptStateLoading).
    const char* AutoTestManager::ScriptReader(lua_State* lpLuaHandle, void* lpUserData, size_t* lpSizeOfScript)
    {
        AutoTestManager* lpAutoTest = static_cast<AutoTestManager*>(lpUserData);

        if (lpAutoTest->mbLoadComplete)
        {
            return 0;
        }

        lpAutoTest->mbLoadComplete = true;
        *lpSizeOfScript = strlen(lpAutoTest->macScript);
        return lpAutoTest->macScript;
    }

    // BrnAutoTestManager.cpp:471, ARTIST 0x823A9698: run each helper script (PAD.LUA, UTILS.LUA, STARTGAME.LUA, in
    // the non-const pointer table ARTIST keeps in .data at 0x82CDBF2C), then the loaded test script, then move on to
    // initialisation. Each load / call failure asserts with Lua's own error text.
    void AutoTestManager::ScriptStateLoading()
    {
        s32 lnResult;
        static const char* kapcSubModuleScripts[] = { "PAD.LUA", "UTILS.LUA", "STARTGAME.LUA", 0 };

        mbLoadComplete = false;

        for (s32 liSubModuleIndex = 0; kapcSubModuleScripts[liSubModuleIndex]; ++liSubModuleIndex)
        {
            char lacBuffer[1024];
            GetScriptName(lacBuffer, sizeof(lacBuffer), kapcSubModuleScripts[liSubModuleIndex]);

            lnResult = luaL_loadfile(mpLuaHandle, lacBuffer);
            CGS_ASSERT_AT(lnResult == 0, lua_tolstring(mpLuaHandle, -1, 0), CGS_ARTIST_FILE, 485);
            lnResult = lua_pcall(mpLuaHandle, 0, -1, 0);
            CGS_ASSERT_AT(lnResult == 0, lua_tolstring(mpLuaHandle, -1, 0), CGS_ARTIST_FILE, 487);
        }

        lnResult = lua_load(mpLuaHandle, &AutoTestManager::ScriptReader, this, "Automated Testing Script");
        CGS_ASSERT_AT(lnResult == 0, lua_tolstring(mpLuaHandle, -1, 0), CGS_ARTIST_FILE, 493);
        lnResult = lua_pcall(mpLuaHandle, 0, -1, 0);
        CGS_ASSERT_AT(lnResult == 0, lua_tolstring(mpLuaHandle, -1, 0), CGS_ARTIST_FILE, 495);

        meScriptState = eScriptInitialise;
    }

    // BrnAutoTestManager.cpp:509, ARTIST 0x823A9808: call the script's global Initialise() and start running.
    void AutoTestManager::ScriptStateInitialise()
    {
        s32 lnResult;

        lua_getfield(mpLuaHandle, LUA_GLOBALSINDEX, "Initialise");
        lnResult = lua_pcall(mpLuaHandle, 0, 0, 0);
        CGS_ASSERT_AT(lnResult == 0, lua_tolstring(mpLuaHandle, -1, 0), CGS_ARTIST_FILE, 516);
        lua_settop(mpLuaHandle, 0);

        meScriptState = eScriptRunning;
    }

    // BrnAutoTestManager.cpp:534..:561, expanded in Update (ARTIST 0x823CBDE0..0x823CBE78).
    void AutoTestManager::UpdateScriptFSM()
    {
        if (mpLuaHandle)
        {
            switch (meScriptState)
            {
            case eScriptFinished:
                ScriptStateFinished();
                break;

            case eScriptRunning:
                ScriptStateRunning();
                break;

            case eScriptLoading:
                ScriptStateLoading();
                break;

            case eScriptInitialise:
                ScriptStateInitialise();
                break;
            }
        }
    }

    // ARTIST 0x823C5E70 (DWARF BrnAutoTestManager.cpp lists no locals for it; the :412 / :422 asserts are the two
    // inner ones). Clear the pad actions, call the script's global Update(<current gui page name>), and apply its
    // single result: a number presses that action, a string names a debug function to run.
    void AutoTestManager::ScriptStateRunning()
    {
        for (s32 lnCount = 0; lnCount < 61; ++lnCount)
            maActions[lnCount] = 0.0f;

        LUACall lCall(mpLuaHandle);
        lCall.SetFunction("Update");

        char lacPageName[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(mnCurrentGuiPage, lacPageName);
        lCall.AddArgument(lacPageName);

        lCall.Call();

        if (lCall.GetNumResults() == 1)
        {
            switch (lCall.GetArgType(0))
            {
            case LUACall::E_NUMBER:
                if (lCall.GetInt32(0) >= 0)
                {
                    maActions[lCall.GetInt32(0)] = 1.0f;
                }
                break;

            case LUACall::E_STRING:
            {
                const char* lpDebugFunctionToCall = lCall.GetString(0);
                CGS_ASSERT_AT(lpDebugFunctionToCall != 0, "lpDebugFunctionToCall", CGS_ARTIST_FILE, 412);
                gpBurnoutGame->GetDebugManager().CallFunction(lpDebugFunctionToCall);
                break;
            }

            default:
                CGS_FAIL_AT("Invalid return value type for update script\n", CGS_ARTIST_FILE, 422);
                break;
            }
        }

        lCall.ResetStack();
    }

    namespace
    {
        // The GUI page the game is on while driving; the gamestate dump only runs there.
        const CgsID KN_IN_GAME_GUI_PAGE = 0x7E1706CEC8040000ull;   // ARTIST 0x823C04F4..0x823C0504
    }

    bool AutoTestManager::IsInGame()
    {
        if (!gpBurnoutGame->GuiAcceptsControllerInput())
        {
            return false;
        }
        if (mnCurrentGuiPage != KN_IN_GAME_GUI_PAGE)
        {
            return false;
        }
        return true;
    }

    void AutoTestManager::PerfMonCpuReportCallback(const CgsDev::PerfMonCpuMonitorData& lrData, void* lpUserData)
    {
        CgsDev::StrStreamBase& lrStream = *static_cast<CgsDev::StrStreamBase*>(lpUserData);

        lrStream << "        <cpumonitor";
        lrStream << " name=\"";
        lrStream << lrData.mpcName;
        lrStream << "\"";
        lrStream << " currentvalue=\"";
        lrStream << lrData.mfCurrentValue << "\"";
        lrStream << " averagevalue=\"";
        lrStream << lrData.mfAverageValue << "\"";
        lrStream << " maxvalue=\"";
        lrStream << lrData.mfMinMaxValue << "\"";
        lrStream << " cpubudget=\"";
        lrStream << lrData.mfCpuBudget << "\"";
        lrStream << " numcalls=\"";
        lrStream << lrData.miNumCalls << "\"";
        lrStream << " maxcalls=\"";
        lrStream << lrData.miMaxCalls << "\"";
        lrStream << " />\n";
    }

    void AutoTestManager::PerfMonGpuReportCallback(const CgsDev::PerfMonGpuMonitorData& lrData, void* lpUserData)
    {
        CgsDev::StrStreamBase& lrStream = *static_cast<CgsDev::StrStreamBase*>(lpUserData);

        lrStream << "        <gpumonitor";
        lrStream << " name=\"";
        lrStream << lrData.mpcName;   // operator<<(const char*) supplies "<NULLSTRING>"
        lrStream << "\"";
        lrStream << " currentvalue=\"";
        lrStream << lrData.mfCurrentValue << "\"";
        lrStream << " overbudget=\"";
        lrStream << lrData.mbOverBudget;
        lrStream << "\"";
        lrStream << " />\n";
    }

    // One <pool> element with a <memtype> child per memory type.
    void AutoTestManager::PoolReportCallback(const CgsResource::PoolStats& lrStats, void* lpUserData)
    {
        CgsDev::StrStreamBase& lrStream = *static_cast<CgsDev::StrStreamBase*>(lpUserData);

        lrStream << "        <pool";
        lrStream << " name=\"";
        lrStream << lrStats.mpcPoolName;   // operator<<(const char*) supplies "<NULLSTRING>" (ARTIST 0x823A9D84)
        lrStream << "\"";
        lrStream << " maxresources=\"";
        lrStream << lrStats.miPoolMaxResources << "\"";
        lrStream << " usedresources=\"";
        lrStream << lrStats.miPoolUsedResources << "\"";
        lrStream << " freeresources=\"";
        lrStream << lrStats.miPoolFreeResources << "\"";
        lrStream << " >\n";

        for (s32 liMemType = 0; liMemType < 3; ++liMemType)
        {
            lrStream << "            <memtype";
            lrStream << " id=\"";
            lrStream << liMemType;
            lrStream << "\"";
            lrStream << " size=\"";
            lrStream << lrStats.maiHeapSize[liMemType];
            lrStream << "\"";
            lrStream << " used=\"";
            lrStream << lrStats.maiHeapUsed[liMemType];
            lrStream << "\"";
            lrStream << " free=\"";
            lrStream << lrStats.maiHeapFree[liMemType];
            lrStream << "\"";
            lrStream << " maxresources=\"";
            lrStream << lrStats.maiHeapMaxResources[liMemType];
            lrStream << "\"";
            lrStream << " usedresources=\"";
            lrStream << lrStats.maiHeapUsedResources[liMemType];
            lrStream << "\"";
            lrStream << " freeresources=\"";
            lrStream << lrStats.maiHeapFreeResources[liMemType];
            lrStream << "\"";
            lrStream << " largestfreeblock=\"";
            lrStream << lrStats.maiHeapLargestBlock[liMemType];
            lrStream << "\"";
            lrStream << " />\n";
        }

        lrStream << "        </pool>\n";
    }

    // The capture time is the game timer's whole ticks plus its accumulator. The build date and
    // time are the compiler's.
    void AutoTestManager::DumpGameState(const char* lpcFileName)
    {
        if (IsInGame())
        {
            const char* lpcFileNameToUse = (lpcFileName != 0) ? lpcFileName : gacGameStateDumpFile;

            ++miFramesSinceLastGameStateSave;
            if (miFramesSinceLastGameStateSave >= KI_DUMP_FRAMES_COUNT)
            {
                miFramesSinceLastGameStateSave = 0;
            }

            mAutoTestLogChannel << "\n------------BEGGINING LOG-------------\n";

            char lacFileName[1024];
            CgsCore::StrCpy(lacFileName, sizeof(lacFileName), CgsSystem::HardwareInit::GetFOPENDirectory());
            CgsCore::StrCat(lacFileName, sizeof(lacFileName), lpcFileNameToUse);
            mAutoTestLogFile.Open(lacFileName, true);

            mAutoTestLog << "<capture>\n";
            mAutoTestLog << "    <buildconfiguration>artist</buildconfiguration>\n";
            mAutoTestLog << "    <platform>X360</platform>\n";
            // __DATE__ and __TIME__ as ARTIST was built (0x823C0830).
            mAutoTestLog << "    <builddate>" << "Jan 30 2008" << "</builddate>\n";
            mAutoTestLog << "    <buildtime>" << "18:45:32" << "</buildtime>\n";
            mAutoTestLog << "    <capturetime>" << mpGameModule->GetGameTimer().GetTime() << "</capturetime>\n";

            mAutoTestLog << "    <cpumonitors>\n";
            CgsDev::PerfMonCpu::ReportMonitors(&AutoTestManager::PerfMonCpuReportCallback, &mAutoTestLog, CgsDev::E_PMP_MAX);
            mAutoTestLog << "    </cpumonitors>\n";

            mAutoTestLog << "    <gpumonitors>\n";
            CgsDev::PerfMonGpu::ReportMonitors(&AutoTestManager::PerfMonGpuReportCallback, &mAutoTestLog, true);
            mAutoTestLog << "    </gpumonitors>\n";

            mAutoTestLog << "    <pools>\n";
            mpGameModule->GetGameDataModule().DebugReportPools(&AutoTestManager::PoolReportCallback, &mAutoTestLog);
            mAutoTestLog << "    </pools>\n";

            mAutoTestLog << "</capture>\n";
            mAutoTestLogFile.Close();

            mAutoTestLogChannel << "\n------------LOG COMPLETE-------------\n";
        }
    }
}

#undef CGS_ARTIST_FILE
