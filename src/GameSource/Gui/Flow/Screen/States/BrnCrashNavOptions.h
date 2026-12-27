#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                      // CGS_ASSERT
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"         // CgsGui::State (base) + sResourceTuple fwd
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::sResourceTuple (table element)
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                     // CgsGui::GuiEvent<N> (OutputEvents record base)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface / GuiEventQueueLarge (OutputEvents)
#include "GameSource/Gui/BrnGuiCache.h"                                 // BrnGui::GuiCache (GetOptionsDataProfile)
#include "GameSource/Input/GameInputActions.h"                          // EGameInputActions (TriggerSound)
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuToggleGroup.h"   // MenuToggleGroupVarSize<4> (EMBEDDED, this+0x40)
#include "GameSource/Gui/Flow/Shared/Components/BrnHelpItem.h"          // HelpItem (EMBEDDED, this+0x3CF8)
#define CGS_ARTIST_FILE_BRNCRASHNAVOPTIONS_CPP "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavOptions.cpp"
#define CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCrashNavOptions.h"

// BrnGui::CrashNavOptionsData + the CrashNav "options" screen state -- owning
// header (DWARF home BrnCrashNavOptions.h). This HEADER TU owns the three
// X360-emitted header-inlines:
//   CrashNavOptions::GetResourcesToLoad          @0x82508B00
//   CrashNavOptions::SetSettingsFromProfile      @0x824B8028
//   OnlineGameRoomPlayerInfo::ShowSettingsOptions @0x82485140
// CrashNavOptionsData's class shape is verbatim DWARF (:129-:235); the two screen
// states are MINIMAL slices (their full member sets land with their own .cpp TUs).
namespace BrnGui
{
    // The persisted player-options block the GUI cache exposes @0xB878 (see
    // GuiCache::GetOptionsDataProfile). Pointer-only use here; its own home lands
    // with the profile TU.
    struct OptionsDataProfile;

    class MenuToggleGroup;                               // pointer-only (own home)
    template <s32 TI_SIZE> struct MenuToggleGroupVarSize; // pointer-only (own home:
                                                          // BrnMenuToggleGroup.h, struct tag)

    // -----------------------------------------------------------------------------
    // The GuiEvent records CrashNavOptionsData::OutputEvents pushes onto the state's
    // large output queue (mirror the committed GuiEventPlayAptMovie sibling pattern:
    // derive CgsGui::GuiEvent<N>, set muHeader0/muHeader2 via the base ctor, name the
    // payload fields). Reconstructed from the X360 OutputEvents @0x82494278 AddEvent
    // pushes (type/size/order attested).
    // -----------------------------------------------------------------------------

    // type 278 (0x116), record 16: camera-user-option word (CrashNavOptionsData+0x00).
    struct GuiEventCrashNavCameraUserOption : public CgsGui::GuiEvent<278>
    {
        s32 miCameraUserOption;   // +0x0C
    };

    // type 463 (0x1CF), record 20: { music, sfx } is GuiEventAudioSettings (DWARF
    // BrnGuiEventTypeDefs.h:4097-4098, BrnGuiDemangledEventTypes.h here).

    // type 472 (0x1D8), record 16: three controller toggles (CrashNavOptionsData+0x10..0x12).
    struct GuiEventCrashNavControllerToggles : public CgsGui::GuiEvent<472>
    {
        u8 mbSixAxisShowtime;     // +0x0C
        u8 mbSixAxisSteering;     // +0x0D
        u8 mbForceFeedback;       // +0x0E
    };

    // type 475 (0x1DB), record 16: default-game-camera flag word read from the PROFILE
    // block @+0x734C (NOT from CrashNavOptionsData). The X360 loads the raw 32-bit word.
    struct GuiEventCrashNavDefaultGameCamera : public CgsGui::GuiEvent<475>
    {
        s32 miDefaultGameCamera;  // +0x0C
    };

