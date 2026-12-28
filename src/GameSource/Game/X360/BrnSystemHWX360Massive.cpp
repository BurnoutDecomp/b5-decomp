#include <xtl.h>
#include "GameSource/Game/X360/BrnSystemHWX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"      // CgsMemory::HeapMalloc
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // CgsDev::Log / Message
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"             // EA::Thread::GetThreadId / ThreadId
#include "SDKs/Packages/MassiveAd/MassiveAdClient3ClientCore.h" // CMassiveClientCore + SMassiveClientInit
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\X360/BrnSystemHWX360Massive.cpp"
#include "types.hpp"   // std::intptr_t

// ---------------------------------------------------------------------------
// BrnMassive::operator++(System360HWMassive::EPrepareStage&, int) @ 0x823A8958
//
// Postfix increment for the Massive prepare-stage state machine. Advances the
// stage by one and asserts the result has not run past the final stage, then
// returns the pre-increment value (postfix semantics). Mirrors the sibling
// BrnHW::operator++(System360HW::EPrepareStage&, int) @ 0x823A8A18 store-for-
// store; only the enum type and the DONE bound (E_PREPARESTAGE_DONE == 4) differ.
//
// asm: lwz r31,0(r3); addi r11,r31,1; cmpwi cr6,r11,4; stw r11,0(r3);
//      ble cr6,skip  =>  assert fires when result > 4.
// The X360 assert path (BrnSystemHWX360Massive.h:98) is dropped per convention;
// the rodata message is reproduced verbatim.
// ---------------------------------------------------------------------------

namespace BrnMassive
{
    System360HWMassive::EPrepareStage operator++(System360HWMassive::EPrepareStage& leEnumIndex, int)
    {
        System360HWMassive::EPrepareStage leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<System360HWMassive::EPrepareStage>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= System360HWMassive::E_PREPARESTAGE_DONE,
            "leEnumIndex <= System360HWMassive::E_PREPARESTAGE_DONE",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\x360\\BrnSystemHWX360Massive.h", 98 /* ARTIST 0x823A8984 */);

        return leOldEnumIndex;
    }

    // Postfix increment for the Massive release-stage state machine: the same shape as the
    // prepare-stage one above with the release enum and its DONE bound (3).
    System360HWMassive::EReleaseStage operator++(System360HWMassive::EReleaseStage& leEnumIndex, int)
    {
        System360HWMassive::EReleaseStage leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<System360HWMassive::EReleaseStage>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= System360HWMassive::E_RELEASESTAGE_DONE,
            "leEnumIndex <= System360HWMassive::E_RELEASESTAGE_DONE",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\x360\\BrnSystemHWX360Massive.h", 99 /* ARTIST 0x823A89E4 */);
        return leOldEnumIndex;
    }

    // The single Massive heap global (X360 .data spHeapMalloc). Filled by
    // BrnHW::System360HW::PrepareMassiveMemory; consumed by the custom heap hooks below.
    CgsMemory::HeapMalloc* gpMassiveHeapMalloc = 0;
}

namespace
{
    // The "unset" thread-id sentinel: the X360 initialises dword_82F24138 to -1 and
    // records the first thread that allocates through the Massive hook, asserting a
    // second thread never does. Modelled with the EAThread ThreadId (a HANDLE/void*).
    EA::Thread::ThreadId MassiveUnsetThreadId()
    {
        return reinterpret_cast<EA::Thread::ThreadId>(static_cast<intptr_t>(-1));
    }

    // dword_82F24138: the first (and only permitted) Massive-allocating thread.
    EA::Thread::ThreadId gsMassiveAllocThreadId = MassiveUnsetThreadId();

    // The strings the client is started with: five pointers in .data, 0x82F24124..0x82F24137, in front of the thread id
    // (their names are not attested).
    static const char* gpcMassiveSkuName           = "burnout_5_x360_na";
    static const char* gpcMassiveSkuVersion        = "1.0";
    static const char* gpcMassiveThirdPartyID      = "Shawn";
    static const char* gpcMassiveThirdPartyService = "None";
    static const char* gpcMassiveLogCategory       = "Massive Application";

