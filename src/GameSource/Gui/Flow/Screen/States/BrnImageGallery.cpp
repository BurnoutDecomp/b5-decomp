#include "GameSource/Gui/Flow/Screen/States/BrnImageGallery.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"   // CgsGui::GuiEventControllerInputPressed
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnImageGallery.cpp"
#define CGS_ARTIST_FILE_BRNIMAGEGALLERY_H "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnImageGallery.h"
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"            // CgsContainers::FastBitArray (collected-data bits)
#include "GameShared/GameClasses/Containers/CgsHash.h"                    // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"                 // CgsCore::MemSet (XMemSet)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SPrintf / SnPrintf
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventWrapper
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers (the cache pointer)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // CgsGui::GuiEventAptTriggerPayload (event 21)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"           // FormatDateString / ParameterFormatType
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"    // CgsSystem::DateAndTime (image capture date)
#include "GameSource/Input/GameInputActions.h"                            // EGameInputActions (controller actions)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // flat image-gallery response records 518/520/522
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiOverlayRequest / GuiOverlayCompleteEvent / GuiAudioTriggerEvent / GuiEventActivateCrashNav / GuiFlow
#include "SharedClasses/World/BrnWorldRegion.h"                           // BrnWorld::WorldRegion (image capture district)

#include <cstring>   // std::strstr / std::strcmp
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

// BrnGui::ImageGalleryState -- the image-gallery screen state.
//
//   OnEnter / OnLeave / Update and the whole Update closure: the five-step sequencer
//   (UpdateLoadResources / UpdateWFInit / UpdateSetup / UpdateRunning, plus
//   UpdatePermanent every live frame), the in-queue handlers (controller, load
//   notification, overlay complete, image info, collected count / data), the carousel
//   refresh and the small view helpers. Out-queue records are posted through
//   GetOutputEventQueue()->AddEvent with their console wire sizes, channel 40 (GUI out)
//   unless noted.

namespace BrnGui
{
    namespace GameStateModuleIO = BrnGameState::GameStateModuleIO;

    // ---- statics ---------------------------------------------------------------------------
    // The events the screen subscribes to, in the console's order: controller action, apt
    // trigger, gui cache, image info, collected count, collected data, image load complete,
    // overlay complete.
    const s32 ImageGalleryState::maiEventToObserve[8] = { 6, 21, 64, 518, 520, 522, 523, 189 };
    const s32 ImageGalleryState::miNumEventsObserved  = 8;

    // The gallery's apt package (resource id 164, "ON_IMG_GAL").
    const CgsGui::sResourceTuple ImageGalleryState::maResourcesToLoad[1] =
        { { 164, CgsGui::E_GUI_RESOURCETYPE_APT } };
    const u32 ImageGalleryState::muNumResourcesToLoad = 1;

    // The category tab titles (indexed by EGuiImageCategories).
    const char* ImageGalleryState::KAPC_MENU_TITLES[4] =
    {
        "$IMAGE_GALLERY_FREEBURN",
        "$IMAGE_GALLERY_EVENT_MUGSHOTS",
        "$IMAGE_GALLERY_RULEBREAKER",
        "$IMAGE_GALLERY_PHOTOFINISH",
    };

    const char ImageGalleryState::KAC_CAROUSEL_ANIMATOR_NAME[23]             = "CarouselAnimation_anim";
    const char ImageGalleryState::KAC_CAROUSEL_ITEM_LEFT_NAME[20]            = "CarouselItemLeft_mc";
    const char ImageGalleryState::KAC_CAROUSEL_ITEM_MIDDLE_NAME[19]          = "CarouselItemMid_mc";
    const char ImageGalleryState::KAC_CAROUSEL_ITEM_RIGHT_NAME[21]           = "CarouselItemRight_mc";
    const char ImageGalleryState::KAC_CAROUSEL_LEFT_ARROW_ANIMATOR_NAME[15]  = "ArrowLeft_anim";
    const char ImageGalleryState::KAC_CAROUSEL_RIGHT_ARROW_ANIMATOR_NAME[16] = "ArrowRight_anim";
    const char ImageGalleryState::KAC_WHO_TEXT[11]                           = "WhoText_mc";
    const char ImageGalleryState::KAC_WHERE_TEXT[13]                         = "WhereText_mc";
    const char ImageGalleryState::KAC_WHEN_TEXT[12]                          = "WhenText_mc";
    const char ImageGalleryState::KAC_IMAGE_INFO_ANIMATOR_NAME[15]           = "ImageInfo_anim";
    const char ImageGalleryState::KAC_CURRENT_IMAGE_TEXT[11]                 = "ImageNo_mc";
    const char ImageGalleryState::KAC_TOTAL_IMAGE_TEXT[11]                   = "TotalNo_mc";
    const char ImageGalleryState::KAC_BUTTON_ANIMATOR_NAME[13]               = "Buttons_anim";

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type
        typedef CgsLanguage::LanguageManager             LanguageManager;


        // The in-queue events Update's steps dispatch on (the maiEventToObserve set).
        const s32 KI_EVENT_IMAGE_INFO        = 518;
        const s32 KI_EVENT_COLLECTED_COUNT   = 520;
        const s32 KI_EVENT_COLLECTED_DATA    = 522;
        const s32 KI_EVENT_IMAGE_LOAD_DONE   = 523;

        // The out-queue ids this screen posts.
        const s32 KI_GUI_EVENT_IMAGE_EXPORT_REQUESTED      = 361;
        const s32 KI_GUI_EVENT_AUDIO_TRIGGER               = 457;
        const s32 KI_GUI_EVENT_IMAGE_GALLERY_REQUEST       = 517;
        const s32 KI_GUI_EVENT_REQUEST_COLLECTED_COUNT     = 519;
        const s32 KI_GUI_EVENT_REQUEST_COLLECTED_DATA      = 521;

        // The apt movie the screen plays (gGuiResourceIdentifier[164] == "ON_IMG_GAL", the
        // resource list's id) on display level 3; OnLeave unbinds the level with "".
        const s32         KI_RESOURCE_ID_IMAGE_GALLERY = 164;
        const char* const KPC_EMPTY                    = "";

        // The component apt id argument (no parent, unset id).

        // GuiAudioTriggerEvent::meAction for every menu cue.

        // The overlay ids the screen raises / reacts to.

