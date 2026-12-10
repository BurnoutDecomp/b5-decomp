// DirtySDK lobbyapi.c (DecFIGS core/source/lobby/lobbyapi.c). ARTIST compiled DirtySDK as C: its string
// literals sit in .data (0x82F7CE10 onward, the first one being the enqueue helper's overflow message),
// and compiled as C the unit's functions score 8-17 points higher than as C++ (LobbyApiStatus 69.7 ->
// 82.4, _LobbyApiDebug 54.6 -> 88.0, LobbyApiRequestCB 75.5 -> 95.5). Functions follow DWARF's source
// order where this unit has them: ARTIST's literal pool is laid out in source order, and a function's
// literal addresses hang off the first literal it reads. The Xenon layer (lobbyapixenon.cpp) is a
// separate unit: ARTIST keeps LobbyApiXenonSnoopRequest out of line here (0x82B1C054).
#include "lobbyapi_x360_internal.h"

#include "lobbyname.h"
#include "lobbytagfield.h"
#include "dirtylib.h"
#include "dirtymem.h"
#include "protofilter.h"
#include "platform.h"

#include <xtl.h>
#include <xonline.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void HasherEnumInit(HasherRef* pHash);
HasherRef* HasherCreate(s32 iInitial, s32 iHashLength);
void HasherDestroy(HasherRef* pHash);
s32 HashNumAdd(HasherRef* pHash, s32 iKey, void* pData);
void* HashNumFind(HasherRef* pHash, s32 iKey);
void* HashNumDel(HasherRef* pHash, s32 iKey);
s32 HashStrAdd(HasherRef* pHash, const char* pKey, void* pData);
s32 TagFieldGetFlags(const char* pData, s32 iDefault);
s32 TagFieldGetRaw(const char* pData, char* pBuffer, s32 iBufLen, const char* pDefault);
s32 TagFieldGetStructure(const char* pData, void* pBuffer, s32 iLength,
              const char* pPattern);
s32 TagFieldGetToken(const char* pData, s32 iDefault);
s32 NetConnQuery(const char* pName, const u8* pXuid);
u32 NetTick(void);
u32 CommUDPTick(void* pCommRef);
void* DirtyErrGetName(s32 iError);
s32 ProtoAriesStatus(ProtoAriesRefT* pProtoAries, s32 iSelect, void* pBuf, s32 iBufLen);
ProtoAriesRefT* ProtoAriesCreate(s32 iMaxBuffer);
void ProtoAriesDestroy(ProtoAriesRefT* pProtoAries);
s32 ProtoAriesSend(ProtoAriesRefT* pProtoAries, s32 iKind, s32 iCode,
                   const char* pBody, s32 iBodyLen);
s32 ProtoAriesConnect(ProtoAriesRefT* pProtoAries, const char* pServer, u32 uAddress, s32 iPort);
s32 ProtoAriesUnconnect(ProtoAriesRefT* pProtoAries);
void ProtoAriesSecure(ProtoAriesRefT* pProtoAries, s32 iSecure);
void ProtoAriesSetKey(ProtoAriesRefT* pProtoAries, const void* pKey, u32 uKeySize);
s32 ProtoAriesPeek(ProtoAriesRefT* pProtoAries, s32* pKind, s32* pCode, char** ppBody);
s32 ProtoAriesRecv(ProtoAriesRefT* pProtoAries, s32* pKind, s32* pCode,
                   char* pBody, s32 iBufSize);
char* ds_strnzcpy(char* pDst, const char* pSrc, s32 iSize);
s32 ds_stricmp(const char* pString1, const char* pString2);
s32 CryptSSC2StringEncrypt(char* pDst, s32 iLen, const char* pSrc,
                const u8* pKey, s32 iKeySize, s32 iIterations);
s32 LobbyApiXenonSnoopRequest(LobbyApiXenonRefT* pXenon, s32 iKind,
                   const char* pRequest, s32 iCallbackID);
s32 LobbyApiXenonSnoopResponse(LobbyApiXenonRefT* pXenon, s32 iKind,
                    s32 iCode, const char* pData);
LobbyApiXenonRefT* LobbyApiXenonCreate(LobbyApiRefT* pLobbyApi);
void LobbyApiXenonDestroy(LobbyApiXenonRefT* pXenon);
void LobbyApiXenonDisconnect(LobbyApiXenonRefT* pXenon);
s32 LobbyApiXenonUpdate(LobbyApiXenonRefT* pXenon);
void LobbyApiAriesRequest(LobbyApiRefT* pLobbyApi, s32 iKind,
               const char* pRequest, s32 iCallbackID);
void LobbyApiPrintfCode(LobbyApiRefT* pLobbyApi, const char* pFormat, ...);
void PingManagerUpdate(PingManagerRefT* pPingManager);
PingManagerRefT* PingManagerCreate(s32 iCapacity);
void PingManagerDestroy(PingManagerRefT* pPingManager);
s32 PingManagerPingServer(PingManagerRefT* pPingManager, u32 uAddress,
               void (*pCallback)(DirtyAddrT*, u32, void*), void* pUserData);
const char* SocketInAddrGetText(u32 uAddress);
static void _LobbyApiDebug(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iCode,
                                 const char* pData, const char* pDirection);
static void _LobbyApiPingServerCb(DirtyAddrT* pAddr, u32 uPing, void* pUserData);
static void _LobbyApiConnectCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                     void* pUserData);
static void _LobbyApiDisconnect(LobbyApiRefT* pLobbyApi, s32 iCode, const char* pData);
LobbyApiRefT* LobbyApiCreate2(const char* pTagField, void* pDebugRef,
                   void (*pDebugFnc)(void*, const char*),
                   u32 (*pDebugFilter)(void*, s32, s32, const char*), s32 iRefMemGroup);
void LobbyApiGlobalCallback(LobbyApiRefT* pLobbyApi, s32 iId, s32 iType,
                 s32 iKind, s32 iCode, const char* pData);

static void _LobbyApiDebugWrap(LobbyApiRefT* pLobbyApi, const char* pData, s32 iWrapCol)
{
    const char* pTemp;
    const char* pEnd;
    const char* pEqual;
    const char* pSpace;
    char strTemp[128];
    u32 bDone;
    s32 iLen;

    // ARTIST 0x82B1B0F8..0x82B1B104: the four bytes come from the literal, the rest from a 124-byte memset
    strcpy(strTemp, "   ");
    memset(&strTemp[4], 0, 124);
    bDone = 0;
    while (!bDone)
    {
        pTemp = pData;
        pEnd = pData + iWrapCol;
        pSpace = NULL;
        pEqual = NULL;
        while (pTemp < pEnd)
        {
            if ((*pTemp == ' ') || (*pTemp == '\t'))
            {
                pSpace = pTemp;
            }
            if (*pTemp == '=')
            {
                pEqual = pTemp;
            }
            if ((*pTemp == '\n') || (*pTemp == 0))
            {
                break;
            }
            ++pTemp;
        }
        if (pTemp == pEnd)
        {
            if (pSpace != NULL)
            {
                pTemp = pSpace;
            }
            else if (pEqual != NULL)
            {
                pTemp = pEqual;
            }
        }

        iLen = (s32)(pTemp - pData) + 1;
        strncpy(&strTemp[3], pData, iLen);
        if (*pTemp == 0)
        {
            strTemp[iLen + 2] = '\n';
            strTemp[iLen + 3] = 0;
            bDone = 1;
        }
        else if ((*pTemp != '\n') && (*pTemp != '\r'))
        {
            strTemp[iLen + 3] = '\n';
            strTemp[iLen + 4] = 0;
        }
        else
        {
            strTemp[iLen + 3] = 0;
        }
        LobbyApiPrintfCode(pLobbyApi, "%s", strTemp);
        pData += iLen;
    }
}

