// DirtySDK 5.5.3 native rank state: DecFIGS names, ARTIST PPC32 offsets.
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "dirtylib.h"
#include "dirtymem.h"
#include "lobbyrank.h"
#include "lobbytagfield.h"
#include "platform.h"

typedef struct LobbyLocalizeT LobbyLocalizeT;
typedef struct LobbyRankVariationT LobbyRankVariationT;
typedef struct LobbyRankIndexT LobbyRankIndexT;
typedef struct LobbyRankCategoryT LobbyRankCategoryT;
typedef struct LobbyRankColumnT LobbyRankColumnT;
typedef struct LobbyRankListT LobbyRankListT;
struct LobbyRankVariationT { const char* pName; u32 uListIndex; s32 uParams[8]; u32 uParamCount; s32 iUserType; };
struct LobbyRankIndexT { const char* pName; LobbyRankVariationT* pVariations; u32 uVariationCount; };
struct LobbyRankCategoryT { const char* pName; LobbyRankIndexT* pIndices; u32 uIndexCount; };
struct LobbyRankColumnT { char strName[32]; char strDesc[64]; char strParam[32]; u32 uWidth; s32 iType; s32 iStyle; };
struct LobbyRankListT {
 LobbyRankT* pRanker;
 char strName[32];
 LobbyRankColumnT* pColumns;
 DispListRef* pList; s32 iId;
 char strParams[64];
 LobbyRankIndexT Index;
 u16 uColumnCount;
 u16 uExpectedRowCount;
 u16 uFixedColumnCount;
 u16 uCategoryIndex;
 u32 uBuddyHash;
 u16 uIndexIndex;
 u16 uVariationIndex;
 u16 uListIndex;
 s16 iOffset;
 s16 iRows; s16 iBuddyCount;
};
struct LobbyRankT {
 LobbyApiRefT* pLobby;
 LobbyLocalizeT* pLocalize;
 s32 iMemGroup;
 char strView[11];
 LobbyRankCallbackT* pCallback;
 void* pUserData;
 s32 eStatus;
 s32 eDownloadStatus;
 LobbyRankCategoryT* pCategories;
 LobbyRankListT* pLists;
 u32 uListCount;
 u32 uCategoryCount;
 u32 uCategoryIndex;
 u32 uIndexIndex;
 u32 uVariationIndex;
 u32 uListIndex; s32 iId;
 s32 iLastCallbackId;
 s32 iLastError;
 u16 uCurrentScrollColumn;
 u16 uCurrentScrollRow;
 char* pSymTab;
 s32 iSymCount;
};
typedef char RankCategorySize[(sizeof(LobbyRankCategoryT)==12)?1:-1];
typedef char RankIndexSize[(sizeof(LobbyRankIndexT)==12)?1:-1];
typedef char RankListSize[(sizeof(LobbyRankListT)==0x94)?1:-1];
typedef char RankColumnSize[(sizeof(LobbyRankColumnT)==0x8c)?1:-1];
typedef char RankStatusOffset[(offsetof(LobbyRankT,eStatus)==0x20)?1:-1];
typedef char RankListOffset[(offsetof(LobbyRankT,pLists)==0x2c)?1:-1];
typedef char RankColumnCountOffset[(offsetof(LobbyRankListT,uColumnCount)==0x7c)?1:-1];

char* ds_strnzcpy(char*, const char*, s32);

LobbyLocalizeT* LobbyLocalizeDestroy(LobbyLocalizeT*);
typedef char RankRowFlagsOffset[(offsetof(LobbyApiRankT,uFlags)==8)?1:-1];

s32 LobbyLocalizeData(LobbyLocalizeT*, s32, char*, s32, const char*);

typedef struct RankAllocation { LobbyRankT ranker; LobbyRankListT lists[4]; } RankAllocation;
typedef char RankAllocationSize[(sizeof(RankAllocation)==0x2b0)?1:-1];
typedef char RankAllocationListOffset[(offsetof(RankAllocation,lists)==0x60)?1:-1];

LobbyApiUserT* LobbyApiGetUserInfo(LobbyApiRefT*, const char*);
LobbyLocalizeT* LobbyLocalizeCreate(u32, s32);


// DWARF lobbyrank.c:150
typedef enum LobbyRankCategoryStateE
{
    CATEGORY_NAME = 0,
    INDEX_COUNT = 1,
    INDEX_NAME = 2,
    VARIATION_COUNT = 3,
    VARIATION_NAME = 4,
    LIST_INDEX = 5,
    PARAM_COUNT = 6,
    PARAM = 7
} LobbyRankCategoryStateE;

// ARTIST 0x82B25828; DWARF lobbyrank.c:182.
static const char* _LobbyRankFindSymbol(LobbyRankT* pRanker, s32 iIndex)
{
    char* pSym;
    if (pRanker->pSymTab == NULL)
    {
        return "$unknown$";
    }
    if ((iIndex < 0) || (iIndex >= pRanker->iSymCount))
    {
        return "$unknown$";
    }
    for (pSym = pRanker->pSymTab; iIndex > 0; --iIndex)
    {
        pSym += strlen(pSym) + 1;
    }
    return pSym;
}

