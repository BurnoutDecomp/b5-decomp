#ifndef GAMESOURCE_RESOURCE_BRNRESOURCEALLOCATOR_H
#define GAMESOURCE_RESOURCE_BRNRESOURCEALLOCATOR_H

#include "types.hpp"
#include "GameShared/GameClasses/Memory/CgsMemoryBank.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"
#include "rw/rwcore_structs.h"   // rw::Resource, rw::ResourceDescriptor
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // KX_FILTER_* (memory-check print)
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT_STREAM_AT (LinearResourceAllocator queries)
#include "GameShared/GameClasses/Development/CgsStrStream.h"                // the streamed assert text

namespace rw { namespace core { struct GeneralResourceAllocator; } }

// Native ARTIST root resource allocators. Each wrapper retains its own backing
// allocator, name and original diagnostics; startup constructs all real heaps.

namespace BrnResource
{

// The Burnout heap-backed RenderWare resource allocator. Public Allocate() returns
// an rw::Resource carved from the underlying general allocator (the X360 build
// resolves this through the IResourceAllocator vtable's DoAllocate slot).
class HeapResourceAllocator : public rw::IResourceAllocator
{
public:
    // DecFIGS h1010; ARTIST construction sites store these three native fields.
    void Construct(rw::core::GeneralResourceAllocator* lpAllocator,
                   const char* lpcName, s32 liPrintLevel);
    // DWARF BrnResourceAllocator.cpp:1025 (declared at BrnResourceAllocator.h): carves the backing memory out of
    // lpParentAllocator, clears it and hands it to the general allocator above. ARTIST has no out-of-line copy: the
    // universe names none and Allocators::ConstructChildAllocators 0x82666D48 holds its body.
    void Construct(rw::IResourceAllocator* lpParentAllocator, const rw::ResourceDescriptor& lDescriptor,
                   const char* lpcName, s32 liPrintLevel);
    // Allocation goes through rw::IResourceAllocator::Allocate (DWARF resourceallocator.h:91, header-inline:
    // `return DoAllocate(...)`); ARTIST has no HeapResourceAllocator::Allocate, its callers dispatch DoAllocate
    // through the vtable slot (PropManager::Construct 0x82627474..0x826274AC).

    // Original virtual allocation/free entries dispatch into the backing heap.
    rw::Resource DoAllocate(const rw::ResourceDescriptor& lDescriptor, const char* lpcName);
    void DoFree(const rw::Resource& lrResource);
    void DoFreeDisposable(rw::Resource& lrResource);

private:
    rw::core::GeneralResourceAllocator* mpGeneralAllocator;
    const char* mpcName;
    s32 miPrintLevel;
};

// The initial process-wide RenderWare resource allocator. ARTIST Construct @0x82661A60 and
// DoAllocate @0x82664800 traverse exactly five LinearMalloc records at the X360 0x1C stride;
// DecFIGS declares six, which is the PS3 shape and is not used by the X360 target. The native
// member array retains the five native records. DoFree and DoFreeDisposable
// preserve the original assertion-only behavior.
class DefaultLinearAllocator : public rw::IResourceAllocator
{
public:
    void Construct(u32 luPreAllocatedSize);
    void CheckRenderwareBudget();
    // DWARF BrnResourceAllocator.h:71 lists the destructor with no declaration line of its own (implicit). ARTIST's
    // `scalar deleting destructor' 0x82666948 rewrites the vptr and conditionally operator-deletes.

protected:
    rw::Resource DoAllocate(const rw::ResourceDescriptor& lrDescriptor, const char* lpcName) ;
    void DoFree(const rw::Resource& lrResource) ;
    void DoFreeDisposable(rw::Resource& lrResource) ;

private:
    CgsMemory::LinearMalloc maAllocators[5];
};

// The named game-side wrapper over an rw::LinearResourceAllocator (the GlobalGraphics,
// GlobalResource, MemFile and EmbeddedTexture allocators of Allocators). The
// backing pointer and diagnostic name retain ARTIST's native declaration order.
class LinearResourceAllocator : public rw::IResourceAllocator
{
public:
    // ARTIST82666C48/4C inlines these two original member stores.
    void Construct(rw::LinearResourceAllocator* lpAllocator, const char* lpcName);

