// DirtySDK 5.5.3 core/source/lobby/lobbygamemanager.c, a C file as DWARF has it (ARTIST 0x82B1E1D0..0x82B1F968).
// The static functions carry their DWARF names, locals and order.

#include "connapi.h"
#include "gamemanager.h"
#include "lobbyapi.h"
#include "lobbyname.h"
#include "lobbytagfield.h"
#include "netconn.h"
#include "dirtynet.h"
#include "dirtymem.h"
#include "dirtylib.h"

#include <stddef.h>
#include <string.h>

#define GAMEMANAGER_MEMID ('gmgr')   // ARTIST 0x82B1F8B0-0x82B1F8BC

// game manager states
enum
{
    ST_IDLE      = 0,
    ST_HOST      = 1,
    ST_LOCKED    = 2,   // waiting for ConnApi to go idle
    ST_MIGRATING = 3,
    ST_READY     = 4,
    ST_NEWHOST   = 5,   // we took over as host
    ST_MEMBER    = 6
};

struct GameManagerRefT
{
    LobbyApiRefT*         pLobbyApi;
    ConnApiRefT*          pConnApi;
    s32                   iMemGroup;
    s32                   iLobbyEventCb;
    s32                   iDiscEventCb;
    u16                   uOldGamePort;
    u16                   uOldVoipPort;
    LobbyApiPlayT         LastPlay;          // the record ConnApi was last brought in line with
    LobbyApiPlayT         CurrPlay;          // the latest record ('gnfo')
    u32                   uGameServerAddr;
    s32                   eGameServMode;
    u32                   uGameServConnMode;
    u32                   uGameServFallback;
    ConnApiCallbackT*     pConnApiCallback;   // the ConnApi callback we sit in front of
    void*                 pConnApiUserData;
    char                  strSelfName[16];
    s32                   eState;
    GameManagerCBDataT    CBData;
    GameManagerCallbackT* pCBFunction;
    void*                 pCBUserData;
    u8                    bAutoUpdate;
    u8                    bHostMigration;
    u8                    bGPSGameServ;
    u8                    bInternalServer;
    s8                    iLocked;
    u8                    bStarted;
};

CGS_STATIC_ASSERT(sizeof(LobbyApiPlayT) == 0x858, "LobbyApiPlayT");
CGS_STATIC_ASSERT(sizeof(ConnApiUserInfoT) == 0x90, "ConnApiUserInfoT");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pLobbyApi) == 0x00,
                  "GameManagerRefT::pLobbyApi");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pConnApi) == 0x04,
                  "GameManagerRefT::pConnApi");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, iMemGroup) == 0x08,
                  "GameManagerRefT::iMemGroup");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, iLobbyEventCb) == 0x0c,
                  "GameManagerRefT::iLobbyEventCb");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, iDiscEventCb) == 0x10,
                  "GameManagerRefT::iDiscEventCb");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, uOldGamePort) == 0x14,
                  "GameManagerRefT::uOldGamePort");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, uOldVoipPort) == 0x16,
                  "GameManagerRefT::uOldVoipPort");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, LastPlay) == 0x18, "GameManagerRefT::LastPlay");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, CurrPlay) == 0x870, "GameManagerRefT::CurrPlay");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, uGameServerAddr) == 0x10c8,
                  "GameManagerRefT::uGameServerAddr");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, eGameServMode) == 0x10cc,
                  "GameManagerRefT::eGameServMode");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, uGameServConnMode) == 0x10d0,
                  "GameManagerRefT::uGameServConnMode");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, uGameServFallback) == 0x10d4,
                  "GameManagerRefT::uGameServFallback");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pConnApiCallback) == 0x10d8,
                  "GameManagerRefT::pConnApiCallback");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pConnApiUserData) == 0x10dc,
                  "GameManagerRefT::pConnApiUserData");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, strSelfName) == 0x10e0,
                  "GameManagerRefT::strSelfName");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, eState) == 0x10f0, "GameManagerRefT::eState");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, CBData) == 0x10f4, "GameManagerRefT::CBData");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pCBFunction) == 0x1100,
                  "GameManagerRefT::pCBFunction");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, pCBUserData) == 0x1104,
                  "GameManagerRefT::pCBUserData");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, bAutoUpdate) == 0x1108,
                  "GameManagerRefT::bAutoUpdate");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, bHostMigration) == 0x1109,
                  "GameManagerRefT::bHostMigration");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, bGPSGameServ) == 0x110a,
                  "GameManagerRefT::bGPSGameServ");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, bInternalServer) == 0x110b,
                  "GameManagerRefT::bInternalServer");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, iLocked) == 0x110c,
                  "GameManagerRefT::iLocked");
CGS_STATIC_ASSERT(offsetof(GameManagerRefT, bStarted) == 0x110d,
                  "GameManagerRefT::bStarted");
