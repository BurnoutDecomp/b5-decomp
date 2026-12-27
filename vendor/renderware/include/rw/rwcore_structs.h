// Paradise-era RenderWare 4 core `rw::` type vocabulary.
// ARTIST fixes the game-facing structure and behaviour. Host pointer widening and
// native platform services are applied only where they do not change that structure.
#pragma once
#include <cstddef>
#include <cstdarg>
#include "types.hpp"
#include <coreallocator/icoreallocator_interface.h>
#include "rwcore_enums.h"
#include "rw/core/debug/DebugCriticalSection.h"  // canonical DebugCriticalSection (SKIP_EMIT_BODY)
#include "rw/core/base/detail/hosttype.h"        // rw::RGBA

// Host-layout verification is meaningful only on a 64-bit build.
#if defined(RW_VERIFY_LAYOUT) && (UINTPTR_MAX == 0xFFFFFFFFFFFFFFFFull)
  #include <cstddef>
  #define RW_SIZE_ASSERT(T, N) CGS_STATIC_ASSERT(sizeof(T) == (N), #T " size")
#else
  #define RW_SIZE_ASSERT(T, N)
#endif

namespace rw {

// --- Paradise resource family ---------------------------------------------
// ARTIST constructs, copies, allocates, and frees exactly five lanes. Keeping one
// canonical count prevents host-only vendor revisions from narrowing the game ABI.
enum : uint32_t { KU_RESOURCE_LANE_COUNT = 5 };

// DWARF SDKs/EATech/include/native/ps3/rw/core/resource/resourcetarget.h:55 declares the lane name table
// (`const RwChar *[N] BASERESOURCE_BASERESOURCETYPENAMES`). It is a const array of namespace scope, so every unit
// that indexes it holds its own copy (ARTIST's MemoryModule code loads the five pointers from 0x820E6E38). The X360
// table has five names, in lane order.
const char* const BASERESOURCE_BASERESOURCETYPENAMES[KU_RESOURCE_LANE_COUNT] =
{
    "main memory",
    "disposable",
    "physical",
    "uninitialized",
    "disposable uninitialized"
};

} // namespace rw

// ARTIST's units hold EAThread's kTimeoutNone (-1) right behind this table, ahead of the rwmath constants, in all 97 copies
// (e.g. 0x820E8A44, 0x82029B68).
#include <eathread/eathread.h>

namespace rw {

// DWARF ostypes.h:426 `MemAlign<T>(T*, unsigned int)`, :459 `MemAddOffset<T>(T*, unsigned int)` and :483
// `MemCalculateOffset(const void*, const void*)`: the pointer helpers the resource operators below are made of
// (ARTIST 0x82BBCFEC..0x82BBD010, 0x82BBCF9C..0x82BBCFB0 and 0x82B64040..0x82B64050).
template <typename T>
inline T* MemAlign(T* lpMemory, uint32_t luAlign)
{
    if (luAlign <= 1)
    {
        return lpMemory;
    }
    const uint32_t luAlignMask = luAlign - 1;
    return reinterpret_cast<T*>((luAlignMask + reinterpret_cast<uintptr_t>(lpMemory)) & ~luAlignMask);
}

template <typename T>
inline T* MemAddOffset(T* lpMemory, uint32_t luOffset)
{
    return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lpMemory) + luOffset);
}

// DWARF ostypes.h:394 `SizeAlign(uint32_t, uint32_t)`, the free function: an alignment of one or none returns first
// (ARTIST 0x82BBCE4C..0x82BBCE64).
inline uint32_t SizeAlign(uint32_t luSize, uint32_t luAlign)
{
    if (luAlign <= 1)
    {
        return luSize;
    }
    const uint32_t luAlignMask = luAlign - 1;
    return (luAlignMask + luSize) & ~luAlignMask;
}

// DWARF ostypes.h:376 `IsMemAligned(const void*, uint32_t)`: ARTIST 0x826AE958..0x826AE970 (an alignment of one or none
// is always met; the test is kept as a value, compared unsigned: RwBool is an unsigned word).
inline uint32_t IsMemAligned(const void* lpMemory, uint32_t luAlign)
{
    if (luAlign <= 1)
    {
        return true;
    }
    return ((luAlign - 1) & reinterpret_cast<uintptr_t>(lpMemory)) == 0;
}

inline uint32_t MemCalculateOffset(const void* lpTo, const void* lpFrom)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lpTo) - reinterpret_cast<uintptr_t>(lpFrom));
}

struct BaseResourceDescriptor {  // sizeof = 8
    uint32_t m_size;       // +0
    uint32_t m_alignment;  // +4

    // The X360 out-of-line ctor @0x821F05C8 value-initialises to the
    // identity descriptor { m_size = 0, m_alignment = 1 }. Body in
    // renderware/src/rw/BaseResourceDescriptor.cpp.
    BaseResourceDescriptor()
        : m_size(0), m_alignment(1)
    {
    }

    BaseResourceDescriptor(uint32_t luSize, uint32_t luAlignment)
        : m_size(luSize), m_alignment(luAlignment)
    {
    }

    // DWARF baseresource.h:85. The empty body is what gives a descriptor of static storage its exit entry: ARTIST registers
    // 0x82C74F90 (one blr) with atexit in BrnResource::Allocators::mGlobalSystemMemoryDescriptor's initializer 0x82C5FDE8.
    ~BaseResourceDescriptor()
    {
    }

    // DWARF resource.h: BaseResourceDescriptor::Align(rhs) and operator+=(rhs), both header-inline (ARTIST has no
    // out-of-line copy of either: they are expanded into BaseResourceDescriptors<N>::operator+=, 0x8268D9F8 /
    // 0x828DEF40). Align rounds the size up to the other descriptor's alignment (rw::SizeAlign, ostypes.h:401)
    // and keeps the larger alignment; += aligns, then adds the other size.
    void Align(const BaseResourceDescriptor& lrRhs)
    {
        m_size = SizeAlign(m_size, lrRhs.m_alignment);
        m_alignment = (m_alignment > lrRhs.m_alignment) ? m_alignment : lrRhs.m_alignment;
    }

    void operator+=(const BaseResourceDescriptor& lrRhs)
    {
        Align(lrRhs);
        m_size += lrRhs.m_size;
    }

    // DWARF baseresource.h (SDKs/EATech/include/cmn/rw/core/resource): the accessors of the two words.
    uint32_t GetSize() const { return m_size; }
    void SetSize(uint32_t luSize) { m_size = luSize; }
    uint32_t GetAlignment() const { return m_alignment; }
    void SetAlignment(uint32_t luAlignment) { m_alignment = luAlignment; }

    // DWARF ostypes.h:401 `rw::SizeAlign(uint32_t size, uint32_t align)` with a local `alignMask`.
    static uint32_t SizeAlign(uint32_t luSize, uint32_t luAlign)
    {
        if (luAlign > 1)
        {
            const uint32_t luAlignMask = luAlign - 1;
            return (luAlignMask + luSize) & ~luAlignMask;
        }
        return luSize;
    }
};
RW_SIZE_ASSERT(rw::BaseResourceDescriptor, 8);

