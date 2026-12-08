// DirtySDK lobby record extractors: DecFIGS core/source/lobby/lobbyapiutil.c (DirtySDK 5.5.3).
// ARTIST lays them out at 0x82B338C8..0x82B346xx. DirtySDK is C; the bodies follow
// DWARF's declarations (void results, the named locals).

#include "x360/lobbyapi_x360_internal.h"

#include "lobbyname.h"
#include "lobbytagfield.h"
#include "platform.h"

#include <string.h>

void LobbyApiExtractPlayRecord(LobbyApiPlayT* pPlay, const char* pData)
{
    int32_t iIdx;
    char strTag[32];
    const char* pSess;

    // DWARF lists a LobbyApiPlayerT* pOpponent here; with it bound to &aOpponents[iIdx] the XDK
    // keeps the loop pointer on the opponent's uAddr (+0x14, 1,320 B, 95.3), where ARTIST
    // 0x82B33B5C keeps it on strPers (+0x04): the loop below addresses the table directly.
    memset(pPlay, 0, sizeof(*pPlay));

    pPlay->iIdent = TagFieldGetNumber(TagFieldFind(pData, "IDENT"), -1);
    TagFieldGetString(TagFieldFind(pData, "NAME"), pPlay->strName, sizeof(pPlay->strName), "");
    TagFieldGetString(TagFieldFind(pData, "HOST"), pPlay->strHost, sizeof(pPlay->strHost), "");
    TagFieldGetString(TagFieldFind(pData, "GPSHOST"), pPlay->strGPSHost,
                      sizeof(pPlay->strGPSHost), "");
    TagFieldGetString(TagFieldFind(pData, "PARAMS"), pPlay->strParams,
                      sizeof(pPlay->strParams), "");
    TagFieldGetString(TagFieldFind(pData, "PLATPARAMS"), pPlay->strPlatParams,
                      sizeof(pPlay->strPlatParams), "");
    pPlay->iRoom = TagFieldGetNumber(TagFieldFind(pData, "ROOM"), 0);
    pPlay->uCustflags = (u32)TagFieldGetNumber(TagFieldFind(pData, "CUSTFLAGS"), 0);
    pPlay->uSysflags = (u32)TagFieldGetNumber(TagFieldFind(pData, "SYSFLAGS"), 0);
    pPlay->iCount = TagFieldGetNumber(TagFieldFind(pData, "COUNT"), 0);
    pPlay->iPrivSlots = TagFieldGetNumber(TagFieldFind(pData, "PRIV"), 0);
    pPlay->iMinsize = (s8)TagFieldGetNumber(TagFieldFind(pData, "MINSIZE"), 0);
    pPlay->iMaxsize = (s8)TagFieldGetNumber(TagFieldFind(pData, "MAXSIZE"), 0);
    pPlay->iNumPartitions = TagFieldGetNumber(TagFieldFind(pData, "NUMPART"), 0);
    pPlay->uSeed = (u32)TagFieldGetNumber(TagFieldFind(pData, "SEED"), 0);
    pPlay->uWhen = TagFieldGetEpoch(TagFieldFind(pData, "WHEN"), 0);
    pPlay->uGamePort = (u16)TagFieldGetNumber(TagFieldFind(pData, "GAMEPORT"), 0);
    pPlay->uVoipPort = (u16)TagFieldGetNumber(TagFieldFind(pData, "VOIPPORT"), 0);
    pPlay->iGameMode = (s8)TagFieldGetNumber(TagFieldFind(pData, "GAMEMODE"), -1);
    TagFieldGetString(TagFieldFind(pData, "AUTH"), pPlay->strAuth, sizeof(pPlay->strAuth), "");

    for (iIdx = 0; iIdx < pPlay->iCount; iIdx++)
    {
        ds_snzprintf(strTag, sizeof(strTag), "OPID%d", iIdx);
        pPlay->aOpponents[iIdx].iIdent = TagFieldGetNumber(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "OPPO%d", iIdx);
        TagFieldGetString(TagFieldFind(pData, strTag), pPlay->aOpponents[iIdx].strPers,
                          sizeof(pPlay->aOpponents[iIdx].strPers), "");
        ds_snzprintf(strTag, sizeof(strTag), "ADDR%d", iIdx);
        pPlay->aOpponents[iIdx].uAddr = TagFieldGetAddress(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "LADDR%d", iIdx);
        pPlay->aOpponents[iIdx].uLocalAddr = TagFieldGetAddress(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "MADDR%d", iIdx);
        TagFieldGetString(TagFieldFind(pData, strTag), pPlay->aOpponents[iIdx].strMachineAddr,
                          sizeof(pPlay->aOpponents[iIdx].strMachineAddr), "");
        ds_snzprintf(strTag, sizeof(strTag), "OPPART%d", iIdx);
        pPlay->aOpponents[iIdx].iPartition = TagFieldGetNumber(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "OPPARAM%d", iIdx);
        TagFieldGetString(TagFieldFind(pData, strTag), pPlay->aOpponents[iIdx].strParams,
                          sizeof(pPlay->aOpponents[iIdx].strParams), "");
        ds_snzprintf(strTag, sizeof(strTag), "OPFLAG%d", iIdx);
        pPlay->aOpponents[iIdx].uFlags = (u32)TagFieldGetNumber(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "PRES%d", iIdx);
        pPlay->aOpponents[iIdx].iPresence = TagFieldGetNumber(TagFieldFind(pData, strTag), 0);
    }

    for (iIdx = 0; iIdx < pPlay->iNumPartitions; iIdx++)
    {
        ds_snzprintf(strTag, sizeof(strTag), "PARTSIZE%d", iIdx);
        pPlay->aPartitions[iIdx].iSize = TagFieldGetNumber(TagFieldFind(pData, strTag), 0);
        ds_snzprintf(strTag, sizeof(strTag), "PARTPARAMS%d", iIdx);
        TagFieldGetString(TagFieldFind(pData, strTag), pPlay->aPartitions[iIdx].strParams,
                          sizeof(pPlay->aPartitions[iIdx].strParams), NULL);
    }

    pSess = TagFieldFind(pData, "SESS");
    if (pSess != NULL)
    {
        TagFieldGetString(pSess, pPlay->strSess, sizeof(pPlay->strSess), "");
    }
}

