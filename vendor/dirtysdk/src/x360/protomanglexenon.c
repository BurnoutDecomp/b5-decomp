// DirtySDK 5.5.3 ProtoMangle, Xbox 360 (the "protomanglexenon:" file of its own log strings): sessions through XSession*.
// ARTIST 0x82B164B0..0x82B17F6C, one C file: its string block 0x82F7C028..0x82F7CCDC holds the texts of all these functions in
// source order. DWARF protomangle.c (the HTTP version of the PS3 build) gives the public signatures; the static helpers exist
// only here and their names are ours.

#include <xtl.h>
#include <stddef.h>
#include <string.h>

#include "types.hpp"
#include "dirtyaddr.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "netconn.h"
#include "protomangle.h"

typedef struct ProtoMangleRefT ProtoMangleRefT;

u32 NetTick(void);
void NetConnSleep(s32 iMilliSecs);
s32 NetConnQuery(const char* pDevice, NetConfigRecT* pList, s32 iSize);
u32 SocketHtonl(u32 uAddr);
const char* SocketInAddrGetText(u32 uAddr);
char* ds_strnzcpy(char* pDst, const char* pSrc, s32 iSize);
void NetPrintMemCode(const void* pMem, s32 iSize, const char* pTitle);
const char* DirtyErrGetName(u32 uError);
s32 Utf8DecodeToUCS2(u16* pOutStr, s32 iBufLen, const char* pInStr);
void ProtoMangleUpdate(ProtoMangleRefT* pRef);
s32 ProtoMangleControl(ProtoMangleRefT* pRef, s32 iControl, s32 iValue, s32 iValue2, const void* pValue);

struct ProtoMangleRefT
{
    XSESSION_INFO SessionInfo;                   // 000
    u8 pad03c[4];
    ULONGLONG uNonce;                            // 040
    XOVERLAPPED Overlapped;                      // 048
    HANDLE hSession;                             // 064
    HANDLE hNotify;                              // 068
    s32 iMemGroup;                               // 06c
    s32 eState;                                  // 070
    u32 uUnknown074;
    XUID xuidCreate;                             // 078
    XUID xuidPeer;                               // 080
    XUID xuidSelf;                               // 088
    XUID xuidSession;                            // 090
    u32 uUnknown098;
    s32 iPeerPort;                               // 09c
    u32 uUnknown0a0;
    s32 iGameMode;                          // 0a4
    u32 uSessionFlags;                           // 0a8
    u32 uSessionLiveFlags;                       // 0ac
    s32 iPublicSlots;                            // 0b0
    s32 iPrivateSlots;                           // 0b4
    s32 iTimeout;                                // 0b8
    s32 iArbitrationAttempts;                   // 0bc
    s32 iExpectedRegistrants;                   // 0c0
    u32 uNextArbitrationTick;                   // 0c4
    DWORD uArbitrationSize;                       // 0c8
    XSESSION_REGISTRATION_RESULTS* pArbitrationResults; // 0cc
    DWORD uSearchBufferSize;                       // 0d0
    XSESSION_SEARCHRESULT_HEADER* pSearchResults;// 0d4
    XSESSION_VIEW_PROPERTIES SkillView;         // 0d8
    u32 uPad0e4;
    XUSER_PROPERTY SkillProperties[2];          // 0e8
    char strSession[256];                        // 118
    WCHAR strInviteMessage[128];                 // 218
    char strPeerAddress[64];                     // 318
    u8 bAsyncPending;                            // 358
    u8 bDeletePending;                           // 359
    u8 bHosting;                                 // 35a
    u8 bArbitration;                             // 35b
    u8 bStarted;                                 // 35c
    u8 aUnknown35d[3];
};
CGS_STATIC_ASSERT((sizeof(ProtoMangleRefT) == 0x360), "ARTIST ProtoMangle size");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, uNonce) == 0x40), "ARTIST nonce");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, Overlapped) == 0x48), "ARTIST overlapped");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, hSession) == 0x64), "ARTIST session handle");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, eState) == 0x70), "ARTIST state");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, xuidCreate) == 0x78), "ARTIST XUID");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, iPeerPort) == 0x9c), "ARTIST peer port");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, uSessionFlags) == 0xa8), "ARTIST session flags");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, iArbitrationAttempts) == 0xbc), "ARTIST arbitration attempts");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, iExpectedRegistrants) == 0xc0), "ARTIST registrant target");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, uNextArbitrationTick) == 0xc4), "ARTIST retry tick");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, uArbitrationSize) == 0xc8), "ARTIST arbitration size");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, pArbitrationResults) == 0xcc), "ARTIST arbitration results");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, uSearchBufferSize) == 0xd0), "ARTIST search size");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, pSearchResults) == 0xd4), "ARTIST search results");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, SkillView) == 0xd8), "ARTIST skill view");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, SkillProperties) == 0xe8), "ARTIST skill properties");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, strSession) == 0x118), "ARTIST session string");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, strPeerAddress) == 0x318), "ARTIST peer address");
CGS_STATIC_ASSERT((offsetof(ProtoMangleRefT, bAsyncPending) == 0x358), "ARTIST async state bytes");
CGS_STATIC_ASSERT((sizeof(XUSER_PROPERTY) == 24), "ARTIST skill property stride");
CGS_STATIC_ASSERT((offsetof(XUSER_PROPERTY, value) + offsetof(XUSER_DATA, nData) == 16), "ARTIST skill value offset");
CGS_STATIC_ASSERT((sizeof(XUSER_CONTEXT) == 8), "ARTIST search context stride");
CGS_STATIC_ASSERT((sizeof(XSESSION_REGISTRANT) == 24), "ARTIST registrant stride");
CGS_STATIC_ASSERT((sizeof(XSESSION_SEARCHRESULT) == 92), "ARTIST search result stride");
CGS_STATIC_ASSERT((offsetof(XSESSION_SEARCHRESULT, info) + offsetof(XSESSION_INFO, hostAddress) + offsetof(XNADDR, abEnet) == 18), "ARTIST search Ethernet offset");
CGS_STATIC_ASSERT((offsetof(XINVITE_INFO, hostInfo) == 20), "ARTIST invite session offset");