CGS_STATIC_ASSERT(sizeof(GameManagerRefT) == 0x1110, "GameManagerRefT");

char* ds_strnzcpy(char* pDst, const char* pSrc, s32 iSize);

// The request handlers follow GameManagerRequestCb in the original (DecFIGS lobbygamemanager.c:1184 then
// :1229..:1393), so its dispatcher sees prototypes only.
s32 GameManagerHostCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
s32 GameManagerJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
s32 GameManagerQuickJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
s32 GameManagerStartCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
s32 GameManagerLeaveCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);

// ARTIST 0x82B1E1D0 (lobbygamemanager.c:154): copy a record, keeping the old AUTH string when the new record has none.
static void _UpdateRecord(LobbyApiPlayT* pDest, const LobbyApiPlayT* pSource)
{
    char strAuthBuff[64] = { 0 };

    if ((strcmp(pSource->strAuth, "") == 0) && (strcmp(pDest->strAuth, "") != 0))
    {
        strncpy(strAuthBuff, pDest->strAuth, sizeof(strAuthBuff));
        strAuthBuff[sizeof(strAuthBuff) - 1] = '\0';
    }
    memcpy(pDest, pSource, sizeof(*pDest));
    if (strcmp(strAuthBuff, "") != 0)
    {
        strncpy(pDest->strAuth, strAuthBuff, sizeof(pDest->strAuth));
        pDest->strAuth[sizeof(pDest->strAuth) - 1] = '\0';
    }
}
// lobbygamemanager.c:190
static s32 _GameManagerClientId(const char* pPersona)
{
    return NetHash(pPersona);
}
// lobbygamemanager.c:214 / :234: the request wrapper and the game-record reset the callbacks share.
static s32 _GameManagerLobbyCmd(GameManagerRefT* pGameManager, s32 iKind, const char* pParms,
                                LobbyApiCallbackT* pCallback, void* pUserData)
{
    return LobbyApiRequestCB(pGameManager->pLobbyApi, iKind, pParms, pCallback, pUserData);
}

