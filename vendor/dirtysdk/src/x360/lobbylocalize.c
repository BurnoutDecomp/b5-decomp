#include "lobbylocalize_internal.h"
#include "dirtymem.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include "platform.h"

// ARTIST 0x82F836F8, 16 native LangMapT records, stride 52.
static LangMapT _LangMap[] = {
    {0x656e,'.',',',_DF_MDY,'/',':',0,0,"AM","PM",0,0,0,0},
    {0x6465,',','.',_DF_DMY,'.',':',1,0,"","",0,0,0,0},
    {0x6672,',',' ',_DF_DMY,'-',':',1,0,"","",1,0,1,1},
    {0x6669,',',' ',_DF_DMY,'-','.',1,0,"","",0,0,0,0},
    {0x6461,',',' ',_DF_DMY,'-','.',1,0,"","",0,0,0,0},
    {0x7376,',',' ',_DF_YMD,'-',':',1,0,"","",0,0,0,0},
    {0x6e6f,'.','.',_DF_MDY,'.',':',1,0,"","",0,0,0,0},
    {0x6573,',','.',_DF_DMY,'/',':',1,0,"","",0,0,0,0},
    {0x6974,',','.',_DF_DMY,'/',':',1,0,"","",0,0,0,0},
    {0x7074,',','.',_DF_DMY,'/',':',1,0,"","",0,0,0,0},
    {0x6875,',','.',_DF_DMY,'-',':',1,0,"","",0,0,0,0},
    {0x7275,',','.',_DF_DMY,'-',':',1,0,"","",0,0,0,0},
    {0x6373,',','.',_DF_DMY,'-',':',1,0,"","",0,0,0,0},
    {0x706c,',','.',_DF_DMY,'-',':',1,0,"","",0,0,0,0},
    {0x6e6c,',','.',_DF_DMY,'-',':',1,0,"","",0,0,0,0},
    {0x7a7a,'.',',',_DF_MDY,'/',':',1,0,"AM","PM",0,0,0,0}
};
typedef struct CurrMapT { s32 iCountry; u16 uCurr; } CurrMapT;
// ARTIST 0x82F83A38, native 8-byte records and ZZ fallback.
static CurrMapT _CurrMap[] = {
    {0x5553,0x0024}, {0x4742,0x00a3}, {0x4341,0x0024},
    {0x4b52,0x20a9}, {0x434e,0x570e}, {0x4d58,0x20b1}, {0x5a5a,0x0024}
};

// 0x82B302C8
s32 Utf8EncodeFromUCS2CodePt(char* pOutPtr, u16 uCodePt);

// ARTIST 0x82B34C50; DWARF lobbylocalize.c:172.
static u16 _LobbyLocalizePickCurrency(s32 iCountry, s32* pRc)
{
    s32 i;
    *pRc = 0;
    if ((iCountry == 'FR') || (iCountry == 'DE') || (iCountry == 'NL') || (iCountry == 'GR') || (iCountry == 'FI') || (iCountry == 'IE') ||
        (iCountry == 'IT') || (iCountry == 'PT') || (iCountry == 'ES') || (iCountry == 'AT') || (iCountry == 'LU') || (iCountry == 'BE'))
    {
        return 0x20ac;
    }
    for (i = 0; (_CurrMap[i].iCountry != iCountry) && (_CurrMap[i].iCountry != 'ZZ'); ++i)
    {
    }
    if (_CurrMap[i].iCountry == 'ZZ')
    {
        *pRc = -2;
    }
    return _CurrMap[i].uCurr;
}

// ARTIST 0x82B34D10; DWARF lobbylocalize.c:210. The date is passed by value.
static s32 _LobbyLocalizeFormatTime(LangMapT* pRule, const char* pInBuf, struct tm inDate, s32 iBufLen, char* pOutBuf)
{
    s32 iResult = 0;
    char strAmPm[6];
    struct tm date;
    s32 iSecs;
    char cSep = pRule->cTimeSep;

    if (pInBuf != NULL)
    {
        iSecs = atoi(pInBuf);
        if ((iSecs < 0) || (iSecs >= 86400))
        {
            iResult = -7;
        }
        date.tm_sec = iSecs % 60;
        iSecs /= 60;
        date.tm_min = iSecs % 60;
        iSecs /= 60;
        date.tm_hour = iSecs;
    }
    else
    {
        date = inDate;
    }

    if (!pRule->bUse24Hour)
    {
        s32 iHour = date.tm_hour;
        if (iHour >= 12)
        {
            strncpy(strAmPm, "PM", sizeof(strAmPm));
        }
        else
        {
            strncpy(strAmPm, "AM", sizeof(strAmPm));
        }
        if (iHour > 12)
        {
            iHour -= 12;
        }
        else if (iHour == 0)
        {
            iHour = 12;
        }
        _snprintf(pOutBuf, iBufLen, "%02d%c%02d%c%02d %s", iHour, cSep, date.tm_min, cSep, date.tm_sec, strAmPm);
    }
    else
    {
        _snprintf(pOutBuf, iBufLen, "%02d%c%02d%c%02d", date.tm_hour, cSep, date.tm_min, cSep, date.tm_sec);
    }
    if (strlen(pOutBuf) >= (u32)iBufLen)
    {
        iResult = -5;
        pOutBuf[iBufLen - 1] = 0;
    }
    return iResult;
}

