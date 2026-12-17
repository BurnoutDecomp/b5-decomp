#include "GameSource/Gui/Flow/Screen/BrnScreenFlow.h"

#include "GameShared/GameClasses/Core/CgsID.h"                          // CgsIDCompress
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/BrnScreenFlow.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                  // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"             // CgsMemory::LinearMalloc
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateMachine.h" // CgsGui::StateMachine
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"        // CgsGui::State
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // gpDebugPrint / gxMessageFilterFlags (PrintStateSizes)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"

// The committed screen states (REAL classes; constructed exactly as the X360 Prepare does).
#include "GameSource/Gui/Flow/Screen/States/BrnIntro.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectVehicle.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectUnlock.h"  // the real CS_UNLOCK (p0 wave; NewPoolState needs the complete type)
#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectLivery.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCarSelectOnlineEnd.h"
#include "GameSource/Gui/Flow/Screen/States/BrnScreenLoading.h"
#include "GameSource/Gui/Flow/Screen/States/BrnInGame.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavMapEvent.h" // the real CN_MAP_EVENT (p0 wave; NewPoolState needs the complete type)
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavMapMain.h"  // the real CN_MAP_MAIN (main-menu wave; NewPoolState needs the complete type)
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavStats.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavSettings.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavProfile.h"   // the real CN_PROFILE (NewPoolState needs the complete type)
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavOptions.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavAccountManagement.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavTrax.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCredits.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavColourCalibrate.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavDriverDetails.h"
#include "GameSource/Gui/Flow/Screen/States/BrnCrashNavEnterOnlineMod.h"
#include "GameSource/Gui/Flow/Screen/States/BrnPauseScreen.h"
#include "GameSource/Gui/Flow/Screen/States/BrnVideo.h"
#include "GameSource/Gui/Flow/Screen/States/BrnImageGallery.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePlay.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineCustomMatch.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineCreateFreeburn.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineSelectRoute.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineGameOptions.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineGameOptionsSummary.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineScoreboards.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineStats.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineQuickMatch.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineGameRoomPlayerInfo.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineNews.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineRivals.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineQuickCustomCreate.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineFBurnQuickCustomCreate.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineViewChallenges.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineLoading.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePause.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineMarkMan.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePreEvent.h"
#include "GameSource/Gui/Flow/Screen/States/OnlineYouWin.h"
#include "GameSource/Gui/Flow/Screen/States/BrnGenericForwardState.h"
#include "GameSource/Gui/Flow/Screen/States/BrnReplayLoading.h"
#include "GameSource/Gui/Flow/Screen/States/BrnReplayMain.h"
#include "GameSource/Gui/Flow/Screen/States/BrnReplayOutro.h"
#include "GameSource/Gui/Flow/Screen/States/BrnNull.h"
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineTeamSelection.h"
#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayClips.h"
#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayClipsOnline.h"
#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayOptions.h"
#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayIntro.h"
#include "GameSource/Gui/Flow/Screen/States/Replays/BrnReplayCredits.h"
#include "GameSource/Gui/Flow/Screen/States/BrnBrnDebug.h"
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnOfflineInstantResults.h"
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnCompletedGame.h"
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnOfflineRivalShutdown.h"
#include "GameSource/Gui/Flow/PostEvent/States/Offline/BrnOfflineTrophyCarUnlock.h"
#include "GameSource/Gui/Flow/PostEvent/States/Online/BrnOnlineInstantResults.h"
#include "GameSource/Gui/Flow/PostEvent/States/Showtime/BrnShowtimeInstantResults.h"

