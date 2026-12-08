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

extern "C"
{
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
    u32 NetTick(void* pCommRef);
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
                              void (*pCallback)(void*, u32, void*), void* pUserData);
    const char* SocketInAddrGetText(u32 uAddress);
}

static void _LobbyApiDebug(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iCode,
                                 const char* pData, const char* pDirection);
static void _LobbyApiPingCallback(void* pPingRef, u32 uResult, void* pUserData);
static void _LobbyApiConnectCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                     void* pUserData);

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

static void _LobbyApiDumpLines(LobbyApiRefT* pLobbyApi, const u8* pData, s32 iLineLength)
{
    bool bDone = false;
    while (!bDone)
    {
        const u8* pEnd = pData + iLineLength;
        const u8* pSpace = NULL;
        const u8* pEqual = NULL;
        const u8* pScan = pData;
        while ((pScan < pEnd) && (*pScan != 0) && (*pScan != '\n'))
        {
            if ((*pScan == ' ') || (*pScan == '\t'))
            {
                pSpace = pScan;
            }
            if (*pScan == '=')
            {
                pEqual = pScan;
            }
            ++pScan;
        }
        if (pScan == pEnd)
        {
            if (pSpace != NULL)
            {
                pScan = pSpace;
            }
            else if (pEqual != NULL)
            {
                pScan = pEqual;
            }
        }

        const s32 iCopyCount = (s32)(pScan - pData) + 1;
        char strLine[128] = "   ";
        strncpy(strLine + 3, (const char*)pData, iCopyCount);
        const u8 uEnd = *pScan;
        if (uEnd == 0)
        {
            strLine[3 + iCopyCount - 1] = '\n';
            strLine[3 + iCopyCount] = 0;
            bDone = true;
        }
        else if ((uEnd == '\n') || (uEnd == '\r'))
        {
            strLine[3 + iCopyCount - 1] = 0;
        }
        else
        {
            strLine[3 + iCopyCount] = '\n';
            strLine[3 + iCopyCount + 1] = 0;
        }
        LobbyApiPrintfCode(pLobbyApi, "%s", strLine);
        pData = pScan + 1;
    }
}

static void _LobbyApiDebug(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iCode,
                                 const char* pData, const char* pDirection)
{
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
        else if ((u32)iCode == 0xfefefefe)
        {
            iCode = 0x64697363;
        }
        else
        {
            iCode = 0x2d2d2d2d;
        }
    }

    s32 iLength = 0;
    bool bBinary = false;
    for (const u8* pScan = reinterpret_cast<const u8*>(pData); *pScan != 0; ++pScan)
    {
        if ((*pScan < 0x20) && (*pScan != '\t') && (*pScan != '\n') && (*pScan != '\r'))
        {
            bBinary = true;
        }
        ++iLength;
    }

    LobbyApiPrintfCode(pLobbyApi, "%s: %c%c%c%c/%c%c%c%c (%d)\n", pDirection,
                      ((u32)iKind >> 24) & 0xff, ((u32)iKind >> 16) & 0xff,
                      ((u32)iKind >> 8) & 0xff, (u32)iKind & 0xff,
                      ((u32)iCode >> 24) & 0xff, ((u32)iCode >> 16) & 0xff,
                      ((u32)iCode >> 8) & 0xff, (u32)iCode & 0xff, iLength);
    if (iLength == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "   [null data]\n");
    }
    else if (bBinary)
    {
        LobbyApiPrintfCode(pLobbyApi, "   [binary data]\n");
    }
    else
    {
        _LobbyApiDumpLines(pLobbyApi, reinterpret_cast<const u8*>(pData), 80);
    }
}

