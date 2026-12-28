#include "lobbystatbook.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "lobbytagfield.h"
#include "lobbylocalize_internal.h"
#include <string.h>
#include <stdlib.h>

// ARTIST 0x82B1AFE8; provider belongs to the LobbyApi lane.
LobbyApiUserT* LobbyApiGetUserInfo(LobbyApiRefT*, const char*);
char* ds_strnzcpy(char*, const char*, s32);

// DirtySDK 5.5.3 lobbystatbook.c: private declaration shape from DecFIGS;
// ARTIST accessors confirm eStatus, iError, pRowDescs and the two u16 counts.
typedef struct LobbyStatbookRowT LobbyStatbookRowT;
struct LobbyStatbookRowT
{
    char strValue[32];
};
typedef struct LobbyStatbookSlotT LobbyStatbookSlotT;
struct LobbyStatbookSlotT
{
    LobbyStatbookRowT* pRows;
    u32 bAvailable;
};
typedef struct LobbyStatbookViewInfoT LobbyStatbookViewInfoT;
struct LobbyStatbookViewInfoT
{
    char strName[12];
    char strDesc[96];
    char strStyle[32];
};

typedef enum LobbyStatbookStatusE LobbyStatbookStatusE;
enum LobbyStatbookStatusE
{
    LOBBYSTATBOOK_STATUS_IDLE = 0,
    LOBBYSTATBOOK_STATUS_HAVE_VIEW = 2,
    LOBBYSTATBOOK_STATUS_HAVE_VIEW_INFO = 4
};

typedef enum LobbyStatbookDownloadStatusE LobbyStatbookDownloadStatusE;
enum LobbyStatbookDownloadStatusE
{
    LOBBYSTATBOOK_DOWNLOAD_STATUS_IDLE = 0,
    LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW = 1,
    LOBBYSTATBOOK_DOWNLOAD_STATUS_ROW = 2,
    LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW_INFO = 4
};

struct LobbyStatbookT
{
    LobbyApiRefT* pLobby;
    s32 iMemGroup;
    LobbyStatbookStatusE eStatus;
    LobbyStatbookDownloadStatusE eDownloadStatus;
    s32 iError;
    LobbyStatbookRowInfoT* pRowDescs;
    LobbyStatbookSlotT* pSlots;
    LobbyStatbookViewInfoT* pViews;
    LobbyLocalizeT* pLocalize;
    char strViewName[12];
    u16 uRowCount;
    u16 uViewCount;
    u16 uSlotCount;
    u16 uSlotDownloading;
};
CGS_STATIC_ASSERT(sizeof(LobbyStatbookT) == 56, "ARTIST statbook state size");
CGS_STATIC_ASSERT(offsetof(LobbyStatbookT, uSlotCount) == 0x34, "ARTIST statbook slot count");
CGS_STATIC_ASSERT(sizeof(LobbyStatbookRowInfoT) == 0x114, "ARTIST row descriptor stride");
CGS_STATIC_ASSERT(sizeof(LobbyStatbookViewInfoT) == 0x8c, "ARTIST statbook view stride");

// DWARF lobbystatbook.c:129; expanded in _LobbyStatbookViewCb (0x82B2320C..0x82B23234).
static void _LobbyStatbookInitSlotRows(LobbyStatbookT* pStatbook, LobbyStatbookRowT* pRow, u32 uRowCount)
{
    u32 uSlotCount = pStatbook->uSlotCount;
    u32 uSlotIndex;
    for (uSlotIndex = 0; uSlotIndex != uSlotCount; ++uSlotIndex)
    {
        LobbyStatbookSlotT* pSlot = &pStatbook->pSlots[uSlotIndex];
        pSlot->pRows = pRow;
        pRow += uRowCount;
    }
}

