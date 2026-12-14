#include "GameSource/Resource/BrnResourceDebugComponent.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Resource/BrnGameDataModule.h"
#include "rw/rwcore_general_alloc.h"

#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::DebugComponent::Update           @ 0x82666F38
//   BrnResource::DebugComponent::RenderHUD        @ 0x82662008
//   BrnResource::DebugComponent::OnActivate       @ 0x826626A8
//   BrnResource::DebugComponent::InterpolateColours @ 0x82661410
//
// Per-channel linear interpolation between two packed 32-bit colours in 0xAARRGGBB byte
// order, used by the GameData debug component's RenderHUD (caller @0x82661410's xref) to
// fade the resource-usage bar colours by a [0,1] factor.
//
// The X360 body unpacks each colour into its four 8-bit channels (alpha = byte>>24,
// red = (byte>>16)&0xFF, green = (byte>>8)&0xFF, blue = byte&0xFF), promotes each to
// double, computes `chT * factor + ch0 * (1 - factor)` per channel, rounds to nearest by
// adding 0.5 and truncating toward zero (fctidz), then repacks the four rounded channel
// bytes back into 0xAARRGGBB. The two shared rodata floats it uses are flt_82001C98 == 1.0f
// (the `1 - factor` complement) and flt_82001DA0 == 0.5f (the round-to-nearest bias).
//
// Endpoint mapping (from the asm: the `* f1` term is the factor-weighted operand and the
// `fmadds ..., f0, ...` term is the (1 - factor)-weighted operand): the FIRST colour arg
// (r5) is weighted by `factor`, the SECOND (r6) by `1 - factor`. So factor == 1 yields
// luColourT, factor == 0 yields luColour0.

namespace BrnResource
{
    // DWARF BrnResourceDebugComponent.cpp:31: a non-extern \const char *[5]\ (internal linkage; the pointers are
    // not const, ARTIST reloads each from .data 0x82F2A74C).
    static const char* KAPC_ALLOCATOR_TYPE_NAMES[5] = {
        "RAW", "LINEAR", "HEAP", "RWLINEAR", "RWHEAP"
    };

    namespace
    {
        const s32 KI_ALLOCATOR_STATS_BUFFER_SIZE = 0x2AEC;
        const s32 KI_ALLOCATOR_STATS_ROW_COUNT = 67;
        const s32 KI_RESOURCE_STAT_ROWS_LINEAR = 7;
        const s32 KI_RESOURCE_STAT_ROWS_HEAP = 8;
        const s32 KI_RESOURCE_STAT_ROWS_RWLINEAR = 4;
        const s32 KI_RESOURCE_STAT_ROWS_RWGENERAL = 4;
    }

    // X360 0x826627A8. GenAllocUsage is {allocated, free}; bit 4 adds to element 1
    // (free), while bit 2 adds to element 0 (allocated). The bit-4 test takes
    // precedence when both are set, and ReportHeap continues after every block.
    bool DebugComponent::GeneralAllocatorReportCB(
        const EA::Allocator::GeneralAllocator::BlockInfo* lpBlockInfo, void* lpContext)
    {
        GenAllocUsage* lpUsage = static_cast<GenAllocUsage*>(lpContext);
        if ((lpBlockInfo->mBlockType & 4) != 0)
        {
            lpUsage->muFree += lpBlockInfo->mnDataSize;
            return true;
        }

        if ((lpBlockInfo->mBlockType & 2) != 0)
            lpUsage->muAllocated += lpBlockInfo->mnDataSize;

        return true;
    }