// rw::operator<(const BaseResourceDescriptor&, const BaseResourceDescriptor&) (a symbol of the rwcore library): the
// sizes alone are compared.
inline bool operator<(const BaseResourceDescriptor& lrLhs, const BaseResourceDescriptor& lrRhs)
{
    return lrLhs.GetSize() < lrRhs.GetSize();
}

template <uint32_t Count>
struct BaseResourceDescriptors;

template <uint32_t Count>
struct BaseResources {
    BaseResources()
    {
        for (uint32_t luIndex = 0; luIndex < Count; ++luIndex)
            m_baseResources[luIndex] = 0;
    }

    // DecFIGS resource.h:340 / :349.
    void* const& GetBaseResource(uint32_t i) const { return m_baseResources[i]; }
    void*& GetBaseResource(uint32_t i) { return m_baseResources[i]; }

    // DWARF resource.h:429 / :446, header-inline: each lane is aligned by, or advanced over, the descriptor's lane
    // (ARTIST expands both into LinearResourceAllocator::DoAllocate, 0x82BBCFE0 and 0x82BBCF8C).
    void Align(const BaseResourceDescriptors<Count>& lrDescriptor)
    {
        for (uint32_t luIndex = 0; luIndex < Count; ++luIndex)
            m_baseResources[luIndex] = MemAlign(m_baseResources[luIndex], lrDescriptor.GetBaseResourceDescriptor(luIndex).GetAlignment());
    }

    void operator+=(const BaseResourceDescriptors<Count>& lrDescriptor)
    {
        for (uint32_t luIndex = 0; luIndex < Count; ++luIndex)
            m_baseResources[luIndex] = MemAddOffset(m_baseResources[luIndex], lrDescriptor.GetBaseResourceDescriptor(luIndex).GetSize());
    }

    void* m_baseResources[Count];
};

// DecFIGS resource.h:500 declares `RwBool operator==<N>(const BaseResources<N>&, const
// BaseResources<N>&)`. RwBool is RwUInt32. ARTIST inlines it into
// CgsResource::BaseResourcePtr::IsEqual (0x8227D298: the three-word loop, then `!= 0`).
template <uint32_t Count>
uint32_t operator==(const BaseResources<Count>& lhs, const BaseResources<Count>& rhs)
{
    for (uint32_t i = 0; i < Count; ++i)
    {
        if (lhs.GetBaseResource(i) != rhs.GetBaseResource(i))
        {
            return 0;
        }
    }
    return (!0);
}

template <uint32_t Count>
struct BaseResourceDescriptors {
    BaseResourceDescriptors() {}

    BaseResourceDescriptor m_baseResourceDescriptors[Count];

    // DWARF resource.h:77 / :86, header-inline (ARTIST has no out-of-line copy; the descriptor-building bodies index the
    // lane array in place).
    const BaseResourceDescriptor& GetBaseResourceDescriptor(uint32_t luIndex) const { return m_baseResourceDescriptors[luIndex]; }
    BaseResourceDescriptor& GetBaseResourceDescriptor(uint32_t luIndex) { return m_baseResourceDescriptors[luIndex]; }

    // DWARF resource.h:194 (`void operator+=(const BaseResourceDescriptors<N> &)`, local `i`): RenderWare
    // accumulates each sub-allocation's requirement entry by entry with BaseResourceDescriptor::operator+=.
    void operator+=(const BaseResourceDescriptors& lOther)
    {
        for (uint32_t luIndex = 0; luIndex < Count; ++luIndex)
            m_baseResourceDescriptors[luIndex] += lOther.m_baseResourceDescriptors[luIndex];
    }
};

// The rwcore library's `unsigned int rw::operator<=<N>(const BaseResourceDescriptors<N>&, const
// BaseResourceDescriptors<N>&)`: every lane fits (ARTIST 0x82BBD06C..0x82BBD0A8, the 1 / 0 result tested after it).
template <uint32_t Count>
uint32_t operator<=(const BaseResourceDescriptors<Count>& lrLhs, const BaseResourceDescriptors<Count>& lrRhs)
{
    for (uint32_t luIndex = 0; luIndex < Count; ++luIndex)
    {
        if (lrRhs.GetBaseResourceDescriptor(luIndex) < lrLhs.GetBaseResourceDescriptor(luIndex))
        {
            return 0;
        }
    }
    return (!0);
}

struct Resource : public BaseResources<KU_RESOURCE_LANE_COUNT> {
    // DecFIGS resourcetarget.h:298 declares `Resource(const MemoryResource &)` and the
    // argument-less form; they read as one constructor with a defaulted main-memory argument that
    // installs the memory lane after the base resources are constructed. A default Resource
    // therefore stores lane 0 as well as the five zero lanes: ARTIST 0x8227D06C..0x8227D080 shows
    // the five zero stores followed by the lane-zero pointer, and WorldModule::WorldModule
    // (0x827E5AF8..0x827E5B10) stores ShadowMap::mTextureStateResource's first lane twice.
    Resource(void* const& lrMemoryResource = static_cast<void*>(0))
        : BaseResources<KU_RESOURCE_LANE_COUNT>()
    {
        m_baseResources[0] = lrMemoryResource;
    }

    // DecFIGS resourcetarget.h:313/:322 declares GetMemoryResource() const (by value) and
    // GetMemoryResource() (by reference) on lane 0. The Xenon target names lane 2 the physical
    // memory resource: ARTIST's assert strings read GetPhysicalMemoryResource() (0x82072EEC,
    // 0x820D74D8) and MovieAllocator::DoFree tests +8 (0x824F98AC `lwz r11,8(r30)`). ARTIST has
    // no out-of-line copy of either: header-inline, as resourcetarget.h defines them.
    void* GetMemoryResource() const { return m_baseResources[0]; }
    void*& GetMemoryResource() { return m_baseResources[0]; }
    void* GetPhysicalMemoryResource() const { return m_baseResources[2]; }
    void*& GetPhysicalMemoryResource() { return m_baseResources[2]; }
    // DecFIGS resourcetarget.h:332 / :341, :351 / :360, :370 / :379: the by-value const accessor and the by-reference one
    // of the Uninitialized, Disposable and DisposableUninitialized lanes. The Xenon lane numbers are ARTIST's: the
    // allocators' DoFree asserts name lane 3 "unitialized memory", lane 1 "disposable memory" and lane 4 "disposable
    // unitialized memory" (0x82664FD8, 0x82665708 read +0xc, +0x10, +4), and IResourceAllocator::DoFreeDisposable
    // (0x826645F8) moves lanes one and four. Header-inline: ARTIST has no out-of-line copy. The by-value form is what
    // makes ARTIST's compare against zero a signed `cmpwi` (a returned value, not a field read).
    void* GetUninitializedResource() const { return m_baseResources[3]; }
    void*& GetUninitializedResource() { return m_baseResources[3]; }
    void* GetDisposableResource() const { return m_baseResources[1]; }
    void*& GetDisposableResource() { return m_baseResources[1]; }
    void* GetDisposableUninitializedResource() const { return m_baseResources[4]; }
    void*& GetDisposableUninitializedResource() { return m_baseResources[4]; }

