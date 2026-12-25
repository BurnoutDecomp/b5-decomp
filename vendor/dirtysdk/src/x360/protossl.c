// DirtySDK 5.5.3 core/source/proto/protossl.c, a C file as DWARF has it (ARTIST 0x82B356A0..0x82B38200).
// The static functions carry their DWARF names, locals and order.

#include "protossl.h"
#include "protoname.h"
#include "cryptarc4.h"
#include "cryptsha1.h"
#include "cryptmd5.h"
#include "cryptrsa.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtylib_x360_internal.h"
#include "dirtynet.h"
#include <xtl.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

typedef struct SocketT SocketT;
typedef struct sockaddr sockaddr;

#define PROTOSSL_MEMID 'pssl'
// ARTIST holds the text "protossl: SSL Perf: closed %dms" three times (0x82F83DC0, 0x82F83F3C, 0x82F83F60) and no code that
// loads it: timing prints behind a constant that is off. The copies lie after ProtoSSLCreate's text and twice in
// ProtoSSLUpdate before its ALERT text; the image does not say more about where the statements stood.
#define PROTOSSL_PERF (0)

SocketT* SocketAccept(SocketT*, sockaddr*, s32*);
s32 SocketClose(SocketT*);
s32 SocketInfo(SocketT*, s32, s32, void*, s32);
SocketT* SocketOpen(s32, s32, s32);
HostentT* SocketLookup(const char*, s32);
s32 SockaddrInSetAddrText(sockaddr*, const char*);

// Native type shape from DirtySDK 5.5.3 DWARF, gated by ARTIST offsets.
typedef struct CipherSuiteT { u8 uIdent[2], uKey, uEnc, uMac; } CipherSuiteT;
typedef struct X509NameT { char strCountry[32], strState[32], strCity[32], strOrg[32], strUnit[32], strCommon[32]; } X509NameT;
typedef struct X509CertificateT X509CertificateT;
struct X509CertificateT
{
    s32 version;
    X509NameT Issuer, Subject;
    char strGoodFrom[32], strGoodTill[32];
    s32 iSerialSize; u8 SerialData[32];
    s32 iSigType, iSigSize; u8 SigData[128];
    s32 iKeyType; u8 KeyParm[64]; s32 iKeySize; u8 KeyData[256];
    s32 iKeyModSize; u8 KeyModData[129]; s32 iKeyExpSize; u8 KeyExpData[129];
};
typedef struct SecureStateT SecureStateT;
struct SecureStateT
{
    u32 uTimer, uSendSeqn;
    s32 iSendProg, iSendSize;
    u32 uRecvSeqn;
    s32 iRecvProg, iRecvSize, iRecvBase;
    const CipherSuiteT* pCipher;
    u8 ClientRandom[32], ServerRandom[32], PreMasterKey[48], MasterKey[48], KeyBlock[128];
    u8 *pServerMAC, *pClientMAC, *pServerKey, *pClientKey;
    CryptMD5T HandshakeMD5;
    CryptSha1T HandshakeSHA;
    CryptArc4T ReadArc4, WriteArc4;
    X509CertificateT Cert;
    u8 SendData[16384], RecvData[16384];
};
CGS_STATIC_ASSERT((offsetof(SecureStateT, HandshakeMD5) == 0x154), "ARTIST MD5 context");
CGS_STATIC_ASSERT((offsetof(SecureStateT, HandshakeSHA) == 0x1b0), "ARTIST SHA1 context");
CGS_STATIC_ASSERT((offsetof(SecureStateT, ReadArc4) == 0x20c), "ARTIST read cipher");
CGS_STATIC_ASSERT((offsetof(SecureStateT, WriteArc4) == 0x30e), "ARTIST write cipher");
CGS_STATIC_ASSERT((offsetof(SecureStateT, SendData) == 0x8d8), "ARTIST send record");
CGS_STATIC_ASSERT((offsetof(SecureStateT, RecvData) == 0x48d8), "ARTIST receive record");
CGS_STATIC_ASSERT((sizeof(SecureStateT) == 0x88d8), "ARTIST secure allocation");
s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
s32 SocketRecvfrom(SocketT*, char*, s32, s32, sockaddr*, s32*);
typedef struct ProtoSSLRefT ProtoSSLRefT;
struct ProtoSSLRefT
{
    SocketT* pSock;
    HostentT* pHost;
    s32 iMemGroup;
    char strHost[256];
    sockaddr PeerAddr;
    s32 iState;
    s32 iClosed;
    SecureStateT* pSecure;
};
CGS_STATIC_ASSERT((sizeof(ProtoSSLRefT) == 0x128), "ARTIST ProtoSSL state size");
CGS_STATIC_ASSERT((offsetof(ProtoSSLRefT, PeerAddr) == 0x10c), "ARTIST SSL peer");
CGS_STATIC_ASSERT((offsetof(ProtoSSLRefT, iState) == 0x11c), "ARTIST SSL state");
CGS_STATIC_ASSERT((offsetof(ProtoSSLRefT, pSecure) == 0x124), "ARTIST secure state pointer");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, iKeyModSize) == 1992), "ARTIST certificate modulus size");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, KeyModData) == 1996), "ARTIST certificate modulus");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, iKeyExpSize) == 2128), "ARTIST certificate exponent size");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, KeyExpData) == 2132), "ARTIST certificate exponent");

s32 SocketConnect(SocketT*, const sockaddr*, s32);
void NetPrintMemCode(const void*, s32, const char*);

// ARTIST 8324EE34..8324EE43: the 16 seed bytes of the process.
static u32 ProtoSSL_Random[4] = { 0, 0, 0, 0 };