static void _GameManagerInitGame(GameManagerRefT* pGameManager)
{
    memset(&pGameManager->LastPlay, 0, sizeof(pGameManager->LastPlay));
    pGameManager->bStarted = 0;
}
// lobbygamemanager.c:260
static void _GameManagerExecGameCallback(GameManagerRefT* pGameManager, GameManagerCBTypeE eType, s32 iData, const char* pData)
{
    pGameManager->CBData.eType = eType;
    pGameManager->CBData.iData = iData;
    pGameManager->CBData.pData = pData;
    if (pGameManager->pCBFunction != 0)
    {
        pGameManager->pCBFunction(pGameManager, &pGameManager->CBData, pGameManager->pCBUserData);
    }
}
// ARTIST 0x82B1E2E0 (lobbygamemanager.c:289)
static void _GameManagerDisconnect(GameManagerRefT* pGameManager)
{
    u8 bInGame = (u8)ConnApiStatus(pGameManager->pConnApi, 'ingm', 0, 0);

    ConnApiDisconnect(pGameManager->pConnApi);
    pGameManager->eState = ST_IDLE;
    if (pGameManager->uOldGamePort != 0)
    {
        ConnApiControl(pGameManager->pConnApi, 'gprt', pGameManager->uOldGamePort, 0, 0);
        pGameManager->uOldGamePort = 0;
    }
    if (pGameManager->uOldVoipPort != 0)
    {
        ConnApiControl(pGameManager->pConnApi, 'vprt', pGameManager->uOldVoipPort, 0, 0);
        pGameManager->uOldVoipPort = 0;
    }
    _GameManagerInitGame(pGameManager);
    pGameManager->uGameServerAddr = 0;
    if (!bInGame)
    {
        _GameManagerExecGameCallback(pGameManager, GAMEMANAGER_CBTYPE_POST_DEL, 0, 0);
    }
}
// ARTIST 0x82B1F4E8 (lobbygamemanager.c:347): log ConnApi's events, and keep the lobby's record of the session up to date.
static void _GameManagerConnApiCallback(ConnApiRefT* pConnApi, ConnApiCbInfoT* pCbInfo, void* pUserData)
{
    static const char* _StateNames[] =
    {
        "CONNAPI_STATUS_INIT",
        "CONNAPI_STATUS_CONN",
        "CONNAPI_STATUS_MNGL",
        "CONNAPI_STATUS_ACTV",
        "CONNAPI_STATUS_CLSE",
        "CONNAPI_STATUS_DISC",
        "CONNAPI_STATUS_DEST"
    };
    static const char* _TypeNames[] =
    {
        "CONNAPI_CBTYPE_GAMEEVENT",
        "CONNAPI_CBTYPE_VOIPEVENT",
        0   // ARTIST 0x82F7D780
    };
    GameManagerRefT* pGameManager = (GameManagerRefT*)pUserData;

    // 2 is the X360 module's session event.
    if (pCbInfo->eType == 2)
    {
        if (pCbInfo->eNewStatus == CONNAPI_STATUS_ACTV)
        {
            char strSess[128];
            char strNonce[16];
            char strParams[256];

            ConnApiStatus(pGameManager->pConnApi, 'sess', strSess, sizeof(strSess));
            ConnApiStatus(pGameManager->pConnApi, 'nonc', strNonce, sizeof(strNonce));
            strParams[0] = '\0';
            TagFieldSetString(strParams, sizeof(strParams), "SESS", strSess);
            TagFieldSetString(strParams, sizeof(strParams), "PLATPARAMS", strNonce);
            if (pGameManager->bStarted)
            {
                TagFieldSetNumber(strParams, sizeof(strParams), "FORCE", 1);
            }
            NetPrintf(("gamemanager: updating session info - '%s'\n", strParams));
            _GameManagerLobbyCmd(pGameManager, 'gset', strParams, 0, 0);
            if (pGameManager->eState == ST_NEWHOST)
            {
                GameManagerControl(pGameManager, 'lock', 0, 0, 0);
                pGameManager->eState = ST_HOST;
            }
        }
        if (pCbInfo->eNewStatus == CONNAPI_STATUS_DISC)
        {
            NetPrintf(("gamemanager: session has been deleted\n"));
            if (pGameManager->eState != ST_LOCKED)
            {
                _GameManagerExecGameCallback(pGameManager, GAMEMANAGER_CBTYPE_POST_DEL, 0, 0);
            }
        }
    }
    else
    {
        NetPrintf(("gamemanager: client %d) [%s] %s -> %s\n", pCbInfo->iClientId, _TypeNames[pCbInfo->eType],
            _StateNames[pCbInfo->eOldStatus], _StateNames[pCbInfo->eNewStatus]));
    }

    if (pGameManager->pConnApiCallback != 0)
    {
        pGameManager->pConnApiCallback(pConnApi, pCbInfo, pGameManager->pConnApiUserData);
    }
}
// ARTIST 0x82B1E3C8 (lobbygamemanager.c:449): take the game server out of the player list and find the host.
static void _GameManagerProcessPlayRecord(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    s32 idx, count, iHostIndex;

    for (iHostIndex = 0, count = 0, idx = 0; idx < pPlay->iCount; ++idx)
    {
        if (pPlay->aOpponents[idx].strPers[0] == '@')
        {
            pGameManager->uGameServerAddr = !pGameManager->bInternalServer ? pPlay->aOpponents[idx].uAddr : pPlay->aOpponents[idx].uLocalAddr;
        }
        else
        {
            memcpy(&pPlay->aOpponents[count], &pPlay->aOpponents[idx], sizeof(pPlay->aOpponents[count]));
            if (((pPlay->strHost[0] == '@') && (LobbyNameCmp(pPlay->strGPSHost, pPlay->aOpponents[count].strPers) == 0)) ||
                (LobbyNameCmp(pPlay->strHost, pPlay->aOpponents[count].strPers) == 0))
            {
                ds_strnzcpy(pPlay->strHost, pPlay->aOpponents[count].strPers, sizeof(pPlay->strHost));
                iHostIndex = count;
            }
            ++count;
        }
    }
    pPlay->iCount = count;
    ConnApiControl(pGameManager->pConnApi, 'hsti', iHostIndex, 0, 0);
    _UpdateRecord(&pGameManager->CurrPlay, pPlay);
}
// ARTIST 0x82B1E4D8 (lobbygamemanager.c:496): is a persona a player of the record?
static s32 _GameManagerPersInPlayRecord(const LobbyApiPlayT* pPlay, const char* pCheckPers)
{
    s32 iPlayer;
    for (iPlayer = 0; iPlayer < pPlay->iCount; ++iPlayer)
    {
        if (strcmp(pPlay->aOpponents[iPlayer].strPers, pCheckPers) == 0)
        {
            break;
        }
    }
    return iPlayer != pPlay->iCount;
}
// ARTIST 0x82B1E548 (lobbygamemanager.c:525): host or join the game's session, or wait for ConnApi to go idle first.
static u32 _GameManagerCreateGame(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    ConnApiUserInfoT ClientList[9];
    u32 uGameFlags;
    char* pGameType;
    s32 iClient;

    _GameManagerExecGameCallback(pGameManager, GAMEMANAGER_CBTYPE_PRE_ADD, 0, 0);

    if (ConnApiStatus(pGameManager->pConnApi, 'idle', 0, 0) == 0)
    {
        GameManagerControl(pGameManager, 'lock', 1, 0, 0);
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        pGameManager->eState = ST_LOCKED;
        return 0;
    }

    if (pPlay->uSysflags & 0x40000)
    {
        uGameFlags = 1;
        pGameType = "ranked";
    }
    else
    {
        uGameFlags = 0;
        pGameType = "unranked";
    }
    if (pPlay->uSysflags & 0x10000)
    {
        uGameFlags |= 2;
    }

    if (pPlay->iGameMode != -1)
    {
        pGameManager->eGameServMode = (pPlay->iGameMode == 0) ? 0 : 1;
    }
    ConnApiControl(pGameManager->pConnApi, 'gsrv', pGameManager->uGameServerAddr, pGameManager->eGameServMode, 0);

    pGameManager->uOldGamePort = (u16)ConnApiStatus(pGameManager->pConnApi, 'gprt', 0, 0);
    pGameManager->uOldVoipPort = (u16)ConnApiStatus(pGameManager->pConnApi, 'vprt', 0, 0);
    if ((pPlay->uGamePort != 0) && (pGameManager->uGameServConnMode & 1))
    {
        ConnApiControl(pGameManager->pConnApi, 'gprt', pPlay->uGamePort, 0, 0);
    }
    if ((pPlay->uVoipPort != 0) && (pGameManager->uGameServConnMode & 2))
    {
        ConnApiControl(pGameManager->pConnApi, 'vprt', pPlay->uVoipPort, 0, 0);
    }

    memset(ClientList, 0, sizeof(ClientList));
    for (iClient = 0; iClient < pPlay->iCount; ++iClient)
    {
        ds_strnzcpy(ClientList[iClient].strName, pPlay->aOpponents[iClient].strPers, sizeof(ClientList[iClient].strName));
        ds_strnzcpy(ClientList[iClient].DirtyAddr.strMachineAddr, pPlay->aOpponents[iClient].strMachineAddr, sizeof(ClientList[iClient].DirtyAddr.strMachineAddr));
        ClientList[iClient].uAddr = pPlay->aOpponents[iClient].uAddr;
        ClientList[iClient].uLocalAddr = pPlay->aOpponents[iClient].uLocalAddr;
        ClientList[iClient].uClientId = _GameManagerClientId(pPlay->aOpponents[iClient].strPers);
    }

    pGameManager->eState = (LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) == 0) ? ST_HOST : ST_MEMBER;
    if (pGameManager->eState == ST_HOST)
    {
        NetPrintf(("gamemanager: hosting %s game with %d clients\n", pGameType, iClient));
        ConnApiHost(pGameManager->pConnApi, ClientList, iClient, pPlay->iIdent, uGameFlags);
    }
    else
    {
        if (pPlay->strSess[0] == '\0')
        {
            NetPrintf(("gamemanager: deferring ConnApi creation as the session string is not yet available\n"));
            return 0;
        }
        ConnApiControl(pGameManager->pConnApi, 'sess', 0, 0, pPlay->strSess);
        ConnApiControl(pGameManager->pConnApi, 'nonc', 0, 0, pPlay->strPlatParams);
        NetPrintf(("gamemanager: connecting to %s game with %d clients\n", pGameType, iClient));
        ConnApiConnect(pGameManager->pConnApi, ClientList, iClient, pPlay->iIdent, uGameFlags);
    }
    return 1;
}
// ARTIST 0x82B1E848 (lobbygamemanager.c:657): bring ConnApi's members in line with a new record.
static u32 _GameManagerUpdateGame(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    s32 iClient;

    for (iClient = 0; iClient < pGameManager->LastPlay.iCount; ++iClient)
    {
        const char* pPers = pGameManager->LastPlay.aOpponents[iClient].strPers;
        if (!_GameManagerPersInPlayRecord(pPlay, pPers))
        {
            if (strcmp(pGameManager->strSelfName, pPers) == 0)
            {
                _GameManagerDisconnect(pGameManager);
                return 0;
            }
            NetPrintf(("gamemanager: removing client %s (%d) from game\n", pPers, iClient));
            ConnApiRemoveClient(pGameManager->pConnApi, pPers, -1);
        }
    }
    for (iClient = 0; iClient < pPlay->iCount; ++iClient)
    {
        const char* pPers = pPlay->aOpponents[iClient].strPers;
        if (!_GameManagerPersInPlayRecord(&pGameManager->LastPlay, pPers))
        {
            ConnApiUserInfoT ClientInfo;

            memset(&ClientInfo, 0, sizeof(ClientInfo));
            ds_strnzcpy(ClientInfo.strName, pPers, sizeof(ClientInfo.strName));
            ds_strnzcpy(ClientInfo.DirtyAddr.strMachineAddr, pPlay->aOpponents[iClient].strMachineAddr, sizeof(ClientInfo.DirtyAddr.strMachineAddr));
            ClientInfo.uAddr = pPlay->aOpponents[iClient].uAddr;
            ClientInfo.uLocalAddr = pPlay->aOpponents[iClient].uLocalAddr;
            ClientInfo.uClientId = _GameManagerClientId(pPlay->aOpponents[iClient].strPers);
            NetPrintf(("gamemanager: adding client %s to game\n", pPers));
            ConnApiAddClient(pGameManager->pConnApi, &ClientInfo);
        }
    }
    return 1;
}
// ARTIST 0x82B1E9B8 (lobbygamemanager.c:718)
static void _GameManagerEvent_game(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    u32 bUpdate;

    NetPrintf(("gamemanager: got 'game' event\n"));
    if (pPlay->strName[0] == '\0')
    {
        _GameManagerDisconnect(pGameManager);
        return;
    }
    if (pGameManager->bStarted)
    {
        pGameManager->bStarted = 0;
    }

    if ((pGameManager->eState != ST_MIGRATING) &&
        ((pGameManager->uGameServerAddr != 0) || (ConnApiStatus(pGameManager->pConnApi, 'peer', 0, 0) != 0)) &&
        (pGameManager->LastPlay.iCount > 0) && (LobbyNameCmp(pPlay->strHost, pGameManager->LastPlay.strHost) != 0))
    {
        // a new host in a session that can migrate
        if ((LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) != 0) && _GameManagerPersInPlayRecord(pPlay, pGameManager->strSelfName))
        {
            pGameManager->eState = ST_MIGRATING;
        }
        else if (LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) == 0)
        {
            ConnApiControl(pGameManager->pConnApi, 'migr', 1, 0, "");
            pGameManager->eState = ST_NEWHOST;
        }
    }
    else if ((pGameManager->LastPlay.iCount > 0) && (LobbyNameCmp(pPlay->strHost, pGameManager->LastPlay.strHost) != 0))
    {
        // a new host otherwise: start over once ConnApi is idle
        ConnApiDisconnect(pGameManager->pConnApi);
        GameManagerControl(pGameManager, 'lock', 1, 0, 0);
        pGameManager->eState = ST_LOCKED;
        _GameManagerInitGame(pGameManager);
        if (pPlay->uGamePort)
        {
            ConnApiControl(pGameManager->pConnApi, 'gprt', pPlay->uGamePort, 0, 0);
        }
        else
        {
            ConnApiControl(pGameManager->pConnApi, 'gprt', pGameManager->uOldGamePort, 0, 0);
        }
        if (pPlay->uVoipPort)
        {
            ConnApiControl(pGameManager->pConnApi, 'vprt', pPlay->uVoipPort, 0, 0);
        }
        else
        {
            ConnApiControl(pGameManager->pConnApi, 'vprt', pGameManager->uOldVoipPort, 0, 0);
        }
        pPlay->strSess[0] = '\0';
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        return;
    }

    if (pGameManager->eState == ST_MIGRATING)
    {
        if (pPlay->strSess[0] == '\0')
        {
            NetPrintf(("gamemanager: deferring ConnApi migration as the session string is not yet available\n"));
            return;
        }
        ConnApiControl(pGameManager->pConnApi, 'sess', 0, 0, pPlay->strSess);
        ConnApiControl(pGameManager->pConnApi, 'nonc', 0, 0, pPlay->strPlatParams);
        NetPrintf(("gamemanager: completing host migration\n"));
        ConnApiControl(pGameManager->pConnApi, 'migr', 0, 0, pPlay->strSess);
        GameManagerControl(pGameManager, 'lock', 0, 0, 0);
        pGameManager->eState = ST_MEMBER;
    }

    if (pGameManager->iLocked > 0)
    {
        NetPrintf(("gamemanager: lock mode enabled; caching game update\n"));
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        return;
    }

    if (pGameManager->LastPlay.iCount == 0)
    {
        bUpdate = _GameManagerCreateGame(pGameManager, pPlay);
    }
    else
    {
        if (pPlay->strSess[0] == '\0')
        {
            NetPrintf(("gamemanager: deferring game update as the session string is not yet available\n"));
            return;
        }
        bUpdate = pGameManager->bStarted ? 1 : _GameManagerUpdateGame(pGameManager, pPlay);
    }
    if (bUpdate == 1)
    {
        _UpdateRecord(&pGameManager->LastPlay, pPlay);
    }
}
// lobbygamemanager.c:882, inlined in the lobby event callback (0x82B1EE1C)
static void _GameManagerEvent_play(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    NetPrintf(("gamemanager: got 'play' event\n"));
    _GameManagerUpdateGame(pGameManager, pPlay);
    ConnApiStart(pGameManager->pConnApi, 0);
    pGameManager->bStarted = 1;
}
// ARTIST 0x82B1ECB8 (lobbygamemanager.c:912): 'game' / 'play' carry the game record, 'user' reports our own record.
static void _GameManagerLobbyEventCallback(LobbyApiRefT* pRef, LobbyApiMsgT* pMsg, void* pData)
{
    GameManagerRefT* pGameManager = (GameManagerRefT*)pData;
    LobbyApiUserT Self;

    LobbyApiStatus(pRef, 'self', &Self, sizeof(Self));

    if (pMsg->kind == 'user')
    {
        if ((Self.game == 0) && (pGameManager->eState != ST_IDLE) && ((pGameManager->LastPlay.uSysflags & 0x80000) != 0x80000))
        {
            _GameManagerDisconnect(pGameManager);
        }
    }
    else if ((pMsg->kind == 'game') || (pMsg->kind == 'play'))
    {
        LobbyApiPlayT Play;

        LobbyApiExtractPlayRecord(&Play, pMsg->pData);
        if (((pGameManager->LastPlay.iIdent == Play.iIdent) || (pGameManager->LastPlay.iIdent <= 0)) &&
            ((pGameManager->LastPlay.iIdent != 0) || (Self.game == Play.iIdent)))
        {
            _GameManagerProcessPlayRecord(pGameManager, &Play);
            _GameManagerExecGameCallback(pGameManager, GAMEMANAGER_CBTYPE_PLAYINFO, pMsg->kind, pMsg->pData);

            if ((pGameManager->uGameServerAddr != 0) && (Play.iCount < 1))
            {
                NetPrintf(("gamemanager: ignoring game event for server-hosted game with just the server available, but disconnecting player\n"));
                if (pGameManager->eState != ST_IDLE)
                {
                    _GameManagerDisconnect(pGameManager);
                }
                return;
            }
            if (pMsg->kind == 'game')
            {
                _GameManagerEvent_game(pGameManager, &Play);
            }
            if (pMsg->kind == 'play')
            {
                _GameManagerEvent_play(pGameManager, &Play);
            }
        }
    }
}
// ARTIST 0x82B1EE58 (lobbygamemanager.c:1004): the lobby connection dropped, so the game is over.
static void _GameManagerLobbyDisconnectCb(LobbyApiRefT* pRef, LobbyApiMsgT* pMsg, void* pData)
{
    if (pMsg->kind == 'disc')
    {
        _GameManagerDisconnect((GameManagerRefT*)pData);
    }
}
// ARTIST 0x82B1F6B0 (lobbygamemanager.c:1032)
static void _GameManagerIdle(void* pData, u32 uTick)
{
    GameManagerRefT* pGameManager = (GameManagerRefT*)pData;
    if (pGameManager->bAutoUpdate)
    {
        GameManagerUpdate(pGameManager);
    }
}

