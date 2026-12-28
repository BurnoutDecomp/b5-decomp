// ===================================================================================
// BrnGui::FlaptRoadSignIconComponent  -- apt sat-nav road-sign component
//   GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.cpp
//
//   Construct             @ 0x8241CB68
//   Prepare               @ 0x8241CC18
//   FindRoadFromName      @ 0x8241CD08
//   DisplayRoad(char*)    @ 0x82427E58
//   SetColour             @ 0x82427F30
//   DisplayRoadFromCgsID  @ 0x8242DBD0
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. All are non-static members (asm:
// r3 = this). Member access is BY NAME throughout (the flat attested layout lives in
// the header). The X360 Begin/StrStream/Fire/End dev-assert sequences fold into
// CGS_ASSERT(cond,"msg") per the module house style (file/line via __FILE__/__LINE__);
// the asserts whose message the X360 streamed together from literal fragments + a value
// (FindRoadFromName's "Unable to find a valid icon name (...)" and SetColour's
// "Invalid colour (...)") are folded to a single CGS_ASSERT carrying the literal
// message, matching the sibling FlaptIconComponent / FlaptTimerFieldComponent style.
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/FlaptComponents/BrnGuiFlaptRoadSignIconComponent.cpp"
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"            // BrnFlapt::FileRef::FindComponent
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"  // MovieClipInstance::ResetTimeline
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

namespace BrnGui
{
    // off_82F27C98 .. off_82F27D98 (X360) -- the road-icon name table declared in
    // BrnGuiShared.h. H2 (2026-08-25): the 64 strings READ OFF THE IMAGE
    // (h2_dump2.txt) -- each is exactly the ERoadIcon enum value's numeric suffix
    // (the apt timeline-label code for that road's sign artwork). Defined here, the
    // FindRoadFromName consumer's TU (amends the header's "BrnGuiShared's own data
    // TU" note -- no such TU exists; this is the single definition).
    const char* KAPC_ROADICON_FRAME_NAMES[E_ROADICON_COUNT] =
    {
        "397134", "394306", "535195", "505312", "393062", "396133", "394474", "386215",
        "394965", "385737", "392688", "393166", "397409", "396228", "385860", "392532",
        "392323", "396706", "393198", "395917", "392997", "393860", "396988", "396188",
        "397165", "395490", "387153", "393756", "392684", "394853", "506394", "394273",
        "396114", "395952", "396456", "393760", "397201", "396742", "390723", "397455",
        "561416", "396460", "383595", "396718", "561415", "387198", "397601", "395656",
        "386734", "397702", "395197", "506519", "395600", "392589", "393911", "394487",
        "397348", "393900", "393120", "387078", "393762", "535196", "561121", "561413",
    };

    // off_82F253DC (X360) -- the per-colour "bg" timeline-label names, indexed by
    // ESignColour (the asm tags index 0 == "Green"); SetColour goto-and-plays the
    // "bg" child clip on this label. Recovered from the ESignColour names + the X360
    // "Green" hint (label strings, not byte-uncertain data).
    const char* FlaptRoadSignIconComponent::KAPC_SIGN_COLOURS[4] = {
        "Green",   // E_SIGN_COLOUR_GREEN
        "Red",     // E_SIGN_COLOUR_RED
        "Silver",  // E_SIGN_COLOUR_SILVER
        "Gold",    // E_SIGN_COLOUR_GOLD
    };

    // DWARF cpp:39 `Vector4 KAV4_SIGN_TEXT_COLOURS[4]` (a private class static, header :163), indexed by
    // ESignColour; SetColour passes KAV4_SIGN_TEXT_COLOURS[meSignColour] to the "RoadText" clip's
    // MovieClipRef::SetColour. The image slot (0x82FB29A0) reads zero because the X360 fills the table at
    // start-up: the dynamic initializer 0x82C50BC8 stores each row's four f32 from the .rdata words
    // 0x820543E0 (0.8984375) / 0x820543DC / 0x820543D8 / 0x820543D4 / 0x820543D0 / 0x820543CC / 0x82046E00
    // and 0x82001C98 (1.0), then copies the rows with lvx128 / stvx128. Green / red signs carry near-white
    // text; silver / gold carry dark text.
    Vector4 FlaptRoadSignIconComponent::KAV4_SIGN_TEXT_COLOURS[4] =
    {
        Vector4(0.8984375f,  0.8984375f, 0.8984375f,  1.0f),   // E_SIGN_COLOUR_GREEN  (0x3F660000 x3)
        Vector4(0.8984375f,  0.8984375f, 0.8984375f,  1.0f),   // E_SIGN_COLOUR_RED
        Vector4(0.0859375f,  0.09375f,   0.10546875f, 1.0f),   // E_SIGN_COLOUR_SILVER (0x3DB0 / 3DC0 / 3DD8)
        Vector4(0.11328125f, 0.1015625f, 0.0625f,     1.0f),   // E_SIGN_COLOUR_GOLD   (0x3DE8 / 3DD0 / 3D80)
    };

    // off_82F253F0[0] (X360) == "RD_" -- the road-sign label prefix DisplayRoadFromCgsID
    // prepends to the special "EXIT" road name (DWARF mpRoadPrefix, .cpp:48).
    const char* FlaptRoadSignIconComponent::mpRoadPrefix = "RD_";

    // The EXIT road's CgsID. The X360 builds this 64-bit literal inline
    // (0x684561A1 << 32 | 0x68000000) and compares the incoming road id against it;
    // it is CgsIDCompress("EXIT"). Special-cased because the EXIT sign uses the fixed
    // "RD_EXIT" label rather than a numeric road code.

    // Scratch buffer length the X360 passes to SPrintf for the formatted road id
    // (32 for the "RD_<name>" path, 31 + explicit NUL for the "%llu" path).
    static const u32 KU_ROAD_NAME_BUFFER_LEN = 32;

    // @ 0x8241CB68 -- bind the state interface and clear every clip/id/flag.
    void FlaptRoadSignIconComponent::Construct(const void* /*lpDEBUGName*/,
                                               CgsGui::StateInterface* lpStateInterface,
                                               const void* /*lpcParentName*/)
    {
        CGS_ASSERT_AT(lpStateInterface != 0, "lpStateInterface", CGS_ARTIST_FILE, 72);
        // The header-inline base Construct with its own BrnGuiFlaptComponent.h:113 assert
        // (ARTIST 0x8241CBB4).
        BrnFlaptComponent::Construct(lpStateInterface);

        mv2WorldPos.SetZero();

        // The scalars in ARTIST's store order (0x8241CBF0..0x8241CC04), then the post clip's
        // SetInvalid (DWARF lists the two MovieClipRef::SetInvalid calls).
        meIconType    = E_ICON_TYPE_COUNT;
        mRoadId       = 0;
        meSignColour  = E_SIGN_COLOUR_GREEN;
        mbSignVisible = false;
        mbTimeRuled   = false;
        mbCrashRuled  = false;

        mPostMovieClip.SetInvalid();
    }

    // @ 0x8241CC18 -- bind the named component clip, reset its timeline, then bind the
    // "SignPole" child clip into mPostMovieClip.
    void FlaptRoadSignIconComponent::Prepare(const char* lacName,
                                             const BrnFlapt::FileRef& lFile)
    {
        CGS_ASSERT_AT(lacName != 0, "lacName", CGS_ARTIST_FILE, 99);
        BrnFlaptComponent::Prepare(lacName, lFile, NULL);

        mPostMovieClip = mAptRef.FindChildMovieClip("SignPole");
    }

    // DWARF :134 (PS3 line table: one statement at :136, the bound test and the clip's SetPosition).
    void FlaptRoadSignIconComponent::SetScreenPosition(Vector2 lv2ScreenPosition)
    {
        if (mAptRef.IsValid())
        {
            mAptRef.SetPosition(lv2ScreenPosition);
        }
    }

    // @ 0x82427E58 -- play the road clip on lpcRoadName, show the post if present, and
    // make the sign clip visible the first time it is displayed.
    void FlaptRoadSignIconComponent::DisplayRoad(const char* lpcRoadName, bool lbVisible)
    {
        CGS_ASSERT_AT(lpcRoadName != 0, "NULL != lpcRoadName", CGS_ARTIST_FILE, 198 /* ARTIST 0x82427E94 */);
        CGS_ASSERT_AT(lpcRoadName[0] != '\0', "'\\0' != lpcRoadName[0]", CGS_ARTIST_FILE, 199 /* ARTIST 0x82427EBC */);

        if (mAptRef.mpMovieClipInst != 0)
        {
            mAptRef.GotoAndPlayLabel(lpcRoadName);

            if (mPostMovieClip.mpMovieClipInst != 0)
            {
                mPostMovieClip.SetVisible(lbVisible);
            }

            if (mAptRef.mpMovieClipInst != 0 && mbSignVisible != true)   // ARTIST 0x82427F08 cmplwi r11,1 / beq
            {
                mAptRef.SetVisible(true);
                mbSignVisible = true;
            }
        }
    }

    // @ 0x8242DBD0 -- format the road id and route to the right DisplayRoad overload.
    // EXIT is special-cased to the fixed "RD_EXIT" label; every other road formats its
    // numeric id, resolves it to an ERoadIcon and uses the icon-id overload.
    void FlaptRoadSignIconComponent::DisplayRoadFromCgsID(CgsID lRoadId, bool lbVisible)
    {
        char lacRoadName[KU_ROAD_NAME_BUFFER_LEN];

        if (lRoadId == KID_ROAD_EXIT)
        {
            CgsCore::SPrintf(lacRoadName, KU_ROAD_NAME_BUFFER_LEN, "%s%s",
                             mpRoadPrefix, "EXIT");
            DisplayRoad(lacRoadName, lbVisible);
        }
        else
        {
            CgsCore::SPrintf(lacRoadName, KU_ROAD_NAME_BUFFER_LEN - 1, "%llu", lRoadId);
            lacRoadName[KU_ROAD_NAME_BUFFER_LEN - 1] = '\0';

            ERoadIcon leRoadIcon = FindRoadFromName(lacRoadName);
            DisplayRoad(leRoadIcon, lbVisible);
        }
    }

    // @ 0x82427F30 -- store the sign colour and, if the sign clip is bound, recolour the
    // "bg" clip's label and tint the "RoadText" clip from the colour tables.
    void FlaptRoadSignIconComponent::SetColour(ESignColour leSignColour)
    {
        // ARTIST 0x82427F44..0x82427FEC: `cmpwi 0 ; blt`, `cmpwi 4 ; blt`, then the streamed message
        // "Invalid colour (" << value << ") \n" (0x82052354, operator<<(s32) 0x821F0E50, 0x82008DBC), the
        // .cpp path and `li r5, 0x11F` (287).
        CGS_ASSERT_STREAM_AT(leSignColour >= 0 && leSignColour < E_SIGN_COLOUR_COUNT,
                             "Invalid colour (" << leSignColour << ") \n", CGS_ARTIST_FILE, 287);

        meSignColour = leSignColour;

        if (mAptRef.mpMovieClipInst != 0)
        {
            BrnFlapt::MovieClipRef lBackgroundClip = mAptRef.FindChildMovieClipOnFrame("bg");
            lBackgroundClip.GotoAndPlayLabel(KAPC_SIGN_COLOURS[meSignColour]);

            BrnFlapt::MovieClipRef lRoadTextClip = mAptRef.FindChildMovieClipOnFrame("RoadText");
            lRoadTextClip.SetColour(KAV4_SIGN_TEXT_COLOURS[meSignColour]);   // `lvx128 v1, r10, r11`
        }
    }

    // DWARF .cpp:251 (PS3 0x3F23C4: DisplayRoadFromCgsID, then SetColour). ARTIST has no copy: RoadRuleComponent's four callers
    // expand it (ShowUpcomingRoads 0x8243FBF4..).
    void FlaptRoadSignIconComponent::DisplayColouredRoadFromCgsID(CgsID lRoadID, bool lbShowPost, ESignColour leBackgroundColour)
    {
        DisplayRoadFromCgsID(lRoadID, lbShowPost);
        SetColour(leBackgroundColour);
    }

    // @ 0x8242DAE8 -- [H2 wave 2026-08-25] the icon-id DisplayRoad overload
    // DisplayRoadFromCgsID routes to: range-check the icon (the "Unable to find a
    // valid icon name" assert, cpp:177), compose "RD_<code>" from the shared prefix +
    // the icon's name-table entry, and forward to the label overload.
    void FlaptRoadSignIconComponent::DisplayRoad(ERoadIcon leRoadIcon, bool lbVisible)
    {
        CGS_ASSERT_STREAM_AT(static_cast<s32>(leRoadIcon) >= 0
                                 && static_cast<s32>(leRoadIcon) < E_ROADICON_COUNT,
                             "Unable to find a valid icon name", CGS_ARTIST_FILE, 177);   // non-gating

        char lacRoadName[KU_ROAD_NAME_BUFFER_LEN];
        CgsCore::SPrintf(lacRoadName, KU_ROAD_NAME_BUFFER_LEN, "%s%s",
                         mpRoadPrefix, KAPC_ROADICON_FRAME_NAMES[leRoadIcon]);
        DisplayRoad(lacRoadName, lbVisible);
    }

    // @ 0x8241CD08 -- find the ERoadIcon whose name matches lpIconName (linear search of
    // the shared road-icon name table); assert if no road matches.
    ERoadIcon FlaptRoadSignIconComponent::FindRoadFromName(const char* lpIconName)
    {
        CGS_ASSERT_AT(lpIconName != 0, "lpIconName", CGS_ARTIST_FILE, 314);

        s32 liIcon;   // DWARF cpp:317
        for (liIcon = 0; liIcon < E_ROADICON_COUNT; ++liIcon)
        {
            // The XDK expands strcmp to ARTIST's inline byte walk (0x8241CD5C..0x8241CD7C).
            if (strcmp(lpIconName, KAPC_ROADICON_FRAME_NAMES[liIcon]) == 0)
            {
                break;
            }
        }

        // ARTIST 0x8241CD9C..0x8241CE64: `cmpwi 0 ; blt`, `cmpwi 0x40 ; blt`, then the streamed message
        // "Unable to find a valid icon name ( looking for " (0x82050CCC) << lpIconName << ")" (0x8201DCC4) at cpp:326
        // (DWARF's `lStrStream`, cpp:326).
        CGS_ASSERT_STREAM_AT(liIcon >= 0 && liIcon < E_ROADICON_COUNT,
                             "Unable to find a valid icon name ( looking for " << lpIconName << ")", CGS_ARTIST_FILE, 326);

        return static_cast<ERoadIcon>(liIcon);
    }
}

#undef CGS_ARTIST_FILE