// ===========================================================================
//  BrnGui::BrnScreenFlow -- reconstructed from BURNOUT_X360_ARTIST.XEX. The screen flow owns
//  the 61-state front-end pool and installs it into the embedded CgsGui::StateMachine; the
//  BRNSCREENFSM Lua script the GuiFsmController loads (PrepareLua) then SetState()s the
//  matching script id (NULL, INTRO, CS_VEHICLE, ...).
//
//  Prepare @0x82523E50 (this TU) -- the BrnHudFlow/BrnOverlayFlow idiom: the inlined
//  BrnBaseFlow::Prepare (EventObserver::Prepare + StateMachine::SetStateInterface, de-inlined
//  back to the base call), the PrintStateSizes virtual dispatch (vtbl +0x18 @0x82523E94),
//  then sixty-one LinearMalloc carve-outs -- each placement-constructed (the X360 inlines the
//  trivial ctors as vtable stores; the C++ default ctors reproduce them) -- the gathered
//  61-slot state table, the per-slot null assert (BrnScreenFlow.cpp:227), one
//  Construct(CgsIDCompress(script id), &state machine) per state (vtbl +0x18; CN_PROFILE's is
//  the DIRECT wider CrashNavProfile::Construct(id, fsm, ProfileManager&)), and one
//  SetStates(..., 61).
// ===========================================================================

namespace BrnGui
{
// BrnScreenFlow.cpp:42 (DWARF) -- tail-chains BrnBaseFlow::Construct (the GUI cache passes
// straight through; the X360 emitted no TU-local copy -- ICF with BrnHudFlow @0x824F1E78).
void BrnScreenFlow::Construct(GuiCache* lpGuiCache)
{
    BrnBaseFlow::Construct(lpGuiCache);
}

// ARTIST 0x82508F50 wraps BrnBaseFlow::Update in the screen-flow CPU monitor.
void BrnScreenFlow::Update()
{
    // ARTIST GuiPerfmons::Initialise stores the screen flow monitor at 0x82F27654.
    CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miScreenUpdate);
    BrnBaseFlow::Update();
    CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miScreenUpdate);
}

// BrnScreenFlow.h:226 (DWARF: declared with an inline header body; the X360 emitted no
// out-of-line copy, so the body is reconstructed from the declaration + the enter-online
// state pair). Out-of-line on PC because the header only forward-declares the state types.
bool BrnScreenFlow::IsInEnterOnlineState()
{
    CgsGui::State* lpCurrentState = GetStateMachine().GetCurrentState();
    return lpCurrentState == static_cast<CgsGui::State*>(mpStateCrashNavEnterOnlineFull)
        || lpCurrentState == static_cast<CgsGui::State*>(mpStateCrashNavEnterOnlineNoTitle);
}