    // type 473 (0x1D9), record 16: tips flag (CrashNavOptionsData+0x13).
    struct GuiEventCrashNavTips : public CgsGui::GuiEvent<473>
    {
        u8 mbTips;                // +0x0C
    };

    // type 356 (0x164), record 16: trailing "commit / apply" marker (payload byte 0).
    struct GuiEventCrashNavCommit : public CgsGui::GuiEvent<356>
    {
        u8 mbFlag;                // +0x0C (X360 stores constant 0)
    };

    // DWARF BrnCrashNavOptions.h:~120 -- the options screen's data model (camera /
    // voip / music / sfx / sixaxis / force-feedback / tips / default-camera).
    struct CrashNavOptionsData
    {
        // DWARF :50. ARTIST has four rows (jump table 0x824C0330, bound 0x824C055C): the voip volume, the two
        // motion-controller rows and the force-feedback row of the later console build are absent.
        enum EOptions
        {
            E_OPTION_CAMERAS      = 0,
            E_OPTION_MUSIC_VOLUME = 1,
            E_OPTION_SFX_VOLUME   = 2,
            E_OPTION_TIPS         = 3,
            E_OPTION_COUNT        = 4,
        };

        // DWARF :93.
        enum EOptionsVoipVolumes
        {
            E_OPTION_VOIP_VOLUMES_0 = 0,  E_OPTION_VOIP_VOLUMES_1 = 1,
            E_OPTION_VOIP_VOLUMES_2 = 2,  E_OPTION_VOIP_VOLUMES_3 = 3,
            E_OPTION_VOIP_VOLUMES_4 = 4,  E_OPTION_VOIP_VOLUMES_5 = 5,
            E_OPTION_VOIP_VOLUMES_6 = 6,  E_OPTION_VOIP_VOLUMES_7 = 7,
            E_OPTION_VOIP_VOLUMES_8 = 8,  E_OPTION_VOIP_VOLUMES_9 = 9,
            E_OPTION_VOIP_VOLUMES_10 = 10,
            E_OPTION_VOIP_VOLUMES_COUNT = 11,
        };

        // DWARF :111.
        enum EOptionsSoundVolumes
        {
            E_OPTION_SOUND_VOLUMES_0 = 0,  E_OPTION_SOUND_VOLUMES_1 = 1,
            E_OPTION_SOUND_VOLUMES_2 = 2,  E_OPTION_SOUND_VOLUMES_3 = 3,
            E_OPTION_SOUND_VOLUMES_4 = 4,  E_OPTION_SOUND_VOLUMES_5 = 5,
            E_OPTION_SOUND_VOLUMES_6 = 6,  E_OPTION_SOUND_VOLUMES_7 = 7,
            E_OPTION_SOUND_VOLUMES_8 = 8,  E_OPTION_SOUND_VOLUMES_9 = 9,
            E_OPTION_SOUND_VOLUMES_10 = 10, E_OPTION_SOUND_VOLUMES_11 = 11,
            E_OPTION_SOUND_VOLUMES_COUNT = 12,
        };

