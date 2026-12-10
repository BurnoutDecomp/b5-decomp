// DirtySDK 5.5.3 lobby login state primitives, ARTIST 82B20B68..82B20C88.

#include "lobbylogin.h"
#include "dirtymem.h"
#include "dirtylib.h"
#include "dirtynet_remap_x360.h"
#include <stddef.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

struct LobbyLoginRefT
{
    LobbyApiRefT* pLobbyApi;
    s32 iMemGroup;
    const LobbyLoginAlertT* pAlertList;
    s32 iConnCbID;
    s32 iIdleCbID;
    LobbyLoginAlertT DynamicAlert;
    LobbyLoginContextE eContextStack[16];
    s32 iContextDepth;
    LobbyLoginStatusE eCurStatus;
    LobbyLoginContextE eAlertContext;
    s32 iRequestID;
    LobbyLoginContextE eCallbackContext;
    LobbyLoginCallbackT* pCallbackProc;
    void* pCallbackData;
    LobbyLoginNameListT Personas;
    LobbyLoginNameListT AutoInfo;
    s32 iDelPersona;
    u32 uLastKind;
    u32 uLastCode;
    char strRespBuf[1024];
    char strUser[20];
    char strPers[16];
    char strRetnBuf[128];
    char strTagfBuf[1024];
    u8 strCheatResp[33];
    char strAutoPassword[20];
    char strDeacEmail[64];
    char strSpam[16];
    u8 bAutoLogin;
    u8 bMultiPers;
    u8 bNucleusMessage;
    u8 bAddNucleusMessage;
    u8 bIncopleteAccount;
    u8 bFailBillingServers;
    u8 bAutoCreate;
};
typedef char LoginSizeCheck[sizeof(LobbyLoginRefT) == 2756 ? 1 : -1];
typedef char LoginDepthCheck[offsetof(LobbyLoginRefT, iContextDepth) == 100 ? 1 : -1];
typedef char LoginFlagCheck[offsetof(LobbyLoginRefT, bAutoCreate) == 2755 ? 1 : -1];

#include "dirtylib.h"

// ARTIST transition table 82146590 and alert code table 82F7DFC8.
static const signed char kLoginTransitions[13][3] = {
    {1,-1,-1}, {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1},
    {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1},
    {-1,-1,-1}, {-1,-1,-1}, {-1,-1,-1}
};
// DWARF lobbylogin.c:139 (LobbyLoginMapT) and :406 (_LobbyLogin_CodeMap[27], printed without extern, not const:
// ARTIST keeps it in .data at 0x82F7DFC8, one anchor with the unit's string literals).
typedef struct LobbyLoginMapT LobbyLoginMapT;   // DirtySDK is C
struct LobbyLoginMapT
{
    u32 uCode;
};
static LobbyLoginMapT _LobbyLogin_CodeMap[27] = {
    {0x6e6f6e65},{0x64626572},{0x66696c74},{0x696d7374},{0x6d697373},{0x6c6f676e},
    {0x6c6f636b},{0x6162616e},{0x61646973},{0x6170656e},{0x72737276},{0x74696d65},
    {0x646f776e},{0x64697363},{0x63646576},{0x64617368},{0x70736574},{0x69707373},
    {0x696b6579},{0x6475706c},{0x6d61696c},{0x706d616c},{0x746f6f79},{0x736d616c},
    {0x6d616e79},{0x70617373},{0x6465656d}
};

#include "lobbytagfield.h"
char* ds_strnzcpy(char*, const char*, s32);
// ARTIST 82B21A08 / DecFIGS _LobbyLoginDoLogin; auth chain recovered separately.
void _LobbyLoginDoLogin(LobbyLoginRefT*, char*, s32);

#include "lobbyname.h"
void _LobbyLoginRequest(LobbyLoginRefT*, s32, char*, s32, LobbyApiCallbackT*);
void _LobbyLoginLathCallback(LobbyApiRefT*, LobbyApiMsgT*, void*);
void _LobbyLoginAuthCallback(LobbyApiRefT*, LobbyApiMsgT*, void*);

#include "netconn.h"
// Native X360-only account metadata helper at ARTIST 82B204B0: the Xenon counterpart of the PS3
// build's _LobbyLoginSetPS3Info (DWARF lobbylogin.c:87), named after DirtySDK's "xenon" platform
// files (netconnxenon, lobbyapixenon).
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B204B0
void _LobbyLoginSetXenonInfo(LobbyLoginRefT*, char*, s32, u32);

// Applies the lobby configuration's XBOX_ADDR_REMAP / XBOX_NAME_REMAP tables.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B20390
void _LobbyLoginRemapConfig(LobbyLoginRefT*);
void _LobbyLoginCreateAccount(LobbyLoginRefT*, s32);
void CheatCalcResponse(const char*, u32, unsigned char*, u32);

void _LobbyLoginAcctCallback(LobbyApiRefT*, LobbyApiMsgT*, void*);

s32 ds_strnicmp(const char*, const char*, u32);
s32 LobbyApiConnect(LobbyApiRefT*, const char*, s32, LobbyApiCallbackT*, void*, u32);

// X360 address/name remap parsers at ARTIST 82B1FD80 and 82B20070.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B1FD80 (NetConnControl 'xmap')
void _LobbyLoginParseAddrRemap(LobbyLoginRefT*, const char*);
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B20070 (NetConnControl 'xnam')
void _LobbyLoginParseNameRemap(LobbyLoginRefT*, const char*);

#include <xtl.h>
#include "platform.h"
s32 NetConnQuery(const char*, NetConfigRecT*, s32);
s32 Utf8EncodeFromUCS2(char*, s32, const u16*);
typedef char LoginNativeProfileSizeCheck[sizeof(GET_USER_INFO_RESPONSE) == 60 ? 1 : -1];
typedef char LoginNativeProfileNameCheck[offsetof(GET_USER_INFO_RESPONSE, wszFirstName) == 2 ? 1 : -1];
typedef char LoginNativeProfileAgeCheck[offsetof(GET_USER_INFO_RESPONSE, bAge) == 59 ? 1 : -1];

u32 SocketHtonl(u32);
typedef char LoginNativeServiceSizeCheck[sizeof(XONLINE_SERVICE_INFO) == 12 ? 1 : -1];

u32 SocketInTextGetAddr(const char* text);
const char* SocketInAddrGetText(u32 address);

