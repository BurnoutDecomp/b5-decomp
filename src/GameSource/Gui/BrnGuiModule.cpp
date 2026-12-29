#include "GameSource/Gui/BrnGuiPerfmons.h"
#include "GameSource/Gui/BrnGuiModule.h"
// ARTIST 0x82CD0FC0..0x82CD1038: the GUI unity runs the whole game module's shared constants.
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // original movie acquire request
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h" // collision-world event 493
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h" // collision-world swap requests/replies
#include "GameSource/GameState/BrnGameActions.h" // BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool (DWARF BrnGameActions.h:4004)
#include "GameSource/Resource/BrnResourceAllocator.h" // console-memory markers
#include "SDKs/EA/GameTalk/GameTalk.h"
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"   // [H3b] MapTransform (the sat-nav view-rect install)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/BrnGuiModule.cpp"
#include <cstdio>                                                         // std::snprintf (log formatting)
#include <cstring>  // std::strcmp (ARTIST GUI-audio action-name table)
#define CGS_ARTIST_FILE_CGSMODULEUTILS "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleUtils.h"
#include "GameShared/GameClasses/Core/CgsID.h"                            // CgsIDCompress
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h" // CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeRegistry.h"// CgsResource::ResolveResourceType
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeIds.h"    // E_RESOURCETYPE_LUACODE / E_MEMTYPE_*
#include "GameShared/GameClasses/Fsm/Resources/CgsLuaCodeResource.h"      // CgsResource::LuaCodeResource
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> (channel command records)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::GuiEventPlayAptMovie (channel-41 payload)
#include "GameShared/GameClasses/Gui/Model/CgsEventInterpreterModule.h"   // priority removal/blocking event ids
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::GuiEventLoadNotification / GuiEventLoadRequest
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                          // BrnGui::GuiAudioTriggerEvent
#include "GameSource/GameState/Progression/BrnProfile.h"                   // BrnProgression::Profile::Construct (the PC progression block seed)
#include "GameSource/Gui/Flow/Shared/Components/BrnTable.h"                // Table / TableDataSet / TableRow / TableRowDataSet / TableCell (the console's size prints)
#include "GameSource/Gui/Events/BrnGuiEventOnlinePostEvent.h"            // GuiEventOnlinePostEvent (size print)
#include "GameSource/Gui/BrnGuiAlwaysAvailableComponentsManager.h"        // AlwaysAvailableComponentsManager + free accessor (bodied below)
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers (flow interface wiring)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"       // CgsGui::AptAuxPointer (the AptAux singleton)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // CgsGui::AptCommunicator (the per-frame trigger publish)
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"              // CgsSound::Playback::Name::MakeHash (event-155 keys)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"                // FLApt live-instance allocator
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/rwcore_general_alloc.h"                                   // actual public allocator derivation
#include "GameSource/Resource/BrnGameDataModuleIO.h"                      // BrnResource::GameDataIO::Input/OutputBuffer (the colour-calibration screen's IO)
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"        // AllocatorList::GetRWLinearResourceAllocator (mGuiConfig.mpTextureAllocator)
#include "GameSource/Network/Managers/BrnNetworkLiveRevengeManager.h"      // BrnNetwork::LiveRevengeProfile (the PC live-revenge block)

extern "C" void* XNotifyCreateListener(unsigned long long luAreas);
extern "C" int XNotifyGetNext(void* lhListener, unsigned long luFilter,
    unsigned long* lpuId, unsigned long* lpuParam);

struct RGBA
{
    u32 mPacked;
};

extern bool gbLogGuiAudioTriggers; // X360 byte_82FB5098; defined by CgsAptCommunicator.cpp.

namespace
{
    char gacGuiToolHookName[32] = {};
    bool gbGuiToolStartHookRequested = false;
    bool gbGuiToolStopHookRequested = false;
    bool gbGuiForceSystemUIOpen = false;
    bool gbGuiForceSystemUIClosed = false;

}

#include "GameShared/GameClasses/Module/CgsModuleUtils.h"
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "rw/rwcore_general_alloc.h"
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"

namespace BrnGui
{

    const RGBA KA_ALTERNATE_TEXT_COLOURS[8] =
    {
        { 0xFF000000u },
        { 0xFF00CCFFu },
        { 0xFFFFFFFFu },
        { 0xFF2864B7u },
        { 0xFFA68C4Au },
        { 0xFF0F0F9Cu },
        { 0xFF6B8A57u },
        { 0xFF33B6E6u },
    };

    void GuiModule::Construct(const BrnResource::HudMessageController* lpHudMessageController,
                              const BrnResource::PopupController* lpPopupController,
                              f32 lfAspectRatio, bool lbHighDef)
    {
        GuiPerfmons::Initialise();

        // ARTIST 0x82518054..0x82518490: thirteen gated "Size of" prints (strings 0x82077658.. , the
        // size constants are the console's: 1629392 / 169376 / 111064 / 66180 / 66184 / 66368 / 568 /
        // 12992 / 68 / 776 / 1104 / 12 / 64). The filter flag is reloaded before each gate.
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui Module Size: " << sizeof(GuiModule) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui Brn View Size: " << sizeof(ViewModule) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui Model Size: " << sizeof(CgsGui::ModelModule) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui HUD Flow: " << sizeof(BrnHudFlow) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui Overlay Flow: " << sizeof(BrnOverlayFlow) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Gui Screen Flow: " << sizeof(BrnScreenFlow) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Online post event: " << sizeof(GuiEventOnlinePostEvent) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table: " << sizeof(Table) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table data set: " << sizeof(TableDataSet) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table row: " << sizeof(TableRow) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table row data set: " << sizeof(TableRowDataSet) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table cell: " << sizeof(TableCell) << "\n";
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Table cell data set: " << sizeof(TableRowDataSet::CellData) << "\n";

        mpOutputBuffer = 0;

        mViewModule.Construct(this, NULL, 7, lfAspectRatio,
                              KA_ALTERNATE_TEXT_COLOURS, 8);
        CgsGui::GuiModule::Construct(&mViewModule, lbHighDef);

        mScreenFlow.Construct(&mGuiCache);
        mHudFlow.Construct(&mGuiCache);
        mOverlayFlow.Construct(&mGuiCache);
        mAlwaysAvailableComponentsManager.Construct();
        mGuiModel.AddGuiEventObserver(&mHudFlow, 0);
        mGuiModel.AddGuiEventObserver(&mScreenFlow, 0);
        mGuiModel.AddGuiEventObserver(&mOverlayFlow, 0);
        mGuiModel.AddGuiEventObserver(&mAlwaysAvailableComponentsManager, 0);
        mFsmController.Construct();
        mFsmController.AddFlow(E_GUIFLOW_HUD, &mHudFlow);
        mFsmController.AddFlow(E_GUIFLOW_SCREEN, &mScreenFlow);
        mFsmController.AddFlow(E_GUIFLOW_OVERLAY, &mOverlayFlow);

        mHudMessageDirector.Construct(&mGuiModel, &mGuiCache);
        mHudMessageAnalyzer.Construct(&mHudMessageDirector);
        mOverlayDirector.Construct(&mGuiModel);

        mSystemUserProfile.Construct();
        mProfileHost.GetProfileManager().Construct(mGuiCache, mSystemUserProfile,
                                  mViewModule.GetLanguageManager());
        mGuiKeyboard.Construct();
        mKeyboardHost.Construct();

        mDebugComponent.Construct(this);
        mHudMessageDebugComponent.Construct(&mHudMessageDirector);
        mSatNavDebugComponent.Construct(this);
        mGuiCacheDebugComponent.Construct(this);

        mePrepareStage = E_PREPARE_START;
        muPrepare2State = 0;
        meReleaseStage = E_RELEASE_DONE;

        mGuiTracker.Construct();
        mWorldDataController.Construct();

        CGS_ASSERT_AT(lpHudMessageController, "lpHudMessageController", CGS_ARTIST_FILE, 229);   // BrnGuiModule.cpp:229
        CGS_ASSERT_AT(lpPopupController, "lpPopupController", CGS_ARTIST_FILE, 230);

        mGuiCache.Construct(&mGuiTracker, &mSystemUserProfile);
        mIconManager.Construct(&mGuiCache);
        mGuiCache.SetWorldDataController(&mWorldDataController);
        mGuiCache.SetHudMessageController(lpHudMessageController);
        mGuiCache.SetHudMessageDirector(&mHudMessageDirector);
        mGuiCache.SetPopupController(lpPopupController);
        mGuiCache.SetMapIconManager(&mIconManager);
        mGuiCache.SetIsHighDefinition(lbHighDef);

        MapTransform::SetIsHighDef(lbHighDef);
        mGuiCache.SetAspectRatio(lfAspectRatio);
        SetMaskAspectCorrectionMatrix();

        mBurnoutSkillsManager.Construct(&mGuiCache);
        mGuiCache.SetSkillsManager(&mBurnoutSkillsManager);
        mFreeburnChallengeManager.Construct(&mGuiCache);
        mGuiCache.SetChallengeManager(&mFreeburnChallengeManager);

        mGuiEffectsArbitrator.Construct();
        mMovieManager.Construct();
        mColourCalibrationScreen.Construct();

        mbPerformingInvite = false;
        mbInviteRequiresLogin = false;
        mbStartLobbyDueToPlayerJoin = false;
        mbCollisionWorldInvalidateForNetworking = false;
        mbCollisionWorldValidateForNetworking = false;
        mbCollisionWorldInvalid = false;
        mbBootMovieMode = true;
        mfAspectRatio = lfAspectRatio;
        mfLastProfileAutosaveTime = 0.0f;
        mbProfileAutosavePending  = false;
        meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
        meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_IDLE;

        mEventReceiverQueue.Construct();
        mCollisonPoolValidationReceiverQueue.Construct();
        mGDMReceiverQueue.Construct();

        {
            GuiEventCache lCacheMessage;
            lCacheMessage.mpCachePointer = &mGuiCache;
            mGuiTracker.RecEvent(&lCacheMessage, 64, static_cast<s32>(sizeof(lCacheMessage)));
        }

        gbGuiToolStartHookRequested = false; // ARTIST82518C38..82518C44
        mhSysListenerHandle = 0; // ARTIST82518C48, before serialiser Construct
        mGuiModuleSerialiser.Construct(); // ARTIST82518C4C, before manager Construct

        mGuiAccessPointers.Construct();
        mGuiAccessPointers.mpAptAux = mViewModule.GetAptAux();  // ARTIST 0x82518C9C
        mGuiAccessPointers.mpLanguageManager = mViewModule.GetLanguageManager();
        mGuiAccessPointers.SetFlaptManager(mViewModule.GetFlaptManager());
        mGuiAccessPointers.SetGuiCache(&mGuiCache);
        mGuiAccessPointers.SetGDMReceiverQueue(&mGDMReceiverQueue);
        mGuiAccessPointers.SetSerialiser(&mGuiModuleSerialiser);

        mViewModule.GetFlaptManager()->SetSoundTriggerHandler(
            &GuiModule::FlaptSoundTriggerCallback, this);
        mCustomRendererManager.Construct();
        mCustomRendererManager.SetFlaptRenderer(&mViewModule.GetFlaptManager()->mRenderer);
    }

    // DWARF BrnGuiModule.cpp:62..:91, read out of the image (0x82F276C0 .. 0x82F27700, see the header).
    CgsGui::sResourceTuple GuiModule::maBasicResourcesToLoad[2] =
    {
        { 125u, static_cast<CgsGui::ResourceRequestTypes>(7) },
        { 196u, static_cast<CgsGui::ResourceRequestTypes>(10) },
    };
    u32 GuiModule::muBasicNumResourcesToLoad = 2;
    CgsGui::sResourceTuple GuiModule::maEuropeanFontResourcesToLoad[3] =
    {
        { 17u, static_cast<CgsGui::ResourceRequestTypes>(16) },
        { 18u, static_cast<CgsGui::ResourceRequestTypes>(16) },
        { 19u, static_cast<CgsGui::ResourceRequestTypes>(16) },
    };
    u32 GuiModule::muEuropeanFontNumResourcesToLoad = 3;
    CgsGui::sResourceTuple GuiModule::maJapaneseFontResourcesToLoad[2] =
    {
        { 20u, static_cast<CgsGui::ResourceRequestTypes>(16) },
        { 21u, static_cast<CgsGui::ResourceRequestTypes>(16) },
    };
    u32 GuiModule::muJapaneseFontNumResourcesToLoad = 2;

