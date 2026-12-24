// DirtySDK ProtoSSL native object lifecycle and status, ARTIST 82B35758,
// 82B36E58..82B36F9C, 82B37150 and 82B38108. Secure protocol functions
// require the native handshake and crypto providers and are not substituted here.

#include "protossl.h"
#include "protoname.h"
#include "cryptarc4.h"
#include "cryptsha1.h"
#include "cryptmd5.h"
#include "cryptrsa.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include <xtl.h>
#include <cstddef>
#include <cstring>
#include <cstdlib>

struct SocketT;
extern "C" SocketT* SocketAccept(SocketT*, sockaddr*, s32*);
extern "C" s32 SocketClose(SocketT*);
extern "C" s32 SocketInfo(SocketT*, s32, s32, void*, s32);
extern "C" SocketT* SocketOpen(s32, s32, s32);
extern "C" HostentT* SocketLookup(const char*, s32);
extern "C" s32 SockaddrInSetAddrText(sockaddr*, const char*);

// Native type shape from DirtySDK 5.5.3 DWARF, gated by ARTIST offsets.
struct CipherSuiteT { u8 uIdent[2], uKey, uEnc, uMac; };
struct X509NameT { char strCountry[32], strState[32], strCity[32], strOrg[32], strUnit[32], strCommon[32]; };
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
extern "C" s32 SocketSendto(SocketT*, const char*, s32, s32, const sockaddr*, s32);
extern "C" s32 SocketRecvfrom(SocketT*, char*, s32, s32, sockaddr*, s32*);
// ARTIST 82B356A0: genuine entropy routine; provider remains separately unresolved
// until its stack-sampling contract is reconstructed and verified on PPC.
extern "C" void ProtoSSLGenerateRandom(u8*, s32, CryptArc4T*);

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
static const s32 kProtoSSLMemId = 0x7073736c;

// ARTIST 82B35758: reset transport, then preserve or allocate real secure state.
static s32 ResetState(ProtoSSLRefT* state, s32 secure)
{
    if (state->pSock)
    {
        SocketClose(state->pSock);
        state->pSock = 0;
    }
    if (state->pHost)
    {
        state->pHost->Free(state->pHost);
        state->pHost = 0;
    }
    state->iState = 0;
    state->iClosed = 1;
    if (secure)
    {
        if (!state->pSecure)
        {
            state->pSecure = static_cast<SecureStateT*>(DirtyMemAlloc(0x88d8, kProtoSSLMemId, state->iMemGroup));
            if (state->pSecure)
                std::memset(state->pSecure, 0, 0x88d8);
        }
    }
    else if (state->pSecure)
    {
        DirtyMemFree(state->pSecure, kProtoSSLMemId, state->iMemGroup);
        state->pSecure = 0;
    }
    SecureStateT* const data = state->pSecure;
    if (data)
    {
        ProtoSSLGenerateRandom(0, 0, &data->ReadArc4);
        data->iSendProg = 0;
        data->iSendSize = 0;
        data->uSendSeqn = 0;
        data->iRecvProg = 0;
        data->iRecvSize = 0;
        data->uRecvSeqn = 0;
        CryptMD5Init(&data->HandshakeMD5);
        CryptSha1Init(&data->HandshakeSHA);
    }
    return secure && !data ? -8 : 0;
}

extern "C" ProtoSSLRefT* ProtoSSLCreate(void)
{
    const s32 group = DirtyMemGroupQuery();
    ProtoSSLRefT* const state = static_cast<ProtoSSLRefT*>(DirtyMemAlloc(0x128, kProtoSSLMemId, group));
    if (!state)
    {
        NetPrintfCode("protossl: could not allocate module state\n");
        return 0;
    }
    std::memset(state, 0, 0x128);
    state->iMemGroup = group;
    return state;
}

extern "C" void ProtoSSLDestroy(ProtoSSLRefT* state)
{
    ResetState(state, 0);
    DirtyMemFree(state, kProtoSSLMemId, state->iMemGroup);
}

extern "C" ProtoSSLRefT* ProtoSSLAccept(ProtoSSLRefT* state, s32 secure, sockaddr* address, s32* addressLength)
{
    if (secure)
        return 0;
    SocketT* const socket = SocketAccept(state->pSock, address, addressLength);
    if (!socket)
        return 0;
    ProtoSSLRefT* const client = ProtoSSLCreate();
    if (!client)
    {
        SocketClose(socket);
        return 0;
    }
    client->pSock = socket;
    std::memcpy(&client->PeerAddr, address, *addressLength);
    client->iState = 31;
    return client;
}

