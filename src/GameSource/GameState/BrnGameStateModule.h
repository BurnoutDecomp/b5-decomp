#pragma once

// Native ARTIST GameStateModule: member identities/positions from827E44B8 and82380388.
// Exact sizeof47610 is independently reported at823BF02C.
#include "GameSource/GameState/TakedownManager/BrnTakedownManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/MugshotManager/BrnMugshotManager.h"
#include "GameSource/GameState/PaybackManager/BrnPaybackManager.h"
#include "GameSource/GameState/InviteManager/BrnGameStateInviteManager.h"
#include "GameSource/GameState/ImageManager/BrnGameStateImageManagerBase.h"
#include "GameSource/GameState/FlybyManager/BrnGameStateOnlineFlybyManager.h"
#include "GameSource/GameState/RichPresenceManager/X360/BrnGameStateRichPresenceManagerX360.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/World/EntityModules/TrafficEntityModule/SharedIO/BrnTrafficTypeInterface.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"   // CgsGui::GuiEventQueueBase (DWARF InputBuffer::GuiEventQueue)
#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameSource/BurnoutConstants.h"
#include "SharedClasses/BrnSharedConstants.h"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Containers/CgsStack.h"

#define CGS_ARTIST_BRNGAMESTATEMODULE_H_FILE "..\\..\\..\\GameSource\\GameState/BrnGameStateModule.h"
// The same header's other spelling in ARTIST: the copies of GetOutputGuiEventQueue / IsShowtimeGameMode / IsRaceCarCrashing
// (0x823566F8..0x82356870) carry the absolute `__FILE__` (string 0x8202C128), the copies of GetPlayerActiveRaceCarIndex /
// GetPlayerGlobalRaceCarIndex / IsOnlineGameMode (0x82311570..0x823116D0) the relative one (0x8202292C): ARTIST links one COMDAT copy
// of each header member, taken from whichever unity object came first.
#define CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModule.h"
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/NetworkRoundManager/BrnNetworkRoundManager.h"
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/GameState/Progression/BrnProgressionManager.h"
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"
#include "GameSource/GameState/CarSelect/BrnCarSelectManager.h"
#include "GameSource/GameState/CarSelect/BrnOnlineCarSelectManager.h"
#include "GameSource/GameState/BrnResetPlayerDebugComponent.h"
#include "GameSource/GameState/BrnGameStateDebugComponent.h"
#include "GameSource/GameState/RoadRules/BrnRoadRulesManager.h"
#include "GameSource/World/AI/SharedIO/BrnAICarOutputInterface.h"
#include "GameSource/World/AI/Route/BrnRouteMapModuleIO.h"

#include "GameSource/GameState/Offences/BrnStuntManager.h"
#include "GameSource/GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.h"
#include "GameSource/GameState/FlybyManager/BrnGameStateOfflineFlybyManager.h"

#include "GameSource/GameState/AchievementManager/X360/BrnGameStateAchievementManagerX360.h"
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"

#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"
#include "GameSource/GameState/RumbleManager/BrnRumbleManager.h"

#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"

namespace BrnResource { struct VehicleList; struct VehicleListEntry; }

namespace BrnProgression { class Profile; }

namespace BrnGameState  { namespace GameStateModuleIO { struct OutputBuffer; } }

namespace BrnGameState  { namespace GameStateModuleIO { struct PreWorldInputBuffer; } }

namespace BrnGameState  { namespace GameStateModuleIO { struct PostWorldInputBuffer; } }

namespace BrnGameState  { namespace GameStateModuleIO { class GameEventQueue; struct StreamingCompleteEvent; } }

namespace BrnResource    { struct VehicleList; }

namespace BrnResource    { class  WheelList; }
namespace BrnTrigger     { struct TriggerData; }
namespace CgsWorld       { struct WorldMap2D; }

namespace CgsModule      { struct IOBufferStack; }

namespace CgsSystem      { struct TimerRequests; }
namespace BrnResource    { namespace GameDataIO { class AllocatorList; } }

namespace BrnGameState   { class TakedownEvent; struct TakedownManager; struct TakedownPostWorldCache; }

namespace BrnGameState   { struct MugshotManager; struct PaybackManager; }

namespace BrnGameState   { struct GameStateInviteManager; struct GameStateImageManagerBase; class OnlineFlybyManager; class RichPresenceManagerX360; }
namespace BrnTraffic     { namespace BrnTrafficIO { class TrafficTypeResponse; } }

namespace BrnPhysics     { namespace Vehicle { struct VehicleOutputInterface; } }

namespace BrnGameState
{
class GameStateModule;
namespace GameStateModuleIO
{

    CgsModule::VariableEventQueue<1536, 16>* PostWorldInput(GameStateModule* lpModule);
}

class GameStateModule : public CgsModule::ModuleSingleBuffered
{
public:
    GameStateModule();

    // ARTIST 0x82311570 (54 callers call it out of line): a streamed assert on gpcMessageBuffer at this
    // header's line 971 (`li r5,0x3CB`, file 0x8202292C).
    EActiveRaceCarIndex GetPlayerActiveRaceCarIndex()
    {
        CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                             CGS_ARTIST_BRNGAMESTATEMODULE_H_FILE, 971);
        return mePlayerActiveRaceCarIndex;
    }

