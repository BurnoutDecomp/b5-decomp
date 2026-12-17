#include "GameSource/Gui/Flow/HUD/BrnHudFlow.h"

#include "GameShared/GameClasses/Core/CgsID.h"                         // CgsIDCompress
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/BrnHudFlow.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                 // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"            // CgsMemory::LinearMalloc
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateMachine.h"// CgsGui::StateMachine
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"       // CgsGui::State
#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // gpDebugPrint / gxMessageFilterFlags (PrintStateSizes)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameSource/Gui/BrnGuiPerfmons.h"

// The 14 HUD-flow states (the pool BrnHudFlow::Prepare builds).
#include "GameSource/Gui/Flow/HUD/States/BrnBootPreload.h"
#include "GameSource/Gui/Flow/HUD/States/BrnBootVideos.h"
#include "GameSource/Gui/Flow/HUD/States/BrnBootLegal.h"
#include "GameSource/Gui/Flow/HUD/States/BrnBootAttract.h"
#include "GameSource/Gui/Flow/HUD/States/BrnPostTitleScreenLoad.h"
#include "GameSource/Gui/Flow/HUD/States/BrnBootProfile.h"
#include "GameSource/Gui/Flow/HUD/States/BrnBootLoading.h"
#include "GameSource/Gui/Flow/HUD/States/BrnRaceMainHudState.h"
#include "GameSource/Gui/Flow/HUD/States/BrnFBurnMainHudState.h"
#include "GameSource/Gui/Flow/HUD/States/BrnPausedHudState.h"
#include "GameSource/Gui/Flow/HUD/States/BrnCrashedHudState.h"
#include "GameSource/Gui/Flow/HUD/States/BrnCrashedStuntHudState.h"
#include "GameSource/Gui/Flow/HUD/States/BrnIdleHudState.h"
// PRE_FLY_BY is DWARF-homed under Flow/PreEvent, not Flow/HUD: the HUD-side
// GameSource/Gui/Flow/HUD/States/BrnPreRaceFlyBy.{h,cpp} pre-wave fork (an empty-shell
// class + a ctor that memset spans the shell never declared) is RETIRED -- its three
// bodies moved to BrnPreRaceFlyBy_wJ_01.cpp. This header is the real 4160-byte console
// object (BrnHudFlow::Prepare's size-4160 slot), so NewPoolState<PreRaceFlyByState> now
// carves and constructs the full class rather than a State-sized shell.
#include "GameSource/Gui/Flow/PreEvent/States/BrnPreRaceFlyBy.h"

// ===========================================================================
//  BrnGui::BrnHudFlow -- reconstructed from BURNOUT_X360_ARTIST.XEX. The HUD flow owns the
//  14-state pool and installs it into the embedded CgsGui::StateMachine; the FSM Lua scripts the
//  GuiFsmController loads (PrepareLua) then SetState() the matching state id (BF_PRELOAD, ...).
// ===========================================================================

namespace BrnGui
{
// @ 0x824F1E78 -- tail-chains BrnBaseFlow::Construct (the X360 passes the GUI cache straight through).
void BrnHudFlow::Construct(GuiCache* lpGuiCache)
{
    BrnBaseFlow::Construct(lpGuiCache);
}

// @ 0x82508620 -- BrnBaseFlow::Update wrapped in the HUD-flow CPU perf monitor.
void BrnHudFlow::Update()
{
    // ARTIST GuiPerfmons::Initialise stores the HUD flow monitor at 0x82F2763C.
    CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miHudUpdate);
    BrnBaseFlow::Update();
    CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miHudUpdate);
}

// Dev dump: a rule, the flow name, a rule, one PrintSingleSize line per pool state in build order,
// a rule, the "TOTAL : " line, a rule. Each rule/title/total line is gated on message filter bit 0
// on its own; the per-state lines are gated inside PrintSingleSize. The sizes are the states'
// sizeof, as the console's are.
void BrnHudFlow::PrintStateSizes()
{
    const char* const KAC_RULE = "-------------------------------\n";
    s32 liTotalSize = 0;

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "BrnHudFlow\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;

    PrintSingleSize("BootPreload",          sizeof(BootPreload),          &liTotalSize);
    PrintSingleSize("BootVideos",           sizeof(BootVideos),           &liTotalSize);
    PrintSingleSize("BootLegal",            sizeof(BootLegal),            &liTotalSize);
    PrintSingleSize("BootAttract",          sizeof(BootAttract),          &liTotalSize);
    PrintSingleSize("PostTitleScreenLoad",  sizeof(PostTitleScreenLoad),  &liTotalSize);
    PrintSingleSize("BootProfile",          sizeof(BootProfile),          &liTotalSize);
    PrintSingleSize("BootLoading",          sizeof(BootLoading),          &liTotalSize);
    PrintSingleSize("RaceMainHudState",     sizeof(RaceMainHudState),     &liTotalSize);
    PrintSingleSize("FBurnMainHudState",    sizeof(FBurnMainHudState),    &liTotalSize);
    PrintSingleSize("PausedHudState",       sizeof(PausedHudState),       &liTotalSize);
    PrintSingleSize("CrashedHudState",      sizeof(CrashedHudState),      &liTotalSize);
    PrintSingleSize("CrashedStuntHudState", sizeof(CrashedStuntHudState), &liTotalSize);
    PrintSingleSize("IdleHudState",         sizeof(IdleHudState),         &liTotalSize);
    PrintSingleSize("PreRaceFlyByState",    sizeof(PreRaceFlyByState),    &liTotalSize);

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "TOTAL : " << liTotalSize << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
}

