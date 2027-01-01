#include "SDKs/EATech/include/NFSMix/NFSMixMap.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixMaster.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixRecords.hpp" // stMixCtlProc / stMixMapHeader for the helpers
#include "SDKs/EATech/include/NFSMix/NFSMixMapState.hpp" // GetMasterMixChProc / placement-construct
#include "SDKs/EATech/include/NFSMix/NFSMixShape.hpp"    // per-frame curve / dB / Q15 conversions
#include "SDKs/EATech/include/NFSMix/MixerAllocator.hpp" // g_pMixerAllocator (off_83250004)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT
#include "SDKs/EATech/include/Nicotine/IDynamicMixer.hpp"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include <new>                                            // placement new of the DMixIO objects

// Names from the audio library's symbols.
float F_DT_FRAME_LOCK = 0.033366698771715164f;       // 0x82F87958
float DOPPLER_SMOOTHING_FACTOR = 0.20000000298023224f; // 0x82F8795C
int dmxdbgprintctl = 0;                              // 0x832500A8: print switches
int DUMMYINPUT = 0;                                  // 0x832500AC: input of an unconnected control

// A DMix id without its instance bits (24..28) and its slot (0..3).
#define DMIX_BLOCK_ID(id) (((id) & 0xFFFFFFF0) & 0xE0FFFFFF)

// ===========================================================================
//  NFSMixMap -- ctor / Init / dtor. Store-for-store from BURNOUT_X360_ARTIST.XEX.
//  See NFSMixMap.hpp for the (ARTIST-size-confirmed, Init-verified) layout.
// ===========================================================================

// ---------------------------------------------------------------------------
// NFSMixMap::NFSMixMap @0x82B47E38
//   *this = &off_82147D50;   (install the vtable -- nothing else)
// The vtable install is reproduced by the compiler-generated prologue of this
// polymorphic class (virtual dtor), so the body is empty -- exactly the X360 ctor.
// ---------------------------------------------------------------------------
NFSMixMap::NFSMixMap()
{
}

// ---------------------------------------------------------------------------
// NFSMixMap::Init @0x82B47E48 -- Init(this, NFSMixMaster* a2)
//   *(this+0x70) = a2;                 m_pNFSMixMaster   (stw r4,0x70)
//   *(this+0x230) = 1.0; *(this+0x22C) = 1.0;  m_fDeltaTimeRatio[1]/[0] (stfs flt_82001C98)
//   *(this+0x98) = 0;  m_pStateProcs   (stw 0,0x98)
//   *(this+0xA8) = 0;  m_nStateMapCount(stw 0,0xA8)
//   *(this+0x04) = *(a2+8);  mNumStates = a2->mNumStates  (lwz 8(r4) -> stw 4)
// (flt_82001C98 == 1.0, cross-confirmed across the codebase.)
// ---------------------------------------------------------------------------
void NFSMixMap::Init(NFSMixMaster* lpMaster)
{
    m_pNFSMixMaster      = lpMaster;            // +0x70
    m_fDeltaTimeRatio[1] = 1.0f;               // +0x230
    m_fDeltaTimeRatio[0] = 1.0f;               // +0x22C
    m_pStateProcs        = 0;                  // +0x98
    m_nStateMapCount     = 0;                  // +0xA8
    mNumStates           = lpMaster->mNumStates; // +0x04 = *(a2+8)
}

// ---------------------------------------------------------------------------
// NFSMixMap::~NFSMixMap  (vtable slot 0)
// ---------------------------------------------------------------------------
NFSMixMap::~NFSMixMap()
{
}

// ---------------------------------------------------------------------------
// NFSMixMap::DestroyMainMixMap @0x82B47E78 -- free every block of the map.
// ---------------------------------------------------------------------------
void NFSMixMap::DestroyMainMixMap()
{
    g_pMixerAllocator->Free(m_pStateProcs, 0);
    m_pStateProcs = 0;
    g_pMixerAllocator->Free(m_pMasterChannelInputs, 0);
    m_pMasterChannelInputs = 0;
    g_pMixerAllocator->Free(m_pSubChannelInputs, 0);
    m_pSubChannelInputs = 0;
    g_pMixerAllocator->Free(m_pMasterChannelOutputArrayBlock, 0);
    m_pMasterChannelOutputArrayBlock = 0;
    g_pMixerAllocator->Free(m_pStateProcMemBlock, 0);
    m_pStateProcMemBlock = 0;
    g_pMixerAllocator->Free(m_pScalePtrArray, 0);
    m_pScalePtrArray = 0;
    g_pMixerAllocator->Free(m_pCurveDataArray, 0);
    m_pCurveDataArray = 0;
    g_pMixerAllocator->Free(m_pMixCtlData_S, 0);
    m_pMixCtlData_S = 0;
    g_pMixerAllocator->Free(m_pMixCtlData_U, 0);
    m_pMixCtlData_U = 0;
    g_pMixerAllocator->Free(m_pMixCtlProc, 0);
    m_pMixCtlProc = 0;
    g_pMixerAllocator->Free(m_pSubChData_S, 0);
    m_pSubChData_S = 0;
    g_pMixerAllocator->Free(m_pSubChData_U, 0);
    m_pSubChData_U = 0;
    g_pMixerAllocator->Free(m_pSubChProc, 0);
    m_pSubChProc = 0;
    g_pMixerAllocator->Free(m_pMasterChData_S, 0);
    m_pMasterChData_S = 0;
    g_pMixerAllocator->Free(m_pMasterChData_U, 0);
    m_pMasterChData_U = 0;
    g_pMixerAllocator->Free(m_pMasterChProc, 0);
    m_pMasterChProc = 0;
    g_pMixerAllocator->Free(m_p3DMixCtlData_S, 0);
    m_p3DMixCtlData_S = 0;
    g_pMixerAllocator->Free(m_p3DMixCtlData_U, 0);
    m_p3DMixCtlData_U = 0;
    g_pMixerAllocator->Free(m_p3DMixCtlProc, 0);
    m_p3DMixCtlProc = 0;
    g_pMixerAllocator->Free(m_pEvtMixCtlData_S, 0);
    m_pEvtMixCtlData_S = 0;
    g_pMixerAllocator->Free(m_pEvtMixCtlData_U, 0);
    m_pEvtMixCtlData_U = 0;
    g_pMixerAllocator->Free(m_pEvtMixCtlProc, 0);
    m_pEvtMixCtlProc = 0;
    g_pMixerAllocator->Free(m_pDynMixInputBlocks, 0);
    m_pDynMixInputBlocks = 0;
    g_pMixerAllocator->Free(m_pDMixIOObj, 0);
    m_pDMixIOObj = 0;
    g_pMixerAllocator->Free(m_pDMixIOMemBlock, 0);
    m_pDMixIOMemBlock = 0;
}

// ---------------------------------------------------------------------------
// NFSMixMap::InitMixMap @0x82B4C258 (vtable slot 1) -- bind the loaded MixMap blob.
//   m_pMasterMixMap = lpMasterMixMap; (+0x8C)   m_pMixMap = lpMixMap; (+0x90)
//   m_pMMHdr = lpMixMap; (+0x74, the blob start IS the header)
//   m_MapType = lpMixMap[0]; (+0x78 = blob.MixMapID)
//   for (i=0; i<m_pMMHdr->NumStates; ++i) m_StateRefCount[i] = 0;  (+0x08..)
//   PreProcessMixMap();   (tail-call)
// ---------------------------------------------------------------------------
void NFSMixMap::InitMixMap(int* lpMixMap, NFSMixMap* lpMasterMixMap)
{
    m_pMasterMixMap = lpMasterMixMap;                              // +0x8C
    m_pMixMap       = lpMixMap;                                    // +0x90
    m_pMMHdr        = reinterpret_cast<stMixMapHeader*>(lpMixMap); // +0x74 (blob == header)
    m_MapType       = lpMixMap[0];                                 // +0x78 = blob.MixMapID

    for (int li = 0; li < m_pMMHdr->NumStates; ++li)              // *(blob+4) = NumStates
        m_StateRefCount[li] = 0;

    PreProcessMixMap();                                            // @0x82B48498
}

// ---------------------------------------------------------------------------
// NFSMixMap::ProcessMixMap @0x82B4C548 (vtable slot 2) -- per-frame drive.
// Delta-time / cam-state bookkeeping, then the per-frame DSP: (1) evaluate every
// curve-proc into its Q15 output via NFSMixShape::GetCurveOutput; (2) compound each
// mix-control's dB/scale ratios (NFSMixShape::GetdBFromQ15); (3) drive the 3D / event /
// sub / master channel passes. NFSMixShape is homed, including the ARTIST delta-time
// normalization constant, so the complete per-frame DSP path is wired.
// ---------------------------------------------------------------------------
void NFSMixMap::ProcessMixMap(float lfDeltaTime, int liCamState)
{
    m_fDeltaTimeRatio[1] = m_fDeltaTimeRatio[0];
    m_fDeltaTimeRatio[0] = lfDeltaTime / F_DT_FRAME_LOCK;
    m_PrevCamState = m_CurCamState;
    m_CurCamState = liCamState;
    m_fDeltaTime = lfDeltaTime;
    m_msDeltaTime = lfDeltaTime * 1000.0f /* 0x82009E10 */;

    // Evaluate every curve at its live input.
    stCurveDataProc* lpCurve = m_pCurveDataArray;
    for (int li = 0; li < m_CurveProcsAdded; ++li, ++lpCurve)
    {
        lpCurve->Q15Output = NFSMixShape::GetCurveOutput(
            (static_cast<u32>(lpCurve->nINPUTID) >> 24) & 0xF, *lpCurve->pInputParam, false);
    }

    // Compound curve, offset and scale inputs of every mix control.
    stMixCtlProc* lpProc = m_pMixCtlProc;
    for (int li = 0; li < m_MixCtlsAdded; ++li, ++lpProc)
    {
        stMixCtlUniqueData* lpUnique = lpProc->pudata;
        stMixCtlSharedData* lpShared = lpProc->psdata;

        stCurveDataProc* lpCurveData = lpUnique->pstCurveData;
        const int lidB = NFSMixShape::GetdBFromQ15(
            0x7FFF - (((0x7FFF - lpCurveData->Q15Output) * lpShared->nRatio) >> 15))
            + lpShared->nOffset;
        int liScale = 0x7FFF;
        if (lpUnique->ppScaleRatios)
        {
            int** lppScale = lpUnique->ppScaleRatios;
            const int liCount = static_cast<u32>(lpShared->pstMixCtlParms->nUScaleCntSwing) >> 24;
            for (int liInput = 0; liInput < liCount; ++liInput)
                liScale = (**lppScale++ * liScale) >> 15;
        }
        lpUnique->CmpdBOut = (liScale * lidB) >> 15;
    }

    Update3DMixCtls();
    UpdateEvtMixCtls();
    UpdateSubChannels();
    UpdateMasterChannels();
}