    void GuiModule::GameTalkMsgHandler(EA::GameTalk::GameTalkMessage* lpMessage)
    {
        const char* lpcKey = lpMessage->GetKey(0);
        if (_strnicmp(lpcKey, "StartHook", 9) == 0)
        {
            // ARTIST 0x824F1118..0x824F1228: the content pointer is asserted (line 3554) and copied
            // through the inlined CgsCore::StrnCpy.
            const char* lpcContent = lpMessage->GetKeyContent("StartHook");
            CGS_ASSERT_AT(lpcContent != NULL, "lpcContent != NULL", CGS_ARTIST_FILE, 3554);
            CgsCore::StrnCpy(gacGuiToolHookName, lpcContent, 32);
            gbGuiToolStartHookRequested = true;
        }
        else if (_strnicmp(lpcKey, "StopHook", 8) == 0)
        {
            // ARTIST 0x824F1268..0x824F13A0 (assert line 3564).
            const char* lpcContent = lpMessage->GetKeyContent("StopHook");
            CGS_ASSERT_AT(lpcContent != NULL, "lpcContent != NULL", CGS_ARTIST_FILE, 3564);
            CgsCore::StrnCpy(gacGuiToolHookName, lpcContent, 32);
            gbGuiToolStopHookRequested = true;
        }
        else if (_strnicmp(lpcKey, "StopMenuHook", 12) == 0)
        {
            std::strncpy(gacGuiToolHookName, "", 32);
            gbGuiToolStopHookRequested = true;
        }
    }

