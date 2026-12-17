#include "GameShared/GameClasses/Gui/CgsGuiShared.h"
#include "GameSource/Graphics/BrnRendererModuleIO.h"
#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsModuleUtils.h"
#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowController.h"   // embedded controller and SendEvent
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"   // DebugManager::Update during load
#include "GameSource/Resource/BrnGameDataModule.h"   // GameDataModule + gpBurnoutGame->GetGameDataModule()
#include "GameSource/Resource/BrnGameDataModuleIO.h" // GameDataIO::InputBuffer/OutputBuffer (LoadSoundModule args)
#include "GameSource/Sound/Module/BrnRootSoundModule.h"   // RootSoundModule + gpBurnoutGame->GetSoundModule() (stage 4)
#include "GameSource/Game/BrnGameModule.hpp"         // gpBurnoutGame (the update IO stacks)
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_OutputBuffer.h"   // EffectsIO::OutputBuffer (LoadEffectsModule scratch buffer)
#include "GameSource/World/BrnWorldModuleIO.h"       // BrnWorldIO::UpdateOutputBuffer (LoadWorldModule scratch buffer)
#include "GameSource/World/BrnWorldModule.h"         // BrnWorld::WorldModule::Update (the per-frame world drive)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h" // CgsMemory::LinearMalloc (the world frame allocator)
#include "GameSource/Game/BrnLoadingScreenRenderer.h" // BrnGame::ELoadingScreenCommand (the command slot values)
#include "GameSource/Director/DirectorModule/BrnDirectorModuleIOOutputBuffer.hpp" // DirectorIO::OutputBuffer (stage 3)
#include "GameSource/GameState/BrnGameStateModule.h"    // BrnGameState::GameStateModule::GetOutputBuffer (BridgeGameStateToWorld source)
#include "GameSource/Game/GameBridgeGameStateToX.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"  // GameStateModuleIO::OutputBuffer (its lock bracket)
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"  // CgsGuiModuleIO::Input/OutputBuffer (the C4 sound-leg GUI endpoints)
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"   // CgsModule::LockBuffersForIO (the partial spine's network -> GUI bracket)
#include "GameSource/Network/BrnNetworkModule.h"              // BrnNetwork::BrnNetworkModule::ProcessBeforeSimulation (the partial spine)
#include "GameSource/Network/BrnNetworkModuleIO.h"            // BrnNetworkModuleIO::PreSimulationInputBuffer / OutputBuffer

#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"

static const char KAC_ARTIST_ASSERT_FILE[] =
    "..\\..\\..\\GameSource\\GameFlowController/TopLevel/BrnGameMainFlowStates.h";


// The loading flow uses the actual GameData member and its persistent resource IO pair.
static bool g_bLoggedGameDataPrepare = false;

namespace
{
    // The dispatch write buffer the loading-screen commands post onto (the X360 flow state
    // reaches it the same way: the module global -> the manager's write pointer,
    // *(*(off_830102D0 + 2524268) + 39312) @0x823EF688).
    BrnGame::DispatchThreadInputBuffer* GetDispatchWriteBuffer()
    {
        return gpBurnoutGame->GetDispatchThreadInputBufferManager().GetWriteBuffer();
    }
}

// X360 byte_82FAE28E -- the scripted-load PARK flag. Defined further down with the
// CheckDiskSpace state (its historical home; it is not that state's private flag).
// ⭐ CORRECTED 2026-08-14 (boot audit F-P4-1): this is not a "CheckDiskSpace entered"
// marker -- EVERY pre-title OnEnter raises it (LOADING/MARKETING/CHECK_DISK/START each
// do clear -> assert stage==START -> set), MemoryCard/CompleteLoading enter with it
// cleared, and the single runtime clear is ResumeLoadingWorld on the title pre-accept.
// That discipline is what parks the whole world load behind the title on the console.
extern bool gBrnScriptedLoadPaused;

// --- MainGameFlowState (abstract base) --------------------------------------------------
// MainGameFlowState::MainGameFlowState is implicit: DWARF BrnGameMainFlowStates.h:40 lists no declaration line.
void MainGameFlowState::OnEnter() {}
void MainGameFlowState::OnLeave() {}
void MainGameFlowState::Update() {}
void MainGameFlowState::Render() {}

// --- LoadingScriptedState ---------------------------------------------------------------
// LoadingScriptedState::LoadingScriptedState is implicit: DWARF BrnGameMainFlowStates.h:65 lists no declaration line.
void LoadingScriptedState::OnEnter() {}
void LoadingScriptedState::OnLeave() {}
void LoadingScriptedState::Render()
{
    // ARTIST 823E7998 is shared by all six loading-state Render slots.
    if (gBrnScriptedLoadStage == 8)
        gpBurnoutGame->DoDispatch();
}

// ARTIST 823CE098: original supplied-IO GUI command producer.
void LoadingScriptedState::RenderGUI(
    CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
    CgsGui::CgsGuiModuleIO::OutputBuffer* /*lpGuiOutput*/,
    CgsGui::ModelIO::OutputBuffer* /*lpGuiModelOutput*/,
    CgsGui::ViewIO::InputBuffer* lpGuiViewInput,
    bool lbSkipGui)
{
    // DWARF locals lpRendererInputBuffer / lpRendererOutputBuffer (BrnLoadingScriptedState.cpp:958/959) and lCamera (:1026).
    // ARTIST 0x823CE0A4..0x823CE1F4 zeroes both pointers before CreateIOBuffer and reloads gpBurnoutGame (lwz 0x2D0) at every
    // use: no module or stack locals.
    RendererIO::InputBuffer* lpRendererInputBuffer = 0;
    RendererIO::OutputBuffer* lpRendererOutputBuffer = 0;
    gpBurnoutGame->GetUpdateInputBufferStack()->CreateIOBuffer(&lpRendererInputBuffer, 0);
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpRendererOutputBuffer, 0);

    gpBurnoutGame->GetDispatchThreadInputBufferManager().GetWriteBuffer()->LockForWrite();
    gpBurnoutGame->GetDispatchThreadInputBufferManager().GetWriteBuffer()->SetIsDiskError(gpBurnoutGame->GetIsDiskError());
    gpBurnoutGame->GetDispatchThreadInputBufferManager().GetWriteBuffer()->UnlockForWrite();
    gpBurnoutGame->GetRenderModule().Update(gpBurnoutGame->GetUpdateInputBufferStack(), gpBurnoutGame->GetUpdateOutputBufferStack(),
                                            lpRendererInputBuffer, lpRendererOutputBuffer);
    if (!lbSkipGui)
    {
        CgsModule::LockBuffersForIO(lpGuiInput, lpRendererOutputBuffer);
        gpBurnoutGame->BridgeRendererToGui(lpGuiInput, lpRendererOutputBuffer);
        CgsModule::UnlockBuffersForIO(lpGuiInput, lpRendererOutputBuffer);
        lpGuiInput->LockForWrite();
        CgsGraphics::Camera lCamera = CgsGui::GetGuiCamera();
        lpGuiInput->SetCamera(lCamera);
        lpGuiInput->UnlockForWrite();
        lpRendererOutputBuffer->LockForRead();
        gpBurnoutGame->GetGuiModule().Render(lpGuiViewInput, lpGuiInput, lpRendererOutputBuffer);
        lpRendererOutputBuffer->UnlockForRead();
    }

    gpBurnoutGame->GetUpdateInputBufferStack()->DestroyIOBuffer(&lpRendererInputBuffer);
    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpRendererOutputBuffer);
}
// @ 0x823C6AB0 -- the base FinishLoading is a tail-call into the flow controller's
// SendEvent(STATEEND); it is vtable-only (no static callers on either side). The PC body
// was empty, so a dispatch through it silently did nothing (boot audit F-P6-19).
void LoadingScriptedState::FinishLoading()
{
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(
            BrnGameMainFlowController::E_MGE_STATEEND);
}

// The scripted world-load stage (X360 dword_82FAE4B0 -- a GLOBAL shared by every flow
// state, NOT a per-instance member; the ARTIST stage set drifted from the PS3-DWARF
// ELoadingStateStage enum: 1 sound-again, 2 effects, 3 gamestate2, 4 GUI second prepare,
// 5 world module, 6 sound world-loaded cue -> 8, 7 world collision, 8 done).
s32 gBrnScriptedLoadStage = 0;

namespace
{
    // One-shot per-stage log (the deferred stages advance immediately; keep the
    // progression visible in BrnGame.log the way InitialLoadingScreen's stages are).
    void LogScriptedStageOnce(s32 liStage, const char* lpcWhat)
    {
        static bool s_abLogged[9] = { false, false, false, false, false, false, false, false, false };
        if (liStage < 0 || liStage > 8 || s_abLogged[liStage])
            return;
        s_abLogged[liStage] = true;
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "ScriptedLoad: stage " << liStage << " (" << lpcWhat << ")\n";
    }
}

// @ 0x823A85B0 -- the title pre-accept resume: assert the scripted load is still parked at
// START, then clear the park flag (byte_82FAE28E) so the per-frame spine below starts
// advancing the stages. The body is UNCONDITIONAL on the console; the guard lives at the
// call site (StartScreen::Update's 0x9A0649 pre-accept latch).
void LoadingScriptedState::ResumeLoadingWorld()
{
    CGS_ASSERT_AT(gBrnScriptedLoadStage == E_LOADINGSTATESTAGE_START,
        "meLoadingStateStage == E_LOADINGSTATESTAGE_START",
            KAC_ARTIST_ASSERT_FILE, 209 /* ARTIST 0x823A85D4 */);   // X360 h:209

    gBrnScriptedLoadPaused = false;
}

