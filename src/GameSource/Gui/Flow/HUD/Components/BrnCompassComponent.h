#ifndef BRN_COMPASS_COMPONENT_H
#define BRN_COMPASS_COMPONENT_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                                                      // Vector2 / Vector3 (16-byte VMX; embedded initial positions)
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptComponent.h"     // BrnFlaptComponent (base); forwards CgsGui::StateInterface + BrnFlapt::FileRef
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptIconComponent.h" // BrnGui::FlaptAnimatorComponent (mPlayerMarkerAnimator)
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"                           // BrnFlapt::MovieClipRef (embedded clips)
#include "GameShared/GameClasses/Language/CgsSku.h"                              // CgsLanguage::ELanguage (FormatDirectionLetters param)
#include "GameShared/GameClasses/Core/CgsAssert.h"                               // CGS_ASSERT (the inlined SetGuiCachePointer leaf)
#define CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnCompassComponent.h"

namespace BrnGameState { class LandmarkIndex; }   // ShowLandmarkOnCompass param (by value; complete type pulled in the .cpp)

// ============================================================================
// GameSource/Gui/Flow/HUD/Components/BrnCompassComponent.h
//
// BrnGui::CompassComponent -- the race HUD's rotating compass strip. Derives from
// BrnFlaptComponent and drives an apt "compass view" movie clip (scrolled by the
// player heading) plus a destination-marker clip (placed by relative bearing),
// with an embedded FlaptAnimatorComponent that plays the on/off-route player-marker
// state and cached initial clip positions used as the strip origin.
//
// Member names/types/enum + byte offsets from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameSource/Gui/Flow/Hud/Components/BrnCompassComponent.h),
// gated on the X360 ledger.
//
// CompassComponent is NON-polymorphic (no own vptr): the base BrnFlaptComponent
// (sizeof 0x0C, base at +0x00) is followed directly by the first own member
// (mPlayerMarkerAnimator @ +0x0C).
//
// LAYOUT (X360-attested by SetBearing @0x8241EC38, SetMarkerPos @0x8241ED10,
// UpdatePlayerMarkerState @0x8241EBA8):
//   +0x00  BrnFlaptComponent base
//   +0x0C  mPlayerMarkerAnimator   FlaptAnimatorComponent (sizeof 0x38)  [Run() @ this+0xC]
//   +0x44  mpGuiCache              GuiCache*                             [DWARF order; untouched by this batch]
//   +0x48  mePlayerOnTrack         EPlayerRouteState                     [lwz/stw 0x48]
//   +0x4C  mCompassViewMovie       MovieClipRef (8 bytes)                [SetPosition on this+0x4C]
//   +0x54  mDestMarkerMovie        MovieClipRef (8 bytes)                [SetPosition/SetVisible on this+0x54]
//   +0x60  mv2InitialViewPos       Vector2 (16 bytes)                    [lvx128/lfs 0x60]
//   +0x70  mv2InitialDestMarkerPos Vector2 (16 bytes)                    [lvx128/lfs 0x70]
//   +0x80  mfSingleViewLength      f32                                   [lfs 0x80]
// All member access is BY NAME.
//
// Only the three functions of this batch are bodied so far; grow this header
// additively as the remaining CompassComponent TUs land.
// ============================================================================

namespace BrnGui
{
    class GuiCache;   // stored by-pointer only

    class CompassComponent : public BrnFlaptComponent
    {
    public:
        // BrnCompassComponent.h:96 -- the player's route-tracking state; indexes both
        // the assert bound and the KAPC_PLAYER_ROUTE_STATES frame-name table.
        enum EPlayerRouteState
        {
            E_PLAYER_ROUTE_ON_COURSE            = 0,
            E_PLAYER_ROUTE_OFF_COURSE           = 1,
            E_PLAYER_ROUTE_WITHIN_NORMAL_BOUNDS = 2,
            E_PLAYER_ROUTE_COUNT                = 3,
        };

        // @ 0x82411568 -- adopt the state channel (via the base), construct the embedded
        // player-marker animator against it, and reset the cache pointer + route state.
        void Construct(const char* lacName, CgsGui::StateInterface* lpStateInterface,
                       const char* lacParentName, s32 liParentAptLayer);

        // @ 0x8241F8A0 -- resolve the compass component out of lFile, bind its view /
        // destination-marker clips, cache the strip origin positions + single-view length,
        // build the player-marker animator name and prepare it, then format the N/E/S/W
        // direction letters for the current language on all six view sub-clips.
        void Prepare(const char* lacName, const BrnFlapt::FileRef& lFile);

        // @ 0x8242E160 -- per-frame: scroll the compass to the player heading, then show
        // the destination/checkpoint/challenge marker for the current game mode (or hide it).
        void Update();