    // DWARF resourcetarget.h:429 / :440 / :450: the three static lane helpers, header-inline members of Resource.
    // GetBaseResourceTypeName indexes BASERESOURCE_BASERESOURCETYPENAMES, a namespace-scope const array, so every
    // unit that parses this class emits the five-pointer table into its .rdata, ahead of the rwmath constants
    // (ARTIST 0x82000B7C..0x82000B90 in the first unit, 0x820DE370..0x820DE384 in CgsFontUnity: five pointers to
    // the type names, then the 0xFFFFFFFF word, then SMALL_FLOAT). The lane numbers are the Xenon ones above:
    // 3 and 4 are uninitialized, 1 and 4 are disposable.
    static const char* GetBaseResourceTypeName(uint32_t luIndex) { return BASERESOURCE_BASERESOURCETYPENAMES[luIndex]; }
    static bool IsBaseResourceTypeUninitialized(uint32_t luIndex) { return (luIndex == 3) || (luIndex == 4); }
    static bool IsBaseResourceTypeDisposable(uint32_t luIndex) { return (luIndex == 1) || (luIndex == 4); }
};
RW_SIZE_ASSERT(rw::Resource, 40);

// DecFIGS baseresource.h:296 and Xenon ARTIST 0x82BBCC70.
template <uint32_t Lane>
struct BaseResourceDescriptorType : BaseResourceDescriptor
{
    // DWARF baseresource.h BaseResourceDescriptorType<0u>::BaseResourceDescriptorType(): the identity descriptor.
    BaseResourceDescriptorType() {}

    BaseResourceDescriptorType(uint32_t luSize, uint32_t luAlignment)
        : BaseResourceDescriptor(luSize, luAlignment)
    {
    }

    // DWARF baseresource.h:323.
    ~BaseResourceDescriptorType()
    {
    }
};

typedef BaseResourceDescriptorType<0> MemoryResourceDescriptor;

struct ResourceDescriptor : public BaseResourceDescriptors<KU_RESOURCE_LANE_COUNT> {
    // DecFIGS resourcetarget.h:95 initializes the memory lane from this typed descriptor, and the default
    // constructor is that same declaration with a defaulted memory-lane argument (the DWARF dump prints it
    // as `ResourceDescriptor()` with the MemoryResourceDescriptor typedef in its body), as Resource's is.
    // ARTIST builds the identity temporary and stores it into lane 0 after the five-entry vector constructor
    // (BrnResource::GameDataModule::GameDataModule 0x827E3378..0x827E33A8: `ld r27, 0x58(r1)` ... `std r27, 0(r29)`).
    ResourceDescriptor(const MemoryResourceDescriptor& lrMemoryDescriptor = MemoryResourceDescriptor())
    {
        GetBaseResourceDescriptor(0) = lrMemoryDescriptor;
    }

    // DecFIGS resourcetarget.h:105 and ARTIST 0x8266ABD8 / 0x8266AC50.
    ResourceDescriptor(uint32_t luSize, uint32_t luAlignment)
    {
        GetBaseResourceDescriptor(0) = BaseResourceDescriptor(luSize, luAlignment);
    }

    // DWARF resourcetarget.h:131: the memory lane's descriptor, typed, by reference (header-inline: ARTIST expands it). The
    // Xenon target's second lane in use is lane 2, the physical memory (see Resource::GetPhysicalMemoryResource); its
    // accessor stands here in the same form (ARTIST 0x82667958, 0x82667C80).
    MemoryResourceDescriptor& GetMemoryResourceDescriptor() { return static_cast<MemoryResourceDescriptor&>(m_baseResourceDescriptors[0]); }
    BaseResourceDescriptorType<2>& GetPhysicalMemoryResourceDescriptor() { return static_cast<BaseResourceDescriptorType<2>&>(GetBaseResourceDescriptor(2)); }
    // DWARF resourcetarget.h:248 / :258: the memory lane's size and alignment (header-inline; ARTIST has no
    // out-of-line copy, KdTreeResourceType::GetSerialisedResourceDescriptor 0x828A8FC4 reads lane 0 directly).
    uint32_t GetSize() const { return GetBaseResourceDescriptor(0).GetSize(); }
    uint32_t GetAlignment() const { return GetBaseResourceDescriptor(0).GetAlignment(); }
};
RW_SIZE_ASSERT(rw::ResourceDescriptor, 40);

// The free operators of the two resource types, inline in the rwcore headers (`rw::operator+` / `rw::operator-` in the
// library's symbols). ARTIST expands the two sums into LinearResourceAllocator::DoAllocate and keeps one copy of the
// difference of two resources, 0x82B63FF8: {offset, 1} for each lane.
inline ResourceDescriptor operator+(const ResourceDescriptor& lrLhs, const ResourceDescriptor& lrRhs)
{
    ResourceDescriptor lSum = lrLhs;
    lSum += lrRhs;
    return lSum;
}

inline Resource operator+(const Resource& lrResource, const ResourceDescriptor& lrDescriptor)
{
    Resource lSum = lrResource;
    lSum += lrDescriptor;
    return lSum;
}

inline ResourceDescriptor operator-(const Resource& lrLhs, const Resource& lrRhs)
{
    ResourceDescriptor lDifference;
    for (uint32_t luIndex = 0; luIndex < KU_RESOURCE_LANE_COUNT; ++luIndex)
    {
        const uint32_t luOffset = MemCalculateOffset(lrLhs.GetBaseResource(luIndex), lrRhs.GetBaseResource(luIndex));
        lDifference.GetBaseResourceDescriptor(luIndex) = BaseResourceDescriptor(luOffset, 1);
    }
    return lDifference;
}
// --------------------------------------------------------------------------

struct DefaultSystemAllocatorInitializer {  // sizeof = 1
    uint8_t _pad0[1];  // +0

    // ADDITIVE (member fn, no storage): the X360 lazy installer @0x82BBD160 that points
    // ResourceAllocatorRegistry::s_defaultAllocator at the static native system allocator
    // the first time it runs. Declaring it does not change sizeof (no data members added).
    DefaultSystemAllocatorInitializer();
};
RW_SIZE_ASSERT(rw::DefaultSystemAllocatorInitializer, 1);

struct Exception {  // sizeof = 48 on the x64 host
    void* __vftable;  // +0
    void* m_pMsg;  // +8
    void* m_pFile;  // +16
    void* m_pFunc;  // +24
    uint32_t m_Line;  // +32
    uint8_t _pad0[4];  // +36
    void* m_pWhere;  // +40
};
RW_SIZE_ASSERT(rw::Exception, 48);

struct DocException {  // sizeof = 56 on the x64 host
    ::rw::Exception field_0x0;  // +0
    uint32_t m_messageId;  // +48
    uint8_t _pad0[4];  // +52
};
RW_SIZE_ASSERT(rw::DocException, 56);

struct DocException_vtbl {  // sizeof = 8 on the x64 host
    void* _rw__DocException;  // +0
};
RW_SIZE_ASSERT(rw::DocException_vtbl, 8);

struct DocMessage {  // sizeof = 16 on the x64 host
    void* m_file;  // +0
    uint32_t m_line;  // +8
    uint8_t _pad0[4];  // +12
};
RW_SIZE_ASSERT(rw::DocMessage, 16);