// ARTIST 82B36FA0: start the native socket/resolver transition.
extern "C" s32 ProtoSSLConnect(ProtoSSLRefT* pState, s32 iSecure, const char* pAddr, u32 uAddr, s32 iPort)
{
    s32 iIndex;
    s32 iError;
    iError = ResetState(pState, iSecure);
    if (iError != 0)
        return iError;
    pState->pSock = SocketOpen(AF_INET, SOCK_STREAM, 0);
    if (pState->pSock == 0)
        return -9;
    // ARTIST 0x82B36FFC..0x82B3700C: the typed clears of SockaddrInit.
    pState->PeerAddr.sa_family = AF_INET;
    *reinterpret_cast<u16*>(pState->PeerAddr.sa_data) = 0; // typed store: ARTIST 0x82B36FFC
    *reinterpret_cast<u32*>(&pState->PeerAddr.sa_data[2]) = 0; // typed store: ARTIST 0x82B37004
    *reinterpret_cast<u32*>(&pState->PeerAddr.sa_data[6]) = 0; // typed store: ARTIST 0x82B37008
    *reinterpret_cast<u32*>(&pState->PeerAddr.sa_data[10]) = 0; // typed store: ARTIST 0x82B3700C
    if (pAddr == 0)
        pAddr = "";
    for (iIndex = 0; (pAddr[iIndex] != 0) && (pAddr[iIndex] != ':') && (static_cast<u32>(iIndex) < sizeof(pState->strHost) - 1); ++iIndex)
        pState->strHost[iIndex] = pAddr[iIndex];
    pState->strHost[iIndex] = 0;
    SockaddrInSetAddrText(&pState->PeerAddr, pState->strHost);
    if (((static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[2])) << 24) | (static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[3])) << 16) |
         (static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[4])) << 8) | static_cast<u8>(pState->PeerAddr.sa_data[5])) == 0)
    {
        u32 val2 = uAddr; // DWARF protossl.c:1780
        pState->PeerAddr.sa_data[5] = static_cast<char>(val2); val2 >>= 8;
        pState->PeerAddr.sa_data[4] = static_cast<char>(val2); val2 >>= 8;
        pState->PeerAddr.sa_data[3] = static_cast<char>(val2); val2 >>= 8;
        pState->PeerAddr.sa_data[2] = static_cast<char>(val2);
    }
    if (pAddr[iIndex] == ':')
    {
        pState->PeerAddr.sa_data[0] = static_cast<char>(std::atoi(pAddr + iIndex + 1) >> 8);
        pState->PeerAddr.sa_data[1] = static_cast<char>(std::atoi(pAddr + iIndex + 1));
    }
    else
    {
        pState->PeerAddr.sa_data[0] = static_cast<char>(iPort >> 8);
        pState->PeerAddr.sa_data[1] = static_cast<char>(iPort);
    }
    if (((static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[2])) << 24) | (static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[3])) << 16) |
         (static_cast<u32>(static_cast<u8>(pState->PeerAddr.sa_data[4])) << 8) | static_cast<u8>(pState->PeerAddr.sa_data[5])) == 0)
    {
        pState->pHost = SocketLookup(pState->strHost, 30 * 1000);
        pState->iState = 1;
    }
    else
        pState->iState = 2;
    return 0;
}

extern "C" s32 ProtoSSLDisconnect(ProtoSSLRefT* state)
{
    ResetState(state, state->pSecure != 0);
    return 0;
}

