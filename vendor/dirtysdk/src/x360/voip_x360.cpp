// DirtySDK 5.5.3 X360 VoIP owner and public selectors; ARTIST 0x82B28FE0,
// 0x82B28FF0, 0x82B290F0, 0x82B291F0, 0x82B29378-0x82B294C8,
// and 0x82B29638. The connection state follows its X360 call edges; the two
// XHV processing-mode constructors remain external providers.
// XDK size optimization matches ARTIST at 0x82B29490.

#include "voip_x360_internal.h"

// X360 ARTIST callees whose bodies are in the private worker / XHV mode lane.
extern "C" void _VoipThread(void* pArg);                 // sub_82B28E80
extern "C" void VoipIncomingVoice(VoipUserT*, VoipPacketT*, void*); // sub_82B28A28
extern "C" void _VoipRegisterRemoteTalkerCb(VoipUserT*, void*, u32);    // sub_82B28A98
extern "C" void _VoipRegisterRemoteTalkers(VoipRefT*, s32);  // sub_82B28B48
extern "C" s32 _VoipRegisterLocalTalker(VoipRefT*, u32);                  // sub_82B28BC0
extern "C" void _VoipUpdatePrivileges(VoipRefT*);                    // sub_82B28858
extern "C" void _VoipUpdateMuteStatus(VoipRefT*);                      // sub_82B28798
extern "C" void _VoipUpdateFriendsStatus(VoipRefT*);                    // sub_82B28688

// ARTIST 0x821465E8: a null mode of this module, whose address stands for the 47-byte quality level of the preview voice
// library (VoipControl('qual') says it is missing); _VoipUpdate compares the running mode with it. No build gives its name.
static const LPVOID _VoipHighQualityMode = 0;

static PFNMICRAWDATAREADY gVoipMicRawDataReady = 0;   // ARTIST 0x8324EAC4
static VoipRefT* gVoipRef = 0;                        // ARTIST 0x8324EAC8

namespace
{
// The ARTIST target at 0x82AD5078 is the actual one-instruction no-op used by
// VoipStartup as its initial event callback.
void VoipDefaultEventCallback(VoipRefT*, s32, s32, void*)
{
}
}

// The unpooled texts of ARTIST (0x821465EC..0x82146A18) keep the order of the original's functions. They show four small
// ones the compiler expanded (the headset poll, the local voice, the quality level and the XUID text); no build has their names.

// Inlined in VoipSetLocalUser (0x82B29104) and VoipConnect4 (0x82B29288): the 16 digits of a user id text, built up in the
// caller's variable.
static __forceinline void _VoipXuidFromText(XUID* pXuid, const char* pText)
{
    s32 iDigit;

    for (iDigit = 0, *pXuid = 0; iDigit < 16; ++iDigit)
    {
        char cDigit = pText[iDigit + 1];
        *pXuid <<= 4;
        cDigit -= ((cDigit >= '0') && (cDigit < '0' + 10)) ? '0' : 'a' - 10;
        *pXuid |= cDigit;
    }
}

// Inlined at ARTIST 0x82B28D48
static void _VoipUpdateHeadsetStatus(VoipRefT* pVoip)
{
    s32 iUserIndex;
    u32 uHeadsetMask;

    for (iUserIndex = 0, uHeadsetMask = 0; iUserIndex < 4; ++iUserIndex)
    {
        uHeadsetMask |= pVoip->pXhvEngine->IsHeadsetPresent(iUserIndex) << iUserIndex;
        if ((pVoip->Connectionlist.uHeadsetMask ^ uHeadsetMask) & (1 << iUserIndex))
        {
            NetPrintf(("voip: headset in port %d %s\n", iUserIndex, (uHeadsetMask & (1 << iUserIndex)) ? "inserted" : "removed"));
        }
    }
    if (uHeadsetMask & (1 << pVoip->Connectionlist.iLocalTalker))
    {
        pVoip->Connectionlist.uLocalStatus |= 0x40;
    }
    else
    {
        pVoip->Connectionlist.uLocalStatus &= ~0x40;
    }
    pVoip->Connectionlist.uHeadsetMask = uHeadsetMask;

}

