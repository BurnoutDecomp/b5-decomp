// DirtySDK 5.5.3 NetConn platform layer, Xbox 360 (the "netconnxenon:" file of its own log strings).
// ARTIST 0x82B11CE0..0x82B13B64. One C file: the module pointer is a file-scope static that NetConnShutdown keeps in a
// register across two stores (0x82B13AEC), and the string block 0x82F7A7E8..0x82F7B398 holds the texts of all these functions.
// DWARF netconnps3.c (the PS3 platform file) gives the public signatures, `_NetConn_pRef` and `_NetConnUpdate`; the other
// static helpers exist only here, and their names are ours.
#include <xtl.h>
#include <xonline.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "types.hpp"
#include "netconn.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtyaddr.h"
#include "dirtynet_remap_x360.h"

u32 NetTick(void);
const char* DirtyErrGetName(u32 uError);
char* ds_strnzcpy(char* pDst, const char* pSrc, s32 iSize);
s32 SocketCreate(s32 iPriority);
void SocketDestroy(u32 iFlags);
s32 SocketControl(void* pSocket, s32 iOption, s32 iData, void* pData2, void* pData3);
s32 SocketInfo(void* pSocket, s32 iInfo, s32 iData, void* pBuffer, s32 iBufSize);
u32 SocketGetLocalAddr(void);
u32 SocketNtohl(u32 uAddress);
const char* SocketInAddrGetText(u32 uAddress);
void NetConnIdleShutdown(void);
void NetConnSleep(s32 iMilliSecs);

// NetConnStartup allocates 0x13430 bytes. Unnamed ranges are retained until
// the remaining singleton owner is recovered; the friends fields are ARTIST-attested.
typedef struct NetConnX360User NetConnX360User;   // DirtySDK is C
struct NetConnX360User
{
    char strName[16];
    XUID xuid;
    s32 iInfoState;
    GET_USER_INFO_RESPONSE* pInfo;
};
typedef char NetConnX360LanguageOffset[(offsetof(GET_USER_INFO_RESPONSE,wLanguageId)==0x36)?1:-1];
typedef char NetConnX360CountryOffset[(offsetof(GET_USER_INFO_RESPONSE,bCountryId)==0x38)?1:-1];
typedef char NetConnX360UserSize[(sizeof(NetConnX360User)==0x20)?1:-1];

typedef struct NetConnX360State NetConnX360State;   // DirtySDK is C
struct NetConnX360State
{
    s32 iMemGroup;                        // +0x0000
    u8 aOpaque004[8];
    s32 iConnectionIndex;                // +0x000c
    u8 aOpaque010[4];
    XONLINE_SERVICE_INFO aServices[4];    // +0x0014
    s32 iServiceCount;                    // +0x0044
    NetConnX360User aUsers[4];            // +0x0048
    u8 aOpaque0C8[4];
    XOVERLAPPED AccountOverlapped;         // +0x00cc
    XOVERLAPPED FriendOverlapped;         // +0x00e8
    HANDLE hNotify;                       // +0x0104
    XNQOS* pQos;                          // +0x0108
    XNADDR LocalAddress;                   // +0x010c
    XNKID LocalKeyId;                     // +0x0130
    XNKEY LocalKey;                       // +0x0138
    s32 iConnectionState;                 // +0x0148
    u32 uAddressStatus;                   // +0x014c
    u32 uConnStatus;                      // +0x0150
    u8 aOpaque154[4];
    s32 iUpstream;                        // +0x0158
    s32 iDownstream;                      // +0x015c
    s32 iRtt;                             // +0x0160
    s32 iInviteCount;                     // +0x0164
    SocketAddrMapX360 aAddrMap[2];        // +0x0168
    u8 bSyslink;                          // +0x0188
    u8 bKeyRegistered;                    // +0x0189
    u8 bSecure;                           // +0x018a
    u8 bAddressReady;                     // +0x018b
    u8 bOnline;                           // +0x018c
    u8 bGatewayConnected;                 // +0x018d
    u8 aOpaque18E[1];
    u8 bQosRequested;                     // +0x018f
    u8 bAccountBusy;                      // +0x0190
    u8 aFriendReady[4];                   // +0x0191
    u8 aOpaque195[3];
    XONLINE_FRIEND aFriends[4][100];      // +0x0198
    s32 aFriendCount[4];                  // +0x133d8
    s32 iFriendVersion;                   // +0x133e8
    HANDLE hFriendEnumerator;             // +0x133ec
    s32 iFriendEnumeratorUser;            // +0x133f0
    s32 iFriendRefreshPeriod;             // +0x133f4
    u32 uFriendRefreshTick;                // +0x133f8
    DWORD uOwnerThreadId;                   // +0x133fc
    HANDLE hCloseThread;                  // +0x13400
    DWORD uCloseThreadId;                   // +0x13404
    RTL_CRITICAL_SECTION CloseLock;       // +0x13408
    HANDLE hDeferredClose;                // +0x13424
    s32 iCloseThreadStop;                 // +0x13428
    u8 aOpaque1342C[4];
};
typedef char NetConnX360MapOffset[(offsetof(NetConnX360State,aAddrMap)==0x168)?1:-1];
typedef char NetConnX360ServicesOffset[(offsetof(NetConnX360State,aServices)==0x14)?1:-1];
typedef char NetConnX360AddressOffset[(offsetof(NetConnX360State,LocalAddress)==0x10c)?1:-1];
typedef char NetConnX360ConnStatusOffset[(offsetof(NetConnX360State,uConnStatus)==0x150)?1:-1];
typedef char NetConnX360UsersOffset[(offsetof(NetConnX360State,aUsers)==0x48)?1:-1];
typedef char NetConnX360AccountOffset[(offsetof(NetConnX360State,AccountOverlapped)==0xcc)?1:-1];
typedef char NetConnX360AccountBusyOffset[(offsetof(NetConnX360State,bAccountBusy)==0x190)?1:-1];
typedef char NetConnX360StateOffset[(offsetof(NetConnX360State,iConnectionState)==0x148)?1:-1];
typedef char NetConnX360SyslinkOffset[(offsetof(NetConnX360State,bSyslink)==0x188)?1:-1];
typedef char NetConnX360SecureOffset[(offsetof(NetConnX360State,bSecure)==0x18a)?1:-1];
typedef char NetConnX360FriendSize[(sizeof(XONLINE_FRIEND)==0xc4)?1:-1];
typedef char NetConnX360OverlapOffset[(offsetof(NetConnX360State,FriendOverlapped)==0xe8)?1:-1];
typedef char NetConnX360NotifyOffset[(offsetof(NetConnX360State,hNotify)==0x104)?1:-1];
typedef char NetConnX360ReadyOffset[(offsetof(NetConnX360State,aFriendReady)==0x191)?1:-1];
typedef char NetConnX360FriendsOffset[(offsetof(NetConnX360State,aFriends)==0x198)?1:-1];
typedef char NetConnX360CountOffset[(offsetof(NetConnX360State,aFriendCount)==0x133d8)?1:-1];
typedef char NetConnX360EnumOffset[(offsetof(NetConnX360State,hFriendEnumerator)==0x133ec)?1:-1];
typedef char NetConnX360LockOffset[(offsetof(NetConnX360State,CloseLock)==0x13408)?1:-1];
typedef char NetConnX360DeferredOffset[(offsetof(NetConnX360State,hDeferredClose)==0x13424)?1:-1];
typedef char NetConnX360StateSize[(sizeof(NetConnX360State)==0x13430)?1:-1];