// Prototypes: the definitions below follow DWARF's source order (the literal pool follows definition order).
static u32 _LobbyLoginValidateLength(const char* pField, s32 iMin, s32 iMax);
static u32 _LobbyLoginValidateEmail(const char* pField);
static u32 _LobbyLoginValidateEmailDeactivated(LobbyLoginRefT* pLogin, const char* pTagField);
static u32 _LobbyLoginIsFlame(LobbyLoginRefT* pLogin);
static LobbyLoginContextE _LobbyLoginCurContext(LobbyLoginRefT* pLogin);
static void _LobbyLoginParseNameList(LobbyLoginNameListT* pPersList, const char* pFieldName, const char* pData);
static void _LobbyLoginSetAlert(LobbyLoginRefT* pLogin, LobbyLoginContextE eAlertContext);
static void _LobbyLoginSetCallback(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext, LobbyLoginCallbackT* pCallbackProc, void* pCallbackData);
static void _LobbyLoginSetContext(LobbyLoginRefT* pLogin, s32 eContext, u32 bPushContext);
u32 _LobbyLoginGetServiceAddr(LobbyLoginRefT* pLogin, u32 uServiceId);
static u32 _LobbyLoginIsDecimalDigit(char value);
static u16 _LobbyLoginReadPortStart(const char** ppCursor);
static u16 _LobbyLoginReadPortEnd(const char** ppCursor);
static void _LobbyLoginReadPortRange(const char** ppCursor, u16* pPort, u16* pRemapPort);
void _LobbyLoginParseAddrRemap(LobbyLoginRefT* pLogin, const char* pText);
void _LobbyLoginParseNameRemap(LobbyLoginRefT* pLogin, const char* pText);
void _LobbyLoginRemapConfig(LobbyLoginRefT* pLogin);
static void _LobbyLoginSetUCS2Field(char* pBuf, s32 iSize, const char* pName, const WCHAR* pValue);
void _LobbyLoginSetXenonInfo(LobbyLoginRefT* pLogin, char* pBuf, s32 iSize, u32 bAccount);
void _LobbyLoginRequest(LobbyLoginRefT* pLogin, s32 iKind, char* pMsg, s32 iMsgSize, LobbyApiCallbackT* pCallback);
static void _LobbyLoginSaveResponse(LobbyLoginRefT* pLogin, LobbyApiMsgT* pMsg);
static void _LobbyLoginTransitionBack(LobbyLoginRefT* pLogin, s32 eCurContext, s32 eTargetContext);
static unsigned char _LobbyLoginValidateTransition(s32 eCurContext, s32 eNextContext);
void _LobbyLoginDoLogin(LobbyLoginRefT* pLogin, char* pTagfield, s32 iTagSize);
void _LobbyLoginCreateAccount(LobbyLoginRefT* pLogin, s32 eContext);
void _LobbyLoginAcctCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginPersCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
void _LobbyLoginAuthCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
void _LobbyLoginLathCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginLostPasswordCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginPMailCallbak(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginConnCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginIdleCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData);
static void _LobbyLoginInit(LobbyLoginRefT* pLogin);
LobbyLoginRefT* LobbyLoginCreate(LobbyApiRefT* pLobbyApi, const LobbyLoginAlertT* pAlertList);
void LobbyLoginReset(LobbyLoginRefT* pLogin);
void LobbyLoginDestroy(LobbyLoginRefT* pLogin);
void LobbyLoginAutomaticCB(LobbyLoginRefT* pLogin, const LobbyLoginNameListT* pAutoInfo, u8 bEnable, LobbyLoginCallbackT* pCallbackProc, void* pCallbackData);
const char* LobbyLoginParams(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext);
s32 LobbyLoginSubmitCB(LobbyLoginRefT* pLogin, s32 eContext, const char* pPacket, LobbyLoginCallbackT* pCallbackProc, void* pCallbackData);
LobbyLoginStatusE LobbyLoginAbort(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext);
const LobbyLoginAlertT* LobbyLoginAlert(LobbyLoginRefT* pLogin, s32 eContext);
s32 LobbyLoginGetStatus(LobbyLoginRefT* pLogin, s32 eContext);
void LobbyLoginSetContextCB(LobbyLoginRefT* pLogin, s32 eNextContext, LobbyLoginCallbackT* pCallbackProc, void* pCallbackData);
s32 LobbyLoginGetContext(LobbyLoginRefT* pLogin);
const LobbyLoginNameListT* LobbyLoginGetNameList(LobbyLoginRefT* pLogin, LobbyLoginNameListTypeE eType);
void LobbyLoginGetLastResponse(LobbyLoginRefT* pLogin, LobbyApiMsgT* pMsg);
LobbyLoginAlertE LobbyLoginGetAlertEnum(LobbyLoginRefT* pLogin, const LobbyLoginAlertT* pAlert);
void LobbyLoginSetAutoCreate(LobbyLoginRefT* pLogin, u8 bAutoCreate);

static u32 _LobbyLoginValidateLength(const char* pTagField, s32 iLengthMin, s32 iLengthMax)
{
    char strTemp[64];
    u32 bRes = 0;
    if (pTagField)
    {
        s32 iLength;
        TagFieldGetString(pTagField, strTemp, sizeof(strTemp), "");
        iLength = ((s32)(strlen(strTemp)));
        if (iLength >= iLengthMin && iLength <= iLengthMax)
            bRes = 1;
    }
    return bRes;
}

// DWARF lobbylogin.c:283 lists only strTemp (:284), in the per-file dump and, being static, nowhere else; the
// _compile dump has no entry for this unit. FAKEMATCH: `pAt` is not a DWARF local (D20) and no evidence lists it.
// The PS3 body (0xEB2F50) calls strchr once and reuses the result (v5 + 1, then strchr(v6, '.')), so the original
// held the '@' position somewhere the dump does not name. Measured 2026-12-10 (net r48): without the local the only
// single-expression form needs three strchr calls, and _LobbyLoginCreateAccount (ARTIST 0x82B212C0, which inlines
// this) falls from exact to 68.2; with it, exact. Kept as the verified baseline, pending the coordinator's ruling.
static u32 _LobbyLoginValidateEmail(const char* pTagField)
{
    char strTemp[64];
    const char* pAt;
    if (!pTagField)
        return 0;
    TagFieldGetString(pTagField, strTemp, sizeof(strTemp), "");
    if (strTemp[0] == '@')
        return 0;
    pAt = strchr(strTemp, '@');
    return pAt && *++pAt != '.' && strchr(pAt, '.') != 0;
}

// DWARF lobbylogin.c:329; PS3 body: the mail field matches the deactivated account's address.
static u32 _LobbyLoginValidateEmailDeactivated(LobbyLoginRefT* pLogin, const char* pTagField)
{
    if (pTagField && pLogin->strDeacEmail[0])
    {
        char strTemp[64];
        TagFieldGetString(pTagField, strTemp, sizeof(strTemp), "");
        if (ds_strnicmp(strTemp, pLogin->strDeacEmail, 64) == 0)
            return 1;
    }
    return 0;
}

// DWARF lobbylogin.c:381.
// DWARF lobbylogin.c:359; PS3 body: the lobby version string is compared with "FLM/" (the flame build). ARTIST's
// pool holds the literal once, before the SetContext strings, as for a function body emitted at :359; the two
// callers (the request and the auth callback) expand it.
static u32 _LobbyLoginIsFlame(LobbyLoginRefT* pLogin)
{
    char strVers[5];
    LobbyApiStatus(pLogin->pLobbyApi, 0x76657273, strVers, 5);
    return strcmp(strVers, "FLM/") == 0;
}

static LobbyLoginContextE _LobbyLoginCurContext(LobbyLoginRefT* pLogin)
{
    return pLogin->eContextStack[pLogin->iContextDepth];
}

// DWARF lobbylogin.c:403 (local iPersona :404).
static void _LobbyLoginParseNameList(LobbyLoginNameListT* pPersList, const char* pFieldName, const char* pData)
{
    s32 iPersona;
    for (iPersona = 0; iPersona < 4; ++iPersona)
        if (TagFieldGetDelim(TagFieldFind(pData, pFieldName), pPersList->strNames[iPersona], 32, "", iPersona, ',') < 1)
            break;
    pPersList->iNumNames = iPersona;
}

// DWARF lobbylogin.c:438.
static void _LobbyLoginSetAlert(LobbyLoginRefT* pLogin, LobbyLoginContextE eAlertContext)
{
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_ALERT;
    pLogin->eAlertContext = eAlertContext;
    pLogin->bAutoLogin = 0;
}

// DWARF lobbylogin.c:463.
static void _LobbyLoginSetCallback(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext, LobbyLoginCallbackT* pCallbackProc, void* pCallbackData)
{
    if (pLogin->bAutoLogin != 1 || pCallbackProc)
    {
        if (pLogin->eCurStatus != LOBBYLOGIN_STATUS_NETWORK && LobbyLoginGetContext(pLogin) == eContext)
            pLogin->eCallbackContext = LOBBYLOGIN_CONTEXT_INVALID;
        else
        {
            pLogin->eCallbackContext = eContext;
            pLogin->pCallbackProc = pCallbackProc;
            pLogin->pCallbackData = pCallbackData;
        }
    }
}

// DWARF lobbylogin.c:501. ARTIST 0x82B20D20: the PS3 body's shape, a valid context first (<= 12 or PREVIOUS) with
// the unknown-context message last, and the OFFLINE arm walking back through _LobbyLoginTransitionBack.
static void _LobbyLoginSetContext(LobbyLoginRefT* pLogin, s32 eContext, u32 bPushContext)
{
    if (eContext >= LOBBYLOGIN_NUMCONTEXTS && eContext != LOBBYLOGIN_CONTEXT_PREVIOUS)
        NetPrintfCode("lobbylogin: ignoring unknown context");
    else if (eContext == LOBBYLOGIN_CONTEXT_PREVIOUS)
    {
        if (pLogin->iContextDepth <= 0)
            NetPrintfCode("lobbylogin: warning, attempt to go to previous context when there is no previous context.\n");
        else
        {
            NetPrintfCode("_LobbyLoginSetContext back from [%d] to [%d]\n", pLogin->iContextDepth, pLogin->iContextDepth - 1);
            --pLogin->iContextDepth;
        }
    }
    else if (eContext == LOBBYLOGIN_CONTEXT_OFFLINE)
        _LobbyLoginTransitionBack(pLogin, LobbyLoginGetContext(pLogin), LOBBYLOGIN_CONTEXT_OFFLINE);
    else if (pLogin->iContextDepth >= 15)
        NetPrintfCode("lobbylogin: exceeded max context depth");
    else
    {
        if (bPushContext == 1)
            ++pLogin->iContextDepth;
        NetPrintfCode("_LobbyLoginSetContext from [%d] to [%d]\n", pLogin->iContextDepth - 1, eContext);
        pLogin->eContextStack[pLogin->iContextDepth] = ((LobbyLoginContextE)(eContext));
    }
}

