// Native X360 GameManager implementation. Public entry points and the private
// GameManagerRefT offsets follow ARTIST (0x82B1F1E0-0x82B1F968); lobby, ConnApi
// and idle callbacks follow 0x82B1ECB8, 0x82B1EE58, 0x82B1F4E8 and 0x82B1F6B0.

#include "gamemanager.h"
#include "lobbyapi.h"
#include "lobbyname.h"
#include "lobbytagfield.h"
#include "connapi.h"
#include "netconn.h"
#include "dirtynet.h"
#include "dirtymem.h"
#include "dirtylib.h"

#include <stddef.h>
#include <string.h>

namespace
{
    static s32 FourCC(char a, char b, char c, char d)
    {
        return (s32)(((u32)(u8)a << 24) | ((u32)(u8)b << 16) | ((u32)(u8)c << 8) | (u32)(u8)d);
    }

    const s32 KI_MEMID = 0x676D6772; // 'gmgr', ARTIST 0x82B1F8B0-0x82B1F8BC.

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
}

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

extern "C" char* ds_strnzcpy(char* pDst, const char* pSrc, s32 iSize);

// The request handlers follow GameManagerRequestCb in the original (DecFIGS lobbygamemanager.c:1184 then
// :1229..:1393), so its dispatcher sees prototypes only.
extern "C" s32 GameManagerHostCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
extern "C" s32 GameManagerJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
extern "C" s32 GameManagerQuickJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
extern "C" s32 GameManagerStartCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);
extern "C" s32 GameManagerLeaveCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData);

// ---- internal helpers --------------------------------------------------------------------

static void _GameManagerExecCallback(GameManagerRefT* pGameManager, GameManagerCBTypeE eType, s32 iData,
                                     const char* pData)
{
    pGameManager->CBData.eType = eType;
    pGameManager->CBData.iData = iData;
    pGameManager->CBData.pData = pData;
    if (pGameManager->pCBFunction != NULL)
    {
        pGameManager->pCBFunction(pGameManager, &pGameManager->CBData, pGameManager->pCBUserData);
    }
}

// Copy a record, keeping the old AUTH string when the new record carries none.
static void _UpdateRecord(LobbyApiPlayT* pDest, const LobbyApiPlayT* pSource)
{
    char strAuth[64];
    memset(strAuth, 0, sizeof(strAuth));
    if ((pSource->strAuth[0] == 0) && (pDest->strAuth[0] != 0))
    {
        strncpy(strAuth, pDest->strAuth, sizeof(strAuth));
        strAuth[sizeof(strAuth) - 1] = 0;
    }
    memcpy(pDest, pSource, sizeof(*pDest));
    if (strAuth[0] != 0)
    {
        strncpy(pDest->strAuth, strAuth, sizeof(pDest->strAuth));
        pDest->strAuth[sizeof(pDest->strAuth) - 1] = 0;
    }
}

// Is persona pCheckPers a player of pPlay (exact compare)?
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

static void _GameManagerDisconnect(GameManagerRefT* pGameManager)
{
    const u8 bInGame = (u8)ConnApiStatus(pGameManager->pConnApi, FourCC('i', 'n', 'g', 'm'), NULL, 0);
    ConnApiDisconnect(pGameManager->pConnApi);
    pGameManager->eState = ST_IDLE;
    if (pGameManager->uOldGamePort != 0)
    {
        ConnApiControl(pGameManager->pConnApi, FourCC('g', 'p', 'r', 't'), pGameManager->uOldGamePort, 0, NULL);
        pGameManager->uOldGamePort = 0;
    }
    if (pGameManager->uOldVoipPort != 0)
    {
        ConnApiControl(pGameManager->pConnApi, FourCC('v', 'p', 'r', 't'), pGameManager->uOldVoipPort, 0, NULL);
        pGameManager->uOldVoipPort = 0;
    }
    memset(&pGameManager->LastPlay, 0, sizeof(pGameManager->LastPlay));
    pGameManager->bStarted        = 0;
    pGameManager->uGameServerAddr = 0;
    if (!bInGame)
    {
        _GameManagerExecCallback(pGameManager, GAMEMANAGER_CBTYPE_POST_DEL, 0, NULL);
    }
}