// The asynchronous XSession calls keep pointers to these arguments (ARTIST 0x8324E920..0x8324E94B).
static DWORD _ProtoMangle_uLocalUser = 0;
static BOOL _ProtoMangle_bLocalPrivate = FALSE;
static XUID _ProtoMangle_LeaveUser = 0;
static XUSER_CONTEXT _ProtoMangle_aSearchContexts[2] = { { 0, 0 }, { 0, 0 } };
static XUID _ProtoMangle_InviteUser = 0;
static BOOL _ProtoMangle_bRemotePrivate = FALSE;

// ARTIST 0x82B164B0: seven bits per output byte, bit 7 set. Returns the next output position.
static u8* _ProtoMangleEncode7(u8* pOutput, s32 iOutputLen, const u8* pInput, s32 iInputLen, u32 bTerminate)
{
    s32 iCount = iInputLen;
    s32 iEncodeLen = ((8 * iInputLen + 6) / 7) + bTerminate;
    u32 uBits = 0;
    s32 iNumBits = 0;
    if (iOutputLen < iEncodeLen)
    {
        NetPrintfCode("protomanglexenon: not enough room to encode system link advert\n");
        return NULL;
    }
    while (iCount > 0)
    {
        uBits |= (u32)(*pInput++) << iNumBits;
        iNumBits += 8;
        iCount -= 1;
        while (iNumBits >= 7)
        {
            *pOutput++ = (u8)((uBits & 0x7f) | 0x80);
            uBits >>= 7;
            iNumBits -= 7;
        }
    }
    if (iNumBits > 0)
    {
        *pOutput++ = (u8)((uBits & 0x7f) | 0x80);
    }
    if (bTerminate)
    {
        *pOutput = 0;
    }
    return pOutput;
}

// ARTIST 0x82B16590: the inverse. Returns the next input position. No caller expands it, though the XDK does that with a
// static copy, so it has external linkage.
const u8* _ProtoMangleDecode7(u8* pOutput, s32 iOutputLen, const u8* pInput)
{
    u32 uBits = 0;
    s32 iNumBits = 0;
    while ((*pInput & 0x80) && (iOutputLen > 0))
    {
        uBits |= (u32)(*pInput++ & 0x7f) << iNumBits;
        iNumBits += 7;
        if (iNumBits >= 8)
        {
            *pOutput++ = (u8)uBits;
            uBits >>= 8;
            iNumBits -= 8;
            iOutputLen -= 1;
        }
    }
    return pInput;
}

// ARTIST 0x82B165F0; the public ProtoMangleEncodeSession (0x82B17540) only branches here.
static void _ProtoMangleEncodeSession(char* pBuffer, s32 iBufSize, const XSESSION_INFO* pSessionInfo)
{
    u8* pOutput = (u8*)pBuffer;
    u8* pEnd = pOutput + iBufSize;
    NetPrintMemCode(&pSessionInfo->hostAddress, sizeof(pSessionInfo->hostAddress), "hostAddress");
    NetPrintMemCode(&pSessionInfo->keyExchangeKey, sizeof(pSessionInfo->keyExchangeKey), "keyExchangeKey");
    NetPrintMemCode(&pSessionInfo->sessionID, sizeof(pSessionInfo->sessionID), "sessionID");
    *pOutput++ = '$';
    pOutput = _ProtoMangleEncode7(pOutput, pEnd - pOutput, (const u8*)&pSessionInfo->hostAddress, sizeof(pSessionInfo->hostAddress), 0);
    pOutput = _ProtoMangleEncode7(pOutput, pEnd - pOutput, (const u8*)&pSessionInfo->keyExchangeKey, sizeof(pSessionInfo->keyExchangeKey), 0);
    _ProtoMangleEncode7(pOutput, pEnd - pOutput, (const u8*)&pSessionInfo->sessionID, sizeof(pSessionInfo->sessionID), 1);
    NetPrintMemCode(pBuffer, strlen(pBuffer), "strSess");
}