// ARTIST 0x82B34EA0; DWARF lobbylocalize.c:295.
static s32 _LobbyLocalizeFormatDate(LangMapT* pRule, const char* pInBuf, s32 iBufLen, char* pOutBuf, s32 bTimeToo)
{
    s32 iResult = 0;
    struct tm Date;
    char strDate[32];
    char strTime[32];
    u32 uEpoch;
    char cDSep = pRule->cDateSep;

    uEpoch = atoi(pInBuf);
    ds_secstotime(&Date, uEpoch);
    if (pRule->eDateFormat == _DF_YMD)
    {
        _snprintf(strDate, sizeof(strDate), "%04d%c%02d%c%02d", Date.tm_year + 1900, cDSep, Date.tm_mon + 1, cDSep, Date.tm_mday);
    }
    else if (pRule->eDateFormat == _DF_MDY)
    {
        _snprintf(strDate, sizeof(strDate), "%02d%c%02d%c%04d", Date.tm_mon + 1, cDSep, Date.tm_mday, cDSep, Date.tm_year + 1900);
    }
    else if (pRule->eDateFormat == _DF_DMY)
    {
        _snprintf(strDate, sizeof(strDate), "%02d%c%02d%c%04d", Date.tm_mday, cDSep, Date.tm_mon + 1, cDSep, Date.tm_year + 1900);
    }
    else
    {
        iResult = -6;
        _snprintf(strDate, sizeof(strDate), "%02d%c%02d%c%04d", Date.tm_mday, cDSep, Date.tm_mon + 1, cDSep, Date.tm_year + 1900);
    }
    if (bTimeToo)
    {
        iResult = _LobbyLocalizeFormatTime(pRule, NULL, Date, sizeof(strTime), strTime);
        _snprintf(pOutBuf, iBufLen, "%s%c%s", strDate, ' ', strTime);
    }
    else
    {
        strncpy(pOutBuf, strDate, iBufLen);
    }
    if ((strlen(pOutBuf) >= (u32)iBufLen) && (iResult == 0))
    {
        iResult = -5;
        pOutBuf[iBufLen - 1] = 0;
    }
    return iResult;
}

// ARTIST 0x82B35038; DWARF lobbylocalize.c:364.
static s32 _LobbyLocalizeFormatNum(LangMapT* pRule, s32 iType, const char* pInBuf, s32 iBufLen, char* pOutBuf)
{
    s32 iResult = 0;
    s32 iDecPos = -1;
    s32 iMinPos = -1;
    s32 bOverflow = 0;
    s32 iInPos;
    s32 iOutPos;
    s32 iInStrLen = strlen(pInBuf);

    for (iInPos = 0; iInPos < iInStrLen; ++iInPos)
    {
        if ((iDecPos == -1) && (pInBuf[iInPos] == '.'))
        {
            iDecPos = iInPos;
        }
        if ((iMinPos == -1) && (pInBuf[iInPos] == '-'))
        {
            iMinPos = iInPos;
        }
    }
    if (iDecPos == -1)
    {
        iDecPos = iInStrLen;
    }

    for (iInPos = 0, iOutPos = 0; iInPos < iInStrLen; ++iInPos)
    {
        if (iOutPos >= iBufLen - 1)
        {
            bOverflow = 1;
            break;
        }
        if (iInPos == iDecPos)
        {
            pOutBuf[iOutPos++] = pRule->cDecSymbol;
        }
        else if ((iInPos != iMinPos) || !pRule->bSignEnd)
        {
            if ((iType == '~sep') && (iDecPos - iInPos > 1) && (((iDecPos - iInPos) % 3) == 0) && (iOutPos != 0))
            {
                pOutBuf[iOutPos++] = pRule->cThouSep;
            }
            pOutBuf[iOutPos++] = pInBuf[iInPos];
        }
    }
    if ((iMinPos != -1) && pRule->bSignEnd && !bOverflow)
    {
        pOutBuf[iOutPos++] = '-';
        if (iOutPos >= iBufLen)
        {
            --iOutPos;
            bOverflow = 1;
        }
    }
    pOutBuf[iOutPos] = 0;
    if (bOverflow)
    {
        iResult = -5;
    }
    return iResult;
}