// Drop game-server entries, find the host, compact the player table and store the record.
static void _GameManagerProcessPlayRecord(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    s32 iHostIndex = 0;
    s32 iCount = 0;
    for (s32 iPlayer = 0; iPlayer < pPlay->iCount; ++iPlayer)
    {
        const LobbyApiPlayerT* pSource = &pPlay->aOpponents[iPlayer];
        if (pSource->strPers[0] == '@')
        {
            pGameManager->uGameServerAddr = pGameManager->bInternalServer ? pSource->uLocalAddr : pSource->uAddr;
            continue;
        }
        LobbyApiPlayerT* pDest = &pPlay->aOpponents[iCount];
        memcpy(pDest, pSource, sizeof(*pDest));
        if (((pPlay->strHost[0] == '@') && (LobbyNameCmp(pPlay->strGPSHost, pDest->strPers) == 0)) ||
            (LobbyNameCmp(pPlay->strHost, pDest->strPers) == 0))
        {
            strncpy(pPlay->strHost, pDest->strPers, sizeof(pPlay->strHost));
            pPlay->strHost[sizeof(pPlay->strHost) - 1] = 0;
            iHostIndex = iCount;
        }
        ++iCount;
    }
    pPlay->iCount = iCount;
    ConnApiControl(pGameManager->pConnApi, FourCC('h', 's', 't', 'i'), iHostIndex, 0, NULL);
    _UpdateRecord(&pGameManager->CurrPlay, pPlay);
}

static void _GameManagerFillClient(ConnApiUserInfoT* pClient, const LobbyApiPlayerT* pPlayer)
{
    memset(pClient, 0, sizeof(*pClient));
    strncpy(pClient->strName, pPlayer->strPers, sizeof(pClient->strName) - 1);
    strncpy(pClient->DirtyAddr.strMachineAddr, pPlayer->strMachineAddr, sizeof(pClient->DirtyAddr.strMachineAddr) - 1);
    pClient->uAddr      = pPlayer->uAddr;
    pClient->uLocalAddr = pPlayer->uLocalAddr;
    pClient->uClientId  = (u32)NetHash(pPlayer->strPers);
}

