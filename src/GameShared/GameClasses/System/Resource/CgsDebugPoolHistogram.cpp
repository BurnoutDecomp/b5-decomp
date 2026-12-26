#include "GameShared/GameClasses/System/Resource/CgsDebugPoolHistogram.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include <cstring>

namespace CgsResource
{
    // ARTIST820F7158: descending reference-count thresholds, not byte sizes.
    const s32 KAI_HISTOGRAMCOUNTS[KI_NUMHISTOGRAMCOUNTS] =
    {
        35, 31, 27, 23, 20, 17, 14, 12, 10, 8, 5, 4, 3, 2, 1,
    };

    // ARTIST828D9ED0. The original Prepare parameters occupy f1/f2 and
    // argument slots r4/r5; the pool-name pointer and flags are in r6/r7.
    void DebugPoolHistogram::Reset(const Pool* lpPool)
    {
        CgsDev::DebugUI::Window::Prepare(200.0f, 250.0f, lpPool->GetName(), KX_FLAGNORMAL);
        mpPool = lpPool;
    }

    // ARTIST828E3BF0, including the DrawBar argument setup in r3..r6/f1.
    void DebugPoolHistogram::Render(CgsDev::Debug2DImmediateRender* lpRender)
    {
        CgsDev::DebugUI::Window::Render(lpRender);
        if (mpPool)
        {
            char lacText[256];
            CgsCore::SPrintf(lacText, sizeof(lacText), "x<%d", 1);
            DrawBar(lpRender, lacText, KI_NUMHISTOGRAMCOUNTS, 5.0f);
            f32 lfY = 18.0f;
            for (s32 liIndex = KI_NUMHISTOGRAMCOUNTS - 1; liIndex >= 1; --liIndex)
            {
                CgsCore::SPrintf(lacText, sizeof(lacText), "%d<=x<%d",
                                KAI_HISTOGRAMCOUNTS[liIndex], KAI_HISTOGRAMCOUNTS[liIndex - 1]);
                DrawBar(lpRender, lacText, liIndex, lfY);
                lfY += 13.0f;
            }
            CgsCore::SPrintf(lacText, sizeof(lacText), "x>=%d", 35);
            DrawBar(lpRender, lacText, 0, lfY);
        }
    }

    // ARTIST 0x828E3D00. DWARF CgsDebugPoolHistogram.cpp:75 (_compile/CgsSystemUnity.cpp:1897: liIndex and
    // liMemType at :89, luCurrentSize / luResourceSize at :105 / :106). The base Update is the empty body folded at
    // 0x8284CB38. ARTIST reloads the pool, the entry and the reference count for each lane of the descriptor loop
    // (0x828E3DF4..0x828E3E84), so none is cached in a local.
    void DebugPoolHistogram::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        CgsDev::DebugUI::Window::Update(lfTimeStep, leEvent);
        if (mpPool)
        {
            std::memset(mauValues, 0, sizeof(mauValues));
            // The original clears all six descriptor words, including alignment.
            std::memset(&mSaved, 0, sizeof(mSaved));
            miMaxResources = mpPool->muMaxResources;
            miLoadedResources = 0;
            s32 liIndex;
            s32 liMemType;
            for (liIndex = 0; liIndex < miMaxResources; ++liIndex)
            {
                if ((mpPool->mpx8ResourceStatuses[liIndex] & 2u) != 0)
                {
                    ++miLoadedResources;
                    AddToCount(mpPool->mpiResourceRefCounts[liIndex]);
                    if (mpPool->mpiResourceRefCounts[liIndex] > 1)
                    {
                        for (liMemType = 0; liMemType < BasePool::KI_NUM_TYPES; ++liMemType)
                        {
                            uint32_t luCurrentSize = mSaved.GetBaseResourceDescriptor(liMemType).GetSize();
                            uint32_t luResourceSize = mpPool->mpResourceEntries[liIndex].mResourceDescriptor.GetBaseResourceDescriptor(liMemType).GetSize();
                            mSaved.GetBaseResourceDescriptor(liMemType).SetSize(
                                luCurrentSize + luResourceSize * (mpPool->mpiResourceRefCounts[liIndex] - 1));
                        }
                    }
                }
            }
        }
    }

    // DWARF CgsDebugPoolHistogram.cpp:116 (parameter liRefCountValue, local liIndex :118); ARTIST expands it
    // at its one call site (0x828E3DC0..0x828E3DF0) and keeps no out-of-line copy. The PS3 body walks the
    // thresholds from the table's start and counts into the 16th bucket when no threshold fits.
    void DebugPoolHistogram::AddToCount(s32 liRefCountValue)
    {
        s32 liIndex;
        for (liIndex = 0; liIndex < KI_NUMHISTOGRAMCOUNTS; ++liIndex)
        {
            if (liRefCountValue >= KAI_HISTOGRAMCOUNTS[liIndex])
            {
                ++mauValues[liIndex];
                return;
            }
        }
        ++mauValues[liIndex];   // no threshold fits: the 16th bucket
    }

    // ARTIST 0x828D9F28. DWARF CgsDebugPoolHistogram.cpp:133 lfOffset, :139 lfWidth, :140 lacValue. ARTIST reads
    // the 60.0f offset from the .data word 0x82F34724 at each of its three uses (0x828D9FBC, 0x828DA004,
    // 0x828DA03C), so lfOffset is a function-scope static, not a literal.
    void DebugPoolHistogram::DrawBar(CgsDev::Debug2DImmediateRender* lp2dRender, char* lpcText,
                                     s32 liIndex, f32 lfY)
    {
        static f32 lfOffset = 60.0f;   // the .data word 0x82F34724 holds 60.0f
        lp2dRender->DrawText(lpcText, GetX() + 5.0f /* 0x8200426C */, lfY + GetY(), 10.0f /* 0x82004A20 */, rw::RGBA(0, 0, 0, 255));
        if (miLoadedResources > 0)
        {
            f32 lfWidth = static_cast<f32>(mauValues[liIndex]) / static_cast<f32>(miLoadedResources);
            lfWidth *= (GetWidth() - lfOffset) - 5.0f /* 0x8200426C */;
            char lacValue[32];
            CgsCore::SPrintf(lacValue, sizeof(lacValue), "%d", mauValues[liIndex]);
            lp2dRender->DrawBox(GetX() + lfOffset, GetY() + lfY,
                                (GetX() + lfOffset) + lfWidth, (GetY() + lfY) + 11.0f /* 0x8207B96C */, rw::RGBA(255, 0, 0, 255));
            lp2dRender->DrawText(lacValue, (GetX() + lfOffset) + 2.0f,
                                 (lfY + GetY()) + 0.5f, 10.0f, rw::RGBA(0, 0, 0, 136));
        }
    }
}