        // Construct is header-inline (the online game room's OnEnter stores the nine
        // fields in place); the rest are their own ledger functions. The camera option
        // enum's home is the network module IO (opaque-declared below the namespace);
        // the declared signature order is kept.
        void Construct(s32 leCameraUserOption, EOptionsVoipVolumes leVoipVolume,
                       EOptionsSoundVolumes leMusicVolume, EOptionsSoundVolumes leSFXVolume,
                       bool lbSixAxisShowtime, bool lbSixAxisSteering, bool lbForceFeedback,
                       bool lbTips, bool lbDefaultGameCamera)
        {
            meCameraUserOption  = leCameraUserOption;
            meVoipVolume        = leVoipVolume;
            meMusicVolume       = leMusicVolume;
            meSFXVolume         = leSFXVolume;
            mbSixAxisShowtime   = lbSixAxisShowtime;
            mbSixAxisSteering   = lbSixAxisSteering;
            mbForceFeedback     = lbForceFeedback;
            mbTips              = lbTips;
            mbDefaultGameCamera = lbDefaultGameCamera;
        }
        void SetFromProfile(OptionsDataProfile* lpProfile);
        void SetToProfile(OptionsDataProfile* lpProfile);
        void OutputEvents(OptionsDataProfile* lpProfile, CgsGui::StateInterface* lpStateInterface);
        void SetUpComponent(MenuToggleGroup* lpMenuToggleGroup);
        // The var-size overload the online game room drives (X360 instantiation
        // SetUpComponent<4>(MenuToggleGroupVarSize<4>*) @0x82485188's callee).
        template <s32 TI_SIZE>
        void SetUpComponent(MenuToggleGroupVarSize<TI_SIZE>* lpMenuToggleGroup);
        // DECLARED SINCE THIS CLASS LANDED AND DEFINED NOWHERE -- both were silent drops
        // (the X360 stores the field inline at each call site).
        void SetVoipVolume(EOptionsVoipVolumes leVoipVolume) { meVoipVolume = leVoipVolume; }

        // DWARF :145-:170's Set*/Get* family, grown for CrashNavOptions (its consumer).
        // The X360 stores/loads these fields inline at the call sites -- OnEnter's entry
        // seeding (@0x824BCEE8) and HandleOptionChanged's four arms (@0x824D9408).
        void SetMusicVolume(EOptionsSoundVolumes leVolume)   { meMusicVolume = leVolume; }
        void SetSFXVolume(EOptionsSoundVolumes leVolume)     { meSFXVolume = leVolume; }
        void SetSixAxisShowtime(bool lbOn)                   { mbSixAxisShowtime = lbOn; }
        void SetSixAxisSteering(bool lbOn)                   { mbSixAxisSteering = lbOn; }
        void SetTips(bool lbOn)                              { mbTips = lbOn; }
        EOptionsSoundVolumes GetMusicVolume() const          { return meMusicVolume; }
        EOptionsSoundVolumes GetSFXVolume() const            { return meSFXVolume; }
        // (FLAG: the DWARF lists further Set*/Get* past :170 -- grown as their
        //  consumers land; SetCameraUserOptions is declared with the opaque enum's
        //  underlying s32 pending the network-IO enum home.)
        void SetCameraUserOptions(s32 leCameraUserOption) { meCameraUserOption = leCameraUserOption; }

        // OnlineGameRoomPlayerInfo::UpdateSoundSettings @0x8249AD00 reads meMusicVolume and
        // meSFXVolume directly (lwzx r11,r31,0x155C0 / 0x155C4 == mCrashNavOptionsData+8/+12),
        // so it needs access to the private field set rather than a raw offset cast.
        friend struct OnlineGameRoomPlayerInfo;

    private:
        // DWARF BrnCrashNavOptions.cpp:52 / :71 / :77 / :99, private static arrays of (non-const) pointers.
        static const char* KAPC_OPTIONS[4];                // ARTIST 0x82F26F5C
        static const char* KAPC_OPTION_LABELS[2];          // ARTIST 0x82F26F6C
        static const char* KAPC_USB_CAMERA_LABELS[3];      // ARTIST 0x82F26F74
        static const char* KAPC_OPTION_SOUND_VOLUMES[12];  // ARTIST 0x82F26FAC

        // DWARF :228-:236 -- the field set, verbatim. (meCameraUserOption's real type
        // is BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions; kept as its s32
        // underlying pending that home.)
        s32                  meCameraUserOption;    // :228
        EOptionsVoipVolumes  meVoipVolume;          // :229
        EOptionsSoundVolumes meMusicVolume;         // :230
        EOptionsSoundVolumes meSFXVolume;           // :231
        bool                 mbSixAxisShowtime;     // :232
        bool                 mbSixAxisSteering;     // :233
        bool                 mbForceFeedback;       // :234
        bool                 mbTips;                // :235
        bool                 mbDefaultGameCamera;   // :236
    };

