#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/BrnGameModule.cpp"
#include <xtl.h>
#include "GameShared/GameClasses/Development/PerfMon/Gpu/CgsPerfMonGpu.h"
#ifdef AddMonitor
#undef AddMonitor
#endif
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "GameSource/Gui/Events/BrnGuiPFXEvents.h"                     // BrnGui::GuiPFXHookEnumeration (case 501 size pin)
#include "GameShared/GameClasses/Containers/CgsArray.h"
#include "GameSource/Game/BrnGameModule.hpp"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"   // CgsCore::MemCpy
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.h"   // sizeof (CheckClassSizes)
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"   // ARTIST 0x82CD0780..0x82CD0788
#include "SDKs/RenderEngineClub/MAIN/components/src/device.h"
#include "GameSource/Input/GameInputActions.h" // E_GAMEINPUTACTIONS_START (X360 action slot 8)
#include "GameSource/Resource/BrnResourceAllocator.h"
#include "GameShared/GameClasses/Development/AssertSystem/CgsAssertManager.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CgsDev::Assert
#include "SDKs/EA/GameTalk/GameTalk.h"               // EA::GameTalk::GameTalkMessage (RenderMetricsMessageHandler)
#include "GameSource/Gui/BrnGuiPerfmons.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"      // BrnGui::GuiAudioTriggerEvent (GUI-out event 201) + GuiEventProgressionProfileData (350)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h" // BrnGui::GuiEventSetPlayer0ControllerPort (event 143, DoUpdate_GUI's lEvent)
#include "GameSource/Gui/CustomRenderer/Renderers/BrnProgressBarRenderer.h" // BrnGui::GuiEventRenderProgressBar (event 225, DoUpdate_GUI's lRenderProgressBarEvent)
#include "GameSource/Game/GameBridgeGameStateToX.h"  // BrnGame::BridgeGameStateToGui_EventStatus (the GUI-leg status seam)
#include "GameSource/GameState/Progression/BrnProfile.h" // BrnProgression::Profile (the action-193 payload's first word)
#define CGS_ARTIST_GAMEBRIDGEGAMESTATETOX_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeGameStateToX.cpp"
#define CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeNetworkToX.cpp"
#include <cstring>   // memset
#include <string.h>  // _stricmp (RenderMetricsMessageHandler; MSVC canonical, not declared by <cstring>)
#include <cstddef>   // offsetof -- the 545/546 payload layout pins in BridgeGuiToGame
#include "rw/math/vpu/matrix44affine_operation.h"
#define CGS_ARTIST_FILE_CGSMODULEIOHELPER "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleIOHelper.h"
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"       // [FX-RUMBLE3] CgsModule::IOHelper (DoUpdate_InputPreWorld's "InputPreWorld")
#include "GameShared/GameClasses/Gui/CgsGuiModule.h" // CgsGui::GuiModule::AddGuiEvent (the world-load report below)
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h" // CgsGui::GuiEventTimeInfo (the per-frame GUI timestep)
#include "GameSource/Game/BrnLoadingScreenRenderer.h" // BrnGame::ELoadingScreenCommand (BridgeGuiToGame's command slot)
#include "GameSource/Resource/BrnGameDataModuleIO.h" // GameDataIO::InputBuffer/OutputBuffer (GamePrepare's request bracket)
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"  // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into GamePrepare)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // CgsResource::Events::AcquireResourceResponse (GamePrepare's acquire drain)
#include "rw/rwcore_structs.h"                       // rw::ResourceAllocatorRegistry::GetDefaultAllocator (the debug-font texture state)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h" // RegisterFunction (the Debug/Sim actions)
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameSource/GameState/BrnGameEvents.h"
#include "GameSource/Graphics/BrnRendererModuleIO.h"    // RendererIO::InputBuffer/OutputBuffer (GamePrepare's renderer pair)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIO.h"          // DirectorIO::InputBuffer (DoUpdate_Director)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp" // DirectorIO::OutputBuffer::GetCameraOutput (DoUpdate_Sound)
#include "GameSource/Replays/BrnReplayModuleIO.h"                            // ReplayIO::OutputBuffer_PreSim::GetStatusInterface (DoUpdate_Sound)
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_OutputBuffer.h"     // EffectsIO::OutputBuffer (DoUpdate_Sound lock-only participant)
#include "GameSource/World/BrnWorldModuleIO_DispatchInputBuffer.h"
#include "GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.h"
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.h"
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_InputBuffer.h"
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"   // AudioEffectsMessageQueue (the empty-queue construct in DoUpdate_Effects)      // EffectsIO::InputBuffer (DoUpdate_Effects / BridgeEntityToEffects)
#include "GameSource/GameState/BrnGameStateModuleIO.h" // GameStateModuleIO::OutputBuffer (BridgeGameStateToDirector)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOSceneQuery.h" // DirectorIO::SceneQuery{Input,Output}Buffer
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"   // SceneManagerIO::InputBuffer_Query / OutputBuffer (the external query leg)
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"            // CgsModule::LockBuffersForIO / UnlockBuffersForIO
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h"       // [DIAG BRN_CAMCOLLIDE_DIAG] Camera::VehicleInfo
#include "vendor/renderware/collision/CollisionVolume.hpp"          // [DIAG BRN_CAMCOLLIDE_DIAG] rw::collision::SphereVolume
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface + BrnPhysics::Vehicle::RaceCarState (DoDispatch's TempRaceCarStateCache seam)
// The native timer API returns the complete 64-bit time-base value.
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"
#define CGS_ARTIST_FILE_CGSMODULEUTILS "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsModuleUtils.h"
namespace BrnGame
{
    // File-scope global the X360 GameMain references:
    //   dword_83084890 - a gate cleared while the simulation sub-steps run and set once they
    //                    complete (ARTIST 0x823CB5D8 / 0x823CB6A8); the dispatch/render side reads it. It is a
    //                    plain external-linkage s32: ARTIST reloads miNumSimFramesRequired AFTER the clearing
    //                    store (0x823CB5DC), which a file-local static the compiler can prove un-aliased does not.
    s32 sbSimUpdateComplete = 0;
    bool                sbShowStreamStallMessage = false; // byte_82FAE28A
}

// BrnGameModule.cpp:135..137 (DWARF), the three file-scope bools of the global namespace, in
// DWARF order and with INTERNAL linkage: the dump prints them without `extern`, while the same
// dump prints `extern` before BrnGame::sbShowStreamStallMessage (BrnGameModule.h:103). ARTIST
// holds them in .bss at 0x82FAE28B / 0x82FAE28C / 0x82FAE28D, adjacent to sbShowStreamStallMessage
// (0x82FAE28A). sbHasInitialInputMapping is the once-only latch of the default input-mapping
// post (ARTIST 0x823BCF40); _gbForceQuitToStartMenu is the mutable UI latch BridgeGuiToGame reads
// and clears (findinit finds no startup writer); _gbHACKIsOnline is the online state
// DoUpdate_NetworkPreSim publishes and QueryRequestDoStepFrame reads.
static bool sbHasInitialInputMapping;
static bool _gbForceQuitToStartMenu;
static bool _gbHACKIsOnline;

namespace BrnGame
{
    s32 siNativeValue82CDBEB4 = -1;   // 0x82CDBEB4, directly before the table
    // ARTIST 0x823BCF40 passes the exact 28-row console table at 0x82CDBEB8 to
    // PostMappingRequest(port=-1). These bytes match the recovered rows in CgsInputPadsPC.cpp;
    // keep them typed as the ActionMapping records consumed by the real IO.
    static CgsInput::InputIO::ActionMapping KA_CONSOLE_DEFAULT_GAME_INPUT_MAPPING[28] =
    {
        { { 37, 41, 58, 14 } }, { { 38, 42, 60, 15 } },
        { { 39, 43, 59, 16 } }, { { 40, 44, -1, 17 } },
        { { 8, 45, -1, -1 } }, { { 50, 46, -1, 36 } },
        { { 13, 47, -1, 34 } }, { { 12, 48, -1, 35 } },
        { { 3, 49, -1, 19 } }, { { 11, 53, 50, 21 } },
        { { 2, 51, -1, 20 } }, { { 5, 52, -1, 18 } },
        { { 6, 54, -1, 24 } }, { { 7, 55, -1, 25 } },
        { { 1, 56, -1, 22 } }, { { 0, 57, -1, 23 } },
        { { -1, 41, -1, 26 } }, { { -1, 42, -1, 27 } },
        { { -1, 43, -1, 28 } }, { { -1, 44, -1, 29 } },
        { { -1, -1, -1, 30 } }, { { -1, -1, -1, 31 } },
        { { -1, -1, -1, 32 } }, { { -1, -1, -1, 33 } },
        { { 0, 41, -1, 30 } }, { { 1, 42, -1, 31 } },
        { { -1, 43, -1, 32 } }, { { -1, 44, -1, 33 } }
    };
    static char sacMapFileName[512]; // ARTIST82FAE990.
    // The three native data homes below are only named by address in ARTIST.
    // These exact initialization/store sites have no other exported references.
    s32 siNativeValue82CDBF28 = -1;   // 0x82CDBF28, directly after the table
    u8 suNativeValue82FAE280;
    static bool sbDiskErrorThreadStarted; // ARTIST byte_82FAE988, set once after Begin.

    // ARTIST827E5F00 is the implicit constructor (DWARF BrnGameModule.h:179): only the member constructors run
    // there, emitted where a TU constructs the module (main, 0x827E6244 placement new). Construct() performs the
    // explicit game-state initialization after native allocation.

    // ARTIST823DB848: resumable native startup, consuming main's five stacks.
    // Full object/member ABI remains guarded by the entry/layout checks.
    bool BrnGameModule::Prepare(CgsModule::IOBufferStack* lpUpdateInput,
                                CgsModule::IOBufferStack* lpUpdateOutput,
                                CgsModule::IOBufferStack* lpResourceInput,
                                CgsModule::IOBufferStack* lpResourceOutput,
                                CgsModule::IOBufferStack* lpDispatch)
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mbHasGameTerminated = false;
        case E_PREPARESTAGE_HARDWARE:
            mePrepareStage = E_PREPARESTAGE_HARDWARE;
            if (!mHardware.Prepare())
                return false;
            mAutoTestManager.Init(this);
        case E_PREPARESTAGE_MANAGER:
            mePrepareStage = E_PREPARESTAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                break;
            mpResourceInputBufferStack = lpResourceInput;
            mpUpdateInputBufferStack = lpUpdateInput;
            mpUpdateOutputBufferStack = lpUpdateOutput;
            mpResourceOutputBufferStack = lpResourceOutput;
            mpResourceInputBufferStack->CreateIOBuffer(&mpGameDataModuleInputBuffer, "GameData");
            mpResourceOutputBufferStack->CreateIOBuffer(&mpGameDataModuleOutputBuffer, "GameData");
            mDispatchThreadInputBufferManager.Construct(lpDispatch);
        case E_PREPARESTAGE_GAMEDATAMODULE:
            mePrepareStage = E_PREPARESTAGE_GAMEDATAMODULE;
            if (!mGameDataModule.Prepare(mpResourceInputBufferStack, mpResourceOutputBufferStack,
                    mpGameDataModuleInputBuffer, mpGameDataModuleOutputBuffer))
                break;
        case E_PREPARESTAGE_RENDERMODULE:
            {
                mePrepareStage = E_PREPARESTAGE_RENDERMODULE;
                const BrnResource::GameDataIO::OutputBuffer* const lpOutput = mpGameDataModuleOutputBuffer;
                lpOutput->LockForRead();
                const bool lbPrepared = mRenderModule.Prepare(lpOutput->GetAllocatorList());
                lpOutput->UnlockForRead();
                if (!lbPrepared)
                    break;
                D3DDevice_ReleaseThreadOwnership(gpD3DDevice);
            }
        case E_PREPARESTAGE_HARDWAREMEMORY:
            {
                mePrepareStage = E_PREPARESTAGE_HARDWAREMEMORY;
                const BrnResource::GameDataIO::OutputBuffer* const lpOutput = mpGameDataModuleOutputBuffer;
                lpOutput->LockForRead();
                const bool lbPrepared = mHardware.PrepareMassiveMemory(lpOutput->GetAllocatorList()) != 0;
                lpOutput->UnlockForRead();
                if (!lbPrepared)
                    break;
            }
        case E_PREPARESTAGE_THREADS:
            mePrepareStage = E_PREPARESTAGE_THREADS;
            mThreadLayout.Begin(this, mCpuMonitors.miUT_Resource,
                mCpuMonitors.miUT_ThreadSync, mCpuMonitors.miUT_WaitOnDispatch);
            mThreadLayout.SetFrameRate(CgsSystem::E_FRAMERATE_60HZ);
            mThreadLayout.SetResourcePercentageOfFrame(50);
            mDispatchThreadInputBufferManager.GetWriteBuffer()->ShowLoadingScreen();
            if (!mFrameRateManager.Prepare())
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("mFrameRateManager.Prepare()",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 788));
                CgsDev::Assert::EndAssert();
            }
        case E_PREPARESTAGE_DONE:
            EA::GameTalk::GameTalkManager::RegisterMessageHandler(
                EA::GameTalk::GameTalkManager::GetInstance(),
                reinterpret_cast<void (*)(EA::GameTalk::GameTalkMessage*, void*)>(RenderMetricsMessageHandler),
                "Camera", this);
            mePrepareStage = E_PREPARESTAGE_START;
            meReleaseStage = E_RELEASESTAGE_START;
            mbIsSysMenuShowing = false;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("0",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 808));
            CgsDev::Assert::EndAssert();
            break;
        }
        if (static_cast<s32>(mePrepareStage) >= E_PREPARESTAGE_GAMEDATAMODULE)
            CheckDiskError(mpGameDataModuleOutputBuffer);
        return false;
    }

    // ARTIST823BC798. Hold the actual resource output read lock through the
    // one-shot dirty-disc worker creation, including its original user selection.
    void BrnGameModule::CheckDiskError(const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput)
    {
        lpGameDataOutput->LockForRead();
        if (lpGameDataOutput->GetFileSystemStatusInterface()->GetDiskErrorOccured())
        {
            const u32 luUserIndex = miInputModuleState ? static_cast<u32>(miPlayer0ControllerPort) : 0;
            if (!sbDiskErrorThreadStarted)
            {
                EA::Thread::ThreadParameters lParameters;
                lParameters.mbSuspended = false;
                lParameters.mnPriority = 0;
                lParameters.mpName = "DispatchThread";
                lParameters.mnProcessor = 2;
                mErrorThread.Begin(reinterpret_cast<EA::Thread::RunnableFunction>(DiskErrorThreadProc),
                    reinterpret_cast<void*>(static_cast<uintptr_t>(luUserIndex)), &lParameters,
                    EA::Thread::Thread::GetGlobalRunnableFunctionUserWrapper());
                sbDiskErrorThreadStarted = true;
            }
        }
        lpGameDataOutput->UnlockForRead();
    }

    BrnGameModule::~BrnGameModule()
    {
    }

    // @ BrnGameModule.cpp:155 (X360 0x823C9EA8) - construct the game module: base, debug
    // systems, the CPU monitor registrations, then EVERY engine module (X360 order), then the
    // flow state machine. Sites the X360 body has that are still gated on unreconstructed
    // members/subsystems are flagged inline.
    // ARTIST823BD4E0: the75 constant footprint records emitted by that binary.
    // These original constants do not certify the current C++ class layouts;
    // Main and DebugMemoryInit retain their strict native size/offset gates.
    void BrnGameModule::CheckClassSizes()
    {
        // One filtered line per module, 0x823BD4F4 onwards; each size is the compiler's own (ARTIST's immediates equal them).
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "" << "BrnGame::BrnGameModule" << "\t\t" << sizeof(BrnGame::BrnGameModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "WorldModule" << "\t\t" << sizeof(WorldModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnWorld::WorldEntityModule" << "\t\t" << sizeof(BrnWorld::WorldEntityModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnWorld::PVSModule" << "\t\t" << sizeof(BrnWorld::PVSModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnTraffic::TrafficEntityModule" << "\t\t" << sizeof(BrnTraffic::TrafficEntityModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnWorld::RaceCarEntityModule" << "\t\t" << sizeof(BrnWorld::RaceCarEntityModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface" << "\t\t" << sizeof(BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface" << "\t\t" << sizeof(BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnWorld::ActiveRaceCar::RenderParams" << "\t\t" << sizeof(BrnWorld::ActiveRaceCar::RenderParams) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnWorld::PropEntityModule" << "\t\t" << sizeof(BrnWorld::PropEntityModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnWorld::TriggerEntityModule" << "\t\t" << sizeof(BrnWorld::TriggerEntityModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnWorld::CrashModule" << "\t\t" << sizeof(BrnWorld::CrashModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnAI::AIModule" << "\t\t" << sizeof(BrnAI::AIModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnAI::RouteMapModule" << "\t\t" << sizeof(BrnAI::RouteMapModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnAI::AStar" << "\t\t" << sizeof(BrnAI::AStar) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnPhysics::PhysicsModule" << "\t\t" << sizeof(BrnPhysics::PhysicsModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsPhysics::PhysicsSimulationModule" << "\t\t" << sizeof(CgsPhysics::PhysicsSimulationModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnPhysics::Vehicle::VehicleManager" << "\t\t" << sizeof(BrnPhysics::Vehicle::VehicleManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnPhysics::MappingManager" << "\t\t" << static_cast<u32>(524296) /* no such class in the tree */ << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnPhysics::Deformation::DeformationManager" << "\t\t" << sizeof(BrnPhysics::Deformation::DeformationManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "BrnPhysics::Deformation::DeformableObject" << "\t\t" << sizeof(BrnPhysics::Deformation::DeformableObject) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "BrnPhysics::Deformation::DeformationInputInterface" << "\t\t" << sizeof(BrnPhysics::Deformation::DeformationInputInterface) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "BrnPhysics::Deformation::DeformationOutputInterface" << "\t\t" << sizeof(BrnPhysics::Deformation::DeformationOutputInterface) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "BrnPhysics::Props::PropManager" << "\t\t" << sizeof(BrnPhysics::Props::PropManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsSceneManager::SceneManagerModule" << "\t\t" << sizeof(CgsSceneManager::SceneManagerModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::SpatialPartitionManager" << "\t\t" << sizeof(CgsSceneManager::SpatialPartitionManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::OverlapGenerationModule" << "\t\t" << sizeof(CgsSceneManager::OverlapGenerationModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::OverlapCullingModule" << "\t\t" << sizeof(CgsSceneManager::OverlapCullingModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::FineIntersectionTestModule" << "\t\t" << sizeof(CgsSceneManager::FineIntersectionTestModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::EntityManager" << "\t\t" << sizeof(CgsSceneManager::EntityManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::VolumeManager" << "\t\t" << sizeof(CgsSceneManager::VolumeManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsSceneManager::LooseOctree" << "\t\t" << sizeof(CgsSceneManager::LooseOctree) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsSceneManager::LooseOctreeNode" << "\t\t" << sizeof(CgsSceneManager::LooseOctreeNode) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsSceneManager::SpatialPartitionEntity" << "\t\t" << sizeof(CgsSceneManager::SpatialPartitionEntity) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnRendererModule" << "\t\t" << sizeof(BrnRendererModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnResource::GameDataModule" << "\t\t" << sizeof(BrnResource::GameDataModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnResource::ChallengeListEntry" << "\t\t" << sizeof(BrnResource::ChallengeListEntry) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsResource::ResourceModule" << "\t\t" << sizeof(CgsResource::ResourceModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsResource::PoolModule" << "\t\t" << sizeof(CgsResource::PoolModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsResource::Pool" << "\t\t" << sizeof(CgsResource::Pool) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsResource::Entry" << "\t\t" << sizeof(CgsResource::Entry) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "        " << "CgsResource::BaseResourcePtr" << "\t\t" << sizeof(CgsResource::BaseResourcePtr) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsResource::BundleLoaderModule" << "\t\t" << sizeof(CgsResource::BundleLoaderModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsAttribSys::AttribSysModule" << "\t\t" << sizeof(CgsAttribSys::AttribSysModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnGameState::GameStateModule" << "\t\t" << sizeof(BrnGameState::GameStateModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::TakedownManager" << "\t\t" << sizeof(BrnGameState::TakedownManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::MugshotManager" << "\t\t" << sizeof(BrnGameState::MugshotManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::PaybackManager" << "\t\t" << sizeof(BrnGameState::PaybackManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::GameStateInviteManager" << "\t\t" << sizeof(BrnGameState::GameStateInviteManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::ModeManager" << "\t\t" << sizeof(BrnGameState::ModeManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::FlybyManager" << "\t\t" << sizeof(BrnGameState::FlybyManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::TriggerQueryManager" << "\t\t" << sizeof(BrnGameState::TriggerQueryManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::DriveThruManager" << "\t\t" << sizeof(BrnGameState::DriveThruManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGameState::NetworkRoundManager" << "\t\t" << sizeof(BrnGameState::NetworkRoundManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnProgression::ProgressionManager" << "\t\t" << sizeof(BrnProgression::ProgressionManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "CgsInput::InputModule" << "\t\t" << sizeof(CgsInput::InputModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnGui::GuiModule" << "\t\t" << sizeof(BrnGui::GuiModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsGui::ModelModule" << "\t\t" << sizeof(CgsGui::ModelModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsGui::ViewModule" << "\t\t" << sizeof(CgsGui::ViewModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsGui::GuiEventQueue" << "\t\t" << static_cast<u32>(18448) /* the tree's class of this name is another one */ << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnFlapt::FlaptManager" << "\t\t" << sizeof(BrnFlapt::FlaptManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::CustomRendererManager" << "\t\t" << sizeof(BrnGui::CustomRendererManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::GuiTracker" << "\t\t" << sizeof(BrnGui::GuiTracker) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::BrnBaseFlow" << "\t\t" << sizeof(BrnGui::BrnBaseFlow) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::BrnHudFlow" << "\t\t" << sizeof(BrnGui::BrnHudFlow) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::BrnOverlayFlow" << "\t\t" << sizeof(BrnGui::BrnOverlayFlow) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnGui::BrnScreenFlow" << "\t\t" << sizeof(BrnGui::BrnScreenFlow) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "CgsDev::DebugManager" << "\t\t" << sizeof(CgsDev::DebugManager) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "      " << "CgsSceneManager::SceneManagerDebugComponent" << "\t\t" << sizeof(CgsSceneManager::SceneManagerDebugComponent) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnEffects::EffectsModule" << "\t\t" << sizeof(BrnEffects::EffectsModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnParticle::ParticleModule" << "\t\t" << sizeof(BrnParticle::ParticleModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnSound::Module::RootSoundModule" << "\t\t" << sizeof(BrnSound::Module::RootSoundModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "CgsSound::Playback::Module::Module" << "\t\t" << sizeof(CgsSound::Playback::Module::Module) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "    " << "BrnSound::Module::SoundLogicModule" << "\t\t" << sizeof(BrnSound::Module::SoundLogicModule) << "\n";
        }
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Size of \t" << "  " << "BrnNetwork::BrnNetworkModule" << "\t\t" << sizeof(BrnNetwork::BrnNetworkModule) << "\n";
        }
    }

    void BrnGameModule::Construct()
    {
        CgsModule::ModuleSingleBuffered::Construct();
        CheckClassSizes();
        mePrepareStage = E_PREPARESTAGE_START;
        meReleaseStage = E_RELEASESTAGE_DONE;
        meGamePrepareStage = E_GAMEPREPARESTAGE_START;
        meGameReleaseStage = E_GAMERELEASESTAGE_DONE;
        meGameUpdateStage = E_GAMEUPDATESTAGE_PREPARE;
        mHardware.mePrepareStage = BrnHW::System360HW::E_PREPARESTAGE_START;
        mHardware.meReleaseStage = BrnHW::System360HW::E_RELEASESTAGE_DONE;
        mHardware.mbEngineModulesLoaded = false;
        CgsDev::DebugManagerConstructParameters lParams = CgsDev::DebugManagerConstructParameters::DEFAULT;
        lParams.miPerfMonCpuCount = 768;
        lParams.miPerfMonLogBufferSize = 0;
        lParams.miFunctionPoolSize = 120;
        lParams.miVariablePoolSize = 400;
        lParams.miVariableMetadataPoolSize = 500;
        lParams.miConsoleLineCount = 15;
        lParams.mpRwAllocator = BrnResource::GetDebugAllocator();
        mDebugManager.Construct(&lParams);
        {
            CgsDev::DebugInterface lDebug;
            lDebug.RegisterVariable(&_gbForceQuitToStartMenu, "", "Force Quit to Start Menu");
        }
        CgsDev::Assert::gAssertManager.SetThreadLayout(&mThreadLayout);
        CgsCore::SPrintf(sacMapFileName, sizeof(sacMapFileName), "%sMAP_ARTIST.BIN",
            CgsSystem::HardwareInit::GetFOPENDirectory());
        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "File to open " << sacMapFileName << "\n";
        mMapFileReader.SetAsyncronousMode(false);
        CgsDev::Assert::gAssertManager.SetMapFileReader(&mMapFileReader, sacMapFileName);
        mCpuMonitors.Construct();
        {
            typedef CgsDev::PerfMonCpuPage EPage;
            mCpuMonitors.miUT_TotalUpdate      = CgsDev::PerfMonCpu::AddMonitor("UT: Total simulation",          (EPage)0,  false, 210.0f, false);
            mCpuMonitors.miUT_EachUpdate       = CgsDev::PerfMonCpu::AddMonitor("UT: Each sim step",             (EPage)0,  false,  70.0f, true);
            mCpuMonitors.miUT_NetworkAIRaceCar = CgsDev::PerfMonCpu::AddMonitor("      Network + AI + Racecar",  (EPage)0,  false,  10.0f, true);
            mCpuMonitors.miUT_Network          = CgsDev::PerfMonCpu::AddMonitor("         Network",              (EPage)0,  false,   3.0f, true);
            mCpuMonitors.miUT_AI               = CgsDev::PerfMonCpu::AddMonitor("         AI",                   (EPage)0,  false,   5.0f, true);
            mCpuMonitors.miUT_RaceCar          = CgsDev::PerfMonCpu::AddMonitor("         RaceCar",              (EPage)0,  false,   3.0f, true);
            mCpuMonitors.miUT_GameState        = CgsDev::PerfMonCpu::AddMonitor("      GameState",               (EPage)0,  false,   3.0f, true);
            mCpuMonitors.miUT_Replay           = CgsDev::PerfMonCpu::AddMonitor("      Replay",                  (EPage)0,  false,   3.0f, true);
            mCpuMonitors.miUT_GUI              = CgsDev::PerfMonCpu::AddMonitor("      GUI",                     (EPage)0,  false,   2.0f, true);
            mCpuMonitors.miUT_Director         = CgsDev::PerfMonCpu::AddMonitor("      Director",                (EPage)0,  false,   5.0f, true);
            mCpuMonitors.miUT_Sound            = CgsDev::PerfMonCpu::AddMonitor("      Sound",                   (EPage)0,  false,   5.0f, true);
            mCpuMonitors.miUT_Effects          = CgsDev::PerfMonCpu::AddMonitor("      Effects",                 (EPage)0,  false,   0.5f, true);
            mCpuMonitors.miUT_Traffic          = CgsDev::PerfMonCpu::AddMonitor("      Traffic",                 (EPage)0,  false,   8.0f, true);
            mCpuMonitors.miUT_Triggers         = CgsDev::PerfMonCpu::AddMonitor("      Triggers",                (EPage)0,  false,   0.5f, true);
            mCpuMonitors.miUT_CrashManager     = CgsDev::PerfMonCpu::AddMonitor("      CrashManager",            (EPage)0,  false,   1.0f, true);
            mCpuMonitors.miUT_Physics          = CgsDev::PerfMonCpu::AddMonitor("      Physics",                 (EPage)0,  false,  28.0f, true);
            mCpuMonitors.miUT_World            = CgsDev::PerfMonCpu::AddMonitor("      World",                   (EPage)0,  false,   4.0f, true);
            mCpuMonitors.miUT_Resource         = CgsDev::PerfMonCpu::AddMonitor("UT: ResourceSystem",            (EPage)0,  false,   5.0f, false);
            mCpuMonitors.miUT_RenderAll        = CgsDev::PerfMonCpu::AddMonitor("UT: Render",                    (EPage)0,  false,  15.0f, false);
            mCpuMonitors.miUT_FrustumTesting   = CgsDev::PerfMonCpu::AddMonitor("      FrustumTests",            (EPage)0,  false,   2.0f, false);
            mCpuMonitors.miUT_RenderMainScreen = CgsDev::PerfMonCpu::AddMonitor("      RenderMainScreen",        (EPage)0,  false,   7.0f, false);
            mCpuMonitors.miUT_RenderShadowMap  = CgsDev::PerfMonCpu::AddMonitor("      RenderShadows",           (EPage)0,  false,   1.5f, false);
            mCpuMonitors.miUT_RenderEnvMap     = CgsDev::PerfMonCpu::AddMonitor("      RenderEnvMap",            (EPage)0,  false,   1.5f, false);
            mCpuMonitors.miUT_RenderFX         = CgsDev::PerfMonCpu::AddMonitor("      RenderEffects",           (EPage)0,  false,   1.0f, false);
            mCpuMonitors.miUT_RenderGUI        = CgsDev::PerfMonCpu::AddMonitor("      RenderGUI",               (EPage)0,  false,   2.0f, false);
            mCpuMonitors.miDT_DispatchToGpu    = CgsDev::PerfMonCpu::AddMonitor("DT: DispatchToGPU",             (EPage)0,  false,  95.0f, false);
            mCpuMonitors.miUT_ThreadSync       = CgsDev::PerfMonCpu::AddMonitor("UT: Thread sync",               (EPage)0,  false,  10.0f, false);
            mCpuMonitors.miUT_WaitOnDispatch   = CgsDev::PerfMonCpu::AddMonitor("      WaitOnDispatch",          (EPage)0,  false,  10.0f, false);
            mCpuMonitors.miUT_DebugManager     = CgsDev::PerfMonCpu::AddMonitor("UT: Debug manager",             (EPage)0,  false,   0.0f, false);
            mCpuMonitors.miUT_RaceCar_SQ       = CgsDev::PerfMonCpu::AddMonitor("RC SceneQueries",               (EPage)12, false,   0.5f, true);
            mCpuMonitors.miUT_Traffic_SQ       = CgsDev::PerfMonCpu::AddMonitor("Traf SceneQueries",             (EPage)2,  false,   0.5f, true);
            mCpuMonitors.miUT_Triggers_SQ      = CgsDev::PerfMonCpu::AddMonitor("Trigger SceneQueries",          (EPage)5,  false,   0.5f, true);
            mCpuMonitors.miUT_GameState_Bridge = CgsDev::PerfMonCpu::AddMonitor("GameState Bridges",             (EPage)11, false,   0.1f, true);
            mCpuMonitors.miUT_GUI_Bridge       = CgsDev::PerfMonCpu::AddMonitor("GUI Bridges",                   (EPage)11, false,   0.1f, true);
            mCpuMonitors.miUT_AI_Bridge        = CgsDev::PerfMonCpu::AddMonitor("AI Bridges",                    (EPage)11, false,   0.1f, true);
            mCpuMonitors.miUT_RaceCar_Bridge   = CgsDev::PerfMonCpu::AddMonitor("RaceCar Bridges",               (EPage)11, false,   0.1f, true);
            mCpuMonitors.miUT_Traffic_Bridge   = CgsDev::PerfMonCpu::AddMonitor("Traffic Bridges",               (EPage)11, false,   0.1f, true);
            mCpuMonitors.miUT_Director_Bridge  = CgsDev::PerfMonCpu::AddMonitor("Bridges",                       (EPage)13, false,   0.1f, true);
            mCpuMonitors.miUT_Director_SQ      = CgsDev::PerfMonCpu::AddMonitor("Scene Queries",                 (EPage)13, false,   1.0f, true);
            mCpuMonitors.miUT_SoundUpdate      = CgsDev::PerfMonCpu::AddMonitor("Sound",                         (EPage)14, false,  10.0f, true);
        }

        mSoundModule.Construct();
        f32 lfAspectRatio;
        bool lbHighDef;
        mRenderModule.Construct(mCpuMonitors, lfAspectRatio, lbHighDef);
        mGameDataModule.Construct();
        mWorldModule.Construct(mCpuMonitors);
        mInputModule.Construct();
        mGuiModule.Construct(mGameDataModule.GetHudMessageController(),
            mGameDataModule.GetPopupController(), lfAspectRatio, lbHighDef);
        mGameStateModule.Construct();
        mEffectsModule.Construct();
        mDirectorModule.Construct(lfAspectRatio);
        mReplayModule.Construct();
        siNativeValue82CDBEB4 = 0;
        siNativeValue82CDBF28 = 0;
        mNetworkModule.Construct(0);
        mDebugFont.mpResourceMemory = 0;
        mDebugFont.mpSourceEntry = 0;
        miPlayer0ControllerPort = CgsInput::KU_NUMBER_OF_PADS;
        miSecondaryControllerPort = CgsInput::KU_NUMBER_OF_PADS;
        mbEnableCalibrationUnfriendlyPostFx = true;
        miContrast = 50;
        miBrightness = 50;
        mbSimPaused = false;
        mbControllerDisconnected = false;
        miInputModuleState = E_INPUTBINDSTATE_UNBOUND;
        mbRequestStreamingWait = false;
        mbWorldStreamingRequestedStall = false;
        mbStreamingStalled = false;
        mbPlayerCarCrashing = false;
        mbIsSysMenuShowing = false;
        mbTakeScreenShots = false;
        mbGameOver = false;
        mbOnline = false;
        mbGuiPreAccept = false;
        miGuiFsmStage = E_GUIFLOW_MAX;
        const s32 liRefreshRate = BrnRendererModule::GetVSynchRate();
        static const char* const kapcPageNames[24] =
        {
            "General", "Resource", "Traffic", "Gui", "World", "GameState", "Physics", "AI",
            "Network", "Network Detail", "Graphics", "Bridges", "Race Car", "Director", "Sound",
            "Deformation", "SceneManager ContactGen", "SceneManager", "More Network Detail",
            "Sound: Aems Detail", "Particles", "Lion", "Video", "Flapt"
        };
        for (s32 liPage = 0; liPage < 24; ++liPage)
            mDebugManager.mDebugComponentPerfMonCpu.SetPageName(
                static_cast<CgsDev::PerfMonCpuPage>(liPage), kapcPageNames[liPage]);
        if (liRefreshRate == 50)
        {
            CgsDev::PerfMonCpu::SetGameFrequency(CgsDev::E_PMF_50HZ);
            CgsDev::PerfMonGpu::SetGameFrequency(CgsDev::E_PMF_50HZ);
        }
        else if (liRefreshRate == 60)
        {
            CgsDev::PerfMonCpu::SetGameFrequency(CgsDev::E_PMF_60HZ);
            CgsDev::PerfMonGpu::SetGameFrequency(CgsDev::E_PMF_60HZ);
        }
        else
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lMessage << "Refresh rate " << liRefreshRate
                << " not handled by M_CGS_PERFMON_CPU_SETGAMEFREQUENCY\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 498));
            CgsDev::Assert::EndAssert();
        }
        mGamePrepareReceiverQueue.Construct();
        mMainFlowStateMachine.Construct();
        muCatchupStartTime = 0;
        mTimingValue12C0 = 0;
        mTimingValue12C8 = 0;
        mTimerStatusInterface.Clear();
        const f32 lfRate = 1.0f / static_cast<f32>(liRefreshRate);
        mGameTimer.Prepare(lfRate);
        mSimTimer.Prepare(lfRate);
        mGameTimer.Start();
        mSimTimer.Start();
        // ARTIST 0x823CAE54 / 0x823CAE60: 100.0f at 0x820049E0 and 1000.0f at 0x82009E10 (x360rd-verified).
        mFrameRateManager.Construct(mSimTimer.GetTimeStep() * 1000.0f,
            mSimTimer.GetTimeStep() * 100.0f);
        miNumSimFramesRequired = 1;
        mi8FrameRateMinSteps = 1;
        mi8FrameRateMaxSteps = 3;
        mi8ActualFrameRateMinStepsThisFrame = 1;
        mi8ActualFrameRateMaxStepsThisFrame = 1;
        meFrameRateManagerType = CgsSystem::E_FRAMERATEMANAGER_MULTIPLE_CAPPED;
        {
            static const CgsDev::DebugUI::StringList kaFrameRateOptions[] =
            {
                {0, "Single"}, {1, "Multiple Capped"}, {2, "Multiple Uncapped"}
            };
            CgsDev::DebugInterface lDebug;
            s32* const lpType = reinterpret_cast<s32*>(&meFrameRateManagerType);
            lDebug.RegisterVariable(lpType, "Debug/Framerate", "Framerate type");
            lDebug.SetRange(lpType, 0, 2);
            lDebug.SetOptions(lpType, kaFrameRateOptions);
            lDebug.RegisterFunction(&BrnGameModule::StepFrameCB, this, "Debug/Sim", "Step");
            lDebug.RegisterFunction(&BrnGameModule::PlayFrameCB, this, "Debug/Sim", "Play");
            lDebug.RegisterVariable(&mbForceShutdown, "Debug/Sim", "Force shutdown");
            lDebug.RegisterVariable(&mbTakeScreenShots, "Core/Debug/Performance/CPU Monitors", "Take screen shots");
        }
        mFrameRateTypeRequestInterface.Clear();
        mfDebugFpsAverage = 0.0f;
        mfDebugFpsAccumulator = 0.0f;
        mfDebugFpsSampleCount = 0.0f;
        mbSteppingFrames = false;
        mbDoStep = false;
        mbStopStepping = false;
        mbTakeScreenShots = false;
        mbForceShutdown = false;
        mau64DebugFpsFrameStamps[0] = 0;
        mau64DebugFpsFrameStamps[1] = 0;
        mau64DebugFpsFrameStamps[2] = 0;
        mu8DebugFpsFrameStampIndex = 0;
        mu64DebugFpsAverageWindowStamp = 0;
        mpUpdateInputBufferStack = 0;
        mpUpdateOutputBufferStack = 0;
        mpResourceInputBufferStack = 0;
        mpResourceOutputBufferStack = 0;
        mpGuiInputBuffer = 0;
        mpGuiViewInputBuffer = 0;
        mpGuiModelOutputBuffer = 0;
        mpGuiOutputBuffer = 0;
        mpDirectorOutputBuffer = 0;
        mbPrevStalled = false;
        mbStalled = false;
        mbRequestDoStepFrame = false;
        mbRequestDoPlayFrame = false;
        mbTakeMetrics = false;
        mbSendMetrics = false;
        muRenderMetricsCount = 0;
        mDirectorBridgeSerialiser.Construct();
        mGameModuleSerialiser.Construct();
        mbHasGameTerminated = false;
        suNativeValue82FAE280 = 0;
        miWorldModuleUpdateTrace = 0;
        mbIsLoadingScreenVisible = false;
        mbDiskError = false;
        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "Hard disk available: "
                << (CgsSystem::HardwareInit::IsHardDiskAvailable() ? "true" : "false") << "\n";
    }

    // @ 0x823DCA10 -- the game->GUI flow-FSM bridge (see BrnGameModule.hpp). Posts each
    // pending stage's GuiEventRunFsm record(s) as 24-byte event-144 AddGuiEvents, then clears the
    // phase-complete flag and parks the stage (PS3 line table: BrnGameModule.cpp:3089 the stb,
    // :3090 the stw, so the flag is cleared first).
    // DWARF gives one `GuiEventRunFsm lGuiRunFsm` per case scope (BrnGameModule.cpp:3015 / :3042 /
    // :3057 / :3066 / :3075) and the call list names AddGuiEvent<GuiEventRunFsm>; the case bodies sit in
    // ARTIST in this order (0x823DCA6C in-game, then the Legal / CompleteLoading / MemCard / Marketing
    // string loads at 0x823DCAC0 .. 0x823DCAE4 that jump to the shared tail). ARTIST copies all 24
    // bytes but never writes meFsmToRun at +16.
    void BrnGameModule::BridgeGameToGui(CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput)
    {
        switch (miGuiFsmStage)
        {
        case E_GUIFLOW_INGAME:
        {
            BrnGui::GuiEventRunFsm lGuiRunFsm;
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnScreenFsm");
            lGuiRunFsm.mInitialStateId = CgsIDCompress("LOADING");
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_SCREEN;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnFBFsm");
            lGuiRunFsm.mInitialStateId = 0;
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            break;
        }
        case E_GUIFLOW_START:
        {
            BrnGui::GuiEventRunFsm lGuiRunFsm;
            lGuiRunFsm.mInitialStateId = 0;
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnLegalFsm");
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            break;
        }
        case E_GUIFLOW_COMPLETELOADING:
        {
            BrnGui::GuiEventRunFsm lGuiRunFsm;
            lGuiRunFsm.mInitialStateId = 0;
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnCmpLdFsm");
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            break;
        }
        case E_GUIFLOW_MEMCARD:
        {
            BrnGui::GuiEventRunFsm lGuiRunFsm;
            lGuiRunFsm.mInitialStateId = 0;
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnBFProFsm");
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            break;
        }
        case E_GUIFLOW_MARKETING:
        {
            BrnGui::GuiEventRunFsm lGuiRunFsm;
            lGuiRunFsm.mInitialStateId = 0;
            lGuiRunFsm.mFsmId = CgsIDCompress("BrnVideoFsm");
            lGuiRunFsm.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lGuiRunFsm);
            break;
        }
        }
        if (miGuiFsmStage != E_GUIFLOW_MAX)
        {
            mbGuiPhaseComplete = false;
            miGuiFsmStage = E_GUIFLOW_MAX;
        }
    }

    // ARTIST823CB758: original GUI event consumer and soft-reboot request.
    void BrnGameModule::BridgeGuiToGame(const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput)
    {
        CgsResource::ResourceHandle lCalibrationTexture = CgsResource::NULLResourceHandle;
        DispatchThreadInputBuffer* const lpDispatch = mDispatchThreadInputBufferManager.GetWriteBuffer();
        const CgsModule::VariableEventQueue<18432,16>* const lpQueue = lpGuiOutput->GetOutEventQueue();
        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        s32 liType = lpQueue->GetFirstEvent(&lpEvent, &liSize);
        if (_gbForceQuitToStartMenu)
        {
            _gbForceQuitToStartMenu = false;
            mbGameOver = true;
        }
        while (lpEvent)
        {
            switch (liType)
            {
            case 19:
                lpDispatch->ShowLoadingScreen();
                mbIsLoadingScreenVisible = true;
                break;
            case 20:
                lpDispatch->HideLoadingScreen();
                mbIsLoadingScreenVisible = false;
                break;
            case 70:
                mbGuiPhaseComplete = true;
                break;
            case 71:
                mbGuiPreAccept = true;
                break;
            case 86:
            case 87:
            case 89:
                mbGameOver = true;
                break;
            case 90:
                if (miInputModuleState == E_INPUTBINDSTATE_UNBOUND)
                    miInputModuleState = E_INPUTBINDSTATE_PRESS_START;
                break;
            case 138:
                mDispatchThreadInputBufferManager.GetWriteBuffer()->ShowLoadingScreenSaveLoadBG();
                break;
            case 189:
                {
                    const BrnGui::GuiOverlayCompletePayload* const lpOverlay =
                        static_cast<const BrnGui::GuiOverlayCompletePayload*>(lpEvent);
                    if (CgsIDCompress("SignOut") == lpOverlay->mOverlayId &&
                        lpOverlay->meLeaveMethod == BrnGui::GuiOverlayCompleteEvent::E_LEAVEMETHOD_OK &&
                        miInputModuleState == E_INPUTBINDSTATE_BOUND)
                        miInputModuleState = E_INPUTBINDSTATE_GAME_OVER;
                }
                break;
            case 362:
                {
                    lpDispatch->LockForWrite();
                    SnapShotRequest* const lpRequest = lpDispatch->GetSnapShotRequest();
                    const BrnGui::GuiSnapShotRequested* const lpSnapshot =
                        static_cast<const BrnGui::GuiSnapShotRequested*>(lpEvent);
                    lpRequest->mfStartX = lpSnapshot->mfStartX;
                    lpRequest->mfStartY = lpSnapshot->mfStartY;
                    lpRequest->mfWidth = lpSnapshot->mfWidth;
                    lpRequest->mbTakeSnapShot = true;
                    lpRequest->mfHeight = lpSnapshot->mfHeight;
                    lpDispatch->UnlockForWrite();
                }
                break;
            case 545:
                {
                    const BrnGui::GuiOptionsBrightnessContrast* const lpBrightnessContrast =
                        static_cast<const BrnGui::GuiOptionsBrightnessContrast*>(lpEvent);
                    if (!lpBrightnessContrast)
                    {
                        CgsDev::Assert::BeginAssert();
                        CgsDev::Assert::FireAssert("NULL != lpBrightnessContrast",
                            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 3194));
                        CgsDev::Assert::EndAssert();
                    }
                    miBrightness = lpBrightnessContrast->mBrightness;
                    miContrast = lpBrightnessContrast->mContrast;
                }
                break;
            case 546:
                {
                    const BrnGui::GuiOptionsBrightnessContrastPostFxControl* const lpControl =
                        static_cast<const BrnGui::GuiOptionsBrightnessContrastPostFxControl*>(lpEvent);
                    if (!lpControl)
                    {
                        CgsDev::Assert::BeginAssert();
                        CgsDev::Assert::FireAssert("lpBrightnessContrastPostFxControl",
                            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 3205));
                        CgsDev::Assert::EndAssert();
                    }
                    mbEnableCalibrationUnfriendlyPostFx = lpControl->mbEnablePostFx;
                    lCalibrationTexture = lpControl->mColourCalibrationTextureHandle;
                }
                break;
            case 589:
                mDispatchThreadInputBufferManager.GetWriteBuffer()->BlackOverlayFadeIn();
                break;
            case 590:
                mDispatchThreadInputBufferManager.GetWriteBuffer()->BlackOverlayFadeOut();
                break;
            }
            liType = lpQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
        lpDispatch->LockForWrite();
        lpDispatch->SetBrightness(miBrightness);
        lpDispatch->SetContrast(miContrast);
        lpDispatch->SetCalibrationUnfriendlyEnablePostFx(mbEnableCalibrationUnfriendlyPostFx);
        lpDispatch->SetCalibrationTextureHandle(lCalibrationTexture);
        lpDispatch->UnlockForWrite();
        if (mbGameOver)
        {
            XGetLaunchData(&mHardware.mLaunchData, sizeof(mHardware.mLaunchData));
            mHardware.mLaunchData.mbIsLocalUserChange = true;
            XSetLaunchData(&mHardware.mLaunchData, sizeof(mHardware.mLaunchData));
            XLaunchNewImage(mHardware.macCommandLine, 0);
        }
    }

    // ------------------------------------------------------------------------------------
    // BridgeGuiToDirector  @ 0x823CBF70   -- ⭐ THE GUI -> DIRECTOR SEAM
    //
    // The console walks the GUI module's out-event queue and, for each recognised command,
    // raises the matching published flag on the DIRECTOR's input buffer. Every store is a
    // literal 1 (or a payload word) into the buffer's flag tail; MainDirector::PostGuiUpdate
    // @0x82236F88 reads them all back one pass later and folds them into the director's
    // GameState. Reconstructed arm-for-arm from the X360 switch; each `case` below carries the
    // console's own offset so the mapping is checkable.
    //
    // ⭐ 476 / 477 / 478 are the whole point of this function for the intro: BrnGui::Intro
    // posts 477 at START_FLYBY and 478 when its 7.67 s dwell expires, and until this bridge
    // existed NOTHING carried them anywhere -- the director never learned the front-end had
    // asked for a fly-by. Their meanings are NOT assumed: 477 -> +0x7ABE ->
    // GameState::mbGameIntroFlybyActive is pinned by ArbStateCarSelect::Update's own assert
    // string, and 476/478 fall either side of it in both the DWARF member order and the asm.
    //
    void BrnGameModule::BridgeGuiToDirector(BrnDirector::DirectorIO::InputBuffer* lpDirectorInput,
                                            const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput)
    {
        const CgsModule::VariableEventQueue<18432, 16>* const lpGuiOutQueue =
            lpGuiOutput->GetOutEventQueue();

        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        s32 liId = lpGuiOutQueue->GetFirstEvent(&lpEvent, &liSize);
        while (liId >= 0 && lpEvent != 0)
        {
            const s32 liCommand = liId;
            const u32* const lpuPayload = reinterpret_cast<const u32*>(lpEvent);
            const u8* const lpuPayloadBytes = reinterpret_cast<const u8*>(lpEvent);

            switch (liCommand)
            {
                case 77:    // +0x7ACC  the car-select ticker closed
                    lpDirectorInput->SetCarSelectTickerClosedThisFrame();
                    break;

                case 94:    // the shortcut menu opened/closed (payload byte = the new state)
                    lpDirectorInput->SetShortcutMenuEvent(lpuPayloadBytes[0] != 0);
                    break;

                case 191:   // crash-nav shown/hidden -- ignored entirely when payload[1] == 2
                    if (static_cast<s32>(lpuPayload[1]) != 2)
                    {
                        const s32 liPayload0 = static_cast<s32>(lpuPayload[0]);
                        if (liPayload0 == 0)
                            lpDirectorInput->SetGotCrashNavShownEvent();
                        else if (liPayload0 == 1)
                            lpDirectorInput->SetGotCrashNavHiddenEvent();
                    }
                    break;

                case 192:   // +0x7AC2  end of car select (only for payload {4, 1})
                    if (static_cast<s32>(lpuPayload[0]) == 4 && static_cast<s32>(lpuPayload[1]) == 1)
                        lpDirectorInput->SetEndOfCarSelect();
                    break;

                case 290:   // +0x7AD0  entered the online post-event flow
                    lpDirectorInput->SetEnteredOnlinePostEvent();
                    break;

                case 294:   // +0x7ACF  left the online post-event flow
                    lpDirectorInput->SetLeftOnlinePostEvent();
                    break;

                case 298:   // the console's own "over to you, Big E..." placeholder -- a debug
                            // print and nothing else. Kept because it is real console output.
                    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0
                        && CgsDev::Log::gpDebugPrint != 0)
                    {
                        *CgsDev::Log::gpDebugPrint
                            << "Handle new rival camera presentation stuff here - over to you, Big E...\n";
                    }
                    break;

                case 303:   // +0x7ABC / +0x7AB4  rank up this frame + the new rank. The X360
                            // also runs the colour-calibration-shown store on this arm (the
                            // compiler merged the two tails); reproduced.
                    lpDirectorInput->SetRankUp(static_cast<s32>(lpuPayload[0]));
                    lpDirectorInput->SetGotColourCalibrationShownEvent();
                    break;

                case 415:   // +0x7ACB  the car selection changed
                    lpDirectorInput->SetCarSelectionChangedThisFrame();
                    break;

                case 469:   // +0x7AD3 / +0x7AD4  the 100%-completion sequence start/finish
                case 470:   // (the two ids share one byte-load body on the console)
                    if (lpuPayloadBytes[0] != 0)
                        lpDirectorInput->SetStarting100PercentSequence();
                    else
                        lpDirectorInput->SetFinished100PercentSequence();
                    break;

                case 475:   // +0x7AC9 / +0x7AA4  new director profile data + its payload word
                    lpDirectorInput->SetDirectorProfileData(static_cast<s32>(lpuPayload[0]));
                    break;

                case 476:   // +0x7ABD  ⭐ start the NEW-PROFILE intro
                    lpDirectorInput->SetStartNewProfileIntro();
                    break;

                case 477:   // +0x7ABE  ⭐ START the GAME-INTRO FLY-BY
                    lpDirectorInput->SetStartGameIntroFlyby();
                    break;

                case 478:   // +0x7ABF  ⭐ STOP the game-intro fly-by (clears both latches)
                    lpDirectorInput->SetStopGameIntroFlyby();
                    break;

                case 479:   // +0x7AD2  online event loading started
                    lpDirectorInput->SetStartedOnlineEventLoading();
                    break;

                case 480:   // +0x7AD1  online event loading finished
                    lpDirectorInput->SetFinishedOnlineEventLoading();
                    break;

                case 501:   // Original count plus100 pointers, at native host width.
                            // Retain the existing host record-bound/legacy-wrapper guard.
                    CGS_STATIC_ASSERT((sizeof(BrnGui::GuiPFXHookEnumeration) ==
                                  BrnDirector::DirectorIO::InputBuffer::KU_HOOK_ENUMERATION_BYTES),
                                  "the director copies the canonical501 payload");
                    if (liSize >= static_cast<s32>(BrnDirector::DirectorIO::InputBuffer::KU_HOOK_ENUMERATION_BYTES
                                                   + (reinterpret_cast<const u8*>(lpuPayload)
                                                          - reinterpret_cast<const u8*>(lpEvent))))
                    {
                        lpDirectorInput->SetHookEnumeration(
                            reinterpret_cast<const BrnGui::GuiPFXHookEnumeration*>(lpuPayload));
                    }
                    break;

                case 514:
                    lpDirectorInput->SetGotColourCalibrationShownEvent();
                    break;

                case 515:
                    lpDirectorInput->SetGotColourCalibrationHiddenEvent();
                    break;

                case 591:   // +0x7AB8  the requested camera type. The console stores 0 or 1 and
                            // fires "Unhandled camera type : <n>" for anything else WITHOUT
                            // storing (GameBridgeGUIToX.cpp:1657).
                {
                    const s32 liCameraType = static_cast<s32>(lpuPayload[0]);
                    CGS_ASSERT(liCameraType == 0 || liCameraType == 1, "Unhandled camera type");
                    if (liCameraType == 0 || liCameraType == 1)
                        lpDirectorInput->SetCameraType(liCameraType);
                    break;
                }

                default:
                    break;
            }

            const CgsModule::Event* lpNext = 0;
            liId = lpGuiOutQueue->GetNextEvent(lpEvent, &lpNext, &liSize);
            lpEvent = lpNext;
        }
    }

    // ARTIST 823EE0E8..823EE4D4; DecFIGS BrnGameModuleUpdateFunctions.cpp:156.
    // The input belongs to this call, including its original failure assertions
    // and destruction after the outer GameState monitor has stopped.
    void BrnGameModule::DoUpdate_GameStatePreWorld(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput,
        const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput,
        BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput,
        BrnUpdateSet lUpdateSet)
    {
        using namespace BrnGameState::GameStateModuleIO;
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);
        CgsModule::IOHelper<PreWorldInputBuffer> lpGameStatePreWorldInputBuffer(lpInputBufferStack, "GameStatePreWorld");
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);
        CgsModule::LockBuffersForIO(lpGameStatePreWorldInputBuffer, lpInputModuleOutput);
        const bool lbWasStreamingStalled = mbStreamingStalled;

        if (mbSteppingFrames)
        {
            if (mbStopStepping)
            {
                if (mbSimPaused)
                {
                    PlayerPauseStateChangedEvent lPauseStateEvent;
                    lPauseStateEvent.mbActivated = false;
                    lPauseStateEvent.mbStalled = false;
                    lPauseStateEvent.mbWasStalled = lbWasStreamingStalled;
                    lpGameStatePreWorldInputBuffer->GetGameEventQueue()->AddGameEvent(lPauseStateEvent);
                }
                mbStopStepping = false;
                mbSteppingFrames = false;
                mbDoStep = false;
            }
            else if (mbDoStep)
            {
                PlayerPauseStateChangedEvent lPauseStateEvent;
                lPauseStateEvent.mbStalled = false;
                lPauseStateEvent.mbWasStalled = lbWasStreamingStalled;
                if (!mbSimPaused)
                {
                    lPauseStateEvent.mbActivated = true;
                    mbDoStep = false;
                }
                else
                {
                    lPauseStateEvent.mbActivated = false;
                }
                lpGameStatePreWorldInputBuffer->GetGameEventQueue()->AddGameEvent(lPauseStateEvent);
            }
        }

        if (mbWorldStreamingRequestedStall && !mbSimPaused)
        {
            if (!mbOnline)
            {
                PlayerPauseStateChangedEvent lPauseStateEvent;
                lPauseStateEvent.mbActivated = true;
                lPauseStateEvent.mbStalled = true;
                lPauseStateEvent.mbWasStalled = lbWasStreamingStalled;
                lpGameStatePreWorldInputBuffer->GetGameEventQueue()->AddGameEvent(lPauseStateEvent);
            }
            mbStreamingStalled = true;
        }
        // ARTIST 0x823EE2C4 tests the request again on the paused path.
        else if (!mbWorldStreamingRequestedStall && mbStreamingStalled)
        {
            if (!mbOnline)
            {
                PlayerPauseStateChangedEvent lPauseStateEvent;
                lPauseStateEvent.mbActivated = false;
                lPauseStateEvent.mbStalled = false;
                lPauseStateEvent.mbWasStalled = lbWasStreamingStalled;
                lpGameStatePreWorldInputBuffer->GetGameEventQueue()->AddGameEvent(lPauseStateEvent);
            }
            mbStreamingStalled = false;
        }

        if (mbStreamingStalled && sbShowStreamStallMessage)
        {
            CgsDev::DebugInterface lInterface;
            CgsDev::DebugRender& lRender = lInterface.Get2dRender();
            lRender.Draw2DText("STREAM STALL: Stalling game while streaming catches up",
                               Vector2(200.0f, 40.0f), 16.0f, rw::RGBA(255, 0, 0, 255));
        }

        lpNetworkOutput->LockForRead();
        BridgeNetworkToGameState(lpGameStatePreWorldInputBuffer, lpNetworkOutput);
        BridgeControllerToGameState(lpGameStatePreWorldInputBuffer, lpInputModuleOutput, lpNetworkOutput->IsPlaying());
        lpNetworkOutput->UnlockForRead();
        if (!mMainFlowStateMachine.IsVideoState())
        {
            if (mbRequestStreamingWait)
            {
                mbRequestStreamingWait = false;
                // The original empty game-start tag copies one unspecified byte.
                GameEvent<E_EVENT_GAME_START> lGameStartEvent;
                lpGameStatePreWorldInputBuffer->GetGameEventQueue()->AddGameEvent(lGameStartEvent);
            }
            lpGameStatePreWorldInputBuffer->SetTimerStatusInterface(&mTimerStatusInterface);
            CgsModule::UnlockBuffersForIO(lpGameStatePreWorldInputBuffer, lpInputModuleOutput);
            CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);
            if (!mbDiskError)
                mGameStateModule.PreWorldUpdate(lpInputBufferStack, lpOutputBufferStack,
                    lpGameStatePreWorldInputBuffer, lpGameStateOutput, lUpdateSet);
            CheckGameActions(lpGameStateOutput);
        }
        else
        {
            CgsModule::UnlockBuffersForIO(lpGameStatePreWorldInputBuffer, lpInputModuleOutput);
            CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);
        }
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
    }

    // @ 0x823EE4D8 -- the SOUND pre-update leg (faithful-audio-engine phase C4). Called by
    // BOTH console spines ahead of the network/game-state/world drives: the loading spine
    // @0x823F2714 and the full DoUpdate cascade. Statement for statement against the 42-instr
    // X360 body (progress/scratch_dossiers/spine_sound_leg_0x823F22D8.md section 4):
    //   * the miUT_Sound + miUT_SoundUpdate monitor pair brackets the WHOLE body (the only
    //     sound perfmon anywhere on the loading spine);
    //   * RootSoundModule::PreUpdate publishes the logic module's pre-update block into the
    //     caller's RootPreUpdateOutputBuffer (the stack arg is only forwarded there);
    //   * the console's checked lock pair brackets the GUI queue append and training bridge,
    //     the pre-update GuiOut queue (VariableEventQueue<256,16>) is bulk-appended into the
    //     GUI input buffer's 32768 event queue (Append<256,16> @0x823DAF20), then
    //     BridgeSoundToTraining walks the audio-effects message queue.
    void BrnGameModule::DoPreUpdate_Sound(CgsModule::IOBufferStack* lpUpdateOutputBufferStack,
                                          BrnSound::Module::Io::RootPreUpdateOutputBuffer* lpSoundPreUpdateOutputBuffer,
                                          CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInputBuffer)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Sound);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_SoundUpdate);

        mSoundModule.PreUpdate(lpUpdateOutputBufferStack, lpSoundPreUpdateOutputBuffer);

        CgsModule::LockBuffersForIO(lpGuiInputBuffer, lpSoundPreUpdateOutputBuffer);

        lpGuiInputBuffer->GetGuiEvents()->Append<256, 16>(
            lpSoundPreUpdateOutputBuffer->GetGuiEventQueue());

        BridgeSoundToTraining(lpSoundPreUpdateOutputBuffer);

        CgsModule::UnlockBuffersForIO(lpGuiInputBuffer, lpSoundPreUpdateOutputBuffer);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_SoundUpdate);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Sound);
    }

    void BrnGameModule::DoUpdate_Sound(CgsModule::IOBufferStack* lpInputBufferStack,
                                       CgsModule::IOBufferStack* lpOutputBufferStack,
                                       BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
                                       BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
                                       BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer,
                                       BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplaysPreSimOutputBuffer,
                                       BrnSound::Module::Io::RootOutputBuffer* lpSoundOutputBuffer,
                                       CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer,
                                       BrnEffects::EffectsIO::OutputBuffer* lpEffectsOutputBuffer,
                                       BrnUpdateSet leUpdateSet)
    {
        typedef BrnSound::Module::Io::RootInputBuffer RootIn;

        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Sound);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_SoundUpdate);

        CgsModule::IOHelper<RootIn> lSoundInput(lpInputBufferStack, "Sound");
        RootIn* const lpSoundInputBuffer = lSoundInput;
        CgsModule::LockBuffersForIO(lpSoundInputBuffer, lpDirectorOutputBuffer, lpWorldOutputBuffer,
            lpGameStateOutputBuffer, lpGuiOutputBuffer, lpReplaysPreSimOutputBuffer);
        lpEffectsOutputBuffer->LockForRead();

        BridgeWorldToSound(lpSoundInputBuffer, lpWorldOutputBuffer, leUpdateSet);
        lpSoundInputBuffer->SetCameraInput(lpDirectorOutputBuffer->GetCameraOutput());
        BridgeGameStateToSound(lpSoundInputBuffer, lpGameStateOutputBuffer);
        BridgeGuiToSound(lpSoundInputBuffer, mpGuiOutputBuffer);

        const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpcReplayOutputBuffer = lpReplaysPreSimOutputBuffer;
        lpSoundInputBuffer->SetReplayStatusInterface(lpcReplayOutputBuffer->GetStatusInterface());

        CgsModule::UnlockBuffersForIO(lpSoundInputBuffer, lpDirectorOutputBuffer, lpWorldOutputBuffer,
            lpGameStateOutputBuffer, lpGuiOutputBuffer, lpReplaysPreSimOutputBuffer);
        lpEffectsOutputBuffer->UnlockForRead();

        // ARTIST 823DD054 passes mGameTimer.GetTimeStep(), mSimTimer.GetTimeStep() directly
        // (MSVC PPC evaluates right-to-left: mSimTimer into f2 before mGameTimer into f1).
        mSoundModule.Update(mGameTimer.GetTimeStep(),
                           mSimTimer.GetTimeStep(),
                           lpInputBufferStack, lpOutputBufferStack,
                           lpSoundInputBuffer, lpSoundOutputBuffer, leUpdateSet);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_SoundUpdate);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Sound);
    }

    // ARTIST 0x823DD2A0. The update thread creates the phase input, merges the game-action
    // queue and timer snapshot, calls ReplayModule::Update_PreSim through virtual slot +0x44,
    // then serialises this frame's SIM TimerStatus through GameModuleSerialiser.
    void BrnGameModule::DoUpdate_ReplaysPreSim(
        CgsModule::IOBufferStack* lpUpdateInputBufferStack,
        CgsModule::IOBufferStack* /*lpUpdateOutputBufferStack*/,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
        BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplaysPreSimOutputBuffer,
        BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Replay);

        CgsModule::IOHelper<BrnReplays::ReplayIO::InputBuffer_PreSim> lReplayInput(
            lpUpdateInputBufferStack, "ReplaysPreSim");
        BrnReplays::ReplayIO::InputBuffer_PreSim* const lpReplayInputBuffer = lReplayInput;

        CgsModule::LockBuffersForIO(lpReplayInputBuffer, lpGameStateOutputBuffer);
        lpReplayInputBuffer->AppendGameActionQueue(lpGameStateOutputBuffer->GetGameActionQueue());
        lpReplayInputBuffer->SetTimerStatusInterface(&mTimerStatusInterface);
        CgsModule::UnlockBuffersForIO(lpReplayInputBuffer, lpGameStateOutputBuffer);

        mReplayModule.Update_PreSim(lpReplayInputBuffer, lpReplaysPreSimOutputBuffer, lUpdateSet);

        mGameModuleSerialiser.Lock();
        mGameModuleSerialiser.Serialise(
            mTimerStatusInterface.GetSimTimerStatus(),
            static_cast<s32>(sizeof(CgsSystem::TimerStatus)));
        mGameModuleSerialiser.Unlock();
        mGameModuleSerialiser.SetDataReady(true);
        mGameModuleSerialiser.SetDataRestored(true);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Replay);
    }

    // ARTIST 0x823DD408. Merge the five producer request interfaces and GUI events into a
    // Replay PostSim input, register the two game-owned serialisers, then call virtual slot +0x48.
    void BrnGameModule::DoUpdate_ReplaysPostSim(
        CgsModule::IOBufferStack* lpUpdateInputBufferStack,
        CgsModule::IOBufferStack* /*lpUpdateOutputBufferStack*/,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
        const BrnEffects::EffectsIO::OutputBuffer* lpEffectsOutputBuffer,
        const BrnSound::Module::Io::RootOutputBuffer* lpSoundOutputBuffer,
        BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer,
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer,
        BrnReplays::ReplayIO::OutputBuffer_PostSim* lpReplaysPostSimOutputBuffer,
        BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Replay);

        CgsModule::IOHelper<BrnReplays::ReplayIO::InputBuffer_PostSim> lReplayInput(
            lpUpdateInputBufferStack, "ReplaysPostSim");
        BrnReplays::ReplayIO::InputBuffer_PostSim* const lpReplayInputBuffer = lReplayInput;

        CgsModule::LockBuffersForIO(lpReplayInputBuffer, lpWorldOutputBuffer, lpEffectsOutputBuffer,
                                    lpSoundOutputBuffer, lpDirectorOutputBuffer, lpGuiOutputBuffer);
        lpReplayInputBuffer->AppendRequestInterface(lpWorldOutputBuffer->GetReplayRequestInterface());
        lpReplayInputBuffer->AppendRequestInterface(lpEffectsOutputBuffer->GetReplayRequestInterface());
        lpReplayInputBuffer->AppendRequestInterface(lpSoundOutputBuffer->GetReplayRequestInterface());
        const BrnReplays::ReplayIO::RequestInterface* const lpcDirectorRequests =
            reinterpret_cast<const BrnReplays::ReplayIO::RequestInterface*>(
                lpDirectorOutputBuffer->GetReplayRe());
        lpReplayInputBuffer->AppendRequestInterface(lpcDirectorRequests);
        BridgeGuiToReplay_PostSim(lpReplayInputBuffer, lpGuiOutputBuffer);

        lpReplayInputBuffer->GetRequestInterface()->RegisterSerialiser(&mDirectorBridgeSerialiser);
        lpReplayInputBuffer->GetRequestInterface()->RegisterSerialiser(&mGameModuleSerialiser);
        CgsModule::UnlockBuffersForIO(lpReplayInputBuffer, lpWorldOutputBuffer, lpEffectsOutputBuffer,
                                      lpSoundOutputBuffer, lpDirectorOutputBuffer, lpGuiOutputBuffer);

        mReplayModule.Update_PostSim(lpReplayInputBuffer, lpReplaysPostSimOutputBuffer, lUpdateSet);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Replay);
    }

    //
    // X360 order:
    //   CgsDev::PerfMonCpu::StartMonitor(gm+10055508);
    //   CreateIOBuffer<BrnWorldIO::UpdateInputBuffer>(inStack, &worldIn, "World")
    //     (asserting "mpStack->CreateIOBuffer( &mpBuffer, lpcName )", CgsModuleIOHelper.h:52);
    //   sub_823B7620(worldIn, controllerOut, gameStateOut, guiOut, replayOut, soundOut)
    //     == LockBuffersForIO with FIVE sources;
    //   UpdateInputBuffer::SetTimerStatusInterface(worldIn, gm+10095372);
    //   LockForRead(networkOut);
    //   BridgeControllerToWorld / BridgeNetworkToWorld / BridgeGameStateToWorld /
    //   BridgeGuiToWorld; SetReplayStatusInterface(ReplayIO::OutputBuffer_PreSim::
    //   GetStatusInterface(replayOut)); BridgeSoundToWorld; UnlockForRead(networkOut);
    //   sub_823B7760(...) == the matching UnlockBuffersForIO;
    //   StopMonitor;
    //   (updateSet & 0x20) ? WorldModule::UpdateForBootUpVideo(updateSet, inStack, outStack,
    //                            worldIn, worldOut)
    //                      : world->vtbl+76(updateSet, inStack, outStack, worldIn, worldOut,
    //                            gm->mpWorldUpdateFrameAllocator);
    //   LockForRead(worldOut);
    //   gm+10094123 = (worldOut->GetWorldEntityStatusInterface()->GetImmediateStreamed() == 0);
    //   UnlockForRead(worldOut);
    //   DestroyIOBuffer(inStack, &worldIn) (asserting CgsModuleIOHelper.h:57).
    void BrnGameModule::DoUpdate_World(CgsModule::IOBufferStack* lpUpdateInputBufferStack,
                                       CgsModule::IOBufferStack* lpUpdateOutputBufferStack,
                                       const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer,
                                       const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutputBuffer,
                                       const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
                                       const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer,
                                       const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplayOutputBuffer,
                                       BrnSound::Module::Io::RootPreUpdateOutputBuffer* lpSoundPreUpdateOutputBuffer,
                                       BrnWorldIO::UpdateOutputBuffer* lpWorldUpdateOutputBuffer,
                                       BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_World);
        CgsModule::IOHelper<BrnWorldIO::UpdateInputBuffer> lWorldInput(
            lpUpdateInputBufferStack, "World");
        BrnWorldIO::UpdateInputBuffer* const lpWorldInput = lWorldInput;
        CgsModule::LockBuffersForIO(lpWorldInput, lpInputOutputBuffer,
            lpGameStateOutputBuffer, lpGuiOutputBuffer, lpReplayOutputBuffer,
            lpSoundPreUpdateOutputBuffer);
        lpWorldInput->SetTimerStatusInterface(&mTimerStatusInterface);
        lpNetworkOutputBuffer->LockForRead();
        BridgeControllerToWorld(lpWorldInput, lpInputOutputBuffer);
        BridgeNetworkToWorld(lpWorldInput, lpNetworkOutputBuffer);
        BridgeGameStateToWorld(lpWorldInput, lpGameStateOutputBuffer);
        BridgeGuiToWorld(lpWorldInput, lpGuiOutputBuffer);
        lpWorldInput->SetReplayStatusInterface(lpReplayOutputBuffer->GetStatusInterface());
        BridgeSoundToWorld(lpWorldInput, lpSoundPreUpdateOutputBuffer);
        lpNetworkOutputBuffer->UnlockForRead();
        CgsModule::UnlockBuffersForIO(lpWorldInput, lpInputOutputBuffer,
            lpGameStateOutputBuffer, lpGuiOutputBuffer, lpReplayOutputBuffer,
            lpSoundPreUpdateOutputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_World);
        // ARTIST falls through to Update and branches on bit 0x20 (0x823E8D48 bne -> 0x823E8D6C).
        if ((lUpdateSet & 0x20) == 0)
            mWorldModule.Update(lUpdateSet, lpUpdateInputBufferStack, lpUpdateOutputBufferStack,
                lpWorldInput, lpWorldUpdateOutputBuffer, mpReusableLoadingScreenAllocator);
        else
            mWorldModule.UpdateForBootUpVideo(lUpdateSet, lpUpdateInputBufferStack,
                lpUpdateOutputBufferStack, lpWorldInput, lpWorldUpdateOutputBuffer);
        lpWorldUpdateOutputBuffer->LockForRead();
        mbWorldStreamingRequestedStall =
            !lpWorldUpdateOutputBuffer->GetWorldEntityStatusInterface()->GetImmediateStreamed();
        lpWorldUpdateOutputBuffer->UnlockForRead();
    }

    // ------------------------------------------------------------------------------------
    // DoUpdate_GameStatePostWorld -- the game-state post-world leg of the update step.
    //
    // Console order:
    //   CgsDev::PerfMonCpu::StartMonitor(miUT_GameState);
    //   IOHelper<PostWorldInputBuffer>(inStack, "GameStatePostWorld")   (asserting
    //     "mpStack->CreateIOBuffer( &mpBuffer, lpcName )", CgsModuleIOHelper.h:52);
    //   CgsDev::PerfMonCpu::StartMonitor(miUT_GameState_Bridge);
    //   LockBuffersForIO(buffer, input, world, gui, replaysPostSim, director);
    //   BridgeGuiToGameState(buffer, gui);
    //   if (!(updateSet & 0x20)) BridgeWorldToGameState(buffer, world);
    //   if (director->GetDirectorOutputInterface()->GetPauseRequest())
    //       game event 43 { GetPauseRequestState() } (1 byte);
    //   the replay post-sim game events appended onto the buffer's game-event queue;
    //   if (!mbIsLoadingScreenVisible && !mbDiskError
    //       && updateSet bit 0x4 != mbControllerDisconnected)
    //       latch it into mbControllerDisconnected and post game event 10 { it } (1 byte);
    //   buffer->SetInPictureParadise(the director camera's E_FLAG_IS_PICTURE_PARADISE);
    //   UnlockBuffersForIO (the same six); CgsDev::PerfMonCpu::StopMonitor(miUT_GameState_Bridge);
    //   if (!(updateSet & 0x20) && !mbDiskError)
    //       GameStateModule::PostWorldUpdate(inStack, outStack, buffer, updateSet);
    //   CgsDev::PerfMonCpu::StopMonitor(miUT_GameState);
    //   the helper's DestroyIOBuffer (asserting "mpStack->DestroyIOBuffer( &mpBuffer )",
    //     CgsModuleIOHelper.h:57).
    //
    // ------------------------------------------------------------------------------------
    void BrnGameModule::DoUpdate_GameStatePostWorld(CgsModule::IOBufferStack* lpUpdateInputBufferStack,
                                                    CgsModule::IOBufferStack* lpUpdateOutputBufferStack,
                                                    const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer,
                                                    const BrnWorldIO::UpdateOutputBuffer* lpWorldUpdateOutputBuffer,
                                                    const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer,
                                                    const BrnReplays::ReplayIO::OutputBuffer_PostSim* lpReplaysPostSimOutputBuffer,
                                                    const BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer,
                                                    BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);

        CgsModule::IOHelper<BrnGameState::GameStateModuleIO::PostWorldInputBuffer> lPostWorldInput(
            lpUpdateInputBufferStack, "GameStatePostWorld");
        BrnGameState::GameStateModuleIO::PostWorldInputBuffer* lpPostWorldInput = lPostWorldInput;

        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);

        CgsModule::LockBuffersForIO(lpPostWorldInput, lpInputOutputBuffer, lpWorldUpdateOutputBuffer,
            lpGuiOutputBuffer, lpReplaysPostSimOutputBuffer, lpDirectorOutputBuffer);

        BridgeGuiToGameState(lpPostWorldInput, lpGuiOutputBuffer);

        if ((lUpdateSet & 0x20) == 0)
        {
            BridgeWorldToGameState(lpPostWorldInput, lpWorldUpdateOutputBuffer);
        }

        // ARTIST 0x823E9390..0x823E93CC: event 43 follows the World bridge and precedes
        // Replay's queue append. The typed accessor asserts the Director output read lock.
        if (lpDirectorOutputBuffer->GetDirectorOutputInterface()->GetPauseRequest())
        {
            // DWARF BrnGameModuleUpdateFunctions.cpp lists one `lEvent` local; ARTIST posts the
            // 1-byte event through the queue's AddEvent(event, id, size) (li r6,1 at 0x823E93BC).
            BrnGameState::GameStateModuleIO::TrainingPauseStateChangedEvent lEvent;
            lEvent.mbActivated = lpDirectorOutputBuffer->GetDirectorOutputInterface()->GetPauseRequestState();
            lpPostWorldInput->GetGameEventQueue()->AddGameEvent(lEvent);
        }

        // ARTIST 823E93D0 appends the Replay queue between events 43 and 10.
        lpPostWorldInput->GetGameEventQueue()->Append(
            *lpReplaysPostSimOutputBuffer->GetGameEventQueue());

        // ARTIST 0x823E93F8..0x823E9450: sample update-set bit 0x4 only when neither
        // loading-screen visibility nor disk error suppresses the controller event.
        // DWARF BrnGameModuleUpdateFunctions.cpp:751 lbControllerDisconnected, :757 lEvent (one
        // level deeper): the bit is sampled inside the loading-screen / disk-error guard.
        if (!mbIsLoadingScreenVisible && !mbDiskError)
        {
            const bool lbControllerDisconnected = (lUpdateSet & 0x4) != 0;
            if (lbControllerDisconnected != mbControllerDisconnected)
            {
                mbControllerDisconnected = lbControllerDisconnected;
                BrnGameState::GameStateModuleIO::ControllerDisconnectedEvent lEvent;
                lEvent.mbDisconnected = lbControllerDisconnected;
                lpPostWorldInput->GetGameEventQueue()->AddGameEvent(lEvent);
            }
        }

        // The picture-paradise byte is the director camera's own state flag (+0x144 bit 14 on the
        // console). Construct leaves it unset, so it is written on every pass.
        lpPostWorldInput->SetInPictureParadise(
            lpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(
                BrnDirector::Camera::CameraState::E_FLAG_IS_PICTURE_PARADISE));

        CgsModule::UnlockBuffersForIO(lpPostWorldInput, lpInputOutputBuffer, lpWorldUpdateOutputBuffer,
            lpGuiOutputBuffer, lpReplaysPostSimOutputBuffer, lpDirectorOutputBuffer);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);

        if ((lUpdateSet & 0x20) == 0 && !mbDiskError)
        {
            mGameStateModule.PostWorldUpdate(lpUpdateInputBufferStack, lpUpdateOutputBufferStack,
                                             lpPostWorldInput, lUpdateSet);
        }

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
    }

    // ------------------------------------------------------------------------------------
    // The per-frame DIRECTOR leg (2026-07-29, DJ fly-by campaign).
    //
    // The console drives the director module through the module scheduler in three passes per
    // sub-step, bracketing the GUI update:
    //     DirectorModule::PreSceneQueryUpdate @0x8225C768   (before the scene query)
    //     <the scene manager services the queries>
    //     DirectorModule::Update              @0x82275300   (consumes the answers, runs
    //                                                        MainDirector -> the arbitrator ->
    //                                                        CameraFinaliser, PUBLISHES)
    //     <the GUI update>
    //     DirectorModule::PostGuiUpdate       @0x82250DD0
    //
    //
    //
    // The console body is:
    //     LockForRead(gameStateOut); LockForRead(directorOut);
    //     TimerRequests::Append(gm+10095420, GameStateModuleIO::OutputBuffer::GetTimerR(...));
    //     TimerRequests::Append(gm+10095428, ... + 8);
    //     if ( !((GetTimerR(...)[2] >> 2) & 1) )      // the "director owns the timers" bit
    //     {
    //         lpIn = DirectorIO::OutputBuffer::GetTimerRequestIn(directorOut);
    //         TimerRequests::Append(gm+10095420, lpIn);
    //         TimerRequests::Append(gm+10095428, lpIn + 8);
    //     }
    //     UnlockForRead(directorOut); UnlockForRead(gameStateOut);
    //     TimerRequestInterface::ApplyToTimers(gm+10095420, gm+10095316, gm+10095344);
    //     CgsSystem::Timer::Update(gm+10095316);
    //     CgsSystem::Timer::Update(gm+10095344);
    //
    // ⭐⭐ THE REQUEST HALF IS LIVE (2026-08-28, crash-slomo transport wave). THE OLD GATE NOTE
    // WAS STALE IN BOTH OF ITS CLAIMS, and it was load-bearing: it said "the two producers are
    // BOTH un-staged on this build (the GameState module is a placeholder, and the director
    // output's timer request interface is never written)". Measured against the tree:
    //   * The GameState producer is REAL and SHIPPING. DriveThruManager::SetPlayerCarDriver
    //     (BrnDriveThruManager.cpp, mounted 2026-08-27) calls
    //     `GetSimTimerRequests()->SetTimestepMultiplier(0.52631581f)` -- the drive-thru's own
    //     slow-motion presentation -- off exactly this buffer's GetTimerRequestInterface(),
    //     handed to it by GameStateModule_gUI_00.cpp:751. ModeManager::FinishCurrentMode
    //     (BrnModeManager_Finish.cpp:460) posts the 1.0f restore on the same slot.
    //   * The director producer is written as of this wave (MainDirector::Update's
    //     SetTimestepMultiplier publish, previously gated -- see BrnMainDirector.cpp).
    // ⛔ THIS FUNCTION IS THE SINGLE CHOKE POINT FOR EVERY SLOW-MOTION REQUEST IN THE GAME.
    // The X360 has exactly four callers of TimerRequests::SetTimestepMultiplier (checked
    // against the whole export set): MainDirector::Update, ModeManager::SetupGameMode,
    // ModeManager::FinishCurrentMode and DriveThruManager::SetPlayerCarDriver. All four post
    // into one of the two request interfaces this function drains, so while the Appends were
    // commented out NO producer anywhere in the game could dilate time -- the writes landed
    // and were dropped on the floor, with green logs and a plausible 1.0.
    //
    // The `(GetTimerR(...)[2] >> 2) & 1` test is `lwz r11, 8(r3); extrwi r11, r11, 1, 29`
    // @0x823BD02C-0x823BD030: the word at interface+8 is mSimTimer.muFlags and bit 2 is
    // KU_FLAG_MULTIPLIER -- i.e. the GAME-STATE module's sim slow-mo request WINS, and the
    // director's is folded in only when the game state did not ask for one this frame. (The
    // old comment glossed it as "the director owns the timers" bit, which reads the priority
    // backwards.)
    //
    //
    // ⭐⭐ ORDER -- CORRECTED 2026-09-25 (FX-DIRECTOR2): this now runs where the console runs it,
    // at the END of the step (DoUpdate @0x823F0AF8 calls it at 0x823F1CFC, after
    // DoUpdate_NetworkPostSim), so it drains the request MainDirector::Update published in THIS
    // step's DoUpdate_Director (0x82275148) and the next step's BridgeTimers snapshot carries it
    // to the world. It used to run mid-step, between the world leg and the director (boot audit
    // F-P3-13 had flagged the position and deferred the move): every director time-scale request
    // was drained one step late and integrated one step after that. Measured on the h225 s80
    // crash cell: the hard stop's 0.000125 reached the world on the crash's FOURTH frame instead
    // of its third, so the impact frame that takes the car from 197 to 102 mph ran at full dt.
    // The game-state requests were never affected (their legs run before this one either way).
    // ------------------------------------------------------------------------------------
    void BrnGameModule::UpdateTimers(
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput,
        const BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutput)
    {
        lpGameStateOutput->LockForRead();
        lpDirectorOutput->LockForRead();
        mTimerRequestInterface.Append(*lpGameStateOutput->GetTimerRequestInterface());
        // A time-step request of the game state wins over the director's.
        if (!lpGameStateOutput->GetTimerRequestInterface()->GetSimTimerRequests()->IsMultiplierRequested())
        {
            mTimerRequestInterface.Append(*lpDirectorOutput->GetTimerRequestInterface());
        }
        lpDirectorOutput->UnlockForRead();
        lpGameStateOutput->UnlockForRead();
        mTimerRequestInterface.ApplyToTimers(&mGameTimer, &mSimTimer);
        mGameTimer.Update();
        mSimTimer.Update();
    }

    // ------------------------------------------------------------------------------------
    // BridgeTimers  @ 0x823BD150   -- ⭐ THE FRAME TIMESTEP PUBLISH
    //
    //     *(gm+10095424) = 1.0f;  *(gm+10095420) = 0;      // the game TimerRequests reset
    //     *(gm+10095432) = 1.0f;  *(gm+10095428) = 0;      // the sim  TimerRequests reset
    //     TimerStatusInterface::StoreTimers(gm+10095372, gm+10095316, gm+10095344);
    //     LockForWrite(directorInput);
    //       <48-byte copy of gm+10095372 into DirectorIO::InputBuffer::GetTimerStatusInterface()>
    //     UnlockForWrite(directorInput);
    //
    // ⭐ THE TWO RESETS ARE LIVE (2026-08-28, crash-slomo transport wave). They are the RESET
    // half of the accumulate-and-reset cycle whose accumulate half UpdateTimers above now runs;
    // the old note gated them on "with no producers there is nothing to clear", which stopped
    // being true the moment the drive-thru and the director started posting. Without them the
    // accumulator's KU_FLAG_MULTIPLIER latches on the first request and the last multiplier
    // sticks for the rest of the session.
    // The four console stores ARE TimerRequests::Clear inlined twice (asm @0x823BD198..0x823BD1A4;
    // see the body now in CgsTimerRequestInterface.h) -- mfMultiplier = 1.0f, muFlags = 0, per
    // half. ⚠️ 1.0f, not 0.0f: a zero here would drive the sim timer's scale target to zero and
    // stop the world.
    // The StoreTimers snapshot and the copy into the director input are the other live half:
    // without them the director input's timer status stays at DoUpdate_Director's zero-fill,
    // every TimerStatus::GetCurrentTimeStep() reads 0, and the whole camera-behaviour middle
    // advances by `speed * 0` per frame.
    //
    void BrnGameModule::BridgeTimers(BrnDirector::DirectorIO::InputBuffer* lpDirectorInput)
    {
        mTimerRequestInterface.Clear();

        mTimerStatusInterface.StoreTimers(&mGameTimer, &mSimTimer);

        // ARTIST 0x823BD1AC locks the input supplied by DoUpdate after StoreTimers.
        lpDirectorInput->LockForWrite();
        *lpDirectorInput->GetTimerStatusInterface() = mTimerStatusInterface;
        lpDirectorInput->UnlockForWrite();
    }

    // ------------------------------------------------------------------------------------
    // ARTIST 0x823CD170. Slot 3 holds the Director's GameState snapshot.
    void BrnGameModule::BridgeGameStateToDirector(
        BrnDirector::DirectorIO::InputBuffer* lpDirectorInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        BrnReplays::DirectorBridgeStaticLayout* lpStaticLayout = mDirectorBridgeSerialiser.GetStaticLayout();
        mDirectorBridgeSerialiser.Lock();

        if (mDirectorBridgeSerialiser.GetMode() == BrnReplays::BaseSerialiser::E_MODE_IDLE || mDirectorBridgeSerialiser.IsRecording())
        {
            // With no player car the index is -1 and ARTIST reads the slot before each array (0x823CD42C..0x823CD450, no test).
            const EActiveRaceCarIndex lePlayerRaceCarIndex = lpGameStateOutput->GetScoringOutputInterface()->mePlayerRaceCarIndex;
            const s32 liNoTakedowns = lpGameStateOutput->GetTakedownEventOutputQueue()->GetLength();
            bool lbPlayerWasTakenDown = false;
            EActiveRaceCarIndex lePlayerKillerRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

            for (s32 liIndex = 0; liIndex < liNoTakedowns; ++liIndex)
            {
                const BrnGameState::TakedownEvent& lTakedown = lpGameStateOutput->GetTakedownEventOutputQueue()->GetEvent(liIndex);
                if (lTakedown.meVictimIndex == lePlayerRaceCarIndex)
                {
                    lbPlayerWasTakenDown = true;
                    lePlayerKillerRaceCarIndex = lTakedown.meAggressorIndex;
                    CGS_ASSERT_AT(lePlayerKillerRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                                  "lePlayerKillerRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_GAMEBRIDGEGAMESTATETOX_FILE, 228);
                    lpDirectorInput->SetPlayerKiller(lTakedown.meAggressorIndex);
                }
            }

            if (BrnReplays::DirectorBridgeStaticLayout* lpTakedownLayout = mDirectorBridgeSerialiser.GetStaticLayout())
            {
                lpTakedownLayout->mbPlayerTakenDown = lbPlayerWasTakenDown;
                lpTakedownLayout->miPlayerKiller = static_cast<s8>(lePlayerKillerRaceCarIndex);
            }

            lpDirectorInput->GetGameActionQueue()->Append(*lpGameStateOutput->GetGameActionQueue());
            if (lpStaticLayout != 0)
            {
                lpStaticLayout->mGameActionQueue.Construct();
                lpStaticLayout->mGameActionQueue.Append(*lpGameStateOutput->GetGameActionQueue());
            }

            lpDirectorInput->SetPlayerTeam(static_cast<s32>(lpGameStateOutput->GetOnlineScoringOutputInterface()->maePlayerTeam[lePlayerRaceCarIndex]));
            lpDirectorInput->SetPlayerScoreData(&lpGameStateOutput->GetScoringOutputInterface()->maCarScoreData[lePlayerRaceCarIndex]);
            lpDirectorInput->SetPlayerComboWarningActive(lpGameStateOutput->GetScoringOutputInterface()->mbComboWarningActive);

            if (BrnReplays::DirectorBridgeStaticLayout* lpScoreLayout = mDirectorBridgeSerialiser.GetStaticLayout())
            {
                lpScoreLayout->mPlayerScoreData = lpGameStateOutput->GetScoringOutputInterface()->maCarScoreData[lePlayerRaceCarIndex];
            }
            const bool lbComboWarningActive = lpGameStateOutput->GetScoringOutputInterface()->mbComboWarningActive;
            if (BrnReplays::DirectorBridgeStaticLayout* lpComboLayout = mDirectorBridgeSerialiser.GetStaticLayout())
            {
                lpComboLayout->mbPlayerComboWarningActive = lbComboWarningActive;
            }

            CGS_ASSERT_AT(lpGameStateOutput->GetScoringOutputInterface(), "lpGameStateOutput->GetScoringOutputInterface()",
                          CGS_ARTIST_GAMEBRIDGEGAMESTATETOX_FILE, 256);
            lpDirectorInput->SetPlayerEliminated(lpGameStateOutput->GetScoringOutputInterface()->mabPlayerEliminated[lePlayerRaceCarIndex]);
            lpDirectorInput->SetModeTimeExpired(!(lpGameStateOutput->GetScoringOutputInterface()->mfModeTimeRemaining > 0.0f) &&
                                                lpGameStateOutput->GetScoringOutputInterface()->mbTimerActive);

            for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
                 leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
                 ++leActiveRaceCarIndex)
            {
                lpDirectorInput->SetVehicleTeam(leActiveRaceCarIndex,
                    static_cast<s32>(lpGameStateOutput->GetOnlineScoringOutputInterface()->maePlayerTeam[leActiveRaceCarIndex]));
            }
        }
        else if (mDirectorBridgeSerialiser.IsPreparing() || mDirectorBridgeSerialiser.IsRestoring())
        {
            mDirectorBridgeSerialiser.SetDataReady(true);
            mDirectorBridgeSerialiser.SetDataRestored(true);
        }
        else if (mDirectorBridgeSerialiser.IsPlaying() && !mDirectorBridgeSerialiser.IsStalled() && lpStaticLayout != 0)
        {
            bool lbPlayerWasTakenDown = false;
            s32 lePlayerKillerRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
            mDirectorBridgeSerialiser.GetPlayerTakedownInfo(&lbPlayerWasTakenDown, &lePlayerKillerRaceCarIndex);
            if (lbPlayerWasTakenDown)
            {
                CGS_ASSERT_AT(lePlayerKillerRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID,
                              "lePlayerKillerRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_GAMEBRIDGEGAMESTATETOX_FILE, 285);
                lpDirectorInput->SetPlayerKiller(static_cast<EActiveRaceCarIndex>(lePlayerKillerRaceCarIndex));
            }
            lpDirectorInput->GetGameActionQueue()->Append(lpStaticLayout->mGameActionQueue);
            lpDirectorInput->SetPlayerScoreData(&mDirectorBridgeSerialiser.GetPlayerScoreData());
        }

        mDirectorBridgeSerialiser.Unlock();
    }

    // ------------------------------------------------------------------------------------
    // ⭐⭐ BridgeGameStateToWorld  @ 0x823E1890
    //
    // Twelve transfers, no branches -- the entire console body is `mr r3,r30 / bl <getter> /
    // mr r4,r3 / mr r3,r31 / bl <setter>` twelve times over. Called by DoUpdate_World
    // @0x823E8BD0 with this sub-step's world UPDATE INPUT buffer (r4) and the game-state
    // module's OUTPUT buffer (r5). The caller owns both locks (world input write-locked,
    // game-state output read-locked); every accessor below asserts one or the other, which is
    // how the console proves that bracket.
    //
    // WHY THE FIRST LINE IS THE POINT OF THE WHOLE FUNCTION. It is the ONLY producer of the
    // world update input buffer's game-action queue in the entire image.
    // WorldModule::HandleGameActions (0x827C44D8), WorldModule::BridgeInputToEntityModules
    // (0x827ADF88) and WorldModule::BridgeActionsTo{Physics,Traffic}Module all DRAIN
    // UpdateInputBuffer::GetGameActionQueue(); nothing else ever fills it. Until now every one
    // of them was draining a queue that could not be non-empty, so no game action reached the
    // world at all -- including ResetPlayerCarAction (type 0), the record CarSelectManager
    // builds to place the player's car at a junkyard spawn location.
    //
    // FIVE of the twelve getters are UNNAMED in the ARTIST exports (sub_823B96F0 /
    // sub_823B9840 / the truncated "BrnGameState::GameStateM" @0x823B9AE0 / sub_823B9B88 /
    // sub_823BA038) and TWO are INLINED (the bridge computes `+173240` and `+175976` itself,
    // asm 0x823E1938 and 0x823E1948). All seven are identified at their accessors in
    // BrnGameStateModuleIO.h by the member offset each returns plus its assert's own
    // __FILE__/__LINE__ -- the same recovery route GetGameActionQueue() const already used.
    //
    // FLAG (home): the declared home is GameSource/Game/GameBridgeGameStateToX.cpp, alongside
    // its five siblings. The body sits HERE for the same reason BridgeGameStateToDirector's
    // does. Re-home both bridges there when this file's bridge family is consolidated.
    //
    // ⚠️ ONE DELIBERATE DEVIATION FROM A LITERAL TRANSCRIPTION, and it is load-bearing. The
    // console passes the scoring snapshots as raw addresses because there the source span and
    // the destination slice are both 2736 bytes. MEASURED on this x64 build:
    // sizeof(GameStateModuleIO::ScoringOutputInterface) == 2672, while
    // BrnWorldIO::SetScoringInterface still memcpy's the console's 2736. So the source goes
    // through GetScoringOutputInterface(), whose storage is deliberately kept at the CONSOLE's
    // width -- see the ⚠️ at that accessor. Without that the bridge would over-read the source
    // by 64 bytes every frame.
    // ------------------------------------------------------------------------------------
    void BrnGameModule::BridgeGameStateToWorld(
        BrnWorldIO::UpdateInputBuffer* lpWorldInput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        // ARTIST 0x823E1890..0x823E1980 holds no assert: the PC-era null checks of both parameters are gone.

        // 1. the GAME-ACTION queue (sub_823B96F0 -> AppendGameActionQueue 0x823C8B80). Both
        //    sides are the same CgsModule::VariableEventQueue<13312,16> instantiation.
        lpWorldInput->AppendGameActionQueue(lpGameStateOutput->GetGameActionQueue());

        // 2. the takedown-event queue (sub_823B9840 -> AppendTakedownEventQueue 0x823C8C38).
        //    FLAG cross-home cast: GameStateModuleIO::TakedownEventOutputQueueType is still a
        //    forward-declared incomplete class; BrnWorldIO names the same X360 payload as the
        //    committed EventQueue<BrnGameState::TakedownEvent,8>.
        lpWorldInput->AppendTakedownEventQueue(
            reinterpret_cast<const BrnWorldIO::TakedownEventQueue*>(
                lpGameStateOutput->GetTakedownEventOutputQueue()));

        // 3/4. the active-payback pair (0x823B9E28 / 0x823B9ED8 -> 0x823B4F50 / 0x823B5000)
        lpWorldInput->SetActivePaybackType(lpGameStateOutput->GetActivePaybackType());
        lpWorldInput->SetActivePaybackAggressor(lpGameStateOutput->GetActivePaybackAggressor());

        // 5. the trigger-management interface (0x823B9AE0 -> 0x823DB778). Both sides are the
        //    committed BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface now.
        lpWorldInput->AppendTriggerManagementInputInterface(
            lpGameStateOutput->GetTriggerManagementInputInterface());

        // 6. the trigger-query interface (sub_823B9B88 -> 0x823C8CF0). Both sides are the same
        //    VariableEventQueue<4096,16> instantiation.
        lpWorldInput->AppendTriggerQueryInputInterface(
            lpGameStateOutput->GetTriggerQueryInputInterface());

        // 7. the race-car race-distance interface (sub_823BA038 -> 0x823B4A58).
        //    FLAG cross-home cast: BrnWorldIO models this payload as its own 10-word slice.
        lpWorldInput->SetRaceCarRaceDistanceInterface(
            reinterpret_cast<const BrnWorldIO::RaceCarRaceDistanceInterface*>(
                lpGameStateOutput->GetRaceCarRaceDistanceInterface()));

        // 8/9. the two scoring snapshots (INLINED on X360 -> 0x823B4B28 / 0x823B4BE0).
        //      FLAG cross-home casts; see the ⚠️ in the banner for the 2736-vs-2672 span.
        lpWorldInput->SetScoringInterface(
            reinterpret_cast<const BrnWorldIO::ScoringInterface*>(
                lpGameStateOutput->GetScoringOutputInterface()));
        lpWorldInput->SetOnlineScoringInterface(
            reinterpret_cast<const BrnWorldIO::OnlineScoringInterface*>(
                lpGameStateOutput->GetOnlineScoringOutputInterface()));

        // 10. the controller-active flag (0x823B9F88 -> 0x823B4C98)
        lpWorldInput->SetControllerActive(lpGameStateOutput->GetControllerActive());
    }

    // =========================================================================================
    // BridgeEntityToEffects  @0x823CDF00 -- the WORLD -> EFFECTS bridge.
    //
    // Register decode (the pseudocode's argument numbering is scrambled; the asm is not):
    //   r3 this, r4 the world UpdateOutputBuffer, r5 the effects InputBuffer, r6 the update set.
    // Six installs, in the console's order, plus the eight-slot boost copy:
    //   SetContactSpyInterface(world->GetContactSpyInterface())
    //   SetDeformationInterface(world->GetDeformationOutputInterface())
    //   SetPropVFXLocatorQueue(world->GetPropVFXLocatorQueue())
    //   SetActiveRaceCarInterface( (updateSet & 0x100) ? GetReplayActiveRaceCarOutputInterface()
    //                                                  : GetActiveRaceCarOutputInterface() )
    //   -- then for i in 0..7: nine words from (interface + 0x210) + i*0x24 into
    //      (effectsIn + 4) + i*0x24. That is SetBoostInfoN(i, GetBoostOutputInfoN(i)) inlined:
    //      the two asserts the loop carries are GetBoostOutputInfoN's own bound checks
    //      (BrnRaceCarEntityModuleOutputInterface.h:1157/:1158), and 0x210 == 528 is exactly
    //      RCEntityActiveRaceCarOutputInterface::maBoostOutputInfo.
    //   SetVehiclePhysicalStateQueue(world->GetVehicleOutputInterface() + 0x2620)
    //   SetEffectsEnvironmentInterface(world->GetEffectsEnvironmentInterface())
    //   SetTriangleCacheInterface(world->GetTriangleCacheInterface())
    // =========================================================================================
    void BrnGameModule::BridgeEntityToEffects(const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
                                              BrnEffects::EffectsIO::InputBuffer* lpEffectsInputBuffer,
                                              BrnUpdateSet leUpdateSet)
    {
        typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCars;

        lpEffectsInputBuffer->SetContactSpyInterface(lpWorldOutputBuffer->GetContactSpyInterface());
        lpEffectsInputBuffer->SetDeformationInterface(lpWorldOutputBuffer->GetDeformationOutputInterface());
        lpEffectsInputBuffer->SetPropVFXLocatorQueue(lpWorldOutputBuffer->GetPropVFXLocatorQueue());

        // `rlwinm r11, r31, 0,23,23` == the update set's bit 8 (0x100): the replay source select.
        const ActiveRaceCars* lpActiveRaceCars =
            ((static_cast<u32>(leUpdateSet) & 0x100u) != 0)
                ? lpWorldOutputBuffer->GetReplayActiveRaceCarOutputInterface()
                : lpWorldOutputBuffer->GetActiveRaceCarOutputInterface();
        lpEffectsInputBuffer->SetActiveRaceCarInterface(lpActiveRaceCars);

        for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             ++leActiveRaceCarIndex)
        {
            lpEffectsInputBuffer->SetBoostInfoN(leActiveRaceCarIndex, lpActiveRaceCars->GetBoostOutputInfoN(leActiveRaceCarIndex));
        }

        // `addi r4, r11, 0x2620` -- the vehicle output interface's own physical-traffic queue.
        lpEffectsInputBuffer->SetVehiclePhysicalStateQueue(
            lpWorldOutputBuffer->GetVehicleOutputInterface()->GetTrafficStateQueue());   // +0x2620
        lpEffectsInputBuffer->SetEffectsEnvironmentInterface(
            lpWorldOutputBuffer->GetEffectsEnvironmentInterface());
        lpEffectsInputBuffer->SetTriangleCacheInterface(
            reinterpret_cast<const BrnEffects::EffectsIO::InputBuffer::InTriangleCacheInterface*>(
                lpWorldOutputBuffer->GetTriangleCacheInterface()));
    }

    // =========================================================================================
    // DoUpdate_Effects  @0x823DD0A8 -- the EFFECTS leg of the per-frame cascade.
    //
    // The ARTIST helper checks and locks the six source buffers before copying into the effects input.
    //
    void BrnGameModule::DoUpdate_Effects(CgsModule::IOBufferStack* lpInputBufferStack,
                                         CgsModule::IOBufferStack* lpOutputBufferStack,
                                         const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer,
                                         BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
                                         BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
                                         BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer,
                                         BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplaysPreSimOutputBuffer,
                                         BrnSound::Module::Io::RootPreUpdateOutputBuffer* lpSoundPreUpdateOutputBuffer,
                                         BrnEffects::EffectsIO::OutputBuffer* lpEffectsOutputBuffer,
                                         bool lbSuspendEffects,
                                         BrnUpdateSet leUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Effects);

        CgsModule::IOHelper<BrnEffects::EffectsIO::InputBuffer> lEffectsInput(lpInputBufferStack, "Effects");
        CgsModule::LockBuffersForIO(static_cast<BrnEffects::EffectsIO::InputBuffer*>(lEffectsInput),
            lpDirectorOutputBuffer, lpInputOutputBuffer, lpWorldOutputBuffer, lpGameStateOutputBuffer,
            lpReplaysPreSimOutputBuffer, lpSoundPreUpdateOutputBuffer);

        lEffectsInput->SetTimerStatusInterface(&mTimerStatusInterface);
        lEffectsInput->SetCameraInput(lpDirectorOutputBuffer->GetCameraOutput());

        // ARTIST 823DD180 reads pad 0 action 3's pressed bit.
        const CgsInput::InputIO::PadOutputInformation* lpPad = lpInputOutputBuffer->GetPadInfo(0);
        if (lpPad->maActionInfo[3].IsPressed())
            mEffectsModule.RestartEffects();

        BridgeEntityToEffects(lpWorldOutputBuffer, lEffectsInput, leUpdateSet);

        const BrnGameState::GameStateModuleIO::OutputBuffer* lpcGameStateOutputBuffer = lpGameStateOutputBuffer;
        lEffectsInput->GetGameActionQueue()->Append<13312, 16>(*lpcGameStateOutputBuffer->GetGameActionQueue());
        const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpcReplayOutputBuffer = lpReplaysPreSimOutputBuffer;
        lEffectsInput->SetReplayStatusInterface(lpcReplayOutputBuffer->GetStatusInterface());
        lEffectsInput->SetAudioEffectsMessageQueue(
            &lpSoundPreUpdateOutputBuffer->GetPreUpdateOutput().GetAudioEffectsMessageQueue());
        lEffectsInput->SetSuspendEffects(lbSuspendEffects);

        CgsModule::UnlockBuffersForIO(static_cast<BrnEffects::EffectsIO::InputBuffer*>(lEffectsInput),
            lpDirectorOutputBuffer, lpInputOutputBuffer, lpWorldOutputBuffer, lpGameStateOutputBuffer,
            lpReplaysPreSimOutputBuffer, lpSoundPreUpdateOutputBuffer);

        mEffectsModule.Update(lpInputBufferStack, lpOutputBufferStack,
                              lEffectsInput, lpEffectsOutputBuffer, leUpdateSet);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Effects);
    }

    //
    // Once per director update, AFTER DirectorModule::Update has published the frame's camera, the PUBLISHED eye
    // is put through the console's own WORLD tests. These diagnostic queries are staged separately from
    // the director's camera queries on a private SceneManagerIO::InputBuffer_Query and
    // answered by the same WorldModule::ExternalSceneQueriesUpdate the closure uses, so every answer comes from
    // SceneManagerModule::ProcessVolumeTestDeepest / ProcessLineTestNearest's world arms (flags 2, world only --
    // no entity candidates, so no fine-module kernel is reached by the lines):
    //   in     the 0.1 m sphere (flt_82004014, VisibilityCollisionPolicy's own camera-in-geometry test) at the eye
    //          intersects the world;
    //   above  a nearest line from 200 m above the eye DOWN to the eye hits a surface (the world is single-sided:
    //          a hit means a surface facing up lies above the eye);
    //   below  a nearest line from the eye DOWN 200 m hits a surface;
    //   occA / occB  a nearest line eye -> player car / car -> eye hits the world (both directions, as
    //          VisibilityTest does, because a single-sided wall only answers from its front);
    // UNDER (below the map) = above && !below; OCC = occA || occB. One line per update, capped. The arbitrator
    // state that owns each frame is read off BRN_CRASHCAM_DIAG's "[crashcam] container current state" lines.
    // DELETE-WHEN: the owner's camera-collision item is closed.
    // ============================================================================
    namespace
    {
        const s32 KI_CAMCOLLIDE_MAX_LINES    = 30000;
        const f32 KF_CAMCOLLIDE_PROBE_METRES = 200.0f;

    }

    // ARTIST 823E8DE0. The caller owns Director input and all producer outputs.
    // Only the three scene-query buffers below are local to this wrapper.
    void BrnGameModule::DoUpdate_Director(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        BrnDirector::DirectorIO::InputBuffer* lpDirectorInputBuffer,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutputBuffer,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
        const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplayOutputBuffer,
        BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer,
        BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director);
        if ((lUpdateSet & 0x20) == 0)
        {
            CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director_Bridge);
            if (mDirectorBridgeSerialiser.IsPlaying())
                mDirectorBridgeSerialiser.Read();
            CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::InputBuffer_Query>
                lpSceneInputBuffer_Query(lpInputBufferStack, "SceneQuery");
            CgsModule::IOHelper<BrnDirector::DirectorIO::SceneQueryInputBuffer>
                lpDirectorSceneQueryInputBuffer(lpInputBufferStack, "DirectorSQ");
            CgsModule::LockBuffersForIO(lpDirectorInputBuffer, lpInputModuleOutputBuffer, lpGameStateOutputBuffer,
                lpWorldOutputBuffer, lpReplayOutputBuffer);
            BridgeControllerToDirector(lpDirectorInputBuffer, lpInputModuleOutputBuffer);
            BridgeWorldToDirector(lpDirectorInputBuffer, lpWorldOutputBuffer);
            BridgeGameStateToDirector(lpDirectorInputBuffer, lpGameStateOutputBuffer);
            // ARTIST 0x823E8F00..0x823E8F2C copies the flag byte itself (no `!= 0` normalisation) when neither
            // test stops it, and stores zero otherwise: a conditional copy, not an `&&` chain.
            lpDirectorInputBuffer->SetSimPaused(((lUpdateSet & 0x100) == 0 && !mbOnline) ? mbSimPaused : false);
            if (mDirectorBridgeSerialiser.IsRecording())
                mDirectorBridgeSerialiser.Write();
            CgsModule::UnlockBuffersForIO(lpDirectorInputBuffer, lpInputModuleOutputBuffer, lpGameStateOutputBuffer,
                lpWorldOutputBuffer, lpReplayOutputBuffer);
            CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director_Bridge);
            {
                CgsModule::IOHelper<BrnDirector::DirectorIO::SceneQueryOutputBuffer>
                    lpDirectorSceneQueryOutputBuffer(lpOutputBufferStack, "DirectorSQ");
                mDirectorModule.PreSceneQueryUpdate(lpInputBufferStack, lpOutputBufferStack,
                    lpDirectorInputBuffer, lpDirectorOutputBuffer, lpDirectorSceneQueryOutputBuffer, lUpdateSet);
                CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director_Bridge);
                CgsSceneManager::SceneManagerIO::InputBuffer_Query* const lpQuery = lpSceneInputBuffer_Query;
                const BrnDirector::DirectorIO::SceneQueryOutputBuffer* const lpOutput = lpDirectorSceneQueryOutputBuffer;
                CgsModule::LockBuffersForIO(lpQuery, lpOutput);
                lpQuery->GetSceneQueryInterface()->Append(*lpOutput->GetSceneQueryInterface());
                CgsModule::UnlockBuffersForIO(lpQuery, lpOutput);
                CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director_Bridge);
            }
            {
                CgsModule::IOHelper<CgsSceneManager::SceneManagerIO::OutputBuffer>
                    lpExternalSceneQueryOutputBuffer(lpOutputBufferStack, "DirectorESQ");
                CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director_SQ);
                mWorldModule.ExternalSceneQueriesUpdate(lpInputBufferStack, lpOutputBufferStack,
                    lpSceneInputBuffer_Query, lpExternalSceneQueryOutputBuffer, lUpdateSet);
                CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director_SQ);
                CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director_Bridge);
                BrnDirector::DirectorIO::SceneQueryInputBuffer* const lpInput = lpDirectorSceneQueryInputBuffer;
                const CgsSceneManager::SceneManagerIO::OutputBuffer* const lpResults = lpExternalSceneQueryOutputBuffer;
                CgsModule::LockBuffersForIO(lpInput, lpResults);
                lpInput->GetResultsQueue()->Append(*lpResults->GetResultsQueue());
                CgsModule::UnlockBuffersForIO(lpInput, lpResults);
                CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director_Bridge);
            }
            {
                CgsModule::IOHelper<BrnDirector::DirectorIO::SceneQueryOutputBuffer>
                    lpDirectorSceneQueryOutputBuffer(lpOutputBufferStack, "DirectorSQ");
                mDirectorModule.Update(lpInputBufferStack, lpOutputBufferStack, lpDirectorInputBuffer,
                    lpDirectorOutputBuffer, lpDirectorSceneQueryInputBuffer, lpDirectorSceneQueryOutputBuffer);
            }
            lpDirectorOutputBuffer->LockForRead();
            if (lpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(
                    BrnDirector::Camera::CameraState::E_FLAG_RECORD_METRICS))
            {
                mbTakeMetrics = true;
                mRecordMetricsCamMatrix = lpDirectorOutputBuffer->GetCameraOutput()->GetTransform();
            }
            if (lpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(
                    BrnDirector::Camera::CameraState::E_FLAG_SEND_METRICS))
                mbSendMetrics = true;
            lpDirectorOutputBuffer->UnlockForRead();
        }
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director);
    }

    // ARTIST 823DCE38: a separate supplied-IO post-GUI leg.
    void BrnGameModule::DoUpdate_DirectorPostGUI(
        CgsModule::IOBufferStack* lpInputStack,
        CgsModule::IOBufferStack* lpOutputStack,
        BrnDirector::DirectorIO::InputBuffer* lpDirectorInput,
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput,
        BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutput)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director);
        CgsModule::LockBuffersForIO(lpDirectorInput, lpGuiOutput);
        BridgeGuiToDirector(lpDirectorInput, lpGuiOutput);
        CgsModule::UnlockBuffersForIO(lpDirectorInput, lpGuiOutput);
        mDirectorModule.PostGuiUpdate(lpInputStack, lpOutputStack,
            lpDirectorInput, lpDirectorOutput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director);
    }

    void BrnGameModule::DoUpdate_GUI(
        CgsModule::IOBufferStack* lpInputStack,
        CgsModule::IOBufferStack* lpOutputStack,
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
        CgsGui::ViewIO::InputBuffer* lpViewInput,
        const CgsInput::InputIO::OutputBuffer* lpInputOutput,
        const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplayOutput,
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput,
        CgsGui::ModelIO::OutputBuffer* lpModelOutput,
        BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutput,
        BrnSound::Module::Io::RootOutputBuffer* /*lpSoundOutput*/,
        BrnResource::GameDataIO::InputBuffer* lpResourceInput,
        const BrnResource::GameDataIO::OutputBuffer* lpResourceOutput,
        BrnUpdateSet lUpdateSet, u32 luStartPressedPort)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GUI);
        CgsDev::PerfMonCpu::StartMonitor(BrnGui::GuiPerfmons::miGuiModuleUpdate);
        lpGuiOutput->Clear();
        lpModelOutput->Clear();
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GUI_Bridge);
        const BrnDirector::DirectorIO::OutputBuffer* const lpDirectorRead = lpDirectorOutput;
        CgsModule::LockBuffersForIO(lpGuiInput, lpInputOutput, lpGameStateOutput,
            lpWorldOutput, lpReplayOutput, lpDirectorRead);
        BridgeWorldToGui(lpGuiInput, lpWorldOutput);
        BridgeControllerToGui(lpGuiInput, lpInputOutput);
        BridgeGameStateToGui(lpGuiInput, lpGameStateOutput);
        BridgeDirectorToGui(lpGuiInput, lpDirectorRead);
        BridgeReplayToGui(lpGuiInput, lpReplayOutput);
        lpNetworkOutput->LockForRead();
        BridgeNetworkToGui(lpGuiInput, lpNetworkOutput);
        lpNetworkOutput->UnlockForRead();
        // DWARF BrnGameModuleUpdateFunctions.cpp:633 / :640: two blocks, each with its own lRenderProgressBarEvent
        // (the -1 "no progress" event, and the counter's), each a GuiEventRenderProgressBar (event 225, the X360
        // id; one float, mProgressPercent) queued through AddGuiEvent<GuiEventRenderProgressBar>, which ARTIST
        // inlines: GetGuiEvents + AddEvent in both arms (0x823F0880 / 0x823F0914).
        if ((lUpdateSet & 0x80) != 0)
        {
            BrnGui::GuiEventRenderProgressBar lRenderProgressBarEvent;
            lRenderProgressBarEvent.mProgressPercent = -1.0f;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lRenderProgressBarEvent);
        }
        else
        {
            // DWARF :641 / :642: the function's static sfProgressCounter (BSS-zeroed at native 0x82FAEBC4, ARTIST
            // 0x823F0758) and `const sfProgressCounterInc`, which advances it by 0.5 on frames whose update set lacks
            // 0x80; the call list is VecFloat::VecFloat x2, rw::math::vpu::Modulo, VecFloat::operator float (ARTIST
            // inlines the modulo, the counter wrapping at 100).
            BrnGui::GuiEventRenderProgressBar lRenderProgressBarEvent;
            static f32 sfProgressCounter;
            const f32 sfProgressCounterInc = 0.5f;
            sfProgressCounter = rw::math::vpu::Modulo(rw::math::vpu::VecFloat(sfProgressCounter + sfProgressCounterInc),
                                                      rw::math::vpu::VecFloat(100.0f));
            lRenderProgressBarEvent.mProgressPercent = sfProgressCounter;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lRenderProgressBarEvent);
        }
        if (luStartPressedPort != CgsInput::KU_NUMBER_OF_PADS)
        {
            // DWARF BrnGameModuleUpdateFunctions.cpp:651 lEvent: the port rides in a GuiEventSetPlayer0ControllerPort
            // (event 143, one word), queued through the inlined AddGuiEvent<> as ARTIST does.
            BrnGui::GuiEventSetPlayer0ControllerPort lEvent;
            lEvent.miPort = luStartPressedPort;
            lpGuiInput->GetGuiEvents()->AddGuiEvent(lEvent);
        }
        BridgeGameToGui(lpGuiInput);
        CgsModule::UnlockBuffersForIO(lpGuiInput, lpInputOutput, lpGameStateOutput,
            lpWorldOutput, lpReplayOutput, lpDirectorRead);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GUI_Bridge);
        lpResourceInput->LockForWrite();
        lpResourceOutput->LockForRead();
        if (!mbDiskError)
            mGuiModule.Update(lUpdateSet, lpInputStack, lpOutputStack,
                lpGuiInput, lpGuiOutput, lpModelOutput, lpViewInput,
                lpResourceInput, lpResourceOutput, true);
        lpResourceOutput->UnlockForRead();
        lpResourceInput->UnlockForWrite();
        lpGuiOutput->LockForRead();
        BridgeGuiToGame(lpGuiOutput);
        lpGuiOutput->UnlockForRead();
        CgsDev::PerfMonCpu::StopMonitor(BrnGui::GuiPerfmons::miGuiModuleUpdate);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GUI);
    }

    // ARTIST 823BD0A8. GameState requests override the previous frame type,
    // after which both fields in the shared request are cleared.
    void BrnGameModule::UpdateFrameRateType(
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        lpGameStateOutput->LockForRead();
        mFrameRateTypeRequestInterface.Append(*lpGameStateOutput->GetFrameRateTypeRequestInterface());
        lpGameStateOutput->UnlockForRead();
        if (mFrameRateTypeRequestInterface.IsFrameRateTypeChangeRequested())
        {
            meFrameRateManagerType = mFrameRateTypeRequestInterface.GetRequestedFrameRateTypeChange();
        }
        mFrameRateTypeRequestInterface.Clear();
    }

    // ARTIST 823F0AF8 repeats this exact diagnostic after each module leg.
    // Keep the original source site numbers even though the expression is shared.
    static __forceinline void CheckUpdateMemory(u32& lruAvailableMemory, s32 liLine)
    {
        const u32 luNow = BrnResource::GetAvailableMemory();
        if (lruAvailableMemory != luNow)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                *CgsDev::Log::gpDebugPrint << "[" << liLine << ":"
                    << "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/BrnGameModule.cpp"
                    << "] Available memory changed from " << lruAvailableMemory
                    << " to " << luNow << "\n";
            lruAvailableMemory = luNow;
            if (BrnResource::Allocators::mbAssertOnMemoryChange)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("Memory check failed",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, liLine));
                CgsDev::Assert::EndAssert();
            }
        }
    }

    // ARTIST 823F0AF8. These ten local buffers live for exactly one simulation
    // step. The five static GUI/Director buffers belong to GameMain instead.
    void BrnGameModule::DoUpdate()
    {
        u32 luMemory = BrnResource::GetAvailableMemory();
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Director);
        CgsSystem::GetSystemTimerBaseTime();
        const BrnUpdateSet lInitialUpdateSet = ConstructUpdateSetFromFsm();
        CgsModule::IOHelper<CgsInput::InputIO::OutputBuffer> lpInputModuleOutputBuffer(mpUpdateInputBufferStack, "Input");
        CgsModule::IOHelper<BrnNetwork::BrnNetworkModuleIO::OutputBuffer> lpNetworkOutputBuffer(mpUpdateOutputBufferStack, "Network");
        CgsModule::IOHelper<BrnGameState::GameStateModuleIO::OutputBuffer> lpGameStateOutputBuffer(mpUpdateOutputBufferStack, "GameState");
        CgsModule::IOHelper<BrnWorldIO::UpdateOutputBuffer> lpWorldOutputBuffer(mpUpdateOutputBufferStack, "World");
        CgsModule::IOHelper<BrnDirector::DirectorIO::InputBuffer> lpDirectorInputBuffer(mpUpdateInputBufferStack, "Director");
        CgsModule::IOHelper<BrnSound::Module::Io::RootOutputBuffer> lpSoundOutputBuffer(mpUpdateOutputBufferStack, "Sound");
        CgsModule::IOHelper<BrnReplays::ReplayIO::OutputBuffer_PreSim> lpReplayPreSimOutputBuffer(mpUpdateOutputBufferStack, "ReplaysPreSim");
        CgsModule::IOHelper<BrnReplays::ReplayIO::OutputBuffer_PostSim> lpReplayPostSimOutputBuffer(mpUpdateOutputBufferStack, "ReplaysPostSim");
        CgsModule::IOHelper<BrnEffects::EffectsIO::OutputBuffer> lpEffectsOutputBuffer(mpUpdateOutputBufferStack, "Effects");
        CgsModule::IOHelper<BrnSound::Module::Io::RootPreUpdateOutputBuffer> lpSoundPreUpdateOutputBuffer(mpUpdateOutputBufferStack, "SoundPreUpdate");
        CgsInput::InputIO::OutputBuffer* const lpInputOutput = lpInputModuleOutputBuffer;
        BrnNetwork::BrnNetworkModuleIO::OutputBuffer* const lpNetworkOutput = lpNetworkOutputBuffer;
        BrnGameState::GameStateModuleIO::OutputBuffer* const lpGameStateOutput = lpGameStateOutputBuffer;
        BrnWorldIO::UpdateOutputBuffer* const lpWorldOutput = lpWorldOutputBuffer;
        BrnDirector::DirectorIO::InputBuffer* const lpDirectorInput = lpDirectorInputBuffer;
        BrnSound::Module::Io::RootOutputBuffer* const lpSoundOutput = lpSoundOutputBuffer;
        BrnReplays::ReplayIO::OutputBuffer_PreSim* const lpReplayPreOutput = lpReplayPreSimOutputBuffer;
        BrnReplays::ReplayIO::OutputBuffer_PostSim* const lpReplayPostOutput = lpReplayPostSimOutputBuffer;
        BrnEffects::EffectsIO::OutputBuffer* const lpEffectsOutput = lpEffectsOutputBuffer;
        BrnSound::Module::Io::RootPreUpdateOutputBuffer* const lpSoundPreOutput = lpSoundPreUpdateOutputBuffer;
        BrnResource::GameDataIO::InputBuffer* const lpGDMInput = mpGameDataModuleInputBuffer;
        const BrnResource::GameDataIO::OutputBuffer* const lpGDMOutput = mpGameDataModuleOutputBuffer;
        BridgeTimers(lpDirectorInput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Director);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_DebugManager);
        lpGDMOutput->LockForRead();
        const bool lbLiveUpdateInProgress = *lpGDMOutput->GetLiveUpdateStatus();
        lpGDMOutput->UnlockForRead();
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_DebugManager);
        if (!mpReusableLoadingScreenAllocator)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("mpReusableLoadingScreenAllocator",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 2008));
            CgsDev::Assert::EndAssert();
        }
        mpReusableLoadingScreenAllocator->FreeAll();
        CheckUpdateMemory(luMemory, 2013);
        const u32 liStartPressedPort = DoUpdate_InputPreWorld(mpUpdateInputBufferStack,
            mpUpdateOutputBufferStack, lpInputOutput);
        CheckUpdateMemory(luMemory, 2021);
        DoUpdate_NetworkPreSim(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpInputOutput, lpNetworkOutput, lInitialUpdateSet);
        CheckUpdateMemory(luMemory, 2033);
        DoUpdate_GameStatePreWorld(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpInputOutput, lpNetworkOutput, lpGameStateOutput, lInitialUpdateSet);
        CheckUpdateMemory(luMemory, 2048);
        DoUpdate_ReplaysPreSim(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpGameStateOutput, lpReplayPreOutput, lInitialUpdateSet);
        CheckUpdateMemory(luMemory, 2059);
        DoUpdate_GuiPreWorld(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            mpGuiOutputBuffer, mpGuiModelOutputBuffer, lpGDMInput);
        CheckUpdateMemory(luMemory, 2070);
        DoPreUpdate_Sound(mpUpdateOutputBufferStack, lpSoundPreOutput, mpGuiInputBuffer);
        CheckUpdateMemory(luMemory, 2079);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);
        const BrnUpdateSet lUpdateSet = ConstructUpdateSet(lpGameStateOutput,
            lpNetworkOutput, lpInputOutput, mpGuiModelOutputBuffer, lpReplayPreOutput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);
        CheckUpdateMemory(luMemory, 2094);
        DoUpdate_World(mpUpdateInputBufferStack, mpUpdateOutputBufferStack, lpInputOutput,
            lpNetworkOutput, lpGameStateOutput, mpGuiOutputBuffer, lpReplayPreOutput,
            lpSoundPreOutput, lpWorldOutput, lUpdateSet);
        CheckUpdateMemory(luMemory, 2112);
        DoUpdate_InputPostWorld(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpGameStateOutput, lpWorldOutput, liStartPressedPort);
        CheckUpdateMemory(luMemory, 2123);
        DoUpdate_Director(mpUpdateInputBufferStack, mpUpdateOutputBufferStack, lpDirectorInput,
            lpInputOutput, lpGameStateOutput, lpWorldOutput, lpReplayPreOutput,
            mpDirectorOutputBuffer, lUpdateSet);
        CheckUpdateMemory(luMemory, 2138);
        if (!mbSteppingFrames)
            DoUpdate_GUI(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
                mpGuiInputBuffer, mpGuiViewInputBuffer, lpInputOutput, lpNetworkOutput,
                lpGameStateOutput, lpWorldOutput, lpReplayPreOutput, mpGuiOutputBuffer,
                mpGuiModelOutputBuffer, mpDirectorOutputBuffer, lpSoundOutput,
                lpGDMInput, lpGDMOutput, lUpdateSet, liStartPressedPort);
        CheckUpdateMemory(luMemory, 2166);
        DoUpdate_DirectorPostGUI(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpDirectorInput, mpGuiOutputBuffer, mpDirectorOutputBuffer);
        CheckUpdateMemory(luMemory, 2177);
        DoUpdate_Effects(mpUpdateInputBufferStack, mpUpdateOutputBufferStack, lpInputOutput,
            lpGameStateOutput, lpWorldOutput, mpDirectorOutputBuffer, lpReplayPreOutput,
            lpSoundPreOutput, lpEffectsOutput, lbLiveUpdateInProgress, lUpdateSet);
        CheckUpdateMemory(luMemory, 2194);
        DoUpdate_Sound(mpUpdateInputBufferStack, mpUpdateOutputBufferStack, lpGameStateOutput,
            lpWorldOutput, mpDirectorOutputBuffer, lpReplayPreOutput, lpSoundOutput,
            mpGuiOutputBuffer, lpEffectsOutput, lUpdateSet);
        CheckUpdateMemory(luMemory, 2210);
        DoUpdate_ReplaysPostSim(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpWorldOutput, lpEffectsOutput, lpSoundOutput, mpDirectorOutputBuffer,
            mpGuiOutputBuffer, lpReplayPostOutput, lUpdateSet);
        CheckUpdateMemory(luMemory, 2225);
        DoUpdate_GameStatePostWorld(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpInputOutput, lpWorldOutput, mpGuiOutputBuffer, lpReplayPostOutput,
            mpDirectorOutputBuffer, lUpdateSet);
        CheckUpdateMemory(luMemory, 2239);
        DoUpdate_NetworkPostSim(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpGameStateOutput, lpWorldOutput, mpGuiOutputBuffer, lUpdateSet);
        CheckUpdateMemory(luMemory, 2253);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);
        UpdateTimers(lpGameStateOutput, mpDirectorOutputBuffer);
        CheckUpdateMemory(luMemory, 2260);
        UpdateFrameRateType(lpGameStateOutput);
        CheckUpdateMemory(luMemory, 2266);
        const BrnGameState::GameStateModuleIO::OutputBuffer* const lpGameStateRead = lpGameStateOutput;
        const BrnWorldIO::UpdateOutputBuffer* const lpWorldRead = lpWorldOutput;
        const BrnDirector::DirectorIO::OutputBuffer* const lpDirectorRead = mpDirectorOutputBuffer;
        const CgsGui::ModelIO::OutputBuffer* const lpModelRead = mpGuiModelOutputBuffer;
        const BrnSound::Module::Io::RootOutputBuffer* const lpSoundRead = lpSoundOutput;
        const CgsGui::CgsGuiModuleIO::OutputBuffer* const lpGuiRead = mpGuiOutputBuffer;
        const BrnReplays::ReplayIO::OutputBuffer_PreSim* const lpReplayRead = lpReplayPreOutput;
        CgsModule::LockBuffersForIO(lpGDMInput, lpGameStateRead, lpWorldRead,
            lpDirectorRead, lpModelRead, lpSoundRead, lpGuiRead, lpReplayRead);
        BridgeGuiToResource(lpGDMInput, lpModelRead, lpGuiRead);
        BridgeWorldToResource(lpGDMInput, lpWorldRead);
        lpGDMInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            lpDirectorRead->GetVaultRequestInterface()->mRequestQueue);
        lpGDMInput->AppendRequestInterface<512>(lpDirectorRead->GetResourceRequestInterface());
        lpGDMInput->AppendRequestInterface<3072>(lpGameStateRead->GetResourceRequestInterface());
        lpGDMInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            lpSoundRead->GetAttribSysRequestInterface()->mRequestQueue);
        lpGDMInput->GetRequestInterface()->mRequestQueue.Append(
            lpSoundRead->GetResourceRequestInterface()->mRequestQueue);
        lpGDMInput->AppendRequestInterface<1024>(lpReplayRead->GetGameDataRequestInterface());
        CgsModule::UnlockBuffersForIO(lpGDMInput, lpGameStateRead, lpWorldRead,
            lpDirectorRead, lpModelRead, lpSoundRead, lpGuiRead, lpReplayRead);
        CheckUpdateMemory(luMemory, 2281);
        lpInputOutput->LockForRead();
        BridgeInputToGame(lpInputOutput);
        lpInputOutput->UnlockForRead();
        CgsSystem::GetSystemTimerBaseTime();
        CgsSystem::GetSystemTimerFrequency();
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);
        CheckUpdateMemory(luMemory, 2308);
    }

    // ARTIST 823DC458: the original RendererIO -> WorldDispatch handoff. Locals are DWARF
    // BrnGameModule.cpp:2315..2365 (lpDispatchThreadInputBuffer, lUpdateSet, lpGDMInput, the five IOHelpers
    // and the two camera flags); the PS3 line table (BrnGameModule.cpp:2313..2487) gives the statement order.
    // STUCK 92.5 (owner ruling 2026-12-14: DWARF's locals only, no invented local). The X360-only live-update read of
    // mpGameDataModuleOutputBuffer below (no PS3 twin: the PS3 line table has no such statement and DWARF lists no
    // output-buffer local) is loaded by ARTIST into callee-saved r20 at 0x823DC518, next to lpGDMInput's load
    // (0x823DC508) and before the first IOHelper constructor call, then used at 0x823DC744. Written directly, the member
    // is read at its use (0x328: addis/addi/lwz, 1460 B vs ARTIST's 1464 B) and every later saved register is
    // numbered one lower. No DWARF-supported lever found; a local initialised at that point is not in DWARF.
    void BrnGameModule::DoDispatch()
    {
        DispatchThreadInputBuffer* const lpDispatchThreadInputBuffer = mDispatchThreadInputBufferManager.GetWriteBuffer();
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_RenderFX);
        mEffectsModule.PreRenderUpdate(lpDispatchThreadInputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_RenderFX);
        lpDispatchThreadInputBuffer->LockForWrite();
        lpDispatchThreadInputBuffer->SetIsStalled(mbStalled);
        lpDispatchThreadInputBuffer->UnlockForWrite();
        if (mbStalled)
            return;
        BrnUpdateSet lUpdateSet = ConstructUpdateSetFromFsm();
        BrnResource::GameDataIO::InputBuffer* lpGDMInput = mpGameDataModuleInputBuffer;
        // ARTIST 0x823DC518 also takes the output buffer here and keeps it to the live-update test; named as in DoUpdate (DWARF :1983).
        const BrnResource::GameDataIO::OutputBuffer* lpGDMOutput = mpGameDataModuleOutputBuffer;
        CgsModule::IOHelper<BrnWorldIO::DispatchInputBuffer> lpWorldDispatchInputBuffer(mpUpdateInputBufferStack, "WorldDispatch");
        CgsModule::IOHelper<BrnWorldIO::DispatchOutputBuffer> lpWorldDispatchOutputBuffer(mpUpdateOutputBufferStack, "WorldDispatch");
        CgsModule::IOHelper<RendererIO::InputBuffer> lpRendererInputBuffer(mpUpdateInputBufferStack, "Render");
        CgsModule::IOHelper<RendererIO::OutputBuffer> lpRendererOutputBuffer(mpUpdateOutputBufferStack, "Render");
        CgsModule::IOHelper<BrnEffects::EffectsIO::DispatchInputBuffer> lpEffectsDispatchInputBuffer(mpUpdateInputBufferStack, "EffectsDispatch");
        lpRendererInputBuffer->LockForWrite();
        mpDirectorOutputBuffer->LockForRead();
        BridgeDirectorToRender(lpRendererInputBuffer, mpDirectorOutputBuffer);
        mpDirectorOutputBuffer->UnlockForRead();
        lpRendererInputBuffer->UnlockForWrite();
        mpDirectorOutputBuffer->LockForRead();
        lpDispatchThreadInputBuffer->LockForWrite();
        bool lbIsRacingGameplayCamera = mpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(
            BrnDirector::Camera::CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA);
        bool lbIsRoadFollowingCamera = mpDirectorOutputBuffer->GetCameraOutput()->GetState().IsFlagSet(
            BrnDirector::Camera::CameraState::E_FLAG_ROAD_FOLLOWING_CAM);
        lpDispatchThreadInputBuffer->SetIsRenderingAtFullFrameRate(lbIsRacingGameplayCamera || lbIsRoadFollowingCamera);
        lpDispatchThreadInputBuffer->UnlockForWrite();
        mpDirectorOutputBuffer->UnlockForRead();
        mRenderModule.Update(mpUpdateInputBufferStack, mpUpdateOutputBufferStack, lpRendererInputBuffer, lpRendererOutputBuffer);
        lpEffectsDispatchInputBuffer->LockForWrite();
        lpWorldDispatchInputBuffer->LockForWrite();
        lpGDMInput->LockForWrite();
        lpRendererOutputBuffer->LockForRead();
        mpGuiInputBuffer->LockForWrite();
        BridgeRendererToWorld(lpWorldDispatchInputBuffer, lpRendererOutputBuffer);
        BridgeRendererToGui(mpGuiInputBuffer, lpRendererOutputBuffer);
        BridgeRendererToEffects(lpEffectsDispatchInputBuffer, lpRendererOutputBuffer);
        BridgeRendererToResource(lpGDMInput, lpRendererOutputBuffer);
        lpEffectsDispatchInputBuffer->UnlockForWrite();
        lpWorldDispatchInputBuffer->UnlockForWrite();
        lpGDMInput->UnlockForWrite();
        mpGuiInputBuffer->UnlockForWrite();
        lpWorldDispatchInputBuffer->LockForWrite();
        BridgeGameToWorldDispatch(lpWorldDispatchInputBuffer);
        lpWorldDispatchInputBuffer->UnlockForWrite();
        CgsModule::LockBuffersForIO(lpEffectsDispatchInputBuffer, mpDirectorOutputBuffer);
        lpEffectsDispatchInputBuffer->SetCameraInput(mpDirectorOutputBuffer->GetCameraOutput());
        CgsModule::UnlockBuffersForIO(lpEffectsDispatchInputBuffer, mpDirectorOutputBuffer);
        lpGDMOutput->LockForRead();
        if (*lpGDMOutput->GetLiveUpdateStatus())
            lUpdateSet &= static_cast<BrnUpdateSet>(~0x80u);
        lpGDMOutput->UnlockForRead();
        mWorldModule.GenerateFrustumQueries(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpWorldDispatchInputBuffer, lpWorldDispatchOutputBuffer, &lUpdateSet);
        if (!mbSteppingFrames)
        {
            CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_RenderGUI);
            mGuiModule.Render(mpGuiViewInputBuffer, mpGuiInputBuffer, lpRendererOutputBuffer);
            CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_RenderGUI);
        }
        mDispatchThreadInputBufferManager.GetWriteBuffer()->LockForWrite();
        mDispatchThreadInputBufferManager.GetWriteBuffer()->SetIsDiskError(mbDiskError);
        mDispatchThreadInputBufferManager.GetWriteBuffer()->UnlockForWrite();
        mWorldModule.GenerateDispatchLists(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
            lpWorldDispatchInputBuffer, lpWorldDispatchOutputBuffer, &lUpdateSet);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_RenderFX);
        lpWorldDispatchOutputBuffer->LockForRead();
        lpEffectsDispatchInputBuffer->LockForWrite();
        BridgeWorldToEffects_Dispatch(lpEffectsDispatchInputBuffer, lpWorldDispatchOutputBuffer);
        lpEffectsDispatchInputBuffer->UnlockForWrite();
        lpWorldDispatchOutputBuffer->UnlockForRead();
        lpEffectsDispatchInputBuffer->LockForRead();
        mEffectsModule.GenerateDispatchLists(mpUpdateInputBufferStack, lpEffectsDispatchInputBuffer, lpDispatchThreadInputBuffer);
        lpEffectsDispatchInputBuffer->UnlockForRead();
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_RenderFX);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_RenderAll);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_DebugManager);
        mGameDataModule.RenderDebug(lpGDMInput);
        DebugManagerRender(lpRendererOutputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_DebugManager);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_RenderAll);
        mRendererModulePerfmonsForREADONLYAccess = *lpRendererOutputBuffer->GetExternallyVisiblePerformanceMonitors();
        lpRendererOutputBuffer->UnlockForRead();
    }

    // @ BrnGameModule.cpp:1047 (X360 0x823BC868) - tear down the owned modules + the module base.
    // The X360 first clears a terminated flag (off +10094134) and destructs an off-path collision
    // generator (off +10095440) - both fall in the omitted member ranges of this incremental
    // layout - then calls Destruct() on all 11 engine modules in the order below, the module base,
    // and finally the network module. Reconstructed faithfully (the two off-path subsystem touches
    // are noted, not declared here). Not on the boot/loading path.
    void BrnGameModule::Destruct()
    {
        mbIsSysMenuShowing = false;
        mFrameRateManager.Destruct();
        mEffectsModule.Destruct();
        mSoundModule.Destruct();
        mDirectorModule.Destruct();
        mRenderModule.Destruct();
        mGameStateModule.Destruct();
        mGuiModule.Destruct();
        mInputModule.Destruct();
        mWorldModule.Destruct();
        mReplayModule.Destruct();
        mGameDataModule.Destruct();
        CgsModule::ModuleSingleBuffered::Destruct();
        mNetworkModule.Destruct();
    }

    // @ BrnGameModule.cpp:925 (X360 0x823CB2A8) - resumable staged release (counterpart of
    // Prepare). meReleaseStage is the resume point; a failed sub-release returns false so the
    // caller re-drives from the same stage. The release SEQUENCE is GUI -> sound -> hardware
    // (+input) -> game-data -> module base -> network -> done; the cases are written in that
    // execution order with fallthrough (the same resumable-switch shape as the module base's
    // ModuleSingleBuffered::Release), so entering at any stage runs the rest. Note the enum
    // values along that path are not monotonic (HARDWARE = 5 sits between SOUND = 2 and
    // GAMEDATAMODULE = 3); C++ fallthrough follows source order, not case value, so this is
    // exact - the Hex-Rays output only used gotos because its jump table sorts by case value.
    // Off-path touches (the System360HW release + two terminated-flag fields) are in this
    // layout's omitted ranges and noted. Not on the boot/loading path.
    bool BrnGameModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
        case E_RELEASESTAGE_GUI: goto release_gui;
        case E_RELEASESTAGE_SOUND: goto release_sound;
        case E_RELEASESTAGE_GAMEDATAMODULE: goto release_game_data;
        case E_RELEASESTAGE_MANAGER: goto release_manager;
        case E_RELEASESTAGE_HARDWARE: goto release_hardware;
        case E_RELEASESTAGE_NETWORK: goto release_network;
        case E_RELEASESTAGE_DONE: goto release_done;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("0",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1033));
            CgsDev::Assert::EndAssert();
            return false;
        }
    release_gui:
        meReleaseStage = E_RELEASESTAGE_GUI;
        if (!mGuiModule.Release()) return false;
    release_sound:
        meReleaseStage = E_RELEASESTAGE_SOUND;
        if (!mSoundModule.Release()) return false;
    release_hardware:
        meReleaseStage = E_RELEASESTAGE_HARDWARE;
        if (!mHardware.Release() || !mInputModule.Release()) return false;
    release_game_data:
        meReleaseStage = E_RELEASESTAGE_GAMEDATAMODULE;
        if (!mGameDataModule.Release()) return false;
        meReleaseStage++;
    release_manager:
        meReleaseStage = E_RELEASESTAGE_MANAGER;
        if (!CgsModule::ModuleSingleBuffered::Release()) return false;
        meReleaseStage++;
    release_network:
        if (!mNetworkModule.Release()) return false;
    release_done:
        mbIsSysMenuShowing = false;
        meReleaseStage = E_RELEASESTAGE_DONE;
        mePrepareStage = E_PREPARESTAGE_START;
        return true;
    }

    // operator++(EReleaseStage&, int) @ 0x823A8AD8 - POST-increment for the EReleaseStage stage
    // machine, used by Release() to advance meReleaseStage. X360 body: v1 = *a1; *a1 = *a1 + 1;
    // if (*a1 > 7) assert; return v1 -- save the old value, advance the stage, assert the advanced
    // value is still <= E_RELEASESTAGE_DONE (=7), and return the OLD value.
    //
    // FLAG (static-message assert): the X360 fires the assert with the literal expression string
    // "leEnumIndex <= BrnGameModule::E_RELEASESTAGE_DONE" at BrnGameModule.h:1443. We use the
    // committed CGS_ASSERT macro with that same expression text (the macro supplies __FILE__ /
    // __LINE__); the original's BrnGameModule.h:1443 site is NOT baked in.
    BrnGameModule::EReleaseStage operator++(BrnGameModule::EReleaseStage& leStage, int)
    {
        BrnGameModule::EReleaseStage leOld = leStage;
        leStage = static_cast<BrnGameModule::EReleaseStage>(leStage + 1);
        if (leStage > BrnGameModule::E_RELEASESTAGE_DONE)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("leEnumIndex <= BrnGameModule::E_RELEASESTAGE_DONE",
                CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\game\\BrnGameModule.h", 1443));
            CgsDev::Assert::EndAssert();
        }
        return leOld;
    }

    // ARTIST823EFBD0; DecFIGS329400 confirms bool GamePrepare().
    // The original receiver-count gates are three bundle completions, then five
    // acquire replies. The six acquire ids include the separately retained font.
    bool BrnGameModule::GamePrepare()
    {
        BrnResource::GameDataIO::InputBuffer* const lpGDMInput = mpGameDataModuleInputBuffer;
        const BrnResource::GameDataIO::OutputBuffer* const lpGDMOutput = mpGameDataModuleOutputBuffer;
        lpGDMInput->LockForWrite();
        lpGDMOutput->LockForRead();
        switch (meGamePrepareStage)
        {
        case E_GAMEPREPARESTAGE_START:
        case E_GAMEPREPARESTAGE_LOADBUNDLES:
            meGamePrepareStage = E_GAMEPREPARESTAGE_LOADBUNDLES;
            lpGDMInput->GetRequestInterface()->LoadBundle(
                &mGamePrepareReceiverQueue, 2, 10, "shaders.bndl", true);
            lpGDMInput->GetRequestInterface()->LoadBundle(
                &mGamePrepareReceiverQueue, 1, 10, "GlobalTextureDictionary.bin", false);
            lpGDMInput->GetRequestInterface()->LoadBundle(
                &mGamePrepareReceiverQueue, 0, 0, "Language\\Fonts\\Default.font", false);
        case E_GAMEPREPARESTAGE_WAITBUNDLES:
            meGamePrepareStage = E_GAMEPREPARESTAGE_WAITBUNDLES;
            if (mGamePrepareReceiverQueue.GetCount() < 3)
                break;
            mGamePrepareReceiverQueue.Clear();
            // Six separate RequestInterface<32768>::AcquireResource calls (DWARF GamePrepare's call
            // list, one GetRequestInterface per call: ARTIST 0x823EFD0C..0x823EFEA4); the sixth is the
            // debug font, pool 0.
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 0, 10,
                "gamedb://burnout5/Playground/GlobalTextures/blobbyshadow.TextureConfig2d?ID=240931");
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 1, 10,
                "gamedb://burnout5/Playground/GlobalTextures/cloud1density.TextureConfig2d?ID=381388");
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 2, 10,
                "gamedb://burnout5/Playground/GlobalTextures/cloud1quadrant.TextureConfig2d?ID=381382");
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 3, 10,
                "gamedb://burnout5/Playground/GlobalTextures/corona_atlas.TextureConfig2d?ID=297312");
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 4, 10,
                "gamedb://burnout5/Playground/GlobalTextures/glass_fracture.TextureConfig2d?ID=440917");
            lpGDMInput->GetRequestInterface()->AcquireResource(&mGamePrepareReceiverQueue, 5, 0,
                "default");
        case E_GAMEPREPARESTAGE_WAITACQUIRES:
            meGamePrepareStage = E_GAMEPREPARESTAGE_WAITACQUIRES;
            if (mGamePrepareReceiverQueue.GetLength() < 5)
                break;
            {
                // DWARF BrnGameModule.cpp:1651..1660: the five texture locals, then lpEvent, liSize and
                // liEventId (the queued event's type, 4 = an AcquireResourceResponse).
                renderengine::Texture* lpBlobbyShadow = NULL;
                renderengine::Texture* lpCloudDensityTexture = NULL;
                renderengine::Texture* lpCloudLightingTexture = NULL;
                renderengine::Texture* lpCoronaAtlas = NULL;
                renderengine::Texture* lpGlassFractureTexture = NULL;
                const CgsModule::Event* lpEvent;
                s32 liSize;
                s32 liEventId = mGamePrepareReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
                while (lpEvent)
                {
                    if (liEventId == 4)
                    {
                        // DWARF BrnGameModule.cpp:1668 lpAcquire; :1677 / :1686 / :1695 / :1704 / :1713 each case's
                        // ResourceHandle local. ARTIST copies the response's handle to the stack (ld / std at
                        // 0x823EFF64..) before it reads the resource memory out of the copy.
                        const CgsResource::Events::AcquireResourceResponse* const lpAcquire =
                            reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
                        switch (lpAcquire->GetEventId())
                        {
                        case 0:
                            {
                                CgsResource::ResourceHandle lBlobbyShadowHandle = lpAcquire->GetHandle();
                                lpBlobbyShadow = static_cast<renderengine::Texture*>(
                                    lBlobbyShadowHandle.GetResource()->GetMemoryResource());
                            }
                            break;
                        case 1:
                            {
                                CgsResource::ResourceHandle lCloudDensityHandle = lpAcquire->GetHandle();
                                lpCloudDensityTexture = static_cast<renderengine::Texture*>(
                                    lCloudDensityHandle.GetResource()->GetMemoryResource());
                            }
                            break;
                        case 2:
                            {
                                CgsResource::ResourceHandle lCloudLightingHandle = lpAcquire->GetHandle();
                                lpCloudLightingTexture = static_cast<renderengine::Texture*>(
                                    lCloudLightingHandle.GetResource()->GetMemoryResource());
                            }
                            break;
                        case 3:
                            {
                                CgsResource::ResourceHandle lCoronaAtlasHandle = lpAcquire->GetHandle();
                                lpCoronaAtlas = static_cast<renderengine::Texture*>(
                                    lCoronaAtlasHandle.GetResource()->GetMemoryResource());
                            }
                            break;
                        case 4:
                            {
                                CgsResource::ResourceHandle lGlassFractureHandle = lpAcquire->GetHandle();
                                lpGlassFractureTexture = static_cast<renderengine::Texture*>(
                                    lGlassFractureHandle.GetResource()->GetMemoryResource());
                            }
                            break;
                        case 5:
                            {
                                // DWARF CgsResourceHandle.h:368: the debug font takes the response's handle through
                                // SafeResourceHandle<Font>::operator=(const ResourceHandle&); ARTIST 0x823EFFC8..0x823EFFD8
                                // stores its two words.
                                mDebugFont = lpAcquire->GetHandle();
                                rw::IResourceAllocator* const lpAllocator =
                                    rw::ResourceAllocatorRegistry::GetDefaultAllocator();
                                mDebugFont->CreateTextureState(lpAllocator);
                                mDebugManager.SetDebugFont(mDebugFont);
                            }
                            break;
                        default:
                            CgsDev::Assert::BeginAssert();
                            CgsDev::Assert::FireAssert("Unexpected Event Id in BrnGameModule::GamePrepare",
                                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1741));
                            CgsDev::Assert::EndAssert();
                            break;
                        }
                    }
                    liEventId = mGamePrepareReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
                }
                // ARTIST 0x823F0048..0x823F00F0: five separate asserts (their text is the tested
                // expression; the first three test the pointer, the last two compare with NULL).
                CGS_ASSERT_AT(lpBlobbyShadow, "lpBlobbyShadow", CGS_ARTIST_FILE, 1751);
                CGS_ASSERT_AT(lpCloudDensityTexture, "lpCloudDensityTexture", CGS_ARTIST_FILE, 1752);
                CGS_ASSERT_AT(lpCloudLightingTexture, "lpCloudLightingTexture", CGS_ARTIST_FILE, 1753);
                CGS_ASSERT_AT(lpCoronaAtlas != NULL, "lpCoronaAtlas != NULL", CGS_ARTIST_FILE, 1754);
                CGS_ASSERT_AT(lpGlassFractureTexture != NULL, "lpGlassFractureTexture != NULL", CGS_ARTIST_FILE, 1755);
                CGS_ASSERT_AT(mRenderModule.PrepareAgain(lpBlobbyShadow, lpCloudDensityTexture, lpCloudLightingTexture,
                                                         lpCoronaAtlas, lpGlassFractureTexture),
                              "mRenderModule.PrepareAgain ( lpBlobbyShadow, lpCloudDensityTexture, lpCloudLightingTexture, lpCoronaAtlas, lpGlassFractureTexture )",
                              CGS_ARTIST_FILE, 1761);
                mGamePrepareReceiverQueue.Clear();
            }
        case E_GAMEPREPARESTAGE_GAMESTATE:
            {
                meGamePrepareStage = E_GAMEPREPARESTAGE_GAMESTATE;
                BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer;   // DWARF cpp:1766
                mpUpdateOutputBufferStack->CreateIOBuffer(&lpGameStateOutputBuffer, "GameState");
                if (!mGameStateModule.Prepare(lpGameStateOutputBuffer, mpUpdateOutputBufferStack,
                                              lpGDMOutput->GetAllocatorList()))
                {
                    lpGameStateOutputBuffer->LockForRead();
                    lpGDMInput->AppendRequestInterface<3072>(lpGameStateOutputBuffer->GetResourceRequestInterface());
                    lpGameStateOutputBuffer->UnlockForRead();
                    mpUpdateOutputBufferStack->DestroyIOBuffer(&lpGameStateOutputBuffer);
                }
                else
                {
                    mpUpdateOutputBufferStack->DestroyIOBuffer(&lpGameStateOutputBuffer);
                    lpGDMInput->UnlockForWrite();
                    lpGDMOutput->UnlockForRead();
                    return true;
                }
            }
            break;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Got into an unknown state",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1807));
            CgsDev::Assert::EndAssert();
            break;
        }

        // ARTIST 0x823F021C..0x823F03B8: the not-ready path. DWARF BrnGameModule.cpp:1805 / :1806 keep the
        // renderer pair in two IOHelpers (their CgsModuleIOHelper.h:52 / :57 asserts are the ctor / dtor
        // sites), destroyed in reverse order after CheckDiskError.
        CgsModule::IOHelper<RendererIO::InputBuffer> lpRendererInputBuffer(mpUpdateInputBufferStack, "Render");
        {
            CgsModule::IOHelper<RendererIO::OutputBuffer> lpRendererOutputBuffer(mpUpdateOutputBufferStack, "Render");
            mRenderModule.Update(mpUpdateInputBufferStack, mpUpdateOutputBufferStack,
                                 lpRendererInputBuffer, lpRendererOutputBuffer);
            lpRendererOutputBuffer->LockForRead();
            mpReusableLoadingScreenAllocator = lpRendererOutputBuffer->GetReusableLoadingScreenAllocator();
            lpRendererOutputBuffer->UnlockForRead();
            mDispatchThreadInputBufferManager.GetWriteBuffer()->LockForWrite();
            mDispatchThreadInputBufferManager.GetWriteBuffer()->ShowLoadingScreen();
            mDispatchThreadInputBufferManager.GetWriteBuffer()->SetIsDiskError(mbDiskError);
            mDispatchThreadInputBufferManager.GetWriteBuffer()->UnlockForWrite();
            lpGDMInput->UnlockForWrite();
            lpGDMOutput->UnlockForRead();
            CheckDiskError(lpGDMOutput);
        }
        return false;
    }

    // ARTIST823F03C8: resumable native module game-release sequence.
    bool BrnGameModule::GameRelease()
    {
        BrnResource::GameDataIO::InputBuffer* const lpResourceInput = mpGameDataModuleInputBuffer;
        const BrnResource::GameDataIO::OutputBuffer* const lpResourceOutput = mpGameDataModuleOutputBuffer;
        lpResourceInput->LockForWrite();
        lpResourceOutput->LockForRead();
        switch (meGameReleaseStage)
        {
        case E_GAMERELEASESTAGE_START:
        case E_GAMERELEASESTAGE_NETWORK:
            meGameReleaseStage = E_GAMERELEASESTAGE_NETWORK;
            if (!mNetworkModule.Release()) break;
        case E_GAMERELEASESTAGE_SOUND_MODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_SOUND_MODULE;
            if (!mSoundModule.Release()) break;
        case E_GAMERELEASESTAGE_DIRECTORMODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_DIRECTORMODULE;
            if (!mDirectorModule.Release()) break;
        case E_GAMERELEASESTAGE_GUIMODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_GUIMODULE;
            if (!mGuiModule.Release()) break;
        case E_GAMERELEASESTAGE_CONTROLLERMODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_CONTROLLERMODULE;
            if (!mInputModule.Release()) break;
        case E_GAMERELEASESTAGE_WORLDMODULE:
            {
                meGameReleaseStage = E_GAMERELEASESTAGE_WORLDMODULE;
                BrnWorldIO::UpdateOutputBuffer* lpWorldOutput;
                mpUpdateOutputBufferStack->CreateIOBuffer(&lpWorldOutput, "World");
                if (!mWorldModule.Release(mpUpdateOutputBufferStack, lpWorldOutput))
                {
                    BridgeWorldToResource(lpResourceInput, lpWorldOutput);
                    mpUpdateOutputBufferStack->DestroyIOBuffer(&lpWorldOutput);
                    break;
                }
                mpUpdateOutputBufferStack->DestroyIOBuffer(&lpWorldOutput);
            }
        case E_GAMERELEASESTAGE_RENDERMODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_RENDERMODULE;
            if (!mRenderModule.Release()) break;
        case E_GAMERELEASESTAGE_GAMESTATEMODULE:
            {
                meGameReleaseStage = E_GAMERELEASESTAGE_GAMESTATEMODULE;
                BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput;
                mpUpdateOutputBufferStack->CreateIOBuffer(&lpGameStateOutput, "GameState");
                if (!mGameStateModule.Release(lpGameStateOutput))
                {
                    const BrnGameState::GameStateModuleIO::OutputBuffer* const lpRead = lpGameStateOutput;
                    lpResourceInput->AppendRequestInterface<3072>(lpRead->GetResourceRequestInterface());
                    mpUpdateOutputBufferStack->DestroyIOBuffer(&lpGameStateOutput);
                    break;
                }
                mpUpdateOutputBufferStack->DestroyIOBuffer(&lpGameStateOutput);
            }
        case E_GAMERELEASESTAGE_REPLAYMODULE:
            meGameReleaseStage = E_GAMERELEASESTAGE_REPLAYMODULE;
            if (!mReplayModule.Release()) break;
        case E_GAMERELEASESTAGE_DONE:
            meGamePrepareStage = E_GAMEPREPARESTAGE_START;
            meGameReleaseStage = E_GAMERELEASESTAGE_DONE;
            lpResourceInput->UnlockForWrite();
            lpResourceOutput->UnlockForRead();
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            {
                CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
                lMessage << "Invalid game release stage\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 2809));
            }
            CgsDev::Assert::EndAssert();
            break;
        }
        lpResourceInput->UnlockForWrite();
        lpResourceOutput->UnlockForRead();
        return false;
    }

    // @ BrnGameModule.cpp:1253 (X360 0x823A8BB0) - start-of-update-frame hook. The X360 body is
    // exactly two statements:
    //   1. EffectsModule::StartOfFrame -> ParticleModule::StartOfFrame (DWARF _compile/BrnGameUnity.cpp:392-395
    //      names the call; both are inline, EffectsModule.h:277 / ParticleModule.h:309), compiled to ONE store:
    //      `lis r10, 0x88 ; ori r9, r10, 0x194C ; lfs f0, flt_82001CC0 (0.0) ; stfsx f0, r11, r9`
    //      (0x823A8BB0..0x823A8BC8) -- *(this + 0x88194C) = 0.0f. The particle module is this + 0x878B40
    //      (OnEndOfUpdateFrame hands ParticleModule::EndOfFrame exactly that: `addis r3, r30, 0x88 ; addi r3, r3,
    //      -0x74C0` at 0x823DC378), so the store is its mRenderData.mfCurrentTimeStep (+0x8E0C): the clear of the
    //      sum ParticleModule::Update builds over the frame's sim sub-steps (`+= rate * step`,
    //      0x8228185C..0x82281870). Every reader of the published record -- the spark ring, the trails, the
    //      debris jobs, the motion blur -- gets the frame's step, and 0.0 on a frame that ran no sub-step.
    //   2. `BrnRendererModule::StartOfFrame(this + 15808)` (the tail call at 0x823A8BCC): it rewinds the
    //      game-side dispatch-list ring the world modules fill this frame and opens the shader-constant table's
    //      frame on its bin.
    // ⛔ CORRECTED 2026-09-25 (FX-CRASHVFX): this banner used to read the store as "the frame lookback timer ...
    // not in this layout yet" and the body dropped it. On PC the particle step then grew from boot: the debris
    // integrated 21.8 s steps (scratch/bugtest/runs/fxcrashvfx_glass/20260925_113502), the spark ring, the trails
    // and the debris each carried a first-difference workaround, and the motion blur's zero-step arm never ran.
    // The PC calls this once per UPDATE frame, ahead of that frame's sub-steps, as the console's ThreadLayout does:
    // BrnMain.cpp's EngineUpdate loop runs OnStartOfUpdateFrame -> OnCompletionOfVsyncWait -> UpdateThread
    // (GameMain's `do { ... DoUpdate_Effects ... } while (liStep < miNumSimFramesRequired)`, then the flow
    // state's Render -> DoDispatch, which publishes the record) -> OnEndOfUpdateFrame -> DispatchThread.
    void BrnGameModule::OnStartOfUpdateFrame()
    {
        mEffectsModule.StartOfFrame();   // *(this + 0x88194C) = 0.0f  (0x823A8BB0..0x823A8BC8)
        mRenderModule.StartOfFrame();    // the tail call (0x823A8BCC)
    }

    // ARTIST 823DBBA0. This entry receives the IThreadClass subobject at
    // GameModule+0x640 (ctor 827E5F68..70, vtable820D1498); its two stall
    // bytes are the actual mbStalled and mbPrevStalled, after that base shift.
    void BrnGameModule::OnEndOfUpdateFrame()
    {
        bool lbStallModules = mbStalled || mbPrevStalled;
        CgsDev::PerfMonCpuMonitorData lMonitorDataDT;

        {
            DispatchThreadInputBuffer* const lpDispatchThreadInputBuffer = mDispatchThreadInputBufferManager.GetWriteBuffer();
            CgsDev::PerfMonCpuMonitorData lMonitorDataUT_Sim;
            CgsDev::PerfMonCpuMonitorData lMonitorDataUT_Render;
            CgsDev::PerfMonCpuMonitorData lMonitorDataUT_Debug;
            CgsDev::PerfMonCpuMonitorData lMonitorDataUT_Resource;
            f32 lfUT_Total;
            f32 lfDT_Total;
            f32 lfGpuTotal;
            bool lbUpdateThreadOver = false;
            bool lbDispatchThreadOver = false;
            bool lbGpuOver = false;

            const f32 lfMaxCpuPercentage = 98.0f;   // 0x82039314
            const f32 lfMaxGpuPercentage = 94.0f;   // 0x82039310

            CgsDev::PerfMonCpu::GetMonitorData(mCpuMonitors.miUT_EachUpdate, &lMonitorDataUT_Sim);
            CgsDev::PerfMonCpu::GetMonitorData(mCpuMonitors.miUT_RenderAll, &lMonitorDataUT_Render);
            CgsDev::PerfMonCpu::GetMonitorData(mCpuMonitors.miUT_DebugManager, &lMonitorDataUT_Debug);
            CgsDev::PerfMonCpu::GetMonitorData(mCpuMonitors.miUT_Resource, &lMonitorDataUT_Resource);
            CgsDev::PerfMonCpu::GetMonitorData(mCpuMonitors.miDT_DispatchToGpu, &lMonitorDataDT);
            lfGpuTotal = CgsDev::PerfMonGpu::GetLastTotal();

            lfUT_Total = lMonitorDataUT_Resource.mfCurrentValue + lMonitorDataUT_Debug.mfCurrentValue
                       + lMonitorDataUT_Render.mfCurrentValue + lMonitorDataUT_Sim.mfCurrentValue;
            lfDT_Total = lMonitorDataDT.mfCurrentValue;

            if (lfUT_Total > lfMaxCpuPercentage)
            {
                lbUpdateThreadOver = true;
            }
            if (lfDT_Total > lfMaxCpuPercentage)
            {
                lbDispatchThreadOver = true;
            }
            if (lfGpuTotal > lfMaxGpuPercentage)
            {
                lbGpuOver = true;
            }

            lpDispatchThreadInputBuffer->SetThreadsOverBudget(lbUpdateThreadOver, lbDispatchThreadOver, lbGpuOver);
        }

        // One screenshot per performance-monitor page: step to the page, let it settle, take it (DWARF :1355..:1388).
        if (mbTakeScreenShots)
        {
            static s32 _liPerfMonCaptureCountdown = 3;   // 0x82F241F4
            if (_liPerfMonCaptureCountdown == 3)
            {
                CgsDev::DebugInterface lInterface;
                _liPerfMonCaptureCountdown = 3;
                if (!lInterface.GetDebugManager().mDebugComponentPerfMonCpu.SetNextPage())
                {
                    mbTakeScreenShots = false;
                    _liPerfMonCaptureCountdown = 3;
                }
                else
                {
                    --_liPerfMonCaptureCountdown;
                }
            }
            else if (_liPerfMonCaptureCountdown > 0)
            {
                --_liPerfMonCaptureCountdown;
            }
            else
            {
                CgsDev::DebugInterface lInterface;
                char lacNameBuffer[128];
                s32 liPageIndex;
                lInterface.GetDebugManager().mDebugComponentPerfMonCpu.GetCurrentPage(&liPageIndex, lacNameBuffer, sizeof(lacNameBuffer));
                mRenderModule.DEBUGTriggerScreenShot(lacNameBuffer);
                _liPerfMonCaptureCountdown = 3;
            }
        }

        // The render-metrics camera (X360 only): one sample of the camera, the machine, the build and the render monitors, 0x823DBDEC.
        if (mbTakeMetrics)
        {
            CGS_ASSERT_AT(muRenderMetricsCount < 8, "muRenderMetricsCount < KU_MAX_RENDERMETRICS_SAMPLES", CGS_ARTIST_FILE, 1415);

            maRenderMetricsSamples[muRenderMetricsCount].mCameraPosition = mRecordMetricsCamMatrix.wAxis;
            maRenderMetricsSamples[muRenderMetricsCount].mLookAt = mRecordMetricsCamMatrix.zAxis;
            CgsCore::StrCpy(maRenderMetricsSamples[muRenderMetricsCount].macBuildDate, sizeof(maRenderMetricsSamples[muRenderMetricsCount].macBuildDate), __DATE__);
            CgsCore::StrCpy(maRenderMetricsSamples[muRenderMetricsCount].macBuildTime, sizeof(maRenderMetricsSamples[muRenderMetricsCount].macBuildTime), __TIME__);

            XNADDR lTitleAddress;
            XNetGetTitleXnAddr(&lTitleAddress);
            const u8* lauTitleAddress = reinterpret_cast<const u8*>(&lTitleAddress.ina);
            maRenderMetricsSamples[muRenderMetricsCount].muIP = (static_cast<u32>(lauTitleAddress[0]) << 24) | (static_cast<u32>(lauTitleAddress[1]) << 16) |
                       (static_cast<u32>(lauTitleAddress[2]) << 8) | static_cast<u32>(lauTitleAddress[3]);

            CgsDev::PerfMonCpuMonitorData lMonitorDataShadowmapNear;
            CgsDev::PerfMonCpuMonitorData lMonitorDataShadowmapFar;
            CgsDev::PerfMonCpuMonitorData lMonitorDataEnvmap;
            CgsDev::PerfMonCpuMonitorData lMonitorDataPreZ;
            CgsDev::PerfMonCpuMonitorData lMonitorDataWorldOpaque;
            CgsDev::PerfMonCpuMonitorData lMonitorDataWorldTransparent;
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderShadowmapNear, &lMonitorDataShadowmapNear);
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderShadowmapFar, &lMonitorDataShadowmapFar);
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderEnvmap, &lMonitorDataEnvmap);
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderPreZ, &lMonitorDataPreZ);
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderWorldOpaque, &lMonitorDataWorldOpaque);
            CgsDev::PerfMonCpu::GetMonitorData(mRendererModulePerfmonsForREADONLYAccess.miCPU_DT_RenderWorldTransparent, &lMonitorDataWorldTransparent);
            const f32 lfGpuShadowmap = CgsDev::PerfMonGpu::GetLastMonitorValue(mRendererModulePerfmonsForREADONLYAccess.miGPU_RenderShadowmaps);
            const f32 lfGpuEnvmap = CgsDev::PerfMonGpu::GetLastMonitorValue(mRendererModulePerfmonsForREADONLYAccess.miGPU_RenderEnvmap);
            const f32 lfGpuPreZ = CgsDev::PerfMonGpu::GetLastMonitorValue(mRendererModulePerfmonsForREADONLYAccess.miGPU_RenderPreZ);
            const f32 lfGpuWorldOpaque = CgsDev::PerfMonGpu::GetLastMonitorValue(mRendererModulePerfmonsForREADONLYAccess.miGPU_RenderWorldOpaque);
            const f32 lfGpuWorldTransparent = CgsDev::PerfMonGpu::GetLastMonitorValue(mRendererModulePerfmonsForREADONLYAccess.miGPU_RenderWorldTransparent);

            maRenderMetricsSamples[muRenderMetricsCount].mfCPUDispatchThread = lMonitorDataDT.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUShadowmapNear = lMonitorDataShadowmapNear.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUShadowmapFar = lMonitorDataShadowmapFar.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUEnvmap = lMonitorDataEnvmap.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUPreZ = lMonitorDataPreZ.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUWorldOpaque = lMonitorDataWorldOpaque.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfCPUWorldTransparent = lMonitorDataWorldTransparent.mfCurrentValue;
            maRenderMetricsSamples[muRenderMetricsCount].mfGPUShadowmap = lfGpuShadowmap;
            maRenderMetricsSamples[muRenderMetricsCount].mfGPUEnvmap = lfGpuEnvmap;
            maRenderMetricsSamples[muRenderMetricsCount].mfGPUPreZ = lfGpuPreZ;
            maRenderMetricsSamples[muRenderMetricsCount].mfGPUWorldOpaque = lfGpuWorldOpaque;
            maRenderMetricsSamples[muRenderMetricsCount].mfGPUWorldTransparent = lfGpuWorldTransparent;

            mbTakeMetrics = false;
            ++muRenderMetricsCount;
        }

        // Send the samples to the tool's listener, 0x823DC0E8..0x823DC374.
        if (mbSendMetrics)
        {
            EA::GameTalk::GameTalkMessage lMessage("Camera");
            for (u32 luSample = 0; luSample < muRenderMetricsCount; ++luSample)
            {
                lMessage.AddKeyContent("NewRecord", 1, 0, 0);
                lMessage.AddKeyContent("IP", 1, &maRenderMetricsSamples[luSample].muIP, 4);
                lMessage.AddKeyContent("LookAt", 1, &maRenderMetricsSamples[luSample].mLookAt, 12);
                lMessage.AddKeyContent("CameraPos", 1, &maRenderMetricsSamples[luSample].mCameraPosition, 12);
                lMessage.AddKeyContent("CPUDispatchThreadPercentage", 1, &maRenderMetricsSamples[luSample].mfCPUDispatchThread, 4);
                lMessage.AddKeyContent("CPUDispatchThreadShadowmapNear", 1, &maRenderMetricsSamples[luSample].mfCPUShadowmapNear, 4);
                lMessage.AddKeyContent("CPUDispatchThreadShadowmapFar", 1, &maRenderMetricsSamples[luSample].mfCPUShadowmapFar, 4);
                lMessage.AddKeyContent("CPUDispatchThreadEnvmap", 1, &maRenderMetricsSamples[luSample].mfCPUEnvmap, 4);
                lMessage.AddKeyContent("CPUDispatchThreadPreZ", 1, &maRenderMetricsSamples[luSample].mfCPUPreZ, 4);
                lMessage.AddKeyContent("CPUDispatchThreadWorldOpaque", 1, &maRenderMetricsSamples[luSample].mfCPUWorldOpaque, 4);
                lMessage.AddKeyContent("CPUDispatchThreadWorldTransparent", 1, &maRenderMetricsSamples[luSample].mfCPUWorldTransparent, 4);
                lMessage.AddKeyContent("GPURenderShadowMap", 1, &maRenderMetricsSamples[luSample].mfGPUShadowmap, 4);
                lMessage.AddKeyContent("GPURenderEnvmap", 1, &maRenderMetricsSamples[luSample].mfGPUEnvmap, 4);
                lMessage.AddKeyContent("GPURenderPreZ", 1, &maRenderMetricsSamples[luSample].mfGPUPreZ, 4);
                lMessage.AddKeyContent("GPURenderWorldOpaque", 1, &maRenderMetricsSamples[luSample].mfGPUWorldOpaque, 4);
                lMessage.AddKeyContent("GPURenderWorldTransparent", 1, &maRenderMetricsSamples[luSample].mfGPUWorldTransparent, 4);
            }
            EA::GameTalk::GameTalkManager::GetInstance()->SendMessage("Tool.RenderMetricsListener", lMessage);
            muRenderMetricsCount = 0;
            mbSendMetrics = false;
        }

        mEffectsModule.ParticleModuleRef().EndOfFrame(lbStallModules);

        mDispatchThreadInputBufferManager.Swap();
        mGuiModule.EndOfFrame();
        mRenderModule.EndOfFrame(lbStallModules);
        CgsDev::PerfMonGpu::Swap();

        mbPrevStalled = mbStalled;

        // ARTIST 0x823DC41C calls a folded `return false` leaf (0x827E2F38) when no shutdown is forced; its name is not known, so only
        // the flag is read here.
        mbHasGameTerminated = mbForceShutdown;

        // ARTIST 0x823DC444 ends with AutoTestManager::Update (0x823CBD80). It has no body in this tree yet, so the call waits for it.
    }

    void BrnGameModule::ResourceUpdateThread(Mutex* /*lpMutex*/)
    {
        // ARTIST 0x823BCA1C..0x823BCA38 branches on the update result and stores one flag.
        if (mGameDataModule.Update(mpResourceInputBufferStack, mpResourceOutputBufferStack,
                mpGameDataModuleInputBuffer, mpGameDataModuleOutputBuffer) ==
            BrnResource::GameDataModule::E_RESULT_REQUIRE_STALL)
        {
            mbStalled = true;
        }
        else
        {
            mbStalled = false;
        }
        CheckDiskError(mpGameDataModuleOutputBuffer);
    }

    // @ BrnGameModule.cpp:1221 - the render/dispatch thread body. The threaded D3D
    // thread-ownership handshake and the per-module dispatch are reconstructed with the
    // threading core; for the boot loading screen this drives one render through the renderer
    // module.
    void BrnGameModule::DispatchThread()
    {
        D3DDevice_AcquireThreadOwnership(gpD3DDevice);
        mReplayModule.Update_Dispatch();
        mRenderModule.Render(&mEffectsModule, mDispatchThreadInputBufferManager.GetReadBuffer());
        D3DDevice_ReleaseThreadOwnership(gpD3DDevice);
    }

    // ARTIST 823BCB88. The caller holds fresh RendererIO output for read;
    // all debug commands are recorded during the original producer phase.
    void BrnGameModule::DebugManagerRender(RendererIO::OutputBuffer* lpRendererOutput)
    {
        CgsDev::PerfMonCpu::AddPIXCounters();
        CgsGraphics::Im3dRenderBuffer* const lpIm3dDebug = lpRendererOutput->GetIm3dDebugRenderBuffer();
        CgsGraphics::Im2dRenderBuffer* const lpIm2dDebug = lpRendererOutput->GetIm2dDebugRenderBuffer();

        // 3. the gate (@0x823BCBCC-C20): the debug font must have arrived (GamePrepare's id-5
        // acquire writes the pair; both words NULL = not yet).
        if (mDebugFont.mpResourceMemory == 0 && mDebugFont.mpSourceEntry == 0)
            return;
        if (lpIm3dDebug == 0 || lpIm2dDebug == 0)
            return;

        // 4. the fps state (@0x823BCC24-D44).
        const u64 luNow  = CgsSystem::GetSystemTimerBaseTime();
        const f32 lfThreeFrameSeconds =
            static_cast<f32>(luNow - mau64DebugFpsFrameStamps[mu8DebugFpsFrameStampIndex]) /
            static_cast<f32>(CgsSystem::GetSystemTimerFrequency());
        const f32 lfCurrentFps = 1.0f / (lfThreeFrameSeconds * 0.33333334f);   // flt_820065E0

        mfDebugFpsSampleCount = mfDebugFpsSampleCount + 1.0f;
        mfDebugFpsAccumulator = mfDebugFpsAccumulator + lfCurrentFps;
        mau64DebugFpsFrameStamps[mu8DebugFpsFrameStampIndex] = luNow;
        mu8DebugFpsFrameStampIndex = static_cast<u8>((mu8DebugFpsFrameStampIndex + 1) % 3);

        const f32 lfWindowSeconds =
            static_cast<f32>(luNow - mu64DebugFpsAverageWindowStamp) / static_cast<f32>(CgsSystem::GetSystemTimerFrequency());
        if (lfWindowSeconds > 60.0f)   // flt_82004C6C
        {
            mu64DebugFpsAverageWindowStamp = luNow;
            mfDebugFpsAverage     = mfDebugFpsAccumulator / mfDebugFpsSampleCount;
            mfDebugFpsAccumulator = 0.0f;
            mfDebugFpsSampleCount = 0.0f;
        }

        // 5. queue the overlay under the debug lock (@0x823BCD48: Enter(dword_83019264) -- the
        // same per-manager section ThreadSafeAquire brackets).
        CgsDev::DebugManager* lpDebugManager = CgsDev::DebugManager::ThreadSafeAquire();

        // ARTIST 823BCD48..CF14 inlines the general affine inverse of the
        // director module's actual graphics view, then records both debug banks below; the inverse comes before
        // RenderBuildInfo (0x823BCD58..0x823BCE68).
        const CgsGraphics::Camera& lrCamera = mDirectorModule.GetGraphicsCameraForDebug();
        const Matrix44Affine lInverseViewMatrix = rw::math::vpu::Inverse(lrCamera.mView);

        lpDebugManager->RenderBuildInfo();

        // highlight = clamp(1 - secondsSinceAverage/30, 0, 1) (@0x823BCE7C-EE8, flt_82037210).
        f32 lfAverageHighlight = 1.0f - lfWindowSeconds * 0.033333335f;
        if (lfAverageHighlight < 0.0f) lfAverageHighlight = 0.0f;
        if (lfAverageHighlight > 1.0f) lfAverageHighlight = 1.0f;

        lpDebugManager->RenderFrameRateColouredWithAverage(
            lfCurrentFps, mfDebugFpsAverage,
            rw::RGBA(0, 255, 0, 255) /*high: green*/, rw::RGBA(255, 0, 0, 255) /*low: red*/, rw::RGBA(255, 255, 0, 255) /*mid: yellow*/,
            60.0f, 30.0f,   // flt_82004C6C / flt_82004F5C
            "over last minute", lfAverageHighlight, mFrameRateManager.mbIsSimulationRunningInRealTime);

        lpDebugManager->RenderMemory();

        lpDebugManager->Render(lrCamera.GetViewProjectionMatrix(), lInverseViewMatrix.wAxis,
                               lpIm3dDebug, lpIm2dDebug);

        CgsDev::DebugManager::ThreadSafeRelease(lpDebugManager);
    }

    // @ BrnGameModule.cpp:3916 - clear the whole game-module object, then stamp each owned
    // module's memory region with 0x7FFFFFFF so any read of un-prepared module memory is caught.
    // ARTIST main calls this before placement construction. The native target
    // must recover the actual layout before these original writes can run.
    void BrnGameModule::DebugMemoryInit(BrnGameModule* lpData)
    {
#if defined(_XBOX)
        typedef char NativeGameModuleSize[sizeof(BrnGameModule) == 0x9A1300 ? 1 : -1];
        typedef char NativeGameStateOffset[offsetof(BrnGameModule, mGameStateModule) == 0x669500 ? 1 : -1];
        typedef char NativeGuiOffset[offsetof(BrnGameModule, mGuiModule) == 0x6EAA20 ? 1 : -1];
        typedef char NativeNetworkOffset[offsetof(BrnGameModule, mNetworkModule) == 0x8C3600 ? 1 : -1];
        typedef char NativeInputOffset[offsetof(BrnGameModule, mInputModule) == 0x6E9630 ? 1 : -1];
#endif
        std::memset(lpData, 0, 0x9A1300);
        DebugSetMemoryToInt(&lpData->mGameStateModule, 292368, 0x7FFFFFFF);
        DebugSetMemoryToInt(&lpData->mGuiModule, 1629392, 0x7FFFFFFF);
        DebugSetMemoryToInt(&lpData->mNetworkModule, 866560, 0x7FFFFFFF);
        DebugSetMemoryToInt(&lpData->mInputModule, 5096, 0x7FFFFFFF);
    }

    // @ BrnGameModule.cpp:1845 - the per-frame update spine.
    //
    // Latches this frame's simulation-step bounds (forcing a single step when single-stepping
    // frames), begins the frame-rate manager's frame, releases the input read-lock, ticks the
    // debug manager and polls the step-frame request. Then it runs the active flow state's
    // Update() once per required simulation sub-step (recreating the static IO buffers between
    // steps), and finally the active state's Render() once for the frame, before tearing down
    // this frame's GUI/director IO buffers. Returns false (the X360 returns 0).
    //
    // The mCpuMonitors.* handles are the CPU perfmon slots the original brackets each region
    // with; the field names follow the BrnCpuMonitors declaration order at the X360 offsets.
    bool BrnGameModule::GameMain()
    {
        using namespace CgsDev;
        PerfMonCpu::StartMonitor(mCpuMonitors.miUT_TotalUpdate);
        mi8ActualFrameRateMinStepsThisFrame = mi8FrameRateMinSteps;
        mi8ActualFrameRateMaxStepsThisFrame = mi8FrameRateMaxSteps;
        CgsSystem::EFrameRateManagerType leFRType = meFrameRateManagerType;   // DWARF BrnGameModule.cpp:1850
        if (mbSteppingFrames)
        {
            leFRType = CgsSystem::E_FRAMERATEMANAGER_SINGLE;
            mi8ActualFrameRateMinStepsThisFrame = 1;
            mi8ActualFrameRateMaxStepsThisFrame = 1;
        }
        // DWARF :1864: a function-local static (ARTIST reads it from .bss 0x82FAEB90 with a lis of its own, 0x823CB518).
        static bool _lbForceAssert = false;
        if (_lbForceAssert)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("!_lbForceAssert",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1872));
            CgsDev::Assert::EndAssert();
        }
        mFrameRateManager.StartUpdateFrame(leFRType, false);
        UnlockInputForRead();
        PerfMonCpu::StopMonitor(mCpuMonitors.miUT_TotalUpdate);
        PerfMonCpu::StartMonitor(mCpuMonitors.miUT_DebugManager);
        mDebugManager.Update(mGameTimer.GetTimeStep());
        UpdateRequestDoStepFrame();
        PerfMonCpu::StopMonitor(mCpuMonitors.miUT_DebugManager);
        PerfMonCpu::StartMonitor(mCpuMonitors.miUT_TotalUpdate);
        PerfMonCpu::SetNumIterationsTaken(miNumSimFramesRequired);
        sbSimUpdateComplete = 0;
        for (s32 liFrame = 0; liFrame < miNumSimFramesRequired; ++liFrame)   // DWARF :1909
        {
            PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);
            CreateStaticIOBuffers();
            mFrameRateManager.SetNumSimulationStepsAchieved(liFrame + 1);
            PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
            PerfMonCpu::StartMonitor(mCpuMonitors.miUT_EachUpdate);
            mMainFlowStateMachine.Update();
            PerfMonCpu::StopMonitor(mCpuMonitors.miUT_EachUpdate);
            if (liFrame != miNumSimFramesRequired - 1)
            {
                PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);
                DestroyStaticIOBuffers();
                PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
            }
        }
        PerfMonCpu::StopMonitor(mCpuMonitors.miUT_TotalUpdate);
        sbSimUpdateComplete = 1;
        PerfMonCpu::StartMonitor(mCpuMonitors.miUT_RenderAll);
        mMainFlowStateMachine.Render();
        DestroyStaticIOBuffers();
        PerfMonCpu::StopMonitor(mCpuMonitors.miUT_RenderAll);
        return false;
    }

    // @ BrnGameModule.cpp:2497 - allocate this sub-step's static GUI/director IO buffers from
    // the update input/output buffer stacks.
    // ARTIST823DCD78. The scheduler continues to use its existing host
    // route; this recovered native caller has no selected invocation yet.
    void BrnGameModule::DoUpdate_GuiPreWorld(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput,
        CgsGui::ModelIO::OutputBuffer* lpModelOutput,
        BrnResource::GameDataIO::InputBuffer* lpGameDataInput)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GUI);
        if (!mbDiskError)
            mGuiModule.PreWorldUpdate(lpInputBufferStack, lpOutputBufferStack,
                lpGuiOutput, lpModelOutput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GUI);

        const CgsGui::ModelIO::OutputBuffer* lpModelRead = lpModelOutput;
        const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiRead = lpGuiOutput;
        CgsModule::LockBuffersForIO(lpGameDataInput, lpModelRead, lpGuiRead);
        BrnResource::GameDataIO::RequestInterface<
            BrnResource::GameDataIO::InputBuffer::knRequestInterfaceQueueSize>* const lpRequests =
            lpGameDataInput->GetRequestInterface();
        lpRequests->mRequestQueue.Append(*lpGuiRead->GetGuiResourceRequestQueue());
        CgsModule::UnlockBuffersForIO(lpGameDataInput, lpModelRead, lpGuiRead);
    }

    // ARTIST823BCA58: five persistent per-frame pointers, created in this order.
    void BrnGameModule::CreateStaticIOBuffers()
    {
        mpUpdateInputBufferStack->CreateIOBuffer(&mpGuiInputBuffer, "Gui");
        mpUpdateInputBufferStack->CreateIOBuffer(&mpGuiViewInputBuffer, "GuiView");
        mpUpdateOutputBufferStack->CreateIOBuffer(&mpGuiOutputBuffer, "Gui");
        mpUpdateOutputBufferStack->CreateIOBuffer(&mpGuiModelOutputBuffer, "GuiModel");
        mpUpdateOutputBufferStack->CreateIOBuffer(&mpDirectorOutputBuffer, "Director");
    }

    // ARTIST823BCAF8: destroy the five objects in reverse creation order.
    void BrnGameModule::DestroyStaticIOBuffers()
    {
        mpUpdateOutputBufferStack->DestroyIOBuffer(&mpDirectorOutputBuffer);
        mpUpdateOutputBufferStack->DestroyIOBuffer(&mpGuiModelOutputBuffer);
        mpUpdateOutputBufferStack->DestroyIOBuffer(&mpGuiOutputBuffer);
        mpUpdateInputBufferStack->DestroyIOBuffer(&mpGuiViewInputBuffer);
        mpUpdateInputBufferStack->DestroyIOBuffer(&mpGuiInputBuffer);
    }

    // =========================================================================================
    // ⭐ [FX-RUMBLE3 2026-09-24, crash-parity G10-D4] DoUpdate_InputPreWorld -- X360 0x823C5650
    // (DWARF BrnGameModule.h:550; BrnGameModuleUpdateFunctions.cpp:45, locals
    // `IOHelper<PreWorldInputBuffer> lpInputModulePreWorldInputBuffer`, `uint32_t liStartPressedPort`).
    // The first leg of every update step, and the ONLY place the game's rumble requests reach the
    // pads: until it existed RumbleManager's four queues were filled every frame and never drained.
    //   0x823C5670  CgsDev::PerfMonCpu::StartMonitor(gm+0x996F28 == mCpuMonitors+0x10, miUT_GameState)
    //   0x823C5680  IOHelper: CreateIOBuffer<CgsInput::InputIO::PreWorldInputBuffer>(inStack, "InputPreWorld")
    //               (0x823AEE18: Alloc 920 + PreWorldInputBuffer::Construct), asserting
    //               "mpStack->CreateIOBuffer( &mpBuffer, lpcName )" (CgsModuleIOHelper.h:52)
    //   0x823C56C8  CgsDev::PerfMonCpu::StartMonitor(gm+0x996F9C == mCpuMonitors+0x84, miUT_GameState_Bridge)
    //   0x823C56D8  LockForWrite ; GameStateModule::BridgeRumbleToInput(gm+0x669400, buffer,
    //               gm+0x9A0B0C == &mTimerStatusInterface) ; UnlockForWrite ; StopMonitor
    //   0x823C5720  mInputModule (gm+0x6E9630) vtable+0x44 == InputModule::PreWorldUpdate(inStack,
    //               outStack, buffer, lpInputModuleOutput, *(gm+0x9A0622) == 0 -- !mbDiskError)
    //   0x823C5738..0x823C57F8  if (miInputModuleState == 1): select the invite user or first
    //               START-pressed pad, then set miInputModuleState = 2
    //   0x823C5808  QueryRequestDoStepFrame(lpInputModuleOutput)                   -- caller unactivated
    //   0x823C57F8  CgsDev::PerfMonCpu::StopMonitor(miUT_GameState) ; the IOHelper's DestroyIOBuffer (0x823AEEE8) at scope end
    // =========================================================================================
    u32 BrnGameModule::DoUpdate_InputPreWorld(CgsModule::IOBufferStack* lpInputBufferStack,
                                              CgsModule::IOBufferStack* lpOutputBufferStack,
                                              CgsInput::InputIO::OutputBuffer* lpInputModuleOutput)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);
        CgsModule::IOHelper<CgsInput::InputIO::PreWorldInputBuffer> lpInputModulePreWorldInputBuffer(
            lpInputBufferStack, "InputPreWorld");

        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);
        lpInputModulePreWorldInputBuffer->LockForWrite();
        mGameStateModule.BridgeRumbleToInput(lpInputModulePreWorldInputBuffer, &mTimerStatusInterface);
        lpInputModulePreWorldInputBuffer->UnlockForWrite();
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);

        mInputModule.PreWorldUpdate(lpInputBufferStack, lpOutputBufferStack,
                                    lpInputModulePreWorldInputBuffer, lpInputModuleOutput, !mbDiskError);

        // The selection path keeps the original no-user sentinel until state 1 finds a user.
        u32 liStartPressedPort = CgsInput::KU_NUMBER_OF_PADS;
        if (miInputModuleState == 1)
        {
            lpInputModuleOutput->LockForRead();
            if (mHardware.HasGameBeenRebootedDueToInvite())
            {
                // ARTIST 0x823C5784 reads the launch data from the game singleton.
                const BrnHW::System360HW* lpLaunchData = &gpBurnoutGame->mHardware;
                if (lpLaunchData == 0)
                {
                    CgsDev::Assert::BeginAssert();
                    CgsDev::Assert::FireAssert("lpLaunchData",
                        CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/BrnGameModuleUpdateFunctions.cpp", 71));
                    CgsDev::Assert::EndAssert();
                }
                liStartPressedPort = lpLaunchData->mLaunchData.mdwUserIndex;
                miInputModuleState = E_INPUTBINDSTATE_START_PRESSED;
            }
            else
            {
                const CgsInput::InputIO::OutputBuffer* lpcInputModuleOutput = lpInputModuleOutput;
                for (s32 liPort = 0; liPort < CgsInput::KU_NUMBER_OF_PADS; ++liPort)
                {
                    const CgsInput::InputIO::PadOutputInformation* lpPadInfo =
                        lpcInputModuleOutput->GetPadInfo(liPort);
                    if (lpPadInfo->maActionInfo[E_GAMEINPUTACTIONS_START].IsPressed())
                    {
                        liStartPressedPort = static_cast<u32>(liPort);
                        miInputModuleState = E_INPUTBINDSTATE_START_PRESSED;
                        break;
                    }
                }
            }
            lpInputModuleOutput->UnlockForRead();
        }
        // This remains an idle/rebind transition: construction starts at state 4; an unbind
        // completion returns to 0, and BridgeGuiToGame event 90 can arm state 1 again.
        // Original 0x823C5808: query only after the input module has published its pad output.
        QueryRequestDoStepFrame(lpInputModuleOutput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
        return liStartPressedPort;
    }

    // ARTIST 0x823BCF40; one-time initial console mapping, all four pads (port -1).
    void BrnGameModule::PrepareInitialInputMapping(
        CgsInput::InputIO::PostWorldInputBuffer* lpPostWorldInput)
    {
        CGS_ASSERT_AT(lpPostWorldInput != 0,
            "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 238 /* ARTIST 0x823BCF6C */);
        lpPostWorldInput->LockForWrite();
        lpPostWorldInput->PostMappingRequest(KA_CONSOLE_DEFAULT_GAME_INPUT_MAPPING, -1);
        CGS_ASSERT_AT(lpPostWorldInput != 0,
            "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 248 /* ARTIST 0x823BCFA8 */);
        lpPostWorldInput->UnlockForWrite();
    }

    // ARTIST 0x823BD390; bind player 0 to the port selected by the pre-world input leg.
    void BrnGameModule::BindInputToPort(
        s32 liPort,
        CgsInput::InputIO::PostWorldInputBuffer* lpPostWorldInput)
    {
        CGS_ASSERT_AT(lpPostWorldInput != 0,
            "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 238 /* ARTIST 0x823BD3C0 */);
        lpPostWorldInput->LockForWrite();
        lpPostWorldInput->PostBindRequest(0, liPort);
        CGS_ASSERT_AT(lpPostWorldInput != 0,
            "lpInputBuffer", CGS_ARTIST_FILE_CGSMODULEUTILS, 248 /* ARTIST 0x823BD3F8 */);
        lpPostWorldInput->UnlockForWrite();
    }

    // ARTIST 0x823C59E8. Both stacks are passed by the original caller; only the input stack
    // owns this helper. The GameState output is read-locked and the World output read-locked
    // around their respective bridges, in console order.
    void BrnGameModule::DoUpdate_InputPostWorld(
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput,
        const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput,
        u32 liStartPressedPort)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState);
        CgsModule::IOHelper<CgsInput::InputIO::PostWorldInputBuffer> lpPostWorldInput(
            lpInputBufferStack, "InputPostWorld");
        CgsInput::InputIO::PostWorldInputBuffer* lpPostWorldInputBuffer = lpPostWorldInput;

        if (!sbHasInitialInputMapping)
        {
            PrepareInitialInputMapping(lpPostWorldInputBuffer);
            sbHasInitialInputMapping = true;
        }

        if (miInputModuleState == 2)
        {
            BindInputToPort(static_cast<s32>(liStartPressedPort), lpPostWorldInputBuffer);
            miInputModuleState = E_INPUTBINDSTATE_BIND_REQUESTED;
        }
        else if (miInputModuleState == 5)
        {
            CgsModule::LockBuffersForIO(lpPostWorldInputBuffer);
            lpPostWorldInputBuffer->PostUnbindRequest(0);
            CgsModule::UnlockBuffersForIO(lpPostWorldInputBuffer);
            miInputModuleState = E_INPUTBINDSTATE_UNBIND_REQUESTED;
        }

        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_GameState_Bridge);
        CgsModule::LockBuffersForIO(lpPostWorldInputBuffer, lpGameStateOutput);
        BridgeGameStateToController(lpPostWorldInputBuffer, lpGameStateOutput);
        CgsModule::UnlockBuffersForIO(lpPostWorldInputBuffer, lpGameStateOutput);

        CgsModule::LockBuffersForIO(lpPostWorldInputBuffer, lpWorldOutput);
        const BrnWorldIO::UpdateOutputBuffer::VehicleManagerOutputInterface*
            lpVehicleManagerOutput = lpWorldOutput->GetVehicleManagerOutputInterface();
        lpPostWorldInputBuffer->SetWheelFFSpring(lpVehicleManagerOutput->GetPlayerWheelFFSpring());
        CgsModule::UnlockBuffersForIO(lpPostWorldInputBuffer, lpWorldOutput);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState_Bridge);

        mInputModule.PostWorldUpdate(lpInputBufferStack, lpPostWorldInputBuffer);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_GameState);
    }

    // ARTIST 0x823BD248. The caller owns the input-module output buffer's read lock.
    void BrnGameModule::BridgeInputToGame(
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutput)
    {
        if (lpInputModuleOutput->GetBindResultQueue()->GetLength() != 0 &&
            miInputModuleState != 3)
        {
            CGS_FAIL_AT(
                "lpInputModuleOutput->GetBindResultQueue()->GetLength() == 0 || "
                "meInputBindState == E_INPUTBINDSTATE_BIND_REQUESTED", CGS_ARTIST_FILE, 2986);
        }
        if (lpInputModuleOutput->GetUnbindResultQueue()->GetLength() != 0 &&
            miInputModuleState != 6)
        {
            CGS_FAIL_AT(
                "lpInputModuleOutput->GetUnbindResultQueue()->GetLength() == 0 || "
                "meInputBindState == E_INPUTBINDSTATE_UNBIND_REQUESTED", CGS_ARTIST_FILE, 2988);
        }

        if (miInputModuleState == 3)
        {
            // DWARF BrnGameModule::BridgeInputToGame locals lpQueue / liIndex; the loop ends on `liIndex != GetLength()`,
            // re-read from the queue on every pass (ARTIST 0x823BD324 / 0x823BD32C `lwz r11,8(r30)`, `cmpw`, `bne`).
            const CgsInput::InputIO::OutputBuffer::BindResultQueue* lpQueue =
                lpInputModuleOutput->GetBindResultQueue();
            for (s32 liIndex = 0; liIndex != lpQueue->GetLength(); ++liIndex)
                HandleInputBindResult(lpQueue->GetEvent(liIndex));
        }
        else if (miInputModuleState == 6)
        {
            const CgsInput::InputIO::OutputBuffer::UnBindResultQueue* lpQueue =
                lpInputModuleOutput->GetUnbindResultQueue();
            for (s32 liIndex = 0; liIndex != lpQueue->GetLength(); ++liIndex)
                HandleInputUnbindResult(lpQueue->GetEvent(liIndex));
        }
    }

    // ARTIST 0x823A8C38. Only player 0 changes the game's active-controller state.
    void BrnGameModule::HandleInputBindResult(const CgsInput::InputIO::BindResult& lrResult)
    {
        if (lrResult.miPlayer != 0)
            return;

        CGS_ASSERT_AT(miInputModuleState == 3,
                   "meInputBindState == E_INPUTBINDSTATE_BIND_REQUESTED", CGS_ARTIST_FILE, 3393);
        CGS_ASSERT_AT(lrResult.meResultCode == CgsInput::E_BINDRESULTOK,
                   "CgsInput::E_BINDRESULTOK == lResult.GetResultCode()", CGS_ARTIST_FILE, 3394);

        miPlayer0ControllerPort = lrResult.miPort;
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Active controller is port: "
                                       << miPlayer0ControllerPort << "\n";

        miSecondaryControllerPort = (miPlayer0ControllerPort == 0) ? 1 : 0;
        mDebugManager.SetGamePad(
            mInputModule.mControllers.GetDebugGamePad(miSecondaryControllerPort));
        miInputModuleState = E_INPUTBINDSTATE_BOUND;
    }

    // ARTIST 0x823A8D50. Only player 0 changes the game's active-controller state.
    void BrnGameModule::HandleInputUnbindResult(const CgsInput::InputIO::UnBindResult& lrResult)
    {
        if (lrResult.miPlayer != 0)
            return;

        CGS_ASSERT_AT(miInputModuleState == 6,
            "meInputBindState == E_INPUTBINDSTATE_UNBIND_REQUESTED",
                CGS_ARTIST_FILE, 3421 /* ARTIST 0x823A8D94 */);

        CGS_ASSERT_AT(lrResult.meResultCode == CgsInput::E_UNBINDRESULTOK,
            "CgsInput::E_UNBINDRESULTOK == lResult.GetResultCode()",
                CGS_ARTIST_FILE, 3422 /* ARTIST 0x823A8DBC */);


        miPlayer0ControllerPort = CgsInput::KU_NUMBER_OF_PADS;
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Active controller invalidated\n";
        mDebugManager.SetGamePad(0);
        miInputModuleState = E_INPUTBINDSTATE_UNBOUND;
    }

    // X360 0x823C5580; BrnGameModule.cpp:4013 (DecFIGS).
    void BrnGameModule::QueryRequestDoStepFrame(
        const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer)
    {
        if (_gbHACKIsOnline)
            return;

        lpInputOutputBuffer->LockForRead();
        s32 liControllerPort = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPadInfo =
            GetPadInfoForPlayer0(lpInputOutputBuffer, &liControllerPort);
        if (lpPadInfo != 0 &&
            lpPadInfo->maActionInfo[21].IsPressed() &&
            lpPadInfo->maActionInfo[57].IsDown() &&
            lpPadInfo->maActionInfo[56].IsDown())
        {
            if (mbSteppingFrames)
                mbRequestDoPlayFrame = true;
            else
                mbRequestDoStepFrame = true;
        }
        lpInputOutputBuffer->UnlockForRead();
    }

    // @ BrnGameModule.cpp:4048 - apply a pending step/play-frame request: a step request
    // starts single-stepping and runs one step; a play request resumes from stepping.
    void BrnGameModule::UpdateRequestDoStepFrame()
    {
        if (mbRequestDoStepFrame)
        {
            mbSteppingFrames = true;
            mbDoStep = true;
            mbRequestDoStepFrame = false;
        }
        else if (mbRequestDoPlayFrame)
        {
            if (mbSteppingFrames)
                mbStopStepping = true;
            mbRequestDoPlayFrame = false;
        }
    }

    // @ 0x823C54D8 [P1 sim-pause] -- the pause spine's consumer end: drain the game-action
    // queue under the output buffer's read lock; action 86 (KI_ACTION_PAUSE_STRICT) raises
    // mbSimPaused and STOPS the sim timer, action 87 (KI_ACTION_UNPAUSE) clears it and
    // restarts the timer. Console stores, verbatim (p1_dump.txt):
    //     case 86: *(gm+0x9A0621) = 1; *(gm+0x9A0B08) = 0;   // mbSimPaused / simTimer.mbRunning
    //     case 87: *(gm+0x9A0621) = 0; *(gm+0x9A0B08) = 1;
    // (0x9A0B08 == the sim Timer @0x9A0AF4 +0x18 mbRunning -- the byte Construct's step 9
    // seeds to 1; see the step-9 note above.) Both stores by name here. The stopped sim
    // timer is what freezes the world: every sim sub-step's timestep derives from it, and
    // ConstructUpdateSetFromFsm additionally raises update-set bit 0 off mbSimPaused.
    void BrnGameModule::CheckGameActions(
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput)
    {
        lpGameStateOutput->LockForRead();
        const BrnGameState::GameStateModuleIO::GameActionQueue* lpActionQueue =
            lpGameStateOutput->GetGameActionQueue();

        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liAction = lpActionQueue->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent != 0)
        {
            switch (liAction)
            {
            case 86:
                mbSimPaused = true;
                mSimTimer.Stop();
                break;
            case 87:
                mbSimPaused = false;
                mSimTimer.Start();
                break;
            }
            const CgsModule::Event* lpCurrent = lpEvent;
            liAction = lpActionQueue->GetNextEvent(lpCurrent, &lpEvent, &liSize);
        }
        lpGameStateOutput->UnlockForRead();
    }

}