extern "C" void LobbyApiGlobalCallback(LobbyApiRefT* pLobbyApi, s32 iId, s32 iType,
                                       s32 iKind, s32 iCode, const char* pData)
{
    if ((u32)iType <= 5)
    {
        LobbyApiMsgT Msg;
        Msg.id = iId;
        Msg.type = iType;
        Msg.kind = iKind;
        Msg.code = iCode;
        Msg.pData = pData;
        Msg.pMisc = NULL;
        for (s32 iIndex = 0; iIndex < 32; ++iIndex)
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

// DecFIGS lobbyapi.c:1036 identifies the private void teardown helper.
static void _LobbyApiDisconnect(LobbyApiRefT* pLobbyApi, s32 iCode, const char* pData)
{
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
    LobbyCBQueueRefT Request;
    while (_LobbyApiDequeueRequestCallback(pLobbyApi, &Request, 0x44515545)) // DQUE
    {
    }
    pLobbyApi->nextServerPingTime = 0;
    pLobbyApi->serverPingLatency = -1;
    pLobbyApi->nFailedServerPings = 0;
    pLobbyApi->numpingreq = 0;
    pLobbyApi->iCallbackID = 1;
}

static void _LobbyApiBeginRedirect(LobbyApiRefT* pLobbyApi)
{
    const bool bAlternatePort = pLobbyApi->strServerName[0] == '*';
    const char* pServerName = bAlternatePort ? pLobbyApi->strServerName + 1
                                              : pLobbyApi->strServerName;
    ProtoAriesUnconnect(pLobbyApi->net);
    if (bAlternatePort &&
        (ProtoAriesStatus(pLobbyApi->net, 0x63727970, NULL, 0) == 0)) // cryp
    {
        ProtoAriesConnect(pLobbyApi->net, pServerName, 0, pLobbyApi->rdirport + 1);
        ProtoAriesSecure(pLobbyApi->net, 1);
    }
    else
    {
        ProtoAriesConnect(pLobbyApi->net, pServerName, 0, pLobbyApi->rdirport);
    }
    LobbyApiPrintfCode(pLobbyApi, "connecting to redir @ %s:%d\n",
                       pLobbyApi->strServerName, pLobbyApi->lobbyport);
    pLobbyApi->state = 0x72646972; // rdir
    const u32 uNow = CommUDPTick(pLobbyApi->net);
    pLobbyApi->uTimeout = uNow + pLobbyApi->uConnTimeout;
    pLobbyApi->uUpdated = 0;
}

static void _LobbyApiUpdatePing(LobbyApiRefT* pLobbyApi, u32 uNow)
{
    if (pLobbyApi->state == 0x6f66666c) // offl
    {
        return;
    }

    if ((pLobbyApi->uUpdated != 0) &&
        ((s32)(uNow - pLobbyApi->uUpdated) > 5000))
    {
        pLobbyApi->uTimeout = pLobbyApi->uTimeout - pLobbyApi->uUpdated + uNow;
    }
    if ((s32)(pLobbyApi->uTimeout - uNow) < 0)
    {
        _LobbyApiDisconnect(pLobbyApi, 0x74696d65, NULL); // time
    }

    if (pLobbyApi->iQueueTail != 0)
    {
        const LobbyCBQueueRefT* pFirstRequest = &pLobbyApi->CallbackQueue[0];
        const s32 iDelay = (s32)(uNow - (u32)pFirstRequest->iTick);
        if (iDelay > (s32)pLobbyApi->uTrnsTimeout)
        {
            LobbyApiPrintfCode(pLobbyApi,
                               "lobbyapi: timing out due to %d ms '%c%c%c%c' transaction delay\n",
                               iDelay,
                               ((u32)pFirstRequest->iKind >> 24) & 0xff,
                               ((u32)pFirstRequest->iKind >> 16) & 0xff,
                               ((u32)pFirstRequest->iKind >> 8) & 0xff,
                               (u32)pFirstRequest->iKind & 0xff);
            _LobbyApiDisconnect(pLobbyApi, 0x74696d65, NULL); // time
        }
    }
    pLobbyApi->uUpdated = uNow;
}

static s32 _LobbyApiConnectResponse(LobbyApiRefT* pLobbyApi, s32 iCallbackID,
                                    s32 iKind, s32 iCode, const char* pData)
{
    if ((iKind == -1) && (iCode == -1))
    {
        char strClientData[256];
        TagFieldDupl(strClientData, sizeof(strClientData), pLobbyApi->strVersion);
        ProtoAriesSend(pLobbyApi->net, 0x40746963, 0, "RC4+MD5-V2", -1);
        ProtoAriesSend(pLobbyApi->net, 0x40646972, 0, strClientData, -1);
    }

    if (iKind == 0x40746963) // @tic
    {
        ProtoAriesSetKey(pLobbyApi->net, pData, (u32)iCallbackID);
    }
    if (iKind != 0x40646972) // @dir
    {
        if (iKind != -1)
        {
            return 0;
        }
        if (iCode != -16843010) // 0xfefefefe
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

    pLobbyApi->ouraddr = ProtoAriesStatus(pLobbyApi->net, 0x6c616472, NULL, 0); // ladr
    if (TagFieldFind(pData, "DIRECT") == NULL)
    {
        pLobbyApi->lobbyaddr = TagFieldGetAddress(TagFieldFind(pData, "ADDR"), 0);
        pLobbyApi->lobbyport = TagFieldGetNumber(TagFieldFind(pData, "PORT"), 0);
    }
    pLobbyApi->sess = (u32)TagFieldGetNumber(TagFieldFind(pData, "SESS"), 0);
    TagFieldGetString(TagFieldFind(pData, "MASK"), pLobbyApi->mask,
                      sizeof(pLobbyApi->mask), "");
    ProtoAriesUnconnect(pLobbyApi->net);
    if (pLobbyApi->lobbyaddr != 0)
    {
        pLobbyApi->state = 0x636f6e6e; // conn
        if (pLobbyApi->pPingManager != NULL)
        {
            PingManagerPingServer(pLobbyApi->pPingManager, pLobbyApi->lobbyaddr,
                                  _LobbyApiPingCallback, pLobbyApi);
        }
        LobbyApiPrintfCode(pLobbyApi, "connecting to slave @ %s:%d\n",
                           SocketInAddrGetText(pLobbyApi->lobbyaddr), pLobbyApi->lobbyport);
        ProtoAriesConnect(pLobbyApi->net, NULL, pLobbyApi->lobbyaddr, pLobbyApi->lobbyport);
        return -1;
    }

    char strDownMessage[256];
    TagFieldGetString(TagFieldFind(pData, "DOWN"), strDownMessage,
                      sizeof(strDownMessage), "");
    _LobbyApiDisconnect(pLobbyApi, 0x646f776e, strDownMessage); // down
    return 0;
}

static void _LobbyApiConfigCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                    void* pUserData)
{
    (void)pUserData;
    if (pMsg->code != 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "_LobbyApiConfigCallback: got unexpected result\n");
    }
    else
    {
        TagFieldDupl(pLobbyApi->strConfig, sizeof(pLobbyApi->strConfig), pMsg->pData);
        const char* pEnd = pMsg->pData;
        while (*pEnd != 0)
        {
            ++pEnd;
        }
        if ((u32)(pEnd - pMsg->pData) > sizeof(pLobbyApi->strConfig))
        {
            NetPrintfCode("lobbyapi: warning -- config file is too large\n");
        }
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_CONN, 0x636f6e6e, 0, NULL);
}

static void _LobbyApiPingCallback(void* pPingRef, u32 uResult, void* pUserData)
{
    LobbyApiRefT* pLobbyApi = (LobbyApiRefT*)pUserData;
    if (uResult != 0)
    {
        pLobbyApi->serverPingLatency = (s32)uResult;
        pLobbyApi->nextServerPingTime = NetTick(pPingRef) + 30000;
    }
    else
    {
        LobbyApiPrintfCode(pLobbyApi, "server ICMP timeout\n");
        ++pLobbyApi->nFailedServerPings;
        if (pLobbyApi->nFailedServerPings != 3)
        {
            pLobbyApi->nextServerPingTime = NetTick(pPingRef);
            return;
        }
    }
    pLobbyApi->nFailedServerPings = 0;
}

static void _LobbyApiConnectCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg,
                                     void* pUserData)
{
    LobbyCBQueueRefT* pCallbackData = (LobbyCBQueueRefT*)pUserData;
    pCallbackData->pCallback(pLobbyApi, pMsg, pCallbackData->pUserData);

    const u32 uCallbackIndex = (u32)pCallbackData->iId & 0xffffefff;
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

extern "C" void LobbyApiUpdate(LobbyApiRefT* pLobbyApi)
{
    if (pLobbyApi->net == NULL)
    {
        return;
    }

    if (pLobbyApi->state == 0x696e6974) // init
    {
        _LobbyApiBeginRedirect(pLobbyApi);
    }
    if (ProtoAriesStatus(pLobbyApi->net, 0x73746174, NULL, 0) == 4) // stat
    {
        _LobbyApiDisconnect(pLobbyApi, 0x64697363, NULL); // disc
        return;
    }

    const u32 uNow = CommUDPTick(pLobbyApi->net);
    _LobbyApiUpdatePing(pLobbyApi, uNow);
    if (pLobbyApi->uServLastTick == 0)
    {
        pLobbyApi->uServLastTick = uNow;
    }
    const u32 uElapsed = uNow - pLobbyApi->uServLastTick + pLobbyApi->uServTickSum;
    pLobbyApi->uServLastTick = uNow;
    pLobbyApi->uServTickSum = uElapsed;
    pLobbyApi->uServTime += uElapsed / 1000;
    pLobbyApi->uServTickSum = uElapsed % 1000;

    if ((pLobbyApi->state != 0x7465726d) && (pLobbyApi->state != 0x6f66666c)) // term/offl
    {
        if (pLobbyApi->pPingManager != NULL)
        {
            PingManagerUpdate(pLobbyApi->pPingManager);
        }

        s32 iReadSize;
        s32 iKind;
        s32 iCode;
        char* pData;
        char strRecord[0x180];
        iReadSize = ProtoAriesPeek(pLobbyApi->net, &iKind, &iCode, &pData);
        while (iReadSize >= 0)
        {
            pLobbyApi->uTimeout = pLobbyApi->uIdleTimeout + uNow;
            if ((u32)iKind == 0x7e706e67) // ~png
            {
                if (pLobbyApi->serverPingLatency != -1)
                {
                    TagFieldDupl(strRecord, 256, pData);
                    TagFieldSetNumber(strRecord, 256, "TIME", pLobbyApi->serverPingLatency);
                    iReadSize = -1;
                    pData = strRecord;
                }
                const u32 uEpoch = TagFieldGetEpoch(TagFieldFind(pData, "REF"), 0);
                pLobbyApi->uServLastTick = 0;
                pLobbyApi->uServTime = uEpoch;
                pLobbyApi->uServTickSum = 0;
                iCode = 0;
                ProtoAriesSend(pLobbyApi->net, iKind, 0, pData, iReadSize);
            }
            else
            {
                _LobbyApiDebug(pLobbyApi, iKind, iCode, pData, "recv");
                LobbyCBQueueRefT Request;
                _LobbyApiDequeueRequestCallback(pLobbyApi, &Request, iKind);
                LobbyApiGlobalCallback(pLobbyApi, Request.iId, LOBBYAPI_CBTYPE_RESP,
                                       iKind, iCode, pData);

                if (!LobbyApiXenonSnoopResponse(pLobbyApi->pXenon, iKind, iCode, pData))
                {
                    if (Request.pCallback != NULL)
                    {
                        LobbyApiMsgT Msg;
                        Msg.id = Request.iId;
                        Msg.type = LOBBYAPI_CBTYPE_RESP;
                        Msg.kind = iKind;
                        Msg.code = iCode;
                        Msg.pData = pData;
                        Msg.pMisc = NULL;
                        Request.pCallback(pLobbyApi, &Msg, Request.pUserData);
                    }

                    if (pLobbyApi->state == 0x72646972) // rdir
                    {
                        iKind = _LobbyApiConnectResponse(pLobbyApi, iReadSize,
                                                         iKind, iCode, pData);
                        if (iKind < 0)
                        {
                            return;
                        }
                    }

                    if ((iKind == -1) && (iCode == -1))
                    {
                        const s32 iPort = ProtoAriesStatus(pLobbyApi->net, 0x6c707274,
                                                          NULL, 0); // lprt
                        strRecord[0] = 0;
                        TagFieldSetAddress(strRecord, 256, "ADDR", pLobbyApi->ouraddr);
                        TagFieldSetNumber(strRecord, 256, "PORT", iPort);
                        ProtoAriesSend(pLobbyApi->net, 0x61646472, 0, strRecord, -1); // addr
                        strRecord[0] = 0;
                        TagFieldSetBinary(strRecord, 256, "SKEY", "Public Key", 10);
                        ProtoAriesSend(pLobbyApi->net, 0x736b6579, 0, strRecord, -1); // skey

                        pLobbyApi->rankmore = 1;
                        pLobbyApi->state = 0x736b6579; // skey
                        iKind = 0x636f6e6e; // conn
                        iCode = 0;
                        if (pLobbyApi->iQueueTail < 32)
                        {
                            const s32 iQueueIndex = pLobbyApi->iQueueTail;
                            LobbyCBQueueRefT* pQueueEntry = &pLobbyApi->CallbackQueue[iQueueIndex];
                            ++pLobbyApi->iQueueTail;
                            memset(pQueueEntry, 0, sizeof(*pQueueEntry));
                            pQueueEntry->iKind = 0x6e657773; // news
                            pQueueEntry->pCallback = _LobbyApiConfigCallback;
                            pQueueEntry->pUserData = NULL;
                            pQueueEntry->iTick = (s32)CommUDPTick(pLobbyApi->net);
                            pQueueEntry->iId = pLobbyApi->iCallbackID;
                            ++pLobbyApi->iCallbackID;
                            if (pLobbyApi->iCallbackID >= 4096)
                            {
                                pLobbyApi->iCallbackID = 1;
                            }
                            pQueueEntry->iSeqn = -1;

                            const s32 iSnoopResult = LobbyApiXenonSnoopRequest(
                                pLobbyApi->pXenon, 0x6e657773, "NAME=client.cfg", pQueueEntry->iId);
                            if (iSnoopResult >= 0)
                            {
                                if (iSnoopResult == 0)
                                {
                                    LobbyApiAriesRequest(pLobbyApi, 0x6e657773,
                                                         "NAME=client.cfg", pQueueEntry->iId);
                                }
                            }
                            else
                            {
                                LobbyCBQueueRefT FailedRequest;
                                _LobbyApiDequeueRequestCallback(pLobbyApi, &FailedRequest, 0x6e657773);
                            }
                        }
                        else
                        {
                            LobbyApiPrintfCode(pLobbyApi,
                                               "lobbyapi: request/response queue overflow\n");
                            NetPrintfCode("lobbyapi: request queue overflow; '%c%c%c%c' request discarded\n",
                                          'n', 'e', 'w', 's');
                        }
                    }

                    if ((pLobbyApi->state == 0x736b6579) &&
                        (((u32)iKind == 0x736b6579) || ((u32)iKind == 0x73656c65)) &&
                        (iCode == 0)) // skey/sele
                    {
                        if ((u32)iKind == 0x736b6579)
                        {
                            TagFieldGetBinary(TagFieldFind(pData, "SKEY"),
                                              pLobbyApi->skey, sizeof(pLobbyApi->skey));
                            TagFieldGetString(TagFieldFind(pData, "DP"), pLobbyApi->strPartition,
                                              sizeof(pLobbyApi->strPartition), "");
                        }
                        iCode = 0;
                        iKind = 0x636f6e6e; // conn
                        pLobbyApi->nextServerPingTime = uNow;
                        pLobbyApi->state = 0x61757468; // auth
                    }

                    if ((iKind == -1) && ((u32)iCode == 0xfefefefe) &&
                        (pLobbyApi->state != 0x636f6e6e)) // conn
                    {
                        _LobbyApiDisconnect(pLobbyApi, 0x73657276, NULL); // serv
                    }

                    if ((u32)iKind == 0x61757468) // auth
                    {
                        if (iCode == 0)
                        {
                            pLobbyApi->state = 0x61757468;
                            TagFieldGetString(TagFieldFind(pData, "NAME"), pLobbyApi->acctname,
                                              sizeof(pLobbyApi->acctname), "");
                            pLobbyApi->extaddr = TagFieldGetAddress(TagFieldFind(pData, "ADDR"), 0);
                        }
                        TagFieldDupl(pLobbyApi->strAuthResult,
                                     sizeof(pLobbyApi->strAuthResult), pData);
                    }
                    if ((u32)iKind == 0x61636374) // acct
                    {
                        if (iCode == 0)
                        {
                            pLobbyApi->state = 0x61636374;
                        }
                    }
                    if ((u32)iKind == 0x736e6170) // snap
                    {
                        --pLobbyApi->snapopen;
                        if ((pLobbyApi->snapopen == 0) && (iCode == 0))
                        {
                            pLobbyApi->snapchan = TagFieldGetNumber(
                                TagFieldFind(pData, "CHAN"), 0);
                        }
                    }
                    if ((u32)iKind == 0x70657273) // pers
                    {
                        TagFieldDupl(pLobbyApi->strPersResult,
                                     sizeof(pLobbyApi->strPersResult), pData);
                        const char* pEnd = pData;
                        while (*pEnd != 0)
                        {
                            ++pEnd;
                        }
                        if ((u32)(pEnd - pData) > 0x400)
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
                            pLobbyApi->uIdleTimeout = (u32)TagFieldGetNumber(
                                TagFieldFind(pData, "IDLE"), (s32)pLobbyApi->uIdleTimeout);
                            pLobbyApi->nextServerPingTime = uNow;
                        }
                    }
                    if (((u32)iKind == 0x73656c65) && (iCode == 0)) // sele
                    {
                        pLobbyApi->rankmore = TagFieldGetNumber(TagFieldFind(pData, "MORE"), 0);
                        pLobbyApi->ranknumb = TagFieldGetNumber(TagFieldFind(pData, "SLOTS"), 0);
                        if (TagFieldGetNumber(TagFieldFind(pData, "STATS"), 0) != 0)
                        {
                            if (pLobbyApi->serverStats.iEnabled == 0)
                            {
                                pLobbyApi->serverStats.iUpdate = 0;
                            }
                            pLobbyApi->serverStats.iEnabled = 1;
                        }
                        else
                        {
                            pLobbyApi->serverStats.iUpdate = 0;
                            pLobbyApi->serverStats.iEnabled = 0;
                        }
                    }

                    if (((u32)iKind & 0xff000000) == 0x2b000000)
                    {
                        LobbyApiAsyncProcess(pLobbyApi, (char*)pData, iKind, iCode);
                    }
                    if ((((u32)iKind == 0x6d6f7665) || ((u32)iKind == 0x726f6f6d)) &&
                        (iCode == 0))
                    {
                        LobbyApiAsyncMoveRoom(pLobbyApi, (char*)pData);
                    }
                    if (((u32)iKind & 0xff000000) == 0x24000000)
                    {
                        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT,
                                               iKind, iCode, pData);
                    }
                }
            }

            ProtoAriesRecv(pLobbyApi->net, NULL, NULL, NULL, 0);
            iReadSize = ProtoAriesPeek(pLobbyApi->net, &iKind, &iCode, &pData);
        }
    }

    LobbyApiListUpdate(pLobbyApi);
    if ((pLobbyApi->nextServerPingTime != 0) && (uNow >= pLobbyApi->nextServerPingTime))
    {
        if (pLobbyApi->pPingManager != NULL)
        {
            PingManagerPingServer(pLobbyApi->pPingManager, pLobbyApi->lobbyaddr,
                                  _LobbyApiPingCallback, pLobbyApi);
        }
        pLobbyApi->nextServerPingTime = uNow + 30000;
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_IDLE, 0, 0, NULL);
    LobbyApiXenonUpdate(pLobbyApi->pXenon);
}