// ARTIST 0x82B28688
extern "C" void _VoipUpdateFriendsStatus(VoipRefT* pVoip)
{
    s32 iConnID;
    s32 iUserIndex;

    if (pVoip->Connectionlist.iLastNetConnStatus == NetConnStatus('frnv', 0, 0, 0))
    {
        return;
    }
    pVoip->Connectionlist.uFriendsOnlyMask = ~(0xffffffff << pVoip->Connectionlist.iMaxConnections);
    for (iConnID = 0; iConnID < pVoip->Connectionlist.iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pVoip->Connectionlist.pConnections[iConnID];
        u32 uConnMask = 1 << iConnID;
        for (iUserIndex = 0; iUserIndex < 4; ++iUserIndex)
        {
            BOOL bFriendsOnly;
            if ((XUserCheckPrivilege(iUserIndex, static_cast<XPRIVILEGE_TYPE>(XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY), &bFriendsOnly) == ERROR_SUCCESS) && bFriendsOnly)
            {
                if (NetConnStatus('isfr', iUserIndex, VoipUserForConnection(pConnection), 0) == 0)
                {
                    pVoip->Connectionlist.uFriendsOnlyMask &= ~uConnMask;
                }
            }
        }
    }
    pVoip->Connectionlist.iLastNetConnStatus = NetConnStatus('frnv', 0, 0, 0);
}

// ARTIST 0x82B28798
extern "C" void _VoipUpdateMuteStatus(VoipRefT* pVoip)
{
    s32 iConnID;

    if (!pVoip->Connectionlist.bMuteListDirty)
    {
        return;
    }
    for (iConnID = 0; iConnID < pVoip->Connectionlist.iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pVoip->Connectionlist.pConnections[iConnID];
        if (pConnection->eState == 2)
        {
            BOOL bMuted;
            XUserMuteListQuery(pVoip->Connectionlist.iLocalTalker, *reinterpret_cast<XUID*>(VoipUserForConnection(pConnection)), &bMuted);
            if (pConnection->bMuted != bMuted)
            {
                NetPrintf(("voip: %d) muting is %s\n", iConnID, bMuted ? "enabled" : "disabled"));
                pConnection->bMuted = bMuted;
            }
        }
    }
    pVoip->Connectionlist.bMuteListDirty = 0;
}

// ARTIST 0x82B28858
extern "C" void _VoipUpdatePrivileges(VoipRefT* pVoip)
{
    DWORD dwResult;

    if ((dwResult = XUserCheckPrivilege(255, static_cast<XPRIVILEGE_TYPE>(XPRIVILEGE_COMMUNICATIONS), reinterpret_cast<PBOOL>(&pVoip->Connectionlist.bVoiceAllowed))) != ERROR_SUCCESS)
    {
        NetPrintf(("voip: error 0x%08x trying to get XPRIVILEGE_COMMUNICATIONS\n", dwResult));
    }
    if ((dwResult = XUserCheckPrivilege(255, static_cast<XPRIVILEGE_TYPE>(XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY), reinterpret_cast<PBOOL>(&pVoip->Connectionlist.bFriendsOnly))) != ERROR_SUCCESS)
    {
        NetPrintf(("voip: error 0x%08x trying to get XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY\n", dwResult));
    }
    NetPrintf(("voip: voice is %s\n", pVoip->Connectionlist.bVoiceAllowed ? "enabled" : (pVoip->Connectionlist.bFriendsOnly ? "friends only" : "disabled")));
}