    void ProcessContacts(const GameStateModuleIO::PostWorldInputBuffer* lpInput);

    bool IsOnlineGameMode();

    void CheckIfPlayerIsAtJunctionWithAnEvent(
            const GameStateModuleIO::PreWorldInputBuffer* lpInput,
            GameStateModuleIO::OutputBuffer*              lpOutput);

    void DetectModeStarts(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                          GameStateModuleIO::OutputBuffer* lpOutput);

    bool ShouldStartSnapRaceMode(bool                     lbRaceModePressed,
                                 f32                      lfGameTimestep,
                                 EGameModeStartMechanism* lpOutStartMechanism);

    void StartModeAtLights(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                           GameStateModuleIO::OutputBuffer*              lpOutput,
                           EGameModeStartMechanism                       leStartMechanism);

    void Construct() ;
    void Destruct()  ;

    virtual bool Prepare(GameStateModuleIO::OutputBuffer* lpOutputBuffer,
                 CgsModule::IOBufferStack*        lpUpdateOutputBufferStack,
                 const BrnResource::GameDataIO::AllocatorList* lpAllocatorList);
    // ARTIST vtable +0x44, 823756A8; caller supplies the output buffer.
    virtual bool Release(GameStateModuleIO::OutputBuffer* lpOutputBuffer);

    bool Prepare2(GameStateModuleIO::OutputBuffer* lpOutputBuffer);

    TriggerQueryManager*       GetTriggerQueryManager()       { return &mTriggerQueryManager; }
    const TriggerQueryManager* GetTriggerQueryManager() const { return &mTriggerQueryManager; }

    NetworkRoundManager*       GetNetworkRoundManager()       { return &mNetworkRoundManager; }

    RoadRulesManager*          GetRoadRulesManager()          { return &mRoadRulesManager; }
    const NetworkRoundManager* GetNetworkRoundManager() const { return &mNetworkRoundManager; }

    BrnProgression::ProgressionManager*       GetProgressionManager()       { return &mProgressionManager; }
    const BrnProgression::ProgressionManager* GetProgressionManager() const { return &mProgressionManager; }

    CarSelectManager*       GetCarSelectManager()       { return &mCarSelectManager; }
    const CarSelectManager* GetCarSelectManager() const { return &mCarSelectManager; }

    StreetManager*          GetStreetManager()          { return &mStreetManager; }
    MugshotManager*         GetMugshotManager()   { return (&mMugshotManager); }

    StuntManager*       GetStuntManager()       { return &mStuntManager; }
    const StuntManager* GetStuntManager() const { return &mStuntManager; }

    DriveThruManager*       GetDriveThruManager()       { return &mDriveThruManager; }
    const DriveThruManager* GetDriveThruManager() const { return &mDriveThruManager; }

    void PreWorldUpdate(CgsModule::IOBufferStack* lpInputBufferStack,
                        CgsModule::IOBufferStack* lpOutputBufferStack,
                        const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                        GameStateModuleIO::OutputBuffer* lpOutput,
                        BrnUpdateSet lUpdateSet);

    void PostWorldUpdate(CgsModule::IOBufferStack* lpUpdateInputBufferStack,
                         CgsModule::IOBufferStack* lpUpdateOutputBufferStack,
                         const GameStateModuleIO::PostWorldInputBuffer* lpPostWorldInputBuffer,
                         BrnUpdateSet lUpdateSet);

    void CopyScoringDataToOutput(GameStateModuleIO::OutputBuffer* lpOutput);

    void CacheTakedownManagerPostWorldInputData(const GameStateModuleIO::PostWorldInputBuffer* lpInput);
    void ClearTakedownRaceCarData();

    void ProcessTakedownEvents(GameStateModuleIO::GameActionQueue* lpGameActionQueue,
                               const CgsModule::EventQueue<TakedownEvent, 8>* lpTakedownEventQueue,
                               GameStateModuleIO::OutputBuffer* lpOutputBuffer);

    void SendRouteRequestAction(const GameStateModuleIO::LandmarkRouteRequestEvent* lpRouteRequestEvent,
                                GameStateModuleIO::GameActionQueue*                  lpOutputActionQueue,
                                BrnAI::RouteMapModuleIO::RequestOwner                leRequestOwner);

    void StartCrashMode(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                        GameStateModuleIO::OutputBuffer*              lpOutput);

    bool ShouldStartShowtimeMode(f32                       lfTimeStep,
                                 bool                      lbPlayerRequestedCrashMode,
                                 CgsSystem::TimerRequests* lpRequests);

    bool IsInShowtimeIntro() const;

    f32 GetShowtimeIntroSteering() const;

    void UpdateShowtimeMode(const GameStateModuleIO::PreWorldInputBuffer*       lpInput,
                            GameStateModuleIO::OutputBuffer*                    lpOutput,
                            const BrnPhysics::ContactSpy::ContactSpyInterface*  lpContacts,
                            const CgsModule::BaseEventQueue<BrnTraffic::BrnTrafficIO::TrafficTypeResponse>*
                                                                                lpResponseQueue);