extern "C" void LobbyApiAriesRequest(LobbyApiRefT* pLobbyApi, s32 iKind,
                                      const char* pRequest, s32 iCallbackID)
{
    _LobbyApiDebug(pLobbyApi, iKind, 0, pRequest, "send");

    s32 iIndex = 0;
    while ((iIndex < pLobbyApi->iQueueTail) &&
           (pLobbyApi->CallbackQueue[iIndex].iId != iCallbackID))
    {
        ++iIndex;
    }
    pLobbyApi->CallbackQueue[iIndex].iSeqn = pLobbyApi->iCallbackSeqn;
    ++pLobbyApi->iCallbackSeqn;

    const s32 iResult = ProtoAriesSend(pLobbyApi->net, iKind, 0, pRequest, -1);
    if (iResult != 0)
    {
        // ARTIST 82B1B7DC shifts the signed selector before narrowing its diagnostic bytes.
        NetPrintfCode("lobbyapi: error sending '%c%c%c%c' request to server\n",
                      static_cast<u8>(iKind >> 24), static_cast<u8>(iKind >> 16),
                      static_cast<u8>(iKind >> 8), static_cast<u8>(iKind));
    }
}

extern "C" s32 LobbyApiSetCallback(LobbyApiRefT* pLobbyApi, s32 iType,
                                    LobbyApiCallbackT* pCallback, void* pUserData)
{
    for (s32 iCallback = 0; iCallback < 32; ++iCallback)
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

extern "C" s32 LobbyApiClearCallback(LobbyApiRefT* pLobbyApi, s32 iCallbackID)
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

extern "C" s32 LobbyApiConnect(LobbyApiRefT* pLobbyApi, const char* pServerName,
                                s32 iPort, LobbyApiCallbackT* pCallback,
                                void* pUserData, u32 uConnTimeout)
{
    s32 iCallbackID = 0;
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

    LobbyCBQueueRefT Request;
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

// DecFIGS lobbyapi.c:2222 and the original signed selector dispatch.
extern "C" s32 LobbyApiControl(LobbyApiRefT* pLobbyApi, s32 iKind, s32 iValue)
{
    s32 iReturn = 0;
    if (iKind == 0x646f626a) // dobj
    {
        pLobbyApi->bEnableDispElemCb = static_cast<u32>(iValue);
    }
    if (iKind == 0x7274696d) // rtim
    {
        iReturn = static_cast<s32>(pLobbyApi->uTrnsTimeout);
        pLobbyApi->uTrnsTimeout = static_cast<u32>(iValue);
    }
    return iReturn;
}

extern "C" LobbyApiUserSetT* LobbyApiGetUserSetInfoByIdent(LobbyApiRefT* pLobbyApi,
                                                             s32 iUserSetIdent)
{
    if (iUserSetIdent == pLobbyApi->UserSet.iIdent)
    {
        return &pLobbyApi->UserSet;
    }
    return NULL;
}

// DecFIGS lobbyapi.c:2178 and the original signed selector dispatch.
extern "C" const void* LobbyApiInfo(LobbyApiRefT* pLobbyApi, s32 iSelect)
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

extern "C" s32 LobbyApiCancelCB(LobbyApiRefT* pLobbyApi, s32 iCallbackID)
{
    if (iCallbackID <= 0)
    {
        LobbyApiPrintfCode(pLobbyApi,
                           "lobbyapi: callback id %d is invalid and cannot be cancelled",
                           iCallbackID);
        return 0;
    }

    if (((u32)iCallbackID & 0x1000) != 0)
    {
        const u32 iCallback = (u32)iCallbackID & 0xffffefff;
        if (iCallback > 31)
        {
            LobbyApiPrintfCode(pLobbyApi,
                               "_LobbyApiCancelOneShotCB: Invalid callback index %d\n",
                               iCallback);
            return 0;
        }

        LobbyGlobalCBRefT* pCallback = &pLobbyApi->callbacks[iCallback];
        void* pCallbackData = pCallback->pUserData;
        if (pCallback->eType != LOBBYAPI_CBTYPE_INVALID)
        {
            pCallback->eType = LOBBYAPI_CBTYPE_INVALID;
        }
        DirtyMemFree(pCallbackData, 1818325097, pLobbyApi->iMemGroup);
        return 1;
    }

    s32 iFound = 0;
    for (s32 iIndex = 0; iIndex < pLobbyApi->iQueueTail; ++iIndex)
    {
        LobbyCBQueueRefT* pRequest = &pLobbyApi->CallbackQueue[iIndex];
        if (pRequest->iId == iCallbackID)
        {
            iFound = 1;
            pRequest->pCallback = NULL;
        }
    }
    return iFound;
}

extern "C" void LobbyApiDisconnect(LobbyApiRefT* pLobbyApi, s32 iCode)
{
    _LobbyApiDisconnect(pLobbyApi, iCode, NULL);
}

extern "C" void LobbyApiSuspend(LobbyApiRefT* pLobbyApi)
{
    if (pLobbyApi->bSuspended == 1)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: trying to suspend when already suspended\n");
        return;
    }

    char strSelect[256];
    TagFieldPrintf(strSelect, sizeof(strSelect),
                   "INGAME=%d MESGS=%d MESGTYPES=%f USERS=%d GAMES=%d MYGAME=%d ROOMS=%d ASYNC=%d USERSETS=%d STATS=%d",
                   1, 1, (s32)0x02010080, 0, 0, 0, 0, 0, 0, 0);
    const u32 uState = (u32)pLobbyApi->state;
    if ((uState == 0x69646c65) || (uState == 0x61757468) ||
        (uState == 0x61636374) || (uState == 0x736b6579))
    {
        LobbyApiRequestCB(pLobbyApi, 0x73656c65, strSelect, NULL, NULL); // sele
    }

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

extern "C" void LobbyApiResume(LobbyApiRefT* pLobbyApi)
{
    if (pLobbyApi->bSuspended == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: trying to resume when not suspended\n");
        return;
    }

    pLobbyApi->nextServerPingTime = NetTick(pLobbyApi);
    DirtyMemGroupEnter(pLobbyApi->iMemGroup);
    LobbyApiListCreate(pLobbyApi);
    pLobbyApi->pPingManager = PingManagerCreate(128);

    char strSelect[32];
    strSelect[0] = 0;
    TagFieldSetNumber(strSelect, sizeof(strSelect), "INGAME", 0);
    const u32 uState = (u32)pLobbyApi->state;
    if ((uState == 0x69646c65) || (uState == 0x61757468) ||
        (uState == 0x61636374) || (uState == 0x736b6579))
    {
        LobbyApiRequestCB(pLobbyApi, 0x73656c65, strSelect, NULL, NULL); // sele
    }
    DirtyMemGroupLeave();
    pLobbyApi->bSuspended = 0;
}

// ARTIST 0x82B1C608 exports this as the public LobbyApiCreate2; LobbyApiCreate (0x82B1D190)
// tail-calls it with no debug filter.
extern "C" LobbyApiRefT* LobbyApiCreate2(const char* pTagField, void* pDebugRef,
                                         void (*pDebugFnc)(void*, const char*),
                                         u32 (*pDebugFilter)(void*, s32, s32, const char*), s32 iRefMemGroup)
{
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

    LobbyApiRefT* pLobbyApi = (LobbyApiRefT*)DirtyMemAlloc(
        sizeof(LobbyApiRefT), 1818325097, iRefMemGroup);
    if (pLobbyApi != NULL)
    {
        memset(pLobbyApi, 0, sizeof(*pLobbyApi));
        pLobbyApi->iMemGroup = iMemGroup;
        pLobbyApi->iRefMemGroup = iRefMemGroup;

        if (pTagField != NULL)
        {
            if (strchr(pTagField, '=') != NULL)
            {
                TagFieldDupl(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion), pTagField);
            }
            else
            {
                TagFieldSetString(pLobbyApi->strVersion, sizeof(pLobbyApi->strVersion),
                                  "VERS", pTagField);
            }
            char strSdkVersion[32];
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
        for (s32 iIndex = 0; iIndex < 32; ++iIndex)
        {
            pLobbyApi->callbacks[iIndex].eType = LOBBYAPI_CBTYPE_INVALID;
        }
        LobbyApiListCreate(pLobbyApi);
        _LobbyApiDisconnect(pLobbyApi, 0, NULL);
        pLobbyApi->uServTime = TagFieldGetEpoch(NULL, 0);
    }
    return pLobbyApi;
}

extern "C" LobbyApiRefT* LobbyApiCreate(const char* pTagField, void* pDebugRef,
                                          void (*pDebugFnc)(void*, const char*),
                                          s32 iRefMemGroup)
{
    return LobbyApiCreate2(pTagField, pDebugRef, pDebugFnc, NULL, iRefMemGroup);
}

extern "C" void LobbyApiDestroy(LobbyApiRefT* pLobbyApi)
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

extern "C" s32 LobbyApiRequestCB(LobbyApiRefT* pLobbyApi, s32 iKind, const char* pRequest,
                                 LobbyApiCallbackT* pCallback, void* pUserData)
{
    const s32 iState = pLobbyApi->state;
    if ((iState != 0x69646c65) && (iState != 0x61757468) &&
        (iState != 0x61636374) && (iState != 0x736b6579))
    {
        return -1;
    }

    if (((u32)iKind == 0x6d616472) && (pCallback != NULL)) // madr
    {
        HasherRef* pHash = LobbyApiListGetHash(pLobbyApi, 1);
        if (pHash != NULL)
        {
            DispListRef* pDisp = LobbyApiListGetDisp(pLobbyApi, 1);
            const s32 iCount = DispListCount(pDisp);
            char strName[16];
            TagFieldGetString(TagFieldFind(pRequest, "PERS"), strName,
                              sizeof(strName), "");

            for (s32 iIndex = 0; iIndex < iCount; ++iIndex)
            {
                LobbyApiUserT* pUser = (LobbyApiUserT*)DispListIndex(pDisp, iIndex);
                if (LobbyNameCmp(strName, pUser->name) == 0)
                {
                    char strCachedResponse[128];
                    strCachedResponse[0] = 0;
                    TagFieldSetString(strCachedResponse, sizeof(strCachedResponse), "MADDR",
                                      (const char*)&pUser->MachineAddr);

                    LobbyApiMsgT Msg;
                    memset(&Msg, 0, sizeof(Msg));
                    Msg.kind = iKind;
                    Msg.pData = strCachedResponse;
                    NetPrintfCode("lobbyapi: found user '%s' in user list; short-circuiting maddr lookup\n",
                                  pUser->name);
                    pCallback(pLobbyApi, &Msg, pUserData);
                    return 0;
                }
            }
        }
    }

    if (pLobbyApi->iQueueTail >= 32)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: request/response queue overflow\n");
        NetPrintfCode("lobbyapi: request queue overflow; '%c%c%c%c' request discarded\n",
                      ((u32)iKind >> 24) & 0xff, ((u32)iKind >> 16) & 0xff,
                      ((u32)iKind >> 8) & 0xff, (u32)iKind & 0xff);
        return -2;
    }

    const s32 iQueueIndex = pLobbyApi->iQueueTail;
    LobbyCBQueueRefT* pQueueEntry = &pLobbyApi->CallbackQueue[iQueueIndex];
    ++pLobbyApi->iQueueTail;
    memset(pQueueEntry, 0, sizeof(*pQueueEntry));
    pQueueEntry->iKind = iKind;
    pQueueEntry->pCallback = pCallback;
    pQueueEntry->pUserData = pUserData;
    pQueueEntry->iTick = (s32)CommUDPTick(pLobbyApi->net);
    pQueueEntry->iId = pLobbyApi->iCallbackID;
    ++pLobbyApi->iCallbackID;
    if (pLobbyApi->iCallbackID >= 4096)
    {
        pLobbyApi->iCallbackID = 1;
    }
    pQueueEntry->iSeqn = -1;

    char strModifiedRequest[0x300];
    const char* pWireRequest = pRequest;
    if (((u32)iKind == 0x61757468) || ((u32)iKind == 0x61636374) ||
        ((u32)iKind == 0x70617373)) // auth/acct/pass
    {
        TagFieldDupl(strModifiedRequest, sizeof(strModifiedRequest), pLobbyApi->strVersion);
        TagFieldMerge(strModifiedRequest, sizeof(strModifiedRequest), pRequest);

        char strPassword[32];
        char* pEncryptedPassword = &strPassword[1];
        pEncryptedPassword[-1] = '~';
        TagFieldGetString(TagFieldFind(strModifiedRequest, "PASS"), pEncryptedPassword,
                          31, "");
        CryptSSC2StringEncrypt(pEncryptedPassword, 31, pEncryptedPassword,
                               (const u8*)pLobbyApi->skey, 16, 16);
        TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest), "PASS", strPassword);
        pWireRequest = strModifiedRequest;
    }

    if ((u32)iKind == 0x736e6170) // snap
    {
        const s32 iChannel = TagFieldGetNumber(TagFieldFind(pWireRequest, "CHAN"), 0);
        if (((u32)iChannel - 5) <= 3)
        {
            LobbyApiListFlush(pLobbyApi, iChannel);
        }
        pLobbyApi->snapchan = 0;
        ++pLobbyApi->snapopen;
    }

    if ((u32)iKind == 0x6d6f7665) // move
    {
        if (LobbyApiListGetHash(pLobbyApi, 0) != NULL)
        {
            char strRoomName[36];
            TagFieldGetString(TagFieldFind(pWireRequest, "NAME"), strRoomName,
                              sizeof(strRoomName), "");
            if (strRoomName[0] != 0)
            {
                DispListRef* pDisp = LobbyApiListGetDisp(pLobbyApi, 0);
                DispListT* pItem = LobbyApiListFindByName(pLobbyApi, 0, strRoomName);
                if (pItem != NULL)
                {
                    LobbyApiRoomRecordPrefixT* pRoom =
                        (LobbyApiRoomRecordPrefixT*)DispListGet(pDisp, pItem);
                    TagFieldDupl(strModifiedRequest, sizeof(strModifiedRequest), pWireRequest);
                    TagFieldSetNumber(strModifiedRequest, sizeof(strModifiedRequest),
                                      "IDENT", pRoom->iIdent);
                    pWireRequest = strModifiedRequest;
                }
            }
        }
    }

    const s32 iSnoopResult = LobbyApiXenonSnoopRequest(pLobbyApi->pXenon, iKind,
                                                       pWireRequest, pQueueEntry->iId);
    if (iSnoopResult < 0)
    {
        LobbyCBQueueRefT Request;
        _LobbyApiDequeueRequestCallback(pLobbyApi, &Request, iKind);
        return iSnoopResult;
    }
    if (iSnoopResult == 0)
    {
        LobbyApiAriesRequest(pLobbyApi, iKind, pWireRequest, pQueueEntry->iId);
    }
    return pQueueEntry->iId;
}

