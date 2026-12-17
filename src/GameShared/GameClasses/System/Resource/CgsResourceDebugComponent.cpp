#include "GameShared/GameClasses/System/Resource/CgsResourceDebugComponent.h"

#include "GameShared/GameClasses/Development/Log/CgsLogFileBuffered.h"   // CgsDev::Log::LogFileBuffered
#include "GameShared/GameClasses/System/Resource/CgsResourceModule.h"      // ResourceModule::GetPoolModule
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"  // PoolModule::GetPoolIndex / GetPoolByIndex
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"        // Pool (heaps, entries, FindResource)
#include "GameShared/GameClasses/System/Resource/CgsDebugPoolTextures.h"   // EDebugSortMode / EDebugTextureRenderMode + their name tables
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include <cmath>

// CgsResource::DebugComponent -- Construct, GetPath ("Core"), DumpPoolStatistics, UpdateShareTest.

namespace CgsResource
{
    namespace
    {
        // A pool entry whose status byte is exactly this is loaded (the share test skips the rest).
        const u8 KU8_ENTRY_STATUS_LOADED = 2;

        // Unnamed ARTIST storage: selector82F33FF0 and latch830EA3EE.
        // The original callback writes the latch; a complete consumer
        // disposition is still open, so no defrag action is synthesized here.
        s32 siDefragPoolId = -1;
        bool sbTriggerDefrag = false;
        const s32 KAI_TEXTURE_PAGE_SIZES[5] = {1, 1, 8, 16, 32}; //820F75F4
    }

    // The option tables are filled from the shared mode-name tables: the type-list modes in the
    // order Detailed, Summary, Raw; the sort and render modes in enum order and
    // closed by a {0, null} row. ARTIST's three type-mode rows terminate through
    // the following named sort selector/value fields at525C/5260.
    // The original window table holds the four embedded pool
    // windows; the texture browser allocates its entries from the debug allocator.
    void DebugComponent::Construct(ResourceModule* lpResourceModule, const DebugComponentParams* lpParams)
    {
        // ARTIST 0x828F6E40: the base CgsDev::DebugComponent::Construct (CgsDebugComponent.cpp:51), whose empty
        // body is folded into 0x8284CB38; PS3 source line :56.
        CgsDev::DebugComponent::Construct();

        mpResourceModule = lpResourceModule;
        mParams = *lpParams;

        mapWindows[0] = &mPoolWindow;
        mapWindows[1] = &mPoolHistogram;
        mapWindows[2] = &mPoolTypeList;
        mapWindows[3] = &mPoolTextures;

        miTypeListMode = E_POOLTYPELISTMODE_ARTIST;
        maTypeStringList[0].miValue = E_POOLTYPELISTMODE_PROGRAMMER;
        maTypeStringList[0].mpcName = KAPC_POOLTYPELISTMODENAMES[E_POOLTYPELISTMODE_PROGRAMMER];
        maTypeStringList[1].miValue = E_POOLTYPELISTMODE_ARTIST;
        maTypeStringList[1].mpcName = KAPC_POOLTYPELISTMODENAMES[E_POOLTYPELISTMODE_ARTIST];
        maTypeStringList[2].miValue = E_POOLTYPELISTMODE_RAW;
        maTypeStringList[2].mpcName = KAPC_POOLTYPELISTMODENAMES[E_POOLTYPELISTMODE_RAW];

        // Statement order from the PS3 line table (CgsResourceDebugComponent.cpp:83..:99): each loop and its
        // terminator entry come before the mode assignment. DWARF declares liSortIndex (:80) and liRenderIndex
        // (:91) at function scope (depth 1), so the terminator entry is indexed by the finished loop counter.
        s32 liSortIndex;
        for (liSortIndex = 0; liSortIndex < E_DEBUGSORTMODE_COUNT; ++liSortIndex)
        {
            maSortModeStringList[liSortIndex].miValue = liSortIndex;
            maSortModeStringList[liSortIndex].mpcName = KAPC_DEBUGSORTMODENAMES[liSortIndex];
        }
        maSortModeStringList[liSortIndex].miValue = 0;
        maSortModeStringList[liSortIndex].mpcName = 0;
        miSortMode = E_DEBUGSORTMODE_NONE;

        s32 liRenderIndex;
        for (liRenderIndex = 0; liRenderIndex < E_DEBUGTEXTURERENDERMODE_COUNT; ++liRenderIndex)
        {
            maRenderModeStringList[liRenderIndex].miValue = liRenderIndex;
            maRenderModeStringList[liRenderIndex].mpcName = KAPC_DEBUGTEXTURERENDERMODE[liRenderIndex];
        }
        maRenderModeStringList[liRenderIndex].miValue = 0;
        maRenderModeStringList[liRenderIndex].mpcName = 0;
        miRenderMode = E_DEBUGTEXTURERENDERMODE_STRETCH;

        mbTriggerStatsDump      = false;
        miStatsDumpCount        = 0;
        mbPoolShareTestVisible  = false;
        mbShowBundleLoaderQueue = false;
        mPoolTextures.AllocateDebugMemory(mParams.mpDebugAllocator);
    }

