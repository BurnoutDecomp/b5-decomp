#include "SDKs/EATech/include/NFSMix/NFSLiveLink.hpp"
#include "SDKs/EATech/include/Nicotine/SnapshotMixer.hpp"
#include "SDKs/EATech/include/Nicotine/IDynamicMixer.hpp"
#include "SDKs/EATech/include/NFSMix/MixerAllocator.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixMaster.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixMap.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixMapState.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixRecords.hpp"
#include "SDKs/EATech/include/NFSMix/NFSMixShape.hpp"
#include "SDKs/EA/GameTalk/GameTalk.h"
#include "rw/core/stdc/stdc.h"
#include <new>

NFSLiveLink* g_pNFSLiveLink = 0; // off_8325000C
extern NFSMixMaster* g_pNFSMixMaster;
static float g_fMonitorTime = 0.0f; // flt_83250010
namespace Nicotine { extern SnapshotMixer* g_pSnapshotMixer; }

// Called by ~IDynamicMixer at 0x82B44E54; the empty body is folded at 0x8284CB38.
NFSLiveLink::~NFSLiveLink()
{
}

NFSLiveLink::NFSLiveLink(Nicotine::IDynamicMixer* apMixer)
    : mpMixer(apMixer), mpRefreshedMap(0), mpRefreshedSnapshots(0)
{
    g_pNFSLiveLink = this;
    rw::core::stdc::MemFill8(mInput, 0, sizeof(mInput));
    rw::core::stdc::MemFill8(mMonitorOutput, 0, sizeof(mMonitorOutput));
    miSnapshotChannel = 0;
    mpSnapshotWrite = 0;
    miMonitorChannel = 0;
    mbMonitorEnabled = false;
    mbSnapshotMonitoring = false;
    mfSnapshotTime = 0.0f;
    mpMonitorWrite = 0;
    mfLastPingTime = 0.0f;
    rw::core::stdc::MemFill8(mMonitorChannels, 0, sizeof(mMonitorChannels));
    EA::GameTalk::GameTalkManager::RegisterMessageHandler(
        EA::GameTalk::GameTalkManager::GetInstance(), DynMixReceiveGameTalkMessage,
        "Nicotine.Runtime");
}

void NFSLiveLink::SetupChannelMonitoring()
{
    const int* lpInput = mInput;
    mfTime = 0.0f;
    if (*lpInput > 0)
    {
        mbMonitorEnabled = true;
        ++lpInput;
        miMonitorChannel = *lpInput++;
        miMonitorState = *lpInput++;
        rw::core::stdc::MemCopy(mMonitorChannels, lpInput, sizeof(mMonitorChannels));
        mpMonitorWrite = mMonitorOutput;
        rw::core::stdc::MemFill8(mMonitorOutput, 0, sizeof(mMonitorOutput));
        mbFirstMonitorRecord = true;
        miMonitorRecordSize = 0;
    }
    else
    {
        mbMonitorEnabled = false;
    }
}

void NFSLiveLink::ReadSnapshots()
{
    Nicotine::SnapshotMixer* lpSnapshots = Nicotine::g_pSnapshotMixer;
    bool lbMore = true;
    unsigned int luCount = 0;
    lpSnapshots->SetSnapshotOverride(lbMore);
    lpSnapshots->TurnOffAllSnapshots();
    for (unsigned int luIndex = 0; lbMore; ++luIndex)
    {
        if (luIndex >= 512)
            break;
        const int liSnapshot = mInput[luIndex];
        if (liSnapshot == 0xffff)
            lbMore = false;
        else
        {
            ++luCount;
            lpSnapshots->TurnOnSnapshot(liSnapshot);
        }
    }
    if (luCount == 0)
        lpSnapshots->SetSnapshotOverride(false);
}

void NFSLiveLink::ReadSnapshotData()
{
    const int liSnapshot = mInput[0];
    bool lbMore = true;
    Nicotine::SnapshotMixer* lpSnapshots = Nicotine::g_pSnapshotMixer;
    for (unsigned int luIndex = 1; lbMore; luIndex += 3)
    {
        if (luIndex >= 512)
            break;
        const int* lpEntry = mInput + luIndex;
        if (*lpEntry == 0xffff)
            lbMore = false;
        else
            lpSnapshots->UpdateSnapshotChannelData(liSnapshot, lpEntry, lpEntry[2]);
    }
}