// ARTIST 0x82B258A8; DWARF lobbyrank.c:248. The "R" record is one list: a category name and its index count, then for each
// index a name and its variation count, then for each variation a name, a list index and its parameters.
static void _LobbyRankCategoryCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyRankT* pRanker = (LobbyRankT*)pUserData;
    const char* pResult;
    const char* pUserTypes;
    void* pMem;
    u32 uCategoryCount;
    u32 uIndexCount;
    u32 uVariationCount;
    u32 uTotalSpace;
    u32 i;
    u32 uParamIndex = 0;
    LobbyRankCategoryT* pCategory;
    LobbyRankIndexT* pIndex;
    LobbyRankVariationT* pVariation;
    LobbyRankCategoryStateE eState;
    char strBuf[64];
    char* pSymTab;
    s32 iLen;
    char strUserType[16];
    s32 iUserTypeIdx;

    pRanker->iLastCallbackId = 0;
    if (pRanker->eDownloadStatus != 1)
    {
        return;
    }
    pRanker->eDownloadStatus = 0;

    if (pMsg->code != 0)
    {
        switch (pMsg->code)
        {
        case 'time':
            pRanker->iLastError = -8;
            break;
        case 'uviw':
            pRanker->iLastError = -4;
            break;
        default:
            pRanker->iLastError = -7;
            break;
        }
        if (pRanker->pCallback != NULL)
        {
            pMsg->code = pRanker->iLastError;
            pRanker->pCallback(pRanker, pMsg, pRanker->pUserData);
        }
        return;
    }

    // the symbol table: a list in "SYMS", or one unnamed field after the other
    uTotalSpace = TagFieldGetNumber(TagFieldFind(pMsg->pData, "SS"), 0);
    if (uTotalSpace == 0)
    {
        pRanker->pSymTab = NULL;
        pRanker->iSymCount = 0;
    }
    else
    {
        pRanker->pSymTab = (char*)DirtyMemAlloc(uTotalSpace, 'lrnk', pRanker->iMemGroup);
        if (pRanker->pSymTab == NULL)
        {
            pRanker->iLastError = -9;
            if (pRanker->pCallback != NULL)
            {
                pMsg->code = pRanker->iLastError;
                pRanker->pCallback(pRanker, pMsg, pRanker->pUserData);
            }
            return;
        }
        pSymTab = pRanker->pSymTab;
        pResult = TagFieldFind(pMsg->pData, "SYMS");
        if (pResult != NULL)
        {
            for (i = 0; ; ++i)
            {
                iLen = TagFieldGetDelim(pResult, pSymTab, uTotalSpace, NULL, i, ',');
                if (iLen < 0)
                {
                    break;
                }
                uTotalSpace -= iLen + 1;
                pSymTab += iLen + 1;
            }
            pRanker->iSymCount = i;
        }
        else
        {
            for (i = 0; ; ++i)
            {
                pResult = TagFieldFindIdx(pMsg->pData, "", i);
                if (pResult == NULL)
                {
                    break;
                }
                iLen = TagFieldGetString(pResult, pSymTab, uTotalSpace, "");
                uTotalSpace -= iLen + 1;
                pSymTab += iLen + 1;
            }
            pRanker->iSymCount = i;
        }
    }

    uCategoryCount = TagFieldGetNumber(TagFieldFind(pMsg->pData, "CC"), 1);
    uIndexCount = TagFieldGetNumber(TagFieldFind(pMsg->pData, "IC"), 1);
    uVariationCount = TagFieldGetNumber(TagFieldFind(pMsg->pData, "VC"), 1);
    uTotalSpace = (uCategoryCount * sizeof(LobbyRankCategoryT)) + (uIndexCount * sizeof(LobbyRankIndexT)) + (uVariationCount * sizeof(LobbyRankVariationT));
    pMem = DirtyMemAlloc(uTotalSpace, 'lrnk', pRanker->iMemGroup);
    if (pMem == NULL)
    {
        pRanker->iLastError = -9;
        if (pRanker->pCallback != NULL)
        {
            pMsg->code = pRanker->iLastError;
            pRanker->pCallback(pRanker, pMsg, pRanker->pUserData);
        }
        return;
    }
    pCategory = (LobbyRankCategoryT*)pMem;
    pRanker->pCategories = pCategory;
    pRanker->uCategoryCount = uCategoryCount;
    pIndex = (LobbyRankIndexT*)(pCategory + uCategoryCount);
    pVariation = (LobbyRankVariationT*)(pIndex + uIndexCount);

    eState = CATEGORY_NAME;
    pResult = TagFieldFind(pMsg->pData, "R");
    pUserTypes = TagFieldFind(pMsg->pData, "U");
    iUserTypeIdx = 1;
    for (i = 0; ; ++i)
    {
        s32 bVarEnd = 0;
        if ((TagFieldGetDelim(pResult, strBuf, sizeof(strBuf), "", i, ',') <= 0) || (strBuf[0] == 0))
        {
            break;
        }
        switch (eState)
        {
        case CATEGORY_NAME:
            pCategory->pName = _LobbyRankFindSymbol(pRanker, atoi(strBuf));
            eState = INDEX_COUNT;
            break;
        case INDEX_COUNT:
            uIndexCount = atoi(strBuf);
            pCategory->uIndexCount = uIndexCount;
            pCategory->pIndices = pIndex;
            eState = INDEX_NAME;
            break;
        case INDEX_NAME:
            pIndex->pName = _LobbyRankFindSymbol(pRanker, atoi(strBuf));
            eState = VARIATION_COUNT;
            break;
        case VARIATION_COUNT:
            uVariationCount = atoi(strBuf);
            pIndex->uVariationCount = uVariationCount;
            pIndex->pVariations = pVariation;
            eState = VARIATION_NAME;
            break;
        case VARIATION_NAME:
            pVariation->pName = _LobbyRankFindSymbol(pRanker, atoi(strBuf));
            eState = LIST_INDEX;
            break;
        case LIST_INDEX:
            pVariation->uListIndex = atoi(strBuf);
            eState = PARAM_COUNT;
            break;
        case PARAM_COUNT:
            pVariation->uParamCount = atoi(strBuf);
            uParamIndex = 0;
            if (pVariation->uParamCount == 0)
            {
                bVarEnd = 1;
            }
            eState = PARAM;
            break;
        case PARAM:
            pVariation->uParams[uParamIndex] = atoi(strBuf);
            if (++uParamIndex == pVariation->uParamCount)
            {
                bVarEnd = 1;
            }
            eState = PARAM;
            break;
        }
        if (bVarEnd)
        {
            if (pUserTypes != NULL)
            {
                TagFieldGetDelim(pUserTypes, strUserType, sizeof(strUserType), "", iUserTypeIdx, ',');
                if (strUserType[0] == 0)
                {
                    pVariation->iUserType = 0;
                }
                else
                {
                    pVariation->iUserType = TagFieldGetToken(strUserType, 0);
                }
                iUserTypeIdx += 1;
            }
            pVariation += 1;
            if (--uVariationCount != 0)
            {
                eState = VARIATION_NAME;
            }
            else
            {
                pIndex += 1;
                if (--uIndexCount != 0)
                {
                    eState = INDEX_NAME;
                }
                else
                {
                    pCategory += 1;
                    if (--uCategoryCount == 0)
                    {
                        pRanker->eStatus |= 1;
                        if (pRanker->pCallback != NULL)
                        {
                            pRanker->pCallback(pRanker, pMsg, pRanker->pUserData);
                        }
                        return;
                    }
                    eState = CATEGORY_NAME;
                }
            }
        }
    }
}

