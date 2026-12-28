#ifndef BRN_GUI_SHARED_H
#define BRN_GUI_SHARED_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (EGuiImageCategories increment)

// ============================================================================
// GameSource/Gui/BrnGuiShared.h
//
// Shared GUI enumerations + lookup data used across the BrnGui flow components.
// Reconstructed from BURNOUT_X360_ARTIST.XEX; enum names/values pinned from the
// DecFIGS DWARF (references/DecFIGS/dwarfdump/GameSource/Gui/BrnGuiShared.h),
// gated on the X360 ledger.
//
// Only the slice the currently-landed TUs need is declared here (grow additively):
//   - BrnGui::ERoadIcon            -- the 64 sat-nav road-icon ids (the apt timeline
//                                     label for each road, named by its numeric code).
//   - KAPC_ROADICON_FRAME_NAMES[]          -- the parallel name table FlaptRoadSignIconComponent
//                                     ::FindRoadFromName (X360 @ 0x8241CD08) walks to map
//                                     an icon name string back to its ERoadIcon. The
//                                     names ARE the enum suffixes ("397134", ...); the
//                                     table is DEFINED by this header's data TU
//                                     (BrnGuiShared.cpp / off_82F27C98), declared here.
//   - BrnGui::BrnGuiResourceId     -- the GUI resource-id enum (slice), and
//   - gGuiResourceIdentifier[]     -- the parallel resource-NAME table (X360 off_82F278E0).
//   - BrnGui::ECompassPoints       -- the 8-point compass PreRaceFlyByState::FindEventDirection
//                                     (X360 @0x824B4EC8) returns.
// ============================================================================

namespace BrnGui
{
    // ------------------------------------------------------------------------
    // BrnGuiShared.h (DWARF) -- the GUI resource id enum. Only the enumerators the
    // landed TUs name are spelled here; the enum is dense and grows additively.
    //
    // ⚠ VERSION DRIFT: the DecFIGS PS3 DWARF ends this enum at
    // E_GUI_RESOURCEID_NUM = 228. The X360 ARTIST build this tree reconstructs has
    // **237** ids -- its resource-NAME table (off_82F278E0) has 237 entries, and both
    // PhotoBoothComponent::EnsureResourcesAre(Un)Loaded @0x824B34F0/@0x824B3578 compare
    // mPhotoResourceToLoad.muId against the literal 237 (cmplwi 0xED). The NAMES below
    // are the DWARF's; the VALUES are gated on the X360 ledger (each was read back out
    // of gGuiResourceIdentifier[] at that index -- see the trailing comments).
    // ------------------------------------------------------------------------
    enum BrnGuiResourceId
    {
        // The four large car icons (DWARF values == X360 values: the X360 table drifts only
        // past id 154). The post-event car-unlock screens hand one to LargeCarComponent::SetCarInfo.
        E_GUI_RESOURCEID_APT_COMPONENT_LARGE_FREE_CAR_ICON   = 121,
        E_GUI_RESOURCEID_APT_COMPONENT_LARGE_XS_CAR_ICON     = 122,
        E_GUI_RESOURCEID_APT_COMPONENT_LARGE_RIVAL_CAR_ICON  = 123,
        E_GUI_RESOURCEID_APT_COMPONENT_LARGE_CARBON_CAR_ICON = 124,

        // PhotoBoothComponent::SetVisualStyle picks one of these three by EPhotoBoothStyle.
        E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_BASIC       = 91,   // "B5PhotoBoothComponent"
        E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_DMV         = 92,   // "B5PhotoBoothComponentDMV"
        E_GUI_RESOURCEID_APT_COMPONENT_PHOTOBOOTH_DMV_UPGRADE = 93,   // "B5PhotoBoothCptDMVUpgrade"