// A game we are not yet connected for: host or connect ConnApi, or wait for it to go idle.
// Returns 1 when ConnApi was started.
static s32 _GameManagerCreateGame(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    _GameManagerExecCallback(pGameManager, GAMEMANAGER_CBTYPE_PRE_ADD, 0, NULL);

    if (ConnApiStatus(pGameManager->pConnApi, FourCC('i', 'd', 'l', 'e'), NULL, 0) == 0)
    {
        GameManagerControl(pGameManager, FourCC('l', 'o', 'c', 'k'), 1, 0, NULL);
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        pGameManager->eState = ST_LOCKED;
        return 0;
    }

    s32 iGameFlags = ((pPlay->uSysflags & 0x40000) != 0) ? 1 : 0;   // ranked
    if ((pPlay->uSysflags & 0x10000) != 0)
    {
        iGameFlags |= 2;
    }
    if (pPlay->iGameMode != -1)
    {
        pGameManager->eGameServMode = (pPlay->iGameMode != 0) ? 1 : 0;
    }
    ConnApiControl(pGameManager->pConnApi, FourCC('g', 's', 'r', 'v'), (s32)pGameManager->uGameServerAddr,
                   pGameManager->eGameServMode, NULL);
    pGameManager->uOldGamePort = (u16)ConnApiStatus(pGameManager->pConnApi, FourCC('g', 'p', 'r', 't'), NULL, 0);
    pGameManager->uOldVoipPort = (u16)ConnApiStatus(pGameManager->pConnApi, FourCC('v', 'p', 'r', 't'), NULL, 0);
    if ((pPlay->uGamePort != 0) && ((pGameManager->uGameServConnMode & 1) != 0))
    {
        ConnApiControl(pGameManager->pConnApi, FourCC('g', 'p', 'r', 't'), pPlay->uGamePort, 0, NULL);
    }
    if ((pPlay->uVoipPort != 0) && ((pGameManager->uGameServConnMode & 2) != 0))
    {
        ConnApiControl(pGameManager->pConnApi, FourCC('v', 'p', 'r', 't'), pPlay->uVoipPort, 0, NULL);
    }

    ConnApiUserInfoT aClients[9];
    s32 iClient;
    memset(aClients, 0, sizeof(aClients));
    for (iClient = 0; (iClient < pPlay->iCount) && (iClient < 9); ++iClient)
    {
        _GameManagerFillClient(&aClients[iClient], &pPlay->aOpponents[iClient]);
    }

    const bool bOurGame = LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) == 0;
    pGameManager->eState = bOurGame ? ST_HOST : ST_MEMBER;
    if (bOurGame)
    {
        NetPrintf(("gamemanager: hosting %s game with %d clients\n", (iGameFlags & 1) ? "ranked" : "unranked", iClient));
        ConnApiHost(pGameManager->pConnApi, aClients, iClient, pPlay->iIdent, iGameFlags);
        return 1;
    }
    if (pPlay->strSess[0] == 0)
    {
        NetPrintf(("gamemanager: deferring ConnApi creation as the session string is not yet available\n"));
        return 0;
    }
    ConnApiControl(pGameManager->pConnApi, FourCC('s', 'e', 's', 's'), 0, 0, pPlay->strSess);
    ConnApiControl(pGameManager->pConnApi, FourCC('n', 'o', 'n', 'c'), 0, 0, pPlay->strPlatParams);
    NetPrintf(("gamemanager: connecting to %s game with %d clients\n", (iGameFlags & 1) ? "ranked" : "unranked", iClient));
    ConnApiConnect(pGameManager->pConnApi, aClients, iClient, pPlay->iIdent, iGameFlags);
    return 1;
}

// Bring ConnApi's member list in line with a new record. Returns 1, or 0 when we are no
// longer in the game (the game is then over).
static s32 _GameManagerUpdateGame(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    for (s32 iPlayer = 0; iPlayer < pGameManager->LastPlay.iCount; ++iPlayer)
    {
        const char* pPers = pGameManager->LastPlay.aOpponents[iPlayer].strPers;
        if (_GameManagerPersInPlayRecord(pPlay, pPers))
        {
            continue;
        }
        if (strcmp(pGameManager->strSelfName, pPers) == 0)
        {
            _GameManagerDisconnect(pGameManager);
            return 0;
        }
        NetPrintf(("gamemanager: removing client %s (%d) from game\n", pPers, iPlayer));
        ConnApiRemoveClient(pGameManager->pConnApi, pPers, -1);
    }
    for (s32 iPlayer = 0; iPlayer < pPlay->iCount; ++iPlayer)
    {
        const char* pPers = pPlay->aOpponents[iPlayer].strPers;
        if (_GameManagerPersInPlayRecord(&pGameManager->LastPlay, pPers))
        {
            continue;
        }
        ConnApiUserInfoT ClientInfo;
        _GameManagerFillClient(&ClientInfo, &pPlay->aOpponents[iPlayer]);
        NetPrintf(("gamemanager: adding client %s to game\n", pPers));
        ConnApiAddClient(pGameManager->pConnApi, &ClientInfo);
    }
    return 1;
}