    // DWARF BrnCrashNavOptions.h:239.
    inline CrashNavOptionsData::EOptions operator++(CrashNavOptionsData::EOptions& leEnumIndex, int)
    {
        CrashNavOptionsData::EOptions leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<CrashNavOptionsData::EOptions>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= CrashNavOptionsData::E_OPTION_COUNT,
                      "leEnumIndex <= CrashNavOptionsData::E_OPTION_COUNT", CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE, 240);
        return leOldEnumIndex;
    }

    // ------------------------------------------------------------------------
    // CrashNavOptionsData::SetUpComponent<4>  @0x824C0210
    //
    // Fill a four-row toggle group from this model: one switch arm per row inside a loop over the options
    // (jump table 0x824C0330). Defined in the header because the template has two instantiating files
    // (CrashNavOptions::UpdateWFInit and OnlineGameRoomPlayerInfo::ShowSettingsOptions).
    // The two volume rows are set inactive on the console (`li r6, 0` at 0x824C0390 and 0x824C03F4).
    // ------------------------------------------------------------------------
    template <s32 TI_SIZE>
    void CrashNavOptionsData::SetUpComponent(MenuToggleGroupVarSize<TI_SIZE>* lpMenuToggleGroup)
    {
        CGS_ASSERT_AT(lpMenuToggleGroup != 0, "lpMenuToggleGroup", CGS_ARTIST_FILE_BRNCRASHNAVOPTIONS_CPP, 1063);

        for (EOptions leOption = E_OPTION_CAMERAS; leOption < E_OPTION_COUNT; leOption++)   // DWARF cpp:1060
        {
            switch (leOption)
            {
                case E_OPTION_CAMERAS:
                {
                    u64 lToggleOptionIds[3];   // DWARF cpp:1071, filled at :1072 to :1074 with the second slot first (0x824C0354)
                    lToggleOptionIds[1] = 1;
                    lToggleOptionIds[0] = 0;
                    lToggleOptionIds[2] = 2;
                    lpMenuToggleGroup->SetupToggle(leOption, 3, true, KAPC_OPTIONS[leOption],
                                                   KAPC_USB_CAMERA_LABELS, lToggleOptionIds);
                    lpMenuToggleGroup->HighlightItem(leOption, meCameraUserOption);
                    break;
                }

                case E_OPTION_MUSIC_VOLUME:
                {
                    u64 lVolumeOptionIds[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };   // DWARF cpp:1119
                    lpMenuToggleGroup->SetupToggle(leOption, E_OPTION_SOUND_VOLUMES_COUNT, false, KAPC_OPTIONS[leOption],
                                                   KAPC_OPTION_SOUND_VOLUMES, lVolumeOptionIds);
                    lpMenuToggleGroup->HighlightItem(leOption, meMusicVolume);
                    break;
                }

                case E_OPTION_SFX_VOLUME:
                {
                    u64 lVolumeOptionIds[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };   // DWARF cpp:1147
                    lpMenuToggleGroup->SetupToggle(leOption, E_OPTION_SOUND_VOLUMES_COUNT, false, KAPC_OPTIONS[leOption],
                                                   KAPC_OPTION_SOUND_VOLUMES, lVolumeOptionIds);
                    lpMenuToggleGroup->HighlightItem(leOption, meSFXVolume);
                    break;
                }

                case E_OPTION_TIPS:
                {
                    // The labels are { ON, OFF }, so tips ON highlights 0.
                    u64 lToggleOptionIds[2] = { 0, 1 };   // DWARF cpp:1257
                    lpMenuToggleGroup->SetupToggle(leOption, 2, true, KAPC_OPTIONS[leOption],
                                                   KAPC_OPTION_LABELS, lToggleOptionIds);
                    if (mbTips)
                    {
                        lpMenuToggleGroup->HighlightItem(leOption, 0);
                    }
                    else
                    {
                        lpMenuToggleGroup->HighlightItem(leOption, 1);
                    }
                    break;
                }

                default:
                    CGS_ASSERT_STREAM_AT(false, "Unknown option " << leOption, CGS_ARTIST_FILE_BRNCRASHNAVOPTIONS_CPP, 1282);
                    break;
            }
        }
    }

    // ------------------------------------------------------------------------
    // The CrashNav options screen state. FLAG: MINIMAL slice -- only the two
    // header-inlines this TU owns plus the members they touch (the full screen
    // state -- components, menu, observers -- lands with the BrnCrashNavOptions.cpp
    // TU). X360 member offsets: mpGuiCache @+60, mOptionsData @+15584.
    // ------------------------------------------------------------------------
    class CrashNavOptions : public CgsGui::State
    {
    public:
        // Update's switch subject (X360 this+0x38). The default arm asserts "Invalid
        // internal state (" at cpp:241, so only these five values are ever stored.
        enum EState
        {
            E_STATE_INIT_SETUP = 0,   // drain the cache event, latch mpGuiCache
            E_STATE_LOADING    = 1,   // wait for the screen's resources + declare the apt components
            E_STATE_WF_INIT    = 2,   // wait for those components, then build the rows
            E_STATE_MAIN       = 3,   // interactive
            E_STATE_LEAVING    = 4,   // stop running the per-state legs
        };

        // The four option rows SetUpComponent<4> builds, in the order HandleOptionChanged
        // switches on (X360 @0x824C0210 / @0x824D9408).
        enum EOptionRow
        {
            E_OPTIONROW_CAMERA       = 0,
            E_OPTIONROW_MUSIC_VOLUME = 1,
            E_OPTIONROW_SFX_VOLUME   = 2,
            E_OPTIONROW_TIPS         = 3,
            E_OPTIONROW_COUNT        = 4,
        };

        // No user constructor (DWARF lists only the implicit one at the class line h:250):
        // the compiler's @0x82508AA0 installs the vptrs and constructs the members, and
        // leaves the scalars to OnEnter.

        virtual void OnEnter();     // @0x824BCEE8
        virtual void OnLeave();     // @0x824CF5A0
        virtual void Update();      // @0x824E0BD8

        // @0x82508B00 (this TU) -- hand back the static load table (X360 .data
        // @0x82F26F50: one tuple {id 0x8D, type 4}; count @0x82F26F58 == 1).
        virtual void GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                        u32* lpuNumberOfResources) const
        {
            *lppResourceTuples   = maResourcesToLoad;
            *lpuNumberOfResources = muNumResourcesToLoad;
        }

        // @0x824B8028 (this TU, cpp:853) -- pull the options model from the profile
        // block the GUI cache exposes.
        void SetSettingsFromProfile();

    private:
        bool UpdateInitSetup();                                       // @0x824C18B8
        bool UpdateLoading();                                         // @0x824CDC00
        bool UpdateWFInit();                                          // @0x824C19B8
        void UpdatePermanent();                                       // @0x824DFF90
        bool HandleControllerInput(const CgsModule::Event* lpEvent);   // @0x824DE418
        void HandleTriggers(const CgsModule::Event* lpEvent);          // @0x824B7F90
        void HandleOverlayCompleteEvent(const CgsModule::Event* lpEvent); // @0x824D95F0
        void HandleOptionChanged();                                   // @0x824D9408
        void ApplyAndSaveSettings();                                  // @0x824CDD00
        void UpdateSoundSettings();                                   // @0x824CDF10
        void RestoreSoundSettings();                                  // @0x824CDDA0
        void RestoreVoipSettings();                                   // @0x824CDE68
        void StateCancelFlow();                                       // @0x824CE0C0
        void TriggerSound(EGameInputActions leButton);                // @0x824CDFB0 (DWARF cpp:965)

        static CgsGui::sResourceTuple       maResourcesToLoad[1];   // DWARF h:296 (X360 @0x82F26F50)
        static u32                          muNumResourcesToLoad;   // DWARF h:297 (X360 @0x82F26F58)

        EState                     meState;            // X360 this+56
        GuiCache*                  mpGuiCache;         // X360 this+60
        MenuToggleGroupVarSize<E_OPTIONROW_COUNT> mMenuToggleGroup;   // X360 this+64
        CrashNavOptionsData        mOptionsData;       // X360 this+15584
        HelpItem                   mHelpItem;          // X360 this+15608
        bool                       mbSettingsChanged;  // X360 this+16036
        bool                       mbInputHandled;     // X360 this+16037

    private:
        static const s32 maiEventToObserve[4];   // DWARF BrnCrashNavOptions.cpp:32
        static const s32 miNumEventsObserved;   // DWARF BrnCrashNavOptions.cpp:40
    };

    // ------------------------------------------------------------------------
    // OnlineGameRoomPlayerInfo::ShowSettingsOptions @0x82485140 -- this header TU
    // owns the symbol, but the class's REAL home landed (wave H):
    // GameSource/Gui/Flow/Screen/States/BrnOnlineGameRoomPlayerInfo.h, which keeps
    // the inline body verbatim on the real members (mCrashNavOptionsData @+87480 /
    // mpGuiCache @+87516 / mSettingToggle @+55584). The former file-local "slice"
    // class that lived here is retired -- it was flagged "adopt the real member
    // when the home lands", and defining the class in both headers would be an ODR
    // fork now that the real home exists.
    // ------------------------------------------------------------------------
}