// DWARF netconnps3.c:197
static NetConnX360State* _NetConn_pRef = NULL;

typedef struct LocalePair { u16 uId; u16 uText; } LocalePair;
static LocalePair _NetConn_Languages[] =
{
    { 1, 0x656e },
    { 2, 0x6a61 },
    { 3, 0x6465 },
    { 4, 0x6672 },
    { 5, 0x6573 },
    { 6, 0x6974 },
    { 7, 0x6b6f },
    { 8, 0x7a68 },
    { 9, 0x7074 },
};

static LocalePair _NetConn_Countries[] =
{
    { 1, 0x4145 },
    { 2, 0x414c },
    { 3, 0x414d },
    { 4, 0x4152 },
    { 5, 0x4154 },
    { 6, 0x4155 },
    { 7, 0x415a },
    { 8, 0x4245 },
    { 9, 0x4247 },
    { 10, 0x4248 },
    { 11, 0x424e },
    { 12, 0x424f },
    { 13, 0x4252 },
    { 14, 0x4259 },
    { 15, 0x425a },
    { 16, 0x4341 },
    { 18, 0x4348 },
    { 19, 0x434c },
    { 20, 0x434e },
    { 21, 0x434f },
    { 22, 0x4352 },
    { 23, 0x435a },
    { 24, 0x4445 },
    { 25, 0x444b },
    { 26, 0x444f },
    { 27, 0x445a },
    { 28, 0x4543 },
    { 29, 0x4545 },
    { 30, 0x4547 },
    { 31, 0x4553 },
    { 32, 0x4649 },
    { 33, 0x464f },
    { 34, 0x4652 },
    { 35, 0x4742 },
    { 36, 0x4745 },
    { 37, 0x4752 },
    { 38, 0x4754 },
    { 39, 0x484b },
    { 40, 0x484e },
    { 41, 0x4852 },
    { 42, 0x4855 },
    { 43, 0x4944 },
    { 44, 0x4945 },
    { 45, 0x494c },
    { 46, 0x494e },
    { 47, 0x4951 },
    { 48, 0x4952 },
    { 49, 0x4953 },
    { 50, 0x4954 },
    { 51, 0x4a4d },
    { 52, 0x4a4f },
    { 53, 0x4a50 },
    { 54, 0x4b45 },
    { 55, 0x4b47 },
    { 56, 0x4b52 },
    { 57, 0x4b57 },
    { 58, 0x4b5a },
    { 59, 0x4c42 },
    { 60, 0x4c49 },
    { 61, 0x4c54 },
    { 62, 0x4c55 },
    { 63, 0x4c56 },
    { 64, 0x4c59 },
    { 65, 0x4d41 },
    { 66, 0x4d43 },
    { 67, 0x4d4b },
    { 68, 0x4d4e },
    { 69, 0x4d4f },
    { 70, 0x4d56 },
    { 71, 0x4d58 },
    { 72, 0x4d59 },
    { 73, 0x4e49 },
    { 74, 0x4e4c },
    { 75, 0x4e4f },
    { 76, 0x4e5a },
    { 77, 0x4f4d },
    { 78, 0x5041 },
    { 79, 0x5045 },
    { 80, 0x5048 },
    { 81, 0x504b },
    { 82, 0x504c },
    { 83, 0x5052 },
    { 84, 0x5054 },
    { 85, 0x5059 },
    { 86, 0x5141 },
    { 87, 0x524f },
    { 88, 0x5255 },
    { 89, 0x5341 },
    { 90, 0x5345 },
    { 91, 0x5347 },
    { 92, 0x5349 },
    { 93, 0x534b },
    { 95, 0x5356 },
    { 96, 0x5359 },
    { 97, 0x5448 },
    { 98, 0x544e },
    { 99, 0x5452 },
    { 100, 0x5454 },
    { 101, 0x5457 },
    { 102, 0x5541 },
    { 103, 0x5553 },
    { 104, 0x5559 },
    { 105, 0x555a },
    { 106, 0x5645 },
    { 107, 0x564e },
    { 108, 0x5945 },
    { 109, 0x5a41 },
    { 110, 0x5a57 },
    { 0, 0x0000 },
    { 0, 0x0000 },
};

// ARTIST 0x82B135E4..0x82B136F8: the two codes as text, language in lower case and country in upper case.
#define NETCONN_CHARTOLOWER(_uChar) ((((u8)(_uChar) >= 'A') && ((u8)(_uChar) <= 'Z')) ? ((u8)(_uChar) | 0x20) : (_uChar))
#define NETCONN_CHARTOUPPER(_uChar) ((((u8)(_uChar) >= 'a') && ((u8)(_uChar) <= 'z')) ? ((u8)(_uChar) & ~0x20) : (_uChar))