// ARTIST 0x82B288F0 (locals of the PS3 sibling, DWARF voipps3.c:191)
static void _VoipUpdateRemoteStatus(VoipRefT* pVoip)
{
    u32 uSendMask, uRecvMask, uChannelMask, bEnabled;
    s32 iChannel;
    VoipConnectionT* pConnection;

    for (iChannel = 0; iChannel < pVoip->Connectionlist.iMaxConnections; ++iChannel)
    {
        pConnection = &pVoip->Connectionlist.pConnections[iChannel];
        if (pConnection->eState == 2)
        {
            DWORD dwPriority;

            uChannelMask = 1 << iChannel;
            bEnabled = !pConnection->bMuted && (pVoip->Connectionlist.bVoiceAllowed ||
                (pVoip->Connectionlist.bFriendsOnly && (pVoip->Connectionlist.uFriendsOnlyMask & uChannelMask)));

            if (bEnabled && (pVoip->Connectionlist.uUserSendMask & uChannelMask))
            {
                uSendMask = pVoip->Connectionlist.uSendMask | uChannelMask;
            }
            else
            {
                uSendMask = pVoip->Connectionlist.uSendMask & ~uChannelMask;
            }
            if (bEnabled && (pVoip->Connectionlist.uUserRecvMask & uChannelMask))
            {
                uRecvMask = pVoip->Connectionlist.uRecvMask | uChannelMask;
                dwPriority = XHV_PLAYBACK_PRIORITY_MAX;
            }
            else
            {
                uRecvMask = pVoip->Connectionlist.uRecvMask & ~uChannelMask;
                dwPriority = XHV_PLAYBACK_PRIORITY_NEVER;
            }

            if (uSendMask != pVoip->Connectionlist.uSendMask)
            {
                VoipConnectionSetSendMask(&pVoip->Connectionlist, uSendMask);
            }
            if (uRecvMask != pVoip->Connectionlist.uRecvMask)
            {
                VoipConnectionSetRecvMask(&pVoip->Connectionlist, uRecvMask);
            }
            pVoip->pXhvEngine->SetPlaybackPriority(*reinterpret_cast<XUID*>(VoipUserForConnection(pConnection)), pVoip->Connectionlist.iLocalTalker, dwPriority);
        }
    }
}

extern "C" void VoipIncomingVoice(VoipUserT* pRemoteUser,
                                    VoipPacketT* pPacket,
                                    void* pUserData)
{
    VoipRefT* pVoip = static_cast<VoipRefT*>(pUserData);
    const u8* pPacketBytes = reinterpret_cast<const u8*>(pPacket);
    u64 remoteXuid = 0;
    memcpy(&remoteXuid, pRemoteUser->data, sizeof(remoteXuid));
    DWORD dataSize = static_cast<DWORD>(pPacketBytes[16] * 10);
    const HRESULT result = pVoip->pXhvEngine->SubmitIncomingChatData(
        remoteXuid, pPacketBytes + 17, &dataSize);
    if (result)
    {
        NetPrintfCode("voip: SubmitIncomingChatData() failed (err=%s)\n",
                      DirtyErrGetName(static_cast<s32>(result)));
    }
}

// Inlined at ARTIST 0x82B28DCC
static void _VoipSendLocalVoice(VoipRefT* pVoip)
{
    u8 aVoiceData[47];
    DWORD dwSize;

    dwSize = (pVoip->Connectionlist.pStartedLocalMode == (void*)&_VoipHighQualityMode) ? 47 : XHV_VOICECHAT_MODE_PACKET_SIZE;
    if (pVoip->Connectionlist.iLocalTalker >= 0)
    {
        while (pVoip->pXhvEngine->GetLocalChatData(pVoip->Connectionlist.iLocalTalker, aVoiceData, &dwSize, 0) >= 0)
        {
            if (pVoip->Connectionlist.pStartedLocalMode == (void*)&_VoipHighQualityMode)
            {
                if (dwSize != 47)
                {
                    NetPrintf(("voip: invalid voice data size %d (should be %d)\n", dwSize, 47));
                    break;
                }
            }
            else if (dwSize != XHV_VOICECHAT_MODE_PACKET_SIZE)
            {
                NetPrintf(("voip: invalid voice data size %d (should be %d)\n", dwSize, XHV_VOICECHAT_MODE_PACKET_SIZE));
                break;
            }
            VoipConnectionSend(&pVoip->Connectionlist, aVoiceData, dwSize);
        }
    }
}

