// DirtySDK 5.5.3 common NetConn helpers, recovered from ARTIST PPC.
// DecFIGS core/source/dirtysock/netconn.c: the idle table, the next-tick word and the hex alphabet are
// file-scope statics (printed without `extern`, global namespace).
#include "netconn.h"
#include "dirtylib.h"
#include <stddef.h>

u32 NetTick(void);

// netconn.c:51
static struct
{
    NetConnIdleProcT* proc;     // :49
    void* data;                 // :50
} _NETidle[32];

// netconn.c:53
static const char _NetConn_HexEncode[16] = { '0', '1', '2', '3', '4', '5', '6', '7',
                                             '8', '9', 'a', 'b', 'c', 'd', 'e', 'f' };

// netconn.c:55
static u32 _NetConn_uNextIdleTick = 0;

// netconn.c:77 (ARTIST has no out-of-line copy: NetConnIdle expands the loop, 0x82B1E13C)
static void _NetConnIdleProcs(u32 uCurTick)
{
    s32 iProc;
    for (iProc = 0; iProc < 32; iProc++)
    {
        if (_NETidle[iProc].proc != NULL)
            _NETidle[iProc].proc(_NETidle[iProc].data, uCurTick);
    }
}

// ARTIST 0x82B1DEA8; DWARF netconn.c:108 (a static MAC union :111, strMAC :116)
const char* NetConnMAC(void)
{
    static union { u8 uMac[16]; } Stack;
    static char strMAC[16] = ""; // PS3: strMAC is initialised data, Stack is not
    if (strMAC[0] == 0 && NetConnStatus(0x6d616378, 0, &Stack, 16) > 0)
    {
        strMAC[0] = '$';
        strMAC[13] = 0;
        // ARTIST 0x82B1DEEC..0x82B1DFA4 loads the six bytes up front and stores the twelve digits in
        // order, no loop.
        strMAC[1] = _NetConn_HexEncode[Stack.uMac[0] >> 4];
        strMAC[2] = _NetConn_HexEncode[Stack.uMac[0] & 15];
        strMAC[3] = _NetConn_HexEncode[Stack.uMac[1] >> 4];
        strMAC[4] = _NetConn_HexEncode[Stack.uMac[1] & 15];
        strMAC[5] = _NetConn_HexEncode[Stack.uMac[2] >> 4];
        strMAC[6] = _NetConn_HexEncode[Stack.uMac[2] & 15];
        strMAC[7] = _NetConn_HexEncode[Stack.uMac[3] >> 4];
        strMAC[8] = _NetConn_HexEncode[Stack.uMac[3] & 15];
        strMAC[9] = _NetConn_HexEncode[Stack.uMac[4] >> 4];
        strMAC[10] = _NetConn_HexEncode[Stack.uMac[4] & 15];
        strMAC[11] = _NetConn_HexEncode[Stack.uMac[5] >> 4];
        strMAC[12] = _NetConn_HexEncode[Stack.uMac[5] & 15];
    }
    return strMAC;
}

// ARTIST 0x82B1DFB8; DWARF netconn.c:186 (local i)
s32 NetConnIdleAdd(NetConnIdleProcT* proc, void* data)
{
    s32 i;
    for (i = 0; i < 32; i++)
    {
        if (_NETidle[i].proc == proc && _NETidle[i].data == data)
        {
            NetPrintfCode("netconn: ignoring add of an idle handler that is already registered\n");
            return -1;
        }
        if (_NETidle[i].proc == NULL)
        {
            _NETidle[i].proc = proc;
            _NETidle[i].data = data;
            return 0;
        }
    }
    NetPrintfCode("netconn: unable to add new idle handler as table is full\n");
    return -2;
}

// ARTIST 0x82B1E060; DWARF netconn.c:233 (local i)
s32 NetConnIdleDel(NetConnIdleProcT* proc, void* data)
{
    s32 i;
    for (i = 0; i < 32; i++)
    {
        if (_NETidle[i].proc == proc && _NETidle[i].data == data)
        {
            _NETidle[i].proc = NULL;
            _NETidle[i].data = NULL;
            return 0;
        }
    }
    NetPrintfCode("netconn: ignoring delete of an idle handler that is not registered\n");
    return -1;
}

// ARTIST 0x82B1E0E8; DWARF netconn.c:275 (local uCurTick)
void NetConnIdle(void)
{
    u32 uCurTick;
    if (NetConnStatus(0x6f70656e, 0, NULL, 0))
    {
        uCurTick = NetTick();
        if (uCurTick >= _NetConn_uNextIdleTick)
        {
            _NetConn_uNextIdleTick = uCurTick + 5;
            _NetConnIdleProcs(uCurTick);
        }
    }
}

// ARTIST 0x82B1E170; DWARF netconn.c:321 (local iProc)
void NetConnIdleShutdown(void)
{
    s32 iProc;
    for (iProc = 0; iProc < 32; iProc++)
    {
        if (_NETidle[iProc].proc != NULL)
        {
            NetPrintfCode("netconn: removing idle handler at shutdown\n");
            _NETidle[iProc].proc = NULL;
            _NETidle[iProc].data = NULL;
        }
    }
    _NetConn_uNextIdleTick = 0;
}
