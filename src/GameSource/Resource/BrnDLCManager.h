#ifndef GAMESOURCE_RESOURCE_BRNDLCMANAGER_H
#define GAMESOURCE_RESOURCE_BRNDLCMANAGER_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"  // CgsDev::DebugComponent (base of DLCDebugComponent)
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"
#include "GameShared/GameClasses/System/FileSystem/CgsDeviceAsyncOp.h"
#include "eathread/eathread_thread.h"

namespace CgsDev { struct Debug2DImmediateRender; }
namespace BrnResource { namespace GameDataIO { class AllocatorList; } }

// ============================================================================
// GameSource/Resource/BrnDLCManager.h
//
// Canonical owner of DLC availability, its debug component and the typed manager.
// Manager construction initializes the shared feature state and its receiver queue;
// package preparation and monitor startup remain separate recovery/activation work.
//
// Shape recovered from the X360 asm of DLCBeatTheTeamGame::SetEnabledState
// (@0x82472CA8) and its baked assert string at BrnDLCManager.h:405
// ("!(mbIsEnabled && !mbIsAvailable)"): each downloadable game is a two-flag
// record -- availability (whether the content is installed/owned) and enabled
// (whether the gameplay path that uses it is switched on). The invariant the
// assert enforces is that a game cannot be enabled while it is unavailable.
// ============================================================================

namespace BrnResource
{

// ---------------------------------------------------------------------------
// Downloadable-content data packs.
//
// GetPackMask / SetPackAvailabilityState bound-check the pack index against
// these two limits (X360 asm: cmpwi lPack,0 / cmpwi lPack,5 with the baked
// assert strings "lPack >= E_DLC_DATA_PACK_START" and
// "lPack < E_DLC_DATA_PACK_COUNT"). START is the inclusive lower bound (0) and
// COUNT is the exclusive upper bound (5).
// ---------------------------------------------------------------------------
enum E_DLC_DATA_PACK
{
    E_DLC_DATA_PACK_START = 0,
    E_DLC_DATA_PACK_COUNT = 5
};

// Number of feature slots in the availability table. The X360 Construct
// (@0x82662C48) memsets a 100-byte (25-dword) block at +0x1C and writes a
// parallel 25-byte bool block at +0x80; both run 0..24.
enum { KU_DLC_FEATURE_COUNT = 25 };

// The features the network code gates on: the burning-route and stunt-run event leaderboards
// (their debug names are "Leaderboards - burning route" / "Leaderboards - Stunt run").
// FLAG: enumerator names are ours; the values are the feature slots the online code reads.
enum EDLCFeature
{
    E_DLC_FEATURE_LEADERBOARDS_BURNING_ROUTE = 22,
    E_DLC_FEATURE_LEADERBOARDS_STUNT_RUN     = 23,
};

// ---------------------------------------------------------------------------
// DLCFeatureAvailability
//
// Availability table for downloadable content. Holds, per data pack, the bit
// the pack contributes to the running availability mask, and, per feature, the
// pack it requires plus a default-enabled flag.
//
// Layout recovered store-for-store from BrnResource::DLCFeatureAvailability::
// Construct (@0x82662C48), GetPackMask (@0x82661628) and
// SetPackAvailabilityState (@0x826616A0). The last flag is at +0x98; natural 4-byte alignment gives size 0x9C.
//   +0x00 mBeatTheTeamGame   availability and enabled bytes, initialized to 1 and 0
//   +0x04 muAvailabilityMask dword, the running mask SetPackAvailabilityState mutates
//   +0x08 mauPackMask[5]     dword per pack {1,2,4,8,16}; GetPackMask returns mauPackMask[lPack]
//   +0x1C maePackForFeature[25] dword per feature (which pack it requires)
//   +0x80 mabFeatureEnabled[25] byte per feature (default-enabled flag)
// ---------------------------------------------------------------------------
// A single downloadable "Beat The Team" online game's availability/enabled state.
// Layout recovered from SetEnabledState: mbIsAvailable @ +0x00, mbIsEnabled @ +0x01.
class DLCBeatTheTeamGame
{
public:
    bool IsAvailable() const { return mbIsAvailable; }
    bool IsEnabled() const   { return mbIsEnabled; }

