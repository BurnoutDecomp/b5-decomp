// DirtySDK 5.5.3 native rank state: DecFIGS names, ARTIST PPC32 offsets.

#include "lobbyrank.h"
#include <stddef.h>
#include <string.h>
struct LobbyLocalizeT;
struct LobbyRankVariationT { const char* pName; u32 uListIndex; s32 uParams[8]; u32 uParamCount; s32 iUserType; };
struct LobbyRankIndexT { const char* pName; LobbyRankVariationT* pVariations; u32 uVariationCount; };
struct LobbyRankCategoryT { const char* pName; LobbyRankIndexT* pIndices; u32 uIndexCount; };
struct LobbyRankColumnT { char strName[32]; char strDesc[64]; char strParam[32]; u32 uWidth; s32 iType; s32 iStyle; };
struct LobbyRankListT {
 LobbyRankT* pRanker; char strName[32]; LobbyRankColumnT* pColumns; DispListRef* pList; s32 iId;
 char strParams[64]; LobbyRankIndexT Index; u16 uColumnCount; u16 uExpectedRowCount;
 u16 uFixedColumnCount; u16 uCategoryIndex; u32 uBuddyHash; u16 uIndexIndex;
 u16 uVariationIndex; u16 uListIndex; s16 iOffset; s16 iRows; s16 iBuddyCount;
};
struct LobbyRankT {
 LobbyApiRefT* pLobby; LobbyLocalizeT* pLocalize; s32 iMemGroup; char strView[11];
 LobbyRankCallbackT* pCallback; void* pUserData; s32 eStatus; s32 eDownloadStatus;
 LobbyRankCategoryT* pCategories; LobbyRankListT* pLists; u32 uListCount; u32 uCategoryCount;
 u32 uCategoryIndex; u32 uIndexIndex; u32 uVariationIndex; u32 uListIndex; s32 iId;
 s32 iLastCallbackId; s32 iLastError; u16 uCurrentScrollColumn; u16 uCurrentScrollRow;
 char* pSymTab; s32 iSymCount;
};
typedef char RankCategorySize[(sizeof(LobbyRankCategoryT)==12)?1:-1];
typedef char RankIndexSize[(sizeof(LobbyRankIndexT)==12)?1:-1];
typedef char RankListSize[(sizeof(LobbyRankListT)==0x94)?1:-1];
typedef char RankColumnSize[(sizeof(LobbyRankColumnT)==0x8c)?1:-1];
typedef char RankStatusOffset[(offsetof(LobbyRankT,eStatus)==0x20)?1:-1];
typedef char RankListOffset[(offsetof(LobbyRankT,pLists)==0x2c)?1:-1];
typedef char RankColumnCountOffset[(offsetof(LobbyRankListT,uColumnCount)==0x7c)?1:-1];

extern "C" s32 LobbyRankCategoryCount(LobbyRankT* pRanker)
{
 if (!(pRanker->eStatus & 1)) return -5;
 return pRanker->uCategoryCount;
}
extern "C" s32 LobbyRankIndexCount(LobbyRankT* pRanker, s32 iCategory)
{
 if (!(pRanker->eStatus & 1)) return -5;
 if (iCategory < 0 || (u32)iCategory >= pRanker->uCategoryCount) return -1;
 return pRanker->pCategories[iCategory].uIndexCount;
}
extern "C" s32 LobbyRankVariationCount(LobbyRankT* pRanker, s32 iCategory, s32 iIndex)
{
 if (!(pRanker->eStatus & 1)) return -5;
 if (iCategory < 0 || (u32)iCategory >= pRanker->uCategoryCount) return -1;
 const LobbyRankCategoryT& Category = pRanker->pCategories[iCategory];
 if (iIndex < 0 || (u32)iIndex >= Category.uIndexCount) return -1;
 return Category.pIndices[iIndex].uVariationCount;
}
extern "C" s32 LobbyRankColumnCount(LobbyRankT* pRanker)
{
 if (!(pRanker->eStatus & 2)) return -6;
 if (pRanker->eDownloadStatus == 2) return -6;
 return pRanker->pLists[pRanker->uListIndex % pRanker->uListCount].uColumnCount;
}
extern "C" s32 LobbyRankColumnWidth(LobbyRankT* pRanker, s32 iColumn)
{
 if (!(pRanker->eStatus & 2)) return -6;
 if (pRanker->eDownloadStatus == 2) return -6;
 const LobbyRankListT& List = pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 if ((u32)iColumn >= List.uColumnCount) return -12;
 return List.pColumns[iColumn].uWidth;
}
extern "C" s32 LobbyRankColumnType(LobbyRankT* pRanker, s32 iColumn)
{
 if (!(pRanker->eStatus & 2)) return 0;
 if (pRanker->eDownloadStatus == 2) return 0;
 const LobbyRankListT& List = pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 if ((u32)iColumn >= List.uColumnCount) return 0;
 return List.pColumns[iColumn].iType;
}