namespace CgsDev
{
    namespace Assert
    {
        // DWARF BrnGameModule.cpp:3299 (an extern declaration in this file, between NetworkDebugMenuRenderCallback and
        // ConstructUpdateSetFromFsm). The render-safety test behind the assert manager's HandleAssert and
        // RenderThreadAsserts: ARTIST's body is `li r3,1 ; blr`, folded by the linker onto 0x82C296C8, so every
        // thread is render-safe.
        bool IsCurrentThreadRenderSafe()
        {
            return true;
        }
    }
}

namespace BrnGame
{
    // @ BrnGameModule.cpp:3542 - build this frame's simulation update-set bitmask from the
    // active flow-state machine + game flags.
    BrnUpdateSet BrnGameModule::ConstructUpdateSetFromFsm()
    {
        BrnUpdateSet lUpdateSet = 0x80;
        if (mMainFlowStateMachine.IsInGameState())
            lUpdateSet = 0x88;
        if (mMainFlowStateMachine.IsSaveLoadState())
            lUpdateSet = (lUpdateSet & 0xFF3F) | 0x40;
        if (mMainFlowStateMachine.IsVideoState())
            lUpdateSet |= 0x20;
        if (mbSimPaused || mMainFlowStateMachine.IsSaveLoadState())
            lUpdateSet |= 0x1;
        if (mbStalled)
            lUpdateSet |= 0x400;
        if (mbDiskError)
            lUpdateSet |= 0x200;
        return lUpdateSet;
    }