// @ 0x823E7820 -- one frame of the EFFECTS-module load (scripted-load stage 2).
//
// ⭐ REAL since 2026-09-02 (tyre-mark wave). It was `LogScriptedStageOnce(2,
// "LoadEffectsModule [deferred]")` and a fall-through, which is why EffectsModule::Prepare had
// never run: the trail system was never Constructed, the FX bundle was never requested, and
// TrailSystem::mbIsReady could not have been raised by anything.
//
// Console body, statement for statement:
//     CreateIOBuffer<EffectsIO::OutputBuffer>(updateOutputStack, &effectsOut)   (h:52 assert)
//     if (effectsModule->vtbl+0x40(gameDataOut->GetAllocatorList(), updateOutputStack, effectsOut))
//         { DestroyIOBuffer (h:57 assert); return true; }
//     LockForRead(effectsOut);
//     gameDataIn->attribQueue.Append<2048,16>(effectsOut->GetVaultRequestInterface()->queue);
//     gameDataIn->AppendRequestInterface<4096>(effectsOut->GetResourceRequestInterface());
//     UnlockForRead(effectsOut);
//     DestroyIOBuffer; return false;
bool LoadingScriptedState::LoadEffectsModule(
        BrnResource::GameDataIO::InputBuffer* lpGameDataInputBuffer,
        const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutputBuffer)
{
    // The IOHelper carries the CgsModuleIOHelper.h:52 / :57 asserts; its destructor is inlined on
    // both exits (ARTIST asserts at 0x823E7930 and 0x823E7970).
    CgsModule::IOHelper<BrnEffects::EffectsIO::OutputBuffer> lpEffectsOutputBuffer(
        gpBurnoutGame->GetUpdateOutputBufferStack(), "Effects");

    if (!gpBurnoutGame->GetEffectsModule().Prepare(
            lpGameDataOutputBuffer->GetAllocatorList(), gpBurnoutGame->GetUpdateOutputBufferStack(),
            lpEffectsOutputBuffer))
    {
        lpEffectsOutputBuffer->LockForRead();
        // The console reads BOTH interfaces through the CONST accessors under the read lock
        // (the pair guarded by "Not locked for reading"). Through the non-const pointer, C++
        // overload resolution picks the write-lock accessors instead, and their guard ("Not
        // locked for writing") fires on the first prepare frame of every boot -- the assert
        // screen was the whole game from then on. Same shape as LoadWorldModule below.
        lpGameDataInputBuffer->GetAttribSysRequestInterface()->mRequestQueue.Append(
            static_cast<const BrnEffects::EffectsIO::OutputBuffer*>(lpEffectsOutputBuffer)->GetVaultRequestInterface()->mRequestQueue);
        lpGameDataInputBuffer->AppendRequestInterface<4096>(
            static_cast<const BrnEffects::EffectsIO::OutputBuffer*>(lpEffectsOutputBuffer)->GetResourceRequestInterface());
        lpEffectsOutputBuffer->UnlockForRead();
        return false;
    }
    return true;
}

// @ 0x823E72F0 -- one frame of the world-module load. Create a scratch BrnWorldIO::
// UpdateOutputBuffer on the update output stack ("World"), drive WorldModule::Prepare
// (vtable +68) with the update IO stacks + the GameData allocator list, and -- while it
// reports "still preparing" -- forward the world's staged resource requests into the
// GameData input buffer (that append is what carries the vault / district-map / PVS /
// surface-list requests into the GameData pump each frame).
bool LoadingScriptedState::LoadWorldModule(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                           const BrnResource::GameDataIO::OutputBuffer* lpGDMOutput)
{
    // DWARF locals lpWorldOutputBuffer / lbResult (BrnLoadingScriptedState.cpp:617/618) and its raw CreateIOBuffer /
    // DestroyIOBuffer calls. ARTIST 0x823E7324..0x823E73D0 keeps no update-stack locals (the stacks are reloaded from
    // gpBurnoutGame for each call), has no null test on either GameData buffer (GetAllocatorList is called straight on
    // the output buffer, LockForRead follows the Prepare test directly) and no zero-initialisation of the buffer pointer.
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer;
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpWorldOutputBuffer, "World");
    // (CreateIOBuffer<T> runs UpdateOutputBuffer::Construct @0x827CA0F8 itself, as the X360
    //  instantiation @0x823AD100 does.)

    // ARTIST 0x823E733C..0x823E7358 passes GetAllocatorList()'s result unchanged as Prepare's fifth argument. The
    // declarations disagree on constness (BrnGameDataModuleIO.h:183 returns `const AllocatorList*`, BrnWorldModule.h:216
    // takes `AllocatorList*`), so the const_cast only reconciles those two declarations. DWARF BrnWorldModule.h:346
    // declares `virtual bool Prepare(IOBufferStack*, IOBufferStack*, UpdateOutputBuffer*, const AllocatorList*)`: header lead.
    const bool lbResult = gpBurnoutGame->GetWorldModule().Prepare(
        gpBurnoutGame->GetUpdateInputBufferStack(), gpBurnoutGame->GetUpdateOutputBufferStack(), lpWorldOutputBuffer,
        const_cast<BrnResource::GameDataIO::AllocatorList*>(lpGDMOutput->GetAllocatorList()));

    if (!lbResult)
    {
        lpWorldOutputBuffer->LockForRead();
        // The X360 reads through the CONST accessor (0x823B5780) under the read lock.
        lpGDMInput->AppendRequestInterface<4096>(
            static_cast<const BrnWorldIO::UpdateOutputBuffer*>(lpWorldOutputBuffer)->GetResourceRequestResourceInterface());
        // X360 (headless-IDA @0x823E72F0): also bulk-append the world output's AttribSys
        // vault request queue (<2048>) into the GameData input's attrib queue
        // (VariableEventQueue<32768,16>::Append<2048,16>) -- this is what carries the
        // world's RegisterVault into the GameData pump's AttribSysModule update.
        lpGDMInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            static_cast<const BrnWorldIO::UpdateOutputBuffer*>(lpWorldOutputBuffer)->GetAttribSysVaultRequestInterface()->mRequestQueue);
        lpWorldOutputBuffer->UnlockForRead();
    }

    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpWorldOutputBuffer);
    return lbResult;
}

// @ 0x823E73E0 -- one frame of the WORLD COLLISION load (scripted-load stage 7). Same shape
// as LoadWorldModule above: create a scratch BrnWorldIO::UpdateOutputBuffer on the update
// output stack ("World"), drive WorldModule::PrepareWorldCollision with the update IO stacks,
// and -- while it reports "still preparing" -- forward the world's staged resource requests
// into the GameData input buffer. That forward is what carries the "TRK_COLL" LoadBundle and
// then the 396 "TRK_CLIL<n>" AcquireResourceList requests into the GameData pump.
//
// ⭐⭐ THE X360's TRUE ARM CALLS BrnEffects::EffectsModule::PostWorldPreparePrepare @0x822902F0,
// AND IT NOW RUNS. The deferral note that stood here said "the PC EffectsModule is still
// `u8 mOpaqueBody[0x2F550]` -- writing into an opaque slice at console byte offsets is the
// memory-bug class this project forbids". That was true when it was written and is STALE: the
// real EffectsModule, with named members (mSurfaceList at EffectsModule.h:381), has been on the
// build list since the effects wave, and this file's own stage 2 already drives its Prepare.
//
// The note also said its absence "cannot block the load" -- true, and beside the point. It is
// the ONLY writer of mSurfaceList, and the surface list is the tyre mark's LAST GATE:
// HandleWheels @0x82296C80 reads SkidMarksEnabled / the threshold / the type out of the
// surface's visualfxsurface sub-collection, and falls back to a ZEROED
// Attrib::DefaultDataArea(24) when the lookup fails. MEASURED with it deferred (runs 14-16,
// BRN_SKID_PROBE, 368 gate lines on the road):
//     [skid] ... surf=1/0 ref=0 en=0 skid=0.0440 > thr=0.0000 type=0 ready=1
//     [skid] ... surf=2/0 ref=0 en=0 skid=0.0452 > thr=0.0000 type=0 ready=1
// `/0` is Num_Surfaces() and `ref=0` is Surfaces(id) returning null -- an EMPTY list, because
// nothing had ever pointed the instance at the world's surfacelist collection. Three adjacent
// zeros that read exactly like a surface with skid marks deliberately switched off.
//
// A "gate is stale, not dead" case, and the question that found it is the one that note could
// not answer: WHEN DID THIS LAST RUN? Never.
// ⭐ ARITY from the DecFIGS DWARF (BrnGameMainFlowStates.h:52 --
// `bool LoadWorldCollision(InputBuffer*, const OutputBuffer*)`), NOT from the IDA export
// prototype, which reports only `(a1, a2)`: the console body never reads the GameData
// OUTPUT buffer (unlike LoadWorldModule, which pulls the allocator list out of it), so
// Hex-Rays dropped the unread parameter. The call site @0x823F22D8 passes three registers.
// The parameter is kept, and kept unused, so the signature matches the shipped one.
bool LoadingScriptedState::LoadWorldCollision(BrnResource::GameDataIO::InputBuffer* lpGDMInput,
                                              const BrnResource::GameDataIO::OutputBuffer* lpGDMOutput)
{
    (void)lpGDMOutput;   // read by neither the console body nor this one

    // DWARF locals lpWorldOutputBuffer / lbResult (BrnLoadingScriptedState.cpp:654/655). ARTIST 0x823E73F8..0x823E74AC keeps
    // no update-stack locals (the stacks are reloaded from gpBurnoutGame at each call), does not zero the buffer pointer
    // and has no null test on the GameData input buffer before LockForRead.
    BrnWorldIO::UpdateOutputBuffer* lpWorldOutputBuffer;
    bool lbResult;
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpWorldOutputBuffer, "World");

    lbResult = gpBurnoutGame->GetWorldModule().PrepareWorldCollision(
        gpBurnoutGame->GetUpdateInputBufferStack(), gpBurnoutGame->GetUpdateOutputBufferStack(), lpWorldOutputBuffer);

    if (!lbResult)
    {
        lpWorldOutputBuffer->LockForRead();
        // The X360 reads through the CONST accessor (0x823B5780) under the read lock -- the
        // same pair LoadWorldModule uses.
        lpGDMInput->AppendRequestInterface<4096>(
            static_cast<const BrnWorldIO::UpdateOutputBuffer*>(lpWorldOutputBuffer)->GetResourceRequestResourceInterface());
        lpGDMInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            static_cast<const BrnWorldIO::UpdateOutputBuffer*>(lpWorldOutputBuffer)->GetAttribSysVaultRequestInterface()->mRequestQueue);
        lpWorldOutputBuffer->UnlockForRead();
    }
    else
    {
        // The console's own position: the collision prepare has finished, so the world's
        // surfacelist collection exists and the effects module can point its instance at it
        // and push every surface's skid-mark colour pair into the trail system.
        //
        // ⭐ THE 0xC0000005 THAT TOOK THIS BACK OUT ON 2026-09-02 (runs 17/18,
        //   Attrib::Instance::GetClass + 0x11 <- PostWorldPreparePrepare + 0x22F/+0x298)
        // was NOT an AttribSys instance-binding problem and NOT an asset gap. It was a
        // one-argument transcription defect in Attrib::Gen::visualfxsurface's constructor:
        // the console's @0x8227FC00 takes an Attrib::RefSpec (its Instance ctor is
        // sub_8280A248, which opens with `bl Attrib__RefSpec__GetCollection`), and this tree
        // declared it taking an Attrib::Collection*. Every caller passes the surface layout
        // +0x10 -- an embedded 24-byte RefSpec -- so reading it as a Collection fetched
        // mpClass from +0x20, eight bytes past the record, and dereferenced the garbage.
        // `GetClass + 0x11` is precisely the `mov eax,[rax]` after `mov rax,[rax+0x20]`.
        // Fixed in GameSource/AttribSys/Generated/classes/visualfxsurface.h + the four call
        // sites (2026-09-03). The [skid-bind] line in PostWorldPreparePrepare prints both
        // sides of the resolve on the first pass.
        gpBurnoutGame->GetEffectsModule().PostWorldPreparePrepare();
    }

    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpWorldOutputBuffer);
    return lbResult;
}