        // LicenseComponent::SetPlayerInfo's KA_LICENSE_RESOURCES_AVAILABLE / the two
        // elite tuples (X360 .data @0x82F25360 / 0x82F25390 / 0x82F25398).
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_0             = 97,   // "B5LicenseRank0"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_1             = 98,   // "B5LicenseRank1"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_2             = 99,   // "B5LicenseRank2"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_3             = 100,  // "B5LicenseRank3"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_4             = 101,  // "B5LicenseRank4"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_5             = 102,  // "B5LicenseRank5"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_ELITE         = 103,  // "B5LicenseElite"
        E_GUI_RESOURCEID_APT_COMPONENT_LICENSE_RANK_ELITE_COMPLETE = 104, // "B5LicenseEliteFinal"

        // The screen-movie ids 125..154: DWARF names, X360 values read back from
        // gGuiResourceIdentifier[] (the X360 inserts its replay screens from 155 on).
        E_GUI_RESOURCEID_APT_MAIN = 125,
        E_GUI_RESOURCEID_APT_BOOT_PRELOAD = 126,
        E_GUI_RESOURCEID_APT_SAVELOAD = 127,
        E_GUI_RESOURCEID_APT_TITLE_SCREEN = 128,
        E_GUI_RESOURCEID_APT_HD_SCREEN = 129,
        E_GUI_RESOURCEID_APT_MARKETING_SCREEN = 130,
        E_GUI_RESOURCEID_APT_CRASHNAV_TITLE = 131,
        E_GUI_RESOURCEID_APT_CRASHNAV_MAP_MAIN = 132,
        E_GUI_RESOURCEID_APT_CRASHNAV_MAP_EVENT = 133,
        E_GUI_RESOURCEID_APT_CRASHNAV_ONLINE_NEWS = 134,
        E_GUI_RESOURCEID_APT_CRASHNAV_SCRBD_MENU = 135,
        E_GUI_RESOURCEID_APT_CRASHNAV_DRIVERS_LICENSE = 136,
        E_GUI_RESOURCEID_APT_CRASHNAV_STATS = 137,
        E_GUI_RESOURCEID_APT_CRASHNAV_RIVALS = 138,
        E_GUI_RESOURCEID_APT_CRASHNAV_SETTINGS = 139,
        E_GUI_RESOURCEID_APT_CRASHNAV_PROFILE = 140,
        E_GUI_RESOURCEID_APT_CRASHNAV_OPTIONS = 141,
        E_GUI_RESOURCEID_APT_CRASHNAV_ACCOUNT_MANAGEMENT = 142,
        E_GUI_RESOURCEID_APT_CRASHNAV_COLOUR_CALIBRATE = 143,
        E_GUI_RESOURCEID_APT_CRASHNAV_DRIVER_DETAILS = 144,
        E_GUI_RESOURCEID_APT_CRASHNAV_TRAX = 145,
        E_GUI_RESOURCEID_APT_CRASHNAV_ACHIEVEMENTS = 146,
        E_GUI_RESOURCEID_APT_INTRO = 147,
        E_GUI_RESOURCEID_APT_CARSELECT_UNLOCK = 148,
        E_GUI_RESOURCEID_APT_CARSELECT_MAIN = 149,
        E_GUI_RESOURCEID_APT_CARSELECT_LIVERY = 150,
        E_GUI_RESOURCEID_APT_CARSELECT_ONLINE_END = 151,
        E_GUI_RESOURCEID_APT_DLICENSE_SCREENS = 152,
        E_GUI_RESOURCEID_APT_GENERAL_PAUSE = 153,
        E_GUI_RESOURCEID_APT_CREDITS = 154,