    // X360 0x82666F38; DecFIGS BrnResourceDebugComponent.cpp:152 (virtual void Update()), locals on :159..:276.
    // ARTIST expands CgsCore::StrCpy (CgsStringUtils.h:65) at each of the five row writers, the MemoryMap accessors
    // and MemTypeInfo::UpdateMax, and keeps the base Update as the ICF-folded bare body 0x8284CB38.
    void DebugComponent::Update()
    {
        CgsDev::DebugComponent::Update();

        if (mbShowHud)
        {
            const CgsMemory::MemoryMap* lpMemoryMap = mpModule->mpMemoryMap;                          // :159
            GameDataIO::AllocatorList* lpAllocatorList = &mpModule->mAllocatorList;              // :160

            if (mpAllocatorInfo == 0)
            {
                mpAllocatorInfo = static_cast<AllocatorInfo*>(
                    mpAllocator->AllocateMemoryResource(KI_ALLOCATOR_STATS_BUFFER_SIZE, 16u, 0));
                if (mpAllocatorInfo != 0)
                    std::memset(mpAllocatorInfo, 0, KI_ALLOCATOR_STATS_BUFFER_SIZE);
            }

            if (mpAllocatorInfo != 0)
            {
                s32 liNextSlot = 0;                                                              // :179
                s32 liIndex;                                                                     // :181

                // Row 0 describes the one raw resource: its main size and the lane-two (video) size.
                if (lpAllocatorList->mapRawResources[0] != 0)
                {
                    const CgsMemory::MemoryIO::CreateResourceRequest* lpRequest =
                        lpMemoryMap->GetRawResource(0)->GetRequest();                            // :186
                    rw::ResourceDescriptor lDescriptor;                                          // :187
                    lDescriptor = *lpRequest->GetDescriptor();
                    CgsCore::StrCpy(mpAllocatorInfo[liNextSlot].macName,
                                    sizeof(mpAllocatorInfo[liNextSlot].macName), lpRequest->GetBankName());
                    mpAllocatorInfo[liNextSlot].meAllocatorType = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RAW;
                    mpAllocatorInfo[liNextSlot].mMainMemInfo.miCurrUsed =
                        static_cast<s32>(lDescriptor.m_baseResourceDescriptors[0].m_size);
                    mpAllocatorInfo[liNextSlot].mMainMemInfo.miSize =
                        static_cast<s32>(lDescriptor.m_baseResourceDescriptors[0].m_size);
                    mpAllocatorInfo[liNextSlot].mVideoMemInfo.miCurrUsed =
                        static_cast<s32>(lDescriptor.m_baseResourceDescriptors[2].m_size);
                    mpAllocatorInfo[liNextSlot].mVideoMemInfo.miSize =
                        static_cast<s32>(lDescriptor.m_baseResourceDescriptors[2].m_size);
                }
                ++liNextSlot;

                // Rows 1-7: the seven CgsMemory linear allocators.
                for (liIndex = 0; liIndex < KI_RESOURCE_STAT_ROWS_LINEAR; ++liIndex)
                {
                    if (lpAllocatorList->mapLinearAllocators[liIndex] != 0)
                    {
                        const CgsMemory::MemoryIO::CreateAllocatorRequest* lpRequest =
                            lpMemoryMap->GetLinearAllocator(liIndex)->GetRequest();              // :212
                        CgsCore::StrCpy(mpAllocatorInfo[liNextSlot].macName,
                                        sizeof(mpAllocatorInfo[liNextSlot].macName), lpRequest->GetBankName());
                        mpAllocatorInfo[liNextSlot].meAllocatorType = CgsMemory::MemoryMap::E_ALLOCATORTYPE_LINEAR;
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miCurrUsed =
                            static_cast<s32>(lpAllocatorList->mapLinearAllocators[liIndex]->GetUsage());
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miSize = lpRequest->GetSize();
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miSize = 0;
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miCurrUsed = 0;
                    }
                    ++liNextSlot;
                }

                // Rows 8-15: eight CgsMemory heap allocators; PPMalloc's allocated total through the report callback.
                for (liIndex = 0; liIndex < KI_RESOURCE_STAT_ROWS_HEAP; ++liIndex)
                {
                    if (lpAllocatorList->mapHeapAllocators[liIndex] != 0)
                    {
                        const CgsMemory::MemoryIO::CreateAllocatorRequest* lpRequest =
                            lpMemoryMap->GetHeapAllocator(liIndex)->GetRequest();                // :226
                        GenAllocUsage lUsage = {};                                               // :229
                        CgsCore::StrCpy(mpAllocatorInfo[liNextSlot].macName,
                                        sizeof(mpAllocatorInfo[liNextSlot].macName), lpRequest->GetBankName());
                        mpAllocatorInfo[liNextSlot].meAllocatorType = CgsMemory::MemoryMap::E_ALLOCATORTYPE_HEAP;
                        lpAllocatorList->mapHeapAllocators[liIndex]->GetAllocator()->ReportHeap(
                            &DebugComponent::GeneralAllocatorReportCB, &lUsage, 31, false, 0, 0);
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miCurrUsed = static_cast<s32>(lUsage.muAllocated);
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miSize = lpRequest->GetSize();
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miSize = 0;
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miCurrUsed = 0;
                    }
                    ++liNextSlot;
                }

                // Rows 16-19: four RW linear allocators; capacity and current usage are descriptors.
                for (liIndex = 0; liIndex < KI_RESOURCE_STAT_ROWS_RWLINEAR; ++liIndex)
                {
                    if (lpAllocatorList->mapRWLinearAllocators[liIndex] != 0)
                    {
                        const CgsMemory::MemoryIO::CreateLinearAllocatorRequest* lpRequest =
                            lpMemoryMap->GetRWLinearAllocator(liIndex)->GetRequest();            // :246
                        rw::ResourceDescriptor lSize;                                            // :247
                        rw::ResourceDescriptor lUsed;                                            // :247
                        lSize = lpAllocatorList->mapRWLinearAllocators[liIndex]->GetCapacity();
                        lUsed = lpAllocatorList->mapRWLinearAllocators[liIndex]->GetCurrentUsage();
                        CgsCore::StrCpy(mpAllocatorInfo[liNextSlot].macName,
                                        sizeof(mpAllocatorInfo[liNextSlot].macName), lpRequest->GetBankName());
                        mpAllocatorInfo[liNextSlot].meAllocatorType = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RWLINEAR;
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miCurrUsed =
                            static_cast<s32>(lUsed.m_baseResourceDescriptors[0].m_size);
                        mpAllocatorInfo[liNextSlot].mMainMemInfo.miSize =
                            static_cast<s32>(lSize.m_baseResourceDescriptors[0].m_size);
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miCurrUsed =
                            static_cast<s32>(lUsed.m_baseResourceDescriptors[2].m_size);
                        mpAllocatorInfo[liNextSlot].mVideoMemInfo.miSize =
                            static_cast<s32>(lSize.m_baseResourceDescriptors[2].m_size);
                    }
                    ++liNextSlot;
                }

                // Rows 20-23: four RW general allocators; bank ids 24 and 31 skip the heap reports.
                for (liIndex = 0; liIndex < KI_RESOURCE_STAT_ROWS_RWGENERAL; ++liIndex)
                {
                    if (lpAllocatorList->mapRWGeneralAllocators[liIndex] != 0)
                    {
                        const CgsMemory::MemoryIO::CreateGeneralAllocatorRequest* lpRequest =
                            lpMemoryMap->GetRWGeneralAllocator(liIndex)->GetRequest();           // :270
                        rw::ResourceDescriptor lSize;                                            // :271
                        lSize = *lpRequest->GetDescriptor();
                        CgsCore::StrCpy(mpAllocatorInfo[liNextSlot].macName,
                                        sizeof(mpAllocatorInfo[liNextSlot].macName), lpRequest->GetBankName());
                        mpAllocatorInfo[liNextSlot].meAllocatorType = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RWHEAP;
                        GenAllocUsage lMainUsage = {};                                           // :275
                        GenAllocUsage lVideoUsage = {};                                          // :276
                        if (lpRequest->GetBankId() != 24 && lpRequest->GetBankId() != 31)
                        {
                            // ARTIST GetLinearHeapBase @0x82BBC488 returns this+4: the allocator's m_mainAllocator.
                            lpAllocatorList->mapRWGeneralAllocators[liIndex]->m_mainAllocator.ReportHeap(
                                &DebugComponent::GeneralAllocatorReportCB, &lMainUsage, 31, false, 0, 0);
                            lpAllocatorList->mapRWGeneralAllocators[liIndex]->GetPhysicalGeneralAllocator().ReportHeap(
                                &DebugComponent::GeneralAllocatorReportCB, &lVideoUsage, 31, false, 0, 0);
                            mpAllocatorInfo[liNextSlot].mMainMemInfo.miCurrUsed = static_cast<s32>(lMainUsage.muAllocated);
                            mpAllocatorInfo[liNextSlot].mMainMemInfo.miSize =
                                static_cast<s32>(lSize.m_baseResourceDescriptors[0].m_size);
                            mpAllocatorInfo[liNextSlot].mVideoMemInfo.miCurrUsed = static_cast<s32>(lVideoUsage.muAllocated);
                            mpAllocatorInfo[liNextSlot].mVideoMemInfo.miSize =
                                static_cast<s32>(lSize.m_baseResourceDescriptors[2].m_size);
                        }
                    }
                    ++liNextSlot;
                }

                // ARTIST eases and raises both peaks of rows 0-23 (its countdown loop starts at 24).
                for (liIndex = 0; liIndex < 24; ++liIndex)
                {
                    mpAllocatorInfo[liIndex].mMainMemInfo.mfColInterp -= 0.1f;                   // 0x82004014
                    if (mpAllocatorInfo[liIndex].mMainMemInfo.mfColInterp < 0.0f)                // 0x82001CC0
                        mpAllocatorInfo[liIndex].mMainMemInfo.mfColInterp = 0.0f;
                    mpAllocatorInfo[liIndex].mMainMemInfo.UpdateMax();
                    mpAllocatorInfo[liIndex].mVideoMemInfo.mfColInterp -= 0.1f;                  // 0x82004014
                    if (mpAllocatorInfo[liIndex].mVideoMemInfo.mfColInterp < 0.0f)
                        mpAllocatorInfo[liIndex].mVideoMemInfo.mfColInterp = 0.0f;
                    mpAllocatorInfo[liIndex].mVideoMemInfo.UpdateMax();
                }
            }
        }

        miGameDataSlotsUsed = static_cast<s32>(mpModule->mGameDataEventSlotPool.GetNumUsed());
        miGameDataSlotsFree = static_cast<s32>(mpModule->mGameDataEventSlotPool.GetNumFree());
    }