void NFSLiveLink::ReadMixControlVolumes()
{
    NFSMixMaster* lpMaster = g_pNFSMixMaster;
    const int* lpInput = mInput;
    if (!lpMaster) return;
    while (*lpInput != 0)   // the walk of ReadMasterVolumes: both words are taken before the state (ARTIST 0x82B45AE8, 0x82B45AEC)
    {
        const int liID = *lpInput++;
        const int liVolume = *lpInput++;
        const int liState = (liID >> 16) & 0xff;
        if (!lpMaster->m_pMainMixMap->m_StateRefCount[liState]) continue;
        NFSMixMapState* lpState = lpMaster->m_pMainMixMap->m_pStateProcs[liState];
        if (!lpState) continue;
        if ((liID >> 28) == 0)
        {
            stMixCtlProc* lpProc = lpState->GetMixCtlProc(liID, 0);
            if (!lpProc) continue;
            if (!(liVolume & 0x8000))
            {
                lpProc->psdata->nOffset = liVolume & 0x7fff;
                stMixCtlSharedData* lpShared = lpProc->psdata;
                lpShared->nRatio =
                    0x7fff - NFSMixShape::GetQ15FromHundredthsdB(-lpShared->nOffset);
            }
            else
            {
                lpProc->psdata->nRatio =
                    0x7fff - NFSMixShape::GetQ15FromHundredthsdB(liVolume | static_cast<int>(0xffff0000u));
            }
        }
        else if ((liID >> 28) == 5)
        {
            stEvtMixCtlProc* lpProc = lpState->GetEvtMixCtlProc(liID, 0);
            if (!lpProc) continue;
            if (!(liVolume & 0x8000))
            {
                lpProc->pData_S->nOffset = liVolume & 0x7fff;
                stEvtMixCtlSharedData* lpShared = lpProc->pData_S;
                lpShared->nRatio =
                    0x7fff - NFSMixShape::GetQ15FromHundredthsdB(-lpShared->nOffset);
            }
            else
            {
                lpProc->pData_S->nRatio =
                    0x7fff - NFSMixShape::GetQ15FromHundredthsdB(liVolume | static_cast<int>(0xffff0000u));
            }
        }
    }
}

void NFSLiveLink::ReadMasterVolumes()
{
    const int* lpInput = mInput;
    NFSMixMaster* lpMaster = g_pNFSMixMaster;
    if (lpMaster)
    {
        while (*lpInput != 0)
        {
            const int liID = *lpInput++;
            const int liVolume = *lpInput++;
            const int liState = (liID >> 8) & 0xFF;
            if (lpMaster->m_pMainMixMap->m_StateRefCount[liState] != 0)
            {
                NFSMixMapState* lpState = lpMaster->m_pMainMixMap->m_pStateProcs[liState];
                if (lpState)
                {
                    stMasterMixChProc* lpProc = lpState->m_pFirstInstance->m_MixStateParams.pMasterMixChProcs + (liID & 0xFF);
                    lpProc->pMixChData_S->pMapParams->MixData =
                        (lpProc->pMixChData_S->pMapParams->MixData & 0xFFFF) | (-liVolume << 16);
                    if (Nicotine::g_pSnapshotMixer)
                        Nicotine::g_pSnapshotMixer->UpdateNicotineChannelData(liID);
                }
            }
        }
    }
}

// Raw ARTIST 82B45ED8: the selected master channel's preset table is a
// count word followed by packed preset-id/value words.
void NFSLiveLink::ReadVolPresets()
{
    const unsigned int luID = static_cast<unsigned int>(mInput[0]);
    const unsigned int luValue = static_cast<unsigned int>(mInput[1]);
    const unsigned int luState = (luID >> 16) & 0xff;
    const unsigned int luChannel = (luID >> 8) & 0xff;
    const unsigned int luPreset = (luValue >> 16) & 0x1f;
    NFSMixMap* lpMap = g_pNFSMixMaster->m_pMainMixMap;
    if (!lpMap->m_StateRefCount[luState]) return;
    NFSMixMapState* lpState = lpMap->m_pStateProcs[luState];
    if (!lpState || !lpState->m_NumStateCopies) return;
    lpState = lpState->m_pFirstInstance;
    if (lpState->m_MasterChannelsAdded < static_cast<int>(luChannel + 1)) return;
    int* lpPreset = lpState->m_MixStateParams.pMasterMixChProcs[luChannel].pMixChData_S->pPRESETS;
    const int liCount = *lpPreset++ & 0x1f;
    for (int i = 0; i < liCount; ++i, ++lpPreset)
    {
        if ((static_cast<unsigned int>(*lpPreset) >> 16 & 0x1f) == luPreset)
        {
            *lpPreset = (*lpPreset & static_cast<int>(0xffff0000u)) | (luValue & 0xffff);
            return;
        }
    }
}