static void _LobbyApiDebug(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iCode,
                                 const char* pData, const char* pHeader)
{
    s32 iIdx;
    s32 bBinData;

    if ((pLobbyApi->debugflt != NULL) && (pLobbyApi->debugflt(pLobbyApi->debugref, iKind, iCode, pData) != 0))
    {
        return;
    }

    if (pData == NULL)
    {
        pData = "";
    }
    if (iCode == 0)
    {
        iCode = 0x2d2d2d2d;
    }
    if (iKind == -1)
    {
        iKind = 0x2a2a2a2a;
        if (iCode == -1)
        {
            iCode = 0x636f6e6e;
        }
        else if (iCode == (s32)0xfefefefe)
        {
            iCode = 0x64697363;
        }
        else
        {
            iCode = 0x2d2d2d2d;
        }
    }

    // ARTIST 0x82B1B2D0..0x82B1B304: the control-character test reads the byte unsigned, the
    // tab / newline / carriage-return tests read it as a signed char
    iIdx = 0;
    bBinData = 0;
    while (pData[iIdx] != 0)
    {
        if (((unsigned char)pData[iIdx] < ' ') && (pData[iIdx] != '\t') && (pData[iIdx] != '\n') && (pData[iIdx] != '\r'))
        {
            bBinData = 1;
        }
        ++iIdx;
    }

    LobbyApiPrintfCode(pLobbyApi, "%s: %c%c%c%c/%c%c%c%c (%d)\n", pHeader,
                       iKind >> 24, iKind >> 16, iKind >> 8, iKind,
                       iCode >> 24, iCode >> 16, iCode >> 8, iCode, iIdx);
    // ARTIST's pool holds "   [null data]" (0x82F7CDEC) before "   [binary data]" (0x82F7CDFC), and the
    // null arm is laid out first (0x82B1B354): the zero-length test comes first.
    if (iIdx == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "   [null data]\n");
    }
    else if (bBinData == 1)
    {
        LobbyApiPrintfCode(pLobbyApi, "   [binary data]\n");
    }
    else
    {
        _LobbyApiDebugWrap(pLobbyApi, pData, 80);
    }
}

// DecFIGS lobbyapi.c:320 (no locals). ARTIST expands it inside the enqueue helper.
static void _LobbyApiInitRequest(LobbyApiRefT* pLobbyApi, LobbyCBQueueRefT* pNewRef, s32 iKind,
                                 LobbyApiCallbackT* pCallback, void* pUserData)
{
    memset(pNewRef, 0, sizeof(*pNewRef));
    pNewRef->iKind = iKind;
    pNewRef->pCallback = pCallback;
    pNewRef->pUserData = pUserData;
    pNewRef->iTick = (s32)CommUDPTick(pLobbyApi->net);
}

// DecFIGS lobbyapi.c:349, local pNewRef (:350). ARTIST expands it in LobbyApiRequestCB, Suspend and
// Resume with the overflow arm first, falling through after `cmpwi r11,0x20 ; blt` (0x82B1BFA8), and
// its message is the first literal of the unit's pool (0x82F7CE10): the overflow test comes first.
static LobbyCBQueueRefT* _LobbyApiEnqueueRequestCallback(LobbyApiRefT* pLobbyApi, s32 iKind,
                                                         LobbyApiCallbackT* pCallback,
                                                         void* pUserCBData)
{
    LobbyCBQueueRefT* pNewRef;

    if (pLobbyApi->iQueueTail >= 32)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: request/response queue overflow\n");
        return NULL;
    }
    pNewRef = &pLobbyApi->CallbackQueue[pLobbyApi->iQueueTail];
    ++pLobbyApi->iQueueTail;
    _LobbyApiInitRequest(pLobbyApi, pNewRef, iKind, pCallback, pUserCBData);
    pNewRef->iId = pLobbyApi->iCallbackID;
    ++pLobbyApi->iCallbackID;
    if (pLobbyApi->iCallbackID >= 4096)
    {
        pLobbyApi->iCallbackID = 1;
    }
    pNewRef->iSeqn = -1;
    return pNewRef;
}

// DecFIGS lobbyapi.c:404 identifies this ARTIST 82B1A8D8 queue operation
// and its 32-bit status result, used by the queue-draining callers.
static s32 _LobbyApiDequeueRequestCallback(LobbyApiRefT* pLobbyApi,
                                           LobbyCBQueueRefT* pRequest, s32 iKind)
{
    memset(pRequest, 0, sizeof(*pRequest));

    if (pLobbyApi->iQueueTail != 0)
    {
        s32 iOldest = 0;
        s32 iIndex = 0;
        s32 iSmallestSequence = 0x7fffffff;
        for (; iIndex < pLobbyApi->iQueueTail; ++iIndex)
        {
            const LobbyCBQueueRefT* pCandidate = &pLobbyApi->CallbackQueue[iIndex];
            if ((iSmallestSequence > pCandidate->iSeqn) && (pCandidate->iSeqn != -1))
            {
                iSmallestSequence = pCandidate->iSeqn;
                iOldest = iIndex;
            }
        }

        if ((pLobbyApi->CallbackQueue[iOldest].iKind == iKind) || (iKind == 0x44515545)) // DQUE
        {
            memcpy(pRequest, &pLobbyApi->CallbackQueue[iOldest], sizeof(*pRequest));
            // ARTIST advances the same removal cursor through the compacted records.
            for (; iOldest < pLobbyApi->iQueueTail - 1; ++iOldest)
            {
                memcpy(&pLobbyApi->CallbackQueue[iOldest],
                       &pLobbyApi->CallbackQueue[iOldest + 1], sizeof(*pRequest));
            }
            memset(&pLobbyApi->CallbackQueue[iOldest], 0, sizeof(*pRequest));
            --pLobbyApi->iQueueTail;
        }
    }
    return pLobbyApi->iQueueTail != 0;
}

static void _LobbyApiConnectCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                     void* pUserData)
{
    LobbyCBQueueRefT* pCallbackData = (LobbyCBQueueRefT*)pUserData;
    u32 uCallbackIndex;
    pCallbackData->pCallback(pLobbyApi, pMsg, pCallbackData->pUserData);

    uCallbackIndex = (u32)pCallbackData->iId & 0xffffefff;
    if (uCallbackIndex <= 31)
    {
        LobbyGlobalCBRefT* pCallback = &pLobbyApi->callbacks[uCallbackIndex];
        if (pCallback->eType != LOBBYAPI_CBTYPE_INVALID)
        {
            pCallback->eType = LOBBYAPI_CBTYPE_INVALID;
        }
    }
    DirtyMemFree(pCallbackData, 1818325097, pLobbyApi->iMemGroup);
}

// DWARF lobbyapi.c:566; ARTIST expands it inside LobbyApiCancelCB (0x82B1BC50..0x82B1BCA8, including the
// LobbyApiClearCallback body), so the unity keeps no separate copy of it.
static s32 _LobbyApiCancelOneShotCB(LobbyApiRefT* pLobbyApi, s32 iId)
{
    LobbyCBQueueRefT* pCBRef;
    s32 iCallback;

    iCallback = iId & 0xFFFFEFFF;
    if ((iCallback >= 0) && (iCallback <= 31))
    {
        // DWARF lobbyapi.c:567 types pCBRef as LobbyCBQueueRefT*: the one-shot callback's user data (ARTIST
        // 0x82B1BC6C lwz 0x1aec) is that allocation, freed at 0x82B1BCA0 (DirtyMemFree with 'laip').
        pCBRef = ((LobbyCBQueueRefT*)(pLobbyApi->callbacks[iCallback].pUserData));
        LobbyApiClearCallback(pLobbyApi, iCallback);
        DirtyMemFree(pCBRef, 1818325097, pLobbyApi->iMemGroup);
        return 1;
    }
    LobbyApiPrintfCode(pLobbyApi,
                       "_LobbyApiCancelOneShotCB: Invalid callback index %d\n",
                       iCallback);
    return 0;
}

