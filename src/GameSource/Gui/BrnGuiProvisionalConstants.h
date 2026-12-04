#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsID.h"   // CgsID (KID_ROAD_EXIT)

// Constants the Gui sources used to re-declare in every state's anonymous namespace.
//
// PROVISIONAL NAMES: no DWARF, PS3 or SDK source names any of them (DecFIGS declares none of these identifiers,
// in the per-file dumps or in _compile/*Unity.cpp), so they are this tree's own labels for literals the ARTIST
// code compares against. ARTIST's GameSource units compile several of those states as ONE translation unit
// (DECISIONS D1: BrnGuiHUDUnity, BrnGuiScreenUnity, BrnGuiOnlineScreenUnity, BrnGuiComponentUnity,
// BrnGuiCustomRendererUnity), where two members cannot both define the same namespace-scope name, so each name
// that two or more members spelled identically is declared once here and the per-state copies are gone.
// Replace a name by the original's own when DWARF or another source gives it. Constants DWARF does name
// (the class statics `extern const char[N] KAC_...` / `KF_...` / `maiEventToObserve` of each state) are NOT
// here: they are static members of their classes, as DWARF declares them.
//
// Event ids are the X360 ids of the GuiEvent<N> types DWARF names (the PS3 id plus the per-range offset the
// event-type headers pin); the type is cited next to each id where the tree already names it.

namespace BrnGui
{
    // ---- output channels of CgsGui::StateInterface (CgsGuiStateInterface.h's GuiEventOut / GuiOutViewState /
    //      GuiOutInternalEvent subclasses): the AddEvent selector the hand-built records name -----------------
    const s32 KI_CHANNEL_GUI_OUT      = 40;   // GuiEventOut
    const s32 KI_CHANNEL_VIEW_STATE   = 41;   // GuiOutViewState
    const s32 KI_CHANNEL_GUI_INTERNAL = 42;   // GuiOutInternalEvent

    // ---- input event ids ---------------------------------------------------------------------------------
    const s32 KI_EVENT_CONTROLLER_INPUT_PRESSED = 6;     // GuiEventControllerInputPressed
    const s32 KI_EVENT_CONTROLLER_AXIS          = 8;     // GuiEventControllerAxis
    const s32 KI_EVENT_LOAD_NOTIFICATION        = 14;    // jt case 8  -> LargeCarComponent
    const s32 KI_EVENT_OBSERVED_NO_ARM_14       = 14;
    const s32 KI_EVENT_UNLOAD_NOTIFICATION      = 16;    // jt case 10 -> LargeCarComponent
    const s32 KI_EVENT_APT_TRIGGER              = 21;    // CgsGui::GuiEventAptTrigger (payload == GuiEventAptTriggerPayload)
    const s32 KI_EVENT_APT_ONLOAD               = 21;    // the same id, as a state that only observes it spells it
    const s32 KI_EVENT_FRAME_TICK               = 26;
    const s32 KI_EVENT_NETWORK_DISCONNECTED     = 44;
    const s32 KI_EVENT_ENTER_GAME               = 50;
    const s32 KI_EVENT_IN_GAME                  = 50;    // assert string "lpInGameEvent"
    const s32 KI_EVENT_IN_GAME_FAILED           = 51;
    const s32 KI_EVENT_GUI_CACHE                = 64;    // GuiEventCache (BrnGuiEventTypeDefs.h:824): the GuiCache hands itself to each state once
    const s32 KI_EVENT_CAR_SELECT_START         = 81;    // GuiCarSelectStartEvent
    const s32 KI_EVENT_COUNTDOWN_TIME           = 82;
    const s32 KI_EVENT_INVITE_FAILED            = 133;
    const s32 KI_EVENT_KEYBOARD_RESPONSE        = 142;   // 0x8E
    const s32 KI_GUI_EVENT_SHOW_HIDE_HUD        = 148;   // GuiEventShowHideHud
    const s32 KI_EVENT_OVERLAY_COMPLETE         = 189;   // GuiOverlayCompleteEvent (BrnGuiEventTypeDefs.h:1088): an overlay request finished
    const s32 KI_EVENT_SHOW_HIDE_SATNAV         = 213;   // GuiEventShowHideSatNav; observed, no arm
    const s32 KI_EVENT_LOBBY_PLAYER_LIST        = 244;   // GuiEventNetworkLobbyPlayerList
    const s32 KI_EVENT_PLAYER_STATS             = 248;
    const s32 KI_EVENT_CUSTOM_MATCH_RESULTS     = 254;   // == GuiEventNetworkCustomMatchResults::GetEventType()
    const s32 KI_EVENT_PROGRESSION_PROFILE      = 350;   // latch mpProfile
    const s32 KI_EVENT_PERCENTAGE_COMPLETE      = 436;
    const s32 KI_EVENT_VIDEO_FINISHED           = 510;   // the finish notice of a video the MovieManager played (BootVideos / BootLegal / PostTitleScreenLoad observe it)
    const s32 KI_EVENT_COMPRESSED_STILL_IMAGE   = 569;