        // Past 154 the X360 table drifts from the PS3 enum (its replay screens are inserted at
        // 155..163): DWARF names, X360 values read back from gGuiResourceIdentifier[].
        E_GUI_RESOURCEID_APT_IMAGEGALLERY = 164,       // "ON_IMG_GAL" (PS3 156)
        E_GUI_RESOURCEID_APT_ENTER_ONLINE = 165,       // "ON_CONN" (PS3 157; 0x82F278E0 + 0x294)
        E_GUI_RESOURCEID_APT_EXIT_ONLINE = 166,        // "ON_DISC" (PS3 158)
        E_GUI_RESOURCEID_APT_GAME_ROOM = 167,          // "ON_GR_PI" (PS3 159)
        E_GUI_RESOURCEID_APT_ONLINE_LOADING = 168,     // "ON_LOAD" (PS3 160)
        E_GUI_RESOURCEID_APT_ONLINE_PAUSE = 169,       // "ON_PAUSE" (PS3 161)
        E_GUI_RESOURCEID_APT_ONLINE_POST_EVENT = 170,  // "ON_POST" (PS3 162)
        E_GUI_RESOURCEID_APT_ONLINE_YOU_WIN = 171,     // "ON_YOU_WIN" (PS3 163)
        E_GUI_RESOURCEID_APT_ONLINE_MAIN_MENU = 172,   // "ON_MAIN" (PS3 164)
        E_GUI_RESOURCEID_APT_ONLINE_QUICK_CUST_CREATE = 173,   // "ON_QMCMCM" (PS3 165)
        E_GUI_RESOURCEID_APT_ONLINE_QUICK_MATCH = 174,         // "ON_QWKM" (PS3 166)
        E_GUI_RESOURCEID_APT_ONLINE_CUSTOM_MATCH = 175,        // "ON_CUSTM" (PS3 167)
        E_GUI_RESOURCEID_APT_ONLINE_CREATE_GAME = 176,         // "ON_CREA" (PS3 168; 0x82F278E0 + 0x2C0)
        E_GUI_RESOURCEID_APT_ONLINE_CREATE_GAME_SUMMARY = 177, // "ON_CRSUM" (PS3 169)
        E_GUI_RESOURCEID_APT_ONLINE_SELECT_ROUTE = 178,        // "ON_ROUT" (PS3 170)
        // 179 "ON_TEAMS" is X360-only (the team-selection screen): no PS3 name.
        E_GUI_RESOURCEID_APT_ONLINE_RIVALS = 180,      // "ON_RIVAL" (PS3 171)
        E_GUI_RESOURCEID_APT_ONLINE_NEWS = 181,        // "ON_NEWS" (PS3 172)
        E_GUI_RESOURCEID_APT_ONLINE_SCOREBOARDS = 182, // "ON_SCORB" (PS3 173)
        E_GUI_RESOURCEID_APT_ONLINE_CAR_SELECT = 183,  // "ON_CAR" (PS3 174)
        E_GUI_RESOURCEID_APT_ONLINE_MARK_MAN = 184,    // "ON_MARK_MAN" (PS3 175)
        E_GUI_RESOURCEID_APT_ONLINE_PRE_EVENT = 185,   // "ON_PRE_EVENT" (PS3 176)
        E_GUI_RESOURCEID_APT_ONLINE_STATS = 186,       // "ON_STATS" (PS3 177)
        E_GUI_RESOURCEID_APT_ONLINE_CHALLENGES = 187,  // "ON_CHAL" (PS3 178)
        E_GUI_RESOURCEID_APT_ONLINE_VIEW_EVENT = 188,  // "ON_VWOPT" (PS3 179)
        E_GUI_RESOURCEID_APT_ONLINE_BLACK_SQUARE = 189, // "ON_BLACK" (PS3 180)
        E_GUI_RESOURCEID_APT_HUD_RACE = 192,           // "B5RaceHud" (PS3 183)
        E_GUI_RESOURCEID_APT_HUD_CRASHED = 193,        // "B5CrashedHud" (PS3 184)
        E_GUI_RESOURCEID_APT_HUD_CRASHED_STUNT = 194,  // "B5CrashedStuntHud" (PS3 185)
        E_GUI_RESOURCEID_APT_HUD_IDLE = 195,           // "B5IdleHud" (PS3 186, DWARF BrnGuiShared.h:250)
        E_GUI_RESOURCEID_APT_OVERLAY = 197,            // "Overlays" (PS3 188; 0x82F278E0 + 0x314 -> 0x8206DAD8)

