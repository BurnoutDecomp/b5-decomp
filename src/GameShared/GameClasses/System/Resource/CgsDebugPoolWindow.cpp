#include "GameShared/GameClasses/System/Resource/CgsDebugPoolWindow.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "rw/core/stdc/util.h"   // rw::core::stdc::Min / Max (DWARF's call list of Update)
#include "rw/math/fpu/trig.h"     // rw::math::fpu::SinCos (CalculateColour)

#include <ppcintrinsics.h>
#include <cstring>

namespace CgsResource
{
    namespace
    {
        // The two inlined CgsStringUtils.h:65 copies in ARTIST828D9958.
        template<size_t N> void CopyHeapName(char (&destination)[N], const char* source)
        {
            const s32 length = static_cast<s32>(std::strlen(source));
            if (length >= static_cast<s32>(N))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::SimpleStrStream message;
                message << "String " << source
                        << " is too long. Buffer size = " << static_cast<s32>(N)
                        << ", string length = " << length << "\n";
                CgsDev::Assert::FireAssert(message.GetBuffer(),
                    CGS_ASSERT_LOCATION("..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h", 65));
                CgsDev::Assert::EndAssert();
            }
            std::strcpy(destination, source);
        }

    }

    void DebugPoolWindow::Reset(const Pool* lpPool)
    {
        mpPool = lpPool;
        miNumHeaps = 0;
        miSelectedHeap = 0;
        CgsDev::DebugUI::Window::Prepare(100.0f, 100.0f, lpPool->GetName(), KX_FLAGNORMAL);
        AddHeap(&lpPool->maHeaps[0], "Main Mem", "MM");
        AddHeap(&lpPool->maHeaps[1], "Physical Mem", "PY");
        SetSize(800.0f, 150.0f);
    }

    // ARTIST828D9958. Both named heaps are retained even when they are empty.
    void DebugPoolWindow::AddHeap(const Heap* lpHeap, const char* lpcName, const char* lpcShortName)
    {
        if (miNumHeaps >= 6)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Too many heaps in pool window\n",
                CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsDebugPoolWindow.cpp", 63));
            CgsDev::Assert::EndAssert();
        }
        HeapDisplayInfo& lrInfo = maHeaps[miNumHeaps++];
        lrInfo.muScroll = 0;
        lrInfo.mpHeap = const_cast<Heap*>(lpHeap); //DecFIGS declares the stored pointer non-const
        const u32 luTotalSize = lpHeap->GetTotalSizeBytes();
        lrInfo.muBytesPerSegment = luTotalSize < 0x2000000u
            ? (luTotalSize < 0x100000u ? 1024u : 0x8000u) : 0x100000u;
        CopyHeapName(lrInfo.macName, lpcName);
        CopyHeapName(lrInfo.macShortName, lpcShortName);
    }

    // ARTIST 0x828D9D10. DWARF CgsDebugPoolWindow.cpp:151 (_compile/CgsSystemUnity.cpp:2886: the call list
    // Min, Max, { :186 luToScroll, Max }, { :171 luToScroll, Max }, Max, Min). The base call is
    // Window::Update, an empty body folded at 0x8284CB38 (0x828D9D2C). The case groups follow ARTIST's code
    // order (cursor down, up, left, right, select, back); LEFT and RIGHT each carry their own luToScroll.
    void DebugPoolWindow::Update(f32 lfTimeStep, CgsDev::DebugUI::InputEvent leEvent)
    {
        using namespace CgsDev::DebugUI;
        CgsDev::DebugUI::Window::Update(lfTimeStep, leEvent);
        switch (leEvent)
        {
        case E_INPUTEVENT_CURSORDOWN:
            miSelectedHeap = rw::core::stdc::Min(miSelectedHeap + 1, miNumHeaps - 1);
            break;
        case E_INPUTEVENT_CURSORUP:
            miSelectedHeap = rw::core::stdc::Max(miSelectedHeap - 1, 0);
            break;
        case E_INPUTEVENT_CURSORLEFT:
        {
            // The page is the window width in 0.125f units (0x82004010), times the bytes per segment.
            uint32_t luToScroll = rw::core::stdc::Max(static_cast<uint32_t>(GetWidth() * 0.125f /* 0x82004010 */) * maHeaps[miSelectedHeap].muBytesPerSegment,
                                                      maHeaps[miSelectedHeap].muBytesPerSegment);
            if (maHeaps[miSelectedHeap].muScroll >= luToScroll)
            {
                maHeaps[miSelectedHeap].muScroll -= luToScroll;
            }
            else
            {
                maHeaps[miSelectedHeap].muScroll = 0;
            }
            break;
        }
        case E_INPUTEVENT_CURSORRIGHT:
        {
            uint32_t luToScroll = rw::core::stdc::Max(static_cast<uint32_t>(GetWidth() * 0.125f /* 0x82004010 */) * maHeaps[miSelectedHeap].muBytesPerSegment,
                                                      maHeaps[miSelectedHeap].muBytesPerSegment);
            maHeaps[miSelectedHeap].muScroll += luToScroll;
            break;
        }
        case E_INPUTEVENT_SELECT:
            maHeaps[miSelectedHeap].muBytesPerSegment = rw::core::stdc::Max(maHeaps[miSelectedHeap].muBytesPerSegment >> 1, 1u);
            break;
        case E_INPUTEVENT_BACK:
            maHeaps[miSelectedHeap].muBytesPerSegment = rw::core::stdc::Min(maHeaps[miSelectedHeap].muBytesPerSegment * 2, 0x20000000u);
            break;
        default:
            break;
        }
    }

    // ARTIST 0x828E3AE8. DWARF CgsDebugPoolWindow.cpp:365 lfRed / lfBlue / lfGreen and :366 luRed / luBlue /
    // luGreen. Gradient <= 0.5 is the first arm (ARTIST falls through into it, 0x828E3B20: red = sin, blue = cos,
    // green 0), above it the second arm (0x828E3B4C: green = sin, red = cos, blue 0), the angle in [0, pi / 2]
    // either way. The colour bytes are float -> uint8_t casts of `v * 255.0f + 0.5f` (fctidz, stfd, lbz of the
    // low byte, 0x828E3B94..0x828E3BB8); the word is RGBA(red, green, blue, 255) (0xFF alpha in the top byte).
    CgsDev::RGBA DebugPoolWindow::CalculateColour(f32 lfGradient)
    {
        f32 lfRed;
        f32 lfBlue;
        f32 lfGreen;
        u8 luRed;
        u8 luBlue;
        u8 luGreen;
        if (lfGradient <= 0.5f)
        {
            rw::math::fpu::SinCos<f32>(lfGradient * 3.1415927410125732421875f /* 0x820F6FF0 */, lfRed, lfBlue);
            lfGreen = 0.0f;
        }
        else
        {
            rw::math::fpu::SinCos<f32>((lfGradient - 0.5f) * 3.1415927410125732421875f /* 0x820F6FF0 */, lfGreen, lfRed);
            lfBlue = 0.0f;
        }
        luRed = static_cast<u8>(lfRed * 255.0f /* 0x82010C20 */ + 0.5f);
        luGreen = static_cast<u8>(lfGreen * 255.0f /* 0x82010C20 */ + 0.5f);
        luBlue = static_cast<u8>(lfBlue * 255.0f /* 0x82010C20 */ + 0.5f);
        return CgsDev::RGBA(luRed, luGreen, luBlue, 255);
    }

    // DecFIGS CgsDebugPoolWindow.cpp:387; inlined throughout ARTIST828F7250.
    void DebugPoolWindow::AddTextLine(CgsDev::Debug2DImmediateRender* lpRender, char* lpcText,
                                      CgsDev::RGBA lColour)
    {
        lpRender->DrawText(lpcText, GetX() + 2.0f, mrTextDrawPos, 14.0f, lColour);
        mrTextDrawPos += 15.0f;
    }

    // ARTIST828F7250. The resource/selection lines precede the validity test;
    // only the selected heap statistics and all-heap map are conditional on it.
    void DebugPoolWindow::Render(CgsDev::Debug2DImmediateRender* lpRender)
    {
        CgsDev::DebugUI::Window::Render(lpRender);
        mrTextDrawPos = GetY();
        char lacText[1024];
        const s32 liFreeResources = mpPool->muNumFreeResources;
        const s32 liUsedResources = static_cast<s32>(mpPool->GetMaxResources()) - liFreeResources;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Resources: %d used, %d free",
                        liUsedResources, liFreeResources);
        AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
        CgsCore::SPrintf(lacText, sizeof(lacText), "DefragMode: SrcCopy, MM_LO");
        AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
        mrTextDrawPos += 2.0f;
        CgsCore::SPrintf(lacText, sizeof(lacText), "Selected Heap: %s", maHeaps[miSelectedHeap].macName);
        AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
        CgsCore::SPrintf(lacText, sizeof(lacText), "    Pos: %d, BytesPerPixel: %d",
                        static_cast<s32>(maHeaps[miSelectedHeap].muScroll),
                        static_cast<s32>(maHeaps[miSelectedHeap].muBytesPerSegment));
        AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
        if (mpPool->IsValid())
        {
            // DWARF (CgsSystemUnity CU) locals luHeapSize / luHeapUsed / luHeapFree / luHeapLargestFree
            // :117, lfFragmentation :123, lrRemainingSpace :133, lfHeapY :134, lfHeapHeight :135, liIndex
            // :136: the selected heap is re-read for each call (ARTIST 0x828F7400..0x828F7410).
            u32 luHeapSize = maHeaps[miSelectedHeap].mpHeap->GetTotalSizeBytes();
            u32 luHeapFree = maHeaps[miSelectedHeap].mpHeap->GetAmountFreeBytes();
            u32 luHeapUsed = luHeapSize - luHeapFree;
            u32 luHeapLargestFree = static_cast<u32>(maHeaps[miSelectedHeap].mpHeap->GetLargestFreeBlock());
            f32 lfFragmentation = maHeaps[miSelectedHeap].mpHeap->GetFragmentationLevel();
            CgsCore::SPrintf(lacText, sizeof(lacText),
                            "    Size: %du (%.2fkb), Used: %ub (%.2fkb), Free: %du (%.2fkb)",
                            static_cast<s32>(luHeapSize), static_cast<f32>(luHeapSize) * 0.0009765625f,
                            luHeapUsed, static_cast<f32>(luHeapUsed) * 0.0009765625f,
                            static_cast<s32>(luHeapFree), static_cast<f32>(luHeapFree) * 0.0009765625f);
            AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
            CgsCore::SPrintf(lacText, sizeof(lacText),
                            "    LargestBlock: %.2fkb, Fragmentation: %.2f",
                            static_cast<f32>(luHeapLargestFree) * 0.0009765625f, lfFragmentation * 100.0f);
            AddTextLine(lpRender, lacText, rw::RGBA(0, 0, 0, 255));
            f32 lfHeapY = mrTextDrawPos + 4.0f;
            f32 lrRemainingSpace = (GetHeight() + GetY()) - lfHeapY;
            f32 lfHeapHeight = lrRemainingSpace / static_cast<f32>(miNumHeaps) - 2.0f;
            for (s32 liIndex = 0; liIndex < miNumHeaps; ++liIndex)
            {
                RenderHeap(lpRender, &maHeaps[liIndex], GetX(), lfHeapY, GetWidth(), lfHeapHeight);
                lfHeapY += lfHeapHeight + 2.0f;
            }
        }
    }

    // ARTIST 0x828EE540. Locals follow DWARF's variable hints (_compile/CgsSystemUnity.cpp, the
    // CgsDebugPoolWindow.cpp:221..:333 entries): the declarations at :221..:227 and lpHeap at :229, the
    // per-segment pair at :271 / :272, the node total at :306, the box coordinates at :332 and the
    // gradient at :333. The walk crosses each inclusive byte interval of the used-node list;
    // exhaustion aborts the map rather than synthesizing a column.
    // Literals read from the image: 0x82001DA0 0.5f, 0x820271DC 14.0f, 0x82004EF4 4.0f,
    // 0x820FACA4 29.0f, 0x820FACA0 27.0f, 0x82001D9C 2.0f, 0x82001C98 1.0f.
    // Measured 69.8 in CgsSystemUnity.cpp (was 65.5 with PC-era locals): the remaining difference is the
    // register numbering of the four float arguments, the colour select placed after the argument setup, and
    // a second per-segment counter ARTIST steps by 2 (0x828EE8B4).
    void DebugPoolWindow::RenderHeap(CgsDev::Debug2DImmediateRender* lp2dRender,
                                     HeapDisplayInfo* lpHeapInfo, f32 lfX, f32 lfY,
                                     f32 lfWidth, f32 lfHeight)
    {
        u32 luNumSegments;
        u32 luSegment;
        u32 luFirstSegment;
        u32 luSegmentsInHeap;
        Heap::HeapEntryNode* lpNode;
        HeapEntry* lpData;
        u32 luTotalAllocated;

        Heap* lpHeap = lpHeapInfo->mpHeap;
        lp2dRender->DrawText(lpHeapInfo->macShortName, lfX,
                             (lfHeight * 0.5f + lfY) - 4.0f, 14.0f, rw::RGBA(0, 0, 0, 255));
        // The original unsigned divides have zero-divisor traps (0x828EE5B4 / 0x828EE5EC): no extra
        // range, validity, or empty-list guards are placed ahead of them.
        luSegmentsInHeap = lpHeap->GetTotalSizeBytes() / lpHeapInfo->muBytesPerSegment;
        luNumSegments = static_cast<u32>(lfWidth - 29.0f) >> 1;
        if (luSegmentsInHeap != 0)
        {
            luFirstSegment = lpHeapInfo->muScroll / lpHeapInfo->muBytesPerSegment;
            if (luFirstSegment >= luSegmentsInHeap - 1u)
                luFirstSegment = luSegmentsInHeap - 1u;
            lpNode = lpHeap->mUsedNodes.GetHead();
            const u32 luSegmentsToDraw = rw::core::stdc::Min(luSegmentsInHeap - luFirstSegment, luNumSegments);
            // 27.0f: 0x820FACA0 (ARTIST 0x828EE5C4)
            lp2dRender->DrawBox(lfX + 27.0f, lfY,
                                static_cast<f32>(luSegmentsToDraw << 1) + (lfX + 27.0f), lfY + lfHeight,
                                lpHeapInfo == &maHeaps[miSelectedHeap]
                                    ? rw::RGBA(85, 85, 85, 255) : rw::RGBA(34, 34, 34, 255));
            for (luSegment = 0; luSegment < luNumSegments; ++luSegment)
            {
                char* lpStartAddress = lpHeap->GetBaseAddress() +
                                       (luSegment + luFirstSegment) * lpHeapInfo->muBytesPerSegment;
                char* lpEndAddress = lpStartAddress + lpHeapInfo->muBytesPerSegment - 1u;
                if (!lpNode)
                    return;
                while (!lpNode->GetData()->Contains(lpStartAddress))
                {
                    lpNode = lpHeap->mUsedNodes.GetNext(lpNode);
                    if (!lpNode)
                        return;
                }
                luTotalAllocated = 0;
                for (;;)
                {
                    lpData = lpNode->GetData();
                    if (lpData->IsAllocated())
                    {
                        u32 luTotalFromThisNode = lpData->GetSize();
                        if (lpData->Contains(lpStartAddress))
                            luTotalFromThisNode -= static_cast<u32>(lpStartAddress - lpData->GetAddress());
                        if (lpData->Contains(lpEndAddress))
                        {
                            luTotalFromThisNode -= lpData->GetSize();
                            luTotalFromThisNode += static_cast<u32>(lpEndAddress - lpData->GetAddress()) + 1u;
                        }
                        luTotalAllocated += luTotalFromThisNode;
                    }
                    if (lpData->Contains(lpEndAddress))
                        break;
                    lpNode = lpHeap->mUsedNodes.GetNext(lpNode);
                    if (!lpNode)
                        return;
                }
                if (luTotalAllocated != 0)
                {
                    float lfGradient = static_cast<f32>(luTotalAllocated) /
                                       static_cast<f32>(lpHeapInfo->muBytesPerSegment);
                    // 27.0f: 0x820FACA0
                    float lfBoxX0 = static_cast<f32>(luSegment * 2) + (lfX + 27.0f);
                    float lfBoxY0 = lfY + 1.0f;
                    float lfBoxX1 = lfBoxX0 + 2.0f;
                    float lfBoxY1 = (lfY + lfHeight) - 1.0f;
                    lp2dRender->DrawBox(lfBoxX0, lfBoxY0, lfBoxX1, lfBoxY1, CalculateColour(lfGradient));
                }
            }
        }
    }
}