    // XUserGetSigninState == 2 -> the profile is signed in to Xbox LIVE.
    const int KI_XUSER_SIGNIN_LIVE = 2;

    // MassiveAdClient3::CMassiveClientCore::Log level baked into the X360 asm (r3 = 4).
    const int KI_MASSIVE_LOG_LEVEL = 4;

    // CMassiveClientCore::Shutdown timeout baked into the X360 asm (r4 = 0x2710).
    const unsigned int KU_MASSIVE_SHUTDOWN_TIMEOUT_MS = 10000;

    // SMassiveClientInit::mnImpressionFlushInterval the title asks for (ms).
    const unsigned int KU_MASSIVE_IMPRESSION_FLUSH_INTERVAL_MS = 10000;
}

namespace BrnMassive
{
    // ---- System360HWMassive::BurnoutMassiveMalloc @ 0x823AB0F8 ----------------------
    // MassiveAd custom malloc hook: allocate luSize bytes (4-byte aligned) from the
    // shared Massive heap. Asserts the heap is installed and that only one thread ever
    // allocates through the hook, and logs a diagnostic on exhaustion.
    void* System360HWMassive::BurnoutMassiveMalloc(unsigned int luSize)
    {
        CGS_ASSERT_AT(gpMassiveHeapMalloc != 0,
            "spHeapMalloc != NULL", CGS_ARTIST_FILE, 53 /* ARTIST 0x823AB128 */);

        EA::Thread::ThreadId lThreadId = EA::Thread::GetThreadId();
        if (gsMassiveAllocThreadId == MassiveUnsetThreadId())
            gsMassiveAllocThreadId = lThreadId;
        else
            CGS_ASSERT_AT(gsMassiveAllocThreadId == lThreadId,
                "Massive Allocating From Multiple Threads",
                    CGS_ARTIST_FILE, 65 /* ARTIST 0x823AB168 */);


        void* lpResult = gpMassiveHeapMalloc->Malloc(static_cast<s32>(luSize), 4);
        if (lpResult == 0 && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "[Massive] Failed to Alloc " << luSize << " bytes \n";
        }
        return lpResult;
    }

    // ---- System360HWMassive::BurnoutMassiveFree @ 0x823AB1E8 ------------------------
    // MassiveAd custom free hook: return a block to the shared Massive heap.
    void System360HWMassive::BurnoutMassiveFree(void* lpMemory)
    {
        CGS_ASSERT_AT(gpMassiveHeapMalloc != 0,
            "spHeapMalloc != NULL",
                CGS_ARTIST_FILE, 99 /* ARTIST 0x823AB218 */);

        gpMassiveHeapMalloc->Free(lpMemory);
    }

