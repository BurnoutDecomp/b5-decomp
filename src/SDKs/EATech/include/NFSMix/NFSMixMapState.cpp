#include "SDKs/EATech/include/NFSMix/NFSMixMapState.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixRecords.hpp" // complete proc records for the accessors
#include "SDKs/EATech/include/NFSMix/NFSMixMap.hpp"     // owning map: Get* allocators + m_StateRefCount
#include "SDKs/EATech/include/NFSMix/NFSMixShape.hpp"   // GetQ15FromHundredthsdB (dB->Q15, word_82F8677A antilog)

// ===========================================================================
//  NFSMixMapState -- ctor/dtor + the ARTIST-verified Initialize / GetStateRefCount
//  and the GetXxxProc accessors. Store-for-store from BURNOUT_X360_ARTIST.XEX
//  (see NFSMixMapState.hpp).
// ===========================================================================

NFSMixMapState::NFSMixMapState() {}   // vtable install (reproduced by the virtual dtor)
NFSMixMapState::~NFSMixMapState() {}  // vtable slot 0

// ---------------------------------------------------------------------------
// NFSMixMapState::Initialize @0x82B4C6B0 -- Initialize(this, lpMap, stateIdx, copies, objIdx)
//   m_pNFSMixMap = lpMap;        (+0x04)   m_StateIndex     = stateIdx; (+0x38)
//   m_NumStateCopies = copies;   (+0x44)   m_ObjectIndex    = objIdx;   (+0x40)
//   if (objIdx == 0) { m_ThisStateRefCnt = 1; return; }   (+0x3C)
//   else { ++m_pFirstInstance->m_ThisStateRefCnt;          (the "master" copy)
//          for (i=0; i<objIdx; ++i)                          (propagate to all copies,
//              m_pFirstInstance[i].m_ThisStateRefCnt = m_pFirstInstance->m_ThisStateRefCnt; }
//                                                            X360 instance stride 0x60)
// ---------------------------------------------------------------------------
void NFSMixMapState::Initialize(NFSMixMap* lpMap, int liStateIndex,
                                int liNumStateCopies, int liObjectIndex)
{
    m_pNFSMixMap     = lpMap;            // +0x04
    m_StateIndex     = liStateIndex;    // +0x38
    m_NumStateCopies = liNumStateCopies;// +0x44
    m_ObjectIndex    = liObjectIndex;   // +0x40

    if (liObjectIndex == 0)
    {
        m_ThisStateRefCnt = 1;          // +0x3C
        return;
    }

    // A copy: bump the master instance's ref-count, then stamp it onto every copy.
    ++m_pFirstInstance->m_ThisStateRefCnt;
    for (int li = 0; li < liObjectIndex; ++li)
        m_pFirstInstance[li].m_ThisStateRefCnt = m_pFirstInstance->m_ThisStateRefCnt;
}

// ---------------------------------------------------------------------------
// NFSMixMapState::GetStateRefCount @0x82B4C718
//   return m_pFirstInstance->m_ThisStateRefCnt;   (lwz 0x5C ; lwz 0x3C)
// ---------------------------------------------------------------------------
int NFSMixMapState::GetStateRefCount()
{
    return m_pFirstInstance->m_ThisStateRefCnt;
}

// ARTIST 0x82B4D648 computes the copy's native address. The proc getters
// check that computed address for null, so keep the offset arithmetic unsigned.
NFSMixMapState* NFSMixMapState::GetMixMapProc(int liIndex)
{
    const uintptr_t luBase = reinterpret_cast<uintptr_t>(m_pFirstInstance);
    return reinterpret_cast<NFSMixMapState*>(luBase + sizeof(NFSMixMapState) * liIndex);
}

// ARTIST 0x82B4C728..0x82B4C888 uses only the low byte of the packed procedure ID.
stMixCtlProc* NFSMixMapState::GetMixCtlProc(int liProcID, int liCopyIndex)
{
    const int liProcIndex = liProcID & 0xff;
    NFSMixMapState* lpState = GetMixMapProc(liCopyIndex);
    if (lpState && liProcIndex < lpState->m_MixCtlsAdded)
        return &lpState->m_MixStateParams.pMixCtlProcs[liProcIndex];
    return 0;
}

