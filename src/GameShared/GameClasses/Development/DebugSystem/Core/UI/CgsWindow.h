#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/Internal/CgsDebugInternal.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"  // InputEvent

// CgsDev::DebugUI::Window - a floating debug window (a docked menu, the console, an error box, ...).
// Holds its caption, flags, transparency, screen rect, and the intrusive list link, and defines the
// update/render virtual protocol the DebugUI window stack drives. Recovered from the DecFIGS DWARF
// (Development/DebugSystem/Core/UI/CgsWindow.h). Render context + Palette/Metrics reached by
// pointer/reference (forward-declared).
//
// ScaleColour(RGBA)->RGBA is omitted here: it is a render-only helper that takes RGBA by value, and
// RGBA + the colour pipeline come with the renderer (Debug2DImmediateRender) reconstruction.

namespace CgsDev
{
    struct Debug2DImmediateRender;

    namespace Internal { template <class T> struct DebugLinkedList; }

    namespace DebugUI
    {
        struct Palette;
        struct Metrics;
        struct ScriptInterface;
        struct CommandWindow;

        struct Window : public Internal::DebugInternal
        {
            // The DebugUI window stack threads Windows through mpDebugLinkedListNext.
            friend struct CgsDev::Internal::DebugLinkedList<Window>;
            // The script runner drives the protected surface from outside the window family:
            // ScriptCommand_Window (X360 0x828318A8) and SaveState (0x82832660) call the protected
            // GetMenuPath virtual (vtable slot +0x10) and ClampToScreen on arbitrary list windows.
            // dwarfdump does not surface friend declarations; attested by that asm.
            friend struct ScriptInterface;
            friend struct CommandWindow;
            // DockWindow calls the protected ClampToScreen at ARTIST 0x82822BB0.
            friend struct DebugUI;

            // Window flag bits (X360 CgsWindow.h:62-72).
            static const s32 KX_FLAGNORMAL        = 0;
            static const s32 KX_FLAGDISABLED      = 1;
            static const s32 KX_FLAGNOCAPTION     = 2;
            static const s32 KX_FLAGNOBORDER      = 4;
            static const s32 KX_FLAGNOBACKGROUND  = 8;
            static const s32 KX_FLAGHIDDEN        = 16;
            static const s32 KX_FLAGPINNED        = 32;
            static const s32 KX_FLAGNOFOCUS       = 64;
            static const s32 KX_FLAGMODAL         = 128;
            static const s32 KX_FLAGNOCASCADE     = 256;
            static const s32 KX_FLAGNOCLAMPTOSCREEN = 512;

            // DWARF CgsWindow.h:58: defined in the header, with an empty body. Prepare supplies the
            // caption, flags, rectangle, transparency and list link later; ARTIST's resource-window
            // constructors (0x827E08D0 / 0x827DF8E8) and VehicleManager::VehicleManager (0x827E4D58)
            // install the derived vtable without a call for this base.
            Window() {}

            void Prepare(f32 lfWidth, f32 lfHeight, const char* lpcCaption, s32 lxFlags);

            virtual void Update(f32 lfTimeStep, InputEvent leEvent);
            virtual void Render(Debug2DImmediateRender* lpRender);
            virtual void OnGetFocus();
            virtual void OnLostFocus();

            // In-class in the DWARF (CgsWindow.h:164..219; no out-of-line ARTIST copy of any of these).
            f32         GetX() const      { return mfX; }
            f32         GetY() const      { return mfY; }
            f32         GetWidth() const  { return mfWidth; }
            f32         GetHeight() const { return mfHeight; }
            // GetCaption is attested by CalcCaptionWidth 0x82829224/0x82829264: the value asserted under
            // the expression string "GetCaption()" is the window's +0x04 word == mpcCaption.
            const char* GetCaption() const { return mpcCaption; }
            s32         GetFlags() const   { return mxFlags; }
            // The test bits are attested by the inlined sites: IsPinned `extrwi r11,r10,1,26` (0x20) in
            // ScriptCommand_Window @0x82831A64 and SaveState @0x82832DA0; IsModal `extrwi r11,r11,1,24` (0x80)
            // in DebugUI::SetActiveWindow @0x82822834.
            bool        IsPinned() const  { return (mxFlags & KX_FLAGPINNED) != 0; }
            bool        IsHidden() const  { return (mxFlags & KX_FLAGHIDDEN) != 0; }
            bool        IsEnabled() const { return (mxFlags & KX_FLAGDISABLED) == 0; }
            bool        IsModal() const   { return (mxFlags & KX_FLAGMODAL) != 0; }
            bool        IsActiveWindow() const;
            // A window can take focus unless it is disabled, hidden, or explicitly refuses focus:
            // 0x51 == KX_FLAGDISABLED | KX_FLAGHIDDEN | KX_FLAGNOFOCUS (DebugUI::SetActiveWindow
            // @0x828227E8 `andi. r11,r11,0x51`; GetNextActiveWindow @0x8281AEA0).
            bool        CanActivate() const
            {
                return (mxFlags & (KX_FLAGDISABLED | KX_FLAGHIDDEN | KX_FLAGNOFOCUS)) == 0;
            }
            // Flip the pin bit: `xori r11,r10,0x20; stw r11,8(r3)` in ScriptCommand_Window @0x82831A70.
            void        TogglePin() { mxFlags ^= KX_FLAGPINNED; }
            void        ApplyMovement(f32 lfDeltaX, f32 lfDeltaY);
            void        SetSize(f32 lfWidth, f32 lfHeight);
            void        SetPosition(f32 lfX, f32 lfY);
            void        SetCaption(const char* lpcCaption);

            f32 CalcScreenWidth();
            f32 CalcScreenHeight();
            f32 CalcCaptionWidth();
            f32 CalcCaptionHeight();

        protected:
            virtual void GetMenuPath(char* lpcBuffer, s32 liBufferLen);
            virtual void GetSelectedItemString(char* lpcBuffer, s32 liBufferLen) const;

            void                    ClampToScreen();
            const Palette&          GetPalette() const;
            const Metrics&          GetMetrics() const;
            Debug2DImmediateRender* Get2DRenderer() const;
            RGBA                    ScaleColour(RGBA lColour) const;

            const char* mpcCaption;
            s32         mxFlags;
            f32         mfTransparency;

        private:
            f32     mfX;
            f32     mfY;
            f32     mfWidth;
            f32     mfHeight;
            Window* mpDebugLinkedListNext;
        };
    }
}