    // X360 0x82472CA8. Stores the enabled flag, then asserts that the content is not
    // enabled while it is unavailable (BrnDLCManager.h:405). The assert is non-fatal
    // (the binary stores the flag and returns regardless).
    void SetEnabledState(bool lbEnabled);

private:
    friend class DLCFeatureAvailability;
    bool mbIsAvailable; // +0x00
    bool mbIsEnabled;   // +0x01
};

class DLCDebugComponent;   // same-TU debug component reaches the file-scope table directly

class DLCFeatureAvailability
{
    // The DLC debug component accesses this same global feature table.
    friend class DLCDebugComponent;

public:
    // ARTIST uses the table base as the BeatTheTeamGame receiver. A first
    // subobject expresses that proven alias; its member spelling is inferred.
    DLCBeatTheTeamGame mBeatTheTeamGame;

    // X360 0x82662C48. Zeroes the mask + table, then writes the default per-pack
    // masks, per-feature pack indices and per-feature enabled flags. (The asm's
    // int return is just memset's r3 leaking through Hex-Rays; the method is void.)
    void Construct();

    // X360 0x82661628. Returns the bit mask the given data pack contributes to the
    // availability mask. Asserts lPack is in [E_DLC_DATA_PACK_START, E_DLC_DATA_PACK_COUNT).
    u32 GetPackMask(s32 liPack) const;

    // X360 0x826616A0. Sets or clears the given pack's bit in the availability mask.
    // When lbAvailable is true the pack's bit is OR'd in; otherwise the mask is AND'd
    // with the pack's bit cleared. Asserts the same pack-index bounds.
    void SetPackAvailabilityState(s32 liPack, bool lbAvailable);

    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x827FFA04..0x827FFA20 (TextRenderer::RenderStringInternal) tests
    // `(muAvailabilityMask & mauPackMask[0]) == mauPackMask[0]` straight from this table (words +4 / +8).
    bool IsPackAvailable(s32 liPack) const
    {
        return (muAvailabilityMask & mauPackMask[liPack]) == mauPackMask[liPack];
    }

    // Header-inline feature queries (the online leaderboard code inlines them as direct reads
    // of the table). A feature is available when every bit of the pack it requires is in the
    // availability mask, and enabled when it is available and its enabled flag is set.
    // FLAG: both names are ours.
    bool IsFeatureAvailable(s32 liFeature) const
    {
        const u32 luPackMask = mauPackMask[maePackForFeature[liFeature]];
        return (muAvailabilityMask & luPackMask) == luPackMask;
    }
    bool IsFeatureEnabled(s32 liFeature) const
    {
        return IsFeatureAvailable(liFeature) && mabFeatureEnabled[liFeature];
    }

private:
    // Never called; defined in BrnDLCManager.cpp to pin member offsets via offsetof.
    static void _AssertLayout();

    u32  muAvailabilityMask;                     // +0x04
    u32  mauPackMask[E_DLC_DATA_PACK_COUNT];     // +0x08 .. +0x18
    s32  maePackForFeature[KU_DLC_FEATURE_COUNT];// +0x1C .. +0x7C
    bool mabFeatureEnabled[KU_DLC_FEATURE_COUNT];// +0x80 .. +0x98
};

// The file-scope availability table (one instance; defined in BrnDLCManager.cpp).
extern DLCFeatureAvailability g_DLCFeatureAvailability;

// ---------------------------------------------------------------------------
// DLCDebugComponent
//
// The in-game debug menu + HUD overlay for the downloadable-content system. It
// derives from the real CgsDev::DebugComponent and, through the debug menu, lets
// you toggle the per-feature "entitlement" flags of the file-scope
// DLCFeatureAvailability instance and watch the per-pack availability records.
//
// SOURCE-OF-TRUTH: bodies reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX
//   Construct   @ 0x826627F8  (caller BrnResource::GameDataModule::Construct)
//   Update      @ 0x82662948
//   RenderHUD   @ 0x826629C8
//   OnRegister  @ 0x82662A10
//   OnActivate  @ 0x82662B40
//   GetName     @ 0x827DD210
// No DecFIGS DWARF for this class; layout is asm-attested (offsets noted below).
//
// LAYOUT (members BY NAME + SEQUENCE; console 32-bit `this` offsets noted for
// provenance only -- every access is by member name). The base CgsDev::
// DebugComponent occupies console +0x00..+0x0B (vtable + mbActive + list-next), so
// the first member below sits at console +0x0C.
//   +0x0C mapcFeatureNames[25]  const char* per feature (Construct stores 25 string
//                               literals at a1[3]..a1[27]; memset 100 bytes @+0xC).
//   +0x70 maPackDetails[5]      one 12-byte record per data pack (Update walks the
//                               5 records from +0x70 to +0xAC, stride 12).
// Total console size 0xAC (172) bytes.
// ---------------------------------------------------------------------------
class DLCDebugComponent : public CgsDev::DebugComponent
{
public:
    DLCDebugComponent() {}

