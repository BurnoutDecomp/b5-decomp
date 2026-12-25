// Native DirtySDK 5.5.3 telemetry state and ring operations.
// Layout: DecFIGS telemetryapi.c/.h; ARTIST 82B10B88, 82B11160, 82B11238.
// C, as the original (DWARF home core/source/misc/telemetryapi.c); the definitions follow its
// DWARF line order (Create :999 ... PushBack :2081), which fixes the order of the module's
// unpooled literals (TelemetryApiDestroy 0x82B11C68 reaches its warning text 0x20 below its
// anchor) and their split between .data and .bss (TelemetryApiAuthent's two "" at 0x8324E911/12).
// The static helpers carry their DWARF names (_TelemetryApi*).

#include "telemetryapi.h"
#include "dirtylib.h"
#include "dirtymem.h"
#include "lobbytagfield.h"
#include "platform.h"
#include <stddef.h>
#include <string.h>

typedef struct ProtoAriesRefT ProtoAriesRefT;   // DirtySDK is C
struct ProtoAriesRefT;
typedef void (TelemetryApiBeginTransactionCBT)(TelemetryApiRefT*, void*, s32);
typedef struct TelemetryApiFilterRuleT TelemetryApiFilterRuleT;   // DirtySDK is C
struct TelemetryApiFilterRuleT { s32 iEnable; u32 uModuleID; u32 uGroupID; };
typedef struct TelemetryApiCallbackDataT TelemetryApiCallbackDataT;   // DirtySDK is C
struct TelemetryApiCallbackDataT { TelemetryApiCallbackT* pCallback; void* pUserData; };
typedef struct TelemetryApiRefT TelemetryApiRefT;   // DirtySDK is C
struct TelemetryApiRefT
{
    ProtoAriesRefT* pAries;
    s32 iMemGroup;
    char strAuth[128];
    u32 uAddr;
    s32 iPort, bCanConnect, bFullSendPending;
    char strUserLocale[4];
    char strDisabledCountries[1024];
    s32 bCountryDisabled, bUserDisabled, bTransactionBegPending;
    TelemetryApiBeginTransactionCBT* pTransactionBegCB;
    void* pTransactionBegUserData;
    u32 uTickStartTime, uLastServerSendTime;
    char* pServerString;
    u32 uServerStringSize;
    char* pTagString;
    u32 uTagStringSize;
    char cEntryPrepender, cPad1, cPad2, cPad3;
    u32 uNumFilters;
    TelemetryApiFilterRuleT Filters[32];
    TelemetryApiCallbackDataT callbacks[3];
    TelemetryApiBufferTypeE eBufferType;
    u32 uEventBufSize, uEventHead, uEventTail, uEventState, uEventThreshold, uEventTimeout;
    TelemetryApiEventT* Events;
};
typedef char TelemetryCallbacksOffset[(offsetof(TelemetryApiRefT, callbacks) == 0x650) ? 1 : -1];
typedef char TelemetryEventsOffset[(offsetof(TelemetryApiRefT, Events) == 0x684) ? 1 : -1];

char* ds_strnzcpy(char* pDest, const char* pSource, s32 iLength);
ProtoAriesRefT* ProtoAriesCreate(s32 iInputSize);
s32 ProtoAriesUnconnect(ProtoAriesRefT* pAries);
void ProtoAriesDestroy(ProtoAriesRefT* pAries);
u32 NetTick(void);
s32 ds_strnicmp(const char* pA, const char* pB, s32 iCount);
s32 ProtoAriesStatus(ProtoAriesRefT*, s32, void*, s32);
s32 ProtoAriesConnect(ProtoAriesRefT*, const char*, u32, s32);
s32 ProtoAriesSend(ProtoAriesRefT*, s32, s32, const char*, s32);
void ProtoAriesUpdate(ProtoAriesRefT*);
s32 ProtoAriesPeek(ProtoAriesRefT*, s32*, s32*, char**);
s32 ProtoAriesRecv(ProtoAriesRefT*, s32*, s32*, char*, s32);

// The characters a module, a group and the entry prepender may hold (PS3 lines 1662, 1800, 1823; ARTIST tests each range in turn).
#define TELEMETRY_ALPHANUMERIC(_c) ((((_c) >= '0') && ((_c) <= '9')) || (((_c) >= 'A') && ((_c) <= 'Z')) || (((_c) >= 'a') && ((_c) <= 'z')))

#define TELEMETRY_FILTERCHAR(_c) (((_c) == '*') || TELEMETRY_ALPHANUMERIC(_c))

// DWARF telemetryapi.c:230 (inlined at every ARTIST call site).
static void _TelemetryApiTriggerCallback(TelemetryApiRefT* pTelemetryRef, TelemetryApiCBTypeE eType)
{
    if (pTelemetryRef->callbacks[eType].pCallback != NULL)
        pTelemetryRef->callbacks[eType].pCallback(pTelemetryRef, pTelemetryRef->callbacks[eType].pUserData);
}

// ARTIST 82B101F8 (DWARF telemetryapi.c:316): how many events the ring holds.
static u32 _TelemetryApiNumEvents(TelemetryApiRefT* pTelemetryRef)
{
    if (pTelemetryRef == 0)
    {
        return 0;
    }
    if (pTelemetryRef->uEventState & 1)
    {
        return 0;
    }
    if (pTelemetryRef->uEventState & 2)
    {
        return pTelemetryRef->uEventBufSize;
    }
    return ((pTelemetryRef->uEventTail >= pTelemetryRef->uEventHead) ? pTelemetryRef->uEventTail - pTelemetryRef->uEventHead :
        pTelemetryRef->uEventBufSize - pTelemetryRef->uEventHead + pTelemetryRef->uEventTail) + 1;
}