    rw::ResourceDescriptor GetCapacity() const;
    rw::ResourceDescriptor GetCurrentUsage() const;
    const rw::Resource&    GetLinearHeapBase() const;

protected:
    rw::Resource DoAllocate(const rw::ResourceDescriptor& lrDescriptor, const char* lpcName) ;
    void DoFree(const rw::Resource& lrResource) ;
    void DoFreeDisposable(rw::Resource& lrResource) ;

private:
    rw::LinearResourceAllocator* mpLinearAllocator;
    const char*                  mpcName;
};

// ARTIST bakes two spellings of this header's path into the asserts of the inline accessors below, one per
// translation unit, decided by how the unit first reached the header (the same mechanism as CgsBitArray.h):
// "..\..\..\GameSource\Resource/BrnResourceAllocator.h" through the GameSource include root, and
// "d:\p4\...\gamesource\resource\BrnResourceAllocator.h" through a nested include from the Resource
// directory (BrnResourceAllocator.cpp's own unit: ConstructChildAllocators 0x82666D48 loads GetSystemAllocator's
// assert string at 0x8209DC90). A source in a unit of the second kind defines
// CGS_ARTIST_BRNRESOURCEALLOCATOR_NESTED_INCLUDE before its first #include.
#if defined(CGS_ARTIST_BRNRESOURCEALLOCATOR_NESTED_INCLUDE)
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\resource\\BrnResourceAllocator.h"
#else
#define CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE "..\\..\\..\\GameSource\\Resource/BrnResourceAllocator.h"
#endif

// DWARF BrnResourceAllocator.h:448 / :455 / :504 declare the three accessors and list one StrStream local each
// (lStrStream, :450 in GetCapacity). ARTIST keeps out-of-line copies (GetCapacity 0x823FAC58, GetCurrentUsage
// 0x823FAD08, GetLinearHeapBase 0x823F3408) whose assert is the streamed form: StrStream over the shared message
// buffer, "No linear allocator\n" (0x82045FF0), this header's path (0x82035D3C), lines 450 / 457 / 506.
inline rw::ResourceDescriptor LinearResourceAllocator::GetCapacity() const
{
    CGS_ASSERT_STREAM_AT(mpLinearAllocator, "No linear allocator\n", CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE, 450);
    return mpLinearAllocator->GetCapacity();
}

inline rw::ResourceDescriptor LinearResourceAllocator::GetCurrentUsage() const
{
    CGS_ASSERT_STREAM_AT(mpLinearAllocator, "No linear allocator\n", CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE, 457);
    return mpLinearAllocator->GetCurrentUsage();
}

inline const rw::Resource& LinearResourceAllocator::GetLinearHeapBase() const
{
    CGS_ASSERT_STREAM_AT(mpLinearAllocator, "No linear allocator\n", CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE, 506);
    return mpLinearAllocator->GetLinearHeapBase();
}

// Accessor for the global debug allocator (asserts the backing allocator exists).
// ARTIST823A7CB8 returns &Allocators::mGlobalDebugAllocator without allocating.
inline HeapResourceAllocator* GetDebugAllocator();
// DWARF BrnResourceAllocator.h:360, header-inline (the universe names no GetSystemAllocator): ARTIST expands it with its
// assert (li r5, 0x16A = :362) in Allocators::ConstructChildAllocators 0x82666D48, which then dispatches DoAllocate through
// the allocator's vtable (0x82666DF4, `lwz r11, 0(r4); lwz r11, 0x10(r11); bctrl`).
inline HeapResourceAllocator* GetSystemAllocator();
// BrnResourceAllocator.h:381; ARTIST main allocates through mRuntimeAllocator
// at 82F2C854, independently of the debug allocator at 82F2C7DC.
inline HeapResourceAllocator* GetRuntimeAllocator();
// Genuine public wrapper; distinct from the retained native allocation helper.
inline LinearResourceAllocator* GetGraphicsAllocator();
// DWARF BrnResourceAllocator.h:393, header-inline (the universe names no such function: ARTIST expands the
// accessor at every caller, GameDataModule::Construct 0x82671D98 loads the GlobalResource wrapper 0x82F2C848 directly).
inline LinearResourceAllocator* GetResourceAllocator();
// DecFIGS h405; ARTIST loading-screen allocation uses 82F2C870.
inline LinearResourceAllocator* GetEmbeddedTextureAllocator();
void ClearResource(rw::Resource& lrResource, const rw::ResourceDescriptor& lrDescriptor);

// Logs the message (when given) and the platform memory status to the debug print, one line per
// figure in MB plus the in-use percentage. Each line is gated on the debug-print message filter.
void PrintConsoleMemory(const char* lpcMessage);

// The platform's free physical memory in bytes.
u32 GetAvailableMemory();

// Original process-wide startup allocator homes.
class Allocators
{
public:
    static rw::core::GeneralResourceAllocator* mpInternalDebugAllocator;