// ARTIST 0x82B28A98: a peer joined or left. A user id is the XUID itself (0x82B28AAC loads it as one doubleword).
extern "C" void _VoipRegisterRemoteTalkerCb(VoipUserT* pRemoteUser, void* pUserData, u32 bRegister)
{
    VoipRefT* pVoip = static_cast<VoipRefT*>(pUserData);
    IXHVEngine* pXhvEngine = pVoip->pXhvEngine;

    if (*reinterpret_cast<XUID*>(pRemoteUser) == 0)
    {
        return;
    }
    if (bRegister)
    {
        pXhvEngine->RegisterRemoteTalker(*reinterpret_cast<XUID*>(pRemoteUser), 0, 0, 0);
        pXhvEngine->StartRemoteProcessingModes(*reinterpret_cast<XUID*>(pRemoteUser),
            (PXHV_PROCESSING_MODE)pVoip->Connectionlist.pVoiceChatMode, 1);
    }
    else
    {
        pXhvEngine->SetPlaybackPriority(*reinterpret_cast<XUID*>(pRemoteUser), pVoip->Connectionlist.iLocalTalker, XHV_PLAYBACK_PRIORITY_NEVER);
        pXhvEngine->UnregisterRemoteTalker(*reinterpret_cast<XUID*>(pRemoteUser));
    }
    pVoip->Connectionlist.bMuteListDirty = 1;
}

// ARTIST 0x82B28B48
extern "C" void _VoipRegisterRemoteTalkers(VoipRefT* pVoip, s32 bStart)
{
    s32 iConnID;

    for (iConnID = 0; iConnID < pVoip->Connectionlist.iMaxConnections; ++iConnID)
    {
        VoipConnectionT* pConnection = &pVoip->Connectionlist.pConnections[iConnID];
        if (pConnection->eState == 2)
        {
            _VoipRegisterRemoteTalkerCb(VoipUserForConnection(pConnection), pVoip, bStart);
        }
    }
}

// ARTIST 0x82B28BC0
extern "C" s32 _VoipRegisterLocalTalker(VoipRefT* pVoip, u32 dwUserIndex)
{
    if (pVoip->Connectionlist.iLocalTalker != -1)
    {
        pVoip->pXhvEngine->StopLocalProcessingModes(pVoip->Connectionlist.iLocalTalker, (PXHV_PROCESSING_MODE)pVoip->Connectionlist.pStartedLocalMode, 1);
        pVoip->pXhvEngine->UnregisterLocalTalker(pVoip->Connectionlist.iLocalTalker);
        pVoip->Connectionlist.iLocalTalker = -1;
        pVoip->Connectionlist.uLocalStatus &= ~0x50;
    }

    NetPrintf(("voip: registering local talker to port %d\n", dwUserIndex));
    if (pVoip->pXhvEngine->RegisterLocalTalker(dwUserIndex) == 0)
    {
        pVoip->pXhvEngine->StartLocalProcessingModes(dwUserIndex, (PXHV_PROCESSING_MODE)pVoip->Connectionlist.pVoiceChatMode, 1);
        pVoip->Connectionlist.iLocalTalker = dwUserIndex;
        pVoip->Connectionlist.iLocalUserIndex = dwUserIndex;
        pVoip->Connectionlist.pStartedLocalMode = pVoip->Connectionlist.pVoiceChatMode;
    }
    return pVoip->Connectionlist.iLocalTalker == static_cast<s32>(dwUserIndex);
}

// Inlined in VoipControl (0x82B295B8)
static s32 _VoipSetQualityLevel(VoipRefT* pVoip, s32 iQuality)
{
    NetPrintf(("voip: SetQualityLevel not supported without XHV_PREVIEW_LIB\n"));
    return 1;
}