    bool GuiModule::Prepare(CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput,
                            BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
                            const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput)
    {
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
        {
            EA::GameTalk::GameTalkManager::RegisterMessageHandler(
                EA::GameTalk::GameTalkManager::GetInstance(), GameTalkMsgHandler, "Tool.GUI");
            CgsModule::LockBuffersForIO(lpOutput);   // ARTIST 0x82518E78 (823B6F30)
            GuiReplayRegisterSerialiser lRegistration;
            lRegistration.mpSerialiser = &mGuiModuleSerialiser;
            lpOutput->AddGuiOutEvent(lRegistration);
            CgsModule::UnlockBuffersForIO(lpOutput); // ARTIST 0x82518E94 (823B6F88)
        }
        case E_PREPARE_MEMORY:
            mePrepareStage = E_PREPARE_MEMORY;
            meReleaseStage = E_RELEASE_MEMORY;
            // ARTIST 0x82518EA8..0x82519038 (the allocator-list assert is line 367, the pool ids and allocators are
            // stored in ARTIST's order).
            CGS_ASSERT_STREAM_AT(lpGameDataOutput->GetAllocatorList(),
                "Invalid allocator list passed into BrnGui::GuiModule::Prepare", CGS_ARTIST_FILE, 367);
            mGuiConfig.miAptPersistentBunldePoolId = 8;
            mGuiConfig.miAptStreamedbundlePoolId = 9;
            mGuiConfig.miFontBundlePoolId = 0;
            mGuiConfig.miFSMBunldePoolId = 11;
            mGuiConfig.miLanguageBundlePoolId = 11;
            mGuiConfig.miTexturesBundlePoolId = 12;
            mGuiConfig.miGlobalTexturePoolId = 10;
            mGuiConfig.mpAptAllocator = lpGameDataOutput->GetAllocatorList()->GetHeapAllocator(32);
            mGuiConfig.mpFSMAllocator = lpGameDataOutput->GetAllocatorList()->GetHeapAllocator(38);
            mGuiConfig.mpRendererAllocator =
                lpGameDataOutput->GetAllocatorList()->GetRWGeneralResourceAllocator(31);
            mGuiConfig.mpLanguageAllocator = lpGameDataOutput->GetAllocatorList()->GetHeapAllocator(38);
            mGuiConfig.mpGuiStateAllocator = lpGameDataOutput->GetAllocatorList()->GetLinearAllocator(44);
            mGuiConfig.mpTextureAllocator =
                lpGameDataOutput->GetAllocatorList()->GetRWLinearResourceAllocator(42);
            mGuiConfig.mpFlaptAllocator = lpGameDataOutput->GetAllocatorList()->GetLinearAllocator(66);
            mGuiConfig.mpGuiStateAllocator->SetAlignment(16);
            mGuiConfig.mpFlaptAllocator->SetAlignment(16);
        case E_PREPARE_PARENT:
            mePrepareStage = E_PREPARE_PARENT;
            meReleaseStage = E_RELEASE_PARENT;
            if (!CgsGui::GuiModule::Prepare(mGuiConfig))
                return false;
        case E_PREPARE_HUD:
            mePrepareStage = E_PREPARE_HUD;
            meReleaseStage = E_RELEASE_HUD;
            if (!mHudFlow.Prepare(&mGuiAccessPointers, mGuiConfig.mpRendererAllocator,
                mGuiConfig.mpGuiStateAllocator, mProfileHost.GetProfileManager()))
                return false;
            mHudMessageAnalyzer.SetAccessPointers(&mGuiAccessPointers);
        case E_PREPARE_SCREEN:
            mePrepareStage = E_PREPARE_SCREEN;
            meReleaseStage = E_RELEASE_SCREEN;
            if (!mScreenFlow.Prepare(&mGuiAccessPointers, mGuiConfig.mpRendererAllocator,
                mGuiConfig.mpGuiStateAllocator, mProfileHost.GetProfileManager()))
                return false;
            mScreenFlow.SetStreamingMode(BrnBaseFlow::E_STREAMING_CURRENT);
        case E_PREPARE_OVERLAY:
            mePrepareStage = E_PREPARE_OVERLAY;
            meReleaseStage = E_RELEASE_OVERLAY;
            if (!mOverlayFlow.Prepare(&mGuiAccessPointers, mGuiConfig.mpRendererAllocator,
                mGuiConfig.mpGuiStateAllocator))
                return false;
        case E_PREPARE_FSM_CONTROLLER:
            mePrepareStage = E_PREPARE_FSM_CONTROLLER;
            meReleaseStage = E_RELEASE_FSM_CONTROLLER;
            mFsmController.Prepare(&mGuiModel, mGuiConfig.mpFSMAllocator);
        case E_PREPARE_CUSTOMRENDERER_PREPARE:
        {
            mePrepareStage = E_PREPARE_CUSTOMRENDERER_PREPARE;
            meReleaseStage = E_RELEASE_CUSTOMRENDERER_RELEASE;
            const bool lbPrepared = mCustomRendererManager.Prepare(
                mGuiConfig.mpRendererAllocator, mGuiConfig.mpTextureAllocator);
            mViewModule.SetCustomRendererManager(&mCustomRendererManager, 10, &mGuiModuleSerialiser);
            if (!lbPrepared)
                return false;
        }
        case E_PREPARE_MOVIE_MANAGER:
            mePrepareStage = E_PREPARE_MOVIE_MANAGER;
            meReleaseStage = E_RELEASE_MOVIE_MANAGER;
            if (!mMovieManager.Prepare(lpGameDataInput, lpGameDataOutput, mSku.GetLanguage()))
                return false;
        case E_PREPARE_COLOUR_CALIBRATION_SCREEN:
            mePrepareStage = E_PREPARE_COLOUR_CALIBRATION_SCREEN;
            meReleaseStage = E_RELEASE_COLOUR_CALIBRATION_SCREEN;
        case E_PREPARE_GUI_DEBUG_COMPONENT:
            mePrepareStage = E_PREPARE_GUI_DEBUG_COMPONENT;
            meReleaseStage = E_RELEASE_GUI_DEBUG_COMPONENT;
            mDebugComponent.Register();             // ARTIST 0x82518FC4..0x825191E0
            mHudMessageDebugComponent.Register();
            mSatNavDebugComponent.Register();
            mGuiCacheDebugComponent.Register();
            mEventReceiverQueue.Clear();
            CGS_ASSERT_AT(mSystemUserProfile.Prepare(), "mSystemUserProfile.Prepare()", CGS_ARTIST_FILE, 519);
            CGS_ASSERT_AT(mGuiKeyboard.Prepare(&mSystemUserProfile), "mGuiKeyboard.Prepare(&mSystemUserProfile )", CGS_ARTIST_FILE, 523);
            CGS_ASSERT_AT(mKeyboardHost.Prepare(&mGuiKeyboard), "mKeyboardHost.Prepare(&mGuiKeyboard)", CGS_ARTIST_FILE, 525);
            mbCollisionWorldInvalidateForNetworking = false;
            mbCollisionWorldValidateForNetworking = false;
        case E_PREPARE_PROFILE:
        {
            mePrepareStage = E_PREPARE_PROFILE;
            meReleaseStage = E_RELEASE_PROFILE;
            CgsMemory::LinearMalloc* lpMugshotLinearAlloc =     // DWARF BrnGuiModule.cpp:534
                lpGameDataOutput->GetAllocatorList()->GetLinearAllocator(65);
            if (!mProfileHost.Prepare(mGuiConfig.mpFSMAllocator, lpMugshotLinearAlloc))
                return false;
        }
        case E_PREPARE_SYSTEM_NOTIFICATIONS:
            mePrepareStage = E_PREPARE_SYSTEM_NOTIFICATIONS;
            meReleaseStage = E_RELEASE_SYSTEM_NOTIFICATIONS;
            mhSysListenerHandle = XNotifyCreateListener(1);
            CGS_ASSERT_STREAM_AT(mhSysListenerHandle,
                "Failed to create an X360 system listener", CGS_ARTIST_FILE, 557);
        case E_PREPARE_WF_RESOURCES:
        {
            mePrepareStage = E_PREPARE_WF_RESOURCES;
            const CgsGui::sResourceTuple* lpFontResources;              // DWARF :567
            u32 lNumFontResources;                                      // DWARF :568
            // ARTIST 0x825193C8..0x82519444: the language word (+0xA7F8 of the cache) picks the font table, 16 is
            // Japanese; the basic table follows.
            if (mGuiCache.GetLanguage() == CgsLanguage::E_LANGUAGE_JAPANESE)
            {
                lpFontResources = maJapaneseFontResourcesToLoad;
                lNumFontResources = muJapaneseFontNumResourcesToLoad;
            }
            else
            {
                lpFontResources = maEuropeanFontResourcesToLoad;
                lNumFontResources = muEuropeanFontNumResourcesToLoad;
            }
            if (!mGuiCache.EnsureResourcesAreLoaded(lpFontResources, lNumFontResources))
                return false;
            if (!mGuiCache.EnsureResourcesAreLoaded(maBasicResourcesToLoad, muBasicNumResourcesToLoad))
                return false;
        }
        case E_PREPARE_WORLD_DATA_CONTROLLER:
            mePrepareStage = E_PREPARE_WORLD_DATA_CONTROLLER;
            if (!mWorldDataController.Prepare(lpGameDataInput))
                return false;
        case E_PREPARE_DONE:
            mePrepareStage = E_PREPARE_DONE;
            meReleaseStage = E_RELEASE_START;
            return true;
        default:
            CGS_FAIL_AT("Invalid prepare state", CGS_ARTIST_FILE, 608);
            return false;
        }
    }

    bool GuiModule::Prepare2(BrnResource::GameDataIO::InputBuffer* lpGameDataInput)
    {
        switch (muPrepare2State)
        {
        // ARTIST tells 0 from 1 (0x825194D4..0x825194DC) before both go to 0x82519520: each has its own copy of the same
        // statements, which the compiler joined. A failed step returns by itself (0x82519540), not through the last `return false`.
        case 0:
            muPrepare2State = 1;
            if (!mWorldDataController.Prepare2(lpGameDataInput))
                return false;
            muPrepare2State = 2;
            return true;
        case 1:
            muPrepare2State = 1;
            if (!mWorldDataController.Prepare2(lpGameDataInput))
                return false;
            muPrepare2State = 2;
            return true;
        case 2:
            muPrepare2State = 2;
            return true;

        default:
            CGS_FAIL_AT("Invalid prepare state", CGS_ARTIST_FILE, 658);
        }
        return false;
    }

    bool GuiModule::Release()
    {
        // ARTIST 0x824F917C..0x824F91B0: the listener handle is closed (assert line 681 = 0x2A9) before the stage switch.
        if (mhSysListenerHandle)
        {
            CGS_ASSERT_AT(CloseHandle(mhSysListenerHandle),
                "CloseHandle( mhSysListenerHandle )", CGS_ARTIST_FILE, 681);
            mhSysListenerHandle = 0;
        }
        mbCollisionWorldInvalidateForNetworking = false;
        mbCollisionWorldValidateForNetworking = false;
        switch (meReleaseStage)
        {
        case E_RELEASE_START:
            meReleaseStage = E_RELEASE_START;
        case E_RELEASE_SYSTEM_NOTIFICATIONS:
            meReleaseStage = E_RELEASE_SYSTEM_NOTIFICATIONS;
        case E_RELEASE_PROFILE:
            meReleaseStage = E_RELEASE_PROFILE;
            CGS_ASSERT_AT(mProfileHost.Release(), "mProfileHost.Release()", CGS_ARTIST_FILE, 703);
        case E_RELEASE_GUI_DEBUG_COMPONENT:
            meReleaseStage = E_RELEASE_GUI_DEBUG_COMPONENT;
            mEventReceiverQueue.Clear();
            CGS_ASSERT_AT(mSystemUserProfile.Release(), "mSystemUserProfile.Release()", CGS_ARTIST_FILE, 710);
            mGuiKeyboard.Release();
            CGS_ASSERT_AT(mKeyboardHost.Release(), "mKeyboardHost.Release()", CGS_ARTIST_FILE, 712);
        case E_RELEASE_WORLD_DATA_CONTROLLER:
            meReleaseStage = E_RELEASE_WORLD_DATA_CONTROLLER;
            mWorldDataController.Release();
        case E_RELEASE_COLOUR_CALIBRATION_SCREEN:
            meReleaseStage = E_RELEASE_COLOUR_CALIBRATION_SCREEN;
        case E_RELEASE_MOVIE_MANAGER:
            meReleaseStage = E_RELEASE_MOVIE_MANAGER;
        case E_RELEASE_CUSTOMRENDERER_RELEASE:
            meReleaseStage = E_RELEASE_CUSTOMRENDERER_RELEASE;
            CGS_ASSERT_AT(mCustomRendererManager.Release(), "mCustomRenderManager.Release()", CGS_ARTIST_FILE, 748);
        case E_RELEASE_CUSTOMRENDERER_DESTRUCT:
            meReleaseStage = E_RELEASE_CUSTOMRENDERER_DESTRUCT;
            mCustomRendererManager.Destruct();
        case E_RELEASE_FSM_CONTROLLER:
            meReleaseStage = E_RELEASE_FSM_CONTROLLER;
        case E_RELEASE_OVERLAY:
            meReleaseStage = E_RELEASE_OVERLAY;
            if (!mOverlayFlow.Release())
                return false;
        case E_RELEASE_SCREEN:
            meReleaseStage = E_RELEASE_SCREEN;
            if (!mScreenFlow.Release())
                return false;
        case E_RELEASE_HUD:
            meReleaseStage = E_RELEASE_HUD;
            if (!mHudFlow.Release())
                return false;
        case E_RELEASE_PARENT:
            meReleaseStage = E_RELEASE_PARENT;
            if (!CgsGui::GuiModule::Release())
                return false;
        case E_RELEASE_MEMORY:
            meReleaseStage = E_RELEASE_MEMORY;
        case E_RELEASE_DONE:
            meReleaseStage = E_RELEASE_DONE;
            return true;
        default:
            return false;
        }
    }

    void GuiModule::PreWorldUpdate(CgsModule::IOBufferStack* lpInputBufferStack,
                                   CgsModule::IOBufferStack* lpOutputBufferStack,
                                   CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput,
                                   CgsGui::ModelIO::OutputBuffer* lpModelOutputBuffer)
    {
        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miGuiModulePreWorldUpdate);
        CGS_ASSERT_AT(lpGuiOutput != 0, "lpGuiOutput != NULL", CGS_ARTIST_FILE, 1576);
        CGS_ASSERT_AT(lpModelOutputBuffer != 0, "lpModelOutputBuffer != NULL", CGS_ARTIST_FILE, 1577);
        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_FILE, 1578);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_FILE, 1579);

        lpGuiOutput->LockForWrite();
        UpdateCollisionWorldValidation(lpGuiOutput);
        UpdateCarPoolValidation(lpGuiOutput);
        mProfileHost.GetProfileManager().LoadProfileUpgradeData(lpGuiOutput, &mEventReceiverQueue);
        lpGuiOutput->UnlockForWrite();

        // DWARF BrnGuiModule.cpp:1501 (lPendingVideoDataResourceRequestID) / :1505 (lAquireResourceRequest):
        // the movie manager's pending video-data resource is acquired in line, as ARTIST 0x8251A4D4..0x8251A538 shows.
        const CgsResource::ID lPendingVideoDataResourceRequestID = mMovieManager.PendingVideoDataResourceRequest();
        if (lPendingVideoDataResourceRequestID.GetHash() != 0)
        {
            CgsResource::Events::AcquireResourceRequest lAquireResourceRequest;
            lAquireResourceRequest.Construct(mMovieManager.GetRecieverQueue(),
                                             MovieManager::KI_VIDEO_DATA_RESOURCE_EVENT_ID, 11,
                                             lPendingVideoDataResourceRequestID);
            lpGuiOutput->LockForWrite();
            lpGuiOutput->GetGuiResourceRequestQueue()->AcquireResource(lAquireResourceRequest);
            lpGuiOutput->UnlockForWrite();
        }
        CgsGui::GuiModule::PreWorldUpdate(lpInputBufferStack, lpOutputBufferStack,
                                          lpGuiOutput, lpModelOutputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miGuiModulePreWorldUpdate);
    }

    // (DWARF has no ReadCollisionWorldResponse: the event read is inline in UpdateCollisionWorldValidation.)

    void GuiModule::UpdateCollisionWorldValidation(CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        switch (meCollisionWorldStateValidationState)
        {
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE:
        {
            const bool lbMoviePendingInvalidate = mMovieManager.PendingCollisionWorldInvalidate();
            const bool lbNetworkingPendingInvalidate = PendingCollisionWorldInvalidateForNetworking();
            if (mbBootMovieMode)
            {
                const bool lbProfilePendingInvalidate = mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate();
                if (lbMoviePendingInvalidate || lbProfilePendingInvalidate)
                {
                    BrnResource::PrintConsoleMemory(0);
                    mCollisonPoolValidationReceiverQueue.Clear();
                    {
                    BrnResource::GameDataIO::SwapOutCollisionWorldRequest lRequest;
                    lRequest.miEventId = 0;
                    lRequest.mpReceiverQueue = &mCollisonPoolValidationReceiverQueue;
                    lpOutput->GetGuiResourceRequestQueue()->AddEvent(lRequest, 67);
                }
                    // ARTIST 0x825196B8..0x825196E0 tests the movie flag, then the profile flag, again.
                    if (lbMoviePendingInvalidate)
                        meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_BOOT;
                    else if (lbProfilePendingInvalidate)
                        meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_SAVELOAD;
                }
            }
            else if (lbMoviePendingInvalidate || lbNetworkingPendingInvalidate)
            {
                CGS_ASSERT_AT(!mbCollisionWorldInvalid, "!mbCollisionWorldInvalid", CGS_ARTIST_FILE, 1278);
                CGS_ASSERT_AT((lbMoviePendingInvalidate && !lbNetworkingPendingInvalidate) || (!lbMoviePendingInvalidate && lbNetworkingPendingInvalidate),
                    "( lbMoviePendingInvalidate && !lbNetworkingPendingInvalidate) || (!lbMoviePendingInvalidate && lbNetworkingPendingInvalidate)", CGS_ARTIST_FILE, 1283);
                {
                    GuiEventRequestCollisionWorldEvent lInvalidateCollisionEvent;
                    lInvalidateCollisionEvent.meEventType = GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_INVALIDATE;
                    lpOutput->AddGuiOutEvent(lInvalidateCollisionEvent);
                }
                // ARTIST 0x82519790..0x825197B8: movie flag first, then the networking flag.
                if (lbMoviePendingInvalidate)
                    meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_MOVIE;
                else if (lbNetworkingPendingInvalidate)
                    meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_NETWORKING;
            }
            break;
        }
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_BOOT:
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1306);
            if (mCollisonPoolValidationReceiverQueue.GetLength() > 0)
            {
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                const s32 liEventId = mCollisonPoolValidationReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(mCollisonPoolValidationReceiverQueue.GetLength() == 1,
                    "mCollisonPoolValidationReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 1317);
                CGS_ASSERT_AT(liEventId == 67,
                    "liEventId == BrnResource::GameDataIO::EVENT_SWAP_OUT_COLLISION_WORLD", CGS_ARTIST_FILE, 1318);
                const BrnResource::GameDataIO::SwapOutCollisionWorldResponse* lpSwapOutResult =
                    static_cast<const BrnResource::GameDataIO::SwapOutCollisionWorldResponse*>(lpEvent);
                mMovieManager.FreeCollisionPoolMemory(lpSwapOutResult);
                BrnResource::PrintConsoleMemory(0);
                mbCollisionWorldInvalid = true;
                mMovieManager.SetCollisionWorldValid(false);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_BOOT;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_BOOT:
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1336);
            CGS_ASSERT_AT(mbCollisionWorldInvalid, "mbCollisionWorldInvalid", CGS_ARTIST_FILE, 1337);
            if (mMovieManager.PendingCollisionWorldValidate())
            {
                {
                    BrnResource::GameDataIO::SwapInCollisionWorldRequest lRequest;
                    lRequest.miEventId = 0;
                    lRequest.mpReceiverQueue = &mCollisonPoolValidationReceiverQueue;
                    lpOutput->GetGuiResourceRequestQueue()->AddEvent(lRequest, 68);
                }
                mCollisonPoolValidationReceiverQueue.Clear();
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_BOOT;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_BOOT:
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1354);
            if (mCollisonPoolValidationReceiverQueue.GetLength() > 0)
            {
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                CGS_ASSERT_AT(mCollisonPoolValidationReceiverQueue.GetLength() == 1,
                    "mCollisonPoolValidationReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 1364);
                const s32 liEventId = mCollisonPoolValidationReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(liEventId == 68,
                    "liEventId == BrnResource::GameDataIO::EVENT_SWAP_IN_COLLISION_WORLD", CGS_ARTIST_FILE, 1366);
                BrnResource::PrintConsoleMemory(0);
                BrnResource::PrintConsoleMemory(0);
                mbCollisionWorldInvalid = false;
                mMovieManager.SetCollisionWorldValid(true);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_SAVELOAD:
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1383);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1384);
            if (mCollisonPoolValidationReceiverQueue.GetLength() > 0)
            {
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                const s32 liEventId = mCollisonPoolValidationReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(mCollisonPoolValidationReceiverQueue.GetLength() == 1,
                    "mCollisonPoolValidationReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 1395);
                CGS_ASSERT_AT(liEventId == 67,
                    "liEventId == BrnResource::GameDataIO::EVENT_SWAP_OUT_COLLISION_WORLD", CGS_ARTIST_FILE, 1396);
                BrnResource::PrintConsoleMemory(0);
                mbCollisionWorldInvalid = true;
                mProfileHost.GetProfileManager().SetCollisionWorldValid(false);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_SAVELOAD;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_SAVELOAD:
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1413);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1414);
            CGS_ASSERT_AT(mbCollisionWorldInvalid, "mbCollisionWorldInvalid", CGS_ARTIST_FILE, 1415);
            if (mProfileHost.GetProfileManager().PendingCollisionWorldValidate())
            {
                {
                    BrnResource::GameDataIO::SwapInCollisionWorldRequest lRequest;
                    lRequest.miEventId = 0;
                    lRequest.mpReceiverQueue = &mCollisonPoolValidationReceiverQueue;
                    lpOutput->GetGuiResourceRequestQueue()->AddEvent(lRequest, 68);
                }
                mCollisonPoolValidationReceiverQueue.Clear();
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_SAVELOAD;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_SAVELOAD:
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1433);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1434);
            if (mCollisonPoolValidationReceiverQueue.GetLength() > 0)
            {
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                CGS_ASSERT_AT(mCollisonPoolValidationReceiverQueue.GetLength() == 1,
                    "mCollisonPoolValidationReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 1444);
                const s32 liEventId = mCollisonPoolValidationReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(liEventId == 68,
                    "liEventId == BrnResource::GameDataIO::EVENT_SWAP_IN_COLLISION_WORLD", CGS_ARTIST_FILE, 1446);
                BrnResource::PrintConsoleMemory(0);
                mbCollisionWorldInvalid = false;
                mProfileHost.GetProfileManager().SetCollisionWorldValid(true);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_MOVIE:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1463);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1464);
            if (mbCollisionWorldInvalid)
            {
                mMovieManager.SetCollisionWorldValid(false);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_MOVIE;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_MOVIE:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1478);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1479);
            CGS_ASSERT_AT(mbCollisionWorldInvalid, "mbCollisionWorldInvalid", CGS_ARTIST_FILE, 1480);
            if (mMovieManager.PendingCollisionWorldValidate())
            {
                {
                    GuiEventRequestCollisionWorldEvent lRequest;
                    lRequest.meEventType = GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_VALIDATE;
                    lpOutput->AddGuiOutEvent(lRequest);
                }
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_MOVIE;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_MOVIE:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1496);
            CGS_ASSERT_AT(!PendingCollisionWorldInvalidateForNetworking(), "!PendingCollisionWorldInvalidateForNetworking()", CGS_ARTIST_FILE, 1497);
            if (!mbCollisionWorldInvalid)
            {
                mMovieManager.SetCollisionWorldValid(true);
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALIDATING_FOR_NETWORKING:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1510);
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1511);
            if (mbCollisionWorldInvalid)
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_NETWORKING;
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_NETWORKING:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1523);
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1524);
            if (PendingCollisionWorldValidateForNetworking())
            {
                {
                    GuiEventRequestCollisionWorldEvent lRequest;
                    lRequest.meEventType = GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_VALIDATE;
                    lpOutput->AddGuiOutEvent(lRequest);
                }
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_NETWORKING;
            }
            break;
        case E_COLLISIONWORLDSTATEVALIDATIONSTATE_VALIDATING_FOR_NETWORKING:
            CGS_ASSERT_AT(!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate(), "!mProfileHost.GetProfileManager().PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1540);
            CGS_ASSERT_AT(!mMovieManager.PendingCollisionWorldInvalidate(), "!mMovieManager.PendingCollisionWorldInvalidate()", CGS_ARTIST_FILE, 1541);
            if (!mbCollisionWorldInvalid)
                meCollisionWorldStateValidationState = E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
            break;
        default:
            CGS_FAIL_AT("Unhandled state", CGS_ARTIST_FILE, 1553);
            break;
        }
    }

    // DWARF BrnGuiModule.cpp:3127, PS3 line :3133; ARTIST inlines it in Update (0x82529704..0x82529758).
    bool GuiModule::CheckForceFreeburnLobbyStartPreconditions()
    {
        return mScreenFlow.GetStateMachine().GetCurrentState() && !mGuiCache.mbImageExportInProgress &&
            meCollisionWorldStateValidationState == E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE;
    }

    // DWARF BrnGuiModule.h:728 / BrnGuiModule.cpp:1539: read-and-clear the networking invalidate request.
    bool GuiModule::PendingCollisionWorldInvalidateForNetworking()
    {
        const bool lbCollisionWorldInvalidate = mbCollisionWorldInvalidateForNetworking;   // DWARF BrnGuiModule.cpp:1541
        mbCollisionWorldInvalidateForNetworking = false;
        return lbCollisionWorldInvalidate;
    }

    // DWARF BrnGuiModule.h:731 / BrnGuiModule.cpp:1571: read-and-clear the networking validate request.
    bool GuiModule::PendingCollisionWorldValidateForNetworking()
    {
        const bool lbCollisionWorldValidate = mbCollisionWorldValidateForNetworking;   // DWARF BrnGuiModule.cpp:1573
        mbCollisionWorldValidateForNetworking = false;
        return lbCollisionWorldValidate;
    }

    void GuiModule::UpdateCarPoolValidation(CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        switch (meCarPoolStateValidationState)
        {
        case E_CARPOOLSTATEVALIDATIONSTATE_IDLE:
            if (mMovieManager.PendingCarPoolInvalidate())
            {
                if (mbBootMovieMode)
                    mbTrafficPoolEmptied = true;
                else
                {
                    BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool lEmptyTrafficPoolMessage;   // DWARF BrnGuiModule.cpp:829
                    lEmptyTrafficPoolMessage.mbEmptyPool = true;
                    CgsGui::CgsGuiModuleIO::OutputBuffer::GameActionQueueStorage* lpGameActionQueue = lpOutput->GetGameActionQueue();   // :832
                    lpGameActionQueue->AddEvent(&lEmptyTrafficPoolMessage,
                                                BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool::mseType,
                                                sizeof(lEmptyTrafficPoolMessage));
                    mbTrafficPoolEmptied = false;
                }
                meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_WAITING_FOR_POOL_TO_EMPTY;
            }
            break;
        case E_CARPOOLSTATEVALIDATIONSTATE_WAITING_FOR_POOL_TO_EMPTY:
            if (mbTrafficPoolEmptied)
            {
                CgsResource::Events::InvalidatePoolRequest lInvalidPoolRequest;
                lInvalidPoolRequest.Construct(&mEventReceiverQueue, BrnResource::E_POOL_TRAFFIC,
                                              BrnResource::E_POOL_TRAFFIC);
                lpOutput->GetGuiResourceRequestQueue()->InvalidatePool(lInvalidPoolRequest);
                meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_INVALIDATING_FOR_MOVIE;
            }
            break;
        case E_CARPOOLSTATEVALIDATIONSTATE_INVALIDATING_FOR_MOVIE:
            if (mEventReceiverQueue.GetLength() >= 1)
            {
                CGS_ASSERT_AT(mEventReceiverQueue.GetLength() == 1, "mEventReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 934);
                const CgsModule::Event* lpEvent = 0;
                s32 liSize = 0;
                const s32 liEventId = mEventReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
                CGS_ASSERT_AT(liEventId == CgsResource::ResourceIO::EVENT_INVALIDATEPOOL, "liEventId == CgsResource::ResourceIO::EVENT_INVALIDATEPOOL", CGS_ARTIST_FILE, 937);
                const CgsResource::Events::InvalidatePoolResponse* lpResponse = reinterpret_cast<const CgsResource::Events::InvalidatePoolResponse*>(lpEvent);
                CGS_ASSERT_AT(lpResponse->miEventId == BrnResource::E_POOL_TRAFFIC,
                    "lpInvalidatePoolResponse->GetEventId() == BrnResource::E_POOL_TRAFFIC", CGS_ARTIST_FILE, 941);
                mEventReceiverQueue.Clear(); // Original Clear preserves payload storage.
                if (lpResponse->GetResult() != CgsResource::Events::InvalidatePoolResponse::E_RESULT_SUCCESS)
                    meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_WAITING_FOR_POOL_TO_EMPTY;
                else
                {
                    mMovieManager.SetCarPoolValid(false, lpResponse->GetResource(), lpResponse->GetDescriptor());
                    meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_INVALID_FOR_MOVIE;
                }
            }
            break;
        case E_CARPOOLSTATEVALIDATIONSTATE_INVALID_FOR_MOVIE:
            if (mMovieManager.PendingCarPoolValidate())
            {
                CgsResource::Events::ValidatePoolRequest lValidPoolRequest;
                lValidPoolRequest.Construct(&mEventReceiverQueue, BrnResource::E_POOL_TRAFFIC,
                                            BrnResource::E_POOL_TRAFFIC);
                lpOutput->GetGuiResourceRequestQueue()->ValidatePool(lValidPoolRequest);
                meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_VALIDATING_FOR_MOVIE;
            }
            break;
        case E_CARPOOLSTATEVALIDATIONSTATE_VALIDATING_FOR_MOVIE:
            if (mEventReceiverQueue.GetLength() < 1)
                break;
            {
                CGS_ASSERT_AT(mEventReceiverQueue.GetLength() == 1, "mEventReceiverQueue.GetLength() == 1", CGS_ARTIST_FILE, 985);
                const CgsModule::Event* lpEvent = 0;
                s32 liSize = 0;
                const s32 liEventId = mEventReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
                CGS_ASSERT_AT(liEventId == CgsResource::ResourceIO::EVENT_VALIDATEPOOL, "liEventId == CgsResource::ResourceIO::EVENT_VALIDATEPOOL", CGS_ARTIST_FILE, 988);
                const CgsResource::Events::ValidatePoolResponse* lpResponse = reinterpret_cast<const CgsResource::Events::ValidatePoolResponse*>(lpEvent);
                CGS_ASSERT_AT(lpResponse->miEventId == BrnResource::E_POOL_TRAFFIC,
                    "lpValidatePoolResponse->GetEventId() == BrnResource::E_POOL_TRAFFIC", CGS_ARTIST_FILE, 993);
                mEventReceiverQueue.Clear();
                if (mbBootMovieMode)
                    mbTrafficPoolEmptied = false;
                else
                {
                    BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool lEmptyTrafficPoolMessage;   // DWARF BrnGuiModule.cpp:947
                    lEmptyTrafficPoolMessage.mbEmptyPool = false;
                    CgsGui::CgsGuiModuleIO::OutputBuffer::GameActionQueueStorage* lpGameActionQueue = lpOutput->GetGameActionQueue();   // :950
                    lpGameActionQueue->AddEvent(&lEmptyTrafficPoolMessage,
                                                BrnGameState::GameStateModuleIO::EmptyTrafficMemoryPool::mseType,
                                                sizeof(lEmptyTrafficPoolMessage));
                    CGS_ASSERT_AT(mbTrafficPoolEmptied, "mbTrafficPoolEmptied", CGS_ARTIST_FILE, 1016);
                }
                meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_WAITING_FOR_POOL_TO_FILL;
            }
        case E_CARPOOLSTATEVALIDATIONSTATE_WAITING_FOR_POOL_TO_FILL:
            if (!mbTrafficPoolEmptied)
            {
                CgsResource::SmallResource lResource;
                CgsResource::Entry::ResourceDescriptor lResourceDescriptor;
                mMovieManager.SetCarPoolValid(true, lResource, lResourceDescriptor);
                meCarPoolStateValidationState = E_CARPOOLSTATEVALIDATIONSTATE_IDLE;
            }
            break;
        default:
            CGS_FAIL_AT("Unhandled state", CGS_ARTIST_FILE, 1039);
            break;
        }
    }

void GuiModule::Destruct()
    {
        // ARTIST 0x825076C4..0x825076CC: three byte clears (stbx 0 at +0x18D83B, +0x18D83C, +0x18D83A) before the
        // member teardown; the Construct stores at 0x82518B44..0x82518B58 name the same bytes.
        mbCollisionWorldInvalidateForNetworking = false;
        mbCollisionWorldValidateForNetworking = false;
        mbStartLobbyDueToPlayerJoin = false;
        mMovieManager.Destruct();
        mDebugComponent.Destruct();
        mHudMessageDebugComponent.Destruct();
        mSatNavDebugComponent.Destruct();
        mGuiCacheDebugComponent.Destruct();
        mGuiModuleSerialiser.Destruct();   // ARTIST 0x825077A8: +0x18DC64
        mKeyboardHost.Destruct();
        mGuiKeyboard.Destruct();
        mProfileHost.Destruct();
        mColourCalibrationScreen.Destruct();
        CgsGui::GuiModule::Destruct();
    }

    void GuiModule::FlaptSoundTriggerCallback(void* lpUserData,
        const char* lpcComponentName, const char* lpcSwfName,
        const char* lpcActionName, const char* lpcLabel)
    {
        CGS_ASSERT_AT(lpUserData, "lpUserData", CGS_ARTIST_FILE, 3184);
        CGS_ASSERT_AT(lpcComponentName, "lpcComponentName", CGS_ARTIST_FILE, 3185);
        CGS_ASSERT_AT(lpcSwfName, "lpcSwfName", CGS_ARTIST_FILE, 3186);
        CGS_ASSERT_AT(lpcActionName, "lpcActionName", CGS_ARTIST_FILE, 3187);
        CGS_ASSERT_AT(lpcLabel, "lpcLabel", CGS_ARTIST_FILE, 3188);
        GuiModule* lpThis = static_cast<GuiModule*>(lpUserData);
        CGS_ASSERT_AT(lpThis->mpOutputBuffer, "lpThis->mpOutputBuffer", CGS_ARTIST_FILE, 3192);
        GuiAudioTriggerEvent lEvent;
        lEvent.Construct(lpcComponentName, lpcActionName, lpcLabel, lpcSwfName);
        lpThis->mpOutputBuffer->AddGuiOutEvent(lEvent);
    }

    namespace
    {
        const char*       KAPC_UPN_PLAYER_NAME_ID        = "PLAYER_NAME_STRING_ID";      // @0x8206E7DC
        const char*       KAPC_UPN_PLAYER_NAME_QUOTED_ID = "PLAYER_NAME_STRING_ID_Q";    // @0x8206E7C4
        const char*       KAPC_UPN_DEFAULT_NAME_ID       = "DEFAULTPLAYERNAME";          // off_82F278B4
        const char*       KAPC_UPN_DEFAULT_QUOTED_ID     = "DEFAULTPLAYERNAMEQUOTED";    // off_82F278B8
    }

    void GuiModule::UpdatePlayerName(CgsGui::GuiStackEventQueue::GuiEventQueueLarge*)
    {
        // DWARF BrnGuiModule.cpp:1044/:1045 locals; ARTIST 0x824F0D30 lays the signed-in arm out first and
        // inlines CgsCore::StrnCpy (the "String too long: " asserts) in the default-name arm.
        char lacCurrentUsername[28];
        char lacCurrentUsernameQuoted[32];
        if (XUserGetName(mSystemUserProfile.GetUserIndex(), lacCurrentUsername, 16) == ERROR_SUCCESS)
        {
            mGuiAccessPointers.mpLanguageManager->AddString(KAPC_UPN_PLAYER_NAME_ID, reinterpret_cast<const u8*>(lacCurrentUsername));
            CgsCore::SPrintf(lacCurrentUsernameQuoted, 32, "''%s''", lacCurrentUsername);
            lacCurrentUsernameQuoted[31] = 0;
            mGuiAccessPointers.mpLanguageManager->AddString(KAPC_UPN_PLAYER_NAME_QUOTED_ID, reinterpret_cast<const u8*>(lacCurrentUsernameQuoted));
        }
        else
        {
            const u8* lpcDefaultPlayerName = mGuiAccessPointers.mpLanguageManager->FindString(KAPC_UPN_DEFAULT_NAME_ID);
            CGS_ASSERT_AT(lpcDefaultPlayerName != NULL, "Couldn't find default player name in string database.", CGS_ARTIST_FILE, 1216);
            CgsCore::StrnCpy(lacCurrentUsername, reinterpret_cast<const char*>(lpcDefaultPlayerName), 27);
            mGuiAccessPointers.mpLanguageManager->AddString(KAPC_UPN_PLAYER_NAME_ID, reinterpret_cast<const u8*>(lacCurrentUsername));
            const u8* lpcDefaultPlayerNameQuoted = mGuiAccessPointers.mpLanguageManager->FindString(KAPC_UPN_DEFAULT_QUOTED_ID);
            CGS_ASSERT_AT(lpcDefaultPlayerNameQuoted != NULL, "Couldn't find default player name quoted in string database.", CGS_ARTIST_FILE, 1222);
            CgsCore::StrnCpy(lacCurrentUsernameQuoted, reinterpret_cast<const char*>(lpcDefaultPlayerNameQuoted), 31);
            lacCurrentUsernameQuoted[31] = 0;
            mGuiAccessPointers.mpLanguageManager->AddString(KAPC_UPN_PLAYER_NAME_QUOTED_ID, reinterpret_cast<const u8*>(lacCurrentUsernameQuoted));
        }
    }

    void GuiModule::AutosaveProfile(const CgsGui::ImageFileInfo* lpImageFileInfo)
    {
        if (lpImageFileInfo != 0 && !mProfileHost.GetProfileManager().AutosaveIsEnabled())
        {
            mProfileHost.GetProfileManager().CopyImageToBuffer(lpImageFileInfo);
        }

        // ARTIST 0x8251A5AC–0x8251A5C0 gates the write on the system user's
        // sign-in state before testing whether autosave is enabled.
        if (mSystemUserProfile.miState == CgsGui::SystemUserProfile::E_USERSIGNINSTATE_SIGNEDIN &&
            mProfileHost.GetProfileManager().AutosaveIsEnabled())
        {
            mProfileHost.Autosave(lpImageFileInfo);
            mbProfileAutosavePending  = false;
            mfLastProfileAutosaveTime = mGuiCache.GetTime();
        }
    }

    void GuiModule::HandleControllerPressed(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 3344);
        // DWARF cpp:3151 lpControllerEvent. ARTIST 0x824F1060: signed compares of 49 then 50, the 50 arm laid out first.
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =
            static_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
        switch (lpControllerEvent->miButtonId)
        {
        case 50:
            mProfileHost.HandleMessageChoice(1);
            break;
        case 49:
            mProfileHost.HandleMessageChoice(0);
            break;
        }
    }

    void GuiModule::PerformInvite(CgsGui::CgsGuiModuleIO::InputBuffer*,
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        if (!mbPerformingInvite)
        {
            mbPerformingInvite = true;
            if (mbInviteRequiresLogin)
            {
                CgsGui::GuiEvent<89> lEndGameEvent;
                lpOutput->AddGuiOutEvent(lEndGameEvent);
            }
            else
            {
                GuiEventRunFsm lGuiRunFsm;   // DWARF locals lGuiRunFsm (cpp:3317) / lEndGameEvent (cpp:3312)
                lGuiRunFsm.mFsmId = CgsIDCompress("BrnScreenFsm");
                lGuiRunFsm.mInitialStateId = CgsIDCompress("LOADING");
                lGuiRunFsm.meFlowToUse = E_GUIFLOW_SCREEN;
                mStoredGuiEvents.AddEvent(&lGuiRunFsm, 144, sizeof(lGuiRunFsm));
                lGuiRunFsm.mFsmId = CgsIDCompress("BrnFBFsm");
                lGuiRunFsm.meFlowToUse = E_GUIFLOW_HUD;   // stored before the state id (ARTIST stw @0x82511498)
                lGuiRunFsm.mInitialStateId = 0;
                mStoredGuiEvents.AddEvent(&lGuiRunFsm, 144, sizeof(lGuiRunFsm));
            }
        }
    }

    // DWARF BrnGuiModule.cpp:3240; expanded at the only call.
    void GuiModule::HandleFSMChangeCommand(const CgsModule::Event* lpEvent)
    {
        const GuiEventRunFsm* lpGuiEventRunFsm = reinterpret_cast<const GuiEventRunFsm*>(lpEvent);
        mFsmController.RunFsm(lpGuiEventRunFsm);
    }

    // DWARF BrnGuiModule.cpp:3257; expanded at the only call (ARTIST 0x82528358).
    void GuiModule::HandleStateChangeEvent(const CgsGui::GuiEventStateChange* lpEvent,
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        GuiAudioTriggerEvent lEvent;
        lEvent.Construct(lpEvent->macMessage,   // ARTIST 0x8252835C
            mViewModule.GetMovieNameByLevel(3));   // ARTIST 0x82528358: this+0x2E3C0 == mViewModule + 32*(3+1783)
        lpOutput->AddGuiOutEvent(lEvent);
    }

    // Expanded at the only call (ARTIST 0x825283A8); the assertion is the whole body.
    void GuiModule::HandleControllerReleased(const CgsModule::Event* lpEvent)
    {
        CGS_ASSERT_AT(lpEvent, "lpEvent", CGS_ARTIST_FILE, 3399);
    }

    void GuiModule::Update(BrnUpdateSet luUpdateSet,
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        CgsGui::CgsGuiModuleIO::InputBuffer* lpInput,
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput,
        CgsGui::ModelIO::OutputBuffer* lpModelOutputBuffer,
        CgsGui::ViewIO::InputBuffer* lpViewInputBuffer,
        BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
        const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput,
        bool lbSerialise)
    {
        CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 1801);
        CGS_ASSERT_AT(lpOutput != NULL, "lpOutput != NULL", CGS_ARTIST_FILE, 1802);
        CGS_ASSERT_AT(lpInputBufferStack != NULL, "lpInputBufferStack != NULL", CGS_ARTIST_FILE, 1803);
        CGS_ASSERT_AT(lpOutputBufferStack != NULL, "lpOutputBufferStack != NULL", CGS_ARTIST_FILE, 1804);
        CgsGui::ImageFileInfo lSaveImageFileInfo;
        bool lbForceAutosave = false;
        bool lbAutosaveImageFile = false;
        lSaveImageFileInfo.Construct();

        lpInput->LockForWrite();
        lpOutput->LockForWrite();
        CGS_ASSERT_AT(mpOutputBuffer == NULL, "mpOutputBuffer == NULL", CGS_ARTIST_FILE, 1858);
        mpOutputBuffer = lpOutput;
        mGuiCache.mbGameplayUpdateActive = (luUpdateSet & 8) != 0;
        mGuiAccessPointers.SetGDMInput(lpGameDataInput);

        if (lbSerialise)
        {
            if (mGuiModuleSerialiser.IsPlaying())
                mGuiModuleSerialiser.Read();
            else if (mGuiModuleSerialiser.IsRecording())
                mGuiModuleSerialiser.GetStaticLayout()->SetupStartOfFrame();
            CGS_ASSERT_AT(!mGuiModuleSerialiser.IsRecording() ||
                mGuiModuleSerialiser.GetBufferUsed() == 0,
                "( mReplayGuiModuleSerialiser.IsRecording() == false ) || ( mReplayGuiModuleSerialiser.GetBufferUsed() == 0 )", CGS_ARTIST_FILE, 1879);
        }

        CgsGui::ViewIO::OutputBuffer* lpViewOutputBuffer = NULL;
        lpOutputBufferStack->CreateIOBuffer(&lpViewOutputBuffer, "GUIView");
        CgsGui::ModelIO::InputBuffer* lpModelInputBuffer = NULL;
        lpInputBufferStack->CreateIOBuffer(&lpModelInputBuffer, "GUIModel");
        if (mSystemUserProfile.miState == 1 && mGuiCache.mbPerformingInvite)
            PerformInvite(lpInput, lpOutput);

        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miGuiModuleEventPump);
        CgsGui::CgsGuiModuleIO::InputBuffer::GuiEventInputQueue* lpEventQueue = lpInput->GetGuiEvents();
        CGS_ASSERT_AT(lpEventQueue != NULL, "lpEventQueue != NULL", CGS_ARTIST_FILE, 1900);
        lpEventQueue->Append(mStoredGuiEvents);
        mStoredGuiEvents.Clear();
        if (mGDMReceiverQueue.GetLength() > 0)
            mGDMReceiverQueue.Clear();

        if (gbGuiToolStartHookRequested == true)   // ARTIST 0x82527DA0 cmplwi 1
        {
            GuiPFXHookEvent lHook;
            lHook.mfMaximumBloomWeight = 1.0f;
            lHook.mfMaximumVignetteWeight = 1.0f;
            lHook.mfMaximumBlurWeight = 1.0f;
            lHook.mfMaximumDepthOfFieldWeight = 1.0f;
            lHook.mfMaximum2DTintWeight = 1.0f;
            lHook.mfMaximum3DTintWeight = 1.0f;
            CgsCore::StrnCpy(lHook.macName, gacGuiToolHookName, 32);
            lpEventQueue->AddGuiEvent(lHook);
            gbGuiToolStartHookRequested = false;
        }
        else if (gbGuiToolStopHookRequested == true)   // ARTIST 0x82527EC8 cmplwi 1
        {
            if (!gacGuiToolHookName[0])
            {
                CgsGui::GuiEvent<497> lStop;
                lpEventQueue->AddGuiEvent(lStop);
            }
            else
            {
                GuiPFXHookStopEvent lStop;
                CgsCore::StrnCpy(lStop.macName, gacGuiToolHookName, 32);
                lpEventQueue->AddGuiEvent(lStop);
            }
            gbGuiToolStopHookRequested = false;
        }
        mDebugComponent.UpdateWorstCaseHUD(lpInput);

        const CgsModule::Event* lpEvent;   // set by GetFirstEvent / GetNextEvent (no initialising stores, ARTIST 0x82527FDC)
        s32 liEventSize;
        s32 liEventType = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent)
        {
            switch (liEventType)
            {
            case 1:
            {
                const CgsGui::GuiEventStateChange* lpStateChange =
                    reinterpret_cast<const CgsGui::GuiEventStateChange*>(lpEvent);
                HandleStateChangeEvent(lpStateChange, lpOutput);
                break;
            }
            case 6:
                HandleControllerPressed(lpEvent);
                break;
            case 7:
                HandleControllerReleased(lpEvent);
                break;
            case 481:
                mFsmController.HandleHudStateLoadComplete();
            case 14:
            case 16:
            {
                const CgsGui::GuiEventLoadNotification* lpLoadNotification =
                    static_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);
                CgsModule::LockBuffersForIO(lpModelOutputBuffer);
                lpModelOutputBuffer->GetLoadNotifications()->AddGuiEvent(lpLoadNotification, liEventType, liEventSize);
                CgsModule::UnlockBuffersForIO(lpModelOutputBuffer);
                break;
            }
            case 144:
                HandleFSMChangeCommand(lpEvent);
                break;
            case 350:
            {
                const GuiEventProgressionProfileData* lpProgressionProfileEvent =
                    reinterpret_cast<const GuiEventProgressionProfileData*>(lpEvent);
                mProfileHost.GetProfileManager().SetProgressionProfile(lpProgressionProfileEvent->mpProfile,
                    lpProgressionProfileEvent->mpProgressionData);
                break;
            }
            case 351:
            {
                const GuiEventLiveRevengeProfileData* lpLiveRevengeProfileEvent =
                    reinterpret_cast<const GuiEventLiveRevengeProfileData*>(lpEvent);   // DWARF lpLiveRevengeProfileEvent: the queue record is the payload (ARTIST reads it at +0)
                mProfileHost.SetLiveRevengeProfile(lpLiveRevengeProfileEvent->mpLiveRevengeProfile);
                break;
            }
            case 356:
            {
                const GuiAutosaveRequestEvent* lpAutosaveEvent =
                    reinterpret_cast<const GuiAutosaveRequestEvent*>(lpEvent);   // DWARF lpAutosaveEvent: the queue record is the payload (ARTIST reads it at +0)
                lbForceAutosave |= lpAutosaveEvent->mbForceAutosave;
                mbProfileAutosavePending = true;
                break;
            }
            case 358:
            {
                const GuiEventSaveImageFileAndAutosave* lpSaveImageFileEvent =
                    reinterpret_cast<const GuiEventSaveImageFileAndAutosave*>(lpEvent);   // DWARF lpSaveImageFileEvent: the queue record is the payload (ARTIST reads it at +0)
                lSaveImageFileInfo = lpSaveImageFileEvent->mImageFileInfo;
                lbForceAutosave = true;
                lbAutosaveImageFile = true;
                mbProfileAutosavePending = true;
                break;
            }
            case 359:
            {
                const GuiEventLoadImageFiles* lpLoadImageFilesEvent =
                    reinterpret_cast<const GuiEventLoadImageFiles*>(lpEvent);   // DWARF lpLoadImageFilesEvent: the queue record is the payload (ARTIST reads it at +0)
                mProfileHost.LoadImageFiles(lpLoadImageFilesEvent->maImageFileInfo);
                break;
            }
            case 141:
            {
                GuiEventKeyboardResponse lKeyboardResponse;
                lKeyboardResponse.lpKeyboard = &mGuiKeyboard;
                lpOutput->AddGuiOutEvent(lKeyboardResponse);
                break;
            }
            case 143:
                mSystemUserProfile.SetUserIndex(*reinterpret_cast<const u32*>(lpEvent));   // ARTIST 0x82528AF8: payload word at record +0 (id 143)
                break;
            case 128:
            {
                const GuiEventPrepareForInvite* lpInviteEvent =
                    reinterpret_cast<const GuiEventPrepareForInvite*>(lpEvent);   // DWARF lpInviteEvent: the queue record is the payload (ARTIST reads it at +0)
                CGS_ASSERT_AT(lpInviteEvent != NULL, "lpInviteEvent != NULL", CGS_ARTIST_FILE, 2136);
                mbPerformingInvite = false;
                mbInviteRequiresLogin = lpInviteEvent->mbIsLocalUserChangeNeeded;   // ARTIST 0x825283E8
                break;
            }
            case 493:
            {
                const GuiEventRequestCollisionWorldEvent* lpCollisionWorldEvent =
                    reinterpret_cast<const GuiEventRequestCollisionWorldEvent*>(lpEvent);   // DWARF lpCollisionWorldEvent: the queue record is the payload (ARTIST reads it at +0)
                switch (lpCollisionWorldEvent->meEventType)
                {
                case GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_INVALIDATED:
                    mbCollisionWorldInvalid = true;
                    break;
                case GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_VALIDATED:
                    mbCollisionWorldInvalid = false;
                    break;
                }
                break;
            }
            case 93:
            {
                const GuiEventPrepareForModeStart* lpModeStartEvent =
                    reinterpret_cast<const GuiEventPrepareForModeStart*>(lpEvent);   // DWARF lpModeStartEvent: the queue record is the payload (ARTIST reads it at +0)
                if (lpModeStartEvent->meGameModeType == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY &&
                    mGuiCache.meActiveRoadRule != BrnGameState::E_ACTIVE_ROAD_RULE_OFFLINE_CRASH &&
                    mGuiCache.meActiveRoadRule != BrnGameState::E_ACTIVE_ROAD_RULE_ONLINE_CRASH)
                    mBurnoutSkillsManager.ResetSkillsData();
                mGuiTracker.GenerateRouteData();
                break;
            }
            case 343:
            {
                const GuiEventRoadRuleChangeMode* lpRRChangeMode =
                    reinterpret_cast<const GuiEventRoadRuleChangeMode*>(lpEvent);   // DWARF lpRRChangeMode: the queue record is the payload (ARTIST reads it at +0)
                mBurnoutSkillsManager.SetRoadRuleMode(lpRRChangeMode->meScoreType);
                break;
            }
            case 267:
                mBurnoutSkillsManager.ResetPlayerData(*reinterpret_cast<const EActiveRaceCarIndex*>(lpEvent));   // ARTIST 0x82528B20: payload word at record +0 (id 267)
                break;
            case 22:
            {
                const CgsGui::GuiEventSoundTrigger* lpSoundTrigger =
                    reinterpret_cast<const CgsGui::GuiEventSoundTrigger*>(lpEvent);   // DWARF lpSoundTrigger: the queue record is the payload (ARTIST reads it at +0)
                GuiAudioTriggerEvent lEvent;
                lEvent.Construct(lpSoundTrigger->macTypeName, lpSoundTrigger->macActionName,
                    lpSoundTrigger->macLabel, mViewModule.GetMovieNameByLevel(lpSoundTrigger->miLayer));
                lpOutput->AddGuiOutEvent(lEvent);
                break;
            }
            case 51:
            {
                const CgsGui::GuiEventNetworkInGameFailed* lpInGameFailedEvent =
                    reinterpret_cast<const CgsGui::GuiEventNetworkInGameFailed*>(lpEvent);   // DWARF lpInGameFailedEvent: the queue record is the payload (ARTIST reads it at +0)
                CGS_ASSERT_AT(lpInGameFailedEvent, "lpInGameFailedEvent", CGS_ARTIST_FILE, 2238);
                GuiOverlayWaitFinishRequest lOverlayFinishRequest;
                lOverlayFinishRequest.Construct("CNOnlEntGame");
                lpOutput->AddGuiOutEvent(lOverlayFinishRequest);
                GuiOverlayRequest lGameJoinFailedOverlayRequest;
                switch (*reinterpret_cast<const s32*>(lpInGameFailedEvent->maData))   // ARTIST 0x825284AC: lwz of the raw payload word at record +0
                {
                case 0:
                    lGameJoinFailedOverlayRequest.Construct("CNGameFull");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                    break;
                case 1:
                    lGameJoinFailedOverlayRequest.Construct("CNGameStrted");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                    break;
                case 2:
                    lGameJoinFailedOverlayRequest.Construct("OnJoinNoGame");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                    break;
                case 3:
                    lGameJoinFailedOverlayRequest.Construct("CNInvGmFail");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                    break;
                default:
                    lGameJoinFailedOverlayRequest.Construct("OnJoinFail");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                    break;
                }
                break;
            }
            case 133:
            {
                GuiOverlayRequest lGameJoinFailedOverlayRequest;
                const GuiEventInviteFailed* lpInviteFailedEvent =
                    reinterpret_cast<const GuiEventInviteFailed*>(lpEvent);   // DWARF lpInviteFailedEvent: the queue record is the payload (ARTIST reads it at +0)
                CGS_ASSERT_AT(lpInviteFailedEvent, "lpInviteFailedEvent", CGS_ARTIST_FILE, 2297);
                if (*reinterpret_cast<const s32*>(lpInviteFailedEvent->maData) == 3)   // ARTIST 0x825286E8: lwz of the raw payload word at record +0
                {
                    lGameJoinFailedOverlayRequest.Construct("OnJoinNoGame");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                }
                else if (*reinterpret_cast<const s32*>(lpInviteFailedEvent->maData) == 4)   // ARTIST 0x82528710: cmpwi 4 of the raw payload word at record +0
                {
                    lGameJoinFailedOverlayRequest.Construct("OnReqHDD");
                    lpOutput->AddGuiOutEvent(lGameJoinFailedOverlayRequest);
                }
                break;
            }
            case 512:
            {
                const GuiEventTrafficPoolEmptied* lpTrafficPoolEmptiedEvent =
                    reinterpret_cast<const GuiEventTrafficPoolEmptied*>(lpEvent);   // DWARF lpTrafficPoolEmptiedEvent: the queue record is the payload (ARTIST reads it at +0)
                if (lpTrafficPoolEmptiedEvent->mbTrafficPoolEmpty)
                {
                    CGS_ASSERT_AT(!mbTrafficPoolEmptied, "!mbTrafficPoolEmptied", CGS_ARTIST_FILE, 2322);
                    mbTrafficPoolEmptied = true;
                }
                else
                {
                    CGS_ASSERT_AT(mbTrafficPoolEmptied, "mbTrafficPoolEmptied", CGS_ARTIST_FILE, 2328);
                    mbTrafficPoolEmptied = false;
                }
                break;
            }
            case 504: case 508: case 513:
                mMovieManager.RecvEvent(lpEvent, liEventType);
                break;

            case 507:
                CgsModule::LockBuffersForIO(lpViewInputBuffer);
                CGS_ASSERT_AT(&lpViewInputBuffer->GetViewStateQueue() != NULL,
                    "lpViewInputBuffer->GetViewStateQueue()", CGS_ARTIST_FILE, 2348);
                UpdatePlayerName(&lpViewInputBuffer->GetViewStateQueue());
                CgsModule::UnlockBuffersForIO(lpViewInputBuffer);
                break;
            case 543: mBurnoutSkillsManager.SelectNext(); break;
            case 544: mFreeburnChallengeManager.SelectNext(); break;
            case 583:
                mFreeburnChallengeManager.StartNotActiveChallenge(
                    reinterpret_cast<const GuiChallengeNotActiveStartEvent*>(lpEvent));
                break;
            case 584: mFreeburnChallengeManager.EndNotActiveChallenge(); break;
            case 581:
                mFreeburnChallengeManager.HandleCompletionStatus(
                    reinterpret_cast<const GuiEventFburnChallengeEveryPlayerStatus*>(lpEvent));
                break;
            case 541:
            {
                const GuiNewBurnoutSkillzEvent* lpSkillsEvent =
                    reinterpret_cast<const GuiNewBurnoutSkillzEvent*>(lpEvent);   // DWARF lpSkillsEvent: the queue record is the payload (ARTIST reads it at +0)
                mBurnoutSkillsManager.SetSkillsData(lpSkillsEvent->meActiveRaceCarIndex, lpSkillsEvent, lpOutput);
                break;
            }
            case 574:
                mFreeburnChallengeManager.StartChallenge(reinterpret_cast<const GuiChallengeStartEvent*>(lpEvent));
                break;
            case 576:
                mFreeburnChallengeManager.TriggerChallenge(reinterpret_cast<const GuiChallengeTriggerResponse*>(lpEvent));
                break;
            case 577:
                mFreeburnChallengeManager.HandleNewData(reinterpret_cast<const GuiChallengeUpdateEvent*>(lpEvent));
                break;
            case 578: mFreeburnChallengeManager.StartResults(); break;
            case 579: mFreeburnChallengeManager.FinishChallenge(); break;
            case 221:
            {
                const GuiEventSetBlackBars* lpBlackBarSize =
                    reinterpret_cast<const GuiEventSetBlackBars*>(lpEvent);   // DWARF lpBlackBarSize: the queue record is the payload (ARTIST reads it at +0)
                mHudMessageDirector.SetBlackBarSize(lpBlackBarSize->lfSingleBarSize);
                break;
            }
            case 325:
            {
                const GuiMugshotControlEvent* lpMugShotEvent =
                    reinterpret_cast<const GuiMugshotControlEvent*>(lpEvent);   // DWARF lpMugShotEvent: the queue record is the payload (ARTIST reads it at +0)
                switch (lpMugShotEvent->meResponse)
                {
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_PREPARE_CAPTURE:
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_CAPTURE:
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_TAKE:
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_SHOW:
                    mHudMessageDirector.SetCameraSequenceFilter(true);
                    break;
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_MY_MUGSHOT:
                case BrnGameState::GameStateModuleIO::E_MUGSHOT_RESPONSE_STOP_THEIR_MUGSHOT:
                    mHudMessageDirector.SetCameraSequenceFilter(false);
                    mHudMessageDirector.StopPayback();
                    break;
                }
                break;
            }
            case 177:
                mHudMessageDirector.StartPaybackAggressor();
                break;
            case 179:   // PS3 lines 2358 and 2373 are two arms with the same body
                if (mHudMessageDirector.IsPaybackAggressor())
                    mHudMessageDirector.StopPayback();
                break;
            case 370:
                if (mHudMessageDirector.IsPaybackAggressor())
                    mHudMessageDirector.StopPayback();
                break;
            case 291:
            case 320:
                mGuiCache.GetInGameMessagesQueue()->ClearWaiting();   // DWARF InGameMessagesQueue::ClearWaiting (h:99)
                break;
            case 377:
            {
                const GuiPlayerCrashingStateChangeEvent* lpCrashedEvent =
                    reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);
                if (lpCrashedEvent->meCurrentState == GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED &&   // cmpwi, 0x825292B8
                    mHudMessageDirector.IsPaybackAggressor())
                    mHudMessageDirector.StopPayback();
                break;
            }
            case 363:
            {
                const GuiTakedownEvent* lpTakedown = reinterpret_cast<const GuiTakedownEvent*>(lpEvent);
                if (mGuiCache.GetPlayerInfo()->mePlayerActiveRaceCarIndex == lpTakedown->meAggressorIndex)
                {
                    if (lpTakedown->mbMarkedManTakeDown)
                        mHudMessageDirector.StartPaybackAggressor();
                }
                else if (lpTakedown->meVictimIndex == mGuiCache.GetPlayerInfo()->mePlayerActiveRaceCarIndex)
                {
                    if (lpTakedown->mbMarkedManTakeDown)
                        mHudMessageDirector.StartPaybackVictim();
                    else if (mHudMessageDirector.IsPaybackAggressor())
                        mHudMessageDirector.StopPayback();
                }
                if ((lpTakedown->meAggressorIndex == mGuiCache.GetPlayerInfo()->mePlayerActiveRaceCarIndex || lpTakedown->meVictimIndex == mGuiCache.GetPlayerInfo()->mePlayerActiveRaceCarIndex) &&
                    mGuiCache.mbOnlineStartInProgress)
                {
                    GuiEventRequestTraining lRequestTraining;
                    lRequestTraining.meTrainingType = mGuiCache.GetCamStatus() == 0 ? 69 : 60;
                    lpOutput->AddGuiOutEvent(lRequestTraining);
                }
                break;
            }
            case 43:
            {
                const CgsGui::GuiEventNetworkConnected* lpConnectedEvent =
                    reinterpret_cast<const CgsGui::GuiEventNetworkConnected*>(lpEvent);   // DWARF lpConnectedEvent: the queue record is the payload (ARTIST reads it at +0)
                CGS_ASSERT_AT(lpConnectedEvent, "lpConnectedEvent", CGS_ARTIST_FILE, 2549);
                if (lpConnectedEvent->maData[1] && !mGuiCache.mbRoadRuleFriendScoresAvailable)
                {
                    mGuiCache.GetMenuOptionsData()->SetUnreadNews(true);
                    mbProfileAutosavePending = true;
                }
                mGuiCache.mbRoadRuleFriendScoresAvailable = true;
                break;
            }
            case 95:
                if (mFsmController.IsTransitionPending(E_GUIFLOW_HUD))
                    mGuiCache.SetFriendsListWaitReason(GuiCache::E_FRIENDS_LIST_WAIT_REASON_NONE);
                break;
            case 475:
                CGS_ASSERT_AT(lpEvent != NULL, "lpEvent != NULL", CGS_ARTIST_FILE, 2584);
                mGuiCache.GetMenuOptionsData()->SetDefaultGameCameraSetting(*reinterpret_cast<const s32*>(lpEvent));   // ARTIST 0x825293D8: payload word at record +0 (id 475)
                break;
            case 30:
            {
                CGS_ASSERT_AT(NULL != lpEvent, "NULL != lpEvent", CGS_ARTIST_FILE, 2592);
                CGS_ASSERT_STREAM_AT(mGuiCache.mLanguage != CgsLanguage::E_LANGUAGE_INVALID,
                    "Language NOT set yet.Test later in exectution", CGS_ARTIST_FILE, 2593);
                CgsGui::GuiEventGetLanguage lLanguageEvent;
                lLanguageEvent.mLanguage = mGuiCache.mLanguage;
                lpOutput->AddGuiOutEvent(lLanguageEvent);
                break;
            }
            case 109:
                mbStartLobbyDueToPlayerJoin = true;
                break;

            case 505:
            {
                const GuiGamePausedEvent* lpPausedEvent = reinterpret_cast<const GuiGamePausedEvent*>(lpEvent);   // DWARF lpPausedEvent: the queue record is the payload (ARTIST reads it at +0)
                CGS_ASSERT_AT(lpPausedEvent, "lpPausedEvent", CGS_ARTIST_FILE, 2607);
                if (lpPausedEvent->mbGamePaused && mbProfileAutosavePending)
                    lbForceAutosave = true;
                break;
            }
            case 275:
            {
                GuiOverlayWaitFinishRequest lLeaveGameFinishEvent;
                lLeaveGameFinishEvent.Construct("CNOnlLvgGame");
                lpOutput->AddGuiOutEvent(lLeaveGameFinishEvent);
                break;
            }
            case 28:
            {
                const CgsGui::GuiEventSetLanguage* lpSetLanguageEvent =
                    reinterpret_cast<const CgsGui::GuiEventSetLanguage*>(lpEvent);   // DWARF lpSetLanguageEvent: the queue record is the payload (ARTIST reads it at +0)
                mSku.SetLanguage(lpSetLanguageEvent->meLanguage);
                mViewModule.GetLanguageManager()->UnloadStringTable();
                break;
            }
            case 593:
            {
                GuiResponseTimeDateString lResponse;
                lResponse.muRequestId = *reinterpret_cast<const u32*>(lpEvent);   // ARTIST 0x82529428: payload word at record +0 (id 593)
                CgsLanguage::LanguageManager* lpLanguageManager = mViewModule.GetLanguageManager();   // taken before the clock is read (ARTIST 0x8252942C); no other build has this arm
                CgsSystem::DateAndTime lDateTime;
                lDateTime.SetLocal(true);
                lDateTime.Update();
                char lacDate[32];
                char lacTime[32];
                lpLanguageManager->FormatDateString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacDate),
                    lDateTime.GetDay(), lDateTime.GetMonth(), lDateTime.GetYear(), 32);
                lpLanguageManager->FormatHoursAndMinutesAndSecondsString(reinterpret_cast<CgsUnicode::CgsUtf8*>(lacTime),
                    lDateTime.GetHour(), lDateTime.GetMinute(), lDateTime.GetSecond(), 32);
                CGS_ASSERT_AT(CgsUnicode::IsSingleByteOnlyUtf8String(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacDate)),   // ARTIST 0x82529480 / 0x825294BC: CgsUtf8 view of the char buffer
                    "CgsUnicode::IsSingleByteOnlyUtf8String( lacDate )", CGS_ARTIST_FILE, 2660);
                CGS_ASSERT_AT(CgsUnicode::IsSingleByteOnlyUtf8String(reinterpret_cast<const CgsUnicode::CgsUtf8*>(lacTime)),   // ARTIST 0x82529480 / 0x825294BC: CgsUtf8 view of the char buffer
                    "CgsUnicode::IsSingleByteOnlyUtf8String( lacTime )", CGS_ARTIST_FILE, 2661);
                CgsCore::SnPrintf(lResponse.macTimeDate, 32, "%s %s", lacDate, lacTime);
                lpOutput->AddGuiOutEvent(lResponse);
                break;
            }
            }
            mGuiCache.RecEvent(lpEvent, liEventType, liEventSize);
            if (liEventType == 232 || liEventType == 165 || liEventType == 211 || liEventType == 64 || liEventType == 233)
                mGuiTracker.RecEvent(lpEvent, liEventType, liEventSize);
            liEventType = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miGuiModuleEventPump);

        if (mbProfileAutosavePending == true)   // ARTIST 0x825295D0 cmplwi 1
        {
            bool lbDoSave = !mGuiCache.mbIsGamePaused &&
                mGuiCache.GetTime() > mfLastProfileAutosaveTime + 60.0f;
            if ((lbForceAutosave | lbDoSave) == true)   // ARTIST 0x82529628: or, then cmplwi 1
            {
                if (lbAutosaveImageFile == true)
                    AutosaveProfile(&lSaveImageFileInfo);
                else
                    AutosaveProfile(NULL);   // inlined with the null picture at 0x82529658
            }
        }
        else if (mGuiCache.GetProgressionProfile() && mGuiCache.GetProgressionProfile()->AreGoldCarsUnlocked() == true &&   // ARTIST 0x825296C8 cmplwi 1
            mGuiCache.GetTime() > mfLastProfileAutosaveTime + 300.0f)
            mbProfileAutosavePending = true;

        if (CheckForceFreeburnLobbyStartPreconditions() && mbStartLobbyDueToPlayerJoin)
        {
            CGS_ASSERT_AT(mScreenFlow.GetStateMachine().GetCurrentState(),
                "mScreenFlow.GetStateMachine().GetCurrentState()", CGS_ARTIST_FILE, 2737);
            if (mScreenFlow.GetStateMachine().GetCurrentState()->GetId() != CgsIDCompress("ON_GAME_ROOM"))
            {
                GuiEventRunFsm lGuiRunFsm;
                lGuiRunFsm.mFsmId = CgsIDCompress("BrnScreenFsm");
                lGuiRunFsm.mInitialStateId = CgsIDCompress("LOADING");
                lGuiRunFsm.meFlowToUse = E_GUIFLOW_SCREEN;
                mStoredGuiEvents.AddGuiEvent(lGuiRunFsm);
                lGuiRunFsm.mFsmId = CgsIDCompress("BRNEVENTFSM");
                lGuiRunFsm.meFlowToUse = E_GUIFLOW_HUD;
                lGuiRunFsm.mInitialStateId = 0;
                mStoredGuiEvents.AddGuiEvent(lGuiRunFsm);
            }
            mbStartLobbyDueToPlayerJoin = false;
        }
        GuiEventCache lCacheMessage;
        lCacheMessage.mpCachePointer = &mGuiCache;
        lpEventQueue->AddGuiEvent(lCacheMessage);
        if (mGuiCache.GetHudMessageController())
        {
            if (!mHudMessageDebugComponent.ControllerIsValid())
                mHudMessageDebugComponent.SetController(mGuiCache.GetHudMessageController());
            mHudMessageDirector.SetController(mGuiCache.GetHudMessageController());
        }

        if (mGuiModuleSerialiser.IsRecording())
        {
            BrnReplays::GuiModuleStaticLayout* lpLayout = mGuiModuleSerialiser.GetStaticLayout();
            for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
            {
                const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayer =
                    mGuiCache.GetOnlinePlayerInfo(leCar);
                if (lpPlayer)
                {
                    lpLayout->maaGamertags[lpLayout->mbFrameParity][leCar].Construct(lpPlayer->mPlayerName.GetPlayerName());
                }
            }
        }
        else if (mGuiModuleSerialiser.IsPlaying())
        {
            BrnReplays::GuiModuleStaticLayout* lpLayout = mGuiModuleSerialiser.GetStaticLayout();
            for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0; leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
            {
                if (mGuiCache.IsReplayARCRendered(leCar))
                    mGuiCache.IncrementReplayPlayerActive(lpLayout->maaGamertags[lpLayout->mbFrameParity][leCar].GetPlayerName(),
                        lpLayout->mauCarRecordsC[leCar]); // ARTIST 0x82529A48 loads all 64 bits
            }
        }

        if (mGuiCache.GetPopupController())
            mOverlayDirector.SetController(mGuiCache.GetPopupController());
        mColourCalibrationScreen.Update(lpGameDataInput, lpGameDataOutput, lpOutput,
            mGuiConfig.mpTextureAllocator);
        mGuiTracker.Update(lpOutput);
        CgsModule::LockBuffersForIO(lpViewInputBuffer);
        CGS_ASSERT_AT(&lpViewInputBuffer->GetViewStateQueue() != NULL,
            "lpViewInputBuffer->GetViewStateQueue()", CGS_ARTIST_FILE, 2885);
        mHudMessageAnalyzer.Update(lpInput->GetGuiEvents(), &lpViewInputBuffer->GetViewStateQueue());
        CgsModule::UnlockBuffersForIO(lpViewInputBuffer);
        mOverlayDirector.Update(lpInput);
        lpInput->UnlockForWrite();
        mHudMessageDirector.Update(lpModelInputBuffer);
        mDebugComponent.Update(lpInput);
        mSatNavDebugComponent.Update(lpInput);
        mGuiCacheDebugComponent.Update(lpInput);
        mScreenFlow.SetStreamingMode(mDebugComponent.GetScreenFlowStreamingMode());
        mOverlayDirector.BridgeOutEvents(lpModelInputBuffer);
        CgsModule::LockBuffersForIO(lpModelInputBuffer);
        mGuiCache.Update(lpModelInputBuffer);
        CgsModule::UnlockBuffersForIO(lpModelInputBuffer);
        unsigned long luNotificationId;
        unsigned long luNotificationParam;
        if (mhSysListenerHandle &&
            XNotifyGetNext(mhSysListenerHandle, 9, &luNotificationId, &luNotificationParam))
        {
            CGS_ASSERT_STREAM_AT(luNotificationId != 0x02000002,
                "Invite notification processed by GuiModule. This could break cross game invites\n", CGS_ARTIST_FILE, 2918);
            GuiEventSystemUIVisible lUiVisible;
            lUiVisible.muVisible = luNotificationParam != 1;
            CgsModule::LockBuffersForIO(lpModelInputBuffer);
            lpModelInputBuffer->GetEventQueueNonConst()->AddGuiEvent(lUiVisible);
            CgsModule::UnlockBuffersForIO(lpModelInputBuffer);
        }
        if (gbGuiForceSystemUIClosed || gbGuiForceSystemUIOpen)
        {
            GuiEventSystemUIVisible lUiVisible;
            if (gbGuiForceSystemUIClosed)
                lUiVisible.muVisible = 0;
            else if (gbGuiForceSystemUIOpen)
                lUiVisible.muVisible = 1;
            CgsModule::LockBuffersForIO(lpModelInputBuffer);
            lpModelInputBuffer->GetEventQueueNonConst()->AddGuiEvent(lUiVisible);
            CgsModule::UnlockBuffersForIO(lpModelInputBuffer);
            gbGuiForceSystemUIClosed = false;
            gbGuiForceSystemUIOpen = false;
        }

        CgsModule::LockBuffersForIO(lpModelInputBuffer, lpModelOutputBuffer);
        mFsmController.Update(lpModelInputBuffer, lpModelOutputBuffer);
        CgsModule::UnlockBuffersForIO(lpModelInputBuffer, lpModelOutputBuffer);
        CgsModule::LockBuffersForIO(lpModelInputBuffer, lpModelOutputBuffer);
        mGuiEffectsArbitrator.ResourceUpdate(lpModelInputBuffer, lpModelOutputBuffer);
        CgsModule::UnlockBuffersForIO(lpModelInputBuffer, lpModelOutputBuffer);
        lpInput->LockForRead();
        mGuiEffectsArbitrator.EventUpdate(luUpdateSet, lpInput, lpOutput);
        lpInput->UnlockForRead();
        CgsModule::LockBuffersForIO(lpModelOutputBuffer);
        lpModelOutputBuffer->GetLoadNotifications()->Clear();
        CgsModule::UnlockBuffersForIO(lpModelOutputBuffer);
        mSystemUserProfile.Update();
        mGuiKeyboard.Update();
        mProfileHost.Update();
        CgsGui::GuiEventQueueSmall& lProfileEventQueue = mProfileHost.GetOutEventQueue();
        if (lProfileEventQueue.GetLength())
        {
            lpOutput->AddGuiOutEvents(&lProfileEventQueue);
            lProfileEventQueue.Clear();
        }
        GuiReplayRegisterSerialiser lRegister;
        lRegister.mpSerialiser = &mGuiModuleSerialiser;
        lpOutput->AddGuiOutEvent(lRegister);
        if (lbSerialise)
        {
            if (mGuiModuleSerialiser.GetMode() == BrnReplays::BaseSerialiser::E_MODE_RESTORING)
                mGuiModuleSerialiser.SetDataRestored(true);
            else if (mGuiModuleSerialiser.IsPlaying() || mGuiModuleSerialiser.IsPreparing())
                mGuiModuleSerialiser.SetDataReady(true);
        }
        MovieManager::VideoDefinition lVideoDefinition;
        if (mMovieManager.HasFinishedPlayingVideo(&lVideoDefinition))
        {
            MovieManager::VideoDefinition lVideoFinishedEvent;
            lVideoFinishedEvent.Prepare();
            lVideoFinishedEvent.Copy(&lVideoDefinition);
            lpModelInputBuffer->LockForRead();
            CgsGui::ModelIO::InputBuffer::GuiEventInputQueue* lpNonConstEventQueue =
                const_cast<CgsGui::ModelIO::InputBuffer::GuiEventInputQueue*>(lpModelInputBuffer->GetEventQueue());   // DWARF BrnGuiModule.cpp:2845 lpNonConstEventQueue
            lpModelInputBuffer->UnlockForRead();
            CgsGui::GuiEventPlayMusicOnMenuStream lVideoSoundEvent;
            lVideoSoundEvent.mName = CgsSound::Playback::K_NULL_NAME;
            lVideoSoundEvent.mbRewardsScreenCredits = false;
            lVideoSoundEvent.mbOverrideCustomSoundtracks = false;
            lpOutput->AddGuiOutEvent(lVideoSoundEvent);
            lpNonConstEventQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lVideoFinishedEvent), 510, sizeof(lVideoFinishedEvent));   // ARTIST 0x8252A1FC AddEvent(.., 510, 48): GuiEventFinishedVideo (DWARF lVideoFinishedEvent) has no header
        }
        if (mMovieManager.IsRequestingSound(&lVideoDefinition))
        {
            CgsGui::GuiEventPlayMusicOnMenuStream lVideoSoundEvent;
            lVideoSoundEvent.mName = lVideoDefinition.mSoundStreamName;
            lVideoSoundEvent.mbRewardsScreenCredits = false;
            lVideoSoundEvent.mbOverrideCustomSoundtracks = lVideoDefinition.mbDisableCustomSoundtracks;
            lpOutput->AddGuiOutEvent(lVideoSoundEvent);
        }
        if (mAlwaysAvailableComponentsManager.Prepare(&mGuiAccessPointers))
            mAlwaysAvailableComponentsManager.UpdateTimedComponents();
        mBurnoutSkillsManager.Update();
        mFreeburnChallengeManager.Update();
        CgsGui::GuiModule::Update(lpInputBufferStack, lpOutputBufferStack, lpInput, lpOutput,
            lpModelInputBuffer, lpModelOutputBuffer, lpViewInputBuffer, lpViewOutputBuffer);
        mpOutputBuffer = NULL;
        lpOutput->UnlockForWrite();
        HandleEventsPostBaseModuleUpdate(lpOutput);
        mCustomRendererManager.Update();
        if (lbSerialise && mGuiModuleSerialiser.IsRecording())
            mGuiModuleSerialiser.Write();
        mGuiAccessPointers.SetGDMInput(NULL);
        lpInputBufferStack->DestroyIOBuffer(&lpModelInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpViewOutputBuffer);
    }

    void GuiModule::HandleEventsPostBaseModuleUpdate(
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpOutput)
    {
        lpOutput->LockForRead();

        const CgsModule::Event* lpEvent;   // set by GetFirstEvent / GetNextEvent (ARTIST has no initialising stores)
        s32 liEventSize;
        s32 liEventType = lpOutput->GetOutEventQueue()->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventType)
            {
            case 493:
            {
                const GuiEventRequestCollisionWorldEvent* lpCollisionWorldEvent =
                    reinterpret_cast<const GuiEventRequestCollisionWorldEvent*>(lpEvent);
                switch (lpCollisionWorldEvent->meEventType)
                {
                case GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_INVALIDATE:
                    CGS_ASSERT_AT(meCollisionWorldStateValidationState == E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE,
                        "meCollisionWorldStateValidationState == E_COLLISIONWORLDSTATEVALIDATIONSTATE_IDLE", CGS_ARTIST_FILE, 1729);
                    mbCollisionWorldInvalidateForNetworking = true;
                    break;

                case GuiEventRequestCollisionWorldEvent::E_COLLISON_WORLD_VALIDATE:
                    CGS_ASSERT_AT(meCollisionWorldStateValidationState == E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_NETWORKING,
                        "meCollisionWorldStateValidationState == E_COLLISIONWORLDSTATEVALIDATIONSTATE_INVALID_FOR_NETWORKING", CGS_ARTIST_FILE, 1737);
                    mbCollisionWorldValidateForNetworking = true;
                    break;

                default:
                    CGS_FAIL_AT("Invalid collsion world request output event type", CGS_ARTIST_FILE, 1745);
                    break;
                }
                break;
            }

            case 508:
            case 509:
                mMovieManager.RecvEvent(lpEvent, liEventType);
                break;

            case 514:
            case 515:
                mColourCalibrationScreen.RecvEvent(lpEvent, liEventType);
                break;

            default:
                break;
            }

            liEventType = lpOutput->GetOutEventQueue()->GetNextEvent(
                lpEvent, &lpEvent, &liEventSize);
        }

        lpOutput->UnlockForRead();
    }

    void GuiModule::EndOfFrame()
    {
        mCustomRendererManager.EndOfFrame();
    }

    void GuiModule::Render(CgsGui::ViewIO::InputBuffer* lpViewInput,
                           CgsGui::CgsGuiModuleIO::InputBuffer* lpInput,
                           RendererIO::OutputBuffer* lpRenderOutput)
    {
        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miGuiModuleRender);
        CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 3113);
        CGS_ASSERT_AT(lpRenderOutput, "lpRenderOutput", CGS_ARTIST_FILE, 3114);
        // ARTIST 0x82514730..0x82514740 tests only the debug component's render byte (+0xE7BD8); the base
        // render is the out-of-line CgsGui::GuiModule::Render (0x8285AF38, 0x82514750).
        if (mDebugComponent.IsGuiRenderingEnabled())
        {
            CgsGui::GuiModule::Render(lpViewInput, lpInput);
            UpdateAndRenderMovieManager(lpViewInput);
            mGuiEffectsArbitrator.GenerateEffectFrameEvents(lpRenderOutput);
        }
        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miGuiModuleRender);
    }

    void GuiModule::UpdateAndRenderMovieManager(CgsGui::ViewIO::InputBuffer* lpViewInput)
    {
        mMovieManager.Update();
        lpViewInput->LockForRead();
        mMovieManager.Render(lpViewInput->GetImRenderers().mpIm2dRenderBuffer);
        lpViewInput->UnlockForRead();
    }

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSMODULEUTILS
