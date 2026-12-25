#pragma once

// ===========================================================================
//  AptActionDefineFunction2.h  --  EATech Apt (ActionScript player)
//  ActionDefineFunction2 bytecode-record accessor.
//
//  ActionScript's ActionDefineFunction2 opcode carries a 16-bit register/scope
//  flags word. AptAction_DefineFunction2 is a namespace of free helpers (no
//  `this`; the X360 symbol is AptAction_DefineFunction2::getDF2Flag) that read
//  fields out of the raw, in-stream action record.
//
//  NO DWARF exists for this class (X360-only). The 16-bit flags word at +0x0A
//  is derived STRICTLY from the X360 binary:
//      AptAction_DefineFunction2::getDF2Flag  @ 0x82AD5230
// ===========================================================================

#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptExport.h"

struct AptScriptFunction2ByteCode;   // AptScriptFunction2.h: the action record

namespace AptAction_DefineFunction2
{
    // @0x82AD5230 -- test one of the DefineFunction2 flags: the signed halfword at +0x0A (`lha`) against
    // 1 << nFlagBit (`slw` on the whole r4: an int, not a char).
    APT_EXPORT int getDF2Flag(const AptScriptFunction2ByteCode* pRecord, int nFlagBit);
}