        // The two apt movies the instant-results screen swaps between (PS3 208 / 209): their
        // names are read back from gGuiResourceIdentifier[217] "Results" / [218] "BrnUpgrade".
        E_GUI_RESOURCEID_APT_PE_INSTANTRESULTS = 217,   // "Results" (PS3 208)
        E_GUI_RESOURCEID_APT_PE_UPGRADERANK    = 218,   // "BrnUpgrade" (PS3 209)

        // The post-fx hook bundle and its six colour cubes (PS3 219..225); EffectsArbitrator
        // requests and receives them (ResourceUpdate's switch, ARTIST 0x82517910/0x82517918).
        E_GUI_RESOURCEID_PFX_HOOKS = 228,              // "pfxhooks"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_1 = 229,       // "<COLOURCUBE1>"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_2 = 230,       // "<COLOURCUBE2>"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_3 = 231,       // "<COLOURCUBE3>"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_4 = 232,       // "<COLOURCUBE4>"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_5 = 233,       // "<COLOURCUBE5>"
        E_GUI_RESOURCEID_PFX_COLOURCUBE_6 = 234,       // "<COLOURCUBE6>"

        // Terminating count. X360-gated (see the drift note above).
        E_GUI_RESOURCEID_NUM = 237,
    };

    // BrnGuiShared.h:473 (DWARF) -- the resource-NAME table, one entry per
    // BrnGuiResourceId, in id order (X360 off_82F278E0). It is a SHARED global, not a
    // file-static: GuiCache's own load/unload pump indexes it, and so do
    // PhotoBoothComponent::OnLoad @0x8243CD68, LicenseComponent::OnLoad @0x82440AC0 and
    // LicenseComponent::Update @0x8243C0B8, each of which turns its resource tuple's id
    // straight into the apt movie name it asks StateInterface::PlayAptMovie for.
    // DEFINED by BrnGuiCache.cpp (the TU that owns the resource pump).
    // PROVISIONAL NAME (no DWARF or PS3 name found; the DWARF BrnGuiShared.h lists only the KPC_ globals above):
    // ARTIST .data 0x82F2CE5C is a non-const `const char*` holding "Guns_And_Roses" (0x820A9ADC), loaded by three
    // GUI functions in three translation units (PostTitleScreenLoad::Update 0x8247E38C, BootLegal::Update 0x82477830,
    // InstantResultsState::WillShowCredits 0x824C5CEC) and handed to Name::MakeHash for the menu music event. Defined
    // in BrnGuiCache.cpp beside gGuiResourceIdentifier.
    extern const char* KPC_MENU_MUSIC_STREAM_NAME;
    extern const char* gGuiResourceIdentifier[E_GUI_RESOURCEID_NUM];   // DWARF BrnGuiShared.h:455 `const char *[]`: non-const pointers, in .data (ARTIST 0x82F278E0)

    // DWARF BrnGuiShared.h:509 / :510 (defined by BrnGuiShared.cpp:646 / :662 in the original; here beside
    // gGuiResourceIdentifier in BrnGuiCache.cpp): the localised short-month ids and their count. ARTIST's users
    // (Intro::HandleIncomingEvents 0x824C1F68, LicenseComponent::SetPlayerInfo 0x8243C380) load the count from its
    // .rdata word 0x8206F584 (`lwz r11,-0xa7c(r..); cmpw`) because only the declaration is visible to them.
    extern const char* KAPC_MONTH_STRINGIDS[];   // ARTIST .data 0x82F27E8C

    // DWARF BrnGuiShared.h:485 / BrnGuiShared.cpp:97: the audio trigger action names (defined in BrnGuiCache.cpp).
    // ARTIST's users load the pointer out of the table: 0x8243816C, 0x8243F63C, 0x824FB9F8.
    extern const char* KAPC_AUDIO_ACTIONS[];             // .data 0x82F277A8