struct DocMessageData {  // sizeof = 8 on the x64 host
    void* m_messageHandler;  // +0
};
RW_SIZE_ASSERT(rw::DocMessageData, 8);

struct Exception_vtbl {  // sizeof = 8 on the x64 host
    void* _rw__Exception;  // +0
};
RW_SIZE_ASSERT(rw::Exception_vtbl, 8);

struct LLLink {  // sizeof = 24 on the x64 host
    void* next;  // +0
    void* prev;  // +8
    void* data;  // +16
};
RW_SIZE_ASSERT(rw::LLLink, 24);

struct LinkListTag {  // sizeof = 24 on the x64 host
    ::rw::LLLink terminator;  // +0
};
RW_SIZE_ASSERT(rw::LinkListTag, 24);

struct FreeList {  // sizeof = 80 on the x64 host
    ::rw::LLLink link;  // +0
    uint32_t entrySize;  // +24
    uint32_t entriesPerBlock;  // +28
    uint32_t maxBlocks;  // +32
    uint32_t alignment;  // +36
    uint32_t hint;  // +40
    uint32_t heapSize;  // +44
    ::rw::LinkListTag blockList;  // +48
    uint32_t flags;  // +72
    uint8_t _pad0[4];  // +76
};
RW_SIZE_ASSERT(rw::FreeList, 80);

// ARTIST vtable off_82181118 fixes the resource-allocator method order used by every
// concrete allocator in the game:
//   [0] deleting destructor, [1] Alloc(size,name,flags,alignment,type),
//   [2] Alloc(size,name,flags), [3] Free(pointer,size), [4] DoAllocate,
//   [5] DoFree, [6] DoFreeDisposable.
// The interface is one host pointer wide. The helper bodies below are reconstructed from
// ARTIST 0x8266AC50, 0x8266ABD8, 0x82666128 and 0x826645F8.
struct IResourceAllocator : EA::Allocator::ICoreAllocator {  // one host vptr
    ~IResourceAllocator()  {}
    // DecFIGS resourceallocator.h:122 / :116 / :129 / :151 (virtual Alloc, Alloc, Free; Free(void*) direct):
    // defined in the class, as ARTIST's copies show: the game objects whose allocator classes inherit
    // them emit the out-of-line copies 0x8266AC50 / 0x8266ABD8 / 0x82666128 / 0x8227D048.
    // ARTIST @0x8266AC50. The extended helper builds a lane-zero descriptor from size/alignment,
    // dispatches the allocator's DoAllocate slot, and returns lane zero. The flags and resource-type
    // arguments are present in the ABI but unused by this body.
    void* Alloc(size_t luSize, const char* lpcName, uint32_t /*luFlags*/,
                uint32_t luAlignment, uint32_t /*luAlignmentOffset*/ = 0)
    {
        const ResourceDescriptor lDescriptor(static_cast<uint32_t>(luSize), luAlignment);
        return DoAllocate(lDescriptor, lpcName).m_baseResources[0];
    }
    // ARTIST @0x8266ABD8. The short helper is the same lane-zero carve with the descriptor's identity
    // alignment (one); its flags argument is unused.
    void* Alloc(size_t luSize, const char* lpcName, uint32_t /*luFlags*/)
    {
        const ResourceDescriptor lDescriptor(static_cast<uint32_t>(luSize), 1u);
        return DoAllocate(lDescriptor, lpcName).m_baseResources[0];
    }
    // The virtual Free(pointer, size) at 0x82666128 and the direct Free(pointer) at 0x8227D048 both
    // pass the pointer in lane zero to the virtual DoFree.
    void Free(void* lpBlock, size_t /*luSizeOrFlags*/)
    {
        Free(lpBlock);
    }
    void Free(void* lpBlock)
    {
        Resource lResource(lpBlock);
        DoFree(lResource);
    }

    // DecFIGS resourceallocator.h:91/139; ARTIST callers dispatch these
    // directly through DoAllocate (+0x10) / DoFree (+0x14).
    Resource Allocate(const ResourceDescriptor& lrDescriptor, const char* lpcName)
    {
        return DoAllocate(lrDescriptor, lpcName);
    }
    void Free(const Resource& lrResource)
    {
        DoFree(lrResource);
    }

    // X360 @0x823FF7D0; DecFIGS resourceallocator.h:178. Build the original
    // five-lane descriptor, dispatch DoAllocate, and return the lane-zero pointer
    // that DecFIGS names MemoryResource.
    void* AllocateMemoryResource(uint32_t luSize, uint32_t luAlignment,
                                 const char* lpcName)
    {
        return DoAllocate(ResourceDescriptor(luSize, luAlignment), lpcName).GetMemoryResource();
    }

    // DecFIGS resourceallocator.h:188 declares the single-lane wrapper.
    void FreeMemoryResource(void* lpMemoryResource)
    {
        Resource lResource;
        lResource.m_baseResources[0] = lpMemoryResource;
        DoFree(lResource);
    }

    virtual ::rw::Resource DoAllocate(const ::rw::ResourceDescriptor& lrDescriptor,
                                      const char* lpcName);
    virtual void DoFree(const ::rw::Resource& /*lrResource*/) {}
    // ARTIST @0x826645F8 (DecFIGS resourceallocator.h:310). Disposable lanes one and four are transferred
    // into a temporary Resource, cleared in the caller's Resource, then released through DoFree.
    virtual void DoFreeDisposable(::rw::Resource& lrResource)
    {
        Resource lDisposable(0);
        for (uint32_t luLane = 0; luLane < KU_RESOURCE_LANE_COUNT; ++luLane)
        {
            const bool lbDisposable = luLane == 1u || luLane == 4u;
            if (lbDisposable)
            {
                lDisposable.m_baseResources[luLane] = lrResource.m_baseResources[luLane];
                lrResource.m_baseResources[luLane] = 0;
            }
        }
        DoFree(lDisposable);
    }
};
RW_SIZE_ASSERT(rw::IResourceAllocator, 8);

struct IResourceAllocator_vtbl {  // Paradise seven-slot vtable image on x64
    void* _rw__IResourceAllocator;  // +0
    void* Alloc;  // +8
    void* Alloc_2;  // +16
    void* Free;  // +24
    void* DoAllocate;  // +32
    void* DoFree;  // +40
    void* DoFreeDisposable;  // +48
};
RW_SIZE_ASSERT(rw::IResourceAllocator_vtbl, 56);

// ARTIST shows real public derivation and overrides the DoAllocate/DoFree slots.
struct LinearResourceAllocator : IResourceAllocator {  // ARTIST object size 0x94
    LinearResourceAllocator(const Resource& lrResource, const ResourceDescriptor& lrCapacity);
    ::rw::Resource m_heapResource;  // +4
    ::rw::ResourceDescriptor m_heapCapacity;  // +24
    ::rw::ResourceDescriptor m_currentUsage;  // +64
    ::rw::ResourceDescriptor m_paddingUsed;  // +104
    uint32_t m_numAllocations;  // +144

