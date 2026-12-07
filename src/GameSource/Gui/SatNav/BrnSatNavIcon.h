#pragma once

#include <cstddef>            // offsetof (SatNavMapIcon::SetState container_of)
#include "types.hpp"
#include "BrnCommonTypes.h"        // Vector2 (rw::math::vpu::Vector2 - alignas(16) {x,y,z,w})
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h" // [F3] CgsGui::GuiComponent (CrashNavIconComponent base)
#include "GameSource/Gui/BrnGuiTextField.h"   // BrnGui::TextField (CrashNavMapIcon::mIconText, copied by operator=)
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptIconComponent.h" // the REAL BrnGui::FlaptIconComponent (SetState reach-back)
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"   // BrnFlapt::TextFieldRef (SatNavMapIcon::mIconText; Construct zeroes it)

namespace CgsGui { struct StateInterface; }   // Construct parameter (pointer-only)
namespace BrnFlapt { struct FileRef; }        // Prepare parameter (const-ref only)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. Layout from the DecFIGS dwarfdump
// (GameSource/Gui/SatNav/BrnSatNavIcon.h): both icon classes derive from BrnGui::MapIconBrnBase,
// which owns the position/rotation/alpha/state as NAMED members (the X360 setters are VMX stores
// of those fields - position is the 16-byte Vector2). Reconstructed addresses:
//   CrashNavMapIcon::SetAlpha    0x827DD5D0   ::SetRotation 0x827DD5B0
//   CrashNavMapIcon::SetState    0x827DD5F0   ::SetPosition 0x827DD568
//   SatNavMapIcon::GetPosition   0x8280FFC0   ::GetState    0x827DD7C0   ::SetState 0x827DD790
//
// Partial-layout note (same convention as BrnGameModule): only the members the reconstructed
// methods touch are declared. Each icon's `mIconText` (BrnGui::TextField by value in
// CrashNavMapIcon, TextFieldRef in SatNavMapIcon) plus the Construct/Prepare/Update/SetIconText
// virtuals are part of the full class but are NOT reconstructed here - they pull the (not-yet-
// reconstructed) TextField/Flapt/StateInterface types and land with the full TU. Real member
// names/types/order are preserved; offsets are X360 references (semantic parity, not byte-exact).

namespace BrnGui
{
    class  MapIconManager;          // the pool owner (BrnMapIconManager.h) -- friend, see below

    // ⭐ ODR FORK RETIRED (H3b, 2026-08-25): this header used to declare a LOCAL
    // `struct FlaptIconComponent { void* GotoAndStopLabel(const void*); }` stub for the
    // reach-back below. The REAL class (BrnGuiFlaptIconComponent.h, included above) has
    // GotoAndStopLabel as a *virtual* taking `const char*` -- the local fork mangled the
    // SetState call site to a symbol no TU defines AND bypassed the vtable dispatch. The
    // custom-renderer precedent (one bad header = N hollow shells) applies; the real
    // header is now the single definition.

    // Per-state Flapt animation-label table (X360 off_82F25A00, 53 entries -- one per
    // MapIconBrnBase::IconState). Values read off the image (h3b_dump.txt); defined in
    // BrnSatNavIcon.cpp.
    extern const char* const gaSatNavStateLabels[];