    // DWARF BrnGuiShared.h:473.. / BrnGuiShared.cpp:184..:191: the "plural" localisation ids, plain `const char*`
    // globals in ARTIST's .data (0x82F27890..0x82F278A8, contiguous behind KAPC_GAMEMODE_STRINGIDS_PLURAL), so every
    // user loads the pointer (`lis r11 ; lwz r30,off(r11)`) instead of forming a literal's address. Defined beside
    // gGuiResourceIdentifier in BrnGuiCache.cpp.
    extern const char* KPC_EVENT_JUNCTIONS_PLURAL;       // .data 0x82F27890
    extern const char* KPC_EVENT_DRIVETHRUS_PLURAL;      // .data 0x82F27894
    extern const char* KPC_DRIVETHRU_PAINT_SHOP_PLURAL;  // .data 0x82F27898
    extern const char* KPC_DRIVETHRU_BODY_SHOP_PLURAL;   // .data 0x82F2789C
    extern const char* KPC_DRIVETHRU_GAS_STATION_PLURAL; // .data 0x82F278A0
    extern const char* KPC_DRIVETHRU_CAR_PARK_PLURAL;    // .data 0x82F278A4
    extern const char* KPC_DRIVETHRU_JUNK_YARD_PLURAL;   // .data 0x82F278A8
    extern const s32 KI_NUM_MONTH_STRINGIDS;

    // BrnGuiShared.h:416 (DWARF) -- the 8-sector compass the pre-race fly-by resolves an
    // event's bearing into. The order is counter-clockwise from north (N, NW, W, SW, S,
    // SE, E, NE) because FindEventDirection @0x824B4EC8 floors a 0..360 bearing measured
    // from the reference vector by 45 and returns the sector index directly; that same
    // index also selects from the DIRECTION_* localisation-id table @0x82F27820, whose 8
    // entries are in exactly this order (image read: scratchpad/waveJ/prfb_rodata.txt).
    // The cpp:1648 assert bounds the result against 8 (`cmpwi cr6, r31, 8` / `blt`).
    //
    // FIXED UNDERLYING TYPE `: s32` IS LOAD-BEARING: the leaf class header
    // GameSource/Gui/Flow/PreEvent/States/BrnPreRaceFlyBy.h forward-declares this enum
    // opaquely as `namespace BrnGui { enum ECompassPoints : s32; }`, and an opaque-enum
    // declaration and its definition must agree on the underlying type. (The DWARF does
    // not record an underlying type for it; s32 is what the existing in-tree opaque
    // declaration already committed to, and it matches the console's 4-byte stores of the
    // returned value.)
    enum ECompassPoints : s32
    {
        E_COMPASS_POINTS_N     = 0,
        E_COMPASS_POINTS_NW    = 1,
        E_COMPASS_POINTS_W     = 2,
        E_COMPASS_POINTS_SW    = 3,
        E_COMPASS_POINTS_S     = 4,
        E_COMPASS_POINTS_SE    = 5,
        E_COMPASS_POINTS_E     = 6,
        E_COMPASS_POINTS_NE    = 7,
        E_COMPASS_POINTS_COUNT = 8,
        E_COMPASS_POINTS_START = 0,
    };

    // The image-gallery picture categories (the gallery's four tabs). The underlying
    // type matches the opaque declaration BrnImageGalleryCarouselItem.h carries.
    enum EGuiImageCategories : s32
    {
        E_GUI_IMAGE_CATEGORIES_TAKEDOWNS    = 0,
        E_CUI_IMAGE_CATEGORIES_MUGSHOTS     = 1,
        E_GUI_IMAGE_CATEGORIES_RULEBREAKER  = 2,
        E_GUI_IMAGE_CATEGORIES_PHOTO_FINISH = 3,
        E_GUI_IMAGE_CATEGORIES_COUNT        = 4,
        E_GUI_IMAGE_CATEGORIES_FIRST        = 0,
    };