static void _GameManagerEvent_game(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    NetPrintf(("gamemanager: got 'game' event\n"));
    if (pPlay->strName[0] == 0)
    {
        _GameManagerDisconnect(pGameManager);
        return;
    }
    if (pGameManager->bStarted)
    {
        pGameManager->bStarted = 0;
    }

    const bool bHostChanged = (pGameManager->LastPlay.iCount > 0) &&
                              (LobbyNameCmp(pPlay->strHost, pGameManager->LastPlay.strHost) != 0);
    if ((pGameManager->eState != ST_MIGRATING) &&
        ((pGameManager->uGameServerAddr != 0) ||
         (ConnApiStatus(pGameManager->pConnApi, FourCC('p', 'e', 'e', 'r'), NULL, 0) != 0)) &&
        bHostChanged)
    {
        // peer-hosted game with a new host: migrate
        if ((LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) != 0) &&
            _GameManagerPersInPlayRecord(pPlay, pGameManager->strSelfName))
        {
            pGameManager->eState = ST_MIGRATING;
        }
        else if (LobbyNameCmp(pPlay->strHost, pGameManager->strSelfName) == 0)
        {
            ConnApiControl(pGameManager->pConnApi, FourCC('m', 'i', 'g', 'r'), 1, 0, "");
            pGameManager->eState = ST_NEWHOST;
        }
    }
    else if (bHostChanged)
    {
        // a new host without peer hosting: start over once ConnApi is idle
        ConnApiDisconnect(pGameManager->pConnApi);
        GameManagerControl(pGameManager, FourCC('l', 'o', 'c', 'k'), 1, 0, NULL);
        pGameManager->eState = ST_LOCKED;
        memset(&pGameManager->LastPlay, 0, sizeof(pGameManager->LastPlay));
        pGameManager->bStarted = 0;
        ConnApiControl(pGameManager->pConnApi, FourCC('g', 'p', 'r', 't'),
                       (pPlay->uGamePort != 0) ? pPlay->uGamePort : pGameManager->uOldGamePort, 0, NULL);
        ConnApiControl(pGameManager->pConnApi, FourCC('v', 'p', 'r', 't'),
                       (pPlay->uVoipPort != 0) ? pPlay->uVoipPort : pGameManager->uOldVoipPort, 0, NULL);
        pPlay->strSess[0] = 0;
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        return;
    }

    if (pGameManager->eState == ST_MIGRATING)
    {
        if (pPlay->strSess[0] == 0)
        {
            NetPrintf(("gamemanager: deferring ConnApi migration as the session string is not yet available\n"));
            return;
        }
        ConnApiControl(pGameManager->pConnApi, FourCC('s', 'e', 's', 's'), 0, 0, pPlay->strSess);
        ConnApiControl(pGameManager->pConnApi, FourCC('n', 'o', 'n', 'c'), 0, 0, pPlay->strPlatParams);
        NetPrintf(("gamemanager: completing host migration\n"));
        ConnApiControl(pGameManager->pConnApi, FourCC('m', 'i', 'g', 'r'), 0, 0, pPlay->strSess);
        GameManagerControl(pGameManager, FourCC('l', 'o', 'c', 'k'), 0, 0, NULL);
        pGameManager->eState = ST_MEMBER;
    }

    if (pGameManager->iLocked > 0)
    {
        NetPrintf(("gamemanager: lock mode enabled; caching game update\n"));
        _UpdateRecord(&pGameManager->CurrPlay, pPlay);
        return;
    }

    s32 iResult;
    if (pGameManager->LastPlay.iCount != 0)
    {
        if (pPlay->strSess[0] == 0)
        {
            NetPrintf(("gamemanager: deferring game update as the session string is not yet available\n"));
            return;
        }
        iResult = pGameManager->bStarted ? 1 : _GameManagerUpdateGame(pGameManager, pPlay);
    }
    else
    {
        iResult = _GameManagerCreateGame(pGameManager, pPlay);
    }
    if (iResult == 1)
    {
        _UpdateRecord(&pGameManager->LastPlay, pPlay);
    }
}

