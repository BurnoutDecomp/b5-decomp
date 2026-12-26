// ===================================================================================
// BrnGui::AlwaysAvailableComponentsManager
//   GameSource/Gui/BrnGuiAlwaysAvailableComponentsManager.cpp
//
//   AlwaysAvailableComponentsManager::Construct       @ 0x824F3628
//   AlwaysAvailableComponentsManager::Prepare         @ 0x824F3760
//   AlwaysAvailableComponentsManager::PrepareFlapt    @ 0x824F3858
//   AlwaysAvailableComponentsManager::SetInEventQueue @ 0x824F3920  (virtual)
//   AlwaysAvailableComponentsManager::Update          @ 0x82509338  (virtual)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX for SEMANTIC PARITY. All five methods are
// non-static members (asm: r3 = this). Member access is BY NAME throughout; the X360
// Begin/Fire/End dev-assert sequences fold into CGS_ASSERT(cond,"msg") per house style.
//
// This manager owns the GUI components that are always loaded (the in-game EATrax track
// banner, the achievement pop-up, the online-invite message bar, the save-icon spinner
// and the "Showtime!" banner). Construct builds them in place; Prepare drives a two-phase
// prepare/register state machine; PrepareFlapt binds each to its named clip in a flapt
// movie file; SetInEventQueue latches the input event queue Update pumps.
//
// Update (@0x82509338) is the large per-frame event pump, switching on ~15 distinct GUI
// event-payload types read by field off the live event record.
//
// ⭐ 2026-09-16 -- THE "BLOCKED" BANNER THAT USED TO SIT HERE WAS STALE, AND IT WAS THE ONLY
// THING KEEPING THE IN-GAME EATRAX CHYRON OFF THE SCREEN. It said the EATrax cases could not
// be written because EaTraxHelper, OptionsDataProfile and GuiEventTimeInfo::GetTime had "no
// reconstructable type home". Every one of them has a home with bodies today:
//   * BrnSound::Module::Io::EaTraxHelper   -> BrnPreUpdateSharedIo.h:80   (mounted)
//   * BrnGui::OptionsDataProfile           -> BrnGuiOptionsDataProfile.h  (mounted)
//   * CgsGui::GuiEventTimeInfo::GetTime    -> CgsGuiEventTypeDefs.cpp:14  (TU was simply not
//     MOUNTED, which is a build-list gap, not a missing body -- now mounted)
// The cache far members the banner listed are just the profile reached positionally:
// cache+0xB878 IS GetOptionsDataProfile() (BrnGuiCache.h:1001/:2116), and profile+0x7344 is
// miLastPlayedSongIndex. Cases 26 and 502 are now written from the asm; see each in place.
//
// Invite and classical notification routes are recovered from ARTIST82509338.
// ===================================================================================
#include "SDKs/RenderEngineClub/MAIN/components/src/pixelformat.h"
#include "GameSource/Gui/BrnGuiAlwaysAvailableComponentsManager.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiAlwaysAvailableComponentsManager.cpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface::RegisterForEvents
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                     // CgsGui::GuiAccessPointers
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                        // BrnFlapt::FileRef
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                       // CGS_ASSERT
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"         // the in-queue Update walks
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstring>
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::StrCpy (header-inline)
#include "GameSource/Gui/BrnGuiCache.h"                                  // BrnGui::GuiCache (event 64 connect)
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"              // CgsGui::GuiEventTimeInfo (event 26)
#include "GameSource/Gui/Events/BrnGuiEventAudioTrax.h"                   // GuiEATraxNewTrackEvent (event 502)
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"                      // OptionsDataProfile (case 502 tail)
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"        // Io::EaTraxHelper (case 502)

namespace BrnGui
{
    // The GUI events the manager registers to observe: the X360 passes the real game-data
    // table dword_8206F760 with a hard-coded count of 19 (asm @0x824F37FC `li r5,0x13`;
    // DWARF `maiEventToObserve[19]` / `miNumEventsObserved == 19`). ALL 19 literal values
    // below are ATTESTED: dumped directly from the ARTIST IDA database at 0x8206F760
    // (2026-07-16; the table sits right after the "ShowtimeMsg_cpt" string literal), in
    // the authored order. The Update switch @0x82509338 handles fifteen of them; 21 / 94 /
    // 96 / 192 are observed-but-unhandled there (online-invite family).
    const s32 AlwaysAvailableComponentsManager::maiEventToObserve[19] = {
        26, 21, 43, 44, 9, 64, 105, 175, 502, 586,
        503, 72, 94, 192, 96, 392, 516, 191, 355,
    };   // ARTIST dword_8206F760 (IDA-dump attested)