// DWARF telemetryapi.c:363 (pRule, bEnabled, uLoop), expanded in TelemetryApiEvent (ARTIST 0x82B11AB8..0x82B11B10).
static u32 _TelemetryApiFilterEvent(TelemetryApiRefT* pTelemetryRef, u32 uModuleID, u32 uGroupID)
{
    TelemetryApiFilterRuleT* pRule;
    s32 bEnabled = 1;
    u32 uLoop;
    for (uLoop = 0; uLoop < pTelemetryRef->uNumFilters; ++uLoop)
    {
        pRule = &pTelemetryRef->Filters[uLoop];
        if ((pRule->uModuleID == 0x2a2a2a2a || pRule->uModuleID == uModuleID) &&
            (pRule->uGroupID == 0x2a2a2a2a || pRule->uGroupID == uGroupID)) bEnabled = pRule->iEnable;
    }
    return bEnabled == 1;
}

static void _TelemetryApiSendData(TelemetryApiRefT* pTelemetryRef, s32 iKind)
{
    if (ProtoAriesStatus(pTelemetryRef->pAries, 0x73746174, 0, 0) != 3)
    {
        TagFieldSetString(pTelemetryRef->pTagString, pTelemetryRef->uTagStringSize, "AUTH", pTelemetryRef->strAuth);
        ProtoAriesConnect(pTelemetryRef->pAries, 0, pTelemetryRef->uAddr, pTelemetryRef->iPort);
    }
    ProtoAriesSend(pTelemetryRef->pAries, iKind, 0, pTelemetryRef->pTagString, -1);
}

// ARTIST 82B11498 (DWARF telemetryapi.c:435): send up to 21 events in one message.
static void _TelemetryApiTrySendToServer(TelemetryApiRefT* pTelemetryRef)
{
    u32 uLoop, uCurrentTime, uCurrentNumOfMessages, uCharsWritten;
    TelemetryApiEventT TempEvent;
    char* pBufPtr;

    if (pTelemetryRef == 0)
    {
        NetPrintf(("TelemetryApi: error - module reference is NULL\n"));
        return;
    }
    if (strlen(pTelemetryRef->strAuth) == 0)
    {
        return;
    }

    uCurrentTime = NetTick();
    uCurrentNumOfMessages = _TelemetryApiNumEvents(pTelemetryRef);
    if (uCurrentNumOfMessages == 0)
    {
        pTelemetryRef->uLastServerSendTime = uCurrentTime;
        return;
    }
    if ((pTelemetryRef->uAddr == 0) || (pTelemetryRef->iPort == 0))
    {
        return;
    }
    if (!pTelemetryRef->bCanConnect || (pTelemetryRef->pAries == 0))
    {
        NetPrintf(("telemetryapi: TrySendToServer not allowed to connect; try calling TelemetryApiConnect"));
        return;
    }

    pBufPtr = pTelemetryRef->pServerString;
    for (uLoop = 0; uLoop < 21; ++uLoop)
    {
        u32 uServerTimeStart = pTelemetryRef->uTickStartTime / 1000;
        u32 uCurrentLocalTime = NetTick() / 1000;
        s32 iDiffTime;

        if (TelemetryApiPopFront(pTelemetryRef, &TempEvent) == 0)
        {
            break;
        }
        iDiffTime = uCurrentLocalTime - TempEvent.iTimestamp;
        TempEvent.iTimestamp -= uServerTimeStart;

        uCharsWritten = ds_snzprintf(pBufPtr, 38, "%08X/%c/%c%c%c%c/%c%c%c%c/%s",
            TempEvent.iTimestamp,
            pTelemetryRef->cEntryPrepender ? pTelemetryRef->cEntryPrepender : '-',
            (char)(TempEvent.uModuleID >> 24), (char)(TempEvent.uModuleID >> 16), (char)(TempEvent.uModuleID >> 8), (char)TempEvent.uModuleID,
            (char)(TempEvent.uGroupID >> 24), (char)(TempEvent.uGroupID >> 16), (char)(TempEvent.uGroupID >> 8), (char)TempEvent.uGroupID,
            (strlen(TempEvent.strEvent) == 0) ? "-" : TempEvent.strEvent);
        pBufPtr += uCharsWritten;
        *pBufPtr++ = ',';
    }
    *(pBufPtr - 1) = '\0';

    pTelemetryRef->pTagString[0] = '\0';
    TagFieldSetString(pTelemetryRef->pTagString, pTelemetryRef->uTagStringSize, "STR", pTelemetryRef->pServerString);
    _TelemetryApiSendData(pTelemetryRef, '&lgr');
    NetPrintf(("telemetryapi: sending [%u] telemetry entries to the server.\n", uLoop));
    pTelemetryRef->uLastServerSendTime = uCurrentTime;
}

// ARTIST 82B102E8 (DWARF telemetryapi.c:549): read a four-character module or group.
static s32 _TelemetryApiGetFilterTokenFromChars(const char* pChars, u32* pDestToken)
{
    const char* pChar1 = pChars;
    const char* pChar2 = pChars + 1;
    const char* pChar3 = pChars + 2;
    const char* pChar4 = pChars + 3;

    *pDestToken = 0;
    if ((*pChar1 == '\0') || (*pChar2 == '\0') || (*pChar3 == '\0') || (*pChar4 == '\0'))
    {
        return -1;
    }
    if (!TELEMETRY_FILTERCHAR(*pChar1) || !TELEMETRY_FILTERCHAR(*pChar2) || !TELEMETRY_FILTERCHAR(*pChar3) || !TELEMETRY_FILTERCHAR(*pChar4))
    {
        return -2;
    }
    *pDestToken = (*pChar1 << 24) + (*pChar2 << 16) + (*pChar3 << 8) + *pChar4;
    if (((*pChar1 == '*') || (*pChar2 == '*') || (*pChar3 == '*') || (*pChar4 == '*')) && (*pDestToken != '****'))
    {
        return -3;
    }
    return 0;
}