// ARTIST 0x82B230D8; DWARF lobbystatbook.c:157.
static void _LobbyStatbookViewCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyStatbookT* pStatbook = (LobbyStatbookT*)pUserData;
    u32 uRowCount;
    u32 i;
    u32 uTotalSpace;
    const char* pRows;
    const char* pParams;
    const char* pDescs;
    const char* pTypes;
    const char* pSyms;
    void* pMem;
    char strType[20];
    char strIndex[20];
    s32 iIndex;

    if (!(pStatbook->eDownloadStatus & LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW))
    {
        NetPrintfCode("_LobbyStatbookViewCb: incorrectly triggered in state %d\n", pStatbook->eDownloadStatus);
        return;
    }
    pStatbook->eDownloadStatus = (LobbyStatbookDownloadStatusE)(pStatbook->eDownloadStatus ^ LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW);

    switch (pMsg->code)
    {
    case 0:
        break;
    case 'uviw':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_INVALID_VIEW;
        return;
    case 'time':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_TIMEOUT;
        return;
    case 'over':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    case 'dber':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    default:
        NetPrintfCode("_LobbyStatbookViewCb: unexpected error %x\n", pMsg->code);
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    }

    uRowCount = TagFieldGetNumber(TagFieldFind(pMsg->pData, "N"), 0);
    uTotalSpace = (sizeof(LobbyStatbookRowInfoT) + (pStatbook->uSlotCount * sizeof(LobbyStatbookRowT))) * uRowCount;
    if (pStatbook->pRowDescs != NULL)
    {
        DirtyMemFree(pStatbook->pRowDescs, 'lsta', pStatbook->iMemGroup);
    }
    pMem = DirtyMemAlloc(uTotalSpace, 'lsta', pStatbook->iMemGroup);
    if (pMem == NULL)
    {
        NetPrintfCode("_LobbyStatbookViewCb: DirtyMemAlloc failed\n");
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    }
    pStatbook->pRowDescs = (LobbyStatbookRowInfoT*)pMem;
    _LobbyStatbookInitSlotRows(pStatbook, (LobbyStatbookRowT*)&pStatbook->pRowDescs[uRowCount], uRowCount);

    pRows = TagFieldFind(pMsg->pData, "NAMES");
    pDescs = TagFieldFind(pMsg->pData, "DESCS");
    pParams = TagFieldFind(pMsg->pData, "PARAMS");
    pTypes = TagFieldFind(pMsg->pData, "TYPES");
    pSyms = TagFieldFind(pMsg->pData, "SYMS");
    for (i = 0; i != uRowCount; ++i)
    {
        LobbyStatbookRowInfoT* pRowDesc = &pStatbook->pRowDescs[i];
        if (TagFieldGetDelim(pRows, strIndex, sizeof(strIndex), "", i, ',') <= 0)
        {
            break;
        }
        iIndex = atoi(strIndex);
        if (TagFieldGetDelim(pSyms, pRowDesc->strName, sizeof(pRowDesc->strName), "", iIndex, ',') <= 0)
        {
            break;
        }
        if (pRowDesc->strName[0] == 0)
        {
            break;
        }
        if (TagFieldGetDelim(pDescs, strIndex, sizeof(strIndex), "", i, ',') <= 0)
        {
            break;
        }
        iIndex = atoi(strIndex);
        if (TagFieldGetDelim(pSyms, pRowDesc->strDesc, sizeof(pRowDesc->strDesc), "", iIndex, ',') <= 0)
        {
            break;
        }
        if (pRowDesc->strDesc[0] == 0)
        {
            break;
        }
        if (TagFieldGetDelim(pParams, strIndex, sizeof(strIndex), "", i, ',') <= 0)
        {
            break;
        }
        iIndex = atoi(strIndex);
        if (TagFieldGetDelim(pSyms, pRowDesc->strParams, sizeof(pRowDesc->strParams), "", iIndex, ',') <= 0)
        {
            break;
        }
        if (TagFieldGetDelim(pTypes, strType, sizeof(strType), "", i, ',') <= 0)
        {
            break;
        }
        pRowDesc->iType = TagFieldGetToken(strType, 0);
    }
    pStatbook->uRowCount = (u16)i;
    if (uRowCount != i)
    {
        NetPrintfCode("_LobbyStatbookViewCb: expected %d found %d\n", uRowCount, i);
    }
    pStatbook->iError = 0;
    pStatbook->eStatus = (LobbyStatbookStatusE)(pStatbook->eStatus | LOBBYSTATBOOK_STATUS_HAVE_VIEW);
}