extern "C" s32 LobbyApiStatus(LobbyApiRefT* pLobbyApi, s32 iSelect, void* pBuf, s32 iBufLen)
{
    // ARTIST 0x82B1AABC onward: signed cmpw compares in this order, not a switch.
    if (iSelect == 0x6578746e) // extn
    {
        return (s32)pLobbyApi->extaddr;
    }
    if (iSelect == 0x686f7374) // host
    {
        if (pLobbyApi->net != NULL)
        {
            return ProtoAriesStatus(pLobbyApi->net, 0x61646472, NULL, 0);
        }
        return 0;
    }
    if (iSelect == 0x696e6174) // inat
    {
        if ((pLobbyApi->extaddr != 0) && (pLobbyApi->ouraddr != 0))
        {
            return pLobbyApi->ouraddr != pLobbyApi->extaddr;
        }
        return 0;
    }
    if (iSelect == 0x6c636e74) // lcnt
    {
        s32 iPopulation = -1;

        if (pLobbyApi->serverStats.iEnabled != 0)
        {
            iPopulation = (s32)(pLobbyApi->serverStats.uUsersInRooms +
                                pLobbyApi->serverStats.uUsersInLobby);
        }
        else
        {
            DispListRef* pDisp = LobbyApiListGetDisp(pLobbyApi, 0);
            if (pDisp != NULL)
            {
                s32 iIndex;

                iPopulation = 0;
                for (iIndex = 0; iIndex < DispListCount(pDisp); iIndex++)
                {
                    iPopulation += ((const LobbyApiRoomRecordPrefixT*)DispListIndex(pDisp, iIndex))
                                       ->iPopulation;
                }
            }
        }
        return iPopulation;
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
        if (pLobbyApi->net != NULL)
        {
            return ProtoAriesStatus(pLobbyApi->net, 0x73656375, pBuf, iBufLen);
        }
        return 0;
    }
    if (iSelect == 0x736c6f74) // slot
    {
        return pLobbyApi->ranknumb;
    }
    if (iSelect == 0x736f636b) // sock
    {
        if (pLobbyApi->net != NULL)
        {
            return ProtoAriesStatus(pLobbyApi->net, 0x736f636b, pBuf, iBufLen);
        }
        return 0;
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
        if ((iSelect == 0x61636374) || (iSelect == 0x75736572)) // acct/user
        {
            ds_strnzcpy((char*)pBuf, pLobbyApi->acctname, iBufLen);
            return 0;
        }
        if (iSelect == 0x70617274) // part
        {
            ds_strnzcpy((char*)pBuf, pLobbyApi->strPartition, iBufLen);
            return 0;
        }
        if (iSelect == 0x70657273) // pers
        {
            ds_strnzcpy((char*)pBuf, pLobbyApi->user.name, iBufLen);
            return 0;
        }
        if (iSelect == 0x73656c66) // self
        {
            if (iBufLen == (s32)sizeof(pLobbyApi->user))
            {
                memcpy(pBuf, &pLobbyApi->user, sizeof(pLobbyApi->user));
                return 0;
            }
            return -1;
        }
        if (iSelect == 0x73657276) // serv
        {
            if (iBufLen == (s32)sizeof(pLobbyApi->serverStats))
            {
                memcpy(pBuf, &pLobbyApi->serverStats, sizeof(pLobbyApi->serverStats));
                return 0;
            }
            return -1;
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

// DecFIGS lobbyapi.c:2446. List lookups stay in their lobbyapilist.c owner.
extern "C" LobbyApiUserT* LobbyApiGetUserInfo(LobbyApiRefT* pLobbyApi, const char* pUserName)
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
    for (pDispItem = static_cast<DispListT*>(HasherEnum(pHash, NULL)); pDispItem != NULL; pDispItem = static_cast<DispListT*>(HasherEnum(pHash, NULL)))
    {
        pUser = static_cast<LobbyApiUserT*>(DispListGet(pDispList, pDispItem));
        if (LobbyNameCmp(pUserName, pUser->name) == 0)
        {
            break;
        }
    }
    return (pDispItem != NULL) ? pUser : NULL;
}

// DecFIGS lobbyapi.c:445 declares void, and the ARTIST async message
// dispatcher and its caller do not use a diagnostic return value.
extern "C" void LobbyApiPrintfCode(LobbyApiRefT* pLobbyApi, const char* pFormat, ...)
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

CGS_STATIC_ASSERT(sizeof(XOVERLAPPED) == 28, "XDK XOVERLAPPED size");
CGS_STATIC_ASSERT(sizeof(XUSER_CONTEXT) == 8, "XDK XUSER_CONTEXT size");
CGS_STATIC_ASSERT(sizeof(XSESSION_SEARCHRESULT) == 92,
                  "XDK XSESSION_SEARCHRESULT stride");
CGS_STATIC_ASSERT(offsetof(XSESSION_SEARCHRESULT, info) +
                  offsetof(XSESSION_INFO, hostAddress) +
                  offsetof(XNADDR, abEnet) == 0x12,
                  "XDK XNADDR abEnet ARTIST offset");

static const s32 KI_LOBBY_XENON_MEMID = 0x6c617070; // lapp

static s32 _LobbyApiXenonApplyFilter(LobbyApiXenonRefT* pXenon, s32 iKind,
                                     const char* pField, const char* pRequest,
                                     s32 iFilterAction, s32 iCallbackID)
{
    char strProfane[32];
    memset(strProfane, 0, sizeof(strProfane));
    const char* pConfig = (const char*)LobbyApiInfo(pXenon->pLobbyApi, 0x636f6e66); // conf
    TagFieldGetString(TagFieldFind(pConfig, "PROFANE_STRING"), strProfane,
                      sizeof(strProfane), "");
    ProtoFilterControl(pXenon->pProtoFilter, 0x70737472, 0, 0, strProfane); // pstr
    ProtoFilterApplyFilter(pXenon->pProtoFilter, iFilterAction,
                           pXenon->strFilterText);

    char strModifiedRequest[1024];
    TagFieldDupl(strModifiedRequest, sizeof(strModifiedRequest), pRequest);
    TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest), pField,
                      pXenon->strFilterText);
    const char* pWireRequest = strModifiedRequest;

    if ((u32)iKind == 0x726f6f6d) // room
    {
        char strCategory[32];
        char strName[32];
        char strQualifiedName[64];
        TagFieldGetString(TagFieldFind(strModifiedRequest, "CAT"),
                          strCategory, sizeof(strCategory), "");
        TagFieldGetString(TagFieldFind(strModifiedRequest, "NAME"),
                          strName, sizeof(strName), "");
        ds_snzprintf(strQualifiedName, sizeof(strQualifiedName), "%s.%s",
                     strCategory, strName);

        char strRoomRequest[256];
        TagFieldDupl(strRoomRequest, sizeof(strRoomRequest), strModifiedRequest);
        TagFieldSetString(strRoomRequest, sizeof(strRoomRequest), "NAME",
                          strQualifiedName);
        TagFieldDelete(strRoomRequest, "CAT");
        pWireRequest = strRoomRequest;
        LobbyApiAriesRequest(pXenon->pLobbyApi, iKind, pWireRequest, iCallbackID);
        return 0;
    }

    LobbyApiAriesRequest(pXenon->pLobbyApi, iKind, pWireRequest, iCallbackID);
    return 0;
}

