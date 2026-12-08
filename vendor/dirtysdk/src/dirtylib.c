// DirtySDK dirtysock -- dirtylib.c (DecFIGS core/source/dirtysock/dirtylib.c): the idle-function list and
// NetPrintfVerboseCode. NetPrintfCode belongs to the platform file (x360/dirtylib_x360.cpp, ARTIST
// 0x82B29970 sits with the platform's critical-section and thread code), not to this unit.

#include "dirtylib.h"
#include "platform.h"
#include "x360/dirtylib_x360_internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <ctype.h>

#define WIN32_LEAN_AND_MEAN
#include <xtl.h>

// DecFIGS dirtylib.c:33 and :40: the idle list and its size are file-scope statics (printed without
// `extern`, global namespace). ARTIST keeps the size word right after the 256-byte list (0x8324EBE0 +
// 0x100), the two statics being all the .bss this source file owns.
static int32_t _NetLib_iIdleSize;
static struct { void (*pProc)(void*); void* pRef; } _NetLib_IdleList[32];

// DecFIGS dirtylib.c:70
void NetIdleReset(void) { _NetLib_iIdleSize = 0; }

// DecFIGS dirtylib.c:94 (no locals)
void NetIdleAdd(void (*pProc)(void*), void* pRef)
{
    if (pProc == NULL)
    {
        NetPrintfCode("dirtylib: attempt to add an invalid idle function\n");
    }
    else
    {
        _NetLib_IdleList[_NetLib_iIdleSize].pProc = pProc;
        _NetLib_IdleList[_NetLib_iIdleSize++].pRef = pRef;
    }
}

// DecFIGS dirtylib.c:127
void NetIdleDel(void (*pProc)(void*), void* pRef)
{
    int32_t iProc;
    if (!pProc)
    {
        NetPrintfCode("dirtylib: attempt to delete an invalid idle function\n");
        return;
    }
    for (iProc = 0; iProc < _NetLib_iIdleSize; ++iProc)
        if (_NetLib_IdleList[iProc].pProc == pProc && _NetLib_IdleList[iProc].pRef == pRef)
        {
            _NetLib_IdleList[iProc].pProc = 0;
            _NetLib_IdleList[iProc].pRef = 0;
            return;
        }
}

// DecFIGS dirtylib.c:167; ARTIST 0x82B2FE70 loads the crit pointer from .data (0x82F7F8B8) on every use.
void NetIdleDone(void)
{
    NetCritEnter(_NetLib_pIdleCrit);
    NetCritLeave(_NetLib_pIdleCrit);
}

// DecFIGS dirtylib.c:190: locals iProc (:191), pProc / pRef (:200, :201 in the call arm)
void NetIdleCall(void)
{
    int32_t iProc;
    if (NetCritTry(_NetLib_pIdleCrit))
    {
        for (iProc = 0; iProc < _NetLib_iIdleSize; ++iProc)
        {
            void (*pProc)(void*) = _NetLib_IdleList[iProc].pProc;
            void* pRef = _NetLib_IdleList[iProc].pRef;
            if (pProc == NULL)
            {
                _NetLib_IdleList[iProc].pProc = _NetLib_IdleList[_NetLib_iIdleSize - 1].pProc;
                _NetLib_IdleList[iProc].pRef = _NetLib_IdleList[_NetLib_iIdleSize - 1].pRef;
                _NetLib_IdleList[_NetLib_iIdleSize - 1].pProc = NULL;
                _NetLib_IdleList[_NetLib_iIdleSize - 1].pRef = NULL;
                --_NetLib_iIdleSize;
                --iProc;
            }
            else
            {
                pProc(pRef);
            }
        }
        NetCritLeave(_NetLib_pIdleCrit);
    }
}

// DecFIGS dirtylib.c:245; ARTIST 0x82B2FF70 sits between NetIdleCall and NetPrintfVerboseCode. The shift is arithmetic: the hash is a signed word.
int32_t NetHash(const char* pString)
{
    int32_t iHash;
    int32_t iChar;

    for (iHash = 0; (iChar = (int32_t)(signed char)*pString) != 0; ++pString)
    {
        iHash = (iHash >> 27) ^ (int32_t)((uint32_t)iHash << 5) ^ iChar;
    }
    return iHash;
}