// ARTIST 0x82B166D0; external linkage for the same reason.
void _ProtoMangleDecodeSession(XSESSION_INFO* pSessionInfo, const char* pSession)
{
    const u8* pInput = (const u8*)pSession + 1;
    pInput = _ProtoMangleDecode7((u8*)&pSessionInfo->hostAddress, sizeof(pSessionInfo->hostAddress), pInput);
    pInput = _ProtoMangleDecode7((u8*)&pSessionInfo->keyExchangeKey, sizeof(pSessionInfo->keyExchangeKey), pInput);
    _ProtoMangleDecode7((u8*)&pSessionInfo->sessionID, sizeof(pSessionInfo->sessionID), pInput);
    NetPrintMemCode(&pSessionInfo->hostAddress, sizeof(pSessionInfo->hostAddress), "hostAddress");
    NetPrintMemCode(&pSessionInfo->keyExchangeKey, sizeof(pSessionInfo->keyExchangeKey), "keyExchangeKey");
    NetPrintMemCode(&pSessionInfo->sessionID, sizeof(pSessionInfo->sessionID), "sessionID");
}

// ARTIST 0x82B16758. ERROR_IO_INCOMPLETE and ERROR_IO_PENDING both count as pending.
static void _ProtoMangleAsyncStart(ProtoMangleRefT* pRef, DWORD uResult, s32 iSuccess, s32 iPending, s32 iFailure, const char* pName)
{
    if (uResult == 0)
    {
        NetPrintfCode("protomanglexenon: %s successful\n", pName);
        pRef->eState = iSuccess;
    }
    else if (uResult == 997 || uResult == 996)
    {
        NetPrintfCode("protomanglexenon: %s pending\n", pName);
        pRef->eState = iPending;
    }
    else
    {
        NetPrintfCode("protomanglexenon: %s failed: %s\n", pName, DirtyErrGetName(uResult));
        pRef->eState = iFailure;
    }
    pRef->bAsyncPending = pRef->eState == iPending;
}

// ARTIST 0x82B16808.
static DWORD _ProtoMangleAsyncPoll(ProtoMangleRefT* pRef, s32 iSuccess, s32 iFailure, const char* pName)
{
    DWORD uResult;
    if (!XHasOverlappedIoCompleted(&pRef->Overlapped))
    {
        return ERROR_IO_PENDING;
    }
    if ((uResult = XGetOverlappedExtendedError(&pRef->Overlapped)) == 0)
    {
        NetPrintfCode("protomanglexenon: %s successful\n", pName);
        pRef->eState = iSuccess;
        pRef->bAsyncPending = 0;
    }
    else if ((uResult != ERROR_IO_PENDING) && (uResult != ERROR_IO_INCOMPLETE))
    {
        NetPrintfCode("protomanglexenon: %s overlapped execution failed: %s\n", pName, DirtyErrGetName(uResult));
        pRef->eState = iFailure;
        pRef->bAsyncPending = 0;
    }
    return uResult;
}

// ARTIST 0x82B168B0.
static s32 _ProtoMangleMigrate(ProtoMangleRefT* pRef, s32 bHost, const char* pSession)
{
    DWORD uResult;
    if (bHost)
    {
        s32 iUserIndex;
        if ((iUserIndex = NetConnQuery(NULL, (NetConfigRecT*)&pRef->xuidSelf, 0)) >= 0)
        {
            NetPrintfCode("protomanglexenon: migrating host - setting parameters to null\n");
            memset(&pRef->SessionInfo, 0, sizeof(pRef->SessionInfo));
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            uResult = XSessionMigrateHost(pRef->hSession, iUserIndex, &pRef->SessionInfo, &pRef->Overlapped);
            _ProtoMangleAsyncStart(pRef, uResult, 13, 12, 17, "XSessionMigrateHost()");
            NetPrintfCode("protomanglexenon: migrating host for session 0x%08x\n", pRef->hSession);
            pRef->bHosting = 1;
        }
        else
        {
            NetPrintfCode("protomanglexenon: unable to dereference user index for host migration - user not currently logged in?\n");
            pRef->eState = 17;
            return -1;
        }
    }
    else
    {
        ds_strnzcpy(pRef->strSession, pSession, sizeof(pRef->strSession));
        _ProtoMangleDecodeSession(&pRef->SessionInfo, pRef->strSession);
        uResult = XSessionMigrateHost(pRef->hSession, XUSER_INDEX_NONE, &pRef->SessionInfo, &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 11, 17, "XSessionMigrateHost()");
        pRef->bHosting = 0;
    }
    return 0;
}

// ARTIST 0x82B169E0.
static s32 _ProtoMangleCreateSession(ProtoMangleRefT* pRef, u32 bArbitration, const char* pSession)
{
    u32 uFlags;
    s32 iUserIndex;
    if (pRef->hSession != NULL)
    {
        NetPrintfCode("protomanglexenon: attempt to create session when session already exists\n");
        return -1;
    }
    uFlags = pRef->uSessionFlags;
    if (bArbitration)
    {
        uFlags |= XSESSION_CREATE_USES_ARBITRATION;
        pRef->bArbitration = 1;
    }
    else
    {
        pRef->bArbitration = 0;
    }
    if (pRef->xuidCreate == pRef->xuidSelf)
    {
        uFlags |= XSESSION_CREATE_HOST;
        pRef->bHosting = 1;
    }
    else
    {
        ds_strnzcpy(pRef->strSession, pSession, sizeof(pRef->strSession));
        _ProtoMangleDecodeSession(&pRef->SessionInfo, pRef->strSession);
        pRef->bHosting = 0;
    }
    if ((iUserIndex = NetConnQuery(NULL, (NetConfigRecT*)&pRef->xuidSelf, 0)) >= 0)
    {
        DWORD uResult;
        XUserSetContext(iUserIndex, X_CONTEXT_GAME_TYPE, bArbitration == 0);
        XUserSetContext(iUserIndex, X_CONTEXT_GAME_MODE, pRef->iGameMode);
        memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
        uResult = XSessionCreate(uFlags, iUserIndex, pRef->iPublicSlots, pRef->iPrivateSlots, &pRef->uNonce, &pRef->SessionInfo,
                                 &pRef->Overlapped, &pRef->hSession);
        _ProtoMangleAsyncStart(pRef, uResult, 3, 1, 17, "XSessionCreate()");
        pRef->uSessionLiveFlags = uFlags;
    }
    else
    {
        NetPrintfCode("protomanglexenon: unable to dereference user index for session creation - user not currently logged in?\n");
        pRef->eState = 17;
    }
    return (pRef->eState == 17) ? -1 : 0;
}

