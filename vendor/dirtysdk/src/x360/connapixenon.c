// DirtySDK 5.5.3 connapixenon.c, the X360 half of connapi.c (its log lines name it: 0x82F7B9xx "connapixenon:"), a C file.
// The static functions carry the names, locals and order DWARF gives connapi.c.

#include <xtl.h>
#include "connapi.h"
#include "prototunnel.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "platform.h"
#include "voip.h"
#include "netconn.h"
#include "dirtylib_x360_internal.h"
#include <stddef.h>
#include <string.h>

typedef struct ProtoMangleRefT ProtoMangleRefT;
s32 ProtoMangleControl(ProtoMangleRefT*, s32, s32, s32, const void*);
VoipRefT* VoipStartup(s32);
void VoipSetLocalUser(VoipRefT*, const char*);
char* ds_strnzcpy(char*, const char*, s32);

typedef struct ConnApiRefT ConnApiRefT;
struct ConnApiRefT
{
    ConnApiCallbackT* pCallback;
    void* pUserData;
    s32 iMemGroup;
    u32 uClientId;
    u16 uGamePort, uVoipPort, uConnFlags, uGameServConnMode, uGameServFallback;
    char strGameName[32];
    u32 uGameServAddr;
    s32 eGameServMode;
    u32 uGameFlags;
    s32 iLinkBufSize;
    ProtoMangleRefT* pProtoMangle;
    ProtoTunnelRefT* pProtoTunnel;
    s32 iTunnelPort;
    VoipRefT* pVoipRef;
    char strSelfName[32];
    DirtyAddrT SelfAddr;
    s32 iSelf;
    u8 bVoipOwner, bHost, bPeerWeb, bVoipEnabled;
    u8 bInCallback, bRemoveCallback, bAutoUpdate, bSlotOverride, bTunnelEnabled;
    u32 uSessionFlags;
    s32 iTimeout, iGameMinp, iGameMout, iGameMwid;
    char strSession[128];
    char strNonce[16];
    s32 iHostIndex;
    s32 eState;
    ConnApiClientT GameServer;
    ConnApiClientListT ClientList;
};
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, uGamePort) == 0x10), "ConnApi game port");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, strGameName) == 0x1a), "ConnApi game name");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, pProtoMangle) == 0x4c), "ConnApi mangle");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, SelfAddr) == 0x7c), "ConnApi self address");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, bTunnelEnabled) == 0xc8), "ConnApi tunnel flag");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, uSessionFlags) == 0xcc), "ConnApi session flags");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, strSession) == 0xe0), "ConnApi session");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, strNonce) == 0x160), "ConnApi nonce");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, eState) == 0x174), "ConnApi state");
CGS_STATIC_ASSERT((offsetof(ConnApiRefT, ClientList) == 0x234), "ConnApi client list");

s32 ProtoMangleStatus(ProtoMangleRefT*, s32, void*, s32);

ProtoMangleRefT* ProtoMangleCreate(const char*, s32, const char*, const char*);
void ProtoMangleDestroy(ProtoMangleRefT*);

typedef struct NetGameUtilRefT NetGameUtilRefT;
void NetGameLinkDestroy(NetGameLinkRefT*);
void NetGameUtilDestroy(NetGameUtilRefT*);

typedef struct SocketT SocketT;
s32 SocketControl(SocketT*, s32, s32, void*, void*);
const char* SocketInAddrGetText(s32);

// ARTIST lifecycle helpers shared by ConnApiHost/Connect/AddClient/RemoveClient/Start/Update.
CGS_STATIC_ASSERT((sizeof(ProtoTunnelInfoT) == 0x24), "ConnApi tunnel request size");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelInfoT, aRemotePortList) == 0x0c), "ConnApi tunnel ports");
CGS_STATIC_ASSERT((offsetof(ProtoTunnelInfoT, aPortFlags) == 0x1c), "ConnApi tunnel flags");

void ProtoMangleConnect(ProtoMangleRefT*, s32, const char*);
s32 ProtoMangleComplete(ProtoMangleRefT*, s32*, s32*);
void ProtoMangleUpdate(ProtoMangleRefT*);
s32 VoipConnect4(VoipRefT*, s32, const char*, u32, u32, u32, u32, u32);
s32 VoipRemote(VoipRefT*, s32);
void VoipRemove(VoipRefT*, s32);
NetGameLinkRefT* NetGameLinkCreate(void*, s32, s32);
NetGameUtilRefT* NetGameUtilCreate(void);
void* NetGameUtilComplete(NetGameUtilRefT*);
s32 NetGameUtilConnect(NetGameUtilRefT*, s32, const char*);
void NetGameUtilControl(NetGameUtilRefT*, s32, s32);
s32 NetGameUtilStatus(NetGameUtilRefT*, s32, void*, s32);

// DecFIGS connapi.c:240
static void _ConnApiDisplayClientInfo(ConnApiClientT* pClient, s32 iClient)
{
    NetPrintfCode("connapi:   %d) %s %s <%s>\n", iClient, pClient->UserInfo.strName,
                  SocketInAddrGetText(pClient->UserInfo.uAddr), pClient->UserInfo.DirtyAddr.strMachineAddr);
}

// DecFIGS connapi.c:264
static void _ConnApiDisplayClientList(ConnApiClientListT* pClientList)
{
    s32 iClient;

    NetPrintfCode("connapi: clientlist display\n");
    for (iClient = 0; iClient < pClientList->iNumClients; ++iClient)
    {
        _ConnApiDisplayClientInfo(&pClientList->Clients[iClient], iClient);
    }
}

// ARTIST 0x82B13B68 (connapi.c:293). The console never keeps the caller's address: it comes from the session.
static void _ConnApiInitClient(ConnApiRefT* pConnApi, ConnApiClientT* pClient, ConnApiUserInfoT* pUserInfo)
{
    memset(pClient, 0, sizeof(*pClient));
    memcpy(&pClient->UserInfo, pUserInfo, sizeof(pClient->UserInfo));
    pClient->iVoipConnId = -1;
    pClient->GameInfo.uMnglPort = pConnApi->uGamePort;
    pClient->VoipInfo.uMnglPort = pConnApi->uVoipPort;
    pClient->GameInfo.uLocalPort = pClient->UserInfo.uLocalGamePort ? pClient->UserInfo.uLocalGamePort : pConnApi->uGamePort;
    pClient->VoipInfo.uLocalPort = pClient->UserInfo.uLocalVoipPort ? pClient->UserInfo.uLocalVoipPort : pConnApi->uVoipPort;
    pClient->UserInfo.uAddr = 0;
    if (pClient->UserInfo.uClientId == 0)
    {
        pClient->UserInfo.uClientId = pConnApi->uClientId++;
    }
    ds_strnzcpy(pClient->UserInfo.strTunnelKey, pClient->UserInfo.DirtyAddr.strMachineAddr, 18);
}

// DecFIGS connapi.c:339
static void _ConnApiUpdateClientFlags(ConnApiRefT* pConnApi)
{
    ConnApiClientT* pClient;
    s32 iClient;

    for (iClient = 0; iClient < pConnApi->ClientList.iNumClients; ++iClient)
    {
        pClient = &pConnApi->ClientList.Clients[iClient];
        pClient->uConnFlags = pConnApi->uConnFlags;
        if ((iClient != pConnApi->iHostIndex) && !pConnApi->bPeerWeb)
        {
            pClient->uConnFlags &= ~1;
        }
    }
}