// ARTIST 0x82B28CC0: one pass of the voice thread.
static void _VoipUpdate(VoipRefT* pVoip)
{
    DWORD dwMsgFilter;
    ULONG_PTR ulParam;

    if (XNotifyGetNext(pVoip->hNotifyListener, 17, &dwMsgFilter, &ulParam))
    {
        NetPrintf(("voip: mutelist change->0x%02x\n", ulParam));
        pVoip->Connectionlist.bMuteListDirty = 1;
    }
    if (XNotifyGetNext(pVoip->hNotifyListener, 10, &dwMsgFilter, &ulParam))
    {
        _VoipUpdatePrivileges(pVoip);
    }
    _VoipUpdateMuteStatus(pVoip);
    _VoipUpdateFriendsStatus(pVoip);
    _VoipUpdateRemoteStatus(pVoip);

    _VoipUpdateHeadsetStatus(pVoip);
    _VoipSendLocalVoice(pVoip);
    VoipConnectionUpdate(&pVoip->Connectionlist);
}

// ARTIST 0x82B28E80
extern "C" void _VoipThread(void* pArg)
{
    VoipRefT* pVoip = static_cast<VoipRefT*>(pArg);

    while (!pVoip->Connectionlist.iThreadActive)
    {
        Sleep(1);
    }
    pVoip->Connectionlist.iThreadActive = 2;
    while (pVoip->Connectionlist.iThreadActive)
    {
        RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        _VoipUpdate(pVoip);
        RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        Sleep(20);
    }
    pVoip->Connectionlist.hThread = 0;
}

extern "C" VoipRefT* VoipGetRef(void)
{
    return gVoipRef;
}

// ARTIST 0x82B28F18. NetConn passes the current tick as a second argument; the
// console body observes only the ref and the status transitions below.
extern "C" void _VoipIdle(void* pData, u32 uTick)
{
    VoipRefT* pVoip = static_cast<VoipRefT*>(pData);

    if (pVoip->Connectionlist.uLastModeState != pVoip->Connectionlist.uHeadsetMask)
    {
        pVoip->Connectionlist.pCallback(pVoip, 0, pVoip->Connectionlist.uHeadsetMask, pVoip->Connectionlist.pCallbackUserData);
        pVoip->Connectionlist.uLastModeState = pVoip->Connectionlist.uHeadsetMask;
    }
    if (pVoip->Connectionlist.uLastRecvVoice != pVoip->Connectionlist.uRecvVoice)
    {
        pVoip->Connectionlist.pCallback(pVoip, 1, pVoip->Connectionlist.uRecvVoice, pVoip->Connectionlist.pCallbackUserData);
        pVoip->Connectionlist.uLastRecvVoice = pVoip->Connectionlist.uRecvVoice;
    }
    if (pVoip->Connectionlist.uLastLocalStatus != pVoip->Connectionlist.uLocalStatus)
    {
        if ((pVoip->Connectionlist.uLastLocalStatus ^ pVoip->Connectionlist.uLocalStatus) & 0x100)
        {
            pVoip->Connectionlist.pCallback(pVoip, 2, pVoip->Connectionlist.uLocalStatus & 0x100, pVoip->Connectionlist.pCallbackUserData);
        }
        pVoip->Connectionlist.uLastLocalStatus = pVoip->Connectionlist.uLocalStatus;
    }
}