// ⭐ X360 0x823EF4D8 -- LoadingScriptedState::LoadGameState2, scripted stage 3.
//
// The console body:
//     CreateIOBuffer<GameStateModuleIO::OutputBuffer>(updateOutStack, &out, "GameState");
//     if (GameStateModule::Prepare2(&gGameModule.mGameStateModule, out)) {
//         DestroyIOBuffer(out); return 1;
//     }
//     LockForRead(out);
//     gameDataIn->AppendRequestInterface<3072>(out->GetResourceRequestInterface());
//     UnlockForRead(out);
//     DestroyIOBuffer(out); return 0;
//
// ARTIST823EF4D8: a fresh GameState output on each second-prepare attempt.
bool LoadingScriptedState::LoadGameState2(
        BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
        const BrnResource::GameDataIO::OutputBuffer* /*lpGameDataOutput*/)
{
    // ARTIST 0x823EF504 fills the stack pointer through CreateIOBuffer. The game
    // and its buffer stack are fetched again after calls (0x823EF50C, 0x823EF554).
    BrnGameState::GameStateModuleIO::OutputBuffer* lpGameStateOutput;
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpGameStateOutput, "GameState");
    if (!gpBurnoutGame->GetGameStateModule().Prepare2(lpGameStateOutput))
    {
        lpGameStateOutput->LockForRead();
        const BrnGameState::GameStateModuleIO::OutputBuffer* const lpRead = lpGameStateOutput;
        lpGameDataInput->AppendRequestInterface<3072>(lpRead->GetResourceRequestInterface());
        lpGameStateOutput->UnlockForRead();
        gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpGameStateOutput);
        return false;
    }
    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpGameStateOutput);
    return true;
}

// @ 0x823E74C0 -- LoadDirectorModule, the E_LOADINGSTAGE_DIRECTORMODULE leg of
// InitialLoadingScreen's stage machine, in the same shape as LoadSoundModule/LoadWorldModule.
// The X360 body, statement for statement:
//   * CreateIOBuffer<DirectorIO::OutputBuffer>(gm->mpUpdateOutputBufferStack, &lpDirectorOut,
//     "Director")
//   * prepared = gm->mDirectorModule.Prepare(lpDirectorOut,
//                    lpGameDataOutputBuffer->GetAllocatorList())              (vtable +68)
//   * still preparing: LockForRead(lpDirectorOut);
//        VariableEventQueue<32768,16>::Append<512,16>( <the GameData input's AttribSys queue>,
//                                                      <the director output's @0x510 queue> );
//        InputBuffer::AppendRequestInterface<512>(lpGameDataInputBuffer,
//                                                 lpDirectorOut->Get());
//        UnlockForRead(lpDirectorOut);
//   * destroy the buffer and return `prepared`.
//
// ⭐ THIS IS THE PER-FRAME GAMEDATA IO BRACKET the lane load was blocked on. The requests
// WorldMap::LoadData stages onto the director output's RequestInterface<512> during
// DirectorModule::Prepare's stage 3 leave through the AppendRequestInterface<512> below and
// are serviced by the resource pump (BrnGameModule's per-frame GameDataModule::Update tick,
// the console's ResourceUpdateThread @0x823BC9B8). Without it the state machine waited for a
// reply that could never arrive and the loading flow wedged at stage 3.
//
// DirectorModule::Prepare @0x822712D8 is a 6-stage machine (register the debug component ->
// base ModuleSingleBuffered::Prepare -> DirectorResourceManager::Prepare -> WorldMap::LoadData
// -> MainDirector::Prepare -> done); it write-locks the output buffer for the whole call and
// returns true only at the last stage, so the caller pumps it until it does.
//
// ⭐ BOTH APPENDS ARE NOW REAL (2026-08-01, Prepare wave). The X360's first append moves the
// director output's @0x510 VariableEventQueue<512,16> into the GameData input's AttribSys
// request queue (+0x8014 -- the same destination LoadWorldModule's own AttribSys append uses).
// That member is re-homed to its real AttribSysRequestInterface<512> type, so the append is
// written out below; DirectorResourceManager::Prepare's RegisterVault is what rides it.
bool LoadingScriptedState::LoadDirectorModule(
    BrnResource::GameDataIO::InputBuffer* lpGDMInput,
    const BrnResource::GameDataIO::OutputBuffer* lpGDMOutput)
{
    // DWARF locals lbResult / lpDirectorOutputBuffer (BrnLoadingScriptedState.cpp:696/697). ARTIST 0x823E74F0..0x823E7544
    // reloads gpBurnoutGame before every use (no module or stack locals) and has no null test on either GameData buffer.
    bool lbResult;
    BrnDirector::DirectorIO::OutputBuffer* lpDirectorOutputBuffer;
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpDirectorOutputBuffer, "Director");
    // (CreateIOBuffer<T> runs DirectorIO::OutputBuffer::Construct itself -- X360 instantiation
    //  @0x823ACBF8. That Construct also brings up the embedded RequestInterface<512> queue,
    //  which WorldMap::LoadData stages onto.)

    // The console reads the allocator list out of the GameData OUTPUT buffer (read-locked by
    // the caller) and passes it as DirectorModule::Prepare's second argument (not an s32
    // replay token), which MainDirector::Prepare forwards straight to ICEWrapper::Prepare
    // (BrnDirectorICEWrapperPrepare.cpp).
    lbResult = gpBurnoutGame->GetDirectorModule().Prepare(lpDirectorOutputBuffer, lpGDMOutput->GetAllocatorList());

    if (!lbResult)
    {
        // Still preparing: forward the module's staged resource requests into the GameData
        // input. The X360 brackets this with the source READ lock only -- the destination
        // write lock is held by the caller (InitialLoadingScreen::Update opens the frame with
        // LockForWrite on the GameData input) for the whole stage switch.
        lpDirectorOutputBuffer->LockForRead();
        // X360's FIRST append: the director output's @0x510 AttribSys vault queue into the
        // GameData input's own AttribSys queue (+0x8014) -- the destination
        // LoadWorldModule/DriveWorldUpdateFrame's AttribSys append already uses. Landed
        // 2026-08-01 with the +0x510 re-home; DirectorResourceManager::Prepare's RegisterVault
        // rides exactly this hop, and without it that request could never reach the module.
        lpGDMInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            static_cast<const BrnDirector::DirectorIO::OutputBuffer*>(lpDirectorOutputBuffer)->GetVaultRequestInterface()->mRequestQueue);
        lpGDMInput->AppendRequestInterface<512>(lpDirectorOutputBuffer->Get());
        lpDirectorOutputBuffer->UnlockForRead();
    }

    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpDirectorOutputBuffer);
    return lbResult;
}

// ARTIST823F22D8: the partial loading update owns sixteen temporary IO buffers.
// The persistent GameData pair is allocated by BrnGameModule::Prepare on the
// resource stacks (gm+996F10/14). Loading and GamePrepare share that pair.
namespace BrnGameMainFlowController
{
    BrnResource::GameDataIO::InputBuffer* GetScriptedLoadGameDataInput()
    {
        return gpBurnoutGame->GetGameDataModuleInputBuffer();
    }

    BrnResource::GameDataIO::OutputBuffer* GetScriptedLoadGameDataOutput()
    {
        return gpBurnoutGame->GetGameDataModuleOutputBuffer();
    }
}