extern "C" s32 ProtoSSLStat(ProtoSSLRefT* state, s32 selector, void* buffer, s32 length)
{
    s32 result = -1;
    if (selector == 0x736f636b)
    {
        if (buffer && length == sizeof(state->pSock))
        {
            std::memcpy(buffer, &state->pSock, sizeof(state->pSock));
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

// ARTIST 82B35880: construct one SSLv3 record and its negotiated MAC/cipher.
static s32 SendPacket(ProtoSSLRefT* state, u8 type, const void* header, s32 headerSize,
                       const void* body, s32 bodySize)
{
    SecureStateT* const secure = state->pSecure;
    secure->SendData[0] = type;
    secure->SendData[1] = 3;
    secure->SendData[2] = 0;
    std::memcpy(secure->SendData + 5, header, headerSize);
    std::memcpy(secure->SendData + 5 + headerSize, body, bodySize);
    s32 length = headerSize + bodySize;
    u8* const payload = secure->SendData + 5;
    if (type == 22)
    {
        CryptMD5Update(&secure->HandshakeMD5, payload, length);
        CryptSha1Update(&secure->HandshakeSHA, payload, length);
    }
    if (state->iState >= 24 && state->iState <= 30 && secure->pCipher)
    {
        const u32 sequence = secure->uSendSeqn;
        const u8 macHeader[11] = { 0, 0, 0, 0, static_cast<u8>(sequence >> 24),
            static_cast<u8>(sequence >> 16), static_cast<u8>(sequence >> 8),
            static_cast<u8>(sequence), type, static_cast<u8>(length >> 8), static_cast<u8>(length) };
        u8 innerPad[48], outerPad[48], digest[20];
        std::memset(innerPad, 0x36, sizeof(innerPad));
        std::memset(outerPad, 0x5c, sizeof(outerPad));
        if (secure->pCipher->uMac == 16)
        {
            CryptMD5T context;
            CryptMD5Init(&context);
            CryptMD5Update(&context, secure->pClientMAC, 16);
            CryptMD5Update(&context, innerPad, 48);
            CryptMD5Update(&context, macHeader, 11);
            CryptMD5Update(&context, payload, length);
            CryptMD5Final(&context, digest, 16);
            CryptMD5Init(&context);
            CryptMD5Update(&context, secure->pClientMAC, 16);
            CryptMD5Update(&context, outerPad, 48);
            CryptMD5Update(&context, digest, 16);
            CryptMD5Final(&context, payload + length, 16);
            length += 16;
        }
        if (secure->pCipher->uMac == 20)
        {
            CryptSha1T context;
            CryptSha1Init(&context);
            CryptSha1Update(&context, secure->pClientMAC, 20);
            CryptSha1Update(&context, innerPad, 40);
            CryptSha1Update(&context, macHeader, 11);
            CryptSha1Update(&context, payload, length);
            CryptSha1Final(&context, digest, 20);
            CryptSha1Init(&context);
            CryptSha1Update(&context, secure->pClientMAC, 20);
            CryptSha1Update(&context, outerPad, 40);
            CryptSha1Update(&context, digest, 20);
            CryptSha1Final(&context, payload + length, 20);
            length += 20;
        }
        if (secure->pCipher->uEnc == 1)
            CryptArc4Apply(&secure->WriteArc4, payload, length);
    }
    secure->SendData[3] = static_cast<u8>(length >> 8);
    secure->SendData[4] = static_cast<u8>(length);
    secure->iSendProg = 0;
    secure->iSendSize = length + 5;
    ++secure->uSendSeqn;
    return 0;
}

// ARTIST 82B37F00. State 30 uses the genuine record path; 31 is native raw mode.
extern "C" s32 ProtoSSLSend(ProtoSSLRefT* state, const char* data, s32 length)
{
    s32 result = -1;
    SecureStateT* const secure = state->pSecure;
    if (length < 0)
        length = static_cast<s32>(std::strlen(data));
    if (state->iState == 30)
    {
        result = 0;
        if (secure->iSendSize == 0)
        {
            if (length > 16000)
                length = 16000;
            SendPacket(state, 23, 0, 0, data, length);
            result = length;
            ProtoSSLUpdate(state);
        }
    }
    if (state->iState == 31)
        result = SocketSendto(state->pSock, data, length, 0, 0, 0);
    return result;
}

// ARTIST 82B37FD8: consume only completed application-data records.
extern "C" s32 ProtoSSLRecv(ProtoSSLRefT* state, char* buffer, s32 length)
{
    s32 result = -1;
    SecureStateT* const secure = state->pSecure;
    if (state->iState == 30)
    {
        result = 0;
        if (secure->iRecvProg != secure->iRecvSize)
            ProtoSSLUpdate(state);
        const s32 size = secure->iRecvSize;
        if ((size < 5 || secure->iRecvProg < size) && state->iClosed)
            result = -1;
        else if (secure->iRecvProg == size && secure->iRecvBase < size && secure->RecvData[0] == 23)
        {
            result = size - secure->iRecvBase;
            if (result > length)
                result = length;
            std::memcpy(buffer, secure->RecvData + secure->iRecvBase, result);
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

// ARTIST 82B35B30: decrypt and authenticate a complete SSLv3 record.
static s32 RecvPacket(ProtoSSLRefT* state)
{
    SecureStateT* const secure = state->pSecure;
    secure->iRecvBase = secure->iRecvSize;
    if (secure->iRecvProg != secure->iRecvSize) return -1;
    const u8 type = secure->RecvData[0];
    if (type < 20 || type > 23) return -2;
    if (secure->RecvData[1] != 3 || secure->RecvData[2] != 0) return -3;
    if (secure->iRecvSize != ((s32(secure->RecvData[3]) << 8) | secure->RecvData[4]) + 5) return -4;
    secure->iRecvBase = 5;
    if (state->iState >= 26 && state->iState <= 30 && secure->pCipher)
    {
        if (secure->pCipher->uEnc == 1)
            CryptArc4Apply(&secure->ReadArc4, secure->RecvData + 5, secure->iRecvSize - 5);
        s32 length = secure->iRecvSize - secure->iRecvBase;
        if (length < secure->pCipher->uMac) return -4;
        length -= secure->pCipher->uMac;
        const u32 sequence = secure->uRecvSeqn;
        const u8 macHeader[11] = { 0, 0, 0, 0, static_cast<u8>(sequence >> 24),
            static_cast<u8>(sequence >> 16), static_cast<u8>(sequence >> 8),
            static_cast<u8>(sequence), type, static_cast<u8>(length >> 8), static_cast<u8>(length) };
        secure->iRecvSize = secure->iRecvBase + length;
        secure->iRecvProg = secure->iRecvSize;
        u8 innerPad[48], outerPad[48], digest[20];
        std::memset(innerPad, 0x36, sizeof(innerPad));
        std::memset(outerPad, 0x5c, sizeof(outerPad));
        if (secure->pCipher->uMac == 16)
        {
            CryptMD5T context;
            CryptMD5Init(&context);
            CryptMD5Update(&context, secure->pServerMAC, 16);
            CryptMD5Update(&context, innerPad, 48);
            CryptMD5Update(&context, macHeader, 11);
            CryptMD5Update(&context, secure->RecvData + secure->iRecvBase, length);
            CryptMD5Final(&context, digest, 16);
            CryptMD5Init(&context);
            CryptMD5Update(&context, secure->pServerMAC, 16);
            CryptMD5Update(&context, outerPad, 48);
            CryptMD5Update(&context, digest, 16);
            CryptMD5Final(&context, digest, 16);
            if (std::memcmp(digest, secure->RecvData + secure->iRecvSize, 16) != 0)
            {
                NetPrintfCode("protossl: _RecvPacket: bad MD5 MAC\n");
                return -5;
            }
        }
        if (secure->pCipher->uMac == 20)
        {
            CryptSha1T context;
            CryptSha1Init(&context);
            CryptSha1Update(&context, secure->pServerMAC, 20);
            CryptSha1Update(&context, innerPad, 40);
            CryptSha1Update(&context, macHeader, 11);
            CryptSha1Update(&context, secure->RecvData + secure->iRecvBase, length);
            CryptSha1Final(&context, digest, 20);
            CryptSha1Init(&context);
            CryptSha1Update(&context, secure->pServerMAC, 20);
            CryptSha1Update(&context, outerPad, 40);
            CryptSha1Update(&context, digest, 20);
            CryptSha1Final(&context, digest, 20);
            if (std::memcmp(digest, secure->RecvData + secure->iRecvSize, 20) != 0)
            {
                NetPrintfCode("protossl: _RecvPacket: bad SHA MAC\n");
                return -6;
            }
        }
    }
    if (type == 22 && state->iState < 26)
    {
        const s32 length = secure->iRecvSize - secure->iRecvBase;
        CryptMD5Update(&secure->HandshakeMD5, secure->RecvData + secure->iRecvBase, length);
        CryptSha1Update(&secure->HandshakeSHA, secure->RecvData + secure->iRecvBase, length);
    }
    ++secure->uRecvSeqn;
    return 0;
}

// ARTIST 82B35F08: consume one matching handshake message from the record.
static const u8* RecvHandshake(ProtoSSLRefT* state, u8 type)
{
    SecureStateT* const secure = state->pSecure;
    const s32 base = secure->iRecvBase;
    const u8* const record = secure->RecvData + base;
    if (record[0] != type) return 0;
    const s32 length = (s32(record[1]) << 16) | (s32(record[2]) << 8) | record[3];
    const s32 end = base + length + 4;
    if (end > secure->iRecvSize)
    {
        NetPrintfCode("protossl: _RecvHandshake: packet at base %d is too long (%d vs %d)\n",
            base, length, secure->iRecvSize - base - 4);
        return 0;
    }
    secure->iRecvBase = end;
    return record + 4;
}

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
static const CipherSuiteT kCipherSuites[2] = {
    { { 0, 5 }, 1, 1, 20 }, { { 0, 4 }, 1, 1, 16 }
};

// These are real remaining ARTIST handshake providers, not fallback behavior.
extern "C" s32 ProtoSSLParseCertificate(ProtoSSLRefT*, X509CertificateT*, const u8*, s32); // 82B360D8
extern "C" s32 ProtoSSLUpdateSendClientKey(ProtoSSLRefT*); // 82B37318
extern "C" s32 ProtoSSLUpdateSendClientFinish(ProtoSSLRefT*); // 82B37580
extern "C" s32 ProtoSSLUpdateRecvServerFinish(ProtoSSLRefT*, const u8*); // 82B37720
extern "C" s32 SocketConnect(SocketT*, const sockaddr*, s32);

// ARTIST 82B37188.
static s32 RecvServerHello(ProtoSSLRefT* state, const u8* data)
{
    if (data[0] != 3 || data[1] != 0)
    {
        NetPrintfCode("protossl: _ServerHello: version %d,%d\n", data[0], data[1]);
        return 4100;
    }
    SecureStateT* const secure = state->pSecure;
    std::memcpy(secure->ServerRandom, data + 2, 32);
    const u8* const cipher = data + 35 + data[34];
    secure->pCipher = 0;
    for (u32 i = 0; i < 2; ++i)
    {
        if (cipher[0] == kCipherSuites[i].uIdent[0] && cipher[1] == kCipherSuites[i].uIdent[1])
        {
            secure->pCipher = &kCipherSuites[i];
            break;
        }
    }
    return 21;
}

// ARTIST 82B37268; certificate verification itself remains a genuine edge.
static s32 RecvServerCert(ProtoSSLRefT* state, const u8* data)
{
    const s32 envelope = (s32(data[0]) << 16) | (s32(data[1]) << 8) | data[2];
    const s32 certSize = (s32(data[3]) << 16) | (s32(data[4]) << 8) | data[5];
    if (certSize > envelope - 3)
    {
        NetPrintfCode("protossl: _ServerCert: first certificate is larger than envelope (%d/%d)\n", certSize, envelope - 3);
        return 4100;
    }
    const s32 result = ProtoSSLParseCertificate(state, &state->pSecure->Cert, data + 6, certSize);
    if (result < 0)
    {
        NetPrintfCode("protossl: _ServerCert: x509 cert invalid (error=%d)\n", result);
        return 4099;
    }
    return 21;
}

// DWARF protossl.c:1882, expanded in ProtoSSLUpdate (ARTIST 0x82B37AA8..0x82B37B5C).
static s32 _ProtoSSLUpdateSendClientHello(ProtoSSLRefT* pState)
{
    s32 iResult;
    u8 strHead[4];
    u8 strBody[256];
    u8* pData = strBody;
    SecureStateT* pSecure = pState->pSecure;
    *pData++ = 3;
    *pData++ = 0;
    ProtoSSLGenerateRandom(pSecure->ClientRandom, sizeof(pSecure->ClientRandom), &pSecure->ReadArc4);
    std::memcpy(pData, pSecure->ClientRandom, sizeof(pSecure->ClientRandom));
    pData += 32;
    *pData++ = 0; // no session id
    *pData++ = 0;
    *pData++ = 2 * (sizeof(kCipherSuites) / sizeof(kCipherSuites[0]));
    for (iResult = 0; iResult < static_cast<s32>(sizeof(kCipherSuites) / sizeof(kCipherSuites[0])); ++iResult)
    {
        *pData++ = kCipherSuites[iResult].uIdent[0];
        *pData++ = kCipherSuites[iResult].uIdent[1];
    }
    *pData++ = 1; // no compression
    *pData++ = 0;
    strHead[0] = 1;
    strHead[1] = 0;
    strHead[2] = static_cast<u8>((pData - strBody) >> 8);
    strHead[3] = static_cast<u8>(pData - strBody);
    SendPacket(pState, 22, strHead, 4, strBody, static_cast<s32>(pData - strBody));
    return 21;
}

// DWARF protossl.c:2027 (ARTIST 0x82B37DF8..0x82B37E18).
static s32 _ProtoSSLUpdateRecvServerKey(ProtoSSLRefT* pState, const u8* pData)
{
    (void)pState;
    if (pData[0] != 1)
    {
        NetPrintfCode("protossl: _ServerKey: wrong key alg %d\n", pData[0]);
        return 4100;
    }
    return 21;
}

// DWARF protossl.c:2044.
static s32 _ProtoSSLUpdateRecvServerDone(ProtoSSLRefT* pState, const u8* pData)
{
    (void)pState;
    (void)pData;
    return 22;
}

// DWARF protossl.c:2153 (ARTIST 0x82B37B80..0x82B37BBC).
static s32 _ProtoSSLUpdateSendChange(ProtoSSLRefT* pState)
{
    u8 strHead[4];
    SecureStateT* pSecure = pState->pSecure;
    CryptArc4Init(&pSecure->WriteArc4, pSecure->pClientKey, 16, 1);
    strHead[0] = 1;
    SendPacket(pState, 20, strHead, 1, 0, 0);
    pSecure->uSendSeqn = 0;
    return 24;
}

// ARTIST 82B37580; DWARF protossl.c:2175.
extern "C" s32 ProtoSSLUpdateSendClientFinish(ProtoSSLRefT* pState)
{
    u8 strHead[4];
    u8 strBody[256];
    CryptMD5T MD5Context;
    CryptSha1T SHAContext;
    u8 MacTemp[20];
    SecureStateT* pSecure = pState->pSecure;
    // finish the MD5 of the handshake (PS3 lines of _ProtoSSLUpdateRecvServerFinish)
    std::memcpy(&MD5Context, &pSecure->HandshakeMD5, sizeof(MD5Context));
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
    std::memcpy(&SHAContext, &pSecure->HandshakeSHA, sizeof(SHAContext));
    CryptSha1Update(&SHAContext, reinterpret_cast<const u8*>("CLNT"), 4);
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
    SendPacket(pState, 22, strHead, 4, strBody, 16 + 20);
    return 25;
}

// DWARF protossl.c:2231 (ARTIST 0x82B37E70..0x82B37E90).
static s32 _ProtoSSLUpdateRecvChange(ProtoSSLRefT* pState, const u8* pData)
{
    SecureStateT* pSecure = pState->pSecure;
    (void)pData;
    CryptArc4Init(&pSecure->ReadArc4, pSecure->pServerKey, 16, 1);
    pSecure->uRecvSeqn = 0;
    return 26;
}

extern "C" void NetPrintMemCode(const void*, s32, const char*);
// ARTIST 82B37720; DWARF protossl.c:2250.
extern "C" s32 ProtoSSLUpdateRecvServerFinish(ProtoSSLRefT* pState, const u8* pData)
{
    CryptMD5T MD5Context;
    CryptSha1T SHAContext;
    u8 MacTemp[20];
    u8 strMD5[16];
    u8 strSHA[20];
    SecureStateT* pSecure = pState->pSecure;
    // finish the MD5 of the handshake (PS3 lines 2263..2285)
    std::memcpy(&MD5Context, &pSecure->HandshakeMD5, sizeof(MD5Context));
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
    std::memcpy(&SHAContext, &pSecure->HandshakeSHA, sizeof(SHAContext));
    CryptSha1Update(&SHAContext, reinterpret_cast<const u8*>("SRVR"), 4);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad1, 40);
    CryptSha1Final(&SHAContext, MacTemp, 20);
    CryptSha1Init(&SHAContext);
    CryptSha1Update(&SHAContext, pSecure->MasterKey, sizeof(pSecure->MasterKey));
    CryptSha1Update(&SHAContext, _SSL3_Pad2, 40);
    CryptSha1Update(&SHAContext, MacTemp, 20);
    CryptSha1Final(&SHAContext, strSHA, 20);
    if (std::memcmp(strMD5, pData, 16) != 0 || std::memcmp(strSHA, pData + 16, 20) != 0)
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
extern "C" void ProtoSSLUpdate(ProtoSSLRefT* pState)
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
                pState->PeerAddr.sa_data[5] = static_cast<char>(val2); val2 >>= 8;
                pState->PeerAddr.sa_data[4] = static_cast<char>(val2); val2 >>= 8;
                pState->PeerAddr.sa_data[3] = static_cast<char>(val2); val2 >>= 8;
                pState->PeerAddr.sa_data[2] = static_cast<char>(val2);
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
                pState->iState = ProtoSSLUpdateSendClientKey(pState);
            else if (pState->iState == 23)
                pState->iState = _ProtoSSLUpdateSendChange(pState);
            else if (pState->iState == 24)
                pState->iState = ProtoSSLUpdateSendClientFinish(pState);
        }
        if (pSecure->iSendProg < pSecure->iSendSize)
        {
            iResult = SocketSendto(pState->pSock, reinterpret_cast<const char*>(pSecure->SendData + pSecure->iSendProg),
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
            iResult = SocketRecvfrom(pState->pSock, reinterpret_cast<char*>(pSecure->RecvData + pSecure->iRecvSize),
                                     5 - pSecure->iRecvSize, 0, 0, 0);
            if (iResult > 0)
            {
                pSecure->iRecvSize += iResult;
                pSecure->iRecvProg = pSecure->iRecvSize;
            }
            if (iResult < 0)
                pState->iClosed = 1;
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
            iResult = SocketRecvfrom(pState->pSock, reinterpret_cast<char*>(pSecure->RecvData + pSecure->iRecvProg),
                                     pSecure->iRecvSize - pSecure->iRecvProg, 0, 0, 0);
            if (iResult > 0)
            {
                pSecure->iRecvProg += iResult;
                iXfer = 1;
                if (pSecure->iRecvProg == pSecure->iRecvSize)
                    RecvPacket(pState);
            }
            if (iResult < 0)
                pState->iClosed = 1;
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
                if ((pData = RecvHandshake(pState, 2)) != 0)
                    pState->iState = RecvServerHello(pState, pData);
                else if ((pData = RecvHandshake(pState, 11)) != 0)
                    pState->iState = RecvServerCert(pState, pData);
                else if ((pData = RecvHandshake(pState, 12)) != 0)
                    pState->iState = _ProtoSSLUpdateRecvServerKey(pState, pData);
                else if ((pData = RecvHandshake(pState, 13)) != 0)
                {
                    pState->iState = 4100;
                    NetPrintfCode("protossl: server wants our cert\n");
                }
                else if ((pData = RecvHandshake(pState, 14)) != 0)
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
                if ((pData = RecvHandshake(pState, 20)) != 0)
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

CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, iKeyModSize) == 1992), "ARTIST certificate modulus size");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, KeyModData) == 1996), "ARTIST certificate modulus");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, iKeyExpSize) == 2128), "ARTIST certificate exponent size");
CGS_STATIC_ASSERT((offsetof(SecureStateT, Cert) + offsetof(X509CertificateT, KeyExpData) == 2132), "ARTIST certificate exponent");