// Maps an Xbox LIVE service id to its address ("could not map serviceID" fallback: 'host').
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B1FCE0 (export hole)
u32 _LobbyLoginGetServiceAddr(LobbyLoginRefT* pLogin, u32 uServiceId)
{
    XONLINE_SERVICE_INFO service;
    s32 i;
    for (i = 0; i < 4; ++i)
        if (NetConnStatus(0x73657276, i, &service, sizeof(service)) >= 0 && service.dwServiceID == uServiceId)
            return SocketHtonl(service.serviceIP.s_addr);
    NetPrintfCode("lobbylogin: could not map serviceID 0x%08x - using fallback method\n", uServiceId);
    return ((u32)(NetConnStatus(0x686f7374, 0, 0, 0)));
}

static u32 _LobbyLoginIsDecimalDigit(char value)
{
    const u8 uValue = (u8)value;
    return (uValue >= (u8)'0') && (uValue <= (u8)'9');
}

static u16 _LobbyLoginReadPortStart(const char** ppCursor)
{
    const char* pCursor = *ppCursor;
    u16 uPort = 0;
    for (;;)
    {
        const char cValue = *pCursor++;
        if (!_LobbyLoginIsDecimalDigit(cValue))
        {
            break;
        }
        uPort = (u16)(10 * uPort + ((u8)cValue - (u8)'0'));
    }
    *ppCursor = pCursor;
    return uPort;
}

static u16 _LobbyLoginReadPortEnd(const char** ppCursor)
{
    const char* pCursor = *ppCursor;
    u16 uPort = 0;
    while (_LobbyLoginIsDecimalDigit(*pCursor))
    {
        uPort = (u16)(10 * uPort + ((u8)*pCursor - (u8)'0'));
        ++pCursor;
    }
    *ppCursor = pCursor;
    return uPort;
}

static void _LobbyLoginReadPortRange(const char** ppCursor,
                                     u16* pPort, u16* pRemapPort)
{
    *pPort = _LobbyLoginReadPortStart(ppCursor);
    *pRemapPort = _LobbyLoginReadPortEnd(ppCursor);
}

// X360-only (no DWARF entry). ARTIST 0x82B1FD80 (748 B): a do-while over the rules, so the first rule is parsed
// without a terminator test; the scans test only their delimiters, the port loops carry no bound and the
// digits are read through the CRT's isdigit straight into the entry's fields. The result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B1FD80 (748 B): a do-while over the rules, so the first rule is parsed
// without a terminator test; the scans test only their delimiters, the port loops carry no bound and the
// digits are read through the CRT's isdigit straight into the entry's fields. The result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B1FD80 (748 B): a do-while over the rules, so the first rule is parsed
// without a terminator test; the scans test only their delimiters, the port loops carry no bound and the
// digits are read through the CRT's isdigit straight into the entry's fields. The result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B1FD80 (748 B): a do-while over the rules, so the first rule is parsed
// without a terminator test; the scans test only their delimiters, the port loops carry no bound and the
// digits are read through the CRT's isdigit straight into the entry's fields. The result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B1FD80 (748 B): a do-while over the rules, so the first rule is parsed
// without a terminator test; the scans test only their delimiters, the port loops carry no bound and the
// digits are read through the CRT's isdigit straight into the entry's fields. The result is not returned.
void _LobbyLoginParseAddrRemap(LobbyLoginRefT* pLogin, const char* pText)
{
    SocketAddrMapX360 aMappings[9];
    SocketAddrMapX360* pMapping;
    s32 iMappingCount;
    const char* pRule;
    s32 iIndex;
    NetPrintfCode("lobbylogin: parsing new-style remap table\n");
    memset(aMappings, 0, sizeof(aMappings));

    iMappingCount = 0;
    pMapping = aMappings;
    pRule = pText;
    do
    {
        const char* pDelimiter;
        const char* pPortList;
        const char* pMask;
        const char* pServiceID;
        u32 uAddress = SocketInTextGetAddr(pRule);
        u32 uMask;
        u32 uServiceAddress;
        pDelimiter = pRule;
        while (*pDelimiter != ':' && *pDelimiter != '/')
            ++pDelimiter;
        pMask = pDelimiter + 1;
        if (*pDelimiter == ':')
        {
            pPortList = pMask;
            do
            {
            } while (*pMask++ != '/');
        }
        else
            pPortList = 0;
        uMask = SocketInTextGetAddr(pMask);
        while (*pMask != '/')
            ++pMask;
        pServiceID = pMask + 2;
        uServiceAddress = _LobbyLoginGetServiceAddr(pLogin, (u32)strtol(pServiceID, NULL, 16));
        if (pPortList)
        {
            for (;;)
            {
                pMapping->address = uAddress;
                pMapping->mask = uMask;
                pMapping->remap = uServiceAddress;
                pMapping->port = 0;
                for (;;)
                {
                    char cValue = *pPortList++;
                    if (!isdigit(cValue))
                        break;
                    pMapping->port = (u16)(10 * pMapping->port + cValue - '0');
                }
                pMapping->remapPort = 0;
                while (isdigit(*pPortList))
                {
                    pMapping->remapPort = (u16)(10 * pMapping->remapPort + *pPortList - '0');
                    ++pPortList;
                }
                ++pMapping;
                ++iMappingCount;
                while (*pPortList != ',' && *pPortList != '/')
                    ++pPortList;
                if (*pPortList == '/')
                    break;
                ++pPortList;
            }
        }
        pMapping->address = uAddress;
        pMapping->mask = uMask;
        pMapping->remap = uServiceAddress;
        pMapping->port = 0;
        pMapping->remapPort = 0;
        ++pMapping;
        ++iMappingCount;
        while (*pServiceID != ',' && *pServiceID != 0)
            ++pServiceID;
        if (*pServiceID == 0)
            break;
        pRule = pServiceID + 1;
    } while (iMappingCount < 8);

    for (iIndex = 0; iIndex < iMappingCount; ++iIndex)
    {
        NetPrintfCode("  %d) addr=%s, ", iIndex, SocketInAddrGetText(aMappings[iIndex].address));
        NetPrintfCode("mask=%s, ", SocketInAddrGetText(aMappings[iIndex].mask));
        NetPrintfCode("remap=%s ", SocketInAddrGetText(aMappings[iIndex].remap));
        NetPrintfCode("port=%d,%d\n", aMappings[iIndex].port, aMappings[iIndex].remapPort);
    }
    if (iMappingCount > 0 && NetConnStatus(0x73656375, 0, NULL, 0) != 0)
    {
        NetPrintfCode("lobbylogin: setting remap table\n");
        NetConnControl(0x786d6170, iMappingCount, 0, aMappings, NULL); // xmap
        NetConnControl(0x78646e73, (s32)aMappings[0].address, 0, NULL, NULL); // xdns
    }
}