// ---------------------------------------------------------------------------
// NFSMixMap::Update3DMixCtls @0x82B4BB98 -- select the current camera-state
// records, calculate adjacent-quadrant distance rolloff, and smooth Doppler.
// The external 3D input block is the console's sixteen-int DMix record: position
// inputs at 0/1, azimuth inputs at 2/3, velocity deltas at 13/14, flags at 15.
// ---------------------------------------------------------------------------
void NFSMixMap::Update3DMixCtls()
{
    if (m_CurCamState != m_PrevCamState)
    {
        st3DMixCtlSharedData* lpShared = m_p3DMixCtlData_S;
        for (int li = 0; li < m_nAssigned3DMixCtlShared; ++li, ++lpShared)
        {
            bool lbFound = false;
            int liCamState = m_CurCamState;
            st3DStateParams* lpStates = &lpShared->pMapParams->StateParams;
            const int liNumStates = (static_cast<u32>(lpShared->pMapParams->nINPUTID) >> 24) & 0xF;

RestartLoop:   // label in the audio library's symbols; the camera state is searched again at 0x82B4BC4C
            for (int liState = 0; liState < liNumStates; ++liState)
            {
                st3DStateParams* lpState = &lpStates[liState];
                if (((lpState->n3DSTATEINFOID >> 24) & 0xF) == liCamState)
                {
                    lpShared->pCurStateParams = lpState;
                    lpShared->PrevCamState = m_PrevCamState;
                    lpShared->CurCamState = m_CurCamState;
                    lpShared->msSinceCamTrans = 0;
                    lbFound = true;
                    break;
                }
            }
            if (!lbFound)
            {
                liCamState = 0;
                goto RestartLoop;
            }
        }
    }

    st3DMixCtlProc* lpProcs = m_p3DMixCtlProc;
    for (int li = 0; li < m_3DMixCtlsAdded; ++li)
    {
        // Two reads go through this copy, the test and the compare of the distances: ARTIST loads pInputs again behind the test
        // (0x82B4BD28) and fPrevDist again behind the compare (0x82B4C13C, 0x82B4C140), which it does for two paths to one record. The
        // name is ours.
        st3DMixCtlUniqueData* lpUnique = lpProcs[li].p3DMixCtlData_U;
        if (lpUnique->pInputs[15] & 1)
        {
            float lfMin0 = 0.0f;
            float lfMin1 = 0.0f;
            float lfMax0 = 0.0f;
            float lfMax1 = 0.0f;
            int liRatio = 0;
            int liCurve0 = NFSMixShape::SHAPE_DWN_LINEAR;
            int liCurve1 = NFSMixShape::SHAPE_DWN_LINEAR;
            st3DStateParams* lpState = lpProcs[li].p3DMixCtlData_S->pCurStateParams;
            const int liCurves = lpState->nCURVEID_DOPPLER;
            const int liDistInput = (lpState->n3DSTATEINFOID >> 12) & 0xF;
            const int liAzimInput = (lpState->n3DSTATEINFOID >> 8) & 0xF;

            float lfDist0;
            switch (liDistInput)
            {
            case 0:
                lfDist0 = static_cast<float>(lpProcs[li].p3DMixCtlData_U->pInputs[1]) * 0.01f /* 0x82002138 */;
                break;
            case 1:
                lfDist0 = static_cast<float>(lpProcs[li].p3DMixCtlData_U->pInputs[0]) * 0.01f /* 0x82002138 */;
                break;
            default:
                lfDist0 = -1.0f;
                break;
            }
            float lfDist1 = lfDist0;

            int liAzimuth;
            switch (liAzimInput)
            {
            case 0:
                liAzimuth = lpProcs[li].p3DMixCtlData_U->pInputs[3];
                break;
            case 1:
                liAzimuth = lpProcs[li].p3DMixCtlData_U->pInputs[2];
                break;
            default:
                liAzimuth = 0;
                break;
            }
            lpProcs[li].p3DMixCtlData_U->azimuth = liAzimuth;

            // The two quadrants the azimuth lies between.
            switch ((liAzimuth >> 14) & 3)
            {
            case 0:
                liRatio = liAzimuth;
                lfMin0 = static_cast<float>(lpState->nQ0MinMax & 0x7FFF);
                lfMax0 = static_cast<float>((lpState->nQ0MinMax >> 16) & 0x7FFF);
                lfMin1 = static_cast<float>(lpState->nQ1MinMax & 0x7FFF);
                lfMax1 = static_cast<float>((lpState->nQ1MinMax >> 16) & 0x7FFF);
                liCurve0 = (liCurves >> 28) & 0xF;
                liCurve1 = (liCurves >> 16) & 0xF;
                break;
            case 1:
                liRatio = liAzimuth - 0x4000;
                lfMin0 = static_cast<float>(lpState->nQ1MinMax & 0x7FFF);
                lfMax0 = static_cast<float>((lpState->nQ1MinMax >> 16) & 0x7FFF);
                lfMin1 = static_cast<float>(lpState->nQ2MinMax & 0x7FFF);
                lfMax1 = static_cast<float>((lpState->nQ2MinMax >> 16) & 0x7FFF);
                liCurve0 = (liCurves >> 16) & 0xF;
                liCurve1 = (liCurves >> 24) & 0xF;
                break;
            case 2:
                liRatio = liAzimuth - 0x8000;
                lfMin0 = static_cast<float>(lpState->nQ2MinMax & 0x7FFF);
                lfMax0 = static_cast<float>((lpState->nQ2MinMax >> 16) & 0x7FFF);
                lfMin1 = static_cast<float>(lpState->nQ3MinMax & 0x7FFF);
                lfMax1 = static_cast<float>((lpState->nQ3MinMax >> 16) & 0x7FFF);
                liCurve0 = (liCurves >> 24) & 0xF;
                liCurve1 = (liCurves >> 20) & 0xF;
                break;
            case 3:
                liRatio = liAzimuth - 0xC000;
                lfMin0 = static_cast<float>(lpState->nQ3MinMax & 0x7FFF);
                lfMax0 = static_cast<float>((lpState->nQ3MinMax >> 16) & 0x7FFF);
                lfMin1 = static_cast<float>(lpState->nQ0MinMax & 0x7FFF);
                lfMax1 = static_cast<float>((lpState->nQ0MinMax >> 16) & 0x7FFF);
                liCurve0 = (liCurves >> 20) & 0xF;
                liCurve1 = (liCurves >> 28) & 0xF;
                break;
            }

            if (lfDist0 > lfMax0 && lfDist0 > lfMax1)
            {
                lpProcs[li].p3DMixCtlData_U->dBRolloff = -10000;
                lpProcs[li].p3DMixCtlData_U->q15Rolloff = 0;
            }
            else
            {
                if (lfDist0 < lfMin0)
                    lfDist0 = lfMin0;
                if (lfDist1 < lfMin1)
                    lfDist1 = lfMin1;
                if (lfDist0 > lfMax0)
                    lfDist0 = lfMax0;
                if (lfDist1 > lfMax1)
                    lfDist1 = lfMax1;

                int qDist[2];
                qDist[0] = static_cast<int>(((lfDist0 - lfMin0) / (lfMax0 - lfMin0)) * 32767.0f /* 0x820AD310 */);
                qDist[1] = static_cast<int>(((lfDist1 - lfMin1) / (lfMax1 - lfMin1)) * 32767.0f /* 0x820AD310 */);
                lpProcs[li].p3DMixCtlData_U->q15Rolloff =
                    NFSMixShape::GetAzimShapeOutput(liCurve0, liCurve1, qDist, liRatio);
                lpProcs[li].p3DMixCtlData_U->dBRolloff =
                    NFSMixShape::GetdBFromQ15(lpProcs[li].p3DMixCtlData_U->q15Rolloff);

                if (lpState->nCURVEID_DOPPLER & 0xFFFF)
                {
                    // ARTIST reads the inputs again in both arms (0x82B4BFF8, 0x82B4C084); lfDelta and lfSpeed are our names.
                    const float lfDoppler = static_cast<float>(lpState->nCURVEID_DOPPLER & 0xFFFF);
                    float lfDist;
                    float lfCents;
                    if (liDistInput == 1)
                    {
                        int* lpInputs = lpProcs[li].p3DMixCtlData_U->pInputs;
                        const int liFlags = lpInputs[15];
                        lfDist = static_cast<float>(lpInputs[0]) * 0.01f /* 0x82002138 */;
                        if (!(liFlags & 0x80000000))
                        {
                            float lfSpeed = static_cast<float>(lpInputs[13]) * 0.01f /* 0x82002138 */ + lfDoppler;
                            if (lfSpeed <= 0.0f)
                                lfSpeed = lfDoppler;
                            lfSpeed = lfDoppler / lfSpeed;
                            lfCents = static_cast<float>(NFSMixShape::GetCentsFromPitchMult(lfSpeed));
                        }
                        else
                        {
                            lpProcs[li].p3DMixCtlData_U->pInputs[15] &= 0x7FFFFFFF;
                            lfCents = 0.0f;
                        }
                    }
                    else
                    {
                        int* lpInputs = lpProcs[li].p3DMixCtlData_U->pInputs;
                        const int liFlags = lpInputs[15];
                        lfDist = static_cast<float>(lpInputs[1]) * 0.01f /* 0x82002138 */;
                        if (!(liFlags & 0x40000000))
                        {
                            float lfSpeed = static_cast<float>(lpInputs[14]) * 0.01f /* 0x82002138 */ + lfDoppler;
                            if (lfSpeed <= 0.0f)
                                lfSpeed = lfDoppler;
                            lfSpeed = lfDoppler / lfSpeed;
                            lfCents = static_cast<float>(NFSMixShape::GetCentsFromPitchMult(lfSpeed));
                        }
                        else
                        {
                            lpProcs[li].p3DMixCtlData_U->pInputs[15] &= 0xBFFFFFFF;
                            lfCents = 0.0f;
                        }
                    }
                    if (lpProcs[li].p3DMixCtlData_U->fPrevDeltaDist == 0.0f)
                        lpProcs[li].p3DMixCtlData_U->fPrevDeltaDist = 1.0f;
                    float lfDelta;
                    if (lfDist > lpUnique->fPrevDist)
                        lfDelta = lfDist - lpProcs[li].p3DMixCtlData_U->fPrevDist;
                    else
                        lfDelta = lpProcs[li].p3DMixCtlData_U->fPrevDist - lfDist;
                    lpProcs[li].p3DMixCtlData_U->fPrevDeltaDist = lfDelta;
                    lpProcs[li].p3DMixCtlData_U->fPrevDist = lfDist;
                    lpProcs[li].p3DMixCtlData_U->DopplerCents += static_cast<int>((lfCents - static_cast<float>(lpProcs[li].p3DMixCtlData_U->DopplerCents)) * DOPPLER_SMOOTHING_FACTOR);
                }
            }
        }
        else
        {
            lpProcs[li].p3DMixCtlData_U->dBRolloff = -10000;
            lpProcs[li].p3DMixCtlData_U->q15Rolloff = 0;
            lpProcs[li].p3DMixCtlData_U->azimuth = 0;
            lpProcs[li].p3DMixCtlData_U->DopplerCents = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::UpdateAREvent @0x82B4B948 -- attack/release envelope.
// The packed times and curve ids come from nParam_00 (attack) and nParam_02
// (release).  Bits 8/10 of nEVTCTLID select gated/retrigger behavior.  The
// stage-remapping stores preserve continuity when a live release retriggers.
// ---------------------------------------------------------------------------
void NFSMixMap::UpdateAREvent(stEvtMixCtlProc* lpProc)
{
    stEvtMixCtlUniqueData* lpUnique = lpProc->pData_U;
    const int liID = lpProc->pData_S->pMapParms->nEVTCTLID;
    const bool lbTriggered = *lpUnique->pTriggerPtr != 0;
    const float lfAttack = static_cast<float>(lpProc->pData_S->pMapParms->nParam_00 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const float lfRelease = static_cast<float>(lpProc->pData_S->pMapParms->nParam_02 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const int liAttackCurve = (lpProc->pData_S->pMapParms->nParam_00 >> 12) & 0xF;
    const int liReleaseCurve = (lpProc->pData_S->pMapParms->nParam_02 >> 12) & 0xF;
    const bool lbRetrigger = (liID >> 10) & 1;
Restart:   // label in the audio library's symbols
    switch (lpUnique->eCurrentStage)
    {
    case eEnvelopeStage_Off:
        lpUnique->eCurrentStage = eEnvelopeStage_Attack;
        // fall through
    case eEnvelopeStage_Attack:
        if (lpUnique->msStageElapsed >= lfAttack)
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0x7FFF;
            goto Restart;
        }
        if (lfAttack == 0.0f)
        {
            lpUnique->qoutput = 0x7FFF;
        }
        else
        {
            const float lfStart = lpUnique->msStart;
            const float lfSpan = lfAttack - lfStart;
            float lfRatio = lpUnique->msStageElapsed - lfStart;
            if (lfSpan > 0.0f)
                lfRatio /= lfSpan;
            lpUnique->qoutput = static_cast<int>(
                NFSMixShape::GetFloatCurveOutput(liAttackCurve, lfRatio) * static_cast<float>(0x7FFF - lpUnique->qStart))
                + lpUnique->qStart;
        }
        break;

    default:   // release
        if (lpUnique->msStageElapsed < lfRelease)
        {
            if (lbTriggered && lbRetrigger)
            {
                lpUnique->eCurrentStage = eEnvelopeStage_Attack;
                if (lfRelease >= 16.666f /* 0x821483E4 */)
                    lpUnique->msStart = ((lfRelease - lpUnique->msStageElapsed) / lfRelease) * lfAttack;
                else
                    lpUnique->msStart = lfAttack;
                lpUnique->msStageElapsed = lpUnique->msStart;
                lpUnique->qStart = lpUnique->qoutput;
                goto Restart;
            }
            else
            {
                const float lfStart = lpUnique->msStart;
                const float lfSpan = lfRelease - lfStart;
                float lfRatio = lpUnique->msStageElapsed - lfStart;
                if (lfSpan > 0.0f)
                    lfRatio /= lfSpan;
                lpUnique->qoutput = lpUnique->qStart - static_cast<int>(
                    NFSMixShape::GetFloatCurveOutput(liReleaseCurve, 1.0f - lfRatio) * static_cast<float>(lpUnique->qStart));
            }
        }
        else
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0;
            lpUnique->eCurrentStage = eEnvelopeStage_Off;
            lpUnique->output = 0;
            lpUnique->qoutput = 0;
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::UpdateASREvent @0x82B4B5F0 -- attack/sustain/release envelope.
// nParam_00/_01/_02 contain attack/sustain/release respectively.  In gated
// mode the sustain stage follows the trigger; otherwise nParam_01 is its timer.
// ---------------------------------------------------------------------------
void NFSMixMap::UpdateASREvent(stEvtMixCtlProc* lpProc)
{
    stEvtMixCtlUniqueData* lpUnique = lpProc->pData_U;
    const int liID = lpProc->pData_S->pMapParms->nEVTCTLID;
    const bool lbTriggered = *lpUnique->pTriggerPtr != 0;
    const float lfAttack = static_cast<float>(lpProc->pData_S->pMapParms->nParam_00 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const float lfSustain = static_cast<float>(lpProc->pData_S->pMapParms->nParam_01 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const float lfRelease = static_cast<float>(lpProc->pData_S->pMapParms->nParam_02 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const int liAttackCurve = (lpProc->pData_S->pMapParms->nParam_00 >> 12) & 0xF;
    const int liReleaseCurve = (lpProc->pData_S->pMapParms->nParam_02 >> 12) & 0xF;
    const bool lbRetrigger = (liID >> 10) & 1;
    const bool lbGated = (liID >> 8) & 1;

Restart:   // label in the audio library's symbols
    switch (lpUnique->eCurrentStage)
    {
    case eEnvelopeStage_Off:
        lpUnique->eCurrentStage = eEnvelopeStage_Attack;
        // fall through
    case eEnvelopeStage_Attack:
        if (lbGated && !lbTriggered)
        {
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            if (lfAttack >= 16.666f /* 0x821483E4 */)
                lpUnique->msStart = ((lfAttack - lpUnique->msStageElapsed) / lfAttack) * lfRelease;
            else
                lpUnique->msStart = lfRelease;
            lpUnique->msStageElapsed = lpUnique->msStart;
            lpUnique->qStart = lpUnique->qoutput;
            goto Restart;
        }
        if (lpUnique->msStageElapsed >= lfAttack)
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Sustain;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0x7FFF;
            goto Restart;
        }
        if (lfAttack == 0.0f)
        {
            lpUnique->qoutput = 0x7FFF;
        }
        else
        {
            const float lfStart = lpUnique->msStart;
            const float lfSpan = lfAttack - lfStart;
            float lfRatio = lpUnique->msStageElapsed - lfStart;
            if (lfSpan > 0.0f)
                lfRatio /= lfSpan;
            lpUnique->qoutput = static_cast<int>(
                NFSMixShape::GetFloatCurveOutput(liAttackCurve, lfRatio) * static_cast<float>(0x7FFF - lpUnique->qStart))
                + lpUnique->qStart;
        }
        break;

    case eEnvelopeStage_Sustain:
        if (((lbTriggered == false) & lbGated) || (!lbGated && lpUnique->msStageElapsed > lfSustain))
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0x7FFF;
            goto Restart;
        }
        lpUnique->qoutput = 0x7FFF;
        if (lbGated)
            lpUnique->msStageElapsed = 0.0f;
        break;

    default:   // release
        if (lpUnique->msStageElapsed < lfRelease)
        {
            if (lbTriggered && lbRetrigger)
            {
                lpUnique->eCurrentStage = eEnvelopeStage_Attack;
                if (lfRelease >= 16.666f /* 0x821483E4 */)
                    lpUnique->msStart = ((lfRelease - lpUnique->msStageElapsed) / lfRelease) * lfAttack;
                else
                    lpUnique->msStart = lfAttack;
                lpUnique->msStageElapsed = lpUnique->msStart;
                lpUnique->qStart = lpUnique->qoutput;
                goto Restart;
            }
            else
            {
                const float lfStart = lpUnique->msStart;
                const float lfSpan = lfRelease - lfStart;
                float lfRatio = lpUnique->msStageElapsed - lfStart;
                if (lfSpan > 0.0f)
                    lfRatio /= lfSpan;
                lpUnique->qoutput = lpUnique->qStart - static_cast<int>(
                    (1.0f - NFSMixShape::GetFloatCurveOutput(liReleaseCurve, 1.0f - lfRatio)) * static_cast<float>(lpUnique->qStart));
            }
        }
        else
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0;
            lpUnique->eCurrentStage = eEnvelopeStage_Off;
            lpUnique->output = 0;
            lpUnique->qoutput = 0;
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::UpdateADSREvent @0x82B4B168 -- attack/decay/sustain/release.
// The compact record stores attack in nParam_00, sustain duration + decay
// duration/curve in nParam_01, and release duration/curve + sustain Q15 in
// nParam_02.  The switch/continue form mirrors ARTIST's stage machine.
// ---------------------------------------------------------------------------
void NFSMixMap::UpdateADSREvent(stEvtMixCtlProc* lpProc)
{
    stEvtMixCtlUniqueData* lpUnique = lpProc->pData_U;
    const int liID = lpProc->pData_S->pMapParms->nEVTCTLID;
    const bool lbTriggered = *lpUnique->pTriggerPtr != 0;
    const int liAttackCurve = (lpProc->pData_S->pMapParms->nParam_00 >> 12) & 0xF;
    const float lfAttack = static_cast<float>(lpProc->pData_S->pMapParms->nParam_00 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const int liDecayCurve = (lpProc->pData_S->pMapParms->nParam_01 >> 12) & 0xF;
    const int liReleaseCurve = (lpProc->pData_S->pMapParms->nParam_02 >> 12) & 0xF;
    const float lfDecay = static_cast<float>((lpProc->pData_S->pMapParms->nParam_01 >> 16) & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const float lfSustain = static_cast<float>(lpProc->pData_S->pMapParms->nParam_01 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const float lfRelease = static_cast<float>(lpProc->pData_S->pMapParms->nParam_02 & 0xFFF) * 16.66667f /* 0x821483E8 */;
    const int liSustain = lpProc->pData_S->pMapParms->nParam_02 >> 16;
    const bool lbRetrigger = (liID >> 10) & 1;
    const bool lbGated = (liID >> 8) & 1;

Restart:   // label in the audio library's symbols
    switch (lpUnique->eCurrentStage)
    {
    case eEnvelopeStage_Off:
        lpUnique->eCurrentStage = eEnvelopeStage_Attack;
        // fall through
    case eEnvelopeStage_Attack:
        if (lbGated && !lbTriggered)
        {
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            if (lfAttack >= 16.666f /* 0x821483E4 */)
                lpUnique->msStart = ((lfAttack - lpUnique->msStageElapsed) / lfAttack) * lfRelease;
            else
                lpUnique->msStart = lfRelease;
            lpUnique->msStageElapsed = lpUnique->msStart;
            lpUnique->qStart = lpUnique->qoutput;
            goto Restart;
        }
        if (lpUnique->msStageElapsed >= lfAttack)
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Decay;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0x7FFF;
            goto Restart;
        }
        if (lfAttack <= 16.666f /* 0x821483E4 */)
        {
            lpUnique->qoutput = 0x7FFF;
        }
        else
        {
            const float lfStart = lpUnique->msStart;
            const float lfSpan = lfAttack - lfStart;
            float lfRatio = lpUnique->msStageElapsed - lfStart;
            if (lfSpan > 0.0f)
                lfRatio /= lfSpan;
            lpUnique->qoutput = static_cast<int>(
                NFSMixShape::GetFloatCurveOutput(liAttackCurve, lfRatio) * static_cast<float>(0x7FFF - lpUnique->qStart))
                + lpUnique->qStart;
        }
        break;

    case eEnvelopeStage_Decay:
        if ((lbTriggered == false) & lbGated)
        {
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            lpUnique->qStart = lpUnique->qoutput;
            lpUnique->msStart = ((lfDecay - lpUnique->msStageElapsed) / lfDecay) * lfRelease;
            lpUnique->msStageElapsed = lpUnique->msStart;
            goto Restart;
        }
        if ((!lbGated || lbTriggered) && lpUnique->msStageElapsed > lfDecay)
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Sustain;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = liSustain;
            goto Restart;
        }
        {
            const float lfStart = lpUnique->msStart;
            const float lfSpan = lfDecay - lfStart;
            float lfRatio = lpUnique->msStageElapsed - lfStart;
            if (lfSpan > 0.0f)
                lfRatio /= lfSpan;
            lpUnique->qoutput = static_cast<int>(
                (1.0f - NFSMixShape::GetFloatCurveOutput(liDecayCurve, 1.0f - lfRatio))
                * static_cast<float>(liSustain - lpUnique->qStart)) + lpUnique->qStart;
        }
        break;

    case eEnvelopeStage_Sustain:
        if (((lbTriggered == false) & lbGated) || (!lbGated && lpUnique->msStageElapsed > lfSustain))
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->eCurrentStage = eEnvelopeStage_Release;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = liSustain;
            goto Restart;
        }
        lpUnique->qoutput = liSustain;
        if (lbGated)
            lpUnique->msStageElapsed = 0.0f;
        break;

    default:   // release
        if (lpUnique->msStageElapsed < lfRelease)
        {
            if (lbTriggered && lbRetrigger)
            {
                lpUnique->eCurrentStage = eEnvelopeStage_Attack;
                if (lfRelease >= 16.666f /* 0x821483E4 */)
                    lpUnique->msStart = ((lfRelease - lpUnique->msStageElapsed) / lfRelease) * lfAttack;
                else
                    lpUnique->msStart = lfAttack;
                lpUnique->msStageElapsed = lpUnique->msStart;
                lpUnique->qStart = lpUnique->qoutput;
                goto Restart;
            }
            else
            {
                const float lfStart = lpUnique->msStart;
                const float lfSpan = lfRelease - lfStart;
                float lfRatio = lpUnique->msStageElapsed - lfStart;
                if (lfSpan > 0.0f)
                    lfRatio /= lfSpan;
                lpUnique->qoutput = lpUnique->qStart - static_cast<int>(
                    (1.0f - NFSMixShape::GetFloatCurveOutput(liReleaseCurve, 1.0f - lfRatio)) * static_cast<float>(lpUnique->qStart));
            }
        }
        else
        {
            lpUnique->msStageElapsed = 0.0f;
            lpUnique->msStart = 0.0f;
            lpUnique->qStart = 0;
            lpUnique->eCurrentStage = eEnvelopeStage_Off;
            lpUnique->output = 0;
            lpUnique->qoutput = 0;
        }
        break;
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::UpdateEvtMixCtls @0x82B4C2A8 -- advance every event envelope,
// convert its Q15 envelope through the authored swing, then compound the
// optional scale inputs.  ARTIST reads both the event type and scale count with
// byte loads from big-endian words; the host equivalents are bits [24..27] and
// [24..31] respectively.
// ---------------------------------------------------------------------------
void NFSMixMap::UpdateEvtMixCtls()
{
    stEvtMixCtlProc* lpProc = m_pEvtMixCtlProc;
    for (int liEvt = 0; liEvt < m_EventCtlsAdded; ++liEvt, ++lpProc)
    {
        stEvtMixCtlUniqueData* lpUnique = lpProc->pData_U;
        stEvtMixCtlSharedData* lpShared = lpProc->pData_S;

        if (lpUnique->eCurrentStage == eEnvelopeStage_Off && *lpUnique->pTriggerPtr == 0)
        {
            lpUnique->ClearAll();
            const bool lbLogScale = (lpShared->pMapParms->nEVTCTLID >> 9) & 1;
            if (lbLogScale)
                lpUnique->output = -10000;
        }
        else
        {
            lpUnique->msStageElapsed += m_msDeltaTime;
            switch ((lpProc->pData_S->pMapParms->nEVTCTLID >> 24) & 0xF)
            {
            case 0:
                UpdateAREvent(lpProc);
                break;
            case 1:
                UpdateASREvent(lpProc);
                break;
            case 3:
                UpdateADSREvent(lpProc);
                break;
            // ARTIST's table 0x82B4C390 has five entries: 2 and 4 lead behind the switch. A table that long means that
            // type 4 had a statement of its own here, which left no code; no build says which. This one only takes its place.
            case 2:
                break;
            case 4:
                {
                    stEvtMixCtlUniqueData* lpUniqueData = lpProc->pData_U;
                }
                break;
            }

            // The low half of the swing word is a signed 16-bit dB.
            int liSwing = lpShared->pMapParms->nUScaleCntSwing & 0xFFFF;
            if (liSwing & 0x8000)
                liSwing |= 0xFFFF0000;

            const bool lbLogScale = (lpShared->pMapParms->nEVTCTLID >> 9) & 1;
            if (!lbLogScale)
            {
                if (liSwing > 0)
                {
                    lpUnique->output = NFSMixShape::GetdBFromQ15(
                        ((lpUnique->qoutput * lpShared->nRatio) >> 15) - lpShared->nRatio + 0x7FFF) + lpShared->nOffset;
                }
                else
                {
                    lpUnique->output = NFSMixShape::GetdBFromQ15(
                        0x7FFF - ((lpUnique->qoutput * lpShared->nRatio) >> 15));
                }
            }
            else
            {
                lpUnique->output = NFSMixShape::GetdBFromQ15(lpUnique->qoutput);
            }

            if (lpProc->pData_U->ppScaleRatios)
            {
                int liScale = 0x7FFF;
                for (int liRatio = 0; liRatio < ((lpProc->pData_S->pMapParms->nUScaleCntSwing >> 24) & 0xFF); ++liRatio)
                    liScale = (*lpProc->pData_U->ppScaleRatios[liRatio] * liScale) >> 15;

                if (!lbLogScale)
                {
                    lpProc->pData_U->output = (lpProc->pData_U->output * liScale) >> 15;
                }
                else
                {
                    lpProc->pData_U->output = NFSMixShape::GetdBFromQ15(
                        (NFSMixShape::GetQ15FromHundredthsdB(lpProc->pData_U->output) * liScale) >> 15);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::PreProcessMixMap @0x82B48498 -- ~1.5KB blob-walk that
// reads the MixMap section headers (state/ctl/3D/event/channel) and accumulates the
// m_n* counts AllocateMixerMemory then sizes its blocks from. Bodied in the allocation
// pass (it pairs with AllocateMixerMemory + the mixer allocator).
// ---------------------------------------------------------------------------
void NFSMixMap::PreProcessMixMap()
{
    if (dmxdbgprintctl & 0x80)
        mpMixerInterface->DMixPrintf("NFSMixMap::PreProcessMixMap() Entered\n");

    stMixMapHeader* lpMapHdr = reinterpret_cast<stMixMapHeader*>(m_pMixMap);
    int* lpStateOffsets = reinterpret_cast<int*>(reinterpret_cast<char*>(lpMapHdr) + lpMapHdr->StateTableOffset);

    stMixCtlHdr* lpMixCtlHdr;
    ResetMapData();
    SetupStateRefCount();
    m_nStateMapCount = 0;

    for (int liState = 0; liState < lpMapHdr->NumStates; ++liState)
    {
        if (*lpStateOffsets != -1)
        {
            stMixMapStateHdr* lpStateHdr = reinterpret_cast<stMixMapStateHdr*>(
                reinterpret_cast<char*>(lpMapHdr) + *lpStateOffsets);
            m_nStateMapCount += m_StateRefCount[liState];
            if (dmxdbgprintctl & 0x80)
                mpMixerInterface->DMixPrintf(
                    "NFSMixMap::PreProcessMixMap(): State: %d, State Instances: %d, m_nStateMapCount: %d \n",
                    liState, m_StateRefCount[liState], m_nStateMapCount);

            lpMixCtlHdr = 0;
            if (lpStateHdr->OffsetMixCtlData != -1)
                lpMixCtlHdr = reinterpret_cast<stMixCtlHdr*>(reinterpret_cast<char*>(lpStateHdr) + lpStateHdr->OffsetMixCtlData);
            if (lpStateHdr->OffsetMixCtlData != -1)
            {
                int* lpInputIDs = static_cast<int*>(
                    operator new[](sizeof(int) * lpMixCtlHdr->NumMixCtls, "Temp MIXMAP ALLOC"));

                m_MixCtlsAdded += lpMixCtlHdr->NumMixCtls * m_StateRefCount[liState];
                m_SharedMixCtlCount += lpMixCtlHdr->NumMixCtls;
                m_DataProcsAdded += lpMixCtlHdr->NumNewMixDataProcs * m_StateRefCount[liState];

                stMixCtlParams* lpParams = reinterpret_cast<stMixCtlParams*>(lpMixCtlHdr + 1);
                for (int liCtl = 0; liCtl < lpMixCtlHdr->NumMixCtls; ++liCtl)
                {
                    const int liNumScales = (lpParams->nUScaleCntSwing >> 16) & 0xF;
                    const int liCurve = (lpParams->nINPUTID >> 24) & 0xF;
                    bool lbNew = true;
                    lpInputIDs[liCtl] = lpParams->nINPUTID;
                    for (int liPrev = 0; liPrev < liCtl; ++liPrev)
                    {
                        if (lpInputIDs[liPrev] == lpParams->nINPUTID)
                            lbNew = false;
                    }
                    if (lbNew == true)
                        m_CurveProcsTotal[liCurve][0] += m_StateRefCount[liState];

                    int* lpScaleIDs = reinterpret_cast<int*>(lpParams + 1);
                    int liScales = 0;
                    for (int liInput = 0; liInput < liNumScales; ++liInput)
                    {
                        const int liInputState = (*lpScaleIDs >> 16) & 0xFF;
                        if (liInputState != liState)
                            liScales += m_StateRefCount[liInputState];
                        else
                            ++liScales;
                        ++lpScaleIDs;
                    }
                    m_ScaleParamsAdded += m_StateRefCount[liState] * liScales;
                    lpParams = reinterpret_cast<stMixCtlParams*>(
                        reinterpret_cast<int*>(lpParams) + liNumScales + 2);
                }
                operator delete[](lpInputIDs);
            }

            if (lpStateHdr->Offset3DMixCtlData != -1)
            {
                st3DMixCtlHdr* lpHdr = reinterpret_cast<st3DMixCtlHdr*>(
                    reinterpret_cast<char*>(lpStateHdr) + lpStateHdr->Offset3DMixCtlData);
                const int liNum3DMixCtls = lpHdr->Num3DMixCtls & 0xFF;
                m_3DMixCtlsAdded += m_StateRefCount[liState] * liNum3DMixCtls;
                m_Shared3DMixCtlCount += liNum3DMixCtls;

                st3DMixCtlParams* lpParams = reinterpret_cast<st3DMixCtlParams*>(lpHdr + 1);
                int liCamStates = 0;
                for (int liCtl = 0; liCtl < lpHdr->Num3DMixCtls; ++liCtl)
                {
                    liCamStates += (lpParams->nINPUTID >> 24) & 0xF;
                    lpParams = reinterpret_cast<st3DMixCtlParams*>(
                        reinterpret_cast<char*>(lpParams) + ((lpParams->nINPUTID >> 24) & 0xF) * sizeof(st3DStateParams));   // no +4: 0x82B48788
                }
                m_n3DCamStatesAdded += liCamStates;
            }

            if (lpStateHdr->OffsetEventCtlData != -1)
            {
                stMixEventHdr* lpHdr = reinterpret_cast<stMixEventHdr*>(
                    reinterpret_cast<char*>(lpStateHdr) + lpStateHdr->OffsetEventCtlData);
                int liScales = 0;
                stMixEvtParams* lpParams = reinterpret_cast<stMixEvtParams*>(lpHdr + 1);
                m_EventCtlsAdded += m_StateRefCount[liState] * lpHdr->NumEvents;
                m_SharedEvtMixCtlCount += lpHdr->NumEvents;
                for (int liCtl = 0; liCtl < lpHdr->NumEvents; ++liCtl)
                {
                    const int liNumScales = (lpParams->nUScaleCntSwing >> 16) & 0xF;
                    int* lpScaleIDs = reinterpret_cast<int*>(lpParams + 1);
                    for (int liInput = 0; liInput < liNumScales; ++liInput)
                    {
                        const int liInputState = (*lpScaleIDs >> 16) & 0xFF;
                        if (liInputState != liState)
                            liScales += m_StateRefCount[liInputState];
                        else
                            ++liScales;
                        ++lpScaleIDs;
                    }
                    lpParams = reinterpret_cast<stMixEvtParams*>(
                        reinterpret_cast<int*>(lpParams) + liNumScales + 6);
                }
                m_ScaleParamsAdded += m_StateRefCount[liState] * liScales;
            }

            if (lpStateHdr->OffsetSubMixData != -1)
            {
                stMixChHdr* lpHdr = reinterpret_cast<stMixChHdr*>(
                    reinterpret_cast<char*>(lpStateHdr) + lpStateHdr->OffsetSubMixData);
                m_SharedSubMixCount += lpHdr->NumMixChannels;
                m_SubMixChannelsAdded += lpHdr->NumMixChannels * m_StateRefCount[liState];
                int* lpData = reinterpret_cast<int*>(lpHdr + 1);
                for (int liChannel = 0; liChannel < lpHdr->NumMixChannels; ++liChannel)
                {
                    const int liNumInputs = (*lpData >> 16) & 0xFF;
                    lpData += 2;
                    int liInputs = 0;
                    for (int liInput = 0; liInput < liNumInputs; ++liInput)
                    {
                        const int liInputState = (*lpData >> 16) & 0xFF;
                        if (liInputState != liState)
                            liInputs += m_StateRefCount[liInputState];
                        else
                            ++liInputs;
                        ++lpData;
                    }
                    m_nTotalSubChannelInputs += m_StateRefCount[liState] * liInputs;
                }
            }

            if (lpStateHdr->OffsetMasterMixData != -1)
            {
                stMixChHdr* lpHdr = reinterpret_cast<stMixChHdr*>(
                    reinterpret_cast<char*>(lpStateHdr) + lpStateHdr->OffsetMasterMixData);
                m_nTotalUniqueMasterChannels += (m_StateRefCount[liState] + 1) * lpHdr->NumUniqueSFXOBJs;
                m_SharedMasterMixCount += lpHdr->NumMixChannels;
                m_MasterChannelsAdded += lpHdr->NumMixChannels * m_StateRefCount[liState];
                int* lpData = reinterpret_cast<int*>(lpHdr + 1);
                for (int liChannel = 0; liChannel < lpHdr->NumMixChannels; ++liChannel)
                {
                    const int liNumInputs = (*lpData >> 16) & 0xFF;
                    lpData += 3;
                    int liInputs = 0;
                    for (int liInput = 0; liInput < liNumInputs; ++liInput)
                    {
                        const int liInputState = (*lpData >> 16) & 0xFF;
                        if (liInputState != liState)
                            liInputs += m_StateRefCount[liInputState];
                        else
                            ++liInputs;
                        ++lpData;
                    }
                    m_nTotalMasterChannelInputs += m_StateRefCount[liState] * liInputs;
                }
            }
        }

        if (dmxdbgprintctl & 1)
            mpMixerInterface->DMixPrintf(
                "This State Has:\n    %d Instances,\n    %d MixCtls,\n    %d 3DMixCtls,\n    %d EvtMixCtls,\n"
                "     %dSubChannels,\n     %d Master Channels,\n     %d Scale Inputs \n",
                m_StateRefCount[liState], m_MixCtlsAdded, m_3DMixCtlsAdded, m_EventCtlsAdded,
                m_SubMixChannelsAdded, m_MasterChannelsAdded, m_ScaleParamsAdded);
        ++lpStateOffsets;
    }

    for (int liCurve = 0; liCurve < 10; ++liCurve)
        m_CurveProcsAdded += m_CurveProcsTotal[liCurve][0];
}

void NFSMixMap::SetupStateRefCount()
{
    int* lpStateOffsets = reinterpret_cast<int*>(
        reinterpret_cast<unsigned int>(m_pMMHdr) + m_pMMHdr->StateTableOffset);
    for (int liState = 0; liState < m_pMMHdr->NumStates; ++liState)
    {
        m_StateRefCount[liState] = 0;
        if (*lpStateOffsets != -1)
            m_StateRefCount[liState] = mpMixerInterface->GetStateCount(liState);
        ++lpStateOffsets;
    }
}

// The next 16-word input block of the DMix objects (inlined at 0x82B4A750 and 0x82B4A7E0).
int* NFSMixMap::GetNextInputBlock(bool lbAdvance)
{
    int* lpBlock = &m_pDynMixInputBlocks[m_nAssignedInputBlocks * 16];
    if (lbAdvance)
        ++m_nAssignedInputBlocks;
    for (int li = 0; li < 16; ++li)
        lpBlock[li] = 0;
    return lpBlock;
}

// ---------------------------------------------------------------------------
// Cursor / block-pointer helpers used by the allocate/assign passes.
// Each returns the current slot and advances its allocation cursor. ARTIST-verified.
// ---------------------------------------------------------------------------

// GetProcessMixCtlPtr @0x82B49500 -- next mix-ctl proc slot; bump the assigned count
// only when lbAdvance != 0 (X360 stride 8 == sizeof stMixCtlProc -> x64 array index).
stMixCtlProc* NFSMixMap::GetProcessMixCtlPtr(bool lbAdvance)
{
    stMixCtlProc* lpProc = &m_pMixCtlProc[m_nAssignedMixCtlProc]; // r10*8 + (+0x190)
    if (lbAdvance)
        ++m_nAssignedMixCtlProc;                                  // *(+0x13C) += 1
    return lpProc;
}

// GetMasterChannelOutputArrayPtr @0x82B495F0 -- &outputBlock[cursor]; cursor += liN*16.
int* NFSMixMap::GetMasterChannelOutputArrayPtr(int liN)
{
    int* lpPtr = &m_pMasterChannelOutputArrayBlock[m_CurrentMasterOutputBlockOffset]; // off*4 + (+0x178)
    m_CurrentMasterOutputBlockOffset += liN * 16;                                     // (+0x228) += 16*liN
    return lpPtr;
}

// GetMasterChannelInputPtr @0x82B49618 -- &inputBlock[cursor]; cursor += liN.
int* NFSMixMap::GetMasterChannelInputPtr(int liN)
{
    int* lpPtr = &m_pMasterChannelInputs[m_CurrentMasterInputBlockOffset];
    m_CurrentMasterInputBlockOffset += liN;                                // (+0x220) += liN
    return lpPtr;
}

// GetSubChannelInputPtr @0x82B49638 -- &subInputBlock[cursor]; cursor += liN.
int* NFSMixMap::GetSubChannelInputPtr(int liN)
{
    int* lpPtr = &m_pSubChannelInputs[m_CurrentSubInputBlockOffset];
    m_CurrentSubInputBlockOffset += liN;                             // (+0x224) += liN
    return lpPtr;
}

// GetMapStateCopies @0x82B49658 -- the state's ref-count, or 0 if out of range.
int NFSMixMap::GetMapStateCopies(int liState)
{
    if (liState < m_pMMHdr->NumStates)
        return m_StateRefCount[liState];
    return 0;
}

// ---------------------------------------------------------------------------
// "Next slot" allocators @0x82B48F88 / 0x48FB8 / 0x49048 / 0x49078 / 0x490E0 /
// 0x49110 / 0x49178 / 0x491D8. Uniform: return &m_p<X>[m_nAssigned<X>]; if the
// advance flag is set, ++m_nAssigned<X>. X360 indexes with the record's byte stride;
// modelled as the real x64 array index. (Member-name mapping ARTIST-verified, e.g.
// GetNextMasterMixProc: counter +0x154, array +0x1C0.)
// ---------------------------------------------------------------------------
stEvtMixCtlProc* NFSMixMap::GetNextEvtMixCtlProc(bool lbAdvance)
{
    stEvtMixCtlProc* lp = &m_pEvtMixCtlProc[m_nAssignedEvtMixCtlProc];
    if (lbAdvance) ++m_nAssignedEvtMixCtlProc;
    return lp;
}
stEvtMixCtlSharedData* NFSMixMap::GetNextEvtMixCtlShared(bool lbAdvance)
{
    stEvtMixCtlSharedData* lp = &m_pEvtMixCtlData_S[m_nAssignedEvtMixCtlShared];
    if (lbAdvance) ++m_nAssignedEvtMixCtlShared;
    return lp;
}
st3DMixCtlProc* NFSMixMap::GetNext3DMixCtlProc(bool lbAdvance)
{
    st3DMixCtlProc* lp = &m_p3DMixCtlProc[m_nAssigned3DMixCtlProc];
    if (lbAdvance) ++m_nAssigned3DMixCtlProc;
    return lp;
}
st3DMixCtlSharedData* NFSMixMap::GetNext3DMixCtlShared(bool lbAdvance)
{
    st3DMixCtlSharedData* lp = &m_p3DMixCtlData_S[m_nAssigned3DMixCtlShared];
    if (lbAdvance) ++m_nAssigned3DMixCtlShared;
    return lp;
}
stMasterMixChProc* NFSMixMap::GetNextMasterMixProc(bool lbAdvance)
{
    stMasterMixChProc* lp = &m_pMasterChProc[m_nAssignedMasterMixProc]; // +0x1C0 / +0x154
    if (lbAdvance) ++m_nAssignedMasterMixProc;
    return lp;
}
stMasterMixChSharedData* NFSMixMap::GetNextMasterMixShared(bool lbAdvance)
{
    stMasterMixChSharedData* lp = &m_pMasterChData_S[m_nAssignedMasterMixShared];
    if (lbAdvance) ++m_nAssignedMasterMixShared;
    return lp;
}
stSubMixChProc* NFSMixMap::GetNextSubMixProc(bool lbAdvance)
{
    stSubMixChProc* lp = &m_pSubChProc[m_nAssignedSubMixProc];
    if (lbAdvance) ++m_nAssignedSubMixProc;
    return lp;
}
stMixChSharedData* NFSMixMap::GetNextSubMixShared(bool lbAdvance)
{
    stMixChSharedData* lp = &m_pSubChData_S[m_nAssignedSubMixShared];
    if (lbAdvance) ++m_nAssignedSubMixShared;
    return lp;
}

// ---------------------------------------------------------------------------
// NFSMixMap::ResetMapData @0x82B482B0 -- zero every runtime accumulator counter,
// allocation cursor, and allocated-block pointer (called before (re)building the map).
// Store-for-store in the ARTIST order (all writes are 0). Preserves the identity fields
// (vtable / mNumStates / m_StateRefCount / mpMixerInterface / m_pNFSMixMaster / m_pMMHdr /
//  m_MapType / m_fDeltaTime* / m_pMasterMixMap / m_pMixMap / m_nStateMapCount / DMixIO
//  arrays / m_fDeltaTimeRatio).
// ---------------------------------------------------------------------------
void NFSMixMap::ResetMapData()
{
    m_nAssignedMixMapStates = 0;         // +0xC0
    m_MixCtlsAdded = 0;                  // +0x1D0
    m_SharedMixCtlCount = 0;             // +0xC4
    m_nAssignedMixCtlProc = 0;           // +0x13C
    m_AssignedMixCtlsShared = 0;         // +0x140
    m_AssignedMixCtlsUnique = 0;         // +0x144
    m_ScaleParamsAdded = 0;              // +0xD4
    m_ScaleParamsIDCount = 0;            // +0xD8
    for (int li = 0; li < 10; ++li)      // ARTIST 0x82B482DC clears one pair per iteration.
    {
        m_CurveProcsTotal[li][0] = 0;
        m_CurveProcsTotal[li][1] = 0;
    }
    m_3DMixCtlsAdded = 0;                // +0x1D4
    m_EventCtlsAdded = 0;               // +0x1E0
    m_nAssignedDMixIOBlocks = 0;         // +0xB4
    m_nAssignedDMix3DIOBlocks = 0;       // +0xB8
    m_nAssignedInputBlocks = 0;          // +0xBC
    m_nAssigned3DMixCtlProc = 0;         // +0x160
    m_nAssigned3DMixCtlShared = 0;       // +0x164
    m_nAssigned3DMixCtlUnique = 0;       // +0x168
    m_nAssignedEvtMixCtlProc = 0;        // +0x16C
    m_nAssignedEvtMixCtlShared = 0;      // +0x170
    m_nAssignedEvtMixCtlUnique = 0;      // +0x174
    m_PrevCamState = 0;                  // +0x7C
    m_CurCamState = 0;                   // +0x80
    m_Shared3DMixCtlCount = 0;           // +0x134
    m_SharedEvtMixCtlCount = 0;          // +0x138
    m_SubMixChannelsAdded = 0;           // +0x1D8
    m_SharedSubMixCount = 0;             // +0x12C
    m_nAssignedSubMixProc = 0;           // +0x148
    m_nAssignedSubMixShared = 0;         // +0x14C
    m_nAssignedSubMixUnique = 0;         // +0x150
    m_MasterChannelsAdded = 0;           // +0x1DC
    m_SharedMasterMixCount = 0;          // +0x130
    m_nAssignedMasterMixProc = 0;        // +0x154
    m_nAssignedMasterMixShared = 0;      // +0x158
    m_nAssignedMasterMixUnique = 0;      // +0x15C
    m_CurrentStateProcBlockOffset = 0;   // +0x20C
    m_nTotalMasterChannelInputs = 0;     // +0x1E8
    m_CurrentMasterInputBlockOffset = 0; // +0x220
    m_CurrentSubInputBlockOffset = 0;    // +0x224
    m_CurrentMasterOutputBlockOffset = 0;// +0x228
    m_CurrentMasterChannelPtrBlockOffset = 0; // +0x21C
    m_CurrentSubChannelPtrBlockOffset = 0;    // +0x218
    m_Current3DMixCtlPtrBlockOffset = 0;      // +0x214
    m_CurrentEvtMixCtlPtrBlockOffset = 0;     // +0x210
    m_nTotalMasterChannel3DOutputs = 0;  // +0x1EC
    m_nTotalSubChannelInputs = 0;        // +0x1F0
    m_nTotalSubChannel3DOutputs = 0;     // +0x1F4
    m_nTotalUniqueMasterChannels = 0;    // +0x1F8
    m_SFXOBJsAdded = 0;                  // +0x1C4
    m_SFXCTLsAdded = 0;                  // +0x1C8
    m_DataProcsAdded = 0;               // +0x1CC
    m_n3DCamStatesAdded = 0;             // +0x1E4
    m_SharedMixCtlsAssigned = 0;         // +0xC8
    m_UniqueMixCtlsAssigned = 0;         // +0xCC
    m_CurveProcsAdded = 0;               // +0xD0
    m_CurrentMasterInputOffset = 0;      // +0x1FC
    m_CurrentSubInputOffset = 0;         // +0x200
    m_pStateProcMemBlock = 0;            // +0x9C
    m_pDynMixInputBlocks = 0;            // +0x17C
    m_pScalePtrArray = 0;                // +0x180
    m_pCurveDataArray = 0;               // +0x184
    m_pMixCtlData_S = 0;                 // +0x188
    m_pMixCtlData_U = 0;                 // +0x18C
    m_pMixCtlProc = 0;                   // +0x190
    m_pEvtMixCtlProc = 0;                // +0x194
    m_pEvtMixCtlData_S = 0;              // +0x198
    m_pEvtMixCtlData_U = 0;              // +0x19C
    m_p3DMixCtlProc = 0;                 // +0x1A0
    m_p3DMixCtlData_S = 0;               // +0x1A4
    m_p3DMixCtlData_U = 0;               // +0x1A8
    m_pSubChData_S = 0;                  // +0x1AC
    m_pSubChData_U = 0;                  // +0x1B0
    m_pSubChProc = 0;                    // +0x1B4
    m_pMasterChData_S = 0;               // +0x1B8
    m_pMasterChData_U = 0;               // +0x1BC
    m_pMasterChProc = 0;                 // +0x1C0
    m_pMasterChannelInputs = 0;          // +0x204
    m_pSubChannelInputs = 0;             // +0x208
    m_pMasterChannelOutputArrayBlock = 0;// +0x178
}

// ===========================================================================
//  Wave-F1 additions -- the remaining faithfully-recoverable NFSMixMap bodies.
//  Store-for-store from BURNOUT_X360_ARTIST.XEX. See NFSMixMap.hpp for the layout.
// ===========================================================================

// ---------------------------------------------------------------------------
// NFSMixMap::AssignSFXCallbacks @0x82B481B8 -- *(this+0x6C) = a2 (the driving host).
// ---------------------------------------------------------------------------
void NFSMixMap::AssignSFXCallbacks(void* lpOwner)
{
    mpMixerInterface = reinterpret_cast<Nicotine::IDynamicMixer*>(lpOwner); // +0x6C
}

// ---------------------------------------------------------------------------
// "Next slot" UNIQUE-record allocators (twins of the committed shared/proc getters).
// ---------------------------------------------------------------------------

// GetNextEvtMixCtlUnique @0x82B48FF0 -- zero the fresh record (flt_82001CC0 == 0.0),
// return &m_pEvtMixCtlData_U[m_nAssignedEvtMixCtlUnique]; bump the count if advancing.
stEvtMixCtlUniqueData* NFSMixMap::GetNextEvtMixCtlUnique(bool lbAdvance)
{
    stEvtMixCtlUniqueData* lp = &m_pEvtMixCtlData_U[m_nAssignedEvtMixCtlUnique]; // +0x19C / +0x174
    lp->msStageElapsed = 0.0f;              // +0x04
    lp->qStart         = 0;                 // +0x08
    lp->msStart        = 0.0f;              // +0x0C
    lp->eCurrentStage  = eEnvelopeStage_Off;// +0x00 (== 0)
    lp->qoutput        = 0;                 // +0x1C
    lp->output         = 0;                 // +0x18
    if (lbAdvance) ++m_nAssignedEvtMixCtlUnique;
    return lp;
}

// GetNextMasterMixUnique @0x82B49140 -- &m_pMasterChData_U[m_nAssignedMasterMixUnique].
stMasterMixChUniqueData* NFSMixMap::GetNextMasterMixUnique(bool lbAdvance)
{
    stMasterMixChUniqueData* lp = &m_pMasterChData_U[m_nAssignedMasterMixUnique]; // +0x1BC / +0x15C
    if (lbAdvance) ++m_nAssignedMasterMixUnique;
    return lp;
}

// GetNextSubMixUnique @0x82B491A8 -- &m_pSubChData_U[m_nAssignedSubMixUnique].
stMixChUniqueData* NFSMixMap::GetNextSubMixUnique(bool lbAdvance)
{
    stMixChUniqueData* lp = &m_pSubChData_U[m_nAssignedSubMixUnique]; // +0x1B0 / +0x150
    if (lbAdvance) ++m_nAssignedSubMixUnique;
    return lp;
}

// GetNextMapState @0x82B49210 -- byte-offset cursor over the NFSMixMapState object memory
// (m_pStateProcMemBlock, +0x9C). FLAG (PC pointer-width): the X360 cursor steps 0x60
// (== X360 sizeof NFSMixMapState); the object block is allocated at PC sizeof stride, so
// the raw 0x60 step diverges on x64. Kept X360-faithful; reconciled with AllocateMixerMemory's
// stride when the (currently absent) NFSMixMapState build chain lands.
NFSMixMapState* NFSMixMap::GetNextMapState(bool lbAdvance)
{
    NFSMixMapState* lp = reinterpret_cast<NFSMixMapState*>(
        reinterpret_cast<char*>(m_pStateProcMemBlock) + m_CurrentStateProcBlockOffset);
    if (lbAdvance) m_CurrentStateProcBlockOffset += sizeof(NFSMixMapState);
    return lp;
}

// ---------------------------------------------------------------------------
// NFSMixMap::GetCurveDataPtr @0x82B49238 -- find (or append) the curve-proc slot for a
// mix-control parameter. The curve type is bits[24..27] of the param id; the slot lives
// in the m_pCurveDataArray sub-range for that type (offset = sum of earlier types' curve
// counts, held in m_CurveProcsTotal[type][0]); m_CurveProcsTotal[type][1] tracks how many
// are already present. On a miss it appends a fresh proc (Q15Output = 0x7FFF).
// ---------------------------------------------------------------------------
stCurveDataProc* NFSMixMap::GetCurveDataPtr(stMixCtlParams* lpParams)
{
    if (m_pCurveDataArray == 0)
        return 0;

    const int liCurve = (lpParams->nINPUTID >> 24) & 0xF;
    int liOffset = 0;
    for (int li = 0; li < liCurve; ++li)
        liOffset += m_CurveProcsTotal[li][0];

    stCurveDataProc* lpProc = &m_pCurveDataArray[liOffset];
    for (int li = 0; li < m_CurveProcsTotal[liCurve][1]; ++li)
    {
        if (lpProc->nINPUTID == lpParams->nINPUTID)
            return lpProc;
        ++lpProc;
    }

    ++m_CurveProcsTotal[liCurve][1];
    lpProc->nINPUTID = lpParams->nINPUTID;
    lpProc->pInputParam = 0;
    lpProc->Q15Output = 0x7FFF;
    return lpProc;
}

// ---------------------------------------------------------------------------
// NFSMixMap::AddScaleIDs @0x82B492F8 -- expand a mix-control's scale-input list into the
// packed scale-ptr array. For each scale entry: if its state matches the control's own
// state, one packed id is written; otherwise one packed id per active copy of that state
// (m_StateRefCount[state]). The produced count is written back into the param blob's
// count byte and added to m_ScaleParamsIDCount. Returns the base of the written range.
// FLAG (PC pointer-width): the packed 32-bit ids are stored through the m_pScalePtrArray
// pointer slots (reinterpret) so the stride matches ConnectMixMap's later object-ptr fill.
// ---------------------------------------------------------------------------
int* NFSMixMap::AddScaleIDs(stMixCtlParams* lpMixCtl, int liInstance)
{
    const int liNumScales = (lpMixCtl->nUScaleCntSwing >> 16) & 0x1F;
    if (liNumScales == 0)
        return 0;

    int* lpScalePtrs = &m_pScalePtrArray[m_ScaleParamsIDCount];
    int* lpScaleIDs = reinterpret_cast<int*>(lpMixCtl + 1);
    int liAdded = 0;
    for (int li = 0; li < liNumScales; ++li)
    {
        const int liScaleID = *lpScaleIDs++;
        const int liState = (liScaleID >> 16) & 0xFF;
        if (liState != ((lpMixCtl->nINPUTID >> 16) & 0xFF))
        {
            for (int liCopy = 0; liCopy < m_StateRefCount[liState]; ++liCopy)
            {
                m_pScalePtrArray[m_ScaleParamsIDCount + liCopy + li] = (liCopy << 11) | liScaleID;
                ++liAdded;
            }
        }
        else
        {
            m_pScalePtrArray[m_ScaleParamsIDCount + li] = (liInstance << 11) | liScaleID;
            ++liAdded;
        }
    }

    // The top byte holds the expanded count from here on.
    lpMixCtl->nUScaleCntSwing = (lpMixCtl->nUScaleCntSwing & 0x00FFFFFF) | (liAdded << 24);
    m_ScaleParamsIDCount += liAdded;
    return lpScalePtrs;
}

// ---------------------------------------------------------------------------
// NFSMixMap::AddScaleIDs @0x82B493F8 -- the event mix control overload.
// Expands an event control's u-scale input list (the packed ids that follow the
// stMixEvtParams header) into the shared packed scale-ptr array: for each entry, one
// packed id if its state matches the control's own state, else one per active copy of
// the referenced state (m_StateRefCount). Bails when the scale-ptr array is already
// full (m_ScaleParamsIDCount == m_ScaleParamsAdded) or the control has no u-scale
// inputs (nUScaleCntSwing low 5 bits == 0). Writes the produced count into the swing
// word's top byte and advances m_ScaleParamsIDCount. Returns the base of the range.
// FLAG (PC pointer-width): the packed 32-bit ids are stored through the m_pScalePtrArray
// pointer slots (reinterpret) so the stride matches ConnectMixMap's later object-ptr fill.
// ---------------------------------------------------------------------------
int* NFSMixMap::AddScaleIDs(stMixEvtParams* lpEvtMixCtl, int liInstance)
{
    if (m_ScaleParamsIDCount == m_ScaleParamsAdded)
        return 0;

    const int liNumScales = (lpEvtMixCtl->nUScaleCntSwing >> 16) & 0x1F;
    if (liNumScales == 0)
        return 0;

    int* lpScalePtrs = &m_pScalePtrArray[m_ScaleParamsIDCount];
    int* lpScaleIDs = reinterpret_cast<int*>(lpEvtMixCtl + 1);
    int liAdded = 0;
    for (int li = 0; li < liNumScales; ++li)
    {
        const int liScaleID = *lpScaleIDs++;
        const int liState = (liScaleID >> 16) & 0xFF;
        if (liState != ((lpEvtMixCtl->nEVTCTLID >> 16) & 0xFF))
        {
            for (int liCopy = 0; liCopy < m_StateRefCount[liState]; ++liCopy)
            {
                m_pScalePtrArray[m_ScaleParamsIDCount + liCopy + li] = (liCopy << 11) | liScaleID;
                ++liAdded;
            }
        }
        else
        {
            m_pScalePtrArray[m_ScaleParamsIDCount + li] = (liInstance << 11) | liScaleID;
            ++liAdded;
        }
    }

    // The top byte holds the expanded count from here on.
    lpEvtMixCtl->nUScaleCntSwing = (lpEvtMixCtl->nUScaleCntSwing & 0x00FFFFFF) | (liAdded << 24);
    m_ScaleParamsIDCount += liAdded;
    return lpScalePtrs;
}

// ---------------------------------------------------------------------------
// NFSMixMap::GetMasterMixChProc @0x82B4A840 -- route a packed master-channel id to its
// per-state proc: state = bits[16..23], copy = bits[11..15], proc = bits[0..7]. The X360
// host-assert ("State out of bounds.") collapses to CGS_ASSERT.
// ---------------------------------------------------------------------------
stMasterMixChProc* NFSMixMap::GetMasterMixChProc(int liSfxID)
{
    const int liState = (liSfxID >> 16) & 0xFF;
    const int liCopy = (liSfxID >> 11) & 0x1F;
    const int liChannel = liSfxID & 0xFF;

    mpMixerInterface->DMixAssert(m_pMMHdr && liState < m_pMMHdr->NumStates, "State out of bounds.");
    if (m_pStateProcs[liState] == 0)
        return 0;
    return m_pStateProcs[liState]->GetMasterMixChProc(liChannel, liCopy);
}

// ---------------------------------------------------------------------------
// NFSMixMap::UpdateSubChannels @0x82B4AC10 -- per-frame: for each active sub-channel, sum
// its input Q15 values into Output, then clamp to the shared param's [lower,upper] swing.
// FLAG (PC pointer-width): the input array holds pointers-to-values on the runtime side
// (double-deref), matching ConnectMixMap's object-ptr fill; modelled with int** casts.
// ---------------------------------------------------------------------------
void NFSMixMap::UpdateSubChannels()
{
    stSubMixChProc* lpProc = m_pSubChProc;
    for (int li = 0; li < m_SubMixChannelsAdded; ++li, ++lpProc)
    {
        stMixChUniqueData* lpUnique = lpProc->pMixChData_U;
        stMixChSharedData* lpShared = lpProc->pMixChData_S;
        if (lpProc->pMixChData_U->pInputs)
        {
            const int liNumInputs = lpShared->NumInputs & 0xFF;
            lpUnique->Output = 0;
            for (int liInput = 0; liInput < liNumInputs; ++liInput)
                lpUnique->Output += *reinterpret_cast<int*>(lpUnique->pInputs[liInput]);

            const int liMin = lpShared->pMapParams->UpperLowerSwing | 0xFFFF0000;
            const int liMax = (lpShared->pMapParams->UpperLowerSwing >> 16) & 0x7FFF;
            if (lpUnique->Output > liMax)
                lpUnique->Output = liMax;
            if (lpUnique->Output < liMin)
                lpUnique->Output = liMin;
        }
    }
}

// ---------------------------------------------------------------------------
// NFSMixMap::AllocateMixerMemory @0x82B48AF8 -- allocate every runtime block of the mixer
// graph (proc arrays + shared/unique record arrays + input/output blocks) from the mixer
// allocator, sized from the counts PreProcessMixMap accumulated, and construct the
// NFSMixMapState object memory. FLAG (PC pointer-width): the X360 sizes each block with
// 32-bit element strides (4/8/12/16/20/32/64/96); the PC reconstruction sizes them with
// sizeof(element) so the typed accessors stay self-consistent on x64. Blocks the runtime
// fills with pointers (state procs, input arrays, scale array) use sizeof(void*).
// ---------------------------------------------------------------------------
void NFSMixMap::AllocateMixerMemory()
{
    if (m_pStateProcs == 0)
    {
        m_pStateProcs = static_cast<NFSMixMapState**>(
            operator new[](sizeof(NFSMixMapState*) * m_pMMHdr->NumStates, "Dyn Mix Proc Array"));
    }
    for (int li = 0; li < m_pMMHdr->NumStates; ++li)
        m_pStateProcs[li] = 0;

    m_pMasterChannelInputs = static_cast<int*>(
        operator new[](sizeof(int) * m_nTotalMasterChannelInputs, "Master Channel Input Array Block"));
    m_pSubChannelInputs = static_cast<int*>(
        operator new[](sizeof(int) * m_nTotalSubChannelInputs, "Sub Channel Input Array Block"));
    m_pMasterChannelOutputArrayBlock = static_cast<int*>(
        operator new[](sizeof(int) * 16 * m_nTotalUniqueMasterChannels, "Master Channel Output Array Block"));
    m_pStateProcMemBlock = static_cast<NFSMixMapState*>(
        operator new[](sizeof(NFSMixMapState) * m_nStateMapCount, "NFSMixMapState Object Memory"));
    for (int li = 0; li < m_nStateMapCount; ++li)
        m_pStateProcMemBlock[li].NFSMixMapState::NFSMixMapState();   // no null test at 0x82B48C54

    m_pScalePtrArray = static_cast<int*>(
        operator new[](sizeof(int) * m_ScaleParamsAdded, "Scale Input Ptr Array Block"));
    m_pCurveDataArray = static_cast<stCurveDataProc*>(
        operator new[](sizeof(stCurveDataProc) * m_CurveProcsAdded, "Curve Proc Data Array"));
    m_pMixCtlData_S = static_cast<stMixCtlSharedData*>(
        operator new[](sizeof(stMixCtlSharedData) * m_SharedMixCtlCount, "NFSMixCtl Shared Data Array"));
    m_pMixCtlData_U = static_cast<stMixCtlUniqueData*>(
        operator new[](sizeof(stMixCtlUniqueData) * m_MixCtlsAdded, "NFSMixCtl Unique Data Array"));
    m_pMixCtlProc = static_cast<stMixCtlProc*>(
        operator new[](sizeof(stMixCtlProc) * m_MixCtlsAdded, "NFSMixCtl Process Data Array"));
    m_pSubChData_S = static_cast<stMixChSharedData*>(
        operator new[](sizeof(stMixChSharedData) * m_SharedSubMixCount, "SubMix Shared Data Block"));
    m_pSubChData_U = static_cast<stMixChUniqueData*>(
        operator new[](sizeof(stMixChUniqueData) * m_SubMixChannelsAdded, "SubMix Unique Data Block"));
    m_pSubChProc = static_cast<stSubMixChProc*>(
        operator new[](sizeof(stSubMixChProc) * m_SubMixChannelsAdded, "SubMix Proc Data Block"));
    m_pMasterChData_S = static_cast<stMasterMixChSharedData*>(
        operator new[](sizeof(stMasterMixChSharedData) * m_SharedMasterMixCount, "MasterMix Shared Data Block"));
    m_pMasterChData_U = static_cast<stMasterMixChUniqueData*>(
        operator new[](sizeof(stMasterMixChUniqueData) * m_MasterChannelsAdded, "MasterMix Unique Data Block"));
    m_pMasterChProc = static_cast<stMasterMixChProc*>(
        operator new[](sizeof(stMasterMixChProc) * m_MasterChannelsAdded, "MasterMix Proc Data Block"));
    m_p3DMixCtlData_S = static_cast<st3DMixCtlSharedData*>(
        operator new[](sizeof(st3DMixCtlSharedData) * m_Shared3DMixCtlCount, "3DMixCtl Shared Data Block"));
    m_p3DMixCtlData_U = static_cast<st3DMixCtlUniqueData*>(
        operator new[](sizeof(st3DMixCtlUniqueData) * m_3DMixCtlsAdded, "3DMixCtl Unique Data Block"));
    m_p3DMixCtlProc = static_cast<st3DMixCtlProc*>(
        operator new[](sizeof(st3DMixCtlProc) * m_3DMixCtlsAdded, "3DMixCtl Proc Data Block"));
    m_pEvtMixCtlData_S = static_cast<stEvtMixCtlSharedData*>(
        operator new[](sizeof(stEvtMixCtlSharedData) * m_SharedEvtMixCtlCount, "EvtMixCtl Shared Data Block"));
    m_pEvtMixCtlData_U = static_cast<stEvtMixCtlUniqueData*>(
        operator new[](sizeof(stEvtMixCtlUniqueData) * m_EventCtlsAdded, "EvtMixCtl Unique Data Block"));
    m_pEvtMixCtlProc = static_cast<stEvtMixCtlProc*>(
        operator new[](sizeof(stEvtMixCtlProc) * m_EventCtlsAdded, "EvtMixCtl Proc Data Block"));
}

// ARTIST expands both of these wherever it needs them and keeps no copy: the names are ours.
// Clamp without a branch (seven times in 0x82B4ACD8).
static inline int ClampInt(int liValue, int liMin, int liMax)
{
    int liMask = (liValue - liMin) >> 31;
    liValue = (liValue & ~liMask) | (liMin & liMask);
    liMask = (liValue - liMax) >> 31;
    return (liValue & liMask) | (liMax & ~liMask);
}

// Two 16-bit outputs share a word, the odd slot in the high half: puts one in and keeps the other (0x82B4B04C, 0x82B4B0E4).
static inline int PackOutput(int liWord, int liSlot, int liValue)
{
    const int liEven = ((-liSlot << 31) - 1) >> 31;
    const int liKeep = (~liEven & 0xFFFF) | (liEven & 0xFFFF0000);
    const int liOdd = (liSlot << 31) >> 31;
    liValue &= 0xFFFF;
    return ((liValue << 16) & liOdd) | (liWord & liKeep) | (liValue & ~liOdd);
}

// The muted value of each preset type, 0x821483D0.
static const int KAI_MUTED[5] = { -10000, 0, 25000, -10000, -10000 };

void NFSMixMap::UpdateMasterChannels()
{
    stMasterMixChProc* lpProc = m_pMasterChProc;
    for (int liChannel = 0; liChannel < m_MasterChannelsAdded; ++liChannel, ++lpProc)
    {
        stMasterMixChUniqueData* lpUnique = lpProc->pMixChData_U;
        stMasterMixChSharedData* lpShared = lpProc->pMixChData_S;
        int* lpOutputs = lpUnique->pOutputs;

        if (lpOutputs[15] & 1)
        {
            int liVolume = (lpShared->pMapParams->MixData >> 16) & 0xFFFF;
            // The high half of MixData is a signed 16-bit dB.
            liVolume |= static_cast<int>((liVolume << 16) & 0x80000000) >> 15;
            int** lppInputs = reinterpret_cast<int**>(lpUnique->pInputs);
            const int liNumInputs = lpShared->NumInputs;
            if (lppInputs)
            {
                for (int liInput = 0; liInput < (liNumInputs & 0xFF); ++liInput)
                {
                    const int liIn = **lppInputs;
                    if (liIn == -10000)
                    {
                        liVolume = -10000;
                        break;
                    }
                    ++lppInputs;
                    liVolume += liIn;
                }
            }

            int* lpPreset = lpShared->pPRESETS;
            const int liNumPresets = *lpPreset & 0x1F;
            const int liType = (*lpPreset >> 24) & 0xF;
            ++lpPreset;
            for (int liPreset = 0; liPreset < liNumPresets; ++liPreset, ++lpPreset)
            {
                const int liDescriptor = *lpPreset;
                const int li3DIndex = (liDescriptor >> 21) & 0x1F;
                const s16 liOffset = static_cast<s16>(liDescriptor);
                const int liNum3D = (liNumInputs >> 16) & 0x1F;
                int liOutput;
                if (liNum3D > 0 && li3DIndex < liNum3D)
                {
                    st3DMixCtlProc* lp3D = lpUnique->p3DData[li3DIndex];
                    if (liDescriptor & 0x80000000)
                    {
                        liOutput = lp3D->p3DMixCtlData_U->azimuth & 0xFFFF;
                    }
                    else
                    {
                        switch (liType)
                        {
                        case Nicotine::DMixIO::DMX_VOL:
                        case Nicotine::DMixIO::DMX_DEPTH:
                            liOutput = NFSMixShape::GetQ15FromHundredthsdB(
                                ClampInt(lp3D->p3DMixCtlData_U->dBRolloff + liOffset + liVolume, -10000, 0));
                            break;
                        case Nicotine::DMixIO::DMX_PITCH:
                            liOutput = ClampInt(lp3D->p3DMixCtlData_U->DopplerCents + liOffset + liVolume, -4800, 2400);
                            break;
                        case Nicotine::DMixIO::DMX_FREQ:
                            liOutput = ClampInt(liOffset + liVolume, -10000, 0);
                            break;
                        default:
                            liOutput = liVolume;
                            break;
                        }
                    }
                }
                else
                {
                    liOutput = liOffset + liVolume;
                    switch (liType)
                    {
                    case Nicotine::DMixIO::DMX_VOL:
                    case Nicotine::DMixIO::DMX_DEPTH:
                        liOutput = NFSMixShape::GetQ15FromHundredthsdB(ClampInt(liOutput, -10000, 0));
                        break;
                    case Nicotine::DMixIO::DMX_PITCH:
                        liOutput = ClampInt(liOutput, -4800, 2400);
                        break;
                    case Nicotine::DMixIO::DMX_FREQ:
                        liOutput = static_cast<int>(NFSMixShape::GetPitchMultFromCents(ClampInt(liOutput, -10000, 0)) * 25000.0f /* 0x820B3D08 */);
                        break;
                    default:
                        liOutput = ClampInt(liOutput, 0, 25000);
                        break;
                    }
                }
                const int liSlot = (liDescriptor >> 26) & 0x1F;
                int* lpOutput = &lpOutputs[liSlot >> 1];
                *lpOutput = PackOutput(*lpOutput, liSlot, liOutput);
            }
            lpUnique->Output = liVolume;
        }
        else
        {
            lpUnique->Output = -10000;
            const int liDescriptor = lpShared->pPRESETS[1];
            const int liType = ClampInt((lpShared->pPRESETS[0] >> 24) & 0xF, 0, Nicotine::DMixIO::DMX_COUNT - 1);
            const int liSlot = (liDescriptor >> 26) & 0x1F;
            lpOutputs[liSlot >> 1] = PackOutput(lpOutputs[liSlot >> 1], liSlot, KAI_MUTED[liType]);
        }
    }
}

void NFSMixMap::AllocateInputArrays()
{
    int liNumCurveInputs = 0;
    stCurveDataProc* lpCurve = m_pCurveDataArray;
    for (int li = 0; li < m_CurveProcsAdded; ++li)
    {
        bool lbUnique = true;
        const int liID = DMIX_BLOCK_ID(lpCurve->nINPUTID);
        const u32 luType = liID & 0xE0000000;
        if ((luType == 0x60000000) | (luType == 0x40000000) | (luType == 0x80000000))
        {
            stCurveDataProc* lpOther = m_pCurveDataArray;
            for (int liOther = 0; liOther < li; ++liOther, ++lpOther)
            {
                if (static_cast<int>(DMIX_BLOCK_ID(lpOther->nINPUTID)) == liID)
                    lbUnique = false;
            }
        }
        else
        {
            lbUnique = false;
        }
        ++lpCurve;
        if (lbUnique)
            ++liNumCurveInputs;
    }

    int liNumScaleInputs = 0;
    for (int li = 0; li < m_ScaleParamsAdded; ++li)
    {
        bool lbUnique = true;
        const int liID = DMIX_BLOCK_ID(m_pScalePtrArray[li]);
        const u32 luType = liID & 0xE0000000;
        if (luType == 0x40000000 || luType == 0x60000000 || luType == 0x80000000)
        {
            for (int liOther = 0; liOther < li; ++liOther)
            {
                if (liID == static_cast<int>(DMIX_BLOCK_ID(m_pScalePtrArray[liOther])))
                    lbUnique = false;
            }
        }
        else
        {
            lbUnique = false;
        }
        if (lbUnique)
            ++liNumScaleInputs;
    }

    int liNum3DInputs = 0;
    for (int li = 0; li < m_3DMixCtlsAdded; ++li)
    {
        bool lbUnique = true;
        const int liID = DMIX_BLOCK_ID(m_p3DMixCtlProc[li].p3DMixCtlData_U->nINPUTID);
        for (int liOther = 0; liOther < li; ++liOther)
        {
            if (liID == static_cast<int>(DMIX_BLOCK_ID(m_p3DMixCtlProc[liOther].p3DMixCtlData_U->nINPUTID)))
                lbUnique = false;
        }
        if (lbUnique)
        {
            for (int liOther = 0; liOther < m_ScaleParamsAdded; ++liOther)
            {
                if (static_cast<int>(DMIX_BLOCK_ID(m_pScalePtrArray[liOther])) == liID)
                    lbUnique = false;
            }
        }
        if (lbUnique)
            ++liNum3DInputs;
    }

    int liNumEventInputs = 0;
    for (int liState = 0; liState < m_pMMHdr->NumStates; ++liState)
    {
        if (m_pStateProcs[liState])
        {
            const int liNumEvents = m_pStateProcs[liState]->m_EvtMixCtlsAdded;
            for (int li = 0; li < liNumEvents; ++li)
            {
                const int liID = DMIX_BLOCK_ID(
                    m_pStateProcs[liState]->GetEvtMixCtlProc(li, 0)->pData_S->pMapParms->nTriggerID);
                bool lbUnique = true;
                for (int liOther = 0; liOther < li; ++liOther)
                {
                    if (static_cast<int>(DMIX_BLOCK_ID(
                            m_pStateProcs[liState]->GetEvtMixCtlProc(liOther, 0)->pData_S->pMapParms->nTriggerID)) == liID)
                        lbUnique = false;
                }
                if (lbUnique)
                {
                    for (int liOther = 0; liOther < m_ScaleParamsAdded; ++liOther)
                    {
                        if (static_cast<int>(DMIX_BLOCK_ID(m_pScalePtrArray[liOther])) == liID)
                            lbUnique = false;
                    }
                    if (lbUnique)
                    {
                        st3DMixCtlProc* lp3D = m_p3DMixCtlProc;
                        for (int liOther = 0; liOther < m_3DMixCtlsAdded; ++liOther, ++lp3D)
                        {
                            if (lp3D->p3DMixCtlData_U->nINPUTID == liID)
                                lbUnique = false;
                        }
                    }
                }
                if (lbUnique)
                    liNumEventInputs += m_pStateProcs[liState]->GetStateRefCount();
            }
        }
    }

    m_pDynMixInputBlocks = static_cast<int*>(operator new[](
        sizeof(int) * 16 * (liNumEventInputs + liNum3DInputs + liNumScaleInputs + liNumCurveInputs),
        "DMIX SFXOBJ, SFXCTL Input Block"));
}

void NFSMixMap::AllocateDMixIOArrays()
{
    int liNumObj = 0;
    int liNumCtl = 0;
    int liNum3D = 0;

    stMasterMixChProc* lpMasterProc = m_pMasterChProc;
    for (int li = 0; li < m_MasterChannelsAdded; ++li, ++lpMasterProc)
    {
        bool lbUnique = true;
        const int liOutputID = lpMasterProc->pMixChData_U->outputID;
        const int liID = DMIX_BLOCK_ID(liOutputID);
        const u32 luType = liID & 0xE0000000;
        stMasterMixChProc* lpOther = m_pMasterChProc;
        for (int liOther = 0; liOther < li; ++liOther, ++lpOther)
        {
            const int liOtherID = DMIX_BLOCK_ID(lpOther->pMixChData_U->outputID);
            if (liOtherID == liID)
            {
                lbUnique = false;
                break;
            }
        }
        if (lbUnique)
        {
            if (dmxdbgprintctl & 0x100)
                mpMixerInterface->DMixPrintf("Unique Master: %d, ID: 0x%x \n", liNumObj, liOutputID);
            switch (luType)
            {
            case 0x40000000:
                ++liNumObj;
                break;
            case 0x60000000:
                ++liNumCtl;
                break;
            case 0x80000000:
                ++liNum3D;
                break;
            }
        }
    }

    stCurveDataProc* lpCurveProc = m_pCurveDataArray;
    for (int li = 0; li < m_CurveProcsAdded; ++li, ++lpCurveProc)
    {
        bool lbUnique = true;
        const int liInputID = lpCurveProc->nINPUTID;
        const int liID = DMIX_BLOCK_ID(liInputID);
        const u32 luType = liID & 0xE0000000;
        if (luType == 0x40000000 || luType == 0x60000000 || luType == 0x80000000)
        {
            stCurveDataProc* lpOther = m_pCurveDataArray;
            for (int liOther = 0; liOther < li; ++liOther, ++lpOther)
            {
                const int liOtherID = DMIX_BLOCK_ID(lpOther->nINPUTID);
                if (liOtherID == liID)
                {
                    lbUnique = false;
                    break;
                }
            }
            if (lbUnique)
            {
                stMasterMixChProc* lpOther = m_pMasterChProc;
                for (int liOther = 0; liOther < m_MasterChannelsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->pMixChData_U->outputID);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                switch (luType)
                {
                case 0x40000000:
                    ++liNumObj;
                    break;
                case 0x60000000:
                    ++liNumCtl;
                    break;
                case 0x80000000:
                    ++liNum3D;
                    break;
                }
                int liIndex = liNumObj - 1;
                if (luType == 0x60000000)
                    liIndex = liNumCtl - 1;
                if (dmxdbgprintctl & 0x100)
                    mpMixerInterface->DMixPrintf("Unique CurveProc: %d, ID: 0x%x \n", liIndex, liInputID);
            }
        }
    }

    for (int li = 0; li < m_ScaleParamsAdded; ++li)
    {
        bool lbUnique = true;
        const int liID = DMIX_BLOCK_ID(m_pScalePtrArray[li]);
        const u32 luType = liID & 0xE0000000;
        if (luType == 0x40000000 || luType == 0x60000000 || luType == 0x80000000)
        {
            for (int liOther = 0; liOther < li; ++liOther)
            {
                const int liOtherID = DMIX_BLOCK_ID(m_pScalePtrArray[liOther]);
                if (liID == liOtherID)
                {
                    lbUnique = false;
                    break;
                }
            }
            if (lbUnique)
            {
                stMasterMixChProc* lpOther = m_pMasterChProc;
                for (int liOther = 0; liOther < m_MasterChannelsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->pMixChData_U->outputID);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
                if (lbUnique)
                {
                    stCurveDataProc* lpOther = m_pCurveDataArray;
                    for (int liOther = 0; liOther < m_CurveProcsAdded; ++liOther, ++lpOther)
                    {
                        const int liOtherID = DMIX_BLOCK_ID(lpOther->nINPUTID);
                        if (liOtherID == liID)
                        {
                            lbUnique = false;
                            break;
                        }
                    }
                }
            }
        }
        if (lbUnique)
        {
            switch (luType)
            {
            case 0x40000000:
                ++liNumObj;
                break;
            case 0x60000000:
                ++liNumCtl;
                break;
            case 0x80000000:
                ++liNum3D;
                break;
            default:
                continue;
            }
            const char* lpcType = "SFXOBJ";
            int liIndex = liNumObj - 1;
            if (luType == 0x60000000)
            {
                liIndex = liNumCtl - 1;
                lpcType = "SFXCTL";
            }
            else if (luType == 0x80000000)
            {
                liIndex = liNum3D - 1;
                lpcType = "SFXCTL";
            }
            if (dmxdbgprintctl & 0x100)
                mpMixerInterface->DMixPrintf("Unique Scale ID : %d, ID: 0x%x type: %s\n", liIndex, liID, lpcType);
        }
    }

    for (int li = 0; li < m_3DMixCtlsAdded; ++li)
    {
        bool lbUnique = true;
        st3DMixCtlProc* lpProc = &m_p3DMixCtlProc[li];
        const int liInputID = lpProc->p3DMixCtlData_U->nINPUTID;
        const int liID = DMIX_BLOCK_ID(liInputID);
        st3DMixCtlProc* lpOther = m_p3DMixCtlProc;
        for (int liOther = 0; liOther < li; ++liOther, ++lpOther)
        {
            const int liOtherID = DMIX_BLOCK_ID(lpOther->p3DMixCtlData_U->nINPUTID);
            if (liID == liOtherID)
            {
                lbUnique = false;
                break;
            }
        }
        if (lbUnique)
        {
            stMasterMixChProc* lpOther = m_pMasterChProc;
            for (int liOther = 0; liOther < m_MasterChannelsAdded; ++liOther, ++lpOther)
            {
                const int liOtherID = DMIX_BLOCK_ID(lpOther->pMixChData_U->outputID);
                if (liOtherID == liID)
                {
                    lbUnique = false;
                    break;
                }
            }
            if (lbUnique)
            {
                stCurveDataProc* lpOther = m_pCurveDataArray;
                for (int liOther = 0; liOther < m_CurveProcsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->nINPUTID);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                for (int liOther = 0; liOther < m_ScaleParamsAdded; ++liOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(m_pScalePtrArray[liOther]);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
        }
        if (lbUnique)
        {
            if (dmxdbgprintctl & 0x100)
                mpMixerInterface->DMixPrintf("Unique 3D ID : %d, ID: 0x%x \n", liNum3D, liInputID);
            ++liNum3D;
        }
    }

    stEvtMixCtlProc* lpEvtProc = m_pEvtMixCtlProc;
    for (int li = 0; li < m_EventCtlsAdded; ++li, ++lpEvtProc)
    {
        bool lbUnique = true;
        const int liTriggerID = reinterpret_cast<int>(lpEvtProc->pData_U->pTriggerPtr);
        const int liID = DMIX_BLOCK_ID(liTriggerID);
        const u32 luType = liID & 0xE0000000;
        if (luType == 0x40000000 || luType == 0x60000000 || luType == 0x80000000)
        {
            for (int liOther = 0; liOther < li; ++liOther)
            {
                const int liOtherID = DMIX_BLOCK_ID(reinterpret_cast<int>(m_pEvtMixCtlProc[liOther].pData_U->pTriggerPtr));
                if (liOtherID == liID)
                {
                    lbUnique = false;
                    break;
                }
            }
            if (lbUnique)
            {
                stMasterMixChProc* lpOther = m_pMasterChProc;
                for (int liOther = 0; liOther < m_MasterChannelsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->pMixChData_U->outputID);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                stCurveDataProc* lpOther = m_pCurveDataArray;
                for (int liOther = 0; liOther < m_CurveProcsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->nINPUTID);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                for (int liOther = 0; liOther < m_ScaleParamsAdded; ++liOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(m_pScalePtrArray[liOther]);
                    if (liOtherID == liID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                st3DMixCtlProc* lpOther = m_p3DMixCtlProc;
                for (int liOther = 0; liOther < m_3DMixCtlsAdded; ++liOther, ++lpOther)
                {
                    const int liOtherID = DMIX_BLOCK_ID(lpOther->p3DMixCtlData_U->nINPUTID);
                    if (liID == liOtherID)
                    {
                        lbUnique = false;
                        break;
                    }
                }
            }
            if (lbUnique)
            {
                switch (luType)
                {
                case 0x40000000:
                    ++liNumObj;
                    break;
                case 0x60000000:
                    ++liNumCtl;
                    break;
                case 0x80000000:
                    ++liNum3D;
                    break;
                }
                int liIndex = liNumObj - 1;
                if (luType == 0x60000000)
                    liIndex = liNumCtl - 1;
                else if (luType == 0x80000000)
                    liIndex = liNum3D - 1;
                if (dmxdbgprintctl & 0x100)
                    mpMixerInterface->DMixPrintf("Unique Event ID : %d, ID: 0x%x \n", liIndex, liTriggerID);
            }
        }
    }

    m_nTotalDMix3DIO = liNum3D;
    m_nTotalDMixIO = liNum3D + liNumCtl + liNumObj;
    if (dmxdbgprintctl & 0x100)
        mpMixerInterface->DMixPrintf("m_nTotalDMixIO : %d \n", m_nTotalDMixIO);

    m_pDMixIOObj = static_cast<Nicotine::DMixIO**>(
        operator new[](sizeof(Nicotine::DMixIO*) * m_nTotalDMixIO, "DMixIO Ptr Array"));
    m_pDMixIOMemBlock = static_cast<Nicotine::DMixIO*>(
        operator new[](sizeof(Nicotine::DMixIO) * m_nTotalDMixIO, "DMixIO Object Memory"));
    for (int li = 0; li < m_nTotalDMixIO; ++li)
    {
        Nicotine::DMixIO* lpMemory = &m_pDMixIOMemBlock[li];
        m_pDMixIOObj[li] = ::new (lpMemory) Nicotine::DMixIO();
        m_pDMixIOObj[li]->SetDMixID(-1);
    }
}

bool NFSMixMap::SETSFXID(int liID, int* lpObj)
{
    bool lbFound = false;
    const u32 luID = DMIX_BLOCK_ID(liID);
    int li;
    for (li = 0; li < m_nAssignedDMixIOBlocks; ++li)
    {
        if (m_pDMixIOObj[li]->GetDMixID() == luID)
        {
            lbFound = true;
            break;
        }
    }

    if (!lbFound)
    {
        ++m_nAssignedDMixIOBlocks;
        m_pDMixIOObj[li]->m_pDMixOutputBlock = lpObj;
        m_pDMixIOObj[li]->SetDMixID(luID);
        mpMixerInterface->ConnectDMixIO(m_pDMixIOObj[li]);
        return true;
    }

    if (m_pDMixIOObj[li]->GetDMixOutputPtr() == 0)
        m_pDMixIOObj[li]->m_pDMixOutputBlock = lpObj;
    return true;
}

int* NFSMixMap::GetObjectPtr(int liSfxID, bool lbUsedB, bool lbHackInit)
{
    int* lpObject = &DUMMYINPUT;

    // Each case takes the packed ID apart into channel, state and copy, in this order (registers r29 / r30 and 0x82B4A6A8).
    switch (static_cast<int>(liSfxID & 0xE0000000))
    {
    case 0x00000000:
    {
        const int liChannel = liSfxID & 0xFF;
        const int liState = (liSfxID >> 16) & 0xFF;
        const int liCopy = (liSfxID >> 11) & 0x1F;
        stMixCtlProc* lpProc = m_pStateProcs[liState]->GetMixCtlProc(liChannel, liCopy);
        if (!lbUsedB)
            lpObject = &lpProc->pudata->pstCurveData->Q15Output;
        else
            lpObject = &lpProc->pudata->CmpdBOut;
        break;
    }

    case 0x20000000:
    {
        const int liChannel = liSfxID & 0xFF;
        const int liState = (liSfxID >> 16) & 0xFF;
        const int liCopy = (liSfxID >> 11) & 0x1F;
        if (!(liSfxID & 0x10000000))
            lpObject = &m_pStateProcs[liState]->GetMasterMixChProc(liChannel, liCopy)->pMixChData_U->Output;
        else
            lpObject = &m_pStateProcs[liState]->GetSubMixChProc(liChannel, liCopy)->pMixChData_U->Output;
        break;
    }

    case 0x40000000:
    case 0x60000000:
    {
        bool lbFound = false;
        const u32 luID = DMIX_BLOCK_ID(liSfxID);
        int li;
        for (li = 0; li < m_nAssignedDMixIOBlocks; ++li)
        {
            if (m_pDMixIOObj[li]->GetDMixID() == luID)
            {
                lbFound = true;
                break;
            }
        }

        if (!lbFound)
        {
            ++m_nAssignedDMixIOBlocks;
            m_pDMixIOObj[li]->m_pDMixInputBlock = GetNextInputBlock(true);
            m_pDMixIOObj[li]->SetDMixID(luID);
            mpMixerInterface->ConnectDMixIO(m_pDMixIOObj[li]);
        }
        if (m_pDMixIOObj[li]->GetDMixInputPtr() == 0)
            m_pDMixIOObj[li]->m_pDMixInputBlock = GetNextInputBlock(true);
        lpObject = &m_pDMixIOObj[li]->m_pDMixInputBlock[liSfxID & 0xF];
        break;
    }

    case static_cast<int>(0x80000000):
    {
        const int liChannel = liSfxID & 0xFF;
        const int liState = (liSfxID >> 16) & 0xFF;
        const int liCopy = (liSfxID >> 11) & 0x1F;
        if (lbHackInit)
        {
            lpObject = reinterpret_cast<int*>(m_pStateProcs[liState]->Get3DMixCtlProc(liChannel, liCopy));
        }
        else
        {
            st3DMixCtlProc* lpProc = m_pStateProcs[liState]->Get3DMixCtlProc(liChannel, liCopy);
            if (lbUsedB)
                lpObject = &lpProc->p3DMixCtlData_U->dBRolloff;
            else
                lpObject = &lpProc->p3DMixCtlData_U->q15Rolloff;
        }
        break;
    }

    case static_cast<int>(0xA0000000):
    {
        const int liChannel = liSfxID & 0xFF;
        const int liState = (liSfxID >> 16) & 0xFF;
        const int liCopy = (liSfxID >> 11) & 0x1F;
        stEvtMixCtlProc* lpProc = m_pStateProcs[liState]->GetEvtMixCtlProc(liChannel, liCopy);
        if (lbUsedB)
            lpObject = &lpProc->pData_U->output;
        else
            lpObject = &lpProc->pData_U->qoutput;
        break;
    }
    }

    return lpObject;
}

void NFSMixMap::ConnectMixMap()
{
    int li;
    stMasterMixChProc* lpMaster = m_pMasterChProc;
    for (li = 0; li < m_MasterChannelsAdded; ++li, ++lpMaster)
    {
        stMasterMixChUniqueData* lpUnique = lpMaster->pMixChData_U;
        const bool lbConnected = SETSFXID(lpUnique->outputID, lpUnique->pOutputs);
        int* lpOutputs = lpUnique->pOutputs;
        for (int liOutput = 0; liOutput < 15; ++liOutput)
            lpOutputs[liOutput] = 0;
        lpOutputs[15] = lbConnected != 0;
    }

    stCurveDataProc* lpCurve = m_pCurveDataArray;
    for (li = 0; li < m_CurveProcsAdded; ++li, ++lpCurve)
    {
        lpCurve->pInputParam = GetObjectPtr(lpCurve->nINPUTID, false, false);
        if (lpCurve->pInputParam == 0)
            lpCurve->pInputParam = &DUMMYINPUT;
    }

    for (li = 0; li < m_ScaleParamsAdded; ++li)
        m_pScalePtrArray[li] = reinterpret_cast<int>(GetObjectPtr(m_pScalePtrArray[li], false, false));

    st3DMixCtlProc* lp3D = m_p3DMixCtlProc;
    for (int li = 0; li < m_3DMixCtlsAdded; ++li, ++lp3D)
        lp3D->p3DMixCtlData_U->pInputs = GetObjectPtr(reinterpret_cast<int>(lp3D->p3DMixCtlData_U->pInputs), false, false);

    stEvtMixCtlProc* lpEvent = m_pEvtMixCtlProc;
    for (int li = 0; li < m_EventCtlsAdded; ++li, ++lpEvent)
        lpEvent->pData_U->pTriggerPtr = GetObjectPtr(reinterpret_cast<int>(lpEvent->pData_U->pTriggerPtr), false, false);

    for (int li = 0; li < m_nTotalSubChannelInputs; ++li)
    {
        int* lpInput = &m_pSubChannelInputs[li];
        *lpInput = reinterpret_cast<int>(GetObjectPtr(*lpInput, true, false));
    }

    for (int li = 0; li < m_nTotalMasterChannelInputs; ++li)
    {
        int* lpInput = &m_pMasterChannelInputs[li];
        *lpInput = reinterpret_cast<int>(GetObjectPtr(*lpInput, true, true));
    }
}

void NFSMixMap::SetupStateProcArrays()
{
    for (int liState = 0; liState < m_pMMHdr->NumStates; ++liState)
    {
        if (m_pStateProcs[liState])
        {
            for (int liCopy = 0; liCopy < m_pStateProcs[liState]->m_ThisStateRefCnt; ++liCopy)
            {
                m_pStateProcs[liState]->GetMixMapProc(liCopy)->InitializeSubChannels();
                m_pStateProcs[liState]->GetMixMapProc(liCopy)->InitializeMasterChannels();
            }
        }
    }
}

void NFSMixMap::InitMainMapStates()
{
    SetupStateProcArrays();
    AllocateDMixIOArrays();
    ConnectMixMap();
}

// NFSMixMap::CreateMainMapState @0x82B49680 (targeted export 2026-08-07) -- build /
// extend the per-state NFSMixMapState and wire its serialized state header, then run
// the builder passes on the state copy for this object index:
void NFSMixMap::CreateMainMapState(int liState, int liNumStates, int liObjNum)
{
    if (m_pStateProcs[liState] == 0)
    {
        m_pStateProcs[liState] = GetNextMapState(true);
        m_pStateProcs[liState]->Initialize(this, liState, liNumStates, liObjNum);
    }
    m_pStateProcs[liState]->AddMixState(liObjNum, m_pStateProcs[liState]);

    // The state's header sits in the map at the offset the state table gives.
    stMixMapStateHdr* lpStateHdr = reinterpret_cast<stMixMapStateHdr*>(
        reinterpret_cast<int*>(reinterpret_cast<char*>(m_pMMHdr) + m_pMMHdr->StateTableOffset)[liState]
        + reinterpret_cast<char*>(m_pMMHdr));
    NFSMixMapState* lpState = m_pStateProcs[liState]->GetMixMapProc(liObjNum);
    lpState->m_pMMStateHdr = lpStateHdr;
    lpState->CreateMixCtls();
    lpState->Create3DMixCtls();
    lpState->CreateEvtMixCtls();
}

void NFSMixMap::AssignMixCtlDataPtrs(stMixCtlProc* lpMixCtl, stMixCtlParams* lpParams,
                                     int liStateIndex, int liCtlCount)
{
    if (liStateIndex == 0)
    {
        lpMixCtl->psdata = &m_pMixCtlData_S[m_AssignedMixCtlsShared];
        ++m_AssignedMixCtlsShared;
    }
    else
    {
        const int liObjID = ((lpParams->nINPUTID >> 16) & 0xE000) | (m_MapType << 8)
                          | (lpParams->nINPUTID & 0x0FFF0000) | liCtlCount;
        for (int li = 0; li < m_AssignedMixCtlsShared; ++li)
        {
            if (m_pMixCtlData_S[li].MIXCTLOBJID == liObjID)
                lpMixCtl->psdata = &m_pMixCtlData_S[li];
        }
    }
    lpMixCtl->pudata = &m_pMixCtlData_U[m_AssignedMixCtlsUnique];
    ++m_AssignedMixCtlsUnique;
}
st3DMixCtlUniqueData* NFSMixMap::GetNext3DMixCtlUnique(bool lbAdvance)
{
    st3DMixCtlUniqueData* lp = &m_p3DMixCtlData_U[m_nAssigned3DMixCtlUnique];
    if (lbAdvance) ++m_nAssigned3DMixCtlUnique;
    return lp;
}