// ARTIST 82B10480 (DWARF telemetryapi.c:610): replace the filter rules by those of a string such as "+MODU/GROU,-MODU/****".
static void _TelemetryApiSetFilter(TelemetryApiRefT* pTelemetryRef, const char* pFilterRule)
{
    TelemetryApiFilterRuleT TempRule;
    const char* pRule = pFilterRule;
    u32 uToken, uDone = 0;
    enum
    {
        TELEMETRY_FILTERPARSE_IDLE = 0,
        TELEMETRY_FILTERPARSE_PLUSMINUS,
        TELEMETRY_FILTERPARSE_MODULEID,
        TELEMETRY_FILTERPARSE_SLASH,
        TELEMETRY_FILTERPARSE_GROUPID,
        TELEMETRY_FILTERPARSE_BUFFERFULL
    } eState = TELEMETRY_FILTERPARSE_IDLE;

    if (pTelemetryRef == 0)
    {
        return;
    }
    if ((pFilterRule == 0) || (strlen(pFilterRule) == 0))
    {
        pTelemetryRef->uNumFilters = 0;
        memset(pTelemetryRef->Filters, 0, sizeof(pTelemetryRef->Filters));
    }

    pTelemetryRef->uNumFilters = 0;
    while ((*pRule != '\0') && !uDone)
    {
        switch (eState)
        {
            case TELEMETRY_FILTERPARSE_IDLE:
                while (*pRule != '\0')
                {
                    if ((*pRule == '+') || (*pRule == '-'))
                    {
                        if (pTelemetryRef->uNumFilters >= 32)
                        {
                            eState = TELEMETRY_FILTERPARSE_BUFFERFULL;
                        }
                        else
                        {
                            memset(&TempRule, 0, sizeof(TempRule));
                            eState = TELEMETRY_FILTERPARSE_PLUSMINUS;
                        }
                        break;
                    }
                    ++pRule;
                }
                break;

            case TELEMETRY_FILTERPARSE_PLUSMINUS:
                TempRule.iEnable = (*pRule == '+') ? 1 : -1;
                while (*pRule != '\0')
                {
                    if (TELEMETRY_FILTERCHAR(*pRule))
                    {
                        eState = TELEMETRY_FILTERPARSE_MODULEID;
                        break;
                    }
                    ++pRule;
                }
                break;

            case TELEMETRY_FILTERPARSE_MODULEID:
                if (_TelemetryApiGetFilterTokenFromChars(pRule, &uToken) == 0)
                {
                    TempRule.uModuleID = uToken;
                    pRule += 4;
                    while (*pRule != '\0')
                    {
                        // Always true, as in the original: any character ends the wait for the slash.
                        if ((*pRule != '/') || (*pRule != '\\'))
                        {
                            eState = TELEMETRY_FILTERPARSE_SLASH;
                            break;
                        }
                        ++pRule;
                    }
                }
                else
                {
                    eState = TELEMETRY_FILTERPARSE_IDLE;
                }
                break;

            case TELEMETRY_FILTERPARSE_SLASH:
                while (*pRule != '\0')
                {
                    if (TELEMETRY_FILTERCHAR(*pRule))
                    {
                        eState = TELEMETRY_FILTERPARSE_GROUPID;
                        break;
                    }
                    ++pRule;
                }
                break;

            case TELEMETRY_FILTERPARSE_GROUPID:
                if (_TelemetryApiGetFilterTokenFromChars(pRule, &uToken) == 0)
                {
                    TempRule.uGroupID = uToken;
                    pRule += 4;
                    memcpy(&pTelemetryRef->Filters[pTelemetryRef->uNumFilters], &TempRule, sizeof(TempRule));
                    pTelemetryRef->uNumFilters += 1;
                    while (*pRule != '\0')
                    {
                        if (*pRule == ',')
                        {
                            ++pRule;
                            eState = TELEMETRY_FILTERPARSE_IDLE;
                            break;
                        }
                        ++pRule;
                    }
                }
                else
                {
                    eState = TELEMETRY_FILTERPARSE_IDLE;
                }
                break;

            case TELEMETRY_FILTERPARSE_BUFFERFULL:
                NetPrintf(("Too many server rules.  Remaining rules dropped: [%s]\n", pRule));
                uDone = 1;
                break;
        }
    }
}

// ARTIST 82B10710 (DWARF telemetryapi.c:783): drop the buffered events the rules disable, and close the gaps.
static void _TelemetryApiEventBufferApplyFilter(TelemetryApiRefT* pTelemetryRef)
{
    TelemetryApiEventT* pEvent;
    u32 uLoop, uEntry, uCopyToSlot, bKeptAnEntry, bKilledAnEntry;

    bKeptAnEntry = 0;
    bKilledAnEntry = 0;
    uCopyToSlot = pTelemetryRef->uEventBufSize;
    uEntry = pTelemetryRef->uEventHead;
    for (uLoop = 0; uLoop < pTelemetryRef->uEventBufSize; ++uLoop)
    {
        pEvent = &pTelemetryRef->Events[uEntry];
        if (!_TelemetryApiFilterEvent(pTelemetryRef, pEvent->uModuleID, pEvent->uGroupID))
        {
            if (uCopyToSlot == pTelemetryRef->uEventBufSize)
            {
                uCopyToSlot = uEntry;
            }
            bKilledAnEntry = 1;
            memset(pEvent, 0, sizeof(*pEvent));
        }
        else
        {
            if (uCopyToSlot != pTelemetryRef->uEventBufSize)
            {
                memcpy(&pTelemetryRef->Events[uCopyToSlot], pEvent, sizeof(*pEvent));
                if (++uCopyToSlot == pTelemetryRef->uEventBufSize)
                {
                    uCopyToSlot = 0;
                }
                memset(pEvent, 0, sizeof(*pEvent));
            }
            bKeptAnEntry = 1;
        }

        if (uEntry == pTelemetryRef->uEventTail)
        {
            break;
        }
        if (++uEntry == pTelemetryRef->uEventBufSize)
        {
            uEntry = 0;
        }
    }

    if (bKilledAnEntry)
    {
        pTelemetryRef->uEventState &= ~2;
        if (uCopyToSlot == 0)
        {
            uCopyToSlot = pTelemetryRef->uEventBufSize;
        }
        pTelemetryRef->uEventTail = uCopyToSlot - 1;
    }
    if (!bKeptAnEntry)
    {
        pTelemetryRef->uEventTail = pTelemetryRef->uEventHead = 0;
        pTelemetryRef->uEventState |= 1;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_SENDCOMPLETE);
    }
}