    // ARTIST 0x823CBBB0. Search a GUI-model output event queue for the requested type.
    bool BrnGameModule::IsEventInGuiQueue(
        s32 liEventTypeToFind,
        const CgsGui::ModelIO::OutputBuffer::GuiEventQueue* lpEventQueue)
    {
        CGS_ASSERT_AT(lpEventQueue != 0, "lpEventQueue != NULL", CGS_ARTIST_FILE, 3600);

        bool lbFound = false;
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventTypeToFind == liEventType)
            {
                lbFound = true;
                break;
            }
            liEventType = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
        return lbFound;
    }

    // ARTIST 0x823CBC48 is unnamed; DecFIGS declares this GuiEventQueueSmall overload.
    bool BrnGameModule::IsEventInGuiQueue(
        s32 liEventTypeToFind,
        const CgsGui::GuiEventQueueSmall* lpEventQueue)
    {
        CGS_ASSERT_AT(lpEventQueue != 0, "lpEventQueue != NULL", CGS_ARTIST_FILE, 3634);

        bool lbFound = false;
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventTypeToFind == liEventType)
            {
                lbFound = true;
                break;
            }
            liEventType = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
        return lbFound;
    }

    // ARTIST 0x823DCB40. Keep this late, output-derived update set distinct from
    // ConstructUpdateSetFromFsm(), which is the set captured before the module legs.
    BrnUpdateSet BrnGameModule::ConstructUpdateSet(
        const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateModuleOutputBuffer,
        const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkModuleOutputBuffer,
        const CgsInput::InputIO::OutputBuffer* lpInputModuleOutputBuffer,
        const CgsGui::ModelIO::OutputBuffer* lpGuiModuleModelOutputBuffer,
        const BrnReplays::ReplayIO::OutputBuffer_PreSim* lpReplayOutputBuffer)
    {
        CGS_ASSERT_AT(lpGameStateModuleOutputBuffer != 0,
            "lpGameStateModuleOutputBuffer != NULL",
                CGS_ARTIST_FILE, 3450 /* ARTIST 0x823DCB7C */);

        CGS_ASSERT_AT(lpInputModuleOutputBuffer != 0,
            "lpInputModuleOutputBuffer != NULL",
                CGS_ARTIST_FILE, 3451 /* ARTIST 0x823DCBA0 */);

        CGS_ASSERT_AT(lpGuiModuleModelOutputBuffer != 0,
            "lpGuiModuleModelOutputBuffer != NULL",
                CGS_ARTIST_FILE, 3452 /* ARTIST 0x823DCBC4 */);


        BrnUpdateSet leUpdateSet = ConstructUpdateSetFromFsm();

        // ARTIST locks the game-state output here without reading from it.
        lpGameStateModuleOutputBuffer->LockForRead();
        lpGameStateModuleOutputBuffer->UnlockForRead();

        // Replay status bit 0 selects replay playback and the paired update bits 0x101.
        lpReplayOutputBuffer->LockForRead();
        if ((lpReplayOutputBuffer->GetStatusInterface()->mxStatusFlags & 1u) != 0)
            leUpdateSet |= 0x101;
        lpReplayOutputBuffer->UnlockForRead();

        // A pending pad-disconnect event contributes update bit 0x4. The typed queue
        // accessor returns the BaseEventQueue whose GetLength is the asm's +8 word.
        lpInputModuleOutputBuffer->LockForRead();
        if (lpInputModuleOutputBuffer->GetPadDisconnectedQueue()->GetLength() != 0)
            leUpdateSet |= 0x4;
        lpInputModuleOutputBuffer->UnlockForRead();

        CGS_ASSERT_AT(lpNetworkModuleOutputBuffer != 0,
            "lpNetworkModuleOutputBuffer != NULL",
                CGS_ARTIST_FILE, 3491 /* ARTIST 0x823DCC60 */);

        lpNetworkModuleOutputBuffer->LockForRead();
        if (IsEventInGuiQueue(44, lpNetworkModuleOutputBuffer->GetGuiEventQueue()))
            leUpdateSet |= 0x2;
        if (lpNetworkModuleOutputBuffer->IsInInvite())
            leUpdateSet |= 0x10;
        lpNetworkModuleOutputBuffer->UnlockForRead();

        lpGuiModuleModelOutputBuffer->LockForRead();
        if (IsEventInGuiQueue(66, lpGuiModuleModelOutputBuffer->GetGuiOutEvents()))
            leUpdateSet |= 0x40;
        if (IsEventInGuiQueue(69, lpGuiModuleModelOutputBuffer->GetGuiOutEvents()))
            leUpdateSet |= 0x20;
        if (mbDiskError)
            leUpdateSet |= 0x200;
        if (mbStreamingStalled)
            leUpdateSet |= 0x800;
        lpGuiModuleModelOutputBuffer->UnlockForRead();

        return leUpdateSet;
    }

    // @ BrnGameModule.cpp:1146 - the update-thread stage machine: drives GamePrepare (one-time
    // setup) -> GameMain (per-frame update, repeating) -> GameRelease (teardown). meGameUpdateStage
    // is PREPARE(0)/MAIN(1)/RELEASE(2). Returns true to keep the thread alive.
    // ARTIST 0x823C5480: the public frame entry brackets ThreadLayout::Update.
    // Massive preparation follows the profiling bracket once native modules are loaded.
    void BrnGameModule::Update()
    {
        CgsDev::PerfMonCpu::StartProfiling();
        mThreadLayout.Update();
        CgsDev::PerfMonCpu::StopProfiling();
        BrnHW::System360HW* lpHardware = &mHardware;
        if (lpHardware->mbEngineModulesLoaded)
            lpHardware->mMassive.Prepare();
    }

    bool BrnGameModule::UpdateThread()
    {
        switch (meGameUpdateStage)
        {
        case E_GAMEUPDATESTAGE_PREPARE:
            if (!GamePrepare())
                break;
            // A finished prepare falls into the main stage: ARTIST 0x823F0AC4 branches past, and 0x823F0AC8..0x823F0AD4
            // (store MAIN, GameMain) is the one block both the PREPARE and MAIN arms reach.
            // fall through

        case E_GAMEUPDATESTAGE_MAIN:
            meGameUpdateStage = E_GAMEUPDATESTAGE_MAIN;
            GameMain();
            break;

        case E_GAMEUPDATESTAGE_RELEASE:
            meGameUpdateStage = E_GAMEUPDATESTAGE_RELEASE;
            if (GameRelease())
                meGameUpdateStage = E_GAMEUPDATESTAGE_PREPARE;
            break;

        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid update stage\n",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1199));
            CgsDev::Assert::EndAssert();
            break;
        }
        return true;
    }

    // @ BrnGameModule.cpp:3872 (ARTIST 0x823A8E28) - debug helper: fill liLength bytes at lpStart
    // with the repeating 32-bit pattern luValue. DWARF locals lpcStart / lacValue / liIndex
    // (cpp:3874..3876); the PS3 body (0x2DA2F4) and ARTIST share the shape: byte stores until the
    // pointer is word-aligned, then liLength / 4 word stores, then the liLength & 3 tail bytes, each
    // byte taken from lacValue by the pointer's low two bits. lacValue holds luValue low byte first
    // (ARTIST 0x823A8E2C..0x823A8E4C: stb r5, then >>8, >>16, >>24).
    void BrnGameModule::DebugSetMemoryToInt(void* lpStart, int32_t liLength, uint32_t luValue)
    {
        unsigned char* lpcStart = static_cast<unsigned char*>(lpStart);
        unsigned char  lacValue[4];
        int32_t        liIndex;

        lacValue[0] = static_cast<unsigned char>(luValue);
        lacValue[1] = static_cast<unsigned char>(luValue >> 8);
        lacValue[2] = static_cast<unsigned char>(luValue >> 16);
        lacValue[3] = static_cast<unsigned char>(luValue >> 24);

        while ((reinterpret_cast<int32_t>(lpcStart) & 3) != 0)
        {
            *lpcStart = lacValue[reinterpret_cast<int32_t>(lpcStart) & 3];
            lpcStart++;
            liLength--;
        }

        for (liIndex = 0; liIndex < liLength / 4; liIndex++)
        {
            *reinterpret_cast<uint32_t*>(lpcStart) = luValue;
            lpcStart += 4;
        }

        for (liIndex = (liLength & 3); liIndex > 0; liIndex--)
        {
            *lpcStart = lacValue[reinterpret_cast<int32_t>(lpcStart) & 3];
            lpcStart++;
        }
    }

    // @ BrnGameModule.cpp:1515 - after the GPU vsync wait completes, ask the frame-rate
    // manager how many simulation steps this render frame must run (driving GameMain's
    // catch-up loop count).
    void BrnGameModule::OnCompletionOfVsyncWait()
    {
        miNumSimFramesRequired = mFrameRateManager.UpdatePostRenderWait(
            mi8ActualFrameRateMinStepsThisFrame, mi8ActualFrameRateMaxStepsThisFrame);

    }

    // @ BrnGameModule.cpp:1565 - render the on-screen assert overlay via the renderer module.
    void BrnGameModule::RenderAssert(const AssertData* lpAssertData)
    {
        mRenderModule.RenderAssert(lpAssertData);
    }

    // @ BrnGameModule.cpp:3981 - debug-menu "step frame" callback: begin single-stepping and
    // request one step. The void* context is the game-module instance.
    void BrnGameModule::StepFrameCB(void* lpContext)
    {
        BrnGameModule* lpThis = static_cast<BrnGameModule*>(lpContext);
        lpThis->mbSteppingFrames = true;
        lpThis->mbDoStep = true;
    }

    // @ BrnGameModule.cpp:3996 - debug-menu "play frame" callback: while single-stepping,
    // request a resume.
    void BrnGameModule::PlayFrameCB(void* lpContext)
    {
        BrnGameModule* lpThis = static_cast<BrnGameModule*>(lpContext);
        if (lpThis->mbSteppingFrames)
            lpThis->mbStopStepping = true;
    }

    // @ X360 0x823A8B38 - the disk-error worker thread body. Raises the system dirty-disc
    // error UI for the given user and never returns (the console holds on the error UI).
    // Tail-calls straight into the XDK entry point.
    void BrnGameModule::DiskErrorThreadProc(unsigned long dwUserIndex)
    {
        XShowDirtyDiscErrorUI(dwUserIndex);
    }

    // @ X360 0x823C0268 - return the embedded hardware object (the launch/soft-reboot data
    // block the platform fills at boot). The X360 forms this + 0x9A11C0, which is &mHardware.
    BrnHW::System360HW* BrnGameModule::GetSoftRebootData()
    {
        return &mHardware;
    }

    // @ X360 0x823C0288 - forward to the hardware object's invite-reboot query (the X360
    // hands it &mHardware as the System360HW `this` and tail-calls).
    bool BrnGameModule::HasGameBeenRebootedDueToInvite()
    {
        return mHardware.HasGameBeenRebootedDueToInvite();
    }

    // @ X360 0x823C0278 - the soft-reboot flag. Reads a single byte at game-module + 0x9A1254,
    // which is mHardware + 0x94 (the launch-data flag byte BrnHW::LaunchData::mbIsLocalUserChange).
    bool BrnGameModule::HasGameBeenSoftRebooted()
    {
        return mHardware.mLaunchData.mbIsLocalUserChange;
    }

    // @ X360 0x823A9030 - the game module's GameTalk "StopRenderMetrics" receiver. Walks
    // every key of the incoming message and, on the "StopRenderMetrics" key, clears the
    // render-metrics-requested flag. Same receiver shape as
    // BrnDirector::Camera::BehaviourRenderMetrics::GameTalkMessageReceiver: the context
    // module is delivered by pointer-to-pointer (lppModule).
    void BrnGameModule::RenderMetricsMessageHandler(EA::GameTalk::GameTalkMessage* lpMessage,
                                                    BrnGameModule** lppModule)
    {
        BrnGameModule* lpModule = *lppModule;
        for (s32 liIndex = 0; liIndex < lpMessage->GetNumKeys(); ++liIndex)
        {
            const char* lpcKey = lpMessage->GetKey(liIndex);
            if (_stricmp(lpcKey, "StopRenderMetrics") == 0)
                lpModule->muRenderMetricsCount = 0;
        }
    }
}