// ARTIST calls the platform bounded copy even when returning the internal string.
extern "C" char* ds_strnzcpy(char*, const char*, s32);
extern "C" const char* LobbyRankCategoryName(LobbyRankT* r, s32 c, char* out, s32 len)
{
 LobbyRankCategoryT* pCategory;
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 pCategory = &r->pCategories[c];
 if (out) ds_strnzcpy(out, pCategory->pName, len);
 return pCategory->pName;
}
extern "C" const char* LobbyRankIndexName(LobbyRankT* r, s32 c, s32 i, char* out, s32 len)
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
extern "C" const char* LobbyRankVariationName(LobbyRankT* r, s32 c, s32 i, s32 v, char* out, s32 len)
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
extern "C" s32 LobbyRankVariationUserType(LobbyRankT* r, s32 c, s32 i, s32 v)
{
 if (!(r->eStatus & 1)) return 0;
 if (c == -100) c = r->uCategoryIndex;
 else if (c < 0 || (u32)c >= r->uCategoryCount) return 0;
 const LobbyRankCategoryT& category = r->pCategories[c];
 if (i == -100) i = r->uIndexIndex;
 else if (i < 0 || (u32)i >= category.uIndexCount) return 0;
 const LobbyRankIndexT& index = category.pIndices[i];
 if (v == -100) v = r->uVariationIndex;
 else if (v < 0 || (u32)v >= index.uVariationCount) return 0;
 return index.pVariations[v].iUserType;
}
extern "C" s32 LobbyRankColumnStyle(LobbyRankT* r, s32 col)
{
 if (!(r->eStatus & 2)) return 0;
 if (r->eDownloadStatus == 2) return 0;
 const LobbyRankListT& list = r->pLists[r->uListIndex % r->uListCount];
 if ((u32)col >= list.uColumnCount) return 0;
 return list.pColumns[col].iStyle;
}
extern "C" const char* LobbyRankColumnName(LobbyRankT* r, s32 col, char* out, s32 len)
{
 if (!(r->eStatus & 2)) return 0;
 const LobbyRankListT& list = r->pLists[r->uListIndex % r->uListCount];
 if ((u32)col >= list.uColumnCount) return 0;
 const char* name = list.pColumns[col].strName;
 if (out) ds_strnzcpy(out, name, len);
 return name;
}
extern "C" s32 LobbyRankParm(LobbyRankT* r, s32 index, s32* data)
{
 if (!(r->eStatus & 2)) return -6;
 if (r->uCategoryIndex == (u32)-90) return -2;
 const LobbyRankVariationT& variation = r->pCategories[r->uCategoryIndex].pIndices[r->uIndexIndex].pVariations[r->uVariationIndex];
 if ((u32)index >= variation.uParamCount) return -2;
 *data = variation.uParams[index];
 return 0;
}
extern "C" s32 LobbyRankRowCount(LobbyRankT* r)
{
 if (!(r->eStatus & 2)) return -6;
 if (r->eDownloadStatus == 2) return -6;
 return DispListCount(r->pLists[r->uListIndex % r->uListCount].pList);
}

