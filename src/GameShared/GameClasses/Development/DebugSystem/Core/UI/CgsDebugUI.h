#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugCollections.h"
#include "GameShared/GameClasses/Development/DebugSystem/Controller/CgsDebugController.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Menu/CgsMenuManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Variables/CgsVariableManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Functions/CgsFunctionManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Console/CgsConsole.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsErrorWindow.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CommandWindow/CgsCommandWindow.h"

// CgsDev::DebugUI::DebugUI - the singleton hub of the whole debug menu: the window stack, the
// shared palette/metrics/controller, and the three managers (menu / variable / function) every
// DebugComponent talks to via GetUI(). Recovered from the DecFIGS DWARF
// (Development/DebugSystem/Core/UI/CgsDebugUI.h).
//
// INCREMENTAL LAYOUT: the seven heavy by-value members the DWARF lists between/around the managers
// - Palette mPalette, Metrics mMetrics, DebugController mController, Console mConsole, ErrorWindow
// mErrorWindow, ScriptInterface mScriptInterface, CommandWindow mCommandWindow - are their own
// debug-UI subsystems and are NOT modelled yet; only the members the current consumers need (the
// window list, the cascade/visibility scalars, the 2D renderer pointer, and the three managers)
// are declared. The full method surface is declared so callers compile against the real interface;
// the deferred-member accessors (GetPalette/GetMetrics/GetConsole/...) are declared but defined in
// the DebugUI TU once those members are reconstructed. Exact member offsets are therefore not
// modelled (semantic parity: DebugComponent reaches the managers through GetXManager(), not a raw
// offset). DebugComponent's MakeFullPath uses SafeStringCat; the Register* paths use GetVariableManager
// / GetFunctionManager.

namespace CgsDev
{
    class DebugManager;
    struct Debug2DImmediateRender;
    struct DebugManagerConstructParameters;

    namespace DebugUI
    {
        struct Window;
        struct Palette;
        struct Metrics;
        struct Console;
        struct ErrorWindow;
        struct ScriptInterface;
        struct CommandWindow;
        struct LogWindow;

        enum DockEdge
        {
            E_DOCKEDGE_TOP = 0,
            E_DOCKEDGE_BOTTOM = 1,
            E_DOCKEDGE_LEFT = 2,
            E_DOCKEDGE_RIGHT = 3,
        };

        struct DebugUI
        {
            // The script runner iterates the (private, accessor-less) window list directly: the
            // *WINDOW command moves/opens a window by menu path (X360 ScriptCommand_Window
            // 0x828318A8 walks mWindowList inline) and SaveState serialises every open window
            // (X360 0x82832660). dwarfdump does not surface friend declarations, so this access
            // is attested by that inlined asm.
            friend struct ScriptInterface;
            friend struct MenuWindow;
            friend struct CustomWindow;
            friend struct CommandWindow;

        private:
            Window*                          mpActiveWindow;
            Internal::DebugLinkedList<Window> mWindowList;
            f32                              mfCascadeX;
            f32                              mfCascadeY;
            bool                             mbVisible;
            bool                             mbRunAutoExec;
            Debug2DImmediateRender*          mp2dRender;
            Palette                          mPalette;
            Metrics                          mMetrics;
            CgsDev::DebugController          mController;
            MenuManager                      mMenuManager;
            VariableManager                  mVariableManager;
            FunctionManager                  mFunctionManager;
            Console                          mConsole;
            ErrorWindow                      mErrorWindow;
            ScriptInterface                  mScriptInterface;
            CommandWindow                    mCommandWindow;

        public:
            void Construct(const DebugManagerConstructParameters* lpParameters);
            void Update(f32 lfTimeStep);
            void Destruct();

            void SetGamePad(CgsDev::DebugManagerPad* lpPad);
            void Render();

            void          AddWindow(Window* lpWindow);
            void          RemoveWindow(Window* lpWindow);
            bool          IsWindowAdded(Window* lpWindow);
            void          SetActiveWindow(Window* lpWindow);
            const Window* GetActiveWindow() const;
            void          GetCascadePosition(const Window* lpWindow, f32& lrfX, f32& lrfY);
            void          DockWindow(Window* lpWindow, DockEdge leEdge);

            const Palette&   GetPalette() const   { return mPalette; }
            const Metrics&   GetMetrics() const   { return mMetrics; }
            MenuManager&     GetMenuManager()     { return mMenuManager; }
            VariableManager& GetVariableManager() { return mVariableManager; }
            FunctionManager& GetFunctionManager() { return mFunctionManager; }
            Console&         GetConsole()         { return mConsole; }
            ScriptInterface& GetScriptInterface() { return mScriptInterface; }
            LogWindow&       GetLogWindow()       { return mConsole; }
            CommandWindow&   GetCommandWindow()   { return mCommandWindow; }
            CgsDev::DebugController& GetController() { return mController; }
            bool             IsVisible() { return mbVisible; }   // ARTIST expands it (0x822522C0)

            void ShowErrorMessage(const char* lpcMessage);
            // ARTIST 0x82815FB8 and 0x82816018 receive the destination in r3.
            static void SafeStringCopy(char* lpcBuffer, const char* lpcSource, s32 liBufferLen);
            static void SafeStringCat(char* lpcBuffer, const char* lpcSource, s32 liBufferLen);
            void SetMetrics(const Metrics& lrMetrics);
            void SetPalette(const Palette& lrPalette);

            Debug2DImmediateRender* const Get2DRenderer() const;
            void                          Set2DRenderer(Debug2DImmediateRender* lpRender);

        private:
            void    UpdateCascadePosition(bool lbReset);
            bool    HasModalWindow() const;
            Window* GetNextWindow(Window* lpWindow);
            Window* GetPreviousWindow(Window* lpWindow);
            Window* GetNextActiveWindow(Window* lpWindow);
            Window* GetPreviousActiveWindow(Window* lpWindow);
            Window* FindWindowNearPosition(f32 lfX, f32 lfY, f32 lfAlignX, f32 lfAlignY,
                                           f32 lfTolerance, Window* lpWindowToIgnore);
            DebugManager& GetDebugManager() const;
        };

        // The debug console's script runner is homed in its own header
        // (Core/UI/ScriptInterface/CgsScriptInterface.h). DebugUI only names it by reference
        // (GetScriptInterface), so the forward declaration above is enough here; consumers that
        // drive it (e.g. the GameTalk "ExecuteScript" handler) include that header directly.
    }
}

#ifndef CGS_ARTIST_CGSDEBUGUI_H_FILE
#define CGS_ARTIST_CGSDEBUGUI_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/Core/UI/CgsDebugUI.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsDev { namespace DebugUI {
        // X360 0x828221A8 (CgsDebugUI.h:246). Asserts the 2D immediate renderer has been wired
        // (DebugManager::ConstructRenderer calls Set2DRenderer at boot) then returns it. Every
        // window/menu/log ComputeSize-style measure path reaches the font metrics through here.
        inline Debug2DImmediateRender* const DebugUI::Get2DRenderer() const
        {
            CGS_ASSERT_AT(mp2dRender != NULL, "mp2dRender != NULL", CGS_ARTIST_CGSDEBUGUI_H_FILE, 246);
            return mp2dRender;
        }
}}