// FOLDED FROM BrnGameModule_wN1_01.cpp
// ============================================================================
// b5-decomp/src/GameSource/Game/BrnGameModule_wN1_01.cpp
//
// Network wave N1, partfile 01 of BrnGameModule.cpp: the network bridges that compile against
// BrnGameModule.hpp as it stands (the module member is still the placeholder class; see
// BrnGameModule_wN1_02.cpp for the two update legs that need the real module).
//
//   BrnGame::BrnGameModule::BridgeWorldToNetwork
//     Original home GameBridgeWorldToX.cpp (its assert cites that file). Called once per
//     sub-step by DoUpdate_NetworkPostSim inside the post-sim input's write lock, and only
//     when the update set does not carry 0x20.
//
// The network -> game-state / world bridges (BridgeNetworkToGameState, BridgeNetworkToWorld,
// TranslateNetworkEventsToWorld) live in BrnGameModule_wN1_02.cpp.
// ============================================================================

#include "GameSource/Game/BrnGameModule.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                          // CgsModule::Event, VariableEventQueue<14000,16>::AddEvent
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                              // CgsSceneManager::EntityId (crasher owner / index)
#include "GameSource/Network/BrnNetworkModuleIO.h"                                        // PostSimulationInputBuffer
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"                               // TelemetryData, ETelemetryHook
#include "GameSource/World/BrnWorldModuleIO.h"                                            // BrnWorldIO::UpdateOutputBuffer
#include "GameSource/World/BrnEntityTypes.h"                                              // BrnWorld::EEntityTypeID
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnPlayerVehicleControls.h" // BrnWorld::PlayerVehicleControls