void NFSLiveLink::ReadSnapshotRecall()
{
    Nicotine::SnapshotMixer* lpSnapshots = Nicotine::g_pSnapshotMixer;
    const float lfDuration = static_cast<float>(mInput[1]);
    const int liSnapshot = mInput[0];
    if (lfDuration < 0.0f)
        lpSnapshots->Recall(liSnapshot);
    else
        lpSnapshots->Recall(liSnapshot, lfDuration);
}

void NFSLiveLink::RefreshMap(const void* apMap, int aiMapSize, const void* apSnapshots, int aiSnapshotSize)
{
    if (!mpRefreshedMap)
    {
        mpRefreshedMap = g_pMixerAllocator->Alloc(2 * aiMapSize, "Nicotine::RefreshedMapData", 0);
        if (!mpRefreshedMap) mpMixer->DMixPrintf("Failed to Allocate memory for Refresh Mix Map");
    }
    if (!mpRefreshedSnapshots)
    {
        mpRefreshedSnapshots = g_pMixerAllocator->Alloc(2 * aiSnapshotSize, "Nicotine::RefreshedSnapshotData", 0);
        if (!mpRefreshedSnapshots) mpMixer->DMixPrintf("Failed to Allocate memory for Refresh Mix Map (Snapshot Data)");
    }
    Nicotine::SnapshotMixer* lpSnapshots = Nicotine::g_pSnapshotMixer;
    mpMixer->DMixAssert(lpSnapshots->miNumSnapshots < 32, "Number of snapshots is greater than 32");
    const int liCount = lpSnapshots->miNumSnapshots;
    bool labActive[32];
    for (int i = 0; i < liCount; ++i) labActive[i] = lpSnapshots->IsStatusActive(i);
    mpMixer->DestroyMap();
    rw::core::stdc::MemCopy(mpRefreshedMap, apMap, aiMapSize);
    rw::core::stdc::MemCopy(mpRefreshedSnapshots, apSnapshots, aiSnapshotSize);
    mpMixer->InitMap(static_cast<int*>(mpRefreshedMap));
    mpMixer->InitSnapshots(mpRefreshedSnapshots);
    for (int i = 0; i < liCount; ++i) lpSnapshots->SetSnapshot(i, labActive[i]);
}

void NFSLiveLink::CheckInputBuffer(int aiCommand)
{
    if (!aiCommand) return;
    switch (aiCommand)
    {
    case 1: case 4: ReadMasterVolumes(); break;
    // ARTIST 0x82B461D8 places the controls block before the presets block.
    case 3: ReadMixControlVolumes(); break;
    case 2: ReadVolPresets(); break;
    case 5: SetupChannelMonitoring(); break;
    case 10: mbSnapshotMonitoring = mInput[0] != 0; break;
    case 11: ReadSnapshotRecall(); break;
    }
    rw::core::stdc::MemFill8(mInput, 0, sizeof(mInput));
}