#undef CGS_ARTIST_FILE_BRNCRASHNAVOPTIONS_CPP


namespace BrnGui {
    // @ 0x82482A28 -- pull the whole option model out of the persisted profile block.
    // Asserts the profile non-null (non-gating), then copies field by field via the
    // profile getters, in the X360 call order (each getter self-asserts !mbIsLocked).
    inline void CrashNavOptionsData::SetFromProfile(OptionsDataProfile* lpProfile)
    {
        CGS_ASSERT_AT(lpProfile != 0,
                   "lpOptionsData", CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE, 418);  // 0x82482A54

        meCameraUserOption = static_cast<s32>(lpProfile->GetCameraFeed());
        meVoipVolume       = static_cast<EOptionsVoipVolumes>(lpProfile->GetVoipVolume());
        meMusicVolume      = static_cast<EOptionsSoundVolumes>(lpProfile->GetMusicVolume());
        meSFXVolume        = static_cast<EOptionsSoundVolumes>(lpProfile->GetSFXVolume());
        mbSixAxisShowtime  = lpProfile->GetSixAxisShowtime();
        mbSixAxisSteering  = lpProfile->GetSixAxisSteering();
        mbForceFeedback    = lpProfile->GetForceFeedback();
        mbDefaultGameCamera = lpProfile->GetDefaultGameCamera();
        mbTips             = lpProfile->GetTips();
    }