#include <cstring>   // std::memcpy (the 60-byte player-controls copy)

namespace BrnGame
{
    // =========================================================================================
    // BridgeWorldToNetwork
    //
    // Console body, in order:
    //   1. copy the world output's 60-byte PlayerVehicleControls into the post-sim input's;
    //   2. AppendVehicleOutputInterface / SetActiveRaceCarInterface / SetTrafficOutputInterface /
    //      SetCrashOutputInterface from the matching world-output interfaces;
    //   3. walk the vehicle manager's race-car crash queue for the first PRIMARY crash whose
    //      victim is the player's active race car. None -> done. Otherwise classify the crasher
    //      by its entity owner and post two network in-events onto the post-sim network queue:
    //        type 54, 4 bytes  -- the crasher's active race-car index (or INVALID);
    //        type 16, 20 bytes -- a TelemetryData { crash hook, "x.z" of the player position }.
    //
    // FLAG: the two in-event records are posted as their payloads. The console types are
    // NetworkInLocalPlayerCrashesEvent (one EActiveRaceCarIndex) and NetworkInTelemetryEvent
    // (one TelemetryData); both derive from the empty NetworkEvent<N> spine, so the payload IS
    // the record, byte for byte. Neither type has been added to BrnNetworkInEventTypeDefs.h
    // yet; the two ids are the immediates the console passes to AddEvent.
    //
    // FLAG: the player controls are copied with memcpy, as the console does, because the world
    // output hands them out as BrnWorldIO::PlayerVehicleControls (a 60-byte slice in
    // BrnWorldModuleIO.h) while the post-sim input holds the real BrnWorld::PlayerVehicleControls.
    // The static_asserts below keep the two spans equal until the slice is retyped.
    // =========================================================================================
    void BrnGameModule::BridgeWorldToNetwork(BrnNetwork::BrnNetworkModuleIO::PostSimulationInputBuffer* lpNetworkInput,
                                             const BrnWorldIO::UpdateOutputBuffer* lpWorldOutput)
    {
        CGS_STATIC_ASSERT((sizeof(BrnWorld::PlayerVehicleControls) == 60), "PlayerVehicleControls is the console's 60-byte record");
        CGS_STATIC_ASSERT((sizeof(BrnWorldIO::PlayerVehicleControls) == sizeof(BrnWorld::PlayerVehicleControls)),
                      "the world output's PlayerVehicleControls slice spans the real record");

        std::memcpy(lpNetworkInput->GetPlayerVehicleControls(),
                    lpWorldOutput->GetPlayerVehicleControls(),
                    sizeof(BrnWorld::PlayerVehicleControls));

        lpNetworkInput->AppendVehicleOutputInterface(lpWorldOutput->GetVehicleOutputInterface());
        lpNetworkInput->SetActiveRaceCarInterface(lpWorldOutput->GetActiveRaceCarOutputInterface());
        lpNetworkInput->SetTrafficOutputInterface(lpWorldOutput->GetTrafficNetworkOutputInterface());
        lpNetworkInput->SetCrashOutputInterface(lpWorldOutput->GetCrashNetworkOutputInterface());

        const BrnWorldIO::UpdateOutputBuffer::VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpRaceCarCrashQueue =
            lpWorldOutput->GetVehicleManagerOutputInterface()->GetRaceCarCrashEventQueue();

        for (s32 liRaceCarCrashIndex = 0; liRaceCarCrashIndex < lpRaceCarCrashQueue->GetLength(); ++liRaceCarCrashIndex)
        {
            const BrnPhysics::Vehicle::RaceCarCrashEvent* lpRaceCarCrashEvent = &lpRaceCarCrashQueue->GetEvent(liRaceCarCrashIndex);
            const EActiveRaceCarIndex leActiveRaceCarIndex =
                static_cast<EActiveRaceCarIndex>(lpRaceCarCrashEvent->mRaceCarVolumeInstanceID.GetEntityIDEntityIndex());

            if (leActiveRaceCarIndex == lpWorldOutput->GetPlayerActiveRaceCarIndex() && lpRaceCarCrashEvent->mbIsPrimaryCrash)
            {
                BrnNetwork::BrnNetworkModuleIO::NetworkInLocalPlayerCrashesEvent lLocalPlayerCrashesEvent;
                BrnNetwork::BrnNetworkModuleIO::NetworkInTelemetryEvent lTeleEvent;

                switch (CgsSceneManager::EntityId(static_cast<u32>(lpRaceCarCrashQueue->GetEvent(liRaceCarCrashIndex).mCrasherEntityID)).GetOwner())
                {
                    case BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE:
                        lLocalPlayerCrashesEvent.meCrasherRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_CRASHED_INTO_TRAFFIC);
                        break;

                    case BrnWorld::E_ENTITYTYPE_WORLD:
                    case BrnWorld::E_ENTITYTYPE_WORLD_GRAPHICS:
                        lLocalPlayerCrashesEvent.meCrasherRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                        lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_CRASHED_INTO_WORLD);
                        break;

                    case BrnWorld::E_ENTITYTYPE_RACECAR:
                    {
                        const EActiveRaceCarIndex leCrasherActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(
                            CgsSceneManager::EntityId(static_cast<u32>(lpRaceCarCrashEvent->mCrasherEntityID)).GetEntityIndex());
                        if (leActiveRaceCarIndex == leCrasherActiveRaceCarIndex)
                        {
                            lLocalPlayerCrashesEvent.meCrasherRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                            lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_CRASHED_STARTED_SHOWTIME);
                        }
                        else
                        {
                            lLocalPlayerCrashesEvent.meCrasherRaceCarIndex = leCrasherActiveRaceCarIndex;
                            lTeleEvent.mEventData.Construct(BrnNetwork::E_TELEMETRY_CRASHED_INTO_RACE_CAR);
                        }
                        break;
                    }

                    default:
                        // The console leaves the telemetry record unconstructed on this arm.
                        lLocalPlayerCrashesEvent.meCrasherRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
                        CGS_FAIL_AT("Unknown crash type", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Game/GameBridgeWorldToX.cpp", 437);
                        break;
                }

                lTeleEvent.mEventData.AddParameter(lpWorldOutput->GetActiveRaceCarOutputInterface()->GetPlayerPosition());

                lpNetworkInput->GetNetworkEventQueue()->AddEvent(lLocalPlayerCrashesEvent);
                lpNetworkInput->GetNetworkEventQueue()->AddEvent(lTeleEvent);
                break;
            }
        }
    }
}

