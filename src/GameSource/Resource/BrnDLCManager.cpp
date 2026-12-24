#include "GameSource/Resource/BrnDLCManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT + Begin/Fire/EndAssert
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (GetPackage runtime-streamed assert)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // message filter and debug stream
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"      // CgsDev::DebugInterface
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugManager.h"             // CgsDev::DebugManager::ActivateComponent
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h" // CgsDev::Debug2DImmediateRender, RGBA
#include <xtl.h>     // GetFileAttributesA
#include <cstddef>   // offsetof
#include <cstring>   // memset
#include <cstdio>    // sscanf
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Resource/BrnDLCManager.h"
#define CGS_ARTIST_DLCDEBUGCOMPONENT_FILE "..\\..\\..\\GameSource\\Resource/BrnDLCDebugComponent.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnResource::DLCBeatTheTeamGame::SetEnabledState           @ 0x82472CA8 (caller: BrnGui::BootLegal::Update)
//   BrnResource::DLCFeatureAvailability::Construct             @ 0x82662C48
//   BrnResource::DLCFeatureAvailability::GetPackMask           @ 0x82661628
//   BrnResource::DLCFeatureAvailability::SetPackAvailabilityState @ 0x826616A0
//
// Construct owns feature-state/queue initialization. Prepare starts the original
// worker in BrnDLCManagerMonitor.cpp and uses the native async-file providers.
#define CGS_ARTIST_BRNDLCMANAGER_FILE "..\\..\\..\\GameSource\\Resource/BrnDLCManager.cpp"
// The shared debug-HUD text helper (a global function, bodied in CgsDebug2DImmediateRender.cpp).
#define CGS_ARTIST_CGSSTRINGUTILS_FILE "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h"
static const char KAC_ARTIST_ASSERT_FILE[] = "..\\..\\..\\GameSource\\Resource/BrnDLCManager.h";

namespace BrnResource
{
    // ARTIST 0x826659E8: initialize the one shared table before the receiver queue
    // and manager state. No package discovery or monitor startup occurs here.
    void DLCManager::Construct()
    {
        g_DLCFeatureAvailability.Construct();
        mMonitorReceiverQueue.Construct();

        mePrepareStage = E_PREPARE_START;
        meReleaseStage = E_RELEASE_START;
        muPackageCount = 0;
        miCurrentPackage = 0;
        mbDLCMonitorThreadStarted = false;
        muMonitorPackageCount = 0;
    }