    // When set, a failed memory check (the available-memory comparisons in
    // BrnNetworkModule::ProcessAfterSimulation, the game module's DoUpdate and the network
    // managers) fires "Memory check failed". Never written by the game; false.
    static bool mbAssertOnMemoryChange;

    // The startup memory-map/initial-default-allocator chain (ARTIST 0x82664728).
    static void InitMemoryMap();
    // ARTIST8266AED8: original construction order and default-allocator switch.
    static void Construct();

    // Existing graphics callers receive the genuine GlobalGraphics wrapper.
    static rw::IResourceAllocator* GetGlobalGraphicsAllocator();

private:
    static void ConstructGlobalSystemMemory();
    static void ConstructGlobalDebugMemory();
    static void ConstructGlobalGraphicsMemory();
    static void ConstructGlobalResourceMemory(const CgsMemory::MemoryBank::Params* lpRootBankParams);
    static void ConstructChildAllocators();
    friend HeapResourceAllocator* GetDebugAllocator();
    friend HeapResourceAllocator* GetSystemAllocator();
    static rw::Resource mGlobalSystemMemory;
    static rw::ResourceDescriptor mGlobalSystemMemoryDescriptor;
    static rw::core::GeneralResourceAllocator* mpInternalGlobalSystemAllocator;
    static HeapResourceAllocator mGlobalSystemAllocator;
    static rw::Resource mGlobalDebugMemory;
    static rw::ResourceDescriptor mGlobalDebugMemoryDescriptor;
    static HeapResourceAllocator mGlobalDebugAllocator;
    static rw::Resource mGlobalResourceMemory;
    static rw::ResourceDescriptor mGlobalResourceMemoryDescriptor;
    static rw::LinearResourceAllocator* mpInternalResourceAllocator;
    friend LinearResourceAllocator* GetGraphicsAllocator();
    friend LinearResourceAllocator* GetResourceAllocator();
    static LinearResourceAllocator mGlobalResourceAllocator;
    friend HeapResourceAllocator* GetRuntimeAllocator();
    friend LinearResourceAllocator* GetEmbeddedTextureAllocator();
    static HeapResourceAllocator mRuntimeAllocator;
    static LinearResourceAllocator mGlobalMemFileAllocator;
    static LinearResourceAllocator mEmbeddedTextureAllocator;
    static rw::Resource mGlobalGraphicsMemory;
    static rw::ResourceDescriptor mGlobalGraphicsMemoryDescriptor;
    static rw::LinearResourceAllocator* mpInternalGraphicsAllocator;
    static LinearResourceAllocator mGlobalGraphicsAllocator;
    static DefaultLinearAllocator mInitialDefaultAllocator;
};

// DecFIGS BrnResourceAllocator.h:387 and LegacySrc:292 define this inline.
// ARTIST BrnRendererModule::Release materialises the wrapper at 0x823FBD40.
inline LinearResourceAllocator* GetGraphicsAllocator()
{
    return &Allocators::mGlobalGraphicsAllocator;
}

// DWARF BrnResourceAllocator.h:393 (extern LinearResourceAllocator* GetResourceAllocator()).
inline LinearResourceAllocator* GetResourceAllocator()
{
    return &Allocators::mGlobalResourceAllocator;
}

// DWARF BrnResourceAllocator.h:381, header-inline: ARTIST main forms 0x82F2C854 directly (0x827E61E0..0x827E61E8).
inline HeapResourceAllocator* GetRuntimeAllocator()
{
    return &Allocators::mRuntimeAllocator;
}

// DWARF BrnResourceAllocator.h:405, header-inline: ARTIST holds no copy and SetupLoadingScreenTexture loads the object at 0x823C6BC0.
inline LinearResourceAllocator* GetEmbeddedTextureAllocator()
{
    return &Allocators::mEmbeddedTextureAllocator;
}

// LegacySrc BrnResourceAllocator.h:278 defines this inline. ARTIST Prepare
// inlines both checks, and 0x823A7CB8 is the retained out-of-line entry.
inline HeapResourceAllocator* GetDebugAllocator()
{
    if (!Allocators::mpInternalDebugAllocator)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Allocators::mpInternalDebugAllocator",
            CGS_ASSERT_LOCATION(CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE, 369));
        CgsDev::Assert::EndAssert();
    }
    return &Allocators::mGlobalDebugAllocator;
}