    // ---- out-record words ---------------------------------------------------------------------------------
    const u32 KU_WIRE_ID_AUDIO_TRIGGER = 457;   // the GuiAudioTriggerEvent id word of its wire record

    // ---- apt / movie levels, sentinels and string literals -------------------------------------------------
    const s32 KI_APT_DISPLAY_LEVEL = 3;   // X360 `li r5, 3`
    const s32 KI_APT_MOVIE_LEVEL   = 3;
    const s32 KI_MOVIE_LEVEL       = 3;   // `li r5, 3` (and OnLeave's empty movie)
    const u64 KU_INVALID_APT_ID    = 0xFFFFFFFFull;
    const u64 KU_NO_APT_ID         = 0xFFFFFFFFull;
    const u64 KX_MESSAGE_FILTER_BIT = 1;
    const char* const KAC_EMPTY = "";   // @0x820046A7: the build's shared empty string literal
    const char* const KPC_NO_MOVIE_NAME = "";
    const char* const KAC_CANCEL_CONFIRM_OVERLAY = "CNCnclCnfrm";

    // ---- component / animation constants -------------------------------------------------------------------
    const s32 KI_ANIMATION_STATE_INVISIBLE = 1;   // KAPC_ANIMATION_STATES[1] == "Invisible"
    const s32 KI_ANIMATION_STATE_VISIBLE   = 0;   // KAPC_ANIMATION_STATES[0] == "Visible"
    const s32 KI_ARROW_ANIMATE   = 2;
    const s32 KI_ARROW_INVISIBLE = 0;
    const s32 KI_ARROW_VISIBLE   = 1;
    const s32 KI_AUDIO_ACTION_MENU_CUE = 7;
    const s32 KI_GAME_SECURITY_ALLCOMERS = 0;
    const s32 KI_MESSAGE_BUTTON_AFFIRMATIVE = 0;
    const s32 KI_TICKER_STRING_TYPE = 2;
    const u32 KU_SIGNIN_UI_PANES = 1;
    const CgsID KID_ROAD_EXIT = 0x684561A168000000ULL;

    // ---- sizes ---------------------------------------------------------------------------------------------
    const s32 KI_CAR_CAPS_TEXT_LENGTH = 64;
    const s32 KI_COMPONENT_PATH_LENGTH = 128;
    const s32 KI_SCRATCH_LEN = 32;
    // These two copy member constants of the real ticker message (DWARF BrnGuiEventTypeDefs.h, KI_MAX_NUM_STRINGS /
    // KI_MAX_STRING_LENGTH); they stay until the states' hand-built ticker payloads give way to that event type.
    const s32 KI_MAX_NUM_STRINGS   = 4;     // AddString's bound (h:391)
    const s32 KI_MAX_STRING_LENGTH = 512;   // AddString's strncpy count

    // ---- LanguageManager parameter formats (CgsLanguageManager.h) as the Gui files pass them as plain ints ----
    const s32 KI_FORMAT_INTEGER        = 11;   // E_FORMAT_INTEGER (the boost-amount parameter format)
    const s32 KI_FORMAT_SMALL_DISTANCE = 17;   // E_FORMAT_SMALL_DISTANCE (FormatSmallDistanceString @0x82861988)
}