// ARTIST 0x82B13C28 (connapi.c:373)
static void _ConnApiInitClientList(ConnApiRefT* pConnApi, ConnApiUserInfoT* pClientList, s32 iNumClients)
{
    ConnApiClientT* pClient;
    s32 iClient;

    if (iNumClients > pConnApi->ClientList.iMaxClients)
    {
        NetPrintf(("connapi: cannot host %d clients; clamping to %d\n", iNumClients, pConnApi->ClientList.iMaxClients));
        iNumClients = pConnApi->ClientList.iMaxClients;
    }
    for (iClient = 0, pConnApi->iSelf = -1; iClient < iNumClients; ++iClient)
    {
        pClient = &pConnApi->ClientList.Clients[iClient];
        _ConnApiInitClient(pConnApi, pClient, &pClientList[iClient]);
        if (strcmp(pClient->UserInfo.strName, pConnApi->strSelfName) == 0)
        {
            memcpy(&pConnApi->SelfAddr, &pClient->UserInfo.DirtyAddr, sizeof(pConnApi->SelfAddr));
            pConnApi->iSelf = iClient;
        }
    }
    pConnApi->ClientList.iNumClients = iNumClients;

    pClient = &pConnApi->ClientList.Clients[pConnApi->iSelf];
    if (pConnApi->GameServer.UserInfo.uAddr == 0)
    {
        memcpy(&pConnApi->GameServer, pClient, sizeof(pConnApi->GameServer));
        pConnApi->GameServer.UserInfo.uAddr = pConnApi->uGameServAddr;
        ds_strnzcpy(pConnApi->GameServer.UserInfo.strName, "GameServer", sizeof(pConnApi->GameServer.UserInfo.strName));
        pConnApi->GameServer.UserInfo.strTunnelKey[0] = '\0';
    }
    if (pConnApi->pVoipRef != 0)
    {
        VoipControl(pConnApi->pVoipRef, 'clid', pClient->UserInfo.uClientId);
    }
    if (pConnApi->pProtoTunnel != 0)
    {
        ProtoTunnelControl(pConnApi->pProtoTunnel, 'clid', pClient->UserInfo.uClientId, 0, 0);
    }
    _ConnApiUpdateClientFlags(pConnApi);
    if (pConnApi->iSelf == -1)
    {
        NetPrintf(("connapi: local user %s not in client list\n", pConnApi->strSelfName));
    }
    _ConnApiDisplayClientList(&pConnApi->ClientList);
}

// DecFIGS connapi.c:468. ARTIST inlines this lookup at 82B152E0 and 82B144DC.
static s32 _ConnApiFindClientByName(ConnApiClientListT* pClientList, const char* pClientName)
{
    s32 iClient;
    for (iClient = 0; iClient < pClientList->iNumClients; ++iClient)
    {
        if (strcmp(pClientList->Clients[iClient].UserInfo.strName, pClientName) == 0)
            return iClient;
    }
    return -1;
}

// ARTIST 0x82B13E48. The session functions exist on the X360 only, so no build names them.
static void ConnApiUpdateSessionParams(ConnApiRefT* pConnApi, u32 bHost)
{
    ProtoMangleControl(pConnApi->pProtoMangle, 'host', 0, 0, &pConnApi->ClientList.Clients[pConnApi->iHostIndex].UserInfo.DirtyAddr);
    if (!bHost)
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 'nonc', 0, 0, pConnApi->strNonce);
    }
    if (!pConnApi->bSlotOverride)
    {
        s32 iPubSlots, iPrivSlots;

        if (pConnApi->uGameFlags & 2)
        {
            iPubSlots = 0;
            iPrivSlots = pConnApi->ClientList.iMaxClients;
        }
        else
        {
            iPubSlots = pConnApi->ClientList.iMaxClients;
            iPrivSlots = 0;
        }
        ProtoMangleControl(pConnApi->pProtoMangle, 'slot', iPubSlots, iPrivSlots, 0);
    }
    if (pConnApi->uGameFlags & 2)
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 'sflg', pConnApi->uSessionFlags | 0x200, 0, 0);
    }
    else
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 'sflg', pConnApi->uSessionFlags, 0, 0);
    }
}

// DecFIGS connapi.c:541
static s32 _ConnApiTunnelAlloc(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 iClientId, u32 uRemoteAddr)
{
    ProtoTunnelInfoT TunnelInfo;

    memset(&TunnelInfo, 0, sizeof(TunnelInfo));
    TunnelInfo.uRemoteClientId = pClient->UserInfo.uClientId;
    TunnelInfo.uRemoteAddr = uRemoteAddr;
    TunnelInfo.aRemotePortList[0] = pConnApi->uGamePort;
    TunnelInfo.aRemotePortList[1] = pConnApi->uVoipPort;
    TunnelInfo.aPortFlags[0] = 1;
    return ProtoTunnelAlloc(pConnApi->pProtoTunnel, &TunnelInfo, "");   // ARTIST 0x8324E919
}

// DecFIGS connapi.c:691
static u32 _ConnApiGameServerEnabled(ConnApiRefT* pConnApi, ConnApiClientT* pClient, u32 uGameServConnMode)
{
    u32 bUseGameServer;

    if ((pConnApi->uGameServFallback & uGameServConnMode) == 0)
    {
        bUseGameServer = (pConnApi->uGameServAddr != 0) && (pConnApi->uGameServConnMode & uGameServConnMode);
    }
    else
    {
        if (pClient != 0)
        {
            ConnApiConnInfoT* pInfo = (uGameServConnMode == 1) ? &pClient->GameInfo : &pClient->VoipInfo;
            bUseGameServer = pInfo->uGameServerFallback & uGameServConnMode;
        }
        else
        {
            bUseGameServer = 1;
        }
    }
    return bUseGameServer;
}

// Which end listens: in a peer web the greater key, else the host. ARTIST expands it at 0x82B13FE4 and 0x82B1411C;
// no build has its name.
static u32 _ConnApiIsHosting(ConnApiRefT* pConnApi, ConnApiClientT* pClient)
{
    if (!pConnApi->bPeerWeb)
    {
        return pConnApi->bHost;
    }
    return strcmp(pClient->UserInfo.strTunnelKey, pConnApi->ClientList.Clients[pConnApi->iSelf].UserInfo.strTunnelKey) > 0;
}

// ARTIST 0x82B13F40 (connapi.c:736)
static s32 _ConnApiGetConnectAddr(ConnApiRefT* pConnApi, ConnApiClientT* pClient, u32 uGameServConnMode)
{
    s32 uAddr;
    const char* pConn = (uGameServConnMode & 1) ? "game" : "voip";

    if (!_ConnApiGameServerEnabled(pConnApi, pClient, uGameServConnMode))
    {
        uAddr = _ConnApiIsHosting(pConnApi, pClient) ? 0 : pClient->UserInfo.uAddr;
        NetPrintf(("connapi: [%s] using peer address to connect to user '%s'\n", pConn, pClient->UserInfo.strName));
    }
    else
    {
        NetPrintf(("connapi: [%s] using game server address%sto connect to user '%s' \n", pConn,
            (pConnApi->uGameServFallback & uGameServConnMode) ? " as fallback " : " ", pClient->UserInfo.strName));
        uAddr = pConnApi->uGameServAddr;
    }
    return uAddr;
}

// ARTIST 0x82B14078 (connapi.c:817)
static s32 _ConnApiGetConnectParms(ConnApiRefT* pConnApi, ConnApiClientT* pClientA, char* pConnName, s32 iNameSize)
{
    ConnApiClientT* pClientB = &pConnApi->ClientList.Clients[pConnApi->iSelf];
    char *pAddrA, *pAddrB, *pAddrT;
    u32 bHosting;
    s32 iConnFlags;

    if (_ConnApiGameServerEnabled(pConnApi, pClientA, 1) && (pConnApi->eGameServMode == 1))
    {
        ds_strnzcpy(pConnName, pConnApi->strSelfName, iNameSize);
        return 0x102;
    }

    bHosting = _ConnApiIsHosting(pConnApi, pClientA);
    pAddrA = pClientA->UserInfo.strTunnelKey;
    pAddrB = pClientB->UserInfo.strTunnelKey;
    if (bHosting == 1)
    {
        pAddrT = pAddrB;
        pAddrB = pAddrA;
        pAddrA = pAddrT;
        iConnFlags = 0x101;
    }
    else
    {
        iConnFlags = 0x102;
    }
    ds_snzprintf(pConnName, iNameSize, "%s-%s", pAddrA, pAddrB);
    return iConnFlags;
}