// ARTIST 82B108B8 (DWARF telemetryapi.c:882): look the user's country up in the list of disabled ones.
static void _TelemetryApiSetCountryDisabledFlag(TelemetryApiRefT* pTelemetryRef)
{
    char* pCountry = pTelemetryRef->strDisabledCountries;
    char strCountry[3];

    if (strlen(pTelemetryRef->strUserLocale) == 0)
    {
        NetPrintf(("telemetryapi: user locale has not been set.\n"));
        pTelemetryRef->bCountryDisabled = 0;
        return;
    }
    while ((pCountry != 0) && (*pCountry != '\0'))
    {
        TagFieldGetString(pCountry, strCountry, sizeof(strCountry), "");
        if (ds_strnicmp(pTelemetryRef->strUserLocale, strCountry, 2) == 0)
        {
            NetPrintf(("telemetryapi: user locale found in list of disabled countries; telemetry is disabled.\n"));
            pTelemetryRef->bCountryDisabled = 1;
            return;
        }
        pCountry += 3;
    }
    NetPrintf(("telemetryapi: user locale is not restricted.\n"));
    pTelemetryRef->bCountryDisabled = 0;
}

// DWARF telemetryapi.c:932.
static s32 _TelemetryApiCanSendTelemetry(TelemetryApiRefT* pTelemetryRef)
{
    if ((pTelemetryRef->uEventState & 4) || pTelemetryRef->bCountryDisabled == 1 || pTelemetryRef->bUserDisabled == 1) return 0;
    return 1;
}

// DWARF telemetryapi.c:961 (iRetVal): takes the next message off the connection.
static s32 _TelemetryApiGetMessage(TelemetryApiRefT* pTelemetryRef, s32* pKind, s32* pCode, char** pData)
{
    s32 iRetVal = -1;
    if (pTelemetryRef->pAries)
    {
        iRetVal = ProtoAriesPeek(pTelemetryRef->pAries, pKind, pCode, pData);
        if (iRetVal >= 0) ProtoAriesRecv(pTelemetryRef->pAries, 0, 0, 0, 0);
    }
    return iRetVal;
}

TelemetryApiRefT* TelemetryApiCreate(u32 uNumEvents, s32 eBufferType)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    u32 uSize;
    TelemetryApiRefT* pTelemetryRef;
    NetPrintfCode("telemetryapi: create %d events buffertype %d\n", uNumEvents, eBufferType);
    if (!uNumEvents) uNumEvents = 64;
    uSize = sizeof(TelemetryApiRefT) + 2048 + sizeof(TelemetryApiEventT) * uNumEvents;
    pTelemetryRef = (TelemetryApiRefT*)(DirtyMemAlloc(uSize, 0x74656c6d, iMemGroup));
    if (pTelemetryRef)
    {
        memset(pTelemetryRef, 0, uSize);
        pTelemetryRef->iMemGroup = iMemGroup;
        pTelemetryRef->uEventBufSize = uNumEvents;
        pTelemetryRef->eBufferType = (TelemetryApiBufferTypeE)eBufferType;
        pTelemetryRef->uTagStringSize = pTelemetryRef->uServerStringSize = 1024;
        pTelemetryRef->pServerString = (char*)(pTelemetryRef + 1);
        pTelemetryRef->pTagString = pTelemetryRef->pServerString + 1024;
        pTelemetryRef->Events = (TelemetryApiEventT*)(pTelemetryRef->pTagString + 1024);
        pTelemetryRef->uEventState = 5;
        pTelemetryRef->uEventTimeout = 15000;
        pTelemetryRef->uEventThreshold = 75 * uNumEvents / 100;
    }
    return pTelemetryRef;
}

void TelemetryApiDestroy(TelemetryApiRefT* pTelemetryRef)
{
    NetPrintfCode("telemetryapi: destroy [0x%08x]\n", pTelemetryRef);
    if (pTelemetryRef->pAries)
    {
        NetPrintfCode("telemetryapi: Warning - Destroy called before Disconnecting.  Calling Disconnect automatically.\n");
        TelemetryApiDisconnect(pTelemetryRef);
    }
    DirtyMemFree(pTelemetryRef, 0x74656c6d, pTelemetryRef->iMemGroup);
}

void TelemetryApiDisconnect(TelemetryApiRefT* pTelemetryRef)
{
    NetPrintfCode("telemetryapi: disconnect [0x%08x]\n", pTelemetryRef);
    pTelemetryRef->uLastServerSendTime = 0;
    TelemetryApiUpdate(pTelemetryRef);
    pTelemetryRef->bCanConnect = 0;
    if (pTelemetryRef->pAries)
    {
        ProtoAriesUnconnect(pTelemetryRef->pAries);
        ProtoAriesDestroy(pTelemetryRef->pAries);
        pTelemetryRef->pAries = 0;
    }
}

s32 TelemetryApiAuthent(TelemetryApiRefT* pTelemetryRef, const char* pAuth)
{
    const char* p;
    const char* pLocaleField;
    char* pComma;
    NetPrintfCode("telemetryapi: AuthEnt [0x%08x] (%s)\n", pTelemetryRef, pAuth);
    pTelemetryRef->uAddr = TagFieldGetAddress(pAuth, 0);
    p = strchr(pAuth, ',');
    if (!p) { NetPrintfCode("telemetryapi: AuthEnt data does not contain port number\n"); return 0x6d697373; }
    ++p;
    pTelemetryRef->iPort = TagFieldGetNumber(p, 0);
    p = strchr(p, ',');
    if (!p) { NetPrintfCode("telemetryapi: AuthEnt data does not contain user locale\n"); return 0x6d697373; }
    pLocaleField = p;
    TagFieldGetString(p + 3, pTelemetryRef->strUserLocale, sizeof(pTelemetryRef->strUserLocale), "");
    pComma = strchr(pTelemetryRef->strUserLocale, ',');
    if (pComma) *pComma = 0;
    _TelemetryApiSetCountryDisabledFlag(pTelemetryRef);
    p = strchr(pLocaleField + 1, ',');
    if (!p) { NetPrintfCode("telemetryapi: AuthEnt data does not contain auth string\n"); return 0x6d697373; }
    TagFieldGetString(p + 1, pTelemetryRef->strAuth, sizeof(pTelemetryRef->strAuth), "");
    pTelemetryRef->uTickStartTime = NetTick();
    return 0;
}

