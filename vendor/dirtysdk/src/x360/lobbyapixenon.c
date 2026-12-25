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
#include "netconn.h"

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
s32 NetConnQuery(const char* pDevice, NetConfigRecT* pList, s32 iSize);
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
void LobbyApiXenonUpdate(LobbyApiXenonRefT* pXenon);
void LobbyApiAriesRequest(LobbyApiRefT* pLobbyApi, s32 iKind,
                          const char* pRequest, s32 iCallbackID);
void LobbyApiPrintfCode(LobbyApiRefT* pLobbyApi, const char* pFormat, ...);
void PingManagerUpdate(PingManagerRefT* pPingManager);
PingManagerRefT* PingManagerCreate(s32 iCapacity);
void PingManagerDestroy(PingManagerRefT* pPingManager);
s32 PingManagerPingServer(PingManagerRefT* pPingManager, u32 uAddress,
                          void (*pCallback)(void*, u32, void*), void* pUserData);
const char* SocketInAddrGetText(u32 uAddress);

CGS_STATIC_ASSERT(sizeof(XOVERLAPPED) == 28, "XDK XOVERLAPPED size");
CGS_STATIC_ASSERT(sizeof(XUSER_CONTEXT) == 8, "XDK XUSER_CONTEXT size");
CGS_STATIC_ASSERT(sizeof(XSESSION_SEARCHRESULT) == 92,
                  "XDK XSESSION_SEARCHRESULT stride");
CGS_STATIC_ASSERT(offsetof(XSESSION_SEARCHRESULT, info) +
                  offsetof(XSESSION_INFO, hostAddress) +
                  offsetof(XNADDR, abEnet) == 0x12,
                  "XDK XNADDR abEnet ARTIST offset");

// ARTIST 0x82B314A8.
static void _LobbyApiXenonApplyFilter(LobbyApiXenonRefT* pXenon, s32 iKind, const char* pField, const char* pRequest,
                                      s32 iFilterAction, s32 iCallbackID)
{
    char strProfane[32] = "";
    char strRequest[1024];
    char strRoomRequest[256];
    const char* pWireRequest;

    TagFieldGetString(TagFieldFind((const char*)LobbyApiInfo(pXenon->pLobbyApi, 'conf'), "PROFANE_STRING"), strProfane,
                      sizeof(strProfane), "");
    ProtoFilterControl(pXenon->pProtoFilter, 'pstr', 0, 0, strProfane);
    ProtoFilterApplyFilter(pXenon->pProtoFilter, iFilterAction, pXenon->strFilterText);
    TagFieldDupl(strRequest, sizeof(strRequest), pRequest);
    TagFieldSetString(strRequest, sizeof(strRequest), pField, pXenon->strFilterText);
    pWireRequest = strRequest;

    // a room is known to the server as "category.name"
    if (iKind == 'room')
    {
        char strCategory[32];
        char strName[32];
        char strQualifiedName[64];
        TagFieldGetString(TagFieldFind(strRequest, "CAT"), strCategory, sizeof(strCategory), "");
        TagFieldGetString(TagFieldFind(strRequest, "NAME"), strName, sizeof(strName), "");
        ds_snzprintf(strQualifiedName, sizeof(strQualifiedName), "%s.%s", strCategory, strName);
        TagFieldDupl(strRoomRequest, sizeof(strRoomRequest), strRequest);
        TagFieldSetString(strRoomRequest, sizeof(strRoomRequest), "NAME", strQualifiedName);
        TagFieldDelete(strRoomRequest, "CAT");
        pWireRequest = strRoomRequest;
    }
    LobbyApiAriesRequest(pXenon->pLobbyApi, iKind, pWireRequest, iCallbackID);
}