    void SendVehicleImpactMessages(
        const GameStateModuleIO::VehicleImpactEvent* lpImpactEvent,
        GameStateModuleIO::GameActionQueue* lpActionQueue);

    void CheckForTailingRivals(GameStateModuleIO::OutputBuffer* lpOutput,
                               const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutput,
                               f32 lfTimeStep);

    f32  GetRivalTailingTime(s32 liRaceCarIndex) const;
    void SetRivalTailingTime(s32 liRaceCarIndex, f32 lfTime);

    bool ShouldAllowTimedTutorialTips();

    TrainingManager*       GetTrainingManager()       { return &mTrainingManager; }

    TakedownManager*       GetTakedownManager()       { return (&mTakedownManager); }
    const TakedownManager* GetTakedownManager() const { return (&mTakedownManager); }

    bool IsInTakedownCamera() const;
    const TrainingManager* GetTrainingManager() const { return &mTrainingManager; }

    CgsID FindNearestJunkyardID(Vector3 lPosition) const;

    void SendSetupPlayerCarEvent(GameStateModuleIO::GameActionQueue* lpActionQueue);

    void SendSetUpAllEventStartsMessage(GameStateModuleIO::OutputBuffer* lpOutput);

    void SendSetLandmarkRacesAction(GameStateModuleIO::GameActionQueue* lpActionQueue);

    void SendSpecificPreSetRacesModesAction(s32                              liEventType,
                                            GameStateModuleIO::OutputBuffer* lpOutput);

    void SendSetUpAllDriveThrusMessage(GameStateModuleIO::GameActionQueue* lpOutputActionQueue);

    void OnProfileLoaded(GameStateModuleIO::OutputBuffer* lpOutput,
                         GameStateModuleIO::GameActionQueue* lpOutputActionQueue);

    CgsID GetSpawnCar(const BrnProgression::Profile* lpProfile);

    s32  GetPlayerGlobalRaceCarIndex();

    bool IsRaceCarCrashing(::EActiveRaceCarIndex leRaceCarIndex);

    bool IsShowtimeGameMode();

    bool IsSimPaused(bool lbRemoveFlagsForOnline, bool lbStalled) const;   // header-inline, body after the class
    // Header-inline too (the asserts sit on this header's lines 955 .. 1039, bodies after the class).

    enum EControllerState
    {
        E_CONTROLLERSTATE_NOT_IN_GAME              = 0,
        E_CONTROLLERSTATE_CAR_SELECT               = 1,
        E_CONTROLLERSTATE_INACTIVE_GAME_MODE_STATE = 2,
        E_CONTROLLERSTATE_ACTIVE_GAME_MODE_STATE   = 3
    };

    // DWARF h:817 (body h:1173), header-inline: no ARTIST copy; PreWorldUpdate 0x823A5328 inlines it.
    bool IsControllerActive() const
    {
        return meControllerState == E_CONTROLLERSTATE_ACTIVE_GAME_MODE_STATE
            || meControllerState == E_CONTROLLERSTATE_NOT_IN_GAME;
    }

    void SetControllerState(EControllerState leControllerState) { meControllerState = leControllerState; }
    void SetActiveGameModeState()   { meControllerState = E_CONTROLLERSTATE_ACTIVE_GAME_MODE_STATE; }
    void SetInActiveGameModeState() { meControllerState = E_CONTROLLERSTATE_INACTIVE_GAME_MODE_STATE; }

    void OnModeFinish(GameStateModuleIO::OutputBuffer* lpOutputBuffer);
    void OnModeEnd(bool lbResetState);

    void CopyInputDataToPaybackManager(const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInputBuffer);

    BrnNetwork::NetworkPlayerID GetLocalPlayerNetworkID() const { return mLocalPlayerNetworkID; }

    ::EActiveRaceCarIndex GetActiveRaceCarIndex(BrnNetwork::NetworkPlayerID lPlayerID);

    BrnNetwork::NetworkPlayerID GetNetworkPlayerID(::EActiveRaceCarIndex leActiveRaceCarIndex);

    const BrnResource::VehicleList* GetVehicleList() const;

    CgsID GetOriginalCarId(CgsID lCarId);

    // Header-inline: ARTIST holds no copy and every caller forms the subobject address from this + 0x2D570 (ProcessNewRoadScore
    // 0x82349810: dd. r11, mpGameStateModule, 0x2D570 is the test of the accessor's result; the asserts spell the call).
    DeveloperChallengeManager* GetDeveloperChallengeManager() { return &mDeveloperChallengeManager; }

    CgsGui::GuiEventQueueBase<18432, 16>* GetOutputGuiEventQueue();   // DWARF h:933 InputBuffer::GuiEventQueue*

    ModeManager* GetModeManager() { return &mModeManager; }   // header-inline (DWARF h:1068)

    GameStateModuleIO::EGameModeType GetCurrentGameModeType() const;

    // DWARF h:1300, header-inline: no console copy; GameStateDebugComponent::ToggleShowtimeCallback
    // 0x823578F8 stores the flag in place.
    void ToggleShowtimeBehaviour() { mbToggleShowtimeBehaviour = true; }

