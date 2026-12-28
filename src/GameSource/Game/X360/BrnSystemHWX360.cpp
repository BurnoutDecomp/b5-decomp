#include "GameSource/Game/X360/BrnSystemHWX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log / Message
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h" // AllocatorList
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"     // CgsMemory::HeapMalloc
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\X360/BrnSystemHWX360.cpp"
#define CGS_ARTIST_SYSTEMHW_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\game\\..\\X360\\BrnSystemHWX360.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"  // CgsCore::StrCpy; <string.h> strrchr

// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   BrnHW::operator++(System360HW::EPrepareStage&, int)  @ 0x823A8A18
//   BrnHW::System360HW::Prepare                          @ 0x823AAE10
//   BrnHW::System360HW::Release                          @ 0x823C6C70
//   BrnHW::System360HW::PrepareMassiveMemory             @ 0x823C1290  (BrnSystemHWX360Massive.cpp)
//   BrnHW::System360HW::HasGameBeenRebootedDueToInvite   @ 0x823AB078
//
// The X360 hardware-abstraction object. The header (BrnSystemHWX360.h) is platform-
// specific and absent from the DecFIGS DWARF; the layout and the EPrepareStage bound
// (E_PREPARESTAGE_DONE) are recovered from the asm + assert text.

#include <xtl.h>
#include <float.h>

// _controlfp NewValue/Mask immediates baked into the X360 asm (lis-only loads).
//   _controlfp(0x00020000, 0x00030000)  -> rounding-control field
//   _controlfp(0x01000000, 0x03000000)  -> denormal/precision field
static const unsigned int KU_CONTROLFP_NEWVALUE_A = 0x00020000u;
static const unsigned int KU_CONTROLFP_MASK_A     = 0x00030000u;
static const unsigned int KU_CONTROLFP_NEWVALUE_B = 0x01000000u;
static const unsigned int KU_CONTROLFP_MASK_B     = 0x03000000u;

// XGetLaunchData fills the typed mLaunchData subobject (dwBufferSize literal).
static const unsigned int KU_LAUNCHDATA_SIZE = 0x98u;

// The Massive heap allocator carved from the game-data bank registry. In the X360 it is
// a single .data global (spHeapMalloc) shared between this prepare path and the Massive
// custom heap hooks (System360HWMassive::BurnoutMassiveMalloc/Free); it is therefore
// defined once in the Massive TU (BrnSystemHWX360Massive.cpp) and declared in
// BrnSystemHWX360.h as BrnMassive::gpMassiveHeapMalloc. The bank id 0x3F is the cmpwi/li
// immediate in PrepareMassiveMemory.
static const s32 KI_MASSIVE_HEAP_BANK_ID = 0x3F;

namespace BrnHW
{
    // ---- BrnHW::System360HW::Prepare @ 0x823AAE10 ----------------------------------
    // First call (stage START): set the FPU control word, snapshot the launch command
    // line into the object, load the launch data, advance the prepare stage and reset
    // the release stage. Second call (stage DONE): no-op. Any other stage: assert.
    bool System360HW::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
        {
            _controlfp(KU_CONTROLFP_NEWVALUE_A, KU_CONTROLFP_MASK_A);
            _controlfp(KU_CONTROLFP_NEWVALUE_B, KU_CONTROLFP_MASK_B);

            const char* lpcCommandLine = GetCommandLineA() + 1;
            // ARTIST 0x823AAE80..0x823AAFF8 is CgsCore::StrCpy inlined: its streamed length assertion
            // (CgsStringUtils.h:65, the length measured before the message as at 0x823AAF1C) and the
            // copy. The assertion written out here instead made the XDK call the StrStream
            // constructor and the literal inserts that ARTIST inlines (D12, asserts lane), and the
            // helper is what the baked file/line names.

            CgsCore::StrCpy(macCommandLine, sizeof(macCommandLine), lpcCommandLine);
            *strrchr(macCommandLine, '"') = 0;
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint
                    << " ******************************************** COMMAND LINE = "
                    << macCommandLine
                    << " *****************************************\n";
            }