        // @ 0x824115E8 -- play the visible / transin / invisible / transout timeline label
        // on the component's own apt clip.
        void SetVisibility(bool lbVisible, bool lbImmediate);

        // ADDITIVE GROW ([stuntrace wS2] wave, 2026-08-27). DWARF-declared
        // (BrnCompassComponent.h:101 `void SetGuiCachePointer(BrnGui::GuiCache *)`), but the
        // X360 compiler INLINED it at every call site -- there is no symbol for it in
        // func_index.tsv -- so the body is reconstructed here from the one attested call
        // site rather than in the .cpp. RaceMainHudState::UpdateWFInit @0x82480200 emits it
        // as the assert + store pair
        //     0x8248065C  cmplwi cr6, r29, 0
        //     0x82480664  bl CgsDev::Assert::BeginAssert           ; "lpGuiCache",
        //     0x8248066C  li r5, 0xD0                              ;  BrnCompassComponent.h:208
        //     0x82480684  stw r29, 0x66C4(r31)                     ; == this(+0x6680) + 0x44
        // -- i.e. the assert is INSIDE this leaf (its line 208 is this header's, not the
        // state's) and the store lands on mpGuiCache at +0x44. The assert is non-gating on
        // console: the store follows unconditionally.
        void SetGuiCachePointer(GuiCache* lpGuiCache)
        {
            CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 208);   // BrnCompassComponent.h:208
            mpGuiCache = lpGuiCache;
        }

    private:
        // @ 0x8241EBA8 -- on a state change, latch it and play the matching animator
        // frame (KAPC_PLAYER_ROUTE_STATES). No-op if unchanged.
        void UpdatePlayerMarkerState(EPlayerRouteState lePlayerOnTrack);

        // @ 0x82428C68 -- resolve a landmark index to its sat-nav icon world position and
        // place it on the compass at the given player heading.
        void ShowLandmarkOnCompass(BrnGameState::LandmarkIndex lLandmark, f32 lfBearing);

        // @ 0x82428CC0 -- while a freeburn challenge is active with a trigger location,
        // place its trigger region on the compass. Returns true when it drew a marker.
        bool ShowChallengeOnCompass(f32 lfBearing);

        // @ 0x8241FC10 -- place a world-space destination on the compass strip: bearing =
        // signed angle between the camera->destination vector and world north, mapped to
        // the marker position (and the on/off-route player-marker state). RECONSTRUCTED
        // in the .cpp (p0 wave 2026-09-08); the "un-recoverable rodata" it was parked on
        // is the north/up frame plus 2*pi and 180/pi.
        void ShowPositionOnCompass(Vector3 lv3Destination, f32 lfBearing);

        // @ 0x82411640 -- set the East_mc / West_mc child clips of lpMovieClipRef to the
        // per-language direction-letter frame. RECONSTRUCTED in the .cpp (p0 wave
        // 2026-09-08) together with the two E_LANGUAGE_TOTAL-entry label tables, which
        // read out of the shipped image rather than being fabricated.
        void FormatDirectionLetters(CgsLanguage::ELanguage leLanguage,
                                    BrnFlapt::MovieClipRef* lpMovieClipRef);

        // @ 0x8241EC38 -- scroll the compass view clip to the given heading (degrees).
        void SetBearing(f32 lfBearing);

        // @ 0x8241ED10 -- place (or hide) the destination-marker clip by relative bearing.
        void SetMarkerPos(f32 lfMarkerBearing, bool lbShowMarker);

        // BrnCompassComponent.h:139 -- turns an angle by whole ranges until it lies between the two limits.
        f32 FindAngleInRange(f32 lfVal, f32 lfMin, f32 lfMax);

        // BrnCompassComponent.h:105 -- per-route-state animator frame names, indexed by
        // EPlayerRouteState. An attested class static; all three entries are recovered
        // in the .cpp (p0 wave 2026-09-08) -- "onTrack" / "offTrack" / "neither".
        static const char* KAPC_PLAYER_ROUTE_STATES[E_PLAYER_ROUTE_COUNT];
        static const char KAC_PLAYER_MARKER_ANIMATOR_VARNAME[];   // h:111
        static const f32 KF_CORRECT_BEARING_LEEWAY;                 // h:113

        // BrnCompassComponent.h:44
        typedef FlaptAnimatorComponent MarkerAnimatorType;
        static const char* KAPC_FRAMES_EAST[CgsLanguage::E_LANGUAGE_TOTAL];
        static const char* KAPC_FRAMES_WEST[CgsLanguage::E_LANGUAGE_TOTAL];