    const char* DebugComponent::GetPath() const
    {
        return "Core";
    }

    // ARTIST828D9778: walk all128 original pool slots in index order.
    void DebugComponent::GenerateStringList()
    {
        // DWARF CgsResourceDebugComponent.cpp:429 / :430 (i, liNextStringEntry). ARTIST 0x828D9778 re-reads
        // mpResourceModule before every pool access (lwz 0x523c at 0x828D97EC / 0x828D9800 / 0x828D9818 ...), so no
        // reference to the pool module is kept, and it unrolls the 128-pool walk by four.
        s32 i;
        s32 liNextStringEntry;
        maStringList[0].miValue = -1;
        maStringList[0].mpcName = "<none>";
        liNextStringEntry = 1;
        for (i = 0; i < PoolModule::KI_MAX_POOLS; ++i)
        {
            if (mpResourceModule->GetPoolModule().GetPoolByIndex(i).GetId() != -1)
            {
                maStringList[liNextStringEntry].miValue = mpResourceModule->GetPoolModule().GetPoolByIndex(i).GetId();
                maStringList[liNextStringEntry].mpcName = mpResourceModule->GetPoolModule().GetPoolByIndex(i).GetName();
                ++liNextStringEntry;
            }
        }
        maStringList[liNextStringEntry].miValue = -1;
        maStringList[liNextStringEntry].mpcName = 0;
    }

    // ARTIST828EE200. These are the original18 registration sites.
    void DebugComponent::InitWindows()
    {
        GenerateStringList();
        RegisterVariable(&siDefragPoolId, "Defrag Pool");
        SetOptions(&siDefragPoolId, maStringList);
        RegisterFunction(&TriggerDefragCallback, this, "Trigger Defrag");
        for (s32 liWindow = 0; liWindow < KI_MAX_VISIBLE_POOLS; ++liWindow)
        {
            maiPoolIds[liWindow] = -1;
            maiPrevPoolIds[liWindow] = -1;
        }
        RegisterVariable(&maiPoolIds[0], "Heap Window");
        SetOptions(&maiPoolIds[0], maStringList);
        RegisterVariable(&maiPoolIds[1], "Histogram");
        SetOptions(&maiPoolIds[1], maStringList);
        RegisterVariable(&maiPoolIds[2], "Type Stats");
        SetOptions(&maiPoolIds[2], maStringList);
        RegisterVariable(&miTypeListMode, "Type Stats Mode");
        SetOptions(&miTypeListMode, maTypeStringList);
        RegisterVariable(&maiPoolIds[3], "Texture Window");
        SetOptions(&maiPoolIds[3], maStringList);
        RegisterVariable(&miSortMode, "Sort By");
        SetOptions(&miSortMode, maSortModeStringList);
        RegisterVariable(&miRenderMode, "Draw");
        SetOptions(&miRenderMode, maRenderModeStringList);
        RegisterVariable(&mbShowBundleWindow, "Bundle Window");
        SetChangeCallback(&mbShowBundleWindow, &ShowBundleWindowChangeCallback, this);
        RegisterFunction(&IncTextureCallback, this, "Next Texture");
        RegisterFunction(&DecTextureCallback, this, "Prev Texture");
        RegisterFunction(&IncPageCallback, this, "Next Texture Page");
        RegisterFunction(&DecPageCallback, this, "Prev Texture Page");
        RegisterFunction(&TriggerStatsCallback, this, "Dump Stats");
        RegisterVariable(&miPoolShareTest0, "ShareTest0");
        SetOptions(&miPoolShareTest0, maStringList);
        RegisterVariable(&miPoolShareTest1, "ShareTest1");
        SetOptions(&miPoolShareTest1, maStringList);
        RegisterVariable(&mbPoolShareTestVisible, "Show Share Test");
    }

    // ARTIST828F6FA8. The base activation is an empty ICF body.
    void DebugComponent::OnActivate()
    {
        // PS3 DecFIGS 0xCB9B78 and ARTIST @0x828F6FC0 call the base OnActivate first (ARTIST: its empty
        // body, ICF-folded at 0x8284CB38) and re-read mpResourceModule for each registration.
        CgsDev::DebugComponent::OnActivate();
        InitWindows();
        RegisterVariable(&mpResourceModule->mBundleLoaderModule.miMaxPartialFixups, "Max Partial Fixups");
        SetRange(&mpResourceModule->mBundleLoaderModule.miMaxPartialFixups, 0, 10000);
        SetStep(&mpResourceModule->mBundleLoaderModule.miMaxPartialFixups, 10);
        RegisterVariable(&mbShowBundleLoaderQueue, "Show bundle loader queue");
    }

    // ARTIST828E38D0..828E3930, including its initial option-table refresh.
    void DebugComponent::UpdatePoolMenuItems()
    {
        // DWARF CgsResourceDebugComponent.cpp:410 (local i). ARTIST re-reads the resource module's pool module at every
        // test (0x828E3904: lwz 0x523c(this) per iteration), so no PoolModule reference is kept.
        s32 i;

        GenerateStringList();
        for (i = 0; i < KI_MAX_VISIBLE_POOLS; ++i)
        {
            if (maiPoolIds[i] != -1 && mpResourceModule->GetPoolModule().GetPoolIndex(maiPoolIds[i]) < 0)
                maiPoolIds[i] = -1;
        }
    }

    // ARTIST828EE4C0: an out-of-range window selector returns without a reset.
    void DebugComponent::ResetWindow(s32 liWindow, const Pool* lpPool)
    {
        switch (liWindow)
        {
        case 0:
            mPoolWindow.Reset(lpPool);
            break;
        case 1:
            mPoolHistogram.Reset(lpPool);
            break;
        case 2:
            mPoolTypeList.Reset(lpPool, &mpResourceModule->GetPoolModule(),
                                static_cast<EPoolTypeListMode>(miTypeListMode));
            break;
        case 3:
            mPoolTextures.Reset(lpPool, mParams.mpTextureRenderCallback,
                                mParams.mpTextureRenderUserData,
                                static_cast<EDebugSortMode>(miSortMode),
                                static_cast<EDebugTextureRenderMode>(miRenderMode));
            break;
        }
    }