// X360-only (no DWARF entry). ARTIST 0x82B20070 (800 B), the same parser as the address table's: the match and the
// replacement names are copied up to their delimiters without a length bound, the entry is the 104-byte
// SocketNameMapX360 and the result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B20070 (800 B), the same parser as the address table's: the match and the
// replacement names are copied up to their delimiters without a length bound, the entry is the 104-byte
// SocketNameMapX360 and the result is not returned.
// X360-only (no DWARF entry). ARTIST 0x82B20070 (800 B), the same parser as the address table's: the match and the
// replacement names are copied up to their delimiters without a length bound, the entry is the 104-byte
// SocketNameMapX360 and the result is not returned.
void _LobbyLoginParseNameRemap(LobbyLoginRefT* pLogin, const char* pText)
{
    SocketNameMapX360 aMappings[9];
    SocketNameMapX360* pMapping;
    s32 iMappingCount;
    const char* pRule;
    s32 iIndex;
    NetPrintfCode("lobbylogin: parsing new-style remap table\n");
    memset(aMappings, 0, sizeof(aMappings));

    iMappingCount = 0;
    pMapping = aMappings;
    pRule = pText;
    do
    {
        char strMatch[64];
        char strRemapName[32];
        char* pOut;
        const char* pPortList;
        const char* pRemap;
        u32 uRemapAddress;
        pOut = strMatch;
        while (*pRule != '/')
        {
            if (*pRule == ':')
                break;
            *pOut++ = *pRule++;
        }
        *pOut = 0;
        pRemap = pRule + 1;
        if (*pRule == ':')
        {
            pPortList = pRemap;
            do
            {
            } while (*pRemap++ != '/');
        }
        else
            pPortList = 0;
        if (*pRemap == '$')
        {
            ++pRemap;
            uRemapAddress = _LobbyLoginGetServiceAddr(pLogin, (u32)strtol(pRemap, NULL, 16));
            strRemapName[0] = 0;
        }
        else
        {
            pOut = strRemapName;
            while (*pRemap != ',')
            {
                if (*pRemap == 0)
                    break;
                *pOut++ = *pRemap++;
            }
            uRemapAddress = 0;
            *pOut = 0;
        }
        if (pPortList)
        {
            for (;;)
            {
                ds_strnzcpy(pMapping->match, strMatch, sizeof(pMapping->match));
                ds_strnzcpy(pMapping->remapName, strRemapName, sizeof(pMapping->remapName));
                pMapping->remapAddress = uRemapAddress;
                pMapping->port = 0;
                for (;;)
                {
                    char cValue = *pPortList++;
                    if (!isdigit(cValue))
                        break;
                    pMapping->port = (u16)(10 * pMapping->port + cValue - '0');
                }
                pMapping->remapPort = 0;
                while (isdigit(*pPortList))
                {
                    pMapping->remapPort = (u16)(10 * pMapping->remapPort + *pPortList - '0');
                    ++pPortList;
                }
                ++pMapping;
                ++iMappingCount;
                while (*pPortList != ',' && *pPortList != '/')
                    ++pPortList;
                if (*pPortList == '/')
                    break;
                ++pPortList;
            }
        }
        ds_strnzcpy(pMapping->match, strMatch, sizeof(pMapping->match));
        ds_strnzcpy(pMapping->remapName, strRemapName, sizeof(pMapping->remapName));
        pMapping->remapAddress = uRemapAddress;
        pMapping->port = 0;
        ++iMappingCount;
        pMapping->remapPort = 0;
        ++pMapping;
        while (*pRemap != ',' && *pRemap != 0)
            ++pRemap;
        if (*pRemap == 0)
            break;
        pRule = pRemap + 1;
    } while (iMappingCount < 8);

    for (iIndex = 0; iIndex < iMappingCount; ++iIndex)
    {
        NetPrintfCode("  %d) dnsname=%s, ", iIndex, aMappings[iIndex].match);
        NetPrintfCode("name=%s, ", aMappings[iIndex].remapName);
        NetPrintfCode("addr=%s ", SocketInAddrGetText(aMappings[iIndex].remapAddress));
        NetPrintfCode("port=%d,%d\n", aMappings[iIndex].port, aMappings[iIndex].remapPort);
    }
    if (iMappingCount > 0 && NetConnStatus(0x73656375, 0, NULL, 0) != 0)
    {
        NetPrintfCode("lobbylogin: setting remap table\n");
        NetConnControl(0x786e616d, iMappingCount, 0, aMappings, NULL); // xnam
    }
}

void _LobbyLoginRemapConfig(LobbyLoginRefT* pLogin)
{
    const char* pConfig = ((const char*)(LobbyApiInfo(pLogin->pLobbyApi, 0x636f6e66)));
    char strRemap[512];
    TagFieldGetString(TagFieldFind(pConfig, "XBOX_ADDR_REMAP"), strRemap, sizeof(strRemap), "");
    if (strRemap[0])
        _LobbyLoginParseAddrRemap(pLogin, strRemap);
    TagFieldGetString(TagFieldFind(pConfig, "XBOX_NAME_REMAP"), strRemap, sizeof(strRemap), "");
    if (strRemap[0])
        _LobbyLoginParseNameRemap(pLogin, strRemap);
}

static void _LobbyLoginSetUCS2Field(char* pBuf, s32 iSize, const char* pName, const WCHAR* pValue)
{
    char strValue[256] = "";
    if (pValue)
        Utf8EncodeFromUCS2(strValue, sizeof(strValue), ((const u16*)(pValue)));
    TagFieldSetString(pBuf, iSize, pName, strValue);
}

void _LobbyLoginSetXenonInfo(LobbyLoginRefT* pLogin, char* pBuf, s32 iSize, u32 bAccount)
{
    s32 iUser;
    XUID xuid;
    XNADDR addr;
    char strEncoded[64];
    char strAddress[64];
    char strMid[64];
    GET_USER_INFO_RESPONSE* pInfo;
    s32 iInfoResult;
    if (!pLogin->strUser[0])
        return;
    iUser = NetConnQuery(pLogin->strUser, 0, 0);
    if (iUser < 0)
    {
        NetPrintfCode("lobbylogin: unable to resolve index for user '%s'\n", pLogin->strUser);
        return;
    }
    NetConnStatus(0x78756964, iUser, &xuid, sizeof(xuid));
    TagFieldSetBinary(pBuf, iSize, "XUID", &xuid, sizeof(xuid));
    TagFieldSetBinary(pBuf, iSize, "PUID", &xuid, sizeof(xuid));
    TagFieldSetBinary(pBuf, iSize, "MID", &xuid, sizeof(xuid));
    NetConnStatus(0x78616464, 0, &addr, sizeof(addr));
    strEncoded[0] = 0;
    TagFieldSetBinary7(strEncoded, sizeof(strEncoded), "M", &addr, sizeof(addr));
    TagFieldGetString(TagFieldFind(strEncoded, "M"), strAddress, sizeof(strAddress), "");
    TagFieldGetString(TagFieldFind(pBuf, "MID"), strMid, sizeof(strMid), "");
    strcat(strMid, strAddress);
    TagFieldSetString(pBuf, iSize, "MADDR", strMid);
    iInfoResult = NetConnStatus(0x786e666f, iUser, &pInfo, sizeof(pInfo));
    if (iInfoResult >= 0)
    {
        SYSTEMTIME time;
        char strBorn[16];
        u32 uLocale;
        char strLocale[5];
        GetLocalTime(&time);
        // ARTIST 0x82B20674..0x82B206BC: a February 29th birth date is reported as the 28th, with one
        // ds_snzprintf call per arm (two copies of the format literal in the unit's pool).
        if (time.wMonth != 2 || time.wDay != 29)
            ds_snzprintf(strBorn, sizeof(strBorn), "%4d%02d%02d", time.wYear - pInfo->bAge, time.wMonth, time.wDay);
        else
            ds_snzprintf(strBorn, sizeof(strBorn), "%4d%02d%02d", time.wYear - pInfo->bAge, time.wMonth, 28);
        TagFieldSetString(pBuf, iSize, "BORN", strBorn);
        uLocale = ((u32)(NetConnStatus(0x6c6f636c, iUser, 0, 0)));
        strLocale[0] = (char)(uLocale >> 24);
        strLocale[1] = (char)(uLocale >> 16);
        strLocale[2] = (char)(uLocale >> 8);
        strLocale[3] = (char)uLocale;
        strLocale[4] = 0;
        NetPrintfCode("lobbylogin: locale=%s\n", strLocale);
        TagFieldSetToken(pBuf, iSize, "LOC", uLocale);
    }
    else
        pLogin->bFailBillingServers = 1;
    if (bAccount == 1 && iInfoResult >= 0)
    {
        _LobbyLoginSetUCS2Field(pBuf, iSize, "FIRSTNAME", pInfo->wszFirstName);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "LASTNAME", pInfo->wszLastName);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "STREET1", pInfo->addressInfo.wszStreet1);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "STREET2", pInfo->addressInfo.wszStreet2);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "DISTRICT", pInfo->addressInfo.wszDistrict);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "CITY", pInfo->addressInfo.wszCity);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "STATE", pInfo->addressInfo.wszState);
        _LobbyLoginSetUCS2Field(pBuf, iSize, "ZIP", pInfo->addressInfo.wszPostalCode);
        if (!TagFieldFind(pBuf, "MAIL"))
            _LobbyLoginSetUCS2Field(pBuf, iSize, "MAIL", pInfo->wszEmail);
        if (!TagFieldFind(pBuf, "PASS"))
            TagFieldSetString(pBuf, iSize, "PASS", pLogin->strAutoPassword);
        TagFieldSetNumber(pBuf, iSize, "PARTOPTIN", pInfo->bParterOptIn);
        TagFieldSetNumber(pBuf, iSize, "MSFTOPTIN", pInfo->bMsftOptIn);
    }
}

void _LobbyLoginRequest(LobbyLoginRefT* pLogin, s32 iKind, char* pMsg,
                                   s32 iMsgSize, LobbyApiCallbackT* pCallback)
{
    _LobbyLoginSetXenonInfo(pLogin, pMsg, iMsgSize, iKind == 0x61636374);
    TagFieldSetString(pMsg, iMsgSize, "MAC", NetConnMAC());
    if (iKind == 0x70657273)
    {
        if (!_LobbyLoginIsFlame(pLogin))
            TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "CDEV", ((const char*)(pLogin->strCheatResp)));
    }
    pLogin->iRequestID = LobbyApiRequestCB(pLogin->pLobbyApi, iKind, pMsg, pCallback, pLogin);
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_NETWORK;
}

