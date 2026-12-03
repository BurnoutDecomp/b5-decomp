#include "GameShared/GameClasses/Development/DebugSystem/GameTalk/CgsDebugGameTalkInterface.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/System/GameTalk/CgsGameTalk.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/ScriptInterface/CgsScriptInterface.h"  // full ScriptInterface (GetScriptInterface().Execute)
#include "SDKs/EA/GameTalk/GameTalk.h"
#define CGS_ARTIST_CGSDEBUGGAMETALKINTERFACE_FILE "..\\..\\..\\GameShared\\GameClasses\\Development/DebugSystem/GameTalk/CgsDebugGameTalkInterface.cpp"
// ============================================================================
// CgsDev::DebugGameTalkInterface -- see CgsDebugGameTalkInterface.h for the
// layout map and X360 source addresses. Reconstructed from BURNOUT_X360_ARTIST.XEX.
// ============================================================================

namespace CgsDev
{

// X360 @0x828249C8. Store the transport, asserting it is non-NULL. The asm
// stores r4 into *r3 (offset 0) regardless of the assert outcome.
void DebugGameTalkInterface::Construct(CgsGameTalk::GameTalk* lpGameTalk)
{
    CGS_ASSERT_AT(lpGameTalk != 0, "lpGameTalk", CGS_ARTIST_CGSDEBUGGAMETALKINTERFACE_FILE, 52);
    mpGameTalk = lpGameTalk;
}

// The channel name Prepare registers the message handler on: a `const char*` variable in ARTIST's .data
// (0x82F319F0 -> "DebugSystem"; Prepare lwz-loads it), not a literal.
static const char* KAC_DEBUG_SYSTEM_CHANNEL = "DebugSystem";

// X360 @0x82833E20. ARTIST switches on miStage (cmplwi 1 / blt / beq): stage 0 registers the handler,
// stage 1 falls through, anything else is the "Invalid stage" failure.
bool DebugGameTalkInterface::Prepare()
{
    switch (miStage)
    {
    case 0:
        // The asm stores 0 (r30, the register it also uses for miReserved) before the register call.
        miStage = 0;
        mpGameTalk->RegisterMessageHandler(&DebugGameTalkInterface::GameTalkMsgHandler,
                                           KAC_DEBUG_SYSTEM_CHANNEL);
        break;
    case 1:
        break;
    default:
        CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_CGSDEBUGGAMETALKINTERFACE_FILE, 90);
        return false;
    }

    miReserved = 0;
    miStage = 1;
    return true;
}

// X360 @0x82833D20. Inbound GameTalk message callback.
void DebugGameTalkInterface::GameTalkMsgHandler(EA::GameTalk::GameTalkMessage* lpMessage)
{
    // Only single-key messages are acted on (the @0x82836DC8 accessor is the
    // message's key count -- pinned by BehaviourRenderMetrics' receiver loop).
    if (lpMessage->GetNumKeys() != 1)
    {
        return;
    }

    const char* lpcScript = lpMessage->GetKeyContent("ExecuteScript");
    if (lpcScript == 0)
    {
        return;
    }

    // Run the script through the debug UI's script interface. The automatic DebugInterface holds the
    // DebugManager lock for the call: ARTIST stores the is-automatic flag (stb 1, 0x82833D64) before
    // the inlined ThreadSafeAquire and releases through the destructor (0x82833D8C).
    DebugInterface lInterface;
    lInterface.GetUI().GetScriptInterface().Execute(lpcScript);
}

} // namespace CgsDev