// DecFIGS connapi.c:887
static void _ConnApiSetGamelinkOpt(NetGameUtilRefT* pUtilRef, s32 iOpt, s32 iValue)
{
    if (iValue != 0)
    {
        NetGameUtilControl(pUtilRef, iOpt, iValue);
    }
}

static void _ConnApiUpdateCallback(ConnApiRefT* pConnApi, s32 iClientId, s32 type,
                   s32 oldStatus, s32 newStatus)
{
    if (oldStatus != newStatus)
    {
        ConnApiCbInfoT info;
        info.iClientId = iClientId;
        info.eType = type;
        info.eOldStatus = oldStatus;
        info.eNewStatus = newStatus;
        pConnApi->bInCallback = 1;
        pConnApi->pCallback(pConnApi, &info, pConnApi->pUserData);
        pConnApi->bInCallback = 0;
    }
}

// ARTIST 0x82B14210.
static void _ConnApiDestroyGameConnection(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 index, const char* reason)
{
    // The connection teardown tracks this as u32 (DecFIGS connapi.c:987).
    const u32 bRefsDestroyed = pClient->uReservedA8 != 0 || pClient->pGameLinkRef != 0;
    NetPrintfCode("connapi: destroying game connection to user %s: %s\n", pClient->UserInfo.strName, reason);
    if (pClient->pGameLinkRef)
    {
        NetGameLinkDestroy(pClient->pGameLinkRef);
        pClient->pGameLinkRef = 0;
    }
    if (pClient->pGameUtilRef)
    {
        NetGameUtilDestroy((NetGameUtilRefT*)(pClient->pGameUtilRef));
        pClient->pGameUtilRef = 0;
    }
    pClient->GameInfo.eStatus = 5;
    if (bRefsDestroyed)
        _ConnApiUpdateCallback(pConnApi, index, CONNAPI_CBTYPE_GAMEEVENT,
                      CONNAPI_STATUS_DISC, CONNAPI_STATUS_DEST);
}

// ARTIST inlines this body at 0x82B142D4 and 0x82B14AAC.
static void _ConnApiDestroyVoipConnection(ConnApiRefT* pConnApi, ConnApiClientT* pClient, const char* reason)
{
    NetPrintfCode("connapi: destroying voip connection to user %s: %s at %d\n",
                  pClient->UserInfo.strName, reason, NetTick());
    if (pClient->iVoipConnId >= 0)
    {
        VoipDisconnect(pConnApi->pVoipRef, pClient->iVoipConnId);
        pClient->iVoipConnId = -1;
    }
    pClient->VoipInfo.eStatus = 5;
}

// ARTIST 0x82B142B8.
static void _ConnApiDisconnectClient(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 index, const char* reason)
{
    _ConnApiDestroyGameConnection(pConnApi, pClient, index, reason);
    _ConnApiDestroyVoipConnection(pConnApi, pClient, reason);
    if (pConnApi->bTunnelEnabled)
    {
        ProtoTunnelFree(pConnApi->pProtoTunnel, (u32)(pClient->iTunnelId), 0);
        pClient->iTunnelId = 0;
    }
}

// ARTIST 0x82B14348, with strings and pointer-table ordering recovered from the image.
static void _ConnApiDefaultCallback(ConnApiRefT* pConnApi, ConnApiCbInfoT* info, void* pUserData)
{
    static const char* states[] = {
        "CONNAPI_STATUS_INIT", "CONNAPI_STATUS_CONN", "CONNAPI_STATUS_MNGL",
        "CONNAPI_STATUS_ACTV", "CONNAPI_STATUS_CLSE", "CONNAPI_STATUS_DISC",
        "CONNAPI_STATUS_DEST"
    };
    static const char* types[] = {"CONNAPI_CBTYPE_GAMEEVENT", "CONNAPI_CBTYPE_VOIPEVENT", 0};
    NetPrintfCode("connapi: client %d) [%s] %s -> %s\n", info->iClientId,
                  types[info->eType], states[info->eOldStatus], states[info->eNewStatus]);
}

static void _ConnApiRemoveClient(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 iClientId)
{
    s32 eGameStatus = pClient->GameInfo.eStatus;
    s32 eVoipStatus = pClient->VoipInfo.eStatus;

    ProtoMangleControl(pConnApi->pProtoMangle, 'remv', 0, 0, &pClient->UserInfo.DirtyAddr);
    _ConnApiDisconnectClient(pConnApi, pClient, iClientId, "removal");
    if (pConnApi->bRemoveCallback == 1)
    {
        if (pConnApi->uConnFlags & 1)
        {
            _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_GAMEEVENT, eGameStatus, pClient->GameInfo.eStatus);
        }
        if (pConnApi->uConnFlags & 2)
        {
            _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_VOIPEVENT, eVoipStatus, pClient->VoipInfo.eStatus);
        }
    }

    if (pConnApi->pVoipRef != 0)
    {
        s32 iNumClients;

        VoipRemove(pConnApi->pVoipRef, iClientId);
        iNumClients = pConnApi->ClientList.iNumClients;
        if (iClientId != iNumClients - 1)
        {
            s32 iNumMoveClients = iNumClients - iClientId - 1;
            memmove(pClient, pClient + 1, sizeof(*pClient) * iNumMoveClients);
        }
        for (iClientId = 0; iClientId < pConnApi->ClientList.iNumClients - 1; ++iClientId)
        {
            pConnApi->ClientList.Clients[iClientId].iVoipConnId = (s16)iClientId;
        }
    }

    --pConnApi->ClientList.iNumClients;
    pConnApi->iSelf = _ConnApiFindClientByName(&pConnApi->ClientList, pConnApi->strSelfName);
}

static s32 _ConnApiCheckGameServerFallback(ConnApiRefT* pConnApi, ConnApiClientT* pClient, u32 uGameServConnMode, s32 iClientId)
{
    s32 eStatus;
    ConnApiConnInfoT* pInfo = (uGameServConnMode == 1) ? &pClient->GameInfo : &pClient->VoipInfo;
    const char* pConn = (uGameServConnMode & 1) ? "game" : "voip";

    if ((pConnApi->uGameServFallback & ~pInfo->uGameServerFallback & pConnApi->uGameServConnMode & uGameServConnMode) != 0)
    {
        NetPrintf(("connapi: [%s] status=init, connection failed, using gameserver fallback for connection to user '%s'\n", pConn, pClient->UserInfo.strName));
        pInfo->uGameServerFallback |= (u8)uGameServConnMode;
        eStatus = CONNAPI_STATUS_INIT;
    }
    else
    {
        NetPrintf(("connapi: [%s] status=disc, connection failed%sfor connection to user %s\n", pConn,
            (pInfo->uGameServerFallback & uGameServConnMode) ? " after gameserver fallback " : " ", pClient->UserInfo.strName));
        eStatus = CONNAPI_STATUS_DISC;
    }
    return eStatus;
}