// ARTIST 0x82B16B60.
static s32 _ProtoMangleSearch(ProtoMangleRefT* pRef, s32 iMaxResults, s32 iProcedure)
{

    s32 iUserIndex;
    if ((iUserIndex = NetConnQuery(NULL, (NetConfigRecT*)&pRef->xuidSelf, 0)) >= 0)
    {
        DWORD uBufferSize;
        DWORD uResult = XSessionSearch(iProcedure, iUserIndex, iMaxResults, 0, 0, NULL, NULL, &uBufferSize, NULL, NULL);
        if ((uResult != ERROR_INSUFFICIENT_BUFFER) || (uBufferSize == 0))
        {
            NetPrintfCode("protomanglexenon: XSessionSearch() failed: %s\n", DirtyErrGetName(uResult));
            pRef->eState = 17;
            return -1;
        }
        if (uBufferSize != pRef->uSearchBufferSize)
        {
            if (pRef->pSearchResults != NULL)
            {
                NetPrintfCode("protomanglexenon: freeing old search buffer (size=%d)\n", pRef->uSearchBufferSize);
                DirtyMemFree(pRef->pSearchResults, 'pmgl', pRef->iMemGroup);
            }
            NetPrintfCode("protomanglexenon: allocating new search buffer (size=%d)\n", uBufferSize);
            pRef->pSearchResults = (XSESSION_SEARCHRESULT_HEADER*)DirtyMemAlloc(uBufferSize, 'pmgl', pRef->iMemGroup);
            pRef->uSearchBufferSize = uBufferSize;
        }
        memset(pRef->pSearchResults, 0, pRef->uSearchBufferSize);
        _ProtoMangle_aSearchContexts[0].dwContextId = X_CONTEXT_GAME_TYPE;
        _ProtoMangle_aSearchContexts[0].dwValue = pRef->bArbitration == 0;
        _ProtoMangle_aSearchContexts[1].dwContextId = X_CONTEXT_GAME_MODE;
        _ProtoMangle_aSearchContexts[1].dwValue = pRef->iGameMode;
        uResult = XSessionSearch(iProcedure, iUserIndex, iMaxResults, 0, 2, NULL, _ProtoMangle_aSearchContexts, &pRef->uSearchBufferSize,
                                 pRef->pSearchResults, &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 2, 17, "XSessionSearch()");
    }
    else
    {
        NetPrintfCode("protomanglexenon: unable to dereference user index for session search - user not currently logged in?\n");
        pRef->eState = 17;
    }
    return (pRef->eState == 17) ? -1 : 0;
}