// DWARF protossl.c:311 / :319, ARTIST 82146EB0 / 82146EE0.
static const u8 _SSL3_Pad1[48] =
{
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
    0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36,
};
static const u8 _SSL3_Pad2[48] =
{
    0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c,
    0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c,
    0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c, 0x5c,
};
// Original cipher suite records at ARTIST 82146F10, each five bytes.
static const CipherSuiteT _SSL3_CipherSuite[2] =
{
    { { 0, 5 }, 1, 1, 20 }, { { 0, 4 }, 1, 1, 16 }
};
// ARTIST 82146F20: the ASN.1 object identifiers.
static const struct
{
    s32 iType;
    s32 iSize;
    u8 strData[16];
} _SSL_ObjectList[] =
{
    {1,3,{0x55,0x04,0x06}}, {3,3,{0x55,0x04,0x07}},
    {2,3,{0x55,0x04,0x08}}, {4,3,{0x55,0x04,0x0a}},
    {5,3,{0x55,0x04,0x0b}}, {6,3,{0x55,0x04,0x03}},
    {7,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01}},
    {8,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x04}},
    {9,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x05}},
    {0,0,{0}}
};
// ARTIST native CA modulus bytes at 82147010, 82147090 and 82147110.
static const u8 kCAModulus0[128] = {
    0x92, 0x75, 0xa1, 0x5b, 0x08, 0x02, 0x40, 0xb8, 0x9b, 0x40, 0x2f, 0xd5, 0x9c, 0x71, 0xc4, 0x51,
    0x58, 0x71, 0xd8, 0xf0, 0x2d, 0x93, 0x7f, 0xd3, 0x0c, 0x8b, 0x1c, 0x7d, 0xf9, 0x2a, 0x04, 0x86,
    0xf1, 0x90, 0xd1, 0x31, 0x0a, 0xcb, 0xd8, 0xd4, 0x14, 0x12, 0x90, 0x3b, 0x35, 0x6a, 0x06, 0x51,
    0x49, 0x4c, 0xc5, 0x75, 0xee, 0x0a, 0x46, 0x29, 0x80, 0xf0, 0xd5, 0x3a, 0x51, 0xba, 0x5d, 0x6a,
    0x19, 0x37, 0x33, 0x43, 0x68, 0x25, 0x2d, 0xfe, 0xdf, 0x95, 0x26, 0x36, 0x7c, 0x43, 0x64, 0xf1,
    0x56, 0x17, 0x0e, 0xf1, 0x67, 0xd5, 0x69, 0x54, 0x20, 0xfb, 0x3a, 0x55, 0x93, 0x5d, 0xd4, 0x97,
    0xbc, 0x3a, 0xd5, 0x8f, 0xd2, 0x44, 0xc5, 0x9a, 0xff, 0xcd, 0x0c, 0x31, 0xdb, 0x9d, 0x94, 0x7c,
    0xa6, 0x66, 0x66, 0xfb, 0x4b, 0xa7, 0x5e, 0xf8, 0x64, 0x4e, 0x28, 0xb1, 0xa6, 0xb8, 0x73, 0x95,
};
static const u8 kCAModulus1[125] = {
    0x92, 0xce, 0x7a, 0xc1, 0xae, 0x83, 0x3e, 0x5a, 0xaa, 0x89, 0x83, 0x57, 0xac, 0x25, 0x01, 0x76,
    0x0c, 0xad, 0xae, 0x8e, 0x2c, 0x37, 0xce, 0xeb, 0x35, 0x78, 0x64, 0x54, 0x03, 0xe5, 0x84, 0x40,
    0x51, 0xc9, 0xbf, 0x8f, 0x08, 0xe2, 0x8a, 0x82, 0x08, 0xd2, 0x16, 0x86, 0x37, 0x55, 0xe9, 0xb1,
    0x21, 0x02, 0xad, 0x76, 0x68, 0x81, 0x9a, 0x05, 0xa2, 0x4b, 0xc9, 0x4b, 0x25, 0x66, 0x22, 0x56,
    0x6c, 0x88, 0x07, 0x8f, 0xf7, 0x81, 0x59, 0x6d, 0x84, 0x07, 0x65, 0x70, 0x13, 0x71, 0x76, 0x3e,
    0x9b, 0x77, 0x4c, 0xe3, 0x50, 0x89, 0x56, 0x98, 0x48, 0xb9, 0x1d, 0xa7, 0x29, 0x1a, 0x13, 0x2e,
    0x4a, 0x11, 0x59, 0x9c, 0x1e, 0x15, 0xd5, 0x49, 0x54, 0x2c, 0x73, 0x3a, 0x69, 0x82, 0xb1, 0x97,
    0x39, 0x9c, 0x6d, 0x70, 0x67, 0x48, 0xe5, 0xdd, 0x2d, 0xd6, 0xc8, 0x1e, 0x7b,
};
static const u8 kCAModulus2[128] = {
    0xc1, 0x5d, 0xb1, 0x58, 0x67, 0x08, 0x62, 0xee, 0xa0, 0x9a, 0x2d, 0x1f, 0x08, 0x6d, 0x91, 0x14,
    0x68, 0x98, 0x0a, 0x1e, 0xfe, 0xda, 0x04, 0x6f, 0x13, 0x84, 0x62, 0x21, 0xc3, 0xd1, 0x7c, 0xce,
    0x9f, 0x05, 0xe0, 0xb8, 0x01, 0xf0, 0x4e, 0x34, 0xec, 0xe2, 0x8a, 0x95, 0x04, 0x64, 0xac, 0xf1,
    0x6b, 0x53, 0x5f, 0x05, 0xb3, 0xcb, 0x67, 0x80, 0xbf, 0x42, 0x02, 0x8e, 0xfe, 0xdd, 0x01, 0x09,
    0xec, 0xe1, 0x00, 0x14, 0x4f, 0xfc, 0xfb, 0xf0, 0x0c, 0xdd, 0x43, 0xba, 0x5b, 0x2b, 0xe1, 0x1f,
    0x80, 0x70, 0x99, 0x15, 0x57, 0x93, 0x16, 0xf1, 0x0f, 0x97, 0x6a, 0xb7, 0xc2, 0x68, 0x23, 0x1c,
    0xcc, 0x4d, 0x59, 0x30, 0xac, 0x51, 0x1e, 0x3b, 0xaf, 0x2b, 0xd6, 0xee, 0x63, 0x45, 0x7b, 0xc5,
    0xd9, 0x5f, 0x50, 0xd2, 0xe3, 0x50, 0x0f, 0x3a, 0x88, 0xe7, 0xbf, 0x14, 0xfd, 0xe0, 0xc7, 0xb9,
};
// DWARF protossl.c's certificate authorities, ARTIST 82147190.
typedef struct ProtoSSLCACertT ProtoSSLCACertT;
struct ProtoSSLCACertT
{
    struct
    {
        const char *pCountry, *pState, *pCity, *pOrg, *pUnit, *pCommon;
    } Issuer;
    const u8* pModulus;
    u32 uModulusSize;
    u8 strExponent[4];
};
static const ProtoSSLCACertT _ProtoSSL_CACerts[] =
{
    { { "US", "California", "Redwood City", "Electronic Arts, Inc.", "Online Technology Group", "OTG3 Certificate Authority" }, kCAModulus0, 128, {0,0,0,3} },
    { { "US", "", "", "RSA Data Security, Inc.", "Secure Server Certification Authority", "" }, kCAModulus1, 125, {0,1,0,1} },
    { { "US", "", "", "Equifax", "Equifax Secure Certificate Auth", "" }, kCAModulus2, 128, {0,1,0,1} },
    { { 0, 0, 0, 0, 0, 0 }, 0, 0, {0,0,0,0} }
};