static void _LobbyLoginSaveResponse(LobbyLoginRefT* pLogin, LobbyApiMsgT* pMsg)
{
    if (pMsg->pData)
        TagFieldDupl(pLogin->strRespBuf, sizeof(pLogin->strRespBuf), pMsg->pData);
    else
        pLogin->strRespBuf[0] = 0;
    pLogin->uLastKind = pMsg->kind;
    pLogin->uLastCode = pMsg->code;
}

// DWARF lobbylogin.c:1343; PS3 body: step back through PREVIOUS until the target context is current.
static void _LobbyLoginTransitionBack(LobbyLoginRefT* pLogin, s32 eCurContext, s32 eTargetContext)
{
    while (eCurContext != eTargetContext)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_PREVIOUS, 1);
        eCurContext = LobbyLoginGetContext(pLogin);
    }
}

// DWARF lobbylogin.c:1368 (locals bValid, eMapContext, iMapping); the table is ARTIST 0x82146590.
static unsigned char _LobbyLoginValidateTransition(s32 eCurContext, s32 eNextContext)
{
    unsigned char bValid = 0;
    s32 eMapContext;
    s32 iMapping;
    for (iMapping = 0; iMapping < 3; ++iMapping)
    {
        eMapContext = kLoginTransitions[eCurContext][iMapping];
        if (eMapContext == eNextContext)
        {
            bValid = 1;
            break;
        }
    }
    return bValid;
}

void _LobbyLoginDoLogin(LobbyLoginRefT* pLogin, char* pTagfield, s32 iTagSize)
{
    char strUser[20], strUser0[20];
    const char *pConf, *pLKey;
    pLKey = TagFieldFind(pTagfield, "LKEY");
    pConf = ((const char*)(LobbyApiInfo(pLogin->pLobbyApi, 0x636f6e66)));
    if (!pLKey && TagFieldFind(pConf, "LKEYLOGIN"))
    {
        pLKey = ((const char*)(LobbyApiInfo(pLogin->pLobbyApi, 0x6c6b6579)));
        if (pLKey)
        {
            TagFieldGetString(TagFieldFind(pTagfield, "NAME"), strUser, sizeof(strUser), "");
            LobbyApiStatus(pLogin->pLobbyApi, 0x61636374, strUser0, sizeof(strUser0));
            if (LobbyNameCmp(strUser, strUser0))
                pLKey = 0;
            else
                TagFieldSetString(pTagfield, iTagSize, "LKEY", pLKey);
        }
    }
    if (!pLKey || (pLogin->uLastKind == 0x6c617468 && pLogin->uLastCode))
    {
        TagFieldSetRaw(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "TOSVER", TagFieldFind(pConf, "TOSVER"));
        _LobbyLoginRequest(pLogin, 0x61757468, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginAuthCallback);
    }
    else
        _LobbyLoginRequest(pLogin, 0x6c617468, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginLathCallback);
}

void _LobbyLoginCreateAccount(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext)
{
    char strMesg[1024];
    s32 bMailLength = 1;
    s32 bMailForm = 1;
    s32 bPassLength = 1;
    strMesg[0] = 0;
    TagFieldMerge(strMesg, sizeof(strMesg), pLogin->strTagfBuf);
    _LobbyLoginSetXenonInfo(pLogin, strMesg, sizeof(strMesg), 1);
    TagFieldSetString(strMesg, sizeof(strMesg), "GTAG", pLogin->strUser);
    if (pLogin->strSpam[0])
        TagFieldSetString(strMesg, sizeof(strMesg), "SPAM", pLogin->strSpam);
    if (TagFieldFind(strMesg, "MAIL"))
    {
        bMailLength = _LobbyLoginValidateLength(TagFieldFind(strMesg, "MAIL"), 7, 64);
        bMailForm = _LobbyLoginValidateEmail(TagFieldFind(strMesg, "MAIL"));
    }
    if (TagFieldFind(strMesg, "PASS"))
        bPassLength = _LobbyLoginValidateLength(TagFieldFind(strMesg, "PASS"), 4, 16);
    if (pLogin->bAutoCreate || (bMailLength && bPassLength && bMailForm))
    {
        pLogin->bAddNucleusMessage = 1;
        _LobbyLoginRequest(pLogin, 0x61636374, strMesg, sizeof(strMesg), _LobbyLoginAcctCallback);
    }
    else
    {
        NetPrintfCode("Alert on : %s", strMesg);
        _LobbyLoginSetAlert(pLogin, eContext);
        if (bMailLength && bMailForm)
        {
            if (!bPassLength)
            {
                pLogin->uLastCode = 0x69707373;
                TagFieldDelete(pLogin->strRespBuf, "MAIL");
                TagFieldSetRaw(pLogin->strRespBuf, sizeof(pLogin->strRespBuf), "MAIL", TagFieldFind(strMesg, "MAIL"));
            }
        }
        else
            pLogin->uLastCode = 0x6d61696c;
    }
}

void _LobbyLoginAcctCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (!pMsg->code)
    {
        _LobbyLoginRequest(pLogin, 0x61757468, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginAuthCallback);
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_LOGIN, 0);
    }
    else if (pMsg->code == 0x70617373)
    {
        if (pLogin->eContextStack[pLogin->iContextDepth] == LOBBYLOGIN_CONTEXT_DUPACCT)
        {
            pLogin->bAutoLogin = 0;
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_ALERT;
            pLogin->eAlertContext = LOBBYLOGIN_CONTEXT_DUPACCT;
        }
        else
        {
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_DUPACCT, 0);
        }
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x706d616c)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_PMAIL, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else
    {
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_ALERT;
        if (pMsg->kind == 0x64697363)
        {
            pLogin->eAlertContext = LOBBYLOGIN_CONTEXT_OFFLINE;
            pLogin->bAutoLogin = 0;
            if (pMsg->code != 0x646f776e && pMsg->code != 0x74696d65)
                pLogin->uLastCode = 0x64697363;
        }
        else
        {
            pLogin->eAlertContext = LOBBYLOGIN_CONTEXT_INVALID;
            pLogin->bAutoLogin = 0;
        }
    }
}

// ARTIST 82B20F98: persona-response state transition.
static void _LobbyLoginPersCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->code == 0)
    {
        if (!pLogin->bAutoCreate && (pLogin->bNucleusMessage == 1 || pLogin->bAddNucleusMessage == 1))
        {
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_NUCLEUS_WELCOME, 0);
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        }
        else
        {
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_DONE, 1);
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        }
    }
    else if (pMsg->code == 0x696b6579)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_INVREGKEY, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_INVALID);
    pLogin->bAutoLogin = 0;
}

