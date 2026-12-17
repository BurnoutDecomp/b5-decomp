#include "GameSource/Gui/Flow/Overlay/BrnOverlayFlow.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Overlay/BrnOverlayFlow.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"             // CGS_ASSERT_STREAM_AT
#include "GameShared/GameClasses/Core/CgsID.h"                     // CgsIDCompress
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"         // CgsMemory::LinearMalloc
#include "GameShared/GameClasses/Development/Log/CgsLog.h"          // gpDebugPrint / gxMessageFilterFlags (PrintStateSizes)
#include "GameSource/Gui/Flow/Overlay/States/BrnPreloadOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInvisibleOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavWaitOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavOkOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavOkCancelOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavOnlineWaitOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavOnlineOkOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnCrashNavOnlineOkCancelOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameWaitOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOkOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOkCancelOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOnlineWaitOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOnlineOkOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOnlineOkCancelOverlayState.h"
#include "GameSource/Gui/Flow/Overlay/States/BrnInGameOnlineEnterFreeBurnOverlayState.h"

// BrnGui::BrnOverlayFlow::Prepare -- reconstructed from BURNOUT_X360_ARTIST.XEX
// @0x82515430 (this TU's single ledger function; the BrnHudFlow::Prepare idiom).
//
// The X360 body: EventObserver::Prepare + StateMachine::SetStateInterface (BrnBaseFlow::Prepare,
// which ARTIST inlines from its unity TU), the PrintStateSizes virtual dispatch, then fifteen
// carve-outs with the DWARF operator new(size_t, const LinearMalloc&) (CgsLinearMalloc.h:233) --
// 64B Preload, 80B Invisible, and thirteen 328-byte popup states (0x148 == exactly the
// X360 sizeof(BaseOverlayState)) -- each constructed in line (pure vtable stores: the state's
// own vptr plus the embedded FlaptIconComponent's @+0x50) and followed by its own
// "Linear allocator ran out of room" assert (ARTIST lines 67, 69, 72 .. 96), then
// Construct(CgsIDCompress(script id), &state machine) on each and one SetStates(..., 15).

