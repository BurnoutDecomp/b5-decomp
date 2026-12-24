#include "GameShared/GameClasses/System/Resource/CgsResourceDebugPoolTypeList.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace CgsResource
{
    const char* KAPC_POOLTYPELISTMODENAMES[E_POOLTYPELISTMODE_COUNT] =
    {
        "Raw", "Detailed", "Summary",
    };



    // ARTIST828DABC8: title is the pool's name; seven category entries,
    // including the COUNT slot, are cleared byte-for-byte after construction.
    void DebugPoolTypeList::Reset(const Pool* lpPool, const PoolModule* lpPoolModule,
                                  EPoolTypeListMode leMode)
    {
        CgsDev::DebugUI::Window::Prepare(100.0f, 100.0f, lpPool->GetName(), KX_FLAGNORMAL);
        mpPool = lpPool;
        mpPoolModule = lpPoolModule;
        meMode = leMode;
        mfTransparency = 0.75f;
        miMaxResources = 0;
        miNumTypes = 0;
        std::memset(maCategories, 0, sizeof(maCategories));
    }

    void DebugPoolTypeList::SetMode(EPoolTypeListMode leMode)
    {
        meMode = leMode; //inlined store828F719C, console Window+0x484C
    }
    // ARTIST828EE9A8: round each loaded slot to its heap alignment before
    // accumulating descriptors; the category call is the original Type virtual.
    void DebugPoolTypeList::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        CgsDev::DebugUI::Window::Update(lfTimeStep, leEvent);
        if (mpPool)
        {
            miMaxResources = static_cast<s32>(mpPool->GetMaxResources());
            miNumTypes = 0;
            std::memset(maCategories, 0, sizeof(maCategories));
            // DWARF (CgsSystemUnity CU) locals lDescriptor :131, luSize :135, luHeapAlign :139 and no
            // entry local: the entry is re-read from the pool for each use (ARTIST 0x828EEABC..0x828EEAC8).
            for (s32 liIndex = 0; liIndex < miMaxResources; ++liIndex)
            {
                if ((mpPool->GetEntryStatusDirect(liIndex) & 2u) != 0)
                {
                    Entry::ResourceDescriptor lDescriptor = mpPool->GetEntryDirect(liIndex)->mResourceDescriptor;
                    for (u32 luType = 0; luType < BasePool::KI_NUM_TYPES; ++luType)
                    {
                        u32 luSize = lDescriptor.m_baseResourceDescriptors[luType].m_size;
                        if (luSize != 0)
                        {
                            u32 luHeapAlign = mpPool->GetHeapAlignment(static_cast<s32>(luType));
                            lDescriptor.m_baseResourceDescriptors[luType].m_size =
                                (luSize + luHeapAlign - 1u) & ~(luHeapAlign - 1u);
                        }
                    }
                    AddReferenceToType(mpPool->GetEntryDirect(liIndex)->mpResourceType->GetCachedId(), lDescriptor);
                    AddReferenceToCategory(mpPool->GetEntryDirect(liIndex)->mpResourceType->GetDebugResourceCategory(),
                                           lDescriptor);
                }
            }
            std::qsort(maTypes, static_cast<size_t>(miNumTypes), sizeof(TypeEntry), SortTypesByName);
            for (u32 luType = 0; luType < BasePool::KI_NUM_TYPES; ++luType)
            {
                mPoolDescriptor.m_baseResourceDescriptors[luType].m_size =
                    mpPool->maHeaps[luType].GetTotalSizeBytes();
            }
        }
    }

    // ARTIST828E4260; the registry is searched by id and null/missing names
    // fall back to NoName. Existing types still accumulate after the table fills.
    void DebugPoolTypeList::AddReferenceToType(u32 luTypeId, const Entry::ResourceDescriptor& lrSize)
    {
        s32 liIndex;                                                                     // DWARF :171
        for (liIndex = 0; liIndex < miNumTypes; ++liIndex)
        {
            if (maTypes[liIndex].muTypeId == luTypeId)
            {
                ++maTypes[liIndex].miCount;
                maTypes[liIndex].mSize += lrSize;
                return;
            }
        }
        if (miNumTypes >= KI_NUMTYPES)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)
            {
                *CgsDev::Log::gpDebugPrint <<
                    "Warning: Too many types found to display accurate stats in TypeList debug component\n";
            }
            return;
        }
        maTypes[miNumTypes].muTypeId = luTypeId;
        maTypes[miNumTypes].miCount = 1;
        maTypes[miNumTypes].mpcTypeName = mpPoolModule->DebugGetTypeName(luTypeId);
        maTypes[miNumTypes].mSize = lrSize;
        ++miNumTypes;
    }

    // Inlined at ARTIST828EEADC..828EEAF8; DecFIGS names the category helper.
    void DebugPoolTypeList::AddReferenceToCategory(EDebugResourceCategory leCategory,
                                                  const Entry::ResourceDescriptor& lSize)
    {
        // DWARF (CgsSystemUnity CU): no local, only BaseResourceDescriptors::operator+= inlined.
        maCategories[leCategory].mSize += lSize;
        ++maCategories[leCategory].miCount;
    }

    // ARTIST828DAC38 compares unsigned bytes and returns their actual difference.
    s32 DebugPoolTypeList::SortTypesByName(const void* lpData0, const void* lpData1)
    {
        // DWARF CgsResourceDebugPoolTypeList.cpp: no locals and no calls; ARTIST expands the CRT's strcmp
        // inline (0x828DAC38..0x828DAC64).
        return strcmp(static_cast<const TypeEntry*>(lpData0)->mpcTypeName,
                      static_cast<const TypeEntry*>(lpData1)->mpcTypeName);
    }
    // ARTIST828EE920. Invalid modes still render the base window only.
    void DebugPoolTypeList::Render(CgsDev::Debug2DImmediateRender* lpRender)
    {
        CgsDev::DebugUI::Window::Render(lpRender);
        if (mpPool)
        {
            switch (meMode)
            {
            case E_POOLTYPELISTMODE_RAW:
                RenderRaw(lpRender);
                break;
            case E_POOLTYPELISTMODE_PROGRAMMER:
                RenderProgrammer(lpRender);
                break;
            case E_POOLTYPELISTMODE_ARTIST:
                RenderArtist(lpRender);
                break;
            default:
                break;
            }
        }
    }

    // DecFIGS GetSizeString, inlined at ARTIST828E46C4..828E46EC and
    // the corresponding detailed/summary call sites. The components are unsigned.
    void DebugPoolTypeList::GetSizeString(u32 luBytes, char* lpcBuffer)
    {
        // DWARF CgsDebugPoolTypeList.cpp:218..220 luMB / luKB / luB; the arithmetic is ARTIST 0x828E46C4..0x828E46EC
        // (srwi 20; slwi/subf/srwi 10; slwi/add/slwi/subf), the form BrnResourceAllocator's reports use too.
        u32 luMB = luBytes / (1024 * 1024);
        u32 luKB = (luBytes - luMB * 1024 * 1024) / 1024;
        u32 luB = luBytes - (luMB * 1024 + luKB) * 1024;
        std::sprintf(lpcBuffer, "%uMB %uKB %uB", luMB, luKB, luB);
    }

    // ARTIST828E43E8. DWARF CgsDebugPoolTypeList.cpp:228..265: the column positions are the function-local statics
    // KF_NAMECOLUMNX..KF_TOTALX (not const: ARTIST guards their dynamic initialisation with the bit word @0x830EA8D8
    // and reloads them from 0x830EA8B8..0x830EA8D4 at each use) and KF_TEXTSIZE (.data 0x82F34734 = 14.0f, loaded at
    // every DrawText). Raw uses all three descriptor lanes.
    void DebugPoolTypeList::RenderRaw(CgsDev::Debug2DImmediateRender* lp2dRender)
    {
        f32 lfLineX;
        f32 lfLineY;
        s32 liMemType;
        u32 luSize;
        u32 luPoolSize;
        f32 lfPercent;
        char lacText[512];
        char lacSizeString[128];
        f32 lfSeperator0Y;
        f32 lfSeperator1Y;
        static f32 KF_NAMECOLUMNX = 0.0f;
        static f32 KF_MEM0SIZEX = KF_NAMECOLUMNX + 250.0f;           // 0x82004A24
        static f32 KF_MEM0PERCENTX = KF_MEM0SIZEX + 110.0f;          // 0x820199F8
        static f32 KF_MEM1SIZEX = KF_MEM0PERCENTX + 50.0f;           // 0x820138DC
        static f32 KF_MEM1PERCENTX = KF_MEM1SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_MEM2SIZEX = KF_MEM1PERCENTX + 50.0f;   // 0x820138DC
        static f32 KF_MEM2PERCENTX = KF_MEM2SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_TOTALX = KF_MEM2PERCENTX + 60.0f;              // 0x82004C6C
        static f32 KF_TEXTSIZE = 14.0f;                              // 0x82F34734
        f32 lacSizePositions[3] = { KF_MEM0SIZEX, KF_MEM1SIZEX, KF_MEM2SIZEX };
        f32 lacPercentPositions[3] = { KF_MEM0PERCENTX, KF_MEM1PERCENTX, KF_MEM2PERCENTX };
        u32 lauTotals[3] = { 0, 0, 0 };
        lfLineX = GetX();
        lfLineY = GetY() + 5.0f;   // 0x8200426C
        lp2dRender->DrawText("NAME", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("MAIN MEM", KF_MEM0SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("GRSYS(PS3/X360)", KF_MEM1SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("GRLOCAL(PS3 ONLY)", KF_MEM2SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lfLineY += 15.0f;   // 0x820047C4
        lfSeperator0Y = lfLineY;
        lfLineY += 4.0f;    // 0x82004EF4
        for (s32 liIndex = 0; liIndex < miNumTypes; ++liIndex)
        {
            CgsCore::SPrintf(lacText, sizeof(lacText), "%s(%d)", maTypes[liIndex].mpcTypeName, maTypes[liIndex].miCount);
            lp2dRender->DrawText(lacText, KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            for (liMemType = 0; liMemType < 3; ++liMemType)
            {
                luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
                luSize = maTypes[liIndex].mSize.m_baseResourceDescriptors[liMemType].m_size;
                if (luPoolSize != 0)
                {
                    GetSizeString(luSize, lacSizeString);
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                    lp2dRender->DrawText(lacText, lacSizePositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                    lp2dRender->DrawText(lacText, lacPercentPositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lauTotals[liMemType] += luSize;
                }
            }
            lfLineY += 15.0f;   // 0x820047C4
        }
        lfSeperator1Y = lfLineY;
        lfLineY += 4.0f;   // 0x82004EF4
        lp2dRender->DrawText("TOTAL", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        for (liMemType = 0; liMemType < 3; ++liMemType)
        {
            luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
            if (luPoolSize == 0)
            {
                lp2dRender->DrawText("0MB", lacSizePositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                lp2dRender->DrawText("0%", lacPercentPositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            }
            else
            {
                luSize = lauTotals[liMemType];
                GetSizeString(luSize, lacSizeString);
                CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                lp2dRender->DrawText(lacText, lacSizePositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                lp2dRender->DrawText(lacText, lacPercentPositions[liMemType] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            }
        }
        lfLineY += 20.0f;   // 0x820054CC
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator0Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator0Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator1Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator1Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270 = 3.0f
        lp2dRender->DrawLine(Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        lp2dRender->DrawLine(Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        SetSize(KF_TOTALX, lfLineY - GetY());
    }

    // ARTIST828E4AF8. DWARF CgsDebugPoolTypeList.cpp:337..383, the same layout as RenderRaw (its own statics at
    // 0x830EA8E0..0x830EA8F4 and KF_TEXTSIZE @0x82F34738) with the three columns mapped through laiMemTypeMap.
    void DebugPoolTypeList::RenderProgrammer(CgsDev::Debug2DImmediateRender* lp2dRender)
    {
        f32 lfLineX;
        f32 lfLineY;
        s32 liMemType;
        s32 liMemTypeIndex;
        u32 luSize;
        u32 luPoolSize;
        f32 lfPercent;
        char lacText[512];
        char lacSizeString[128];
        f32 lfSeperator0Y;
        f32 lfSeperator1Y;
        static f32 KF_NAMECOLUMNX = 0.0f;
        static f32 KF_MEM0SIZEX = KF_NAMECOLUMNX + 250.0f;           // 0x82004A24
        static f32 KF_MEM0PERCENTX = KF_MEM0SIZEX + 110.0f;          // 0x820199F8
        static f32 KF_MEM1SIZEX = KF_MEM0PERCENTX + 50.0f;           // 0x820138DC
        static f32 KF_MEM1PERCENTX = KF_MEM1SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_MEM2SIZEX = KF_MEM1PERCENTX + 50.0f;   // 0x820138DC
        static f32 KF_MEM2PERCENTX = KF_MEM2SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_TOTALX = KF_MEM2PERCENTX + 60.0f;              // 0x82004C6C
        static f32 KF_TEXTSIZE = 14.0f;                              // 0x82F34738
        f32 lacSizePositions[3] = { KF_MEM0SIZEX, KF_MEM1SIZEX, KF_MEM2SIZEX };
        f32 lacPercentPositions[3] = { KF_MEM0PERCENTX, KF_MEM1PERCENTX, KF_MEM2PERCENTX };
        u32 lauTotals[3] = { 0, 0, 0 };
        s32 laiMemTypeMap[3] = { 0, 1, E_MEMCAT_INVALID };
        lfLineX = GetX();
        lfLineY = GetY() + 5.0f;   // 0x8200426C
        lp2dRender->DrawText("NAME", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("MAIN MEM", KF_MEM0SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("VIDEO", KF_MEM1SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("GRSYS(PS3 ONLY)", KF_MEM2SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lfLineY += 15.0f;   // 0x820047C4
        lfSeperator0Y = lfLineY;
        lfLineY += 4.0f;    // 0x82004EF4
        for (s32 liIndex = 0; liIndex < miNumTypes; ++liIndex)
        {
            CgsCore::SPrintf(lacText, sizeof(lacText), "%s(%d)", maTypes[liIndex].mpcTypeName, maTypes[liIndex].miCount);
            lp2dRender->DrawText(lacText, KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            for (liMemTypeIndex = 0; liMemTypeIndex < 3; ++liMemTypeIndex)
            {
                liMemType = laiMemTypeMap[liMemTypeIndex];
                if (liMemType != E_MEMCAT_INVALID)
                {
                    luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
                    luSize = maTypes[liIndex].mSize.m_baseResourceDescriptors[liMemType].m_size;
                    if (luPoolSize != 0)
                    {
                        GetSizeString(luSize, lacSizeString);
                        CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                        lp2dRender->DrawText(lacText, lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                        lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                        CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                        lp2dRender->DrawText(lacText, lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                        lauTotals[liMemType] += luSize;
                    }
                }
            }
            lfLineY += 15.0f;   // 0x820047C4
        }
        lfSeperator1Y = lfLineY;
        lfLineY += 4.0f;   // 0x82004EF4
        lp2dRender->DrawText("TOTAL", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        for (liMemTypeIndex = 0; liMemTypeIndex < 3; ++liMemTypeIndex)
        {
            liMemType = laiMemTypeMap[liMemTypeIndex];
            if (liMemType == E_MEMCAT_INVALID)
            {
                lp2dRender->DrawText("0MB", lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                lp2dRender->DrawText("0%", lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            }
            else
            {
                luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
                if (luPoolSize == 0)
                {
                    lp2dRender->DrawText("0MB", lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lp2dRender->DrawText("0%", lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                }
                else
                {
                    luSize = lauTotals[liMemType];
                    GetSizeString(luSize, lacSizeString);
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                    lp2dRender->DrawText(lacText, lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                    lp2dRender->DrawText(lacText, lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                }
            }
        }
        lfLineY += 20.0f;   // 0x820054CC
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator0Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator0Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator1Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator1Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270 = 3.0f
        lp2dRender->DrawLine(Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        lp2dRender->DrawLine(Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        SetSize(KF_TOTALX, lfLineY - GetY());
    }

    // ARTIST828E5280 and raw category-name table 0x82F340CC..0x82F340E4. DWARF CgsDebugPoolTypeList.cpp:470..516,
    // the RenderProgrammer layout (statics 0x830EA8F8..0x830EA91C, KF_TEXTSIZE @0x82F3473C) with one row per resource
    // category and a bar per column (rw::RGBA(0,180,0,128) 0x8000B400 / rw::RGBA(100,0,100,128) 0x80640064).
    void DebugPoolTypeList::RenderArtist(CgsDev::Debug2DImmediateRender* lp2dRender)
    {
        static const char* const KAPC_CATEGORY_NAMES[E_DEBUGRESOURCECATEGORY_COUNT] =
        {
            "Overhead", "Materials", "Mesh", "Texture", "Misc", "Debug",
        };
        f32 lfLineX;
        f32 lfLineY;
        s32 liMemType;
        s32 liMemTypeIndex;
        u32 luSize;
        u32 luPoolSize;
        f32 lfPercent;
        char lacText[512];
        char lacSizeString[128];
        f32 lfSeperator0Y;
        f32 lfSeperator1Y;
        static f32 KF_NAMECOLUMNX = 0.0f;
        static f32 KF_MEM0SIZEX = KF_NAMECOLUMNX + 250.0f;           // 0x82004A24
        static f32 KF_MEM0PERCENTX = KF_MEM0SIZEX + 110.0f;          // 0x820199F8
        static f32 KF_MEM1SIZEX = KF_MEM0PERCENTX + 50.0f;           // 0x820138DC
        static f32 KF_MEM1PERCENTX = KF_MEM1SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_MEM2SIZEX = KF_MEM1PERCENTX + 50.0f;   // 0x820138DC
        static f32 KF_MEM2PERCENTX = KF_MEM2SIZEX + 110.0f;   // 0x820199F8
        static f32 KF_TOTALX = KF_MEM2PERCENTX + 60.0f;              // 0x82004C6C
        static f32 KF_TEXTSIZE = 14.0f;                              // 0x82F3473C
        f32 lacSizePositions[3] = { KF_MEM0SIZEX, KF_MEM1SIZEX, KF_MEM2SIZEX };
        f32 lacPercentPositions[3] = { KF_MEM0PERCENTX, KF_MEM1PERCENTX, KF_MEM2PERCENTX };
        u32 lauTotals[3] = { 0, 0, 0 };
        s32 laiMemTypeMap[3] = { 0, 1, E_MEMCAT_INVALID };
        lfLineX = GetX();
        lfLineY = GetY() + 5.0f;   // 0x8200426C
        lp2dRender->DrawText("NAME", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("MAIN MEM", KF_MEM0SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("VIDEO", KF_MEM1SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lp2dRender->DrawText("GRSYS(PS3 ONLY)", KF_MEM2SIZEX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        lfLineY += 15.0f;   // 0x820047C4
        lfSeperator0Y = lfLineY;
        lfLineY += 4.0f;    // 0x82004EF4
        for (s32 liIndex = 0; liIndex < E_DEBUGRESOURCECATEGORY_COUNT; ++liIndex)
        {
            CgsCore::SPrintf(lacText, sizeof(lacText), "%s", KAPC_CATEGORY_NAMES[liIndex]);
            lp2dRender->DrawText(lacText, KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            for (liMemTypeIndex = 0; liMemTypeIndex < 3; ++liMemTypeIndex)
            {
                liMemType = laiMemTypeMap[liMemTypeIndex];
                if (liMemType != E_MEMCAT_INVALID)
                {
                    luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
                    luSize = maCategories[liIndex].mSize.m_baseResourceDescriptors[liMemType].m_size;
                    if (luPoolSize != 0)
                    {
                        GetSizeString(luSize, lacSizeString);
                        CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                        lp2dRender->DrawText(lacText, lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                        lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                        CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                        lp2dRender->DrawText(lacText, lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                        lp2dRender->DrawHorizontalBar(Vector2(lacSizePositions[liMemTypeIndex] + GetX(), lfLineY + 15.0f),   // 0x820047C4
                                                      Vector2((lacSizePositions[liMemTypeIndex] + GetX()) + 150.0f, lfLineY + 25.0f),   // 0x82006530 0x82004FD8
                                                      lfPercent, 100.0f, rw::RGBA(0, 180, 0, 128), rw::RGBA(100, 0, 100, 128));   // 0x820049E0
                        lauTotals[liMemType] += luSize;
                    }
                }
            }
            lfLineY += 30.0f;   // 0x82004F5C
        }
        lfSeperator1Y = lfLineY;
        lfLineY += 4.0f;   // 0x82004EF4
        lp2dRender->DrawText("TOTAL", KF_NAMECOLUMNX + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
        for (liMemTypeIndex = 0; liMemTypeIndex < 3; ++liMemTypeIndex)
        {
            liMemType = laiMemTypeMap[liMemTypeIndex];
            if (liMemType == E_MEMCAT_INVALID)
            {
                lp2dRender->DrawText("0MB", lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                lp2dRender->DrawText("0%", lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
            }
            else
            {
                luPoolSize = mPoolDescriptor.m_baseResourceDescriptors[liMemType].m_size;
                if (luPoolSize == 0)
                {
                    lp2dRender->DrawText("0MB", lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lp2dRender->DrawText("0%", lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                }
                else
                {
                    luSize = lauTotals[liMemType];
                    GetSizeString(luSize, lacSizeString);
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%s", lacSizeString);
                    lp2dRender->DrawText(lacText, lacSizePositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lfPercent = static_cast<f32>((static_cast<f64>(luSize) * 100.0) / static_cast<f64>(luPoolSize));   // 0x820FA198
                    CgsCore::SPrintf(lacText, sizeof(lacText), "%.2f%%", lfPercent);
                    lp2dRender->DrawText(lacText, lacPercentPositions[liMemTypeIndex] + lfLineX, lfLineY, KF_TEXTSIZE, rw::RGBA(0, 0, 0, 255));
                    lp2dRender->DrawHorizontalBar(Vector2(lacSizePositions[liMemTypeIndex] + GetX(), lfLineY + 15.0f),   // 0x820047C4
                                                  Vector2((lacSizePositions[liMemTypeIndex] + GetX()) + 150.0f, lfLineY + 25.0f),   // 0x82006530 0x82004FD8
                                                  lfPercent, 100.0f, rw::RGBA(0, 180, 0, 128), rw::RGBA(100, 0, 100, 128));   // 0x820049E0
                }
            }
        }
        lfLineY += 35.0f;   // 0x82009D58
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator0Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator0Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2(KF_NAMECOLUMNX + lfLineX, lfSeperator1Y),
                             Vector2((KF_TOTALX + lfLineX) - 4.0f, lfSeperator1Y), rw::RGBA(0, 0, 0, 255));   // 0x82004EF4
        lp2dRender->DrawLine(Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM0SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270 = 3.0f
        lp2dRender->DrawLine(Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM1SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        lp2dRender->DrawLine(Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, GetY()),   // 0x82004270
                             Vector2((KF_MEM2SIZEX + lfLineX) - 3.0f, lfLineY), rw::RGBA(0, 0, 0, 255));   // 0x82004270
        SetSize(KF_TOTALX, lfLineY - GetY());
    }
}