    // The category cursor increment (inlined in ImageGalleryState::UpdateSetup's tab loop).
    inline EGuiImageCategories operator++(EGuiImageCategories& leEnumIndex, int)
    {
        const EGuiImageCategories leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<EGuiImageCategories>(leEnumIndex + 1);
        // DWARF h:447; ARTIST bakes this header's absolute path and line 456 (UpdateSetup @0x82495FB4).
        CGS_ASSERT_AT(leEnumIndex <= E_GUI_IMAGE_CATEGORIES_COUNT, "leEnumIndex <= E_GUI_IMAGE_CATEGORIES_COUNT",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\BrnGuiShared.h", 456);
        return leOldEnumIndex;
    }

    // BrnGuiShared.h:327 (DWARF) -- a sat-nav road icon. Each value's numeric suffix
    // is the apt timeline-label code for that road's sign artwork; the parallel name
    // table below holds those code strings in the same order.
    enum ERoadIcon
    {
        E_ROADICON_397134 = 0,
        E_ROADICON_394306 = 1,
        E_ROADICON_535195 = 2,
        E_ROADICON_505312 = 3,
        E_ROADICON_393062 = 4,
        E_ROADICON_396133 = 5,
        E_ROADICON_394474 = 6,
        E_ROADICON_386215 = 7,
        E_ROADICON_394965 = 8,
        E_ROADICON_385737 = 9,
        E_ROADICON_392688 = 10,
        E_ROADICON_393166 = 11,
        E_ROADICON_397409 = 12,
        E_ROADICON_396228 = 13,
        E_ROADICON_385860 = 14,
        E_ROADICON_392532 = 15,
        E_ROADICON_392323 = 16,
        E_ROADICON_396706 = 17,
        E_ROADICON_393198 = 18,
        E_ROADICON_395917 = 19,
        E_ROADICON_392997 = 20,
        E_ROADICON_393860 = 21,
        E_ROADICON_396988 = 22,
        E_ROADICON_396188 = 23,
        E_ROADICON_397165 = 24,
        E_ROADICON_395490 = 25,
        E_ROADICON_387153 = 26,
        E_ROADICON_393756 = 27,
        E_ROADICON_392684 = 28,
        E_ROADICON_394853 = 29,
        E_ROADICON_506394 = 30,
        E_ROADICON_394273 = 31,
        E_ROADICON_396114 = 32,
        E_ROADICON_395952 = 33,
        E_ROADICON_396456 = 34,
        E_ROADICON_393760 = 35,
        E_ROADICON_397201 = 36,
        E_ROADICON_396742 = 37,
        E_ROADICON_390723 = 38,
        E_ROADICON_397455 = 39,
        E_ROADICON_561416 = 40,
        E_ROADICON_396460 = 41,
        E_ROADICON_383595 = 42,
        E_ROADICON_396718 = 43,
        E_ROADICON_561415 = 44,
        E_ROADICON_387198 = 45,
        E_ROADICON_397601 = 46,
        E_ROADICON_395656 = 47,
        E_ROADICON_386734 = 48,
        E_ROADICON_397702 = 49,
        E_ROADICON_395197 = 50,
        E_ROADICON_506519 = 51,
        E_ROADICON_395600 = 52,
        E_ROADICON_392589 = 53,
        E_ROADICON_393911 = 54,
        E_ROADICON_394487 = 55,
        E_ROADICON_397348 = 56,
        E_ROADICON_393900 = 57,
        E_ROADICON_393120 = 58,
        E_ROADICON_387078 = 59,
        E_ROADICON_393762 = 60,
        E_ROADICON_535196 = 61,
        E_ROADICON_561121 = 62,
        E_ROADICON_561413 = 63,
        E_ROADICON_COUNT  = 64,
    };

    // off_82F27C98 .. off_82F27D98 (X360) -- the road-icon name table, one entry per
    // ERoadIcon, in enum order. FindRoadFromName linear-searches it for an exact match
    // and returns the matching index as an ERoadIcon. Owned + defined by BrnGuiShared's
    // own data TU (the 64-string set is serialised data, not in the function export);
    // declared here so FindRoadFromName resolves against the single shared home.
    extern const char* KAPC_ROADICON_FRAME_NAMES[E_ROADICON_COUNT];   // DWARF BrnGuiShared.cpp:10 `const char *[64]`: non-const pointers, in .data (ARTIST 0x82F27C98)
}

#endif // BRN_GUI_SHARED_H