void LoadingScriptedState::Update()
{
    BrnGame::BrnGameModule* const lpGameModule = gpBurnoutGame;
    BrnResource::GameDataIO::InputBuffer* const lpGameDataInput =
        lpGameModule->GetGameDataModuleInputBuffer();
    BrnResource::GameDataIO::OutputBuffer* const lpGameDataOutput =
        lpGameModule->GetGameDataModuleOutputBuffer();
    // Capture the route before the stage ladder. Reaching8 during a partial call
    // does not run normal DoUpdate or tick its timers again in the same sub-step.
    if (gBrnScriptedLoadStage != 8)
    // ARTIST823F22D8: all sixteen temporary IO objects belong to this partial update.
    {
        CgsModule::IOBufferStack* const lpInputStack = lpGameModule->GetUpdateInputBufferStack();
        CgsModule::IOBufferStack* const lpOutputStack = lpGameModule->GetUpdateOutputBufferStack();
        CgsInput::InputIO::OutputBuffer* lInputOutput = 0;
        BrnGameState::GameStateModuleIO::OutputBuffer* lControllerGameStateOutput = 0;
        BrnSound::Module::Io::RootInputBuffer* lSoundInput = 0;
        BrnSound::Module::Io::RootOutputBuffer* lSoundOutput = 0;
        BrnSound::Module::Io::RootPreUpdateOutputBuffer* lSoundPreOutput = 0;
        BrnWorldIO::UpdateInputBuffer* lWorldInput = 0;
        BrnWorldIO::UpdateOutputBuffer* lpWorldOutput = 0;
        CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput = 0;
        CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput = 0;
        CgsGui::ViewIO::InputBuffer* lpViewInput = 0;
        CgsGui::ModelIO::OutputBuffer* lpModelOutput = 0;
        BrnGameState::GameStateModuleIO::PreWorldInputBuffer* lGameStatePreInput = 0;
        BrnGameState::GameStateModuleIO::PostWorldInputBuffer* lGameStatePostInput = 0;
        BrnGameState::GameStateModuleIO::OutputBuffer* lGameStateOutput = 0;
        BrnNetwork::BrnNetworkModuleIO::PreSimulationInputBuffer* lNetworkInput = 0;
        BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lNetworkOutput = 0;

        lpOutputStack->CreateIOBuffer(&lInputOutput, "Input");
        lpOutputStack->CreateIOBuffer(&lControllerGameStateOutput, "GameState");
        lpInputStack->CreateIOBuffer(&lSoundInput, "Sound");
        lpOutputStack->CreateIOBuffer(&lSoundOutput, "Sound");
        lpOutputStack->CreateIOBuffer(&lSoundPreOutput, "SoundRootPreUpdateOutput");
        lpInputStack->CreateIOBuffer(&lWorldInput, "World");
        lpOutputStack->CreateIOBuffer(&lpWorldOutput, "World");
        lpInputStack->CreateIOBuffer(&lpGuiInput, "GUI");
        lpOutputStack->CreateIOBuffer(&lpGuiOutput, "GUI");
        lpInputStack->CreateIOBuffer(&lpViewInput, "GUIView");
        lpOutputStack->CreateIOBuffer(&lpModelOutput, "GUIModel");
        lpInputStack->CreateIOBuffer(&lGameStatePreInput, "GameStatePreWorld");
        lpInputStack->CreateIOBuffer(&lGameStatePostInput, "GameStatePostWorld");
        lpOutputStack->CreateIOBuffer(&lGameStateOutput, "GameState");
        lpOutputStack->CreateIOBuffer(&lNetworkInput, "NetworkPreSim");
        lpOutputStack->CreateIOBuffer(&lNetworkOutput, "Network");

        lpGameDataInput->LockForWrite();
        lpGameDataOutput->LockForRead();

        // byte_82FAE28E -- the scripted-load PARK flag. Raised by every pre-title OnEnter
        // (loading screen, marketing logos, title) and cleared by the title pre-accept's
        // ResumeLoadingWorld, so the whole world load streams BEHIND the title exactly as
        // it does on the console. The park skips only this stage ladder; the per-frame
        // world leg below still runs.
        if (!gBrnScriptedLoadPaused)
        {
            switch (gBrnScriptedLoadStage)
            {
            case 0:
            case 1:
                gBrnScriptedLoadStage = 1;
                if (!LoadSoundModuleAgain(lpGameDataInput, lpGameDataOutput))
                    break;
                // fall through
            case 2:
                gBrnScriptedLoadStage = 2;
                // ⭐ REAL since 2026-09-02 (tyre-mark wave). X360:
                // `if (!LoadEffectsModule(this, gameDataIn, gameDataOut)) break;`
                // Was `[deferred: effects module placeholder]` -- and it was, literally: the
                // module was a 1-byte ODR stub in BrnGameModule.hpp until this change.
                LogScriptedStageOnce(2, "LoadEffectsModule -- real");
                if (!LoadEffectsModule(lpGameDataInput, lpGameDataOutput))
                    break;
                // fall through
            case 3:
                gBrnScriptedLoadStage = 3;
                // ⭐ REAL since 2026-08-11 (was `[deferred]`, which is why PROGRESSION.DAT never
                // loaded and OnPlayerCarChange fired "lpProgressionData != NULL"). X360:
                // `if (!LoadGameState2(this, gameDataIn)) break;`
                LogScriptedStageOnce(3, "LoadGameState2 -- real");
                if (!LoadGameState2(lpGameDataInput, lpGameDataOutput))
                    break;
                // fall through
            case 4:
                gBrnScriptedLoadStage = 4;
                // ARTIST823F25E0..261C: the existing GameData write lock spans
                // this real GUI second-prepare call and its retry branch.
                if (!lpGameModule->GetGuiModule().Prepare2(lpGameDataInput))
                    break;
                // fall through
            case 5:
                gBrnScriptedLoadStage = 5;
                LogScriptedStageOnce(5, "LoadWorldModule -- real");
                if (!LoadWorldModule(lpGameDataInput, lpGameDataOutput))
                    break;
                // fall through
            case 6:
                gBrnScriptedLoadStage = 6;
                // ⭐ THE CUE POSTS, 2026-08-17 (boot audit F-P6-7). X360 @0x823F2650-70:
                //     LockForWrite(rootIn);
                //     VariableEventQueue<13312,16>::AddEvent(rootIn->GetGameActionQueue(),
                //                                            &rec, /*id*/ 0x129, /*size*/ 1);
                //     UnlockForWrite(rootIn);   then stage := 8
                // The console posts into the FRAME's RootInputBuffer (r15, carved in the
                // spine's 16-buffer batch) -- since phase C4 threads that trio through this
                // function, the cue now uses it directly; the interim per-cue carve is
                // retired. The queue is the GameActionQueue: the AddEvent symbol names its
                // template arguments outright, and the member's attested span 0x3410 is
                // 13312+16, which is exactly VariableEventQueue<13312,16>.
                //
                // The 1-byte payload's stack slot is never written before the call in the
                // console body either -- the consumer keys on the id, not the content -- so a
                // zero byte is the faithful record, not a stand-in value. The cue now ALSO
                // reaches the engine the same frame: RootSoundModule::Update below consumes
                // this very buffer, exactly as the console spine does.
                LogScriptedStageOnce(6, "sound world-loaded cue (event 297) -> DONE");
                if (lSoundInput != 0)
                {
                    lSoundInput->LockForWrite();
                    u8 lu8CueRecord = 0;
                    lSoundInput->GetGameActionQueue().AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lu8CueRecord), 0x129, 1);
                    lSoundInput->UnlockForWrite();
                }
                gBrnScriptedLoadStage = 8;
                break;
            case 7:
                gBrnScriptedLoadStage = 7;
                // X360: LoadWorldCollision @0x823E73E0 -- WorldModule::PrepareWorldCollision,
                // then EffectsModule::PostWorldPreparePrepare on completion (that last hop
                // is still deferred; see LoadWorldCollision's own note).
                LogScriptedStageOnce(7, "LoadWorldCollision -- real");
                if (!LoadWorldCollision(lpGameDataInput, lpGameDataOutput))
                    break;
                gBrnScriptedLoadStage = 8;
                break;
            case 8:
                break;
            default:
                CGS_FAIL("Unhandled meLoadingStage");   // X360 BrnLoadingScriptedState.cpp:237
                break;
            }
        }

        const BrnUpdateSet lUpdateSet = lpGameModule->ConstructUpdateSetFromFsm();
        const u32 luStartPressedPort = lpGameModule->DoUpdate_InputPreWorld(
            lpInputStack, lpOutputStack, lInputOutput);
        lpGameModule->DoPreUpdate_Sound(lpOutputStack, lSoundPreOutput, lpGuiInput);
        lpGameModule->GetNetworkModule().ProcessBeforeSimulation(
            lpInputStack, lpOutputStack, lNetworkInput, lNetworkOutput, lUpdateSet);
        {
            const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* const lpNetworkRead = lNetworkOutput;
            CgsModule::LockBuffersForIO(lpGuiInput, lpNetworkRead);
            lpGameModule->BridgeNetworkToGui(lpGuiInput, lpNetworkRead);
            CgsModule::UnlockBuffersForIO(lpGuiInput, lpNetworkRead);
        }
        {
            const CgsGui::CgsGuiModuleIO::OutputBuffer* const lpGuiRead = lpGuiOutput;
            BrnGameState::GameStateModuleIO::PostWorldInputBuffer* const lpGameStatePost = lGameStatePostInput;
            CgsModule::LockBuffersForIO(lpGameStatePost, lpGuiRead);
            lpGameModule->BridgeGuiToGameState(lpGameStatePost, lpGuiRead);
            CgsModule::UnlockBuffersForIO(lpGameStatePost, lpGuiRead);
        }

        // Native input is fresh and unstaged: zero timers/controller/network, not a
        // retained main-cascade snapshot. The separate PostInput is never consumed
        // through PostWorldUpdate on this branch and its requests die with this call.
        lpGameModule->GetGameStateModule().PreWorldUpdate(
            lpInputStack, lpOutputStack, lGameStatePreInput, lGameStateOutput, lUpdateSet);
        {
            const BrnGameState::GameStateModuleIO::OutputBuffer* const lpGameStateRead = lGameStateOutput;
            CgsModule::LockBuffersForIO(lpGuiInput, lpGameStateRead);
            lpGameModule->BridgeGameStateToGui(lpGuiInput, lpGameStateRead);
            CgsModule::UnlockBuffersForIO(lpGuiInput, lpGameStateRead);
        }

        if (gBrnScriptedLoadStage > 5)
        {
            const BrnSound::Module::Io::RootPreUpdateOutputBuffer* const lpSoundRead = lSoundPreOutput;
            BrnWorldIO::UpdateInputBuffer* const lpWorldWrite = lWorldInput;
            CgsModule::LockBuffersForIO(lpWorldWrite, lpSoundRead);
            lpGameModule->BridgeSoundToWorld(lWorldInput, lSoundPreOutput);
            CgsModule::UnlockBuffersForIO(lpWorldWrite, lpSoundRead);
            if ((lUpdateSet & 0x20) == 0 && (lUpdateSet & 0x40) == 0)
            {
                CgsMemory::LinearMalloc* const lpFrameAllocator =
                    lpGameModule->GetReusableLoadingScreenAllocator();
                lpFrameAllocator->FreeAll();
                lpGameModule->GetWorldModule().Update(lUpdateSet,
                    lpInputStack, lpOutputStack, lWorldInput, lpWorldOutput, lpFrameAllocator);
            }
        }

        if ((lUpdateSet & 0x20) != 0)
        {
            lpGameDataInput->UnlockForWrite();
            lpGameModule->DoUpdate_GuiPreWorld(lpInputStack, lpOutputStack,
                lpGuiOutput, lpModelOutput, lpGameDataInput);
            lpGameDataInput->LockForWrite();
        }

        // This is deliberately the untouched first GameState output, not the
        // PreWorld producer output that the GUI wrapper has just read.
        lpGameModule->DoUpdate_InputPostWorld(lpInputStack, lpOutputStack,
            lControllerGameStateOutput, lpWorldOutput, luStartPressedPort);
        lpGameModule->GetGameTimer().Update();
        const CgsSystem::Timer& lrGameTimer = lpGameModule->GetGameTimer();
        CgsGui::GuiEventTimeInfo lTimeInfo;
        lTimeInfo.Set(lrGameTimer.GetTimeStep(),
            lrGameTimer.GetTime());
        lpGuiInput->LockForWrite();
        BrnGame::PushGuiEvent(lTimeInfo, lpGuiInput);
        lpGuiInput->UnlockForWrite();

        lpGuiOutput->Clear();
        lpModelOutput->Clear();
        lpGuiInput->LockForWrite();
        if (luStartPressedPort != CgsInput::KU_NUMBER_OF_PADS)
            lpGuiInput->GetGuiEvents()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&luStartPressedPort), 143, sizeof(luStartPressedPort));
        lpGameModule->BridgeGameToGui(lpGuiInput);
        lInputOutput->LockForRead();
        lpGameModule->BridgeControllerToGui(lpGuiInput, lInputOutput);
        lInputOutput->UnlockForRead();
        lpGuiInput->UnlockForWrite();

        lpGameModule->GetGuiModule().Update(lUpdateSet, lpInputStack, lpOutputStack,
            lpGuiInput, lpGuiOutput, lpModelOutput, lpViewInput,
            lpGameDataInput, lpGameDataOutput, false);

        lpGuiOutput->LockForRead();
        lSoundInput->LockForWrite();
        lpGameModule->BridgeGuiToSound(lSoundInput, lpGuiOutput);
        lSoundInput->UnlockForWrite();
        lpGuiOutput->UnlockForRead();
        if (gBrnScriptedLoadStage > 5)
        {
            lpWorldOutput->LockForRead();
            lSoundInput->LockForWrite();
            lpGameModule->BridgeWorldToSound(lSoundInput, lpWorldOutput, lUpdateSet);
            lSoundInput->UnlockForWrite();
            lpWorldOutput->UnlockForRead();
        }
        const CgsSystem::Timer& lrSimTimer = lpGameModule->GetSimTimer();
        lpGameModule->GetSoundModule().Update(
            lrGameTimer.GetTimeStep(),
            lrSimTimer.GetTimeStep(),
            lpInputStack, lpOutputStack, lSoundInput, lSoundOutput, lUpdateSet);

        lpModelOutput->LockForRead();
        lpGuiOutput->LockForRead();
        lpWorldOutput->LockForRead();
        lSoundOutput->LockForRead();
        lpGameModule->BridgeGuiToResource(lpGameDataInput, lpModelOutput, lpGuiOutput);
        if (gBrnScriptedLoadStage > 5)
            lpGameModule->BridgeWorldToResource(lpGameDataInput, lpWorldOutput);
        lpGameModule->BridgeGuiToGame(lpGuiOutput);
        const BrnSound::Module::Io::RootOutputBuffer* const lpSoundRead = lSoundOutput;
        lpGameDataInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            lpSoundRead->GetAttribSysRequestInterface()->mRequestQueue);
        lpGameDataInput->GetRequestInterface()->mRequestQueue.Append(
            lpSoundRead->GetResourceRequestInterface()->mRequestQueue);
        lSoundOutput->UnlockForRead();
        lpWorldOutput->UnlockForRead();
        lpGuiOutput->UnlockForRead();
        lpModelOutput->UnlockForRead();

        lInputOutput->LockForRead();
        lpGameModule->BridgeInputToGame(lInputOutput);
        lInputOutput->UnlockForRead();
        if (gBrnScriptedLoadStage != 8)
            RenderGUI(lpGuiInput, lpGuiOutput, lpModelOutput, lpViewInput, false);
        lpGameDataInput->UnlockForWrite();
        lpGameDataOutput->UnlockForRead();
        lpOutputStack->DestroyIOBuffer(&lNetworkOutput);
        lpOutputStack->DestroyIOBuffer(&lNetworkInput);
        lpOutputStack->DestroyIOBuffer(&lGameStateOutput);
        lpInputStack->DestroyIOBuffer(&lGameStatePostInput);
        lpInputStack->DestroyIOBuffer(&lGameStatePreInput);
        lpOutputStack->DestroyIOBuffer(&lpModelOutput);
        lpInputStack->DestroyIOBuffer(&lpViewInput);
        lpOutputStack->DestroyIOBuffer(&lpGuiOutput);
        lpInputStack->DestroyIOBuffer(&lpGuiInput);
        lpOutputStack->DestroyIOBuffer(&lpWorldOutput);
        lpInputStack->DestroyIOBuffer(&lWorldInput);
        lpOutputStack->DestroyIOBuffer(&lSoundPreOutput);
        lpOutputStack->DestroyIOBuffer(&lSoundOutput);
        lpInputStack->DestroyIOBuffer(&lSoundInput);
        lpOutputStack->DestroyIOBuffer(&lControllerGameStateOutput);
        lpOutputStack->DestroyIOBuffer(&lInputOutput);

    }

    else
    {
        // ARTIST enters the complete native update directly once stage8 is reached.
        lpGameModule->DoUpdate();
    }
}