// DWARF lobbygamemanager.c:882; ARTIST has it inlined in the lobby event callback (0x82B1EE1C..0x82B1EE34).
static void _GameManagerEvent_play(GameManagerRefT* pGameManager, LobbyApiPlayT* pPlay)
{
    NetPrintf(("gamemanager: got 'play' event\n"));
    _GameManagerUpdateGame(pGameManager, pPlay);
    ConnApiStart(pGameManager->pConnApi, 0);
    pGameManager->bStarted = 1;
}

// Lobby events: 'game' / 'play' carry the game record, 'user' reports our own record.
static void _GameManagerLobbyEventCallback(LobbyApiRefT* pLobbyApi, LobbyApiMsgT* pMsg, void* pUserData)
{
    GameManagerRefT* pGameManager = (GameManagerRefT*)pUserData;
    LobbyApiUserT Self;
    LobbyApiStatus(pLobbyApi, FourCC('s', 'e', 'l', 'f'), &Self, sizeof(Self));

    if (pMsg->kind == FourCC('u', 's', 'e', 'r'))
    {
        if ((Self.game != 0) || (pGameManager->eState == ST_IDLE))
        {
            return;
        }
        if ((pGameManager->LastPlay.uSysflags & 0x80000) != 0x80000)
        {
            _GameManagerDisconnect(pGameManager);
        }
        return;
    }
    if ((pMsg->kind != FourCC('g', 'a', 'm', 'e')) && (pMsg->kind != FourCC('p', 'l', 'a', 'y')))
    {
        return;
    }

    LobbyApiPlayT Play;
    LobbyApiExtractPlayRecord(&Play, pMsg->pData);
    if (!(((pGameManager->LastPlay.iIdent == Play.iIdent) || (pGameManager->LastPlay.iIdent <= 0)) &&
          ((pGameManager->LastPlay.iIdent != 0) || (Self.game == Play.iIdent))))
    {
        return;
    }

    _GameManagerProcessPlayRecord(pGameManager, &Play);
    _GameManagerExecCallback(pGameManager, GAMEMANAGER_CBTYPE_PLAYINFO, pMsg->kind, pMsg->pData);

    if ((pGameManager->uGameServerAddr != 0) && (Play.iCount < 1))
    {
        NetPrintf(("gamemanager: ignoring game event for server-hosted game with just the server available, but disconnecting player\n"));
        if (pGameManager->eState != ST_IDLE)
        {
            _GameManagerDisconnect(pGameManager);
        }
        return;
    }
    if (pMsg->kind == FourCC('g', 'a', 'm', 'e'))
    {
        _GameManagerEvent_game(pGameManager, &Play);
    }
    if (pMsg->kind == FourCC('p', 'l', 'a', 'y'))
    {
        _GameManagerEvent_play(pGameManager, &Play);
    }
}

// The lobby connection dropped: the game is over.
static void _GameManagerLobbyDisconnectCb(LobbyApiRefT* /*pLobbyApi*/, LobbyApiMsgT* pMsg, void* pUserData)
{
    if (pMsg->kind == FourCC('d', 'i', 's', 'c'))
    {
        _GameManagerDisconnect((GameManagerRefT*)pUserData);
    }
}