// @ 0x8251A620 -- base prepare, then build + install the 14-state HUD pool (DWARF BrnHudFlow.cpp:61).
// The pool is carved with the DWARF operator new(size_t, const LinearMalloc&) (CgsLinearMalloc.h:233),
// which tests each block for null before its constructor runs; ARTIST's Prepare inlines the constructors.
bool BrnHudFlow::Prepare(CgsGui::GuiAccessPointers* lpAccessPointers,
                         rw::IResourceAllocator* lpAllocator,
                         CgsMemory::LinearMalloc* lpLinearMalloc,
                         ProfileManager& lrProfileManager)
{
    // Base flow prepare: stash access pointers/allocator + wire the state machine's StateInterface.
    BrnBaseFlow::Prepare(lpAccessPointers, lpAllocator);

    // The console's virtual call right after SetStateInterface is the PrintStateSizes dump (the
    // same slot BrnScreenFlow::Prepare and BrnOverlayFlow::Prepare dispatch at that point).
    PrintStateSizes();

    CgsGui::StateMachine& lStateMachine = GetStateMachine();

    // Allocate the 14 states (X360 build order = the SetStates table order).
    mpStateBootPreload        = new (*lpLinearMalloc) BootPreload;
    mpStateBootVideos         = new (*lpLinearMalloc) BootVideos;
    mpStateBootLegal          = new (*lpLinearMalloc) BootLegal;
    mpStateBootAttract        = new (*lpLinearMalloc) BootAttract;
    mpStatePostTitleScreenLoad = new (*lpLinearMalloc) PostTitleScreenLoad;
    mpStateBootProfile        = new (*lpLinearMalloc) BootProfile;
    mpStateBootLoading        = new (*lpLinearMalloc) BootLoading;
    mpRaceMainHudState        = new (*lpLinearMalloc) RaceMainHudState;
    mpFBurnMainHudState       = new (*lpLinearMalloc) FBurnMainHudState;
    mpPausedHudState          = new (*lpLinearMalloc) PausedHudState;
    mpCrashedHudState         = new (*lpLinearMalloc) CrashedHudState;
    mpCrashedStuntHudState    = new (*lpLinearMalloc) CrashedStuntHudState;
    mpIdleHudState            = new (*lpLinearMalloc) IdleHudState;
    mpStatePreRaceFlyBy       = new (*lpLinearMalloc) PreRaceFlyByState;

    // Construct each state with its script-id name + the owning state machine.
    mpStateBootPreload->Construct(CgsIDCompress("BF_PRELOAD"), &lStateMachine);
    mpStateBootVideos->Construct(CgsIDCompress("BF_VIDEOS"), &lStateMachine);
    mpStateBootLegal->Construct(CgsIDCompress("BF_LEGAL"), &lStateMachine);
    mpStateBootAttract->Construct(CgsIDCompress("BF_ATTR"), &lStateMachine);
    mpStatePostTitleScreenLoad->Construct(CgsIDCompress("BF_COMPLOAD"), &lStateMachine);
    // The X360 BF_PROFILE slot alone dispatches the wider Construct(id, fsm, manager)
    // virtual (Prepare @0x8251A620: `(*(v62 + 36))(*v26, v63, v8, a5)` -- vtable slot 9
    // vs the 2-arg slot 6 every other state gets), threading the module's ProfileManager
    // into the state. DWARF signature: Construct(CgsID, CgsFsm::ScriptedFsm*, ProfileManager&).
    mpStateBootProfile->Construct(CgsIDCompress("BF_PROFILE"), &lStateMachine, lrProfileManager);
    mpStateBootLoading->Construct(CgsIDCompress("BF_LOADING"), &lStateMachine);
    mpRaceMainHudState->Construct(CgsIDCompress("RACE_MAIN"), &lStateMachine);
    mpFBurnMainHudState->Construct(CgsIDCompress("FBURN_MAIN"), &lStateMachine);
    mpPausedHudState->Construct(CgsIDCompress("PAUSED"), &lStateMachine);
    mpCrashedHudState->Construct(CgsIDCompress("CRASHED"), &lStateMachine);
    mpCrashedStuntHudState->Construct(CgsIDCompress("CRASHEDSTNT"), &lStateMachine);
    mpIdleHudState->Construct(CgsIDCompress("IDLE"), &lStateMachine);
    mpStatePreRaceFlyBy->Construct(CgsIDCompress("PRE_FLY_BY"), &lStateMachine);

    // Gather into the table the state machine installs (BrnHudFlow.cpp:125 validates each slot).
    CgsGui::State* lapStates[KI_NUM_HUD_STATES];
    lapStates[0]  = mpStateBootPreload;
    lapStates[1]  = mpStateBootVideos;
    lapStates[2]  = mpStateBootLegal;
    lapStates[3]  = mpStateBootAttract;
    lapStates[4]  = mpStatePostTitleScreenLoad;
    lapStates[5]  = mpStateBootProfile;
    lapStates[6]  = mpStateBootLoading;
    lapStates[7]  = mpRaceMainHudState;
    lapStates[8]  = mpFBurnMainHudState;
    lapStates[9]  = mpPausedHudState;
    lapStates[10] = mpCrashedHudState;
    lapStates[11] = mpCrashedStuntHudState;
    lapStates[12] = mpIdleHudState;
    lapStates[13] = mpStatePreRaceFlyBy;

    for (s32 li = 0; li < KI_NUM_HUD_STATES; ++li)
        CGS_ASSERT_STREAM_AT(lapStates[li] != 0, "Invalid state pointer in state list: " << li << "\n", CGS_ARTIST_FILE, 125);

    lStateMachine.SetStates(lapStates, KI_NUM_HUD_STATES);
    return true;
}

} // namespace BrnGui