    // ARTIST 0x82BBCD90 / 0x82BBCE30 reserve the aligned allocator object in lane
    // zero, then placement-construct it with the adjusted heap bases and original
    // capacity. Both routines reserve 0x94 bytes before applying alignment.
    // The returned descriptor carries the backing size including the object reserve.
    static ResourceDescriptor GetResourceDescriptor(const ResourceDescriptor& lrCapacity);
    // PS3 symbol `rw::LinearResourceAllocator::GetResourceDescriptor(const Resource&, const ResourceDescriptor&)`
    // (DecFIGS 0xDC134C, a body that ignores both arguments and returns {sizeof(LinearResourceAllocator), 4});
    // ARTIST 0x82BBCF10 is the same shape ({0x94, 4}), called by ScratchPool::GetOverheadMemoryRequired 0x828E2BE8
    // with (Options::mResource, Options::mDescriptor).
    static ResourceDescriptor GetResourceDescriptor(const Resource& lrResource, const ResourceDescriptor& lrCapacity);
    static LinearResourceAllocator* Initialize(const Resource& lrResource, const ResourceDescriptor& lrCapacity);
    const Resource& GetLinearHeapBase() const;
    ResourceDescriptor GetCapacity() const;
    ResourceDescriptor GetCurrentUsage() const;
    ResourceDescriptor GetAvailable() const; // ARTIST82BBC840, capacity minus usage.

    // The vtable's DoAllocate slot ([6] +48, ?DoAllocate@LinearResourceAllocator@rw@@MEAA...
    // -- the override the PDB vtable dump above proves): carve one Resource matching the
    // descriptor by bumping each per-type pool. Consumers that only hold the abstract
    // IResourceAllocator* (TriangleCacheManager::Prepare's "CachedObjectSlots" carve) reach
    // the linear pools through this. ARTIST 0x82BBCF50 validates all five proposed
    // lane extents before committing usage, padding and one resource allocation count.
    virtual ::rw::Resource DoAllocate(const ::rw::ResourceDescriptor& lrDescriptor, const char* lpcName) ;
    virtual void DoFree(const ::rw::Resource& lrResource) ;
};
CGS_STATIC_ASSERT((sizeof(rw::LinearResourceAllocator) == 0x94), "ARTIST linear allocator size");

struct LinearResourceAllocator_vtbl {  // Paradise seven-slot vtable image on x64
    void* _rw__LinearResourceAllocator;  // +0
    void* Alloc;  // +8
    void* Alloc_2;  // +16
    void* Free;  // +24
    void* DoAllocate;  // +32
    void* DoFree;  // +40
    void* DoFreeDisposable;  // +48
};
RW_SIZE_ASSERT(rw::LinearResourceAllocator_vtbl, 56);

// struct RGBA: rw/core/base/detail/hosttype.h (its DWARF home), included above.
RW_SIZE_ASSERT(rw::RGBA, 4);

struct IResourceAllocator;  // fwd (defined above)

struct ResourceAllocatorRegistry {  // sizeof = 1
    uint8_t _pad0[1];  // +0

    // ADDITIVE (static -> does not affect sizeof): the process-wide default resource
    // allocator slot. rw::DefaultSystemAllocatorInitializer's ctor (X360 @0x82BBD160)
    // points this at the platform-native allocator instance the first time
    // rw::ResourceAllocatorRegistry::GetDefaultAllocator runs, if it is still null.
    static ::rw::IResourceAllocator* s_defaultAllocator;

    // ADDITIVE (static member fns, no storage -> sizeof unchanged): the registry
    // accessors. GetDefaultAllocator (X360 @0x82BBD1E0) lazily runs the
    // DefaultSystemAllocatorInitializer once (guarded) then returns the slot;
    // SetDefaultAllocator (X360 @0x82BBC490) overwrites the slot.
    static ::rw::IResourceAllocator* GetDefaultAllocator();
    static void SetDefaultAllocator(::rw::IResourceAllocator* lpAllocator);
};
RW_SIZE_ASSERT(rw::ResourceAllocatorRegistry, 1);

// DecFIGS resourceallocatorregistry.h: the default allocator as a reference (header inline). ARTIST's callers fetch it before they
// evaluate Allocate's arguments (CgsGui::AptRenderHandler::Render 0x8285975C, 0x8285989C).
inline ::rw::IResourceAllocator& GetDefaultAllocator() { return *ResourceAllocatorRegistry::GetDefaultAllocator(); }

// ARTIST's process default is Xbox2NativeSystemAllocator. Its allocation/free
// bodies are 0x82BBCA38/0x82BBCAE8 and lane two uses XMem physical memory.
struct Xbox2NativeSystemAllocator : IResourceAllocator {
    ::rw::Resource DoAllocate(const ::rw::ResourceDescriptor& lrDescriptor,
                              const char* lpcName) ;
    void DoFree(const ::rw::Resource& lrResource) ;
};
RW_SIZE_ASSERT(rw::Xbox2NativeSystemAllocator, 8);

// PC-native default. This preserves Paradise's five-lane resource contract and
// seven-slot interface while using the host CRT for the platform allocation leaf.
struct SystemAllocatorGeneric : IResourceAllocator {
    ::rw::Resource DoAllocate(const ::rw::ResourceDescriptor& lrDescriptor,
                              const char* lpcName) ;
    void DoFree(const ::rw::Resource& lrResource) ;
};
RW_SIZE_ASSERT(rw::SystemAllocatorGeneric, 8);

struct TargetResource {
    void* m_baseResources[KU_RESOURCE_LANE_COUNT];
};
RW_SIZE_ASSERT(rw::TargetResource, 40);

struct ThrowDocException {  // sizeof = 24 on the x64 host
    void* m_file;  // +0
    void* m_function;  // +8
    uint32_t m_line;  // +16
    uint8_t _pad0[4];  // +20
};
RW_SIZE_ASSERT(rw::ThrowDocException, 24);

struct ZeroingSystemAllocatorGeneric : SystemAllocatorGeneric {
    ::rw::Resource DoAllocate(const ::rw::ResourceDescriptor& lrDescriptor,
                              const char* lpcName) ;
};
RW_SIZE_ASSERT(rw::ZeroingSystemAllocatorGeneric, 8);
}  // namespace rw
namespace rw { namespace core {

struct IStringAllocator {  // sizeof = 8 on the x64 host
    void* __vftable;  // +0
};
RW_SIZE_ASSERT(rw::core::IStringAllocator, 8);

struct IStringAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__IStringAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::IStringAllocator_vtbl, 80);

struct IWStringAllocator {  // sizeof = 8 on the x64 host
    void* __vftable;  // +0
};
RW_SIZE_ASSERT(rw::core::IWStringAllocator, 8);

struct IWStringAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__IWStringAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::IWStringAllocator_vtbl, 80);

struct String {  // sizeof = 16 on the x64 host
    void* mAllocator;  // +0
    void* mString;  // +8
};
RW_SIZE_ASSERT(rw::core::String, 16);