static s32 _LobbyApiXenonQueueFilter(LobbyApiXenonRefT* pXenon, s32 iKind,
                                     const char* pRequest, const char* pField,
                                     s32 iFilterAction, s32 iCallbackID)
{
    s32 iSlot = 0;
    while ((iSlot < 2) && pXenon->aFilterRequests[iSlot].bPending)
    {
        ++iSlot;
    }

    if (iSlot >= 2)
    {
        NetPrintfCode("lobbyapi: error initiating xenon string verification - text will be squelched\n");
        _LobbyApiXenonApplyFilter(pXenon, iKind, pField, pRequest, 1, iCallbackID);
        return 1;
    }

    LobbyApiXenonFilterRequestT* pRequestState = &pXenon->aFilterRequests[iSlot];
    pRequestState->iCallbackID = iCallbackID;
    pRequestState->iKind = iKind;
    TagFieldDupl(pRequestState->strRequest, sizeof(pRequestState->strRequest), pRequest);
    ds_strnzcpy(pRequestState->strField, pField, sizeof(pRequestState->strField));
    pRequestState->bSquelchOnError = (u8)iFilterAction;

    TagFieldGetString(TagFieldFind(pRequest, pField), pXenon->strFilterText,
                      sizeof(pXenon->strFilterText), "");
    NetPrintfCode("lobbyapixenon: [%d] validating field %s in '%c%c%c%c' request\n",
                  iSlot, pField, ((u32)iKind >> 24) & 0xff,
                  ((u32)iKind >> 16) & 0xff, ((u32)iKind >> 8) & 0xff,
                  (u32)iKind & 0xff);
    const s32 iRequestResult = ProtoFilterRequest(
        pXenon->pProtoFilter, pXenon->strFilterText,
        &pRequestState->iRequest);
    if (iRequestResult != -1)
    {
        NetPrintfCode("lobbyapi: error initiating xenon string verification - text will be squelched\n");
        _LobbyApiXenonApplyFilter(pXenon, iKind, pField, pRequest, 1, iCallbackID);
    }
    else
    {
        pRequestState->bPending = 1;
    }
    return 1;
}