GameManagerRefT* GameManagerCreate(LobbyApiRefT* pLobbyApi, ConnApiRefT* pConnApi)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    GameManagerRefT* pGameManager = (GameManagerRefT*)DirtyMemAlloc(sizeof(GameManagerRefT), GAMEMANAGER_MEMID, iMemGroup);
    if (pGameManager == NULL)
    {
        NetPrintf(("gamemanager: could not allocate module state\n"));
        return NULL;
    }
    // ARTIST 0x82B1F718 (string 0x82F7DB2C).
    NetPrintf(("gamemanager: creating with Lobby=0x%08x and ConnApi=0x%08x\n", pLobbyApi, pConnApi));
    memset(pGameManager, 0, sizeof(*pGameManager));
    pGameManager->iMemGroup     = iMemGroup;
    pGameManager->pLobbyApi     = pLobbyApi;
    pGameManager->pConnApi      = pConnApi;
    pGameManager->iLobbyEventCb = LobbyApiSetCallback(pLobbyApi, LOBBYAPI_CBTYPE_EVNT, &_GameManagerLobbyEventCallback,
                                                      pGameManager);
    pGameManager->iDiscEventCb  = LobbyApiSetCallback(pLobbyApi, LOBBYAPI_CBTYPE_CONN, &_GameManagerLobbyDisconnectCb,
                                                      pGameManager);
    ConnApiStatus(pConnApi, 'cbfp', &pGameManager->pConnApiCallback,
                  sizeof(pGameManager->pConnApiCallback));
    ConnApiStatus(pConnApi, 'cbup', &pGameManager->pConnApiUserData,
                  sizeof(pGameManager->pConnApiUserData));
    ConnApiControl(pConnApi, 'cbfp', 0, 0, (const void*)&_GameManagerConnApiCallback);
    ConnApiControl(pConnApi, 'cbup', 0, 0, pGameManager);
    pGameManager->uGameServFallback = 0;
    pGameManager->bAutoUpdate       = 1;
    pGameManager->uGameServConnMode = 3;
    pGameManager->uOldGamePort      = 0;
    pGameManager->uOldVoipPort      = 0;
    NetConnIdleAdd(&_GameManagerIdle, pGameManager);
    return pGameManager;
}