// DecFIGS lobbyapi.c:608 (locals :609..:613). The PS3 body of LobbyApiPing's reply callback. ARTIST keeps
// neither it nor LobbyApiPing (no caller, so the link drops both), but their literals stay in the unit's
// pool: "NAME", "ADDR" and "PING" (0x82F7CE74..0x82F7CE88) sit between the CancelOneShot message and
// "server ICMP timeout", which is what moves every later literal's address (LobbyApiSuspend's
// "trying to suspend" is at 0x308 from the pool anchor 0x82F7CE10 only with these 24 bytes in front).
static void _LobbyApiPingCallback(DirtyAddrT* pAddr, u32 uPing, void* pUserData)
{
    PingManagerCBRefT* pPingRef;
    LobbyApiRefT* pLobbyApi;
    LobbyApiMsgT Msg;
    char strMesg[128];
    s32 iCode;

    pPingRef = (PingManagerCBRefT*)pUserData;
    pLobbyApi = pPingRef->pLobbyApi;
    if (pPingRef->pCallback != NULL)
    {
        strMesg[0] = 0;
        TagFieldSetString(strMesg, sizeof(strMesg), "NAME", pPingRef->strDataBuf);
        TagFieldSetString(strMesg, sizeof(strMesg), "ADDR", pAddr->strMachineAddr);
        TagFieldSetNumber(strMesg, sizeof(strMesg), "PING", (s32)uPing);
        iCode = (uPing != 0) ? 0 : -1;
        Msg.id = 0;
        Msg.type = 0;
        Msg.kind = 0x70696e67; // ping
        Msg.code = iCode;
        Msg.pData = strMesg;
        Msg.pMisc = NULL;
        pPingRef->pCallback(pLobbyApi, &Msg, pPingRef->pUserData);
        DirtyMemFree(pPingRef, 1818325097, pLobbyApi->iMemGroup);
        --pLobbyApi->numpingreq;
    }
}

// DecFIGS lobbyapi.c:146 (no locals); ARTIST 0x82B1B410 (unnamed, 120 B). The PS3 body calls NetTick()
// with no argument and clears nFailedServerPings in the success arm, as ARTIST does (0x82B1B45C..0x82B1B470).
static void _LobbyApiPingServerCb(DirtyAddrT* pAddr, u32 uPing, void* pUserData)
{
    LobbyApiRefT* pLobbyApi = (LobbyApiRefT*)pUserData;

    if (uPing == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "server ICMP timeout\n");
        if (++pLobbyApi->nFailedServerPings == 3)
        {
            pLobbyApi->nFailedServerPings = 0;
        }
        else
        {
            pLobbyApi->nextServerPingTime = NetTick();
        }
    }
    else
    {
        pLobbyApi->serverPingLatency = (s32)uPing;
        pLobbyApi->nextServerPingTime = NetTick() + 30000;
        pLobbyApi->nFailedServerPings = 0;
    }
}

// DecFIGS lobbyapi.c (after _LobbyApiPingServerCb): pings the lobby server through the ping manager.
static void _LobbyApiPingServer(LobbyApiRefT* pLobbyApi)
{
    if (pLobbyApi->pPingManager != NULL)
    {
        PingManagerPingServer(pLobbyApi->pPingManager, pLobbyApi->lobbyaddr,
                              _LobbyApiPingServerCb, pLobbyApi);
    }
}

// DecFIGS lobbyapi.c:812 locals iUserCount, iRoom (:822), pList (:823), pRoom (:824); ARTIST inlines it
// into the 'lcnt' arm of LobbyApiStatus (0x82B1AB48..0x82B1ABC0, no out-of-line copy).
static s32 _LobbyApiUserCount(LobbyApiRefT* pLobbyApi)
{
    s32 iUserCount;
    s32 iRoom;
    DispListRef* pList;
    LobbyApiRoomRecordPrefixT* pRoom;

    iUserCount = -1;
    if (pLobbyApi->serverStats.iEnabled != 0)
    {
        iUserCount = (s32)(pLobbyApi->serverStats.uUsersInLobby + pLobbyApi->serverStats.uUsersInRooms);
    }
    else
    {
        pList = LobbyApiListGetDisp(pLobbyApi, 0);
        if (pList != NULL)
        {
            iRoom = 0;
            iUserCount = 0;
            while (iRoom < DispListCount(pList))
            {
                pRoom = (LobbyApiRoomRecordPrefixT*)DispListIndex(pList, iRoom++);
                iUserCount += pRoom->iPopulation;
            }
        }
    }
    return iUserCount;
}

static void _LobbyApiConfigCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                    void* pUserData)
{
    if (pMsg->code == 0)
    {
        TagFieldDupl(pLobbyApi->strConfig, sizeof(pLobbyApi->strConfig), pMsg->pData);
        if (strlen(pMsg->pData) > sizeof(pLobbyApi->strConfig))
        {
            NetPrintfCode("lobbyapi: warning -- config file is too large\n");
        }
    }
    else
    {
        LobbyApiPrintfCode(pLobbyApi, "_LobbyApiConfigCallback: got unexpected result\n");
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_CONN, 0x636f6e6e, 0, NULL);
}

// DecFIGS lobbyapi.c:924 locals pServer (:925), bUseSSL (:926); ARTIST 0x82B1B488 (unnamed, 232 B).
static void _LobbyApiUpdateInit(LobbyApiRefT* pLobbyApi)
{
    const char* pServer;
    s32 bUseSSL;

    bUseSSL = pLobbyApi->strServerName[0] == '*';
    pServer = bUseSSL ? pLobbyApi->strServerName + 1
                      : pLobbyApi->strServerName;
    ProtoAriesUnconnect(pLobbyApi->net);
    if (bUseSSL && (ProtoAriesStatus(pLobbyApi->net, 0x63727970, NULL, 0) == 0)) // cryp
    {
        ProtoAriesConnect(pLobbyApi->net, pServer, 0, pLobbyApi->rdirport + 1);
        ProtoAriesSecure(pLobbyApi->net, 1);
    }
    else
    {
        ProtoAriesConnect(pLobbyApi->net, pServer, 0, pLobbyApi->rdirport);
    }
    LobbyApiPrintfCode(pLobbyApi, "connecting to redir @ %s:%d\n",
                       pLobbyApi->strServerName, pLobbyApi->lobbyport);
    pLobbyApi->state = 0x72646972; // rdir
    pLobbyApi->uTimeout = CommUDPTick(pLobbyApi->net) + pLobbyApi->uConnTimeout;
    pLobbyApi->uUpdated = 0;
}

// DecFIGS lobbyapi.c:976 local pQueueRef (:999); ARTIST 0x82B1C2A0 (unnamed, 232 B). The PS3 body passes the
// request kind's bytes as iKind >> 24, >> 16, >> 8 and iKind (the signed srawi at 0x82B1C344..0x82B1C350). The\n// two elapsed-time tests are signed in ARTIST (cmpwi at 0x82B1C2E0, cmpw at 0x82B1C330) where DWARF types\n// uTick and the timeout fields uint32_t, hence the s32 casts.
static void _LobbyApiCheckTimeout(LobbyApiRefT* pLobbyApi, u32 uTick)
{
    LobbyCBQueueRefT* pQueueRef;

    if (pLobbyApi->state != 0x6f66666c) // offl
    {
        if ((pLobbyApi->uUpdated != 0) && ((s32)(uTick - pLobbyApi->uUpdated) > 5000))
        {
            pLobbyApi->uTimeout += uTick - pLobbyApi->uUpdated;
        }
        if ((s32)(pLobbyApi->uTimeout - uTick) < 0)
        {
            _LobbyApiDisconnect(pLobbyApi, 0x74696d65, NULL); // time
        }
        if (pLobbyApi->iQueueTail != 0)
        {
            pQueueRef = pLobbyApi->CallbackQueue;
            if ((s32)(uTick - pQueueRef->iTick) > (s32)pLobbyApi->uTrnsTimeout)
            {
                LobbyApiPrintfCode(pLobbyApi,
                                   "lobbyapi: timing out due to %d ms '%c%c%c%c' transaction delay\n",
                                   uTick - pQueueRef->iTick, pQueueRef->iKind >> 24,
                                   pQueueRef->iKind >> 16, pQueueRef->iKind >> 8, pQueueRef->iKind);
                _LobbyApiDisconnect(pLobbyApi, 0x74696d65, NULL); // time
            }
        }
        pLobbyApi->uUpdated = uTick;
    }
}

// DecFIGS lobbyapi.c:1036 identifies the private void teardown helper.
static void _LobbyApiDisconnect(LobbyApiRefT* pLobbyApi, s32 iCode, const char* pData)
{
    LobbyCBQueueRefT Request;
    memset(&pLobbyApi->user, 0, sizeof(pLobbyApi->user));
    if (pLobbyApi->state != 0x6f66666c) // offl
    {
        pLobbyApi->state = 0x6f66666c;
        _LobbyApiDebug(pLobbyApi, 0x64697363, iCode, pData, "locl");
        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_CONN,
                               0x64697363, iCode, pData);
    }

    LobbyApiXenonDisconnect(pLobbyApi->pXenon);
    ProtoAriesUnconnect(pLobbyApi->net);
    LobbyApiListFlush(pLobbyApi, -1);
    while (_LobbyApiDequeueRequestCallback(pLobbyApi, &Request, 0x44515545)) // DQUE
    {
    }
    pLobbyApi->nextServerPingTime = 0;
    pLobbyApi->serverPingLatency = -1;
    pLobbyApi->nFailedServerPings = 0;
    pLobbyApi->numpingreq = 0;
    pLobbyApi->iCallbackID = 1;
}