static s32 _LobbyApiXenonSearch(LobbyApiXenonRefT* pXenon, s32 iKind,
                                const char* pRequest, s32 iCallbackID)
{
    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    if (pSearch->bPending != 0)
    {
        return 0;
    }

    const char* pConfig = (const char*)LobbyApiInfo(pXenon->pLobbyApi,
                                                    0x636f6e66); // conf
    const char* pMachint = TagFieldFind(pConfig, "MACHINT");
    const s32 iMaxResults = TagFieldGetNumber(pMachint, 5);
    if ((iMaxResults == 0) || (TagFieldFind(pRequest, "MACHINT") != NULL))
    {
        return 0;
    }

    const s32 iRequestMode = TagFieldGetNumber(TagFieldFind(pRequest, "XNMODE"), 0);
    const s32 iMode = TagFieldGetNumber(TagFieldFind(pConfig, "XNMODE"), iRequestMode);
    const s32 iRequestProcedure = TagFieldGetNumber(
        TagFieldFind(pRequest, "XNPROC"), 0);
    const s32 iProcedure = TagFieldGetNumber(TagFieldFind(pConfig, "XNPROC"),
                                             iRequestProcedure);
    const s32 bRank = (TagFieldGetNumber(TagFieldFind(pRequest, "XNRANK"), 1) != 0);
    s32 iContextCount = TagFieldGetNumber(TagFieldFind(pRequest, "XNCONTEXTS"), 0);
    if (iContextCount > 10)
    {
        NetPrintfCode("lobbyapixenon: clamping %d contexts to max %d\n",
                      iContextCount, 10);
        iContextCount = 10;
    }

    ds_strnzcpy(pSearch->strRequest, pRequest, sizeof(pSearch->strRequest));
    char strUserName[16];
    LobbyApiStatus(pXenon->pLobbyApi, 0x70657273, strUserName, sizeof(strUserName));
    const s32 iUserIndex = NetConnQuery(strUserName, 0);
    if (iUserIndex < 0)
    {
        NetPrintfCode("lobbyapixenon: unable to dereference user index for session search - user not currently logged in?\n");
        return 0;
    }

    DWORD uRequiredBufferSize = 0;
    const DWORD uSearchResult = XSessionSearch(
        (DWORD)iProcedure, (DWORD)iUserIndex, (DWORD)iMaxResults,
        0, 0, 0, NULL, &uRequiredBufferSize, NULL, NULL);
    if ((uSearchResult != ERROR_INSUFFICIENT_BUFFER) ||
        (uRequiredBufferSize == 0))
    {
        NetPrintfCode("lobbyapixenon: XSessionSearch() failed: %s\n",
                      DirtyErrGetName((s32)uSearchResult));
        return 0;
    }

    if (uRequiredBufferSize != pSearch->uResultsBufferSize)
    {
        if (pSearch->pResultsBuffer != NULL)
        {
            NetPrintfCode("lobbyapixenon: freeing old search buffer (size=%d)\n",
                          pSearch->uResultsBufferSize);
            DirtyMemFree(pSearch->pResultsBuffer, KI_LOBBY_XENON_MEMID,
                         pXenon->iMemGroup);
        }
        NetPrintfCode("lobbyapixenon: allocating new search buffer (size=%d)\n",
                      uRequiredBufferSize);
        pSearch->pResultsBuffer = DirtyMemAlloc(
            (s32)uRequiredBufferSize, KI_LOBBY_XENON_MEMID, pXenon->iMemGroup);
        pSearch->uResultsBufferSize = uRequiredBufferSize;
    }
    memset(pSearch->pResultsBuffer, 0, pSearch->uResultsBufferSize);

    if (iContextCount <= 0)
    {
        iContextCount = 2;
        pSearch->aContexts[0].uContextID = 0x800a;
        pSearch->aContexts[0].uValue = (u32)!bRank;
        pSearch->aContexts[1].uContextID = 0x800b;
        pSearch->aContexts[1].uValue = (u32)iMode;
    }
    else
    {
        for (s32 iContext = 0; iContext < iContextCount; ++iContext)
        {
            char strContextName[32];
            ds_snzprintf(strContextName, sizeof(strContextName),
                         "XNCONTEXTID%d", iContext);
            pSearch->aContexts[iContext].uContextID = (u32)TagFieldGetNumber(
                TagFieldFind(pRequest, strContextName), 0);
            ds_snzprintf(strContextName, sizeof(strContextName),
                         "XNCONTEXTVALUE%d", iContext);
            pSearch->aContexts[iContext].uValue = (u32)TagFieldGetNumber(
                TagFieldFind(pRequest, strContextName), 0);
        }
    }

    const DWORD uStartResult = XSessionSearch(
        (DWORD)iProcedure, (DWORD)iUserIndex, (DWORD)iMaxResults,
        0, (WORD)iContextCount, NULL,
        (PXUSER_CONTEXT)pSearch->aContexts,
        &pSearch->uResultsBufferSize,
        (PXSESSION_SEARCHRESULT_HEADER)pSearch->pResultsBuffer,
        (PXOVERLAPPED)pSearch->aOverlapped);
    if (uStartResult != ERROR_IO_PENDING)
    {
        NetPrintfCode("lobbyapixenon: XSessionSearch() failed: %s\n",
                      DirtyErrGetName((s32)uStartResult));
        return 0;
    }

    NetPrintfCode("lobbyapixenon: search started\n");
    pSearch->iKind = iKind;
    pSearch->iCallbackID = iCallbackID;
    pSearch->bPending = 1;
    return 1;
}