    // @ 0x82482B10 -- write the whole option model back into the persisted profile block.
    // Asserts the profile non-null (non-gating), then pushes field by field via the
    // profile setters, in the X360 call order (DefaultGameCamera loaded before Tips).
    inline void CrashNavOptionsData::SetToProfile(OptionsDataProfile* lpProfile)
    {
        CGS_ASSERT_AT(lpProfile != 0,
                   "lpOptionsData", CGS_ARTIST_BRNCRASHNAVOPTIONS_H_FILE, 435);  // 0x82482B3C

        lpProfile->SetCameraFeed(
            static_cast<BrnNetwork::BrnNetworkModuleIO::ECameraUserOptions>(meCameraUserOption));
        lpProfile->SetVoipVolume(static_cast<s32>(meVoipVolume));
        lpProfile->SetMusicVolume(static_cast<s32>(meMusicVolume));
        lpProfile->SetSFXVolume(static_cast<s32>(meSFXVolume));
        lpProfile->SetSixAxisShowtime(mbSixAxisShowtime);
        lpProfile->SetSixAxisSteering(mbSixAxisSteering);
        lpProfile->SetForceFeedback(mbForceFeedback);
        lpProfile->SetDefaultGameCamera(mbDefaultGameCamera);
        lpProfile->SetTips(mbTips);
    }