void TelemetryApiUpdate(TelemetryApiRefT* pTelemetryRef)
{
    s32 iKind, iCode;
    char* pData;
    u32 uCurrentTime, uCurrentNumOfMessages;
    if (!pTelemetryRef->bCanConnect || !pTelemetryRef->pAries) return;
    ProtoAriesUpdate(pTelemetryRef->pAries);
    while (_TelemetryApiGetMessage(pTelemetryRef, &iKind, &iCode, &pData) >= 0)
    {
        switch (iKind)
        {
        case 0x266c6772: // &lgr
            if (iCode == 0)
                NetPrintfCode("telemetryapi: TelemetryApi successfully completed send of telemetry data to server.\n");
            else
                NetPrintfCode("telemetryapi: TelemetryApi failed to send data to the telemetry server, result code '%c%c%c%c'\n",
                    (char)(iCode >> 24), (char)(iCode >> 16), (char)(iCode >> 8), (char)iCode);
            if (_TelemetryApiNumEvents(pTelemetryRef) > 0) _TelemetryApiTrySendToServer(pTelemetryRef);
            break;
        case 0x26626567: // &beg
        {
            s32 iTransactionId = TagFieldGetNumber(TagFieldFind(pData, "IDENT"), -1);
            if (pTelemetryRef->bTransactionBegPending && pTelemetryRef->pTransactionBegCB)
            {
                pTelemetryRef->bTransactionBegPending = 0;
                pTelemetryRef->pTransactionBegCB(pTelemetryRef, pTelemetryRef->pTransactionBegUserData, iTransactionId);
            }
            break;
        }
        }
    }
    if (pTelemetryRef->bFullSendPending && _TelemetryApiNumEvents(pTelemetryRef) == 0 && ProtoAriesStatus(pTelemetryRef->pAries, 0x6f627566, 0, 0) == 0) // obuf
    {
        pTelemetryRef->bFullSendPending = 0;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_FULLSENDCOMPLETE);
    }
    if (_TelemetryApiCanSendTelemetry(pTelemetryRef))
    {
        uCurrentTime = NetTick();
        uCurrentNumOfMessages = _TelemetryApiNumEvents(pTelemetryRef);
        if (uCurrentNumOfMessages >= pTelemetryRef->uEventThreshold || uCurrentTime - pTelemetryRef->uLastServerSendTime > pTelemetryRef->uEventTimeout)
            _TelemetryApiTrySendToServer(pTelemetryRef);
    }
}

// The three print functions below have no copy in the linked image; their literals are in ARTIST's data (0x82F7A210..0x82F7A313, between
// TelemetryApiUpdate's and TelemetryApiSetCallback's). Bodies from the PS3 build (0xEC3144, 0xEC352C, 0xEC35E4). DWARF telemetryapi.c:1325.
void TelemetryApiEventPrint(TelemetryApiEventT* pEvent, u32 uEventNum)
{
    if (pEvent == NULL)
        NetPrintfCode("\t[----][    /    ][ts:        ][ %16s ]\n", "<NULL PTR>");
    else if ((pEvent->uGroupID == 0) && (pEvent->uModuleID == 0))
        NetPrintfCode("\t[%04u][    /    ][ts:        ][ %16s ]\n", uEventNum, "<no entry>");
    else if (pEvent->strEvent[0] == 0)
        NetPrintfCode("\t[%04u][%c%c%c%c/%c%c%c%c][ts:%08X][ %16s ]\n", uEventNum,
            (char)(pEvent->uModuleID >> 24), (char)(pEvent->uModuleID >> 16), (char)(pEvent->uModuleID >> 8), (char)pEvent->uModuleID,
            (char)(pEvent->uGroupID >> 24), (char)(pEvent->uGroupID >> 16), (char)(pEvent->uGroupID >> 8), (char)pEvent->uGroupID,
            pEvent->iTimestamp, "<empty string>");
    else
        NetPrintfCode("\t[%04u][%c%c%c%c/%c%c%c%c][ts:%08X][ %16s ]\n", uEventNum,
            (char)(pEvent->uModuleID >> 24), (char)(pEvent->uModuleID >> 16), (char)(pEvent->uModuleID >> 8), (char)pEvent->uModuleID,
            (char)(pEvent->uGroupID >> 24), (char)(pEvent->uGroupID >> 16), (char)(pEvent->uGroupID >> 8), (char)pEvent->uGroupID,
            pEvent->iTimestamp, pEvent->strEvent);
}

// DWARF telemetryapi.c:1369 (uLoop).
void TelemetryApiEventsPrint(TelemetryApiRefT* pTelemetryRef)
{
    u32 uLoop;
    if (pTelemetryRef != NULL)
    {
        for (uLoop = 0; uLoop < pTelemetryRef->uEventBufSize; ++uLoop)
        {
            TelemetryApiEventPrint(&pTelemetryRef->Events[uLoop], uLoop);
        }
    }
}

// DWARF telemetryapi.c:1403 (uLoop, cEnable, pRule).
void TelemetryApiFiltersPrint(TelemetryApiRefT* pTelemetryRef)
{
    u32 uLoop;
    char cEnable;
    const TelemetryApiFilterRuleT* pRule;
    if (pTelemetryRef != NULL)
    {
        for (uLoop = 0; uLoop < pTelemetryRef->uNumFilters; ++uLoop)
        {
            pRule = &pTelemetryRef->Filters[uLoop];
            switch (pRule->iEnable)
            {
            case 1: cEnable = '+'; break;
            case -1: cEnable = '-'; break;
            default: cEnable = '?'; break;
            }
            NetPrintfCode("\t[%02u][ %c %c%c%c%c / %c%c%c%c ]\n", uLoop, cEnable,
                (char)(pRule->uModuleID >> 24), (char)(pRule->uModuleID >> 16), (char)(pRule->uModuleID >> 8), (char)pRule->uModuleID,
                (char)(pRule->uGroupID >> 24), (char)(pRule->uGroupID >> 16), (char)(pRule->uGroupID >> 8), (char)pRule->uGroupID);
        }
    }
}