void GameManagerOnline(GameManagerRefT* pGameManager, const char* pSelfName)
{
    ds_strnzcpy(pGameManager->strSelfName, pSelfName, sizeof(pGameManager->strSelfName));
}

void GameManagerDestroy(GameManagerRefT* pGameManager)
{
    NetPrintf(("gamemanager: destroy\n"));
    NetConnIdleDel(&_GameManagerIdle, pGameManager);
    ConnApiControl(pGameManager->pConnApi, 'cbfp', 0, 0, (const void*)pGameManager->pConnApiCallback);
    ConnApiControl(pGameManager->pConnApi, 'cbup', 0, 0, pGameManager->pConnApiUserData);
    LobbyApiClearCallback(pGameManager->pLobbyApi, pGameManager->iLobbyEventCb);
    LobbyApiClearCallback(pGameManager->pLobbyApi, pGameManager->iDiscEventCb);
    DirtyMemFree(pGameManager, GAMEMANAGER_MEMID, pGameManager->iMemGroup);
}

s32 GameManagerRequestCb(GameManagerRefT* pGameManager, s32 iKind, const char* pParams,
                                    LobbyApiCallbackT* pCallback, void* pUserData)
{
    if (iKind == 'gcre')
    {
        return GameManagerHostCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == 'gjoi')
    {
        return GameManagerJoinCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == 'gqwk')
    {
        return GameManagerQuickJoinCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == 'gsta')
    {
        return GameManagerStartCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == 'glea')
    {
        return GameManagerLeaveCb(pGameManager, pParams, pCallback, pUserData);
    }
    return LobbyApiRequestCB(pGameManager->pLobbyApi, iKind, pParams, pCallback, pUserData);
}