// ARTIST 0x82B29638; the worker, connection callbacks and mode factories are
// retained as direct providers so this TU preserves the real XHV/transport edges.
extern "C" VoipRefT* VoipStartup(s32 iMaxPeers)
{
    u64 initialLocalXuid = 0;
    const s32 iMemGroup = DirtyMemGroupQuery();
    if (gVoipRef)
    {
        NetPrintfCode("voip: module startup called when not in a shutdown state\n");
        return 0;
    }

    VoipRefT* pVoip = static_cast<VoipRefT*>(
        DirtyMemAlloc(sizeof(VoipRefT), kVoipMemModule, iMemGroup));
    if (!pVoip)
    {
        NetPrintfCode("voip: unable to allocate module state\n");
        return 0;
    }
    memset(pVoip, 0, sizeof(*pVoip));
    VoipMemGroupSet(iMemGroup);
    pVoip->Connectionlist.uLocalStatus = 0x20;
    pVoip->Connectionlist.uUserSendMask = 0xffffffffu;
    pVoip->Connectionlist.uUserRecvMask = 0xffffffffu;

    if (VoipConnectionStartup(&pVoip->Connectionlist,
                              reinterpret_cast<VoipUserT*>(&initialLocalXuid),
                              iMaxPeers) < 0)
    {
        NetPrintfCode("voip: unable to allocate connectionlist\n");
        DirtyMemFree(pVoip, kVoipMemModule, iMemGroup);
        return 0;
    }

    LPVOID processingModes[2];
    XHV_INIT_PARAMS params;
    memset(&params, 0, sizeof(params));
    params.dwMaxRemoteTalkers = static_cast<DWORD>(iMaxPeers);
    params.dwMaxLocalTalkers = 1;
    processingModes[0] = XHV_VOICECHAT_MODE;
    processingModes[1] = XHV_LOOPBACK_MODE;
    params.dwNumLocalTalkerEnabledModes = 2;
    params.localTalkerEnabledModes = processingModes;
    params.remoteTalkerEnabledModes = processingModes;
    params.dwNumRemoteTalkerEnabledModes = 1;
    if (gVoipMicRawDataReady)
    {
        params.pfnMicrophoneRawDataReady = gVoipMicRawDataReady;
        params.bCustomVADProvided = TRUE;
    }
    HANDLE hXhvWorkerThread;
    IXHVEngine* pXhvEngine;
    const HRESULT hrXhv = XHVCreateEngine(&params, &hXhvWorkerThread,
                                          &pXhvEngine);
    if (hrXhv < 0)
    {
        NetPrintfCode("voip: error 0x%08x creating XVH engine\n",
                      static_cast<u32>(hrXhv));
        DirtyMemFree(pVoip, kVoipMemModule, iMemGroup);
        return 0;
    }

    RtlInitializeCriticalSection(&pVoip->Connectionlist.ThreadCrit);
    pVoip->Connectionlist.hThread = CreateThread(
        0, 0, (LPTHREAD_START_ROUTINE)_VoipThread, pVoip, 0,
        &pVoip->Connectionlist.dwThreadId);
    if (!pVoip->Connectionlist.hThread)
    {
        NetPrintfCode("voip: error creating voip thread\n");
        VoipShutdown(pVoip);
        return 0;
    }
    SetThreadPriority(pVoip->Connectionlist.hThread, 2);
    VoipConnectionSetCallbacks(&pVoip->Connectionlist, VoipIncomingVoice,
                               _VoipRegisterRemoteTalkerCb, pVoip);
    pVoip->pXhvEngine = pXhvEngine;
    pVoip->Connectionlist.pVoiceChatMode = (void*)&XHV_VOICECHAT_MODE;
    pVoip->Connectionlist.pStartedLocalMode = (void*)&XHV_VOICECHAT_MODE;
    pVoip->Connectionlist.iLockPort = -1;
    pVoip->Connectionlist.iLocalTalker = -1;
    pVoip->hNotifyListener = XNotifyCreateListener(111);
    if (!pVoip->hNotifyListener)
        NetPrintfCode("netconnxenon: unable to create live event listener\n");
    pVoip->Connectionlist.uLastRecvVoice = pVoip->Connectionlist.uRecvVoice;
    pVoip->Connectionlist.uLastModeState = pVoip->Connectionlist.uHeadsetMask;
    pVoip->Connectionlist.pCallback = VoipDefaultEventCallback;
    NetConnIdleAdd(_VoipIdle, pVoip);
    gVoipRef = pVoip;
    pVoip->Connectionlist.iThreadActive = 1;
    return pVoip;
}