// ARTIST BrnScreenFlow: a rule, the flow name, a rule, one PrintSingleSize line per pool state in build order,
// a rule, the "TOTAL : " line, a rule; each rule / title / total line is gated on message filter bit 0.
void BrnScreenFlow::PrintStateSizes()
{
    const char* const KAC_RULE = "-------------------------------\n";
    s32 liTotalSize = 0;

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "BrnScreenFlow\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;

    PrintSingleSize("NullState",                    sizeof(NullState), &liTotalSize);
    PrintSingleSize("Intro",                        sizeof(Intro), &liTotalSize);
    PrintSingleSize("CarSelectVehicle",             sizeof(CarSelectVehicle), &liTotalSize);
    PrintSingleSize("CarSelectLivery",              sizeof(CarSelectLivery), &liTotalSize);
    PrintSingleSize("CarSelectUnlock",              sizeof(CarSelectUnlock), &liTotalSize);
    PrintSingleSize("CarSelectOnlineEnd",           sizeof(CarSelectOnlineEnd), &liTotalSize);
    PrintSingleSize("ScreenLoading",                sizeof(ScreenLoading), &liTotalSize);
    PrintSingleSize("InGame",                       sizeof(InGame), &liTotalSize);
    PrintSingleSize("CrashNavMapEvent",             sizeof(CrashNavMapEvent), &liTotalSize);
    PrintSingleSize("CrashNavMapMain",              sizeof(CrashNavMapMain), &liTotalSize);
    PrintSingleSize("CrashNavStats",                sizeof(CrashNavStats), &liTotalSize);
    PrintSingleSize("CrashNavSettings",             sizeof(CrashNavSettings), &liTotalSize);
    PrintSingleSize("CrashNavProfile",              sizeof(CrashNavProfile), &liTotalSize);
    PrintSingleSize("CrashNavOptions",              sizeof(CrashNavOptions), &liTotalSize);
    PrintSingleSize("CrashNavAccountManagement",    sizeof(CrashNavAccountManagement), &liTotalSize);
    PrintSingleSize("CrashNavTrax",                 sizeof(CrashNavTrax), &liTotalSize);
    PrintSingleSize("Credits",                      sizeof(Credits), &liTotalSize);
    PrintSingleSize("CrashNavColourCalibrate",      sizeof(CrashNavColourCalibrate), &liTotalSize);
    PrintSingleSize("CrashNavDriverDetails",        sizeof(CrashNavDriverDetails), &liTotalSize);
    PrintSingleSize("CrashNavEnterOnlineFull",      sizeof(CrashNavEnterOnlineFull), &liTotalSize);
    PrintSingleSize("CrashNavEnterOnlineNoTitle",   sizeof(CrashNavEnterOnlineNoTitle), &liTotalSize);
    PrintSingleSize("PauseScreen",                  sizeof(PauseScreen), &liTotalSize);
    PrintSingleSize("Video",                        sizeof(Video), &liTotalSize);
    PrintSingleSize("ImageGalleryState",            sizeof(ImageGalleryState), &liTotalSize);
    PrintSingleSize("OnlinePlay",                   sizeof(OnlinePlay), &liTotalSize);
    PrintSingleSize("OnlineGameRoomPlayerInfo",     sizeof(OnlineGameRoomPlayerInfo), &liTotalSize);
    PrintSingleSize("OnlineCustomMatch",            sizeof(OnlineCustomMatch), &liTotalSize);
    PrintSingleSize("OnlineCreateFreeburn",         sizeof(OnlineCreateFreeburn), &liTotalSize);
    PrintSingleSize("OnlineSelectRoute",            sizeof(OnlineSelectRoute), &liTotalSize);
    PrintSingleSize("OnlineGameOptions",            sizeof(OnlineGameOptions), &liTotalSize);
    PrintSingleSize("OnlineGameOptionsSummary",     sizeof(OnlineGameOptionsSummary), &liTotalSize);
    PrintSingleSize("OnlineScoreboards",            sizeof(OnlineScoreboards), &liTotalSize);
    PrintSingleSize("OnlineStats",                  sizeof(OnlineStats), &liTotalSize);
    PrintSingleSize("OnlineQuickMatch",             sizeof(OnlineQuickMatch), &liTotalSize);
    PrintSingleSize("OnlineNews",                   sizeof(OnlineNews), &liTotalSize);
    PrintSingleSize("OnlineRivals",                 sizeof(OnlineRivals), &liTotalSize);
    PrintSingleSize("OnlineQuickCustomCreate",      sizeof(OnlineQuickCustomCreate), &liTotalSize);
    PrintSingleSize("OnlineFBurnQuickCustomCreate", sizeof(OnlineFBurnQuickCustomCreate), &liTotalSize);
    PrintSingleSize("OnlineViewChallenges",         sizeof(OnlineViewChallenges), &liTotalSize);
    PrintSingleSize("OnlineLoading",                sizeof(OnlineLoading), &liTotalSize);
    PrintSingleSize("OnlinePause",                  sizeof(OnlinePause), &liTotalSize);
    PrintSingleSize("OnlineMarkMan",                sizeof(OnlineMarkMan), &liTotalSize);
    PrintSingleSize("OnlinePreEvent",               sizeof(OnlinePreEvent), &liTotalSize);
    PrintSingleSize("InstantResultsState",          sizeof(InstantResultsState), &liTotalSize);
    PrintSingleSize("CompletedGameState",           sizeof(CompletedGame), &liTotalSize);
    PrintSingleSize("OfflineRivalShutdown",         sizeof(OfflineRivalShutdown), &liTotalSize);
    PrintSingleSize("OfflineTrophyCarUnlock",       sizeof(OfflineTrophyCarUnlock), &liTotalSize);
    PrintSingleSize("OnlineInstantResultsState",    sizeof(OnlineInstantResultsState), &liTotalSize);
    PrintSingleSize("OnlineYouWin",                 sizeof(OnlineYouWin), &liTotalSize);
    PrintSingleSize("OnlineTeamSelection",          sizeof(OnlineTeamSelection), &liTotalSize);
    PrintSingleSize("ShowtimeInstantResultsState",  sizeof(ShowtimeInstantResultsState), &liTotalSize);
    PrintSingleSize("GenericForwardState",          sizeof(GenericForwardState), &liTotalSize);
    PrintSingleSize("ReplayClips",                  sizeof(ReplayClips), &liTotalSize);
    PrintSingleSize("ReplayClipsOnline",            sizeof(ReplayClipsOnline), &liTotalSize);
    PrintSingleSize("ReplayOptions",                sizeof(ReplayOptions), &liTotalSize);
    PrintSingleSize("ReplayLoading",                sizeof(ReplayLoading), &liTotalSize);
    // ARTIST 0x824F2150 prints sizeof(ReplayMain) (1096) for ReplayIntro as well: Prepare allocates
    // ReplayIntro as a 72-byte block (0x82523E50), which is what its layout gives.
    PrintSingleSize("ReplayIntro",                  sizeof(ReplayMain), &liTotalSize);
    PrintSingleSize("ReplayMain",                   sizeof(ReplayMain), &liTotalSize);
    PrintSingleSize("ReplayOutro",                  sizeof(ReplayOutro), &liTotalSize);
    PrintSingleSize("ReplayCredits",                sizeof(ReplayCredits), &liTotalSize);
    PrintSingleSize("BrnDebug",                     sizeof(BrnDebug), &liTotalSize);

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "TOTAL : " << liTotalSize << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
}