// ARTIST 0x82B31638.
static s32 _LobbyApiXenonQueueFilter(LobbyApiXenonRefT* pXenon, s32 iKind, const char* pRequest, const char* pField,
                                     s32 iFilterAction, s32 iCallbackID)
{
    u32 uSlot;
    for (uSlot = 0; uSlot < 2; ++uSlot)
    {
        LobbyApiXenonFilterRequestT* pFilter = &pXenon->aFilterRequests[uSlot];
        if (pFilter->bPending == 0)
        {
            pFilter->iCallbackID = iCallbackID;
            TagFieldDupl(pFilter->strRequest, sizeof(pFilter->strRequest), pRequest);
            ds_strnzcpy(pFilter->strField, pField, sizeof(pFilter->strField));
            pFilter->iKind = iKind;
            pFilter->bSquelchOnError = (u8)iFilterAction;
            TagFieldGetString(TagFieldFind(pRequest, pField), pXenon->strFilterText, sizeof(pXenon->strFilterText), "");
            NetPrintfCode("lobbyapixenon: [%d] validating field %s in '%c%c%c%c' request\n", uSlot, pField,
                          (u8)(iKind >> 24), (u8)(iKind >> 16), (u8)(iKind >> 8), (u8)iKind);
            if (ProtoFilterRequest(pXenon->pProtoFilter, pXenon->strFilterText, &pFilter->iRequest) == -1)
            {
                pFilter->bPending = 1;
                return 1;
            }
            break;
        }
    }
    NetPrintfCode("lobbyapi: error initiating xenon string verification - text will be squelched\n");
    _LobbyApiXenonApplyFilter(pXenon, iKind, pField, pRequest, 1, iCallbackID);
    return 1;
}

// Expanded in LobbyApiXenonUpdate (0x82B32018..0x82B32098). Its text (0x82F82E08) comes before those of the search function
// in the string block, so it was a function of its own; the name is ours.
static void _LobbyApiXenonUpdateFilters(LobbyApiXenonRefT* pXenon)
{
    u32 uSlot;
    for (uSlot = 0; uSlot < 2; ++uSlot)
    {
        LobbyApiXenonFilterRequestT* pFilter = &pXenon->aFilterRequests[uSlot];
        if (pFilter->bPending != 0)
        {
            s32 iResult = ProtoFilterResult(pXenon->pProtoFilter, pFilter->iRequest);
            if (iResult != -1)
            {
                NetPrintfCode("lobbyapixenon: [%d] message validation complete\n", uSlot);
                _LobbyApiXenonApplyFilter(pXenon, pFilter->iKind, pFilter->strField, pFilter->strRequest,
                                          (iResult != 0) ? pFilter->bSquelchOnError : 0, pFilter->iCallbackID);
                pFilter->bPending = 0;
            }
        }
    }
}

// Expanded twice in _LobbyApiXenonSearch (0x82B317D8..0x82B3184C): the request and the server configuration are searched with
// one copy of the tag text (0x82F82E4C, 0x82F82E54), so the tag is a parameter. The name is ours.
static s32 _LobbyApiXenonGetSetting(LobbyApiXenonRefT* pXenon, const char* pRequest, const char* pTag, s32 iDefault)
{
    iDefault = TagFieldGetNumber(TagFieldFind(pRequest, pTag), iDefault);
    return TagFieldGetNumber(TagFieldFind((const char*)LobbyApiInfo(pXenon->pLobbyApi, 'conf'), pTag), iDefault);
}

