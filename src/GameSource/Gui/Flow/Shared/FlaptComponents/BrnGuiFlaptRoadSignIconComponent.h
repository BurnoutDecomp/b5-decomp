#ifndef BRN_GUI_FLAPT_ROAD_SIGN_ICON_COMPONENT_H
#define BRN_GUI_FLAPT_ROAD_SIGN_ICON_COMPONENT_H

#include "types.hpp"
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponent.h"
#include "BrnCommonTypes.h"                              // Vector2, Vector4, CgsID
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"   // BrnFlapt::MovieClipRef (embedded by value)
#include "GameSource/Gui/BrnGuiShared.h"                 // BrnGui::ERoadIcon

// ============================================================================
// GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.h
//
// BrnGui::FlaptRoadSignIconComponent -- an apt-driven sat-nav road sign. It drives
// one apt movie clip (mAptRef) holding the road-sign artwork plus a second clip
// (mPostMovieClip, the "SignPole") and exposes Display*/SetColour entry points that
// pick the sign label by road id / icon name and tint the sign text. Derives (in the
// PS3 DWARF) from BrnFlaptComponent. Reconstructed from BURNOUT_X360_ARTIST.XEX;
// member names/types/enums pinned from the DecFIGS DWARF
// (BrnGuiFlaptRoadSignIconComponent.h), gated on the X360 ledger.
//
// Native XDK inheritance places BrnFlaptComponent at +0x10 and the Vector2 at
// +0x20. ARTIST 8241CB68 writes the base at +0x10 and the remaining fields
// through +0x48; the natural class extent is 0x50.
// ============================================================================

namespace CgsGui
{
    struct StateInterface;   // stored by-pointer only (see BrnGuiFlaptComponent.h)
}

namespace BrnFlapt
{
    struct FileRef;          // by const-reference in Prepare; full type via the .cpp
}

namespace BrnGui
{
    struct FlaptRoadSignIconComponent : public BrnFlaptComponent
    {
        // BrnGuiFlaptRoadSignIconComponent.h:52 (DWARF) -- which of the seven sign
        // shapes/layouts the sign uses. E_ICON_TYPE_COUNT is the "unset" sentinel
        // Construct installs.
        enum EIconType
        {
            E_ICON_TYPE_A     = 0,
            E_ICON_TYPE_B     = 1,
            E_ICON_TYPE_C     = 2,
            E_ICON_TYPE_D     = 3,
            E_ICON_TYPE_E     = 4,
            E_ICON_TYPE_F     = 5,
            E_ICON_TYPE_G     = 6,
            E_ICON_TYPE_COUNT = 7,
        };

        // BrnGuiFlaptRoadSignIconComponent.h:65 (DWARF) -- the sign's colour scheme,
        // selecting both the "bg" clip's colour label and the road-text tint.
        enum ESignColour
        {
            E_SIGN_COLOUR_GREEN  = 0,
            E_SIGN_COLOUR_RED    = 1,
            E_SIGN_COLOUR_SILVER = 2,
            E_SIGN_COLOUR_GOLD   = 3,
            E_SIGN_COLOUR_COUNT  = 4,
        };

        // ---- bodied in BrnGuiFlaptRoadSignIconComponent.cpp ----------------------

        // Construct @ 0x8241CB68 -- bind the state interface, clear both clip handles,
        // zero the world position / road id, default the icon type to the unset
        // sentinel and the colour/flags to 0. DWARF shape
        // Construct(const void*, StateInterface*, const void*); the body uses only the
        // state interface (r5).
        virtual void Construct(const void* lpDEBUGName,
                               CgsGui::StateInterface* lpStateInterface,
                               const void* lpcParentName);

        // Prepare @ 0x8241CC18 -- resolve the named component out of lFile, bind+reset
        // its movie clip into mAptRef, then bind the "SignPole" child clip into
        // mPostMovieClip. DWARF shape Prepare(const char*, const FileRef&).
        virtual void Prepare(const char* lacName, const BrnFlapt::FileRef& lFile);