    // The embedded achievement manager (+181680): every console reader adds the offset in place
    // (BurnoutSkillzManager::Construct 0x823326F4..0x823326F8), there is no symbol.
    AchievementManagerBase* GetAchievementManager() { return &mAchievementManager; }

    enum EPauseFlags
    {
        E_PAUSE_NONE                    = 0,
        E_PAUSE_STREAMING               = 1,
        E_PAUSE_PLAYER                  = 2,
        E_PAUSE_GUI_CRASHNAV            = 4,
        E_PAUSE_CONTROLLER_DISCONNECTED = 8,
        E_PAUSE_PLAYING_REPLAY          = 16,
        E_PAUSE_GUI_CARSELECT           = 32,
        E_PAUSE_GAME_TRAINING           = 64
    };

    // DWARF h:775: RequestPause(EPauseFlags lePauseModule, GameActionQueue* lpOutputActionQueue, bool lbStalled,
    // bool lbWasStalled). ARTIST hands the two bools to IsSimPaused untouched (`mr r5,r28`), which an s32 pair
    // re-normalised (`cntlzw / xori`).
    void RequestPause(EPauseFlags lePauseModule,
                      GameStateModuleIO::GameActionQueue* lpOutputActionQueue,
                      bool lbStalled, bool lbWasStalled);

    // DWARF h:1161, header-inline: no ARTIST copy; CarSelectManager::Update 0x8239C264..74 and the
    // training manager read the pause word in line (`lwzx ; cmpwi 0`).
    bool IsAnythingPaused() const { return miSimPauseFlags != 0; }

    // DWARF h:627, header-inline (no ARTIST copy).
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
        GetLastActiveRaceCarInterface() const { return &mLastActiveRaceCarInterface; }

    // DWARF h:1265 declares it with no .cpp definition (header-inline): ARTIST holds no standalone copy and
    // adjusts the module pointer by +0x3C0D0 in place at every reader (ModeManager::WriteDataToOutput 0x82337BB0,
    // HandleBurningHomeRunRunnerSwitch 0x8234CB2C ...).
    const BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface*
        GetLastGlobalRaceCarInterface() const { return &mLastGlobalRaceCarInterface; }

    // DWARF BrnGameStateModule.h:1106 `uint32_t GetNetworkRandomSeed()`: header-inline (the dump has no .cpp entry for
    // it); ARTIST reads the word at this+0x32DAC in place in ModeManager::TellGuiToShowOnlineFinalStandings 0x82329BD8.
    u32 GetNetworkRandomSeed() { return muNetworkGameRandomSeed; }

    void CheckForAllEventsBeingFound(BrnProgression::Profile* lpProfile,
                                     GameStateModuleIO::GameActionQueue* lpQueue);

    void CheckForAllEventsOfATypeFound(const BrnProgression::Profile* lpProfile,
                                       GameStateModuleIO::GameActionQueue* lpQueue,
                                       BrnProgression::RaceEventData::EModeType leModeType);

    void SetCurrentCarId(CgsID lCarId) { mCurrentCarId = lCarId; }           // DWARF :1345, header-inline
    void SetCurrentWheelId(CgsID lWheelId) { mCurrentWheelId = lWheelId; }   // DWARF :1359, header-inline
    CgsID GetCurrentCarId() const { return mCurrentCarId; }   // header-inline

    void RequestStreamingForVehicleSelection(GameStateModuleIO::GameActionQueue* lpActionQueue, CgsID lCarId);

    void GetListOfPlayerSelectableVehicles(CgsContainers::Array<CgsID, 128>& lrCars);

    void OnSpecialEventPlayerCarChange(CgsID lCarId, CgsID lWheelId,
                                       GameStateModuleIO::GameActionQueue* lpQueue, bool lbUpdateProfile);

    void OnPlayerCarChange(CgsID lCarId, CgsID lWheelId,
                           GameStateModuleIO::GameActionQueue* lpQueue, bool lbUpdateProfile);

    void SetCarUnlockAlreadyShown(CgsID lCarId);

    void RequestUnpause(EPauseFlags leUnpauseModule, GameStateModuleIO::GameActionQueue* lpOutputActionQueue);

    void WaitForStreaming(GameStateModuleIO::GameActionQueue* lpQueue);

    void FinishStreaming(GameStateModuleIO::GameActionQueue* lpQueue);

    void BridgeRumbleToInput(CgsInput::InputIO::PreWorldInputBuffer* lpInputInputBuffer,
                             const CgsSystem::TimerStatusInterface*  lpTimerStatusInterface);

    const BrnResource::WheelList* GetWheelList() const;

    CgsModule::VariableEventQueue<1536, 16>* GetDebugGameEventQueue() { return &mGameEventCarryQueue; }
    void HandleChangePlayerCarEvent(const GameStateModuleIO::ChangePlayerCarEvent* lpEvent,
                                   GameStateModuleIO::GameActionQueue* lpActions);

    const BrnTrigger::TriggerData* GetTrackTriggerData() const
    {
        return mTriggerQueryManager.GetTriggerData();
    }

    CgsWorld::WorldMap2D* GetDistrictMap();