// Expanded in NetConnStartup (0x82B12D20..0x82B12DB0). Its two texts come before those of every later function in the string
// block (0x82F7A80C, 0x82F7A9F0), so it stood here as a function of its own; the name is ours.
static s32 _NetConnXNetStartup(NetConnX360State* pState, u8 bInsecure, s32 iMaxKey)
{
    XNetStartupParams xnetParams;
    s32 iError;
    memset(&xnetParams, 0, sizeof(xnetParams));
    xnetParams.cfgSizeOfStruct = sizeof(xnetParams);
    xnetParams.cfgKeyRegMax = (u8)(iMaxKey);
    if (bInsecure == 1)
    {
        xnetParams.cfgFlags = 1;
        pState->bSecure = 0;
        NetPrintfCode("netconnxenon: starting up in insecure mode\n");
    }
    iError = XNetStartup(&xnetParams);
    if (iError != 0)
    {
        NetPrintfCode("netconnxenon: unable to start xnet (err=%s)\n", DirtyErrGetName(iError));
        return -1;
    }
    return 0;
}

// Expanded in NetConnConnect (0x82B12FE0..0x82B1303C), and placed here for the same reason ("dev" 0x82F7AA20, "prod" 0x82F7AA24).
static u32 _NetConnGetServiceId(const char* pOption)
{
    u32 iService;
    if ((pOption == 0) || (strstr(pOption, "dev") != 0)) iService = 0x45410000;
    else if (strstr(pOption, "prod") != 0) iService = 0x45410004;
    else iService = strtol(pOption, 0, 16);
    return iService;
}

// ARTIST 0x82B11CE0.
static u32 _NetConnUpdateIspStatus(NetConnX360State* pState, s32 iStatus)
{
    if ((pState->bSyslink != 0) && (XNetGetEthernetLinkStatus() != 0))
    {
        pState->bAddressReady = 1;
        return '+isp';
    }
    if (iStatus == 0) return '~ini';
    if ((iStatus & 1) != 0) return '-ini';
    if ((iStatus & 0x8000) != 0) return '-trb';
    if ((iStatus & 0x60) != 0)
    {
        pState->bAddressReady = 1;
        return '+isp';
    }
    if ((iStatus & 2) != 0) return '~eth';
    if ((iStatus & 0x40) != 0) return '~dns';
    if ((iStatus & 4) != 0) return '~sta';
    if ((iStatus & 8) != 0) return '~dhp';
    if ((iStatus & 0x10) != 0) return '~ppp';
    return '?\?-?';
}

// ARTIST 0x82B11DF0, service discovery and socket address mapping.
static s32 NetConnX360DiscoverServices(NetConnX360State* pState)
{
    u32 i;
    for (i = 0; i < (u32)pState->iServiceCount; ++i)
    {
        s32 iResult = XOnlineGetServiceInfo(pState->aServices[i].dwServiceID, &pState->aServices[i]);
        if (iResult != 0)
        {
            NetPrintfCode("netconnxenon: error %s getting service info for service #%d (id=0x%08x)\n",
                          DirtyErrGetName(iResult), i, pState->aServices[i].dwServiceID);
        }
        else
        {
            NetPrintfCode("netconnxenon: service 0x%08x is available\n", pState->aServices[i].dwServiceID);
        }
    }
    if (pState->aServices[0].serviceIP.s_addr != 0)
    {
        NetPrintfCode("netconnxenon: sg serviceID: 0x%08x\n", pState->aServices[0].dwServiceID);
        NetPrintfCode("netconnxenon: sg secureIP: %s\n", SocketInAddrGetText(pState->aServices[0].serviceIP.s_addr));
        memset(pState->aAddrMap, 0, sizeof(pState->aAddrMap));
        pState->aAddrMap[0].address = 0;
        pState->aAddrMap[0].mask = 0;
        pState->aAddrMap[0].remap = pState->aServices[0].serviceIP.s_addr;
        SocketControl(0, 'xmap', 1, pState->aAddrMap, 0);
        SocketControl(0, 'xdns', 0x7f000001, 0, 0);
        return 0;
    }
    return -1;
}

// Expanded in _NetConnUpdateAccountInfo (0x82B120BC..0x82B121A0). Its texts (0x82F7AAEC, 0x82F7AB20) come before those of the
// function below in the string block, so it was a function of its own; the name is ours.
static void _NetConnRequestAccountInfo(NetConnX360State* pState, NetConnX360User* pUser, s32 iUser)
{
    if (pUser->pInfo == NULL)
    {
        if ((pUser->pInfo = (GET_USER_INFO_RESPONSE*)DirtyMemAlloc(0x5de, 'ncon', pState->iMemGroup)) == NULL)
        {
            NetPrintfCode("netconnxenon: could not allocate user info buffer\n");
            pUser->iInfoState = -1;
            return;
        }
    }
    memset(&pState->AccountOverlapped, 0, sizeof(pState->AccountOverlapped));
    memset(pUser->pInfo, 0, 0x5de);
    if ((s32)_XAccountGetUserInfo(iUser, 0x5de, pUser->pInfo, &pState->AccountOverlapped) == ERROR_IO_PENDING)
    {
        pUser->iInfoState = 2;
        pState->bAccountBusy = 1;
    }
    else
    {
        NetPrintfCode("netconnxenon: _XAccountGetUserInfo() failed for user %d: error=%s\n", iUser,
                      DirtyErrGetName(XGetOverlappedExtendedError(&pState->AccountOverlapped)));
        DirtyMemFree(pUser->pInfo, 'ncon', pState->iMemGroup);
        pUser->pInfo = NULL;
        pUser->iInfoState = -1;
        pState->bAccountBusy = 0;
    }
}

// ARTIST 0x82B11F18: completes the account lookup in flight and keeps its data.
static void NetConnX360FinishUserInfo(NetConnX360State* pState, NetConnX360User* pUser, s32 iUser)
{
    s32 iError;
    if (XHasOverlappedIoCompleted(&pState->AccountOverlapped))
    {
        pState->bAccountBusy = 0;
        if ((iError = XGetOverlappedExtendedError(&pState->AccountOverlapped)) == 0)
        {
            NetPrintfCode("netconnxenon: acquired user info for user [%d] %s\n", iUser, pUser->strName);
            NetPrintfCode("   firstName:    %S\n", pUser->pInfo->wszFirstName);
            NetPrintfCode("   lastName:     %S\n", pUser->pInfo->wszLastName);
            NetPrintfCode("   street1:      %S\n", pUser->pInfo->addressInfo.wszStreet1);
            NetPrintfCode("   city:         %S\n", pUser->pInfo->addressInfo.wszCity);
            NetPrintfCode("   state:        %S\n", pUser->pInfo->addressInfo.wszState);
            NetPrintfCode("   postalCode:   %S\n", pUser->pInfo->addressInfo.wszPostalCode);
            NetPrintfCode("   email:        %S\n", pUser->pInfo->wszEmail);
            NetPrintfCode("   wLanguageId:  %d\n", pUser->pInfo->wLanguageId);
            NetPrintfCode("   bCountryId:   %d\n", pUser->pInfo->bCountryId);
            NetPrintfCode("   bParterOptIn: %d\n", pUser->pInfo->bParterOptIn);
            NetPrintfCode("   bAge:         %d\n", pUser->pInfo->bAge);
            pUser->iInfoState = 3;
        }
        else
        {
            NetPrintfCode("netconnxenon: _XAccountGetUserInfo() failed: error=%s\n", DirtyErrGetName(iError));
            DirtyMemFree(pUser->pInfo, 'ncon', pState->iMemGroup);
            pUser->pInfo = NULL;
            pUser->iInfoState = -1;
        }
    }
}