    // ---- System360HWMassive::Prepare @ 0x823AB258 ----------------------------------
    // Single-file prepare state machine. Advances START -> (signin gate) -> install the
    // custom heap hooks -> initialise the MassiveAd client core and enter the ad zone ->
    // DONE. Returns 0 while it cannot yet proceed (no LIVE profile / no Massive heap),
    // 1 once initialised. Cases 3/4 are resume entry points if re-entered mid-sequence.
    int System360HWMassive::Prepare()
    {
        switch (static_cast<int>(mePrepareStage))
        {
            case 0:  // E_PREPARESTAGE_START
                mePrepareStage++;
                // fall through

            case 1:
                // Proceed only once at least one profile is signed in to LIVE.
                if (XUserGetSigninState(0) != KI_XUSER_SIGNIN_LIVE &&
                    XUserGetSigninState(1) != KI_XUSER_SIGNIN_LIVE &&
                    XUserGetSigninState(2) != KI_XUSER_SIGNIN_LIVE &&
                    XUserGetSigninState(3) != KI_XUSER_SIGNIN_LIVE)
                {
                    return 0;
                }
                // fall through

            case 2:
                mePrepareStage = static_cast<EPrepareStage>(2);
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "Setting Massive to use Custom Buffer";

                if (gpMassiveHeapMalloc == 0)
                    return 0;

                MassiveAdClient3::CMassiveClientCore::SetCustomMemoryFunctions(
                    &System360HWMassive::BurnoutMassiveMalloc,
                    &System360HWMassive::BurnoutMassiveFree);
                // fall through

            case 3:
            {
                MassiveAdClient3::SMassiveClientInit lInit;
                memset(&lInit, 0, sizeof(lInit));
                lInit.mpcSkuName                = gpcMassiveSkuName;
                lInit.mpcSkuVersion             = gpcMassiveSkuVersion;
                lInit.mpPublicKey               = 0;
                lInit.mnFlags                   = 0;
                lInit.mnField10                 = 0;
                lInit.mnField14                 = 0;
                lInit.mpcThirdPartyID           = gpcMassiveThirdPartyID;
                lInit.mpcThirdPartyService      = gpcMassiveThirdPartyService;
                lInit.mnImpressionFlushInterval = KU_MASSIVE_IMPRESSION_FLUSH_INTERVAL_MS;

                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "[Massive] Initialising\n";

                CGS_ASSERT_AT(mpClientCore == 0, "Client core not NULL", CGS_ARTIST_FILE, 194);

                mpClientCore = MassiveAdClient3::CMassiveClientCore::Initialize(&lInit);
                CGS_ASSERT_AT(mpClientCore != 0, "Failed to initialise Massive", CGS_ARTIST_FILE, 196);

                MassiveAdClient3::CMassiveClientCore::Instance();
                MassiveAdClient3::CMassiveClientCore::Log(
                    KI_MASSIVE_LOG_LEVEL, gpcMassiveLogCategory, "Successfully Initialized");
                MassiveAdClient3::CMassiveClientCore::Instance();
                MassiveAdClient3::CMassiveClientCore::EnterZone("TEST1");

                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "[Massive] Initialised\n";
                // fall through
            }

            case 4:
                meReleaseStage = E_RELEASESTAGE_START;
                mePrepareStage = E_PREPARESTAGE_DONE;
                return 1;

            default:
                CGS_ASSERT_AT(false, "false", CGS_ARTIST_FILE, 214);
                return 1;
        }
    }

    // ---- System360HWMassive::Release @ 0x823AB4B8 ----------------------------------
    // Release state machine. From START it advances the release stage, then (stages
    // 0..2) exits the ad zone, flushes impressions and shuts the client core down;
    // stage 3 (DONE) is a no-op. Always returns 1.
    int System360HWMassive::Release()
    {
        switch (static_cast<int>(meReleaseStage))
        {
            case 0:  // E_RELEASESTAGE_START
                meReleaseStage++;
                // fall through

            case 1:
            case 2:
            {
                MassiveAdClient3::CMassiveClientCore::ExitZone("TEST1");
                MassiveAdClient3::CMassiveClientCore::FlushImpressions();

                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "[Massive] Shutting Down\n";

                CGS_ASSERT_AT(MassiveAdClient3::CMassiveClientCore::Shutdown(
                               1, KU_MASSIVE_SHUTDOWN_TIMEOUT_MS) != 0,
                    "Failed to Shutdown Massive",
                        CGS_ARTIST_FILE, 260 /* ARTIST 0x823AB560 */);


                mpClientCore = 0;
                break;
            }

            case 3:  // E_RELEASESTAGE_DONE
                break;

            default:
                CGS_ASSERT_AT(false,
                    "false", CGS_ARTIST_FILE, 273 /* ARTIST 0x823AB58C */);
                break;
        }
        return 1;
    }
}

#undef CGS_ARTIST_FILE