    // DWARF h:1331, header-inline: SetupCheckpointDistricts adjusts the module by +0x3C090 in place (ARTIST 0x82329740).
    const CgsWorld::WorldMap2D* GetWorldMap2D() const { return mLastActiveRaceCarInterface.GetWorldMap2D(); }

    CgsID GetCurrentWheelId() const { return mCurrentWheelId; }   // header-inline: no ARTIST copy, +0x456E0 read in place (0x82343B34)

    bool IsModeChangeInProgress() const;

private:
    friend class GameStateDebugComponent;

    friend CgsModule::VariableEventQueue<1536, 16>* GameStateModuleIO::PostWorldInput(GameStateModule*);

    void  ApplyCarStats(CgsID lCarId, GameStateModuleIO::GameActionQueue* lpQueue);

    void  ClearData();

    void ProcessGameEvents(const GameStateModuleIO::GameEventQueue*      lpGameEventQueue,
                           GameStateModuleIO::GameActionQueue*           lpActionQueue,
                           const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                           GameStateModuleIO::OutputBuffer*              lpOutput);
    void ProcessGameEvents_Group1(s32 liEventType, const CgsModule::Event* lpEvent,
                                  GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                                  GameStateModuleIO::OutputBuffer* lpOutput);
    void ProcessGameEvents_Group2(s32 liEventType, const CgsModule::Event* lpEvent,
                                  GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                                  GameStateModuleIO::OutputBuffer* lpOutput);
    void ProcessGameEvents_Group3(s32 liEventType, const CgsModule::Event* lpEvent,
                                  GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                                  GameStateModuleIO::OutputBuffer* lpOutput);
    void ProcessGameEvents_Group4(s32 liEventType, const CgsModule::Event* lpEvent,
                                  GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                                  GameStateModuleIO::OutputBuffer* lpOutput);
    void ProcessGameEvents_Group5(s32 liEventType, const CgsModule::Event* lpEvent,
                                  GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::PreWorldInputBuffer* lpPreWorldInput,
                                  GameStateModuleIO::OutputBuffer* lpOutput);

    void ProcessStreamingCompleteEvent(const GameStateModuleIO::StreamingCompleteEvent* lpEvent,
                                       GameStateModuleIO::GameActionQueue*              lpActionQueue);
    void OnEnterOnline(GameStateModuleIO::OutputBuffer* lpOutput, GameStateModuleIO::GameActionQueue* lpActionQueue);
    void SendAllRivalryData(GameStateModuleIO::GameActionQueue* lpActionQueue);
    bool IsStreamingCompleteForAllModules();                                // DWARF h:745 / cpp:5935
    void SetModuleStreamingComplete(bool lbComplete);                       // DWARF h:748 / cpp:5959

    enum EPrepareStage
    {
        E_PREPARESTAGE_START                    = 0,
        E_PREPARESTAGE_MANAGER                  = 1,
        E_PREPARESTAGE_MODE_DATA_ACQUIRING      = 2,
        E_PREPARESTAGE_LOAD_TRIGGER_DATA        = 3,
        E_PREPARESTAGE_STUNT_MANAGER            = 4,
        E_PREPARESTAGE_REQUEST_CHALLENGE_LIST   = 5,
        E_PREPARESTAGE_RECEIVE_CHALLENGE_LIST   = 6,
        E_PREPARESTAGE_REQUEST_VEHICLE_LIST     = 7,
        E_PREPARESTAGE_RECEIVE_VEHICLE_LIST     = 8,
        E_PREPARESTAGE_REQUEST_WHEEL_LIST       = 9,
        E_PREPARESTAGE_RECEIVE_WHEEL_LIST       = 10,
        E_PREPARESTAGE_REQUEST_PLAYERCARCOLOURS = 11,
        E_PREPARESTAGE_RECEIVE_PLAYERCARCOLOURS = 12,
        E_PREPARESTAGE_MODEMANAGER              = 13,
        E_PREPARESTAGE_TAKEDOWNMANAGER          = 14,
        E_PREPARESTAGE_MUGSHOTMANAGER           = 15,
        E_PREPARESTAGE_PAYBACKMANAGER           = 16,
        E_PREPARESTAGE_INVITEMANAGER            = 17,
        E_PREPARESTAGE_FLYBYMANAGER             = 18,
        E_PREPARESTAGE_NETWORKROUNDMANAGER      = 19,
        E_PREPARESTAGE_PROGRESSION              = 20,
        E_PREPARESTAGE_RICH_PRESENCE            = 21,
        E_PREPARESTAGE_ACHIEVEMENT_MANAGER      = 22,
        E_PREPARESTAGE_STREET_MANAGER           = 23,
        E_PREPARESTAGE_IMAGE_MANAGER            = 24,
        E_PREPARESTAGE_RUMBLE_MANAGER           = 25,
        E_PREPARESTAGE_DEVELOPER_CHALLENGE_MANAGER = 26,
        E_PREPARESTAGE_ORIGINAL_DONE             = 27,
    };

    enum EPrepare2Stage
    {
        E_PREPARE2STAGE_START          = 0,
        E_PREPARE2STAGE_PROGRESSION    = 1,
        E_PREPARE2STAGE_STREET_MANAGER = 2,
        E_PREPARE2STAGE_DONE           = 3,
    };