// vtable ??_7StringConstAllocator@core@rw@@6B@ @ 000131a8 (9 entries):
//   [ 0] +0   ?Modify@StringConstAllocator@core@rw@@UEAAXPEAPEAD@Z
//   [ 1] +8   ?Allocate@StringConstAllocator@core@rw@@UEAAPEAD_K@Z
//   [ 2] +16  ?Deallocate@StringConstAllocator@core@rw@@UEAAXPEAD@Z
//   [ 3] +24  ?GetAllocatorType@StringConstAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@StringConstAllocator@core@rw@@UEAAXAEAVString@23@PEAPEADAEBV423@PEAD@Z
//   [ 5] +40  ?Compare@StringConstAllocator@core@rw@@UEAAHPEBD0@Z
//   [ 6] +48  ?SetLength@StringConstAllocator@core@rw@@UEAAXPEAD_K@Z
//   [ 7] +56  ?GetLength@StringConstAllocator@core@rw@@UEBA_KPEBD@Z
//   [ 8] +64  ?GetCapacity@StringConstAllocator@core@rw@@UEBA_KPEBD@Z
struct StringConstAllocator {  // sizeof = 8 on the x64 host
    ::rw::core::IStringAllocator field_0x0;  // +0
};
RW_SIZE_ASSERT(rw::core::StringConstAllocator, 8);

struct StringConstAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__StringConstAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::StringConstAllocator_vtbl, 80);

// vtable ??_7StringCoreAllocator@core@rw@@6B@ @ 00013108 (9 entries):
//   [ 0] +0   ?Modify@StringCoreAllocator@core@rw@@UEAAXPEAPEAD@Z
//   [ 1] +8   ?Allocate@StringCoreAllocator@core@rw@@UEAAPEAD_K@Z
//   [ 2] +16  ?Deallocate@StringCoreAllocator@core@rw@@UEAAXPEAD@Z
//   [ 3] +24  ?GetAllocatorType@StringCoreAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@StringCoreAllocator@core@rw@@UEAAXAEAVString@23@PEAPEADAEBV423@PEAD@Z
//   [ 5] +40  ?Compare@StringCoreAllocator@core@rw@@UEAAHPEBD0@Z
//   [ 6] +48  ?SetLength@StringCoreAllocator@core@rw@@UEAAXPEAD_K@Z
//   [ 7] +56  ?GetLength@StringCoreAllocator@core@rw@@UEBA_KPEBD@Z
//   [ 8] +64  ?GetCapacity@StringCoreAllocator@core@rw@@UEBA_KPEBD@Z
struct StringCoreAllocator {  // sizeof = 16 on the x64 host
    ::rw::core::IStringAllocator field_0x0;  // +0
    void* mCoreAllocator;  // +8
};
RW_SIZE_ASSERT(rw::core::StringCoreAllocator, 16);

struct StringCoreAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__StringCoreAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::StringCoreAllocator_vtbl, 80);

// vtable ??_7StringFixedAllocator@core@rw@@6B@ @ 000131f8 (9 entries):
//   [ 0] +0   ?Modify@StringFixedAllocator@core@rw@@UEAAXPEAPEAD@Z
//   [ 1] +8   ?Allocate@StringFixedAllocator@core@rw@@UEAAPEAD_K@Z
//   [ 2] +16  ?Deallocate@StringFixedAllocator@core@rw@@UEAAXPEAD@Z
//   [ 3] +24  ?GetAllocatorType@StringFixedAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@StringFixedAllocator@core@rw@@UEAAXAEAVString@23@PEAPEADAEBV423@PEAD@Z
//   [ 5] +40  ?Compare@StringFixedAllocator@core@rw@@UEAAHPEBD0@Z
//   [ 6] +48  ?SetLength@StringFixedAllocator@core@rw@@UEAAXPEAD_K@Z
//   [ 7] +56  ?GetLength@StringFixedAllocator@core@rw@@UEBA_KPEBD@Z
//   [ 8] +64  ?GetCapacity@StringFixedAllocator@core@rw@@UEBA_KPEBD@Z
struct StringFixedAllocator {  // sizeof = 8 on the x64 host
    ::rw::core::IStringAllocator field_0x0;  // +0
};
RW_SIZE_ASSERT(rw::core::StringFixedAllocator, 8);

struct StringFixedAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__StringFixedAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::StringFixedAllocator_vtbl, 80);

// vtable ??_7StringRefAllocator@core@rw@@6B@ @ 00013158 (9 entries):
//   [ 0] +0   ?Modify@StringRefAllocator@core@rw@@UEAAXPEAPEAD@Z
//   [ 1] +8   ?Allocate@StringRefAllocator@core@rw@@UEAAPEAD_K@Z
//   [ 2] +16  ?Deallocate@StringRefAllocator@core@rw@@UEAAXPEAD@Z
//   [ 3] +24  ?GetAllocatorType@StringRefAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@StringRefAllocator@core@rw@@UEAAXAEAVString@23@PEAPEADAEBV423@PEAD@Z
//   [ 5] +40  ?Compare@StringRefAllocator@core@rw@@UEAAHPEBD0@Z
//   [ 6] +48  ?SetLength@StringRefAllocator@core@rw@@UEAAXPEAD_K@Z
//   [ 7] +56  ?GetLength@StringRefAllocator@core@rw@@UEBA_KPEBD@Z
//   [ 8] +64  ?GetCapacity@StringRefAllocator@core@rw@@UEBA_KPEBD@Z
struct StringRefAllocator {  // sizeof = 16 on the x64 host
    ::rw::core::IStringAllocator field_0x0;  // +0
    void* mCoreAllocator;  // +8
};
RW_SIZE_ASSERT(rw::core::StringRefAllocator, 16);

struct StringRefAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__StringRefAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::StringRefAllocator_vtbl, 80);

struct WString {  // sizeof = 16 on the x64 host
    void* mAllocator;  // +0
    void* mWString;  // +8
};
RW_SIZE_ASSERT(rw::core::WString, 16);

// vtable ??_7WStringConstAllocator@core@rw@@6B@ @ 00013338 (9 entries):
//   [ 0] +0   ?Modify@WStringConstAllocator@core@rw@@UEAAXPEAPEA_W@Z
//   [ 1] +8   ?Allocate@WStringConstAllocator@core@rw@@UEAAPEA_W_K@Z
//   [ 2] +16  ?Deallocate@WStringConstAllocator@core@rw@@UEAAXPEA_W@Z
//   [ 3] +24  ?GetAllocatorType@WStringConstAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@WStringConstAllocator@core@rw@@UEAAXAEAVWString@23@PEAPEA_WAEBV423@PEA_W@Z
//   [ 5] +40  ?Compare@WStringConstAllocator@core@rw@@UEAAHPEB_W0@Z
//   [ 6] +48  ?SetLength@WStringConstAllocator@core@rw@@UEAAXPEA_W_K@Z
//   [ 7] +56  ?GetLength@WStringConstAllocator@core@rw@@UEBA_KPEB_W@Z
//   [ 8] +64  ?GetCapacity@WStringConstAllocator@core@rw@@UEBA_KPEB_W@Z
struct WStringConstAllocator {  // sizeof = 8 on the x64 host
    ::rw::core::IWStringAllocator field_0x0;  // +0
};
RW_SIZE_ASSERT(rw::core::WStringConstAllocator, 8);

struct WStringConstAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__WStringConstAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::WStringConstAllocator_vtbl, 80);