// FOLDED FROM BrnGameModule_wN1_02.cpp
// ============================================================================
// b5-decomp/src/GameSource/Game/BrnGameModule_wN1_02.cpp
//
// Network wave N1, partfile 02 of BrnGameModule.cpp: the two NETWORK legs of the per-frame
// update cascade and the network -> game-state / world bridges they feed.
//
//   BrnGame::BrnGameModule::DoUpdate_NetworkPreSim
//   BrnGame::BrnGameModule::DoUpdate_NetworkPostSim
//   BrnGame::BrnGameModule::BridgeNetworkToGameState      (original home GameBridgeNetworkToX.cpp)
//   BrnGame::BrnGameModule::BridgeNetworkToWorld          (original home GameBridgeNetworkToX.cpp)
//   BrnGame::BrnGameModule::TranslateNetworkEventsToWorld (original home GameBridgeNetworkToX.cpp)
//
// The update legs drive mNetworkModule, so this file needs the REAL BrnNetwork::BrnNetworkModule.
// ⛔ It does NOT compile while BrnGameModule.hpp still defines its empty placeholder
// `class BrnNetworkModule` (C2011: two definitions of one class in this TU). It compiles as
// soon as the swap wave replaces that placeholder line with
// `#include "GameSource/Network/BrnNetworkModule.h"`. Do not mount it before then.
// BridgeNetworkToWorld also needs BrnWorldModuleIO.h's TrafficNetworkInputInterface to be the
// real BrnTraffic::BrnTrafficIO type (its SetTrafficNetworkInterface takes the network output's).
//
// On the console DoUpdate calls NetworkPreSim right after DoUpdate_InputPreWorld and
// NetworkPostSim right after DoUpdate_GameStatePostWorld, immediately before UpdateTimers.
// ============================================================================