// ARTIST 0x82B12068: one lookup in flight at a time.
static s32 _NetConnUpdateAccountInfo(NetConnX360State* pState)
{
    s32 i;
    for (i = 0; i < 4; ++i)
    {
        NetConnX360User* pUser = &pState->aUsers[i];
        if ((pUser->iInfoState == 1) && (pState->bAccountBusy == 0))
        {
            _NetConnRequestAccountInfo(pState, pUser, i);
            break;
        }
        if (pUser->iInfoState == 2)
        {
            NetConnX360FinishUserInfo(pState, pUser, i);
            break;
        }
    }
    return i == 4;
}

// ARTIST 0x82B121C8: identity changes start the asynchronous account lookup.
static void NetConnX360RefreshUsers(NetConnX360State* pState)
{
    s32 i;
    for (i = 0; i < 4; ++i)
    {
        NetConnX360User* pUser = &pState->aUsers[i];
        if (XUserGetSigninState(i) == eXUserSigninState_SignedInToLive)
        {
            XUID xuid;
            char strName[16];
            DirtyAddrT address;
            XUserGetXUID(i, &xuid);
            XUserGetName(i, strName, sizeof(strName));
            if ((pUser->xuid != xuid) || (strcmp(pUser->strName, strName) != 0))
            {
                NetPrintfCode("netconnxenon: user index %d has changed\n", i);
                pUser->xuid = xuid;
                ds_strnzcpy(pUser->strName, strName, 16);
                pUser->iInfoState = 1;
                DirtyAddrFromHostAddr(&address, &pUser->xuid);
                NetPrintfCode("netconnxenon: %s=%s\n", pUser->strName, &address);
            }
        }
        else
        {
            if (pUser->pInfo != 0)
            {
                DirtyMemFree(pUser->pInfo, 'ncon', pState->iMemGroup);
            }
            memset(pUser, 0, sizeof(*pUser));
        }
    }
}

// ARTIST 0x82B122F0; called on the NetConn idle thread with the current tick.
static void NetConnX360RefreshFriends(NetConnX360State* pState, u32 uTick)
{
    DWORD uEvent;
    ULONG_PTR uUser;
    DWORD uCount;
    s32 i;
    if (pState->hFriendEnumerator == 0)
    {
        if (XNotifyGetNext(pState->hNotify, 0x04000002, &uEvent, &uUser))
        {
            pState->aFriendReady[uUser] = 0;
        }
        else if (XNotifyGetNext(pState->hNotify, 0x04000003, &uEvent, &uUser))
        {
            pState->aFriendReady[uUser] = 0;
            pState->aFriendCount[uUser] = 0;
        }
        else if (XNotifyGetNext(pState->hNotify, 0x04000001, &uEvent, &uUser))
        {
            pState->aFriendReady[uUser] = 0;
        }
        else if ((pState->iFriendRefreshPeriod != 0) &&
                 ((s32)(uTick - pState->uFriendRefreshTick) > pState->iFriendRefreshPeriod))
        {
            memset(pState->aFriendReady, 0, sizeof(pState->aFriendReady));
        }
    }

    for (i = 0; i < 4; ++i)
    {
        if ((pState->hFriendEnumerator == 0) && (pState->aFriendReady[i] == 0) &&
            (XUserGetSigninState(i) == eXUserSigninState_SignedInToLive))
        {
            XUSER_SIGNIN_INFO info;
            DWORD uBufferSize;
            s32 iError;
            DWORD uError;
            u8 bGuest = 0;
            if ((XUserGetSigninInfo(i, 1, &info) != 0) || ((info.dwInfoFlags & 2) != 0))
            {
                bGuest = 1;
            }
            if (bGuest)
            {
                pState->aFriendCount[i] = 0;
                pState->aFriendReady[i] = 1;
                continue;
            }
            pState->iFriendEnumeratorUser = i;
            if ((iError = XFriendsCreateEnumerator(i, 0, 100, &uBufferSize, &pState->hFriendEnumerator)) == 0)
            {
                memset(&pState->FriendOverlapped, 0, sizeof(pState->FriendOverlapped));
                uError = XEnumerate(pState->hFriendEnumerator, pState->aFriends[i], sizeof(pState->aFriends[i]), 0, &pState->FriendOverlapped);
                if (uError != ERROR_IO_PENDING)
                {
                    NetPrintfCode("netconnxenon: XEnumerate() of friends failed (err=%s)\n", DirtyErrGetName(uError));
                    CloseHandle(pState->hFriendEnumerator);
                    pState->hFriendEnumerator = 0;
                    ++pState->iFriendVersion;
                    pState->aFriendReady[i] = 1;
                    pState->aFriendCount[i] = 0;
                    pState->uFriendRefreshTick = uTick;
                }
            }
            else
            {
                NetPrintfCode("netconnxenon: XFriendsCreateEnumerator() failed (err=%s)\n", DirtyErrGetName(iError));
                pState->aFriendCount[i] = 0;
                pState->aFriendReady[i] = 1;
                ++pState->iFriendVersion;
                CloseHandle(pState->hFriendEnumerator);
                pState->hFriendEnumerator = 0;
                pState->uFriendRefreshTick = uTick;
            }
            break;
        }
    }

    if ((pState->hFriendEnumerator != 0) && XHasOverlappedIoCompleted(&pState->FriendOverlapped))
    {
        if (XGetOverlappedResult(&pState->FriendOverlapped, &uCount, TRUE) == 0)
        {
            pState->aFriendCount[pState->iFriendEnumeratorUser] = uCount;
        }
        else
        {
            DWORD uError = XGetOverlappedExtendedError(&pState->FriendOverlapped);
            if (uError != 0x80070012u)
            {
                NetPrintfCode("netconnxenon: XGetOverlappedResult() of friends enumeration failed (err=%s)\n", DirtyErrGetName(uError));
            }
            pState->aFriendCount[pState->iFriendEnumeratorUser] = 0;
        }
        pState->aFriendReady[pState->iFriendEnumeratorUser] = 1;
        RtlEnterCriticalSection(&pState->CloseLock);
        if (pState->hDeferredClose == INVALID_HANDLE_VALUE)
        {
            pState->hDeferredClose = pState->hFriendEnumerator;
            pState->hFriendEnumerator = 0;
        }
        RtlLeaveCriticalSection(&pState->CloseLock);
        if (pState->hFriendEnumerator != 0)
        {
            NetPrintfCode("Alex: Warning could not close handle on thread, doing this on UpdateThread.\n");
            CloseHandle(pState->hFriendEnumerator);
            pState->hFriendEnumerator = 0;
        }
        pState->uFriendRefreshTick = uTick;
        ++pState->iFriendVersion;
    }
}