// protossl.c:461 (ARTIST82B356A0): iCount's own stack slot and the 31 words after it are the entropy; ARTIST82B356F0 sums them.
static void _GenerateRandom(u8* pRandomBuf, s32 iRandomLen, CryptArc4T* pArc4)
{
    s32 iCount;

    if (ProtoSSL_Random[0] == 0)
    {
        ProtoSSL_Random[0] = NetTick();
    }
    ProtoSSL_Random[1] += NetTick();
    ProtoSSL_Random[2] += 1;
    for (iCount = 0; iCount < 32; ++iCount)
    {
        ProtoSSL_Random[3] += ((u32*)&iCount)[iCount];
    }
    if (pRandomBuf != 0)
    {
        CryptArc4Init(pArc4, (const u8*)ProtoSSL_Random, sizeof(ProtoSSL_Random), 3);
        CryptArc4Apply(pArc4, pRandomBuf, iRandomLen);
    }
}
// ARTIST82B35758 (protossl.c:507): close the connection and prepare the secure state.
static s32 _ResetState(ProtoSSLRefT* pState, s32 iSecure)
{
    SecureStateT* pSecure;

    if (pState->pSock != 0)
    {
        SocketClose(pState->pSock);
        pState->pSock = 0;
    }
    if (pState->pHost != 0)
    {
        pState->pHost->Free(pState->pHost);
        pState->pHost = 0;
    }
    pState->iState = 0;
    pState->iClosed = 1;

    if ((iSecure == 0) && (pState->pSecure != 0))
    {
        DirtyMemFree(pState->pSecure, PROTOSSL_MEMID, pState->iMemGroup);
        pState->pSecure = 0;
    }
    if ((iSecure != 0) && (pState->pSecure == 0))
    {
        pState->pSecure = (SecureStateT*)DirtyMemAlloc(sizeof(*pState->pSecure), PROTOSSL_MEMID, pState->iMemGroup);
        if (pState->pSecure != 0)
        {
            memset(pState->pSecure, 0, sizeof(*pState->pSecure));
        }
    }

    if ((pSecure = pState->pSecure) != 0)
    {
        _GenerateRandom(0, 0, &pState->pSecure->ReadArc4);
        pSecure->iSendProg = 0;
        pSecure->iSendSize = 0;
        pSecure->uSendSeqn = 0;
        pSecure->iRecvProg = 0;
        pSecure->iRecvSize = 0;
        pSecure->uRecvSeqn = 0;
        CryptMD5Init(&pSecure->HandshakeMD5);
        CryptSha1Init(&pSecure->HandshakeSHA);
    }
    return ((iSecure != 0) && (pSecure == 0)) ? -8 : 0;
}
// ARTIST82B35880 (protossl.c:593): build one record, with its MAC and cipher once the keys are set.
static s32 _SendPacket(ProtoSSLRefT* pState, u8 uType, const void* pHeadPtr, s32 iHeadLen, const void* pBodyPtr, s32 iBodyLen)
{
    SecureStateT* pSecure = pState->pSecure;
    u8* pSend;
    s32 iSize;

    pSecure->SendData[0] = uType;
    pSecure->SendData[1] = 3;
    pSecure->SendData[2] = 0;

    pSend = pSecure->SendData + 5;
    iSize = iHeadLen;
    memcpy(pSend, pHeadPtr, iHeadLen);
    memcpy(pSend + iSize, pBodyPtr, iBodyLen);
    iSize += iBodyLen;

    if (uType == 22)
    {
        CryptMD5Update(&pSecure->HandshakeMD5, pSend, iSize);
        CryptSha1Update(&pSecure->HandshakeSHA, pSend, iSize);
    }

    if ((pState->iState >= 24) && (pState->iState <= 30) && (pSecure->pCipher != 0))
    {
        u8 MacTemp[20];
        struct
        {
            u8 uSeqn[8];
            u8 uType;
            u8 uLength[2];
        } MacData;

        MacData.uSeqn[0] = 0;
        MacData.uSeqn[1] = 0;
        MacData.uSeqn[2] = 0;
        MacData.uSeqn[3] = 0;
        MacData.uSeqn[4] = (u8)((pSecure->uSendSeqn >> 24) & 255);
        MacData.uSeqn[5] = (u8)((pSecure->uSendSeqn >> 16) & 255);
        MacData.uSeqn[6] = (u8)((pSecure->uSendSeqn >> 8) & 255);
        MacData.uSeqn[7] = (u8)((pSecure->uSendSeqn >> 0) & 255);
        MacData.uType = pSecure->SendData[0];
        MacData.uLength[0] = (u8)(iSize >> 8);
        MacData.uLength[1] = (u8)(iSize >> 0);

        if (pSecure->pCipher->uMac == 16)
        {
            CryptMD5T MD5Context;
            CryptMD5Init(&MD5Context);
            CryptMD5Update(&MD5Context, pSecure->pClientMAC, 16);
            CryptMD5Update(&MD5Context, _SSL3_Pad1, 48);
            CryptMD5Update(&MD5Context, &MacData, sizeof(MacData));
            CryptMD5Update(&MD5Context, pSend, iSize);
            CryptMD5Final(&MD5Context, MacTemp, 16);
            CryptMD5Init(&MD5Context);
            CryptMD5Update(&MD5Context, pSecure->pClientMAC, 16);
            CryptMD5Update(&MD5Context, _SSL3_Pad2, 48);
            CryptMD5Update(&MD5Context, MacTemp, 16);
            CryptMD5Final(&MD5Context, pSend + iSize, 16);
            iSize += 16;
        }
        if (pSecure->pCipher->uMac == 20)
        {
            CryptSha1T SHAContext;
            CryptSha1Init(&SHAContext);
            CryptSha1Update(&SHAContext, pSecure->pClientMAC, 20);
            CryptSha1Update(&SHAContext, _SSL3_Pad1, 40);
            CryptSha1Update(&SHAContext, (u8*)&MacData, sizeof(MacData));
            CryptSha1Update(&SHAContext, pSend, iSize);
            CryptSha1Final(&SHAContext, MacTemp, 20);
            CryptSha1Init(&SHAContext);
            CryptSha1Update(&SHAContext, pSecure->pClientMAC, 20);
            CryptSha1Update(&SHAContext, _SSL3_Pad2, 40);
            CryptSha1Update(&SHAContext, MacTemp, 20);
            CryptSha1Final(&SHAContext, pSend + iSize, 20);
            iSize += 20;
        }
        if (pSecure->pCipher->uEnc == 1)
        {
            CryptArc4Apply(&pSecure->WriteArc4, pSend, iSize);
        }
    }

    pSecure->SendData[3] = (u8)(iSize >> 8);
    pSecure->SendData[4] = (u8)(iSize >> 0);
    pSecure->iSendProg = 0;
    pSecure->iSendSize = iSize + 5;
    pSecure->uSendSeqn += 1;
    return 0;
}
// ARTIST82B35B30 (protossl.c:736): check, decrypt and authenticate a complete record.
static s32 _RecvPacket(ProtoSSLRefT* pState)
{
    s32 iSize;
    SecureStateT* pSecure = pState->pSecure;

    pSecure->iRecvBase = pSecure->iRecvSize;
    if (pSecure->iRecvProg != pSecure->iRecvSize)
    {
        return -1;
    }
    if ((pSecure->RecvData[0] < 20) || (pSecure->RecvData[0] > 23))
    {
        return -2;
    }
    if ((pSecure->RecvData[1] != 3) || (pSecure->RecvData[2] != 0))
    {
        return -3;
    }
    iSize = (pSecure->RecvData[3] << 8) | (pSecure->RecvData[4] << 0);
    if (pSecure->iRecvSize != iSize + 5)
    {
        return -4;
    }
    pSecure->iRecvBase = 5;

    if ((pState->iState >= 26) && (pState->iState <= 30) && (pSecure->pCipher != 0))
    {
        u8 MacTemp[20];
        struct
        {
            u8 uSeqn[8];
            u8 uType;
            u8 uLength[2];
        } MacData;

        if (pSecure->pCipher->uEnc == 1)
        {
            CryptArc4Apply(&pSecure->ReadArc4, pSecure->RecvData + pSecure->iRecvBase, pSecure->iRecvSize - pSecure->iRecvBase);
        }

        iSize = pSecure->iRecvSize - pSecure->iRecvBase;
        if (iSize < pSecure->pCipher->uMac)
        {
            return -4;
        }
        iSize -= pSecure->pCipher->uMac;
        pSecure->iRecvSize = pSecure->iRecvBase + iSize;
        pSecure->iRecvProg = pSecure->iRecvSize;

        MacData.uSeqn[0] = 0;
        MacData.uSeqn[1] = 0;
        MacData.uSeqn[2] = 0;
        MacData.uSeqn[3] = 0;
        MacData.uSeqn[4] = (u8)((pSecure->uRecvSeqn >> 24) & 255);
        MacData.uSeqn[5] = (u8)((pSecure->uRecvSeqn >> 16) & 255);
        MacData.uSeqn[6] = (u8)((pSecure->uRecvSeqn >> 8) & 255);
        MacData.uSeqn[7] = (u8)((pSecure->uRecvSeqn >> 0) & 255);
        MacData.uType = pSecure->RecvData[0];
        MacData.uLength[0] = (u8)(iSize >> 8);
        MacData.uLength[1] = (u8)(iSize >> 0);

        if (pSecure->pCipher->uMac == 16)
        {
            CryptMD5T MD5Context;
            CryptMD5Init(&MD5Context);
            CryptMD5Update(&MD5Context, pSecure->pServerMAC, 16);
            CryptMD5Update(&MD5Context, _SSL3_Pad1, 48);
            CryptMD5Update(&MD5Context, &MacData, sizeof(MacData));
            CryptMD5Update(&MD5Context, pSecure->RecvData + pSecure->iRecvBase, pSecure->iRecvSize - pSecure->iRecvBase);
            CryptMD5Final(&MD5Context, MacTemp, 16);
            CryptMD5Init(&MD5Context);
            CryptMD5Update(&MD5Context, pSecure->pServerMAC, 16);
            CryptMD5Update(&MD5Context, _SSL3_Pad2, 48);
            CryptMD5Update(&MD5Context, MacTemp, 16);
            CryptMD5Final(&MD5Context, MacTemp, 16);
            if (memcmp(MacTemp, pSecure->RecvData + pSecure->iRecvSize, 16) != 0)
            {
                NetPrintf(("protossl: _RecvPacket: bad MD5 MAC\n"));
                return -5;
            }
        }
        if (pSecure->pCipher->uMac == 20)
        {
            CryptSha1T SHAContext;
            CryptSha1Init(&SHAContext);
            CryptSha1Update(&SHAContext, pSecure->pServerMAC, 20);
            CryptSha1Update(&SHAContext, _SSL3_Pad1, 40);
            CryptSha1Update(&SHAContext, (u8*)&MacData, sizeof(MacData));
            CryptSha1Update(&SHAContext, pSecure->RecvData + pSecure->iRecvBase, pSecure->iRecvSize - pSecure->iRecvBase);
            CryptSha1Final(&SHAContext, MacTemp, 20);
            CryptSha1Init(&SHAContext);
            CryptSha1Update(&SHAContext, pSecure->pServerMAC, 20);
            CryptSha1Update(&SHAContext, _SSL3_Pad2, 40);
            CryptSha1Update(&SHAContext, MacTemp, 20);
            CryptSha1Final(&SHAContext, MacTemp, 20);
            if (memcmp(MacTemp, pSecure->RecvData + pSecure->iRecvSize, 20) != 0)
            {
                NetPrintf(("protossl: _RecvPacket: bad SHA MAC\n"));
                return -6;
            }
        }
    }

    if ((pSecure->RecvData[0] == 22) && (pState->iState < 26))
    {
        CryptMD5Update(&pSecure->HandshakeMD5, pSecure->RecvData + pSecure->iRecvBase, pSecure->iRecvSize - pSecure->iRecvBase);
        CryptSha1Update(&pSecure->HandshakeSHA, pSecure->RecvData + pSecure->iRecvBase, pSecure->iRecvSize - pSecure->iRecvBase);
    }
    pSecure->uRecvSeqn += 1;
    return 0;
}
// ARTIST82B35F08 (protossl.c:908): take the next handshake message when it has the wanted type.
static const void* _RecvHandshake(ProtoSSLRefT* pState, u8 uType)
{
    s32 iSize;
    SecureStateT* pSecure = pState->pSecure;
    u8* pRecv = pSecure->RecvData + pSecure->iRecvBase;

    if (pRecv[0] != uType)
    {
        return 0;
    }
    iSize = (pRecv[1] << 16) | (pRecv[2] << 8) | (pRecv[3] << 0);
    if (pSecure->iRecvBase + iSize + 4 > pSecure->iRecvSize)
    {
        NetPrintf(("protossl: _RecvHandshake: packet at base %d is too long (%d vs %d)\n", pSecure->iRecvBase,
            iSize, pSecure->iRecvSize - pSecure->iRecvBase - 4));
        return 0;
    }
    pSecure->iRecvBase += iSize + 4;
    return pRecv + 4;
}
// protossl.c:968, inlined at the end of _ParseCertificate: decrypt a signature with the authority's key.
static void _ExtractSignedHash(const ProtoSSLCACertT* pCert, u8* pEncryptedSig, u32 uSigLen, u8* pHash, u32 uHashLen)
{
    CryptRSAT RSA;
    u32 uHashOffset = (uSigLen & ~1) - uHashLen;

    CryptRSAInit(&RSA, pCert->pModulus, pCert->uModulusSize, pCert->strExponent, 4);
    CryptRSAInitSignature(&RSA, pEncryptedSig, uSigLen);
    CryptRSAEncrypt(&RSA);
    memcpy(pHash, RSA.EncryptBlock + uHashOffset, uHashLen);
}
// ARTIST82B35FA0 (protossl.c:1003): read an ASN.1 type and length.
static const unsigned char* _ParseHeader(const unsigned char* pData, const unsigned char* pLast, s32* pType, s32* pSize)
{
    s32 iCnt;
    u32 uLen;

    if (pSize != 0)
    {
        *pSize = 0;
    }
    if (pType != 0)
    {
        *pType = 0;
    }
    if (pData == 0)
    {
        return 0;
    }

    if (pData == pLast)
    {
        return 0;
    }
    if (pType != 0)
    {
        *pType = *pData;
    }
    pData += 1;

    if (pData == pLast)
    {
        return 0;
    }
    uLen = *pData++;
    if (uLen > 127)
    {
        for (iCnt = uLen & 127, uLen = 0; iCnt > 0; --iCnt)
        {
            if (pData == pLast)
            {
                return 0;
            }
            uLen = (uLen << 8) | *pData++;
        }
    }
    if (pSize != 0)
    {
        *pSize = uLen;
    }
    return pData;
}
// ARTIST82B36040 (protossl.c:1086): look an object identifier up.
static s32 _ParseObject(const unsigned char* pData, s32 iSize)
{
    s32 iType = 0;
    s32 iIndex;

    for (iIndex = 0; _SSL_ObjectList[iIndex].iType != 0; ++iIndex)
    {
        if ((iSize >= _SSL_ObjectList[iIndex].iSize) && (memcmp(pData, _SSL_ObjectList[iIndex].strData, _SSL_ObjectList[iIndex].iSize) == 0))
        {
            iType = _SSL_ObjectList[iIndex].iType;
            break;
        }
    }
    return iType;
}
// protossl.c:1128, inlined everywhere: copy a string, terminated.
static void _ParseString(const unsigned char* pData, s32 iSize, char* pString, s32 iLength)
{
    for (; (iSize > 0) && (iLength > 1); --iSize, --iLength)
    {
        *pString++ = *pData++;
    }
    if (iLength > 0)
    {
        *pString = '\0';
    }
}
// ARTIST82B360D8 (protossl.c:1160): parse an X.509 certificate and check its signature against the known authorities.
static s32 _ParseCertificate(ProtoSSLRefT* pState, X509CertificateT* pCert, const u8* pData, s32 iSize)
{
    s32 iType;
    s32 iObjType;
    const u8* pInfSkip;
    const u8* pSigSkip;
    const u8* pIssSkip;
    const u8* pSubSkip;
    const u8* pKeySkip;
    const u8* pHashableCertStart;
    const u8* pLast = pData + iSize;
    u32 uHashableCertLen;
    u32 uHashLen;
    u8 strHash[20];
    u8 strSigHash[20];
    const ProtoSSLCACertT* pCACert;

    memset(pCert, 0, sizeof(*pCert));

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -1;
    }
    pHashableCertStart = pData;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -2;
    }
    uHashableCertLen = iSize + 4;
    pInfSkip = pData + iSize;

    if (*pData != 0x02)
    {
        if ((pData = _ParseHeader(pData, pLast, 0, &iSize)) == 0)
        {
            return -3;
        }
        pData += iSize;
    }

    if (((pData = _ParseHeader(pData, pInfSkip, &iType, &iSize)) == 0) || (iSize < 0) || (iSize > sizeof(pCert->SerialData)))
    {
        return -4;
    }
    pCert->iSerialSize = iSize;
    memcpy(pCert->SerialData, pData, iSize);
    pData += iSize;

    if (((pData = _ParseHeader(pData, pInfSkip, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -5;
    }
    pSigSkip = pData + iSize;

    if (((pData = _ParseHeader(pData, pInfSkip, &iType, &iSize)) == 0) || (iType != 0x06))
    {
        return -6;
    }
    pCert->iSigType = _ParseObject(pData, iSize);
    if (pCert->iSigType == 0)
    {
        NetPrintf(("protossl: unsupported signature algorithm\n"));
        return -7;
    }
    pData = pSigSkip;

    if (((pData = _ParseHeader(pData, pInfSkip, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -8;
    }
    pIssSkip = pData + iSize;
    iObjType = 0;
    while ((pData = _ParseHeader(pData, pIssSkip, &iType, &iSize)) != 0)
    {
        if ((iType == 0x30) || (iType == 0x31))
        {
            continue;
        }
        if (iType == 0x06)
        {
            iObjType = _ParseObject(pData, iSize);
        }
        if ((iType == 0x13) || (iType == 0x14))
        {
            if (iObjType == 1)
            {
                _ParseString(pData, iSize, pCert->Issuer.strCountry, sizeof(pCert->Issuer.strCountry));
            }
            if (iObjType == 2)
            {
                _ParseString(pData, iSize, pCert->Issuer.strState, sizeof(pCert->Issuer.strState));
            }
            if (iObjType == 3)
            {
                _ParseString(pData, iSize, pCert->Issuer.strCity, sizeof(pCert->Issuer.strCity));
            }
            if (iObjType == 4)
            {
                _ParseString(pData, iSize, pCert->Issuer.strOrg, sizeof(pCert->Issuer.strOrg));
            }
            if (iObjType == 5)
            {
                _ParseString(pData, iSize, pCert->Issuer.strUnit, sizeof(pCert->Issuer.strUnit));
            }
            if (iObjType == 6)
            {
                _ParseString(pData, iSize, pCert->Issuer.strCommon, sizeof(pCert->Issuer.strCommon));
            }
            iObjType = 0;
        }
        pData += iSize;
    }
    pData = pIssSkip;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -9;
    }

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x17))
    {
        return -10;
    }
    _ParseString(pData, iSize, pCert->strGoodFrom, sizeof(pCert->strGoodFrom));
    pData += iSize;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x17))
    {
        return -11;
    }
    _ParseString(pData, iSize, pCert->strGoodTill, sizeof(pCert->strGoodTill));
    pData += iSize;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -12;
    }
    pSubSkip = pData + iSize;
    iObjType = 0;
    while ((pData = _ParseHeader(pData, pSubSkip, &iType, &iSize)) != 0)
    {
        if ((iType == 0x30) || (iType == 0x31))
        {
            continue;
        }
        if (iType == 0x06)
        {
            iObjType = _ParseObject(pData, iSize);
        }
        if ((iType == 0x13) || (iType == 0x14))
        {
            if (iObjType == 1)
            {
                _ParseString(pData, iSize, pCert->Subject.strCountry, sizeof(pCert->Subject.strCountry));
            }
            if (iObjType == 2)
            {
                _ParseString(pData, iSize, pCert->Subject.strState, sizeof(pCert->Subject.strState));
            }
            if (iObjType == 3)
            {
                _ParseString(pData, iSize, pCert->Subject.strCity, sizeof(pCert->Subject.strCity));
            }
            if (iObjType == 4)
            {
                _ParseString(pData, iSize, pCert->Subject.strOrg, sizeof(pCert->Subject.strOrg));
            }
            if (iObjType == 5)
            {
                _ParseString(pData, iSize, pCert->Subject.strUnit, sizeof(pCert->Subject.strUnit));
            }
            if (iObjType == 6)
            {
                _ParseString(pData, iSize, pCert->Subject.strCommon, sizeof(pCert->Subject.strCommon));
            }
            iObjType = 0;
        }
        pData += iSize;
    }
    pData = pSubSkip;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -13;
    }
    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -14;
    }
    pKeySkip = pData + iSize;

    if (((pData = _ParseHeader(pData, pKeySkip, &iType, &iSize)) == 0) || (iType != 0x06))
    {
        return -15;
    }
    pCert->iKeyType = _ParseObject(pData, iSize);
    pData = pKeySkip;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x03) || (iSize < 1) || (iSize > sizeof(pCert->KeyData)))
    {
        return -16;
    }
    pCert->iKeySize = iSize - 1;
    memcpy(pCert->KeyData, pData + 1, iSize - 1);
    pData = pInfSkip;

    if (((pData = _ParseHeader(pData, pSigSkip, &iType, &iSize)) == 0) || (iType != 0x30))
    {
        return -18;
    }
    pSigSkip = pData + iSize;

    if (((pData = _ParseHeader(pData, pSigSkip, &iType, &iSize)) == 0) || (iType != 0x06))
    {
        return -19;
    }
    pCert->iSigType = _ParseObject(pData, iSize);
    pData = pSigSkip;

    if (((pData = _ParseHeader(pData, pLast, &iType, &iSize)) == 0) || (iType != 0x03) || (iSize - 1 < 0) || (iSize - 1 > sizeof(pCert->SigData)))
    {
        return -20;
    }
    pCert->iSigSize = iSize - 1;
    memcpy(pCert->SigData, pData + 1, iSize - 1);

    if (pCert->iKeyType == 7)
    {
        if (((pData = _ParseHeader(pCert->KeyData, pCert->KeyData + pCert->iKeySize, &iType, &iSize)) == 0) || (iType != 0x30))
        {
            return -21;
        }
        if (((pData = _ParseHeader(pData, pCert->KeyData + pCert->iKeySize, &iType, &iSize)) == 0) || (iType != 0x02) || (iSize < 4) || (iSize > sizeof(pCert->KeyModData)))
        {
            return -22;
        }
        if (*pData == 0)
        {
            pCert->iKeyModSize = iSize - 1;
            memcpy(pCert->KeyModData, pData + 1, iSize - 1);
        }
        else
        {
            pCert->iKeyModSize = iSize;
            memcpy(pCert->KeyModData, pData, iSize);
        }
        pData += iSize;

        if (((pData = _ParseHeader(pData, pCert->KeyData + pCert->iKeySize, &iType, &iSize)) == 0) || (iType != 0x02) || (iSize < 1) || (iSize > sizeof(pCert->KeyExpData)))
        {
            return -23;
        }
        if (*pData == 0)
        {
            pCert->iKeyExpSize = iSize - 1;
            memcpy(pCert->KeyExpData, pData + 1, iSize - 1);
        }
        else
        {
            pCert->iKeyExpSize = iSize;
            memcpy(pCert->KeyExpData, pData, iSize);
        }
        pData += iSize;
    }

    if (strcmp(pState->strHost, pCert->Subject.strCommon) != 0)
    {
        NetPrintf(("protossl: subject mismatch %s != %s\n", pState->strHost, pCert->Subject.strCommon));
        return -24;
    }

    for (pCACert = _ProtoSSL_CACerts; pCACert->Issuer.pCountry != 0; ++pCACert)
    {
        if ((strcmp(pCACert->Issuer.pCountry, pCert->Issuer.strCountry) == 0) && (strcmp(pCACert->Issuer.pState, pCert->Issuer.strState) == 0) &&
            (strcmp(pCACert->Issuer.pCity, pCert->Issuer.strCity) == 0) && (strcmp(pCACert->Issuer.pOrg, pCert->Issuer.strOrg) == 0) &&
            (strcmp(pCACert->Issuer.pCommon, pCert->Issuer.strCommon) == 0))
        {
            break;
        }
    }
    if (pCACert->Issuer.pCountry == 0)
    {
        NetPrintf(("protossl: -25\n"));
        return -25;
    }
    if (pCACert->uModulusSize != (u32)pCert->iSigSize)
    {
        NetPrintf(("protossl: modulus size mismatch\n"));
        return -26;
    }

    switch (pCert->iSigType)
    {
        case 8:
        {
            CryptMD5T MD5;
            CryptMD5Init(&MD5);
            CryptMD5Update(&MD5, pHashableCertStart, uHashableCertLen);
            uHashLen = 16;
            CryptMD5Final(&MD5, strHash, uHashLen);
            break;
        }
        case 9:
        {
            CryptSha1T Sha1;
            CryptSha1Init(&Sha1);
            CryptSha1Update(&Sha1, pHashableCertStart, uHashableCertLen);
            uHashLen = 20;
            CryptSha1Final(&Sha1, strHash, uHashLen);
            break;
        }
        default:
        {
            NetPrintf(("protossl: unknown signature algorithm, should never get here\n"));
            uHashLen = 0;
            break;
        }
    }

    _ExtractSignedHash(pCACert, pCert->SigData, pCert->iSigSize, strSigHash, uHashLen);
    if (memcmp(strHash, strSigHash, uHashLen) != 0)
    {
        NetPrintf(("protossl: signature hash mismatch\n"));
        return -27;
    }
    return 0;
}
ProtoSSLRefT* ProtoSSLCreate(void)
{
    const s32 group = DirtyMemGroupQuery();
    ProtoSSLRefT* state = (ProtoSSLRefT*)(DirtyMemAlloc(0x128, PROTOSSL_MEMID, group));
    if (!state)
    {
        NetPrintfCode("protossl: could not allocate module state\n");
        return 0;
    }
    memset(state, 0, 0x128);
    state->iMemGroup = group;
    return state;
}