// ARTIST 82B37318: RSA-encrypt the real pre-master secret and derive SSLv3 keys.
extern "C" s32 ProtoSSLUpdateSendClientKey(ProtoSSLRefT* state)
{
    SecureStateT* const secure = state->pSecure;
    ProtoSSLGenerateRandom(secure->PreMasterKey, 48, &secure->ReadArc4);
    secure->PreMasterKey[0] = 3;
    secure->PreMasterKey[1] = 0;
    CryptRSAT rsa;
    CryptRSAInit(&rsa, secure->Cert.KeyModData, secure->Cert.iKeyModSize,
        secure->Cert.KeyExpData, secure->Cert.iKeyExpSize);
    CryptRSAInitMaster(&rsa, secure->PreMasterKey, 48);
    CryptRSAEncrypt(&rsa);
    u8 digest[20];
    u8 pad[8];
    for (s32 i = 1; i <= 3; ++i)
    {
        CryptMD5T md5;
        CryptSha1T sha;
        CryptMD5Init(&md5);
        CryptMD5Update(&md5, secure->PreMasterKey, 48);
        CryptSha1Init(&sha);
        std::memset(pad, 'A' + i - 1, i);
        CryptSha1Update(&sha, pad, i);
        CryptSha1Update(&sha, secure->PreMasterKey, 48);
        CryptSha1Update(&sha, secure->ClientRandom, 32);
        CryptSha1Update(&sha, secure->ServerRandom, 32);
        CryptSha1Final(&sha, digest, 20);
        CryptMD5Update(&md5, digest, 20);
        CryptMD5Final(&md5, secure->MasterKey + (i - 1) * 16, 16);
    }
    std::memset(secure->PreMasterKey, 0, 48);
    for (s32 i = 1; i <= 8; ++i)
    {
        CryptMD5T md5;
        CryptSha1T sha;
        CryptMD5Init(&md5);
        CryptMD5Update(&md5, secure->MasterKey, 48);
        CryptSha1Init(&sha);
        std::memset(pad, 'A' + i - 1, i);
        CryptSha1Update(&sha, pad, i);
        CryptSha1Update(&sha, secure->MasterKey, 48);
        CryptSha1Update(&sha, secure->ServerRandom, 32);
        CryptSha1Update(&sha, secure->ClientRandom, 32);
        CryptSha1Final(&sha, digest, 20);
        CryptMD5Update(&md5, digest, 20);
        CryptMD5Final(&md5, secure->KeyBlock + (i - 1) * 16, 16);
    }
    secure->pClientMAC = secure->KeyBlock;
    secure->pServerMAC = secure->pClientMAC + secure->pCipher->uMac;
    secure->pClientKey = secure->pServerMAC + secure->pCipher->uMac;
    secure->pServerKey = secure->pClientKey + 16;
    const s32 length = secure->Cert.iKeyModSize;
    const u8 header[4] = { 16, 0, static_cast<u8>(length >> 8), static_cast<u8>(length) };
    SendPacket(state, 22, header, 4, rsa.EncryptBlock, length);
    return 23;
}