void TelemetryApiSetCallback(TelemetryApiRefT* pTelemetryRef, s32 iType, TelemetryApiCallbackT* pCallback, void* pUserData)
{
    NetPrintfCode("telemetryapi: setcallback [0x%08x] type=%d callback=[0x%08x]\n", pTelemetryRef, iType, pCallback);
    if (pTelemetryRef != 0)
    {
        if (iType < 3)
        {
            pTelemetryRef->callbacks[iType].pCallback = pCallback;
            pTelemetryRef->callbacks[iType].pUserData = pUserData;
        }
        else
            NetPrintfCode("TelemetryApi: Unhandled telemtry callback type [%d]\n", iType);
    }
}

s32 TelemetryApiConnect(TelemetryApiRefT* pTelemetryRef)
{
    NetPrintfCode("telemetryapi: connect [0x%08x]\n", pTelemetryRef);
    DirtyMemGroupEnter(pTelemetryRef->iMemGroup);
    pTelemetryRef->pAries = ProtoAriesCreate(0x2000);
    DirtyMemGroupLeave();
    if (!pTelemetryRef->pAries) return 0;
    pTelemetryRef->bCanConnect = 1;
    return 1;
}

s32 TelemetryApiStatus(TelemetryApiRefT* pTelemetryRef, s32 iSelect, void* pBuf, s32 iBufSize)
{
    if (!pTelemetryRef) return -1;
    switch (iSelect)
    {
    case 0x6d617865: return pTelemetryRef->uEventBufSize; // maxe
    case 0x6e756d65: return _TelemetryApiNumEvents(pTelemetryRef); // nume
    case 0x66756c6c: return (pTelemetryRef->uEventState & 2) != 0; // full
    case 0x6d707479: return (pTelemetryRef->uEventState & 1) != 0; // mpty
    case 0x68616c74: return (pTelemetryRef->uEventState & 4) != 0; // halt
    case 0x6e666c74: return pTelemetryRef->uNumFilters; // nflt
    case 0x6d666c74: return 32; // mflt
    case 0x65767468: return pTelemetryRef->uEventHead; // evth
    case 0x65767474: return pTelemetryRef->uEventTail; // evtt
    case 0x74696d65: return pTelemetryRef->uEventTimeout; // time
    case 0x6e61626c: return _TelemetryApiCanSendTelemetry(pTelemetryRef); // nabl
    case 0x7373697a: return sizeof(TelemetryApiEventT) * pTelemetryRef->uEventBufSize + 12; // ssiz
    case 0x63747279: return pTelemetryRef->bCountryDisabled == 0; // ctry
    case 0x6c6f636c: // locl
        if (pBuf && pTelemetryRef->strUserLocale[0])
        {
            ds_strnzcpy((char*)pBuf, pTelemetryRef->strUserLocale, iBufSize);
            return 0;
        }
        break;
    }
    return -1;
}

s32 TelemetryApiControl(TelemetryApiRefT* pTelemetryRef, s32 iKind, s32 iValue, void* pValue)
{
    s32 iReturn = 0; // DWARF telemetryapi.c:1620
    if (!pTelemetryRef) return 0;
    NetPrintfCode("telemetryapi: control [0x%08x] %c%c%c%c %d\n", pTelemetryRef,
        (char)(iKind >> 24), (char)(iKind >> 16), (char)(iKind >> 8), (char)iKind, iValue);
    switch (iKind)
    {
    case 0x6364626c: // cdbl
        if (pValue)
        {
            strncpy(pTelemetryRef->strDisabledCountries, (const char*)pValue, sizeof(pTelemetryRef->strDisabledCountries));
            _TelemetryApiSetCountryDisabledFlag(pTelemetryRef);
        }
        break;
    case 0x68616c74: // halt
        if (iValue == 0)
        {
            NetPrintfCode("telemetryapi: telemetry has been un-halted.\n");
            pTelemetryRef->uEventState &= ~4u;
        }
        else
        {
            NetPrintfCode("telemetryapi: telemetry has been halted.\n");
            pTelemetryRef->uEventState |= 4;
        }
        break;
    case 0x6c6f6763: // logc
        if (iValue == 0)
            pTelemetryRef->cEntryPrepender = 0;
        else if ((char)iValue == '+' || (char)iValue == '-' || (char)iValue == '~' || (char)iValue == '=' || TELEMETRY_ALPHANUMERIC((char)iValue))
            pTelemetryRef->cEntryPrepender = (char)iValue;
        else
        {
            NetPrintfCode("Illegal prepend character [%c]\n", (char)iValue);
            iReturn = -1;
        }
        break;
    case 0x74696d65: // time
        if (iValue >= 0) pTelemetryRef->uEventTimeout = iValue;
        break;
    case 0x74687273: // thrs
        if (iValue <= 100 && iValue >= 0) pTelemetryRef->uEventThreshold = pTelemetryRef->uEventBufSize * iValue / 100;
        if (pTelemetryRef->uEventThreshold == 0) pTelemetryRef->uEventThreshold = 1;
        break;
    case 0x756e626c: // unbl
        if (iValue > 0)
        {
            NetPrintfCode("telemetryapi: telemetry user-setting set to enabled.\n");
            pTelemetryRef->bUserDisabled = 0;
        }
        else
        {
            NetPrintfCode("telemetryapi: telemetry user-setting set to disabled; telemetry data is suspended.\n");
            pTelemetryRef->bUserDisabled = 1;
        }
        break;
    }
    return iReturn;
}

void TelemetryApiFilter(TelemetryApiRefT* pTelemetryRef, const char* pRule)
{
    if (pTelemetryRef) { _TelemetryApiSetFilter(pTelemetryRef, pRule); _TelemetryApiEventBufferApplyFilter(pTelemetryRef); }
}