    enum EReleaseStage
    {
        E_RELEASESTAGE_START = 0,
        E_RELEASESTAGE_DEVELOPER_CHALLENGE_MANAGER = 1,
        E_RELEASESTAGE_IMAGE_MANAGER = 2,
        E_RELEASESTAGE_STREET_MANAGER = 3,
        E_RELEASESTAGE_ACHIEVEMENT_MANAGER = 4,
        E_RELEASESTAGE_RICH_PRESENCE = 5,
        E_RELEASESTAGE_PROGRESSION = 6,
        E_RELEASESTAGE_NETWORKROUNDMANAGER = 7,
        E_RELEASESTAGE_FLYBYMANAGER = 8,
        E_RELEASESTAGE_INVITEMANAGER = 9,
        E_RELEASESTAGE_PAYBACKMANAGER = 10,
        E_RELEASESTAGE_MUGSHOTMANAGER = 11,
        E_RELEASESTAGE_TAKEDOWNMANAGER = 12,
        E_RELEASESTAGE_MODEMANAGER = 13,
        E_RELEASESTAGE_MANAGER = 14,
        E_RELEASESTAGE_DONE = 15,
    };

public:
    GameStateInviteManager*    GetGameStateInviteManager() { return (&mGameStateInviteManager); }
    GameStateImageManagerBase* GetImageManager()           { return (&mImageManager); }

    // DWARF h:1034, header-inline: PS3 inlines h:1036..1038 and ARTIST holds no standalone copy
    // (ModeManager::StartModeIntro 0x82343220..0x82343248, GetNumberOfCarsInFlyby 0x82311E48).
    FlybyManager*             GetFlybyManager()
    {
        if (IsOnlineGameMode())
            return (&mOnlineFlybyManager);
        return &mOfflineFlybyManager;
    }
    OnlineFlybyManager*        GetOnlineFlybyManager()     { return (&mOnlineFlybyManager); }
    RichPresenceManagerX360*   GetRichPresenceManager()    { return (&mRichPresenceManager); }
private:

    static const s32 KI_MAX_SIMULTANEOUS_SHOWTIME_CRASHES = 8;

public:

    void EmmPreWorldUpdate(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                          GameStateModuleIO::OutputBuffer* lpOutput,
                          const GameStateModuleIO::GameEventQueue* lpGameEvents,
                          bool lbIsOnline);