namespace BrnGui
{
// ARTIST BrnOverlayFlow: a rule, the flow name, a rule, one PrintSingleSize line per pool state in build order,
// a rule, the "TOTAL : " line, a rule; each rule / title / total line is gated on message filter bit 0.
void BrnOverlayFlow::PrintStateSizes()
{
    const char* const KAC_RULE = "------------------------------------------\n";
    s32 liTotalSize = 0;

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "BrnOverlayFlow\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;

    PrintSingleSize("PreloadOverlayState",                   sizeof(PreloadOverlayState), &liTotalSize);
    PrintSingleSize("InvisibleOverlayState",                 sizeof(InvisibleOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavWaitOverlayState",              sizeof(CrashNavWaitOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavOkOverlayState",                sizeof(CrashNavOkOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavOkCancelOverlayState",          sizeof(CrashNavOkCancelOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavOnlineWaitOverlayState",        sizeof(CrashNavOnlineWaitOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavOnlineOkOverlayState",          sizeof(CrashNavOnlineOkOverlayState), &liTotalSize);
    PrintSingleSize("CrashNavOnlineOkCancelOverlayState",    sizeof(CrashNavOnlineOkCancelOverlayState), &liTotalSize);
    PrintSingleSize("InGameWaitOverlayState",                sizeof(InGameWaitOverlayState), &liTotalSize);
    PrintSingleSize("InGameOkOverlayState",                  sizeof(InGameOkOverlayState), &liTotalSize);
    PrintSingleSize("InGameOkCancelOverlayState",            sizeof(InGameOkCancelOverlayState), &liTotalSize);
    PrintSingleSize("InGameOnlineWaitOverlayState",          sizeof(InGameOnlineWaitOverlayState), &liTotalSize);
    PrintSingleSize("InGameOnlineOkOverlayState",            sizeof(InGameOnlineOkOverlayState), &liTotalSize);
    PrintSingleSize("InGameOnlineOkCancelOverlayState",      sizeof(InGameOnlineOkCancelOverlayState), &liTotalSize);
    PrintSingleSize("InGameOnlineEnterFreeBurnOverlayState", sizeof(InGameOnlineEnterFreeBurnOverlayState), &liTotalSize);

    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "TOTAL : " << liTotalSize << "\n";
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << KAC_RULE;
}

// @ 0x82515430
bool BrnOverlayFlow::Prepare(CgsGui::GuiAccessPointers* lpAccessPointers,
                             rw::IResourceAllocator* lpAllocator,
                             CgsMemory::LinearMalloc* lpLinearMalloc)
{
    // Base flow prepare (the X360 inlines it: EventObserver::Prepare + the state
    // machine's SetStateInterface), then the state-size debug dump (empty in retail).
    BrnBaseFlow::Prepare(lpAccessPointers, lpAllocator);
    PrintStateSizes();

    CgsGui::StateMachine& lStateMachine = GetStateMachine();

    // Allocate the 15 popup states (X360 build order = the SetStates table order).
    mpPreloadOverlayState = new (*lpLinearMalloc) PreloadOverlayState;
    CGS_ASSERT_STREAM_AT(mpPreloadOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 67);
    mpInvisibleOverlayState = new (*lpLinearMalloc) InvisibleOverlayState;
    CGS_ASSERT_STREAM_AT(mpInvisibleOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 69);
    mpCrashNavWaitOverlayState = new (*lpLinearMalloc) CrashNavWaitOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavWaitOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 72);
    mpCrashNavOkOverlayState = new (*lpLinearMalloc) CrashNavOkOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavOkOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 74);
    mpCrashNavOkCancelOverlayState = new (*lpLinearMalloc) CrashNavOkCancelOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavOkCancelOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 76);
    mpCrashNavOnlineWaitOverlayState = new (*lpLinearMalloc) CrashNavOnlineWaitOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavOnlineWaitOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 78);
    mpCrashNavOnlineOkOverlayState = new (*lpLinearMalloc) CrashNavOnlineOkOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavOnlineOkOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 80);
    mpCrashNavOnlineOkCancelOverlayState = new (*lpLinearMalloc) CrashNavOnlineOkCancelOverlayState;
    CGS_ASSERT_STREAM_AT(mpCrashNavOnlineOkCancelOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 82);
    mpInGameWaitOverlayState = new (*lpLinearMalloc) InGameWaitOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameWaitOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 84);
    mpInGameOkOverlayState = new (*lpLinearMalloc) InGameOkOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOkOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 86);
    mpInGameOkCancelOverlayState = new (*lpLinearMalloc) InGameOkCancelOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOkCancelOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 88);
    mpInGameOnlineWaitOverlayState = new (*lpLinearMalloc) InGameOnlineWaitOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOnlineWaitOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 90);
    mpInGameOnlineOkOverlayState = new (*lpLinearMalloc) InGameOnlineOkOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOnlineOkOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 92);
    mpInGameOnlineOkCancelOverlayState = new (*lpLinearMalloc) InGameOnlineOkCancelOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOnlineOkCancelOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 94);
    mpInGameOnlineEnterFreeBurnOverlayState = new (*lpLinearMalloc) InGameOnlineEnterFreeBurnOverlayState;
    CGS_ASSERT_STREAM_AT(mpInGameOnlineEnterFreeBurnOverlayState != 0, "Linear allocator ran out of room", CGS_ARTIST_FILE, 96);

    // Construct each state with its script-id name + the owning state machine
    // (the X360 dispatches ScriptedState::Construct virtually, vtbl +0x18).
    mpPreloadOverlayState->Construct(CgsIDCompress("PRELOAD"), &lStateMachine);
    mpInvisibleOverlayState->Construct(CgsIDCompress("INVISIBLE"), &lStateMachine);
    mpCrashNavWaitOverlayState->Construct(CgsIDCompress("CN_WAIT"), &lStateMachine);
    mpCrashNavOkOverlayState->Construct(CgsIDCompress("CN_OK"), &lStateMachine);
    mpCrashNavOkCancelOverlayState->Construct(CgsIDCompress("CN_OKCANCEL"), &lStateMachine);
    mpCrashNavOnlineWaitOverlayState->Construct(CgsIDCompress("CNO_WAIT"), &lStateMachine);
    mpCrashNavOnlineOkOverlayState->Construct(CgsIDCompress("CNO_OK"), &lStateMachine);
    mpCrashNavOnlineOkCancelOverlayState->Construct(CgsIDCompress("CNO_OKCANCEL"), &lStateMachine);
    mpInGameWaitOverlayState->Construct(CgsIDCompress("IG_WAIT"), &lStateMachine);
    mpInGameOkOverlayState->Construct(CgsIDCompress("IG_OK"), &lStateMachine);
    mpInGameOkCancelOverlayState->Construct(CgsIDCompress("IG_OKCANCEL"), &lStateMachine);
    mpInGameOnlineWaitOverlayState->Construct(CgsIDCompress("IGO_WAIT"), &lStateMachine);
    mpInGameOnlineOkOverlayState->Construct(CgsIDCompress("IGO_OK"), &lStateMachine);
    mpInGameOnlineOkCancelOverlayState->Construct(CgsIDCompress("IGO_OKCANCEL"), &lStateMachine);
    mpInGameOnlineEnterFreeBurnOverlayState->Construct(CgsIDCompress("IGO_ENTER_ON"), &lStateMachine);

    // Gather into the table the state machine installs.
    CgsGui::State* lapStates[KI_NUM_OVERLAY_STATES];
    lapStates[0]  = mpPreloadOverlayState;
    lapStates[1]  = mpInvisibleOverlayState;
    lapStates[2]  = mpCrashNavWaitOverlayState;
    lapStates[3]  = mpCrashNavOkOverlayState;
    lapStates[4]  = mpCrashNavOkCancelOverlayState;
    lapStates[5]  = mpCrashNavOnlineWaitOverlayState;
    lapStates[6]  = mpCrashNavOnlineOkOverlayState;
    lapStates[7]  = mpCrashNavOnlineOkCancelOverlayState;
    lapStates[8]  = mpInGameWaitOverlayState;
    lapStates[9]  = mpInGameOkOverlayState;
    lapStates[10] = mpInGameOkCancelOverlayState;
    lapStates[11] = mpInGameOnlineWaitOverlayState;
    lapStates[12] = mpInGameOnlineOkOverlayState;
    lapStates[13] = mpInGameOnlineOkCancelOverlayState;
    lapStates[14] = mpInGameOnlineEnterFreeBurnOverlayState;

    lStateMachine.SetStates(lapStates, KI_NUM_OVERLAY_STATES);
    return true;
}
}