// ARTIST 0x82B14608 (connapi.c:1233)
static s32 _ConnApiUpdateGameClient(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 iClientId)
{
    s32 eStatus = pClient->GameInfo.eStatus;

    if (!(pConnApi->uConnFlags & 1))
    {
        if ((pClient->GameInfo.eStatus == CONNAPI_STATUS_INIT) || (pClient->GameInfo.eStatus == CONNAPI_STATUS_DISC))
        {
            return 0;
        }
        _ConnApiDestroyGameConnection(pConnApi, pClient, iClientId, "connection closed (voiponly)");
    }

    if (pClient->GameInfo.eStatus == CONNAPI_STATUS_INIT)
    {
        s32 iConnectAddr = _ConnApiGetConnectAddr(pConnApi, pClient, 1);

        NetPrintf(("connapi: establishing game connection to user %s:%s at %d\n", pClient->UserInfo.strName, SocketInAddrGetText(iConnectAddr), NetTick()));
        if (pConnApi->bTunnelEnabled && (pClient->iTunnelId == 0))
        {
            pClient->iTunnelId = _ConnApiTunnelAlloc(pConnApi, pClient, iClientId, iConnectAddr);
        }
        if (pClient->iTunnelId > 0)
        {
            NetPrintf(("connapi: tunnel allocated for client %d; switching to use virtual address %s\n", iClientId, SocketInAddrGetText(pClient->iTunnelId)));
            iConnectAddr = pClient->iTunnelId;
        }
        NetPrintf(("connapi: establishing game connection to user %s:%s at %d\n", pClient->UserInfo.strName, SocketInAddrGetText(iConnectAddr), NetTick()));

        DirtyMemGroupEnter(pConnApi->iMemGroup);
        pClient->pGameUtilRef = NetGameUtilCreate();
        DirtyMemGroupLeave();
        if (pClient->pGameUtilRef != 0)
        {
            char strConn[128];
            char strConnName[64];
            s32 iConnFlags;

            _ConnApiSetGamelinkOpt(pClient->pGameUtilRef, 'minp', pConnApi->iGameMinp);
            _ConnApiSetGamelinkOpt(pClient->pGameUtilRef, 'mout', pConnApi->iGameMout);
            _ConnApiSetGamelinkOpt(pClient->pGameUtilRef, 'mwid', pConnApi->iGameMwid);
            NetGameUtilControl(pClient->pGameUtilRef, 'clid', pConnApi->ClientList.Clients[pConnApi->iSelf].UserInfo.uClientId);
            NetGameUtilControl(pClient->pGameUtilRef, 'rcid', pClient->UserInfo.uClientId);

            iConnFlags = _ConnApiGetConnectParms(pConnApi, pClient, strConnName, sizeof(strConnName));
            if ((iConnFlags & 2) || (pConnApi->uGameServAddr != 0))
            {
                ds_snzprintf(strConn, sizeof(strConn), "%s:%d:%d#%s", SocketInAddrGetText(iConnectAddr), pConnApi->uGamePort, pConnApi->uGamePort, strConnName);
            }
            else
            {
                ds_snzprintf(strConn, sizeof(strConn), ":%d:%d#%s", pConnApi->uGamePort, pConnApi->uGamePort, strConnName);
            }
            NetGameUtilConnect(pClient->pGameUtilRef, iConnFlags, strConn);
            pClient->GameInfo.eStatus = CONNAPI_STATUS_CONN;
            if ((u32)iConnectAddr == pConnApi->uGameServAddr)
            {
                pClient->GameInfo.uConnFlags |= 2;
            }
            pClient->uReservedAC = NetTick();
        }
        else
        {
            NetPrintf(("connapi: unable to allocate util ref for connection %d to user %s\n", iClientId, pClient->UserInfo.strName));
            pClient->GameInfo.eStatus = CONNAPI_STATUS_DISC;
        }
    }

    if (pClient->GameInfo.eStatus == CONNAPI_STATUS_CONN)
    {
        void* pCommRef = NetGameUtilComplete(pClient->pGameUtilRef);

        if (pCommRef != 0)
        {
            DirtyMemGroupEnter(pConnApi->iMemGroup);
            pClient->pGameLinkRef = NetGameLinkCreate(pCommRef, 0, pConnApi->iLinkBufSize);
            DirtyMemGroupLeave();
            if (pClient->pGameLinkRef != 0)
            {
                NetPrintf(("connapi: game connection %d to user %s established\n", iClientId, pClient->UserInfo.strName));
                if (pConnApi->uGameServAddr == 0)
                {
                    pClient->UserInfo.uAddr = NetGameUtilStatus(pClient->pGameUtilRef, 'peip', 0, 0);
                }
                pClient->GameInfo.uMnglPort = (u16)NetGameUtilStatus(pClient->pGameUtilRef, 'pprt', 0, 0);
                pClient->GameInfo.eStatus = CONNAPI_STATUS_ACTV;
                pClient->GameInfo.uConnFlags |= 1;
            }
            else
            {
                NetPrintf(("connapi: unable to allocate link ref for connection %d to user %s\n", iClientId, pClient->UserInfo.strName));
                pClient->GameInfo.eStatus = CONNAPI_STATUS_DISC;
            }
        }
        if ((s32)(NetTick() - pClient->uReservedAC) > 10000)
        {
            _ConnApiDestroyGameConnection(pConnApi, pClient, iClientId, "connection timeout");
            pClient->GameInfo.eStatus = _ConnApiCheckGameServerFallback(pConnApi, pClient, 1, iClientId);
        }
    }

    if (pClient->GameInfo.eStatus == CONNAPI_STATUS_ACTV)
    {
        const NetGameLinkStatT* pStat = NetGameLinkStatus(pClient->pGameLinkRef);

        if (!pStat->isopen)
        {
            _ConnApiDestroyGameConnection(pConnApi, pClient, iClientId, "connection closed");
        }
        else if ((s32)(pStat->tick - pStat->rcvdlast) > pConnApi->iTimeout)
        {
            _ConnApiDestroyGameConnection(pConnApi, pClient, iClientId, "connection timed out");
        }
    }

    _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_GAMEEVENT, eStatus, pClient->GameInfo.eStatus);
    return pClient->GameInfo.eStatus != CONNAPI_STATUS_DISC;
}