// DecFIGS dirtylib.c:278 declares it `void` with the locals Args (:279) and strText (:280). ARTIST 0x82B2FFA0
// formats first and tests the signed verbosity threshold after; the no-print path returns with r3 still holding
// ds_vsnzprintf's result, which is what a void function leaves there.
void NetPrintfVerboseCode(s32 iVerbosityLevel, s32 iCheckLevel, const char* pFormat, ...)
{
    va_list Args;
    char strText[1024];
    va_start(Args, pFormat);
    ds_vsnzprintf(strText, sizeof(strText), pFormat, Args);
    va_end(Args);
    if (iVerbosityLevel > iCheckLevel)
        NetPrintfCode("%s", strText);
}

// DecFIGS dirtylib.c:311 (locals pTemp, pEnd, pEqual, pSpace :312, strTemp :313, bDone :314, iLen :315)
void NetPrintWrapCode(const char* pString, s32 iWrapCol)
{
    const char* pTemp;
    const char* pEnd;
    const char* pEqual;
    const char* pSpace;
    char strTemp[256] = "   ";      // ARTIST 0x82B30048 copies the four bytes of the "   " literal
    u32 bDone = 0;
    s32 iLen;
    do
    {
        for (pEnd = pString + iWrapCol, pTemp = pString, pSpace = NULL, pEqual = NULL; pTemp < pEnd; pTemp++)
        {
            if (*pTemp == ' ' || *pTemp == '\t')
                pSpace = pTemp;
            if (*pTemp == '=')
                pEqual = pTemp;
            if (*pTemp == '\n' || *pTemp == 0)
                break;
        }
        if (pTemp == pEnd)
        {
            if (pSpace != NULL)
                pTemp = pSpace;
            else if (pEqual != NULL)
                pTemp = pEqual;
        }
        iLen = (s32)(pTemp - pString) + 1;
        strncpy(&strTemp[3], pString, iLen);
        if (*pTemp == 0)
        {
            strTemp[iLen + 2] = '\n';
            strTemp[iLen + 3] = 0;
            bDone = 1;
        }
        else if (*pTemp != '\n' && *pTemp != '\r')
        {
            strTemp[iLen + 3] = '\n';
            strTemp[iLen + 4] = 0;
        }
        else
        {
            strTemp[iLen + 3] = 0;
        }
        NetPrintfCode("%s", strTemp);
        pString += iLen;
    } while (!bDone);
}

// DecFIGS dirtylib.c:404 (locals _hex :405, strOutput :406, iBytes / iOutput :407, cByte :416)
void NetPrintMemCode(const void* pMem, s32 iSize, const char* pTitle)
{
    // ARTIST reads the digits straight from .rdata (0x82B301C4 lis/addi, lbzx): a static const table
    // (DWARF :405 lists it among the function's variables).
    static const char _hex[17] = "0123456789ABCDEF";
    char strOutput[128];
    s32 iBytes;
    s32 iOutput;
    iOutput = 2;
    memset(strOutput, ' ', 127);
    strOutput[127] = 0;
    NetPrintfCode("dirtylib: dumping memory for object %s (%d bytes)\n", pTitle, iSize);
    for (iBytes = 0; iBytes < iSize; iBytes++)
    {
        u8 cByte = ((const u8*)pMem)[iBytes];
        strOutput[iOutput] = _hex[cByte >> 4];
        strOutput[iOutput + 1] = _hex[cByte & 15];
        // ARTIST 0x82B301EC..0x82B301FC tests __pctype_func()[c] & 0x157 only (no MB_CUR_MAX call):
        // the narrow branch of the XDK's isprint (ctype.h:210), _BLANK | _PUNCT | _ALPHA | _DIGIT.
        if (__chvalidchk(cByte, (_BLANK | _PUNCT | _ALPHA | _DIGIT)) == 0)
        {
            cByte = '.';
        }
        strOutput[40 + iOutput / 2] = (char)cByte;
        if (iBytes > 0)
        {
            if (((iBytes + 1) % 16) == 0)
            {
                strOutput[41 + iOutput / 2] = 0;
                NetPrintfCode("%s\n", strOutput);
                memset(strOutput, ' ', 127);
                strOutput[127] = 0;
                iOutput = 0;
            }
            else if (((iBytes + 1) % 4) == 0)
            {
                ++iOutput;
            }
        }
        iOutput += 2;
    }
    if ((iBytes % 16) != 0)
    {
        strOutput[41 + iOutput / 2] = 0;
        NetPrintfCode("%s\n", strOutput);
    }
}