// ARTIST 0x82B16D38. The host may try again while clients are missing.
static void _ProtoMangleUpdateArbitration(ProtoMangleRefT* pRef)
{
    DWORD uResult;
    if (pRef->bAsyncPending == 0)
    {
        if ((pRef->iArbitrationAttempts > 0) && (NetTick() >= pRef->uNextArbitrationTick))
        {
            DWORD uBufferSize = 0;
            uResult = XSessionArbitrationRegister(pRef->hSession, 0, pRef->uNonce, &uBufferSize, NULL, NULL);
            if (uResult != ERROR_INSUFFICIENT_BUFFER)
            {
                NetPrintfCode("protomanglexenon: XSessionArbitrationRegister() failed (err=%s)\n", DirtyErrGetName(uResult));
                pRef->eState = 17;
            }
            if (uBufferSize != pRef->uArbitrationSize)
            {
                if (pRef->pArbitrationResults != NULL)
                {
                    NetPrintfCode("protomanglexenon: freeing old arbitration buffer (size=%d)\n", pRef->uArbitrationSize);
                    DirtyMemFree(pRef->pArbitrationResults, 'pmgl', pRef->iMemGroup);
                }
                NetPrintfCode("protomanglexenon: allocating new arbitration buffer (size=%d)\n", uBufferSize);
                pRef->pArbitrationResults = (XSESSION_REGISTRATION_RESULTS*)DirtyMemAlloc(uBufferSize, 'pmgl', pRef->iMemGroup);
                pRef->uArbitrationSize = uBufferSize;
            }
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            uResult = XSessionArbitrationRegister(pRef->hSession, 0, pRef->uNonce, &pRef->uArbitrationSize,
                                                  pRef->pArbitrationResults, &pRef->Overlapped);
            NetPrintfCode("protomanglexenon: XSessionArbitrationRegister()=%s\n", DirtyErrGetName(uResult));
            _ProtoMangleAsyncStart(pRef, uResult, 0, 8, 17, "XSessionArbitrationRegister()");
            pRef->iArbitrationAttempts -= 1;
        }
    }
    else if (pRef->bAsyncPending == 1)
    {
        _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionArbitrationRegister()");
    }
    if (pRef->eState == 0)
    {
        s32 iClient;
        s32 iUser;
        DirtyAddrT Addr;
        NetPrintfCode("protomanglexenon: wNumRegistrants==%d\n", pRef->pArbitrationResults->wNumRegistrants);
        for (iClient = 0; iClient < (s32)pRef->pArbitrationResults->wNumRegistrants; ++iClient)
        {
            XSESSION_REGISTRANT* pRegistrant = &pRef->pArbitrationResults->rgRegistrants[iClient];
            DirtyAddrFromHostAddr(&Addr, &pRegistrant->qwMachineID);
            NetPrintfCode("protomanglexenon: client %d: nusers=%d, trust=%d, machineid=%s\n", iClient, pRegistrant->bNumUsers,
                          pRegistrant->bTrustworthiness, Addr.strMachineAddr);
            for (iUser = 0; iUser < (s32)pRegistrant->bNumUsers; ++iUser)
            {
                DirtyAddrFromHostAddr(&Addr, &pRegistrant->rgUsers[iUser]);
                NetPrintfCode("protomanglexenon: user %d) %s\n", iUser, Addr.strMachineAddr);
            }
        }
        if (pRef->bHosting && (pRef->pArbitrationResults->wNumRegistrants < (DWORD)pRef->iExpectedRegistrants) && (pRef->iArbitrationAttempts > 0))
        {
            pRef->eState = 8;
            pRef->uNextArbitrationTick = NetTick() + 1000;
            NetPrintfCode("protomanglexenon: host attempting another arbitration\n");
        }
        if (pRef->eState == 0)
        {
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            uResult = XSessionStart(pRef->hSession, 0, &pRef->Overlapped);
            _ProtoMangleAsyncStart(pRef, uResult, 0, 9, 17, "XSessionStart()");
        }
    }
}

// ARTIST 0x82B17548; the wait is also expanded in ProtoMangleDestroy (0x82B1760C..0x82B1768C). Zero selects the module's timeout.
static void _ProtoMangleWaitAsync(ProtoMangleRefT* pRef, u32 uTimeout)
{
    if ((pRef->eState != 0) && (pRef->eState != 17))
    {
        u32 uDeadline;
        if (uTimeout == 0)
        {
            uTimeout = pRef->iTimeout;
        }
        NetPrintfCode("protomanglexenon: blocking on async op %d for up to %dms\n", pRef->eState, uTimeout);
        uDeadline = NetTick() + uTimeout;
        while ((pRef->eState != 0) && (pRef->eState != 17) && ((s32)(uDeadline - NetTick()) > 0))
        {
            ProtoMangleUpdate(pRef);
            NetConnSleep(1);
        }
        NetPrintfCode("protomanglexenon: blocked %d mSec\n", NetTick() + uTimeout - uDeadline);
    }
}

ProtoMangleRefT* ProtoMangleCreate(const char* pCreate, s32 iPort, const char* pSelf, const char* pLKey)
{
    const s32 group = DirtyMemGroupQuery();
    ProtoMangleRefT* pRef = (ProtoMangleRefT*)(DirtyMemAlloc(sizeof(*pRef), 'pmgl', group));
    if (!pRef) return 0;
    memset(pRef, 0, sizeof(*pRef));
    pRef->iMemGroup = group;
    if (pCreate) DirtyAddrToHostAddr(&pRef->xuidCreate, 8, (const DirtyAddrT*)(pCreate));
    if (pSelf) DirtyAddrToHostAddr(&pRef->xuidSelf, 8, (const DirtyAddrT*)(pSelf));
    pRef->uSessionFlags = 1070;
    pRef->iPublicSlots = 2;
    pRef->iPrivateSlots = 0;
    pRef->iTimeout = 30000;
    pRef->hNotify = XNotifyCreateListener(2);
    if (!pRef->hNotify) NetPrintfCode("protomanglexenon: unable to create live event listener\n");
    return pRef;
}

void ProtoMangleDestroy(ProtoMangleRefT* pRef)
{
    NetPrintfCode("protomanglexenon: shutting down\n");
    _ProtoMangleWaitAsync(pRef, 5000);
    if (pRef->hNotify) CloseHandle(pRef->hNotify);
    if (pRef->pArbitrationResults) DirtyMemFree(pRef->pArbitrationResults, 'pmgl', pRef->iMemGroup);
    if (pRef->pSearchResults) DirtyMemFree(pRef->pSearchResults, 'pmgl', pRef->iMemGroup);
    if (pRef->hSession) XSessionDelete(pRef->hSession, 0);
    DirtyMemFree(pRef, 'pmgl', pRef->iMemGroup);
}

void ProtoMangleConnect(ProtoMangleRefT* pRef, s32 port, const char* peer)
{
    ProtoMangleControl(pRef, 'conn', port, 0, peer);
}