        // The district localisation ids the "where" text looks up (an image table of
        // EDistrict-indexed ids).
        const char* const KAPC_DISTRICT_TEXT_IDS[18] =
        {
            "NHD_OV",  "NHD_WA", "NHD_TB", "NHD_BS", "NHD_ES", "NHD_HP",
            "NHD_HH",  "NHD_RRC","NHD_SB", "NHD_PV", "NHD_PW", "NHD_CS",
            "NHD_LP",  "NHD_SV", "NHD_DT", "NHD_RC", "NHD_MC", "NHD_WF",
        };



        // The three response views share the canonical flat wire types with the
        // GameState-to-GUI translator; the queue's type/size header is separate from payload bytes.
        typedef GuiImageGalleryImageInfoEvent ImageInfoPayload;
        typedef GuiImageGalleryCollectedDataEvent CollectedDataPayload;

        // ---- out-queue payloads (boxed by GuiEventWrapper<T, 40>) ---------------------------
        // Ids 519 / 521: one gallery type (16-byte records).
        template <s32 N>
        struct ImageGalleryTypePayload
        {
            GameStateModuleIO::EImageGalleryType meImageGalleryImageType;

            s32 GetEventType() const { return N; }
        };

        CGS_STATIC_ASSERT((sizeof(GuiSaveLoadImageExportRequested) == 17), "export payload is 17 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventWrapper<GuiSaveLoadImageExportRequested, 40>) == 32),
                      "export record is 32 bytes");

        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventShowHideHud>) == 16), "show/hide hud record is 16 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304), "overlay request record is 304 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiEventActivateCrashNav>) == 20), "activate-crashnav record is 20 bytes");
        CGS_STATIC_ASSERT((sizeof(GuiAudioTriggerEvent) == 100), "ARTIST audio trigger payload is100 bytes");
        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventWrapper<GuiAudioTriggerEvent, 40>) == 112),
                          "ARTIST audio trigger wrapper is112 bytes");

        template <class TPayload>
        void PostWrapped(CgsGui::StateInterface* lpStateInterface, TPayload& lrPayload)
        {
            lpStateInterface->OutputGuiEvent(lrPayload);
        }

        template <s32 N>
        void PostImageGalleryTypeRequest(CgsGui::StateInterface* lpStateInterface,
                                         GameStateModuleIO::EImageGalleryType leType)
        {
            ImageGalleryTypePayload<N> lRequest;
            lRequest.meImageGalleryImageType = leType;
            PostWrapped(lpStateInterface, lRequest);
        }

        // "%d" of liValue through the integer formatter into lrField.
        void SetIntegerText(TextField& lrField, s32 liValue)
        {
            char lacText[64];
            CgsCore::SnPrintf(lacText, sizeof(lacText), "%d", liValue);
            lacText[sizeof(lacText) - 1] = 0;
            lrField.SetLocalisedText(lacText, LanguageManager::E_FORMAT_INTEGER);
        }
    }

    // Subscribe, take the cache, build every component (the four category tabs, the 20
    // overview slots, the carousel and its animators / text fields), reset the counters
    // and post "crash nav inactive" + "hide the HUD".
    void ImageGalleryState::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
        mbPendingSnapShotRequest = false;

        // DWARF cpp:148 liIndex (one counter for both loops), cpp:149 lacItemName. The console formats into 31
        // characters and terminates the 32nd byte. DWARF lists no other local for the loops (no element
        // references): the array elements are indexed at each use, as ARTIST 0x82495A2C..0x82495AAC forms them.
        s32 liIndex;
        char lacItemName[32];

        mCategorySelectableGroup.Construct(KPC_EMPTY, mpStateInterface, 0, SelectableGroup::KU64_NO_ID);
        for (liIndex = 0; liIndex < E_GUI_IMAGE_CATEGORIES_COUNT; ++liIndex)
        {
            CgsCore::SPrintf(lacItemName, sizeof(lacItemName) - 1, "categoryMenu%i_mc", liIndex);
            lacItemName[sizeof(lacItemName) - 1] = 0;

            maCategorySelectable[liIndex].Construct(lacItemName, mpStateInterface, 0, SelectableGroup::KU64_NO_ID);
            mCategorySelectableGroup.Add(&maCategorySelectable[liIndex]);
            maCategorySelectable[liIndex].SetCategory(KAPC_MENU_TITLES[liIndex]);
            maCategorySelectable[liIndex].SetCollected(0);
        }

        mCarouselOverviewSelectableGroup.Construct(KPC_EMPTY, mpStateInterface, 0, SelectableGroup::KU64_NO_ID);
        for (liIndex = 0; liIndex < KI_MAX_IMAGES; ++liIndex)
        {
            CgsCore::SPrintf(lacItemName, sizeof(lacItemName) - 1, "Overview_%i_mc", liIndex);
            lacItemName[sizeof(lacItemName) - 1] = 0;

            maCarouselOverviewSelectable[liIndex].Construct(lacItemName, mpStateInterface, 0, SelectableGroup::KU64_NO_ID);
            mCarouselOverviewSelectableGroup.Add(&maCarouselOverviewSelectable[liIndex]);
        }

        mCarouselAnimator.Construct(KAC_CAROUSEL_ANIMATOR_NAME, mpStateInterface, 0);
        maCarouselItems[0].Construct(KAC_CAROUSEL_ITEM_LEFT_NAME, mpStateInterface, 0);
        maCarouselItems[1].Construct(KAC_CAROUSEL_ITEM_MIDDLE_NAME, mpStateInterface, 0);
        maCarouselItems[2].Construct(KAC_CAROUSEL_ITEM_RIGHT_NAME, mpStateInterface, 0);
        mCarouselLeftArrowAnimator.Construct(KAC_CAROUSEL_LEFT_ARROW_ANIMATOR_NAME, mpStateInterface, 0);
        mCarouselRightArrowAnimator.Construct(KAC_CAROUSEL_RIGHT_ARROW_ANIMATOR_NAME, mpStateInterface, 0);

        miCurrentlySelectedCarouselItem = 0;
        mbIsCurrentLocked               = false;
        miRequestsLeftPending           = 1;

        mWhoText.Construct(KAC_WHO_TEXT, mpStateInterface, 0);
        mWhereText.Construct(KAC_WHERE_TEXT, mpStateInterface, 0);
        mWhenText.Construct(KAC_WHEN_TEXT, mpStateInterface, 0);
        mImageInfoAnimator.Construct(KAC_IMAGE_INFO_ANIMATOR_NAME, mpStateInterface, 0);
        mCurrentImageText.Construct(KAC_CURRENT_IMAGE_TEXT, mpStateInterface, 0);
        mTotalImageText.Construct(KAC_TOTAL_IMAGE_TEXT, mpStateInterface, 0);
        mButtonAnimator.Construct(KAC_BUTTON_ANIMATOR_NAME, mpStateInterface, 0);

        CgsCore::MemSet(maiPhotoCountPerCategory, 0, sizeof(maiPhotoCountPerCategory));   // ARTIST 0x82495D24 XMemSet

        meInternalState = E_INTERNALSTATE_LOADRESOURCES;

        GuiEventActivateCrashNav lActivateCrashNav;   // DWARF cpp:199
        lActivateCrashNav.muActivate = 0u;
        lActivateCrashNav.muParam = 0;
        mpStateInterface->OutputGuiEvent(lActivateCrashNav);

        GuiEventShowHideHud lShowHideHudEvent;   // DWARF cpp:204
        lShowHideHudEvent.mbShow = false;
        mpStateInterface->OutputGuiEvent(lShowHideHudEvent);

        mbSelectedImageValid = false;
    }

    // Stop listening, unbind the movie level and mark the state left.
    void ImageGalleryState::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        mpStateInterface->PlayAptMovie(KPC_EMPTY, KI_APT_MOVIE_LEVEL);
        meInternalState = E_INTERNALSTATE_LEFT;
    }

    // Run the sequencer: each completed step falls through into the next within the same
    // frame (load -> wait for components -> set up -> running). Every live frame then runs
    // the permanent step, and the in-queue is cleared.
    void ImageGalleryState::Update()
    {
        switch (meInternalState)
        {
            case E_INTERNALSTATE_LOADRESOURCES:
                meInternalState = E_INTERNALSTATE_LOADRESOURCES;
                if (!UpdateLoadResources())
                {
                    break;
                }
                // fall through
            case E_INTERNALSTATE_WFINIT:
                meInternalState = E_INTERNALSTATE_WFINIT;
                if (!UpdateWFInit())
                {
                    break;
                }
                // fall through
            case E_INTERNALSTATE_SETUP:
                meInternalState = E_INTERNALSTATE_SETUP;
                UpdateSetup();
                // fall through
            case E_INTERNALSTATE_RUNNING:
                meInternalState = E_INTERNALSTATE_RUNNING;
                UpdateRunning();
                break;

            case E_INTERNALSTATE_LEFT:
                break;

            default:
                // The console streams "Invalid internal state : " << meInternalState.
                // Streamed in place, as ARTIST builds it (cpp:270).
                CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                     CGS_ARTIST_FILE, 270);
                break;
        }

        if (meInternalState != E_INTERNALSTATE_LEFT)
        {
            UpdatePermanent();
        }

        mpInGuiEventQueue->Clear();
    }

    // Once the gallery package is resident: register the four tabs as the expected apt
    // components and play the movie.
    bool ImageGalleryState::UpdateLoadResources()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 328);
        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            SetExpectedAptComponentList();
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KI_RESOURCE_ID_IMAGE_GALLERY],
                                           KI_APT_MOVIE_LEVEL);
            return true;
        }
        return false;
    }

    // The per-frame init poll: once the cache reports every expected component initialised
    // (screen flow layer), clear the list and report done.
    bool ImageGalleryState::UpdateWFInit()
    {
        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            ClearExpectedComponent();
            return true;
        }
        return false;
    }

    // Enable the four tabs (asking the game for each tab's image count), highlight the first,
    // enable the overview strip and ask for the first gallery's occupancy, then hide both
    // arrows and print the current image number.
    void ImageGalleryState::UpdateSetup()
    {
        for (EGuiImageCategories leCategory = E_GUI_IMAGE_CATEGORIES_FIRST;
             leCategory < E_GUI_IMAGE_CATEGORIES_COUNT; leCategory++)
        {
            mCategorySelectableGroup.Enable(leCategory);
            PostImageGalleryTypeRequest<KI_GUI_EVENT_REQUEST_COLLECTED_COUNT>(
                mpStateInterface, GetGsmIOCategoryFromGuiEnum(leCategory));
        }
        mCategorySelectableGroup.HighlightIndex(0);

        for (s32 liSlot = 0; liSlot < KI_MAX_IMAGES; ++liSlot)
        {
            mCarouselOverviewSelectableGroup.Enable(liSlot);
        }
        PostImageGalleryTypeRequest<KI_GUI_EVENT_REQUEST_COLLECTED_DATA>(
            mpStateInterface, GameStateModuleIO::E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT);
        mCarouselOverviewSelectableGroup.HighlightIndex(0);

        mCarouselLeftArrowAnimator.AddOutputAptViewState("apt_Transition", "invisible", false);
        mCarouselRightArrowAnimator.AddOutputAptViewState("apt_Transition", "invisible", false);

        SetIntegerText(mCurrentImageText, miCurrentlySelectedCarouselItem + 1);
    }

    // Drain the in-queue (stopping once the state has been left), update both selectable
    // groups, then run the delayed snapshot export when one is pending.
    void ImageGalleryState::UpdateRunning()
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0 && meInternalState != E_INTERNALSTATE_LEFT)
        {
            switch (liEventId)
            {
                case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                    HandleControllerInputPressed(lpEvent);
                    break;

                case KI_EVENT_IMAGE_INFO:
                    HandleImageInfoEvent(lpEvent);
                    break;

                case KI_EVENT_COLLECTED_COUNT:
                    HandleCollectedCountEvent(static_cast<const GuiImageGalleryCollectedCountEvent*>(lpEvent));
                    break;

                case KI_EVENT_COLLECTED_DATA:
                    // DWARF types the handler's parameter as the event record (the queue hands out a CgsModule::Event base).
                    HandleCollectedDataEvent(static_cast<const GuiImageGalleryCollectedDataEvent*>(lpEvent));
                    break;

                case KI_EVENT_IMAGE_LOAD_DONE:
                    miRequestsLeftPending = 0;
                    maCarouselItems[0].HideLoading();
                    maCarouselItems[1].HideLoading();
                    maCarouselItems[2].HideLoading();
                    break;

                case KI_EVENT_OVERLAY_COMPLETE:
                    HandleOverlayComplete(lpEvent);
                    break;

                default:
                    break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mCategorySelectableGroup.Update();
        mCarouselOverviewSelectableGroup.Update();

        if (mbPendingSnapShotRequest)
        {
            --miSnapShotDelayCounter;
            if (miSnapShotDelayCounter < 1)
            {
                mbPendingSnapShotRequest = false;

                GuiSaveLoadImageExportRequested lImageRequest;   // DWARF cpp:492
                lImageRequest.mbVignette  = (GetCurrentCategory() == E_GUI_IMAGE_CATEGORIES_PHOTO_FINISH);
                lImageRequest.mPlayerName = mSelectedPlayerName;
                mpStateInterface->OutputGuiEvent(lImageRequest);

                GuiOverlayRequest lExportingPopupRequest;   // DWARF cpp:498
                lExportingPopupRequest.Construct("LineUpExport");
                mpStateInterface->OutputGuiEvent(lExportingPopupRequest);
            }
        }
    }

    // Every live frame: forward apt "loaded" triggers to the components.
    void ImageGalleryState::UpdatePermanent()
    {


        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_APT_TRIGGER)
            {
                const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
                if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
                {
                    HandleLoadNotification(lpTrigger->mpacComponentName);
                }
            }
        }
    }

    // Register one expected apt component by name: bounds-check the 7-slot list, hash the
    // NUL-terminated name (CgsHash over strlen bytes), append it and bump the count. The
    // overflow text is streamed (ARTIST 0x82482C58: Append through the stream's vtable).
    void ImageGalleryState::SetExpectedComponent(const char* lpacComponentName)
    {
        CGS_ASSERT_STREAM_AT(muNumExpectedComponents < KU_MAX_INIT_COMPONENTS_NUM,
                             "No space for new expected component", CGS_ARTIST_FILE_BRNIMAGEGALLERY_H, 284);

        // strlen (the XDK expands it to the console's while(*p++) walk) then hash the byte span.
        // CalculateHash takes a mutable char*; the name is read-only here.
        const u32 luHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpacComponentName), static_cast<s32>(std::strlen(lpacComponentName)));

        mauExpectedComponentIds[muNumExpectedComponents] = luHash;
        ++muNumExpectedComponents;
    }

    // Rebuild the expected-component list from the four category tabs and hand it to the
    // cache (screen flow layer).
    void ImageGalleryState::SetExpectedAptComponentList()
    {
        ClearExpectedComponent();
        for (s32 liCategory = 0; liCategory < E_GUI_IMAGE_CATEGORIES_COUNT; ++liCategory)
        {
            SetExpectedComponent(maCategorySelectable[liCategory].GetName());
        }
        CGS_ASSERT_AT(muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM,
            "muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM",
                CGS_ARTIST_FILE, 1057 /* ARTIST 0x8248476C */);

        mpGuiCache->SetExpectedAptComponentList(E_GUIFLOW_SCREEN, mauExpectedComponentIds,
                                                muNumExpectedComponents);
    }

    // Clear the pending expected-component list: zero the seven id slots and the count,
    // assert the cache pointer, then drop the screen layer's watch list.
    void ImageGalleryState::ClearExpectedComponent()
    {
        for (u32 luSlot = 0; luSlot < KU_MAX_INIT_COMPONENTS_NUM; ++luSlot)
        {
            mauExpectedComponentIds[luSlot] = 0;
        }
        muNumExpectedComponents = 0;

        CGS_ASSERT_AT(mpGuiCache,
            "mpGuiCache",
                "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnImageGallery.h", 310 /* ARTIST 0x82482D08 */);

        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    }

    // Running only. Up / down change the category tab (resetting the carousel to the first
    // image and asking for the new gallery's occupancy); left / right step the carousel;
    // select asks to lock the middle image, X to delete it (unless locked), Y to show the
    // owner's gamer card; cancel leaves (through the easy-drive exit when the screen was
    // entered that way). Every image request is refused while earlier ones are in flight.
    void ImageGalleryState::HandleControllerInputPressed(const CgsModule::Event* lpEvent)
    {
        if (meInternalState != E_INTERNALSTATE_RUNNING)
        {
            return;
        }

        const EGameInputActions leButtonId =   // DWARF cpp:567
            static_cast<EGameInputActions>(reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent)->miButtonId);
        switch (leButtonId)
        {
            case E_GAMEINPUTACTIONS_GUI_CANCEL:
                if (mpGuiCache->GetEnteredOnlineViaEasyDrive())
                {
                    CgsGui::GuiEventNetworkSuspension lSuspensionEvent;   // DWARF cpp:576
                    lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
                    mpStateInterface->OutputGuiEvent(lSuspensionEvent);
                    mpGuiCache->SetEnteredOnlineViaEasyDrive(false);
                    SendStateEvent("GO_BACK_EASY");
                }
                else
                {
                    SendStateEvent("GO_BACK");
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_UP:
                if (miRequestsLeftPending <= 0 && mCategorySelectableGroup.HighlightPrevious(false) == true)
                {
                    mCarouselAnimator.Run("transin");
                    miCurrentlySelectedCarouselItem = 0;
                    mCarouselOverviewSelectableGroup.HighlightIndex(0);
                    RefreshCarousel(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES);

                    GuiImageGalleryRequestCollectedDataEvent lRequestEvent;   // DWARF cpp:613
                    lRequestEvent.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
                    mpStateInterface->OutputGuiEvent(lRequestEvent);

                    if (maiPhotoCountPerCategory[GetCurrentCategory()] > 0)
                    {
                        mImageInfoAnimator.Run("info");

                        char lacBuffer[64];   // DWARF cpp:621
                        CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "%d", maiPhotoCountPerCategory[GetCurrentCategory()]);
                        mTotalImageText.SetLocalisedText(lacBuffer, LanguageManager::E_FORMAT_INTEGER);
                    }
                    else
                    {
                        mImageInfoAnimator.Run("invisible");
                    }

                    SetupButtons();
                    TriggerSound(leButtonId);
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_DOWN:
                if (miRequestsLeftPending <= 0 && mCategorySelectableGroup.HighlightNext(false) == true)
                {
                    mCarouselAnimator.Run("transin");
                    miCurrentlySelectedCarouselItem = 0;
                    mCarouselOverviewSelectableGroup.HighlightIndex(0);
                    RefreshCarousel(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES);

                    GuiImageGalleryRequestCollectedDataEvent lRequestEvent;   // DWARF cpp:659
                    lRequestEvent.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
                    mpStateInterface->OutputGuiEvent(lRequestEvent);

                    if (maiPhotoCountPerCategory[GetCurrentCategory()] > 0)
                    {
                        mImageInfoAnimator.Run("info");

                        char lacBuffer[64];   // DWARF cpp:667
                        CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "%d", maiPhotoCountPerCategory[GetCurrentCategory()]);
                        mTotalImageText.SetLocalisedText(lacBuffer, LanguageManager::E_FORMAT_INTEGER);
                    }
                    else
                    {
                        mImageInfoAnimator.Run("invisible");
                    }

                    SetupButtons();
                    TriggerSound(leButtonId);
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_LEFT:
                if (miRequestsLeftPending <= 0 && miCurrentlySelectedCarouselItem > 0)
                {
                    --miCurrentlySelectedCarouselItem;
                    mCarouselOverviewSelectableGroup.HighlightIndex(miCurrentlySelectedCarouselItem);
                    RefreshCarousel(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT);
                    TriggerSound(leButtonId);
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_RIGHT:
                if (miRequestsLeftPending <= 0 &&
                    miCurrentlySelectedCarouselItem < maiPhotoCountPerCategory[GetCurrentCategory()] - 1)
                {
                    ++miCurrentlySelectedCarouselItem;
                    mCarouselOverviewSelectableGroup.HighlightIndex(miCurrentlySelectedCarouselItem);
                    RefreshCarousel(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT);
                    TriggerSound(leButtonId);
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_SELECT:
                if (miRequestsLeftPending <= 0)
                {
                    GuiImageGalleryRequestEvent lImageRequest; // DWARF cpp:750
                    lImageRequest.meImageGalleryRequest   = GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_LOCK;
                    lImageRequest.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
                    lImageRequest.miImageIndex            = miCurrentlySelectedCarouselItem;
                    lImageRequest.miSlotIndex             = 1;
                    mpStateInterface->OutputGuiEvent(lImageRequest);
                    ++miRequestsLeftPending;
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_OPTION0:
                if (miRequestsLeftPending <= 0 && mbIsCurrentLocked != true)
                {
                    GuiImageGalleryRequestEvent lImageRequest; // DWARF cpp:763
                    lImageRequest.meImageGalleryRequest   = GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_ASK_DELETE;
                    lImageRequest.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
                    lImageRequest.miImageIndex            = miCurrentlySelectedCarouselItem;
                    lImageRequest.miSlotIndex             = 1;
                    mpStateInterface->OutputGuiEvent(lImageRequest);
                    ++miRequestsLeftPending;
                }
                break;

            case E_GAMEINPUTACTIONS_GUI_OPTION1:
                if (miRequestsLeftPending <= 0)
                {
                    GuiImageGalleryRequestEvent lImageRequest;
                    lImageRequest.meImageGalleryRequest   = GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SHOW_GAMERCARD;
                    lImageRequest.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
                    lImageRequest.miImageIndex            = miCurrentlySelectedCarouselItem;
                    lImageRequest.miSlotIndex             = 1;
                    mpStateInterface->OutputGuiEvent(lImageRequest);
                }
                break;

            default:
                break;
        }
    }

    // A component finished loading: a category tab, the carousel animator (which starts the
    // carousel off) or one of the carousel items.
    void ImageGalleryState::HandleLoadNotification(const char* lpacComponentName)
    {
        for (s32 liCategory = 0; liCategory < E_GUI_IMAGE_CATEGORIES_COUNT; ++liCategory)
        {
            if (std::strstr(lpacComponentName, maCategorySelectable[liCategory].GetName()) != 0)
            {
                maCategorySelectable[liCategory].HandleLoadNotifications(lpacComponentName);
                return;
            }
        }

        if (std::strcmp(lpacComponentName, mCarouselAnimator.GetName()) == 0)
        {
            mCarouselAnimator.AddOutputAptViewState("apt_Transition", "transin", false);
            RefreshCarousel(GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES);
            return;
        }

        for (s32 liItem = 0; liItem < 3; ++liItem)
        {
            if (std::strstr(lpacComponentName, maCarouselItems[liItem].GetName()) != 0)
            {
                maCarouselItems[liItem].HandleLoadNotifications(lpacComponentName);
                return;
            }
        }
    }

    // The delete question closed: OK asks the game to delete the middle image, anything
    // else just releases the request lock. The export overlay closed: release the lock and
    // clear the cache's export-in-progress flag.
    void ImageGalleryState::HandleOverlayComplete(const CgsModule::Event* lpOverlayCompleteEvent)
    {
        CGS_ASSERT_AT(lpOverlayCompleteEvent != 0, "lpOverlayCompleteEvent", CGS_ARTIST_FILE, 996);

        const GuiOverlayCompleteEvent* lpPayload =
            reinterpret_cast<const GuiOverlayCompleteEvent*>(lpOverlayCompleteEvent);

        if (lpPayload->mOverlayId == CgsIDCompress("LineUpDelete"))
        {
            if (lpPayload->meLeaveMethod == GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK)
            {
                // DWARF :1004; the stores follow ARTIST 0x8249612C..0x82496160: request, type, index, slot.
                GuiImageGalleryRequestEvent lImageRequest;
                lImageRequest.meImageGalleryRequest   = GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_DELETE;
                lImageRequest.meImageGalleryImageType = GetCurrentGsmIOCategory();
                lImageRequest.miImageIndex            = miCurrentlySelectedCarouselItem;
                lImageRequest.miSlotIndex             = 1;
                mpStateInterface->OutputGuiEvent(lImageRequest);
            }
            else
            {
                miRequestsLeftPending = 0;
            }
        }
        else if (lpPayload->mOverlayId == CgsIDCompress("LineUpExport"))
        {
            miRequestsLeftPending = 0;
            CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1023);
            mpGuiCache->SetImageExportInProgress(false);
        }
    }

    // One carousel slot's image info arrived. A populated slot shows its gamertag and lock;
    // for the middle slot it also fills the who / where / when text, the lock state behind
    // the buttons and the selected player. An empty slot is blanked; when the middle image
    // was just deleted the carousel steps back (or hides the middle image when it was the
    // last one).
    void ImageGalleryState::HandleImageInfoEvent(const CgsModule::Event* lpEvent)
    {
        // DWARF cpp:1300 / :1312 / :1340 / :1381: lpInfoEvent, two lStrStream, lInputEvent, lacTempText. ARTIST keeps no
        // slot or item local: it re-reads the record's slot word at every use (0x824A313C, 0x824A3178, 0x824A31A0 ...).
        const ImageInfoPayload* lpInfoEvent = reinterpret_cast<const ImageInfoPayload*>(lpEvent);

        // ARTIST 0x824A30C4: streams "Too many responses received... Pending : " << pending << "\n" (line 0x514 == 1300).
        CGS_ASSERT_STREAM_AT(miRequestsLeftPending >= 0, "Too many responses received... Pending : " << miRequestsLeftPending << "\n", CGS_ARTIST_FILE, 1300);

        if (lpInfoEvent->miSlotIndex < 3 && lpInfoEvent->miSlotIndex >= 0)   // ARTIST 0x824A3140 (< 3) then 0x824A3148 (>= 0)
        {
            if (lpInfoEvent->mPlayerName.GetPlayerName()[0] == 0)
            {
                maCarouselItems[lpInfoEvent->miSlotIndex].SetGamertag(KPC_EMPTY);
                maCarouselItems[lpInfoEvent->miSlotIndex].SetLocked(false);
                maCarouselItems[lpInfoEvent->miSlotIndex].HideLoading();

                if (lpInfoEvent->miSlotIndex == 1 && lpInfoEvent->mbHasDeleted)
                {
                    if (maiPhotoCountPerCategory[GetCurrentCategory()] == 1)
                    {
                        HideMiddleImage();
                    }
                    else if (miCurrentlySelectedCarouselItem == maiPhotoCountPerCategory[GetCurrentCategory()] - 1)
                    {
                        // The last image went: step the carousel left as if the player had pressed
                        // left (ARTIST stores only the button id, 0x824A322C: the pad id word is left unset).
                        miRequestsLeftPending = 0;
                        CgsGui::GuiEventControllerInputPressed lInputEvent;
                        lInputEvent.miButtonId = E_GAMEINPUTACTIONS_GUI_LEFT;
                        HandleControllerInputPressed(&lInputEvent);
                        HideRightImage();
                    }
                }
            }
            else
            {
                maCarouselItems[lpInfoEvent->miSlotIndex].SetGamertag(lpInfoEvent->mPlayerName.GetPlayerName());
                maCarouselItems[lpInfoEvent->miSlotIndex].SetLocked(lpInfoEvent->mbLocked);

                if (lpInfoEvent->miSlotIndex == 1)
                {
                    if (lpInfoEvent->mbHasDeleted &&
                        miCurrentlySelectedCarouselItem == maiPhotoCountPerCategory[GetCurrentCategory()] - 2)
                    {
                        HideRightImage();
                    }

                    mbIsCurrentLocked = lpInfoEvent->mbLocked;
                    SetupButtons();

                    mWhoText.SetLocalisedText(lpInfoEvent->mPlayerName.GetPlayerName(), LanguageManager::E_FORMAT_TEXT);
                    mWhereText.SetLocalisedText(KAPC_DISTRICT_TEXT_IDS[lpInfoEvent->mWorldRegion.GetDistrict()],
                                                LanguageManager::E_FORMAT_ID_LOOKUP);

                    // ARTIST evaluates the date words right to left (GetYear 0x824A3310, GetMonth, GetDay) before it
                    // fetches the language manager (0x824A3338).
                    char lacTempText[64];
                    mpStateInterface->GetLanguageManager()->FormatDateString(
                        reinterpret_cast<CgsUnicode::CgsUtf8*>(lacTempText), lpInfoEvent->mCaptureDate.GetDay(),
                        lpInfoEvent->mCaptureDate.GetMonth(), lpInfoEvent->mCaptureDate.GetYear(),
                        sizeof(lacTempText));
                    lacTempText[sizeof(lacTempText) - 1] = 0;
                    mWhenText.SetLocalisedText(lacTempText, LanguageManager::E_FORMAT_TEXT);

                    mSelectedPlayerName  = lpInfoEvent->mPlayerName;
                    mbSelectedImageValid = true;
                }
            }
        }
        else
        {
            // ARTIST 0x824A3388: streams "Invalid slot index passed through from online : " << slot << "\n" (line 0x520 == 1312).
            CGS_FAIL_STREAM_AT("Invalid slot index passed through from online : " << lpInfoEvent->miSlotIndex << "\n", CGS_ARTIST_FILE, 1312);
        }
    }

    // A category's photo count arrived.
    void ImageGalleryState::HandleCollectedCountEvent(const GuiImageGalleryCollectedCountEvent* lpCountEvent)
    {
        const EGuiImageCategories leCategory = GetGuiCategoryFromGsmIOEnum(lpCountEvent->meImageGalleryImageType);
        SetupCountForCategory(leCategory, lpCountEvent->miCollectedCount);
    }

    // Mirror the gallery's occupancy bits onto the overview strip (dirtying every slot whose
    // used flag changes), dirty the strip, then count the images for that category.
    // DWARF cpp:1458..:1461: the parameter is the typed record, the locals are liIndex and liImageCount.
    void ImageGalleryState::HandleCollectedDataEvent(const GuiImageGalleryCollectedDataEvent* lpDataEvent)
    {
        s32 liIndex;
        s32 liImageCount = 0;
        for (liIndex = 0; liIndex < KI_MAX_IMAGES; ++liIndex)
        {
            // The console's inlined range check streams "Index " << i << " is out of range
            // (max bits: " << 20; the loop bound keeps it unreachable.
            if (lpDataEvent->mActiveBitArray.IsBitSet(static_cast<u32>(liIndex)) == true)
            {
                maCarouselOverviewSelectable[liIndex].SetUsed(true);
                ++liImageCount;
            }
            else
            {
                maCarouselOverviewSelectable[liIndex].SetUsed(false);
            }
        }
        mCarouselOverviewSelectableGroup.SetDirty();

        SetupCountForCategory(GetGuiCategoryFromGsmIOEnum(lpDataEvent->meImageGalleryImageType), liImageCount);
    }

    // The currently highlighted image category (0..3): the category group's highlight
    // cursor, range-checked.
    EGuiImageCategories ImageGalleryState::GetCurrentCategory()
    {
        // DWARF lists no local for this member (_compile/BrnGuiOnlineScreenUnity.cpp:735): ARTIST 0x82482D40 re-reads the
        // highlight byte at each of the two asserts and the return (lbz 0xced(r31) three times).
        CGS_ASSERT_AT(mCategorySelectableGroup.GetHighlightedIndex() >= E_GUI_IMAGE_CATEGORIES_FIRST,
                   "mCategorySelectableGroup.GetHighlightedIndex() >= E_GUI_IMAGE_CATEGORIES_FIRST", CGS_ARTIST_FILE_BRNIMAGEGALLERY_H, 326);
        CGS_ASSERT_AT(mCategorySelectableGroup.GetHighlightedIndex() < E_GUI_IMAGE_CATEGORIES_COUNT,
                   "mCategorySelectableGroup.GetHighlightedIndex() < E_GUI_IMAGE_CATEGORIES_COUNT", CGS_ARTIST_FILE_BRNIMAGEGALLERY_H, 327);
        return static_cast<EGuiImageCategories>(mCategorySelectableGroup.GetHighlightedIndex());
    }

    // DWARF BrnImageGallery.h:280: the current category as the GameState-side gallery type.
    GameStateModuleIO::EImageGalleryType ImageGalleryState::GetCurrentGsmIOCategory()
    {
        return GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
    }

    // Redraw the carousel around the current image: the left / right arrows and images
    // (animated when the move came from that side), the middle image, the image number;
    // then request the images (all three slots for a fresh set, else the middle one) and
    // blank the gamertags and the who / where / when text until the answers arrive.
    void ImageGalleryState::RefreshCarousel(GameStateModuleIO::EImageGalleryRequest leRequest)
    {
        const EGuiImageCategories leCategory = GetCurrentCategory();

        if (miCurrentlySelectedCarouselItem > 0)
        {
            if (leRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_LEFT)
            {
                mCarouselLeftArrowAnimator.Run("animate");
            }
            else
            {
                mCarouselLeftArrowAnimator.Run("visible");
            }
            maCarouselItems[0].SetImageType(leCategory, false);
        }
        else
        {
            mCarouselLeftArrowAnimator.Run("invisible");
            maCarouselItems[0].InvalidateImageType();
        }

        maCarouselItems[1].SetImageType(leCategory, maiPhotoCountPerCategory[leCategory] <= 0);

        if (miCurrentlySelectedCarouselItem < maiPhotoCountPerCategory[leCategory] - 1)
        {
            if (leRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_SCROLL_RIGHT)
            {
                mCarouselRightArrowAnimator.Run("animate");
            }
            else
            {
                mCarouselRightArrowAnimator.Run("visible");
            }
            maCarouselItems[2].SetImageType(leCategory, false);
        }
        else
        {
            mCarouselRightArrowAnimator.Run("invisible");
            maCarouselItems[2].InvalidateImageType();
        }

        char lacBuffer[64];   // DWARF cpp:1116
        CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "%d", miCurrentlySelectedCarouselItem + 1);
        lacBuffer[sizeof(lacBuffer) - 1] = 0;
        mCurrentImageText.SetLocalisedText(lacBuffer, LanguageManager::E_FORMAT_INTEGER);

        // DWARF cpp:1121 lImageRequest: one record, its request and type set once (0x8249635C / 0x82496370), the
        // index and slot rewritten per post (0x82496394 / 0x824963AC / 0x824963E0).
        GuiImageGalleryRequestEvent lImageRequest;
        lImageRequest.meImageGalleryRequest   = leRequest;
        lImageRequest.meImageGalleryImageType = GetGsmIOCategoryFromGuiEnum(GetCurrentCategory());
        if (leRequest == GameStateModuleIO::E_IMAGE_GALLERY_REQUEST_NEW_IMAGES)
        {
            lImageRequest.miImageIndex = miCurrentlySelectedCarouselItem - 1;
            lImageRequest.miSlotIndex  = 0;
            mpStateInterface->OutputGuiEvent(lImageRequest);
            lImageRequest.miImageIndex = miCurrentlySelectedCarouselItem;
            lImageRequest.miSlotIndex  = 1;
            mpStateInterface->OutputGuiEvent(lImageRequest);
            lImageRequest.miSlotIndex  = 2;
            lImageRequest.miImageIndex = (miCurrentlySelectedCarouselItem < KI_MAX_IMAGES - 1)
                                             ? miCurrentlySelectedCarouselItem + 1
                                             : -1;
            mpStateInterface->OutputGuiEvent(lImageRequest);
        }
        else
        {
            lImageRequest.miSlotIndex  = 1;
            lImageRequest.miImageIndex = miCurrentlySelectedCarouselItem;
            mpStateInterface->OutputGuiEvent(lImageRequest);
        }

        maCarouselItems[0].SetGamertag(KPC_EMPTY);
        maCarouselItems[1].SetGamertag(KPC_EMPTY);
        maCarouselItems[2].SetGamertag(KPC_EMPTY);

        mWhoText.ClearText();
        mWhereText.ClearText();
        mWhenText.ClearText();

        mbSelectedImageValid = false;
    }

    // Map an image-gallery GUI category (takedown/mugshot/rulebreaker/finish) onto its
    // GameStateModuleIO EImageGalleryType. The console's default text is streamed
    // ("Invalid image category in Image Gallery : " << category); collapsed to the static
    // message.
    GameStateModuleIO::EImageGalleryType
    ImageGalleryState::GetGsmIOCategoryFromGuiEnum(EGuiImageCategories leImageCategory)
    {
        GameStateModuleIO::EImageGalleryType leGsmIOType;

        switch (leImageCategory)
        {
            case E_GUI_IMAGE_CATEGORIES_TAKEDOWNS:
                leGsmIOType = GameStateModuleIO::E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT;
                break;

            case E_CUI_IMAGE_CATEGORIES_MUGSHOTS:
                leGsmIOType = GameStateModuleIO::E_IMAGE_GALLERY_TYPE_MUGSHOT;
                break;

            case E_GUI_IMAGE_CATEGORIES_PHOTO_FINISH:
                leGsmIOType = GameStateModuleIO::E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT;
                break;

            case E_GUI_IMAGE_CATEGORIES_RULEBREAKER:
                leGsmIOType = GameStateModuleIO::E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT;
                break;

            default:
                CGS_FAIL_STREAM_AT("Invalid image category in Image Gallery : " << leImageCategory << "\n", CGS_ARTIST_FILE, 1217);
                leGsmIOType = GameStateModuleIO::E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT;
                break;
        }

        return leGsmIOType;
    }

    // The reverse map (inlined at both of its console call sites, UpdateRunning's
    // collected-count arm and HandleCollectedDataEvent): road-rule, victory and mugshot
    // galleries map to their tabs, everything else to the takedown tab.
    EGuiImageCategories
    ImageGalleryState::GetGuiCategoryFromGsmIOEnum(GameStateModuleIO::EImageGalleryType leImageGalleryType)
    {
        switch (leImageGalleryType)
        {
            case GameStateModuleIO::E_IMAGE_GALLERY_TYPE_MUGSHOT:           return E_CUI_IMAGE_CATEGORIES_MUGSHOTS;
            case GameStateModuleIO::E_IMAGE_GALLERY_TYPE_VICTORY_MUGSHOT:   return E_GUI_IMAGE_CATEGORIES_PHOTO_FINISH;
            case GameStateModuleIO::E_IMAGE_GALLERY_TYPE_ROAD_RULE_MUGSHOT: return E_GUI_IMAGE_CATEGORIES_RULEBREAKER;
            case GameStateModuleIO::E_IMAGE_GALLERY_TYPE_PAYBACK_MUGSHOT:   return E_GUI_IMAGE_CATEGORIES_TAKEDOWNS;
            case GameStateModuleIO::E_IMAGE_GALLERY_TYPE_FREEBURN_MUGSHOT:  return E_GUI_IMAGE_CATEGORIES_TAKEDOWNS;
            default:                                                        return E_GUI_IMAGE_CATEGORIES_TAKEDOWNS;
        }
    }

    // Store a category's image count and print it on its tab; for the current tab also
    // show / hide the image info panel, print the total and refresh the buttons.
    void ImageGalleryState::SetupCountForCategory(EGuiImageCategories leCategory, s32 liCount)
    {
        maiPhotoCountPerCategory[leCategory] = liCount;
        maCategorySelectable[leCategory].SetCollected(liCount);

        if (GetCurrentCategory() != leCategory)
        {
            return;
        }

        if (maiPhotoCountPerCategory[leCategory] > 0) mImageInfoAnimator.AddOutputAptViewState("apt_Transition", "info", false);
        else mImageInfoAnimator.AddOutputAptViewState("apt_Transition", "invisible", false);
        // (two calls, cross-jumped: ARTIST 0x8248B758 sets r6/r3 above the count test)
        SetIntegerText(mTotalImageText, maiPhotoCountPerCategory[GetCurrentCategory()]);
        SetupButtons();
    }

    // The help-bar buttons: none without images, else the lock or unlock set.
    void ImageGalleryState::SetupButtons()
    {
        // ARTIST tests the empty category first (cmpwi 0; bgt @0x824848D8) and the unlocked
        // state first (cmplwi 0; bne -> "imageX360Unlock").
        const char* lpacState;
        if (maiPhotoCountPerCategory[GetCurrentCategory()] <= 0)
        {
            lpacState = "noImage";
        }
        else
        {
            lpacState = !mbIsCurrentLocked ? "imageX360Lock" : "imageX360Unlock";
        }
        mButtonAnimator.AddOutputAptViewState("apt_Transition", lpacState, false);
    }

    // The menu cue for a navigation action: the toggle cue for the vertical moves, the
    // item-toggle cue for the horizontal ones.
    void ImageGalleryState::TriggerSound(EGameInputActions leAction)
    {
        const char* lpcLabel = 0;
        switch (leAction)
        {
            case E_GAMEINPUTACTIONS_GUI_DPAD_UP:
            case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:
            case E_GAMEINPUTACTIONS_GUI_UP:
            case E_GAMEINPUTACTIONS_GUI_DOWN:
                lpcLabel = "MenuToggleDefault";
                break;

            case E_GAMEINPUTACTIONS_GUI_DPAD_LEFT:
            case E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT:
            case E_GAMEINPUTACTIONS_GUI_LEFT:
            case E_GAMEINPUTACTIONS_GUI_RIGHT:
                lpcLabel = "MenuItemToggleDefault";
                break;

            default:
                CGS_FAIL_AT("lpcLabel", CGS_ARTIST_FILE, 1525 /* ARTIST 0x824964D0 */);
                break;
        }

        // The wire record is { 100, 457, 12 } + the 100-byte payload.
        GuiAudioTriggerEvent lAudio;
        lAudio.Construct(KI_AUDIO_ACTION_MENU_CUE, KPC_EMPTY, lpcLabel, KPC_EMPTY);
        PostWrapped(mpStateInterface, lAudio);
    }

    // Drop the middle carousel item to the current category's invisible frame.
    void ImageGalleryState::HideMiddleImage()
    {
        maCarouselItems[1].SetImageType(GetCurrentCategory(), true);
    }

    // Hide the right carousel item and its arrow.
    void ImageGalleryState::HideRightImage()
    {
        maCarouselItems[2].AddOutputAptViewState("apt_state", "invisible", false);
        mCarouselRightArrowAnimator.AddOutputAptViewState("apt_Transition", "invisible", false);
    }

    // Counts and widths that do not depend on the host pointer size. The console offsets in
    // the header do not survive the 64-bit host, so nothing here pins a byte offset.
    void ImageGalleryState::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->maCategorySelectable) / sizeof(ImageGallerySelectable)
                          == E_GUI_IMAGE_CATEGORIES_COUNT),
                      "one category tab per image category");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->maiPhotoCountPerCategory) / sizeof(s32)
                          == E_GUI_IMAGE_CATEGORIES_COUNT),
                      "one image count per image category");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->maCarouselOverviewSelectable)
                              / sizeof(ImageGalleryCarouselSelectable) == 20),
                      "the console's overview strip holds 20 slots");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->maCarouselItems) / sizeof(ImageGalleryCarouselItem) == 3),
                      "left / middle / right carousel items");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->mauExpectedComponentIds) / sizeof(u32)
                          == KU_MAX_INIT_COMPONENTS_NUM),
                      "seven expected-component slots");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->miSnapShotDelayCounter) == 1),
                      "the snapshot delay is a signed byte (lbz/extsb)");
        CGS_STATIC_ASSERT((sizeof(((ImageGalleryState*)0)->mSelectedPlayerName) == 16),
                      "the selected player name is the 16-byte copy UpdateRunning exports");
        CGS_STATIC_ASSERT((sizeof(CollectedDataPayload) == 16), "collected-data payload: type + one bit field");
    }
}   // namespace BrnGui

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNIMAGEGALLERY_H