// ARTIST 82B35FA0: parse an ASN.1 tag and short/long-form length.
static const u8* ParseHeader(const u8* data, const u8* end, s32* type, s32* size)
{
    if (size) *size = 0;
    if (type) *type = 0;
    if (!data || data == end) return 0;
    if (type) *type = *data;
    ++data;
    if (data == end) return 0;
    u32 length = *data++;
    if (length > 0x7f)
    {
        s32 count = length & 0x7f;
        length = 0;
        while (count > 0)
        {
            if (data == end) return 0;
            length = (length << 8) | *data++;
            --count;
        }
    }
    if (size) *size = static_cast<s32>(length);
    return data;
}

// ARTIST 82146F20 / 82B36040: native ASN.1 OID prefixes.
struct ProtoSSLOidT { s32 type, size; u8 bytes[16]; };
static const ProtoSSLOidT kProtoSSLOids[] = {
    {1,3,{0x55,0x04,0x06}}, {3,3,{0x55,0x04,0x07}},
    {2,3,{0x55,0x04,0x08}}, {4,3,{0x55,0x04,0x0a}},
    {5,3,{0x55,0x04,0x0b}}, {6,3,{0x55,0x04,0x03}},
    {7,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01}},
    {8,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x04}},
    {9,9,{0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x05}},
    {0,0,{0}}
};
static s32 ParseObject(const u8* data, s32 length)
{
    for (const ProtoSSLOidT* oid = kProtoSSLOids; oid->type; ++oid)
        if (length >= oid->size && std::memcmp(data, oid->bytes, oid->size) == 0)
            return oid->type;
    return 0;
}
static void ParseString(const u8* data, s32 length, char* output)
{
    s32 remaining = 32;
    while (length > 0 && remaining > 1)
    {
        *output++ = static_cast<char>(*data++);
        --length;
        --remaining;
    }
    if (remaining > 0) *output = 0;
}
static void ParseName(const u8* data, const u8* end, X509NameT* output)
{
    s32 type = 0, length = 0, oid = 0;
    while ((data = ParseHeader(data, end, &type, &length)) != 0)
    {
        if (type == 48 || type == 49)
            continue;
        if (type == 6)
            oid = ParseObject(data, length);
        if ((type == 19 || type == 20) && oid >= 1 && oid <= 6)
        {
            char* const fields[] = { output->strCountry, output->strState, output->strCity,
                output->strOrg, output->strUnit, output->strCommon };
            ParseString(data, length, fields[oid - 1]);
        }
        data += length;
    }
}

