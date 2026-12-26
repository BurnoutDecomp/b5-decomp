#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsID.h"                                 // CgsID (u64) -- mnCurrentGuiPage
#include "GameShared/GameClasses/Development/Log/CgsLogFile.h"                  // CgsDev::Log::LogFile          mAutoTestLogFile
#include "GameShared/GameClasses/Development/Log/CgsLogChannelOutput.h"         // CgsDev::Log::LogChannelOutput mAutoTestLogChannel
#include "GameShared/GameClasses/Development/Log/CgsLogCombined.h"              // CgsDev::Log::LogCombined      mAutoTestLog

// BrnGame::AutoTestManager - the automated-test driver. It owns a Lua-scripted test harness
// (macScript holds one loaded test script, KI_MAX_SCRIPT_SIZE bytes) plus a three-way logging
// fan-out: a raw log file (mAutoTestLogFile), a channelled console output (mAutoTestLogChannel)
// and a combined sink (mAutoTestLog) that AddStream()s the other two so every test line lands in
// both places. The script FSM (meScriptState) presses pad buttons through maActions / mbControlPad.
//
// Reconstructed from the DecFIGS DWARF (GameSource/Game/BrnAutoTestManager.h) gated on the X360
// ledger, with the constructor (this TU) grounded in BURNOUT_X360_ARTIST.XEX @ 0x827DB4C0. The
// ctor default-constructs the three log members in declaration order (the X360 emits each member's
// base StrStreamBase vtable store + value-init then patches in the derived vtable): LogFile sets
// its handle to INVALID_HANDLE_VALUE (-1), LogChannelOutput sets miChannel to -1, and LogCombined
// zeroes its four mapStreams slots. The members past mAutoTestLog are left for Init() (the ctor
// does not touch them in the asm).

// Forward declarations for types referenced only by method DECLARATIONS bodied in other TUs (no
// layout dependency here, so the heavy headers stay out of this constructor TU).
struct lua_State;
namespace BrnGame { class BrnGameModule; }
namespace CgsDev { struct PerfMonCpuMonitorData; struct PerfMonGpuMonitorData; }
namespace CgsResource { struct PoolStats; }
namespace CgsInput { namespace InputIO { struct ActionInfo; } }

namespace BrnGame
{
    // BrnAutoTestManager.h:48 (DWARF) -- the loaded-script buffer size (15360 == 15 KiB).
    const s32 KI_MAX_SCRIPT_SIZE = 15360;

    // BrnAutoTestManager.cpp:88 / :163 (DWARF `extern`): free functions with external linkage. ARTIST 0x823A9150 /
    // 0x823A9218; LoadScripts and ScriptStateLoading call them.
    void OpenLUALibs(lua_State* lpLuaHandle);
    void GetScriptName(char* lpcName, s32 liBufferSize, const char* lpcScriptName);

    struct AutoTestManager
    {
        // BrnAutoTestManager.h:93 (DWARF) -- the script FSM states.
        enum EScriptState
        {
            eScriptFinished   = 0,
            eScriptRunning    = 1,
            eScriptLoading    = 2,
            eScriptInitialise = 3,
        };

        // X360 0x827DB4C0. Default-construct the harness: brings up the three log streams (file,
        // channel, combined) and leaves the script/FSM/pad state for Init().
        // AutoTestManager() is implicit: ARTIST emits it (0x827DB4C0) among the compiler-made members.

        // --- public interface (DWARF, bodied in other TUs) ---
        void Init(BrnGame::BrnGameModule* lpGameModule);
        void Update();
        void FillKeyBindings(CgsInput::InputIO::ActionInfo* lpActionInfo);

        // --- LUA C callbacks (DWARF, bodied in other TUs) ---
        static s32 LUACBCallDebugFunction(lua_State* lpLua);
        static s32 LUACBRecordLog(lua_State* lpLua);
        // ARTIST823C6150 / DecFIGS2E7BD8: Lua handle in r3, no receiver.
        static s32 LUACBPressButton(lua_State* lpLua);
        static s32 LUACBAcquirePad(lua_State* lpLua);
        static s32 LUACBRelinquishPad(lua_State* lpLua);
        static s32 LUACBActivateDebugComponent(lua_State* lpLua);
        static s32 LUACBDeactivateDebugComponent(lua_State* lpLua);

    private:
        // The three gamestate-dump report visitors take the record first and the log stream as
        // the user data; they have no `this`.
        static void PerfMonCpuReportCallback(const CgsDev::PerfMonCpuMonitorData& lrData, void* lpUserData);
        static void PerfMonGpuReportCallback(const CgsDev::PerfMonGpuMonitorData& lrData, void* lpUserData);
        static void PoolReportCallback(const CgsResource::PoolStats& lrStats, void* lpUserData);
        // Write the gamestate XML capture (build, capture time, cpu/gpu monitors, pools) to
        // lpcName (default "gamestate.xml") under the FOPEN directory, while in game.
        void DumpGameState(const char* lpcName);
        bool IsInGame();
        // --- other private helpers (bodied in other TUs) ---
        void GetCurrentGameState();
        static void* LuaAllocator(void* lpUserData, void* lpPtr, size_t luOldSize, size_t luNewSize);
        // lua_Reader (lua_State*, void* ud, size_t*): ARTIST 0x823A9650 takes the manager as `ud` (r4), no `this`.
        static const char* ScriptReader(lua_State* lpLuaHandle, void* lpUserData, size_t* lpSizeOfScript);
        void LoadScripts();
        void UpdateScriptFSM();
        void ScriptStateRunning();
        void ScriptStateLoading();
        void ScriptStateFinished();
        void ScriptStateInitialise();

    private:
        // Layout from DWARF (BrnAutoTestManager.h). On X360 the log members begin at this+0x3C04
        // (macScript == 0x3C00 bytes, then the 4-byte mpGameModule pointer), which the ctor asm
        // confirms by writing the first log vtable at 0x3C04.
        char                          macScript[KI_MAX_SCRIPT_SIZE];   // [+0x0000] loaded test script
        BrnGame::BrnGameModule*       mpGameModule;                    // [+0x3C00] set by Init()
        CgsDev::Log::LogFile          mAutoTestLogFile;                // [+0x3C04] raw log-file sink
        CgsDev::Log::LogChannelOutput mAutoTestLogChannel;             // [+0x3C10] channelled console sink
        CgsDev::Log::LogCombined      mAutoTestLog;                    // [+0x3C1C] combined fan-out sink
        s32                           miFramesSinceLastGameStateSave;
        CgsID                         mnCurrentGuiPage;
        s32                           miNumScriptsLoaded;
        lua_State*                    mpLuaHandle;
        EScriptState                  meScriptState;
        bool                          mbLoadComplete;
        f32                           maActions[61];
        bool                          mbControlPad;
    };
}