    // Common base of the map-icon classes (DWARF: BrnGui::MapIconBrnBase). Polymorphic in the
    // real game; the base setters write the shared fields, derived classes refine them (dirty
    // tracking / animation). Only the reconstructed virtuals are declared (see partial note).
    class MapIconBrnBase
    {
    public:
        enum IconState
        {
            E_ICONSTATE_INVISIBLE = 0,
            E_ICONSTATE_PLAYER_OFFLINE = 1,
            E_ICONSTATE_PLAYER_ONLINE = 2,
            E_ICONSTATE_PLAYER_YELLOW = 3,
            E_ICONSTATE_PLAYER_RED = 4,
            E_ICONSTATE_PLAYER_BLUE = 5,
            E_ICONSTATE_PLAYER_PINK = 6,
            E_ICONSTATE_PLAYER_GREEN = 7,
            E_ICONSTATE_PLAYER_ORANGE = 8,
            E_ICONSTATE_PLAYER_PURPLE = 9,
            E_ICONSTATE_PLAYER_CYAN = 10,
            E_ICONSTATE_PLAYER_WHITE = 11,
            E_ICONSTATE_PLAYER_GRAY = 12,
            E_ICONSTATE_PLAYER_BLACK = 13,
            E_ICONSTATE_RIVAL = 14,
            E_ICONSTATE_RIVAL_YELLOW = 15,
            E_ICONSTATE_RIVAL_RED = 16,
            E_ICONSTATE_RIVAL_BLUE = 17,
            E_ICONSTATE_RIVAL_PINK = 18,
            E_ICONSTATE_RIVAL_GREEN = 19,
            E_ICONSTATE_RIVAL_ORANGE = 20,
            E_ICONSTATE_RIVAL_PURPLE = 21,
            E_ICONSTATE_RIVAL_CYAN = 22,
            E_ICONSTATE_RIVAL_WHITE = 23,
            E_ICONSTATE_RIVAL_GRAY = 24,
            E_ICONSTATE_RIVAL_BLACK = 25,
            E_ICONSTATE_SATNAV_LANDMARK = 26,
            E_ICONSTATE_SATNAV_LANDMARKBEATEN = 27,
            E_ICONSTATE_SATNAV_LANDMARKTRACKED = 28,
            E_ICONSTATE_SATNAV_LANDMARKTRACKEDBEATEN = 29,
            E_ICONSTATE_SATNAV_LANDMARKFINISH = 30,
            E_ICONSTATE_SATNAV_LANDMARKFINISH_PENDING = 31,
            E_ICONSTATE_SATNAV_LANDMARKSTART = 32,
            E_ICONSTATE_SATNAV_LANDMARK_PENDING = 33,
            E_ICONSTATE_CRASHNAV_LANDMARKFINISH = 34,
            E_ICONSTATE_CRASHNAV_LANDMARKSTART = 35,
            E_ICONSTATE_CRASHNAV_JUNKYARD = 36,
            E_ICONSTATE_CRASHNAV_BODYSHOP = 37,
            E_ICONSTATE_CRASHNAV_GAS_STATION = 38,
            E_ICONSTATE_CRASHNAV_PAINT_SHOP = 39,
            E_ICONSTATE_SATNAV_FREEBURN_CHALLENGE = 40,
            E_ICONSTATE_SATNAV_JUNKYARD = 41,
            E_ICONSTATE_SATNAV_CAR_PARK = 42,
            E_ICONSTATE_SATNAV_BODYSHOP = 43,
            E_ICONSTATE_SATNAV_GAS_STATION = 44,
            E_ICONSTATE_SATNAV_PAINT_SHOP = 45,
            E_ICONSTATE_CRASHNAV_ONLINE_START_POINT = 46,
            E_ICONSTATE_CRASHNAV_ONLINE_FINISH_POINT = 47,
            E_ICONSTATE_CRASHNAV_ONLINE_CHECKPOINT = 48,
            E_ICONSTATE_CRASHNAV_PRERACE_START_POINT = 49,
            E_ICONSTATE_CRASHNAV_PRERACE_FINISH_POINT = 50,
            E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_START_POINT = 51,
            E_ICONSTATE_CRASHNAV_CUSTOMRENDERED_FINISH_POINT = 52,
            E_ICONSTATE_COUNT = 53,
        };