    void UpdateRoadRulesManager(GameStateModuleIO::OutputBuffer*          lpOutputBuffer,
                                const GameStateModuleIO::ControllerInput* lpControllerInput);

private:
    // Native declaration order. No PC transport/lifetime fields are stored in this object.
    EPrepareStage mePrepareStage;                                      //00228
    EPrepare2Stage mePrepare2Stage;                                    //0022C
    EReleaseStage meReleaseStage;                                      //00230
    TakedownManager mTakedownManager;                                   //00238
    MugshotManager mMugshotManager;                                     //00500
    PaybackManager mPaybackManager;                                     //00570
    GameStateInviteManager mGameStateInviteManager;                     //007F0
    ModeManager mModeManager;                                           //01020
    TriggerQueryManager mTriggerQueryManager;                           //0A550
    DriveThruManager mDriveThruManager;                                 //0ACD0
    TrainingManager mTrainingManager;                                   //0B630
    RumbleManager mRumbleManager;                                       //0B658
    NetworkRoundManager mNetworkRoundManager;                           //0B9F8
    BrnProgression::ProgressionManager mProgressionManager;              //0BB30
    RichPresenceManagerX360 mRichPresenceManager;                        //2C4D0
    AchievementManagerX360 mAchievementManager;                         //2C5B0
    RoadRulesManager mRoadRulesManager;                                 //2CD28
    CarSelectManager mCarSelectManager;                                 //2CDA0
    OnlineCarSelectManager mOnlineCarSelectManager;                     //2CE20
    StuntManager mStuntManager;                                         //2CE90
    GameStateImageManagerBase mImageManager;                            //2D4B0
    DeveloperChallengeManager mDeveloperChallengeManager;               //2D570
    OfflineFlybyManager mOfflineFlybyManager;                           //2D630
    OnlineFlybyManager mOnlineFlybyManager;                             //2D8E0
    CgsGui::GuiEventQueueBase<18432, 16> mOutputGuiEventQueue;           //2E580  DWARF h:791 InputBuffer::GuiEventQueue
    f32 mafRivalTailingTimes[7];                                        //32D90
    u32 muNetworkGameRandomSeed;                                        //32DAC
    EActiveRaceCarIndex mePlayerActiveRaceCarIndex;                     //32DB0
    s32 miPlayerGlobalRaceCarIndex;                                     //32DB4
    BrnResource::ChallengeListEntry::EFreeburnChallengeStyle meFreeburnChallengeStyle; //32DB8
    bool maRaceCarCrashing[E_ACTIVE_RACE_CAR_INDEX_COUNT];               //32DBC
    bool mbSendSetupPlayerCarPending;                                   //32DC4, original mbIsFirstUpdate
    bool mbFreeburnChallengeSelectorVisible;                           //32DC5
    CgsSystem::TimerStatusInterface mTimerStatusInterface;              //32DC8
    GameStateDebugComponent mGameStateDebugComponent;                   //32DF8
    ResetPlayerDebugComponent mResetPlayerDebugComponent;               //32EA0
    s32 miSimPauseFlags;                                                //38B60
    EControllerState meControllerState;                                 //38B64
    BrnNetwork::NetworkPlayerID mLocalPlayerNetworkID;                   //38B68
    s32 miStreamingWaitCountdown;                                       //38B6C
    bool mbWaitForStreaming;                                            //38B70
    bool mbWaitingForStreaming;                                        //38B71
    bool mbWaitingToPutPlayerInJunkyard;                               //38B72
    bool mabModuleStreamingComplete[4];                               //38B73
    GameStateModuleIO::CarSelectionChangedAction mCachedCarSelectChangedAction; //38B80
    CgsModule::EventReceiverQueue<3072, 16> mReceiverQueue;             //38BC0
    BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface mLastActiveRaceCarInterface; //397E0
    BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface mLastGlobalRaceCarInterface; //3C0D0
    CgsModule::VariableEventQueue<1536, 16> mGameEventCarryQueue;        //3CA40
    CgsModule::EventQueue<TakedownEvent, 8> mTakedownEventQueue;         //3D050
    CgsModule::EventQueue<BrnPhysics::Vehicle::RaceCarCrashEvent, 8> mRaceCarCrashEventQueue; //3D1A0
    BrnPhysics::ContactSpy::ContactSpyInterface mContactSpyInterface;   //3D3B0
    BrnPhysics::Vehicle::VehicleOutputInterface mVehicleOutputInterface; //3D3C0
    CgsModule::EventQueue<BrnTraffic::BrnTrafficIO::TrafficTypeResponse, 32> mLastTrafficTypeResponseQueue; //43FD0
    BrnAI::AIModuleIO::AICarOutputInterface mLastAICarOutputInterface;  //441E0
    BrnTraffic::LightTriggerId mLightTriggerPlayerIsAt;                 //456C8 (DWARF h:833)
    u32 muJunctionIDPlayerIsAt;                                         //456CC (DWARF h:834)
    bool mbJunctionNewlyDiscovered;                                    //456D0
    bool mbCanEnterEventAtJunction;                                    //456D1
    bool mbAtJunctionWithEvent;                                         //456D2
    CgsID mCurrentCarId;                                           //456D8
    CgsID mCurrentWheelId;                                         //456E0
    const BrnResource::VehicleList* mpVehicleList;                       //456E8
    const BrnResource::WheelList* mpWheelList;                           //456EC
    CgsResource::ResourcePtr<BrnWorld::GlobalColourPalette> mpPlayerCarColours; //456F0
    const BrnResource::ChallengeList* mpFreeburnChallengeList;           //45710
    f32 mfSnapRaceStartHoldSeconds;                                     //45714
    f32 mfTimeSpentDoingCrashStartAction;                              //45718
    f32 mfTimeSinceLastCrashMode;                                       //4571C
    f32 mfShowtimeIntroTimeLeft;                                        //45720
    f32 mfShowtimeIntroSteering;                                        //45724
    Vector3 mShowtimeIntroOriginalDirection;                            //45730
    EShowtimeBehaviour meShowtimeBehaviour;                             //45740
    s32 miShowtimePendingFrameDelay;                                   //45744
    CgsContainers::Stack<u16, KI_MAX_SIMULTANEOUS_SHOWTIME_CRASHES> mShowtimePendingTrafficIndexStack; //45748
    u16 muShowtimeRequestedTrafficIndex;                               //4575C
    bool mbShowtimeIntroHasTouchedGround;                             //4575E
    bool mbDebugLimitSnapRaceStartConditions;                          //4575F
    bool mbToggleShowtimeBehaviour;                                   //45760
    bool mbWasInShowtimeGameMode;                                      //45761
    bool mbAllowSnapRaceMode;                                          //45762
    StreetManager mStreetManager;                                      //45768
    Matrix44Affine mPlayerCarTransform;                                //47570
    u32 muDebugSigTDRegionIndex;                                       //475B0
    bool mbDrawCrashDebugText;                                         //475B4
    bool mbDrawSignatureTakedownRegionText;                            //475B5
    bool mbDebugMakeAllTakedownsSignature;                            //475B6
    u32 miPlayerMaxStatsDPadDownCount;                                //475B8
    f32 mfSimTimeStep;                                                  //475BC
    bool mbPropSystemNeedsProgression;                                //475C0
    bool mbIsUpdating;                                                  //475C1
    s32 miTriggersPostPM;                                               //475C4
    s32 miTriggersPrePM;                                                //475C8
    s32 miShowTimeUpdate;                                               //475CC
    s32 miCarSelectManagerUpdate;                                      //475D0
    s32 miGameStatePrePM;                                               //475D4
    s32 miGameStatePostPM;                                              //475D8
    s32 miTakedownPM;                                                   //475DC
    s32 miDetectModeStartsPM;                                           //475E0
    s32 miRoadRulesPM;                                                  //475E4
    s32 miDriveThrusPM;                                                 //475E8
    s32 miProcessEventsPM;                                              //475EC
    s32 miEmmUpdatePM;                                                  //475F0
    s32 miModeManagerPrePM;                                             //475F4
    s32 miModeManagerPostPM;                                            //475F8
    s32 miCopyingAndResettingPM;                                        //475FC
    s32 miProcessContactsPM;                                            //47600
    s32 miStreetManagerPM;                                             //47604

};