void NFSLiveLink::UpdateChannelMonitoring()
{
    if (mbMonitorEnabled && !(mfTime - mfLastPingTime > 10.0f))
    {
        if (mfTime > 0.3f)
        {
            mfTime = 0.0f;
            EA::GameTalk::GameTalkMessage* lpMessage = new EA::GameTalk::GameTalkMessage("Tool.Nicotine");
            lpMessage->AddKeyContent("MonitorControl", 1, mMonitorOutput, sizeof(mMonitorOutput));
            EA::GameTalk::GameTalkManager::GetInstance();
            EA::GameTalk::GameTalkManager::SendMessage("Tool.Nicotine", lpMessage);
            delete lpMessage;
        }
        if (miMonitorRecordSize > static_cast<int>(
                (reinterpret_cast<uintptr_t>(mMonitorOutput + 512) - reinterpret_cast<uintptr_t>(mpMonitorWrite)) / sizeof(int)))
            mpMonitorWrite = mMonitorOutput;
        NFSMixMaster* lpMaster = g_pNFSMixMaster;
        const int liState = (miMonitorChannel >> 8) & 0xFF;
        NFSMixMap* lpMap = lpMaster->m_pMainMixMap;
        if (lpMap && lpMap->m_StateRefCount[liState] >= miMonitorState)
        {
            NFSMixMapState* lpState = lpMap->m_pStateProcs[liState];
            if (lpState)
            {
                *mpMonitorWrite++ = miMonitorChannel;
                g_fMonitorTime += 0.015f;
                *mpMonitorWrite++ = static_cast<int>(g_fMonitorTime * 1000.0f);
                int** lppInputs;
                const int* lpInputIDs;
                int liNumInputs;
                if (miMonitorChannel & 0x10000000)
                {
                    stSubMixChProc* lpProc = lpState->GetSubMixChProc(miMonitorChannel, miMonitorState);
                    *mpMonitorWrite++ = lpProc->pMixChData_U->Output;
                    lppInputs = reinterpret_cast<int**>(lpProc->pMixChData_U->pInputs);
                    liNumInputs = lpProc->pMixChData_S->NumInputs;
                    lpInputIDs = reinterpret_cast<const int*>(lpProc->pMixChData_S->pMapParams + 1);
                }
                else
                {
                    stMasterMixChProc* lpProc = lpState->GetMasterMixChProc(miMonitorChannel, miMonitorState);
                    *mpMonitorWrite++ = lpProc->pMixChData_U->Output;
                    lppInputs = reinterpret_cast<int**>(lpProc->pMixChData_U->pInputs);
                    const stMasterMixChSharedData* lpShared = lpProc->pMixChData_S;   // ARTIST 0x82B46450 keeps the shared record in one register
                    // Nothing reads lpParams. ARTIST's register order needs one more local here; no build names it or says what it held.
                    const stMasterMixChParams* lpParams = lpProc->pMixChData_S->pMapParams;
                    liNumInputs = (lpShared->pMapParams->MIXCHID >> 16) & 0xFF;
                    lpInputIDs = reinterpret_cast<const int*>(lpProc->pMixChData_S->pMapParams + 1);
                }
                int liSeen = 0;
                while (liSeen < liNumInputs)
                {
                    const int liInput = *lpInputIDs++;
                    if (static_cast<int>(liInput & 0xE0000000) != static_cast<int>(0x80000000))
                    {
                        const int liInputState = (liInput >> 16) & 0xFF;
                        if (liInputState == liState)
                        {
                            *mpMonitorWrite++ = liInput;
                            ++liSeen;
                            *mpMonitorWrite++ = **lppInputs++;
                        }
                        else
                        {
                            const int liCopies = lpMaster->m_pMainMixMap->m_StateRefCount[liInputState];
                            for (int liCopy = 0; liCopy < liCopies; ++liCopy)
                            {
                                *mpMonitorWrite++ = liInput;
                                *mpMonitorWrite++ = **lppInputs++;
                                ++liSeen;
                            }
                        }
                    }
                }
                *mpMonitorWrite++ = 0xffff;
                if (mbFirstMonitorRecord)
                {
                    mbFirstMonitorRecord = false;
                    miMonitorRecordSize = static_cast<int>(
                        (reinterpret_cast<uintptr_t>(mpMonitorWrite) - reinterpret_cast<uintptr_t>(mMonitorOutput)) / sizeof(int));
                }
            }
        }
    }
    else
    {
        rw::core::stdc::MemFill8(mMonitorOutput, 0, sizeof(mMonitorOutput));
        mbMonitorEnabled = false;
    }
}