// DecFIGS lobbyrank.c:486 declares the display-list callback and its unsigned row count.
static void _LobbyRankDispListCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
    LobbyRankListT* pList = (LobbyRankListT*)(pUserData);
    LobbyRankT* pRanker = pList->pRanker;
    const u32 uUserCount = (u32)(DispListCount(pList->pList));
    if (uUserCount == pList->uExpectedRowCount)
    {
        pList->iId = -1;
        if (pRanker->pCallback)
        {
            LobbyApiMsgT Msg;
            Msg.kind = 'list';
            Msg.code = 0;
            Msg.pData = 0;
            pRanker->pCallback(pRanker, &Msg, pRanker->pUserData);
        }
    }
}

// DecFIGS lobbyrank.c:526 and the ARTIST request callback at 82B26FDC.
// ARTIST 0x82B25DD8: locals are DWARF's pRanker / pList / pColumn / i / iChannel / iId / strTag (lobbyrank.c:527..:532).
// The error-code chain tests 'iper', 'strt', 'time', 'ulst' in that order (0x82B25E30..0x82B25E6C).
static void _LobbyRankSnapCb(LobbyApiRefT* pLobby, LobbyApiMsgT* pMsg, void* pUserData)
{
 LobbyRankT* pRanker=(LobbyRankT*)(pUserData);
 LobbyRankListT* pList;
 LobbyRankColumnT* pColumn;
 u32 i;
 s32 iChannel;
 s32 iId;
 char strTag[16];
 pRanker->iLastCallbackId=0;
 if (pRanker->eDownloadStatus != 2) {
  NetPrintfCode("_LobbyRankSnapCb: incorrectly triggered in state %d\n", pRanker->eDownloadStatus);
  return;
 }
 pRanker->eDownloadStatus=0;
 if (pMsg->code) {
  NetPrintfCode("_LobbyRankSnapCb: error code = %d\n", pMsg->code);
  switch (pMsg->code) {
  case 'iper': pRanker->iLastError=-7; break;
  case 'strt': pRanker->iLastError=-7; break;
  case 'time': pRanker->iLastError=-8; break;
  case 'ulst': pRanker->iLastError=-7; break;
  default: pRanker->iLastError=-7; break;
  }
  goto error;
 }
 iChannel=TagFieldGetNumber(TagFieldFind(pMsg->pData,"CHAN"),-1);
 if (iChannel < 0) { NetPrintfCode("_LobbyRankSnapCb: bad channel = %d\n",iChannel); pRanker->iLastError=-7; goto error; }
 iChannel-=5;
 if ((u32)iChannel >= pRanker->uListCount) { NetPrintfCode("_LobbyRankSnapCb: bad channel %d >= %d\n",iChannel,pRanker->uListCount); pRanker->iLastError=-7; goto error; }
 pList=&pRanker->pLists[iChannel];
 iId=TagFieldGetNumber(TagFieldFind(pMsg->pData,"SEQN"),-1);
 if (iId != pList->iId) { NetPrintfCode("_LobbyRankSnapCb: mismatched uids, %d != %d\n",iId,pList->iId); return; }
 pList->uExpectedRowCount=TagFieldGetNumber(TagFieldFind(pMsg->pData,"RANGE"),0);
 TagFieldGetString(TagFieldFind(pMsg->pData,"DESC"),pList->strName,sizeof(pList->strName),"");
 pList->uColumnCount=TagFieldGetNumber(TagFieldFind(pMsg->pData,"CC"),0);
 pList->uFixedColumnCount=TagFieldGetNumber(TagFieldFind(pMsg->pData,"FC"),0);
 if (pList->pList) { LobbyApiListFree(pRanker->pLobby,iChannel+5,pList->pList); pList->pList=0; }
 if (!pList->pList) {
  DirtyMemGroupEnter(pRanker->iMemGroup);
  pList->pList=LobbyApiListAlloc(pRanker->pLobby,iChannel+5,_LobbyRankDispListCb,pList);
  DirtyMemGroupLeave();
  if (!pList->pList) { pRanker->iLastError=-7; goto error; }
 }
 if (pList->pColumns) { DirtyMemFree(pList->pColumns,'lrnk',pRanker->iMemGroup); pList->pColumns=0; }
 if (!pList->pColumns) {
  pList->pColumns=(LobbyRankColumnT*)(DirtyMemAlloc(sizeof(LobbyRankColumnT)*pList->uColumnCount,'lrnk',pRanker->iMemGroup));
  if (!pList->pColumns) { pRanker->iLastError=-7; goto error; }
 for (i=0; i!=pList->uColumnCount; ++i) {
  pColumn=&pList->pColumns[i];
  ds_snzprintf(strTag,sizeof(strTag),"CN%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strName,sizeof(pColumn->strName),"");
  ds_snzprintf(strTag,sizeof(strTag),"CD%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strDesc,sizeof(pColumn->strDesc),"");
  ds_snzprintf(strTag,sizeof(strTag),"CP%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strParam,sizeof(pColumn->strParam),"");
  ds_snzprintf(strTag,sizeof(strTag),"CW%d",i); pColumn->uWidth=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),56);
  ds_snzprintf(strTag,sizeof(strTag),"CT%d",i); pColumn->iType=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),0);
  ds_snzprintf(strTag,sizeof(strTag),"CS%d",i); pColumn->iStyle=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),0);
 }
 }
 pRanker->iLastError=0;
 if (pList->uExpectedRowCount) return;
 pList->iId=-1;
