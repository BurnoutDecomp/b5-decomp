#include "GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "BrnCommonTypes.h"                                                        // Vector2
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"  // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"          // CgsDev::DebugManager::ThreadSafeRelease
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"            // CgsDev::DebugUI::DebugUI::GetMetrics
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"             // CgsDev::DebugUI::Metrics
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"        // CgsDev::DebugRender
#include "GameSource/Director/MomentController/BrnMoment.h"                             // BrnDirector::Moment (PrintName virtual GetName dispatch)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                 // CgsCore::SnPrintf (DebugLog::ActualAppend)

// ============================================================================
// GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.cpp
//
// The Director's on-screen debug-text helpers (DebugPrinter / DebugLog). Reconstructed from the
// X360 ARTIST build for behaviour and the DecFIGS DWARF for declaration shape:
//   DebugPrinter::Construct   @ 0x821F7108
//   DebugPrinter::ActualPrint @ 0x821F71D8
//   DebugLog::Print           @ 0x8221BAC8
// Each method that touches the debug system uses the original stack-scoped CgsDev::DebugInterface;
// its automatic destructor conditionally releases the acquired manager.
// ============================================================================

namespace BrnDirector
{
    // X360 0x821F7108. Seed the printer's render parameters from the debug-UI screen Metrics and a
    // fixed colour palette, then enable it. The asm reads the UI Metrics block by an inlined copy
    // (memcpy of all 18 floats) and uses two of them: position = (screenWidth*0.25, screenHeight*0.1).
    void DebugPrinter::Construct()
    {
        CgsDev::DebugInterface lDebugInterface;

        const CgsDev::DebugUI::Metrics lMetrics = lDebugInterface.GetUI().GetMetrics();

        // DWARF BrnDirectorModuleDebugPrinter.cpp:46-:50: lfTextSize, lfLineSize, lColour, lActiveColour,
        // lInactiveColour. Constants verbatim from the asm: ARTIST loads the four floats in the order
        // 0.25 (0x82003F40), 0.1 (0x82004014), 16.0 (0x82004000), 17.6 (0x82004174).
        f32 lfTextSize = 16.0f;   // 0x82004000
        f32 lfLineSize = 17.6f;   // 0x82004174
        CgsDev::RGBA lColour = rw::RGBA(255, 255, 255, 255);          // white
        CgsDev::RGBA lActiveColour = rw::RGBA(0, 255, 0, 255);        // green
        CgsDev::RGBA lInactiveColour = rw::RGBA(255, 0, 0, 255);      // red

        mDebugPrinterInfo.mfX             = lMetrics.mfScreenWidth  * 0.25f;  // 0x82003F40
        mDebugPrinterInfo.mfY             = lMetrics.mfScreenHeight * 0.1f;   // 0x82004014
        mDebugPrinterInfo.mfSize          = lfTextSize;
        mDebugPrinterInfo.mfLineSize      = lfLineSize;
        mDebugPrinterInfo.mJustification  = CgsDev::DebugRender::E_JUSTIFY_LEFT;
        mDebugPrinterInfo.muColour        = lColour;
        mDebugPrinterInfo.muActiveColour  = lActiveColour;
        mDebugPrinterInfo.muInactiveColour = lInactiveColour;
        mbEnabled = true;
    }

    // X360 0x821F71D8. If enabled, draw one justified line at the current cursor through the buffered
    // 2D debug renderer, then advance the Y cursor down by one line height.
    void DebugPrinter::ActualPrint(const char* lpcMessage, CgsDev::RGBA luColour)
    {
        if (!mbEnabled)
        {
            return;
        }

        CgsDev::DebugInterface lDebugInterface;

        const Vector2 lv2Position(mDebugPrinterInfo.mfX, mDebugPrinterInfo.mfY);

        lDebugInterface.Get2dRender().Draw2DTextJustified(
            lpcMessage,
            lv2Position,
            mDebugPrinterInfo.mJustification,
            mDebugPrinterInfo.mfSize,
            luColour);

        // Advance the cursor to the next line.
        mDebugPrinterInfo.mfY += mDebugPrinterInfo.mfLineSize;

    }

    // X360 0x82218D50 (class:BrnDirector::DebugPrinter TU). Resolve the moment's display
    // name through its live vtable (slot 6, `lwz r11,0x18(vtbl); bctrl`) and draw it.
    void DebugPrinter::PrintName(const Moment& lrMoment, CgsDev::RGBA luColour)
    {
        Print(lrMoment.GetName(), luColour);
    }