// ARTIST 0x82B14A60 (connapi.c:1430)
static s32 _ConnApiUpdateVoipClient(ConnApiRefT* pConnApi, ConnApiClientT* pClient, s32 iClientId)
{
    s32 eStatus = pClient->VoipInfo.eStatus;
    s32 iVoipConnId;

    if (!(pConnApi->uConnFlags & 2))
    {
        if ((pClient->VoipInfo.eStatus == CONNAPI_STATUS_INIT) || (pClient->VoipInfo.eStatus == CONNAPI_STATUS_DISC))
        {
            return 0;
        }
        _ConnApiDestroyVoipConnection(pConnApi, pClient, "connection closed (gameonly)");
    }

    if (pClient->VoipInfo.eStatus == CONNAPI_STATUS_INIT)
    {
        s32 iConnectAddr = _ConnApiGetConnectAddr(pConnApi, pClient, 2);

        NetPrintf(("connapi: establishing voip connection to user %s:%s at %d\n", pClient->UserInfo.strName, SocketInAddrGetText(iConnectAddr), NetTick()));
        if (pConnApi->bTunnelEnabled && (pClient->iTunnelId == 0))
        {
            pClient->iTunnelId = _ConnApiTunnelAlloc(pConnApi, pClient, iClientId, iConnectAddr);
        }
        if (pClient->iTunnelId > 0)
        {
            NetPrintf(("connapixenon: tunnel allocated for client %d; switching to use virtual address %s\n", iClientId, SocketInAddrGetText(pClient->iTunnelId)));
            iConnectAddr = pClient->iTunnelId;
        }
        // VoipConnect4 takes the XUID text, and the mangle port before the local port.
        iVoipConnId = VoipConnect4(pConnApi->pVoipRef, iClientId, pClient->UserInfo.DirtyAddr.strMachineAddr, iConnectAddr,
            pClient->VoipInfo.uMnglPort, pClient->VoipInfo.uLocalPort, pClient->UserInfo.uClientId, 0);
        if (iVoipConnId >= 0)
        {
            pClient->iVoipConnId = iVoipConnId;
            pClient->VoipInfo.eStatus = CONNAPI_STATUS_CONN;
            pClient->VoipInfo.uConnFlags |= 2;
        }
        else
        {
            NetPrintf(("connapi: unable to init voip for connection %d to user %s\n", iClientId, pClient->UserInfo.strName));
            pClient->VoipInfo.eStatus = CONNAPI_STATUS_DISC;
        }
    }

    if (pClient->VoipInfo.eStatus == CONNAPI_STATUS_CONN)
    {
        if (VoipRemote(pConnApi->pVoipRef, pClient->iVoipConnId) & 1)
        {
            NetPrintf(("connapi: voip connection %d to user %s established\n", iClientId, pClient->UserInfo.strName));
            pClient->VoipInfo.eStatus = CONNAPI_STATUS_ACTV;
            pClient->VoipInfo.uConnFlags |= 1;
        }
    }

    if ((pClient->VoipInfo.eStatus == CONNAPI_STATUS_CONN) || (pClient->VoipInfo.eStatus == CONNAPI_STATUS_ACTV))
    {
        if (VoipRemote(pConnApi->pVoipRef, pClient->iVoipConnId) & 0x80)
        {
            NetPrintf(("connapi: voip connection to user %s closed\n", pClient->UserInfo.strName));
            pClient->VoipInfo.eStatus = _ConnApiCheckGameServerFallback(pConnApi, pClient, 2, iClientId);
            if (pClient->VoipInfo.eStatus == CONNAPI_STATUS_DISC)
            {
                pClient->iVoipConnId = -1;
            }
        }
    }

    _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_VOIPEVENT, eStatus, pClient->VoipInfo.eStatus);
    return pClient->VoipInfo.eStatus != CONNAPI_STATUS_DISC;
}

// DecFIGS connapi.c:1744. ARTIST inlines the removal pass at 82B15398 and 82B160F4.
static void _ConnApiUpdateRemoval(ConnApiRefT* pConnApi)
{
    s32 i;
    for (i = 0; i < pConnApi->ClientList.iNumClients; ++i)
    {
        ConnApiClientT* pClient = &pConnApi->ClientList.Clients[i];
        if (pClient->uFlags & 1)
        {
            _ConnApiRemoveClient(pConnApi, pClient, i);
            --i;
        }
    }
}