// ConnApi status changes: session events drive the lobby record, then the previous
// ConnApi callback sees every event.
static void _GameManagerConnApiCallback(ConnApiRefT* pConnApi, ConnApiCbInfoT* pCbInfo, void* pUserData)
{
    GameManagerRefT* pGameManager = (GameManagerRefT*)pUserData;
    if (pCbInfo->eType == 2)
    {
        if (pCbInfo->eNewStatus == 3)
        {
            char strSess[128];
            char strNonce[16];
            char strRequest[256];
            memset(strSess, 0, sizeof(strSess));
            memset(strNonce, 0, sizeof(strNonce));
            ConnApiStatus(pGameManager->pConnApi, FourCC('s', 'e', 's', 's'), strSess, sizeof(strSess));
            ConnApiStatus(pGameManager->pConnApi, FourCC('n', 'o', 'n', 'c'), strNonce, sizeof(strNonce));
            strRequest[0] = 0;
            TagFieldSetString(strRequest, sizeof(strRequest), "SESS", strSess);
            TagFieldSetString(strRequest, sizeof(strRequest), "PLATPARAMS", strNonce);
            if (pGameManager->bStarted)
            {
                TagFieldSetNumber(strRequest, sizeof(strRequest), "FORCE", 1);
            }
            NetPrintf(("gamemanager: updating session info - '%s'\n", strRequest));
            LobbyApiRequestCB(pGameManager->pLobbyApi, FourCC('g', 's', 'e', 't'), strRequest, NULL, NULL);
            if (pGameManager->eState == ST_NEWHOST)
            {
                GameManagerControl(pGameManager, FourCC('l', 'o', 'c', 'k'), 0, 0, NULL);
                pGameManager->eState = ST_HOST;
            }
        }
        if (pCbInfo->eNewStatus == 5)
        {
            NetPrintf(("gamemanager: session has been deleted\n"));
            if (pGameManager->eState != ST_LOCKED)
            {
                _GameManagerExecCallback(pGameManager, GAMEMANAGER_CBTYPE_POST_DEL, 0, NULL);
            }
        }
    }
    if (pGameManager->pConnApiCallback != NULL)
    {
        pGameManager->pConnApiCallback(pConnApi, pCbInfo, pGameManager->pConnApiUserData);
    }
}

static void _GameManagerIdle(void* pData, u32 /*uTick*/)
{
    GameManagerRefT* pGameManager = (GameManagerRefT*)pData;
    if (pGameManager->bAutoUpdate)
    {
        GameManagerUpdate(pGameManager);
    }
}

// DWARF lobbygamemanager.c:214 / :234 -- the request wrapper and the game-record reset the
// request callbacks share (inlined by ARTIST; PS3 -O0 0xEAF67C calls _GameManagerInitGame).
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

extern "C" GameManagerRefT* GameManagerCreate(LobbyApiRefT* pLobbyApi, ConnApiRefT* pConnApi)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    GameManagerRefT* pGameManager = (GameManagerRefT*)DirtyMemAlloc(sizeof(GameManagerRefT), KI_MEMID, iMemGroup);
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
    ConnApiStatus(pConnApi, FourCC('c', 'b', 'f', 'p'), &pGameManager->pConnApiCallback,
                  sizeof(pGameManager->pConnApiCallback));
    ConnApiStatus(pConnApi, FourCC('c', 'b', 'u', 'p'), &pGameManager->pConnApiUserData,
                  sizeof(pGameManager->pConnApiUserData));
    ConnApiControl(pConnApi, FourCC('c', 'b', 'f', 'p'), 0, 0, (const void*)&_GameManagerConnApiCallback);
    ConnApiControl(pConnApi, FourCC('c', 'b', 'u', 'p'), 0, 0, pGameManager);
    pGameManager->uGameServFallback = 0;
    pGameManager->bAutoUpdate       = 1;
    pGameManager->uGameServConnMode = 3;
    pGameManager->uOldGamePort      = 0;
    pGameManager->uOldVoipPort      = 0;
    NetConnIdleAdd(&_GameManagerIdle, pGameManager);
    return pGameManager;
}

extern "C" void GameManagerOnline(GameManagerRefT* pGameManager, const char* pSelfName)
{
    ds_strnzcpy(pGameManager->strSelfName, pSelfName, sizeof(pGameManager->strSelfName));
}