        // [H3c] the X360 vtable (image @0x820CEB40 crash-nav / @0x820CEB68 sat-nav) pins the
        // FULL base virtual set + order: Construct, SetPosition, SetRotation, SetAlpha,
        // SetState, SetIconText, GetPosition, GetState, Update (the DWARF's declaration
        // order, verbatim). The three rows added here (Construct/SetIconText/Update) carry
        // empty defaults: the sat-nav vtable's SetIconText and Update slots both hold the
        // ICF-folded empty function @0x8284CB38 (a bare blr), so an empty default IS the
        // X360 behaviour for the derived class that doesn't refine them.
        virtual void      Construct(const char* lpcName, CgsGui::StateInterface* lpStateInterface,
                                    const char* lpcParentName) { (void)lpcName; (void)lpStateInterface; (void)lpcParentName; }
        virtual void      SetPosition(Vector2 lv2Position) { mv2Position = lv2Position; }
        virtual void      SetRotation(f32 lfRotationInRadians) { mfRotationInRadians = lfRotationInRadians; }
        virtual void      SetAlpha(f32 lfAlpha) { mfAlpha = lfAlpha; }
        virtual void      SetState(IconState leState) { meState = leState; }
        virtual void      SetIconText(const char* lpcText, bool lbAlreadyLocalised) { (void)lpcText; (void)lbAlreadyLocalised; }
        virtual Vector2   GetPosition() const { return mv2Position; }
        virtual IconState GetState() const { return meState; }
        virtual void      Update() {}

    protected:
        Vector2   mv2Position;          // X360 +16 (16-byte VMX vector)
        f32       mfRotationInRadians;  // X360 +32
        f32       mfAlpha;              // X360 +36
        IconState meState;              // X360 +40
    };

    // Crash-nav map icon: ONE class with two bases, GuiComponent first and MapIconBrnBase second (PS3's
    // `_ZThn144_` thunks beside every override put the map-icon base 0x90 bytes in; ARTIST's element is
    // 0x1F0 bytes, its pool stride). Construct overrides the slot-0 virtual of BOTH bases, so ARTIST's
    // 0x824481A8 runs with the element as `this` and the 8-byte `Construct'adjustor{144}'` 0x827DD610 sits in
    // the map-icon vtable; every other override (SetPosition .. Update) is introduced by MapIconBrnBase and
    // takes the map-icon subobject as `this`. operator= is the class's own and copies from the element.
    // DWARF h:212 (muId h:278, mIconText h:283, the dirty flags h:289 / :290, SetDirty h:554).
    class CrashNavMapIcon : public CgsGui::GuiComponent, public MapIconBrnBase
    {
    public:
        u32 muId;                       // map-icon base +0x30 (element +0xC0)

        // @ 0x827DD568 - only flags dirty when the position actually changes.
        virtual void SetPosition(Vector2 lv2Position)
        {
            // DWARF: `if (lv2Position != mv2Position)` through rw::math::vpu::operator!= (CU BrnGuiCustomRendererUnity).
            // The rwmath header has no Vector2 compare yet; with one (operator!= as !(a == b), the "all equal" bit
            // `(cr6 >> 7) & 1` returned as bool) this function is exact (toy-verified, request to the sdk lane in
            // logs/gui.md). Until then the intrinsic sequence stays; its `= 0` is the stack store ARTIST has (0x827DD578).
            unsigned int luCompare = 0;
            __vcmpeqfpR(__vrlimi(lv2Position.mV, lv2Position.mV, 3, 2),
                        __vrlimi(mv2Position.mV, mv2Position.mV, 3, 2), &luCompare);
            if (((luCompare >> 7) & 1) == 0)
            {
                mv2Position = lv2Position;
                mbIsDirty = true;
            }
        }

        // @ 0x827DD5B0
        virtual void SetRotation(f32 lfRotationInRadians)
        {
            if (lfRotationInRadians != mfRotationInRadians)
            {
                mfRotationInRadians = lfRotationInRadians;
                mbIsDirty = true;
            }
        }

        // @ 0x827DD5D0
        virtual void SetAlpha(f32 lfAlpha)
        {
            if (lfAlpha != mfAlpha)
            {
                mfAlpha = lfAlpha;
                mbIsDirty = true;
            }
        }

        // @ 0x827DD5F0 - a state change dirties both the icon and its icon-state.
        virtual void SetState(IconState leState)
        {
            if (meState != leState)   // ARTIST cmpw r(meState), r4
            {
                meState = leState;
                mbIsDirty = true;
                mbDirtyIconState = true;
            }
        }