// ARTIST 0x82B351C0; DWARF lobbylocalize.c:450.
static void _LobbyLocalizeSetup(LobbyLocalizeT* pState, u32 uLocality, s32 iCurrency)
{
    s32 i;
    s32 iResult;
    if (uLocality == 0)
    {
        uLocality = 'enUS';
    }
    pState->iCountry = (s16)uLocality;
    pState->iLanguage = (s16)(uLocality >> 16);
    pState->iCurrency = (iCurrency != 0) ? iCurrency : _LobbyLocalizePickCurrency(pState->iCountry, &iResult);
    for (i = 0; (_LangMap[i].iLang != pState->iLanguage) && (_LangMap[i].iLang != 'zz'); ++i)
    {
    }
    pState->LangRules = _LangMap[i];
    if ((pState->iCountry == 'GB') && (pState->iLanguage == 'en'))
    {
        pState->LangRules.eDateFormat = _DF_DMY;
    }
}

LobbyLocalizeT* LobbyLocalizeCreate(u32 uLocality, s32 iCurrency)
{
    const s32 iMemGroup = DirtyMemGroupQuery();
    LobbyLocalizeT* pLocalize = (LobbyLocalizeT*)(DirtyMemAlloc(sizeof(LobbyLocalizeT), 'lloc', iMemGroup));
    if (pLocalize)
    {
        memset(pLocalize, 0, sizeof(LobbyLocalizeT));
        pLocalize->iMemGroup = iMemGroup;
        _LobbyLocalizeSetup(pLocalize, uLocality, iCurrency);
    }
    return pLocalize;
}

LobbyLocalizeT* LobbyLocalizeDestroy(LobbyLocalizeT* pLocalize)
{
    if (pLocalize) DirtyMemFree(pLocalize, 'lloc', pLocalize->iMemGroup);
    return 0;
}

// ARTIST 0x82B35328; DWARF lobbylocalize.c:591.
s32 LobbyLocalizeData(LobbyLocalizeT* pLocalize, s32 iType, char* pBuffer,
                                  s32 iBufLen, const char* pSource)
{
    s32 iResult = 0;
    struct tm DummyDate = {0, 0, 0};

    if (pLocalize == 0)
        return -8;
    if ((iBufLen <= 0) || (pBuffer == 0) || (pSource == 0))
        return -6;

    switch (iType)
    {
    case '~num':
    case '~sep':
        iResult = _LobbyLocalizeFormatNum(&pLocalize->LangRules, iType, pSource, iBufLen, pBuffer);
        break;
    case '~tim':
        iResult = _LobbyLocalizeFormatTime(&pLocalize->LangRules, pSource, DummyDate, iBufLen, pBuffer);
        break;
    case '~dtm':
        iResult = _LobbyLocalizeFormatDate(&pLocalize->LangRules, pSource, iBufLen, pBuffer, 1);
        break;
    case '~dat':
        iResult = _LobbyLocalizeFormatDate(&pLocalize->LangRules, pSource, iBufLen, pBuffer, 0);
        break;
    case '~pct':
        if ((strcmp(pSource, "-") == 0) || (strcmp(pSource, "") == 0))
        {
            _snprintf(pBuffer, iBufLen, "%s", pSource);
        }
        else if (pLocalize->LangRules.bPercentInFront)
        {
            if (pLocalize->LangRules.bPercentSpace)
                _snprintf(pBuffer, iBufLen, "%% %s", pSource);
            else
                _snprintf(pBuffer, iBufLen, "%%%s", pSource);
        }
        else
        {
            if (pLocalize->LangRules.bPercentSpace)
                _snprintf(pBuffer, iBufLen, "%s %%", pSource);
            else
                _snprintf(pBuffer, iBufLen, "%s%%", pSource);
        }
        break;
    case '~cur':
    {
        char strUtf[32];
        char strSpec[32];
        s32 i = Utf8EncodeFromUCS2CodePt(strUtf, (u16)(pLocalize->iCurrency));
        if (i < (s32)(sizeof(strUtf)))
            strUtf[i] = 0;
        // the format string itself is built first (82F83B20 / 82F83B28)
        if (pLocalize->LangRules.bCurrSpace)
            ds_snzprintf(strSpec, sizeof(strSpec), "%%s %%s");
        else
            ds_snzprintf(strSpec, sizeof(strSpec), "%%s%%s");
        if (pLocalize->LangRules.bCurrEnd)
        {
            _snprintf(pBuffer, iBufLen, strSpec, pSource, strUtf);
        }
        else if (pSource[0] == '-')
        {
            pBuffer[0] = '-';
            _snprintf(pBuffer + 1, iBufLen - 1, strSpec, strUtf, pSource + 1);
        }
        else
        {
            _snprintf(pBuffer, iBufLen, strSpec, strUtf, pSource);
        }
        break;
    }
    case '~raw':
    case '~str':
        strncpy(pBuffer, pSource, iBufLen);
        break;
    default:
        if (pLocalize->pCallback != 0)
        {
            iResult = pLocalize->pCallback(iType, pBuffer, iBufLen, pSource, pLocalize->pUserData);
        }
        else
        {
            iResult = -4;
            strncpy(pBuffer, pSource, iBufLen);
        }
    }

    if ((iResult == 0) && ((s32)(strlen(pBuffer)) >= iBufLen))
    {
        pBuffer[iBufLen - 1] = 0;
        iResult = -5;
    }
    return iResult;
}