static s32 _LobbyApiXenonSnoopMessageRequest(LobbyApiXenonRefT* pXenon,
                                              const char* pRequest,
                                              s32 iCallbackID)
{
    const u32 uAttributes = (u32)TagFieldGetFlags(TagFieldFind(pRequest, "ATTR"), 0);
    if ((uAttributes & 8) == 0)
    {
        return 0;
    }
    if ((uAttributes & 0x4000) != 0)
    {
        return 0;
    }

    BOOL bPrivilege = FALSE;
    if (XUserCheckPrivilege(0xff, (XPRIVILEGE_TYPE)0xfc, &bPrivilege) != ERROR_SUCCESS)
    {
        NetPrintfCode("lobbyapixenon: error trying to retrieve communications privilege\n");
        return 0;
    }
    if (!bPrivilege)
    {
        NetPrintfCode("lobbyapixenon: squelching message as user does not have communications privilege\n");
        return -1;
    }

    const char* pConfig = (const char*)LobbyApiInfo(pXenon->pLobbyApi,
                                                    0x636f6e66); // conf
    if (TagFieldGetNumber(TagFieldFind(pConfig, "XNFILT"), 1) == 0)
    {
        return 0;
    }
    return _LobbyApiXenonQueueFilter(pXenon, 0x6d657367, pRequest,
                                     "TEXT", 1, iCallbackID); // msg
}

static s32 _LobbyApiXenonSnoopRoomRequest(LobbyApiXenonRefT* pXenon,
                                           const char* pRequest,
                                           s32 iCallbackID)
{
    if (TagFieldGetNumber(TagFieldFind(pRequest, "IGNPROFANE"), 0) == 1)
    {
        return 0;
    }

    char strModifiedRequest[256];
    const char* pWireRequest = pRequest;
    if (TagFieldFind(pRequest, "CAT") == NULL)
    {
        TagFieldDupl(strModifiedRequest, sizeof(strModifiedRequest), pRequest);
        char strQualifiedName[64];
        TagFieldGetString(TagFieldFind(strModifiedRequest, "NAME"),
                          strQualifiedName, sizeof(strQualifiedName), "");
        char* pSeparator = strchr(strQualifiedName, '.');
        if (pSeparator != NULL)
        {
            *pSeparator = '\0';
            TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest),
                              "CAT", strQualifiedName);
            TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest),
                              "NAME", pSeparator + 1);
            pWireRequest = strModifiedRequest;
        }
    }
    return _LobbyApiXenonQueueFilter(pXenon, 0x726f6f6d, pWireRequest,
                                     "NAME", 2, iCallbackID); // room
}