// DWARF lobbylogin.c:1686 (locals pLogin, pCheatChal :1695, strPat :1711, strInit :1741). ARTIST 0x82B214F8: the
// success path is laid out first in the literal pool (NAME, PERSONAS, CPAT, ..., GTAG) and the error codes after it
// (M, GEND, AUTOPASS, MAIL, MAIL, SPAM, PASS, SPAM, MAIL); the PS3 body's helpers ParseNameList (:403) and SetAlert
// (:438) are expanded, and the tail shared by the context arms is one SetContext call with status / auto-login stores.
void _LobbyLoginAuthCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->code == 0)
    {
        TagFieldGetString(TagFieldFind(pMsg->pData, "NAME"), pLogin->strUser, sizeof(pLogin->strUser), "");
        _LobbyLoginParseNameList(&pLogin->Personas, "PERSONAS", pMsg->pData);
        _LobbyLoginRemapConfig(pLogin);
        if (!_LobbyLoginIsFlame(pLogin))
        {
            const char* pCheatChal = TagFieldFind(pMsg->pData, "CPAT");
            if (pCheatChal)
            {
                char strPat[256];
                TagFieldGetString(pCheatChal, strPat, sizeof(strPat), "");
                CheatCalcResponse(strPat, ((u32)(-1)), pLogin->strCheatResp, sizeof(pLogin->strCheatResp));
                NetPrintfCode("lobbylogin: cheat detection returned MD5 string [%s]\n", pLogin->strCheatResp);
            }
        }
        pLogin->bNucleusMessage = ((u8)(TagFieldGetNumber(TagFieldFind(pMsg->pData, "NUCLEUSMSG"), 0)));
        if (pLogin->bAddNucleusMessage)
            pLogin->bAddNucleusMessage = (pLogin->bNucleusMessage == 0);
        if (pLogin->Personas.iNumNames > 1 && !pLogin->bMultiPers)
            pLogin->Personas.iNumNames = 1;
        if (!pLogin->Personas.iNumNames)
        {
            NetPrintfCode("lobbylogin: auth response has an empty persona list\n");
            _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_INVALID);
            pMsg->code = 0x64617368;
            pLogin->uLastCode = 0x64617368;
        }
        else if ((pLogin->Personas.iNumNames == 1 && !pLogin->bMultiPers) || pLogin->bAutoLogin == 1)
        {
            char strInit[32];
            TagFieldGetString(TagFieldFind(pLogin->strTagfBuf, "INIT"), strInit, sizeof(strInit), "");
            pLogin->strTagfBuf[0] = 0;
            if (strInit[0])
                TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "INIT", strInit);
            if (pLogin->Personas.iNumNames == 1)
                TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "GTAG", pLogin->Personas.strNames[0]);
            else
                TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "GTAG", pLogin->AutoInfo.strNames[2]);
            _LobbyLoginRequest(pLogin, 0x70657273, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginPersCallback);
        }
        else
        {
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_SELPERS, 0);
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        }
    }
    else if (pMsg->code == 0x746f7361)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_TOS, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x696b6579)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_INVREGKEY, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x73686172)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_SHARE, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x696d7374)
    {
        if (pLogin->bAutoCreate)
        {
            TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "GEND", "M");
            _LobbyLoginCreateAccount(pLogin, LOBBYLOGIN_CONTEXT_CREATE);
        }
        else
        {
            TagFieldGetString(TagFieldFind(pMsg->pData, "AUTOPASS"), pLogin->strAutoPassword, sizeof(pLogin->strAutoPassword), "");
            _LobbyLoginSetXenonInfo(pLogin, pLogin->strRespBuf, sizeof(pLogin->strRespBuf), 1);
            if (TagFieldFind(pMsg->pData, "MAIL") || TagFieldFind(pLogin->strRespBuf, "MAIL"))
            {
                TagFieldGetString(TagFieldFind(pMsg->pData, "SPAM"), pLogin->strSpam, sizeof(pLogin->strSpam), "");
                _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_CREATE, 0);
                pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
                pLogin->bAutoLogin = 0;
            }
            else
            {
                pLogin->bIncopleteAccount = 1;
                TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "PASS", pLogin->strAutoPassword);
                _LobbyLoginCreateAccount(pLogin, LOBBYLOGIN_CONTEXT_CREATE);
            }
        }
    }
    else if (pMsg->code == 0x61646561)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_DEACTIVATED, 0);
        TagFieldGetString(TagFieldFind(pMsg->pData, "SPAM"), pLogin->strSpam, sizeof(pLogin->strSpam), "");
        if (!pLogin->strDeacEmail[0])
            TagFieldGetString(TagFieldFind(pLogin->strRespBuf, "MAIL"), pLogin->strDeacEmail, sizeof(pLogin->strDeacEmail), "");
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x706d616c)
    {
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_PMAIL, 0);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        pLogin->bAutoLogin = 0;
    }
    else if (pMsg->code == 0x6e636c73 && pLogin->bFailBillingServers == 1)
    {
        pLogin->uLastCode = 0x74696d65;
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_INVALID);
    }
    else
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_INVALID);
}

void _LobbyLoginLathCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->code == 0)
        _LobbyLoginPersCallback(pApiRef, pMsg, pUserData);
    else
    {
        NetPrintfCode("lobbylogin: got unexpected response '%c%c%c%c' from 'lath' request\n",
                      pMsg->code >> 24, (pMsg->code >> 16) & 255, (pMsg->code >> 8) & 255, pMsg->code & 255);
        if (TagFieldFind(pLogin->strTagfBuf, "GTAG"))
            _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
    }
}

static void _LobbyLoginLostPasswordCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->code == 0)
    {
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_DUPACCT);
        pLogin->uLastCode = 0x736d616c;
        pLogin->bAutoLogin = 0;
    }
    else
    {
        NetPrintfCode("lobbylogin: got unexpected response '%c%c%c%c' from 'lost' request\n",
                      pMsg->code >> 24, (pMsg->code >> 16) & 255, (pMsg->code >> 8) & 255, pMsg->code & 255);
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_DUPACCT);
    }
}

// DWARF lobbylogin.c:1958 spells the name `_LobbyLoginPMailCallbak` (and so does the PS3 symbol).
static void _LobbyLoginPMailCallbak(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->code == 0)
    {
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_PMAIL);
        pLogin->uLastCode = 0x6170656e;
    }
    else if (pMsg->code == 0x706d616c)
    {
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_PMAIL);
        pLogin->uLastCode = 0x706d616c;
    }
    else
    {
        NetPrintfCode("lobbylogin: got unexpected response '%c%c%c%c' from 'pmal' request\n",
                      pMsg->code >> 24, (pMsg->code >> 16) & 255, (pMsg->code >> 8) & 255, pMsg->code & 255);
        _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_PMAIL);
    }
}

static void _LobbyLoginConnCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    _LobbyLoginSaveResponse(pLogin, pMsg);
    if (pMsg->kind == 0x636f6e6e)
    {
        if (pLogin->bAutoLogin == 1)
        {
            pLogin->strTagfBuf[0] = 0;
            TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "GTAG", pLogin->AutoInfo.strNames[0]);
            ds_strnzcpy(pLogin->strUser, pLogin->AutoInfo.strNames[0], sizeof(pLogin->strUser));
            TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "PASS", pLogin->AutoInfo.strNames[1]);
            _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
        }
        else
        {
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_LOGIN, 1);
            pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
        }
    }
    if (pMsg->kind == 0x64697363)
    {
        pLogin->eAlertContext = LOBBYLOGIN_CONTEXT_OFFLINE;
        pLogin->bAutoLogin = 0;
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_ALERT;
        if (pMsg->code != 0x646f776e && pMsg->code != 0x74696d65)
            pLogin->uLastCode = 0x64697363;
    }
}

static void _LobbyLoginIdleCallback(LobbyApiRefT* pApiRef, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(pUserData));
    LobbyLoginCallbackT* pCallback = pLogin->pCallbackProc;
    const LobbyLoginContextE eContext = pLogin->eCallbackContext;
    LobbyLoginStatusE eStatus;
    if (!pCallback || eContext == LOBBYLOGIN_CONTEXT_INVALID || pLogin->bAutoLogin)
        return;
    eStatus = pLogin->eContextStack[pLogin->iContextDepth] == eContext
        ? pLogin->eCurStatus : LOBBYLOGIN_STATUS_GOTO;
    if (eStatus != LOBBYLOGIN_STATUS_GOTO && eStatus != LOBBYLOGIN_STATUS_ALERT)
        return;
    if (eStatus == LOBBYLOGIN_STATUS_GOTO || pLogin->eAlertContext == LOBBYLOGIN_CONTEXT_INVALID)
    {
        pLogin->pCallbackProc = 0;
        pLogin->eCallbackContext = LOBBYLOGIN_CONTEXT_INVALID;
    }
    pCallback(pLogin, eContext, eStatus, pLogin->pCallbackData);
}

// DWARF lobbylogin.c:2125.
static void _LobbyLoginInit(LobbyLoginRefT* pLogin)
{
    pLogin->eContextStack[0] = LOBBYLOGIN_CONTEXT_OFFLINE;
    pLogin->iContextDepth = 0;
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
    pLogin->bAutoCreate = 1;
}

LobbyLoginRefT* LobbyLoginCreate(LobbyApiRefT* pLobbyApi, const LobbyLoginAlertT* pAlertList)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    LobbyLoginRefT* pLogin = ((LobbyLoginRefT*)(DirtyMemAlloc(sizeof(LobbyLoginRefT), 0x6c6c676e, iMemGroup)));
    if (!pLogin)
        return 0;
    memset(pLogin, 0, sizeof(*pLogin));
    pLogin->iMemGroup = iMemGroup;
    pLogin->pLobbyApi = pLobbyApi;
    pLogin->pAlertList = pAlertList;
    pLogin->eContextStack[0] = LOBBYLOGIN_CONTEXT_OFFLINE;
    pLogin->iContextDepth = 0;
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
    pLogin->bAutoCreate = 1;
    pLogin->iConnCbID = LobbyApiSetCallback(pLobbyApi, 3, _LobbyLoginConnCallback, pLogin);
    pLogin->iIdleCbID = LobbyApiSetCallback(pLobbyApi, 5, _LobbyLoginIdleCallback, pLogin);
    return pLogin;
}