extern "C" void GameManagerDestroy(GameManagerRefT* pGameManager)
{
    NetPrintf(("gamemanager: destroy\n"));
    NetConnIdleDel(&_GameManagerIdle, pGameManager);
    ConnApiControl(pGameManager->pConnApi, FourCC('c', 'b', 'f', 'p'), 0, 0, (const void*)pGameManager->pConnApiCallback);
    ConnApiControl(pGameManager->pConnApi, FourCC('c', 'b', 'u', 'p'), 0, 0, pGameManager->pConnApiUserData);
    LobbyApiClearCallback(pGameManager->pLobbyApi, pGameManager->iLobbyEventCb);
    LobbyApiClearCallback(pGameManager->pLobbyApi, pGameManager->iDiscEventCb);
    DirtyMemFree(pGameManager, KI_MEMID, pGameManager->iMemGroup);
}

extern "C" s32 GameManagerRequestCb(GameManagerRefT* pGameManager, s32 iKind, const char* pParams,
                                    LobbyApiCallbackT* pCallback, void* pUserData)
{
    if (iKind == FourCC('g', 'c', 'r', 'e'))
    {
        return GameManagerHostCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == FourCC('g', 'j', 'o', 'i'))
    {
        return GameManagerJoinCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == FourCC('g', 'q', 'w', 'k'))
    {
        return GameManagerQuickJoinCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == FourCC('g', 's', 't', 'a'))
    {
        return GameManagerStartCb(pGameManager, pParams, pCallback, pUserData);
    }
    if (iKind == FourCC('g', 'l', 'e', 'a'))
    {
        return GameManagerLeaveCb(pGameManager, pParams, pCallback, pUserData);
    }
    return LobbyApiRequestCB(pGameManager->pLobbyApi, iKind, pParams, pCallback, pUserData);
}

extern "C" s32 GameManagerHostCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                              void* pUserData)
{
    if (pGameManager->eState != ST_IDLE)
    {
        NetPrintf(("gamemanager: can't host game while not in idle state\n"));
        return -1;
    }
    char strParams[512];
    _GameManagerInitGame(pGameManager);
    TagFieldDupl(strParams, sizeof(strParams), pParams);
    if (pGameManager->bHostMigration)
    {
        s32 iSysFlags = TagFieldGetNumber(TagFieldFind(strParams, "SYSFLAGS"), 0);
        iSysFlags |= 0x2000;
        TagFieldSetNumber(strParams, sizeof(strParams), "SYSFLAGS", iSysFlags);
    }
    const s32 iKind = pGameManager->bGPSGameServ ? FourCC('g', 'p', 's', 'c') : FourCC('g', 'c', 'r', 'e');
    return LobbyApiRequestCB(pGameManager->pLobbyApi, iKind, strParams, pCallback, pUserData);
}

extern "C" s32 GameManagerJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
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
    return _GameManagerLobbyCmd(pGameManager, FourCC('g', 'j', 'o', 'i'), pParams, pCallback, pUserData);
}

extern "C" s32 GameManagerQuickJoinCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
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
    return _GameManagerLobbyCmd(pGameManager, FourCC('g', 'q', 'w', 'k'), pParams, pCallback, pUserData);
}

extern "C" s32 GameManagerStartCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                               void* pUserData)
{
    if (pGameManager->eState != ST_HOST)
    {
        NetPrintf(("gamemanager: can't start game while not in hosting state\n"));
        return -1;
    }
    return LobbyApiRequestCB(pGameManager->pLobbyApi, FourCC('g', 's', 't', 'a'), pParams, pCallback, pUserData);
}