    // ARTIST828F7178. Add a newly selected window before resetting it, and
    // copy each current selector to its previous slot after handling changes.
    void DebugComponent::UpdateWindows()
    {
        // DWARF CgsResourceDebugComponent.cpp:456 (local i; calls DebugPoolTextures::SetRenderMode / SetSortMode and
        // PoolModule::GetPoolIndex). ARTIST re-reads the resource module's pool module at each use (0x828F71EC /
        // 0x828F71FC) and lays the selected-pool arm out before the removal arm (0x828F721C).
        s32 i;

        mPoolTypeList.SetMode(static_cast<EPoolTypeListMode>(miTypeListMode));
        mPoolTextures.SetSortMode(static_cast<EDebugSortMode>(miSortMode));
        mPoolTextures.SetRenderMode(static_cast<EDebugTextureRenderMode>(miRenderMode));
        for (i = 0; i < KI_MAX_VISIBLE_POOLS; ++i)
        {
            if (maiPoolIds[i] != maiPrevPoolIds[i])
            {
                if (maiPoolIds[i] != -1)
                {
                    if (maiPrevPoolIds[i] == -1)
                        GetUI().AddWindow(mapWindows[i]);
                    ResetWindow(i, &mpResourceModule->GetPoolModule().maPools[
                                       mpResourceModule->GetPoolModule().GetPoolIndex(maiPoolIds[i])]);
                }
                else
                {
                    GetUI().RemoveWindow(mapWindows[i]);
                }
            }
            maiPrevPoolIds[i] = maiPoolIds[i];
        }
    }

    void DebugComponent::Update()
    {
        // The base class update first (PS3 DecFIGS DebugComponent::Update @0xCE3A84 -> sub_CB0BAC ->
        // CgsDev::DebugComponent::Update); ARTIST @0x828FF00C calls its empty body, ICF-folded at 0x8284CB38.
        CgsDev::DebugComponent::Update();
        UpdatePoolMenuItems();
        UpdateWindows();
        if (mbTriggerStatsDump)
        {
            mbTriggerStatsDump = false;
            DumpStats();
        }
        if (mbPoolShareTestVisible)
            UpdateShareTest();
    }