    // ⭐ BODIED 2026-09-24 (FX-DIRECTOR2). PS3 @0x22158 (DWARF BrnDirectorModuleDebugPrinter.h); the X360
    // has no standalone symbol -- MainDirector::Construct inlines it over its log at +0x33108
    // (0x8225B824..0x8225B87C, right after GameState::Clear):
    //     std 0, +0x600          mStringPool.Construct()   (the occupancy BitArray<20>; PS3 `bl BitArray<20>::Construct`)
    //     stw 0, +0x658          mStringIndices.Construct() (count 0)
    //     stfs f0, +0            mfStringDuration = 10.0   (flt_82004A20)
    //     ... Clear()            (PS3 tail call; inlined on the X360, see Clear below)
    // Until it ran, the director's log was a never-constructed zero span: a zero free count, so
    // the first Append took AllocateObject's -1 arm, freed slot mStringIndices[0] of an empty
    // array and wrote through index -1 ("Array index out of bounds", "The object isn't
    // allocated", "Trying to erase an unused element" -- run fxdirector2_h225_s7080_r1).
    void DebugLog::Construct()
    {
        mStringPool.Construct();
        mStringIndices.Construct();
        mfStringDuration = 10.0f;   // flt_82004A20 (0x41200000)
        Clear();
    }

    // PS3 @0x21F48; inlined by the X360 Construct above (0x8225B850..0x8225B87C): the pool's
    // all-free seed (occupancy 0, free queue 19..0, free count 20) and an empty live-order array.
    void DebugLog::Clear()
    {
        mStringPool.Clear();
        mStringIndices.Clear();
    }

    // X360 0x8221BB78. Take a pool slot for one new log line -- recycling the OLDEST live line
    // when the pool is full -- copy the text in, stamp it with the log's on-screen lifetime and
    // colour, and push its slot index onto the live-order array.
    //
    // The recycle path is the whole point of the body: AllocateObject returns -1 on a full pool,
    // and the console then frees the slot named by mStringIndices[0] (the oldest entry, since
    // Append pushes at the back), erases that index, and retries. The second failure is a hard
    // assert -- the console's own, with its file/line
    // (GameSource/Director/DirectorModule/BrnDirectorModuleDebugPrinter.cpp:221, which is what
    // pins this body to THIS TU) -- and, note, it does NOT return: it falls through and writes
    // through the -1 index, so a dev build that clicks past the assert is already broken. That is
    // reproduced as written; adding a guard here would be a silent behaviour change.
    //
    // The text copy is CgsCore::SnPrintf(dst, 64, "%s", src) -- the format-through-"%s" idiom, not
    // a StringnCopy -- followed by an explicit `macString[63] = 0` (the console's `stb r10, 0x47(p)`;
    // macString sits at +0x08 of the 72-byte LogString, so 0x47 is its last byte).
    void DebugLog::ActualAppend(const char* lpcString, CgsDev::RGBA lRGBA)
    {
        s32 liNewIndex = mStringPool.AllocateObject();
        if (liNewIndex == -1)
        {
            // Pool full: recycle the oldest live line (front of the live-order array).
            mStringPool.FreeObject(mStringIndices.GetItem(0));
            mStringIndices.Erase(0);

            liNewIndex = mStringPool.AllocateObject();
            CGS_ASSERT_AT(liNewIndex != -1, "liNewIndex != -1", "..\\..\\..\\GameSource\\Director/DirectorModule/BrnDirectorModuleDebugPrinter.cpp", 221);
        }

        CgsCore::SnPrintf(mStringPool[liNewIndex].macString, sizeof(mStringPool[liNewIndex].macString), "%s", lpcString);
        mStringPool[liNewIndex].macString[sizeof(mStringPool[liNewIndex].macString) - 1] = '\0';
        mStringPool[liNewIndex].mfTimeLeft = mfStringDuration;
        mStringPool[liNewIndex].mRGBA      = lRGBA;

        mStringIndices.Append(liNewIndex);
    }

    // X360 0x8224EE00 (class:BrnDirector::DebugLog TU). Resolve the moment's display
    // name through its live vtable (slot 6, `lwz r11,0x18(vtbl); bctrl`) and append it.
    void DebugLog::AppendName(const Moment& lrMoment, CgsDev::RGBA lRGBA)
    {
        Append(lrMoment.GetName(), lRGBA);
    }

    // ARTIST 0x8221B9F0. Erase expired entries without advancing past the
    // shifted next entry. Equality and unordered time comparisons retain the
    // line and take the original scalar subtraction arm.
    void DebugLog::Update(f32 lfTimestep)
    {
        for (u32 luLoop = 0; luLoop < mStringIndices.GetLength(); ++luLoop)
        {
            const s32 liIndex = mStringIndices[luLoop];
            if (!(mStringPool[liIndex].mfTimeLeft < lfTimestep))
            {
                mStringPool[liIndex].mfTimeLeft -= lfTimestep;
            }
            else
            {
                mStringPool.FreeObject(liIndex);
                mStringIndices.Erase(luLoop);
                // ARTIST 0x8221BAAC revisits the index after Erase shifts the array.
                --luLoop;
            }
        }
    }

    // X360 0x8221BAC8. Replay every live pool entry, in mStringIndices order, through the printer's
    // private ActualPrint(text, colour) path.
    void DebugLog::Print(DebugPrinter& lrDebugPrinter)
    {
        for (u32 luLoop = 0; luLoop < mStringIndices.GetLength(); ++luLoop)
        {
            const s32 liIndex = mStringIndices[luLoop];
            lrDebugPrinter.Print(mStringPool[liIndex].macString, mStringPool[liIndex].mRGBA);
        }
    }
}