// ARTIST 0x82B31760.
static s32 _LobbyApiXenonSearch(LobbyApiXenonRefT* pXenon, s32 iKind, const char* pRequest, s32 iCallbackID)
{
    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    s32 iMaxResults;
    s32 iMode;
    s32 iProcedure;
    s32 bRank;
    s32 iContextCount;
    s32 iUserIndex;
    DWORD uBufferSize;
    char strUserName[16];

    if (pSearch->bPending != 0)
    {
        return 0;
    }
    iMaxResults = TagFieldGetNumber(TagFieldFind((const char*)LobbyApiInfo(pXenon->pLobbyApi, 'conf'), "MACHINT"), 5);
    if ((iMaxResults == 0) || (TagFieldFind(pRequest, "MACHINT") != NULL))
    {
        return 0;
    }
    iMode = _LobbyApiXenonGetSetting(pXenon, pRequest, "XNMODE", 0);
    iProcedure = _LobbyApiXenonGetSetting(pXenon, pRequest, "XNPROC", 0);
    if ((bRank = TagFieldGetNumber(TagFieldFind(pRequest, "XNRANK"), 1)) != 0)
    {
        bRank = 1;
    }
    iContextCount = TagFieldGetNumber(TagFieldFind(pRequest, "XNCONTEXTS"), 0);
    if (iContextCount > 10)
    {
        NetPrintfCode("lobbyapixenon: clamping %d contexts to max %d\n", iContextCount, 10);
        iContextCount = 10;
    }
    ds_strnzcpy(pSearch->strRequest, pRequest, sizeof(pSearch->strRequest));

    LobbyApiStatus(pXenon->pLobbyApi, 'pers', strUserName, sizeof(strUserName));
    if ((iUserIndex = NetConnQuery(strUserName, NULL, 0)) >= 0)
    {
        DWORD uResult = XSessionSearch(iProcedure, iUserIndex, iMaxResults, 0, 0, NULL, NULL, &uBufferSize, NULL, NULL);
        if ((uResult == ERROR_INSUFFICIENT_BUFFER) && (uBufferSize != 0))
        {
            if (uBufferSize != pSearch->uResultsBufferSize)
            {
                if (pSearch->pResultsBuffer != NULL)
                {
                    NetPrintfCode("lobbyapixenon: freeing old search buffer (size=%d)\n", pSearch->uResultsBufferSize);
                    DirtyMemFree(pSearch->pResultsBuffer, 'lapp', pXenon->iMemGroup);
                }
                NetPrintfCode("lobbyapixenon: allocating new search buffer (size=%d)\n", uBufferSize);
                pSearch->pResultsBuffer = DirtyMemAlloc(uBufferSize, 'lapp', pXenon->iMemGroup);
                pSearch->uResultsBufferSize = uBufferSize;
            }
            memset(pSearch->pResultsBuffer, 0, pSearch->uResultsBufferSize);

            if (iContextCount > 0)
            {
                s32 iContext;
                for (iContext = 0; iContext < iContextCount; ++iContext)
                {
                    char strTag[32];
                    ds_snzprintf(strTag, sizeof(strTag), "XNCONTEXTID%d", iContext);
                    pSearch->aContexts[iContext].uContextID = TagFieldGetNumber(TagFieldFind(pRequest, strTag), 0);
                    ds_snzprintf(strTag, sizeof(strTag), "XNCONTEXTVALUE%d", iContext);
                    pSearch->aContexts[iContext].uValue = TagFieldGetNumber(TagFieldFind(pRequest, strTag), 0);
                }
            }
            else
            {
                pSearch->aContexts[0].uContextID = X_CONTEXT_GAME_TYPE;
                pSearch->aContexts[0].uValue = !bRank;
                pSearch->aContexts[1].uContextID = X_CONTEXT_GAME_MODE;
                pSearch->aContexts[1].uValue = iMode;
                iContextCount = 2;
            }

            uResult = XSessionSearch(iProcedure, iUserIndex, iMaxResults, 0, (WORD)iContextCount, NULL,
                                     (PXUSER_CONTEXT)pSearch->aContexts, &pSearch->uResultsBufferSize,
                                     (PXSESSION_SEARCHRESULT_HEADER)pSearch->pResultsBuffer, (PXOVERLAPPED)pSearch->aOverlapped);
            if (uResult == ERROR_IO_PENDING)
            {
                NetPrintfCode("lobbyapixenon: search started\n");
                pSearch->iKind = iKind;
                pSearch->iCallbackID = iCallbackID;
                pSearch->bPending = 1;
                return 1;
            }
        }
        else
        {
            NetPrintfCode("lobbyapixenon: XSessionSearch() failed: %s\n", DirtyErrGetName(uResult));
        }
    }
    else
    {
        NetPrintfCode("lobbyapixenon: unable to dereference user index for session search - user not currently logged in?\n");
    }
    return 0;
}