void ProtoSSLDestroy(ProtoSSLRefT* state)
{
    _ResetState(state, 0);
    DirtyMemFree(state, PROTOSSL_MEMID, state->iMemGroup);
}

ProtoSSLRefT* ProtoSSLAccept(ProtoSSLRefT* state, s32 secure, sockaddr* address, s32* addressLength)
{
    SocketT* socket;
    ProtoSSLRefT* client;
    if (secure)
        return 0;
    socket = SocketAccept(state->pSock, address, addressLength);
    if (!socket)
        return 0;
    client = ProtoSSLCreate();
    if (!client)
    {
        SocketClose(socket);
        return 0;
    }
    client->pSock = socket;
    memcpy(&client->PeerAddr, address, *addressLength);
    client->iState = 31;
    return client;
}

// ARTIST 82B36FA0: start the native socket/resolver transition.
s32 ProtoSSLConnect(ProtoSSLRefT* pState, s32 iSecure, const char* pAddr, u32 uAddr, s32 iPort)
{
    s32 iIndex;
    s32 iError;
    iError = _ResetState(pState, iSecure);
    if (iError != 0)
        return iError;
    pState->pSock = SocketOpen(AF_INET, SOCK_STREAM, 0);
    if (pState->pSock == 0)
        return -9;
    // ARTIST 0x82B36FFC..0x82B3700C: the typed clears of SockaddrInit.
    pState->PeerAddr.sa_family = AF_INET;
    *(u16*)(pState->PeerAddr.sa_data) = 0; // typed store: ARTIST 0x82B36FFC
    *(u32*)(&pState->PeerAddr.sa_data[2]) = 0; // typed store: ARTIST 0x82B37004
    *(u32*)(&pState->PeerAddr.sa_data[6]) = 0; // typed store: ARTIST 0x82B37008
    *(u32*)(&pState->PeerAddr.sa_data[10]) = 0; // typed store: ARTIST 0x82B3700C
    if (pAddr == 0)
        pAddr = "";
    for (iIndex = 0; (pAddr[iIndex] != 0) && (pAddr[iIndex] != ':') && ((u32)iIndex < sizeof(pState->strHost) - 1); ++iIndex)
        pState->strHost[iIndex] = pAddr[iIndex];
    pState->strHost[iIndex] = 0;
    SockaddrInSetAddrText(&pState->PeerAddr, pState->strHost);
    if ((((u32)((u8)(pState->PeerAddr.sa_data[2])) << 24) | ((u32)((u8)(pState->PeerAddr.sa_data[3])) << 16) |
         ((u32)((u8)(pState->PeerAddr.sa_data[4])) << 8) | (u8)(pState->PeerAddr.sa_data[5])) == 0)
    {
        u32 val2 = uAddr; // DWARF protossl.c:1780
        pState->PeerAddr.sa_data[5] = (char)val2; val2 >>= 8;
        pState->PeerAddr.sa_data[4] = (char)val2; val2 >>= 8;
        pState->PeerAddr.sa_data[3] = (char)val2; val2 >>= 8;
        pState->PeerAddr.sa_data[2] = (char)val2;
    }
    if (pAddr[iIndex] == ':')
    {
        pState->PeerAddr.sa_data[0] = (char)(atoi(pAddr + iIndex + 1) >> 8);
        pState->PeerAddr.sa_data[1] = (char)(atoi(pAddr + iIndex + 1));
    }
    else
    {
        pState->PeerAddr.sa_data[0] = (char)(iPort >> 8);
        pState->PeerAddr.sa_data[1] = (char)iPort;
    }
    if ((((u32)((u8)(pState->PeerAddr.sa_data[2])) << 24) | ((u32)((u8)(pState->PeerAddr.sa_data[3])) << 16) |
         ((u32)((u8)(pState->PeerAddr.sa_data[4])) << 8) | (u8)(pState->PeerAddr.sa_data[5])) == 0)
    {
        pState->pHost = SocketLookup(pState->strHost, 30 * 1000);
        pState->iState = 1;
    }
    else
        pState->iState = 2;
    return 0;
}