// vtable ??_7WStringCoreAllocator@core@rw@@6B@ @ 00013298 (9 entries):
//   [ 0] +0   ?Modify@WStringCoreAllocator@core@rw@@UEAAXPEAPEA_W@Z
//   [ 1] +8   ?Allocate@WStringCoreAllocator@core@rw@@UEAAPEA_W_K@Z
//   [ 2] +16  ?Deallocate@WStringCoreAllocator@core@rw@@UEAAXPEA_W@Z
//   [ 3] +24  ?GetAllocatorType@WStringCoreAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@WStringCoreAllocator@core@rw@@UEAAXAEAVWString@23@PEAPEA_WAEBV423@PEA_W@Z
//   [ 5] +40  ?Compare@WStringCoreAllocator@core@rw@@UEAAHPEB_W0@Z
//   [ 6] +48  ?SetLength@WStringCoreAllocator@core@rw@@UEAAXPEA_W_K@Z
//   [ 7] +56  ?GetLength@WStringCoreAllocator@core@rw@@UEBA_KPEB_W@Z
//   [ 8] +64  ?GetCapacity@WStringCoreAllocator@core@rw@@UEBA_KPEB_W@Z
struct WStringCoreAllocator {  // sizeof = 16 on the x64 host
    ::rw::core::IWStringAllocator field_0x0;  // +0
    void* mCoreAllocator;  // +8
};
RW_SIZE_ASSERT(rw::core::WStringCoreAllocator, 16);

struct WStringCoreAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__WStringCoreAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::WStringCoreAllocator_vtbl, 80);

// vtable ??_7WStringFixedAllocator@core@rw@@6B@ @ 00013388 (9 entries):
//   [ 0] +0   ?Modify@WStringFixedAllocator@core@rw@@UEAAXPEAPEA_W@Z
//   [ 1] +8   ?Allocate@WStringFixedAllocator@core@rw@@UEAAPEA_W_K@Z
//   [ 2] +16  ?Deallocate@WStringFixedAllocator@core@rw@@UEAAXPEA_W@Z
//   [ 3] +24  ?GetAllocatorType@WStringFixedAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@WStringFixedAllocator@core@rw@@UEAAXAEAVWString@23@PEAPEA_WAEBV423@PEA_W@Z
//   [ 5] +40  ?Compare@WStringFixedAllocator@core@rw@@UEAAHPEB_W0@Z
//   [ 6] +48  ?SetLength@WStringFixedAllocator@core@rw@@UEAAXPEA_W_K@Z
//   [ 7] +56  ?GetLength@WStringFixedAllocator@core@rw@@UEBA_KPEB_W@Z
//   [ 8] +64  ?GetCapacity@WStringFixedAllocator@core@rw@@UEBA_KPEB_W@Z
struct WStringFixedAllocator {  // sizeof = 8 on the x64 host
    ::rw::core::IWStringAllocator field_0x0;  // +0
};
RW_SIZE_ASSERT(rw::core::WStringFixedAllocator, 8);

struct WStringFixedAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__WStringFixedAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::WStringFixedAllocator_vtbl, 80);

// vtable ??_7WStringRefAllocator@core@rw@@6B@ @ 000132e8 (9 entries):
//   [ 0] +0   ?Modify@WStringRefAllocator@core@rw@@UEAAXPEAPEA_W@Z
//   [ 1] +8   ?Allocate@WStringRefAllocator@core@rw@@UEAAPEA_W_K@Z
//   [ 2] +16  ?Deallocate@WStringRefAllocator@core@rw@@UEAAXPEA_W@Z
//   [ 3] +24  ?GetAllocatorType@WStringRefAllocator@core@rw@@UEBAIXZ
//   [ 4] +32  ?Assign@WStringRefAllocator@core@rw@@UEAAXAEAVWString@23@PEAPEA_WAEBV423@PEA_W@Z
//   [ 5] +40  ?Compare@WStringRefAllocator@core@rw@@UEAAHPEB_W0@Z
//   [ 6] +48  ?SetLength@WStringRefAllocator@core@rw@@UEAAXPEA_W_K@Z
//   [ 7] +56  ?GetLength@WStringRefAllocator@core@rw@@UEBA_KPEB_W@Z
//   [ 8] +64  ?GetCapacity@WStringRefAllocator@core@rw@@UEBA_KPEB_W@Z
struct WStringRefAllocator {  // sizeof = 16 on the x64 host
    ::rw::core::IWStringAllocator field_0x0;  // +0
    void* mCoreAllocator;  // +8
};
RW_SIZE_ASSERT(rw::core::WStringRefAllocator, 16);