extern "C" s32 GameManagerLeaveCb(GameManagerRefT* pGameManager, const char* pParams, LobbyApiCallbackT* pCallback,
                               void* pUserData)
{
    if (pGameManager->eState == ST_IDLE)
    {
        NetPrintf(("gamemanager: can't leave game while in idle state\n"));
        return -1;
    }
    // DWARF lobbygamemanager.c:1394/1395 iCmd, strGuest (16 bytes on the X360: li r5,0x10 at
    // 0x82B1F17C; the PS3 has 20); PS3 -O0 0xEB2170 picks the command in an if/else chain.
    s32 iCmd;
    char strGuest[16];
    TagFieldGetString(TagFieldFind(pParams, "GUEST"), strGuest, sizeof(strGuest), "");
    if (strGuest[0] != 0)
    {
        iCmd = FourCC('g', 'l', 'e', 'a');
    }
    else if ((pGameManager->bHostMigration == 0) && (pGameManager->eState == ST_HOST))
    {
        iCmd = FourCC('g', 'd', 'e', 'l');
    }
    else
    {
        iCmd = FourCC('g', 'l', 'e', 'a');
    }
    return _GameManagerLobbyCmd(pGameManager, iCmd, pParams, pCallback, pUserData);
}

// ---- public API --------------------------------------------------------------------------

extern "C" s32 GameManagerStatus(GameManagerRefT* pGameManager, s32 iSelect, void* pBuf, s32 iBufSize)
{
    if (iSelect == FourCC('g', 'n', 'f', 'o'))
    {
        if ((pBuf != NULL) && (iBufSize == sizeof(LobbyApiPlayT)))
        {
            memcpy(pBuf, &pGameManager->CurrPlay, sizeof(LobbyApiPlayT));
            return 0;
        }
        return -1;
    }
    if (iSelect == FourCC('g', 's', 'r', 'v'))
    {
        return pGameManager->bGPSGameServ;
    }
    if (iSelect == FourCC('g', 's', 'g', 'a'))
    {
        return pGameManager->uGameServerAddr != 0;
    }
    if (iSelect == FourCC('i', 'd', 'l', 'e'))
    {
        return pGameManager->eState == ST_IDLE;
    }
    if (iSelect == FourCC('m', 'g', 'r', 't'))
    {
        return pGameManager->bHostMigration;
    }
    return -1;
}

extern "C" s32 GameManagerControl(GameManagerRefT* pGameManager, s32 iControl, s32 iValue, s32 iValue2, void* pValue)
{
    if (iControl == FourCC('a', 'u', 't', 'o'))
    {
        pGameManager->bAutoUpdate = (u8)iValue;
        return 0;
    }
    if (iControl == FourCC('g', 's', 'r', 'v'))
    {
        pGameManager->bGPSGameServ  = (u8)iValue;
        pGameManager->eGameServMode = iValue2;
        return 0;
    }
    if (iControl == FourCC('g', 's', 'v', '2'))
    {
        pGameManager->uGameServConnMode = (u32)iValue;
        pGameManager->uGameServFallback = (u32)iValue2;
        return ConnApiControl(pGameManager->pConnApi, FourCC('g', 's', 'v', '2'), iValue, iValue2, pValue);
    }
    if (iControl == FourCC('i', 's', 'r', 'v'))
    {
        pGameManager->bInternalServer = (u8)iValue;
        return 0;
    }
    if (iControl == FourCC('l', 'o', 'c', 'k'))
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
    if (iControl == FourCC('m', 'g', 'r', 't'))
    {
        pGameManager->bHostMigration = (u8)iValue;
        return 0;
    }
    return -1;
}

extern "C" void GameManagerSetCallback(GameManagerRefT* pGameManager, GameManagerCallbackT* pCB, void* pUserData)
{
    pGameManager->pCBFunction = pCB;
    pGameManager->pCBUserData = pUserData;
}

extern "C" void GameManagerUpdate(GameManagerRefT* pGameManager)
{
    if ((pGameManager->eState == ST_LOCKED) &&
        (ConnApiStatus(pGameManager->pConnApi, FourCC('i', 'd', 'l', 'e'), NULL, 0) != 0))
    {
        GameManagerControl(pGameManager, FourCC('l', 'o', 'c', 'k'), 0, 0, NULL);
        if (pGameManager->eState == ST_LOCKED)
        {
            pGameManager->eState = ST_READY;
        }
    }
}