// DecFIGS lobbyapi.c:1094 local strBuf (:1095); ARTIST 0x82B1C388 (unnamed, 636 B). The PS3 body keeps one
// 256-byte buffer for both the client data and the DOWN message.
static s32 _LobbyApiUpdateRdir(LobbyApiRefT* pLobbyApi, s32 iLen, s32 iKind, s32 iCode, char* pData)
{
    char strBuf[256];

    if ((iKind == -1) && (iCode == -1))
    {
        TagFieldDupl(strBuf, sizeof(strBuf), pLobbyApi->strVersion);
        ProtoAriesSend(pLobbyApi->net, 0x40746963, 0, "RC4+MD5-V2", -1); // @tic
        ProtoAriesSend(pLobbyApi->net, 0x40646972, 0, strBuf, -1); // @dir
    }
    if (iKind == 0x40746963) // @tic
    {
        ProtoAriesSetKey(pLobbyApi->net, pData, iLen);
    }
    if (iKind == 0x40646972) // @dir
    {
        pLobbyApi->ouraddr = ProtoAriesStatus(pLobbyApi->net, 0x6c616472, NULL, 0); // ladr
        if (TagFieldFind(pData, "DIRECT") == NULL)
        {
            pLobbyApi->lobbyaddr = TagFieldGetAddress(TagFieldFind(pData, "ADDR"), 0);
            pLobbyApi->lobbyport = TagFieldGetNumber(TagFieldFind(pData, "PORT"), 0);
        }
        pLobbyApi->sess = TagFieldGetNumber(TagFieldFind(pData, "SESS"), 0);
        TagFieldGetString(TagFieldFind(pData, "MASK"), pLobbyApi->mask, sizeof(pLobbyApi->mask), "");
        ProtoAriesUnconnect(pLobbyApi->net);
        // ARTIST lays the DOWN arm first (0x82B1C4F4..0x82B1C52C, its `return 0` threaded from there since
        // iKind is '@dir') and the connect arm after it (0x82B1C534): the original tested the address for zero.
        if (pLobbyApi->lobbyaddr == 0)
        {
            TagFieldGetString(TagFieldFind(pData, "DOWN"), strBuf, sizeof(strBuf), "");
            _LobbyApiDisconnect(pLobbyApi, 0x646f776e, strBuf); // down
        }
        else
        {
            pLobbyApi->state = 0x636f6e6e; // conn
            _LobbyApiPingServer(pLobbyApi);
            LobbyApiPrintfCode(pLobbyApi, "connecting to slave @ %s:%d\n",
                               SocketInAddrGetText(pLobbyApi->lobbyaddr), pLobbyApi->lobbyport);
            ProtoAriesConnect(pLobbyApi->net, NULL, pLobbyApi->lobbyaddr, pLobbyApi->lobbyport);
            return -1;
        }
    }
    if ((iKind != -1) || (iCode != -16843010)) // 0xfefefefe
    {
        return 0;
    }
    if (ProtoAriesStatus(pLobbyApi->net, 0x63727970, NULL, 0) != 0) // cryp
    {
        ProtoAriesSetKey(pLobbyApi->net, NULL, 0);
        pLobbyApi->state = 0x696e6974; // init
    }
    else
    {
        _LobbyApiDisconnect(pLobbyApi, 0x72646972, NULL); // rdir
    }
    return -1;
}
LobbyApiRefT* LobbyApiCreate(const char* pTagField, void* pDebugRef,
                               void (*pDebugFnc)(void*, const char*),
                               s32 iRefMemGroup)
{
    return LobbyApiCreate2(pTagField, pDebugRef, pDebugFnc, NULL, iRefMemGroup);
}

// ARTIST 0x82B1C608 exports this as the public LobbyApiCreate2; LobbyApiCreate (0x82B1D190)
// tail-calls it with no debug filter.
LobbyApiRefT* LobbyApiCreate2(const char* pTagField, void* pDebugRef,
                              void (*pDebugFnc)(void*, const char*),
                              u32 (*pDebugFilter)(void*, s32, s32, const char*), s32 iRefMemGroup)
{
    LobbyApiRefT* pLobbyApi;
    const s32 iMemGroup = DirtyMemGroupQuery();
    if ((TagFieldFind(pTagField, "SKU") == NULL) ||
        (TagFieldFind(pTagField, "SLUS") == NULL) ||
        (TagFieldFind(pTagField, "VERS") == NULL))
    {
        NetPrintfCode("lobbyapi: create error, not all required parameters were supplied\n");
        return NULL;
    }
    if (iRefMemGroup == 0)
    {
        iRefMemGroup = iMemGroup;
    }

    pLobbyApi = (LobbyApiRefT*)DirtyMemAlloc(
        sizeof(LobbyApiRefT), 1818325097, iRefMemGroup);
    if (pLobbyApi != NULL)
    {
        s32 iIndex;
        memset(pLobbyApi, 0, sizeof(*pLobbyApi));
        pLobbyApi->iMemGroup = iMemGroup;
        pLobbyApi->iRefMemGroup = iRefMemGroup;

        if (pTagField != NULL)
        {
            char strSdkVersion[32];
            if (strchr(pTagField, '=') != NULL)
            {
                TagFieldDupl(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion), pTagField);
            }
            else
            {
                TagFieldSetString(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion),
                                  "VERS", pTagField);
            }
            ds_snzprintf(strSdkVersion, sizeof(strSdkVersion), "%d.%d.%d.%d", 5, 5, 3, 0);
            TagFieldSetString(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion),
                              "SDKVERS", strSdkVersion);
            TagFieldSetString(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion),
                              "BUILDDATE", "Jan 22 2008");
        }

        DirtyMemGroupEnter(iRefMemGroup);
        pLobbyApi->pXenon = LobbyApiXenonCreate(pLobbyApi);
        if (pLobbyApi->pXenon == NULL)
        {
            return NULL;
        }

        pLobbyApi->net = ProtoAriesCreate(0x2000);
        if (pLobbyApi->net == NULL)
        {
            LobbyApiPrintfCode(pLobbyApi, "lobbyapi: unable to create protoaries module\n");
            DirtyMemFree(pLobbyApi, 1818325097, pLobbyApi->iMemGroup);
            return NULL;
        }
        DirtyMemGroupLeave();

        pLobbyApi->pPingManager = PingManagerCreate(128);
        if (pLobbyApi->pPingManager == NULL)
        {
            LobbyApiPrintfCode(pLobbyApi, "lobbyapi: unable to create pingmanager module\n");
        }
        pLobbyApi->debugref = pDebugRef;
        pLobbyApi->debugptr = pDebugFnc;
        pLobbyApi->debugflt = pDebugFilter;
        pLobbyApi->uConnTimeout = 120000;
        pLobbyApi->uIdleTimeout = 60000;
        pLobbyApi->uTrnsTimeout = 30000;
        for (iIndex = 0; iIndex < 32; ++iIndex)
        {
            pLobbyApi->callbacks[iIndex].eType = LOBBYAPI_CBTYPE_INVALID;
        }
        LobbyApiListCreate(pLobbyApi);
        _LobbyApiDisconnect(pLobbyApi, 0, NULL);
        pLobbyApi->uServTime = TagFieldGetEpoch(NULL, 0);
    }
    return pLobbyApi;
}

void LobbyApiDestroy(LobbyApiRefT* pLobbyApi)
{
    _LobbyApiDisconnect(pLobbyApi, 0x7465726d, NULL); // term
    LobbyApiListDestroy(pLobbyApi);
    if (pLobbyApi->pPingManager != NULL)
    {
        PingManagerDestroy(pLobbyApi->pPingManager);
    }
    ProtoAriesDestroy(pLobbyApi->net);
    LobbyApiXenonDestroy(pLobbyApi->pXenon);
    DirtyMemFree(pLobbyApi, 1818325097, pLobbyApi->iRefMemGroup);
}