extern "C" LobbyApiXenonRefT* LobbyApiXenonCreate(LobbyApiRefT* pLobbyApi)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    LobbyApiXenonRefT* pXenon = (LobbyApiXenonRefT*)DirtyMemAlloc(
        sizeof(*pXenon), KI_LOBBY_XENON_MEMID, iMemGroup);
    if (pXenon == NULL)
    {
        NetPrintfCode("lobbyapixenon: unable to allocate module state\n");
        return NULL;
    }

    memset(pXenon, 0, sizeof(*pXenon));
    pXenon->iMemGroup = iMemGroup;
    pXenon->pLobbyApi = pLobbyApi;
    pXenon->pProtoFilter = ProtoFilterCreate();
    return pXenon;
}

extern "C" void LobbyApiXenonDestroy(LobbyApiXenonRefT* pXenon)
{
    if (pXenon->pProtoFilter != NULL)
    {
        ProtoFilterDestroy(pXenon->pProtoFilter);
    }
    if (pXenon->Search.pResultsBuffer != NULL)
    {
        DirtyMemFree(pXenon->Search.pResultsBuffer, KI_LOBBY_XENON_MEMID,
                     pXenon->iMemGroup);
    }
    DirtyMemFree(pXenon, KI_LOBBY_XENON_MEMID, pXenon->iMemGroup);
}

extern "C" void LobbyApiXenonDisconnect(LobbyApiXenonRefT* pXenon)
{
    if (pXenon->pProtoFilter != NULL)
    {
        ProtoFilterRequestCancel(pXenon->pProtoFilter, -1);
    }
    memset(pXenon->aFilterRequests, 0, sizeof(pXenon->aFilterRequests));
    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    if (pSearch->bPending != 0)
    {
        if (XCancelOverlapped((PXOVERLAPPED)pSearch->aOverlapped) != 0)
        {
            NetPrintfCode("lobbyapixenon: error cancelling overlapped operation\n");
        }
        pSearch->bPending = 0;
    }
    // ARTIST 82B31F58 clears the native trailing state from the Search base.
    memset(pSearch, 0, 0x860);
}

extern "C" s32 LobbyApiXenonSnoopRequest(LobbyApiXenonRefT* pXenon, s32 iKind,
                                           const char* pRequest, s32 iCallbackID)
{
    if (((u32)iKind == 0x6771776b) || ((u32)iKind == 0x67737461)) // gqwk/gsta
    {
        return _LobbyApiXenonSearch(pXenon, iKind, pRequest, iCallbackID);
    }
    if ((u32)iKind == 0x6d657367) // msg
    {
        return _LobbyApiXenonSnoopMessageRequest(pXenon, pRequest, iCallbackID);
    }
    if ((u32)iKind == 0x726f6f6d) // room
    {
        return _LobbyApiXenonSnoopRoomRequest(pXenon, pRequest, iCallbackID);
    }
    return 0;
}

static s32 _LobbyApiXenonSnoopMessageResponse(LobbyApiXenonRefT* pXenon,
                                               const char* pData)
{
    BOOL bMuted = FALSE;
    if (((u32)TagFieldGetFlags(TagFieldFind(pData, "F"), 0) & 8) != 0)
    {
        char strUserName[16];
        LobbyApiStatus(pXenon->pLobbyApi, 0x70657273,
                       strUserName, sizeof(strUserName)); // pers
        const s32 iUserIndex = NetConnQuery(strUserName, 0);
        if (iUserIndex >= 0)
        {
            BOOL bPrivilege = FALSE;
            if (XUserCheckPrivilege(0xff, (XPRIVILEGE_TYPE)0xfc,
                                    &bPrivilege) != ERROR_SUCCESS)
            {
                NetPrintfCode("lobbyapixenon: error trying to retrieve communications privilege\n");
            }
            else
            {
                bMuted = (bPrivilege == FALSE);
            }
            if (!bMuted)
            {
                XUID xuidRemoteTalker = 0;
                TagFieldGetBinary(TagFieldFind(pData, "U"),
                                  &xuidRemoteTalker, sizeof(xuidRemoteTalker));
                XUserMuteListQuery((DWORD)iUserIndex, xuidRemoteTalker, &bMuted);
            }
        }
    }

    if (bMuted)
    {
        char strUserName[16];
        TagFieldGetString(TagFieldFind(pData, "N"), strUserName,
                          sizeof(strUserName), "");
        NetPrintfCode("lobbyapi: muting message from user %s\n", strUserName);
    }
    return bMuted ? 1 : 0;
}

extern "C" s32 LobbyApiXenonSnoopResponse(LobbyApiXenonRefT* pXenon,
                                            s32 iKind, s32 iCode,
                                            const char* pData)
{
    (void)iCode;
    if ((u32)iKind == 0x2b6d7367) // +msg
    {
        return _LobbyApiXenonSnoopMessageResponse(pXenon, pData);
    }
    return 0;
}

extern "C" s32 LobbyApiXenonUpdate(LobbyApiXenonRefT* pXenon)
{
    s32 iResult = 0;
    for (s32 iIndex = 0; iIndex < 2; ++iIndex)
    {
        LobbyApiXenonFilterRequestT* pRequest = &pXenon->aFilterRequests[iIndex];
        if (pRequest->bPending != 0)
        {
            const s32 iFilterResult = ProtoFilterResult(
                pXenon->pProtoFilter, pRequest->iRequest);
            if (iFilterResult != -1)
            {
                NetPrintfCode("lobbyapixenon: [%d] message validation complete\n",
                              iIndex);
                const s32 iAction = (iFilterResult != 0)
                    ? pRequest->bSquelchOnError : 0;
                _LobbyApiXenonApplyFilter(pXenon, pRequest->iKind,
                                          pRequest->strField,
                                          pRequest->strRequest, iAction,
                                          pRequest->iCallbackID);
                pRequest->bPending = 0;
            }
        }
    }

    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    if (pSearch->bPending != 0)
    {
        const DWORD uSearchStatus = XGetOverlappedExtendedError(
            (PXOVERLAPPED)pSearch->aOverlapped);
        if (uSearchStatus != ERROR_IO_INCOMPLETE)
        {
            NetPrintfCode("lobbyapixenon: search complete\n");
            XSESSION_SEARCHRESULT_HEADER* pResults =
                (XSESSION_SEARCHRESULT_HEADER*)pSearch->pResultsBuffer;
            const s32 iResultCount = (s32)pResults->dwSearchResults;
            if (iResultCount >= 0)
            {
                TagFieldPrintf(pSearch->strRequest,
                               sizeof(pSearch->strRequest), "~MACHINT=");
                for (s32 iIndex = 0; iIndex < iResultCount; ++iIndex)
                {
                    char strMachineAddress[16];
                    const BYTE* pEthernet =
                        pResults->pResults[iIndex].info.hostAddress.abEnet;
                    ds_snzprintf(strMachineAddress, sizeof(strMachineAddress),
                                 "$%02x%02x%02x%02x%02x%02x",
                                 pEthernet[0], pEthernet[1], pEthernet[2],
                                 pEthernet[3], pEthernet[4], pEthernet[5]);
                    TagFieldPrintf(pSearch->strRequest,
                                   sizeof(pSearch->strRequest), ",%s",
                                   strMachineAddress);
                }
            }
            LobbyApiAriesRequest(pXenon->pLobbyApi, pSearch->iKind,
                                 pSearch->strRequest, pSearch->iCallbackID);
            iResult = 0;
            pSearch->bPending = 0;
        }
    }
    return iResult;
}