error:
 if (pRanker->pCallback) { pMsg->kind='list'; pMsg->code=pRanker->iLastError; pRanker->pCallback(pRanker,pMsg,pRanker->pUserData); }
}

// DecFIGS lobbyrank.c:679. Each name extends the preceding rank-list hash.
static u32 _LobbyRankHash(u32 uHash, const char* pStr)
{
    while (*pStr != 0)
    {
        if (*pStr > ' ')
        {
            uHash = (*pStr & 0x5f) + (131u * uHash);
        }
        ++pStr;
    }
    return uHash;
}

// ARTIST 0x82B261E0 (unnamed in the export set; DWARF lobbyrank.c:709 declares it
// with the ranker first): LobbyRankSelect passes the ranker in r3 (0x82B26AA0).
static s32 _LobbyRankSelectIndex(LobbyRankT* pRanker, u32 oldIndex, s32 requested, u32 count)
{
 // ARTIST dispatches -100..-91 through the byte table at 0x821465D8.
 // The last three entries share the -1 return at 0x82B26280.
 switch (requested) {
 case -100: return oldIndex;
 case -99: return 0;
 case -98: return count-1;
 case -97: return oldIndex+1 == count ? oldIndex : oldIndex+1;
 case -95: return oldIndex == count ? 0 : oldIndex+1;
 case -94: return oldIndex == 0 ? count-1 : oldIndex-1;
 case -93: case -92: case -91: break;
 default:
  if (requested >= 0 && (u32)requested < count) return requested;
  break;
 }
 return -1;
}

static void _LobbyRankFlushList(LobbyRankT* r, u32 index)
{
 u32 slot = index % r->uListCount;
 LobbyRankListT* list = &r->pLists[slot];
 if (list->pColumns) { DirtyMemFree(list->pColumns, 'lrnk', r->iMemGroup); list->pColumns = 0; }
 if (list->pList) { LobbyApiListFree(r->pLobby, slot + 5, list->pList); list->pList = 0; }
 list->uCategoryIndex = (u16)-1; list->uIndexIndex = (u16)-1; list->uVariationIndex = (u16)-1;
 list->iOffset = -1; list->iRows = -1; list->iBuddyCount = -1;
}

// DecFIGS lobbyrank.c:800 records the full-width return and the rank-list owner.
static s32 _LobbyRankIsIndexMatch(LobbyRankT* pRanker, LobbyRankListT* pList,
                                  s32 iOffset, s32 iRows, const char** pBuddyList, s32 iBuddyCount)
{
    u32 uHash;
    s32 i;
    if (pRanker->uCategoryIndex != pList->uCategoryIndex)
    {
        return 0;
    }
    if (pRanker->uIndexIndex != pList->uIndexIndex)
    {
        return 0;
    }
    if (pRanker->uVariationIndex != pList->uVariationIndex)
    {
        return 0;
    }
    if (pRanker->uListIndex != pList->uListIndex)
    {
        return 0;
    }
    if (pList->iOffset != iOffset)
    {
        return 0;
    }
    if (pList->iRows != iRows)
    {
        return 0;
    }
    if (pList->iBuddyCount != iBuddyCount)
    {
        return 0;
    }
    uHash = 0;
    for (i = 0; i != iBuddyCount; ++i)
    {
        uHash = _LobbyRankHash(uHash, pBuddyList[i]);
    }
    return pList->uBuddyHash == uHash;
}

