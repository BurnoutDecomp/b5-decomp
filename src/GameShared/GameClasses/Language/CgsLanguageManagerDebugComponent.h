#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"  // CgsDev::DebugComponent (real base)

// CgsLanguage::LanguageManagerDebugComponent - a debug HUD that dumps every LanguageManager value
// formatter (integer / percentage / currency / date / a family of time strings / small+large+smallest
// distance strings) against a set of fixed sample inputs, so localisation/formatting can be eyeballed
// on-screen. Derives from the real CgsDev::DebugComponent.
//
// Layout (DecFIGS DWARF CgsLanguageManagerDebugComponent.h + X360 binary offsets, all verified
// against the Construct/RenderHUD disassembly):
//   DebugComponent base sub-object    +0x00..+0x0B
//   mpLanguageManager                 +0x0C
//   mbShowDebugComponent              +0x10
//   mbShowKeys                        +0x11
//   mbShowLocalisedTextAsStars        +0x12
//   mapStars[5]                       +0x14   (star strings indexed by digit count)
//   mrPosX / mrPosY                   +0x28 / +0x2C
//   mrTextSpacing / mrTextSize        +0x30 / +0x34
//   mnNumber1 / mnNumber2 / mnCurrency+0x38 / +0x3C / +0x40
//   mnDays / mnMonths / mnYears       +0x44 / +0x48 / +0x4C
//   mnHours / mnMinutes               +0x50 / +0x54
//   mrSeconds                         +0x58
//   mrDistance                        +0x5C
//
// The X360 ledger attests Construct / DrawText / GetName / RenderHUD for this TU; the DWARF's
// OnActivate and the GetPath override are attested by the ARTIST vtable at 820CE2C0.
// ShowKeysOnly / ShowLocalisedTextAsStars have no X360
// symbol because they are INLINED: LanguageManager::PrepareFormattingStrings @0x82866028 / @0x82866034
// reads them as `lbz 0x6165(this)` / `lbz 0x6166(this)` (this component sits at LanguageManager+0x6154,
// so +0x11 / +0x12 -- mbShowKeys / mbShowLocalisedTextAsStars).

namespace CgsDev { struct Debug2DImmediateRender; }
namespace CgsLanguage { class LanguageManager; }

namespace CgsLanguage
{
    class LanguageManagerDebugComponent : public CgsDev::DebugComponent
    {
    public:
        void Construct( const LanguageManager* lpLanguageManager );   // @ 0x82860A68

        void RenderHUD( CgsDev::Debug2DImmediateRender* lpRender ) ;   // @ 0x82863930

        // DWARF CgsLanguageManagerDebugComponent.h:77 / :80, inlined on X360 (see the banner): the
        // two localisation-QA display modes LanguageManager consults.
        bool ShowKeysOnly() const             { return mbShowKeys; }
        bool ShowLocalisedTextAsStars() const { return mbShowLocalisedTextAsStars; }
        // DWARF :145. ARTIST expands it in LanguageManager::FindString (0x828647CC..0x828647E0).
        const char* GetStarString(s32 liLength) const
        {
            if (liLength > 5)
            {
                liLength = 5;
            }
            return mapStars[liLength - 1];
        }

    protected:
        const char* GetName() const ;   // @ 0x82860A58 -> "LanguageManager"
        // ARTIST vtable 0x820CE2C0, slot +0x10: original menu hierarchy.
        const char* GetPath() const  { return "Gui"; }
        virtual void OnActivate();

    private:
        // Draw a "<label><value>" pair at (lfX, lrY) - label, then value just past the label's width -
        // and advance lrY by one line (mrTextSpacing * mrTextSize). @ 0x82860E70.
        void DrawText( CgsDev::Debug2DImmediateRender* lpRender, const char* lpcLabel,
                       const char* lpcValue, f32 lfX, f32& lrY ) const;

        const LanguageManager* mpLanguageManager;     // +0x0C
        bool                   mbShowDebugComponent;   // +0x10
        bool                   mbShowKeys;             // +0x11
        bool                   mbShowLocalisedTextAsStars; // +0x12
        const char*            mapStars[5];            // +0x14
        f32                    mrPosX;                 // +0x28
        f32                    mrPosY;                 // +0x2C
        f32                    mrTextSpacing;          // +0x30
        f32                    mrTextSize;             // +0x34
        s32                    mnNumber1;              // +0x38
        s32                    mnNumber2;              // +0x3C
        s32                    mnCurrency;             // +0x40
        s32                    mnDays;                 // +0x44
        s32                    mnMonths;               // +0x48
        s32                    mnYears;                // +0x4C
        s32                    mnHours;                // +0x50
        s32                    mnMinutes;              // +0x54
        f32                    mrSeconds;              // +0x58
        f32                    mrDistance;             // +0x5C
    };
}