s32 LobbyApiConnect(LobbyApiRefT* pLobbyApi, const char* pServerName,
                     s32 iPort, LobbyApiCallbackT* pCallback,
                     void* pUserData, u32 uConnTimeout)
{
    s32 iCallbackID = 0;
    LobbyCBQueueRefT Request;
    if (uConnTimeout < 5000)
    {
        uConnTimeout = 5000;
    }
    if (uConnTimeout < 10000)
    {
        NetPrintfCode("lobbyapi: warning, connection timeout of %d msec is below the minimum recommended ten seconds\n",
                      uConnTimeout);
    }

    pLobbyApi->lobbyaddr = 0;
    pLobbyApi->lobbyport = iPort;
    pLobbyApi->rdirport = iPort;
    pLobbyApi->uConnTimeout = uConnTimeout;

    while (_LobbyApiDequeueRequestCallback(pLobbyApi, &Request, 0x44515545)) // DQUE
    {
    }
    pLobbyApi->snapopen = 0;
    pLobbyApi->nextServerPingTime = 0;
    pLobbyApi->nFailedServerPings = 0;
    pLobbyApi->serverPingLatency = -1;

    if (pCallback != NULL)
    {
        LobbyCBQueueRefT* pCallbackData = (LobbyCBQueueRefT*)DirtyMemAlloc(
            sizeof(*pCallbackData), 1818325097, pLobbyApi->iMemGroup);
        if (pCallbackData == NULL)
        {
            iCallbackID = -1;
            goto done;
        }
        memset(pCallbackData, 0, sizeof(*pCallbackData));
        pCallbackData->pCallback = pCallback;
        pCallbackData->pUserData = pUserData;
        pCallbackData->iKind = 0x6f6e6365; // once
        pCallbackData->iTick = (s32)CommUDPTick(pLobbyApi->net);
        iCallbackID = LobbyApiSetCallback(pLobbyApi, LOBBYAPI_CBTYPE_CONN,
                                          _LobbyApiConnectCallback, pCallbackData);
        pCallbackData->iId = iCallbackID;
        if (iCallbackID < 0)
        {
            goto done;
        }
    }

    ds_strnzcpy(pLobbyApi->strServerName, pServerName, sizeof(pLobbyApi->strServerName));
    pLobbyApi->state = 0x696e6974; // init
// The allocation and registration failures join at ARTIST 82B1B69C.
done:
    return iCallbackID;
}

void LobbyApiDisconnect(LobbyApiRefT* pLobbyApi, s32 iCode)
{
    _LobbyApiDisconnect(pLobbyApi, iCode, NULL);
}

void LobbyApiSuspend(LobbyApiRefT* pLobbyApi)
{
    char strSelect[256];
    if (pLobbyApi->bSuspended == 1)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: trying to suspend when already suspended\n");
        return;
    }

    TagFieldPrintf(strSelect, sizeof(strSelect),
                   "INGAME=%d MESGS=%d MESGTYPES=%f USERS=%d GAMES=%d MYGAME=%d ROOMS=%d ASYNC=%d USERSETS=%d STATS=%d",
                   1, 1, (s32)0x02010080, 0, 0, 0, 0, 0, 0, 0);
    LobbyApiRequestCB(pLobbyApi, 0x73656c65, strSelect, NULL, NULL); // sele

    if (pLobbyApi->pPingManager != NULL)
    {
        PingManagerDestroy(pLobbyApi->pPingManager);
        pLobbyApi->pPingManager = NULL;
    }
    if (pLobbyApi->pListRef != NULL)
    {
        LobbyApiListDestroy(pLobbyApi);
    }
    pLobbyApi->nextServerPingTime = 0;
    pLobbyApi->nFailedServerPings = 0;
    pLobbyApi->bSuspended = 1;
    pLobbyApi->serverPingLatency = -1;
}

void LobbyApiResume(LobbyApiRefT* pLobbyApi)
{
    char strSelect[32];
    if (pLobbyApi->bSuspended == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: trying to resume when not suspended\n");
        return;
    }

    pLobbyApi->nextServerPingTime = NetTick();
    DirtyMemGroupEnter(pLobbyApi->iMemGroup);
    LobbyApiListCreate(pLobbyApi);
    pLobbyApi->pPingManager = PingManagerCreate(128);

    strSelect[0] = 0;
    TagFieldSetNumber(strSelect, sizeof(strSelect), "INGAME", 0);
    LobbyApiRequestCB(pLobbyApi, 0x73656c65, strSelect, NULL, NULL); // sele
    DirtyMemGroupLeave();
    pLobbyApi->bSuspended = 0;
}

s32 LobbyApiSetCallback(LobbyApiRefT* pLobbyApi, s32 iType,
                         LobbyApiCallbackT* pCallback, void* pUserData)
{
    s32 iCallback;
    for (iCallback = 0; iCallback < 32; ++iCallback)
    {
        if (pLobbyApi->callbacks[iCallback].eType == LOBBYAPI_CBTYPE_INVALID)
        {
            pLobbyApi->callbacks[iCallback].pCallback = pCallback;
            pLobbyApi->callbacks[iCallback].eType = iType;
            pLobbyApi->callbacks[iCallback].pUserData = pUserData;
            return iCallback | 0x1000;
        }
    }
    return -1;
}

s32 LobbyApiClearCallback(LobbyApiRefT* pLobbyApi, s32 iCallbackID)
{
    const u32 iCallback = (u32)iCallbackID & 0xffffefff;
    if ((iCallback <= 31) &&
        (pLobbyApi->callbacks[iCallback].eType != LOBBYAPI_CBTYPE_INVALID))
    {
        pLobbyApi->callbacks[iCallback].eType = LOBBYAPI_CBTYPE_INVALID;
        return 1;
    }
    return 0;
}

void LobbyApiGlobalCallback(LobbyApiRefT* pLobbyApi, s32 iId, s32 iType,
                            s32 iKind, s32 iCode, const char* pData)
{
    if ((u32)iType <= 5)
    {
        LobbyApiMsgT Msg;
        s32 iIndex;
        Msg.id = iId;
        Msg.type = iType;
        Msg.kind = iKind;
        Msg.code = iCode;
        Msg.pData = pData;
        Msg.pMisc = NULL;
        for (iIndex = 0; iIndex < 32; ++iIndex)
        {
            if (pLobbyApi->callbacks[iIndex].eType == iType)
            {
                pLobbyApi->callbacks[iIndex].pCallback(pLobbyApi, &Msg, pLobbyApi->callbacks[iIndex].pUserData);
            }
        }
    }
    else
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: invalid global callback type %d\n", iType);
    }
}

void LobbyApiAriesRequest(LobbyApiRefT* pLobbyApi, s32 iKind,
                           const char* pRequest, s32 iCallbackID)
{
    s32 iIndex;
    s32 iResult;
    _LobbyApiDebug(pLobbyApi, iKind, 0, pRequest, "send");

    iIndex = 0;
    while ((iIndex < pLobbyApi->iQueueTail) &&
           (pLobbyApi->CallbackQueue[iIndex].iId != iCallbackID))
    {
        ++iIndex;
    }
    pLobbyApi->CallbackQueue[iIndex].iSeqn = pLobbyApi->iCallbackSeqn;
    ++pLobbyApi->iCallbackSeqn;

    iResult = ProtoAriesSend(pLobbyApi->net, iKind, 0, pRequest, -1);
    if (iResult != 0)
    {
        // ARTIST 82B1B7DC shifts the signed selector before narrowing its diagnostic bytes.
        NetPrintfCode("lobbyapi: error sending '%c%c%c%c' request to server\n",
                      ((u8)(iKind >> 24)), ((u8)(iKind >> 16)),
                      ((u8)(iKind >> 8)), ((u8)(iKind)));
    }
}

