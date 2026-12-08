// DirtySDK lobby display-list owner: DecFIGS lobbyapilist.c (DirtySDK 5.5.3).
// ARTIST lays these out at 0x82B22A78..0x82B2310x. DirtySDK is C; this unit follows
// DWARF's declarations (void results, the named locals, _LobbyApiListFlush as the
// static helper both flush arms share).

#include "lobbyapi_x360_internal.h"

#include "dirtymem.h"
#include "platform.h"

#include <string.h>

static void _LobbyApiListFlush(LobbyListRefT* pListRef, s32 iList)
{
    DispListT* pDisp;

    if (pListRef->Lists[iList].pHash != NULL)
    {
        while ((pDisp = HasherFlush(pListRef->Lists[iList].pHash)) != NULL)
        {
            DirtyMemFree(DispListDel(pListRef->Lists[iList].pDisp, pDisp), 1819046772,
                         pListRef->iMemGroup);
        }
    }
}

void LobbyApiListCreate(LobbyApiRefT* pLobbyApi)
{
    s32 iMemGroup;

    iMemGroup = DirtyMemGroupQuery();
    pLobbyApi->pListRef = (LobbyListRefT*)DirtyMemAlloc(0xe0, 1819046772, iMemGroup);
    if (pLobbyApi->pListRef != NULL)
    {
        memset(pLobbyApi->pListRef, 0, sizeof(*pLobbyApi->pListRef));
        pLobbyApi->pListRef->iMemGroup = iMemGroup;
    }
}

void LobbyApiListFlush(LobbyApiRefT* pLobbyApi, s32 iListType)
{
    LobbyListRefT* pListRef;

    pListRef = pLobbyApi->pListRef;
    if (pListRef == NULL)
    {
        return;
    }

    if (iListType == -1)
    {
        s32 iList;

        for (iList = 0; iList < 11; iList++)
        {
            _LobbyApiListFlush(pListRef, iList);
        }
    }
    else
    {
        _LobbyApiListFlush(pListRef, iListType);
    }
}

void LobbyApiListDestroy(LobbyApiRefT* pLobbyApi)
{
    LobbyListRefT* pListRef;
    s32 iListType;

    pListRef = pLobbyApi->pListRef;
    if (pListRef == NULL)
    {
        return;
    }

    for (iListType = 0; iListType < 11; iListType++)
    {
        if (pListRef->Lists[iListType].pHash != NULL)
        {
            LobbyApiPrintfCode(pLobbyApi,
                               "lobbyapi: list type %d not empty on shutdown, destroying\n",
                               iListType);
            _LobbyApiListFlush(pListRef, iListType);
            HasherDestroy(pListRef->Lists[iListType].pHash);
            DispListDestroy(pListRef->Lists[iListType].pDisp);
        }
    }
    DirtyMemFree(pListRef, 1819046772, pListRef->iMemGroup);
    pLobbyApi->pListRef = NULL;
}

DispListRef* LobbyApiListAlloc(LobbyApiRefT* pLobbyApi, s32 iListType,
                               LobbyApiCallbackT* pCallback, void* pUserData)
{
    LobbyListRefT* pListRef;
    DispListRef* pDisp;

    // One exit: ARTIST 0x82B22CEC loads the NULL result before either test.
    pDisp = NULL;
    pListRef = pLobbyApi->pListRef;
    if ((pListRef != NULL) && ((u32)iListType <= 10))
    {
        pListRef->Lists[iListType].pCallback = pCallback;
        pListRef->Lists[iListType].pUserData = pUserData;
        DirtyMemGroupEnter(pListRef->iMemGroup);
        pListRef->Lists[iListType].pHash = HasherCreate(1000, 2000);
        pListRef->Lists[iListType].pDisp = DispListCreate(100, 100, 0);
        DirtyMemGroupLeave();
        DispListDataSet(pListRef->Lists[iListType].pDisp, pListRef->Lists[iListType].pHash);
        pDisp = pListRef->Lists[iListType].pDisp;
    }
    return pDisp;
}

void LobbyApiListFree(LobbyApiRefT* pLobbyApi, s32 iListType, DispListRef* pDisp)
{
    LobbyListRefT* pListRef;
    HasherRef* pHash;
    DispListT* pRec;

    pListRef = pLobbyApi->pListRef;
    if ((pListRef == NULL) || ((u32)iListType > 10) || (pDisp == NULL))
    {
        return;
    }

    pHash = (HasherRef*)DispListDataGet(pDisp);
    while ((pRec = HasherFlush(pHash)) != NULL)
    {
        DirtyMemFree(DispListDel(pDisp, pRec), 1819046772, pListRef->iMemGroup);
    }
    HasherDestroy(pHash);
    DispListDestroy(pDisp);

    if (pListRef->Lists[iListType].pDisp == pDisp)
    {
        pListRef->Lists[iListType].pHash = NULL;
        pListRef->Lists[iListType].pDisp = NULL;
    }
    pListRef->Lists[iListType].pCallback = NULL;
    pListRef->Lists[iListType].pUserData = NULL;
}