void TelemetryApiEvent(TelemetryApiRefT* pTelemetryRef, u32 uModuleID, u32 uGroupID, const char* pEvent)
{
    NetPrintfCode("telemetryapi: event [0x%08x] %c%c%c%c/%c%c%c%c %s\n", pTelemetryRef,
        (char)(uModuleID >> 24), (char)(uModuleID >> 16), (char)(uModuleID >> 8), (char)uModuleID,
        (char)(uGroupID >> 24), (char)(uGroupID >> 16), (char)(uGroupID >> 8), (char)uGroupID, pEvent);
    if (!pTelemetryRef)
    {
        NetPrintfCode("WARNING: TelemetryApiEvent() - must provide a valid telemetry pointer with the event.  No event logged.\n");
        return;
    }
    // ARTIST 0x82B11938..0x82B11AB4: the eight characters one after the other.
    if (TELEMETRY_ALPHANUMERIC((char)(uModuleID >> 24)) && TELEMETRY_ALPHANUMERIC((char)(uModuleID >> 16)) &&
        TELEMETRY_ALPHANUMERIC((char)(uModuleID >> 8)) && TELEMETRY_ALPHANUMERIC((char)uModuleID) &&
        TELEMETRY_ALPHANUMERIC((char)(uGroupID >> 24)) && TELEMETRY_ALPHANUMERIC((char)(uGroupID >> 16)) &&
        TELEMETRY_ALPHANUMERIC((char)(uGroupID >> 8)) && TELEMETRY_ALPHANUMERIC((char)uGroupID) &&
        _TelemetryApiFilterEvent(pTelemetryRef, uModuleID, uGroupID))
    {
        TelemetryApiEventT NewEvent;
        memset(&NewEvent, 0, sizeof(NewEvent));
        if (pEvent)
        {
            u32 uLoop;
            char cTemp;
            for (uLoop = 0; uLoop < sizeof(NewEvent.strEvent) - 1; ++uLoop)
            {
                cTemp = *pEvent++;
                if (cTemp == 0) break;
                if (!(TELEMETRY_ALPHANUMERIC(cTemp) || cTemp == '.' || cTemp == '/' || cTemp == '+' || cTemp == '-' ||
                      cTemp == '=' || cTemp == '_' || cTemp == '~'))
                    cTemp = '_';
                NewEvent.strEvent[uLoop] = cTemp;
            }
        }
        NewEvent.uModuleID = uModuleID;
        NewEvent.uGroupID = uGroupID;
        NewEvent.iTimestamp = NetTick() / 1000;
        TelemetryApiPushBack(pTelemetryRef, &NewEvent);
    }
}

// ARTIST 82B11088, 82B10250 and 82B11498.
// PopFront/PopBack: DWARF local pPoppedEvent (telemetryapi.c:1872 / :1938); statement order from
// the PS3 -O0 bodies (0xEC4C50 / 0xEC4DC8).
TelemetryApiEventT* TelemetryApiPopFront(TelemetryApiRefT* pTelemetryRef, TelemetryApiEventT* pEvent)
{
    TelemetryApiEventT* pPoppedEvent;
    if (pTelemetryRef == NULL) return NULL;
    if (pTelemetryRef->uEventState & 1) return NULL;
    pTelemetryRef->uEventState &= ~2u;
    pPoppedEvent = &pTelemetryRef->Events[pTelemetryRef->uEventHead];
    if (pEvent != NULL) memcpy(pEvent, pPoppedEvent, sizeof(*pEvent));
    if (pTelemetryRef->uEventTail == pTelemetryRef->uEventHead)   // ARTIST cmplw tail, head (0x82B110DC)
    {
        pTelemetryRef->uEventState |= 1;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_SENDCOMPLETE);
    }
    else
    {
        pTelemetryRef->uEventHead++;
        if (pTelemetryRef->uEventHead == pTelemetryRef->uEventBufSize) pTelemetryRef->uEventHead = 0;
    }
    return pEvent;
}

TelemetryApiEventT* TelemetryApiPopBack(TelemetryApiRefT* pTelemetryRef, TelemetryApiEventT* pEvent)
{
    TelemetryApiEventT* pPoppedEvent;
    if (pTelemetryRef == NULL) return NULL;
    if (pTelemetryRef->uEventState & 1) return NULL;
    pTelemetryRef->uEventState &= ~2u;
    pPoppedEvent = &pTelemetryRef->Events[pTelemetryRef->uEventTail];
    if (pEvent != NULL) memcpy(pEvent, pPoppedEvent, sizeof(*pEvent));
    if (pTelemetryRef->uEventTail == pTelemetryRef->uEventHead)
    {
        pTelemetryRef->uEventState |= 1;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_SENDCOMPLETE);
    }
    else
    {
        if (pTelemetryRef->uEventTail == 0) pTelemetryRef->uEventTail = pTelemetryRef->uEventBufSize;
        pTelemetryRef->uEventTail--;
    }
    return pEvent;
}

// PushFront/PushBack: statement order from the PS3 -O0 bodies (0xEC4FB8 / 0xEC531C): the event
// is copied inside each branch of the empty test, and no local caches the state word.
s32 TelemetryApiPushFront(TelemetryApiRefT* pTelemetryRef, const TelemetryApiEventT* pEvent)
{
    if (pTelemetryRef == NULL || pEvent == NULL) return -1;
    if (pTelemetryRef->uEventState & 2)
    {
        if (pTelemetryRef->eBufferType == TELEMETRY_BUFFERTYPE_FILLANDSTOP) return -2;
        if (pTelemetryRef->uEventTail == 0) pTelemetryRef->uEventTail = pTelemetryRef->uEventBufSize;
        pTelemetryRef->uEventTail--;
    }
    if (pTelemetryRef->uEventState & 1)
    {
        pTelemetryRef->uEventTail = 0;
        pTelemetryRef->uEventHead = 0;
        pTelemetryRef->uEventState &= ~1u;
        memcpy(&pTelemetryRef->Events[pTelemetryRef->uEventHead], pEvent, sizeof(*pEvent));
    }
    else
    {
        if (pTelemetryRef->uEventHead == 0) pTelemetryRef->uEventHead = pTelemetryRef->uEventBufSize;
        pTelemetryRef->uEventHead--;
        memcpy(&pTelemetryRef->Events[pTelemetryRef->uEventHead], pEvent, sizeof(*pEvent));
    }
    pTelemetryRef->bFullSendPending = 1;
    if ((pTelemetryRef->uEventTail + 1) % pTelemetryRef->uEventBufSize == pTelemetryRef->uEventHead)
    {
        pTelemetryRef->uEventState |= 2;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_BUFFERFULL);
    }
    return 0;
}