s32 LobbyApiRequestCB(LobbyApiRefT* pLobbyApi, s32 iKind, const char* pRequest,
                      LobbyApiCallbackT* pCallback, void* pUserData)
{
    LobbyCBQueueRefT* pQueueRef;
    char strData[768];
    s32 iResult;

    if ((pLobbyApi->state != 0x69646c65) && (pLobbyApi->state != 0x61757468) &&
        (pLobbyApi->state != 0x61636374) && (pLobbyApi->state != 0x736b6579))
    {
        return -1;
    }

    if ((iKind == 0x6d616472) && (pCallback != NULL) && (LobbyApiListGetHash(pLobbyApi, 1) != NULL)) // madr
    {
        DispListRef* pDispList;
        char strMesg[128];
        char strPersona[16];
        s32 iUser;
        s32 iNumUsers;
        LobbyApiUserT* pUser;
        LobbyApiMsgT Msg;

        pDispList = LobbyApiListGetDisp(pLobbyApi, 1);
        iNumUsers = DispListCount(pDispList);
        strMesg[0] = 0;
        TagFieldGetString(TagFieldFind(pRequest, "PERS"), strPersona, sizeof(strPersona), "");
        for (iUser = 0; iUser < iNumUsers; ++iUser)
        {
            pUser = (LobbyApiUserT*)DispListIndex(pDispList, iUser);
            if (LobbyNameCmp(pUser->name, strPersona) == 0)
            {
                TagFieldSetString(strMesg, sizeof(strMesg), "MADDR", (const char*)&pUser->MachineAddr);
                memset(&Msg, 0, sizeof(Msg));
                Msg.kind = iKind;
                Msg.pData = strMesg;
                // The message text is ARTIST's (0x82F7D268): it reads "int16_t-circuiting", not "short-circuiting".
                NetPrintfCode("lobbyapi: found user '%s' in user list; int16_t-circuiting maddr lookup\n",
                              pUser->name);
                pCallback(pLobbyApi, &Msg, pUserData);
                return 0;
            }
        }
    }

    pQueueRef = _LobbyApiEnqueueRequestCallback(pLobbyApi, iKind, pCallback, pUserData);
    if (pQueueRef == NULL)
    {
        NetPrintfCode("lobbyapi: request queue overflow; '%c%c%c%c' request discarded\n",
                      (iKind >> 24) & 0xff, (iKind >> 16) & 0xff,
                      (iKind >> 8) & 0xff, iKind & 0xff);
        return -2;
    }


    if ((iKind == 0x61757468) || (iKind == 0x61636374) || (iKind == 0x70617373)) // auth/acct/pass
    {
        char strPass[32];

        TagFieldDupl(strData, sizeof(strData), pLobbyApi->strVersion);
        TagFieldMerge(strData, sizeof(strData), pRequest);
        TagFieldGetString(TagFieldFind(strData, "PASS"), &strPass[1], 31, "");
        strPass[0] = '~';
        CryptSSC2StringEncrypt(&strPass[1], 31, &strPass[1], (const u8*)pLobbyApi->skey, 16, 16);
        TagFieldSetString(strData, sizeof(strData), "PASS", strPass);
        pRequest = strData;
    }

    if (iKind == 0x736e6170) // snap
    {
        s32 iChan;

        iChan = TagFieldGetNumber(TagFieldFind(pRequest, "CHAN"), 0);
        if ((iChan > 4) && (iChan <= 8))
        {
            LobbyApiListFlush(pLobbyApi, iChan);
        }
        pLobbyApi->snapchan = 0;
        ++pLobbyApi->snapopen;
    }

    if (iKind == 0x6d6f7665) // move
    {
        HasherRef* pHash;

        pHash = LobbyApiListGetHash(pLobbyApi, 0);
        if (pHash != NULL)
        {
            LobbyApiRoomRecordPrefixT* pRoom;
            char strRoom[36];

            TagFieldGetString(TagFieldFind(pRequest, "NAME"), strRoom, sizeof(strRoom), "");
            if (strRoom[0] != 0)
            {
                DispListRef* pDispList;
                DispListT* pDispElem;

                pDispList = LobbyApiListGetDisp(pLobbyApi, 0);
                pDispElem = LobbyApiListFindByName(pLobbyApi, 0, strRoom);
                if (pDispElem != NULL)
                {
                    pRoom = (LobbyApiRoomRecordPrefixT*)DispListGet(pDispList, pDispElem);
                    TagFieldDupl(strData, sizeof(strData), pRequest);
                    TagFieldSetNumber(strData, sizeof(strData), "IDENT", pRoom->iIdent);
                    pRequest = strData;
                }
            }
        }
    }

    iResult = LobbyApiXenonSnoopRequest(pLobbyApi->pXenon, iKind, pRequest, pQueueRef->iId);
    if (iResult < 0)
    {
        LobbyCBQueueRefT TheRef;

        _LobbyApiDequeueRequestCallback(pLobbyApi, &TheRef, iKind);
        return iResult;
    }
    if (iResult == 0)
    {
        LobbyApiAriesRequest(pLobbyApi, iKind, pRequest, pQueueRef->iId);
    }
    return pQueueRef->iId;
}

s32 LobbyApiCancelCB(LobbyApiRefT* pLobbyApi, s32 iId)
{
    LobbyCBQueueRefT* pQueueRef;
    s32 iQueuePos;
    s32 iCBCancelled;

    iCBCancelled = 0;
    if (iId > 0)
    {
        if ((iId & 0x1000) != 0)
        {
            iCBCancelled = _LobbyApiCancelOneShotCB(pLobbyApi, iId);
        }
        else
        {
            for (iQueuePos = 0; iQueuePos < pLobbyApi->iQueueTail; ++iQueuePos)
            {
                pQueueRef = &pLobbyApi->CallbackQueue[iQueuePos];
                if ((pQueueRef->iId == iId) || (iId == -1))
                {
                    pQueueRef->pCallback = NULL;
                    iCBCancelled = 1;
                }
            }
        }
    }
    else
    {
        LobbyApiPrintfCode(pLobbyApi,
                           "lobbyapi: callback id %d is invalid and cannot be cancelled",
                           iId);
    }
    return iCBCancelled;
}

s32 LobbyApiStatus(LobbyApiRefT* pLobbyApi, s32 iSelect, void* pBuf, s32 iBufLen)
{
    // ARTIST 0x82B1AABC onward: signed cmpw compares in this order, not a switch.
    if (iSelect == 0x6578746e) // extn
    {
        return (s32)pLobbyApi->extaddr;
    }
    if (iSelect == 0x686f7374) // host
    {
        // ARTIST keeps ONE `bl ProtoAriesStatus` (0x82B1ACC0, in the sock arm) that the host and secu arms
        // jump to after their `li r5/r6,0`: the original wrote these two arms as the conditional expression.
        return (pLobbyApi->net != NULL) ? ProtoAriesStatus(pLobbyApi->net, 0x61646472, NULL, 0) : 0;
    }
    if (iSelect == 0x696e6174) // inat
    {
        if ((pLobbyApi->extaddr != 0) && (pLobbyApi->ouraddr != 0))
        {
            return pLobbyApi->extaddr != pLobbyApi->ouraddr;
        }
        return 0;
    }
    if (iSelect == 0x6c636e74) // lcnt
    {
        return _LobbyApiUserCount(pLobbyApi);
    }
    if (iSelect == 0x6c6f636c) // locl
    {
        return (s32)pLobbyApi->ouraddr;
    }
    if (iSelect == 0x6c6f676e) // logn
    {
        return pLobbyApi->user.name[0] != 0;
    }
    if (iSelect == 0x6d6f7265) // more
    {
        return pLobbyApi->rankmore;
    }
    if (iSelect == 0x72666c67) // rflg
    {
        return pLobbyApi->roomflags;
    }
    if (iSelect == 0x726f6f6d) // room
    {
        if ((pBuf != NULL) && (iBufLen > 0))
        {
            ds_strnzcpy((char*)pBuf, pLobbyApi->roomname, iBufLen);
        }
        return pLobbyApi->roomidx;
    }
    if (iSelect == 0x73656375) // secu
    {
        return (pLobbyApi->net != NULL) ? ProtoAriesStatus(pLobbyApi->net, 0x73656375, NULL, 0) : 0;
    }
    if (iSelect == 0x736c6f74) // slot
    {
        return pLobbyApi->ranknumb;
    }
    if (iSelect == 0x736f636b) // sock
    {
        return ProtoAriesStatus(pLobbyApi->net, 0x736f636b, pBuf, iBufLen);
    }
    if (iSelect == 0x73746174) // stat
    {
        return pLobbyApi->state;
    }
    if (iSelect == 0x7374696d) // stim
    {
        return (s32)pLobbyApi->uServTime;
    }
    if (iSelect == 0x73757370) // susp
    {
        return (s32)pLobbyApi->bSuspended;
    }
    if (iSelect == 0x7469636b) // tick
    {
        return (s32)CommUDPTick(pLobbyApi->net);
    }
    if (pBuf != NULL && iBufLen > 0)
    {
        const char* pSrc = NULL; // DecFIGS lobbyapi.c:2107

        if ((iSelect == 0x61636374) || (iSelect == 0x75736572)) // acct/user
        {
            pSrc = pLobbyApi->acctname;
        }
        if (iSelect == 0x70617274) // part
        {
            pSrc = pLobbyApi->strPartition;
        }
        if (iSelect == 0x70657273) // pers
        {
            pSrc = pLobbyApi->user.name;
        }
        if (pSrc != NULL)
        {
            ds_strnzcpy((char*)pBuf, pSrc, iBufLen);
            return 0;
        }
        if ((iSelect == 0x73656c66) && (iBufLen == sizeof(pLobbyApi->user))) // self
        {
            // The size is iBufLen: ARTIST loads `li r5,0x234` (0x82B1ADC0) ahead of the source address, the
            // constant the equality test above propagates into the argument.
            memcpy(pBuf, &pLobbyApi->user, iBufLen);
            return 0;
        }
        if ((iSelect == 0x73657276) && (iBufLen == sizeof(pLobbyApi->serverStats))) // serv
        {
            memcpy(pBuf, &pLobbyApi->serverStats, iBufLen);
            return 0;
        }
        if (iSelect == 0x736c7573) // slus
        {
            TagFieldGetString(TagFieldFind(pLobbyApi->strVersion, "SLUS"),
                              (char*)pBuf, iBufLen, "");
            return 0;
        }
        if (iSelect == 0x76657273) // vers
        {
            TagFieldGetString(TagFieldFind(pLobbyApi->strVersion, "VERS"),
                              (char*)pBuf, iBufLen, "");
            return 0;
        }
    }
    return -1;
}