// ARTIST 0x82B14CF8 (connapi.c:1778)
static s32 _ConnApiUpdateConnections(ConnApiRefT* pConnApi)
{
    ConnApiClientT* pClient;
    s32 iActive, iClientId;

    for (iActive = 0, iClientId = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
    {
        if (iClientId == pConnApi->iSelf)
        {
            continue;
        }
        pClient = &pConnApi->ClientList.Clients[iClientId];
        if ((pConnApi->eState == 3) || (pClient->uConnFlags & 1))
        {
            iActive += _ConnApiUpdateGameClient(pConnApi, pClient, iClientId);
        }
    }
    for (iClientId = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
    {
        if (iClientId == pConnApi->iSelf)
        {
            continue;
        }
        pClient = &pConnApi->ClientList.Clients[iClientId];
        iActive += _ConnApiUpdateVoipClient(pConnApi, pClient, iClientId);
    }
    if (pConnApi->bTunnelEnabled)
    {
        ProtoTunnelUpdate(pConnApi->pProtoTunnel);
    }
    return iActive;
}

// DecFIGS connapi.c:1895. ARTIST inlines it at 0x82B15FD0.
static s32 _ConnApiUpdateGameServConnection(ConnApiRefT* pConnApi)
{
    ConnApiClientT* pClient;
    s32 iClientId;

    if (pConnApi->ClientList.iNumClients > 0)
    {
        _ConnApiUpdateGameClient(pConnApi, &pConnApi->GameServer, 0);
    }
    if (pConnApi->pVoipRef)
    {
        for (iClientId = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
        {
            if (iClientId == pConnApi->iSelf)
            {
                continue;
            }
            pClient = &pConnApi->ClientList.Clients[iClientId];
            _ConnApiUpdateVoipClient(pConnApi, pClient, iClientId);
        }
    }
    if (pConnApi->bTunnelEnabled)
    {
        ProtoTunnelUpdate(pConnApi->pProtoTunnel);
    }
    return 1;
}

// ARTIST 0x82B14DD8
static void ConnApiUpdateSessionCreate(ConnApiRefT* pConnApi)
{
    s32 iResult = ProtoMangleStatus(pConnApi->pProtoMangle, 'sess', pConnApi->strSession, sizeof(pConnApi->strSession));

    if (iResult > 0)
    {
        NetPrintf(("connapi: session creation successful\n"));
        if (pConnApi->bHost == 1)
        {
            ConnApiCbInfoT CbInfo;

            memset(&CbInfo, 0, sizeof(CbInfo));
            CbInfo.eType = 2;
            CbInfo.eOldStatus = CONNAPI_STATUS_INIT;
            CbInfo.eNewStatus = CONNAPI_STATUS_ACTV;
            pConnApi->bInCallback = 1;
            pConnApi->pCallback(pConnApi, &CbInfo, pConnApi->pUserData);
            pConnApi->bInCallback = 0;
        }
        pConnApi->eState = (pConnApi->ClientList.iNumClients > 1) ? 2 : 3;
    }
    else if (iResult < 0)
    {
        NetPrintf(("connapi: session creation failed\n"));
        pConnApi->eState = 0;
    }
}

// ARTIST 0x82B14EC0
static s32 ConnApiUpdateSessionConnect(ConnApiRefT* pConnApi)
{
    s32 aGameStatus[32], aVoipStatus[32];
    ConnApiClientT* pClient;
    s32 iClientId, iResolved, iResult;

    if (ProtoMangleStatus(pConnApi->pProtoMangle, 'idle', 0, 0) == 0)
    {
        NetPrintf(("connapi: waiting for async session create to complete\n"));
        return 0;
    }

    for (iClientId = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
    {
        aGameStatus[iClientId] = pConnApi->ClientList.Clients[iClientId].GameInfo.eStatus;
        aVoipStatus[iClientId] = pConnApi->ClientList.Clients[iClientId].VoipInfo.eStatus;
    }

    for (iClientId = 0, iResolved = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
    {
        if (iClientId == pConnApi->iSelf)
        {
            continue;
        }
        pClient = &pConnApi->ClientList.Clients[iClientId];
        if (pClient->UserInfo.uAddr != 0)
        {
            ++iResolved;
            continue;
        }
        if ((pClient->GameInfo.eStatus == CONNAPI_STATUS_INIT) || (pClient->VoipInfo.eStatus == CONNAPI_STATUS_INIT))
        {
            ProtoMangleConnect(pConnApi->pProtoMangle, pConnApi->uGamePort, pClient->UserInfo.DirtyAddr.strMachineAddr);
            pClient->GameInfo.eStatus = pClient->VoipInfo.eStatus = CONNAPI_STATUS_MNGL;
        }
        if (pClient->GameInfo.eStatus == CONNAPI_STATUS_MNGL)
        {
            // the secure address goes to UserInfo.uAddr; no port output
            if ((iResult = ProtoMangleComplete(pConnApi->pProtoMangle, (s32*)&pClient->UserInfo.uAddr, 0)) > 0)
            {
                ++iResolved;
                pClient->GameInfo.eStatus = pClient->VoipInfo.eStatus = CONNAPI_STATUS_INIT;
            }
            else if (iResult < 0)
            {
                pClient->GameInfo.eStatus = pClient->VoipInfo.eStatus = CONNAPI_STATUS_DISC;
            }
            else
            {
                break;
            }
        }
    }

    if (iClientId == pConnApi->ClientList.iNumClients)
    {
        if (iResolved > 0)
        {
            NetPrintf(("connapi: resolved %d secure addresses\n", iResolved));
            pConnApi->eState = pConnApi->bHost ? 3 : 4;
        }
        else
        {
            NetPrintf(("connapi: unable to demangle any clients\n"));
            pConnApi->eState = 0;
        }
    }

    for (iClientId = 0; iClientId < pConnApi->ClientList.iNumClients; ++iClientId)
    {
        _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_GAMEEVENT, aGameStatus[iClientId], pConnApi->ClientList.Clients[iClientId].GameInfo.eStatus);
        _ConnApiUpdateCallback(pConnApi, iClientId, CONNAPI_CBTYPE_VOIPEVENT, aVoipStatus[iClientId], pConnApi->ClientList.Clients[iClientId].VoipInfo.eStatus);
    }
    return 1;
}

// ARTIST 0x82B16148.
static void _ConnApiIdle(void* pData, u32 uTick)
{
    ConnApiRefT* pConnApi = (ConnApiRefT*)pData;
    if (pConnApi->bAutoUpdate == 1) ConnApiUpdate(pConnApi);
}

// ARTIST 0x82B16160.
ConnApiRefT* ConnApiCreate(s32 gamePort, s32 maxClients,
                                    ConnApiCallbackT* callback, void* userData)
{
    s32 memGroup = DirtyMemGroupQuery();
    s32 size = (s32)(188u * (u32)maxClients + 760u);
    ConnApiRefT* pConnApi = (ConnApiRefT*)(DirtyMemAlloc(size, 0x636f6e6e, memGroup));
    if (!pConnApi)
    {
        NetPrintfCode("connapi: could not allocate module state\n");
        return 0;
    }
    memset(pConnApi, 0, size);
    pConnApi->iMemGroup = memGroup;
    pConnApi->pProtoMangle = ProtoMangleCreate(0, 3658, 0, 0);
    if (!pConnApi->pProtoMangle)
    {
        NetPrintfCode("connapi: unable to create protomangle ref\n");
        DirtyMemFree(pConnApi, 0x636f6e6e, pConnApi->iMemGroup);   // ARTIST 0x82B16208 lwz r5,8(r31)
        return 0;
    }
    pConnApi->uSessionFlags = ProtoMangleStatus(pConnApi->pProtoMangle, 0x73666c67, 0, 0);
    pConnApi->uGamePort = (u16)gamePort;
    pConnApi->ClientList.iMaxClients = maxClients;
    pConnApi->uVoipPort = 6000;
    pConnApi->pCallback = callback ? callback : _ConnApiDefaultCallback;
    pConnApi->pUserData = userData;
    pConnApi->uClientId = 1;
    pConnApi->iLinkBufSize = 1024;
    pConnApi->uConnFlags = 3;
    pConnApi->iTimeout = 15000;
    pConnApi->iTunnelPort = 1000;
    pConnApi->uGameServConnMode = 3;
    pConnApi->uGameServFallback = 0;
    pConnApi->bVoipEnabled = 1;
    pConnApi->bAutoUpdate = 1;
    NetConnIdleAdd(_ConnApiIdle, pConnApi);
    return pConnApi;
}

void ConnApiOnline(ConnApiRefT* pConnApi, const char* game,
                              const char* self, const DirtyAddrT* addr)
{
    DirtyMemGroupEnter(pConnApi->iMemGroup);
    if (pConnApi->bTunnelEnabled)
    {
        pConnApi->pProtoTunnel = ProtoTunnelCreate(pConnApi->ClientList.iMaxClients - 1, pConnApi->iTunnelPort);
        if (!pConnApi->pProtoTunnel) pConnApi->bTunnelEnabled = 0;
    }
    if (pConnApi->bVoipEnabled)
    {
        pConnApi->pVoipRef = VoipGetRef();
        if (!pConnApi->pVoipRef)
        {
            NetPrintfCode("connapi: starting VoIP with iMaxClients=%d\n", pConnApi->ClientList.iMaxClients);
            pConnApi->pVoipRef = VoipStartup(pConnApi->ClientList.iMaxClients);
            pConnApi->bVoipOwner = 1;
        }
    }
    ConnApiControl(pConnApi, 'time', pConnApi->iTimeout, 0, 0);
    ProtoMangleControl(pConnApi->pProtoMangle, 0x73656c66, 0, 0, addr);
    if (pConnApi->pVoipRef) VoipSetLocalUser(pConnApi->pVoipRef, addr->strMachineAddr);
    ds_strnzcpy(pConnApi->strGameName, game, 32);
    ds_strnzcpy(pConnApi->strSelfName, self, 32);
    memcpy(&pConnApi->SelfAddr, addr, sizeof(pConnApi->SelfAddr));
    DirtyMemGroupLeave();
}

// ARTIST 0x82B163D0.
void ConnApiDestroy(ConnApiRefT* pConnApi)
{
    s32 i;
    if (pConnApi->eState && pConnApi->eState != 5) ConnApiDisconnect(pConnApi);
    NetConnIdleDel(_ConnApiIdle, pConnApi);
    if (pConnApi->pProtoMangle)
    {
        ProtoMangleDestroy(pConnApi->pProtoMangle);
        pConnApi->pProtoMangle = 0;
    }
    for (i = 0; i < pConnApi->ClientList.iNumClients; ++i)
        pConnApi->ClientList.Clients[i].UserInfo.uAddr = 0;
    if (pConnApi->pVoipRef && pConnApi->bVoipOwner == 1) VoipShutdown(pConnApi->pVoipRef);
    if (pConnApi->pProtoTunnel) ProtoTunnelDestroy(pConnApi->pProtoTunnel);
    DirtyMemFree(pConnApi, 0x636f6e6e, pConnApi->iMemGroup);
}

// The game flags go to ConnApiRefT::uGameFlags (+0x44): ARTIST 0x82B1510C / 0x82B15120.
void ConnApiHost(ConnApiRefT* pConnApi, ConnApiUserInfoT* clientList,
                             s32 numClients, s32 iSessId, u32 uGameFlags)
{
    if (pConnApi->eState)
    {
        NetPrintfCode("connapi: can't host a game when not in idle state\n");
        return;
    }
    pConnApi->uGameFlags = uGameFlags;
    _ConnApiInitClientList(pConnApi, clientList, numClients);
    ConnApiUpdateSessionParams(pConnApi, 1);
    if (ProtoMangleControl(pConnApi->pProtoMangle, 0x73657373,
                           pConnApi->uGameFlags & 1, 0, 0) == 0)
    {
        pConnApi->bHost = 1;
        pConnApi->eState = 1;
    }
}

void ConnApiConnect(ConnApiRefT* pConnApi, ConnApiUserInfoT* clientList,
                                s32 numClients, s32 iSessId, u32 uGameFlags)
{
    if (pConnApi->eState)
    {
        NetPrintfCode("connapi: can't connect to a game when not in idle state\n");
        return;
    }
    pConnApi->uGameFlags = uGameFlags;
    _ConnApiInitClientList(pConnApi, clientList, numClients);
    ConnApiUpdateSessionParams(pConnApi, 0);
    if (ProtoMangleControl(pConnApi->pProtoMangle, 0x73657373,
                           pConnApi->uGameFlags & 1, 0, pConnApi->strSession) == 0)
    {
        pConnApi->bHost = 0;
        pConnApi->eState = 1;
    }
}

void ConnApiAddClient(ConnApiRefT* pConnApi, ConnApiUserInfoT* userInfo)
{
    if (!pConnApi->eState)
    {
        NetPrintfCode("connapi: can't add a connection to a game in idle state\n");
        return;
    }
    if (pConnApi->ClientList.iNumClients == pConnApi->ClientList.iMaxClients)
    {
        NetPrintfCode("connapi: can't add a connection to the game because it is full\n");
        return;
    }

    _ConnApiInitClient(pConnApi, &pConnApi->ClientList.Clients[pConnApi->ClientList.iNumClients], userInfo);
    NetPrintfCode("connapi: adding client to clientlist\n");
    _ConnApiDisplayClientInfo(&pConnApi->ClientList.Clients[pConnApi->ClientList.iNumClients], pConnApi->ClientList.iNumClients);
    pConnApi->eState = 2;
    pConnApi->ClientList.iNumClients += 1;
}

void ConnApiRemoveClient(ConnApiRefT* pConnApi, const char* clientName,
                                     s32 iClientId)
{
    if (clientName)
    {
        iClientId = _ConnApiFindClientByName(&pConnApi->ClientList, clientName);
        if (iClientId < 0)
        {
            NetPrintfCode("connapi: can't find client '%s' in list to remove them\n",
                          clientName);
            return;
        }
    }
    if (iClientId == pConnApi->iSelf)
    {
        NetPrintfCode("connapi: can't remove self from game\n");
        return;
    }

    pConnApi->ClientList.Clients[iClientId].uFlags |= 1;
    if (!pConnApi->bInCallback)
        _ConnApiUpdateRemoval(pConnApi);
}

void ConnApiStart(ConnApiRefT* pConnApi, s32 iFlags)
{
    if (pConnApi->eState == 3 || pConnApi->eState == 4)
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 0x73747274,
                           pConnApi->ClientList.iNumClients, 0, 0);
    }
    else
    {
        NetPrintfCode("connapi: can't start game when not in hosting or joining state\n");
    }
}

void ConnApiStop(ConnApiRefT* pConnApi)
{
    if (pConnApi->eState == 0)
    {
        NetPrintfCode("connapi: can't disconnect when in idle state\n");
        return;
    }
    if (pConnApi->eState == 5)
    {
        NetPrintfCode("connapi: can't disconnect when already disconnecting\n");
        return;
    }
    NetPrintfCode("connapi: ending current game\n");
    ProtoMangleControl(pConnApi->pProtoMangle, 'stop', 0, 0, 0);
}

// ARTIST 0x82B154B8. The current public header declares an integer result;
// the X360 return register retains the called routine's result.
s32 ConnApiDisconnect(ConnApiRefT* pConnApi)
{
    s32 result;
    s32 i;
    if (!pConnApi->eState) return NetPrintfCode("connapi: can't disconnect when in idle state\n");
    if (pConnApi->eState == 5) return NetPrintfCode("connapi: can't disconnect when already disconnecting\n");
    NetPrintfCode("connapi: disconnecting\n");
    for (i = 0; i < pConnApi->ClientList.iNumClients; ++i)
        if (i != pConnApi->iSelf) _ConnApiDisconnectClient(pConnApi, &pConnApi->ClientList.Clients[i], i, "disconnect");
    if (pConnApi->uGameServAddr && pConnApi->eGameServMode == 1)
    {
        _ConnApiDisconnectClient(pConnApi, &pConnApi->GameServer, 0, "disconnect");
        memset(&pConnApi->GameServer, 0, sizeof(pConnApi->GameServer));
    }
    pConnApi->ClientList.iNumClients = 0;
    memset(&pConnApi->ClientList.Clients[0], 0, sizeof(pConnApi->ClientList.Clients[0]));
    result = ProtoMangleControl(pConnApi->pProtoMangle, 0x64656c65, 0, 0, 0);
    pConnApi->eState = 5;
    return result;
}

const ConnApiClientListT* ConnApiGetClientList(ConnApiRefT* pConnApi)
{
    return &pConnApi->ClientList;
}

// ARTIST 0x82B155E0.
s32 ConnApiStatus(ConnApiRefT* pConnApi, s32 select, void* buffer, s32 size)
{
    if ((select == 'cbfp') && (buffer != 0) && (size >= sizeof(pConnApi->pCallback)))
    {
        memcpy(buffer, &pConnApi->pCallback, sizeof(pConnApi->pCallback));
        return 0;
    }
    if ((select == 'cbup') && (buffer != 0) && (size >= sizeof(pConnApi->pUserData)))
    {
        memcpy(buffer, &pConnApi->pUserData, sizeof(pConnApi->pUserData));
        return 0;
    }
    if (select == 'gprt')
    {
        return pConnApi->uGamePort;
    }
    if ((select == 'gsmd') && _ConnApiGameServerEnabled(pConnApi, 0, 1))
    {
        return pConnApi->eGameServMode;
    }
    if ((select == 'gsrv') && (buffer != 0) && (size >= sizeof(pConnApi->GameServer)))
    {
        memcpy(buffer, &pConnApi->GameServer, sizeof(pConnApi->GameServer));
        return 0;
    }
    if ((select == 'host') && (buffer != 0) && (pConnApi->ClientList.iNumClients > 0))
    {
        ds_strnzcpy((char*)buffer, pConnApi->ClientList.Clients[pConnApi->iHostIndex].UserInfo.strName, size);
        return pConnApi->eState == 3;
    }
    if (select == 'ingm')
    {
        return pConnApi->eState != 0;
    }
    if (select == 'lbuf')
    {
        return pConnApi->iLinkBufSize;
    }
    if (select == 'minp')
    {
        return pConnApi->iGameMinp;
    }
    if (select == 'mout')
    {
        return pConnApi->iGameMwid;    // ARTIST loads +0xDC at 0x82B157C8
    }
    if (select == 'mwid')
    {
        return pConnApi->iGameMout;    // ARTIST loads +0xD8 at 0x82B157E0
    }
    if (select == 'peer')
    {
        return pConnApi->bPeerWeb;
    }
    if (select == 'self')
    {
        return pConnApi->iSelf;
    }
    if ((select == 'sess') && (pConnApi->strSession[0] != 0))
    {
        ds_strnzcpy((char*)buffer, pConnApi->strSession, size);
        return 0;
    }
    if (select == 'tunl')
    {
        return pConnApi->bTunnelEnabled;
    }
    if (select == 'type')
    {
        return pConnApi->uConnFlags;
    }
    if (select == 'vprt')
    {
        return pConnApi->uVoipPort;
    }
    return ProtoMangleStatus(pConnApi->pProtoMangle, select, buffer, size);
}

// ARTIST 0x82B158B8.
s32 ConnApiControl(ConnApiRefT* pConnApi, s32 control, s32 value,
                              s32 value2, const void* data)
{
    if (control == 'auto')
    {
        pConnApi->bAutoUpdate = value;
        return 0;
    }
    if (control == 'cbfp')
    {
        pConnApi->pCallback = (ConnApiCallbackT*)data;
        return 0;
    }
    if (control == 'cbup')
    {
        pConnApi->pUserData = (void*)data;
        return 0;
    }
    if (control == 'dist')
    {
        if (value == 'gsrv')
        {
            pConnApi->GameServer.uReservedA8 = (uintptr_t)data;
            return 0;
        }
        if (value < pConnApi->ClientList.iNumClients)
        {
            pConnApi->ClientList.Clients[value].uReservedA8 = (uintptr_t)data;
            return 0;
        }
    }
    if (control == 'gdsc')
    {
        if (value < pConnApi->ClientList.iNumClients)
        {
            _ConnApiDestroyGameConnection(pConnApi, &pConnApi->ClientList.Clients[value], value, "user disconnect");
        }
        return 0;
    }
    if (control == 'gprt')
    {
        NetPrintfCode("connapi: using game port %d\n", value);
        pConnApi->uGamePort = value;
        return 0;
    }
    if (control == 'gsrv')
    {
        if ((value != 0) && (NetConnStatus('secu', 0, 0, 0) != 0))
        {
            struct sockaddr FromAddr;
            struct sockaddr ToAddr;
            u32 uAddr;
            FromAddr.sa_family = AF_INET;
            *(u16*)FromAddr.sa_data = 0;
            *(u32*)&FromAddr.sa_data[2] = 0;
            *(u32*)&FromAddr.sa_data[6] = 0;
            *(u32*)&FromAddr.sa_data[10] = 0;
            uAddr = value;
            FromAddr.sa_data[5] = (char)uAddr; uAddr >>= 8;
            FromAddr.sa_data[4] = (char)uAddr; uAddr >>= 8;
            FromAddr.sa_data[3] = (char)uAddr; uAddr >>= 8;
            FromAddr.sa_data[2] = (char)uAddr;
            if (SocketControl(0, 'madr', 0, &FromAddr, &ToAddr) == 0)
            {
                value = (((((((u32)(u8)ToAddr.sa_data[2] << 8) | (u8)ToAddr.sa_data[3]) << 8) | (u8)ToAddr.sa_data[4]) << 8) | (u8)ToAddr.sa_data[5]);
                NetPrintfCode("connapi: remapping GameServer addr=%s ", SocketInAddrGetText((((((((u32)(u8)FromAddr.sa_data[2] << 8) | (u8)FromAddr.sa_data[3]) << 8) | (u8)FromAddr.sa_data[4]) << 8) | (u8)FromAddr.sa_data[5])));
                NetPrintfCode("to secure addr=%s\n", SocketInAddrGetText(value));
            }
        }
        NetPrintfCode("connapi: setting gameserver=%s mode=%d\n", SocketInAddrGetText(value), value2);
        pConnApi->uGameServAddr = value;
        pConnApi->eGameServMode = value2;
        if (pConnApi->pVoipRef != 0)
        {
            VoipControl(pConnApi->pVoipRef, 'serv', (value && (pConnApi->uGameServConnMode & 2)) ? 1 : 0);
        }
        return 0;
    }
    if (control == 'gsv2')
    {
        NetPrintfCode("connapi: setting gameserver conn mode=%d fallback mode=%d\n", value, value2);
        pConnApi->uGameServConnMode = value;
        pConnApi->uGameServFallback = value2;
        return 0;
    }
    if (control == 'hsti')
    {
        pConnApi->iHostIndex = value;
        return 0;
    }
    if (control == 'lbuf')
    {
        pConnApi->iLinkBufSize = value;
        return 0;
    }
    if (control == 'migr')
    {
        pConnApi->bHost = value;
        pConnApi->eState = 1;
        ProtoMangleControl(pConnApi->pProtoMangle, control, value, value2, data);
        return 0;
    }
    if (control == 'minp')
    {
        pConnApi->iGameMinp = value;
        return 0;
    }
    if (control == 'mout')
    {
        pConnApi->iGameMout = value;
        return 0;
    }
    if (control == 'mwid')
    {
        pConnApi->iGameMwid = value;
        return 0;
    }
    if (control == 'nonc')
    {
        ds_strnzcpy(pConnApi->strNonce, (const char*)data, sizeof(pConnApi->strNonce));
        return 0;
    }
    if (control == 'peer')
    {
        NetPrintfCode("connapi: peerweb %s\n", value ? "enabled" : "disabled");
        pConnApi->bPeerWeb = value;
        return 0;
    }
    if (control == 'rcbk')
    {
        pConnApi->bRemoveCallback = value;
        return 0;
    }
    if (control == 'sess')
    {
        ds_strnzcpy(pConnApi->strSession, (const char*)data, sizeof(pConnApi->strSession));
        return 0;
    }
    if (control == 'sflg')
    {
        pConnApi->uSessionFlags = value;
    }
    if (control == 'skil')
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 'suid', 0, 0, &pConnApi->ClientList.Clients[value].UserInfo.DirtyAddr);
    }
    if (control == 'slot')
    {
        pConnApi->bSlotOverride = 1;
    }
    if (control == 'stat')
    {
        ProtoMangleControl(pConnApi->pProtoMangle, 'suid', 0, 0, &pConnApi->ClientList.Clients[value].UserInfo.DirtyAddr);
        return ProtoMangleControl(pConnApi->pProtoMangle, control, value2, 0, data);
    }
    if (control == 'time')
    {
        pConnApi->iTimeout = value;
        if (pConnApi->pVoipRef != 0)
        {
            VoipControl(pConnApi->pVoipRef, 'time', value);
        }
        return 0;
    }
    if ((control == 'tctl') && (pConnApi->pProtoTunnel != 0))
    {
        return ProtoTunnelControl(pConnApi->pProtoTunnel, value, value2, 0, data);
    }
    if (control == 'tunl')
    {
        pConnApi->bTunnelEnabled = value;
        if ((value != 0) && (value2 != 0))
        {
            pConnApi->iTunnelPort = value2;
        }
        return 0;
    }
    if (control == 'type')
    {
        NetPrintfCode("connapi: connflag change from 0x%02x to 0x%02x\n", pConnApi->uConnFlags, value);
        pConnApi->uConnFlags = value;
        return 0;
    }
    if ((control == 'voip') && (pConnApi->pVoipRef != 0))
    {
        VoipControl(pConnApi->pVoipRef, value, value2);
        return 0;
    }
    if (control == 'vprt')
    {
        NetPrintfCode("connapi: using voip port %d\n", value);
        pConnApi->uVoipPort = value;
        return 0;
    }
    if (control == 'vset')
    {
        if ((pConnApi->bVoipEnabled = value) == 0)
        {
            ConnApiControl(pConnApi, 'type', 1, 0, 0);
        }
        return 0;
    }
    return ProtoMangleControl(pConnApi->pProtoMangle, control, value, value2, data);
}

