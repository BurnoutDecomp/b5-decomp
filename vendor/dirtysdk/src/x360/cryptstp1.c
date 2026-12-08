// DirtySDK 5.5.3 cryptstp1.c (DecFIGS core/source/crypt/cryptstp1.c); ARTIST 0x82B3ABA8..0x82B3AE74.
// DirtySDK is C, so the unit is a C source; the locals are DWARF's (:378 RecvHash / strHash, :475 SendHash / iHash).
#include "cryptstp1.h"
#include "cryptmd5.h"
#include <stddef.h>
#include <string.h>

CGS_STATIC_ASSERT((sizeof(CryptStp1T) == 524), "ARTIST STP1 size");
CGS_STATIC_ASSERT((offsetof(CryptStp1T, recvArc4) == 8), "ARTIST STP1 receive ARC4");
CGS_STATIC_ASSERT((offsetof(CryptStp1T, sendArc4) == 266), "ARTIST STP1 send ARC4");

s32 CryptStp1OpenWallet(const u8* wallet, u8* secret, u8* ticket)
{
    if (secret) memcpy(secret, wallet, 32);
    if (ticket) memcpy(ticket, wallet + 32, 52);
    return 1;
}

s32 CryptStp1UseSecret(CryptStp1T* state, const u8* secret)
{
    state->enabled = 0;
    if (secret)
    {
        state->decryptStarted = 0;
        state->enabled = 1;
        CryptArc4Init(&state->sendArc4, secret, 16, -1);
        CryptArc4Init(&state->recvArc4, secret + 16, 16, -1);
    }
    return state->enabled;
}

// ARTIST 0x82B3AC88, omitted from IDA exports; verified by ppcdis.
void CryptStp1DecryptData(CryptStp1T* state, u8* data, s32 size)
{
    if (state->enabled)
    {
        CryptArc4Apply(&state->recvArc4, data, size);
        state->decryptStarted = 1;
    }
}

// ARTIST 0x82B3ACD0 (cryptstp1.c:377)
s32 CryptStp1DecryptHash(CryptStp1T* state, const u8* data, s32 size)
{
    CryptMD5T RecvHash;
    u8 strHash[16];

    if (!state->enabled || !state->decryptStarted) return 0;
    if (size < 8) return -1;
    CryptMD5Init(&RecvHash);
    CryptMD5Update(&RecvHash, data, size - 8);
    CryptMD5Final(&RecvHash, strHash, 16);
    return (memcmp(data + size - 8, strHash, 8) != 0) ? -2 : 0;
}

s32 CryptStp1DecryptSize(CryptStp1T* state, s32 size)
{
    if (state->enabled && state->decryptStarted && size >= 8) size -= 8;
    return size;
}

s32 CryptStp1EncryptSize(CryptStp1T* state, s32 size)
{
    return state->enabled ? size + 8 : size;
}

s32 CryptStp1EncryptHash(CryptStp1T* state, u8* data, s32 size)
{
    CryptMD5T SendHash;
    s32 iHash;

    iHash = size - 8;
    if (state->enabled)
    {
        if (iHash < 0) return -1;
        CryptMD5Init(&SendHash);
        CryptMD5Update(&SendHash, data, iHash);
        CryptMD5Final(&SendHash, data + iHash, 8);
    }
    return 0;
}

void CryptStp1EncryptData(CryptStp1T* state, u8* data, s32 size)
{
    if (state->enabled) CryptArc4Apply(&state->sendArc4, data, size);
}