// ARTIST 0x82B28FF0.
extern "C" void VoipShutdown(VoipRefT* pVoip)
{
    if (!gVoipRef)
    {
        NetPrintfCode("voip: module shutdown called when not in a started state\n");
        return;
    }
    while (pVoip->Connectionlist.iThreadActive < 1)
    {
    }
    pVoip->Connectionlist.iThreadActive = 0;
    while (pVoip->Connectionlist.hThread)
    {
        NetPrintfCode("voip: waiting for shutdown\n");
        Sleep(1);
    }
    NetConnIdleDel(_VoipIdle, pVoip);
    VoipConnectionShutdown(&pVoip->Connectionlist);
    if (pVoip->Connectionlist.iLocalTalker != -1)
        pVoip->pXhvEngine->UnregisterLocalTalker(pVoip->Connectionlist.iLocalTalker);
    pVoip->pXhvEngine->Release();
    if (pVoip->hNotifyListener)
        CloseHandle(pVoip->hNotifyListener);
    DirtyMemFree(pVoip, kVoipMemModule, VoipMemGroupQuery());
    gVoipRef = 0;
}

// ARTIST 0x82B290F0; the XUID text is parsed and compared to the four signed-in users.
extern "C" void VoipSetLocalUser(VoipRefT* pVoip, const char* pUserID)
{
    XUID Xuid;
    XUID LocalXuid;
    s32 iUserIndex;

    _VoipXuidFromText(&Xuid, pUserID);
    for (iUserIndex = 0; iUserIndex < 4; ++iUserIndex)
    {
        XUserGetXUID(iUserIndex, &LocalXuid);
        if (LocalXuid == Xuid)
        {
            NetPrintf(("voip: setting local user to '%s' (idx=%d)\n", pUserID, iUserIndex));
            pVoip->Connectionlist.aLocalXuids[iUserIndex] = Xuid;
            if (pVoip->Connectionlist.iLocalTalker != iUserIndex)
            {
                _VoipRegisterRemoteTalkers(pVoip, 0);
                _VoipRegisterLocalTalker(pVoip, iUserIndex);
                _VoipRegisterRemoteTalkers(pVoip, 1);
            }
            _VoipUpdatePrivileges(pVoip);
            return;
        }
    }
    NetPrintf(("voip: could not find user with XUID=%s\n", pUserID));
}

// ARTIST 0x82B291F0; the console passes the game port in both port slots (0x82B292E8, 0x82B2932C).
extern "C" s32 VoipConnect4(VoipRefT* pVoip, s32 iConnID, const char* pUserID,
                            u32 uAddress, u32 uManglePort, u32 uGamePort,
                            u32 uClientId, u32 uSessionId)
{
    if (iConnID == -1)
    {
        iConnID = VoipConnectionAllocate(&pVoip->Connectionlist);
        if (iConnID < 0)
        {
            return -3;
        }
    }
    else if ((iConnID < 0) || (iConnID >= pVoip->Connectionlist.iMaxConnections))
    {
        NetPrintf(("voip: connect with iConnID=%d is invalid\n", iConnID));
        return -4;
    }
    else if (pVoip->Connectionlist.pSocket != 0)
    {
        RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        VoipConnectionStop(&pVoip->Connectionlist, iConnID);
        RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
    }

    if (pUserID != 0)
    {
        XUID Xuid;
        _VoipXuidFromText(&Xuid, pUserID);
        RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        VoipConnectionStart(&pVoip->Connectionlist, iConnID, reinterpret_cast<VoipUserT*>(&Xuid), uAddress, uGamePort, uGamePort, uClientId, uSessionId);
        RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        _VoipUpdateMuteStatus(pVoip);
    }
    else
    {
        RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
        VoipConnectionStart(&pVoip->Connectionlist, iConnID, 0, uAddress, uGamePort, uGamePort, uClientId, uSessionId);
        RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
    }
    return iConnID;
}

// ARTIST 0x82B29378.
extern "C" void VoipDisconnect(VoipRefT* pVoip, s32 iConnID)
{
    RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
    VoipConnectionStop(&pVoip->Connectionlist, iConnID);
    RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
}