// @ 0x82523E50 -- base prepare, the PrintStateSizes dispatch, then build + install the
// 61-state screen pool.
bool BrnScreenFlow::Prepare(CgsGui::GuiAccessPointers* lpAccessPointers,
                            rw::IResourceAllocator* lpAllocator,
                            CgsMemory::LinearMalloc* lpLinearMalloc,
                            ProfileManager& lrProfileManager)
{
    // Base flow prepare (the X360 inlines it: EventObserver::Prepare + the state machine's
    // SetStateInterface), then the state-size dev dump (vtbl +0x18 dispatch @0x82523E94).
    BrnBaseFlow::Prepare(lpAccessPointers, lpAllocator);
    PrintStateSizes();

    CgsGui::StateMachine& lStateMachine = GetStateMachine();

    // Allocate the 61 states (X360 build order -- note CS_VEHICLE before CS_UNLOCK and
    // ON_PRE_EVENT before ON_MARK_MAN, exactly as the X360 Prepare interleaves them).
    mpStateNull                       = new (*lpLinearMalloc) NullState;
    mpStateIntro                      = new (*lpLinearMalloc) Intro;
    mpStateCarSelectVehicle           = new (*lpLinearMalloc) CarSelectVehicle;
    mpStateCarSelectUnlock            = new (*lpLinearMalloc) CarSelectUnlock;
    mpStateCarSelectLivery            = new (*lpLinearMalloc) CarSelectLivery;
    mpStateCarSelectOnlineEnd         = new (*lpLinearMalloc) CarSelectOnlineEnd;
    mpStateLoading                    = new (*lpLinearMalloc) ScreenLoading;
    mpStateInGame                     = new (*lpLinearMalloc) InGame;
    mpStateCrashNavMapEvent           = new (*lpLinearMalloc) CrashNavMapEvent;
    mpStateCrashNavMapMain            = new (*lpLinearMalloc) CrashNavMapMain;
    mpStateCrashNavStats              = new (*lpLinearMalloc) CrashNavStats;
    mpStateCrashNavSettings           = new (*lpLinearMalloc) CrashNavSettings;
    mpStateCrashNavProfile            = new (*lpLinearMalloc) CrashNavProfile;
    mpStateCrashNavOptions            = new (*lpLinearMalloc) CrashNavOptions;
    mpStateCrashNavAccountManagement  = new (*lpLinearMalloc) CrashNavAccountManagement;
    mpStateCrashNavTrax               = new (*lpLinearMalloc) CrashNavTrax;
    mpStateCredits                    = new (*lpLinearMalloc) Credits;
    mpStateColourCalibration          = new (*lpLinearMalloc) CrashNavColourCalibrate;
    mpStateDriverDetails              = new (*lpLinearMalloc) CrashNavDriverDetails;
    mpStateCrashNavEnterOnlineFull    = new (*lpLinearMalloc) CrashNavEnterOnlineFull;
    mpStateCrashNavEnterOnlineNoTitle = new (*lpLinearMalloc) CrashNavEnterOnlineNoTitle;
    mpStatePause                      = new (*lpLinearMalloc) PauseScreen;
    mpStateVideo                      = new (*lpLinearMalloc) Video;
    mpStateImageGallery               = new (*lpLinearMalloc) ImageGalleryState;
    mpStateOnlinePlay                 = new (*lpLinearMalloc) OnlinePlay;
    mpStateOnlineGameRoom             = new (*lpLinearMalloc) OnlineGameRoomPlayerInfo;
    mpStateOnlineCustomMatch          = new (*lpLinearMalloc) OnlineCustomMatch;
    mpStateOnlineCreateFreeburn       = new (*lpLinearMalloc) OnlineCreateFreeburn;
    mpStateOnlineSelectRoute          = new (*lpLinearMalloc) OnlineSelectRoute;
    mpStateOnlineGameOptions          = new (*lpLinearMalloc) OnlineGameOptions;
    mpStateOnlineGameOptionsSummary   = new (*lpLinearMalloc) OnlineGameOptionsSummary;
    mpStateOnlineScoreboards          = new (*lpLinearMalloc) OnlineScoreboards;
    mpStateOnlineStats                = new (*lpLinearMalloc) OnlineStats;
    mpStateOnlineQuickMatch           = new (*lpLinearMalloc) OnlineQuickMatch;
    mpStateOnlineNews                 = new (*lpLinearMalloc) OnlineNews;
    mpStateOnlineRivals               = new (*lpLinearMalloc) OnlineRivals;
    mpStateOnlineTeamSelection        = new (*lpLinearMalloc) OnlineTeamSelection;
    mpStateOnlineQuickCustomCreate    = new (*lpLinearMalloc) OnlineQuickCustomCreate;
    mpStateOnlineFBurnQuickCustCreate = new (*lpLinearMalloc) OnlineFBurnQuickCustomCreate;
    mpStateOnlineViewChallenges       = new (*lpLinearMalloc) OnlineViewChallenges;
    mpStateOnlineLoading              = new (*lpLinearMalloc) OnlineLoading;
    mpStateOnlinePause                = new (*lpLinearMalloc) OnlinePause;
    mpStateOnlinePreEvent             = new (*lpLinearMalloc) OnlinePreEvent;
    mpStateOnlineMarkMan              = new (*lpLinearMalloc) OnlineMarkMan;
    mpStateOfflineInstantResults      = new (*lpLinearMalloc) InstantResultsState;
    mpStateOfflineCompletedGame       = new (*lpLinearMalloc) CompletedGame;
    mpStateOfflineRivalShutdown       = new (*lpLinearMalloc) OfflineRivalShutdown;
    mpStateOfflineTrophyCarUnlock     = new (*lpLinearMalloc) OfflineTrophyCarUnlock;
    mpStateOnlineInstantResults       = new (*lpLinearMalloc) OnlineInstantResultsState;
    mpStateOnlineYouWin               = new (*lpLinearMalloc) OnlineYouWin;
    mpStateShowtimeInstantResults     = new (*lpLinearMalloc) ShowtimeInstantResultsState;
    mpStateGenericForward             = new (*lpLinearMalloc) GenericForwardState;
    mpStateReplayClips                = new (*lpLinearMalloc) ReplayClips;
    mpStateReplayClipsOnline          = new (*lpLinearMalloc) ReplayClipsOnline;
    mpStateReplayOptions              = new (*lpLinearMalloc) ReplayOptions;
    mpStateReplayLoading              = new (*lpLinearMalloc) ReplayLoading;
    mpStateReplayIntro                = new (*lpLinearMalloc) ReplayIntro;
    mpStateReplayMain                 = new (*lpLinearMalloc) ReplayMain;
    mpStateReplayOutro                = new (*lpLinearMalloc) ReplayOutro;
    mpStateReplayCredits              = new (*lpLinearMalloc) ReplayCredits;
    mpStateDebug                      = new (*lpLinearMalloc) BrnDebug;

    // Gather into the table the state machine installs (the X360 v332 stack table -- its
    // order differs from both the member and the construction order: CS_VEHICLE before
    // CS_UNLOCK, INGAME before LOADING, and the post-event block interleaved).
    CgsGui::State* lapStates[KI_NUM_SCREEN_STATES];
    lapStates[0]  = mpStateNull;
    lapStates[1]  = mpStateIntro;
    lapStates[2]  = mpStateCarSelectVehicle;
    lapStates[3]  = mpStateCarSelectUnlock;
    lapStates[4]  = mpStateCarSelectLivery;
    lapStates[5]  = mpStateCarSelectOnlineEnd;
    lapStates[6]  = mpStateInGame;
    lapStates[7]  = mpStateLoading;
    lapStates[8]  = mpStateCrashNavMapEvent;
    lapStates[9]  = mpStateCrashNavMapMain;
    lapStates[10] = mpStateCrashNavStats;
    lapStates[11] = mpStateCrashNavSettings;
    lapStates[12] = mpStateCrashNavProfile;
    lapStates[13] = mpStateCrashNavOptions;
    lapStates[14] = mpStateCrashNavAccountManagement;
    lapStates[15] = mpStateCrashNavTrax;
    lapStates[16] = mpStateCredits;
    lapStates[17] = mpStateColourCalibration;
    lapStates[18] = mpStateDriverDetails;
    lapStates[19] = mpStateCrashNavEnterOnlineFull;
    lapStates[20] = mpStateCrashNavEnterOnlineNoTitle;
    lapStates[21] = mpStatePause;
    lapStates[22] = mpStateVideo;
    lapStates[23] = mpStateImageGallery;
    lapStates[24] = mpStateOnlinePlay;
    lapStates[25] = mpStateOnlineGameRoom;
    lapStates[26] = mpStateOnlineCustomMatch;
    lapStates[27] = mpStateOnlineCreateFreeburn;
    lapStates[28] = mpStateOnlineSelectRoute;
    lapStates[29] = mpStateOnlineGameOptions;
    lapStates[30] = mpStateOnlineGameOptionsSummary;
    lapStates[31] = mpStateOnlineScoreboards;
    lapStates[32] = mpStateOnlineStats;
    lapStates[33] = mpStateOnlineQuickMatch;
    lapStates[34] = mpStateOnlineNews;
    lapStates[35] = mpStateOnlineRivals;
    lapStates[36] = mpStateOnlineTeamSelection;
    lapStates[37] = mpStateOnlineQuickCustomCreate;
    lapStates[38] = mpStateOnlineFBurnQuickCustCreate;
    lapStates[39] = mpStateOnlineViewChallenges;
    lapStates[40] = mpStateOnlineLoading;
    lapStates[41] = mpStateOnlinePause;
    lapStates[42] = mpStateOnlinePreEvent;
    lapStates[43] = mpStateOnlineMarkMan;
    lapStates[44] = mpStateOfflineInstantResults;
    lapStates[45] = mpStateOnlineInstantResults;
    lapStates[46] = mpStateOnlineYouWin;
    lapStates[47] = mpStateShowtimeInstantResults;
    lapStates[48] = mpStateOfflineCompletedGame;
    lapStates[49] = mpStateOfflineRivalShutdown;
    lapStates[50] = mpStateOfflineTrophyCarUnlock;
    lapStates[51] = mpStateGenericForward;
    lapStates[52] = mpStateReplayClips;
    lapStates[53] = mpStateReplayClipsOnline;
    lapStates[54] = mpStateReplayOptions;
    lapStates[55] = mpStateReplayLoading;
    lapStates[56] = mpStateReplayIntro;
    lapStates[57] = mpStateReplayMain;
    lapStates[58] = mpStateReplayOutro;
    lapStates[59] = mpStateReplayCredits;
    lapStates[60] = mpStateDebug;

    // BrnScreenFlow.cpp:227 -- the X360 walks the gathered table before registering and
    // asserts on every null slot ("Invalid state pointer in state list: " << index).
    for (s32 li = 0; li < KI_NUM_SCREEN_STATES; ++li)
        CGS_ASSERT_STREAM_AT(lapStates[li] != 0, "Invalid state pointer in state list: " << li << "\n", CGS_ARTIST_FILE, 227);

    // Construct each state with its script-id name + the owning state machine (the X360
    // dispatches ScriptedState::Construct virtually, vtbl +0x18 -- in the X360 registration
    // order, which interleaves CS_UNLOCK back before CS_VEHICLE). CN_PROFILE alone goes
    // through the DIRECT wider CrashNavProfile::Construct that threads the profile manager.
    mpStateNull->Construct(CgsIDCompress("NULL"), &lStateMachine);
    mpStateIntro->Construct(CgsIDCompress("INTRO"), &lStateMachine);
    mpStateCarSelectUnlock->Construct(CgsIDCompress("CS_UNLOCK"), &lStateMachine);
    mpStateCarSelectVehicle->Construct(CgsIDCompress("CS_VEHICLE"), &lStateMachine);
    mpStateCarSelectLivery->Construct(CgsIDCompress("CS_LIVERY"), &lStateMachine);
    mpStateCarSelectOnlineEnd->Construct(CgsIDCompress("CS_ON_END"), &lStateMachine);
    mpStateLoading->Construct(CgsIDCompress("LOADING"), &lStateMachine);
    mpStateInGame->Construct(CgsIDCompress("INGAME"), &lStateMachine);
    mpStateCrashNavMapEvent->Construct(CgsIDCompress("CN_MAP_EVENT"), &lStateMachine);
    mpStateCrashNavMapMain->Construct(CgsIDCompress("CN_MAP_MAIN"), &lStateMachine);
    mpStateCrashNavStats->Construct(CgsIDCompress("CN_STATS"), &lStateMachine);
    mpStateCrashNavSettings->Construct(CgsIDCompress("CN_SETTINGS"), &lStateMachine);
    mpStateCrashNavProfile->Construct(CgsIDCompress("CN_PROFILE"), &lStateMachine,
                                      lrProfileManager);
    mpStateCrashNavOptions->Construct(CgsIDCompress("CN_OPTIONS"), &lStateMachine);
    mpStateCrashNavAccountManagement->Construct(CgsIDCompress("CN_ACCT_MAN"), &lStateMachine);
    mpStateCrashNavTrax->Construct(CgsIDCompress("CN_TRAX"), &lStateMachine);
    mpStateCredits->Construct(CgsIDCompress("CN_CREDITS"), &lStateMachine);
    mpStateColourCalibration->Construct(CgsIDCompress("CN_COLOUR"), &lStateMachine);
    mpStateDriverDetails->Construct(CgsIDCompress("CN_D_DETAIL"), &lStateMachine);
    mpStateCrashNavEnterOnlineFull->Construct(CgsIDCompress("CN_ENTER_ON"), &lStateMachine);
    mpStateCrashNavEnterOnlineNoTitle->Construct(CgsIDCompress("CN_ENTER_ONT"), &lStateMachine);
    mpStatePause->Construct(CgsIDCompress("PAUSED"), &lStateMachine);
    mpStateVideo->Construct(CgsIDCompress("FMV_VIDEO"), &lStateMachine);
    mpStateImageGallery->Construct(CgsIDCompress("ON_IMG_GAL"), &lStateMachine);
    mpStateOnlinePlay->Construct(CgsIDCompress("ON_PLAY"), &lStateMachine);
    mpStateOnlineGameRoom->Construct(CgsIDCompress("ON_GAME_ROOM"), &lStateMachine);
    mpStateOnlineCustomMatch->Construct(CgsIDCompress("ON_CUST_MAT"), &lStateMachine);
    mpStateOnlineCreateFreeburn->Construct(CgsIDCompress("ON_CREATE_FB"), &lStateMachine);
    mpStateOnlineSelectRoute->Construct(CgsIDCompress("ON_SEL_ROUTE"), &lStateMachine);
    mpStateOnlineGameOptions->Construct(CgsIDCompress("ON_GAME_OPT"), &lStateMachine);
    mpStateOnlineGameOptionsSummary->Construct(CgsIDCompress("ON_GAME_SUM"), &lStateMachine);
    mpStateOnlineScoreboards->Construct(CgsIDCompress("ON_SCOREB"), &lStateMachine);
    mpStateOnlineStats->Construct(CgsIDCompress("ON_STATS"), &lStateMachine);
    mpStateOnlineQuickMatch->Construct(CgsIDCompress("ON_QWK_MAT"), &lStateMachine);
    mpStateOnlineNews->Construct(CgsIDCompress("ON_NEWS"), &lStateMachine);
    mpStateOnlineRivals->Construct(CgsIDCompress("ON_RIVALS"), &lStateMachine);
    mpStateOnlineTeamSelection->Construct(CgsIDCompress("ON_TEAMS"), &lStateMachine);
    mpStateOnlineQuickCustomCreate->Construct(CgsIDCompress("ON_QK_CST_CR"), &lStateMachine);
    mpStateOnlineFBurnQuickCustCreate->Construct(CgsIDCompress("ON_FB_QKCTCR"), &lStateMachine);
    mpStateOnlineViewChallenges->Construct(CgsIDCompress("ON_VIW_CHL"), &lStateMachine);
    mpStateOnlineLoading->Construct(CgsIDCompress("ON_LOADING"), &lStateMachine);
    mpStateOnlinePause->Construct(CgsIDCompress("ON_PAUSE"), &lStateMachine);
    mpStateOnlinePreEvent->Construct(CgsIDCompress("ON_PRE_EVENT"), &lStateMachine);
    mpStateOnlineMarkMan->Construct(CgsIDCompress("ON_MARK_MAN"), &lStateMachine);
    mpStateOfflineInstantResults->Construct(CgsIDCompress("POST_INST"), &lStateMachine);
    mpStateOfflineCompletedGame->Construct(CgsIDCompress("PE_COMPLETED"), &lStateMachine);
    mpStateOfflineRivalShutdown->Construct(CgsIDCompress("POST_RIVAL"), &lStateMachine);
    mpStateOfflineTrophyCarUnlock->Construct(CgsIDCompress("TRPHY_UNLOCK"), &lStateMachine);
    mpStateOnlineInstantResults->Construct(CgsIDCompress("POST_ON_IR"), &lStateMachine);
    mpStateOnlineYouWin->Construct(CgsIDCompress("ON_YOU_WIN"), &lStateMachine);
    mpStateShowtimeInstantResults->Construct(CgsIDCompress("POST_ST_IR"), &lStateMachine);
    mpStateGenericForward->Construct(CgsIDCompress("GEN_FORWARD"), &lStateMachine);
    mpStateReplayClips->Construct(CgsIDCompress("RE_CLIPS"), &lStateMachine);
    mpStateReplayClipsOnline->Construct(CgsIDCompress("RE_CLIPS_ON"), &lStateMachine);
    mpStateReplayOptions->Construct(CgsIDCompress("RE_OPTIONS"), &lStateMachine);
    mpStateReplayLoading->Construct(CgsIDCompress("RE_LOADING"), &lStateMachine);
    mpStateReplayIntro->Construct(CgsIDCompress("RE_INTRO"), &lStateMachine);
    mpStateReplayMain->Construct(CgsIDCompress("RE_MAIN"), &lStateMachine);
    mpStateReplayOutro->Construct(CgsIDCompress("RE_OUT"), &lStateMachine);
    mpStateReplayCredits->Construct(CgsIDCompress("RE_CREDITS"), &lStateMachine);
    mpStateDebug->Construct(CgsIDCompress("DEBUG"), &lStateMachine);

    lStateMachine.SetStates(lapStates, KI_NUM_SCREEN_STATES);
    return true;
}

} // namespace BrnGui
