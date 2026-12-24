// DirtySDK ProtoSSL entropy, ARTIST 82B356A0..82B35750.
#include "types.hpp"
#include "cryptarc4.h"

extern "C" u32 NetTick();

// ARTIST 8324EE34..8324EE43: process-lifetime 16-byte seed, initially zero.
static u32 ProtoSSL_Random[4] = { 0, 0, 0, 0 };

// DWARF protossl.c:461, local iCount. ARTIST 0x82B356F0..0x82B35718 sums the 32 stack words that start at
// iCount itself (it stores the counter at 0x50(r1) on every pass), as the PS3 build does: the stack is the entropy.
extern "C" void _GenerateRandom(u8* pRandomBuf, s32 iRandomLen, CryptArc4T* pArc4)
{
    s32 iCount;
    if (ProtoSSL_Random[0] == 0)
        ProtoSSL_Random[0] = NetTick();
    ProtoSSL_Random[1] += NetTick();
    ProtoSSL_Random[2] += 1;
    for (iCount = 0; iCount < 32; ++iCount)
        ProtoSSL_Random[3] += reinterpret_cast<u32*>(&iCount)[iCount];
    if (pRandomBuf)
    {
        CryptArc4Init(pArc4, reinterpret_cast<const u8*>(ProtoSSL_Random), 16, 3);
        CryptArc4Apply(pArc4, pRandomBuf, iRandomLen);
    }
}