void LobbyApiExtractRankRecord(LobbyApiRankRecordT* pRank, const char* pData,
                               const char* pUserName)
{
    memset(pRank, 0, sizeof(*pRank));
    pRank->iRank = TagFieldGetNumber(TagFieldFind(pData, "R"), 0);
    pRank->iPoints = TagFieldGetNumber(TagFieldFind(pData, "P"), 0);
    pRank->uFlags = 0;
    if (TagFieldGetNumber(TagFieldFind(pData, "O"), 0) != 0)
    {
        pRank->uFlags |= 4;
    }
    TagFieldGetString(TagFieldFind(pData, "N"), pRank->strName, sizeof(pRank->strName), "");
    TagFieldGetRaw(TagFieldFind(pData, "S"), pRank->strStats, sizeof(pRank->strStats), "");
    if (LobbyNameCmp(pRank->strName, pUserName) == 0)
    {
        pRank->uFlags |= 1;
    }
}

void LobbyApiExtractRoomRecord(LobbyApiRoomRecordPrefixT* pRoom, const char* pData)
{
    memset(pRoom, 0, sizeof(*pRoom));
    pRoom->iIdent = TagFieldGetNumber(TagFieldFind(pData, "I"), -1);
    TagFieldGetString(TagFieldFind(pData, "N"), pRoom->strName, sizeof(pRoom->strName), "");
    TagFieldGetString(TagFieldFind(pData, "DN"), pRoom->strDisplayName,
                      sizeof(pRoom->strDisplayName), "");
    TagFieldGetString(TagFieldFind(pData, "H"), pRoom->strHost, sizeof(pRoom->strHost), "");
    TagFieldGetString(TagFieldFind(pData, "D"), pRoom->strDescription,
                      sizeof(pRoom->strDescription), "");
    pRoom->iFlags = TagFieldGetFlags(TagFieldFind(pData, "F"), -1);
    pRoom->iPopulation = TagFieldGetNumber(TagFieldFind(pData, "T"), 0);
    pRoom->iGamePopulation = TagFieldGetNumber(TagFieldFind(pData, "GT"), 0);
    pRoom->iGameCount = TagFieldGetNumber(TagFieldFind(pData, "G"), 0);
    pRoom->iLimit = TagFieldGetNumber(TagFieldFind(pData, "L"), 0);
    pRoom->uLocality = (u32)TagFieldGetToken(TagFieldFind(pData, "LO"), 0);
    ds_snzprintf(pRoom->strPopulation, sizeof(pRoom->strPopulation), "%d", pRoom->iPopulation);
    strcpy(pRoom->strPublic, ((pRoom->iFlags & 0x10000) != 0) ? "No" : "Yes");
    TagFieldGetStructure(TagFieldFind(pData, "C"), pRoom->aStructure,
                         sizeof(pRoom->aStructure), "l*");
}

void LobbyApiExtractUserAddr(LobbyApiUserT* pUser, const char* pData)
{
    pUser->addr = TagFieldGetAddress(TagFieldFind(pData, "A"), 0);
    pUser->uLocalAddr = TagFieldGetAddress(TagFieldFind(pData, "LA"), 0);
    TagFieldGetString(TagFieldFind(pData, "MA"), (char*)&pUser->MachineAddr,
                      sizeof(pUser->MachineAddr), "");
}

void LobbyApiExtractUserSet(LobbyApiUserSetT* pSet, const char* pData)
{
    pSet->iIdent = TagFieldGetNumber(TagFieldFind(pData, "I"), 0);
    pSet->iType = TagFieldGetNumber(TagFieldFind(pData, "T"), 0);
    pSet->uSysFlags = (u32)TagFieldGetFlags(TagFieldFind(pData, "SF"), 0);
    pSet->uCustFlags = (u32)TagFieldGetFlags(TagFieldFind(pData, "CF"), 0);
    TagFieldGetString(TagFieldFind(pData, "O"), pSet->strOwner, sizeof(pSet->strOwner), "");
    pSet->iSize = TagFieldGetNumber(TagFieldFind(pData, "S"), 0);
    pSet->iCount = TagFieldGetNumber(TagFieldFind(pData, "C"), 0);
    TagFieldGetString(TagFieldFind(pData, "N"), pSet->strName, sizeof(pSet->strName), "");
    TagFieldGetString(TagFieldFind(pData, "D"), pSet->strDesc, sizeof(pSet->strDesc), "");
    TagFieldGetString(TagFieldFind(pData, "P"), pSet->strParams, sizeof(pSet->strParams), "");
}

void LobbyApiExtractUserSetMember(LobbyApiUserSetMemberT* pMember, const char* pData)
{
    memset(pMember, 0, sizeof(*pMember));
    pMember->iIdent = TagFieldGetNumber(TagFieldFind(pData, "I"), 0);
    TagFieldGetString(TagFieldFind(pData, "N"), pMember->strName, sizeof(pMember->strName), "");
    pMember->iFlags = TagFieldGetFlags(TagFieldFind(pData, "F"), 0);
    pMember->iGameIdent = TagFieldGetNumber(TagFieldFind(pData, "G"), 0);
    TagFieldGetString(TagFieldFind(pData, "X"), pMember->strAux, sizeof(pMember->strAux), "");
    pMember->uAddr = TagFieldGetAddress(TagFieldFind(pData, "A"), 0);
    pMember->uLocalAddr = TagFieldGetAddress(TagFieldFind(pData, "LA"), 0);
    TagFieldGetString(TagFieldFind(pData, "MA"), pMember->strMachineAddr,
                      sizeof(pMember->strMachineAddr), "");
}

void LobbyApiColor(LobbyApiColorT* pColor, s32 iColor)
{
    unsigned char uRed;
    unsigned char uGreen;
    unsigned char uBlue;

    if (iColor == 0)
    {
        iColor = 511;
    }
    uRed = (unsigned char)((iColor >> 6) & 7);
    uGreen = (unsigned char)((iColor >> 3) & 7);
    uBlue = (unsigned char)(iColor & 7);

    pColor->uRed = (unsigned char)((4 * ((8 * uRed) | uRed)) | (uRed >> 1));
    pColor->uGreen = (unsigned char)((4 * ((8 * uGreen) | uGreen)) | (uGreen >> 1));
    pColor->uBlue = (unsigned char)((4 * ((8 * uBlue) | uBlue)) | (uBlue >> 1));
    pColor->uAlpha = 0xff;
}

void LobbyApiExtractUserRecord(LobbyApiUserT* pUser, const char* pData)
{
    memset(pUser, 0, sizeof(*pUser));
    pUser->ident = TagFieldGetNumber(TagFieldFind(pData, "I"), 0);
    TagFieldGetString(TagFieldFind(pData, "N"), pUser->name, sizeof(pUser->name), "");
    pUser->flags = TagFieldGetFlags(TagFieldFind(pData, "F"), 0);
    TagFieldGetString(TagFieldFind(pData, "P"), pUser->ping, sizeof(pUser->ping), "");
    TagFieldGetString(TagFieldFind(pData, "S"), pUser->stat, sizeof(pUser->stat), "");
    TagFieldGetString(TagFieldFind(pData, "X"), pUser->aux, sizeof(pUser->aux), "");
    pUser->game = TagFieldGetNumber(TagFieldFind(pData, "G"), 0);
    pUser->attr = (u32)TagFieldGetFlags(TagFieldFind(pData, "AT"), 0);
    LobbyApiColor(&pUser->Color, TagFieldGetNumber(TagFieldFind(pData, "CL"), 0));
    pUser->uLevel = (u32)TagFieldGetNumber(TagFieldFind(pData, "LV"), 0);
    pUser->uMedals = (u32)TagFieldGetNumber(TagFieldFind(pData, "MD"), 0);
    pUser->rank = TagFieldGetNumber(TagFieldFind(pData, "R"), 0);
    pUser->iUserSetIdent = TagFieldGetNumber(TagFieldFind(pData, "US"), 0);
    pUser->uHwFlags = (u32)TagFieldGetNumber(TagFieldFind(pData, "HW"), 0);
    pUser->iReputation = TagFieldGetNumber(TagFieldFind(pData, "RP"), 0);
    pUser->uLocality = (u32)TagFieldGetToken(TagFieldFind(pData, "LO"), 0);
    TagFieldGetString(TagFieldFind(pData, "CI"), pUser->strClubID, sizeof(pUser->strClubID), "");
    TagFieldGetString(TagFieldFind(pData, "CT"), pUser->strClubTag,
                      sizeof(pUser->strClubTag), "");
    LobbyApiExtractUserAddr(pUser, pData);
}