    namespace
    {

        // The movie-clip / component names the X360 binds each always-available component to.
        const char* const KAC_EATRAX_COMPONENT_MOVIE_CLIP        = "EATrax_mc";
        const char* const KAC_ONLINE_NOTIFICATION_COMPONENT_NAME = "OnlineInvite_mc";
    }
    const s32 AlwaysAvailableComponentsManager::miNumEventsObserved = 19;   // asm @0x824F37FC: li r5, 0x13

    const char AlwaysAvailableComponentsManager::KAC_ACHIEVEMENT_POPUP_COMPONENT_NAME[20] = "AchievementPopup_mc";
    const char AlwaysAvailableComponentsManager::KAC_SAVE_ICON_COMPONENT_NAME[12] = "SaveIcon_mc";
    const char AlwaysAvailableComponentsManager::KAC_SHOWTIME_MESSAGE_CPT_NAME[16] = "ShowtimeMsg_cpt";


    // @0x824F3628 -- construct the EventObserver base and the five always-available
    // components in place, then clear the manager's flags / pointers.
    void AlwaysAvailableComponentsManager::Construct()
    {
        CgsGui::EventObserver::Construct();

        // The components take the manager's StateInterface (the EventObserver base member,
        // guest +4) as their channel to the rest of the GUI.
        mEATraxInGameComponent.Construct(KAC_EATRAX_COMPONENT_MOVIE_CLIP, &mStateInterface, 0);
        mAchievementPopupComponent.Construct(KAC_ACHIEVEMENT_POPUP_COMPONENT_NAME, &mStateInterface, 0);
        mOnlineNotificationMessageComponent.Construct(KAC_ONLINE_NOTIFICATION_COMPONENT_NAME,
                                                      &mStateInterface, 0);
        // The save-icon and showtime components are polymorphic; the X360 dispatches their
        // Construct through the vtable (slot 0).
        mSaveIconComponent.Construct(KAC_SAVE_ICON_COMPONENT_NAME, &mStateInterface, 0);
        mShowtimeMessageComponent.Construct(KAC_SHOWTIME_MESSAGE_CPT_NAME, &mStateInterface, 0);

        mePrepareStage = E_PREPARE_START;

        mbExternalResourcesDependenciesLoaded = false;
        mbGameLoadStateCompleted              = false;
        mbContainerMovieClipPlaying           = false;
        mbShowNewsNotification                = false;

        mbFlaptPrepared = false;
        mpGuiCache      = 0;
    }