// DWARF BrnGameStateModule.h:1134 holds IsSimPaused's one local (luPauseFlags): the member is defined in the header, out of
// class. ARTIST keeps one standalone copy (0x82356978, called from ShouldStartSnapRaceMode, RequestPause,
// RequestUnpause, EmmPreWorldUpdate, PostWorldUpdate and PreWorldUpdate) and its callers keep their live values in
// saved registers, which a callee defined in a .cpp (whose register footprint the XDK knows) would not make them do.
// miSimPauseFlags is the bitfield of active pause reasons; when the caller asks for the online adjustment and the
// current mode is online, the reasons {2,3,5} (mask 0xFFFFFFD3, `lbStalled`) or {1,2,3,5} (mask 0xFFFFFFD1) are ignored.
inline bool GameStateModule::IsSimPaused(bool lbRemoveFlagsForOnline, bool lbStalled) const
{
    u32 luPauseFlags = miSimPauseFlags;
    if (lbRemoveFlagsForOnline)
    {
        if (mModeManager.IsOnlineGameMode())
        {
            if (lbStalled)
            {
                luPauseFlags &= ~0x2Cu;   // X360 mask 0xFFFFFFD3 -- clear bits {2,3,5} (0x823569C0)
            }
            else
            {
                luPauseFlags &= ~0x2Eu;   // X360 mask 0xFFFFFFD1 -- clear bits {1,2,3,5}
            }
        }
    }
    return luPauseFlags != 0;
}

// The next five are the header members of BrnGameStateModule.h lines 955 .. 1039 (ARTIST's asserts name those lines): each
// asserts the module is updating, through the streamed form, before its read. ARTIST keeps one out-of-line copy of each
// (GetOutputGuiEventQueue 0x823566F8, GetPlayerGlobalRaceCarIndex 0x82311620, IsOnlineGameMode 0x823116D0, IsShowtimeGameMode
// 0x823567A8, IsRaceCarCrashing 0x82356870) and inlines the rest.
inline CgsGui::GuiEventQueueBase<18432, 16>* GameStateModule::GetOutputGuiEventQueue()
{
    CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                         CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE, 955);
    return &mOutputGuiEventQueue;
}

inline s32 GameStateModule::GetPlayerGlobalRaceCarIndex()
{
    CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                         CGS_ARTIST_BRNGAMESTATEMODULE_H_FILE, 987);
    return miPlayerGlobalRaceCarIndex;
}

inline bool GameStateModule::IsOnlineGameMode()
{
    CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                         CGS_ARTIST_BRNGAMESTATEMODULE_H_FILE, 1004);
    return mModeManager.IsOnlineGameMode();
}

// ARTIST 0x82356844..0x82356860: the current game-mode type (mModeManager +0x1DB4) compared with E_MODE_OFFLINE_SHOWTIME (2)
// and E_MODE_ONLINE_SHOWTIME (16).
inline bool GameStateModule::IsShowtimeGameMode()
{
    CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                         CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE, 1019);
    const GameStateModuleIO::EGameModeType leGameModeType = mModeManager.GetCurrentGameModeType();
    return leGameModeType == GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME
        || leGameModeType == GameStateModuleIO::E_MODE_ONLINE_SHOWTIME;
}

// The two range asserts are plain-string forms on lines 1038 / 1039 (strings 0x82015010 / 0x82014FE0), after the streamed
// mbIsUpdating assert on 1037; the cached per-slot flag is read at +0x32DBC.
inline bool GameStateModule::IsRaceCarCrashing(::EActiveRaceCarIndex leRaceCarIndex)
{
    CGS_ASSERT_STREAM_AT(mbIsUpdating, "Can not use this function unless module is updating\n",
                         CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE, 1037);
    CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0",
                  CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE, 1038);
    CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                  CGS_ARTIST_BRNGAMESTATEMODULE_H_ABS_FILE, 1039);
    return maRaceCarCrashing[leRaceCarIndex];
}
}


namespace BrnGameState {
// X360 @ 0x82363698. Mark car lCarId as already-shown in the unlock sequence. The X360 resolves the
// player Profile through the embedded progression manager (GetProfile inlines to the by-value Profile
// sub-object), asserts it is non-null with the verbatim message, then forwards to
// Profile::SetCarUnlockAlreadyShown.
inline void GameStateModule::SetCarUnlockAlreadyShown(CgsID lCarId)
{
    CGS_ASSERT_AT(mProgressionManager.GetProfile(),
        "mProgressionManager.GetProfile()",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateModule.h", 1338);
    mProgressionManager.GetProfile()->SetCarUnlockAlreadyShown(lCarId);
}
}
