#ifndef BRN_LUA_CALL_H
#define BRN_LUA_CALL_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetNumResults)

// The file string GetNumResults' inline assert bakes (ARTIST 0x820363FC).
#define CGS_ARTIST_BRNLUACALL_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\game\\BrnLUACall.h"

// BrnGame::LUACall - a small RAII-ish helper that pushes a Lua function and its arguments
// onto a lua_State, invokes it via lua_pcall, and exposes the results. Used by the
// automated-test driver (BrnGame::AutoTestManager) to call into game-side Lua scripts.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   BrnGame::LUACall::Call @ 0x823AA320
//
// Layout (DWARF BrnLUACall.h):
//   +0x0 miNumParams (int32)  +0x4 miNumResults (int32)
//   +0x8 mpLuaHandle (lua_State*)  +0xC mbCalledFunction (bool)
//
// The Lua C API (lua_State / lua_pcall / lua_tolstring / lua_gettop) is an external
// third-party library; per the naming convention its native identifiers are retained.

// ---- Minimal external Lua C API surface used by this TU. -----------------------------
// lua_State is opaque here (the engine only stores/forwards the handle pointer).
struct lua_State;

extern "C"
{
    // @ call sites: lua_pcall(L, nargs, nresults, errfunc) -> 0 on success.
    int         lua_pcall(lua_State* lpLuaState, int liNumArgs, int liNumResults, int liErrFunc);
    // @ call site: lua_tolstring(L, idx, &len) -> the string at the given stack index.
    const char* lua_tolstring(lua_State* lpLuaState, int liIndex, usize* lpuLen);
    // @ call site: lua_gettop(L) -> index of the top stack element (== result count here).
    int         lua_gettop(lua_State* lpLuaState);
    // @ call site: lua_type(L, idx) -> LUA_T* tag (0 == LUA_TNIL, 1 == LUA_TBOOLEAN).
    int         lua_type(lua_State* lpLuaState, int liIndex);
    // @ call site: lua_isnumber(L, idx) -> nonzero if the value is a number.
    int         lua_isnumber(lua_State* lpLuaState, int liIndex);
    // @ call site: lua_isstring(L, idx) -> nonzero if the value is a string.
    int         lua_isstring(lua_State* lpLuaState, int liIndex);
    // @ call site: lua_tonumber(L, idx) -> the value at the index as a double.
    double      lua_tonumber(lua_State* lpLuaState, int liIndex);
    // @ ScriptStateRunning 0x823C5EC4 / 0x823C5EDC (SetFunction / AddArgument inlined).
    void        lua_getfield(lua_State* lpLuaState, int liIndex, const char* lpcKey);
    void        lua_pushstring(lua_State* lpLuaState, const char* lpcString);
    // @ ScriptStateRunning 0x823C5FF4 (ResetStack inlined).
    void        lua_settop(lua_State* lpLuaState, int liIndex);
}

namespace BrnGame
{
    class LUACall
    {
    public:
        // BrnLUACall.h:62 (DWARF). Argument-type tag returned by GetArgType.
        enum EArgType
        {
            E_NUMBER  = 0,
            E_STRING  = 1,
            E_NIL     = 2,
            E_BOOL    = 3,
            E_UNKNOWN = 4,
        };

        // DWARF BrnLUACall.cpp:31 / :42: defined in the .cpp (ARTIST holds no out-of-line copy of either: the
        // unity inlines them into ScriptStateRunning).
        explicit LUACall(lua_State* lpLuaHandle);
        void     SetFunction(const char* lpacFunctionName);
        // DECLARE-ONLY: bodies for the rest of the class live in other TUs.
        void     AddArgument(bool lbValue);
        void     AddArgument(f32 lfValue);
        void     AddArgument(s32 liValue);
        // Header-inline (BrnLUACall.h:83): push the string and count it (ScriptStateRunning 0x823C5EDC..0x823C5EE8).
        void     AddArgument(const char* lpacValue) { lua_pushstring(mpLuaHandle, lpacValue); ++miNumParams; }

        // @ 0x823AA320. Invoke the pushed function via lua_pcall; on failure fire an assert
        // with the Lua error string; then reset the param count and cache the result count.
        void Call();

        // Header-inline (BrnLUACall.h:92), assert at :250 (`li r5,0xFA`, ScriptStateRunning 0x823C5EF0..0x823C5F18).
        s32         GetNumResults()
        {
            CGS_ASSERT_AT(mbCalledFunction, "mbCalledFunction", CGS_ARTIST_BRNLUACALL_H_FILE, 250);
            return miNumResults;
        }
        f32         GetFloat32(s32 liResultIndex);
        s32         GetInt32(s32 liResultIndex);
        const char* GetString(s32 liResultIndex) const;
        bool        GetBool(s32 liResultIndex) const;
        bool        IsNumber(s32 liResultIndex) const;
        bool        IsString(s32 liResultIndex) const;
        bool        IsBool(s32 liResultIndex) const;
        bool        IsNil(s32 liResultIndex) const;
        EArgType    GetArgType(s32 liResultIndex) const;
        // Header-inline (BrnLUACall.h:122): ScriptStateRunning ends with `lua_settop(<the call's own handle>, 0)`
        // (0x823C5FF0: `lwz r3,0x68(r1)`), not the manager's.
        void        ResetStack() { lua_settop(mpLuaHandle, 0); }

    private:
        s32 ResultIndexToStackIndex(s32 liResultIndex) const;

        s32        miNumParams;       // +0x0
        s32        miNumResults;      // +0x4
        lua_State* mpLuaHandle;       // +0x8
        bool       mbCalledFunction;  // +0xC
    };
}


namespace BrnGame {
    // @ 0x823C0298
    inline LUACall::EArgType LUACall::GetArgType(s32 liResultIndex) const
    {
        if (IsNil(liResultIndex))
            return E_NIL;
        if (IsNumber(liResultIndex))
            return E_NUMBER;
        if (IsString(liResultIndex))
            return E_STRING;
        if (IsBool(liResultIndex))
            return E_BOOL;

        // Unconditional fall-through: fire the assert then return E_UNKNOWN.
        CGS_FAIL_AT("Could not derive arg type", CGS_ARTIST_BRNLUACALL_H_FILE, 198);
        return E_UNKNOWN;
    }

    // @ 0x823C5C60
    inline s32 LUACall::GetInt32(s32 liResultIndex)
    {
        CGS_ASSERT_AT(IsNumber(liResultIndex), "IsNumber(liResultIndex)", CGS_ARTIST_BRNLUACALL_H_FILE, 149);

        // fctiwz f0, f1 ; stfiwx -- truncate the Lua number to a 32-bit int.
        return static_cast<s32>(lua_tonumber(mpLuaHandle, ResultIndexToStackIndex(liResultIndex)));
    }

    // @ 0x823C5CF0
    inline const char* LUACall::GetString(s32 liResultIndex) const
    {
        CGS_ASSERT_AT(IsString(liResultIndex), "IsString(liResultIndex)", CGS_ARTIST_BRNLUACALL_H_FILE, 156);

        // li r5, 0 -- length out-param is null.
        return lua_tolstring(mpLuaHandle, ResultIndexToStackIndex(liResultIndex), 0);
    }
}

#endif