// ARTIST 0x82B23430, _LobbyStatbookViewInfoCb.
static void _LobbyStatbookViewInfoCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyStatbookT* pStatbook = (LobbyStatbookT*)pUserData;
    u32 uCount, uIndex, uTotalSpace;
    LobbyStatbookViewInfoT* pViews;
    (void)pLobby;
    if (!(pStatbook->eDownloadStatus & LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW_INFO))
    {
        NetPrintfCode("_LobbyStatbookViewInfoCb: incorrectly triggered in state %d\n", pStatbook->eDownloadStatus);
        return;
    }
    pStatbook->eDownloadStatus = (LobbyStatbookDownloadStatusE)(pStatbook->eDownloadStatus ^ 4);
    if (pMsg->code)
    {
        NetPrintfCode("_LobbyStatbookViewInfoCb: unexpected error %x\n", pMsg->code);
        pStatbook->iError = -1;
        return;
    }
    uCount = TagFieldGetNumber(TagFieldFind(pMsg->pData, "COUNT"), 0);
    uTotalSpace = sizeof(LobbyStatbookViewInfoT) * uCount;
    if (pStatbook->pViews) DirtyMemFree(pStatbook->pViews, 'lsta', pStatbook->iMemGroup);
    pViews = (LobbyStatbookViewInfoT*)(
        DirtyMemAlloc(uTotalSpace, 'lsta', pStatbook->iMemGroup));
    if (!pViews)
    {
        NetPrintfCode("_LobbyStatbookViewInfoCb: DirtyMemAlloc failed\n");
        pStatbook->iError = -1;
        return;
    }
    pStatbook->pViews = pViews;
    uIndex = 0;
    for (; uIndex < uCount; ++uIndex)
    {
        const char* pView = TagFieldFindIdx(pMsg->pData, "VIEW", uIndex);
        if (!pView) break;
        TagFieldGetDelim(pView, pStatbook->pViews[uIndex].strName, sizeof(pViews[uIndex].strName), "", 0, ',');
        TagFieldGetDelim(pView, pStatbook->pViews[uIndex].strDesc, sizeof(pViews[uIndex].strDesc), "", 1, ',');
        TagFieldGetDelim(pView, pStatbook->pViews[uIndex].strStyle, sizeof(pViews[uIndex].strStyle), "", 2, ',');
    }
    if (uCount != uIndex)
        NetPrintfCode("_LobbyStatbookViewInfoCb: expected %d found %d\n", uCount, uIndex);
    pStatbook->uViewCount = (u16)uIndex;
    pStatbook->iError = 0;
    pStatbook->eStatus = (LobbyStatbookStatusE)(pStatbook->eStatus | 4);
}

// ARTIST 0x82B235E0; DWARF lobbystatbook.c:343.
static void _LobbyStatbookRowCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyStatbookT* pStatbook = (LobbyStatbookT*)pUserData;
    u32 uSlot;
    u32 i;
    const char* pStats;
    LobbyStatbookSlotT* pSlot;
    char strRowValueBuf[32];

    if (!(pStatbook->eDownloadStatus & LOBBYSTATBOOK_DOWNLOAD_STATUS_ROW))
    {
        NetPrintfCode("_LobbyStatbookRowCb: incorrectly triggered in state %d\n", pStatbook->eDownloadStatus);
        return;
    }
    pStatbook->eDownloadStatus = (LobbyStatbookDownloadStatusE)(pStatbook->eDownloadStatus ^ LOBBYSTATBOOK_DOWNLOAD_STATUS_ROW);

    switch (pMsg->code)
    {
    case 0:
        break;
    case 'iper':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_PLAYER_NOT_FOUND;
        return;
    case 'time':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_TIMEOUT;
        return;
    case 'dber':
    case 'over':
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    default:   // its own store, joined at ARTIST 0x82B2368C: the state then stays in r31 and the slot in r30
        NetPrintfCode("_LobbyStatbookRowCb: unexpected error %x\n", pMsg->code);
        pStatbook->iError = LOBBYSTATBOOK_ERROR_MISC;
        return;
    }

    uSlot = TagFieldGetNumber(TagFieldFind(pMsg->pData, "SLOT"), -1);
    if (uSlot != pStatbook->uSlotDownloading)
    {
        NetPrintfCode("_LobbyStatbookRowCb: expected slot %u got %u\n", pStatbook->uSlotDownloading, uSlot);
        return;
    }
    pStats = TagFieldFind(pMsg->pData, "STATS");
    pSlot = &pStatbook->pSlots[uSlot];
    for (i = 0; i != pStatbook->uRowCount; ++i)
    {
        LobbyStatbookRowT* pRow = &pSlot->pRows[i];
        if (TagFieldGetDelim(pStats, strRowValueBuf, sizeof(strRowValueBuf), NULL, i, ',') < 0)
        {
            break;
        }
        NetPrintfCode("_LobbyStatbookRowCB: [%s]\n", strRowValueBuf);
        LobbyLocalizeData(pStatbook->pLocalize, pStatbook->pRowDescs[i].iType, pRow->strValue, sizeof(pRow->strValue), strRowValueBuf);
    }
    if (pStatbook->uRowCount != i)
    {
        NetPrintfCode("_LobbyStatbookRowCb: expected %u stats found %u\n", pStatbook->uRowCount, i);
        for (; i < pStatbook->uRowCount; ++i)
        {
            pSlot->pRows[i].strValue[0] = 0;
        }
    }
    pSlot->bAvailable = 1;
    pStatbook->iError = 0;
}