    // ARTIST828E36C0. Banner, optional three share-test values, then the live
    // load-request queue in priority order. Both queue getters retain their
    // original bounds assertions; callbacks/draws may change the live length.
    void DebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        lpRenderer->DrawText("Resource Module Debug Component Active", 30.0f, 30.0f, 10.0f, rw::RGBA(255, 255, 255, 255));
        if (mbPoolShareTestVisible)
        {
            lpRenderer->DrawText("Share Test Results", 200.0f, 60.0f, 14.0f, rw::RGBA(255, 255, 255, 255));
            for (s32 liIndex = 0; liIndex < 3; ++liIndex)
            {
                lpRenderer->DrawValue(maiPoolShareTestResults[liIndex],
                                      220.0f, static_cast<f32>(liIndex) * 16.0f + 76.0f, 14.0f, rw::RGBA(255, 255, 255, 255));
            }
        }
        if (mbShowBundleLoaderQueue)
        {
            // DWARF cpp:178-180 function statics: ARTIST .data 0x82F34730 (300.0), 0x82F3472C (150.0)
            // and 0x82F34728 (400.0).
            static f32 _lfXStart = 300.0f;
            static f32 _lfYStart = 150.0f;
            static f32 _lfXGap = 400.0f;
            f32 lfYPos = _lfYStart;
            lpRenderer->DrawText("FileName", _lfXStart, lfYPos, 18.0f, rw::RGBA(255, 255, 255, 255));
            lpRenderer->DrawText("Priority", _lfXStart + _lfXGap, lfYPos, 18.0f, rw::RGBA(255, 255, 255, 255));
            lfYPos += 20.0f;
            for (s32 liIndex = 0;
                 liIndex < mpResourceModule->mBundleLoaderModule.mLoadRequestQueue.GetLength();
                 ++liIndex)
            {
                const Events::LoadBundleRequest& lRequest =
                    mpResourceModule->mBundleLoaderModule.mLoadRequestQueue.GetEntry(liIndex);
                s32 liPriority =
                    mpResourceModule->mBundleLoaderModule.mLoadRequestQueue.GetEntryPriority(liIndex);
                lpRenderer->DrawText(lRequest.macFileName, _lfXStart, lfYPos, 16.0f, rw::RGBA(255, 255, 255, 255));
                lpRenderer->DrawValue(liPriority, _lfXStart + _lfXGap, lfYPos, 16.0f, rw::RGBA(255, 255, 255, 255));
                lfYPos += 18.0f;
            }
        }
    }

    void DebugComponent::TriggerDefragCallback(void* /*lpData*/)
    {
        sbTriggerDefrag = true; //ARTIST828D9918; original latch, consumer unresolved
    }

    void DebugComponent::IncTextureCallback(void* lpData)
    {
        s32& liIndex = static_cast<DebugComponent*>(lpData)->mPoolTextures.miTextureIndex;
        liIndex = static_cast<s32>(static_cast<u32>(liIndex) + 1u);
    }

    void DebugComponent::DecTextureCallback(void* lpData)
    {
        s32& liIndex = static_cast<DebugComponent*>(lpData)->mPoolTextures.miTextureIndex;
        liIndex = static_cast<s32>(static_cast<u32>(liIndex) - 1u);
    }

    void DebugComponent::IncPageCallback(void* lpData)
    {
        DebugPoolTextures& lrTextures = static_cast<DebugComponent*>(lpData)->mPoolTextures;
        const s32 liSide = KAI_TEXTURE_PAGE_SIZES[lrTextures.meRenderMode];
        const u32 luNext = static_cast<u32>(lrTextures.miTextureIndex) + static_cast<u32>(liSide * liSide);
        lrTextures.miTextureIndex = static_cast<s32>(luNext);
        if (lrTextures.miTextureIndex > lrTextures.miTotalTextures)
            lrTextures.miTextureIndex = static_cast<s32>(static_cast<u32>(lrTextures.miTotalTextures) + 1u);
    }

    void DebugComponent::DecPageCallback(void* lpData)
    {
        DebugPoolTextures& lrTextures = static_cast<DebugComponent*>(lpData)->mPoolTextures;
        const s32 liSide = KAI_TEXTURE_PAGE_SIZES[lrTextures.meRenderMode];
        lrTextures.miTextureIndex = static_cast<s32>(static_cast<u32>(lrTextures.miTextureIndex)
            - static_cast<u32>(liSide * liSide));
        if (lrTextures.miTextureIndex < 0)
            lrTextures.miTextureIndex = 0;
    }

    void DebugComponent::TriggerStatsCallback(void* lpData)
    {
        static_cast<DebugComponent*>(lpData)->mbTriggerStatsDump = true;
    }

    void DebugComponent::ShowBundleWindowChangeCallback(void* lpValue, void* lpData)
    {
        DebugComponent* const lpThis = static_cast<DebugComponent*>(lpData);
        if (*static_cast<const bool*>(lpValue))
        {
            lpThis->mBundleFilesWindow.Reset();
            lpThis->GetUI().AddWindow(&lpThis->mBundleFilesWindow);
        }
        else
            lpThis->GetUI().RemoveWindow(&lpThis->mBundleFilesWindow);
    }

    // Heap 0 is main memory, heap 1 video memory.
    void DebugComponent::DumpPoolStatistics(CgsDev::Log::LogFileBuffered& lrLogFile, const Pool* lpPool)
    {
        const s32 liMainMemSize  = static_cast<s32>(lpPool->maHeaps[0].GetTotalSizeBytes());
        const s32 liMainMemFree  = static_cast<s32>(lpPool->maHeaps[0].GetAmountFreeBytes());
        const s32 liVideoMemSize = static_cast<s32>(lpPool->maHeaps[1].GetTotalSizeBytes());
        const s32 liVideoMemFree = static_cast<s32>(lpPool->maHeaps[1].GetAmountFreeBytes());
        const s32 liMainMemUsed  = liMainMemSize - liMainMemFree;
        const s32 liVideoMemUsed = liVideoMemSize - liVideoMemFree;

        CgsDev::StrStreamBase& lrStream = lrLogFile;
        lrStream << lpPool->GetName();
        lrStream << "\t" << liMainMemSize << "\t" << liVideoMemSize << "\t";
        lrStream << liMainMemUsed << "\t" << liVideoMemUsed << "\t";
        lrStream << liMainMemFree << "\t" << liVideoMemFree << "\n";
    }

    // ARTIST828EE038. Allocate only the main-memory lane for a64KiB
    // scratch buffer, and free that same single-lane resource after closing.
    void DebugComponent::DumpStats()
    {
        rw::IResourceAllocator* lpAllocator = mParams.mpDebugAllocator;
        const rw::ResourceDescriptor lDescriptor(65536, 16);
        void* lpBuffer = lpAllocator->DoAllocate(lDescriptor, 0).GetMemoryResource();
        if (lpBuffer == 0)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "Failed to allocate buffer for stats dump\n";
            return;
        }

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, sizeof(lacFileName), "d:\\cgsresourcedump_%d.txt", miStatsDumpCount);
        {
            CgsDev::Log::LogFileBuffered lLog;
            miStatsDumpCount = static_cast<s32>(static_cast<u32>(miStatsDumpCount) + 1u);
            lLog.Open(lacFileName, static_cast<char*>(lpBuffer), 65536);
            lLog << "Pool Stats\n";
            lLog << "Name\tMainMemSize(B)\tVideoMemSize(B)\tMainMemUsed(B)\tVideoMemUsed(B)\tMainMemFree(B)\tVideoMemFree(B)\n";
            s32 liPool = 0;
            do
            {
                if (mpResourceModule->GetPoolModule().GetPoolByIndex(liPool).GetId() >= 0)
                    DumpPoolStatistics(lLog, &mpResourceModule->GetPoolModule().GetPoolByIndex(liPool));
                ++liPool;
            } while (liPool < PoolModule::KI_MAX_POOLS);
            lLog.Close();
        }
        mParams.mpDebugAllocator->DoFree(rw::Resource(lpBuffer));
    }

    // Clear the three totals, resolve both share-test pool ids to pool slots, and when both pools
    // are valid walk every slot of pool 0: for each loaded entry, look its id up in pool 1 (no
    // refcount check, loaded entries only) and add that entry's main / graphics-system /
    // graphics-local sizes to the totals.
    void DebugComponent::UpdateShareTest()
    {
        // DWARF CgsResourceDebugComponent.cpp:372..:394 (locals liMemType, liPoolIndex0 / 1, lpPool0 / 1, luIndex,
        // lpEntry). ARTIST 0x828F7048 re-reads mpResourceModule before each pool-module call and each pool lookup
        // (`lwz r11,0x523c(r31)` at 0x828F7080 / 0x828F70A8), so no reference to the pool module is kept.
        s32 liMemType;
        for (liMemType = 0; liMemType < 3; ++liMemType)
            maiPoolShareTestResults[liMemType] = 0;

        s32 liPoolIndex0 = mpResourceModule->GetPoolModule().GetPoolIndex(miPoolShareTest0);
        s32 liPoolIndex1 = mpResourceModule->GetPoolModule().GetPoolIndex(miPoolShareTest1);
        if (liPoolIndex0 >= 0 && liPoolIndex1 >= 0)
        {
            Pool* lpPool0 = &mpResourceModule->GetPoolModule().GetPoolByIndex(liPoolIndex0);
            Pool* lpPool1 = &mpResourceModule->GetPoolModule().GetPoolByIndex(liPoolIndex1);
            if (lpPool0->IsValid() && lpPool1->IsValid())
            {
                u16 luIndex;
                Entry* lpEntry;
                for (luIndex = 0; luIndex < lpPool0->GetMaxResources(); ++luIndex)
                {
                    if (lpPool0->GetEntryStatusDirect(luIndex) == KU8_ENTRY_STATUS_LOADED)
                    {
                        lpEntry = lpPool1->FindResource(lpPool0->GetEntryDirect(luIndex)->mID, false,
                                                               KU8_ENTRY_STATUS_LOADED, 0);
                        if (lpEntry)
                        {
                            for (liMemType = 0; liMemType < 3; ++liMemType)
                            {
                                maiPoolShareTestResults[liMemType] += static_cast<s32>(
                                    lpEntry->mResourceDescriptor.m_baseResourceDescriptors[liMemType].m_size);
                            }
                        }
                    }
                }
            }
        }
    }
}