// Expanded in _NetConnUpdate (0x82B12830..0x82B12878): both failures share one return value and the caller has the only store,
// which a function returning the new status gives. The name is ours.
static u32 _NetConnConnectXbl(NetConnX360State* pState)
{
    if ((XNetGetEthernetLinkStatus() & 1) == 0)
    {
        return '-svc';
    }
    if ((pState->bSecure == 1) && (NetConnX360DiscoverServices(pState) < 0))
    {
        return '-svc';
    }
    NetConnX360RefreshUsers(pState);
    pState->bOnline = 1;
    return '+xbl';
}

// ARTIST 0x82B12690; DWARF netconnps3.c:535. This is the callback registered by NetConnStartup and
// also invoked synchronously from owner-thread status queries.
static void _NetConnUpdate(void* pData, u32 uData)
{
    NetConnX360State* pState = (NetConnX360State*)(pData);
    DWORD uEvent;
    ULONG_PTR uParam;
    DWORD uStatus;
    s32 iResult;
    pState->uAddressStatus = XNetGetTitleXnAddr(&pState->LocalAddress);
    if (XNotifyGetNext(pState->hNotify, 0x02000002, &uEvent, &uParam))
    {
        NetPrintfCode("netconnxenon: invite accept event\n");
        ++pState->iInviteCount;
    }
    NetConnX360RefreshFriends(pState, uData);

    switch (pState->iConnectionState)
    {
    case 1:
        pState->uConnStatus = _NetConnUpdateIspStatus(pState, pState->uAddressStatus);
        if ((pState->bSyslink == 1) && (pState->uConnStatus == '+isp') && (pState->bKeyRegistered == 0))
        {
            XNetCreateKey(&pState->LocalKeyId, &pState->LocalKey);
            XNetRegisterKey(&pState->LocalKeyId, &pState->LocalKey);
            pState->bKeyRegistered = 1;
        }
        break;
    case 2:
        if ((pState->uConnStatus & 0xff000000) != 0x2d000000)
        {
            pState->uConnStatus = _NetConnConnectXbl(pState);
        }
        if (pState->uConnStatus == '+xbl')
        {
            if (pState->bSecure != 0)
            {
                s32 iError = XNetConnect(pState->aServices[0].serviceIP);
                if (iError != 0)
                {
                    NetPrintfCode("netconnxenon: error %s trying to connect to security gateway\n", DirtyErrGetName(iError));
                    pState->uConnStatus = '-gat';
                    pState->iConnectionState = 0;
                }
                pState->iConnectionState = 3;   // ARTIST writes 3 after the error branch too
            }
            else
            {
                pState->iConnectionState = 4;
            }
        }
        break;
    case 3:
        uStatus = XNetGetConnectStatus(pState->aServices[0].serviceIP);
        if (uStatus == 2)
        {
            pState->iConnectionState = 4;
            pState->bGatewayConnected = 1;
            NetPrintfCode("netconnxenon: connected to gateway\n");
        }
        else if (uStatus == 3)
        {
            NetPrintfCode("netconnxenon: secureIP connection lost\n");
            pState->uConnStatus = '-svc';
            pState->iConnectionState = 0;
        }
        break;
    case 4:
        iResult = _NetConnUpdateAccountInfo(pState);
        if (iResult > 0) pState->uConnStatus = '+onl';
        if (iResult == 0) break;
        pState->iConnectionState = 0;
        // fall through
    case 0:
        if (pState->bOnline != 0)
        {
            if (XNotifyGetNext(pState->hNotify, 0x02000001, &uEvent, &uParam))
            {
                NetPrintfCode("netconnxenon: connection change->%s\n", DirtyErrGetName(uParam));
                if (uParam != 0x001510f0)
                {
                    if (uParam == 0x80151000) pState->uConnStatus = '-net';
                    else if ((uParam == 0x80151001) || (uParam == 0x80151100) || (uParam == 0x80151101) || (uParam == 0x80151102)) pState->uConnStatus = '-svc';
                    else if ((uParam == 0x80151002) || (uParam == 0x80151007)) pState->uConnStatus = '-upd';
                    else if (uParam == 0x80151003) pState->uConnStatus = '-bsy';
                    else if (uParam == 0x80151004) pState->uConnStatus = '-lst';
                    else if (uParam == 0x80151005) pState->uConnStatus = '-dup';
                    else if (uParam == 0x80151006) pState->uConnStatus = '-inv';
                    else if (uParam == 0x001510f1) pState->uConnStatus = '-lof';
                    else pState->uConnStatus = '-xbl';
                    pState->bOnline = 0;
                }
            }
            if (XNotifyGetNext(pState->hNotify, 10, &uEvent, &uParam))
            {
                NetPrintfCode("netconnxenon: signin change->0x%02x\n", uParam);
                NetConnX360RefreshUsers(pState);
            }
            if (XNotifyGetNext(pState->hNotify, 14, &uEvent, &uParam))
            {
                NetPrintfCode("netconnxenon: profile change->0x%02x\n", uParam);
                NetConnX360RefreshUsers(pState);
            }
            if (_NetConnUpdateAccountInfo(pState) < 0) break;
            if (pState->pQos != 0)
            {
                if ((pState->pQos->axnqosinfo[0].bFlags & 9) != 0)
                {
                    pState->iDownstream = pState->pQos->axnqosinfo[0].dwDnBitsPerSec;
                    pState->iUpstream = pState->pQos->axnqosinfo[0].dwUpBitsPerSec;
                    pState->iRtt = pState->pQos->axnqosinfo[0].wRttMedInMsecs;
                    NetPrintfCode("netconnxenon: Qos update (up=%d, dn=%d, mrtt=%d)\n",
                                  pState->iUpstream / 1024, pState->iDownstream / 1024, pState->iRtt);
                }
                if ((pState->pQos->axnqosinfo[0].bFlags & 1) != 0)
                {
                    XNetQosRelease(pState->pQos);
                    pState->pQos = 0;
                }
            }
            else if (pState->bQosRequested == 1)
            {
                iResult = XNetQosServiceLookup(0, 0, &pState->pQos);
                NetPrintfCode("netconnxenon: XNetQosServiceLookup() result=%d\n", iResult);
                pState->bQosRequested = 0;
            }
        }
        break;
    }
}