// ARTIST823E7700; DecFIGS3119A8 confirms this bool/two-buffer signature.
// The caller holds the persistent GameData write/read locks throughout this attempt.
bool LoadingScriptedState::LoadSoundModuleAgain(
        BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
        const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput)
{
    BrnSound::Module::Io::RootInputBuffer* lpSoundInput = 0;
    BrnSound::Module::Io::RootOutputBuffer* lpSoundOutput = 0;
    gpBurnoutGame->GetUpdateInputBufferStack()->CreateIOBuffer(&lpSoundInput, "Sound");
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpSoundOutput, "Sound");

    const bool lbResult = gpBurnoutGame->GetSoundModule().PrepareOnEnteringGameplay(
        lpGameDataOutput->GetAllocatorList(), gpBurnoutGame->GetUpdateInputBufferStack(),
        gpBurnoutGame->GetUpdateOutputBufferStack(), lpSoundInput, lpSoundOutput);
    if (!lbResult)
    {
        lpSoundOutput->LockForRead();
        const BrnSound::Module::Io::RootOutputBuffer* const lpRead = lpSoundOutput;
        lpGameDataInput->GetAttribSysRequestInterface()->mRequestQueue.Append(
            lpRead->GetAttribSysRequestInterface()->mRequestQueue);
        lpGameDataInput->AppendRequestInterface<4096>(lpRead->GetResourceRequestInterface());
        lpSoundOutput->UnlockForRead();
    }
    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpSoundOutput);
    gpBurnoutGame->GetUpdateInputBufferStack()->DestroyIOBuffer(&lpSoundInput);
    return lbResult;
}

// @ 0x823E75A8 - one frame of the sound-module load. The X360 body:
//   * CreateIOBuffer<Io::RootInputBuffer>(gm->mpUpdateInputBufferStack,  &lpRootIn,  "Sound")
//     CreateIOBuffer<Io::RootOutputBuffer>(gm->mpUpdateOutputBufferStack, &lpRootOut, "Sound")
//   * prepared = gm->mSoundModule.Prepare(lpGameDataOutputBuffer->GetAllocatorList(),
//                    gm->mpUpdateInputBufferStack, gm->mpUpdateOutputBufferStack,
//                    lpRootIn, lpRootOut)                                   (vtable +64)
//   * still preparing: LockForRead(lpRootOut); append the RootOutputBuffer's AttribSys queue
//     (VariableEventQueue<32768,16>::Append<2048,16>) + its resource-request interface
//     (AppendRequestInterface<4096>) into lpGameDataInputBuffer; UnlockForRead.
//   * destroy the two buffers (output first) and return `prepared`.
bool LoadingScriptedState::LoadSoundModule(BrnResource::GameDataIO::InputBuffer* lpGameDataInputBuffer,
                                           const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutputBuffer)
{
    BrnGame::BrnGameModule* lpGameModule = gpBurnoutGame;
    CgsModule::IOBufferStack* lpUpdateInputStack  = lpGameModule->GetUpdateInputBufferStack();
    CgsModule::IOBufferStack* lpUpdateOutputStack = lpGameModule->GetUpdateOutputBufferStack();

    BrnSound::Module::Io::RootInputBuffer*  lpRootInputBuffer  = 0;
    BrnSound::Module::Io::RootOutputBuffer* lpRootOutputBuffer = 0;
    lpUpdateInputStack->CreateIOBuffer<BrnSound::Module::Io::RootInputBuffer>(&lpRootInputBuffer, "Sound");
    lpUpdateOutputStack->CreateIOBuffer<BrnSound::Module::Io::RootOutputBuffer>(&lpRootOutputBuffer, "Sound");

    // (The per-frame GameData IO bracket this used to say was "not reconstructed yet, so the
    // buffers arrive null here" IS reconstructed -- InitialLoadingScreen::Update opens every
    // frame with the pair and threads it through each LoadXxxModule. Stale note corrected
    // 2026-08-17. Prepare's carve stages remain allocator-gated for their own reason, the
    // absent per-bank CreateAllocators, not for want of a buffer.)
    // GetAllocatorList() const now returns const AllocatorList* (the +4 member is a pointer, not an
    // embedded list -- see the OutputBuffer layout fix in BrnGameDataModuleIO.h), so no address-of here.
    const BrnResource::GameDataIO::AllocatorList* lpAllocatorList =
        lpGameDataOutputBuffer ? lpGameDataOutputBuffer->GetAllocatorList() : 0;

    bool lbPrepared = gpBurnoutGame->GetSoundModule().Prepare(
        lpAllocatorList, lpUpdateInputStack, lpUpdateOutputStack,
        lpRootInputBuffer, lpRootOutputBuffer);

    if (!lbPrepared && lpGameDataInputBuffer && lpRootOutputBuffer)
    {
        // ⭐ THE FORWARDING ARM IS LIVE, 2026-08-17 (boot audit F-P6-17 / F-P5-10). X360
        // @0x823E7684/98, same source-read-lock bracket LoadDirectorModule above uses -- the
        // destination's write lock is held by the caller for the whole stage switch.
        //
        // This took two passes. It was gated on "the RootOutputBuffer request interfaces +
        // getters"; the getters were already here, so the first attempt wired against them
        // and failed to compile -- what was actually missing was one level down, the
        // RequestInterface<4096> / AttribSysRequestInterface<2048> template DEFINITIONS.
        // Those are now defined (BrnRootSoundModuleIo.h), so this can finally run. Until it
        // did, every resource request the sound module staged during its initial load was
        // dropped: nothing moved it into the GameData input where the pump could see it.
        lpRootOutputBuffer->LockForRead();
        {
            const BrnSound::Module::Io::RootOutputBuffer* lpRootOutputRead = lpRootOutputBuffer;
            lpGameDataInputBuffer->GetAttribSysRequestInterface()->mRequestQueue.Append(
                lpRootOutputRead->GetAttribSysRequestInterface()->mRequestQueue);
            lpGameDataInputBuffer->GetRequestInterface()->mRequestQueue.Append(
                lpRootOutputRead->GetResourceRequestInterface()->mRequestQueue);
        }
        lpRootOutputBuffer->UnlockForRead();
    }

    lpUpdateOutputStack->DestroyIOBuffer<BrnSound::Module::Io::RootOutputBuffer>(&lpRootOutputBuffer);
    lpUpdateInputStack->DestroyIOBuffer<BrnSound::Module::Io::RootInputBuffer>(&lpRootInputBuffer);
    return lbPrepared;
}

// --- MainGameFlowStateInitialLoadingScreen (the boot loading screen) --------------------
// MainGameFlowStateInitialLoadingScreen::MainGameFlowStateInitialLoadingScreen is implicit: DWARF BrnGameMainFlowStates.h:211 lists no declaration line.

// ARTIST 0x823AA950 parks the scripted load and resets the initial loading state.
void MainGameFlowStateInitialLoadingScreen::OnEnter()
{
    // The pre-title park triplet (@0x823AA96C / assert :0xC3 / @0x823AA9B4).
    gBrnScriptedLoadPaused = false;
    CGS_ASSERT_AT(gBrnScriptedLoadStage == E_LOADINGSTATESTAGE_START,
                  "meLoadingStateStage == E_LOADINGSTATESTAGE_START",
                  KAC_ARTIST_ASSERT_FILE, 195 /* ARTIST 0x823AA988 */);
    gBrnScriptedLoadPaused = true;

    gpBurnoutGame->RequestGuiFsmStage(0);
    mpInputModuleAllocator = 0;
    meLoadingScreenStage = E_LOADINGSTAGE_START;
    mbGuiPreloadDone = false;
    gpBurnoutGame->GetMainFlowStateMachine().SetSaveLoadState(true);
}

// @ 0x823AA9E8 - clear the loading-screen signal on exit (unless the GUI BF_LOADING state owns it,
// in which case BootLoading::OnLeave -> StopLoadingScreen drops it).
void MainGameFlowStateInitialLoadingScreen::OnLeave()
{
    // @0x823AA9FC -- mbSaveLoadState = 0. The console body is this ONE store and nothing
    // else; it never posts a loading-screen show or hide from OnEnter or OnLeave.
    //
    // ⭐ THE PC-ONLY HIDE IS GONE, 2026-08-17 (boot audit F-P4-9). This used to follow the
    // store with a `if (!gBrnGuiDrivesLoadingScreen) HideLoadingScreen()`, from the era when
    // nothing else could dismiss the screen. Something else does now: the GUI owns the
    // loading-screen visual through the real 19/20 command protocol, and since the GUI hoist
    // (79950026) it is always prepared by the time this state is left -- so the branch was
    // dead as well as unfaithful. The screen lifecycle belongs to the dispatch-input
    // publishes (GamePrepare's tail shows it, BridgeGuiToGame's 19/20 hide it), not to the
    // flow state's transitions.
        gpBurnoutGame->GetMainFlowStateMachine().SetSaveLoadState(false);
}