// DWARF lobbyrank.c:839, expanded in LobbyRankData (ARTIST 0x82B273D0..0x82B27428): 0 when the type is not known.
static s32 _LobbyRankColumnType(LobbyRankT* pRanker, s32 iColumn)
{
 LobbyRankListT* pList;
 LobbyRankColumnT* pColumn;
 s32 iNoType = 0;
 if (!(pRanker->eStatus & 2)) return iNoType;
 if (pRanker->eDownloadStatus == 2) return iNoType;
 pList = &pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 if (pList && (u32)iColumn >= pList->uColumnCount) return iNoType;
 pColumn = &pList->pColumns[iColumn];
 return pColumn->iType;
}

// DecFIGS lobbyrank.c:874. ARTIST 82B26F08 through 82B26F8C inlines
// the original cache key update, including the signed request-field widths.
static void _LobbyRankIndexUpdate(LobbyRankT* pRanker, LobbyRankListT* pList,
                                                s32 iOffset, s32 iRows, const char** pBuddyList, s32 iBuddyCount)
{
    s32 i;
    u32 uHash;
    pList->uCategoryIndex = (u16)(pRanker->uCategoryIndex);
    pList->uIndexIndex = (u16)(pRanker->uIndexIndex);
    pList->uVariationIndex = (u16)(pRanker->uVariationIndex);
    pList->uListIndex = (u16)(pRanker->uListIndex);
    pList->iOffset = (s16)(iOffset);
    pList->iRows = (s16)(iRows);
    pList->iBuddyCount = (s16)(iBuddyCount);
    uHash = 0;
    for (i = 0; i != iBuddyCount; ++i)
    {
        uHash = _LobbyRankHash(uHash, pBuddyList[i]);
    }
    pList->uBuddyHash = uHash;
}

LobbyRankT* LobbyRankCreate(LobbyApiRefT* pLobby, s32 iCache)
{
    s32 iMemGroup;
    RankAllocation* pAllocation;
    LobbyRankT* pRanker;
    LobbyRankListT* pLists;
    u32 i;
    (void)iCache;
    iMemGroup = DirtyMemGroupQuery();
    pAllocation = (RankAllocation*)(
        DirtyMemAlloc(sizeof(RankAllocation), 'lrnk', iMemGroup));
    if (!pAllocation || !pLobby)
    {
        return 0;
    }
    pRanker = &pAllocation->ranker;
    pLists = pAllocation->lists;
    pRanker->iMemGroup = iMemGroup;
    pRanker->pLobby = pLobby;
    pRanker->pLocalize = 0;
    pRanker->pCallback = 0;
    pRanker->uListCount = 4;
    pRanker->eStatus = 0;
    pRanker->eDownloadStatus = 0;
    pRanker->pCategories = 0;
    pRanker->uCategoryCount = 0;
    pRanker->uCategoryIndex = 0;
    pRanker->uIndexIndex = 0;
    pRanker->uVariationIndex = 0;
    pRanker->iId = 0;
    pRanker->iLastCallbackId = 0;
    pRanker->iLastError = 0;
    pRanker->pLists = pLists;
    // ARTIST 82B26488 through 82B26494 clears exactly the 11-byte view.
    memset(pRanker->strView, 0, sizeof(pRanker->strView));
    memset(pLists, 0, pRanker->uListCount * sizeof(*pLists));

    for (i = 0; i != pRanker->uListCount; ++i)
    {
        LobbyRankListT* pList = &pLists[i];
        pList->pRanker = pRanker;
        pList->uListIndex = 0xffff;
        pList->uCategoryIndex = 0xffff;
        pList->uIndexIndex = 0xffff;
        pList->uVariationIndex = 0xffff;
        pList->iOffset = -1;
        pList->iRows = -1;
        pList->iBuddyCount = -1;
    }
    pRanker->pSymTab = 0;
    pRanker->iSymCount = 0;
    return pRanker;
}

void LobbyRankDestroy(LobbyRankT* r)
{
 if (r->pLocalize) LobbyLocalizeDestroy(r->pLocalize);
 if (r->iLastCallbackId) LobbyApiCancelCB(r->pLobby, r->iLastCallbackId);
 LobbyRankFlush(r, 1);
 if (r->pCategories) DirtyMemFree(r->pCategories, 'lrnk', r->iMemGroup);
 if (r->pSymTab) DirtyMemFree(r->pSymTab, 'lrnk', r->iMemGroup);
 DirtyMemFree(r, 'lrnk', r->iMemGroup);
}

s32 LobbyRankCategoryFetch(LobbyRankT* r, const char* view, LobbyRankCallbackT* callback, void* user)
{
 char strMsg[32];
 if (strlen(view) > 11) return -4;
 if (r->eDownloadStatus == 1) return -11;
 if (r->eStatus & 1) {
  if (strcmp(view,r->strView)==0) return 0;
  r->eStatus &= ~1; DirtyMemFree(r->pCategories,'lrnk',r->iMemGroup); r->pCategories=0;
 }
 // DWARF (lobbyrank.c:1028): `char strMsg[32]` (ARTIST frame 0xA0 at 0x82B26520).
 strMsg[0]=0; TagFieldSetString(strMsg,sizeof(strMsg),"VIEW",view);
 r->pCallback=callback; r->pUserData=user; r->eDownloadStatus=1;
 if (r->iLastCallbackId) LobbyApiCancelCB(r->pLobby,r->iLastCallbackId);
 r->iLastCallbackId=LobbyApiRequestCB(r->pLobby,'cate',strMsg,_LobbyRankCategoryCb,r);
 if (r->iLastCallbackId < 0) { r->eDownloadStatus=0; return -10; }
 ds_strnzcpy(r->strView,view,11); r->iLastError=-5;
 return 0;
}