// DecFIGS lobbyapi.c:2178 and the original signed selector dispatch.
const void* LobbyApiInfo(LobbyApiRefT* pLobbyApi, s32 iSelect)
{
    const void* pData = NULL;
    if (iSelect == 0x61757464) // autd
    {
        pData = pLobbyApi->strAuthResult;
    }
    if (iSelect == 0x636f6e66) // conf
    {
        pData = pLobbyApi->strConfig;
    }
    if (iSelect == 0x6c697374) // list
    {
        pData = pLobbyApi->pListRef;
    }
    if (iSelect == 0x6c6b6579) // lkey
    {
        pData = pLobbyApi->strLKey;
        if (pLobbyApi->strLKey[0] == 0)
        {
            pData = NULL;
        }
    }
    if (iSelect == 0x70657264) // perd
    {
        pData = pLobbyApi->strPersResult;
    }
    return pData;
}

// DecFIGS lobbyapi.c:2222 and the original signed selector dispatch.
s32 LobbyApiControl(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iValue)
{
    s32 iReturn = 0;
    if (iKind == 0x646f626a) // dobj
    {
        pLobbyApi->bEnableDispElemCb = ((u32)(iValue));
    }
    if (iKind == 0x7274696d) // rtim
    {
        iReturn = ((s32)(pLobbyApi->uTrnsTimeout));
        pLobbyApi->uTrnsTimeout = ((u32)(iValue));
    }
    return iReturn;
}

// DecFIGS lobbyapi.c:445 declares void, and the ARTIST async message
// dispatcher and its caller do not use a diagnostic return value.
void LobbyApiPrintfCode(LobbyApiRefT* pLobbyApi, const char* pFormat, ...)
{
    char strMessage[4096];
    const char* pMessage = strMessage;
    va_list Args;
    va_start(Args, pFormat);

    if ((pFormat[0] == '%') && (pFormat[1] == 's') && (pFormat[2] == '\0'))
    {
        pMessage = va_arg(Args, const char*);
    }
    else
    {
        vsprintf(strMessage, pFormat, Args);
    }
    va_end(Args);

    if (pLobbyApi->debugptr != NULL)
    {
        pLobbyApi->debugptr(pLobbyApi->debugref, pMessage);
    }
}

// DecFIGS lobbyapi.c:459 (extern LobbyApiDebug). ARTIST holds no copy (nothing calls it, so the link drops
// it) but its "recv" literal stays in the unit's pool, between "VERS" of LobbyApiStatus and "TIME" of
// LobbyApiUpdate (0x82F7D36C), which is what places every later literal. External as DWARF has it
// (the dump prints `extern` at lobbyapi.c:459, no static); the extra body in our object is only an
// unpaired row, and the XEX link drops it as it did ARTIST's.
void LobbyApiDebug(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg)
{
    _LobbyApiDebug(pLobbyApi, pMsg->kind, pMsg->code, pMsg->pData, "recv");
}

// DecFIGS lobbyapi.c:2446. List lookups stay in their lobbyapilist.c owner.
LobbyApiUserT* LobbyApiGetUserInfo(LobbyApiRefT* pLobbyApi, const char* pUserName)
{
    LobbyApiUserT* pUser;
    DispListRef* pDispList;
    DispListT* pDispItem;
    HasherRef* pHash;

    if ((pUserName == NULL) || (LobbyNameCmp(pUserName, pLobbyApi->user.name) == 0))
    {
        return &pLobbyApi->user;
    }
    pHash = LobbyApiListGetHash(pLobbyApi, 1);
    if (pHash == NULL)
    {
        return NULL;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 1);
    HasherEnumInit(pHash);
    for (pDispItem = ((DispListT*)(HasherEnum(pHash, NULL))); pDispItem != NULL; pDispItem = ((DispListT*)(HasherEnum(pHash, NULL))))
    {
        pUser = ((LobbyApiUserT*)(DispListGet(pDispList, pDispItem)));
        if (LobbyNameCmp(pUserName, pUser->name) == 0)
        {
            break;
        }
    }
    return (pDispItem != NULL) ? pUser : NULL;
}

LobbyApiUserSetT* LobbyApiGetUserSetInfoByIdent(LobbyApiRefT* pLobbyApi,
                                                  s32 iUserSetIdent)
{
    if (iUserSetIdent == pLobbyApi->UserSet.iIdent)
    {
        return &pLobbyApi->UserSet;
    }
    return NULL;
}