// ARTIST 0x82B12B70: the thread that closes friend enumerators. It returns no value (r3 is left as the last call set it),
// which C accepts for a DWORD function.
static DWORD WINAPI NetConnX360CloseWorker(LPVOID pContext)
{
    NetConnX360State* pState = (NetConnX360State*)pContext;
    for (;;)
    {
        HANDLE hClose;
        s32 iStop;
        RtlEnterCriticalSection(&pState->CloseLock);
        hClose = pState->hDeferredClose;
        iStop = pState->iCloseThreadStop;
        RtlLeaveCriticalSection(&pState->CloseLock);
        if (hClose != INVALID_HANDLE_VALUE)
        {
            CloseHandle(hClose);
            RtlEnterCriticalSection(&pState->CloseLock);
            pState->hDeferredClose = INVALID_HANDLE_VALUE;
            RtlLeaveCriticalSection(&pState->CloseLock);
        }
        if (iStop != 0)
        {
            break;
        }
        Sleep(16);
    }
    RtlEnterCriticalSection(&pState->CloseLock);
    pState->iCloseThreadStop = 0;
    RtlLeaveCriticalSection(&pState->CloseLock);
}

s32 NetConnStartup(const char* pParams)
{
    u8 bSyslink = 0;
    u8 bInsecure = 0;
    s32 iMaxKey = 4;
    NetConnX360State* pState = _NetConn_pRef;
    s32 iMemGroup = DirtyMemGroupQuery();
    const char* pMaxKey;
    if (pParams == 0)
    {
        pParams = "";
    }
    if (strstr(pParams, "-syslink") != 0)
    {
        NetPrintfCode("netconnxenon: starting up in syslink mode\n");
        bSyslink = 1;
    }
    if (strstr(pParams, "-coop") != 0)
    {
        bInsecure = 1;
    }
    if (strstr(pParams, "-nosecure") != 0)
    {
        bInsecure = 1;
    }
    pMaxKey = strstr(pParams, "-maxkey=");
    if (pMaxKey != 0)
    {
        iMaxKey = strtol(pMaxKey + 8, 0, 10);
        NetPrintfCode("netconnxenon: setting maxkey=%d\n", iMaxKey);
    }
    if (pState != 0)
    {
        NetPrintfCode("netconnxenon: NetConnStartup() called while module is already active\n");
        return -1;
    }
    pState = (NetConnX360State*)(DirtyMemAlloc(0x13430, 'ncon', iMemGroup));
    if (pState == 0)
    {
        NetPrintfCode("netconnxenon: unable to allocate module state\n");
        return -2;
    }
    memset(pState, 0, 0x13430);
    pState->iMemGroup = iMemGroup;
    pState->bSecure = 1;
    pState->bSyslink = bSyslink;
    if (_NetConnXNetStartup(pState, bInsecure, iMaxKey) < 0)
    {
        NetPrintfCode("netconnxenon: unable to initialize network stack");
        return -3;
    }
    SocketCreate(2);
    if (pState->bSyslink == 0)
    {
        XOnlineStartup(0);
    }
    pState->iConnectionState = 1;
    pState->iServiceCount = 1;
    pState->iConnectionIndex = -1;
    NetConnIdleAdd(_NetConnUpdate, pState);
    pState->hNotify = XNotifyCreateListener(0x6f);
    if (pState->hNotify == 0)
    {
        NetPrintfCode("netconnxenon: unable to create live event listener\n");
        return -4;
    }
    RtlInitializeCriticalSection(&pState->CloseLock);
    pState->hDeferredClose = INVALID_HANDLE_VALUE;
    pState->hCloseThread = CreateThread(0, 0,
        NetConnX360CloseWorker, pState, 0,
        &pState->uCloseThreadId);
    SetThreadPriority(pState->hCloseThread, 2);
    pState->iFriendRefreshPeriod = 1000;
    pState->uFriendRefreshTick = NetTick();
    pState->uOwnerThreadId = GetCurrentThreadId();
    _NetConn_pRef = pState;
    return 0;
}

s32 NetConnShutdown(u32 uShutdownFlags)
{
    s32 iStop;
    if (_NetConn_pRef == 0)
    {
        return -1;
    }
    NetPrintfCode("Alex: Telling thread to shutdown\n");
    RtlEnterCriticalSection(&_NetConn_pRef->CloseLock);
    _NetConn_pRef->iCloseThreadStop = 1;
    RtlLeaveCriticalSection(&_NetConn_pRef->CloseLock);
    do
    {
        NetConnSleep(5);
        RtlEnterCriticalSection(&_NetConn_pRef->CloseLock);
        iStop = _NetConn_pRef->iCloseThreadStop;
        RtlLeaveCriticalSection(&_NetConn_pRef->CloseLock);
    }
    while (iStop != 0);
    _NetConn_pRef->uCloseThreadId = 0;
    _NetConn_pRef->hCloseThread = INVALID_HANDLE_VALUE;
    CloseHandle(_NetConn_pRef->hNotify);
    NetConnIdleDel(_NetConnUpdate, _NetConn_pRef);
    NetConnIdleShutdown();
    if ((uShutdownFlags & 2) == 0)
    {
        NetConnDisconnect();
        XOnlineCleanup();
        XNetCleanup();
        SocketDestroy(0);
    }
    DirtyMemFree(_NetConn_pRef, 'ncon', _NetConn_pRef->iMemGroup);
    _NetConn_pRef = 0;
    return 0;
}

