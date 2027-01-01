// BrnGuiGuiCacheDebugComponent.cpp
// BrnGui::GuiCacheDebugComponent -- Construct and Update.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiGuiCacheDebugComponent.cpp"
// ARTIST's inlined Lock/UnlockBuffersForIO (Update) load the relative spelling of CgsModuleUtils.h's path (0x8250DBC8).
#ifndef CGS_ARTIST_CGSMODULEUTILS_FILE
#define CGS_ARTIST_CGSMODULEUTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"
#endif
#include "GameSource/Gui/BrnGuiGuiCacheDebugComponent.h"

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h" // HUD status text
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"      // CgsGuiModuleIO::InputBuffer
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"   // Lock/UnlockBuffersForIO
#include "GameSource/Gui/BrnGuiCache.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#include "GameSource/Gui/BrnGuiModule.h"

// The text calls go to Debug2DImmediateRender::DrawText(text, x, y, scale, colour), X360
// 0x82824048 (IDA's "MaybeDrawText").

namespace BrnGui
{
    // Original C++ initialization writes no module/toggle/status/base data.
    // GuiCacheDebugComponent::GuiCacheDebugComponent is implicit: DWARF BrnGuiGuiCacheDebugComponent.h:45 lists no declaration line.
        // the base CgsDev::DebugComponent constructor is compiler-generated (DWARF h:61)
        // Empty: mInputQueue's own constructor stores the sentinel byte (ARTIST 0x827E5D6C, once).

    // Actual enclosing module Destruct82507720..A4 inlines this derived body.
    void GuiCacheDebugComponent::Destruct()
    {
        CGS_ASSERT_AT(mpGuiModule != NULL,
            "mpGuiModule != NULL", CGS_ARTIST_FILE, 80);
        mpGuiModule = 0;
        mInputQueue.Destruct();
        // The base teardown is the out-of-line empty CgsDev::DebugComponent::Destruct (0x8284CB38), called at ARTIST 0x825077A4.
        CgsDev::DebugComponent::Destruct();
    }

    // ARTIST 0x824ED358; vtable 0x820CE850 slot 3.
    const char* GuiCacheDebugComponent::GetName() const
    {
        return "Gui Cache";
    }

    // The owner table points to the shared ICF body at 0x824ED348, which returns "Gui".
    const char* GuiCacheDebugComponent::GetPath() const
    {
        return "Gui";
    }

    // DecFIGS BrnGuiGuiCacheDebugComponent.h: a class-level table. ARTIST
    // 0x824F80C0 reads the table at 0x82F27534 in the loop below.
    const char* GuiCacheDebugComponent::KAPC_DISPLAY_MODES[KI_NUM_DISPLAY_MODES] =
    {
        "All", "Loading+Unloading", "Loaded+Unloaded", "Loaded+Loading", "Unloaded+Unloading",
    };

    // ARTIST 0x824F8060. Preserve the menu registration order and the five original choices.
    void GuiCacheDebugComponent::OnActivate()
    {
        RegisterFunction(&GuiCacheDebugComponent::ShowGuiCacheStatusCallback, this,
                         "Show Gui Cache Status");
        RegisterVariable(&miDisplayMode, "Display Mode");

        for (s32 liIndex = 0; liIndex < KI_NUM_DISPLAY_MODES; ++liIndex)
        {
            maStringList[liIndex].miValue = liIndex;
            maStringList[liIndex].mpcName = KAPC_DISPLAY_MODES[liIndex];
        }
        SetRange(&miDisplayMode, 0, KI_NUM_DISPLAY_MODES - 1);
        SetOptions(&miDisplayMode, maStringList);

        RegisterFunction(&GuiCacheDebugComponent::ShowAptComponentGuiCacheStatusCallback, this,
                         "Show Apt Component Gui Cache Status");
    }

    // ARTIST 0x824ED368; the original callback asserts, then toggles this+0x14.
    void GuiCacheDebugComponent::ShowGuiCacheStatusCallback(void* lpData)
    {
        CGS_ASSERT_STREAM_AT(lpData != 0, "ShowGuiCacheStatusCallback: Invalid data in the callback", CGS_ARTIST_FILE, 433);
        static_cast<GuiCacheDebugComponent*>(lpData)->mbShowGuiCacheStatus =
            !static_cast<GuiCacheDebugComponent*>(lpData)->mbShowGuiCacheStatus;
    }