        // DisplayRoad @ 0x82427E58 -- play the road clip on the lpcRoadName label, show
        // the post if it exists (lbVisible), and make the sign visible the first time.
        void DisplayRoad(const char* lpcRoadName, bool lbVisible);

        // DisplayRoadFromCgsID @ 0x8242DBD0 -- format the road id (special-cased to the
        // "RD_EXIT" sign for the EXIT road) and route to the matching DisplayRoad.
        void DisplayRoadFromCgsID(CgsID lRoadId, bool lbVisible);

        // DWARF BrnGuiFlaptRoadSignIconComponent.h:129: the road and the colour of its sign.
        void DisplayColouredRoadFromCgsID(CgsID lRoadID, bool lbShowPost, ESignColour leBackgroundColour);

        // FindRoadFromName @ 0x8241CD08 -- linear-search the road-icon name table for
        // lpIconName and return the matching ERoadIcon (asserts on no match).
        ERoadIcon FindRoadFromName(const char* lpIconName);

        // DWARF BrnGuiFlaptRoadSignIconComponent.cpp:134 -- place the sign clip, if it is bound. ARTIST
        // inlines it in RoadRuleComponent::UpdateRoadSignDistance (0x8242B128..0x8242B168).
        void SetScreenPosition(Vector2 lv2ScreenPosition);

        // SetColour @ 0x82427F30 -- store the sign colour, then (if the sign clip is
        // bound) recolour the "bg" clip's colour label and tint the "RoadText" clip
        // from the colour tables.
        void SetColour(ESignColour leSignColour);

        // ADDITIVE GROW (RoadRuleComponent::HandleUpcomingRoadEvent @0x82441338 reads
        // the sign's colour word @this+0x3C): X360 header-inline.
        ESignColour GetSignColour() const { return meSignColour; }

        // ADDITIVE GROW (RoadRuleComponent::UpdateRoadSignDistance @0x8242B128 reaches
        // the sign's clip handle -- lwz +0x14 gate + MovieClipRef::SetPosition on
        // &sign->mAptRef): the same accessor pattern BrnFlaptComponent exposes.
        BrnFlapt::MovieClipRef&       GetMovieClipRef()       { return mAptRef; }
        const BrnFlapt::MovieClipRef& GetMovieClipRef() const { return mAptRef; }

        // DisplayRoad(ERoadIcon, bool) @ 0x8242DAE8 -- the icon-id overload that
        // DisplayRoadFromCgsID routes to once it has resolved the icon id: composes
        // "RD_<name-table entry>" and forwards to the label overload. Bodied in this
        // TU's cpp (H2 wave, 2026-08-25 -- the old "own TU" park is retired).
        void DisplayRoad(ERoadIcon leRoadIcon, bool lbVisible);

    private:
        // Native base, vptr and vector alignment are supplied by the compiler.
        Vector2                 mv2WorldPos;        // +0x20
        CgsID                   mRoadId;            // +0x30
        EIconType               meIconType;         // +0x38
        ESignColour             meSignColour;       // +0x3C
        bool                    mbTimeRuled;        // +0x40
        bool                    mbCrashRuled;       // +0x41
        bool                    mbShowPost;         // +0x42
        bool                    mbSignVisible;      // +0x43
        BrnFlapt::MovieClipRef  mPostMovieClip;     // +0x44

        // DWARF BrnGuiFlaptRoadSignIconComponent.cpp:48 -- a plain `const char*` static (the
        // pointer itself is not const): ARTIST loads it from .data 0x82F253F0 (`lwz r6`) in
        // DisplayRoadFromCgsID @0x8242DC24 and DisplayRoad(ERoadIcon) @0x8242DBAC.
        static const char*      mpRoadPrefix;

    private:
        static const char* KAPC_SIGN_COLOURS[4];   // DWARF BrnGuiFlaptRoadSignIconComponent.cpp:31
        static Vector4 KAV4_SIGN_TEXT_COLOURS[4];  // DWARF cpp:39, declared at h:163 (ARTIST 0x82FB29A0, filled by the thunk 0x82C50BC8)
    };
}

#endif // BRN_GUI_FLAPT_ROAD_SIGN_ICON_COMPONENT_H