#include "dirtymem.h"
extern "C" LobbyLocalizeT* LobbyLocalizeDestroy(LobbyLocalizeT*);
typedef char RankRowFlagsOffset[(offsetof(LobbyApiRankT,uFlags)==8)?1:-1];
// DWARF (lobbyrank.c:2080-2082): locals pList, pRow, iAttrib. ARTIST 0x82B2724C clears
// iAttrib up front, then ORs in the two flag bits (0x82B272B4, 0x82B272C0).
extern "C" s32 LobbyRankRowAttrib(LobbyRankT* r, s32 row, s32* attrib)
{
 LobbyRankListT* pList;
 LobbyApiRankT* pRow;
 s32 iAttrib = 0;
 if (!(r->eStatus & 2)) return -6;
 if (r->eDownloadStatus == 2) return -6;
 pList = &r->pLists[r->uListIndex % r->uListCount];
 if ((pRow = static_cast<LobbyApiRankT*>(DispListIndex(pList->pList, row))) == 0) return -13;
 if (pRow->uFlags & 1) iAttrib = 1;
 if (pRow->uFlags & 4) iAttrib |= 4;
 *attrib = iAttrib;
 return 0;
}
static void RankFlushList(LobbyRankT* r, u32 index)
{
 u32 slot = index % r->uListCount;
 LobbyRankListT& list = r->pLists[slot];
 if (list.pColumns) { DirtyMemFree(list.pColumns, 1819438699, r->iMemGroup); list.pColumns = 0; }
 if (list.pList) { LobbyApiListFree(r->pLobby, slot + 5, list.pList); list.pList = 0; }
 list.uCategoryIndex = (u16)-1; list.uIndexIndex = (u16)-1; list.uVariationIndex = (u16)-1;
 list.iOffset = -1; list.iRows = -1; list.iBuddyCount = -1;
}
extern "C" void LobbyRankFlush(LobbyRankT* r, s32 all)
{
 if (!(r->eStatus & 2)) return;
 if (all) { for (u32 i=0; i!=r->uListCount; ++i) RankFlushList(r, i); }
 else RankFlushList(r, r->uListIndex);
}
extern "C" s32 LobbyRankCancelCB(LobbyRankT* r)
{
 r->pCallback = 0; r->eDownloadStatus = 0; r->pUserData = 0;
 for (u32 i=0; i!=r->uListCount; ++i) RankFlushList(r, i);
 return LobbyApiCancelCB(r->pLobby, r->iLastCallbackId);
}
extern "C" void LobbyRankDestroy(LobbyRankT* r)
{
 if (r->pLocalize) LobbyLocalizeDestroy(r->pLocalize);
 if (r->iLastCallbackId) LobbyApiCancelCB(r->pLobby, r->iLastCallbackId);
 LobbyRankFlush(r, 1);
 if (r->pCategories) DirtyMemFree(r->pCategories, 1819438699, r->iMemGroup);
 if (r->pSymTab) DirtyMemFree(r->pSymTab, 1819438699, r->iMemGroup);
 DirtyMemFree(r, 1819438699, r->iMemGroup);
}
// ARTIST 0x82B261E0 (unnamed in the export set; DWARF lobbyrank.c:709 declares it
// with the ranker first): LobbyRankSelect passes the ranker in r3 (0x82B26AA0).
static s32 RankSelectIndex(LobbyRankT* pRanker, u32 oldIndex, s32 requested, u32 count)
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
// DWARF (lobbyrank.c:1467-1469): locals pCategory, pIndex, pVariation.
extern "C" s32 LobbyRankSelect(LobbyRankT* r, s32 category, s32 index, s32 variation)
{
 LobbyRankCategoryT* pCategory;
 LobbyRankIndexT* pIndex;
 LobbyRankVariationT* pVariation;
 if (category == -90) {
  if (index < 0) return -2;
  if (variation < 0) return -3;
  r->uListIndex = 0;
 } else {
  if ((category = RankSelectIndex(r, r->uCategoryIndex, category, r->uCategoryCount)) < 0) return -1;
  pCategory = &r->pCategories[category];
  if ((index = RankSelectIndex(r, r->uIndexIndex, index, pCategory->uIndexCount)) < 0) return -2;
  pIndex = &pCategory->pIndices[index];
  if ((variation = RankSelectIndex(r, r->uVariationIndex, variation, pIndex->uVariationCount)) < 0) return -3;
  pVariation = &pIndex->pVariations[variation];
  r->uListIndex = pVariation->uListIndex;
 }
 r->uCategoryIndex=category; r->uIndexIndex=index; r->uVariationIndex=variation;
 r->uCurrentScrollColumn=0; r->uCurrentScrollRow=0;
 r->eStatus |= 2; r->eDownloadStatus &= ~2;
 return 0;
}