#include "GameSource/Game/BrnGameModule.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"         // CgsModule::IOHelper<T>
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"            // CgsModule::LockBuffersForIO / UnlockBuffersForIO
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"     // VariableEventQueue<18432,16>::Append
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h"    // CgsInput::InputIO::OutputBuffer / PadOutputInformation
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"               // CgsGui::CgsGuiModuleIO::OutputBuffer
#include "GameSource/GameState/BrnGameStateModuleIO.h"               // BrnGameState::GameStateModuleIO::OutputBuffer
#include "GameSource/World/BrnWorldModuleIO.h"                       // BrnWorldIO::UpdateOutputBuffer
#include "GameSource/Network/BrnNetworkModule.h"                     // BrnNetwork::BrnNetworkModule (the real module)
#include "GameSource/Network/BrnNetworkModuleIO.h"                   // Pre/PostSimulationInputBuffer, OutputBuffer
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"           // the network OUT-event records the world translator reads
#include "GameSource/GameState/BrnGameActions.h"                     // LocalPlayer*Action / RestartTrafficAction
#include <cstring>   // std::memcpy (the restart-traffic hull copy)

namespace BrnGame
{
    // =========================================================================================
    // DoUpdate_NetworkPreSim
    //
    // Console body: the two network perf monitors bracket everything but the buffer's release;
    // an IOHelper carves this sub-step's PreSimulationInputBuffer "NetworkPreSim" off the INPUT
    // stack; under LockBuffersForIO(pre-sim input <- input output) it stages player 0's
    // controller port and pad-idle byte (only when player 0 has a pad), the game-timer status
    // snapshot and the system-menu flag; then the module's ProcessBeforeSimulation runs with
    // both stacks, the buffer, the network OUTPUT buffer and the update set, and its "in a
    // network game" answer is latched into mbOnline and _gbHACKIsOnline.
    // =========================================================================================
    void BrnGameModule::DoUpdate_NetworkPreSim(CgsModule::IOBufferStack* lpInputBufferStack,
                                               CgsModule::IOBufferStack* lpOutputBufferStack,
                                               const CgsInput::InputIO::OutputBuffer* lpInputOutputBuffer,
                                               BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutputBuffer,
                                               BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_NetworkAIRaceCar);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Network);

        CgsModule::IOHelper<BrnNetwork::BrnNetworkModuleIO::PreSimulationInputBuffer> lNetworkInput(
            lpInputBufferStack, "NetworkPreSim");
        BrnNetwork::BrnNetworkModuleIO::PreSimulationInputBuffer* lpNetworkInput = lNetworkInput;

        CgsModule::LockBuffersForIO(lpNetworkInput, lpInputOutputBuffer);

        s32 liControllerPort = 0;
        const CgsInput::InputIO::PadOutputInformation* lpPadInfo =
            GetPadInfoForPlayer0(lpInputOutputBuffer, &liControllerPort);
        if (lpPadInfo != 0)
        {
            lpNetworkInput->SetControllerPort(liControllerPort);
            // +0x3A0 of the pad record is the reference's mbPadIdle (the tree spells it
            // mbDisconnected).
            lpNetworkInput->SetPadIdle(lpPadInfo->mbDisconnected);
        }
        lpNetworkInput->SetTimerStatusInterface(&mTimerStatusInterface);
        lpNetworkInput->SetSysMenuOnScreen(mbIsSysMenuShowing);

        CgsModule::UnlockBuffersForIO(lpNetworkInput, lpInputOutputBuffer);

        mbOnline = mNetworkModule.ProcessBeforeSimulation(lpInputBufferStack, lpOutputBufferStack,
                                                          lpNetworkInput, lpNetworkOutputBuffer, lUpdateSet);
        _gbHACKIsOnline = mbOnline;

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Network);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_NetworkAIRaceCar);
    }

    // =========================================================================================
    // DoUpdate_NetworkPostSim
    //
    // Console body: the same monitor pair; an IOHelper carves a PostSimulationInputBuffer
    // "NetworkPostSim" off the INPUT stack; under LockBuffersForIO(post-sim input <- game-state,
    // world and GUI outputs):
    //   BridgeWorldToNetwork (skipped while the update set carries 0x20, the boot-video frames),
    //   BridgeGameStateToNetwork,
    //   the GUI out-event queue bulk-appended into the buffer's GUI queue,
    //   TranslateGuiEventsToNetworkEvents (GUI out-events -> the buffer's network queue);
    // all locks released, then the module's ProcessAfterSimulation with both stacks, the buffer
    // and the update set.
    // =========================================================================================
    void BrnGameModule::DoUpdate_NetworkPostSim(CgsModule::IOBufferStack* lpInputBufferStack,
                                                CgsModule::IOBufferStack* lpOutputBufferStack,
                                                const BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutputBuffer,
                                                const BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer,
                                                const CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutputBuffer,
                                                BrnUpdateSet lUpdateSet)
    {
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_NetworkAIRaceCar);
        CgsDev::PerfMonCpu::StartMonitor(mCpuMonitors.miUT_Network);

        CgsModule::IOHelper<BrnNetwork::BrnNetworkModuleIO::PostSimulationInputBuffer> lpNetworkPostSimulationInputBuffer(
            lpInputBufferStack, "NetworkPostSim");

        CgsModule::LockBuffersForIO(lpNetworkPostSimulationInputBuffer, lpGameStateOutputBuffer, lpWorldOutputBuffer, lpGuiOutputBuffer);

        if ((lUpdateSet & 0x20) == 0)
        {
            BridgeWorldToNetwork(lpNetworkPostSimulationInputBuffer, lpWorldOutputBuffer);
        }
        BridgeGameStateToNetwork(lpNetworkPostSimulationInputBuffer, lpGameStateOutputBuffer);

        lpNetworkPostSimulationInputBuffer->GetGuiEventQueue()->Append(*lpGuiOutputBuffer->GetOutEventQueue());
        TranslateGuiEventsToNetworkEvents(lpNetworkPostSimulationInputBuffer->GetNetworkEventQueue(),
                                          lpGuiOutputBuffer->GetOutEventQueue());

        CgsModule::UnlockBuffersForIO(lpNetworkPostSimulationInputBuffer, lpGameStateOutputBuffer, lpWorldOutputBuffer, lpGuiOutputBuffer);

        mNetworkModule.ProcessAfterSimulation(lpInputBufferStack, lpOutputBufferStack, lpNetworkPostSimulationInputBuffer, lUpdateSet);

        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_Network);
        CgsDev::PerfMonCpu::StopMonitor(mCpuMonitors.miUT_NetworkAIRaceCar);
    }

    // =========================================================================================
    // BridgeNetworkToGameState
    //
    // Called by DoUpdate_GameStatePreWorld inside the pre-world input's write lock and a read
    // lock on the network output. Console body, in order: the two argument asserts; append the
    // network output's game-event queue and its takedown queue into the pre-world input (each
    // after asserting its getter); assert the three interface getters; merge the
    // NetworkToGameStateInterface, install the player-status and player-results interfaces;
    // store the invites-open byte; then TranslateNetworkEventsToGameEvents.
    // =========================================================================================
    void BrnGameModule::BridgeNetworkToGameState(BrnGameState::GameStateModuleIO::PreWorldInputBuffer* lpGameStateInput,
                                                 const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput)
    {
        CGS_ASSERT_AT(lpGameStateInput, "lpGameStateInput", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 223);
        CGS_ASSERT_AT(lpNetworkOutput, "lpNetworkOutput", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 224);

        CGS_ASSERT_AT(lpNetworkOutput->GetGameEventQueue(), "lpNetworkOutput->GetGameEventQueue()", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 230);
        lpGameStateInput->GetGameEventQueue()->Append(*lpNetworkOutput->GetGameEventQueue());

        CGS_ASSERT_AT(lpNetworkOutput->GetTakedownEventOutputQueue(), "lpNetworkOutput->GetTakedownEventOutputQueue()", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 233);
        lpGameStateInput->GetTakedownEventInputQueue()->Append(*lpNetworkOutput->GetTakedownEventOutputQueue());

        CGS_ASSERT_AT(lpNetworkOutput->GetNetworkToGameStateInterface(), "lpNetworkOutput->GetNetworkToGameStateInterface()", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 236);
        CGS_ASSERT_AT(lpNetworkOutput->GetInGamePlayerStatusInterface(), "lpNetworkOutput->GetInGamePlayerStatusInterface()", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 237);
        CGS_ASSERT_AT(lpNetworkOutput->GetPlayerResultsInterface(), "lpNetworkOutput->GetPlayerResultsInterface()", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 238);

        lpGameStateInput->AppendGetNetworkToGameStateInterface(lpNetworkOutput->GetNetworkToGameStateInterface());
        lpGameStateInput->SetPlayerStatusInterface(lpNetworkOutput->GetInGamePlayerStatusInterface());
        lpGameStateInput->SetNetworkPlayerResultsInterface(lpNetworkOutput->GetPlayerResultsInterface());
        lpGameStateInput->SetInvitesOpen(lpNetworkOutput->AreInvitesOpen());

        TranslateNetworkEventsToGameEvents(lpGameStateInput, lpNetworkOutput);
    }

    // =========================================================================================
    // BridgeNetworkToWorld
    //
    // Called by DoUpdate_World between BridgeControllerToWorld and BridgeGameStateToWorld, with
    // the network output read-locked. No asserts on the console.
    // =========================================================================================
    void BrnGameModule::BridgeNetworkToWorld(BrnWorldIO::UpdateInputBuffer* lpWorldInput,
                                             const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput)
    {
        TranslateNetworkEventsToWorld(lpWorldInput, lpNetworkOutput);
        lpWorldInput->AppendVehicleDriverInputInterface(lpNetworkOutput->GetVehicleDriverInputInterface());
        lpWorldInput->AppendVehicleInputInterface(lpNetworkOutput->GetVehicleInputInterface());
        lpWorldInput->SetCrashNetworkInterface(lpNetworkOutput->GetCrashNetworkInputInterface());
        lpWorldInput->SetTrafficNetworkInterface(lpNetworkOutput->GetTrafficNetworkInputInterface());
    }

    // =========================================================================================
    // TranslateNetworkEventsToWorld
    //
    // Called first by BridgeNetworkToWorld: walk the network output's event queue and hand the
    // world-bound OUT events on -- car colour / paint finish (19), lost / regained contact (23)
    // and car-select status (48) into the world input's per-car arrays; player-left-game (24),
    // local-player-disconnected (40) and restart-traffic (43) onto its game-action queue.
    // =========================================================================================
    void BrnGameModule::TranslateNetworkEventsToWorld(BrnWorldIO::UpdateInputBuffer* lpWorldInput,
                                                      const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutput)
    {
        namespace NetIO = BrnNetwork::BrnNetworkModuleIO;
        namespace GsIO  = BrnGameState::GameStateModuleIO;

        const NetIO::NetworkEventQueue* lpNetworkEventQueue = lpNetworkOutput->GetNetworkEventQueue();
        CGS_ASSERT_AT(lpNetworkEventQueue, "lpNetworkEventQueue", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 349);

        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        for (s32 liEventType = lpNetworkEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventType = lpNetworkEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventType)
            {
                case NetIO::NetworkOutRestartTrafficEvent::KI_EVENT_TYPE:                   // 43
                {
                    const NetIO::NetworkOutRestartTrafficEvent* lpRestartTrafficEvent =
                        reinterpret_cast<const NetIO::NetworkOutRestartTrafficEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpRestartTrafficEvent, "lpRestartTrafficEvent", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 365);
                    GsIO::RestartTrafficAction lRestartTrafficAction;
                    CgsCore::MemCpy(lRestartTrafficAction.mau16ActveHulls, lpRestartTrafficEvent->mau16ActveHulls,
                                sizeof(lRestartTrafficAction.mau16ActveHulls));
                    lpWorldInput->GetGameActionQueue()->AddGameAction(lRestartTrafficAction);
                    break;
                }
                case NetIO::NetworkOutLocalPlayerDisconnected::KI_EVENT_TYPE:               // 40
                {
                    GsIO::LocalPlayerDisconnectedAction lDisconnectedAction;
                    lpWorldInput->GetGameActionQueue()->AddGameAction(lDisconnectedAction);
                    break;
                }
                case NetIO::NetworkOutPlayerLeftGame::KI_EVENT_TYPE:                        // 24
                {
                    GsIO::LocalPlayerLeftGameAction lLeftGameAction;
                    lpWorldInput->GetGameActionQueue()->AddGameAction(lLeftGameAction);
                    break;
                }
                case NetIO::NetworkOutPlayerChangedCarColourEvent::KI_EVENT_TYPE:           // 19
                {
                    const NetIO::NetworkOutPlayerChangedCarColourEvent* lpPlayerChangedCarColourEvent =
                        reinterpret_cast<const NetIO::NetworkOutPlayerChangedCarColourEvent*>(lpEvent);
                    CGS_ASSERT_AT(lpPlayerChangedCarColourEvent, "lpPlayerChangedCarColourEvent", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 394);
                    const EActiveRaceCarIndex leActiveRaceCarIndex = lpPlayerChangedCarColourEvent->GetActiveRaceCarIndex();
                    if (static_cast<u32>(leActiveRaceCarIndex) <= 7u)
                    {
                        lpWorldInput->SetRaceCarColourIndex(leActiveRaceCarIndex,
                                                            lpPlayerChangedCarColourEvent->GetCarColourIndex());
                        lpWorldInput->SetRaceCarPaintFinishIndex(leActiveRaceCarIndex,
                                                                 lpPlayerChangedCarColourEvent->GetPaintFinishIndex());
                    }
                    break;
                }
                case NetIO::NetworkPlayerDisconnectedEvent::KI_EVENT_TYPE:                  // 23
                {
                    const NetIO::NetworkPlayerDisconnectedEvent* lpDisconnected =
                        reinterpret_cast<const NetIO::NetworkPlayerDisconnectedEvent*>(lpEvent);
                    if (lpDisconnected->GetDisconnectStatus() ==
                        NetIO::NetworkPlayerDisconnectedEvent::E_DISCONNECT_STATUS_LOST_CONTACT)
                    {
                        lpWorldInput->SetLostContact(lpDisconnected->GetActiveRaceCarIndex());
                    }
                    else if (lpDisconnected->GetDisconnectStatus() ==
                             NetIO::NetworkPlayerDisconnectedEvent::E_DISCONNECT_STATUS_CONNECTED)
                    {
                        lpWorldInput->SetRegainedContact(lpDisconnected->GetActiveRaceCarIndex());
                    }
                    break;
                }
                case NetIO::NetworkOutPlayerCarSelectStatus::KI_EVENT_TYPE:                 // 48
                {
                    const NetIO::NetworkOutPlayerCarSelectStatus* lpPlayerCarSelectStatus =
                        reinterpret_cast<const NetIO::NetworkOutPlayerCarSelectStatus*>(lpEvent);
                    CGS_ASSERT_AT(lpPlayerCarSelectStatus, "lpPlayerCarSelectStatus", CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE, 429);
                    lpWorldInput->SetCarSelectStatus(lpPlayerCarSelectStatus->meActiveRaceCarIndex,
                                                     lpPlayerCarSelectStatus->mbInCarSelect);
                    break;
                }
                default:
                    break;
            }
        }
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_GAMEBRIDGENETWORKTOX_FILE
#undef CGS_ARTIST_FILE_CGSMODULEIOHELPER
#undef CGS_ARTIST_FILE_CGSMODULEUTILS