// Expanded in LobbyApiXenonUpdate (0x82B3209C..0x82B32160), for the same reason (0x82F82FEC..0x82F83028); the name is ours.
static void _LobbyApiXenonUpdateSearch(LobbyApiXenonRefT* pXenon)
{
    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    if (pSearch->bPending != 0)
    {
        if (XGetOverlappedExtendedError((PXOVERLAPPED)pSearch->aOverlapped) != ERROR_IO_INCOMPLETE)
        {
            s32 iCount;
            s32 iResult;
            NetPrintfCode("lobbyapixenon: search complete\n");
            if ((iCount = ((XSESSION_SEARCHRESULT_HEADER*)pSearch->pResultsBuffer)->dwSearchResults) >= 0)
            {
                TagFieldPrintf(pSearch->strRequest, sizeof(pSearch->strRequest), "~MACHINT=");
                for (iResult = 0; iResult < iCount; ++iResult)
                {
                    char strMachine[16];
                    XNADDR* pAddr = &((XSESSION_SEARCHRESULT_HEADER*)pSearch->pResultsBuffer)->pResults[iResult].info.hostAddress;
                    ds_snzprintf(strMachine, sizeof(strMachine), "$%02x%02x%02x%02x%02x%02x", pAddr->abEnet[0], pAddr->abEnet[1],
                                 pAddr->abEnet[2], pAddr->abEnet[3], pAddr->abEnet[4], pAddr->abEnet[5]);
                    TagFieldPrintf(pSearch->strRequest, sizeof(pSearch->strRequest), ",%s", strMachine);
                }
            }
            LobbyApiAriesRequest(pXenon->pLobbyApi, pSearch->iKind, pSearch->strRequest, pSearch->iCallbackID);
            pSearch->bPending = 0;
        }
    }
}

// Expanded in LobbyApiXenonDisconnect (0x82B31F18..0x82B31F58); its text (0x82F8302C) comes before those of the functions
// below. The name is ours.
static void _LobbyApiXenonCancelSearch(LobbyApiXenonRefT* pXenon)
{
    LobbyApiXenonSearchStateT* pSearch = &pXenon->Search;
    if (pSearch->bPending != 0)
    {
        if (XCancelOverlapped((PXOVERLAPPED)pSearch->aOverlapped) != 0)
        {
            NetPrintfCode("lobbyapixenon: error cancelling overlapped operation\n");
        }
        pSearch->bPending = 0;
    }
    // ARTIST 0x82B31F58 clears from the search state to the end of the module.
    memset(pSearch, 0, 0x860);
}

// ARTIST 0x82B31AD8.
static s32 _LobbyApiXenonSnoopMessageRequest(LobbyApiXenonRefT* pXenon, const char* pRequest, s32 iCallbackID)
{
    BOOL bPrivilege;
    if ((TagFieldGetFlags(TagFieldFind(pRequest, "ATTR"), 0) & 8) == 0)
    {
        return 0;
    }
    if ((TagFieldGetFlags(TagFieldFind(pRequest, "ATTR"), 0) & 0x4000) != 0)
    {
        return 0;
    }
    if (XUserCheckPrivilege(XUSER_INDEX_ANY, XPRIVILEGE_COMMUNICATIONS, &bPrivilege) != ERROR_SUCCESS)
    {
        NetPrintfCode("lobbyapixenon: error trying to retrieve communications privilege\n");
        return 0;
    }
    if (!bPrivilege)
    {
        NetPrintfCode("lobbyapixenon: squelching message as user does not have communications privilege\n");
        return -1;
    }
    if (TagFieldGetNumber(TagFieldFind((const char*)LobbyApiInfo(pXenon->pLobbyApi, 'conf'), "XNFILT"), 1) == 0)
    {
        return 0;
    }
    return _LobbyApiXenonQueueFilter(pXenon, 'mesg', pRequest, "TEXT", 1, iCallbackID);
}

// ARTIST 0x82B31BD0.
static s32 _LobbyApiXenonSnoopRoomRequest(LobbyApiXenonRefT* pXenon,
                                           const char* pRequest,
                                           s32 iCallbackID)
{
    char strModifiedRequest[256];
    if (TagFieldGetNumber(TagFieldFind(pRequest, "IGNPROFANE"), 0) == 1)
    {
        return 0;
    }

    if (TagFieldFind(pRequest, "CAT") == NULL)
    {
        char strQualifiedName[64];
        char* pSeparator;
        TagFieldDupl(strModifiedRequest, sizeof(strModifiedRequest), pRequest);
        TagFieldGetString(TagFieldFind(strModifiedRequest, "NAME"),
                          strQualifiedName, sizeof(strQualifiedName), "");
        pSeparator = strchr(strQualifiedName, '.');
        if (pSeparator != NULL)
        {
            *pSeparator = '\0';
            TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest),
                              "CAT", strQualifiedName);
            TagFieldSetString(strModifiedRequest, sizeof(strModifiedRequest),
                              "NAME", pSeparator + 1);
            pRequest = strModifiedRequest;
        }
    }
    return _LobbyApiXenonQueueFilter(pXenon, 'room', pRequest,
                                     "NAME", 2, iCallbackID); // room
}

