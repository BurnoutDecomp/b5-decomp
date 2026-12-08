// DirtySDK lobby asynchronous server messages: DecFIGS core/source/lobby/lobbyapiasync.c
// (DirtySDK 5.5.3). ARTIST lays the handlers out at 0x82B32490..0x82B33668, the dispatcher
// at 0x82B33668 and LobbyApiAsyncMoveRoom at 0x82B33710. DirtySDK is C; the table is
// DWARF's _LobbyApi_AsyncTable[21] (ARTIST .data 0x82F83260: {+xxx fourcc, handler} pairs,
// a zero kind ends it) and every handler is DWARF's _LobbyApiAsyncProcess_<kind>.

#include "x360/lobbyapi_x360_internal.h"

#include "dirtymem.h"
#include "lobbytagfield.h"
#include "platform.h"

#include <string.h>

typedef void (LobbyApiAsyncHandlerT)(LobbyApiRefT*, char*, int32_t);

typedef struct LobbyApiAsyncEntryT
{
    int32_t iKind;
    LobbyApiAsyncHandlerT* pAsyncHandler;
} LobbyApiAsyncEntryT;

extern void LobbyApiGlobalCallback(LobbyApiRefT* pLobbyApi, s32 iId, s32 iType, s32 iKind,
                                   s32 iCode, const char* pData);