#include "protossl_cert_data.inc"
struct ProtoSSLCATrustT
{
    const char *country, *state, *city, *org, *unit, *common;
    const u8* modulus;
    u32 modulusSize;
    u8 exponent[4];
};
static const ProtoSSLCATrustT kProtoSSLTrust[] = {
    { "US", "California", "Redwood City", "Electronic Arts, Inc.", "Online Technology Group", "OTG3 Certificate Authority", kCAModulus0, 128, {0,0,0,3} },
    { "US", "", "", "RSA Data Security, Inc.", "Secure Server Certification Authority", "", kCAModulus1, 125, {0,1,0,1} },
    { "US", "", "", "Equifax", "Equifax Secure Certificate Auth", "", kCAModulus2, 128, {0,1,0,1} },
    { 0, 0, 0, 0, 0, 0, 0, 0, {0,0,0,0} }
};

// ARTIST 82B360D8: native X509 parser, issuer selection and RSA signature check.
extern "C" s32 ProtoSSLParseCertificate(ProtoSSLRefT* state, X509CertificateT* cert,
                                        const u8* input, s32 inputLength)
{
    const u8* const end = input + inputLength;
    s32 type, length;
    std::memset(cert, 0, sizeof(*cert));
    const u8* cursor = ParseHeader(input, end, &type, &length);
    if (!cursor || type != 48) return -1;
    const u8* const hashable = cursor;
    cursor = ParseHeader(cursor, end, &type, &length);
    if (!cursor || type != 48) return -2;
    const s32 hashableLength = length + 4;
    const u8* const tbsEnd = cursor + length;
    if (*cursor != 2)
    {
        cursor = ParseHeader(cursor, end, 0, &length);
        if (!cursor) return -3;
        cursor += length;
    }
    cursor = ParseHeader(cursor, tbsEnd, &type, &length);
    if (!cursor || length < 0 || length > 32) return -4;
    cert->iSerialSize = length;
    std::memcpy(cert->SerialData, cursor, length);
    cursor = ParseHeader(cursor + length, tbsEnd, &type, &length);
    if (!cursor || type != 48) return -5;
    const u8* const signatureAlgorithmEnd = cursor + length;
    cursor = ParseHeader(cursor, tbsEnd, &type, &length);
    if (!cursor || type != 6) return -6;
    cert->iSigType = ParseObject(cursor, length);
    if (!cert->iSigType)
    {
        NetPrintfCode("protossl: unsupported signature algorithm\n");
        return -7;
    }
    cursor = ParseHeader(signatureAlgorithmEnd, tbsEnd, &type, &length);
    if (!cursor || type != 48) return -8;
    const u8* const issuerEnd = cursor + length;
    ParseName(cursor, issuerEnd, &cert->Issuer);
    cursor = ParseHeader(issuerEnd, end, &type, &length);
    if (!cursor || type != 48) return -9;
    cursor = ParseHeader(cursor, end, &type, &length);
    if (!cursor || type != 23) return -10;
    ParseString(cursor, length, cert->strGoodFrom);
    cursor = ParseHeader(cursor + length, end, &type, &length);
    if (!cursor || type != 23) return -11;
    ParseString(cursor, length, cert->strGoodTill);
    cursor = ParseHeader(cursor + length, end, &type, &length);
    if (!cursor || type != 48) return -12;
    const u8* const subjectEnd = cursor + length;
    ParseName(cursor, subjectEnd, &cert->Subject);
    cursor = ParseHeader(subjectEnd, end, &type, &length);
    if (!cursor || type != 48) return -13;
    cursor = ParseHeader(cursor, end, &type, &length);
    if (!cursor || type != 48) return -14;
    const u8* const keyAlgorithmEnd = cursor + length;
    cursor = ParseHeader(cursor, keyAlgorithmEnd, &type, &length);
    if (!cursor || type != 6) return -15;
    cert->iKeyType = ParseObject(cursor, length);
    cursor = ParseHeader(keyAlgorithmEnd, end, &type, &length);
    if (!cursor || type != 3 || length < 1 || length > 256) return -16;
    cert->iKeySize = length - 1;
    std::memcpy(cert->KeyData, cursor + 1, cert->iKeySize);
    cursor = ParseHeader(tbsEnd, signatureAlgorithmEnd, &type, &length);
    if (!cursor || type != 48) return -18;
    const u8* const outerAlgorithmEnd = cursor + length;
    cursor = ParseHeader(cursor, outerAlgorithmEnd, &type, &length);
    if (!cursor || type != 6) return -19;
    cert->iSigType = ParseObject(cursor, length);
    cursor = ParseHeader(outerAlgorithmEnd, end, &type, &length);
    if (!cursor || type != 3 || length - 1 < 0 || length - 1 > 128) return -20;
    cert->iSigSize = length - 1;
    std::memcpy(cert->SigData, cursor + 1, cert->iSigSize);
    if (cert->iKeyType == 7)
    {
        const u8* const keyEnd = cert->KeyData + cert->iKeySize;
        cursor = ParseHeader(cert->KeyData, keyEnd, &type, &length);
        if (!cursor || type != 48) return -21;
        cursor = ParseHeader(cursor, keyEnd, &type, &length);
        if (!cursor || type != 2 || length < 4 || length > 129) return -22;
        const u8* const next = cursor + length;
        if (*cursor == 0) { ++cursor; --length; }
        cert->iKeyModSize = length;
        std::memcpy(cert->KeyModData, cursor, length);
        cursor = ParseHeader(next, keyEnd, &type, &length);
        if (!cursor || type != 2 || length < 1 || length > 129) return -23;
        if (*cursor == 0) { ++cursor; --length; }
        cert->iKeyExpSize = length;
        std::memcpy(cert->KeyExpData, cursor, length);
    }
    if (std::strcmp(state->strHost, cert->Subject.strCommon) != 0)
    {
        NetPrintfCode("protossl: subject mismatch %s != %s\n", state->strHost, cert->Subject.strCommon);
        return -24;
    }
    const ProtoSSLCATrustT* ca = kProtoSSLTrust;
    for (; ca->country; ++ca)
    {
        // ARTIST compares country, state, city, org and common; it skips unit.
        if (std::strcmp(ca->country, cert->Issuer.strCountry) == 0 &&
            std::strcmp(ca->state, cert->Issuer.strState) == 0 &&
            std::strcmp(ca->city, cert->Issuer.strCity) == 0 &&
            std::strcmp(ca->org, cert->Issuer.strOrg) == 0 &&
            std::strcmp(ca->common, cert->Issuer.strCommon) == 0)
            break;
    }
    if (!ca->country)
    {
        NetPrintfCode("protossl: -25\n");
        return -25;
    }
    if (ca->modulusSize != static_cast<u32>(cert->iSigSize))
    {
        NetPrintfCode("protossl: modulus size mismatch\n");
        return -26;
    }
    u8 expected[20], actual[20];
    s32 hashLength;
    if (cert->iSigType == 8)
    {
        CryptMD5T md5;
        CryptMD5Init(&md5);
        CryptMD5Update(&md5, hashable, hashableLength);
        CryptMD5Final(&md5, expected, 16);
        hashLength = 16;
    }
    else if (cert->iSigType == 9)
    {
        CryptSha1T sha;
        CryptSha1Init(&sha);
        CryptSha1Update(&sha, hashable, hashableLength);
        CryptSha1Final(&sha, expected, 20);
        hashLength = 20;
    }
    else
    {
        // ARTIST 82B36CB8: an unsupported outer OID yields a zero-length
        // comparison below. This can accept an unauthenticated certificate.
        NetPrintfCode("protossl: unknown signature algorithm, should never get here\n");
        hashLength = 0;
    }
    CryptRSAT rsa;
    CryptRSAInit(&rsa, ca->modulus, ca->modulusSize, ca->exponent, 4);
    CryptRSAInitSignature(&rsa, cert->SigData, cert->iSigSize);
    CryptRSAEncrypt(&rsa);
    std::memcpy(actual, rsa.EncryptBlock + (cert->iSigSize & ~1) - hashLength, hashLength);
    if (std::memcmp(expected, actual, hashLength) != 0)
    {
        NetPrintfCode("protossl: signature hash mismatch\n");
        return -27;
    }
    return 0;
}