// DecFIGS lobbyapi.c:2551, locals pData, strBuf (:2552), iLen / iKind / iCode (:2553), uTick (:2554),
// QueueRef (:2555), Msg (:2662), ourport (:2686), iStats (:2799). The 'news' config request after the
// first connect is LobbyApiRequestCB (ARTIST expands it inline, overflow arm first, 0x82B1CC64).
void LobbyApiUpdate(LobbyApiRefT* pLobbyApi)
{
    char* pData;
    char strBuf[256];
    s32 iLen;
    s32 iKind;
    s32 iCode;
    u32 uTick;
    LobbyCBQueueRefT QueueRef;

    if (pLobbyApi->net == NULL)
    {
        return;
    }

    if (pLobbyApi->state == 0x696e6974) // init
    {
        _LobbyApiUpdateInit(pLobbyApi);
    }
    if (ProtoAriesStatus(pLobbyApi->net, 0x73746174, NULL, 0) == 4) // stat
    {
        _LobbyApiDisconnect(pLobbyApi, 0x64697363, NULL); // disc
        return;
    }

    uTick = CommUDPTick(pLobbyApi->net);
    _LobbyApiCheckTimeout(pLobbyApi, uTick);
    if (pLobbyApi->uServLastTick == 0)
    {
        pLobbyApi->uServLastTick = uTick;
    }
    pLobbyApi->uServTickSum += uTick - pLobbyApi->uServLastTick;
    pLobbyApi->uServLastTick = uTick;
    pLobbyApi->uServTime += pLobbyApi->uServTickSum / 1000;
    pLobbyApi->uServTickSum %= 1000;

    if ((pLobbyApi->state != 0x7465726d) && (pLobbyApi->state != 0x6f66666c)) // term/offl
    {
        if (pLobbyApi->pPingManager != NULL)
        {
            PingManagerUpdate(pLobbyApi->pPingManager);
        }

        while (1)
        {
            iLen = ProtoAriesPeek(pLobbyApi->net, &iKind, &iCode, &pData);
            if (iLen < 0)
            {
                break;
            }
            pLobbyApi->uTimeout = pLobbyApi->uIdleTimeout + uTick;
            if (iKind == 0x7e706e67) // ~png
            {
                if (pLobbyApi->serverPingLatency != -1)
                {
                    TagFieldDupl(strBuf, sizeof(strBuf), pData);
                    TagFieldSetNumber(strBuf, sizeof(strBuf), "TIME", pLobbyApi->serverPingLatency);
                    pData = strBuf;
                    iLen = -1;
                }
                pLobbyApi->uServTime = TagFieldGetEpoch(TagFieldFind(pData, "REF"), 0);
                pLobbyApi->uServLastTick = 0;
                pLobbyApi->uServTickSum = 0;
                iCode = 0;
                ProtoAriesSend(pLobbyApi->net, iKind, 0, pData, iLen);
            }
            else
            {
                _LobbyApiDebug(pLobbyApi, iKind, iCode, pData, "recv");
                _LobbyApiDequeueRequestCallback(pLobbyApi, &QueueRef, iKind);
                LobbyApiGlobalCallback(pLobbyApi, QueueRef.iId, LOBBYAPI_CBTYPE_RESP,
                                       iKind, iCode, pData);

                if (!LobbyApiXenonSnoopResponse(pLobbyApi->pXenon, iKind, iCode, pData))
                {
                    if (QueueRef.pCallback != NULL)
                    {
                        LobbyApiMsgT Msg;

                        Msg.id = QueueRef.iId;
                        Msg.type = LOBBYAPI_CBTYPE_RESP;
                        Msg.kind = iKind;
                        Msg.code = iCode;
                        Msg.pData = pData;
                        Msg.pMisc = NULL;
                        QueueRef.pCallback(pLobbyApi, &Msg, QueueRef.pUserData);
                    }

                    if (pLobbyApi->state == 0x72646972) // rdir
                    {
                        iKind = _LobbyApiUpdateRdir(pLobbyApi, iLen, iKind, iCode, pData);
                        if (iKind < 0)
                        {
                            return;
                        }
                    }

                    if ((iKind == -1) && (iCode == -1))
                    {
                        u32 ourport;

                        ourport = ProtoAriesStatus(pLobbyApi->net, 0x6c707274, NULL, 0); // lprt
                        strBuf[0] = 0;
                        TagFieldSetAddress(strBuf, sizeof(strBuf), "ADDR", pLobbyApi->ouraddr);
                        TagFieldSetNumber(strBuf, sizeof(strBuf), "PORT", ourport);
                        ProtoAriesSend(pLobbyApi->net, 0x61646472, 0, strBuf, -1); // addr
                        strBuf[0] = 0;
                        TagFieldSetBinary(strBuf, sizeof(strBuf), "SKEY", "Public Key", 10);
                        ProtoAriesSend(pLobbyApi->net, 0x736b6579, 0, strBuf, -1); // skey

                        pLobbyApi->rankmore = 1;
                        pLobbyApi->state = 0x736b6579; // skey
                        iKind = 0x636f6e6e; // conn
                        iCode = 0;
                        LobbyApiRequestCB(pLobbyApi, 0x6e657773, "NAME=client.cfg",
                                          _LobbyApiConfigCallback, NULL); // news
                    }

                    if ((pLobbyApi->state == 0x736b6579) &&
                        ((iKind == 0x736b6579) || (iKind == 0x73656c65)) && (iCode == 0)) // skey/sele
                    {
                        if (iKind == 0x736b6579)
                        {
                            TagFieldGetBinary(TagFieldFind(pData, "SKEY"),
                                              pLobbyApi->skey, sizeof(pLobbyApi->skey));
                            TagFieldGetString(TagFieldFind(pData, "DP"), pLobbyApi->strPartition,
                                              sizeof(pLobbyApi->strPartition), "");
                        }
                        pLobbyApi->state = 0x69646c65; // idle (ARTIST 0x82B1CDBC; the old text stored auth)
                        iKind = 0x636f6e6e; // conn
                        iCode = 0;
                        pLobbyApi->nextServerPingTime = uTick;
                    }

                    if ((iKind == -1) && (iCode == -16843010) &&
                        (pLobbyApi->state != 0x636f6e6e)) // 0xfefefefe, conn
                    {
                        _LobbyApiDisconnect(pLobbyApi, 0x73657276, NULL); // serv
                    }

                    if ((iKind == 0x61757468) && (iCode == 0)) // auth
                    {
                        pLobbyApi->state = 0x61757468;
                        TagFieldGetString(TagFieldFind(pData, "NAME"), pLobbyApi->acctname,
                                          sizeof(pLobbyApi->acctname), "");
                        pLobbyApi->extaddr = TagFieldGetAddress(TagFieldFind(pData, "ADDR"), 0);
                    }
                    if ((iKind == 0x61636374) && (iCode == 0)) // acct
                    {
                        pLobbyApi->state = 0x61636374;
                    }
                    if ((iKind == 0x736e6170) && (--pLobbyApi->snapopen == 0) && (iCode == 0)) // snap
                    {
                        pLobbyApi->snapchan = TagFieldGetNumber(TagFieldFind(pData, "CHAN"), 0);
                    }
                    if (iKind == 0x61757468) // auth
                    {
                        TagFieldDupl(pLobbyApi->strAuthResult,
                                     sizeof(pLobbyApi->strAuthResult), pData);
                    }
                    if (iKind == 0x70657273) // pers
                    {
                        TagFieldDupl(pLobbyApi->strPersResult,
                                     sizeof(pLobbyApi->strPersResult), pData);
                        if (strlen(pData) > 0x400)
                        {
                            NetPrintfCode("lobbyapi: warning -- pers response is too large\n");
                        }
                        if (iCode == 0)
                        {
                            memset(&pLobbyApi->user, 0, sizeof(pLobbyApi->user));
                            TagFieldGetString(TagFieldFind(pData, "PERS"),
                                              pLobbyApi->user.name,
                                              sizeof(pLobbyApi->user.name), "");
                            LobbyApiExtractUserAddr(&pLobbyApi->user, pData);
                            TagFieldGetString(TagFieldFind(pData, "LKEY"), pLobbyApi->strLKey,
                                              sizeof(pLobbyApi->strLKey), "");
                            pLobbyApi->uIdleTimeout = TagFieldGetNumber(
                                TagFieldFind(pData, "IDLE"), pLobbyApi->uIdleTimeout);
                            pLobbyApi->nextServerPingTime = uTick;
                        }
                    }
                    if ((iKind == 0x73656c65) && (iCode == 0)) // sele
                    {
                        s32 iStats;

                        pLobbyApi->rankmore = TagFieldGetNumber(TagFieldFind(pData, "MORE"), 0);
                        pLobbyApi->ranknumb = TagFieldGetNumber(TagFieldFind(pData, "SLOTS"), 0);
                        iStats = TagFieldGetNumber(TagFieldFind(pData, "STATS"), 0);
                        if (iStats == 0)
                        {
                            pLobbyApi->serverStats.iUpdate = 0;
                            pLobbyApi->serverStats.iEnabled = 0;
                        }
                        else
                        {
                            if (pLobbyApi->serverStats.iEnabled == 0)
                            {
                                pLobbyApi->serverStats.iUpdate = 0;
                            }
                            pLobbyApi->serverStats.iEnabled = 1;
                        }
                    }

                    if ((iKind >> 24) == 0x2b)
                    {
                        LobbyApiAsyncProcess(pLobbyApi, pData, iKind, iCode);
                    }
                    if (((iKind == 0x6d6f7665) || (iKind == 0x726f6f6d)) && (iCode == 0)) // move/room
                    {
                        LobbyApiAsyncMoveRoom(pLobbyApi, pData);
                    }
                    if ((iKind >> 24) == 0x24)
                    {
                        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT,
                                               iKind, iCode, pData);
                    }
                }
            }

            ProtoAriesRecv(pLobbyApi->net, NULL, NULL, NULL, 0);
        }

        LobbyApiListUpdate(pLobbyApi);
        if ((pLobbyApi->nextServerPingTime != 0) && (uTick >= pLobbyApi->nextServerPingTime))
        {
            _LobbyApiPingServer(pLobbyApi);
            pLobbyApi->nextServerPingTime = uTick + 30000;
        }
        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_IDLE, 0, 0, NULL);
        LobbyApiXenonUpdate(pLobbyApi->pXenon);
    }
}