        virtual void SetIconText(const char* lpcText, bool lbAlreadyLocalised);

        // @ 0x8244F5D0 -- the per-frame COMMIT: push the dirty transform fields out to the component's apt view
        // state, then (separately) the icon-state label. MapIconManager::UpdateCrashNavIcons @0x825212C0 ends
        // every icon with it. The component is this class's GuiComponent base (ARTIST `this - 0x90`).
        virtual void Update();

        f32 GetAlpha() const { return mfAlpha; }        // @ 0x827DD... (BrnSatNavIcon.h:511)
        f32 GetRotation() const { return mfRotationInRadians; }

        // @ 0x824481A8 -- the element constructor, and (as the adjustor thunk 0x827DD610 `addi r3,r3,-0x90 ; b`)
        // the map-icon vtable's Construct: GuiComponent::Construct, then the embedded "Icon" text field parented
        // to the component's composed name, then the icon's seed state.
        virtual void Construct(const char* lpcName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpcParentName);

        // operator= (@ 0x8244BA18, DWARF h:212) is the compiler's: both bases, then the members; its one caller
        // is CrashNavIconRenderer::RenderDriveThroughs.

    private:
        // The manager's bind pass @0x82520CE8 raises the two dirty bytes inline after SetState.
        friend class  MapIconManager;

        TextField mIconText;     // map-icon base +0x34 == element +0xC4 (DWARF h:283)

        bool mbIsDirty;          // base +0x15C == element +0x1EC (DWARF h:289)
        bool mbDirtyIconState;   // base +0x15D == element +0x1ED (DWARF h:290)
    };

    // Sat-nav map icon. Set* changes push straight through the hosting Flapt component's
    // MovieClipRef (the X360 reaches it at `this - 0x18` == component +0x08 == mAptRef;
    // here via container_of + the public GetMovieClipRef accessor -- a raw console offset
    // applied to a host object is exactly the wheel-blanking defect class).
    class SatNavMapIcon : public MapIconBrnBase
    {
    public:
        // @ 0x82448340 [H3c] -- the pool bind: assert the name/interface, construct the
        // HOSTING FlaptIconComponent (the X360 calls FlaptIconComponent::Construct on
        // `this - 32`), zero the text-field ref and poison the cached transform state
        // (rotation FLT_MAX / alpha -1 / state E_ICONSTATE_COUNT) so the first real Set*
        // always pushes through to the clip. Body in BrnSatNavIcon.cpp (needs the
        // component type complete).
        void Construct(const char* lpcName, CgsGui::StateInterface* lpStateInterface,
                       const char* lpcParentName) ;

        // @ 0x827DD7C8 - push a changed position through to the apt clip (the X360
        // compares the {x,y} lanes -- the vrlimi merge replicates them across the
        // vector -- and on a change stores the full lane + MovieClipRef::SetPosition).
        void SetPosition(Vector2 lv2Position) ;

        // @ 0x827DD748 - push a changed rotation through to the apt clip.
        void SetRotation(f32 lfRotationInRadians) ;

        // @ 0x827DD768 - store a changed alpha. The X360 tail re-dispatches through its
        // OWN vtable slot (+0xC == SetAlpha itself); the second pass compares equal and
        // returns, so the net behaviour is the store -- the alpha never reaches the clip.
        void SetAlpha(f32 lfAlpha) ;

        // @ 0x8284CB38 (both) [H3c] -- the sat-nav vtable's SetIconText and Update slots
        // hold the same ICF-folded empty function (bare blr): both are no-ops. The
        // declarations exist in the DWARF (BrnSatNavIcon.cpp:395 / :350) but this build's
        // bodies are empty -- the inherited empty base defaults ARE the X360 behaviour,
        // so no override is declared here.

        // @ 0x8280FFC0
        Vector2 GetPosition() const  { return mv2Position; }

        // @ 0x827DD7C0
        IconState GetState() const  { return meState; }