s32 GameManagerHostCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData)
{
    char strParams[512];
    s32 iKind;
    if (pGameManager->eState != ST_IDLE)
    {
        NetPrintf(("gamemanager: can't host game while not in idle state\n"));
        return -1;
    }
    _GameManagerInitGame(pGameManager);
    TagFieldDupl(strParams, sizeof(strParams), pParams);
    if (pGameManager->bHostMigration)
    {
        s32 iSysFlags = TagFieldGetNumber(TagFieldFind(strParams, "SYSFLAGS"), 0);
        iSysFlags |= 0x2000;
        TagFieldSetNumber(strParams, sizeof(strParams), "SYSFLAGS", iSysFlags);
    }
    iKind = pGameManager->bGPSGameServ ? 'gpsc' : 'gcre';
    return LobbyApiRequestCB(pGameManager->pLobbyApi, iKind, strParams, pCallback, pUserData);
}

s32 GameManagerJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData)
{
    // Shape of the PS3 -O0 body 0xEB1DBC: a guest join of our own game skips the state check
    // and the game-record reset.
    if (((pGameManager->eState == ST_HOST) || (pGameManager->eState == ST_MEMBER)) &&
        (TagFieldGetNumber(TagFieldFind(pParams, "IDENT"), -1) == pGameManager->LastPlay.iIdent) &&
        (TagFieldGetNumber(TagFieldFind(pParams, "GUESTS"), -1) > 0))
    {
        NetPrintf(("gamemanager: assuming game join request for game we are currently hosting is a guest join\n"));
    }
    else
    {
        if ((pGameManager->eState != ST_IDLE) && (pGameManager->eState != ST_HOST))
        {
            NetPrintf(("gamemanager: can't join game while not in idle or host state\n"));
            return -1;
        }
        _GameManagerInitGame(pGameManager);
    }
    return _GameManagerLobbyCmd(pGameManager, 'gjoi', pParams, pCallback, pUserData);
}