void NFSLiveLink::UpdateActiveSnapshots(Nicotine::SnapshotMixer* apSnapshots, float afDeltaTime)
{
    if (!mbSnapshotMonitoring) return;
    if (mfTime - mfLastPingTime > 10.0f)
    {
        mbSnapshotMonitoring = false;
        return;
    }
    mfSnapshotTime += afDeltaTime;
    if (mfSnapshotTime <= 0.25f) return;
    mpSnapshotWrite = mSnapshotOutput;
    mfSnapshotTime = 0.0f;
    *mpSnapshotWrite++ = apSnapshots->mpSnapshotHdr->meType;
    int* const lpLast = mSnapshotOutput + 511;
    const int liSnapshots = apSnapshots->miNumSnapshots;
    for (int i = 0; i < liSnapshots && mpSnapshotWrite < lpLast; ++i)
        if (apSnapshots->IsStatusActive(i)) *mpSnapshotWrite++ = i;
    *mpSnapshotWrite++ = 0xffff;
    if (mpSnapshotWrite > lpLast) return;
    const int liChannels = apSnapshots->miNumChannels;
    int liBatch = liChannels;
    if (liBatch > 16) liBatch = 16;
    for (int i = 0; i < liBatch && mpSnapshotWrite < lpLast; ++i)
    {
        Nicotine::SnapshotChannel* lpChannel = apSnapshots->GetChannel(miSnapshotChannel);
        *mpSnapshotWrite++ = apSnapshots->GetSnapshotChannelId(miSnapshotChannel);
        *mpSnapshotWrite++ = static_cast<s16>(lpChannel->GetCurrentVolume());
        *mpSnapshotWrite++ = static_cast<s16>(lpChannel->GetCeilingVolume());
        miSnapshotChannel = (miSnapshotChannel + 1) % liChannels;
    }
    *mpSnapshotWrite++ = 0xffff;
    // ARTIST compares with the array plus 2048 words (0x82B467B8 addi r9,r30,0x301c), four times the 512 it holds.
    mpMixer->DMixAssert(mpSnapshotWrite < mSnapshotOutput + 2048,
        "This buffer just stomped over memory. Increase KU_BUFFER_SIZE");
    EA::GameTalk::GameTalkMessage lMessage("Tool.Nicotine");
    lMessage.AddKeyContent("ActiveSnapshots", 1, mSnapshotOutput, sizeof(mSnapshotOutput));
    EA::GameTalk::GameTalkManager::GetInstance();
    EA::GameTalk::GameTalkManager::SendMessage("Tool.Nicotine", lMessage);
    rw::core::stdc::MemFill8(mSnapshotOutput, 0, sizeof(mSnapshotOutput));
}

void NFSLiveLink::ProcessLiveLink(Nicotine::SnapshotMixer* apSnapshots, float afDeltaTime)
{
    mfTime += afDeltaTime;
    UpdateChannelMonitoring();
    if (apSnapshots) UpdateActiveSnapshots(apSnapshots, afDeltaTime);
}

void NFSLiveLink::DynMixReceiveGameTalkMessage(EA::GameTalk::GameTalkMessage* apMessage)
{
    using namespace EA::GameTalk;
    using rw::core::stdc::StringCompare;
    if (!StringCompare(apMessage->GetKey(0), "Ping"))
    {
        g_pNFSLiveLink->mfLastPingTime = g_pNFSLiveLink->mfTime;
        GameTalkMessage* lpReply = new GameTalkMessage("Tool.Nicotine");
        lpReply->AddKeyContent("Ping", 0, "Nicotine.xenon",
                               rw::core::stdc::StringLength("Nicotine.xenon"));
        GameTalkManager::GetInstance();
        GameTalkManager::SendMessage("Tool.Nicotine", lpReply);
        delete lpReply;
    }
    else if (!StringCompare(apMessage->GetKey(0), "RefreshMap"))
    {
        g_pNFSLiveLink->RefreshMap(apMessage->GetContent(0), apMessage->GetSize(0),
                                   apMessage->GetContent(1), apMessage->GetSize(1));
    }
    else
    {
        rw::core::stdc::MemCopy(g_pNFSLiveLink->mInput, apMessage->GetContent(0), apMessage->GetSize(0));
        if (!StringCompare(apMessage->GetKey(0), "WriteMasterMagnitudes")) g_pNFSLiveLink->CheckInputBuffer(1);
        else if (!StringCompare(apMessage->GetKey(0), "WritePresetMagnitudes")) g_pNFSLiveLink->CheckInputBuffer(2);
        else if (!StringCompare(apMessage->GetKey(0), "MuteChannels")) g_pNFSLiveLink->CheckInputBuffer(4);
        else if (!StringCompare(apMessage->GetKey(0), "MonitorControl")) g_pNFSLiveLink->CheckInputBuffer(5);
        else if (!StringCompare(apMessage->GetKey(0), "WriteMixControlVolumes")) g_pNFSLiveLink->CheckInputBuffer(3);
        else if (!StringCompare(apMessage->GetKey(0), "WriteSnapshotData")) g_pNFSLiveLink->ReadSnapshotData();
        else if (!StringCompare(apMessage->GetKey(0), "SetSnapshots")) g_pNFSLiveLink->ReadSnapshots();
        else if (!StringCompare(apMessage->GetKey(0), "ActiveSnapshots")) g_pNFSLiveLink->CheckInputBuffer(10);
        else if (!StringCompare(apMessage->GetKey(0), "RecallSnapshot")) g_pNFSLiveLink->CheckInputBuffer(11);
    }
}
