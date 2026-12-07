#pragma once

// CgsAttribSysConstants.h -- the AttribSys platform constants (DecFIGS dwarfdump CgsAttribSysConstants.h:35).
//
// KPAC_ATTRIBSYS_PLATFORM_ID is a writable `const char*` slot, not a literal at the use: ARTIST's
// CgsAttribSysModule::AttribulatorGameTalkHandler 0x8280FF50 loads the pointer from the .data word at 0x82F3102C
// (`lis` + `lwz`) and compares the message's channel against it; the word holds 0x820D877C, the string
// "AttribSys.xenon". The variable is defined here, so exactly one translation unit may include this header (the
// AttribSys unity reaches it through CgsAttribSysModule.cpp).

namespace CgsAttribSys
{
    const char* KPAC_ATTRIBSYS_PLATFORM_ID = "AttribSys.xenon";
}