// ARTIST 0x82B237D0. The slots are allocated immediately after the header.
LobbyStatbookT* LobbyStatbookCreate(LobbyApiRefT* pLobbyApi, u32 uSlots)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    LobbyStatbookT* pStatbook;
    if (!uSlots || uSlots > 1024)
    {
        NetPrintfCode("_LobbyStatbookCreate: uSlots %u is out of range\n", uSlots);
        uSlots = 10;
    }
    pStatbook = (LobbyStatbookT*)(DirtyMemAlloc(
        sizeof(LobbyStatbookT) + uSlots * sizeof(LobbyStatbookSlotT), 'lsta', iMemGroup));
    if (!pStatbook) return 0;
    pStatbook->iMemGroup = iMemGroup;
    pStatbook->pLobby = pLobbyApi;
    pStatbook->pLocalize = 0;
    pStatbook->eStatus = LOBBYSTATBOOK_STATUS_IDLE;
    pStatbook->eDownloadStatus = LOBBYSTATBOOK_DOWNLOAD_STATUS_IDLE;
    pStatbook->iError = 0;
    memset(pStatbook->strViewName, 0, sizeof(pStatbook->strViewName));
    pStatbook->pRowDescs = 0;
    pStatbook->pSlots = (LobbyStatbookSlotT*)(pStatbook + 1);
    memset(pStatbook->pSlots, 0, uSlots * sizeof(LobbyStatbookSlotT));
    pStatbook->uRowCount = 0;
    pStatbook->uSlotCount = (u16)uSlots;
    pStatbook->uSlotDownloading = 0;
    pStatbook->uViewCount = 0;
    pStatbook->pViews = 0;
    return pStatbook;
}

// ARTIST 0x82B23898.
void LobbyStatbookDestroy(LobbyStatbookT* pStatbook)
{
    LobbyLocalizeDestroy(pStatbook->pLocalize);
    if (pStatbook->pRowDescs) DirtyMemFree(pStatbook->pRowDescs, 'lsta', pStatbook->iMemGroup);
    if (pStatbook->pViews) DirtyMemFree(pStatbook->pViews, 'lsta', pStatbook->iMemGroup);
    DirtyMemFree(pStatbook, 'lsta', pStatbook->iMemGroup);
}

// ARTIST 0x82B23918.
s32 LobbyStatbookFetchView(LobbyStatbookT* pStatbook, const char* pView)
{
    char strRequest[32];
    if (pStatbook->eStatus & LOBBYSTATBOOK_STATUS_HAVE_VIEW)
    {
        if (strcmp(pView, pStatbook->strViewName) == 0)
            return 0;
        pStatbook->eStatus = (LobbyStatbookStatusE)(pStatbook->eStatus & ~2);
    }
    if (pStatbook->eDownloadStatus == LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW && !pStatbook->iError) return 0;
    if (pStatbook->eDownloadStatus) return LOBBYSTATBOOK_ERROR_BUSY;
    strRequest[0] = 0;
    TagFieldSetString(strRequest, sizeof(strRequest), "VIEW", pView);
    pStatbook->iError = 0;
    pStatbook->uRowCount = 0;
    pStatbook->eDownloadStatus = LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW;
    ds_strnzcpy(pStatbook->strViewName, pView, sizeof(pStatbook->strViewName));
    memset(pStatbook->pSlots, 0, pStatbook->uSlotCount * sizeof(LobbyStatbookSlotT));
    LobbyApiRequestCB(pStatbook->pLobby, 'sviw', strRequest, _LobbyStatbookViewCb, pStatbook);
    return 0;
}

// ARTIST 0x82B23A20.
s32 LobbyStatbookFetch(LobbyStatbookT* pStatbook, u32 uSlot, const char* pPersona)
{
    char strPersona[16];
    char strRequest[64];
    if (!(pStatbook->eStatus & LOBBYSTATBOOK_STATUS_HAVE_VIEW)) return LOBBYSTATBOOK_ERROR_VIEW_NOT_SELECTED;
    if (pStatbook->eDownloadStatus & LOBBYSTATBOOK_DOWNLOAD_STATUS_ROW) return LOBBYSTATBOOK_ERROR_BUSY;
    if (uSlot >= pStatbook->uSlotCount) return LOBBYSTATBOOK_ERROR_BAD_SLOT;
    strRequest[0] = 0;
    if (!*pPersona)
    {
        LobbyApiStatus(pStatbook->pLobby, 'pers', strPersona, sizeof(strPersona));
        pPersona = strPersona;
    }
    TagFieldSetString(strRequest, sizeof(strRequest), "PERS", pPersona);
    TagFieldSetNumber(strRequest, sizeof(strRequest), "SLOT", uSlot);
    TagFieldSetString(strRequest, sizeof(strRequest), "VIEW", pStatbook->strViewName);
    pStatbook->iError = 0;
    pStatbook->eDownloadStatus = LOBBYSTATBOOK_DOWNLOAD_STATUS_ROW;
    pStatbook->uSlotDownloading = (u16)uSlot;
    pStatbook->pSlots[uSlot].bAvailable = 0;
    if (!pStatbook->pLocalize)
    {
        u32 uLocality = 'enUS';
        LobbyApiUserT* pUser = LobbyApiGetUserInfo(pStatbook->pLobby, 0);
        if (pUser) uLocality = pUser->uLocality;
        pStatbook->pLocalize = LobbyLocalizeCreate(uLocality, 0);
    }
    LobbyApiRequestCB(pStatbook->pLobby, 'sdta', strRequest, _LobbyStatbookRowCb, pStatbook);
    return 0;
}