#include "lobbytagfield.h"
#include "platform.h"
extern "C" s32 LobbyLocalizeData(LobbyLocalizeT*, s32, char*, s32, const char*);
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
// ARTIST 0x82B27338; PS3 lines 2165..2239.
extern "C" const char* LobbyRankData(LobbyRankT* pRanker, s32 iColumn, s32 iRow, char* pBuffer, s32 iBuflen)
{
 LobbyRankListT* pList;
 LobbyApiRankT* pRow;
 if (!(pRanker->eStatus & 2)) return 0;
 pList = &pRanker->pLists[pRanker->uListIndex % pRanker->uListCount];
 pRow = static_cast<LobbyApiRankT*>(DispListIndex(pList->pList, iRow));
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
  if (iType == 0 || iType == 0x7e726177) // ~raw
   TagFieldGetDelim(pRow->stat, pBuffer, iBuflen, "", iColumn, ',');
  else if (iType == 0x7e726e6b) // ~rnk
  {
   ds_snzprintf(strTemp, iBuflen, "%d", pRow->rank);
   LobbyLocalizeData(pRanker->pLocalize, 0x7e6e756d, pBuffer, iBuflen, strTemp);
  }
  else if (iType == 0x7e707473) // ~pts
  {
   ds_snzprintf(strTemp, iBuflen, "%d", pRow->pts);
   LobbyLocalizeData(pRanker->pLocalize, 0x7e6e756d, pBuffer, iBuflen, strTemp);
  }
  else if (iType == 0x7e6e616d) // ~nam
   LobbyLocalizeData(pRanker->pLocalize, 0x7e737472, pBuffer, iBuflen, pRow->name);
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

// ARTIST 82B263F8: one allocation holds the 0x60-byte ranker and four lists.
struct RankAllocation { LobbyRankT ranker; LobbyRankListT lists[4]; };
typedef char RankAllocationSize[(sizeof(RankAllocation)==0x2b0)?1:-1];
typedef char RankAllocationListOffset[(offsetof(RankAllocation,lists)==0x60)?1:-1];
extern "C" LobbyRankT* LobbyRankCreate(LobbyApiRefT* pLobby, s32 iCache)
{
    (void)iCache;
    const s32 iMemGroup = DirtyMemGroupQuery();
    RankAllocation* pAllocation = static_cast<RankAllocation*>(
        DirtyMemAlloc(sizeof(RankAllocation), 1819438699, iMemGroup));
    if (!pAllocation || !pLobby)
    {
        return 0;
    }
    LobbyRankT* pRanker = &pAllocation->ranker;
    LobbyRankListT* pLists = pAllocation->lists;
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

    for (u32 i = 0; i != pRanker->uListCount; ++i)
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

#include "dirtylib.h"
// DecFIGS lobbyrank.c:486 declares the display-list callback and its unsigned row count.
static void _LobbyRankDispListCb(LobbyApiRefT*, LobbyApiMsgT*, void* pUserData)
{
    LobbyRankListT* pList = static_cast<LobbyRankListT*>(pUserData);
    LobbyRankT* pRanker = pList->pRanker;
    const u32 uUserCount = static_cast<u32>(DispListCount(pList->pList));
    if (uUserCount == pList->uExpectedRowCount)
    {
        pList->iId = -1;
        if (pRanker->pCallback)
        {
            LobbyApiMsgT Msg;
            Msg.kind = 0x6c697374;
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
 LobbyRankT* pRanker=static_cast<LobbyRankT*>(pUserData);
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
  if (pMsg->code == 0x69706572) pRanker->iLastError=-7;
  else if (pMsg->code == 0x73747274) pRanker->iLastError=-7;
  else if (pMsg->code == 0x74696d65) pRanker->iLastError=-8;
  else if (pMsg->code == 0x756c7374) pRanker->iLastError=-7;
  else pRanker->iLastError=-7;
 } else {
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
  if (pList->pColumns) { DirtyMemFree(pList->pColumns,1819438699,pRanker->iMemGroup); pList->pColumns=0; }
  if (!pList->pColumns) {
   pList->pColumns=static_cast<LobbyRankColumnT*>(DirtyMemAlloc(sizeof(LobbyRankColumnT)*pList->uColumnCount,1819438699,pRanker->iMemGroup));
   if (!pList->pColumns) { pRanker->iLastError=-7; goto error; }
  }
  for (i=0; i!=pList->uColumnCount; ++i) {
   pColumn=&pList->pColumns[i];
   ds_snzprintf(strTag,sizeof(strTag),"CN%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strName,sizeof(pColumn->strName),"");
   ds_snzprintf(strTag,sizeof(strTag),"CD%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strDesc,sizeof(pColumn->strDesc),"");
   ds_snzprintf(strTag,sizeof(strTag),"CP%d",i); TagFieldGetString(TagFieldFind(pMsg->pData,strTag),pColumn->strParam,sizeof(pColumn->strParam),"");
   ds_snzprintf(strTag,sizeof(strTag),"CW%d",i); pColumn->uWidth=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),56);
   ds_snzprintf(strTag,sizeof(strTag),"CT%d",i); pColumn->iType=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),0);
   ds_snzprintf(strTag,sizeof(strTag),"CS%d",i); pColumn->iStyle=TagFieldGetNumber(TagFieldFind(pMsg->pData,strTag),0);
  }
  pRanker->iLastError=0;
  if (pList->uExpectedRowCount) return;
  pList->iId=-1;
 }
error:
 if (pRanker->pCallback) { pMsg->kind=0x6c697374; pMsg->code=pRanker->iLastError; pRanker->pCallback(pRanker,pMsg,pRanker->pUserData); }
}

extern "C" LobbyApiUserT* LobbyApiGetUserInfo(LobbyApiRefT*, const char*);
extern "C" LobbyLocalizeT* LobbyLocalizeCreate(u32, s32);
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

// DecFIGS lobbyrank.c:800 records the full-width return and the rank-list owner.
static s32 _LobbyRankIsIndexMatch(LobbyRankT* pRanker, LobbyRankListT* pList,
                                  s32 iOffset, s32 iRows, const char** pBuddyList, s32 iBuddyCount)
{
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
    u32 uHash = 0;
    for (s32 i = 0; i != iBuddyCount; ++i)
    {
        uHash = _LobbyRankHash(uHash, pBuddyList[i]);
    }
    return pList->uBuddyHash == uHash;
}

// DecFIGS lobbyrank.c:874. ARTIST 82B26F08 through 82B26F8C inlines
// the original cache key update, including the signed request-field widths.
static void _LobbyRankIndexUpdate(LobbyRankT* pRanker, LobbyRankListT* pList,
                                                s32 iOffset, s32 iRows, const char** pBuddyList, s32 iBuddyCount)
{
    s32 i;
    pList->uCategoryIndex = static_cast<u16>(pRanker->uCategoryIndex);
    pList->uIndexIndex = static_cast<u16>(pRanker->uIndexIndex);
    pList->uVariationIndex = static_cast<u16>(pRanker->uVariationIndex);
    pList->uListIndex = static_cast<u16>(pRanker->uListIndex);
    pList->iOffset = static_cast<s16>(iOffset);
    pList->iRows = static_cast<s16>(iRows);
    pList->iBuddyCount = static_cast<s16>(iBuddyCount);
    u32 uHash = 0;
    for (i = 0; i != iBuddyCount; ++i)
    {
        uHash = _LobbyRankHash(uHash, pBuddyList[i]);
    }
    pList->uBuddyHash = uHash;
}

extern "C" s32 LobbyRankFetch(LobbyRankT* pRanker, s32 iTimeout, s32 iOffset, s32 iRows,
                               const char** pBuddyList, s32 iBuddyCount,
                               LobbyRankCallbackT* pCallback, void* pUserData)
{
    s32 i;
    (void)iTimeout;
    if (!(pRanker->eStatus & 2))
    {
        return -6;
    }
    if (!pRanker->pLocalize)
    {
        u32 uLocality = 0x656e5553;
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
    char strMsg[1824];
    strMsg[0] = 0;
    u32 uChannel = pRanker->uListIndex % pRanker->uListCount;
    LobbyRankListT* pList = &pRanker->pLists[uChannel];
    if (_LobbyRankIsIndexMatch(pRanker, pList, iOffset, iRows, pBuddyList, iBuddyCount))
    {
        if (pCallback)
        {
            LobbyApiMsgT Msg;
            Msg.code = 0;
            Msg.pData = 0;
            Msg.kind = 0x6c697374;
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
    pRanker->iLastCallbackId = LobbyApiRequestCB(pRanker->pLobby, 0x736e6170, strMsg, _LobbyRankSnapCb, pRanker);
    if (pRanker->iLastCallbackId < 0)
    {
        pRanker->eDownloadStatus = 0;
        return -10;
    }
    return 0;
}

#include <stdlib.h>
static const char* _LobbyRankFindSymbol(LobbyRankT* r, s32 index)
{
 if (!r->pSymTab || index < 0 || index >= r->iSymCount) return "$unknown$";
 const char* value=r->pSymTab;
 while (index-- > 0) value += strlen(value)+1;
 return value;
}
static void _LobbyRankCategoryCb(LobbyApiRefT*, LobbyApiMsgT* msg, void* user)
{
 LobbyRankT* r=static_cast<LobbyRankT*>(user);
 r->iLastCallbackId=0;
 if (r->eDownloadStatus != 1) return;
 r->eDownloadStatus=0;
 if (msg->code) {
  r->iLastError=msg->code==0x74696d65 ? -8 : msg->code==0x75766977 ? -4 : -7;
  if (r->pCallback) { msg->code=r->iLastError; r->pCallback(r,msg,r->pUserData); }
  return;
 }
 s32 space=TagFieldGetNumber(TagFieldFind(msg->pData,"SS"),0);
 if (space) {
  r->pSymTab=static_cast<char*>(DirtyMemAlloc(space,1819438699,r->iMemGroup));
  if (!r->pSymTab) {
   r->iLastError=-9; if (r->pCallback) { msg->code=-9; r->pCallback(r,msg,r->pUserData); } return;
  }
  char* target=r->pSymTab; s32 count=0; const char* symbols=TagFieldFind(msg->pData,"SYMS");
  if (symbols) {
   for (;;) { s32 n=TagFieldGetDelim(symbols,target,space,0,count,','); if (n<0) break; ++count; space-=n+1; target+=n+1; }
  } else {
   for (;;) { const char* item=TagFieldFindIdx(msg->pData,"",count); if (!item) break; s32 n=TagFieldGetString(item,target,space,""); ++count; space-=n+1; target+=n+1; }
  }
  r->iSymCount=count;
 } else { r->pSymTab=0; r->iSymCount=0; }
 u32 categories=TagFieldGetNumber(TagFieldFind(msg->pData,"CC"),1);
 u32 indices=TagFieldGetNumber(TagFieldFind(msg->pData,"IC"),1);
 u32 variations=TagFieldGetNumber(TagFieldFind(msg->pData,"VC"),1);
 LobbyRankCategoryT* category=static_cast<LobbyRankCategoryT*>(DirtyMemAlloc(12*(4*variations+indices+categories),1819438699,r->iMemGroup));
 if (!category) { r->iLastError=-9; if (r->pCallback) { msg->code=-9; r->pCallback(r,msg,r->pUserData); } return; }
 r->pCategories=category; r->uCategoryCount=categories;
 LobbyRankIndexT* index=reinterpret_cast<LobbyRankIndexT*>(category+categories);
 LobbyRankVariationT* variation=reinterpret_cast<LobbyRankVariationT*>(index+indices);
 const char* records=TagFieldFind(msg->pData,"R"); const char* types=TagFieldFind(msg->pData,"U");
 char value[64]; s32 field=0, typeField=1; u32 params=0; u32 state=0;
 while (TagFieldGetDelim(records,value,sizeof(value),"",field,',') > 0 && value[0]) {
  bool variationDone=false;
  switch (state) {
   case 0: category->pName=_LobbyRankFindSymbol(r,atoi(value)); state=1; break;
   case 1: indices=atoi(value); category->pIndices=index; category->uIndexCount=indices; state=2; break;
   case 2: index->pName=_LobbyRankFindSymbol(r,atoi(value)); state=3; break;
   case 3: variations=atoi(value); index->pVariations=variation; index->uVariationCount=variations; state=4; break;
   case 4: variation->pName=_LobbyRankFindSymbol(r,atoi(value)); state=5; break;
   case 5: variation->uListIndex=atoi(value); state=6; break;
   case 6: variation->uParamCount=atoi(value); params=0; variationDone=(variation->uParamCount==0); state=7; break;
   case 7: variation->uParams[params++]=atoi(value); variationDone=(params==variation->uParamCount); break;
  }
  if (variationDone) {
   if (types) { char type[16]; TagFieldGetDelim(types,type,sizeof(type),"",typeField++,','); variation->iUserType=*type ? TagFieldGetToken(type,0) : 0; }
   ++variation;
   if (--variations) state=4;
   else { ++index; if (--indices) state=2; else { ++category; if (--categories) state=0; else { r->eStatus |= 1; if (r->pCallback) r->pCallback(r,msg,r->pUserData); return; } } }
  }
  ++field;
 }
}
extern "C" s32 LobbyRankCategoryFetch(LobbyRankT* r, const char* view, LobbyRankCallbackT* callback, void* user)
{
 if (strlen(view) > 11) return -4;
 if (r->eDownloadStatus == 1) return -11;
 if (r->eStatus & 1) {
  if (strcmp(view,r->strView)==0) return 0;
  r->eStatus &= ~1; DirtyMemFree(r->pCategories,1819438699,r->iMemGroup); r->pCategories=0;
 }
 // DWARF (lobbyrank.c:1028): `char strMsg[32]` (ARTIST frame 0xA0 at 0x82B26520).
 char strMsg[32]; strMsg[0]=0; TagFieldSetString(strMsg,sizeof(strMsg),"VIEW",view);
 r->pCallback=callback; r->pUserData=user; r->eDownloadStatus=1;
 if (r->iLastCallbackId) LobbyApiCancelCB(r->pLobby,r->iLastCallbackId);
 r->iLastCallbackId=LobbyApiRequestCB(r->pLobby,0x63617465,strMsg,_LobbyRankCategoryCb,r);
 if (r->iLastCallbackId < 0) { r->eDownloadStatus=0; return -10; }
 ds_strnzcpy(r->strView,view,11); r->iLastError=-5;
 return 0;
}