// ARTIST823EF310: preparation and its same-call GUI retry/resource forward.
bool LoadingScriptedState::LoadGUIModule(
    BrnResource::GameDataIO::InputBuffer* lpGameDataInput,
    CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput,
    CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput,
    CgsGui::ModelIO::OutputBuffer* lpModelOutput,
    CgsGui::ViewIO::InputBuffer* lpViewInput,
    const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutput)
{
    if (!gpBurnoutGame->GetGuiModule().Prepare(lpGuiOutput, lpGameDataInput, lpGameDataOutput))
    {
        gpBurnoutGame->GetGuiModule().Update(static_cast<BrnUpdateSet>(0x40), gpBurnoutGame->GetUpdateInputBufferStack(),
            gpBurnoutGame->GetUpdateOutputBufferStack(), lpGuiInput, lpGuiOutput,
            lpModelOutput, lpViewInput, lpGameDataInput, lpGameDataOutput, false);
        lpModelOutput->LockForRead();
        lpGuiOutput->LockForRead();
        gpBurnoutGame->BridgeGuiToResource(lpGameDataInput, lpModelOutput, lpGuiOutput);
        lpGuiOutput->UnlockForRead();
        lpModelOutput->UnlockForRead();
        return false;
    }
    if (!lpGuiInput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInputBuffer",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 238));
        CgsDev::Assert::EndAssert();
    }
    lpGuiInput->LockForWrite();
    BrnGui::GuiEventRunFsm lEvent;
    // ARTIST leaves meFsmToRun untouched in these explicit-ID records.
    lEvent.mInitialStateId = 0;
    lEvent.mFsmId = CgsIDCompress("BrnBFPreFsm");
    lEvent.meFlowToUse = BrnGui::E_GUIFLOW_HUD;
    lpGuiInput->GetGuiEvents()->AddGuiEvent(lEvent);
    lEvent.mFsmId = CgsIDCompress("BrnOverlay");
    lEvent.meFlowToUse = BrnGui::E_GUIFLOW_OVERLAY;
    lpGuiInput->GetGuiEvents()->AddGuiEvent(lEvent);
    if (!lpGuiInput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInputBuffer",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 248));
        CgsDev::Assert::EndAssert();
    }
    lpGuiInput->UnlockForWrite();
    return true;
}

// ARTIST823EF688: the four GUI IO objects belong to this loading update.
void MainGameFlowStateInitialLoadingScreen::Update()
{
    // DWARF locals (BrnGameMainFlowInitialLoadingScreenState.cpp): lpGDMInput / lpGDMOutput, the four GUI buffers under their
    // DWARF names, lpRendererInputBuffer / lpRendererOutputBuffer, lTimeInfo, lUpdateSet. No module, stack or timer locals:
    // ARTIST reloads gpBurnoutGame at each use.
    BrnResource::GameDataIO::InputBuffer* const lpGDMInput =
        gpBurnoutGame->GetGameDataModuleInputBuffer();
    BrnResource::GameDataIO::OutputBuffer* const lpGDMOutput =
        gpBurnoutGame->GetGameDataModuleOutputBuffer();
    CgsGui::CgsGuiModuleIO::InputBuffer* lpGuiInput = 0;
    CgsGui::CgsGuiModuleIO::OutputBuffer* lpGuiOutput = 0;
    CgsGui::ViewIO::InputBuffer* lpGuiViewInput = 0;
    CgsGui::ModelIO::OutputBuffer* lpGuiModelOutput = 0;
    gpBurnoutGame->GetUpdateInputBufferStack()->CreateIOBuffer(&lpGuiInput, "GUI");
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpGuiOutput, "GUI");
    gpBurnoutGame->GetUpdateInputBufferStack()->CreateIOBuffer(&lpGuiViewInput, "GUIView");
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer(&lpGuiModelOutput, "GUIModel");
    lpGDMInput->LockForWrite();
    lpGDMOutput->LockForRead();
    if (meLoadingScreenStage > E_LOADINGSTAGE_CONTROLLERMODULE)
        gpBurnoutGame->GetDebugManager().Update(1.0f / 60.0f);
    switch (meLoadingScreenStage)
    {
    case E_LOADINGSTAGE_START:
    case E_LOADINGSTAGE_CONTROLLERMODULE:
        meLoadingScreenStage = E_LOADINGSTAGE_CONTROLLERMODULE;
        if (!LoadControllerModule(lpGDMInput, lpGDMOutput, &mpInputModuleAllocator))
            break;
    case E_LOADINGSTAGE_GUIMODULE:
        meLoadingScreenStage = E_LOADINGSTAGE_GUIMODULE;
        if (!LoadGUIModule(lpGDMInput, lpGuiInput, lpGuiOutput,
                lpGuiModelOutput, lpGuiViewInput, lpGDMOutput))
            break;
    case E_LOADINGSTAGE_DIRECTORMODULE:
        meLoadingScreenStage = E_LOADINGSTAGE_DIRECTORMODULE;
        if (!LoadDirectorModule(lpGDMInput, lpGDMOutput))
            break;
    case E_LOADINGSTAGE_SOUND_MODULE:
        meLoadingScreenStage = E_LOADINGSTAGE_SOUND_MODULE;
        if (!LoadSoundModule(lpGDMInput, lpGDMOutput))
            break;
    case E_LOADINGSTAGE_NETWORK:
        meLoadingScreenStage = E_LOADINGSTAGE_NETWORK;
        if (!LoadNetworkModule(lpGDMInput, lpGDMOutput))
            break;
    case E_LOADINGSTAGE_JUICE:
        meLoadingScreenStage = E_LOADINGSTAGE_JUICE;
    case E_LOADINGSTAGE_MASSIVE:
        meLoadingScreenStage = E_LOADINGSTAGE_MASSIVE;
        gpBurnoutGame->GetSoftRebootData()->mbEngineModulesLoaded = true;
    case E_LOADINGSTAGE_REPLAYS:
        meLoadingScreenStage = E_LOADINGSTAGE_REPLAYS;
        if (!gpBurnoutGame->GetReplayModule().Prepare(lpGDMOutput->GetAllocatorList()))
            break;
    case E_LOADINGSTAGE_DONE:
        meLoadingScreenStage = E_LOADINGSTAGE_DONE;
        FinishLoading();
        break;
    default:
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("0",
            CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameFlowController/TopLevel/BrnGameMainFlowInitialLoadingScreenState.cpp", 268));
        CgsDev::Assert::EndAssert();
        break;
    }
    if (meLoadingScreenStage <= E_LOADINGSTAGE_GUIMODULE)
    {
        CgsModule::IOHelper<RendererIO::InputBuffer> lpRendererInputBuffer(gpBurnoutGame->GetUpdateInputBufferStack(), "Render");
        CgsModule::IOHelper<RendererIO::OutputBuffer> lpRendererOutputBuffer(gpBurnoutGame->GetUpdateOutputBufferStack(), "Render");
        gpBurnoutGame->GetRenderModule().Update(gpBurnoutGame->GetUpdateInputBufferStack(), gpBurnoutGame->GetUpdateOutputBufferStack(),
            lpRendererInputBuffer, lpRendererOutputBuffer);
        GetDispatchWriteBuffer()->ShowLoadingScreen();
    }
    else
    {
        gpBurnoutGame->GetGameTimer().Update();
        CgsGui::GuiEventTimeInfo lTimeInfo;
        lTimeInfo.Set(gpBurnoutGame->GetGameTimer().GetTimeStep(),
            gpBurnoutGame->GetGameTimer().GetTime());
        lpGuiInput->LockForWrite();
        BrnGame::PushGuiEvent(lTimeInfo, lpGuiInput);
        lpGuiInput->UnlockForWrite();
        lpGuiInput->LockForWrite();
        gpBurnoutGame->BridgeGameToGui(lpGuiInput);
        lpGuiInput->UnlockForWrite();
        const BrnUpdateSet lUpdateSet = static_cast<BrnUpdateSet>(0x40);
        gpBurnoutGame->GetGuiModule().Update(lUpdateSet,
            gpBurnoutGame->GetUpdateInputBufferStack(), gpBurnoutGame->GetUpdateOutputBufferStack(), lpGuiInput, lpGuiOutput,
            lpGuiModelOutput, lpGuiViewInput, lpGDMInput, lpGDMOutput, false);
        lpGuiModelOutput->LockForRead();
        lpGuiOutput->LockForRead();
        gpBurnoutGame->BridgeGuiToResource(lpGDMInput, lpGuiModelOutput, lpGuiOutput);
        gpBurnoutGame->BridgeGuiToGame(lpGuiOutput);
        if (!mbGuiPreloadDone && gpBurnoutGame->IsGuiPhaseComplete())
            mbGuiPreloadDone = true;
        lpGuiOutput->UnlockForRead();
        lpGuiModelOutput->UnlockForRead();
        RenderGUI(lpGuiInput, lpGuiOutput, lpGuiModelOutput, lpGuiViewInput, false);
    }
    lpGDMInput->UnlockForWrite();
    lpGDMOutput->UnlockForRead();
    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpGuiModelOutput);
    gpBurnoutGame->GetUpdateInputBufferStack()->DestroyIOBuffer(&lpGuiViewInput);
    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer(&lpGuiOutput);
    gpBurnoutGame->GetUpdateInputBufferStack()->DestroyIOBuffer(&lpGuiInput);
}

// @ 0x823C6AC8 - the load is complete: advance the flow. Store for store:
//     lbz  r11, 0xC(r3); cmplwi r11, 0; beqlr        <- the mbGuiPreloadDone gate
//     gm[0x9A119C] = 5
//     SendEvent(gm + 0x9A0664, 2 /* E_MGE_STATEEND */)   (a tail call)
//
// ⭐ THE GATE IS RESTORED, 2026-08-16 (boot audit F-P5-4). The caller vcalls this every
// frame from stage 9; this early return is what makes LOADING -> MARKETING wait for the
// GUI's own done signal instead of firing the instant the stage machine arrives.
//
// [FLAG] the gm+0x9A119C := 5 stamp is not reproduced: that word is not mapped in this
// incrementally-populated game-module layout, and nothing on the PC reads it yet. It is a
// loading-state publication for the dispatch side; restore it with the rest of gm's
// 0x9A11xx block.
void MainGameFlowStateInitialLoadingScreen::FinishLoading()
{
    if (!mbGuiPreloadDone)
        return;

    gpBurnoutGame->GetThreadLayout().SetResourcePercentageOfFrame(5);

        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(BrnGameMainFlowController::E_MGE_STATEEND);
}