static void _LobbyApiAsyncProcess_ses(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_mgm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_msg(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_who(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_rom(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_pop(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_usr(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_uss(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_ust(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_usm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_snp(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_agm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_gam(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_sst(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_bud(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_mlg(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_koh(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_kik(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_ctl(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);
static void _LobbyApiAsyncProcess_ils(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode);

static LobbyApiAsyncEntryT _LobbyApi_AsyncTable[21] =
{
    { '+ses', _LobbyApiAsyncProcess_ses },
    { '+mgm', _LobbyApiAsyncProcess_mgm },
    { '+msg', _LobbyApiAsyncProcess_msg },
    { '+who', _LobbyApiAsyncProcess_who },
    { '+rom', _LobbyApiAsyncProcess_rom },
    { '+pop', _LobbyApiAsyncProcess_pop },
    { '+usr', _LobbyApiAsyncProcess_usr },
    { '+uss', _LobbyApiAsyncProcess_uss },
    { '+ust', _LobbyApiAsyncProcess_ust },
    { '+usm', _LobbyApiAsyncProcess_usm },
    { '+snp', _LobbyApiAsyncProcess_snp },
    { '+agm', _LobbyApiAsyncProcess_agm },
    { '+gam', _LobbyApiAsyncProcess_gam },
    { '+sst', _LobbyApiAsyncProcess_sst },
    { '+bud', _LobbyApiAsyncProcess_bud },
    { '+mlg', _LobbyApiAsyncProcess_mlg },
    { '+koh', _LobbyApiAsyncProcess_koh },
    { '+kik', _LobbyApiAsyncProcess_kik },
    { '+ctl', _LobbyApiAsyncProcess_ctl },
    { '+ils', _LobbyApiAsyncProcess_ils },
    { 0, NULL }
};

static void _LobbyApiAsyncProcess_ses(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'play', iCode, pData);
}

static void _LobbyApiAsyncProcess_mgm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'game', iCode, pData);
}

static void _LobbyApiAsyncProcess_bud(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'budd', iCode, pData);
}

static void _LobbyApiAsyncProcess_mlg(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'mlog', iCode, pData);
}

static void _LobbyApiAsyncProcess_koh(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'koth', iCode, pData);
}

static void _LobbyApiAsyncProcess_kik(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'kick', iCode, pData);
}

static void _LobbyApiAsyncProcess_ctl(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'ctrl', iCode, pData);
}

static void _LobbyApiAsyncProcess_ils(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'ilsg', iCode, pData);
}

static void _LobbyApiAsyncProcess_msg(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    int32_t iKind;

    iKind = 'chat';
    iCode = TagFieldGetFlags(TagFieldFind(pData, "F"), 0);
    if ((iCode & 0x4) != 0)
    {
        iKind = 'cast';
    }
    if ((iCode & 0x10000) != 0)
    {
        iKind = 'priv';
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_CHAT, iKind, iCode, pData);
}

static void _LobbyApiAsyncProcess_agm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    int32_t iIdx;

    if ((pHash = LobbyApiListGetHash(pLobbyApi, 4)) == NULL)
    {
        return;
    }
    if ((iIdx = TagFieldGetNumber(TagFieldFind(pData, "IDENT"), -1)) < 0)
    {
        return;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 4);
    if (TagFieldFind(pData, "NAME") != NULL)
    {
        LobbyApiPlayT* pPlay;
        int32_t iListOp;

        pPlay = (LobbyApiPlayT*)DirtyMemAlloc(sizeof(*pPlay), 'lasc', pLobbyApi->iMemGroup);
        LobbyApiExtractPlayRecord(pPlay, pData);
        if ((pDispElem = (DispListT*)HashNumFind(pHash, iIdx)) != NULL)
        {
            LobbyApiPlayT* pExist = (LobbyApiPlayT*)DispListGet(pDispList, pDispElem);

            memcpy(pExist, pPlay, sizeof(*pPlay));
            DispListSet(pDispList, pDispElem, pExist);
            DirtyMemFree(pPlay, 'lasc', pLobbyApi->iMemGroup);
            pPlay = pExist;
            iListOp = 0;
        }
        else
        {
            pDispElem = DispListAdd(pDispList, pPlay);
            HashNumAdd(pHash, iIdx, pDispElem);
            iListOp = 1;
        }
        LobbyApiListObjectUpdate(pLobbyApi, 4, pPlay, iListOp);
    }
    else if ((pDispElem = (DispListT*)HashNumFind(pHash, iIdx)) != NULL)
    {
        LobbyApiPlayT* pPlay;

        HashNumDel(pHash, iIdx);
        pPlay = (LobbyApiPlayT*)DispListDel(pDispList, pDispElem);
        LobbyApiListObjectUpdate(pLobbyApi, 4, pPlay, -1);
        DirtyMemFree(pPlay, 'lasc', pLobbyApi->iMemGroup);
    }
}

static void _LobbyApiAsyncProcess_gam(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    LobbyApiPlayT* pPlay;

    if ((pHash = LobbyApiListGetHash(pLobbyApi, 3)) == NULL)
    {
        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'glst', iCode, pData);
        return;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 3);
    if (TagFieldFind(pData, "NAME") != NULL)
    {
        int32_t iListOp;

        pPlay = (LobbyApiPlayT*)DirtyMemAlloc(sizeof(*pPlay), 'lasc', pLobbyApi->iMemGroup);
        LobbyApiExtractPlayRecord(pPlay, pData);
        if ((pDispElem = (DispListT*)HashNumFind(pHash, pPlay->iIdent)) != NULL)
        {
            LobbyApiPlayT* pExist = (LobbyApiPlayT*)DispListGet(pDispList, pDispElem);

            memcpy(pExist, pPlay, sizeof(*pPlay));
            DispListSet(pDispList, pDispElem, pExist);
            DirtyMemFree(pPlay, 'lasc', pLobbyApi->iMemGroup);
            pPlay = pExist;
            iListOp = 0;
        }
        else
        {
            pDispElem = DispListAdd(pDispList, pPlay);
            HashNumAdd(pHash, pPlay->iIdent, pDispElem);
            iListOp = 1;
        }
        LobbyApiListObjectUpdate(pLobbyApi, 3, pPlay, iListOp);
    }
    else
    {
        int32_t iIdx = TagFieldGetNumber(TagFieldFind(pData, "IDENT"), -1);

        if ((pDispElem = (DispListT*)HashNumFind(pHash, iIdx)) != NULL)
        {
            HashNumDel(pHash, iIdx);
            pPlay = (LobbyApiPlayT*)DispListDel(pDispList, pDispElem);
            LobbyApiListObjectUpdate(pLobbyApi, 3, pPlay, -1);
            DirtyMemFree(pPlay, 'lasc', pLobbyApi->iMemGroup);
        }
    }
}

static void _LobbyApiAsyncProcess_rom(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    LobbyApiRoomRecordPrefixT* pRoom;

    if ((pHash = LobbyApiListGetHash(pLobbyApi, 0)) == NULL)
    {
        return;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 0);
    if (TagFieldFind(pData, "N") != NULL)
    {
        int32_t iListOp;

        pRoom = (LobbyApiRoomRecordPrefixT*)DirtyMemAlloc(sizeof(*pRoom), 'lasc',
                                                          pLobbyApi->iMemGroup);
        LobbyApiExtractRoomRecord(pRoom, pData);
        if ((pDispElem = LobbyApiListFindByName(pLobbyApi, 0, pRoom->strName)) != NULL)
        {
            LobbyApiRoomRecordPrefixT* pRoom2 =
                (LobbyApiRoomRecordPrefixT*)DispListGet(pDispList, pDispElem);

            if ((pRoom->iIdent == 0) && (pRoom2->iIdent != 0))
            {
                DirtyMemFree(pRoom, 'lasc', pLobbyApi->iMemGroup);
                return;
            }
            HashNumDel(pHash, pRoom2->iIdent);
            DirtyMemFree(pRoom2, 'lasc', pLobbyApi->iMemGroup);
            DispListSet(pDispList, pDispElem, pRoom);
            HashNumAdd(pHash, pRoom->iIdent, pDispElem);
            iListOp = 0;
        }
        else
        {
            if (pRoom->iIdent == 0)
            {
                pRoom->iIdent = --pLobbyApi->iAutoRoomID;
            }
            pDispElem = DispListAdd(pDispList, pRoom);
            HashNumAdd(pHash, pRoom->iIdent, pDispElem);
            iListOp = 1;
        }
        LobbyApiListObjectUpdate(pLobbyApi, 0, pRoom, iListOp);
        LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, '+rom', iCode, pData);
    }
    else
    {
        int32_t iRoomIndex = TagFieldGetNumber(TagFieldFind(pData, "I"), -1);

        if ((iRoomIndex != 0) && ((pDispElem = (DispListT*)HashNumFind(pHash, iRoomIndex)) != NULL))
        {
            pRoom = (LobbyApiRoomRecordPrefixT*)DispListGet(pDispList, pDispElem);
            if ((pRoom->iFlags & 2) != 0)
            {
                HashNumDel(pHash, iRoomIndex);
                pRoom->iIdent = --pLobbyApi->iAutoRoomID;
                DispListSet(pDispList, pDispElem, pRoom);
                HashNumAdd(pHash, pRoom->iIdent, pDispElem);
                LobbyApiListObjectUpdate(pLobbyApi, 0, pRoom, 0);
            }
            else
            {
                HashNumDel(pHash, iRoomIndex);
                pRoom = (LobbyApiRoomRecordPrefixT*)DispListDel(pDispList, pDispElem);
                LobbyApiListObjectUpdate(pLobbyApi, 0, pRoom, -1);
                DirtyMemFree(pRoom, 'lasc', pLobbyApi->iMemGroup);
            }
        }
    }
}
static void _LobbyApiAsyncProcess_sst(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    LobbyApiServerStatT* pStats = &pLobbyApi->serverStats;

    pStats->iUpdate = 1;
    pStats->uUsersInLobby = (u32)TagFieldGetNumber(TagFieldFind(pData, "UIL"),
                                                   (s32)pStats->uUsersInLobby);
    pStats->uUsersInRooms = (u32)TagFieldGetNumber(TagFieldFind(pData, "UIR"),
                                                   (s32)pStats->uUsersInRooms);
    pStats->uUsersInGames = (u32)TagFieldGetNumber(TagFieldFind(pData, "UIG"),
                                                   (s32)pStats->uUsersInGames);
    pStats->uGamesInProgress = (u32)TagFieldGetNumber(TagFieldFind(pData, "GIP"),
                                                      (s32)pStats->uGamesInProgress);
    pStats->uGamesCreated = (u32)TagFieldGetNumber(TagFieldFind(pData, "GCR"),
                                                   (s32)pStats->uGamesCreated);
    pStats->uGamesCompleted = (u32)TagFieldGetNumber(TagFieldFind(pData, "GCM"),
                                                     (s32)pStats->uGamesCompleted);
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'stat', iCode, pData);
}

static void _LobbyApiAsyncProcess_ust(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    int32_t iIdx;

    iIdx = TagFieldGetNumber(TagFieldFind(pData, "I"), 0);
    if (TagFieldFind(pData, "N") != NULL)
    {
        if ((pLobbyApi->UserSet.iIdent == 0) || (pLobbyApi->UserSet.iIdent == iIdx))
        {
            LobbyApiExtractUserSet(&pLobbyApi->UserSet, pData);
        }
    }
    else if (pLobbyApi->UserSet.iIdent == iIdx)
    {
        memset(&pLobbyApi->UserSet, 0, sizeof(pLobbyApi->UserSet));
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'uset', iCode, pData);
}

static void _LobbyApiAsyncProcess_uss(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    LobbyApiUserSetT* pSet;
    int32_t iListOp;

    if ((pHash = LobbyApiListGetHash(pLobbyApi, 9)) == NULL)
    {
        return;
    }
    pSet = (LobbyApiUserSetT*)DirtyMemAlloc(sizeof(*pSet), 'lasc', pLobbyApi->iMemGroup);
    LobbyApiExtractUserSet(pSet, pData);
    pDispList = LobbyApiListGetDisp(pLobbyApi, 9);
    if ((pDispElem = HashStrFind(pHash, pSet->strName)) == NULL)
    {
        pDispElem = DispListAdd(pDispList, pSet);
        HashStrAdd(pHash, pSet->strName, pDispElem);
        iListOp = 1;
    }
    else
    {
        LobbyApiUserSetT* pExist = (LobbyApiUserSetT*)DispListGet(pDispList, pDispElem);

        memcpy(pExist, pSet, sizeof(*pSet));
        DispListSet(pDispList, pDispElem, pExist);
        DirtyMemFree(pSet, 'lasc', pLobbyApi->iMemGroup);
        pSet = pExist;
        iListOp = 0;
    }
    LobbyApiListObjectUpdate(pLobbyApi, 9, pSet, iListOp);
}

static void _LobbyApiAsyncProcess_usm(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    LobbyApiUserSetMemberT* pMember;
    int32_t iListOp;
    int32_t iIdx;

    if ((pHash = LobbyApiListGetHash(pLobbyApi, 10)) == NULL)
    {
        return;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 10);
    if (TagFieldFind(pData, "N") != NULL)
    {
        pMember = (LobbyApiUserSetMemberT*)DirtyMemAlloc(sizeof(*pMember), 'lasc',
                                                         pLobbyApi->iMemGroup);
        LobbyApiPrintfCode(pLobbyApi, "lobbyapiasync: received +usm - %s\n", pData);
        LobbyApiExtractUserSetMember(pMember, pData);
        if ((pDispElem = (DispListT*)HashNumFind(pHash, pMember->iIdent)) != NULL)
        {
            LobbyApiUserSetMemberT* pExist =
                (LobbyApiUserSetMemberT*)DispListGet(pDispList, pDispElem);

            memcpy(pExist, pMember, sizeof(*pMember));
            DispListSet(pDispList, pDispElem, pExist);
            DirtyMemFree(pMember, 'lasc', pLobbyApi->iMemGroup);
            pMember = pExist;
            iListOp = 0;
        }
        else
        {
            pDispElem = DispListAdd(pDispList, pMember);
            HashNumAdd(pHash, pMember->iIdent, pDispElem);
            iListOp = 1;
        }
        LobbyApiListObjectUpdate(pLobbyApi, 10, pMember, iListOp);
    }
    else
    {
        iIdx = TagFieldGetNumber(TagFieldFind(pData, "I"), 0);
        if ((pDispElem = (DispListT*)HashNumFind(pHash, iIdx)) != NULL)
        {
            HashNumDel(pHash, iIdx);
            pMember = (LobbyApiUserSetMemberT*)DispListDel(pDispList, pDispElem);
            LobbyApiListObjectUpdate(pLobbyApi, 10, pMember, -1);
            DirtyMemFree(pMember, 'lasc', pLobbyApi->iMemGroup);
        }
    }
    pLobbyApi->UserSet.iCount = HasherCount(pHash);
}

static void _LobbyApiAsyncProcess_usr(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    HasherRef* pHash;
    int32_t iUserIndex;

    if (((pHash = LobbyApiListGetHash(pLobbyApi, 1)) == NULL) ||
        ((iUserIndex = TagFieldGetNumber(TagFieldFind(pData, "I"), -1)) < 0))
    {
        return;
    }
    pDispList = LobbyApiListGetDisp(pLobbyApi, 1);
    if (TagFieldFind(pData, "N") != NULL)
    {
        LobbyApiUserT* pUser;
        int32_t iListOp;

        pUser = (LobbyApiUserT*)DirtyMemAlloc(sizeof(*pUser), 'lasc', pLobbyApi->iMemGroup);
        LobbyApiExtractUserRecord(pUser, pData);
        if ((pDispElem = (DispListT*)HashNumFind(pHash, pUser->ident)) != NULL)
        {
            LobbyApiUserT* pExist = (LobbyApiUserT*)DispListGet(pDispList, pDispElem);

            memcpy(pExist, pUser, sizeof(*pUser));
            DispListSet(pDispList, pDispElem, pExist);
            DirtyMemFree(pUser, 'lasc', pLobbyApi->iMemGroup);
            pUser = pExist;
            iListOp = 0;
        }
        else
        {
            pDispElem = DispListAdd(pDispList, pUser);
            HashNumAdd(pHash, pUser->ident, pDispElem);
            iListOp = 1;
        }
        if (((u32)pUser->flags & 0x200000) != 0)
        {
            memcpy(&pLobbyApi->user, pUser, sizeof(*pUser));
        }
        LobbyApiListObjectUpdate(pLobbyApi, 1, pUser, iListOp);
    }
    else if ((pDispElem = (DispListT*)HashNumFind(pHash, iUserIndex)) != NULL)
    {
        LobbyApiUserT* pUser;

        HashNumDel(pHash, iUserIndex);
        pUser = (LobbyApiUserT*)DispListDel(pDispList, pDispElem);
        LobbyApiListObjectUpdate(pLobbyApi, 1, pUser, -1);
        DirtyMemFree(pUser, 'lasc', pLobbyApi->iMemGroup);
    }
    LobbyApiPopul(pLobbyApi, pLobbyApi->roomidx, TagFieldGetNumber(TagFieldFind(pData, "R"), 0),
                  TagFieldGetNumber(TagFieldFind(pData, "RG"), -1),
                  TagFieldGetNumber(TagFieldFind(pData, "RGC"), -1));
}

static void _LobbyApiAsyncProcess_snp(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    DispListRef* pDispList;
    DispListT* pDispElem;
    LobbyApiRankRecordT* pRank;
    HasherRef* pHash;
    int32_t iListOp;

    if ((pLobbyApi->snapchan < 5) || (pLobbyApi->snapchan > 8))
    {
        return;
    }
    if ((pHash = LobbyApiListGetHash(pLobbyApi, pLobbyApi->snapchan)) == NULL)
    {
        return;
    }
    pRank = (LobbyApiRankRecordT*)DirtyMemAlloc(sizeof(*pRank), 'lasc', pLobbyApi->iMemGroup);
    LobbyApiExtractRankRecord(pRank, pData, pLobbyApi->user.name);
    pDispList = LobbyApiListGetDisp(pLobbyApi, pLobbyApi->snapchan);
    if ((pDispElem = HashStrFind(pHash, pRank->strName)) == NULL)
    {
        pDispElem = DispListAdd(pDispList, pRank);
        HashStrAdd(pHash, pRank->strName, pDispElem);
        iListOp = 1;
    }
    else
    {
        LobbyApiRankRecordT* pExist = (LobbyApiRankRecordT*)DispListGet(pDispList, pDispElem);

        memcpy(pExist, pRank, sizeof(*pRank));
        DispListSet(pDispList, pDispElem, pExist);
        DirtyMemFree(pRank, 'lasc', pLobbyApi->iMemGroup);
        pRank = pExist;
        iListOp = 0;
    }
    LobbyApiListObjectUpdate(pLobbyApi, pLobbyApi->snapchan, pRank, iListOp);
}
static void _LobbyApiAsyncProcessRoomChange(LobbyApiRefT* pLobbyApi, int32_t iRoom,
                                            const char* pName, int32_t iPop, int32_t iInGame,
                                            int32_t iFlags, int32_t iGameCount)
{
    pLobbyApi->roomidx = iRoom;
    LobbyApiPopul(pLobbyApi, iRoom, iPop, iInGame, iGameCount);
    ds_strnzcpy(pLobbyApi->roomname, pName, sizeof(pLobbyApi->roomname));
    pLobbyApi->roomflags = iFlags;
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'move', 0, pLobbyApi->roomname);
    LobbyApiListFlush(pLobbyApi, 1);
    LobbyApiListFlush(pLobbyApi, 4);
}

static void _LobbyApiAsyncProcess_who(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    int32_t iRoom;
    int32_t iRoomFlags;
    int32_t iPopul;
    int32_t iInGame;
    int32_t iGameCount;
    char strRoomName[36];

    LobbyApiExtractUserRecord(&pLobbyApi->user, pData);
    TagFieldGetStructure(TagFieldFind(pData, "C"), &pLobbyApi->roomcrit,
                         sizeof(pLobbyApi->roomcrit), "l*");
    iRoom = TagFieldGetNumber(TagFieldFind(pData, "RI"), 0);
    iPopul = TagFieldGetNumber(TagFieldFind(pData, "RT"), 0);
    iInGame = TagFieldGetNumber(TagFieldFind(pData, "RG"), -1);
    iGameCount = TagFieldGetNumber(TagFieldFind(pData, "RGC"), -1);
    if (pLobbyApi->UserSet.iIdent != pLobbyApi->user.iUserSetIdent)
    {
        memset(&pLobbyApi->UserSet, 0, sizeof(pLobbyApi->UserSet));
    }
    LobbyApiGlobalCallback(pLobbyApi, 0, LOBBYAPI_CBTYPE_EVNT, 'user', iCode, pData);
    if (iRoom != pLobbyApi->roomidx)
    {
        TagFieldGetString(TagFieldFind(pData, "RM"), strRoomName, sizeof(strRoomName), "");
        iRoomFlags = TagFieldGetFlags(TagFieldFind(pData, "RF"), 0);
        _LobbyApiAsyncProcessRoomChange(pLobbyApi, iRoom, strRoomName, iPopul, iInGame,
                                        iRoomFlags, iGameCount);
    }
}

static void _LobbyApiAsyncProcess_pop(LobbyApiRefT* pLobbyApi, char* pData, int32_t iCode)
{
    char strList[768];
    char* pStr;
    char strList2[384];
    char* pStr2;
    char strList3[384];
    char* pStr3;
    int32_t iIdx;
    int32_t iPopul;
    int32_t iInGame;
    int32_t iGameCount;

    if (LobbyApiListGetHash(pLobbyApi, 0) == NULL)
    {
        return;
    }
    TagFieldGetString(TagFieldFind(pData, "Z"), strList, sizeof(strList), "");
    TagFieldGetString(TagFieldFind(pData, "G"), strList2, sizeof(strList2), "");
    TagFieldGetString(TagFieldFind(pData, "GC"), strList3, sizeof(strList3), "");

    pStr = strList;
    pStr2 = strList2;
    pStr3 = strList3;
    while (*pStr != '\0')
    {
        for (iIdx = 0; (*pStr >= '0') && (*pStr <= '9'); pStr++)
        {
            iIdx = (*pStr & 0xf) + (10 * iIdx);
        }
        if (iIdx == 0)
        {
            break;
        }
        if (*pStr != '\0')
        {
            pStr++;
        }

        for (iPopul = 0; (*pStr >= '0') && (*pStr <= '9'); pStr++)
        {
            iPopul = (*pStr & 0xf) + (10 * iPopul);
        }
        if (*pStr != '\0')
        {
            pStr++;
        }

        for (iInGame = 0; *pStr2 != '\0'; pStr2++)
        {
            if ((*pStr2 < '0') || (*pStr2 > '9'))
            {
                break;
            }
            iInGame = (*pStr2 & 0xf) + (10 * iInGame);
        }
        if (*pStr2 != '\0')
        {
            pStr2++;
        }

        for (iGameCount = 0; *pStr3 != '\0'; pStr3++)
        {
            if ((*pStr3 < '0') || (*pStr3 > '9'))
            {
                break;
            }
            iGameCount = (*pStr3 & 0xf) + (10 * iGameCount);
        }
        if (*pStr3 != '\0')
        {
            pStr3++;
        }

        LobbyApiPopul(pLobbyApi, iIdx, iPopul, iInGame, iGameCount);
    }
}

void LobbyApiAsyncProcess(LobbyApiRefT* pLobbyApi, char* pData, int32_t iKind, int32_t iCode)
{
    int32_t iMessage;

    for (iMessage = 0; _LobbyApi_AsyncTable[iMessage].iKind != 0; iMessage++)
    {
        if (_LobbyApi_AsyncTable[iMessage].iKind == iKind)
        {
            _LobbyApi_AsyncTable[iMessage].pAsyncHandler(pLobbyApi, pData, iCode);
            break;
        }
    }
    if (_LobbyApi_AsyncTable[iMessage].iKind == 0)
    {
        LobbyApiPrintfCode(pLobbyApi, "lobbyapi: warning, unhandled async server message '%c%c%c%c'\n",
                           (iKind >> 24) & 0xff, (iKind >> 16) & 0xff, (iKind >> 8) & 0xff,
                           iKind & 0xff);
    }
}

void LobbyApiAsyncMoveRoom(LobbyApiRefT* pLobbyApi, char* pData)
{
    char strRoomName[36];
    int32_t iRoom;
    int32_t iRoomFlags;
    int32_t iPop;
    int32_t iInGame;
    int32_t iGameCount;

    iRoom = TagFieldGetNumber(TagFieldFind(pData, "LIDENT"), -1);
    if (iRoom >= 0)
    {
        iGameCount = TagFieldGetNumber(TagFieldFind(pData, "LGC"), -1);
        iInGame = TagFieldGetNumber(TagFieldFind(pData, "LGCOUNT"), -1);
        iPop = TagFieldGetNumber(TagFieldFind(pData, "LCOUNT"), 0);
        LobbyApiPopul(pLobbyApi, iRoom, iPop, iInGame, iGameCount);
    }

    iRoom = TagFieldGetNumber(TagFieldFind(pData, "IDENT"), 0);
    iPop = TagFieldGetNumber(TagFieldFind(pData, "COUNT"), 0);
    iInGame = TagFieldGetNumber(TagFieldFind(pData, "GCOUNT"), -1);
    iGameCount = TagFieldGetNumber(TagFieldFind(pData, "GC"), -1);
    if (iRoom != pLobbyApi->roomidx)
    {
        TagFieldGetString(TagFieldFind(pData, "NAME"), strRoomName, sizeof(strRoomName), "");
        iRoomFlags = TagFieldGetFlags(TagFieldFind(pData, "FLAGS"), 0);
        _LobbyApiAsyncProcessRoomChange(pLobbyApi, iRoom, strRoomName, iPop, iInGame,
                                        iRoomFlags, iGameCount);
    }
}