#include "CgsStringUtils.h"

#include <GameShared/GameClasses/Core/CgsAssert.h>
#include <GameShared/GameClasses/Development/CgsStrStream.h>

#include <cctype>
#include <cstdarg>
#include <cstring>
#include <stdio.h>

// ARTIST 0x82815D80 streams its assertion and passes signed char to tolower
// (extsb at 0x82815E30). DecFIGS declares a void return.
void CGSSTRNLOWER(char* pcString, u32 uMaxLen)
{
    CGS_ASSERT_STREAM_AT(pcString, "Passed a null string to CGSSTRNLOWER",
        "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\core\\CgsStringUtils.cpp", 48);

    for (u32 luIndex = 0; *pcString; ++luIndex)
    {
        if (luIndex >= uMaxLen)
            break;
        *pcString = static_cast<char>(tolower(*pcString));
        ++pcString;
    }
}