// --- MainGameFlowStateStartScreen (the legal/title screen phase) -------------------------
// MainGameFlowStateStartScreen::MainGameFlowStateStartScreen is implicit: DWARF BrnGameMainFlowStates.h:311 lists no declaration line.

// @ 0x823AAB18 -- park the scripted load (the title holds it at START until the player's
// pre-accept) and request the BF_LEGAL GUI FSM stage (BrnLegalFsm; the X360 writes the
// pending-stage byte = 2).
void MainGameFlowStateStartScreen::OnEnter()
{
    // The pre-title park triplet (@0x823AAB30 / assert / @0x823AAB7C). This is the raise
    // that StartScreen::Update's pre-accept latch later clears via ResumeLoadingWorld.
    gBrnScriptedLoadPaused = false;
    CGS_ASSERT_AT(gBrnScriptedLoadStage == E_LOADINGSTATESTAGE_START,
                  "meLoadingStateStage == E_LOADINGSTATESTAGE_START",
                  KAC_ARTIST_ASSERT_FILE, 195 /* ARTIST 0x823AAB4C */);
    gBrnScriptedLoadPaused = true;

    gpBurnoutGame->RequestGuiFsmStage(2);

    // @0x823AAB94 -- mbVideoState = 1 (the title is still a video-state phase; OnLeave
    // writes none on the console).
    gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(true);
}
void MainGameFlowStateStartScreen::OnLeave() {}

// @ 0x823F2D78 -- the title screen's flow decisions: command 71 (pre-accept) resumes the
// world load while the accept-dwell animation plays; command 70 (accepted) advances the
// main flow (-> MEMORY_CARD / BF_PROFILE). The per-frame GUI drive itself runs in
// BrnGameModule::GameMain (the console's LoadingScriptedState::Update shared spine).
// ARTIST823F2D78: invite bypass precedes pre-accept and phase completion.
void MainGameFlowStateStartScreen::Update()
{
    LoadingScriptedState::Update();
    if (gpBurnoutGame->GetGuiModule().IsPerformingInvite())
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(BrnGameMainFlowController::E_MGE_STATEEND);
    else if (gpBurnoutGame->IsGuiPreAcceptRequested())
    {
        ResumeLoadingWorld();
        gpBurnoutGame->ClearGuiPreAccept();
    }
    else if (gpBurnoutGame->IsGuiPhaseComplete())
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(BrnGameMainFlowController::E_MGE_STATEEND);
}

void MainGameFlowStateStartScreen::Render() { LoadingScriptedState::Render(); }

// --- MainGameFlowStateMarketingScreens (the boot-logo phase) -----------------------------
// The logos themselves are owned by the GUI module's HUD flow (BF_VIDEOS / BrnGui::
// BootVideos plays the EA/Criterion logos); this state requests the FSM stage and waits
// for the flow's phase-complete command.
// MainGameFlowStateMarketingScreens::MainGameFlowStateMarketingScreens is implicit: DWARF BrnGameMainFlowStates.h:258 lists no declaration line.

// @ 0x823AAA08 -- park the scripted load (the logos play with the world load held at
// START) and request the BF_VIDEOS GUI FSM stage (BrnVideoFsm; pending-stage byte = 1).
void MainGameFlowStateMarketingScreens::OnEnter()
{
    // The pre-title park triplet (@0x823AAA20 / assert / @0x823AAA6C).
    gBrnScriptedLoadPaused = false;
    CGS_ASSERT_AT(gBrnScriptedLoadStage == E_LOADINGSTATESTAGE_START,
                  "meLoadingStateStage == E_LOADINGSTATESTAGE_START",
                  KAC_ARTIST_ASSERT_FILE, 195 /* ARTIST 0x823AAA3C */);
    gBrnScriptedLoadPaused = true;

    gpBurnoutGame->RequestGuiFsmStage(1);

    // @0x823AAA80 -- mbVideoState = 1: the logos run with the world on the boot-video arm.
    gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(true);
}

void MainGameFlowStateMarketingScreens::OnLeave() {
    // @0x823AABC4 -- mbVideoState = 0.
        gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(false);
}

// @ 0x823F2CD8 -- advance when the GUI posts phase-complete (command 70: the Criterion
// logo finished).
void MainGameFlowStateMarketingScreens::Update()
{
    // X360 0x823F2CD8 opens with the shared scripted-load spine.
    LoadingScriptedState::Update();

    if (gpBurnoutGame->IsGuiPhaseComplete())
    {
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(
            BrnGameMainFlowController::E_MGE_STATEEND);
    }
}

void MainGameFlowStateMarketingScreens::Render() { LoadingScriptedState::Render(); }

// --- MainGameFlowStateCheckDiskSpace ----------------------------------------------------
// The scripted-load PARK flag (X360 byte_82FAE28E) lives here for historical reasons -- it
// is a shared global, not this state's private flag: every pre-title OnEnter raises it and
// ResumeLoadingWorld clears it (see the note at the top of this file).
bool gBrnScriptedLoadPaused = false;

// MainGameFlowStateCheckDiskSpace::MainGameFlowStateCheckDiskSpace is implicit: DWARF BrnGameMainFlowStates.h:287 lists no declaration line.

// @ 0x823AAA98 - the same pre-title park triplet the other states run, then stamp the
// pending-GUI-FSM-stage slot to 4. (No disk/storage query is issued here -- the X360 body
// is just these flag writes + the START-stage assert + the stage stamp.) NB neither build
// ever ENTERS this state: SendEvent's transition set never targets it (boot audit P4).
void MainGameFlowStateCheckDiskSpace::OnEnter()
{
    // The park triplet (@0x823AAAB0 / assert / @0x823AAAF4).
    // ⭐ CORRECTED 2026-08-14 (boot audit F-P4-11): the assert tested the per-instance
    // meLoadingStateStage, which the ctor freezes at START and nothing ever advances --
    // a vacuous check. The console reads the GLOBAL stage (dword_82FAE4B0), exactly as
    // ResumeLoadingWorld does.
    gBrnScriptedLoadPaused = false;
    CGS_ASSERT_AT(gBrnScriptedLoadStage == E_LOADINGSTATESTAGE_START,
        "meLoadingStateStage == E_LOADINGSTATESTAGE_START",
            KAC_ARTIST_ASSERT_FILE, 195 /* ARTIST 0x823AAACC */);

    gBrnScriptedLoadPaused = true;

    // @0x823AAB00 -- the pending-GUI-FSM-stage slot (gm+0x9A0644) is stamped 4 here; the
    // PC models that slot as RequestGuiFsmStage (the same field Marketing/Start/MemoryCard
    // stamp with 1/2/4).
    gpBurnoutGame->RequestGuiFsmStage(4);
}
void MainGameFlowStateCheckDiskSpace::OnLeave() {}
// Update @ 0x823F2D28 lives in its DWARF home TU, BrnGameMainFlowCheckDiskSpace.cpp.
void MainGameFlowStateCheckDiskSpace::Render() { LoadingScriptedState::Render(); }

// --- MainGameFlowStateMemoryCard (the profile / save-device phase) -----------------------
// MainGameFlowStateMemoryCard::MainGameFlowStateMemoryCard is implicit: DWARF BrnGameMainFlowStates.h:381 lists no declaration line.

// ARTIST 0x823AAC48: unpark loading, set the save/load and video flags, then request BF_PROFILE.
// An invite that needs no login overrides the pending GUI stage with 5.
void MainGameFlowStateMemoryCard::OnEnter()
{
    // @0x823AAC78 -- CLEAR ONLY (no raise): by the profile phase the world load is meant
    // to be running, so this state never re-parks it.
    gBrnScriptedLoadPaused = false;

    // ARTIST 0x823AAC80..0x823AAC98 reloads the global for the successive writes.
    gpBurnoutGame->GetMainFlowStateMachine().SetSaveLoadState(true);
    gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(true);
    gpBurnoutGame->RequestGuiFsmStage(4);
    if (gpBurnoutGame->GetGuiModule().IsPerformingInvite() &&
        !gpBurnoutGame->GetGuiModule().IsLoginNeededForInvite())
        gpBurnoutGame->RequestGuiFsmStage(5);
}
// @ 0x823AACC8 -- clear the save-load + video bytes on the way out.
void MainGameFlowStateMemoryCard::OnLeave()
{
    {
        gpBurnoutGame->GetMainFlowStateMachine().SetSaveLoadState(false);   // @0x823AACE4
        gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(false);      // @0x823AACEC
    }
}

// ARTIST 0x823F2F98: after world loading, advance on GUI phase completion or on an invite
// that needs no login.
// ⭐ CORRECTED 2026-08-14 (boot audit F-P4-4 / F-P6-21): the gate was keyed to
// gBrnInitialLoadingComplete -- the INITIAL-loading-done signal, which the loading screen
// raises long before the scripted world load starts. With the park chain restored that
// stand-in is true while the load still sits at stage 0, so the profile phase would
// advance with the world unloaded. The console condition is the scripted stage itself.
void MainGameFlowStateMemoryCard::Update()
{
    // X360 0x823F2F98 opens with the shared scripted-load spine.
    LoadingScriptedState::Update();

    // @0x823F2FB0 -- the world-loaded gate, tested FIRST.
    if (gBrnScriptedLoadStage != 8)
        return;
    bool lbExitDueToInvite = false;
    if (gpBurnoutGame->GetGuiModule().IsPerformingInvite()
        && !gpBurnoutGame->GetGuiModule().IsLoginNeededForInvite())
        lbExitDueToInvite = true;
    if (gpBurnoutGame->IsGuiPhaseComplete() || lbExitDueToInvite)
    {
        // ARTIST 0x823F3020: request the streaming wait before advancing the main flow.
        gpBurnoutGame->RequestStreamingWait();
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(
            BrnGameMainFlowController::E_MGE_STATEEND);
    }
}
void MainGameFlowStateMemoryCard::Render() { LoadingScriptedState::Render(); }

// --- MainGameFlowStateCompleteLoading (the post-title / compound-load phase) -------------
// MainGameFlowStateCompleteLoading::MainGameFlowStateCompleteLoading is implicit: DWARF BrnGameMainFlowStates.h:351 lists no declaration line.

// ARTIST 0x823AABD0: unpark loading, request BF_COMPLOAD, mark the video phase,
// then reset the collision preparation latch.
void MainGameFlowStateCompleteLoading::OnEnter()
{
    gBrnScriptedLoadPaused = false;
    gpBurnoutGame->RequestGuiFsmStage(3);
    gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(true);
    mbIsCollisionWorldPrepared = false;
}
// ARTIST823AAC18: clear the flow's video byte, then leave GUI boot-movie mode.
// game+0x70A65D == GUI base0x6EAA20 + mbBootMovieMode0x1FC3D; the same byte
// is initialized at82518B88 and read by both original resource validators.
void MainGameFlowStateCompleteLoading::OnLeave()
{
        gpBurnoutGame->GetMainFlowStateMachine().SetVideoState(false);      // @0x823AAC34
    gpBurnoutGame->GetGuiModule().SetMovieBootMode(false);                 // @0x823AAC3C
}