s32 ProtoSSLDisconnect(ProtoSSLRefT* state)
{
    if (PROTOSSL_PERF)
    {
        NetPrintf(("protossl: SSL Perf: closed %dms\n", NetTick() - state->pSecure->uTimer));
    }
    _ResetState(state, state->pSecure != 0);
    return 0;
}

// protossl.c:1882, inlined at ARTIST82B37AA8: send the client hello.
static s32 _ProtoSSLUpdateSendClientHello(ProtoSSLRefT* pState)
{
    s32 iResult;
    u8 strHead[4];
    u8 strBody[256];
    u8* pData = strBody;
    SecureStateT* pSecure = pState->pSecure;

    *pData++ = 3;
    *pData++ = 0;
    _GenerateRandom(pSecure->ClientRandom, sizeof(pSecure->ClientRandom), &pSecure->ReadArc4);
    memcpy(pData, pSecure->ClientRandom, sizeof(pSecure->ClientRandom));
    pData += 32;
    *pData++ = 0; // no session id
    *pData++ = 0;
    *pData++ = 2 * (sizeof(_SSL3_CipherSuite) / sizeof(_SSL3_CipherSuite[0]));
    for (iResult = 0; iResult < (s32)(sizeof(_SSL3_CipherSuite) / sizeof(_SSL3_CipherSuite[0])); ++iResult)
    {
        *pData++ = _SSL3_CipherSuite[iResult].uIdent[0];
        *pData++ = _SSL3_CipherSuite[iResult].uIdent[1];
    }
    *pData++ = 1; // no compression
    *pData++ = 0;
    strHead[0] = 1;
    strHead[1] = 0;
    strHead[2] = (u8)((pData - strBody) >> 8);
    strHead[3] = (u8)(pData - strBody);
    _SendPacket(pState, 22, strHead, 4, strBody, (s32)(pData - strBody));
    return 21;
}
// ARTIST82B37188 (protossl.c:1936): take the server's random data and its choice of cipher.
static s32 _ProtoSSLUpdateRecvServerHello(ProtoSSLRefT* pState, const u8* pData)
{
    s32 iIndex;
    SecureStateT* pSecure = pState->pSecure;

    if ((pData[0] != 3) || (pData[1] != 0))
    {
        NetPrintf(("protossl: _ServerHello: version %d,%d\n", pData[0], pData[1]));
        return 4100;
    }
    pData += 2;
    memcpy(pSecure->ServerRandom, pData, sizeof(pSecure->ServerRandom));
    pData += 32;
    pData += pData[0] + 1;

    pSecure->pCipher = 0;
    for (iIndex = 0; iIndex < (s32)(sizeof(_SSL3_CipherSuite) / sizeof(_SSL3_CipherSuite[0])); ++iIndex)
    {
        if ((pData[0] == _SSL3_CipherSuite[iIndex].uIdent[0]) && (pData[1] == _SSL3_CipherSuite[iIndex].uIdent[1]))
        {
            pSecure->pCipher = _SSL3_CipherSuite + iIndex;
            break;
        }
    }
    return 21;
}
// ARTIST82B37268 (protossl.c:1988): parse the first certificate the server sends.
static s32 _ProtoSSLUpdateRecvServerCert(ProtoSSLRefT* pState, const u8* pData)
{
    s32 iSize1;
    s32 iSize2;
    s32 iParse;
    SecureStateT* pSecure = pState->pSecure;

    iSize1 = (pData[0] << 16) | (pData[1] << 8) | (pData[2] << 0);
    iSize2 = (pData[3] << 16) | (pData[4] << 8) | (pData[5] << 0);
    if (iSize2 > iSize1 - 3)
    {
        NetPrintf(("protossl: _ServerCert: first certificate is larger than envelope (%d/%d)\n", iSize1, iSize2));
        return 4100;
    }
    iParse = _ParseCertificate(pState, &pSecure->Cert, pData + 6, iSize2);
    if (iParse < 0)
    {
        NetPrintf(("protossl: _ServerCert: x509 cert invalid (error=%d)\n", iParse));
        return 4099;
    }
    return 21;
}
// protossl.c:2027, inlined at ARTIST82B37DF8
static s32 _ProtoSSLUpdateRecvServerKey(ProtoSSLRefT* pState, const u8* pData)
{
    if (pData[0] != 1)
    {
        NetPrintf(("protossl: _ServerKey: wrong key alg %d\n", pData[0]));
        return 4100;
    }
    return 21;
}
// protossl.c:2044
static s32 _ProtoSSLUpdateRecvServerDone(ProtoSSLRefT* pState, const u8* pData)
{
    return 22;
}
// ARTIST82B37318 (protossl.c:2054): make the secrets and the keys, and send the encrypted pre-master secret.
static s32 _ProtoSSLUpdateSendClientKey(ProtoSSLRefT* pState)
{
    s32 iLoop;
    CryptRSAT RSAContext;
    CryptMD5T MD5Context;
    CryptSha1T SHA1Context;
    u8* pData;
    u8 strHead[4];
    u8 strBody[256];
    SecureStateT* pSecure = pState->pSecure;

    _GenerateRandom(pSecure->PreMasterKey, sizeof(pSecure->PreMasterKey), &pSecure->ReadArc4);
    pSecure->PreMasterKey[0] = 3;
    pSecure->PreMasterKey[1] = 0;

    CryptRSAInit(&RSAContext, pSecure->Cert.KeyModData, pSecure->Cert.iKeyModSize, pSecure->Cert.KeyExpData, pSecure->Cert.iKeyExpSize);
    CryptRSAInitMaster(&RSAContext, pSecure->PreMasterKey, sizeof(pSecure->PreMasterKey));
    CryptRSAEncrypt(&RSAContext);

    for (iLoop = 0; iLoop < 3; ++iLoop)
    {
        CryptMD5Init(&MD5Context);
        CryptMD5Update(&MD5Context, pSecure->PreMasterKey, sizeof(pSecure->PreMasterKey));
        CryptSha1Init(&SHA1Context);
        strBody[0] = strBody[1] = strBody[2] = (u8)('A' + iLoop);
        CryptSha1Update(&SHA1Context, strBody, iLoop + 1);
        CryptSha1Update(&SHA1Context, pSecure->PreMasterKey, sizeof(pSecure->PreMasterKey));
        CryptSha1Update(&SHA1Context, pSecure->ClientRandom, sizeof(pSecure->ClientRandom));
        CryptSha1Update(&SHA1Context, pSecure->ServerRandom, sizeof(pSecure->ServerRandom));
        CryptSha1Final(&SHA1Context, strBody, 20);
        CryptMD5Update(&MD5Context, strBody, 20);
        CryptMD5Final(&MD5Context, pSecure->MasterKey + iLoop * 16, 16);
    }

    memset(pSecure->PreMasterKey, 0, sizeof(pSecure->PreMasterKey));

    for (iLoop = 0; iLoop < 8; ++iLoop)
    {
        CryptMD5Init(&MD5Context);
        CryptMD5Update(&MD5Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
        CryptSha1Init(&SHA1Context);
        memset(strBody, 'A' + iLoop, iLoop + 1);
        CryptSha1Update(&SHA1Context, strBody, iLoop + 1);
        CryptSha1Update(&SHA1Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
        CryptSha1Update(&SHA1Context, pSecure->ServerRandom, sizeof(pSecure->ServerRandom));
        CryptSha1Update(&SHA1Context, pSecure->ClientRandom, sizeof(pSecure->ClientRandom));
        CryptSha1Final(&SHA1Context, strBody, 20);
        CryptMD5Update(&MD5Context, strBody, 20);
        CryptMD5Final(&MD5Context, pSecure->KeyBlock + iLoop * 16, 16);
    }

    pData = pSecure->KeyBlock;
    pSecure->pClientMAC = pData;
    pData += pSecure->pCipher->uMac;
    pSecure->pServerMAC = pData;
    pData += pSecure->pCipher->uMac;
    pSecure->pClientKey = pData;
    pData += 16;
    pSecure->pServerKey = pData;
    pData += 16;

    strHead[0] = 16;
    strHead[1] = 0;
    strHead[2] = (u8)(pSecure->Cert.iKeyModSize >> 8);
    strHead[3] = (u8)(pSecure->Cert.iKeyModSize >> 0);
    _SendPacket(pState, 22, strHead, 4, RSAContext.EncryptBlock, pSecure->Cert.iKeyModSize);
    return 23;
}
// DWARF protossl.c:2153 (ARTIST 0x82B37B80..0x82B37BBC).
static s32 _ProtoSSLUpdateSendChange(ProtoSSLRefT* pState)
{
    u8 strHead[4];
    SecureStateT* pSecure = pState->pSecure;
    CryptArc4Init(&pSecure->WriteArc4, pSecure->pClientKey, 16, 1);
    strHead[0] = 1;
    _SendPacket(pState, 20, strHead, 1, 0, 0);
    pSecure->uSendSeqn = 0;
    return 24;
}

// ARTIST 82B37580; DWARF protossl.c:2175.
static s32 _ProtoSSLUpdateSendClientFinish(ProtoSSLRefT* pState)
{
    u8 strHead[4];
    u8 strBody[256];
    CryptMD5T MD5Context;
    CryptSha1T SHAContext;
    u8 MacTemp[20];
    SecureStateT* pSecure = pState->pSecure;
    // finish the MD5 of the handshake (PS3 lines of _ProtoSSLUpdateRecvServerFinish)
    memcpy(&MD5Context, &pSecure->HandshakeMD5, sizeof(MD5Context));
    CryptMD5Update(&MD5Context, "CLNT", 4);
    CryptMD5Update(&MD5Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptMD5Update(&MD5Context, _SSL3_Pad1, 48);
    CryptMD5Final(&MD5Context, MacTemp, 16);
    CryptMD5Init(&MD5Context);
    CryptMD5Update(&MD5Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptMD5Update(&MD5Context, _SSL3_Pad2, 48);
    CryptMD5Update(&MD5Context, MacTemp, 16);
    CryptMD5Final(&MD5Context, strBody, 16);
    // finish the SHA1 of the handshake
    memcpy(&SHAContext, &pSecure->HandshakeSHA, sizeof(SHAContext));
    CryptSha1Update(&SHAContext, (const u8*)("CLNT"), 4);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad1, 40);
    CryptSha1Final(&SHAContext, MacTemp, 20);
    CryptSha1Init(&SHAContext);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad2, 40);
    CryptSha1Update(&SHAContext, MacTemp, 20);
    CryptSha1Final(&SHAContext, strBody + 16, 20);
    strHead[0] = 20;
    strHead[1] = 0;
    strHead[2] = 0;
    strHead[3] = 16 + 20;
    _SendPacket(pState, 22, strHead, 4, strBody, 16 + 20);
    return 25;
}

// DWARF protossl.c:2231 (ARTIST 0x82B37E70..0x82B37E90).
static s32 _ProtoSSLUpdateRecvChange(ProtoSSLRefT* pState, const u8* pData)
{
    SecureStateT* pSecure = pState->pSecure;
    CryptArc4Init(&pSecure->ReadArc4, pSecure->pServerKey, 16, 1);
    pSecure->uRecvSeqn = 0;
    return 26;
}

// ARTIST 82B37720; DWARF protossl.c:2250.
s32 ProtoSSLUpdateRecvServerFinish(ProtoSSLRefT* pState, const u8* pData)
{
    CryptMD5T MD5Context;
    CryptSha1T SHAContext;
    u8 MacTemp[20];
    u8 strMD5[16];
    u8 strSHA[20];
    SecureStateT* pSecure = pState->pSecure;
    // finish the MD5 of the handshake (PS3 lines 2263..2285)
    memcpy(&MD5Context, &pSecure->HandshakeMD5, sizeof(MD5Context));
    CryptMD5Update(&MD5Context, "SRVR", 4);
    CryptMD5Update(&MD5Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptMD5Update(&MD5Context, _SSL3_Pad1, 48);
    CryptMD5Final(&MD5Context, MacTemp, 16);
    CryptMD5Init(&MD5Context);
    CryptMD5Update(&MD5Context, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptMD5Update(&MD5Context, _SSL3_Pad2, 48);
    CryptMD5Update(&MD5Context, MacTemp, 16);
    CryptMD5Final(&MD5Context, strMD5, 16);
    // finish the SHA1 of the handshake
    memcpy(&SHAContext, &pSecure->HandshakeSHA, sizeof(SHAContext));
    CryptSha1Update(&SHAContext, (const u8*)("SRVR"), 4);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad1, 40);
    CryptSha1Final(&SHAContext, MacTemp, 20);
    CryptSha1Init(&SHAContext);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad2, 40);
    CryptSha1Update(&SHAContext, MacTemp, 20);
    CryptSha1Final(&SHAContext, strSHA, 20);
    if (memcmp(strMD5, pData, 16) != 0 || memcmp(strSHA, pData + 16, 20) != 0)
    {
        NetPrintMemCode(strMD5, 16, "Server Final MD5 Calc");
        NetPrintMemCode(pData, 16, "Server Final MD5 Recv");
        NetPrintMemCode(strSHA, 20, "Server Final SHA Calc");
        NetPrintMemCode(pData + 16, 20, "Server Final SHA Recv");
        return 4100;
    }
    return 30;
}

// ARTIST 82B37938; DWARF protossl.c:2311 (iXfer, iResult, pData, pSecure, val2), statements after the PS3 lines 2318..2544.
void ProtoSSLUpdate(ProtoSSLRefT* pState)
{
    s32 iXfer;
    s32 iResult;
    const u8* pData;
    SecureStateT* pSecure = pState->pSecure;

    // resolving the host name
    if (pState->iState == 1)
    {
        if (pState->pHost->Done(pState->pHost))
        {
            if (pState->pHost->addr == 0)
                pState->iState = 4097;
            else
            {
                u32 val2;
                pState->iState = 2;
                val2 = pState->pHost->addr;
                pState->PeerAddr.sa_data[5] = (char)val2; val2 >>= 8;
                pState->PeerAddr.sa_data[4] = (char)val2; val2 >>= 8;
                pState->PeerAddr.sa_data[3] = (char)val2; val2 >>= 8;
                pState->PeerAddr.sa_data[2] = (char)val2;
            }
            pState->pHost->Free(pState->pHost);
            pState->pHost = 0;
        }
    }
    if (pState->iState == 2)
    {
        SocketConnect(pState->pSock, &pState->PeerAddr, sizeof(pState->PeerAddr));
        pState->iState = 3;
    }
    if (pState->iState == 3)
    {
        iResult = SocketInfo(pState->pSock, 0x73746174, 0, 0, 0); // stat
        if (iResult > 0)
        {
            pState->iState = (pSecure != 0) ? 20 : 31;
            pState->iClosed = 0;
        }
        if (iResult < 0)
        {
            pState->iState = 4098;
            pState->iClosed = 1;
        }
    }

    while ((pState->pSock != 0) && (pState->iState >= 20) && (pState->iState <= 30))
    {
        iXfer = 0;

        // see if there is something to send
        if (pSecure->iSendProg == pSecure->iSendSize)
        {
            if (pState->iState == 20)
                pState->iState = _ProtoSSLUpdateSendClientHello(pState);
            else if (pState->iState == 22)
                pState->iState = _ProtoSSLUpdateSendClientKey(pState);
            else if (pState->iState == 23)
                pState->iState = _ProtoSSLUpdateSendChange(pState);
            else if (pState->iState == 24)
                pState->iState = _ProtoSSLUpdateSendClientFinish(pState);
        }
        if (pSecure->iSendProg < pSecure->iSendSize)
        {
            iResult = SocketSendto(pState->pSock, (const char*)(pSecure->SendData + pSecure->iSendProg),
                                   pSecure->iSendSize - pSecure->iSendProg, 0, 0, 0);
            if (iResult > 0)
            {
                pSecure->iSendProg += iResult;
                iXfer = 1;
            }
            if (pSecure->iSendProg == pSecure->iSendSize)
                pSecure->iSendProg = pSecure->iSendSize = 0;
        }

        // the packet head
        if (pSecure->iRecvSize < 5)
        {
            iResult = SocketRecvfrom(pState->pSock, (char*)(pSecure->RecvData + pSecure->iRecvSize),
                                     5 - pSecure->iRecvSize, 0, 0, 0);
            if (iResult > 0)
            {
                pSecure->iRecvSize += iResult;
                pSecure->iRecvProg = pSecure->iRecvSize;
            }
            if (iResult < 0)
            {
                pState->iClosed = 1;
                if (PROTOSSL_PERF)
                {
                    NetPrintf(("protossl: SSL Perf: closed %dms\n", NetTick() - pSecure->uTimer));
                }
            }
        }
        if (pSecure->iRecvSize == 5)
        {
            if ((pSecure->RecvData[1] != 3) || (pSecure->RecvData[2] != 0))
            {
                pSecure->RecvData[3] = 0;
                pSecure->RecvData[4] = 0;
            }
            pSecure->iRecvSize += (pSecure->RecvData[3] << 8) | pSecure->RecvData[4];
        }

        // the packet body
        if (pSecure->iRecvProg < pSecure->iRecvSize)
        {
            iResult = SocketRecvfrom(pState->pSock, (char*)(pSecure->RecvData + pSecure->iRecvProg),
                                     pSecure->iRecvSize - pSecure->iRecvProg, 0, 0, 0);
            if (iResult > 0)
            {
                pSecure->iRecvProg += iResult;
                iXfer = 1;
                if (pSecure->iRecvProg == pSecure->iRecvSize)
                    _RecvPacket(pState);
            }
            if (iResult < 0)
            {
                pState->iClosed = 1;
                if (PROTOSSL_PERF)
                {
                    NetPrintf(("protossl: SSL Perf: closed %dms\n", NetTick() - pSecure->uTimer));
                }
            }
        }

        // a whole packet is there
        if ((pSecure->iRecvProg == pSecure->iRecvSize) && (pSecure->iRecvBase < pSecure->iRecvSize))
        {
            if (pSecure->RecvData[0] == 21)
            {
                if ((pSecure->RecvData[5] == 1) && (pSecure->RecvData[6] == 0))
                {
                    pState->iClosed = 1;
                    pSecure->iRecvProg = pSecure->iRecvSize = pSecure->iRecvBase = 0;
                }
                else
                {
                    NetPrintfCode("protossl: ALERT: level=%d, type=%d\n", pSecure->RecvData[5], pSecure->RecvData[6]);
                    pState->iState = 4100;
                }
            }
            else if (pState->iState == 21)
            {
                if ((pData = (const u8*)_RecvHandshake(pState, 2)) != 0)
                    pState->iState = _ProtoSSLUpdateRecvServerHello(pState, pData);
                else if ((pData = (const u8*)_RecvHandshake(pState, 11)) != 0)
                    pState->iState = _ProtoSSLUpdateRecvServerCert(pState, pData);
                else if ((pData = (const u8*)_RecvHandshake(pState, 12)) != 0)
                    pState->iState = _ProtoSSLUpdateRecvServerKey(pState, pData);
                else if ((pData = (const u8*)_RecvHandshake(pState, 13)) != 0)
                {
                    pState->iState = 4100;
                    NetPrintfCode("protossl: server wants our cert\n");
                }
                else if ((pData = (const u8*)_RecvHandshake(pState, 14)) != 0)
                    pState->iState = _ProtoSSLUpdateRecvServerDone(pState, pData);
            }
            else if (pState->iState == 25)
            {
                if (pSecure->RecvData[0] == 20)
                {
                    pState->iState = _ProtoSSLUpdateRecvChange(pState, pSecure->RecvData + 5);
                    pSecure->iRecvBase = pSecure->iRecvSize;
                }
            }
            else if (pState->iState == 26)
            {
                if ((pData = (const u8*)_RecvHandshake(pState, 20)) != 0)
                    pState->iState = ProtoSSLUpdateRecvServerFinish(pState, pData);
            }

            // everything in the packet was used
            if (pSecure->iRecvBase >= pSecure->iRecvSize)
                pSecure->iRecvProg = pSecure->iRecvSize = pSecure->iRecvBase = 0;
        }

        // nothing moved
        if (iXfer == 0)
            break;
    }
}

// ARTIST 82B37F00. State 30 uses the genuine record path; 31 is native raw mode.
s32 ProtoSSLSend(ProtoSSLRefT* state, const char* data, s32 length)
{
    s32 result = -1;
    SecureStateT* secure = state->pSecure;
    if (length < 0)
        length = (s32)(strlen(data));
    if (state->iState == 30)
    {
        result = 0;
        if (secure->iSendSize == 0)
        {
            if (length > 16000)
                length = 16000;
            _SendPacket(state, 23, 0, 0, data, length);
            result = length;
            ProtoSSLUpdate(state);
        }
    }
    if (state->iState == 31)
        result = SocketSendto(state->pSock, data, length, 0, 0, 0);
    return result;
}

// ARTIST 82B37FD8: consume only completed application-data records.
s32 ProtoSSLRecv(ProtoSSLRefT* state, char* buffer, s32 length)
{
    s32 result = -1;
    SecureStateT* secure = state->pSecure;
    if (state->iState == 30)
    {
        s32 size;
        result = 0;
        if (secure->iRecvProg != secure->iRecvSize)
            ProtoSSLUpdate(state);
        size = secure->iRecvSize;
        if ((size < 5 || secure->iRecvProg < size) && state->iClosed)
            result = -1;
        else if (secure->iRecvProg == size && secure->iRecvBase < size && secure->RecvData[0] == 23)
        {
            result = size - secure->iRecvBase;
            if (result > length)
                result = length;
            memcpy(buffer, secure->RecvData + secure->iRecvBase, result);
            secure->iRecvBase += result;
            if (secure->iRecvBase >= secure->iRecvSize)
            {
                secure->iRecvBase = 0;
                secure->iRecvSize = 0;
                secure->iRecvProg = 0;
            }
        }
    }
    if (state->iState == 31)
        result = SocketRecvfrom(state->pSock, buffer, length, 0, 0, 0);
    if (result > 0 && result < length)
        buffer[result] = 0;
    return result;
}

s32 ProtoSSLStat(ProtoSSLRefT* state, s32 selector, void* buffer, s32 length)
{
    s32 result = -1;
    if (selector == 0x736f636b)
    {
        if (buffer && length == sizeof(state->pSock))
        {
            memcpy(buffer, &state->pSock, sizeof(state->pSock));
            return 0;
        }
        return -1;
    }
    if (state->pSock)
    {
        result = SocketInfo(state->pSock, selector, 0, buffer, length);
        if (selector == 0x73746174)
        {
            if (state->iState >= 4096)
                result = -1;
            if (state->iState == 1)
                result = 0;
            if (result > 0 && state->iState != 31 && state->iState != 30)
                result = 0;
        }
    }
    return result;
}