DispListT* LobbyApiListFindByName(LobbyApiRefT* pLobbyApi, s32 iListType, const char* pName)
{
    LobbyListRefT* pListRef;
    DispListT* pDispElem;
    HasherRef* pHash;

    pListRef = pLobbyApi->pListRef;
    if (((u32)iListType > 10) || (pListRef == NULL))
    {
        return NULL;
    }

    pHash = pListRef->Lists[iListType].pHash;
    if (pHash == NULL)
    {
        return NULL;
    }

    if (iListType == 0)
    {
        HasherEnumInit(pHash);
        while ((pDispElem = (DispListT*)HasherEnum(pHash, NULL)) != NULL)
        {
            LobbyApiRoomRecordPrefixT* pRoom =
                (LobbyApiRoomRecordPrefixT*)DispListGet(pListRef->Lists[0].pDisp, pDispElem);
            if (ds_stricmp(pRoom->strName, pName) == 0)
            {
                return pDispElem;
            }
        }
        return NULL;
    }
    return HashStrFind(pHash, pName);
}

void LobbyApiPopul(LobbyApiRefT* pLobbyApi, s32 iIdent, s32 iPopul, s32 iInGame,
                   s32 iGameCount)
{
    LobbyListRefT* pListRef;
    LobbyApiRoomRecordPrefixT* pRoom;
    DispListT* pDisp;

    pListRef = pLobbyApi->pListRef;
    if ((pListRef != NULL) && (pListRef->Lists[0].pHash != NULL))
    {
        pDisp = (DispListT*)HashNumFind(pListRef->Lists[0].pHash, iIdent);
        if (pDisp != NULL)
        {
            pRoom = (LobbyApiRoomRecordPrefixT*)DispListGet(pListRef->Lists[0].pDisp, pDisp);
            if (pRoom != NULL)
            {
                if (iInGame == -1)
                {
                    iInGame = pRoom->iGamePopulation;
                }
                if (iGameCount == -1)
                {
                    iGameCount = pRoom->iGameCount;
                }
                if ((iPopul != pRoom->iPopulation) || (iInGame != pRoom->iGamePopulation) ||
                    (iGameCount != pRoom->iGameCount))
                {
                    pRoom->iPopulation = iPopul;
                    pRoom->iGamePopulation = iInGame;
                    pRoom->iGameCount = iGameCount;
                    ds_snzprintf(pRoom->strPopulation, sizeof(pRoom->strPopulation), "%d",
                                 iPopul);
                    DispListSet(pListRef->Lists[0].pDisp, pDisp, pRoom);
                    LobbyApiListObjectUpdate(pLobbyApi, 0, pRoom, 0);
                }
            }
        }
    }
}

void LobbyApiListObjectUpdate(LobbyApiRefT* pLobbyApi, s32 iListType, void* pObject,
                              s32 iListOp)
{
    LobbyApiMsgT Msg;
    LobbyListRefT* pListRef;
    LobbyDispListT* pDispList;

    pListRef = pLobbyApi->pListRef;
    if (pListRef != NULL)
    {
        pDispList = &pListRef->Lists[iListType];
        if ((pLobbyApi->bEnableDispElemCb != 0) && (pDispList->pCallback != NULL))
        {
            Msg.id = 0;
            Msg.type = LOBBYAPI_CBTYPE_DISP;
            Msg.kind = iListType;
            Msg.code = iListOp;
            Msg.pData = (const char*)pDispList->pDisp;
            Msg.pMisc = pObject;
            pDispList->pCallback(pLobbyApi, &Msg, pDispList->pUserData);
        }
    }
}

void LobbyApiListUpdate(LobbyApiRefT* pLobbyApi)
{
    s32 iList;
    LobbyDispListT* pDispList;
    LobbyListRefT* pListRef;

    pListRef = pLobbyApi->pListRef;
    if ((pListRef == NULL) || (pLobbyApi->bEnableDispElemCb == 1))
    {
        return;
    }

    for (iList = 0; iList < 11; iList++)
    {
        pDispList = &pListRef->Lists[iList];
        if ((pDispList->pHash != NULL) && (pDispList->pCallback != NULL) &&
            (DispListOrder(pDispList->pDisp) > 0))
        {
            LobbyApiMsgT msg;

            msg.id = 0;
            msg.type = LOBBYAPI_CBTYPE_DISP;
            msg.kind = iList;
            msg.code = 0;
            msg.pData = (const char*)pDispList->pDisp;
            msg.pMisc = NULL;
            pDispList->pCallback(pLobbyApi, &msg, pDispList->pUserData);
        }
    }
}