            XGetLaunchData(&mLaunchData, KU_LAUNCHDATA_SIZE);
            mePrepareStage++;
        }
        case E_PREPARESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_START;
            return true;
        default:
            CGS_ASSERT_AT(false, "false", CGS_ARTIST_FILE, 119);
            return true;
        }
    }

    // ---- postfix increment for the single-step prepare state machine ---------------
    // It advances the stage by one and asserts the result has not run past the final
    // stage, then returns the pre-increment value (postfix semantics).
    System360HW::EPrepareStage operator++(System360HW::EPrepareStage& leEnumIndex, int)
    {
        System360HW::EPrepareStage leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<System360HW::EPrepareStage>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= System360HW::E_PREPARESTAGE_DONE,
            "leEnumIndex <= System360HW::E_PREPARESTAGE_DONE",
                CGS_ARTIST_SYSTEMHW_HEADER, 132 /* ARTIST 0x823A8A44 */);

        return leOldEnumIndex;
    }

    // ---- BrnHW::System360HW::Release @ 0x823C6C70 ----------------------------------
    // Stage START: release the Massive sub-system and advance the release stage.
    // Stage DONE: no-op. Any other stage: assert.
    bool System360HW::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
            mMassive.Release();
            meReleaseStage++;
            break;
        case E_RELEASESTAGE_DONE:
            break;
        default:
            CGS_ASSERT_AT(false, "false", CGS_ARTIST_FILE, 160);
            break;
        }
        return true;
    }

    // ARTIST 0x823A8A78 is the postfix increment for the separate release stage.
    System360HW::EReleaseStage operator++(System360HW::EReleaseStage& leEnumIndex, int)
    {
        System360HW::EReleaseStage leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<System360HW::EReleaseStage>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= System360HW::E_RELEASESTAGE_DONE,
            "leEnumIndex <= System360HW::E_RELEASESTAGE_DONE",
                CGS_ARTIST_SYSTEMHW_HEADER, 133);

        return leOldEnumIndex;
    }

    // ---- BrnHW::System360HW::PrepareMassiveMemory @ 0x823C1290 ----------------------
    // (BrnSystemHWX360Massive.cpp) Carve the Massive heap allocator out of the
    // game-data bank registry (bank id 0x3F) and stash it in spHeapMalloc.
    // The real this receiver is unused; the list remains the second native GPR.
    bool System360HW::PrepareMassiveMemory(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList)
    {
        BrnMassive::gpMassiveHeapMalloc = lpAllocatorList->GetHeapAllocator(KI_MASSIVE_HEAP_BANK_ID);
        if (!BrnMassive::gpMassiveHeapMalloc)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("spHeapMalloc != NULL",
                CGS_ASSERT_LOCATION("..\\..\\..\\GameSource\\X360/BrnSystemHWX360Massive.cpp", 309));
            CgsDev::Assert::EndAssert();
        }
        return true;
    }

    // ---- BrnHW::System360HW::HasGameBeenRebootedDueToInvite @ 0x823AB078 -----------
    // True only when both launch-data flags are set, the snapshot user is still signed
    // in, and the live profile name matches the snapshot taken at launch.
    bool System360HW::HasGameBeenRebootedDueToInvite()
    {
        if (mLaunchData.mbIsLocalUserChange != 0 && mLaunchData.macSessionID[0] != '\0' &&
            XUserGetSigninState(mLaunchData.mdwUserIndex) != eXUserSigninState_NotSignedIn)
        {
            char lacLiveName[sizeof(mLaunchData.macUserName)];
            XUserGetName(mLaunchData.mdwUserIndex, lacLiveName, sizeof(lacLiveName));
            if (_strnicmp(lacLiveName, mLaunchData.macUserName, sizeof(lacLiveName)) == 0)
                return true;
        }
        return false;
    }
}

#undef CGS_ARTIST_FILE