void ProtoMangleUpdate(ProtoMangleRefT* pRef)
{

    if (pRef->eState == 1) _ProtoMangleAsyncPoll(pRef, 3, 17, "XSessionCreate()");
    if (pRef->eState == 11 || pRef->eState == 12)
        _ProtoMangleAsyncPoll(pRef, pRef->eState == 11 ? 0 : 13, 17, "XSessionMigrateHost()");
    if (pRef->eState == 3)
    {

        if (pRef->bHosting)
        {
            _ProtoMangleEncodeSession(pRef->strSession, 256, &pRef->SessionInfo);
            NetPrintfCode("protomanglexenon: session=%s (len=%d)\n", pRef->strSession, strlen(pRef->strSession));
        }
        // the index is unsigned, so the test is always true and only its literal is left (ARTIST 82F7C7B8)
        if ((_ProtoMangle_uLocalUser = NetConnQuery(NULL, (NetConfigRecT*)&pRef->xuidSelf, 0)) >= 0)
        {
            DWORD result;
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            _ProtoMangle_bLocalPrivate = pRef->iPrivateSlots != 0;
            result = XSessionJoinLocal(pRef->hSession, 1, &_ProtoMangle_uLocalUser, &_ProtoMangle_bLocalPrivate, &pRef->Overlapped);
            _ProtoMangleAsyncStart(pRef, result, 0, 5, 17, "XSessionJoinLocal()");
        }
        else
        {
            NetPrintfCode("protomanglexenon: unable to dereference user index for local join - user not currently logged in?\n");
        }
    }
    if (pRef->eState == 13)
    {
        if (pRef->bHosting)
        {
            _ProtoMangleEncodeSession(pRef->strSession, 256, &pRef->SessionInfo);
            NetPrintfCode("protomanglexenon: session=%s (len=%d)\n", pRef->strSession, strlen(pRef->strSession));
        }
        pRef->eState = 0;
    }
    if (pRef->eState == 4) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionModify()");
    if (pRef->eState == 2) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionSearch()");
    if (pRef->eState == 5) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionJoin()");
    if (pRef->eState == 7) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionInvite()");
    if (pRef->eState == 6) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionLeaveRemote()");
    if (pRef->eState == 10) _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionWriteStats()");
    if (pRef->eState == 8) _ProtoMangleUpdateArbitration(pRef);
    if (pRef->eState == 9 && _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionStart()") == 0) pRef->bStarted = 1;
    if (pRef->eState == 14 && _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionEnd()") != 997)
    {
        pRef->bStarted = 0;
        if (pRef->bDeletePending == 1)
        {
            ProtoMangleControl(pRef, 'dele', 0, 0, 0);
            pRef->bDeletePending = 0;
        }
    }
    if (pRef->eState == 15 && _ProtoMangleAsyncPoll(pRef, 0, 17, "XSessionDelete()") != 997)
    {
        pRef->bStarted = 0;
        pRef->hSession = 0;
    }
}

s32 ProtoMangleComplete(ProtoMangleRefT* pRef, s32* address, s32* port)
{
    if (pRef->eState == 0)
    {
        const char* pEncoded = strchr(pRef->strPeerAddress, '^');
        if (pEncoded)
        {
            XNADDR peer;
            IN_ADDR secure;
            s32 result;
            _ProtoMangleDecode7(&peer, 36, (const u8*)(pEncoded + 1));
            NetPrintfCode("protomanglexenon: XnAddr.ina=%s\n", SocketInAddrGetText(peer.ina.s_addr));
            NetPrintfCode("protomanglexenon: XnAddr.inaOnline=%s\n", SocketInAddrGetText(peer.inaOnline.s_addr));
            NetPrintfCode("protomanglexenon: XnAddr.wPortOnline=%d\n", peer.wPortOnline);
            result = XNetXnAddrToInAddr(&peer, &pRef->SessionInfo.sessionID, &secure);
            if (result)
            {
                NetPrintfCode("protomanglexenon: XNetXnAddrToInAddr() = 0x%08x\n", result);
                return -1;
            }
            NetPrintfCode("protomanglexenon: secure addr=%s\n", SocketInAddrGetText(secure.s_addr));
            *address = (s32)(SocketHtonl(secure.s_addr));
            if (port) *port = pRef->iPeerPort;
            return 1;
        }
        NetPrintfCode("protomanglexenon: no xnaddr specified with peer address - cannot connect\n");
    }
    else if (pRef->eState == 5)
        return 0;
    return -1;
}

s32 ProtoMangleControl(ProtoMangleRefT* pRef, s32 iControl, s32 iValue, s32 iValue2, const void* pValue)
{

    const DirtyAddrT* pAddr = (const DirtyAddrT*)(pValue);
    DWORD uResult;
    // ARTIST 82B17718..82B17874 tests the selectors one after the other, without a jump tree
    if (iControl == 'host')
    {
        DirtyAddrToHostAddr(&pRef->xuidCreate, sizeof(pRef->xuidCreate), pAddr);
        return 0;
    }
    if (iControl == 'itxt')
    {
        Utf8DecodeToUCS2((u16*)(pRef->strInviteMessage), 256, (const char*)(pValue));
        return 0;
    }
    if (iControl == 'mode')
    {
        pRef->iGameMode = iValue;
        return 0;
    }
    if (iControl == 'nonc')
    {
        _ProtoMangleDecode7(&pRef->uNonce, sizeof(pRef->uNonce), (const u8*)(pValue));
        NetPrintMemCode(&pRef->uNonce, sizeof(pRef->uNonce), "sessionNonce");
        return 0;
    }
    if (iControl == 'self')
    {
        DirtyAddrToHostAddr(&pRef->xuidSelf, sizeof(pRef->xuidSelf), pAddr);
        return 0;
    }
    if (iControl == 'sflg' && pRef->hSession == 0) // sflg, before the session exists
    {
        NetPrintfCode("protomanglexenon: setting session flags to 0x%08x\n", iValue);
        pRef->uSessionFlags = iValue;
        return 0;
    }
    if (iControl == 'slot')
    {
        NetPrintfCode("protomanglexenon: setting slot count (pub=%d, prv=%d)\n", iValue, iValue2);
        pRef->iPublicSlots = iValue;
        pRef->iPrivateSlots = iValue2;
        return 0;
    }
    if (iControl == 'suid')
    {
        DirtyAddrToHostAddr(&pRef->xuidSession, sizeof(pRef->xuidSession), pAddr);
        return 0;
    }
    if (iControl == 'time')
    {
        pRef->iTimeout = iValue;
        return 0;
    }

    // everything below is asynchronous: let the operation in progress end first
    _ProtoMangleWaitAsync(pRef, 0);
    if (iControl == 'sess')
        return _ProtoMangleCreateSession(pRef, iValue, (const char*)(pValue));
    if (iControl == 'srch')
        return _ProtoMangleSearch(pRef, iValue, iValue2);
    if (pRef->hSession == 0)
    {
        NetPrintfCode("protomanglexenon: can't initiate async op without a session\n");
        return -1;
    }
    if (iControl == 'conn')
    {
        // hSession was tested above, so the compiler drops this test; the literal of the other arm is at ARTIST 82F7CB14
        if (pRef->hSession != 0)
        {
            ds_strnzcpy(pRef->strPeerAddress, (const char*)(pValue), 64);
            DirtyAddrToHostAddr(&pRef->xuidPeer, 8, pAddr);
            pRef->iPeerPort = iValue;
            NetPrintfCode("protomanglexenon: adding remote player %s\n", (const char*)(pValue));
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            _ProtoMangle_bRemotePrivate = pRef->iPrivateSlots != 0;
            uResult = XSessionJoinRemote(pRef->hSession, 1, &pRef->xuidPeer, &_ProtoMangle_bRemotePrivate, &pRef->Overlapped);
            _ProtoMangleAsyncStart(pRef, uResult, 0, 5, 17, "XSessionJoinRemote()");
        }
        else
        {
            NetPrintfCode("protomanglexenon: cannot connect with no session\n");
        }
        return 0;
    }
    if (iControl == 'dele')
    {
        if (pRef->bStarted == 1)
        {
            ProtoMangleControl(pRef, 'stop', 0, 0, 0);
            if (pRef->eState == 14) pRef->bDeletePending = 1;
            return 0;
        }
        memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
        uResult = XSessionDelete(pRef->hSession, &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 15, 17, "XSessionDelete()");
        return 0;
    }
    if (iControl == 'invt')
    {
        if (pRef->bHosting)
        {
            s32 iUserIndex;
            if ((iUserIndex = NetConnQuery(NULL, (NetConfigRecT*)&pRef->xuidSelf, 0)) >= 0)
            {
                DirtyAddrToHostAddr(&_ProtoMangle_InviteUser, sizeof(_ProtoMangle_InviteUser), pAddr);
                memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
                uResult = XInviteSend(iUserIndex, 1, &_ProtoMangle_InviteUser, pRef->strInviteMessage, &pRef->Overlapped);
                _ProtoMangleAsyncStart(pRef, uResult, 0, 7, 17, "XSessionInvite()");
            }
            else
            {
                NetPrintfCode("protomanglexenon: unable to dereference user index for invite - user not currently logged in?\n");
                pRef->eState = 17;
            }
            return 0;
        }
        // ARTIST 82B17ADC prints and goes on with the remaining tests, none of which matches
        NetPrintfCode("protomanglexenon: can't invite when not hosting\n");
    }
    if (iControl == 'migr')
    {
        _ProtoMangleMigrate(pRef, iValue, (const char*)(pValue));
        return 0;
    }
    if (iControl == 'remv') // remv: native path does not clear Overlapped here.
    {
        DirtyAddrToHostAddr(&_ProtoMangle_LeaveUser, 8, pAddr);
        uResult = XSessionLeaveRemote(pRef->hSession, 1, &_ProtoMangle_LeaveUser, &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 6, 17, "XSessionLeaveRemote()");
        return 0;
    }
    if (iControl == 'sflg') // sflg, modify an existing session
    {
        uResult = XSessionModify(pRef->hSession, (iValue & 0xf00) | (pRef->uSessionLiveFlags & ~0xf00u),
            pRef->iPublicSlots, pRef->iPrivateSlots, &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 4, 17, "XSessionModify()");
        return 0;
    }
    if (iControl == 'skil') // skil, build the exact XDK view/property records
    {
        pRef->SkillProperties[0].dwPropertyId = 0x1000800a;
        pRef->SkillProperties[0].value.type = 1;
        pRef->SkillProperties[0].value.nData = iValue2;
        pRef->SkillProperties[1].dwPropertyId = 0x1000800b;
        pRef->SkillProperties[1].value.type = 1;
        pRef->SkillProperties[1].value.nData = iValue;
        pRef->SkillView.dwNumProperties = 2;
        pRef->SkillView.dwViewId = 0xffff0000;
        pRef->SkillView.pProperties = pRef->SkillProperties;
        NetPrintfCode("protomanglexenon: skill leaderboard: user %d score %d\n", iValue, iValue2);
        iValue = 1;
        pValue = &pRef->SkillView;
        iControl = 'stat'; // continue with the common stat write
    }
    if (iControl == 'stat')
    {
        memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
        uResult = XSessionWriteStats(pRef->hSession, pRef->xuidSession, iValue,
            (const XSESSION_VIEW_PROPERTIES*)(pValue), &pRef->Overlapped);
        _ProtoMangleAsyncStart(pRef, uResult, 0, 10, 17, "XSessionWriteStats()");
        return 0;
    }
    if (iControl == 'strt')
    {
        if (pRef->bArbitration)
        {
            pRef->iExpectedRegistrants = iValue;
            pRef->iArbitrationAttempts = pRef->bHosting ? 5 : 1;
            pRef->uNextArbitrationTick = NetTick();
            pRef->eState = 8;
        }
        else
        {
            memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
            uResult = XSessionStart(pRef->hSession, 0, &pRef->Overlapped);
            _ProtoMangleAsyncStart(pRef, uResult, 0, 9, 17, "XSessionStart()");
        }
        return 0;
    }
    if (iControl == 'stop')
    {
        if (pRef->bStarted == 1)
        {
            if (NetConnStatus('onln', 0, 0, 0) == 1)
            {
                memset(&pRef->Overlapped, 0, sizeof(pRef->Overlapped));
                uResult = XSessionEnd(pRef->hSession, &pRef->Overlapped);
                _ProtoMangleAsyncStart(pRef, uResult, 14, 14, 17, "XSessionEnd()");
            }
            else
            {
                NetPrintfCode("protomangle: offline -- skipping XSessionEnd()\n");
                pRef->bStarted = 0;
            }
        }
        return 0;
    }
    return -1;
}

s32 ProtoMangleStatus(ProtoMangleRefT* pRef, s32 iSelect, void* pBuf, s32 iBufSize)
{
    if (iSelect == 'fail')
        return pRef->eState == 17;
    if (iSelect == 'idle')
        return pRef->eState == 0;
    if (iSelect == 'invt')
    {
        XINVITE_INFO Invite;
        s32 iUser;
        for (iUser = 0; iUser < 4; ++iUser)
        {
            if (NetConnStatus('invt', iUser, &Invite, sizeof(Invite)) > 0)
            {
                if (pBuf != 0)
                    _ProtoMangleEncodeSession((char*)(pBuf), iBufSize, &Invite.hostInfo);
                return 1;
            }
        }
        return 0;
    }
    // One answer for the block, behind the other selectors in ARTIST (0x82B17EC8..0x82B17F54). The local's name is ours.
    if ((iSelect == 'nonc') || (iSelect == 'sess'))
    {
        s32 iResult;
        if ((pRef->eState >= 1 && pRef->eState <= 5) || pRef->eState == 11 || pRef->eState == 12 || pRef->eState == 13)
        {
            iResult = 0;
        }
        else if ((pRef->eState != 17) && (pRef->strSession[0] == '$'))
        {
            if (iSelect == 'sess')
            {
                ds_strnzcpy((char*)pBuf, pRef->strSession, iBufSize);
            }
            else
            {
                NetPrintMemCode(&pRef->uNonce, sizeof(pRef->uNonce), "sessionNonce");
                _ProtoMangleEncode7((u8*)pBuf, iBufSize, (const u8*)&pRef->uNonce, sizeof(pRef->uNonce), 1);
            }
            iResult = 1;
        }
        else
        {
            iResult = -1;
        }
        return iResult;
    }
    if (iSelect == 'sflg')
        return pRef->uSessionFlags;
    if (iSelect == 'srch')
    {
        s32 iCount = -2;   // set in front of the state test, 0x82B17E3C
        u8* pAddr;
        if (pRef->eState == 2)
            return -1;
        // The output is walked through a pointer and a size of the block's own: ARTIST ranks the caller's pBuf (r28) and iBufSize (r29)
        // over pRef (r26), which they are not when the loop steps the parameters themselves. The names pAddr and iSize are ours
        pAddr = (u8*)pBuf;
        if (pRef->pSearchResults != NULL)
        {
            iCount = pRef->pSearchResults->dwSearchResults;
            if ((iCount > 0) && (pBuf != NULL))
            {
                s32 iSize = iBufSize;
                s32 iResult;
                for (iResult = 0; (iResult < iCount) && (iSize >= 6); ++iResult)
                {
                    memcpy(pAddr, pRef->pSearchResults->pResults[iResult].info.hostAddress.abEnet, 6);
                    pAddr += 6;
                    iSize -= 6;
                }
                iCount = iResult;
            }
        }
        return iCount;
    }
    return -1;
}

// ARTIST 0x82B17540.
void ProtoMangleEncodeSession(char* pBuffer, s32 iBufSize, const void* pSessionInfo)
{
    _ProtoMangleEncodeSession(pBuffer, iBufSize, (const XSESSION_INFO*)pSessionInfo);
}