    // @0x824F3760 -- advance the prepare/register state machine one step. Each call drops
    // into its current stage and falls through to the next, so a single call can walk
    // START -> REGISTERFOREVENTS -> LOADRESOURCES; it returns true only once the GuiCache has
    // been latched (mpGuiCache != null, set by the connect event in Update) and the stage
    // reaches DONE.
    bool AlwaysAvailableComponentsManager::Prepare(CgsGui::GuiAccessPointers* lpGuiAccessPointers)
    {
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
            mePrepareStage = E_PREPARE_START;
            // Prepare the EventObserver base (its StateInterface) with the access pointers
            // and a null resource allocator (X360 passes 0 for the allocator).
            CGS_ASSERT_AT(CgsGui::EventObserver::Prepare(lpGuiAccessPointers, 0),
                "CgsGui::EventObserver::Prepare(lpGuiAccessPointers)",
                    CGS_ARTIST_FILE, 140 /* ARTIST 0x824F37DC */);

            // fall through

        case E_PREPARE_REGISTERFOREVENTS:
            mePrepareStage = E_PREPARE_REGISTERFOREVENTS;
            mStateInterface.RegisterForEvents(maiEventToObserve, miNumEventsObserved);
            // fall through

        case E_PREPARE_LOADRESOURCES:
            mePrepareStage = E_PREPARE_LOADRESOURCES;
            // Only advance to DONE once the GuiCache pointer has been latched.
            if (mpGuiCache == 0)
            {
                return false;
            }
            // fall through

        case E_PREPARE_DONE:
            mePrepareStage = E_PREPARE_DONE;
            return true;

        default:
            return false;
        }
    }

    // @0x824F3858 -- bind every always-available component to its named movie clip in the
    // supplied flapt file, initialise the EATrax + achievement components, and mark the
    // container clip playing / the flapt prepared.
    void AlwaysAvailableComponentsManager::PrepareFlapt(const BrnFlapt::FileRef& lFile)
    {
        mEATraxInGameComponent.Prepare(KAC_EATRAX_COMPONENT_MOVIE_CLIP, lFile);
        mAchievementPopupComponent.Prepare(KAC_ACHIEVEMENT_POPUP_COMPONENT_NAME, lFile);
        mOnlineNotificationMessageComponent.Prepare(KAC_ONLINE_NOTIFICATION_COMPONENT_NAME, lFile);
        mSaveIconComponent.Prepare(KAC_SAVE_ICON_COMPONENT_NAME, lFile);
        mShowtimeMessageComponent.Prepare(KAC_SHOWTIME_MESSAGE_CPT_NAME, lFile);

        mbContainerMovieClipPlaying = true;

        mEATraxInGameComponent.Initialize();
        mAchievementPopupComponent.Initialize();

        mbFlaptPrepared = true;
    }

    // The five helpers below have no copy of their own in ARTIST: Update 0x82509338 expands every call.
    void AlwaysAvailableComponentsManager::DisplayEATraxChange(const char* lpArtistName, const char* lpTrackName,
                                                               const char* lpAlbumName, bool lbLocalisedText)
    {
        if (mbContainerMovieClipPlaying)
        {
            mEATraxInGameComponent.DisplayNewTrackNotification(lpArtistName, lpTrackName, lpAlbumName, lbLocalisedText);
        }
    }

    void AlwaysAvailableComponentsManager::DisplayOnlineNotification(const char* lpcPlayerName,
        OnlineInviteMessageComponent::EOnlineNotificationChyronType leChyronType)
    {
        if (mbContainerMovieClipPlaying)
        {
            mOnlineNotificationMessageComponent.ShowMessage(lpcPlayerName, leChyronType);
        }
    }

    void AlwaysAvailableComponentsManager::DisplayOnlineNotification(s32 liNumberOnline,
        OnlineInviteMessageComponent::EOnlineNotificationChyronType leChyronType)
    {
        if (mbContainerMovieClipPlaying)
        {
            mOnlineNotificationMessageComponent.ShowMessage(liNumberOnline, leChyronType);
        }
    }

    void AlwaysAvailableComponentsManager::DisplaySaveIcon()
    {
        mSaveIconComponent.ShowSaveIcon();
    }

    void AlwaysAvailableComponentsManager::HideSaveIcon()
    {
        mSaveIconComponent.HideSaveIcon();
    }

    // @0x824F3920 -- latch the input GUI event queue the manager pumps each frame in Update.
    void AlwaysAvailableComponentsManager::SetInEventQueue(::InputBuffer::GuiEventQueue* lpInGuiEventQueue)
    {
        mpInGuiEventQueue = lpInGuiEventQueue;
    }

    // @0x82509338 -- per-frame event pump for the always-available overlays. DWARF cpp:364 lpEvent /
    // :365 liEventSize / :366 liEventType; ARTIST has no separate per-event function: the switch is inline.
    void AlwaysAvailableComponentsManager::Update()
    {
        // The console gates the whole pump on the flapt being bound (this+65988): with no
        // clips bound there is nothing to drive.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        if (!mbFlaptPrepared)
            return;
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
            case 72:   // external resource dependencies loaded
                mbExternalResourcesDependenciesLoaded = true;
                break;

            case 64:   // connect: latch the GuiCache (the far members the in-game cases read)
                if (!mpGuiCache)
                {
                    // DWARF cpp:387 lpCacheEvent, the stream assert :388 (ARTIST 0x825097xx, tests the pointer it latches).
                    const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
                        "Invalid cache in AlwaysAvailableComponentsManager::Update", CGS_ARTIST_FILE, 388);
                    mpGuiCache = lpCacheEvent->mpCachePointer;
                }
                break;

            case 105:    // invite, buddy-online or online-buddy-count notification
            {
                const GuiEventBuddyNotification* lpBuddyNotificationEvent =
                    reinterpret_cast<const GuiEventBuddyNotification*>(lpEvent);
                // DWARF EBuddyNotification: 0 INVITE, 1 BUDDY_ONLINE, 2 NUM_ONLINE_BUDDIES; ARTIST 0x825096B0..0x82509778
                // (cmplwi 1 / blt / beq, cmplwi 3 / blt) lays the arms out 2, 1, 0 behind the failure arm.
                switch (lpBuddyNotificationEvent->meBuddyNotification)
                {
                case 2:
                    DisplayOnlineNotification(
                            lpBuddyNotificationEvent->miNumBuddies,
                            OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_NUM_BUDDIES_ONLINE);
                    break;
                case 1:
                    DisplayOnlineNotification(
                            lpBuddyNotificationEvent->mBuddyName.GetPlayerName(),
                            OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_BUDDY_ONLINE);
                    break;
                case 0:
                    DisplayOnlineNotification(
                            lpBuddyNotificationEvent->mBuddyName.GetPlayerName(),
                            OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_INVITE_RECEIVED);
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Invalid buddy notification type : " << static_cast<s32>(lpBuddyNotificationEvent->meBuddyNotification) << "\n", CGS_ARTIST_FILE, 426);
                    DisplayOnlineNotification(
                            "Invalid Buddy Name",
                            OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_INVITE_RECEIVED);
                    break;
                }
                break;
            }

            case 175:   // host-start notification
                DisplayOnlineNotification(
                        "",
                        OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_HOST_START_EVENT);
                break;

            case 43:    // network-connected/news notification
            {
                const CgsGui::GuiEventNetworkConnected* lpConnectedEvent =
                    reinterpret_cast<const CgsGui::GuiEventNetworkConnected*>(lpEvent);   // DWARF cpp:446
                CGS_ASSERT_AT(lpConnectedEvent != 0, "lpConnectedEvent", CGS_ARTIST_FILE, 447);   // ARTIST li r5,0x1bf
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 449);      // li r5,0x1c1
                if (lpConnectedEvent->maData[1] != 0 && !mbShowNewsNotification)
                {
                    mbShowNewsNotification = true;
                    DisplayOnlineNotification(
                            "",
                            OnlineInviteMessageComponent::E_ONLINENOTIFICATIONCHYRONTYPE_NEW_NEWS);
                }
                break;
            }

            case 44:   // buddy notification cleared
                mbShowNewsNotification = false;
                break;

            case 26:   // per-frame time-step: stamp the timed (in-game) overlays
                // ⭐ RESTORED 2026-09-16. The old FLAG said GuiEventTimeInfo::GetTime()
                // "is not committed to the link". Its body was in the tree all along
                // (CgsGuiEventTypeDefs.cpp:14) -- the TU simply was not MOUNTED, so the
                // flag was stale rather than true. Mounted, and the console's two stamps
                // restored. Without them mfCurrentGameTime_Seconds never advances, so the
                // EATrax chyron's anim-out timer can never expire and the overlay could
                // never hide itself even once something showed it.
                //   82509840  stbx r10, r28, 0x101B9   ; mbGameLoadStateCompleted = true
                //   82509844  bl 0x8240E328            ; GuiEventTimeInfo::GetTime
                //   82509848  add r3, r28, r27         ; r27 == 0x10020, the EATrax chyron
                //   8250984C  bl 0x82415C18            ; EATraxInGameComponent::SetTime
                //   82509854  bl 0x8240E328            ; GetTime again (the console re-reads)
                //   82509858  add r3, r28, r31         ; r31 == 0x10060, the achievement popup
                //   8250985C  bl 0x82415D60            ; AchievementPopupComponent::SetTime
                mbGameLoadStateCompleted = true;
                {
                    // GuiEventTimeInfo is a PLAIN 8-byte payload, not GuiEvent<N>-derived,
                    // so the queue pointer IS the record -- the console passes r25 straight
                    // to GetTime. Same reinterpret the tree already uses at
                    // BrnGuiModule.cpp:1936 and BrnOnlineScoreboards_wI_06.cpp:328.
                    const CgsGui::GuiEventTimeInfo* lpTimeEvent =
                        reinterpret_cast<const CgsGui::GuiEventTimeInfo*>(lpEvent);
                    // The console calls GetTime once per consumer (826E: two separate bl's);
                    // it is a pure accessor, so the two reads are the same value.
                    mEATraxInGameComponent.SetTime(
                        static_cast<f32>(lpTimeEvent->GetTime()));
                    mAchievementPopupComponent.SetTime(
                        static_cast<f32>(lpTimeEvent->GetTime()));
                }
                break;

            case 392:  // showtime banner: show / hide
            {
                const GuiShowtimeTriggered* lShowtimeTriggered = static_cast<const GuiShowtimeTriggered*>(lpEvent);   // DWARF cpp:590
                if (lShowtimeTriggered->mbShowtimeEntered == true)
                    mShowtimeMessageComponent.Show();
                else
                    mShowtimeMessageComponent.Hide(true);
                break;
            }

            case 355:  // autosave icon: show (payload==1) / hide the top-left save spinner
            {
                const GuiAutosaveShowIcon* lpAutosaveShowIconEvent = static_cast<const GuiAutosaveShowIcon*>(lpEvent);   // DWARF cpp:537
                if (lpAutosaveShowIconEvent->mbShowIcon == true)
                    DisplaySaveIcon();
                else
                    HideSaveIcon();
                break;
            }

            case 191:  // showtime hide (immediate) when the payload flag is clear
            {
                // DWARF cpp:614 lpActivateCrashNav (GuiEvent<191>): ARTIST 0x825098EC reads the payload WORD (lwz / cmpwi 0).
                const GuiEventActivateCrashNav* lpActivateCrashNav = reinterpret_cast<const GuiEventActivateCrashNav*>(lpEvent);
                if (lpActivateCrashNav->muActivate == 0)
                    mShowtimeMessageComponent.Hide(true);
                break;
            }

            // ⭐ RESTORED 2026-09-16 -- the EATrax "now playing" chyron. The old FLAG said
            // BrnSound::Module::Io::EaTraxHelper had "no committed type home"; that was true
            // when it was written and is not any more (the EA Trax wave gave it a home at
            // BrnPreUpdateSharedIo.h:80, with all three getters bodied and the TU mounted).
            // The stale flag was the only thing keeping the chyron off the screen.
            //
            // Console @0x82509908 (the 0x1F6 arm of the id dispatch at 0x82509884):
            //   82509910  bl 0x826B0420   ; EaTraxHelper::GetAlbumName (event->miSong)
            //   82509920  bl 0x826B0380   ; EaTraxHelper::GetSongName
            //   82509930  bl 0x826B03D0   ; EaTraxHelper::GetArtistName
            //   82509934  lbzx r11, r28, r23   ; r23 == 0x101BA, mbContainerMovieClipPlaying
            //   82509940  beq  -> 0x82509958   ; ...the chyron only shows while it is set
            //   82509944  li r7, 0             ; lbLocalised = false (raw metadata strings)
            //   82509950  add r3, r28, r27     ; r27 == 0x10020, mEATraxInGameComponent
            //   82509954  bl 0x82439F08        ; DisplayNewTrackNotification(artist,song,album)
            // Argument order is settled by the register assignment: r4 artist, r5 song,
            // r6 album -- note the GETTERS are called album/song/artist, the reverse.
            // The producer is already in the tree: MusicEffect posts this record as event
            // 502, 24 bytes, with miSong at +0x10 and the set flag at +0x14
            // (BrnMusicEffect.cpp:699-713), and 502 is already in this manager's
            // RegisterForEvents list above.
            case 502:
            {
                const GuiEATraxNewTrackEvent* lpTraxEvent =
                    reinterpret_cast<const GuiEATraxNewTrackEvent*>(lpEvent);
                BrnSound::Module::Io::EaTraxHelper lHelper;   // DWARF cpp:475
                DisplayEATraxChange(
                        lHelper.GetArtistName(lpTraxEvent->miSongIndex), lHelper.GetSongName(lpTraxEvent->miSongIndex),
                        lHelper.GetAlbumName(lpTraxEvent->miSongIndex), false);

                // 82509958..82509960 -- an AUDITION stops here; only a real track change
                // persists to the profile.
                if (lpTraxEvent->mbPreview != 0)
                    break;

                // 8250996C..825099CC -- the profile tail. This was FLAG'd too, on the same
                // stale "OptionsDataProfile has no committed type home" claim; it has a home
                // (BrnGuiOptionsDataProfile.h) and GetOptionsDataProfile/SetTraxRemaining are
                // both bodied. The console reaches the profile as a GuiCache FAR member --
                // `addi r31, r31, -0x4788` on cache+0x10000 is cache+0xB878, which is exactly
                // where GetOptionsDataProfile() points (BrnGuiCache.h:1001/:2116).
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 486);   // cpp:486 (ARTIST li r5,0x1e6)
                OptionsDataProfile* lpOptionsDataProfile =
                    mpGuiCache->GetMenuOptionsData();
                CGS_ASSERT_AT(lpOptionsDataProfile != 0, "lpOptionsDataProfile", CGS_ARTIST_FILE, 489);   // cpp:489 (li r5,0x1e9)
                // 825099C8  stw r11, 0x7344(r31) -- the setter, inlined by the console.
                lpOptionsDataProfile->SetLastPlayedSongIndex(lpTraxEvent->miSongIndex);
                // 825099CC  bl 0x824F0180
                lpOptionsDataProfile->SetTraxRemaining(&lpTraxEvent->mRemainingSongs);
                break;
            }

            case 586:  // new achievement unlocked
            {
                const GuiAchievementsEarned* lpAchievementsEarnedEvent = static_cast<const GuiAchievementsEarned*>(lpEvent);   // DWARF cpp:625
                mAchievementPopupComponent.DisplayNewAchievementNotification(&lpAchievementsEarnedEvent->mAchievementsEarned);
                break;
            }

            case 9:    // fall-through hide: only once fully prepared
            case 516:
                if (mePrepareStage == E_PREPARE_DONE)
                    mShowtimeMessageComponent.Hide(true);
                break;

            case 503:
            {
                const GuiClassicalChyronEvent* lpClassicalChyronEvent = reinterpret_cast<const GuiClassicalChyronEvent*>(lpEvent);   // DWARF :499; the queue record IS the 503 payload (ARTIST 0x82509A20 addi r29,r25,4)
                CgsCore::StrCpy(macComposerTextId, 48, lpClassicalChyronEvent->macComposerTextId);   // DWARF cpp:499 StrCpy x2
                CgsCore::StrCpy(macWorkTextId, 48, lpClassicalChyronEvent->macWorkTextId);
                DisplayEATraxChange(macComposerTextId, macWorkTextId,
                        "BLANK_TEMP_STRING", true);   // ARTIST 0x82509CD0 reloads the literal at 0x820756D0 (not the empty 0x820046A7)
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 517);   // ARTIST li r5,0x205
                mpGuiCache->GetMenuOptionsData()->SetLastPlayedPictureParadiseMusicIndex(lpClassicalChyronEvent->miPieceIndex);
                break;
            }

            default:
                break;
            }

            liEventType = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }


    // =======================================================================================
    // AlwaysAvailableComponentsManager::UpdateTimedComponents  -- GuiModule::Update's own
    // gated overlay tick, 0x8252A27C..0x8252A2CC. NOT a console function: the console INLINES
    // this block into GuiModule::Update. It is a named method here only because every member
    // it touches is private to this class.
    //
    // WHY IT EXISTS (owner report 2026-09-16, "the EA Trax popup is stuck"): the in-game
    // chyron was decompiled, mounted and shown -- and then never ticked. EATraxInGameComponent
    // ::Update @0x82439E70 is what notices the game clock has passed mfAnimOutTime_Seconds,
    // plays AnimOut, hides the clip and publishes GuiEATraxChyronActive(false). With no caller
    // the chyron animated IN and stayed on screen for the rest of the session, overlapping the
    // HUD. `bl 0x82439E70` has exactly ONE caller in the image -- GuiModule::Update -- and
    // this is that call site. The omission was mine, in the commit that landed the chyron.
    // =======================================================================================
    void AlwaysAvailableComponentsManager::UpdateTimedComponents()
    {
        // 0x8252A288..0x8252A298. The console compares against 1 exactly, not "non-zero".
        if (mbContainerMovieClipPlaying != true)
            return;

        mEATraxInGameComponent.Update();       // 0x8252A2A4  (this + 0x10020)
        mAchievementPopupComponent.Update();   // 0x8252A2B0  (this + 0x10060)
        mSaveIconComponent.Update();           // 0x8252A2BC  (this + 0x10124), an empty body
        mOnlineNotificationMessageComponent.Update(); // 0x8252A2C8  (this + 0x100B8)
    }
}

#undef CGS_ARTIST_FILE
