// The resource types of RenderWare 4's core. DWARF: SDKs/EATech/include/native/ps3/rw/core/resource/resourcetarget.h (with baseresource.h).
// A header of its own, as there: the rwcollision units hold its table of lane names without EAThread's kTimeoutNone behind it
// (0x8218096C..0x821809D0 in the unit of the feature prisms), so they do not include the rest of rwcore.
#pragma once
#include <cstddef>
#include <cstdarg>
#include "types.hpp"
#include <coreallocator/icoreallocator_interface.h>
#include "rw/rwcore_enums.h"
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

} // namespace rw