void LobbyLoginReset(LobbyLoginRefT* pLogin)
{
    LobbyApiRefT* pLobbyApi = pLogin->pLobbyApi;
    const LobbyLoginAlertT* pAlertList = pLogin->pAlertList;
    const s32 iMemGroup = pLogin->iMemGroup;
    const s32 iConnCbID = pLogin->iConnCbID;
    const s32 iIdleCbID = pLogin->iIdleCbID;
    memset(pLogin, 0, sizeof(*pLogin));
    pLogin->pLobbyApi = pLobbyApi;
    pLogin->pAlertList = pAlertList;
    pLogin->iMemGroup = iMemGroup;
    pLogin->iConnCbID = iConnCbID;
    pLogin->iIdleCbID = iIdleCbID;
    pLogin->eContextStack[0] = LOBBYLOGIN_CONTEXT_OFFLINE;
    pLogin->iContextDepth = 0;
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
    pLogin->bAutoCreate = 1;
}

void LobbyLoginDestroy(LobbyLoginRefT* pLogin)
{
    LobbyApiClearCallback(pLogin->pLobbyApi, pLogin->iConnCbID);
    LobbyApiClearCallback(pLogin->pLobbyApi, pLogin->iIdleCbID);
    DirtyMemFree(pLogin, 0x6c6c676e, pLogin->iMemGroup);
}

// DWARF lobbylogin.c:2280. No caller links in ARTIST's image (the unit's linker drops it), its literals none.
void LobbyLoginAutomaticCB(LobbyLoginRefT* pLogin, const LobbyLoginNameListT* pAutoInfo, u8 bEnable,
                           LobbyLoginCallbackT* pCallbackProc, void* pCallbackData)
{
    pLogin->bAutoLogin = bEnable;
    if (bEnable)
    {
        if (pAutoInfo)
            memcpy(&pLogin->AutoInfo, pAutoInfo, sizeof(pLogin->AutoInfo));
        pLogin->eCallbackContext = LOBBYLOGIN_CONTEXT_OFFLINE;
        pLogin->pCallbackProc = pCallbackProc;
        pLogin->pCallbackData = pCallbackData;
    }
}

// DWARF lobbylogin.c:2341. Not linked in ARTIST's image; its literals (the params message, DATA, LKEY, PASS, MAIL,
// INCOMPLETE) sit between ConnCallback's GTAG / PASS and SubmitCB's messages in the unit's pool.
const char* LobbyLoginParams(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext)
{
    if (eContext != _LobbyLoginCurContext(pLogin))
    {
        NetPrintfCode("lobbylogin: attempt to get params in context %d, when current context is %d\n", eContext, _LobbyLoginCurContext(pLogin));
        return pLogin->strRetnBuf;
    }
    pLogin->strRetnBuf[0] = 0;
    if (eContext == LOBBYLOGIN_CONTEXT_INVREGKEY)
    {
        TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "DATA", TagFieldFind(pLogin->strRespBuf, "DATA"));
        TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "LKEY", TagFieldFind(pLogin->strRespBuf, "LKEY"));
    }
    if (eContext == LOBBYLOGIN_CONTEXT_CREATE || eContext == LOBBYLOGIN_CONTEXT_DEACTIVATED)
    {
        _LobbyLoginSetXenonInfo(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), 1);
        TagFieldSetString(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "PASS", pLogin->strAutoPassword);
        if (TagFieldFind(pLogin->strRespBuf, "MAIL"))
            TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "MAIL", TagFieldFind(pLogin->strRespBuf, "MAIL"));
        else
            TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "MAIL", TagFieldFind(pLogin->strTagfBuf, "MAIL"));
    }
    if (eContext == LOBBYLOGIN_CONTEXT_NUCLEUS_WELCOME)
    {
        TagFieldSetNumber(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "ADD", pLogin->bAddNucleusMessage);
        TagFieldSetNumber(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "INCOMPLETE", pLogin->bIncopleteAccount);
    }
    if (eContext == LOBBYLOGIN_CONTEXT_DUPACCT)
    {
        TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "PASS", TagFieldFind(pLogin->strTagfBuf, "PASS"));
        TagFieldSetRaw(pLogin->strRetnBuf, sizeof(pLogin->strRetnBuf), "MAIL", TagFieldFind(pLogin->strTagfBuf, "MAIL"));
    }
    return pLogin->strRetnBuf;
}

// DWARF lobbylogin.c:2463 (locals strName, iPort, iErr, uTime :2481; bMailLength, bMailForm :2653). The body follows the
// PS3 function: SetAlert / ValidateEmailDeactivated / SetCallback are DWARF's static helpers, the X360 context checks
// come first (their messages lead the function's literals in ARTIST's pool) and the arms keep their own order.
s32 LobbyLoginSubmitCB(LobbyLoginRefT* pLogin, s32 eContext, const char* pPacket,
                                  LobbyLoginCallbackT* pCallbackProc, void* pCallbackData)
{
    if (eContext != _LobbyLoginCurContext(pLogin))
    {
        NetPrintfCode("lobbylogin: attempt to submit in context %d, when current context is %d\n", eContext, _LobbyLoginCurContext(pLogin));
        return -1;
    }
    if (pLogin->eCurStatus != LOBBYLOGIN_STATUS_IDLE && pLogin->eCurStatus != LOBBYLOGIN_STATUS_ALERT)
    {
        NetPrintfCode("lobbylogin: attempt to submit info when not in idle state. context = %d\n", eContext);
        return -2;
    }
    if (eContext == LOBBYLOGIN_CONTEXT_CONNECT)
    {
        char strName[64];
        s32 iPort;
        s32 iErr;
        u32 uTime;
        TagFieldGetString(TagFieldFind(pPacket, "NAME"), strName, sizeof(strName), "");
        iPort = TagFieldGetNumber(TagFieldFind(pPacket, "PORT"), 0);
        uTime = TagFieldGetNumber(TagFieldFind(pPacket, "TIME"), 120000);
        iErr = LobbyApiConnect(pLogin->pLobbyApi, strName, iPort, 0, 0, uTime);
        if (iErr < 0)
        {
            NetPrintfCode("lobbylogin: LobbyApiConnect() returned %d", iErr);
            return -1;
        }
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_NETWORK;
    }
    if (eContext == LOBBYLOGIN_CONTEXT_LOGIN)
    {
        TagFieldDupl(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
        TagFieldGetString(TagFieldFind(pPacket, "GTAG"), pLogin->strUser, sizeof(pLogin->strUser), "");
        pLogin->bMultiPers = ((u8)(TagFieldGetNumber(TagFieldFind(pLogin->strTagfBuf, "MULTIPERS"), 0)));
        TagFieldDelete(pLogin->strTagfBuf, "MULTIPERS");
        pLogin->strCheatResp[0] = 0;
        _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
    }
    if (eContext == LOBBYLOGIN_CONTEXT_CREATE)
    {
        TagFieldMerge(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
        _LobbyLoginCreateAccount(pLogin, LOBBYLOGIN_CONTEXT_CREATE);
    }
    if (eContext == LOBBYLOGIN_CONTEXT_DEACTIVATED)
    {
        if (_LobbyLoginValidateEmailDeactivated(pLogin, TagFieldFind(pPacket, "MAIL")))
        {
            _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_DEACTIVATED);
            pLogin->uLastCode = 0x6465656d;
        }
        else
        {
            TagFieldMerge(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
            TagFieldSetString(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "SPAM", pLogin->strSpam);
            TagFieldSetNumber(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "TOS", 1);
            TagFieldSetNumber(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "SHARE", 1);
            _LobbyLoginCreateAccount(pLogin, LOBBYLOGIN_CONTEXT_DEACTIVATED);
        }
    }
    if (eContext == LOBBYLOGIN_CONTEXT_TOS)
    {
        TagFieldSetRaw(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "TOS", TagFieldFind(pPacket, "TOS"));
        if (pLogin->uLastCode == 0x746f7361)
        {
            TagFieldSetNumber(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "SHARE", 0);
            _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
        }
        else
            _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_SHARE, 0);
    }
    if (eContext == LOBBYLOGIN_CONTEXT_SHARE)
    {
        TagFieldSetRaw(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "SPAM", TagFieldFind(pPacket, "SPAM"));
        TagFieldSetNumber(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "SHARE", 1);
        _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
    }
    if (eContext == LOBBYLOGIN_CONTEXT_INVREGKEY)
    {
        if (pLogin->uLastKind == 0x61757468)
        {
            TagFieldSetRaw(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "REGKEY", TagFieldFind(pPacket, "REGKEY"));
            _LobbyLoginDoLogin(pLogin, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf));
        }
        else if (pLogin->uLastKind == 0x70657273)
        {
            TagFieldSetRaw(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), "ENTL_MASK", TagFieldFind(pPacket, "ENTL_MASK"));
            _LobbyLoginRequest(pLogin, 0x70657273, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginPersCallback);
        }
        else
        {
            // ARTIST 0x82B2212C..0x82B22138 narrows each byte of the command with extsb, so the %c arguments are chars.
            NetPrintfCode("lobbylogin: error - submitting in INVREGKEY context after '%c%c%c%c' command\n",
                          (char)(pLogin->uLastKind >> 24), (char)(pLogin->uLastKind >> 16), (char)(pLogin->uLastKind >> 8), (char)pLogin->uLastKind);
        }
    }
    if (eContext == LOBBYLOGIN_CONTEXT_SELPERS)
    {
        TagFieldDupl(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
        _LobbyLoginRequest(pLogin, 0x70657273, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginPersCallback);
    }
    if (eContext == LOBBYLOGIN_CONTEXT_DUPACCT)
    {
        if (_LobbyLoginValidateEmailDeactivated(pLogin, TagFieldFind(pPacket, "MAIL")))
        {
            _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_DUPACCT);
            pLogin->uLastCode = 0x6465656d;
        }
        else
        {
            TagFieldMerge(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
            if (TagFieldFind(pPacket, "LOST"))
                _LobbyLoginRequest(pLogin, 0x6c6f7374, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginLostPasswordCallback);
            else
                _LobbyLoginCreateAccount(pLogin, LOBBYLOGIN_CONTEXT_DUPACCT);
        }
    }
    if (eContext == LOBBYLOGIN_CONTEXT_NUCLEUS_WELCOME)
        _LobbyLoginSetContext(pLogin, LOBBYLOGIN_CONTEXT_DONE, 0);
    if (eContext == LOBBYLOGIN_CONTEXT_PMAIL)
    {
        s32 bMailLength = 1;
        s32 bMailForm = 1;
        TagFieldMerge(pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), pPacket);
        bMailLength = _LobbyLoginValidateLength(TagFieldFind(pLogin->strTagfBuf, "PMAIL"), 7, 64);
        bMailForm = _LobbyLoginValidateEmail(TagFieldFind(pLogin->strTagfBuf, "PMAIL"));
        if (bMailLength && bMailForm)
            _LobbyLoginRequest(pLogin, 0x61636374, pLogin->strTagfBuf, sizeof(pLogin->strTagfBuf), _LobbyLoginPMailCallbak);
        else
        {
            _LobbyLoginSetAlert(pLogin, LOBBYLOGIN_CONTEXT_PMAIL);
            pLogin->uLastCode = 0x706d616c;
        }
    }
    _LobbyLoginSetCallback(pLogin, eContext, pCallbackProc, pCallbackData);
    return 0;
}