s32 LobbyRankCategoryCount(LobbyRankT* pRanker)
{
 if (!(pRanker->eStatus & 1)) return -5;
 return pRanker->uCategoryCount;
}

const char* LobbyRankCategoryName(LobbyRankT* r, s32 c, char* out, s32 len)
{
 LobbyRankCategoryT* pCategory;
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 pCategory = &r->pCategories[c];
 if (out) ds_strnzcpy(out, pCategory->pName, len);
 return pCategory->pName;
}

s32 LobbyRankIndexCount(LobbyRankT* pRanker, s32 iCategory)
{
 if (!(pRanker->eStatus & 1)) return -5;
 if (iCategory < 0 || (u32)iCategory >= pRanker->uCategoryCount) return -1;
 return pRanker->pCategories[iCategory].uIndexCount;
}

const char* LobbyRankIndexName(LobbyRankT* r, s32 c, s32 i, char* out, s32 len)
{
 LobbyRankCategoryT* pCategory;
 LobbyRankIndexT* pIndex;
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 pCategory = &r->pCategories[c];
 if (i == -100) i = r->uIndexIndex;
 else if (i < 0 || (u32)i >= pCategory->uIndexCount) return 0;
 pIndex = &pCategory->pIndices[i];
 if (out) ds_strnzcpy(out, pIndex->pName, len);
 return pIndex->pName;
}

s32 LobbyRankVariationCount(LobbyRankT* pRanker, s32 iCategory, s32 iIndex)
{
 LobbyRankCategoryT* Category;
 if (!(pRanker->eStatus & 1)) return -5;
 if (iCategory < 0 || (u32)iCategory >= pRanker->uCategoryCount) return -1;
 Category = &pRanker->pCategories[iCategory];
 if (iIndex < 0 || (u32)iIndex >= Category->uIndexCount) return -1;
 return Category->pIndices[iIndex].uVariationCount;
}

const char* LobbyRankVariationName(LobbyRankT* r, s32 c, s32 i, s32 v, char* out, s32 len)
{
 LobbyRankCategoryT* pCategory;
 LobbyRankIndexT* pIndex;
 LobbyRankVariationT* pVariation;
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 pCategory = &r->pCategories[c];
 if (i == -100) i = r->uIndexIndex;
 else if (i < 0 || (u32)i >= pCategory->uIndexCount) return 0;
 pIndex = &pCategory->pIndices[i];
 if (v == -100) v = r->uVariationIndex;
 else if (v < 0 || (u32)v >= pIndex->uVariationCount) return 0;
 pVariation = &pIndex->pVariations[v];
 if (out) ds_strnzcpy(out, pVariation->pName, len);
 return pVariation->pName;
}

s32 LobbyRankVariationUserType(LobbyRankT* r, s32 c, s32 i, s32 v)
{
 LobbyRankCategoryT* category;
 LobbyRankIndexT* index;
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 category = &r->pCategories[c];
 if (i == -100) i = r->uIndexIndex;
 else if (i < 0 || (u32)i >= category->uIndexCount) return 0;
 index = &category->pIndices[i];
 if (v == -100) v = r->uVariationIndex;
 else if (v < 0 || (u32)v >= index->uVariationCount) return 0;
 return index->pVariations[v].iUserType;
}

// DWARF (lobbyrank.c:1467-1469): locals pCategory, pIndex, pVariation.
s32 LobbyRankSelect(LobbyRankT* r, s32 category, s32 index, s32 variation)
{
 LobbyRankCategoryT* pCategory;
 LobbyRankIndexT* pIndex;
 LobbyRankVariationT* pVariation;
 if (category == -90) {
  if (index < 0) return -2;
  if (variation < 0) return -3;
  r->uListIndex = 0;
 } else {
  if ((category = _LobbyRankSelectIndex(r, r->uCategoryIndex, category, r->uCategoryCount)) < 0) return -1;
  pCategory = &r->pCategories[category];
  if ((index = _LobbyRankSelectIndex(r, r->uIndexIndex, index, pCategory->uIndexCount)) < 0) return -2;
  pIndex = &pCategory->pIndices[index];
  if ((variation = _LobbyRankSelectIndex(r, r->uVariationIndex, variation, pIndex->uVariationCount)) < 0) return -3;
  pVariation = &pIndex->pVariations[variation];
  r->uListIndex = pVariation->uListIndex;
 }
 r->uCategoryIndex=category; r->uIndexIndex=index; r->uVariationIndex=variation;
 r->uCurrentScrollColumn=0; r->uCurrentScrollRow=0;
 r->eStatus |= 2; r->eDownloadStatus &= ~2;
 return 0;
}

void LobbyRankFlush(LobbyRankT* r, s32 all)
{
 u32 i;
 if (!(r->eStatus & 2)) return;
 if (all) { for (i=0; i!=r->uListCount; ++i) _LobbyRankFlushList(r, i); }
 else _LobbyRankFlushList(r, r->uListIndex);
}