    // X360 0x82662008; DecFIGS BrnResourceDebugComponent.cpp:65 (virtual void RenderHUD(Debug2DImmediateRender*)),
    // locals and statics on DWARF :71..:83. The underscore-prefixed names are the function-local statics:
    // ARTIST holds _lTextColour / _lBarBGColour0 / _lBarFGColour0 / _lBarBGColour1 / _lBarFGColour1 as .bss words
    // 0x82FFACF0 / ACEC / ACE8 / ACE4 / ACE0 behind one guard word 0x82FFACF4 (bits 0..4, set at 0x82662058..), and
    // _lafXStarts / _lfYStart / _lfTextSize as the .data words 0x82F2C888..0x82F2C8A8 / 0x82F2C8AC / 0x82F2C8B0.
    void DebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRenderer)
    {
        CgsDev::DebugComponent::RenderHUD(lpRenderer);
        if (mbShowHud && mpAllocatorInfo != 0)
        {
            static CgsDev::RGBA _lTextColour(255, 255, 255, 255);
            static CgsDev::RGBA _lBarBGColour0(100, 200, 100, 75);
            static CgsDev::RGBA _lBarFGColour0(200, 200, 200, 75);
            static CgsDev::RGBA _lBarBGColour1(200, 50, 50, 150);
            static CgsDev::RGBA _lBarFGColour1(200, 100, 100, 75);
            // The .data initialisers, read from the image.
            static f32 _lfYStart = 40.0f;                                                    // 0x82F2C8AC
            static f32 _lafXStarts[9] = {
                75.0f,   // 0x82F2C888
                250.0f,   // 0x82F2C88C
                350.0f,   // 0x82F2C890
                450.0f,   // 0x82F2C894
                550.0f,   // 0x82F2C898
                650.0f,   // 0x82F2C89C
                750.0f,   // 0x82F2C8A0
                850.0f,   // 0x82F2C8A4
                950.0f    // 0x82F2C8A8
            };
            static f32 _lfTextSize = 12.0f;                                                  // 0x82F2C8B0

            f32 lfYPos = _lfYStart;
            lpRenderer->DrawText("Name", _lafXStarts[0], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("Type", _lafXStarts[1], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("MM Size", _lafXStarts[2], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("MM Curr Used", _lafXStarts[3], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("MM Max Used", _lafXStarts[4], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("VM Size", _lafXStarts[5], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("VM Curr Used", _lafXStarts[6], lfYPos, _lfTextSize + 2.0f, _lTextColour);
            lpRenderer->DrawText("VM Max Used", _lafXStarts[7], lfYPos, _lfTextSize + 2.0f, _lTextColour);

            lfYPos += _lfTextSize + 5.0f;                                                    // 5.0 at 0x8200426C
            for (s32 liIndex = 0; liIndex < KI_ALLOCATOR_STATS_ROW_COUNT; ++liIndex)
            {
                if (mpAllocatorInfo[liIndex].macName[0] != 0)
                {
                    lpRenderer->DrawText(mpAllocatorInfo[liIndex].macName, _lafXStarts[0], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawText(KAPC_ALLOCATOR_TYPE_NAMES[mpAllocatorInfo[liIndex].meAllocatorType],
                                         _lafXStarts[1], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mMainMemInfo.miSize, _lafXStarts[2], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mMainMemInfo.miCurrUsed, _lafXStarts[3], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mMainMemInfo.miMaxUsed, _lafXStarts[4], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mVideoMemInfo.miSize, _lafXStarts[5], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mVideoMemInfo.miCurrUsed, _lafXStarts[6], lfYPos, _lfTextSize, _lTextColour);
                    lpRenderer->DrawDataSize(mpAllocatorInfo[liIndex].mVideoMemInfo.miMaxUsed, _lafXStarts[7], lfYPos, _lfTextSize, _lTextColour);

                    lfYPos += _lfTextSize + 2.0f;
                    if (mpAllocatorInfo[liIndex].mMainMemInfo.miSize > 0)
                    {
                        lpRenderer->DrawHorizontalBar(
                            Vector2(_lafXStarts[4] - 10.0f, lfYPos + _lfTextSize), Vector2(_lafXStarts[3], lfYPos),  // 10.0 at 0x82004A20
                            static_cast<f32>(mpAllocatorInfo[liIndex].mMainMemInfo.miCurrUsed),
                            static_cast<f32>(mpAllocatorInfo[liIndex].mMainMemInfo.miSize),
                            _lBarFGColour0, _lBarBGColour0);
                        lpRenderer->DrawHorizontalBar(
                            Vector2(_lafXStarts[5] - 10.0f, lfYPos + _lfTextSize), Vector2(_lafXStarts[4], lfYPos),  // 10.0 at 0x82004A20
                            static_cast<f32>(mpAllocatorInfo[liIndex].mMainMemInfo.miMaxUsed),
                            static_cast<f32>(mpAllocatorInfo[liIndex].mMainMemInfo.miSize),
                            InterpolateColours(_lBarFGColour0, _lBarFGColour1, 1.0f - mpAllocatorInfo[liIndex].mMainMemInfo.mfColInterp),
                            InterpolateColours(_lBarBGColour0, _lBarBGColour1, 1.0f - mpAllocatorInfo[liIndex].mMainMemInfo.mfColInterp));
                    }
                    if (mpAllocatorInfo[liIndex].mVideoMemInfo.miSize > 0)
                    {
                        lpRenderer->DrawHorizontalBar(
                            Vector2(_lafXStarts[7] - 10.0f, lfYPos + _lfTextSize), Vector2(_lafXStarts[6], lfYPos),  // 10.0 at 0x82004A20
                            static_cast<f32>(mpAllocatorInfo[liIndex].mVideoMemInfo.miCurrUsed),
                            static_cast<f32>(mpAllocatorInfo[liIndex].mVideoMemInfo.miSize),
                            _lBarFGColour0, _lBarBGColour0);
                        lpRenderer->DrawHorizontalBar(
                            Vector2(_lafXStarts[8] - 10.0f, lfYPos + _lfTextSize), Vector2(_lafXStarts[7], lfYPos),  // 10.0 at 0x82004A20
                            static_cast<f32>(mpAllocatorInfo[liIndex].mVideoMemInfo.miMaxUsed),
                            static_cast<f32>(mpAllocatorInfo[liIndex].mVideoMemInfo.miSize),
                            InterpolateColours(_lBarFGColour0, _lBarFGColour1, 1.0f - mpAllocatorInfo[liIndex].mVideoMemInfo.mfColInterp),
                            InterpolateColours(_lBarBGColour0, _lBarBGColour1, 1.0f - mpAllocatorInfo[liIndex].mVideoMemInfo.mfColInterp));
                    }
                    lfYPos += _lfTextSize + 2.0f;
                }
            }
        }
    }

    // X360 GameDataModule::Construct @0x82671E48-0x82671E74; DecFIGS
    // BrnResource::DebugComponent::Construct @0x7CC378. The X360 inlines
    // the base Construct and these member stores at the embedded member.
    void DebugComponent::Construct(GameDataModule* lpModule, rw::IResourceAllocator* lpAllocator)
    {
        // PS3 BrnResource::DebugComponent::Construct (DecFIGS 0x7CC378) first calls the base class's Construct();
        // ARTIST's inlined copy in GameDataModule::Construct calls its X360 form, the ICF-folded bare body
        // 0x8284CB38 (GameTalk::Construct 0x82837674 reaches the same fold), at 0x82671E54.
        CgsDev::DebugComponent::Construct();
        mpModule = lpModule;
        mbShowHud = true;
        mpAllocatorInfo = 0;
        miGameDataSlotsUsed = 0;
        miGameDataSlotsFree = 0;
        mpAllocator = lpAllocator;
    }

    // X360 0x826626A8; DecFIGS 0x7D94F8. ARTIST calls the bool, int,
    // read-only operations in this exact order and continues after the
    // non-fatal module assertion.
    void DebugComponent::OnActivate()
    {
        if (mpModule == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStrStream << "No module\n";
            CgsDev::Assert::FireAssert(
                CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\Resource/BrnResourceDebugComponent.cpp",
                313)); // ARTIST 0x82662734
            CgsDev::Assert::EndAssert();
        }

        RegisterVariable(&mbShowHud, "Show HUD");
        RegisterVariable(&miGameDataSlotsUsed, "Slots Used");
        SetReadOnly(&miGameDataSlotsUsed, true);
        RegisterVariable(&miGameDataSlotsFree, "Slots Free");
        SetReadOnly(&miGameDataSlotsFree, true);
    }

    namespace
    {
        // Round a non-negative interpolated channel to the nearest integer the way the X360
        // does: add 0.5 then truncate toward zero (fctidz), and keep it in [0,255].
        u8 RoundChannel(f64 lfChannel)
        {
            const s32 liRounded = static_cast<s32>(lfChannel + 0.5);
            return static_cast<u8>(liRounded);
        }

        // Linearly interpolate one 8-bit channel: chT * factor + ch0 * (1 - factor).
        u8 LerpChannel(u8 lu8ChannelT, u8 lu8Channel0, f32 lfFactor)
        {
            const f64 lfFactorT = static_cast<f64>(lfFactor);
            const f64 lfFactor0 = 1.0 - lfFactorT;
            const f64 lfResult =
                static_cast<f64>(lu8ChannelT) * lfFactorT +
                static_cast<f64>(lu8Channel0) * lfFactor0;
            return RoundChannel(lfResult);
        }
    }

    CgsDev::RGBA DebugComponent::InterpolateColours(CgsDev::RGBA lColourT, CgsDev::RGBA lColour0, f32 lfFactor)
    {
        const u8 lu8AlphaT = lColourT.GetAlpha();
        const u8 lu8BlueT  = lColourT.GetBlue();
        const u8 lu8GreenT = lColourT.GetGreen();
        const u8 lu8RedT   = lColourT.GetRed();

        const u8 lu8Alpha0 = lColour0.GetAlpha();
        const u8 lu8Blue0  = lColour0.GetBlue();
        const u8 lu8Green0 = lColour0.GetGreen();
        const u8 lu8Red0   = lColour0.GetRed();

        const u8 lu8Alpha = LerpChannel(lu8AlphaT, lu8Alpha0, lfFactor);
        const u8 lu8Blue  = LerpChannel(lu8BlueT,  lu8Blue0,  lfFactor);
        const u8 lu8Green = LerpChannel(lu8GreenT, lu8Green0, lfFactor);
        const u8 lu8Red   = LerpChannel(lu8RedT,   lu8Red0,   lfFactor);

        // The Xenon word packs red in the low byte (rw::RGBA's constructor):
        return CgsDev::RGBA(lu8Red,
                            lu8Green,
                            lu8Blue, lu8Alpha);
    }
}