    // X360 0x826627F8. Two-phase construct: the folded base CgsDev::DebugComponent::
    // Construct (the X360 image coalesces the trivial base body onto the
    // BaseCollisionGenerator::Destruct address), zero the 25-entry feature-name table,
    // then store the 25 debug feature-name string literals.
    void Construct();

    // X360 0x82662948. Per-frame: for each of the 5 pack-detail records, if the target
    // availability byte changed since last frame, push the new state into the file-scope
    // DLCFeatureAvailability via SetPackAvailabilityState.
    virtual void Update();

    // X360 0x826629C8. Draw the "Beat the team mode" HUD label iff the file-scope
    // Beat The Team game's enabled flag is set.
    virtual void RenderHUD(CgsDev::Debug2DImmediateRender* lpRender);

protected:
    // X360 0x827DD210. The component's debug-menu name.
    virtual const char* GetName() const;

    // X360 0x82662A10. Acquire a (stack-scoped) debug interface, assert the manager exists,
    // and activate this component in the debug menu.
    virtual void OnRegister();

    // X360 0x82662B40. Register the 5 data packs (RegisterPackDetails) then, for each of the
    // 25 features, register the file-scope availability table's per-feature enabled flag as a
    // bool debug variable grouped under the feature name.
    virtual void OnActivate();

private:
    // Populate one pack-detail record (name + index), seed both availability bytes from the
    // table's mask, and register the pack's availability as a debug variable.
    void RegisterPackDetails(const char* lpcPackName, s32 liPackIndex);

    // One downloadable data pack's debug record. 12 bytes (Update stride). Fields named from
    // the asm: Update reads +0/+1 as the target/last availability bytes and +8 as the pack
    // index; OnActivate reads +4 as a char* (the pack name) for the entitlement label.
    struct PackDetail
    {
        bool        mbAvailable;     // console +0x00  target availability (RegisterPackDetails / menu)
        bool        mbLastApplied;   // console +0x01  last value pushed into DLCFeatureAvailability
        u8          mPad02[2];       // console +0x02  alignment to the +0x04 pointer
        const char* mpcPackName;     // console +0x04  pack display name (set by RegisterPackDetails)
        s32         miPackIndex;     // console +0x08  data-pack index (0..4)
        // (console record = 12 bytes; the pointer widens to 8 on the 64-bit host -> access BY NAME only)
    };

    // Never called; pins the asm-attested member offsets via offsetof.
    static void _AssertDebugLayout();

    const char* mapcFeatureNames[KU_DLC_FEATURE_COUNT];  // +0x0C .. +0x6F (25 ptrs, 100 bytes)
    PackDetail  maPackDetails[E_DLC_DATA_PACK_COUNT];     // +0x70 .. +0xAB (5 records, 60 bytes)
};

// ============================================================================
// BrnResource::DLCManager -- the runtime DLC package manager. Reconstructed from
// BURNOUT_X360_ARTIST.XEX. Holds an inline array of DLC package records + a small
// version-check/monitor state machine. Construct @0x826659E8 owns initialization
// of the shared availability table before the DLC debug page is constructed.
// The original monitor Start/worker bodies are recovered in BrnDLCManagerMonitor.cpp.
// Prepare requires those bodies and the native async-file providers when selected.
//
// Capacity is an inference from floor(0x500 / 0x4C); the asm never attests the array bound.
enum { KU_DLC_PACKAGE_CAPACITY = 16 };

class DLCManager
{
public:
    enum EPrepareStage
    {
        E_PREPARE_START = 0,
        E_PREPARE_START_MONITOR = 1,
        E_PREPARE_WAIT_MONITOR = 2,
        E_PREPARE_OPEN_VERSION = 3,
        E_PREPARE_WAIT_OPEN = 4,
        E_PREPARE_WAIT_READ = 5,
        E_PREPARE_WAIT_CLOSE = 6,
        E_PREPARE_PARSE_VERSION = 7,
        E_PREPARE_NEXT_PACKAGE = 8,
        E_PREPARE_DONE = 9
    };