// DWARF BrnResourceAllocator.h:360; the assert sits on :362 and names the backing allocator, like GetDebugAllocator's :369.
inline HeapResourceAllocator* GetSystemAllocator()
{
    if (!Allocators::mpInternalGlobalSystemAllocator)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("Allocators::mpInternalGlobalSystemAllocator",
            CGS_ASSERT_LOCATION(CGS_ARTIST_BRNRESOURCEALLOCATOR_H_FILE, 362));
        CgsDev::Assert::EndAssert();
    }
    return &Allocators::mGlobalSystemAllocator;
}

} // namespace BrnResource

// The inlined memory check: re-read the free memory, and when it differs from luMemory log the
// change (with this site's line and file), take the new reading, and assert when
// Allocators::mbAssertOnMemoryChange is set. The expansion site needs CgsLog.h and CgsAssert.h.
// FLAG: the macro's own name is not recovered. The print is gated on the global filter bit only, as
// ARTIST has it (`ld flags / clrldi 63 / cmpldi / beq`: StateManager::UpdateEvents 0x825799B0,
// BrnNetworkManager::ProcessAfterSimulation 0x825979DC); an earlier PC-only second test on the memory
// log category is gone (no host adapters on this branch).
//
// BRN_RESOURCE_MEMORY_CHECK_AT records the expansion site's location the way CGS_ASSERT_AT does: the
// log line and the assert both carry the site's __LINE__ and __FILE__ (ARTIST StateManager::Update
// 0x825769D4 streams `li r4,0x1DF` and fires with `li r5,0x1DF`, both line 479, with the same file
// string), so matching builds (CGS_MATCH_ASSERT_LOCATIONS) pass ARTIST's file and line; normal builds
// keep the compiler's __FILE__ / __LINE__.
#if defined(CGS_MATCH_ASSERT_LOCATIONS) && CGS_MATCH_ASSERT_LOCATIONS
#define BRN_RESOURCE_MEMORY_CHECK_FILE(artistFile) artistFile
#define BRN_RESOURCE_MEMORY_CHECK_LINE(artistLine) artistLine
#else
#define BRN_RESOURCE_MEMORY_CHECK_FILE(artistFile) __FILE__
#define BRN_RESOURCE_MEMORY_CHECK_LINE(artistLine) __LINE__
#endif
#define BRN_RESOURCE_MEMORY_CHECK_AT(luMemory, artistFile, artistLine)                                         \
    /* D12: a block, not a do/while(0) loop: ARTIST 0x82597960 calls operator<<(s32/u32) here */               \
    {                                                                                                          \
        const u32 luMemoryNow = BrnResource::GetAvailableMemory();                                             \
        if ((luMemory) != luMemoryNow)                                                                         \
        {                                                                                                      \
            if ((CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL) != 0)              \
            {                                                                                                  \
                *CgsDev::Log::gpDebugPrint << "[" << static_cast<s32>(BRN_RESOURCE_MEMORY_CHECK_LINE(artistLine)) \
                                           << ":" << BRN_RESOURCE_MEMORY_CHECK_FILE(artistFile)                \
                                           << "] Available memory changed from " << (luMemory)                 \
                                           << " to " << luMemoryNow << "\n";                                   \
            }                                                                                                  \
            (luMemory) = luMemoryNow;                                                                          \
            CGS_ASSERT_AT(!BrnResource::Allocators::mbAssertOnMemoryChange, "Memory check failed",             \
                          artistFile, artistLine);                                                             \
        }                                                                                                      \
    }

#endif // GAMESOURCE_RESOURCE_BRNRESOURCEALLOCATOR_H