// DWARF lobbylogin.c:2693. Not linked in ARTIST's image; its message sits after SubmitCB's literals.
LobbyLoginStatusE LobbyLoginAbort(LobbyLoginRefT* pLogin, LobbyLoginContextE eContext)
{
    if (eContext != _LobbyLoginCurContext(pLogin))
    {
        NetPrintfCode("lobbylogin: attempt to get abort in context %d, when current context is %d\n", eContext, _LobbyLoginCurContext(pLogin));
        return (LobbyLoginStatusE)eContext;
    }
    if (LobbyLoginGetStatus(pLogin, eContext) == LOBBYLOGIN_STATUS_NETWORK)
    {
        if (LobbyLoginGetContext(pLogin) == LOBBYLOGIN_CONTEXT_CONNECT)
            LobbyApiDisconnect(pLogin->pLobbyApi, 0);
        else
            LobbyApiCancelCB(pLogin->pLobbyApi, pLogin->iRequestID);
        pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
    }
    return pLogin->eCurStatus;
}

// DWARF lobbylogin.c:2739 (locals uEntry, eCurrentContext); the PS3 body walks the code map with the code
// compare first and the bound second.
const LobbyLoginAlertT* LobbyLoginAlert(LobbyLoginRefT* pLogin, s32 eContext)
{
    u32 uEntry;
    s32 eCurrentContext;
    eCurrentContext = _LobbyLoginCurContext(pLogin);
    if (eContext != eCurrentContext)
    {
        NetPrintfCode("lobbylogin: attempt to get alert in context %d, when current context is %d\n", eContext, _LobbyLoginCurContext(pLogin));
        return 0;
    }
    for (uEntry = 0; pLogin->uLastCode != _LobbyLogin_CodeMap[uEntry].uCode && uEntry < 27; ++uEntry)
        ;
    pLogin->eCurStatus = LOBBYLOGIN_STATUS_IDLE;
    if (pLogin->eAlertContext != LOBBYLOGIN_CONTEXT_INVALID)
    {
        _LobbyLoginSetContext(pLogin, pLogin->eAlertContext, 1);
        pLogin->eAlertContext = LOBBYLOGIN_CONTEXT_INVALID;
    }
    if (uEntry >= 27)
        uEntry = 0;
    if (pLogin->uLastCode == 0x646f776e)
    {
        pLogin->DynamicAlert = pLogin->pAlertList[uEntry];
        pLogin->DynamicAlert.uFlags = -1;
        pLogin->DynamicAlert.pBody = pLogin->strRespBuf;
        return &pLogin->DynamicAlert;
    }
    return &pLogin->pAlertList[uEntry];
}

s32 LobbyLoginGetStatus(LobbyLoginRefT* pLogin, s32 eContext)
{
    return pLogin->eContextStack[pLogin->iContextDepth] == eContext ? pLogin->eCurStatus : LOBBYLOGIN_STATUS_GOTO;
}

// DWARF lobbylogin.c:2840 (locals bValid, eCurContext); PS3 body: bValid starts TRUE, the table is
// consulted only for a next context other than PREVIOUS.
void LobbyLoginSetContextCB(LobbyLoginRefT* pLogin, s32 eNextContext,
                                        LobbyLoginCallbackT* pCallbackProc, void* pCallbackData)
{
    unsigned char bValid;
    s32 eCurContext;
    bValid = 1;
    eCurContext = pLogin->eContextStack[pLogin->iContextDepth];
    if (eNextContext != LOBBYLOGIN_CONTEXT_PREVIOUS)
        bValid = _LobbyLoginValidateTransition(eCurContext, eNextContext);
    if (bValid == 1)
    {
        if (eNextContext != LOBBYLOGIN_CONTEXT_PREVIOUS &&
            (eCurContext == LOBBYLOGIN_CONTEXT_TOS || eCurContext == LOBBYLOGIN_CONTEXT_DUPACCT))
            _LobbyLoginSetContext(pLogin, eNextContext, 0);
        else
            _LobbyLoginSetContext(pLogin, eNextContext, 1);
    }
    else
        NetPrintfCode("lobbylogin: invalid attempt to set context %d in context %d\n", eNextContext, eCurContext);
}

s32 LobbyLoginGetContext(LobbyLoginRefT* pLogin)
{
    return pLogin->eContextStack[pLogin->iContextDepth];
}

// DWARF lobbylogin.c:2911 (local pPersList :2912).
const LobbyLoginNameListT* LobbyLoginGetNameList(LobbyLoginRefT* pLogin, LobbyLoginNameListTypeE eType)
{
    const LobbyLoginNameListT* pPersList = 0;
    if (eType == LOBBYLOGIN_LISTTYPE_PERSONA)
        pPersList = &pLogin->Personas;
    return pPersList;
}

// DWARF lobbylogin.c:2944.
void LobbyLoginGetLastResponse(LobbyLoginRefT* pLogin, LobbyApiMsgT* pMsg)
{
    pMsg->id = 0;
    pMsg->type = 0;
    pMsg->kind = 0;
    pMsg->code = 0;
    pMsg->pData = 0;
    pMsg->pMisc = 0;
    pMsg->kind = pLogin->uLastKind;
    pMsg->code = pLogin->uLastCode;
    pMsg->pData = pLogin->strRespBuf;
}

LobbyLoginAlertE LobbyLoginGetAlertEnum(LobbyLoginRefT* pLogin, const LobbyLoginAlertT* pAlert)
{
    return pAlert->uFlags == -1 ? LOBBYLOGIN_ALERT_SERVERDOWN :
        ((LobbyLoginAlertE)(pAlert - pLogin->pAlertList));
}

// DWARF lobbylogin.c:3000.
void LobbyLoginSetAutoCreate(LobbyLoginRefT* pLogin, u8 bAutoCreate)
{
    pLogin->bAutoCreate = bAutoCreate;
}