// ARTIST 0x82B31CD0.
static s32 _LobbyApiXenonSnoopMessageResponse(LobbyApiXenonRefT* pXenon, const char* pData)
{
    BOOL bMuted = FALSE;
    char strPersona[16];
    char strName[16];
    if ((TagFieldGetFlags(TagFieldFind(pData, "F"), 0) & 8) != 0)
    {
        s32 iUserIndex;
        LobbyApiStatus(pXenon->pLobbyApi, 'pers', strPersona, sizeof(strPersona));
        if ((iUserIndex = NetConnQuery(strPersona, NULL, 0)) >= 0)
        {
            BOOL bPrivilege;
            if (XUserCheckPrivilege(XUSER_INDEX_ANY, XPRIVILEGE_COMMUNICATIONS, &bPrivilege) == ERROR_SUCCESS)
            {
                if (bPrivilege == FALSE)
                {
                    bMuted = TRUE;
                }
            }
            else
            {
                NetPrintfCode("lobbyapixenon: error trying to retrieve communications privilege\n");
            }
            if (!bMuted)
            {
                XUID xuid;
                TagFieldGetBinary(TagFieldFind(pData, "U"), &xuid, sizeof(xuid));
                XUserMuteListQuery(iUserIndex, xuid, &bMuted);
            }
        }
    }
    if (bMuted)
    {
        TagFieldGetString(TagFieldFind(pData, "N"), strName, sizeof(strName), "");
        NetPrintfCode("lobbyapi: muting message from user %s\n", strName);
    }
    return bMuted;
}

LobbyApiXenonRefT* LobbyApiXenonCreate(LobbyApiRefT* pLobbyApi)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    LobbyApiXenonRefT* pXenon = (LobbyApiXenonRefT*)DirtyMemAlloc(
        sizeof(*pXenon), 'lapp', iMemGroup);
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

void LobbyApiXenonDestroy(LobbyApiXenonRefT* pXenon)
{
    if (pXenon->pProtoFilter != NULL)
    {
        ProtoFilterDestroy(pXenon->pProtoFilter);
    }
    if (pXenon->Search.pResultsBuffer != NULL)
    {
        DirtyMemFree(pXenon->Search.pResultsBuffer, 'lapp',
                     pXenon->iMemGroup);
    }
    DirtyMemFree(pXenon, 'lapp', pXenon->iMemGroup);
}

void LobbyApiXenonDisconnect(LobbyApiXenonRefT* pXenon)
{
    if (pXenon->pProtoFilter != NULL)
    {
        ProtoFilterRequestCancel(pXenon->pProtoFilter, -1);
    }
    memset(pXenon->aFilterRequests, 0, sizeof(pXenon->aFilterRequests));
    _LobbyApiXenonCancelSearch(pXenon);
}

s32 LobbyApiXenonSnoopRequest(LobbyApiXenonRefT* pXenon, s32 iKind,
                                           const char* pRequest, s32 iCallbackID)
{
    // ARTIST 0x82B31F80..0x82B31FB8 compares iKind signed (cmpw); the second search kind loads 'gsea' (gsea) at 0x82B31F8C.
    if ((iKind == 'gqwk') || (iKind == 'gsea'))
    {
        return _LobbyApiXenonSearch(pXenon, iKind, pRequest, iCallbackID);
    }
    if (iKind == 'mesg')
    {
        return _LobbyApiXenonSnoopMessageRequest(pXenon, pRequest, iCallbackID);
    }
    if (iKind == 'room')
    {
        return _LobbyApiXenonSnoopRoomRequest(pXenon, pRequest, iCallbackID);
    }
    return 0;
}

s32 LobbyApiXenonSnoopResponse(LobbyApiXenonRefT* pXenon,
                                            s32 iKind, s32 iCode,
                                            const char* pData)
{
    (void)iCode;
    if ((u32)iKind == '+msg')
    {
        return _LobbyApiXenonSnoopMessageResponse(pXenon, pData);
    }
    return 0;
}

void LobbyApiXenonUpdate(LobbyApiXenonRefT* pXenon)
{
    _LobbyApiXenonUpdateFilters(pXenon);
    _LobbyApiXenonUpdateSearch(pXenon);
}