// @ 0x823F2E08 -- when the GUI posts phase-complete (the post-title intro finished) and
// the world is loaded: first pass stamps the load-state + latches (X360 sets the global
// load stage to 7), second pass advances to IN_GAME. (The quit-to-dash branch and the
// X360 load-state global are platform/world follow-ons.)
// ARTIST823F2E08: advance the collision stage, then consume game-over.
void MainGameFlowStateCompleteLoading::Update()
{
    LoadingScriptedState::Update();
    // No locals (DWARF lists none): gpBurnoutGame is reloaded at each use (ARTIST 0x823F2E30 / 0x823F2E7C / 0x823F2EA0). The
    // GUI-phase byte is compared against 1 (`cmplwi cr6, r10, 1` @0x823F2E38, not a plain non-zero test), and the arms follow
    // the console's order: the not-yet-prepared arm falls through, the STATEEND send is the branch target (@0x823F2E58).
    if (gpBurnoutGame->IsGuiPhaseComplete() == true && gBrnScriptedLoadStage == 8)
    {
        if (!mbIsCollisionWorldPrepared)
        {
            gBrnScriptedLoadStage = 7;
            mbIsCollisionWorldPrepared = true;
        }
        else
            gpBurnoutGame->GetMainFlowStateMachine().SendEvent(BrnGameMainFlowController::E_MGE_STATEEND);
    }
    if (gpBurnoutGame->IsGameOverRequested())
    {
        gpBurnoutGame->ClearGameOver();
        gpBurnoutGame->GetMainFlowStateMachine().SendEvent(BrnGameMainFlowController::E_MGE_GAMEOVER);
    }
}
// ⭐ 2026-08-16 (boot audit F-P6-11). CompleteLoading::Render IS DoDispatch on the console --
// the same render-dispatch spine MainGameFlowStateInGame::Render drives. Ours was empty, so
// for the whole compload window (which is now a real hold on stage 7 while the collision
// streams, not a couple of frames) nothing dispatched a render frame from the flow state and
// the screen was carried entirely by whatever the previous state left behind.
void MainGameFlowStateCompleteLoading::Render()
{
    LoadingScriptedState::Render();
}

// MainGameFlowStateInGame::MainGameFlowStateInGame is implicit: DWARF BrnGameMainFlowStates.h:407 lists no declaration line.
// OnEnter/OnLeave/Update/Render are homed in BrnGameMainFlowInGameState.cpp (the DWARF
// home for the in-game state's per-frame surface); only the ctor stays with this group.

// FOLDED FROM BrnGameMainFlowStates_wBT_01.cpp
// ============================================================================
// b5-decomp/src/GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates_wBT_01.cpp
//
// Partfile 01 of BrnGameMainFlowStates.cpp:
//
//   LoadingScriptedState::LoadControllerModule
//     The boot loading screen's controller stage: give the input module its own general
//     resource allocator and run the input module's Prepare with it.
// ============================================================================

#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"               // CgsMemory::HeapMalloc::Malloc
#include "SharedClasses/Trigger/BrnRoamingLocation.h"                  // BrnTriggerData needs complete record types
#include "SharedClasses/Trigger/BrnSpawnLocation.h"
#include "GameSource/Game/BrnGameModule.hpp"                           // gpBurnoutGame / GetInputModule
#include "GameSource/Resource/BrnGameDataModuleIO.h"                   // GameDataIO::OutputBuffer::GetAllocatorList
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"     // AllocatorList::GetHeapAllocator
#include "rw/rwcore_general_alloc.h"                                   // rw::core::GeneralResourceAllocator

namespace
{
// The input module's allocator: 8 KB of main memory, 16-aligned, carved from GameData heap 0x26.
const uint32_t KU_INPUT_MODULE_MEMORY_SIZE      = 0x2000;
const uint32_t KU_INPUT_MODULE_MEMORY_ALIGNMENT = 0x10;
const s32      KI_INPUT_MODULE_HEAP_BANK        = 0x26;

// The canonical descriptor includes the real native allocator-object reserve.
}

// Console body, in order:
//   * assert the out-pointer;
//   * first call only (no allocator yet): lDescriptor = { lane 0: 0x2000 bytes, 16-aligned;
//     lanes 1..4 empty }, lExtended = GetResourceDescriptor(lDescriptor), assert lanes 1..4 of the
//     extended descriptor are empty ("none-main memory"), carve lExtended's lane 0 from heap 0x26,
//     and build the allocator over that block and lDescriptor (the console's
//     GeneralResourceAllocator::Initialize: construct the allocator, or null when the carve
//     failed);
//   * return the input module's Prepare(allocator).
bool LoadingScriptedState::LoadControllerModule(BrnResource::GameDataIO::InputBuffer* /*lpGDMInput*/,
                                                const BrnResource::GameDataIO::OutputBuffer* lpGDMOutput,
                                                rw::core::GeneralResourceAllocator** lppInputModuleAllocator)
{
    CGS_ASSERT(lppInputModuleAllocator, "lppInputModuleAllocator");

    if (*lppInputModuleAllocator == 0)
    {
        rw::ResourceDescriptor lDescriptor;
        lDescriptor.m_baseResourceDescriptors[0].m_size      = KU_INPUT_MODULE_MEMORY_SIZE;
        lDescriptor.m_baseResourceDescriptors[0].m_alignment = KU_INPUT_MODULE_MEMORY_ALIGNMENT;

        const rw::ResourceDescriptor lExtended =
            rw::core::GeneralResourceAllocator::GetResourceDescriptor(lDescriptor);
        rw::Resource lResource;

        for (s32 liIndex = 1; liIndex < static_cast<s32>(rw::KU_RESOURCE_LANE_COUNT); ++liIndex)
        {
            CGS_ASSERT(lExtended.m_baseResourceDescriptors[liIndex].m_size == 0,
                       "Extended descriptor is asking for none-main memory\n");
        }

        CgsMemory::HeapMalloc* lpGUIAllocator =
            lpGDMOutput->GetAllocatorList()->GetHeapAllocator(KI_INPUT_MODULE_HEAP_BANK);
        lResource.m_baseResources[0] =
            lpGUIAllocator->Malloc(static_cast<s32>(lExtended.m_baseResourceDescriptors[0].m_size),
                                   static_cast<s32>(lExtended.m_baseResourceDescriptors[0].m_alignment));

        // ARTIST 0x823C6A78 calls the canonical placement API, including its null path.
        *lppInputModuleAllocator = rw::core::GeneralResourceAllocator::Initialize(lResource, lDescriptor);
    }

    return gpBurnoutGame->GetInputModule().Prepare(*lppInputModuleAllocator);
}

// FOLDED FROM BrnGameMainFlowStates_wN1_01.cpp
// ============================================================================
// b5-decomp/src/GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates_wN1_01.cpp
//
// Network wave N1, partfile 01 of BrnGameMainFlowStates.cpp:
//
//   LoadingScriptedState::LoadNetworkModule
//     One frame of the network-module load, run by MainGameFlowStateInitialLoadingScreen::Update
//     at E_LOADINGSTAGE_NETWORK with this frame's GameData IO pair. Same shape as its
//     LoadDirectorModule / LoadSoundModule siblings.
//
// ⛔ This TU compiles only once BrnGameModule.hpp includes the real BrnNetworkModule.h in place
// of its placeholder class (the Prepare below is the real module's slot-17 virtual).
// ============================================================================

#include "GameSource/GameFlowController/TopLevel/BrnGameMainFlowStates.h"

#include "GameSource/Game/BrnGameModule.hpp"                              // gpBurnoutGame
#include "GameShared/GameClasses/System/Timer/CgsFrameRate.h"            // CgsSystem::EFrameRate
#include "GameSource/Resource/BrnGameDataModuleIO.h"                     // GameDataIO::InputBuffer / OutputBuffer
#include "GameSource/Network/BrnNetworkModule.h"                         // BrnNetwork::BrnNetworkModule::Prepare
#include "GameSource/Network/BrnNetworkModuleIO.h"                       // BrnNetworkModuleIO::OutputBuffer

// Console body, in order:
//   * the network frame rate: 50 Hz when the game timer runs at the 50 Hz step (0.02 s),
//     otherwise 60 Hz;
//   * CreateIOBuffer<BrnNetworkModuleIO::OutputBuffer>(update OUTPUT stack, "Network") -- no
//     assert on this path, exactly like the other loaders;
//   * prepared = mNetworkModule.Prepare(networkOut, frameRate, the launch data held at the head
//     of the game module's System360HW, the GameData allocator list)        (vtable +0x44);
//   * still preparing: LockForRead(networkOut); forward its game-data request interface into
//     the GameData input (AppendRequestInterface<256>); UnlockForRead;
//   * DestroyIOBuffer, return prepared.
//
// GetSoftRebootData exposes System360HW's typed LaunchData subobject at +0, the same 0x98-byte
// region XGetLaunchData fills and ARTIST passes to BrnNetworkModule::Prepare.
bool LoadingScriptedState::LoadNetworkModule(BrnResource::GameDataIO::InputBuffer* lpGameDataInputBuffer,
                                             const BrnResource::GameDataIO::OutputBuffer* lpGameDataOutputBuffer)
{
    CgsSystem::EFrameRate leFrameRate = CgsSystem::E_FRAMERATE_50HZ;
    // 0.02f: ARTIST 0x823EF5C0 loads it from 0x82005574 (x360rd-verified).
    if (gpBurnoutGame->GetGameTimer().GetBaseTimeStep() != 0.02f)
    {
        leFrameRate = CgsSystem::E_FRAMERATE_60HZ;
    }

    BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutputBuffer;
    gpBurnoutGame->GetUpdateOutputBufferStack()->CreateIOBuffer<BrnNetwork::BrnNetworkModuleIO::OutputBuffer>(&lpNetworkOutputBuffer, "Network");

    const bool lbSuccess = gpBurnoutGame->GetNetworkModule().Prepare(
        lpNetworkOutputBuffer, leFrameRate, &gpBurnoutGame->GetSoftRebootData()->mLaunchData,
        lpGameDataOutputBuffer->GetAllocatorList());

    if (!lbSuccess)
    {
        lpNetworkOutputBuffer->LockForRead();
        {
            const BrnNetwork::BrnNetworkModuleIO::OutputBuffer* lpNetworkOutputRead = lpNetworkOutputBuffer;
            lpGameDataInputBuffer->AppendRequestInterface<256>(lpNetworkOutputRead->GetGameDataRequestInterface());
        }
        lpNetworkOutputBuffer->UnlockForRead();
    }

    gpBurnoutGame->GetUpdateOutputBufferStack()->DestroyIOBuffer<BrnNetwork::BrnNetworkModuleIO::OutputBuffer>(&lpNetworkOutputBuffer);
    return lbSuccess;
}

#undef CGS_ARTIST_FILE