// ARTIST 0x82B23B70 (raw; slot availability and error word).
s32 LobbyStatbookStatus(LobbyStatbookT* pStatbook, u32 uSlot)
{
    if (uSlot >= pStatbook->uSlotCount) return LOBBYSTATBOOK_ERROR_BAD_SLOT;
    if (pStatbook->iError) return pStatbook->iError;
    return pStatbook->pSlots[uSlot].bAvailable;
}

// ARTIST 0x82B23BA8.
const LobbyStatbookRowInfoT* LobbyStatbookRowInfo(LobbyStatbookT* pStatbook, u32 uRow)
{
    if (uRow < pStatbook->uRowCount)
        return &pStatbook->pRowDescs[uRow];
    return 0;
}

// ARTIST 0x82B23BD0.
const char* LobbyStatbookRowData(LobbyStatbookT* pStatbook, u32 uSlot, u32 uRow,
                                char* pBuffer, s32 iBuflen)
{
    LobbyStatbookSlotT* pSlot;
    LobbyStatbookRowT* pRow;
    if (uSlot >= pStatbook->uSlotCount) return NULL;
    pSlot = &pStatbook->pSlots[uSlot];
    // Two checks, as the PS3 -O0 body (0xEC0520) tests them.
    if (!pSlot->bAvailable) return NULL;
    if (uRow >= pStatbook->uRowCount) return NULL;
    pRow = &pSlot->pRows[uRow];
    if (pBuffer)
        ds_strnzcpy(pBuffer, pRow->strValue, iBuflen);
    return pRow->strValue;
}

// ARTIST 0x82B23C60.
s32 LobbyStatbookViewStatus(LobbyStatbookT* pStatbook)
{
    if (pStatbook->eStatus & LOBBYSTATBOOK_STATUS_HAVE_VIEW)
        return pStatbook->uRowCount;
    if (pStatbook->eStatus & 1)
        return 0;
    return pStatbook->iError;
}

// ARTIST 0x82B23C90.
s32 LobbyStatbookViewCount(LobbyStatbookT* pStatbook)
{
    return pStatbook->uViewCount;
}

// ARTIST 0x82B23C98: request the remote view list once.
s32 LobbyStatbookFetchViewInfo(LobbyStatbookT* pStatbook)
{
    if (!(pStatbook->eStatus & LOBBYSTATBOOK_STATUS_HAVE_VIEW_INFO))
    {
        if (pStatbook->eDownloadStatus != LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW_INFO || pStatbook->iError)
        {
            char strRequest[32];
            LobbyApiUserT lUser;
            if (pStatbook->eDownloadStatus) return LOBBYSTATBOOK_ERROR_BUSY;
            strRequest[0] = 0;
            LobbyApiStatus(pStatbook->pLobby, 'self', &lUser, sizeof(lUser));
            TagFieldSetToken(strRequest, sizeof(strRequest), "LOC", lUser.uLocality);
            pStatbook->iError = 0;
            pStatbook->uViewCount = 0;
            pStatbook->eDownloadStatus = LOBBYSTATBOOK_DOWNLOAD_STATUS_VIEW_INFO;
            LobbyApiRequestCB(pStatbook->pLobby, 'slst', strRequest, _LobbyStatbookViewInfoCb, pStatbook);
        }
    }
    return 0;
}

// ARTIST 0x82B23D68.
s32 LobbyStatbookViewInfoStatus(LobbyStatbookT* pStatbook)
{
    if (pStatbook->eStatus & LOBBYSTATBOOK_STATUS_HAVE_VIEW_INFO)
        return pStatbook->uViewCount;
    return pStatbook->iError;
}