s32 TelemetryApiPushBack(TelemetryApiRefT* pTelemetryRef, const TelemetryApiEventT* pEvent)
{
    if (pTelemetryRef == NULL || pEvent == NULL) return -1;
    if (pTelemetryRef->uEventState & 2)
    {
        if (pTelemetryRef->eBufferType == TELEMETRY_BUFFERTYPE_FILLANDSTOP) return -2;
        pTelemetryRef->uEventHead++;
        if (pTelemetryRef->uEventHead == pTelemetryRef->uEventBufSize) pTelemetryRef->uEventHead = 0;
    }
    if (pTelemetryRef->uEventState & 1)
    {
        pTelemetryRef->uEventTail = 0;
        pTelemetryRef->uEventHead = 0;
        pTelemetryRef->uEventState &= ~1u;
        memcpy(&pTelemetryRef->Events[pTelemetryRef->uEventTail], pEvent, sizeof(*pEvent));
    }
    else
    {
        pTelemetryRef->uEventTail++;
        if (pTelemetryRef->uEventTail == pTelemetryRef->uEventBufSize) pTelemetryRef->uEventTail = 0;
        memcpy(&pTelemetryRef->Events[pTelemetryRef->uEventTail], pEvent, sizeof(*pEvent));
    }
    pTelemetryRef->bFullSendPending = 1;
    if ((pTelemetryRef->uEventTail + 1) % pTelemetryRef->uEventBufSize == pTelemetryRef->uEventHead)
    {
        pTelemetryRef->uEventState |= 2;
        _TelemetryApiTriggerCallback(pTelemetryRef, TELEMETRY_CBTYPE_BUFFERFULL);
    }
    return 0;
}

// The transaction calls. Nothing in the game calls them and the linker dropped their code, but the original module had them:
// their unpooled texts lie at the end of its data (ARTIST 0x82F7A750..0x82F7A7E2), and the call from TelemetryApiBeginTransaction
// is why _TelemetryApiSendData (0x82B10250) stays a function. Bodies after DWARF telemetryapi.c:2465..2619 and the PS3 build.
s32 TelemetryApiBeginTransaction(TelemetryApiRefT* pTelemetryRef, TelemetryApiBeginTransactionCBT* pCallback, void* pUserData)
{
    if (pTelemetryRef == 0)
    {
        return 'invp';
    }
    if (pTelemetryRef->bTransactionBegPending)
    {
        return 'busy';
    }
    if (strlen(pTelemetryRef->strAuth) == 0)
    {
        NetPrintf(("TelemetryApi: Auth string not set, try calling TelemetryApiAuthent\n"));
        return 'miss';
    }
    if (!pTelemetryRef->bCanConnect || (pTelemetryRef->pAries == 0))
    {
        return 'econ';
    }
    pTelemetryRef->bTransactionBegPending = 1;
    pTelemetryRef->pTransactionBegCB = pCallback;
    pTelemetryRef->pTransactionBegUserData = pUserData;
    pTelemetryRef->pTagString[0] = '\0';
    _TelemetryApiSendData(pTelemetryRef, '&beg');
    return 0;
}

s32 TelemetryApiSendTransactionData(TelemetryApiRefT* pTelemetryRef, s32 iTransactionId, const char* strData, s32 iDataLength)
{
    s32 iSendLength;

    NetPrintf(("TelemetryApi: start TelemetryApiSendTransactionData\n"));
    if (pTelemetryRef == 0)
    {
        return 0;
    }
    if (!pTelemetryRef->bCanConnect || (pTelemetryRef->pAries == 0))
    {
        return 'econ';
    }
    iSendLength = (iDataLength > 7168) ? 7168 : iDataLength;
    if (ProtoAriesSend(pTelemetryRef->pAries, '&dat', iTransactionId, strData, iSendLength) != 0)
    {
        return 0;
    }
    return iSendLength;
}

s32 TelemetryApiCancelTransaction(TelemetryApiRefT* pTelemetryRef, s32 iTransactionId)
{
    if (pTelemetryRef == 0)
    {
        return 'invp';
    }
    if (!pTelemetryRef->bCanConnect || (pTelemetryRef->pAries == 0))
    {
        return 'econ';
    }
    pTelemetryRef->pTagString[0] = '\0';
    TagFieldSetNumber(pTelemetryRef->pTagString, pTelemetryRef->uTagStringSize, "IDENT", iTransactionId);
    TagFieldSetNumber(pTelemetryRef->pTagString, pTelemetryRef->uTagStringSize, "DISCARD", 1);
    ProtoAriesSend(pTelemetryRef->pAries, '&end', 0, pTelemetryRef->pTagString, -1);
    return 0;
}

s32 TelemetryApiEndTransaction(TelemetryApiRefT* pTelemetryRef, s32 iTransactionId)
{
    if (pTelemetryRef == 0)
    {
        return 'invp';
    }
    if (!pTelemetryRef->bCanConnect || (pTelemetryRef->pAries == 0))
    {
        return 'econ';
    }
    pTelemetryRef->pTagString[0] = '\0';
    TagFieldSetNumber(pTelemetryRef->pTagString, pTelemetryRef->uTagStringSize, "IDENT", iTransactionId);
    ProtoAriesSend(pTelemetryRef->pAries, '&end', 0, pTelemetryRef->pTagString, -1);
    return 0;
}
