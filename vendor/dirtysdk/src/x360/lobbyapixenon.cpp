// The Xenon (X360) lobby layer is its own unit in ARTIST, not part of lobbyapi.c: its functions sit at
// 0x82B31760..0x82B3216C (LobbyApiXenonCreate 0x82B31E00, SnoopRequest 0x82B31F70, Update 0x82B32008),
// while lobbyapi.c's run 0x82B1A8D8..0x82B1D19C and call SnoopRequest out of line (0x82B1C054 in
// LobbyApiSuspend). Compiled with lobbyapi.c the XDK folds that call away. DecFIGS has no entry for
// this unit (its lobbyapi.c calls LobbyApiPS3SnoopRequest at the same place).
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
    // ARTIST 0x82B31F80..0x82B31FB8 compares iKind signed (cmpw); the second search kind loads 0x67736561 (gsea) at 0x82B31F8C.
    if ((iKind == 0x6771776b) || (iKind == 0x67736561)) // gqwk/gsea
    {
        return _LobbyApiXenonSearch(pXenon, iKind, pRequest, iCallbackID);
    }
    if (iKind == 0x6d657367) // msg
    {
        return _LobbyApiXenonSnoopMessageRequest(pXenon, pRequest, iCallbackID);
    }
    if (iKind == 0x726f6f6d) // room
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
    for (u32 iIndex = 0; iIndex < sizeof(pXenon->aFilterRequests) / sizeof(pXenon->aFilterRequests[0]); ++iIndex)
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
            const s32 iResultCount = (s32)((XSESSION_SEARCHRESULT_HEADER*)pSearch->pResultsBuffer)->dwSearchResults;
            if (iResultCount >= 0)
            {
                TagFieldPrintf(pSearch->strRequest,
                               sizeof(pSearch->strRequest), "~MACHINT=");
                for (s32 iIndex = 0; iIndex < iResultCount; ++iIndex)
                {
                    char strMachineAddress[16];
                    const BYTE* pEthernet =
                        ((XSESSION_SEARCHRESULT_HEADER*)pSearch->pResultsBuffer)->pResults[iIndex].info.hostAddress.abEnet;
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