void ConnApiUpdate(ConnApiRefT* pConnApi)
{
    _ConnApiUpdateClientFlags(pConnApi);
    if (pConnApi->pProtoMangle)
        ProtoMangleUpdate(pConnApi->pProtoMangle);

    if (pConnApi->eState == 1)
        ConnApiUpdateSessionCreate(pConnApi);
    if (pConnApi->eState == 2)
        ConnApiUpdateSessionConnect(pConnApi);

    if (pConnApi->eState == 3 || pConnApi->eState == 4)
    {
        if (_ConnApiGameServerEnabled(pConnApi, 0, 1) && pConnApi->eGameServMode)
        {
            _ConnApiUpdateGameServConnection(pConnApi);
        }
        else
        {
            _ConnApiUpdateConnections(pConnApi);
        }
    }

    if (pConnApi->eState == 5 &&
        (ProtoMangleStatus(pConnApi->pProtoMangle, 0x69646c65, 0, 0) == 1 ||
         ProtoMangleStatus(pConnApi->pProtoMangle, 0x6661696c, 0, 0) == 1))
    {
        ConnApiCbInfoT info;
        memset(&info, 0, sizeof(info));
        info.eType = 2;
        info.eOldStatus = 3;
        info.eNewStatus = 5;
        pConnApi->bInCallback = 1;
        pConnApi->pCallback(pConnApi, &info, pConnApi->pUserData);
        pConnApi->bInCallback = 0;
        pConnApi->eState = 0;
    }
    _ConnApiUpdateRemoval(pConnApi);
}