s32 LobbyRankParm(LobbyRankT* r, s32 index, s32* data)
{
 LobbyRankVariationT* variation;
 if (!(r->eStatus & 2)) return -6;
 if (r->uCategoryIndex == (u32)-90) return -2;
 variation = &r->pCategories[r->uCategoryIndex].pIndices[r->uIndexIndex].pVariations[r->uVariationIndex];
 if ((u32)index >= variation->uParamCount) return -2;
 *data = variation->uParams[index];
 return 0;
}

s32 LobbyRankFetch(LobbyRankT* pRanker, s32 iTimeout, s32 iOffset, s32 iRows,
                               const char** pBuddyList, s32 iBuddyCount,
                               LobbyRankCallbackT* pCallback, void* pUserData)
{
    s32 i;
    char strMsg[1824];
    u32 uChannel;
    LobbyRankListT* pList;
    (void)iTimeout;
    if (!(pRanker->eStatus & 2))
    {
        return -6;
    }
    if (!pRanker->pLocalize)
    {
        u32 uLocality = 'enUS';
        LobbyApiUserT* pUser = LobbyApiGetUserInfo(pRanker->pLobby, 0);
        if (pUser)
        {
            uLocality = pUser->uLocality;
        }
        DirtyMemGroupEnter(pRanker->iMemGroup);
        pRanker->pLocalize = LobbyLocalizeCreate(uLocality, 0);
        DirtyMemGroupLeave();
    }

    // ARTIST 82B26D08 initializes the 1824-byte Xbox 360 request before the cache lookup.
    strMsg[0] = 0;
    uChannel = pRanker->uListIndex % pRanker->uListCount;
    pList = &pRanker->pLists[uChannel];
    if (_LobbyRankIsIndexMatch(pRanker, pList, iOffset, iRows, pBuddyList, iBuddyCount))
    {
        if (pCallback)
        {
            LobbyApiMsgT Msg;
            Msg.code = 0;
            Msg.pData = 0;
            Msg.kind = 'list';
            pCallback(pRanker, &Msg, pUserData);
        }
        return 0;
    }

    uChannel += 5;
    TagFieldSetNumber(strMsg, sizeof(strMsg), "CHAN", uChannel);
    TagFieldSetString(strMsg, sizeof(strMsg), "VIEW", pRanker->strView);
    TagFieldSetNumber(strMsg, sizeof(strMsg), "CI", pRanker->uCategoryIndex);
    TagFieldSetNumber(strMsg, sizeof(strMsg), "II", pRanker->uIndexIndex);
    TagFieldSetNumber(strMsg, sizeof(strMsg), "VI", pRanker->uVariationIndex);
    TagFieldSetNumber(strMsg, sizeof(strMsg), "SEQN", ++pRanker->iId);
    TagFieldSetNumber(strMsg, sizeof(strMsg), "COLS", 1);
    pList->iId = pRanker->iId;
    if (iOffset == -89)
    {
        TagFieldSetString(strMsg, sizeof(strMsg), "FIND", "#");
    }
    else if (iBuddyCount == 1)
    {
        if (iOffset == -93)
        {
            const char* pName = *pBuddyList;
            if (*pName == 0)
            {
                pName = "$";
            }
            TagFieldSetString(strMsg, sizeof(strMsg), "FIND", pName);
            if (iRows >= 0)
            {
                TagFieldSetNumber(strMsg, sizeof(strMsg), "RANGE", iRows);
            }
        }
    }
    else if (iBuddyCount <= 0)
    {
        if (iRows >= 0)
        {
            TagFieldSetNumber(strMsg, sizeof(strMsg), "RANGE", iRows);
        }
        TagFieldSetNumber(strMsg, sizeof(strMsg), "START", iOffset);
    }

    TagFieldPrintf(strMsg, sizeof(strMsg), "~BUDDIES=");
    for (i = 0; i != iBuddyCount; ++i)
    {
        const char* pBuddy = pBuddyList[i];
        if (*pBuddy == 0)
        {
            pBuddy = "$";
        }
        TagFieldPrintf(strMsg, sizeof(strMsg), ",%s", pBuddy);
    }
    _LobbyRankIndexUpdate(pRanker, pList, iOffset, iRows, pBuddyList, iBuddyCount);
    pRanker->pCallback = pCallback;
    pRanker->pUserData = pUserData;
    pRanker->eDownloadStatus = 2;
    if (pRanker->iLastCallbackId)
    {
        LobbyApiCancelCB(pRanker->pLobby, pRanker->iLastCallbackId);
    }
    if (pList->pList)
    {
        LobbyApiListFree(pRanker->pLobby, uChannel, pList->pList);
        pList->pList = 0;
    }
    pRanker->iLastCallbackId = LobbyApiRequestCB(pRanker->pLobby, 'snap', strMsg, _LobbyRankSnapCb, pRanker);
    if (pRanker->iLastCallbackId < 0)
    {
        pRanker->eDownloadStatus = 0;
        return -10;
    }
    return 0;
}

s32 LobbyRankColumnCount(LobbyRankT* pRanker)
{
 if (!(pRanker->eStatus & 2)) return -6;
 if (pRanker->eDownloadStatus == 2) return -6;
 return pRanker->pLists[pRanker->uListIndex % pRanker->uListCount].uColumnCount;
}