s32 GameManagerQuickJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                                   void* pUserData)
{
    // PS3 -O0 0xEB1F90: state check, then the record reset unless we host.
    if ((pGameManager->eState != ST_IDLE) && (pGameManager->eState != ST_HOST))
    {
        NetPrintf(("gamemanager: can't join game while not in idle or host state\n"));
        return -1;
    }
    if (pGameManager->eState != ST_HOST)
    {
        _GameManagerInitGame(pGameManager);
    }
    return _GameManagerLobbyCmd(pGameManager, 'gqwk', pParams, pCallback, pUserData);
}

s32 GameManagerStartCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                               void* pUserData)
{
    if (pGameManager->eState != ST_HOST)
    {
        NetPrintf(("gamemanager: can't start game while not in hosting state\n"));
        return -1;
    }
    return LobbyApiRequestCB(pGameManager->pLobbyApi, 'gsta', pParams, pCallback, pUserData);
}

s32 GameManagerLeaveCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                               void* pUserData)
{
    // DWARF lobbygamemanager.c:1394/1395 iCmd, strGuest (16 bytes on the X360: li r5,0x10 at
    // 0x82B1F17C; the PS3 has 20); PS3 -O0 0xEB2170 picks the command in an if/else chain.
    s32 iCmd;
    char strGuest[16];
    if (pGameManager->eState == ST_IDLE)
    {
        NetPrintf(("gamemanager: can't leave game while in idle state\n"));
        return -1;
    }
    TagFieldGetString(TagFieldFind(pParams, "GUEST"), strGuest, sizeof(strGuest), "");
    if (strGuest[0] != 0)
    {
        iCmd = 'glea';
    }
    else if ((pGameManager->bHostMigration == 0) && (pGameManager->eState == ST_HOST))
    {
        iCmd = 'gdel';
    }
    else
    {
        iCmd = 'glea';
    }
    return _GameManagerLobbyCmd(pGameManager, iCmd, pParams, pCallback, pUserData);
}