st3DMixCtlProc* NFSMixMapState::Get3DMixCtlProc(int liProcID, int liCopyIndex)
{
    const int liProcIndex = liProcID & 0xff;
    NFSMixMapState* lpState = GetMixMapProc(liCopyIndex);
    if (lpState && liProcIndex < lpState->m_3DMixCtlsAdded)
        return &lpState->m_MixStateParams.p3DMixCtlProc[liProcIndex];
    return 0;
}

stEvtMixCtlProc* NFSMixMapState::GetEvtMixCtlProc(int liProcID, int liCopyIndex)
{
    const int liProcIndex = liProcID & 0xff;
    NFSMixMapState* lpState = GetMixMapProc(liCopyIndex);
    if (lpState && liProcIndex < lpState->m_EvtMixCtlsAdded)
        return &lpState->m_MixStateParams.pEvtMixCtlProc[liProcIndex];
    return 0;
}

stSubMixChProc* NFSMixMapState::GetSubMixChProc(int liProcID, int liCopyIndex)
{
    const int liProcIndex = liProcID & 0xff;
    NFSMixMapState* lpState = GetMixMapProc(liCopyIndex);
    if (lpState && liProcIndex < lpState->m_SubMixChannelsAdded)
        return &lpState->m_MixStateParams.pSubMixChProcs[liProcIndex];
    return 0;
}

stMasterMixChProc* NFSMixMapState::GetMasterMixChProc(int liProcID, int liCopyIndex)
{
    const int liProcIndex = liProcID & 0xff;
    NFSMixMapState* lpState = GetMixMapProc(liCopyIndex);
    if (lpState && liProcIndex < lpState->m_MasterChannelsAdded)
        return &lpState->m_MixStateParams.pMasterMixChProcs[liProcIndex];
    return 0;
}