        MarkerAnimatorType     mPlayerMarkerAnimator;    // +0x0C
        GuiCache*              mpGuiCache;               // +0x44
        EPlayerRouteState      mePlayerOnTrack;          // +0x48
        BrnFlapt::MovieClipRef mCompassViewMovie;        // +0x4C
        BrnFlapt::MovieClipRef mDestMarkerMovie;         // +0x54
        Vector2                mv2InitialViewPos;        // +0x60
        Vector2                mv2InitialDestMarkerPos;  // +0x70
        f32                    mfSingleViewLength;       // +0x80
    };
}


namespace BrnGui {
    // @ 0x8241EBA8 -- when the player's on/off-route state changes, remember it and
    // play the matching animator frame (the per-state frame-name table, XEX .data
    // off_82F248AC). No-op when the state is unchanged.
    inline void CompassComponent::UpdatePlayerMarkerState(EPlayerRouteState lePlayerOnTrack)
    {
        CGS_ASSERT_AT((E_PLAYER_ROUTE_ON_COURSE <= lePlayerOnTrack) && (E_PLAYER_ROUTE_COUNT > lePlayerOnTrack),
            "(E_PLAYER_ROUTE_ON_COURSE <= lePlayerOnTrack) && (E_PLAYER_ROUTE_COUNT > lePlayerOnTrack)",
                CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 255 /* ARTIST 0x8241EBDC */);


        if (lePlayerOnTrack != mePlayerOnTrack)
        {
            mePlayerOnTrack = lePlayerOnTrack;
            mPlayerMarkerAnimator.Run(KAPC_PLAYER_ROUTE_STATES[lePlayerOnTrack]);
        }
    }

    // @ 0x8241EC38 -- rotate the compass view clip so bearing (degrees, 0..360) maps
    // linearly onto the strip: X = (lfBearing/360) * mfSingleViewLength + initialX,
    // keeping the clip's initial Y. The X360 copies the whole initial-position vector
    // to a stack temp, overwrites only its X lane, then hands it to SetPosition.
    inline void CompassComponent::SetBearing(f32 lfBearing)
    {
        CGS_ASSERT_AT(lfBearing >= -0.1,
            "lfBearing >= -0.1", CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 298 /* ARTIST 0x8241EC78 */);            // BrnCompassComponent.h:298
        CGS_ASSERT_AT(lfBearing <= 360.1f,
            "lfBearing <= 360.1f", CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 299 /* ARTIST 0x8241ECA4 */);        // BrnCompassComponent.h:299

        // flt_82004920 == 0.0027777778 == 1/360 (degrees -> [0,1] strip fraction).
        Vector2 lPos = mv2InitialViewPos;
        lPos.mV.x = (lfBearing * (1.0f / 360.0f)) * mfSingleViewLength + mv2InitialViewPos.mV.x;
        mCompassViewMovie.SetPosition(lPos);
    }

    // BrnCompassComponent.h:223, locals :225 / :226; ARTIST expands it at both uses (0x8241FD9C, 0x8241FDD4 on).
    inline f32 CompassComponent::FindAngleInRange(f32 lfVal, f32 lfMin, f32 lfMax)
    {
        f32 lfFullRange = lfMax - lfMin;
        f32 lfReturnVal = lfVal;
        while (lfReturnVal < lfMin)
            lfReturnVal += lfFullRange;
        while (lfReturnVal > lfMax)
            lfReturnVal -= lfFullRange;
        return lfReturnVal;
    }

    // @ 0x8241ED10 -- place the destination marker on the compass strip when it should
    // be shown; otherwise just hide the marker clip. When shown, the marker bearing
    // (-180..180) maps linearly the same way SetBearing maps the compass view.
    inline void CompassComponent::SetMarkerPos(f32 lfMarkerBearing, bool lbShowMarker)
    {
        CGS_ASSERT_AT(lfMarkerBearing >= -180.1,
            "lfMarkerBearing >= -180.1", CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 335 /* ARTIST 0x8241ED4C */);     // BrnCompassComponent.h:335

        CGS_ASSERT_AT(lfMarkerBearing <= 180.1f,
            "lfMarkerBearing <= 180.1f", CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H, 336 /* ARTIST 0x8241ED78 */);     // BrnCompassComponent.h:336


        if (lbShowMarker)
        {
            // flt_82004920 == 0.0027777778 == 1/360.
            Vector2 lPos = mv2InitialDestMarkerPos;
            lPos.mV.x = (lfMarkerBearing * (1.0f / 360.0f)) * mfSingleViewLength + mv2InitialDestMarkerPos.mV.x;
            mDestMarkerMovie.SetPosition(lPos);
        }
        else
        {
            mDestMarkerMovie.SetVisible(lbShowMarker);
        }
    }
}

#endif // BRN_COMPASS_COMPONENT_H

#undef CGS_ARTIST_FILE_BRNCOMPASSCOMPONENT_H