    enum EReleaseStage
    {
        E_RELEASE_START = 0,
        E_RELEASE_DONE = 1
    };

    // ARTIST's 76-byte record: Prepare reads the path, priority and version;
    // the final word is shifted with the record but has no named use in the evidence.
    struct DLCPackage
    {
        char mPath[64];
        s32  miPriority;
        s32  miVersion;
        u32  muOpaqueTail;
    };

    void Construct();                                    // ARTIST 0x826659E8; DWARF :62
    bool Prepare(GameDataIO::AllocatorList* lpAllocatorList); // ARTIST 0x8266AF50; DWARF :66
    bool Release();                                      // DWARF :70
    void Destruct();                                     // DWARF :74
    void StartDLCMonitor();                              // DWARF :77
    s32  GetDLCVersion() const;                          // DWARF :80

    // X360 0x82661550. Bounds-checked access into the inline package array; asserts
    // 0 <= liPackage < muPackageCount (runtime-streamed "Package <i> is out of range\n" message)
    // and returns &maPackages[liPackage].
    DLCPackage* GetPackage(s32 liPackage);

    // Inlined count read in GameDataModule::Prepare (ARTIST 82674108/826741C0).
    s32 GetPackageCount() const { return muPackageCount; }

    // X360 0x82662E18. The current package's version check failed: shift-remove it from the array,
    // decrement muPackageCount, and advance mePrepareStage (3 = more to check, 9 = done).
    // Prepare reads the stage to continue processing.
    void DLCVersionCheckFailed();

private:
    // ARTIST 0x82665A58. Thread entry receives this DLCManager through context.
    static intptr_t X360DLCEnumerationThreadProc(void* lpContext);

    // Comments identify X360 fields; native AsyncOp, queue and thread widths
    // are supplied by their real types rather than console offsets.
    DLCPackage  maPackages[KU_DLC_PACKAGE_CAPACITY];  // X360 +0x000; capacity inferred
    char        macVersionText[16];                  // X360 +0x4C0
    CgsFileSystem::AsyncOp mVersionFileOp;            // X360 +0x4D0
    EPrepareStage mePrepareStage;                    // X360 +0x500
    EReleaseStage meReleaseStage;                    // X360 +0x504
    CgsModule::EventReceiverQueue<256, 16> mMonitorReceiverQueue; // X360 +0x508
    s32         muPackageCount;                       // X360 +0x620
    s32         miCurrentPackage;                     // X360 +0x624
    EA::Thread::Thread mDLCMonitorThread;             // X360 +0x628
    bool        mbDLCMonitorThreadStarted;            // X360 +0x62C
    EA::Thread::Futex mMonitorLock;                   // X360 +0x630; C++ member lifecycle
    s32         muMonitorPackageCount;                // X360 +0x650

    // ARTIST ctor827E35B8..35CC, Construct826659E8 and package/monitor
    // consumers. AsyncOp is0x30 bytes; natural alignment supplies the gap
    // after the monitor-thread flag without adding an invented field.
    static void AssertNativeLayout()
    {
        CGS_STATIC_ASSERT((sizeof(DLCPackage) == 0x4C), "ARTIST DLC package stride");
        CGS_STATIC_ASSERT((offsetof(DLCPackage, miPriority) == 0x40), "ARTIST DLC package priority");
        CGS_STATIC_ASSERT((offsetof(DLCPackage, miVersion) == 0x44), "ARTIST DLC package version");
        CGS_STATIC_ASSERT((offsetof(DLCPackage, muOpaqueTail) == 0x48), "ARTIST DLC package tail word");
        CGS_STATIC_ASSERT((sizeof(CgsFileSystem::AsyncOp) == 0x30), "ARTIST DLC version operation");
        CGS_STATIC_ASSERT((offsetof(DLCManager, macVersionText) == 0x4C0), "ARTIST DLC version text");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mVersionFileOp) == 0x4D0), "ARTIST DLC version operation owner");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mePrepareStage) == 0x500), "ARTIST DLC prepare stage");
        CGS_STATIC_ASSERT((offsetof(DLCManager, meReleaseStage) == 0x504), "ARTIST DLC release stage");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mMonitorReceiverQueue) == 0x508), "ARTIST DLC monitor queue");
        CGS_STATIC_ASSERT((offsetof(DLCManager, muPackageCount) == 0x620), "ARTIST DLC package count");
        CGS_STATIC_ASSERT((offsetof(DLCManager, miCurrentPackage) == 0x624), "ARTIST DLC current package");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mDLCMonitorThread) == 0x628), "ARTIST DLC monitor thread");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mbDLCMonitorThreadStarted) == 0x62C), "ARTIST DLC thread flag");
        CGS_STATIC_ASSERT((offsetof(DLCManager, mMonitorLock) == 0x630), "ARTIST DLC monitor lock");
        CGS_STATIC_ASSERT((offsetof(DLCManager, muMonitorPackageCount) == 0x650), "ARTIST DLC monitor package count");
        CGS_STATIC_ASSERT((sizeof(DLCManager) == 0x658), "ARTIST DLC contained extent");
    }
};

} // namespace BrnResource