    // ARTIST 0x8266AF50. The allocator argument is not read by this X360 body. DWARF's Prepare (BrnDLCManager.cpp:64) is
    // the PS3 stub with lpAllocatorList only, so every other local here is X360-only and named from ARTIST's own body
    // (its types from the compares: cmplwi 1 at 0x8266BBE4 and cmplwi 5 at 0x8266BC98 make the enable value and the pack
    // index unsigned).
    // Each completed operation falls through immediately; a pending operation,
    // failed package, or an empty list returns false at the original stage.
    bool DLCManager::Prepare(GameDataIO::AllocatorList* lpAllocatorList)
    {
        (void)lpAllocatorList;
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
            mePrepareStage = E_PREPARE_START;
            // Fall through.
        case E_PREPARE_START_MONITOR:
            mePrepareStage = E_PREPARE_START_MONITOR;
            StartDLCMonitor();
            // Fall through.
        case E_PREPARE_WAIT_MONITOR:
        {
            muPackageCount = 0;
            mePrepareStage = E_PREPARE_WAIT_MONITOR;
            if (mDLCMonitorThread.GetStatus() == EA::Thread::Thread::kStatusRunning)
                return false;

            mbDLCMonitorThreadStarted = false;
            for (s32 liIndex = 0; liIndex < muMonitorPackageCount; ++liIndex)
            {
                CgsCore::SPrintf(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath),
                                 "p_hdd:/dlc%d/DATA", liIndex);
                maPackages[muPackageCount].miPriority = 1;
                maPackages[muPackageCount].miVersion = 0;
                maPackages[muPackageCount++].muOpaqueTail = 0;
            }

            // Prefix and name of each optional disc folder: ARTIST expands CgsCore::StrCpy (:65) and StrCat (:75)
            // at every branch (the :75 text 0x82001E18 and the :65 path 0x82001DA4, four copies) and reloads the package
            // count for each store, so the fields are written through maPackages[muPackageCount] one by one.
            char lacPrefix[256];
            CgsCore::StrCpy(lacPrefix, sizeof(lacPrefix), "p_hdd:/d/");
            char lacPath[256];
            CgsCore::SPrintf(lacPath, sizeof(lacPath), "D:\\%s", "DLC0");
            if (GetFileAttributesA(lacPath) != static_cast<DWORD>(-1))
            {
                CgsCore::StrCpy(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), lacPrefix);
                CgsCore::StrCat(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), "DLC0");
                maPackages[muPackageCount].miPriority = 100;
                maPackages[muPackageCount].miVersion = 0;
                maPackages[muPackageCount++].muOpaqueTail = 0;
            }
            CgsCore::SPrintf(lacPath, sizeof(lacPath), "D:\\%s", "DLC1");
            if (GetFileAttributesA(lacPath) != static_cast<DWORD>(-1))
            {
                CgsCore::StrCpy(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), lacPrefix);
                CgsCore::StrCat(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), "DLC1");
                maPackages[muPackageCount].miPriority = 100;
                maPackages[muPackageCount].miVersion = 0;
                maPackages[muPackageCount++].muOpaqueTail = 0;
            }
            CgsCore::SPrintf(lacPath, sizeof(lacPath), "D:\\%s", "DLC2");
            if (GetFileAttributesA(lacPath) != static_cast<DWORD>(-1))
            {
                CgsCore::StrCpy(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), lacPrefix);
                CgsCore::StrCat(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), "DLC2");
                maPackages[muPackageCount].miPriority = 100;
                maPackages[muPackageCount].miVersion = 0;
                maPackages[muPackageCount++].muOpaqueTail = 0;
            }
            CgsCore::SPrintf(lacPath, sizeof(lacPath), "D:\\%s", "DLC3");
            if (GetFileAttributesA(lacPath) != static_cast<DWORD>(-1))
            {
                CgsCore::StrCpy(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), lacPrefix);
                CgsCore::StrCat(maPackages[muPackageCount].mPath, sizeof(maPackages[muPackageCount].mPath), "DLC3");
                maPackages[muPackageCount].miPriority = 100;
                maPackages[muPackageCount].miVersion = 0;
                maPackages[muPackageCount++].muOpaqueTail = 0;
            }

            miCurrentPackage = 0;
            if (!muPackageCount)
            {
                mePrepareStage = E_PREPARE_DONE;
                return false;
            }
            // Fall through to open the first version file.
        }
        case E_PREPARE_OPEN_VERSION:
        {
            char lacFileName[128];
            mePrepareStage = E_PREPARE_OPEN_VERSION;
            CgsCore::SPrintf(lacFileName, sizeof(lacFileName), "%s/VERSION.TXT",
                             maPackages[miCurrentPackage].mPath);
            mVersionFileOp.Open(lacFileName, 1, 0);
            // Fall through.
        }
        case E_PREPARE_WAIT_OPEN:
            mePrepareStage = E_PREPARE_WAIT_OPEN;
            if (!mVersionFileOp.IsDone())
                return false;
            mVersionFileOp.Wait();
            if (mVersionFileOp.GetLastOperationResult())
            {
                DLCVersionCheckFailed();
                return false;
            }
            std::memset(macVersionText, 0, sizeof(macVersionText));
            mVersionFileOp.Read(mVersionFileOp.GetLastOperationHandle(), 0,
                                macVersionText, sizeof(macVersionText), 0);
            // Fall through.
        case E_PREPARE_WAIT_READ:
            mePrepareStage = E_PREPARE_WAIT_READ;
            if (!mVersionFileOp.IsDone())
                return false;
            mVersionFileOp.Wait();
            if (mVersionFileOp.GetLastOperationResult())
            {
                DLCVersionCheckFailed();
                return false;
            }
            mVersionFileOp.Close(mVersionFileOp.GetLastOperationHandle(), 0);
            // Fall through.
        case E_PREPARE_WAIT_CLOSE:
            mePrepareStage = E_PREPARE_WAIT_CLOSE;
            if (!mVersionFileOp.IsDone())
                return false;
            mVersionFileOp.Wait();
            if (mVersionFileOp.GetLastOperationResult())
            {
                DLCVersionCheckFailed();
                return false;
            }
            // Fall through.
        case E_PREPARE_PARSE_VERSION:
        {
            s32 liVersion = 0;
            // No DWARF (X360-only manager): ARTIST tests the second sscanf value and the pack index with unsigned
            // compares (cmplwi 1 at 0x8266BBE4, cmplwi 5 at 0x8266BC98), so both are unsigned here.
            u32 luEnabled = 0;
            mePrepareStage = E_PREPARE_PARSE_VERSION;
            std::sscanf(macVersionText, "%d\n%d", &liVersion, &luEnabled);
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "\nDLC PATCH: version file contents\n";
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "  version : " << static_cast<u32>(liVersion) << "\n";
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "  enabled : " << luEnabled << "\n";

            if (luEnabled != 1)
            {
                DLCVersionCheckFailed();
                return false;
            }
            u32 luValidationMask = 0;
            for (u32 luPack = 0; luPack < E_DLC_DATA_PACK_COUNT; ++luPack)
            {
                const u32 luPackMask = g_DLCFeatureAvailability.GetPackMask(luPack);
                if ((luPackMask & static_cast<u32>(liVersion)) == luPackMask)
                {
                    g_DLCFeatureAvailability.SetPackAvailabilityState(luPack, true);
                    luValidationMask |= luPackMask;
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "  found pack : " << luPackMask << "\n";
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                        *CgsDev::Log::gpDebugPrint << "  liValidationMask : " << luValidationMask << "\n";
                }
            }
            if (luValidationMask != static_cast<u32>(liVersion))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("invlaid package mask in version.txt",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_BRNDLCMANAGER_FILE, 495));
                CgsDev::Assert::EndAssert();
            }
            maPackages[miCurrentPackage].miPriority = static_cast<s32>(
                static_cast<u32>(maPackages[miCurrentPackage].miPriority)
                + static_cast<u32>(liVersion));
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "\nDLC PATCH: enabled\n";
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                const char* lpcPath = maPackages[miCurrentPackage].mPath;
                *CgsDev::Log::gpDebugPrint << "  path : " << lpcPath << "\n";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                const s32 liPriority = maPackages[miCurrentPackage].miPriority;
                *CgsDev::Log::gpDebugPrint << "  priority : " << liPriority << "\n";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                const s32 liPackageVersion = maPackages[miCurrentPackage].miVersion;
                *CgsDev::Log::gpDebugPrint << "  version : " << liPackageVersion << "\n";
            }
            // Fall through.
        }
        case E_PREPARE_NEXT_PACKAGE:
            mePrepareStage = E_PREPARE_NEXT_PACKAGE;
            ++miCurrentPackage;
            if (miCurrentPackage < muPackageCount)
            {
                mePrepareStage = E_PREPARE_OPEN_VERSION;
                return false;
            }
            // Fall through.
        case E_PREPARE_DONE:
            mePrepareStage = E_PREPARE_DONE;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid stage",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNDLCMANAGER_FILE, 605));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }

    // Never called -- pins the asm-attested member offsets of DLCFeatureAvailability.
    void DLCFeatureAvailability::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(DLCFeatureAvailability, mBeatTheTeamGame) == 0x00), "game @ +0x00");
        CGS_STATIC_ASSERT((sizeof(DLCBeatTheTeamGame) == 2), "ARTIST game flags");
        CGS_STATIC_ASSERT((offsetof(DLCFeatureAvailability, muAvailabilityMask) == 0x04), "mask @ +0x04");
        CGS_STATIC_ASSERT((offsetof(DLCFeatureAvailability, mauPackMask)        == 0x08), "pack masks @ +0x08");
        CGS_STATIC_ASSERT((offsetof(DLCFeatureAvailability, maePackForFeature)  == 0x1C), "feature pack @ +0x1C");
        CGS_STATIC_ASSERT((offsetof(DLCFeatureAvailability, mabFeatureEnabled)  == 0x80), "feature flags @ +0x80");
    }

    // X360 0x82662C48 (store-for-store). Clears the availability mask and the feature table,
    // then writes the default per-pack bit masks {1,2,4,8,16}, the default per-feature required-pack
    // indices, and marks every feature enabled. Every constant below is a baked immediate store.
    void DLCFeatureAvailability::Construct()
    {
        muAvailabilityMask = 0;                 // stw r30(0), 4(r31)

        // memset(this + 0x1C, 0, 100): zero the 25-dword feature-pack table.
        std::memset(maePackForFeature, 0, sizeof(maePackForFeature));

        // The +0x80 bool block is zeroed by a 6-dword + 1-byte loop, then set to 1 below.
        std::memset(mabFeatureEnabled, 0, sizeof(mabFeatureEnabled));

        mBeatTheTeamGame.mbIsAvailable = true;                   // stb r11(1), 0(r31)
        mBeatTheTeamGame.mbIsEnabled = false;                    // stb r30(0), 1(r31)

        // Per-feature required-pack indices (stw immediates @ +0x1C..+0x7C).
        maePackForFeature[0]  = 0;
        maePackForFeature[1]  = 3;
        maePackForFeature[2]  = 1;
        maePackForFeature[3]  = 3;
        maePackForFeature[4]  = 3;
        maePackForFeature[5]  = 3;
        maePackForFeature[6]  = 4;
        maePackForFeature[7]  = 4;
        maePackForFeature[8]  = 3;
        maePackForFeature[9]  = 0;
        maePackForFeature[10] = 0;
        maePackForFeature[11] = 0;
        maePackForFeature[12] = 1;
        maePackForFeature[13] = 1;
        maePackForFeature[14] = 2;
        maePackForFeature[15] = 2;
        maePackForFeature[16] = 2;
        maePackForFeature[17] = 3;
        maePackForFeature[18] = 3;
        maePackForFeature[19] = 0;
        maePackForFeature[20] = 1;
        maePackForFeature[21] = 1;
        maePackForFeature[22] = 0;
        maePackForFeature[23] = 0;
        maePackForFeature[24] = 3;

        // Every feature defaults to enabled (stb r11(1), 0x80..0x98).
        mabFeatureEnabled[0]  = true;
        mabFeatureEnabled[1]  = true;
        mabFeatureEnabled[2]  = true;
        mabFeatureEnabled[3]  = true;
        mabFeatureEnabled[4]  = true;
        mabFeatureEnabled[5]  = true;
        mabFeatureEnabled[6]  = true;
        mabFeatureEnabled[7]  = true;
        mabFeatureEnabled[8]  = true;
        mabFeatureEnabled[9]  = true;
        mabFeatureEnabled[10] = true;
        mabFeatureEnabled[11] = true;
        mabFeatureEnabled[12] = true;
        mabFeatureEnabled[13] = true;
        mabFeatureEnabled[14] = true;
        mabFeatureEnabled[15] = true;
        mabFeatureEnabled[16] = true;
        mabFeatureEnabled[17] = true;
        mabFeatureEnabled[18] = true;
        mabFeatureEnabled[19] = true;
        mabFeatureEnabled[20] = true;
        mabFeatureEnabled[21] = true;
        mabFeatureEnabled[22] = true;
        mabFeatureEnabled[23] = true;
        mabFeatureEnabled[24] = true;

        // Per-pack contribution masks (stw immediates @ +0x08..+0x18).
        mauPackMask[0] = 1;
        mauPackMask[1] = 2;
        mauPackMask[2] = 4;
        mauPackMask[3] = 8;
        mauPackMask[4] = 16;
    }

    // X360 0x82661628. Returns the bit the given data pack contributes to the availability
    // mask: mauPackMask[liPack]. The asm indexes *(this + 4*(lPack+2)), i.e. mauPackMask at +0x08.
    u32 DLCFeatureAvailability::GetPackMask(s32 liPack) const
    {
        CGS_ASSERT_AT(liPack >= E_DLC_DATA_PACK_START,
            "lPack >= E_DLC_DATA_PACK_START", KAC_ARTIST_ASSERT_FILE, 351 /* ARTIST 0x82661654 */);

        CGS_ASSERT_AT(liPack < E_DLC_DATA_PACK_COUNT,
            "lPack < E_DLC_DATA_PACK_COUNT", KAC_ARTIST_ASSERT_FILE, 352 /* ARTIST 0x82661678 */);


        return mauPackMask[liPack];
    }

    // X360 0x826616A0. When lbAvailable, OR the pack's bit into the running mask. Otherwise the asm
    // computes (mask == 0) via cntlzw/extrwi and ANDs the running mask with that 0-or-1 boolean -- so
    // clearing any real (non-zero-mask) pack zeroes the whole availability mask. Reproduced faithfully.
    void DLCFeatureAvailability::SetPackAvailabilityState(s32 liPack, bool lbAvailable)
    {
        CGS_ASSERT_AT(liPack >= E_DLC_DATA_PACK_START, "lPack >= E_DLC_DATA_PACK_START", CGS_ARTIST_FILE, 362);
        CGS_ASSERT_AT(liPack < E_DLC_DATA_PACK_COUNT,  "lPack < E_DLC_DATA_PACK_COUNT", CGS_ARTIST_FILE, 363);

        // ARTIST 0x8266171C / 0x82661734 calls GetPackMask once in each arm (the flag is tested first).
        if (lbAvailable)
        {
            muAvailabilityMask |= GetPackMask(liPack);
        }
        else
        {
            muAvailabilityMask &= (GetPackMask(liPack) == 0u);
        }
    }
    // X360 0x82472CA8 (store-for-store). Writes mbIsEnabled (@+0x01) unconditionally, then --
    // only when enabling -- asserts that the content is actually available: the invariant is
    // "you may not enable a Beat The Team game that is not available". The X360 stores the flag
    // first (stb r4, 1(r3)) and the assert is non-fatal (it logs and returns the object).
    void DLCBeatTheTeamGame::SetEnabledState(bool lbEnabled)
    {
        mbIsEnabled = lbEnabled;

        if (lbEnabled && !mbIsAvailable)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("!(mbIsEnabled && !mbIsAvailable)",
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 405));
            CgsDev::Assert::EndAssert();
        }
    }

    // =============================================================================================
    // DLCDebugComponent
    // =============================================================================================

    // The file-scope downloadable-content availability table the debug component drives. In the X360
    // image its base is byte_82FFA7F0; Update / RenderHUD / OnActivate all reach it
    // directly (the asm hard-codes its address). The online leaderboard code reads it too, so it has
    // external linkage (declared in the header).
    DLCFeatureAvailability g_DLCFeatureAvailability;


    // Never called -- pins the asm-attested member offsets of DLCDebugComponent. The console offsets
    // inside the byte/bool fields reproduce on the host; the PackDetail record's pointer field is 4
    // bytes on the 32-bit console and 8 on the 64-bit host, so the record is 12 bytes only on console --
    // every access is BY NAME, so the host stride difference is benign and is NOT asserted here.
    void DLCDebugComponent::_AssertDebugLayout()
    {
        CGS_STATIC_ASSERT((offsetof(PackDetail, mbAvailable)   == 0x00), "pack avail @ +0x00");
        CGS_STATIC_ASSERT((offsetof(PackDetail, mbLastApplied) == 0x01), "pack last @ +0x01");
    }

    // X360 0x826627F8 (store-for-store). The leading folded BaseCollisionGenerator::Destruct(this) is the
    // trivial base CgsDev::DebugComponent::Construct the X360 image coalesces onto one address. Then the
    // 25-entry feature-name table is zeroed (memset 100 bytes @ +0xC) and filled with the debug labels.
    // Every string below is a baked .rdata literal (stw aFeatures.../aCars.../aGameModes...).
    void DLCDebugComponent::Construct()
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x82662808 (folded at 0x8284CB38)

        std::memset(mapcFeatureNames, 0, sizeof(mapcFeatureNames));   // memset(this+0xC, 0, 100)

        // ARTIST's store order (0x82662894..0x82662938): the labels in their baked-literal order.
        mapcFeatureNames[0]  = "Features - Freeburn Challenges";            // a1[3]  +0x0C
        mapcFeatureNames[1]  = "Features - Specific Freeburn Challenges";   // a1[4]  +0x10
        mapcFeatureNames[2]  = "Features - Marked man and payback";         // a1[5]  +0x14
        mapcFeatureNames[3]  = "Features - Burning Routes";                 // a1[6]  +0x18
        mapcFeatureNames[4]  = "Features - Playground events";              // a1[7]  +0x1C
        mapcFeatureNames[6]  = "Features - Collectable Filter";             // a1[9]  +0x24
        mapcFeatureNames[7]  = "Features - Picture paradise mod";           // a1[10] +0x28
        mapcFeatureNames[8]  = "Features - jumps stunts smashes";           // a1[11] +0x2C
        mapcFeatureNames[5]  = "Features - new road rules";                 // a1[8]  +0x20
        mapcFeatureNames[19] = "Game Modes - Online stunt run";            // a1[22] +0x58
        mapcFeatureNames[20] = "Game Modes - Online road rage";            // a1[23] +0x5C
        mapcFeatureNames[21] = "Game Modes - Online Burning home run";     // a1[24] +0x60
        mapcFeatureNames[22] = "Leaderboards - burning route";             // a1[25] +0x64
        mapcFeatureNames[23] = "Leaderboards - Stunt run";                 // a1[26] +0x68
        mapcFeatureNames[9]  = "Cars - MONTGOMERY_HAWKER";                  // a1[12] +0x30
        mapcFeatureNames[10] = "Cars - SUPER_CAR";                          // a1[13] +0x34
        mapcFeatureNames[11] = "Cars - DIRT_KING";                          // a1[14] +0x38
        mapcFeatureNames[12] = "Cars - CRASH_TEST";                         // a1[15] +0x3C
        mapcFeatureNames[13] = "Cars - HUMMER";                             // a1[16] +0x40
        mapcFeatureNames[14] = "Cars - NEW_AGGRESSION";                     // a1[17] +0x44
        mapcFeatureNames[15] = "Cars - NEW_STUNT";                          // a1[18] +0x48
        mapcFeatureNames[16] = "Cars - NEW_SPEED";                          // a1[19] +0x4C
        mapcFeatureNames[17] = "Cars - HOT_ROD";                            // a1[20] +0x50
        mapcFeatureNames[18] = "Cars - DRAGSTER";                           // a1[21] +0x54
    }

    // X360 0x82662948. For each of the 5 data-pack records, latch the target availability byte: when it
    // differs from the last applied value, copy it forward and push the new state into the file-scope
    // DLCFeatureAvailability (SetPackAvailabilityState(pack index, new availability)). The leading folded
    // base call (BaseCollisionGenerator::Destruct == trivial base prep) is a no-op here.
    void DLCDebugComponent::Update()
    {
        CgsDev::DebugComponent::Update();   // ARTIST 0x82662958 (the trivial base body, folded at 0x8284CB38)

        // +0x70 .. +0xAC, stride 12: ARTIST walks a record pointer against the end address (cmplw r31, r29 with
        // `addi r29,r30,0xac`). No DWARF covers DLCDebugComponent (the DLC dump holds DLCManager only), so the local
        // list cannot be checked; the pointer walk and the `lbChanged` bool are ARTIST's shape: the same loop with
        // an index (`maPackDetails[liPack]`) compiles to a counter loop (0x82662964 compares two addresses) and drops
        // the function from exact to 50.8, and `lbChanged` is the bool ARTIST materialises (`li r10,1 / li r10,0 /
        // clrlwi r11,r10,24 / cmplwi r11,0`, 0x82662988..0x8266299C).
        for (PackDetail* lpPack = &maPackDetails[0]; lpPack < &maPackDetails[E_DLC_DATA_PACK_COUNT]; ++lpPack)
        {
            bool lbChanged;
            // Operand order as ARTIST's `cmplw r9,r10` (r9 = byte +0, r10 = byte +1, 0x82662980): the swapped
            // `mbLastApplied != mbAvailable` compiles to `cmplw r10,r9` (87.5), so the order is evidence, not a flip.
            if (lpPack->mbAvailable != lpPack->mbLastApplied)
            {
                lbChanged            = true;
                lpPack->mbLastApplied = lpPack->mbAvailable;   // stb r11, 1(r31)
            }
            else
            {
                lbChanged = false;   // ARTIST 0x82662994: the zero is the else arm's
            }

            if (lbChanged)
            {
                g_DLCFeatureAvailability.SetPackAvailabilityState(lpPack->miPackIndex, lpPack->mbLastApplied);
            }
        }
    }

    // X360 0x826629C8. Early-out unless the file-scope Beat The Team game's enabled flag (the byte at
    // its +0x01, byte_82FFA7F1) is set; when set, draw the "Beat the team mode" HUD label. The float
    // literals are baked .rdata: X=700.0 (flt_8205820C), Y=40.0 (flt_82004D0C, asm-confirmed in
    // BrnStuntManager), scale=16.0 (flt_82004000); the colour is the packed 0xFFFFFFC8 (li r8,-0x38).
    void DLCDebugComponent::RenderHUD(CgsDev::Debug2DImmediateRender* lpRender)
    {
        if (g_DLCFeatureAvailability.mBeatTheTeamGame.IsEnabled())   // byte_82FFA7F1
        {
            lpRender->DrawText("Beat the team mode", 700.0f, 40.0f, 16.0f, rw::RGBA(200, 255, 255, 255));
        }
    }

    // ARTIST 0x827DD210 returns the literal at 0x8207C1EC: bytes 44 4C 43 00 ("DLC").
    const char* DLCDebugComponent::GetName() const
    {
        return "DLC";
    }

    // X360 0x82662A10. Acquire a stack-scoped automatic debug interface (its ctor enters the debug
    // critical section and grabs the DebugManager singleton; GetDebugManager asserts it is non-null),
    // then activate this component in the debug menu. The interface's automatic-release semantics drop
    // the lock on scope exit (X360: the trailing `if (mbIsAutomaticClass) ThreadSafeRelease`).
    void DLCDebugComponent::OnRegister()
    {
        CgsDev::DebugInterface lDebugInterface;
        lDebugInterface.GetDebugManager().ActivateComponent(this);
    }

    // X360 0x82662B40. Register the 5 named data packs, then register each of the 25 features' enabled
    // flags (the file-scope DLCFeatureAvailability's per-feature mabFeatureEnabled[i]) as a bool debug
    // variable. The variable name is "<pack name>/<...> Entitlement" (CgsCore::SPrintf into a 127-byte
    // buffer) and the menu group is the feature's debug name (mapcFeatureNames[i]). The leading folded
    // base call is a no-op here.
    void DLCDebugComponent::RegisterPackDetails(const char* lpcPackName, s32 liPackIndex)
    {
        CGS_ASSERT_AT(lpcPackName != 0, "lacPackname!=0", CGS_ARTIST_DLCDEBUGCOMPONENT_FILE, 138);

        PackDetail& lPack = maPackDetails[liPackIndex];
        lPack.mpcPackName = lpcPackName;
        lPack.miPackIndex = liPackIndex;

        const bool lbAvailable = (g_DLCFeatureAvailability.muAvailabilityMask & g_DLCFeatureAvailability.mauPackMask[liPackIndex])
                                 == g_DLCFeatureAvailability.mauPackMask[liPackIndex];
        lPack.mbLastApplied = lbAvailable;
        lPack.mbAvailable   = lbAvailable;

        RegisterVariable(&lPack.mbAvailable, lpcPackName, "Enabled");
    }

    void DLCDebugComponent::OnActivate()
    {
        // ARTIST 0x82662B4C / 0x82662B60 terminates the label buffer first, before any RegisterPackDetails call.
        char lacEntitlement[128];
        lacEntitlement[127] = 0;

        RegisterPackDetails("friends Pack",       0);
        RegisterPackDetails("rivalry Pack",       1);
        RegisterPackDetails("car Pack",           2);
        RegisterPackDetails("world Pack",         3);
        RegisterPackDetails("insider guide Pack", 4);

        for (u32 luFeature = 0; luFeature < KU_DLC_FEATURE_COUNT; ++luFeature)
        {
            // The feature's required data pack selects which pack-detail record names the entitlement; the record is
            // copied by value (ARTIST 0x82662BF0..0x82662C08: three words to the stack).
            const PackDetail lPack = maPackDetails[g_DLCFeatureAvailability.maePackForFeature[luFeature]];  // dword_82FFA80C[i]

            // FLAG: the X360 SPrintf("%s/%s Entitlement", ...) spills two pointer args -- the pack name
            // (record +0x04) is the only attested char* field; the second %s arg is the same record's
            // name (RegisterPackDetails, an external TU, owns the record's string population, so the
            // exact second field is non-load-bearing for the gate). Reproduced as pack name / pack name.
            CgsCore::SPrintf(lacEntitlement, 127, "%s/%s Entitlement", lPack.mpcPackName, lPack.mpcPackName);

            RegisterVariable(&g_DLCFeatureAvailability.mabFeatureEnabled[luFeature],   // byte_82FFA870[i]
                             lacEntitlement, mapcFeatureNames[luFeature]);
        }
    }

    // X360 0x82661550. Bounds-checked access into the inline DLC package array: asserts the index
    // is in [0, muPackageCount) and returns &maPackages[liPackage] (array base == the object, so
    // the asm computes 76*index + this). The X360 formats the assert message at runtime by
    // streaming the index between the two baked literals "Package " and " is out of range\n"
    // through a CgsDev::StrStream, then fires the Begin/Fire/End triad -- the message embeds the
    // index so it CANNOT collapse to CGS_ASSERT (mirrors CgsMemoryMap::GetBank).
    DLCManager::DLCPackage* DLCManager::GetPackage(s32 liPackage)
    {
        if (liPackage < 0 || liPackage >= static_cast<s32>(muPackageCount))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Package " << liPackage << " is out of range\n";
            CgsDev::Assert::FireAssert(
                CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
                332)); // ARTIST 0x8266160C
            CgsDev::Assert::EndAssert();
        }

        return &maPackages[liPackage];   // mulli r11,liPackage,0x4C; add r3,r11,this
    }

    // ARTIST 0x82662DA0
    bool DLCManager::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASE_START:
            meReleaseStage = E_RELEASE_START;
            // Fall through to mark the release complete.
        case E_RELEASE_DONE:
            meReleaseStage = E_RELEASE_DONE;
            return true;

        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid stage", CGS_ASSERT_LOCATION(CGS_ARTIST_BRNDLCMANAGER_FILE, 642));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }

    // X360 0x82662E18. The version check for the current DLC package failed: shift-remove that
    // package from the inline package array, decrement the package count, then set the monitor
    // stage. The removal is a memmove of the (count - current - 1) trailing records down one slot
    // (stride 76). The trailing stage store is 3 when the (now shorter) list still has a package at
    // miCurrentPackage (miCurrentPackage < new count) and 9 otherwise (list exhausted).
    // Prepare reads mePrepareStage to continue processing.
    void DLCManager::DLCVersionCheckFailed()
    {
        const s32 liCurrent  = miCurrentPackage;                 // lwz r11, 0x624(r31)
        const s32 liTrailing = muPackageCount - liCurrent - 1;   // lwz 0x620; subf; addi -1

        if (liTrailing > 0)   // cmpwi cr6, r10, 0 / ble skips the memmove
        {
            std::memmove(&maPackages[liCurrent],
                         &maPackages[liCurrent + 1],
                         static_cast<size_t>(liTrailing) * sizeof(DLCPackage));   // 76*current, +76, 76*trailing
        }

        const s32 liNewCount = muPackageCount - 1;   // lwz 0x620; addi r11,-1
        muPackageCount = liNewCount;                 // stw r11, 0x620(r31)

        // miCurrentPackage < newCount -> another package remains to check (stage 3); else done (9).
        mePrepareStage = (miCurrentPackage < liNewCount)
            ? E_PREPARE_OPEN_VERSION : E_PREPARE_DONE;   // original stages 3 / 9

    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_DLCDEBUGCOMPONENT_FILE
#undef CGS_ARTIST_BRNDLCMANAGER_FILE
#undef CGS_ARTIST_CGSSTRINGUTILS_FILE