        // @ 0x827DD790 - on a state change, drive the hosting Flapt component to the new state's
        // animation label. The icon is embedded inside a SatNavIconComponent (X360 at +32), so
        // this reaches the *containing* object (container_of) - not an own-field access. Body
        // below the host type (it needs SatNavIconComponent complete). ⭐ H3b: the console's
        // literal `this - 32` is replaced by the HOST layout's own offset -- a raw console
        // offset applied to a host object is exactly the wheel-blanking defect class.
        void SetState(IconState leState) ;

    private:
        // [H3c] DWARF BrnSatNavIcon.h:378 -- the icon's text-field handle (X360 icon
        // +0x30..+0x3B; Construct @0x82448340 zeroes its three pointer words).
        BrnFlapt::TextFieldRef mIconText;
    };

    // The Flapt animation component that hosts one SatNavMapIcon (the MapIconManager's
    // 16-element sat-nav icon pool, X360 element stride 0x60 with the icon at +32:
    // SetOwnerParameters @0x82520CE8 constructs the FlaptIconComponent base, then
    // SatNavMapIcon::Prepare on element+32's container).
    struct SatNavIconComponent : public FlaptIconComponent
    {
        SatNavMapIcon mIcon;   // X360 +32 (host offset differs -- pointers widen; reached by name)

        // @ 0x82448488 [H3c] (IDA "SatNavMapIcon::Prepare"; the X360 `this` is the
        // ELEMENT base -- SetOwnerParameters calls it on icon-32). Bind the named clip
        // through FlaptIconComponent::Prepare (no parent), then reset the embedded icon:
        // state COUNT (a direct store, forcing the SetState(INVISIBLE) below to fire the
        // label jump), rotation 0, alpha 0, state INVISIBLE, position zero.
        void Prepare(const char* lacName, const BrnFlapt::FileRef& lFile);
    };

    // @ 0x827DD790 (see the in-class comment).
    inline void SatNavMapIcon::SetState(IconState leState)
    {
        if (meState != leState)   // ARTIST cmpw r(meState), r4
        {
            meState = leState;
            SatNavIconComponent* lpComponent = reinterpret_cast<SatNavIconComponent*>(
                reinterpret_cast<char*>(this) - offsetof(SatNavIconComponent, mIcon));
            lpComponent->GotoAndStopLabel(gaSatNavStateLabels[leState]);
        }
    }

    // @ 0x827DD7C8 (see the in-class comment). The X360 vrlimi-merge compare reduces to
    // the {x,y} lane pair (lanes 2/3 are replaced by rotated copies of 0/1 on BOTH sides).
    inline void SatNavMapIcon::SetPosition(Vector2 lv2Position)
    {
        unsigned int luCompare;
        __vcmpeqfpR(__vrlimi(lv2Position.mV, lv2Position.mV, 3, 2),
                    __vrlimi(mv2Position.mV, mv2Position.mV, 3, 2), &luCompare);
        if ((luCompare & 0x80) == 0)
        {
            mv2Position = lv2Position;
            SatNavIconComponent* lpComponent = reinterpret_cast<SatNavIconComponent*>(
                reinterpret_cast<char*>(this) - offsetof(SatNavIconComponent, mIcon));
            lpComponent->GetMovieClipRef().SetPosition(lv2Position);
        }
    }

    // @ 0x827DD748 (see the in-class comment).
    inline void SatNavMapIcon::SetRotation(f32 lfRotationInRadians)
    {
        if (lfRotationInRadians != mfRotationInRadians)
        {
            mfRotationInRadians = lfRotationInRadians;
            SatNavIconComponent* lpComponent = reinterpret_cast<SatNavIconComponent*>(
                reinterpret_cast<char*>(this) - offsetof(SatNavIconComponent, mIcon));
            lpComponent->GetMovieClipRef().SetRotation(lfRotationInRadians);
        }
    }

    // @ 0x827DD768 (see the in-class comment -- the store IS the whole net behaviour).
    inline void SatNavMapIcon::SetAlpha(f32 lfAlpha)
    {
        if (lfAlpha != mfAlpha)
        {
            mfAlpha = lfAlpha;
        }
    }
}