    // @ 0x82494278 -- publish the option model as a burst of GuiEvent records onto the
    // state's large output queue (channel id 40 = GuiEventOut). Store-for-store faithful
    // to the X360: seven records in asm order. meVoipVolume (this+0x04) is deliberately
    // NOT emitted; the audio-volumes record (type 463) is pushed twice with a byte-
    // identical {music,sfx} payload exactly as the X360 does. The default-game-camera
    // value is the RAW PROFILE word at +0x734C (asm: a bare `lwz r11, 0x734C(r28)` --
    // NO getter call, NO lock assert, NO ==1 normalization).
    inline void CrashNavOptionsData::OutputEvents(OptionsDataProfile* lpProfile,
                                           CgsGui::StateInterface* lpStateInterface)
    {
        CgsGui::GuiStackEventQueue::GuiEventQueueLarge* lpQueue =
            lpStateInterface->GetOutputEventQueue();

        // (1) camera-user-option (type 278) -- payload = meCameraUserOption (this+0x00).
        {
            GuiEventCrashNavCameraUserOption lEvent;
            lEvent.miCameraUserOption = meCameraUserOption;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (2) audio volumes (type 463) -- payload = { meMusicVolume(+0x08), meSFXVolume(+0x0C) }.
        {
            GuiEventAudioSettings lAudioSettingsEvent;   // DWARF BrnCrashNavOptions.h:454
            lAudioSettingsEvent.miMusicVolume = static_cast<s32>(meMusicVolume);
            lAudioSettingsEvent.miSfxVolume   = static_cast<s32>(meSFXVolume);
            lpStateInterface->OutputGuiEvent(lAudioSettingsEvent);

            // (3) the X360 pushes the same {music,sfx} record a second time, byte-identical.
            lpStateInterface->OutputGuiEvent(lAudioSettingsEvent);
        }

        // (4) controller toggles (type 472) -- payload = { showtime(+0x10), steering(+0x11), force(+0x12) }.
        {
            GuiEventCrashNavControllerToggles lEvent;
            lEvent.mbSixAxisShowtime = mbSixAxisShowtime;
            lEvent.mbSixAxisSteering = mbSixAxisSteering;
            lEvent.mbForceFeedback   = mbForceFeedback;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (5) default-game-camera (type 475) -- payload = the RAW PROFILE word at +0x734C.
        // The X360 emits a plain `lwz r11, 0x734C(r28)` here: the raw 32-bit flag word,
        // NOT OptionsDataProfile::GetDefaultGameCamera() (which would assert !mbIsLocked and
        // normalize to `word == 1`). Read the modelled member's word directly to match.
        {
            GuiEventCrashNavDefaultGameCamera lEvent;
            lEvent.miDefaultGameCamera = *reinterpret_cast<const s32*>(
                reinterpret_cast<const u8*>(lpProfile) + 0x734C);   // profile mbDefaultGameCamera word
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (6) tips (type 473) -- payload byte = mbTips (this+0x13).
        {
            GuiEventCrashNavTips lEvent;
            lEvent.mbTips = mbTips;
            lpStateInterface->OutputGuiEvent(lEvent);
        }

        // (7) commit marker (type 356) -- payload byte 0.
        {
            GuiEventCrashNavCommit lEvent;
            lEvent.mbFlag = 0;
            lpStateInterface->OutputGuiEvent(lEvent);
        }
    }
}