struct WStringRefAllocator_vtbl {  // sizeof = 80 on the x64 host
    void* Modify;  // +0
    void* Allocate;  // +8
    void* Deallocate;  // +16
    void* GetAllocatorType;  // +24
    void* Assign;  // +32
    void* Compare;  // +40
    void* SetLength;  // +48
    void* GetLength;  // +56
    void* GetCapacity;  // +64
    void* _rw__core__WStringRefAllocator;  // +72
};
RW_SIZE_ASSERT(rw::core::WStringRefAllocator_vtbl, 80);
} }  // namespace rw::core
namespace rw { namespace core { namespace debug {

struct PrintOpts {  // sizeof = 6
    uint8_t mDate;  // +0
    uint8_t mTime;  // +1
    uint8_t mFile;  // +2
    uint8_t mLine;  // +3
    uint8_t mName;  // +4
    uint8_t mNewLine;  // +5
};
RW_SIZE_ASSERT(rw::core::debug::PrintOpts, 6);
} } }  // namespace rw::core::debug
namespace rw { namespace core { namespace debug { namespace detail {

// DebugCriticalSection is SKIP_EMIT_BODY: the canonical hand-maintained wrapper (with
// Create/Enter/Leave) lives in rw/core/debug/DebugCriticalSection.h (#included above): DWARF's
// `int32_t mValid; char mData[32]`, 36 bytes on Xenon. Emitting a second body here would be an
// ODR redefinition (C2011).
} } } }  // namespace rw::core::debug::detail
namespace rw { namespace core { namespace debug {

struct Device;

// DecFIGS channel.h:42, members :100..:114 in this order, naturally aligned on the 32-bit target. ARTIST reads the
// file-name pointer at +0x6C and the line at +0x70 (Formatter::Format 0x82BBC1E4), the has-info flag at +9 and the name at
// +0x0A, and copies the six PrintOpts bytes from +0x98 (0x82BBC130): +0x74 is the critical section, 36 bytes
// (DebugCriticalSection). The earlier x64-host padding (a 6-byte pad before the device list, a 2-byte tail) put the
// file name at +0x70 and the options at +0x94.
struct Channel {  // sizeof = 0x9E (0xA0 with its 4-byte alignment)
    uint32_t mDeviceCount;  // +0x00
    uint32_t mIndex;  // +0x04
    uint8_t mEnabled;  // +0x08
    uint8_t mHaveInfo;  // +0x09
    uint8_t mName[32];  // +0x0A
    ::rw::core::debug::Device* mDeviceList[16];  // +0x2C
    const char* mFileName;  // +0x6C
    uint32_t mLine;  // +0x70
    ::rw::core::debug::detail::DebugCriticalSection mCriticalSection;  // +0x74
    ::rw::core::debug::PrintOpts mPrintOpts;  // +0x98
};
CGS_STATIC_ASSERT((offsetof(rw::core::debug::Channel, mFileName) == 0x6C), "DWARF Channel::mFileName (ARTIST 0x82BBC1E4)");
CGS_STATIC_ASSERT((offsetof(rw::core::debug::Channel, mPrintOpts) == 0x98), "DWARF Channel::mPrintOpts (ARTIST 0x82BBC130)");

// vtable ??_7Device@debug@core@rw@@6B@ @ 00012ab0 (2 entries):
//   [ 1] +8   ?OutputData@Device@debug@core@rw@@UEAAXPEBX_K@Z
//   [ 2] +16  ?Flush@Device@debug@core@rw@@UEAAXXZ
struct Device {  // sizeof = 112 on the x64 host
    void* __vftable;  // +0
    uint8_t mEnabled;  // +8
    uint8_t _pad0[7];  // +9
    void* mFormatter;  // +16
    void* mMsgBuffer;  // +24
    uint64_t mMsgBufLen;  // +32
    void* mOutBuffer;  // +40
    void* mOutBufP;  // +48
    uint64_t mOutBufLen;  // +56
    ::rw::core::debug::detail::DebugCriticalSection mCriticalSection;  // +64
    uint8_t _pad1[4];  // +108
};
RW_SIZE_ASSERT(rw::core::debug::Device, 112);

struct ConsoleDevice {  // sizeof = 112 on the x64 host
    ::rw::core::debug::Device field_0x0;  // +0
};
RW_SIZE_ASSERT(rw::core::debug::ConsoleDevice, 112);

struct ConsoleDevice_vtbl {  // sizeof = 32 on the x64 host
    void* _rw__core__debug__ConsoleDevice;  // +0
    void* OutputData;  // +8
    void* Flush;  // +16
    void* Output;  // +24
};
RW_SIZE_ASSERT(rw::core::debug::ConsoleDevice_vtbl, 32);

struct Device_vtbl {  // sizeof = 32 on the x64 host
    void* _rw__core__debug__Device;  // +0
    void* OutputData;  // +8
    void* Flush;  // +16
    void* Output;  // +24
};
RW_SIZE_ASSERT(rw::core::debug::Device_vtbl, 32);

// vtable ??_7FileDevice@debug@core@rw@@6B@ @ 00012fc8 (3 entries):
//   [ 1] +8   ?OutputData@Device@debug@core@rw@@UEAAXPEBX_K@Z
//   [ 2] +16  ?Flush@FileDevice@debug@core@rw@@UEAAXXZ
//   [ 3] +24  ?Output@FileDevice@debug@core@rw@@EEAAXPEBX_K@Z
struct FileDevice {  // sizeof = 120 on the x64 host
    ::rw::core::debug::Device field_0x0;  // +0
    uint32_t mHandle;  // +112
    uint8_t _pad0[4];  // +116
};
RW_SIZE_ASSERT(rw::core::debug::FileDevice, 120);

struct FileDevice_vtbl {  // sizeof = 32 on the x64 host
    void* _rw__core__debug__FileDevice;  // +0
    void* OutputData;  // +8
    void* Flush;  // +16
    void* Output;  // +24
};
RW_SIZE_ASSERT(rw::core::debug::FileDevice_vtbl, 32);

struct IFormatter {  // sizeof = 8 (retained x64 symbol export)
    virtual bool Format(char* lpBuffer, size_t luBufferLength, ::rw::core::debug::Channel* lpChannel,
                        const char* lpcFormat, va_list lArgs) = 0;
    virtual ~IFormatter() {}

    static void* operator new(size_t luSize);
    static void  operator delete(void* lpBlock);
};
RW_SIZE_ASSERT(rw::core::debug::IFormatter, 8);

// vtable ??_7Formatter@debug@core@rw@@6B@ @ 00012ad0 (1 entries):
//   [ 0] +0   ?Format@Formatter@debug@core@rw@@UEAA_NPEAD_KPEAVChannel@234@PEBD0@Z
struct Formatter : IFormatter {  // sizeof = 8 (retained x64 symbol export)
    bool Format(char* lpBuffer, size_t luBufferLength, ::rw::core::debug::Channel* lpChannel,
                const char* lpcFormat, va_list lArgs) ;
    ~Formatter()  {}
};
RW_SIZE_ASSERT(rw::core::debug::Formatter, 8);

struct Formatter_vtbl {  // sizeof = 16 on the x64 host
    void* Format;  // +0
    void* _rw__core__debug__Formatter;  // +8
};
RW_SIZE_ASSERT(rw::core::debug::Formatter_vtbl, 16);

struct IFormatter_vtbl {  // sizeof = 16 on the x64 host
    void* Format;  // +0
    void* _rw__core__debug__IFormatter;  // +8
};
RW_SIZE_ASSERT(rw::core::debug::IFormatter_vtbl, 16);

struct Manager {  // sizeof = 1
    uint8_t _pad0[1];  // +0

    // ADDITIVE (static member fn, no storage -> sizeof unchanged): the debug-subsystem
    // bring-up entry point (X360 rw::core::debug::Manager::CreateInstance @0x82BBD380).
    // Records the supplied resource allocator as the subsystem allocator, then constructs
    // the singleton IFormatter through it. Body in renderware/src/rw/core/debug/Manager.cpp.
    static int CreateInstance(::rw::IResourceAllocator* lpAllocator);

    // DecFIGS manager.h:266/267 (PS3 _ZN2rw4core5debug7Manager10sAllocatorE / sFormatterE):
    // the subsystem allocator (X360 0x8327F044) and the singleton formatter (0x8327F048).
    static ::rw::IResourceAllocator* sAllocator;
    static IFormatter* sFormatter;
};
RW_SIZE_ASSERT(rw::core::debug::Manager, 1);
} } }  // namespace rw::core::debug
namespace rw {

struct int128_t {  // sizeof = 16
    uint64_t m_low;  // +0
    uint64_t m_high;  // +8
};
RW_SIZE_ASSERT(rw::int128_t, 16);
}  // namespace rw
namespace rw { namespace internal { namespace memory {

struct Profile {  // sizeof = 1
    uint8_t _pad0[1];  // +0
};
RW_SIZE_ASSERT(rw::internal::memory::Profile, 1);
} } }  // namespace rw::internal::memory
namespace rw {

struct rwDebugPrintHelper {  // sizeof = 1024
    uint8_t m_buf[1024];  // +0
};
RW_SIZE_ASSERT(rw::rwDebugPrintHelper, 1024);
}  // namespace rw
namespace rw { namespace shared_globals { namespace internal {

struct OSGlobalNode {  // ARTIST/DecFIGS native node: 16 bytes
    void* mpNext;  // +0
    void* mpPrev;  // +4
    uint32_t mOSGlobalID;  // +8
    uint32_t mOSGlobalRefCount;  // +12
};
CGS_STATIC_ASSERT(sizeof(OSGlobalNode) == 16, "ARTIST OSGlobalNode size");
} } }  // namespace rw::shared_globals::internal
namespace rw {

struct uint128_t {  // sizeof = 16
    uint64_t m_low;  // +0
    uint64_t m_high;  // +8
};
RW_SIZE_ASSERT(rw::uint128_t, 16);
}  // namespace rw

#undef RW_SIZE_ASSERT