// ---------------------------------------------------------------------------
// NFSMixMapState::AddMixState @0x82B4D660
//   this->m_pFirstInstance = lpFirstInstance;
//   if (liObjectIndex) { target = map->GetNextMapState(1); target->m_pFirstInstance = lpFirstInstance; }
//   else               { target = this; }
//   target->Initialize(map, m_StateIndex, /*copies*/ 1, liObjectIndex ? liObjectIndex : 0);  (virtual)
// The virtual dispatches through target's vtable slot 1 (== Initialize).
// ---------------------------------------------------------------------------
void NFSMixMapState::AddMixState(int liObjectIndex, NFSMixMapState* lpFirstInstance)
{
    m_pFirstInstance = lpFirstInstance;
    if (liObjectIndex == 0)
    {
        Initialize(m_pNFSMixMap, m_StateIndex, 1, 0);
    }
    else
    {
        NFSMixMapState* lpState = m_pNFSMixMap->GetNextMapState(true);
        lpState->m_pFirstInstance = lpFirstInstance;
        lpState->Initialize(m_pNFSMixMap, m_StateIndex, 1, liObjectIndex);
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::CreateMixCtls @0x82B4C890
//   Build the per-state mix-control procs from the serialised MixMap mix-control
//   section (m_pMMStateHdr blob + OffsetMixCtlData: a stMixCtlHdr followed by
//   variable-stride serialised mix-control entries). For each control it grabs a
//   curve-proc slot + a scale-id slot from the owning map, allocates a proc (whose
//   shared/unique records NFSMixMap::AssignMixCtlDataPtrs links in), then fills the
//   shared record's packed MIXCTLOBJID + params ptr + offset/ratio, and the unique
//   record's curve/scale pointers.
//   * The offset/ratio come from the entry's dB "swing" word (entry[1]): ratio =
//     0x7FFF - GetQ15FromHundredthsdB(dB). The X360 inlined that helper as a direct
//     word_82F8677A antilog-table read; it is de-inlined here to the (now-homed)
//     NFSMixShape::GetQ15FromHundredthsdB call.
//   * Entry stride = ((entry[1] >> 16) & 0x1F) + 2 dwords.
// ---------------------------------------------------------------------------
void NFSMixMapState::CreateMixCtls()
{
    const int liOffset = m_pMMStateHdr->OffsetMixCtlData;
    m_MixCtlsAdded = 0;
    if (liOffset >= 0)
    {
        m_pMixCtlHdr = reinterpret_cast<stMixCtlHdr*>(
            reinterpret_cast<char*>(m_pMMStateHdr) + liOffset);
        if (m_pMixCtlHdr->NumMixCtls > 0)
        {
            stMixCtlParams* lpParams = reinterpret_cast<stMixCtlParams*>(m_pMixCtlHdr + 1);
            m_MixStateParams.pMixCtlProcs = m_pNFSMixMap->GetProcessMixCtlPtr(false);

            for (int liCtl = 0; liCtl < m_pMixCtlHdr->NumMixCtls; ++liCtl)
            {
                // The input id with this copy's index folded in is the curve's key.
                stMixCtlParams lMixCtlParm;
                lMixCtlParm.nINPUTID = lpParams->nINPUTID;
                lMixCtlParm.nUScaleCntSwing = lpParams->nUScaleCntSwing;
                lMixCtlParm.nINPUTID = (lMixCtlParm.nINPUTID & 0xFFFF07FF) | (m_ObjectIndex << 11);

                stCurveDataProc* lpCurve = m_pNFSMixMap->GetCurveDataPtr(&lMixCtlParm);
                int* lpScale = m_pNFSMixMap->AddScaleIDs(lpParams, m_ObjectIndex);
                stMixCtlProc* lpProc = m_pNFSMixMap->GetProcessMixCtlPtr(true);
                m_pNFSMixMap->AssignMixCtlDataPtrs(lpProc, lpParams, m_ObjectIndex, liCtl);

                lpProc->psdata->MIXCTLOBJID = (m_pNFSMixMap->m_MapType << 8)
                                            | ((lpParams->nINPUTID >> 16) & 0xE000)
                                            | (lpParams->nINPUTID & 0x0FFF0000)
                                            | liCtl;
                lpProc->psdata->pstMixCtlParms = lpParams;
                lpProc->psdata->nOffset = 0;
                lpProc->psdata->nRatio = 0;

                // Bit 15 set: the swing is a signed 16-bit dB. Otherwise it is a positive offset.
                if (!(lpParams->nUScaleCntSwing & 0x8000))
                {
                    lpProc->psdata->nOffset = lpParams->nUScaleCntSwing & 0x7FFF;
                    lpProc->psdata->nRatio =
                        0x7FFF - NFSMixShape::GetQ15FromHundredthsdB(-lpProc->psdata->nOffset);
                }
                else
                {
                    lpProc->psdata->nRatio =
                        0x7FFF - NFSMixShape::GetQ15FromHundredthsdB(lpParams->nUScaleCntSwing | 0xFFFF0000);
                }

                lpProc->pudata->CmpdBOut = 0;
                lpProc->pudata->pstCurveData = lpCurve;
                lpProc->pudata->ppScaleRatios = reinterpret_cast<int**>(lpScale);

                ++m_MixCtlsAdded;
                lpParams = reinterpret_cast<stMixCtlParams*>(
                    reinterpret_cast<int*>(lpParams) + ((lMixCtlParm.nUScaleCntSwing >> 16) & 0x1F) + 2);
            }
        }
    }
}

void NFSMixMapState::Create3DMixCtls()
{
    m_3DMixCtlsAdded = 0;
    const int liOffset = m_pMMStateHdr->Offset3DMixCtlData;
    if (liOffset >= 0)
    {
        m_p3DMixCtlHdr = reinterpret_cast<st3DMixCtlHdr*>(
            reinterpret_cast<char*>(m_pMMStateHdr) + liOffset);
        if (m_p3DMixCtlHdr->Num3DMixCtls > 0)
        {
            st3DMixCtlParams* lpParams = reinterpret_cast<st3DMixCtlParams*>(m_p3DMixCtlHdr + 1);
            m_MixStateParams.p3DMixCtlProc = m_pNFSMixMap->GetNext3DMixCtlProc(false);

            for (int liCtl = 0; liCtl < m_p3DMixCtlHdr->Num3DMixCtls; ++liCtl)
            {
                st3DMixCtlSharedData* lpShared;
                if (m_ObjectIndex != 0)
                {
                    lpShared = m_pFirstInstance->m_MixStateParams.p3DMixCtlProc[liCtl].p3DMixCtlData_S;
                }
                else
                {
                    lpShared = m_pNFSMixMap->GetNext3DMixCtlShared(true);
                    lpShared->pMapParams = lpParams;
                    lpShared->msSinceCamTrans = 0;
                    lpShared->CurCamState = 0;
                    lpShared->PrevCamState = 0;
                }

                st3DMixCtlProc* lpProc = m_pNFSMixMap->GetNext3DMixCtlProc(true);
                st3DMixCtlUniqueData* lpUnique = m_pNFSMixMap->GetNext3DMixCtlUnique(true);
                lpProc->p3DMixCtlData_S = lpShared;
                lpShared->pCurStateParams = &lpParams->StateParams;
                lpProc->p3DMixCtlData_U = lpUnique;
                lpProc->p3DMixCtlData_U->azimuth = 0;
                lpProc->p3DMixCtlData_U->dBRolloff = 0;
                lpProc->p3DMixCtlData_U->q15Rolloff = 0x7FFF;
                lpProc->p3DMixCtlData_U->DopplerCents = 0;
                lpProc->p3DMixCtlData_U->fPrevDeltaDist = 1.0f;
                lpProc->p3DMixCtlData_U->fPrevDist = 1.0f;
                lpProc->p3DMixCtlData_U->nINPUTID =
                    (lpProc->p3DMixCtlData_S->pMapParams->nINPUTID & 0xFFFF07FF) | (m_ObjectIndex << 11);
                lpProc->p3DMixCtlData_U->pInputs = reinterpret_cast<int*>(
                    0x60000000 | ((m_ObjectIndex << 11) & 0x1FFFFFFF)
                    | (lpProc->p3DMixCtlData_S->pMapParams->nINPUTID & 0x1FFFFFFF));

                ++m_3DMixCtlsAdded;
                // The number of camera states is the low nibble of the entry's first byte.
                lpParams = reinterpret_cast<st3DMixCtlParams*>(
                    reinterpret_cast<char*>(lpParams)
                    + ((lpParams->nINPUTID >> 24) & 0xF) * sizeof(st3DStateParams) + 4);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::CreateEvtMixCtls @0x82B4CE00
//   Build this state's event mix-control procs from the serialised MixMap event
//   section (m_pMMStateHdr blob + OffsetEventCtlData: a stMixEventHdr followed by
//   variable-stride stMixEvtParams entries). The "master" state (m_ObjectIndex==0)
//   allocates fresh shared records; a copy reuses the first-instance's shared record.
//   For each event control it:
//     * defaults the per-envelope curve-id fields (nParam_00/_01/_02) to id 1 when
//       their low-12-bit id is unset. Which fields depend on the event-type nibble
//       ((nEVTCTLID >> 24) & 0xF, the top byte): types 0/2 default _00 + _02; type 1 also defaults _01;
//       type >= 3 defaults none;
//     * derives the shared offset/ratio from the swing word (nUScaleCntSwing) exactly
//       as CreateMixCtls (dB->Q15 via NFSMixShape::GetQ15FromHundredthsdB -- the X360
//       inlined word_82F8677A antilog-table read, de-inlined to the homed helper);
//     * zero-inits the unique envelope record, stamps its trigger id
//       ((m_ObjectIndex<<11)|nTriggerID) and its scale-ratios pointer via the
//       NFSMixMap::AddEvtScaleIDs helper (the event twin of AddScaleIDs).
//   Entry stride = (((nUScaleCntSwing >> 16) & 0xF) + 6) dwords.
// ---------------------------------------------------------------------------
void NFSMixMapState::CreateEvtMixCtls()
{
    const int liOffset = m_pMMStateHdr->OffsetEventCtlData;
    m_EvtMixCtlsAdded = 0;
    if (liOffset >= 0)
    {
        m_pEvtMixCtlHdr = reinterpret_cast<stMixEventHdr*>(
            reinterpret_cast<char*>(m_pMMStateHdr) + liOffset);
        if (m_pEvtMixCtlHdr->NumEvents > 0)
        {
            stMixEvtParams* lpParams = reinterpret_cast<stMixEvtParams*>(m_pEvtMixCtlHdr + 1);
            m_MixStateParams.pEvtMixCtlProc = m_pNFSMixMap->GetNextEvtMixCtlProc(false);

            for (int liCtl = 0; liCtl < m_pEvtMixCtlHdr->NumEvents; ++liCtl)
            {
                stEvtMixCtlSharedData* lpShared;
                if (m_ObjectIndex != 0)
                {
                    lpShared = m_pFirstInstance->m_MixStateParams.pEvtMixCtlProc[liCtl].pData_S;
                }
                else
                {
                    lpShared = m_pNFSMixMap->GetNextEvtMixCtlShared(true);
                    lpShared->pMapParms = lpParams;
                }

                stEvtMixCtlProc* lpProc = m_pNFSMixMap->GetNextEvtMixCtlProc(true);
                stEvtMixCtlUniqueData* lpUnique = m_pNFSMixMap->GetNextEvtMixCtlUnique(true);
                lpProc->pData_S = lpShared;

                // An unset envelope time becomes one tick. The event type is the low nibble of the first byte.
                switch ((lpProc->pData_S->pMapParms->nEVTCTLID >> 24) & 0xF)
                {
                case 0:
                case 2:
                    if ((lpProc->pData_S->pMapParms->nParam_00 & 0xFFF) == 0)
                        lpProc->pData_S->pMapParms->nParam_00 |= 1;
                    if ((lpProc->pData_S->pMapParms->nParam_02 & 0xFFF) == 0)
                        lpProc->pData_S->pMapParms->nParam_02 |= 1;
                    break;

                case 1:
                    if ((lpProc->pData_S->pMapParms->nParam_00 & 0xFFF) == 0)
                        lpProc->pData_S->pMapParms->nParam_00 |= 1;
                    if ((lpProc->pData_S->pMapParms->nParam_01 & 0xFFF) == 0)
                        lpProc->pData_S->pMapParms->nParam_01 |= 1;
                    if ((lpProc->pData_S->pMapParms->nParam_02 & 0xFFF) == 0)
                        lpProc->pData_S->pMapParms->nParam_02 |= 1;
                    break;
                }

                lpProc->pData_S->nOffset = 0;
                lpProc->pData_S->nRatio = 0;
                if (!(lpProc->pData_S->pMapParms->nUScaleCntSwing & 0x8000))
                {
                    lpProc->pData_S->nOffset = lpProc->pData_S->pMapParms->nUScaleCntSwing & 0x7FFF;
                    lpProc->pData_S->nRatio =
                        0x7FFF - NFSMixShape::GetQ15FromHundredthsdB(-lpProc->pData_S->nOffset);
                }
                else
                {
                    lpProc->pData_S->nRatio = 0x7FFF - NFSMixShape::GetQ15FromHundredthsdB(
                        lpProc->pData_S->pMapParms->nUScaleCntSwing | 0xFFFF0000);
                }

                lpProc->pData_U = lpUnique;
                lpUnique->ClearAll();
                lpUnique->pTriggerPtr = reinterpret_cast<int*>(
                    (m_ObjectIndex << 11) | lpShared->pMapParms->nTriggerID);
                lpUnique->ppScaleRatios = reinterpret_cast<int**>(
                    m_pNFSMixMap->AddScaleIDs(lpShared->pMapParms, m_ObjectIndex));

                ++m_EvtMixCtlsAdded;
                lpParams = reinterpret_cast<stMixEvtParams*>(
                    reinterpret_cast<int*>(lpParams)
                    + ((lpShared->pMapParms->nUScaleCntSwing >> 16) & 0xF) + 6);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::CreateSubMixChannels @0x82B4CB00
//   Build the per-state sub-mix channel procs from the serialised MixMap sub-mix
//   section (m_pMMStateHdr blob + OffsetSubMixData). The section is a stMixChHdr
//   followed by variable-stride channel entries. The "master" state (m_ObjectIndex==0)
//   allocates fresh shared records; a copy reuses the first-instance's shared record.
// ---------------------------------------------------------------------------
void NFSMixMapState::CreateSubMixChannels()
{
    const int liOffset = m_pMMStateHdr->OffsetSubMixData;
    m_SubMixChannelsAdded = 0;
    if (liOffset >= 0)
    {
        m_pSubChHdr = reinterpret_cast<stMixChHdr*>(
            reinterpret_cast<char*>(m_pMMStateHdr) + liOffset);
        m_SubMixChannelsAdded = 0;
        if (m_pSubChHdr->NumMixChannels > 0)
        {
            m_MixStateParams.pSubMixChProcs = m_pNFSMixMap->GetNextSubMixProc(false);
            stSubMixChParams* lpParams = reinterpret_cast<stSubMixChParams*>(m_pSubChHdr + 1);

            for (int liChannel = 0; liChannel < m_pSubChHdr->NumMixChannels; ++liChannel)
            {
                stMixChSharedData* lpShared;
                stSubMixChProc*    lpProc;
                stMixChUniqueData* lpUnique;

                if (m_ObjectIndex != 0)
                {
                    lpShared = m_pFirstInstance->m_MixStateParams.pSubMixChProcs[liChannel].pMixChData_S;
                    lpProc   = m_pNFSMixMap->GetNextSubMixProc(true);
                    lpUnique = m_pNFSMixMap->GetNextSubMixUnique(true);
                }
                else
                {
                    lpShared = m_pNFSMixMap->GetNextSubMixShared(true);
                    lpProc   = m_pNFSMixMap->GetNextSubMixProc(true);
                    lpUnique = m_pNFSMixMap->GetNextSubMixUnique(true);
                    lpShared->MIXCHINID = 0x20000000 | ((lpParams->MIXCHID << 8) & 0x00FF0000)
                                        | (lpParams->MIXCHID & 0x10000000) | liChannel;
                    lpShared->NumInputs = (lpParams->MIXCHID >> 16) & 0xFF;
                    lpShared->pMapParams = lpParams;
                }

                lpProc->pMixChData_S = lpShared;
                lpUnique->Output = 0;
                lpUnique->pInputs = 0;
                lpProc->pMixChData_U = lpUnique;

                lpParams = reinterpret_cast<stSubMixChParams*>(
                    reinterpret_cast<int*>(lpParams) + ((lpParams->MIXCHID >> 16) & 0xFF) + 2);
                ++m_SubMixChannelsAdded;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::CreateMasterMixChannels @0x82B4CC48
//   Build the per-state master-mix channel procs from the serialised master-mix
//   section (m_pMMStateHdr blob + OffsetMasterMixData; a stMixChHdr + variable-stride
//   entries). Also grabs the shared master channel OUTPUT array and hands each unique
//   record a 64-byte-strided slice of it (rewinding when two adjacent channels target
//   the same SFXOBJID).
// ---------------------------------------------------------------------------
void NFSMixMapState::CreateMasterMixChannels()
{
    const int liOffset = m_pMMStateHdr->OffsetMasterMixData;
    m_MasterChannelsAdded = 0;
    if (liOffset >= 0)
    {
        m_pMixChHdr = reinterpret_cast<stMixChHdr*>(
            reinterpret_cast<char*>(m_pMMStateHdr) + liOffset);
        m_pChOutArrays = m_pNFSMixMap->GetMasterChannelOutputArrayPtr(m_pMixChHdr->NumUniqueSFXOBJs);
        m_MasterChannelsAdded = 0;
        if (m_pMixChHdr->NumMixChannels > 0)
        {
            m_MixStateParams.pMasterMixChProcs = m_pNFSMixMap->GetNextMasterMixProc(false);
            int liPrevSFXOBJID = 0;
            int liOutput = 0;
            stMasterMixChParams* lpParams = reinterpret_cast<stMasterMixChParams*>(m_pMixChHdr + 1);

            for (int liChannel = 0; liChannel < m_pMixChHdr->NumMixChannels; ++liChannel)
            {
                stMasterMixChSharedData* lpShared;
                stMasterMixChProc*       lpProc;
                stMasterMixChUniqueData* lpUnique;

                if (m_ObjectIndex != 0)
                {
                    lpShared = m_pFirstInstance->m_MixStateParams.pMasterMixChProcs[liChannel].pMixChData_S;
                    lpProc   = m_pNFSMixMap->GetNextMasterMixProc(true);
                    lpUnique = m_pNFSMixMap->GetNextMasterMixUnique(true);
                }
                else
                {
                    lpShared = m_pNFSMixMap->GetNextMasterMixShared(true);
                    lpProc   = m_pNFSMixMap->GetNextMasterMixProc(true);
                    lpUnique = m_pNFSMixMap->GetNextMasterMixUnique(true);
                    lpShared->pMapParams = lpParams;
                    lpShared->MIXCHINID = 0x20000000 | ((lpParams->MIXCHID << 8) & 0x00FF0000)
                                        | (lpParams->MIXCHID & 0x10000000) | liChannel;
                    lpShared->pPRESETS = 0;
                    lpShared->NumInputs = (lpParams->MIXCHID >> 16) & 0xFF;
                }

                lpProc->pMixChData_S = lpShared;
                lpUnique->Output = -10000;
                lpUnique->p3DData = 0;
                lpUnique->pInputs = 0;
                lpUnique->outputID = lpShared->pMapParams->SFXOBJID | (m_ObjectIndex << 11);

                // Neighbouring channels of one SFX object share its output block.
                if (liPrevSFXOBJID != lpShared->pMapParams->SFXOBJID)
                {
                    lpUnique->pOutputs = &m_pChOutArrays[liOutput * 16];
                    ++liOutput;
                }
                else
                {
                    lpUnique->pOutputs = &m_pChOutArrays[liOutput * 16] - 16;
                }
                lpProc->pMixChData_U = lpUnique;
                liPrevSFXOBJID = lpShared->pMapParams->SFXOBJID;

                lpParams = reinterpret_cast<stMasterMixChParams*>(
                    reinterpret_cast<int*>(lpParams) + ((lpParams->MIXCHID >> 16) & 0xFF) + 3);
                ++m_MasterChannelsAdded;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::InitializeSubChannels @0x82B4D2A8
//   For each sub-mix channel proc, walk its serialised input-descriptor list
//   (shared->pMapParams: dword[0] low byte = count; descriptors from dword[2]).
//   Count the (copy-expanded) inputs, allocate the input array, then emit the id
//   list. A descriptor whose state-id byte (bits 16..23) matches m_StateIndex maps
//   to one entry tagged with m_ObjectIndex; a foreign state-id expands into that
//   state's copy count (tag = copy index).
// ---------------------------------------------------------------------------
void NFSMixMapState::InitializeSubChannels()
{
    for (int liChannel = 0; liChannel < m_SubMixChannelsAdded; ++liChannel)
    {
        stSubMixChProc* lpProc = &m_MixStateParams.pSubMixChProcs[liChannel];

        // Pass 1: the number of inputs, with one input for every copy of a foreign state.
        int liNumInputs = 0;
        int* lpInputIDs = reinterpret_cast<int*>(reinterpret_cast<int>(lpProc->pMixChData_S->pMapParams) + 8);
        const int liCount = (lpProc->pMixChData_S->pMapParams->MIXCHID >> 16) & 0xFF;
        for (int li = 0; li < liCount; ++li)
        {
            const int liInputID = *lpInputIDs++;
            const int liState = (liInputID >> 16) & 0xFF;
            if (liState == m_StateIndex)
                ++liNumInputs;
            else
                liNumInputs += m_pNFSMixMap->m_StateRefCount[liState];
        }

        lpProc->pMixChData_U->pInputs = m_pNFSMixMap->GetSubChannelInputPtr(liNumInputs);
        lpProc->pMixChData_S->NumInputs = liNumInputs;

        // Pass 2: write the input ids.
        lpInputIDs = reinterpret_cast<int*>(lpProc->pMixChData_S->pMapParams + 1);
        int* lpInputs = lpProc->pMixChData_U->pInputs;
        for (int li = 0; li < liNumInputs; ++li)
        {
            const int liState = (*lpInputIDs >> 16) & 0xFF;
            const int liInputID = *lpInputIDs++ & 0xFFFF07FF;
            if (liState == m_StateIndex)
            {
                *lpInputs++ = (m_ObjectIndex << 11) | liInputID;
            }
            else
            {
                --li;
                const int liCopies = m_pNFSMixMap->m_StateRefCount[liState];
                for (int liCopy = 0; liCopy < liCopies; ++liCopy)
                {
                    *lpInputs++ = (liCopy << 11) | liInputID;
                    ++li;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMapState::InitializeMasterChannels @0x82B4D420
//   As InitializeSubChannels, but the master-channel descriptor list (from
//   shared->pMapParams dword[3]) splits into two groups: SFXOBJ-flagged inputs
//   (top 3 bits == 0x80000000) and copy-expanded state inputs. The allocated array
//   holds [state inputs][master inputs]; pInputs points at the state block, p3DData
//   at the master block. shared->NumInputs packs (masterCount<<16)|stateCount, and
//   shared->pPRESETS points at the per-channel preset stream (blob + OffsetPresetData,
//   advanced by (preset[0]&0xFF)+1 dwords per channel).
// ---------------------------------------------------------------------------
void NFSMixMapState::InitializeMasterChannels()
{
    int* lpPresets = reinterpret_cast<int*>(
        reinterpret_cast<char*>(m_pMMStateHdr) + m_pMMStateHdr->OffsetPresetData);

    for (int liChannel = 0; liChannel < m_MasterChannelsAdded; ++liChannel)
    {
        stMasterMixChProc* lpProc = &m_MixStateParams.pMasterMixChProcs[liChannel];
        int liStateInputs = 0;
        int li3DInputs = 0;

        // Pass 1: count the 3D inputs and, copy by copy, the others.
        int* lpInputIDs = reinterpret_cast<int*>(reinterpret_cast<int>(lpProc->pMixChData_S->pMapParams) + 12);
        const int liCount = (lpProc->pMixChData_S->pMapParams->MIXCHID >> 16) & 0xFF;
        lpProc->pMixChData_S->pPRESETS = lpPresets;
        const int liNumPresets = *lpPresets & 0xFF;

        for (int li = 0; li < liCount; ++li)
        {
            const int liInputID = *lpInputIDs++;
            if (static_cast<int>(liInputID & 0xE0000000) == static_cast<int>(0x80000000))
            {
                ++li3DInputs;
            }
            else
            {
                const int liState = (liInputID >> 16) & 0xFF;
                if (liState == m_StateIndex)
                    ++liStateInputs;
                else
                    liStateInputs += m_pNFSMixMap->m_StateRefCount[liState];
            }
        }

        lpProc->pMixChData_U->pInputs = m_pNFSMixMap->GetMasterChannelInputPtr(li3DInputs + liStateInputs);
        if (li3DInputs > 0)
            lpProc->pMixChData_U->p3DData =
                reinterpret_cast<st3DMixCtlProc**>(lpProc->pMixChData_U->pInputs + liStateInputs);
        else
            lpProc->pMixChData_U->p3DData = 0;
        lpProc->pMixChData_S->NumInputs = (li3DInputs << 16) | liStateInputs;

        // Pass 2: write the input ids, the 3D ones first.
        lpInputIDs = reinterpret_cast<int*>(lpProc->pMixChData_S->pMapParams + 1);
        int* lp3DInputs = reinterpret_cast<int*>(lpProc->pMixChData_U->p3DData);
        for (int li = 0; li < li3DInputs; ++li)
        {
            const int liInputID = *lpInputIDs++;
            *lp3DInputs++ = (liInputID & 0xFFFF07FF) | (m_ObjectIndex << 11);
        }

        int* lpInputs = lpProc->pMixChData_U->pInputs;
        for (int li = 0; li < liStateInputs; ++li)
        {
            const int liState = (*lpInputIDs >> 16) & 0xFF;
            const int liInputID = *lpInputIDs++ & 0xFFFF07FF;
            if (liState == m_StateIndex)
            {
                *lpInputs++ = (m_ObjectIndex << 11) | liInputID;
            }
            else
            {
                --li;
                const int liCopies = m_pNFSMixMap->m_StateRefCount[liState];
                for (int liCopy = 0; liCopy < liCopies; ++liCopy)
                {
                    *lpInputs++ = (liCopy << 11) | liInputID;
                    ++li;
                }
            }
        }

        lpPresets += liNumPresets + 1;
    }
}