s32 LobbyRankColumnWidth(LobbyRankT* pRanker, s32 iColumn)
{
 LobbyRankListT* List;
 if (!(pRanker->eStatus & 2)) return -6;
 if (pRanker->eDownloadStatus == 2) return -6;
 List = &pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 if ((u32)iColumn >= List->uColumnCount) return -12;
 return List->pColumns[iColumn].uWidth;
}

s32 LobbyRankColumnType(LobbyRankT* pRanker, s32 iColumn)
{
 LobbyRankListT* List;
 if (!(pRanker->eStatus & 2)) return 0;
 if (pRanker->eDownloadStatus == 2) return 0;
 List = &pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 if ((u32)iColumn >= List->uColumnCount) return 0;
 return List->pColumns[iColumn].iType;
}

s32 LobbyRankColumnStyle(LobbyRankT* r, s32 col)
{
 LobbyRankListT* list;
 if (!(r->eStatus & 2)) return 0;
 if (r->eDownloadStatus == 2) return 0;
 list = &r->pLists[r->uListIndex % r->uListCount];
 if ((u32)col >= list->uColumnCount) return 0;
 return list->pColumns[col].iStyle;
}

const char* LobbyRankColumnName(LobbyRankT* r, s32 col, char* out, s32 len)
{
 LobbyRankListT* list;
 const char* name;
 if (!(r->eStatus & 2)) return 0;
 list = &r->pLists[r->uListIndex % r->uListCount];
 if ((u32)col >= list->uColumnCount) return 0;
 name = list->pColumns[col].strName;
 if (out) ds_strnzcpy(out, name, len);
 return name;
}

// DWARF (lobbyrank.c:2080-2082): locals pList, pRow, iAttrib. ARTIST 0x82B2724C clears
// iAttrib up front, then ORs in the two flag bits (0x82B272B4, 0x82B272C0).
s32 LobbyRankRowAttrib(LobbyRankT* r, s32 row, s32* attrib)
{
 LobbyRankListT* pList;
 LobbyApiRankT* pRow;
 s32 iAttrib = 0;
 if (!(r->eStatus & 2)) return -6;
 if (r->eDownloadStatus == 2) return -6;
 pList = &r->pLists[r->uListIndex % r->uListCount];
 if ((pRow = (LobbyApiRankT*)(DispListIndex(pList->pList, row))) == 0) return -13;
 if (pRow->uFlags & 1) iAttrib = 1;
 if (pRow->uFlags & 4) iAttrib |= 4;
 *attrib = iAttrib;
 return 0;
}

s32 LobbyRankRowCount(LobbyRankT* r)
{
 if (!(r->eStatus & 2)) return -6;
 if (r->eDownloadStatus == 2) return -6;
 return DispListCount(r->pLists[r->uListIndex % r->uListCount].pList);
}

// ARTIST 0x82B27338; PS3 lines 2165..2239.
const char* LobbyRankData(LobbyRankT* pRanker, s32 iColumn, s32 iRow, char* pBuffer, s32 iBuflen)
{
 LobbyRankListT* pList;
 LobbyApiRankT* pRow;
 if (!(pRanker->eStatus & 2)) return 0;
 pList = &pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 pRow = (LobbyApiRankT*)(DispListIndex(pList->pList, iRow));
 if (!pRow) return 0;
 switch (iColumn)
 {
 case -1:
  ds_snzprintf(pBuffer, iBuflen, "%d", pRow->rank);
  break;
 case -2:
  ds_snzprintf(pBuffer, iBuflen, "%d", pRow->pts);
  break;
 case -3:
  ds_strnzcpy(pBuffer, pRow->name, iBuflen);
  break;
 default:
 {
  s32 iType; // DWARF lobbyrank.c:2194
  char strTemp[1025];
  if (iBuflen > (s32)sizeof(strTemp) - 1) iBuflen = sizeof(strTemp) - 1;
  if ((u32)iColumn >= pList->uColumnCount) return 0;
  iType = _LobbyRankColumnType(pRanker, iColumn);
  if (iType == 0 || iType == '~raw') // ~raw
   TagFieldGetDelim(pRow->stat, pBuffer, iBuflen, "", iColumn, ',');
  else if (iType == '~rnk') // ~rnk
  {
   ds_snzprintf(strTemp, iBuflen, "%d", pRow->rank);
   LobbyLocalizeData(pRanker->pLocalize, '~num', pBuffer, iBuflen, strTemp);
  }
  else if (iType == '~pts') // ~pts
  {
   ds_snzprintf(strTemp, iBuflen, "%d", pRow->pts);
   LobbyLocalizeData(pRanker->pLocalize, '~num', pBuffer, iBuflen, strTemp);
  }
  else if (iType == '~nam') // ~nam
   LobbyLocalizeData(pRanker->pLocalize, '~str', pBuffer, iBuflen, pRow->name);
  else
  {
   TagFieldGetDelim(pRow->stat, strTemp, iBuflen, "", iColumn, ',');
   LobbyLocalizeData(pRanker->pLocalize, iType, pBuffer, iBuflen, strTemp);
  }
  break;
 }
 }
 return pBuffer;
}

s32 LobbyRankCancelCB(LobbyRankT* r)
{
 u32 i;
 r->pCallback = 0; r->eDownloadStatus = 0; r->pUserData = 0;
 for (i=0; i!=r->uListCount; ++i) _LobbyRankFlushList(r, i);
 return LobbyApiCancelCB(r->pLobby, r->iLastCallbackId);
}