    // ARTIST 0x824ED410; the original callback asserts, then toggles this+0x15.
    void GuiCacheDebugComponent::ShowAptComponentGuiCacheStatusCallback(void* lpData)
    {
        CGS_ASSERT_STREAM_AT(lpData != 0, "ShowAptComponentGuiCacheStatusCallback: Invalid data in the callback", CGS_ARTIST_FILE, 446);

        static_cast<GuiCacheDebugComponent*>(lpData)->mbShowAptComponentGuiCacheStatus =
            !static_cast<GuiCacheDebugComponent*>(lpData)->mbShowAptComponentGuiCacheStatus;
    }

    // ARTIST 0x82505800. Draw the two independent status panels in their original order.
    void GuiCacheDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        if (mbShowGuiCacheStatus)
            ShowGuiCacheStatus(lpRender);
        if (mbShowAptComponentGuiCacheStatus)
            ShowAptComponentGuiCacheStatus(lpRender);
    }

    // ARTIST 0x824FD6B0, on DWARF's _compile locals (BrnGuiGuiCacheDebugComponent.cpp:206..:237). The helper
    // is DWARF's by-value `lStateLoadingHelper = GuiCache::GetStateLoadingHelper()` (h:1539: ARTIST's single
    // 0x404C-byte memcpy at 0x824FD748) and AppendResourceInfo takes the stream BY VALUE (DWARF BrnGuiCache.h:236:
    // ARTIST copies the four stream words into a temporary before each call, 0x824FD79C..0x824FD7B8, and clears
    // the stream once per row, 0x824FD8C4). The count is DWARF's int32 liLoadedCount, streamed with the signed
    // format "%d" (0x82F3193C -> 0x8202E7C0).
    void GuiCacheDebugComponent::ShowGuiCacheStatus(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const s32 KI_NO_OF_COLUMNS = 4;
        const f32 KF_X_POS = 50.0f;      // 0x820138DC
        const f32 KF_Y_POS = 41.2f;      // 0x820738C8
        const f32 KF_SIZE = 12.0f;       // 0x82013FB0
        const f32 KF_X_OFFSET = 300.0f;  // 0x8201A258
        const f32 KF_Y_OFFSET = 11.2f;   // 0x820738C0

        u32 luIndex;
        s32 liLoadedCount = 0;

        CgsDev::RGBA lColour = static_cast<CgsDev::RGBA>(rw::RGBA(245, 185, 0, 255));
        CgsDev::RGBA lUnloadedColour = static_cast<CgsDev::RGBA>(rw::RGBA(185, 0, 245, 255));
        CgsDev::RGBA lLoadedColour = static_cast<CgsDev::RGBA>(rw::RGBA(245, 185, 0, 255));
        CgsDev::RGBA lUnloadingColour = static_cast<CgsDev::RGBA>(rw::RGBA(0, 245, 0, 255));
        CgsDev::RGBA lLoadingColour = static_cast<CgsDev::RGBA>(rw::RGBA(245, 0, 0, 255));

        f32 lfCurrentLine = KF_Y_POS;
        f32 lfCurrentColumnPosition = KF_X_POS;

        char lacBuffer[1024];
        CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));
        StateLoadingHelper lStateLoadingHelper = mpGuiModule->mGuiCache.GetStateLoadingHelper();

        // The backdrop: 50.0 (0x820138DC), 30.0 (0x82004F5C), 1250.0 (0x82072BDC), 2695.6 (0x820738C4), alpha 200.
        lpDisplay->DrawBox(KF_X_POS, 30.0f, 1250.0f, 2695.5999f,
                           static_cast<CgsDev::RGBA>(rw::RGBA(0, 0, 0, 200)));

        u32 luNumPlaced = 0;
        for (luIndex = 0; luIndex < 0xED; ++luIndex)
        {
            lStateLoadingHelper.AppendResourceInfo(luIndex, lStrStream);

            bool lbDraw = false;
            if (lStrStream.GetBuffer()[0] == 'L')
            {
                if (lStrStream.GetBuffer()[4] == 'E')
                {
                    lColour = lLoadedColour;
                    lbDraw = miDisplayMode == 0 || miDisplayMode == 2 || miDisplayMode == 3;
                    ++liLoadedCount;
                }
                else
                {
                    lColour = lLoadingColour;
                    lbDraw = miDisplayMode == 0 || miDisplayMode == 1 || miDisplayMode == 3;
                }
            }
            else if (lStrStream.GetBuffer()[6] == 'E')
            {
                lColour = lUnloadedColour;
                // Mode 4 as well: ARTIST 0x824FD854 jumps to the test of 4 at 0x824FD86C, PS3 :265 compares with 0, 2 and 4.
                lbDraw = miDisplayMode == 0 || miDisplayMode == 2 || miDisplayMode == 4;
            }
            else
            {
                lColour = lUnloadingColour;
                lbDraw = miDisplayMode == 0 || miDisplayMode == 1 || miDisplayMode == 4;
            }

            if (lbDraw)
            {
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfCurrentColumnPosition, lfCurrentLine, KF_SIZE, lColour);
                ++luNumPlaced;
                lfCurrentColumnPosition += KF_X_OFFSET;
                if ((luNumPlaced % KI_NO_OF_COLUMNS) == 0)
                {
                    lfCurrentLine += KF_Y_OFFSET;
                    lfCurrentColumnPosition = KF_X_POS;
                }
            }
            lStrStream.Reset();
        }

        lStrStream << "Loadcount: " << liLoadedCount;
        lpDisplay->DrawText(lStrStream.GetBuffer(), KF_X_POS, 15.0f, KF_SIZE, lLoadedColour);   // 15.0: 0x820047C4
        lStrStream.Reset();
    }

    // ARTIST 0x824F8148, on DWARF's _compile locals (BrnGuiGuiCacheDebugComponent.cpp:305..:337). The helper is
    // DWARF's by-value `lStateLoadingHelper` (ARTIST's 0x404C-byte memcpy, 0x824F81D0). Each row comes from the
    // helper's GetAptComponentInfo (DWARF BrnGuiCache.cpp:1189; ARTIST keeps no out-of-line copy), whose outputs
    // lIsUsed / lIsLoaded / luHash are the three uninitialised function-scope locals (ARTIST seeds their registers from
    // stack words, 0x824F81FC / 0x824F8298). liLoadedCount is the signed count ("%d", 0x82F3193C), the hash the unsigned
    // one ("%u", 0x82F31940). The flow is a GuiFlow stepped by DWARF's operator++ (assert at BrnGuiEventTypeDefs.h:923).
    void GuiCacheDebugComponent::ShowAptComponentGuiCacheStatus(CgsDev::Debug2DImmediateRender* lpDisplay)
    {
        const u32 KU_MAX_COMPONENTS_TO_WATCH = 192;   // 0x824F84D4 cmplwi r31,0xC0
        const s32 KI_NO_OF_COLUMNS = 4;
        const f32 KF_X_POS = 50.0f;       // 0x820138DC
        const f32 KF_Y_POS = 50.0f;       // 0x820138DC
        const f32 KF_SIZE = 12.0f;        // 0x82013FB0
        const f32 KF_X_OFFSET = 300.0f;   // 0x8201A258
        const f32 KF_Y_OFFSET = 3.0f;     // 0x82004270

        bool lIsUsed;
        bool lIsLoaded;
        u32 luHash;

        GuiFlow leFlow;
        u32 luIndex;
        u32 luLine = 0;
        s32 liLoadedCount = 0;

        CgsDev::RGBA lColour;
        CgsDev::RGBA lUnloadedColour = static_cast<CgsDev::RGBA>(rw::RGBA(185, 0, 245, 255));
        CgsDev::RGBA lLoadedColour = static_cast<CgsDev::RGBA>(rw::RGBA(245, 185, 0, 255));
        CgsDev::RGBA lTitleColour = static_cast<CgsDev::RGBA>(rw::RGBA(245, 185, 245, 255));

        f32 lfCurrentLine = KF_Y_POS;
        f32 lfCurrentColumnPosition = KF_X_POS;

        char lacBuffer[1024];
        CgsDev::StrStream lStrStream(lacBuffer, sizeof(lacBuffer));
        StateLoadingHelper lStateLoadingHelper = mpGuiModule->mGuiCache.GetStateLoadingHelper();

        // The backdrop: 50.0 / 50.0, 1250.0 (0x82072BDC), 629.0 (0x8205540C), alpha 200.
        lpDisplay->DrawBox(KF_X_POS, KF_Y_POS, 1250.0f, 629.0f,
                           static_cast<CgsDev::RGBA>(rw::RGBA(0, 0, 0, 200)));

        for (leFlow = E_GUIFLOW_SCREEN; leFlow < E_GUIFLOW_COUNT; leFlow++)
        {
            switch (leFlow)
            {
                case E_GUIFLOW_HUD:     lStrStream << "Hud";     break;
                case E_GUIFLOW_SCREEN:  lStrStream << "Screen";  break;
                case E_GUIFLOW_OVERLAY: lStrStream << "Overlay"; break;
                default:                lStrStream << "Unknown"; break;
            }
            lpDisplay->DrawText(lStrStream.GetBuffer(), KF_X_POS,
                                static_cast<f32>(luLine) * KF_Y_OFFSET + KF_Y_POS, KF_SIZE, lTitleColour);
            lStrStream.Reset();

            luLine += 2;
            luIndex = 0;
            while (luIndex < KU_MAX_COMPONENTS_TO_WATCH)
            {
                ++luLine;
                lfCurrentColumnPosition = static_cast<f32>(luIndex % KI_NO_OF_COLUMNS) * KF_X_OFFSET + KF_X_POS;
                if ((luIndex % KI_NO_OF_COLUMNS) == 0)
                {
                    lfCurrentLine = static_cast<f32>(luLine) * KF_Y_OFFSET + KF_Y_POS;
                }

                lStateLoadingHelper.GetAptComponentInfo(luIndex, leFlow, &lIsUsed, &lIsLoaded, &luHash);
                ++luIndex;
                if (!lIsUsed)
                {
                    lStrStream.Reset();
                    break;
                }

                if (lIsLoaded)
                {
                    lColour = lLoadedColour;
                    ++liLoadedCount;
                    lStrStream << "L";
                }
                else
                {
                    lColour = lUnloadedColour;
                    lStrStream << "U";
                }
                lStrStream << "\t-\t" << luHash << "\t-\t";
                lStrStream << mpGuiModule->mpGuiView->GetAptAux()->GetAptCommunicatorInstance()->GetComponentNameForHash(luHash);
                lpDisplay->DrawText(lStrStream.GetBuffer(), lfCurrentColumnPosition, lfCurrentLine, KF_SIZE, lColour);
                lStrStream.Reset();
            }

            luLine += 2;
        }

        lStrStream << "Loadcount: " << liLoadedCount << "    L = LOADED    U = UNLOADED";
        lpDisplay->DrawText(lStrStream.GetBuffer(), KF_X_POS, 25.0f, KF_SIZE, lLoadedColour);   // 25.0: 0x82004FD8
        lStrStream.Reset();
    }

    void GuiCacheDebugComponent::Construct(GuiModule* lpGuiModule)
    {
        CGS_ASSERT_STREAM_AT(lpGuiModule != 0, "Invalid Gui module passed to GuiCacheDebugComponent::Construct", CGS_ARTIST_FILE, 59);

        // ARTIST 0x825057D4..0x825057D8 calls the base Construct (0x8284CB38, the folded empty body).
        CgsDev::DebugComponent::Construct();
        mpGuiModule                      = lpGuiModule;
        mbShowGuiCacheStatus             = false;
        miDisplayMode                    = 0;
        mbShowAptComponentGuiCacheStatus = false;
        mInputQueue.Construct();
    }

    // Append the queued events to the GUI module's input events under the buffer's write lock,
    // then clear the local queue.
    void GuiCacheDebugComponent::Update(CgsGui::CgsGuiModuleIO::InputBuffer* lpInputBuffer)
    {
        CgsModule::LockBuffersForIO(lpInputBuffer);
        lpInputBuffer->GetGuiEvents()->AppendGuiQueue(mInputQueue);
        CgsModule::UnlockBuffersForIO(lpInputBuffer);

        mInputQueue.Clear();
    }
}

#undef CGS_ARTIST_FILE