s32 NetConnQuery(const char* pDevice, NetConfigRecT* pList, s32 iSize)
{
    NetConnX360State* pState = _NetConn_pRef;
    s32 i;
    _NetConnUpdate(pState, NetTick());
    if (pDevice != 0)
    {
        for (i = 0; i < 4; ++i) if (strcmp(pDevice, pState->aUsers[i].strName) == 0) return i;
    }
    else if (pList != 0)
    {
        for (i = 0; i < 4; ++i)
            if ((memcmp(pList, &pState->aUsers[i].xuid, 8) == 0) && (pState->aUsers[i].xuid != 0)) return i;
    }
    return -1;
}

s32 NetConnConnect(const NetConfigRecT* pConfig, const char* pOption)
{
    NetConnX360State* pState = _NetConn_pRef;
    u32 iService;
    pState->uConnStatus = 0;
    pState->bQosRequested = 1;
    pState->iUpstream = pState->iRtt - 1;
    pState->iDownstream = pState->iRtt - 1;
    if (pState->bAddressReady == 0) return -1;
    iService = _NetConnGetServiceId(pOption);
    pState->aServices[0].dwServiceID = iService;
    if (iService == 0)
    {
        NetPrintfCode("netconnxenon: invalid serviceID '%s' passed to NetConnConnect()\n", pOption);
        return -2;
    }
    pState->iConnectionState = 2;
    return 1;
}

s32 NetConnDisconnect(void)
{
    NetConnX360State* pState = _NetConn_pRef;
    s32 i;
    if (pState->pQos != 0)
    {
        XNetQosRelease(pState->pQos);
        pState->pQos = 0;
    }
    if (pState->bAccountBusy == 1)
    {
        XCancelOverlapped(&pState->AccountOverlapped);
        pState->bAccountBusy = 0;
    }
    for (i = 0; i < 4; ++i)
    {
        if (pState->aUsers[i].pInfo != 0)
            DirtyMemFree(pState->aUsers[i].pInfo, 'ncon', pState->iMemGroup);
        memset(&pState->aUsers[i], 0, sizeof(pState->aUsers[i]));
    }
    XNetUnregisterKey(&pState->LocalKeyId);
    pState->uConnStatus = 0;
    pState->iConnectionIndex = -1;
    pState->iConnectionState = 1;
    return 0;
}

s32 NetConnControl(s32 iControl, s32 iValue, s32 iValue2, void* pValue, void* pValue2)
{
    NetConnX360State* pState = _NetConn_pRef;
    if (_NetConn_pRef == NULL)
    {
        NetPrintfCode("netconnxenon: warning - calling NetConnControl() while module is not initialized\n");
        return -1;
    }
    if ((iControl == 'frrt') && (pState->iFriendRefreshPeriod != iValue))
    {
        pState->iFriendRefreshPeriod = iValue;
        pState->uFriendRefreshTick = NetTick();
    }
    if (iControl == 'serv')
    {
        if ((u32)(pState->iServiceCount) < 4)
        {
            pState->aServices[pState->iServiceCount++].dwServiceID = iValue;
            return 0;
        }
        NetPrintfCode("netconnxenon: attempt to add service %d exceeds max allowed services\n", iValue);
    }
    if ((iControl == 'titl') || (iControl == 'xlsp'))
    {
        NetConnControl('serv', 0x45410805, 0, 0, 0);
        return 0;
    }
    return SocketControl(0, iControl, iValue, pValue, pValue2);
}