#ifndef CGS_ARTIST_BRNDLCMANAGER_H_FILE
#define CGS_ARTIST_BRNDLCMANAGER_H_FILE "..\\..\\..\\GameSource\\Resource/BrnDLCManager.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnResource {
    // X360 0x82661628. Returns the bit the given data pack contributes to the availability
    // mask: mauPackMask[liPack]. The asm indexes *(this + 4*(lPack+2)), i.e. mauPackMask at +0x08.
    inline u32 DLCFeatureAvailability::GetPackMask(s32 liPack) const
    {
        CGS_ASSERT_AT(liPack >= E_DLC_DATA_PACK_START,
            "lPack >= E_DLC_DATA_PACK_START", CGS_ARTIST_BRNDLCMANAGER_H_FILE, 351 /* ARTIST 0x82661654 */);

        CGS_ASSERT_AT(liPack < E_DLC_DATA_PACK_COUNT,
            "lPack < E_DLC_DATA_PACK_COUNT", CGS_ARTIST_BRNDLCMANAGER_H_FILE, 352 /* ARTIST 0x82661678 */);


        return mauPackMask[liPack];
    }

    // X360 0x826616A0. When lbAvailable, OR the pack's bit into the running mask. Otherwise the asm
    // computes (mask == 0) via cntlzw/extrwi and ANDs the running mask with that 0-or-1 boolean -- so
    // clearing any real (non-zero-mask) pack zeroes the whole availability mask. Reproduced faithfully.
    inline void DLCFeatureAvailability::SetPackAvailabilityState(s32 liPack, bool lbAvailable)
    {
        CGS_ASSERT_AT(liPack >= E_DLC_DATA_PACK_START, "lPack >= E_DLC_DATA_PACK_START", CGS_ARTIST_BRNDLCMANAGER_H_FILE, 362);
        CGS_ASSERT_AT(liPack < E_DLC_DATA_PACK_COUNT,  "lPack < E_DLC_DATA_PACK_COUNT", CGS_ARTIST_BRNDLCMANAGER_H_FILE, 363);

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
    inline void DLCBeatTheTeamGame::SetEnabledState(bool lbEnabled)
    {
        mbIsEnabled = lbEnabled;

        if (lbEnabled && !mbIsAvailable)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("!(mbIsEnabled && !mbIsAvailable)",
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNDLCMANAGER_H_FILE, 405));
            CgsDev::Assert::EndAssert();
        }
    }

    // X360 0x82661550. Bounds-checked access into the inline DLC package array: asserts the index
    // is in [0, muPackageCount) and returns &maPackages[liPackage] (array base == the object, so
    // the asm computes 76*index + this). The X360 formats the assert message at runtime by
    // streaming the index between the two baked literals "Package " and " is out of range\n"
    // through a CgsDev::StrStream, then fires the Begin/Fire/End triad -- the message embeds the
    // index so it CANNOT collapse to CGS_ASSERT (mirrors CgsMemoryMap::GetBank).
    inline DLCManager::DLCPackage* DLCManager::GetPackage(s32 liPackage)
    {
        if (liPackage < 0 || liPackage >= static_cast<s32>(muPackageCount))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Package " << liPackage << " is out of range\n";
            CgsDev::Assert::FireAssert(
                CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_BRNDLCMANAGER_H_FILE,
                332)); // ARTIST 0x8266160C
            CgsDev::Assert::EndAssert();
        }

        return &maPackages[liPackage];   // mulli r11,liPackage,0x4C; add r3,r11,this
    }
}

#endif // GAMESOURCE_RESOURCE_BRNDLCMANAGER_H
