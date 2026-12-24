#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsLogWindow.h"

#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugCollections.h"   // the debug operator new[] shim (Construct's line-ring alloc)
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"

#include <cstring>

// CgsDev::DebugUI::LogWindow / LogWindowStrStream - the default ctor + the stream sink. Recovered
// from the DecFIGS DWARF (Development/DebugSystem/Core/UI/Windows/CgsLogWindow.h) + the X360 default
// ctor at 0x827DFED0.

namespace CgsDev
{
    namespace DebugUI
    {
        // ARTIST 0x827DFED0-0x827DFF40 constructs the base and stream and binds the
        // stream to this window. Construct initializes the ring and layout fields.
        LogWindow::LogWindow()
        {
            mLog.SetWindow(this);
        }

        // ARTIST 0x828310C0 forwards directly to the owning window.
        void LogWindowStrStream::Append(const char* lpcText)
        {
            mpWindow->Append(lpcText);
        }

        // @ 0x8281A188 -- size the line ring: store the capacity, allocate maxLines x
        // 60-byte console lines from the debug resource allocator (X360
        // `operator new(60*maxLines, *(DebugInternal::mpInstance+8284), 0)` -- the PC
        // route is the committed CgsDebugCollections operator new[] shim over the same
        // GetAllocator() singleton), default the layout fields (width 100, autosize on,
        // zero indents), zero each line's first byte and reset the head.
        void LogWindow::Construct(s32 liMaxLines)
        {
            miLineCount = static_cast<s8>(liMaxLines);   // +72 (the ring capacity store)
            mpLinesArray = new (GetAllocator(), Internal::E_ALLOCATION_NORMAL) CConsoleTextLine[miLineCount];
            mfCurrentWidth     = 100.0f;   // +84
            mbAutosize         = true;     // +88
            mfHorizontalIndent = 0.0f;     // +76
            mfVerticalIndent   = 0.0f;     // +80
            for (s32 liLine = 0; liLine < miLineCount; ++liLine)
                mpLinesArray[liLine].macText[0] = 0;
            miLineHead = 0;                // +73
        }

        // ARTIST 0x8282F0C8 keeps r4 for Register and forwards r5 as the caption.
        bool LogWindow::Prepare(const char* lpcMenuPath, const char* lpcCaption, s32 lxFlags)
        {
            Window::Prepare(mfCurrentWidth, ComputeConsoleHeight(), lpcCaption, lxFlags);
            mMenuItem.Prepare(this);
            if (lpcMenuPath)
                Register(lpcMenuPath);
            return true;
        }

        void LogWindow::Update(f32 lfTimeStep, InputEvent leEvent)
        {
            CustomWindow::Update(lfTimeStep, leEvent);
            SetSize(mfCurrentWidth, ComputeConsoleHeight());
            if (leEvent == E_INPUTEVENT_SELECT)
                Clear();
        }

        // @ 0x8282A010. DWARF CgsLogWindow.cpp:169 liIndex, :170 liCount, :171 lfY, :174 lColour; the metrics are
        // asked for at each use (PS3 0xB3938C lines 171 / 187 / 196).
        void LogWindow::Render(Debug2DImmediateRender* lp2dRender)
        {
            Window::Render(lp2dRender);

            s32 liIndex = miLineHead;
            s32 liCount = miLineCount - 1;
            f32 lfY = GetY() + GetHeight() - GetMetrics().mfTextSize;

            RGBA lColour = GetPalette().mColourText;
            if (GetFlags() & KX_FLAGNOBACKGROUND)
                lColour = GetPalette().mColourTextScreen;

            while (liCount--)
            {
                liIndex = (liIndex + miLineCount - 1) % miLineCount;
                lp2dRender->DrawText(mpLinesArray[liIndex].macText,
                                     GetX() + GetMetrics().mfWindowBorderSize + mfHorizontalIndent,
                                     lfY, GetMetrics().mfTextSize, lColour);
                if (lfY < 0.0f)
                    break;
                lfY -= GetMetrics().mfTextSize;
            }
        }

        void LogWindow::Print(const char* lpcText)
        {
            // ARTIST 0x82831234 and 0x828312CC clear the new head before refreshing the width.
            if (std::strlen(mpLinesArray[miLineHead].macText))
            {
                miLineHead = (miLineHead + 1) % miLineCount;
                mpLinesArray[miLineHead].macText[0] = 0;
                RefreshWidth();
            }

            Append(lpcText);

            if (std::strlen(mpLinesArray[miLineHead].macText))
            {
                miLineHead = (miLineHead + 1) % miLineCount;
                mpLinesArray[miLineHead].macText[0] = 0;
                RefreshWidth();
            }
        }

        void LogWindow::Append(const char* lpcText)
        {
            // DecFIGS CgsLogWindow.cpp:295-296, ARTIST 0x8283079C-0x828307DC.
            s32 liLength = static_cast<s32>(std::strlen(mpLinesArray[miLineHead].macText));
            char* lpcWrite = mpLinesArray[miLineHead].macText + liLength;
            while (*lpcText)
            {
                while (liLength < KI_CONSOLESTRINGLENGTH - 1 && *lpcText && *lpcText != '\n')
                {
                    *lpcWrite++ = *lpcText++;
                    ++liLength;
                }
                *lpcWrite = 0;

                if (*lpcText)
                {
                    if (*lpcText == '\n')
                        ++lpcText;

                    miLineHead = (miLineHead + 1) % miLineCount;
                    RefreshWidth();
                    lpcWrite = mpLinesArray[miLineHead].macText;
                    *lpcWrite = 0;
                    liLength = 0;
                }
            }
        }

        void LogWindow::Clear()
        {
            for (s32 liIndex = 0; liIndex < miLineCount; ++liIndex)
                mpLinesArray[liIndex].macText[0] = '\0';
            miLineHead = 0;
        }

        f32 LogWindow::ComputeConsoleHeight()
        {
            // DWARF CgsLogWindow.cpp:237 lists lfHeight only: the metrics are read through GetMetrics()
            // at each use (ARTIST 0x8282F130 reloads the screen height for the clamp).
            f32 lfHeight = static_cast<f32>(miLineCount - 1) * GetMetrics().mfTextSize + mfVerticalIndent;
            if (lfHeight > GetMetrics().mfScreenHeight)
                lfHeight = GetMetrics().mfScreenHeight;
            return lfHeight;
        }

        void LogWindow::RefreshWidth()
        {
            if (!mbAutosize)
                return;

            const s32 liIndex = miLineCount;
            const char* lpcText = mpLinesArray[(miLineHead + liIndex - 1) % liIndex].macText;
            const f32 lfWidth = Get2DRenderer()->CalcTextWidth(lpcText, GetMetrics().mfTextSize) +
                                mfHorizontalIndent;
            if (lfWidth > GetWidth())
                mfCurrentWidth = lfWidth;
            SetSize(mfCurrentWidth, GetHeight());
        }
    }
}