s32 NetConnStatus(s32 iKind, s32 iData, void* pBuffer, s32 iBufSize)
{
    NetConnX360State* pState = _NetConn_pRef;
    u32 i;
    if (iKind == 'open') return pState != 0;
    if (pState == 0)
    {
        NetPrintfCode("netconnxenon: warning - calling NetConnStatus() while module is not initialized\n");
        return -1;
    }
    if (GetCurrentThreadId() == pState->uOwnerThreadId)
    {
        _NetConnUpdate(pState, NetTick());
    }
    if (iKind == 'addr') return SocketGetLocalAddr();
    if (iKind == 'bbnd') return 1;
    if (iKind == 'bpsd') return pState->iDownstream;
    if (iKind == 'bpsu') return pState->iUpstream;
    if ((iKind == 'conn') || (iKind == 'star')) return pState->uConnStatus;
    if (iKind == 'frnd') // frnd, ARTIST 0x82B13364..0x82B1339C
    {
        if (((u32)(iData) <= 3) && (iBufSize >= pState->aFriendCount[iData] * (s32)(sizeof(pState->aFriends[0][0]))))
        {
            memcpy(pBuffer, pState->aFriends[iData], pState->aFriendCount[iData] * sizeof(pState->aFriends[0][0]));
            return pState->aFriendCount[iData];
        }
        return -1;
    }
    if (iKind == 'frnv') return pState->iFriendVersion;
    if (iKind == 'gate') return pState->bGatewayConnected;

    // ARTIST 0x82B133D8..0x82B1348C: the list ends at its zero entry (0x82B13430).
    {
        const u32 aLegacy[] = { 'gtag', 'invt', 'locl', 'serv', 'xnfo', 'xuid', 0 };
        u32 uKind;
        for (i = 0, uKind = (u32)iKind; aLegacy[i] != 0; ++i)
        {
            if ((uKind > aLegacy[i]) && (uKind <= aLegacy[i] + 4))
            {
                NetPrintfCode("netconnxenon: warning ---------------------------------------------\n");
                NetPrintfCode("netconnxenon: warning -- old-style selector+index usage detected!\n");
                NetPrintfCode("netconnxenon: warning -- this usage has been deprecated and will be\n");
                NetPrintfCode("netconnxenon: warning -- removed in a future SDK revision.\n");
                iData = iKind - aLegacy[i];
                iKind = aLegacy[i];
            }
        }
    }
    if (iKind == 'gtag')
    {
        if ((pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->aUsers[iData].strName)))
        {
            memcpy(pBuffer, pState->aUsers[iData].strName, sizeof(pState->aUsers[iData].strName));
            return 1;
        }
        return 0;
    }
    if (iKind == 'host')
    {
        if (pState->bOnline && pState->bSecure)
        {
            return SocketNtohl(pState->aServices[0].serviceIP.s_addr);
        }
        return 0;
    }
    if (iKind == 'invt')
    {
        if (pState->iInviteCount != 0)
        {
            XINVITE_INFO InviteInfo;
            if ((s32)XInviteGetAcceptedInfo(iData, &InviteInfo) == 0)
            {
                if (pBuffer != 0)
                {
                    memcpy(pBuffer, &InviteInfo, iBufSize);
                }
                --pState->iInviteCount;
                return 1;
            }
            return -1;
        }
        return 0;
    }
    if (iKind == 'isfr') // isfr: the original reads pBuffer before validating iData
    {
        XUID xuid = *(XUID*)(pBuffer);
        if ((u32)(iData) <= 3)
        {
            for (i = 0; i < (u32)(pState->aFriendCount[iData]); ++i)
            {
                if ((pState->aFriends[iData][i].xuid == xuid) && ((pState->aFriends[iData][i].dwFriendState & 0xc0000000u) == 0))
                {
                    return 1;
                }
            }
        }
        return 0;
    }
    if (iKind == 'locl')
    {
        const NetConnX360User* pUser = &pState->aUsers[iData];
        if ((pUser->pInfo != 0) && (pUser->iInfoState == 3))
        {
            u16 uLanguage;
            u16 uCountry;
            for (i = 0, uLanguage = 'zz'; i < sizeof(_NetConn_Languages) / sizeof(_NetConn_Languages[0]); ++i)
            {
                if (_NetConn_Languages[i].uId == pUser->pInfo->wLanguageId)
                {
                    uLanguage = _NetConn_Languages[i].uText;
                    break;
                }
            }
            for (i = 0, uCountry = 'ZZ'; i < sizeof(_NetConn_Countries) / sizeof(_NetConn_Countries[0]); ++i)
            {
                if (_NetConn_Countries[i].uId == pUser->pInfo->bCountryId)
                {
                    uCountry = _NetConn_Countries[i].uText;
                    break;
                }
            }
            return ((u16)((NETCONN_CHARTOLOWER((uLanguage >> 8) & 0xff) << 8) + NETCONN_CHARTOLOWER(uLanguage & 0xff)) << 16) +
                    (u16)((NETCONN_CHARTOUPPER((uCountry >> 8) & 0xff) << 8) + NETCONN_CHARTOUPPER(uCountry & 0xff));
        }
        return 'zzZZ';
    }
    if (iKind == 'macx')
    {
        if ((pState->bAddressReady == 1) && (pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->LocalAddress.abEnet)))
        {
            memcpy(pBuffer, pState->LocalAddress.abEnet, sizeof(pState->LocalAddress.abEnet));
            return 1;
        }
        return 0;
    }
    if (iKind == 'mrtt') return pState->iRtt;
    if (iKind == 'onln')
    {
        return ((pState->bOnline == 1) && (pState->iConnectionState == 0)) ? 1 : 0;
    }
    if (iKind == 'plug') return XNetGetEthernetLinkStatus() & 1;
    if (iKind == 'sadr')
    {
        s32 iService;
        for (iService = 0; iService < 4; ++iService)
        {
            if (pState->aServices[iService].serviceIP.s_addr == (u32)(iData))
            {
                return pState->aServices[iService].dwServiceID;
            }
        }
        return 0;
    }
    if (iKind == 'secu') return pState->bSecure;
    if (iKind == 'serv')
    {
        if ((u32)(iData) <= 3)
        {
            if ((pState->bOnline == 0) || (pState->bSecure == 0))
            {
                return -1;
            }
            if (pBuffer != 0)
            {
                memcpy(pBuffer, &pState->aServices[iData], iBufSize);
            }
            return pState->aServices[iData].dwServiceID;
        }
        if (XOnlineGetServiceInfo(iData, (XONLINE_SERVICE_INFO*)(pBuffer)) == 0)
        {
            return iData;
        }
        return -1;
    }
    if (iKind == 'slnk') return pState->bSyslink;
    if ((iKind == 'tsrv') || (iKind == 'xlsp')) return 0x45410805;
    if (iKind == 'type')
    {
        s32 iType = -1;
        if (pState->bAddressReady == 1)
        {
            iType = 4;
            if ((pState->uAddressStatus & 0x10) != 0)
            {
                iType |= 0x10;
            }
        }
        return iType;
    }
    if (iKind == 'xadd')
    {
        if ((pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->LocalAddress)))
        {
            memcpy(pBuffer, &pState->LocalAddress, sizeof(pState->LocalAddress));
            return 0;
        }
        return -1;
    }
    if (iKind == 'xnfo')
    {
        const NetConnX360User* pUser = &pState->aUsers[iData];
        if ((pBuffer != 0) && (pUser->pInfo != 0) && (pUser->iInfoState == 3) && (iBufSize == sizeof(pUser->pInfo)))
        {
            memcpy(pBuffer, &pState->aUsers[iData].pInfo, sizeof(pState->aUsers[iData].pInfo));
            return 0;
        }
        return -1;
    }
    if ((iKind == 'xkey') && (pState->bSyslink == 1))
    {
        if ((pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->LocalKey)))
        {
            memcpy(pBuffer, &pState->LocalKey, sizeof(pState->LocalKey));
            return 0;
        }
        return -1;
    }
    if ((iKind == 'xkid') && (pState->bSyslink == 1))
    {
        if ((pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->LocalKeyId)))
        {
            memcpy(pBuffer, &pState->LocalKeyId, sizeof(pState->LocalKeyId));
            return 0;
        }
        return -1;
    }
    if (iKind == 'xuid')
    {
        if ((pBuffer != 0) && ((u32)(iBufSize) >= sizeof(pState->aUsers[iData].xuid)))
        {
            memcpy(pBuffer, &pState->aUsers[iData].xuid, sizeof(pState->aUsers[iData].xuid));
            return 0;
        }
        return -1;
    }
    return SocketInfo(0, iKind, iData, pBuffer, iBufSize);
}

// ARTIST 0x82B13A48 forwards the duration directly to the XDK Sleep call.
void NetConnSleep(s32 iMilliseconds)
{
    Sleep(iMilliseconds);
}