// ARTIST 0x82B293B8.
extern "C" void VoipRemove(VoipRefT* pVoip, s32 iConnID)
{
    RtlEnterCriticalSection(&pVoip->Connectionlist.ThreadCrit);
    VoipConnectionRemove(&pVoip->Connectionlist, iConnID);
    pVoip->Connectionlist.uUserSendMask = VoipConnectionRemoveConnFromMask(pVoip->Connectionlist.uUserSendMask, iConnID);
    pVoip->Connectionlist.uUserRecvMask = VoipConnectionRemoveConnFromMask(pVoip->Connectionlist.uUserRecvMask, iConnID);
    RtlLeaveCriticalSection(&pVoip->Connectionlist.ThreadCrit);
}

// ARTIST 0x82B29420.
extern "C" s32 VoipRemote(VoipRefT* pVoip, s32 iConnID)
{
    VoipConnectionListT& list = pVoip->Connectionlist;
    if (!list.pConnections)
        return static_cast<s32>(0x80000000u);
    if (iConnID == -2)
    {
        u32 flags = 0;
        for (s32 index = 0; index < list.iMaxConnections; ++index)
            flags |= list.pConnections[index].uRemoteStatus;
        return static_cast<s32>(flags);
    }
    if (iConnID < 0 || iConnID >= list.iMaxConnections)
        return static_cast<s32>(0x80000000u);
    return static_cast<s32>(list.pConnections[iConnID].uRemoteStatus);
}

// ARTIST 0x82B29490.
extern "C" u32 VoipLocal(VoipRefT* pVoip)
{
    VoipConnectionListT& list = pVoip->Connectionlist;
    u32 status = list.uLocalStatus;
    if (list.iLockPort >= 0 && list.iLocalTalker != list.iLockPort)
        status &= ~0x40u;
    return status;
}

// ARTIST 0x82B294B8 / 0x82B294C0.
extern "C" void VoipMicrophone(VoipRefT* pVoip, u32 uConnMask)
{
    pVoip->Connectionlist.uUserSendMask = uConnMask;
}

extern "C" void VoipSpeaker(VoipRefT* pVoip, u32 uConnMask)
{
    pVoip->Connectionlist.uUserRecvMask = uConnMask;
}

// ARTIST 0x82B294C8.
extern "C" s32 VoipControl(VoipRefT* pVoip, s32 iControl, s32 iValue)
{
    // ARTIST 0x82B294E0..0x82B29618 tests the selectors one after another in
    // this order (a compare chain, not a jump table).
    if (iControl == 0x636c6964) // clid
    {
        pVoip->Connectionlist.uClientId = static_cast<u32>(iValue);
        return 0;
    }
    if (iControl == 0x666c7368) // flsh
        return VoipConnectionFlush(&pVoip->Connectionlist, iValue);
    if (iControl == 0x6c6f636b) // lock
    {
        pVoip->Connectionlist.iLockPort = iValue;
        return 0;
    }
    if (iControl == 0x6d726472) // mrdr
    {
        gVoipMicRawDataReady = (PFNMICRAWDATAREADY)iValue;
        return 0;
    }
    if (iControl == 0x706f7274) // port
    {
        if (pVoip->Connectionlist.iLocalTalker != iValue)
        {
            _VoipRegisterRemoteTalkers(pVoip, 0);
            const s32 result = _VoipRegisterLocalTalker(pVoip, static_cast<u32>(iValue));
            _VoipRegisterRemoteTalkers(pVoip, 1);
            return result;
        }
        return 1;
    }
    if (iControl == 0x7175616c) // qual
        return _VoipSetQualityLevel(pVoip, iValue);
    if (iControl == 0x73657276) // serv
    {
        NetPrintfCode("voip: setting server mode = %d\n", iValue);
        pVoip->Connectionlist.bServer = static_cast<u8>(iValue);
        return 0;
    }
    if (iControl == 0x74696d65) // time
    {
        pVoip->Connectionlist.iDataTimeout = iValue;
        return 0;
    }
    return -1;
}