// ---- public API --------------------------------------------------------------------------

s32 GameManagerStatus(GameManagerRefT* pGameManager, s32 iSelect, void* pBuf, s32 iBufSize)
{
    if (iSelect == 'gnfo')
    {
        if ((pBuf != NULL) && (iBufSize == sizeof(LobbyApiPlayT)))
        {
            memcpy(pBuf, &pGameManager->CurrPlay, sizeof(LobbyApiPlayT));
            return 0;
        }
        return -1;
    }
    if (iSelect == 'gsrv')
    {
        return pGameManager->bGPSGameServ;
    }
    if (iSelect == 'gsga')
    {
        return pGameManager->uGameServerAddr != 0;
    }
    if (iSelect == 'idle')
    {
        return pGameManager->eState == ST_IDLE;
    }
    if (iSelect == 'mgrt')
    {
        return pGameManager->bHostMigration;
    }
    return -1;
}

s32 GameManagerControl(GameManagerRefT* pGameManager, s32 iControl, s32 iValue, s32 iValue2, void* pValue)
{
    if (iControl == 'auto')
    {
        pGameManager->bAutoUpdate = (u8)iValue;
        return 0;
    }
    if (iControl == 'gsrv')
    {
        pGameManager->bGPSGameServ  = (u8)iValue;
        pGameManager->eGameServMode = iValue2;
        return 0;
    }
    if (iControl == 'gsv2')
    {
        pGameManager->uGameServConnMode = (u32)iValue;
        pGameManager->uGameServFallback = (u32)iValue2;
        return ConnApiControl(pGameManager->pConnApi, 'gsv2', iValue, iValue2, pValue);
    }
    if (iControl == 'isrv')
    {
        pGameManager->bInternalServer = (u8)iValue;
        return 0;
    }
    if (iControl == 'lock')
    {
        // ARTIST 0x82B1F354..0x82B1F418: the three lock transitions are one if/else-if
        // chain that joins a single `return 0` (0x82B1F414).
        if ((pGameManager->iLocked == 1) && (iValue == 0))
        {
            NetPrintf(("gamemanager: unlocking game object state and processing most recent game update\n"));
            pGameManager->iLocked = 0;
            if (pGameManager->CurrPlay.iIdent != 0)
            {
                _GameManagerEvent_game(pGameManager, &pGameManager->CurrPlay);
            }
        }
        else if ((pGameManager->iLocked == 0) && (iValue == 1))
        {
            NetPrintf(("gamemanager: locking game object state\n"));
            pGameManager->iLocked = 1;
            memset(&pGameManager->CurrPlay, 0, sizeof(pGameManager->CurrPlay));
        }
        else if ((pGameManager->iLocked > 0) || (iValue == 1))
        {
            pGameManager->iLocked = (s8)(pGameManager->iLocked + ((iValue == 0) ? -1 : 1));
            NetPrintf(("gamemanager: refcounting game object lock state to %d\n", pGameManager->iLocked));
        }
        return 0;
    }
    if (iControl == 'mgrt')
    {
        pGameManager->bHostMigration = (u8)iValue;
        return 0;
    }
    return -1;
}

void GameManagerSetCallback(GameManagerRefT* pGameManager, GameManagerCallbackT* pCB, void* pUserData)
{
    pGameManager->pCBFunction = pCB;
    pGameManager->pCBUserData = pUserData;
}

void GameManagerUpdate(GameManagerRefT* pGameManager)
{
    if ((pGameManager->eState == ST_LOCKED) &&
        (ConnApiStatus(pGameManager->pConnApi, 'idle', NULL, 0) != 0))
    {
        GameManagerControl(pGameManager, 'lock', 0, 0, NULL);
        if (pGameManager->eState == ST_LOCKED)
        {
            pGameManager->eState = ST_READY;
        }
    }
}
