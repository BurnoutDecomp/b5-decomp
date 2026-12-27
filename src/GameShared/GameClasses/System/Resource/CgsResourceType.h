#ifndef CGS_RESOURCE_TYPE_H
#define CGS_RESOURCE_TYPE_H

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::IResourceAllocator::AllocateMemoryResource, for the header-inline operator new

// Forward declarations: the resource-type virtuals take rw::Resource by reference
// and return the serialised descriptor by value, but a *declaration* only needs the
// name, not the complete type. A TU that defines or calls one of those virtuals
// includes the real rw header (rwcore_structs.h, which defines rw::Resource and the
// rw::BaseResourceDescriptors<N> template); a TU that only overrides GetTypeID does
// not, so this header stays dependency-light.
namespace rw
{
    struct Resource;
    struct IResourceAllocator;
    template <uint32_t Count> struct BaseResourceDescriptors;
    struct ResourceDescriptor;
}

namespace CgsResource
{
    // DWARF names a single `ResourceDescriptor` for the serialised descriptor the resource types return
    // by value and for rw::graphics::postfx::ColourCube::GetResourceDescriptor (rwgpfxcolourcube.h:21),
    // which is rw::ResourceDescriptor. ARTIST RwColourCubeResourceType::GetSerialisedResourceDescriptor
    // 0x828A8678 passes its own hidden result pointer straight into that function, so both return the
    // same type (rw::ResourceDescriptor derives from the five-entry rw::BaseResourceDescriptors<5>).
    typedef rw::ResourceDescriptor ResourceDescriptor;

    // Recovered from the DecFIGS DWARF (CgsResourceType.h).
    enum EDebugResourceCategory
    {
        E_DEBUGRESOURCECATEGORY_OVERHEAD = 0,
        E_DEBUGRESOURCECATEGORY_MATERIAL = 1,
        E_DEBUGRESOURCECATEGORY_MESH     = 2,
        E_DEBUGRESOURCECATEGORY_TEXTURE  = 3,
        E_DEBUGRESOURCECATEGORY_MISC     = 4,
        E_DEBUGRESOURCECATEGORY_DEBUG    = 5,
        E_DEBUGRESOURCECATEGORY_COUNT    = 6
    };

    // One name per category and one for their sum (ARTIST .data 0x82F340CC), defined in CgsResourceType.cpp (DWARF :29).
    extern const char* KAPC_DEBUGRESOURCECATEGORYNAMES[E_DEBUGRESOURCECATEGORY_COUNT + 1];

    // Polymorphic base of every resource-type handler. A concrete handler derives
    // from this (often via BinaryFileResourceType) and overrides the virtuals it
    // needs; GetTypeID is overridden by every handler to return its registry id.
    //
    // The 12 virtuals are declared in their X360 vtable order — DO NOT REORDER.
    // (operator delete exists on the real Type but is non-virtual and not needed
    // to compile against this base, so it is omitted.)
    class Type
    {
    public:
        // No user-declared constructor: DWARF lists CgsResource::Type::Type() and Type(const Type&) as implicit
        // members (no declaration line; CgsResourceType.h:108 is the struct). The implicit constructor stores
        // only the vtable pointer, which ARTIST expands inline at every handler constructor (RegisterResourceTypes
        // 0x82667EA8, PoolModule::PoolModule 0x827E07B8); the cached members are set by InitCachedValues.

        // Non-virtual, like the X360's: caches CanDefrag()/GetTypeID() into the
        // members the hot paths read (Pool::AllocateMemoryForResource reads the
        // cached flag at Type+4, the pool-module type table keys on the cached id
        // at Type+8). RegisterResourceTypes @0x82667EA8 runs it once per handler
        // right after construction; our TypeRegistry::Register is that seam.
        void InitCachedValues();

        virtual uint32_t               GetTypeID() const;
        virtual ResourceDescriptor     GetSerialisedResourceDescriptor(const void* lpResource) const;
        virtual bool                   DeSerialise(void* lpResource) const;
        virtual void                   FixDown(void* lpResource, const rw::Resource& lrResource) const;
        virtual void                   FixUp(void* lpResource, const rw::Resource& lrResource) const;
        virtual void                   PostFixUp(void* lpResource, const rw::Resource& lrResource) const;
        virtual void                   ReBase(void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest, ResourceDescriptor& lrSize, s32 liMemType) const;
        virtual uint32_t               GetImportCount(const void* lpResource) const;
        virtual void                   GetImportPointer(const void* lpResource, uint32_t luIndex, uint32_t* lpuOffset, const void** lppValue) const;
        virtual bool                   CanDefrag() const;
        virtual bool                   DebugValidate(const void* lpResource) const;
        virtual EDebugResourceCategory GetDebugResourceCategory() const;

        bool     GetCachedCanDefrag() const { return mbCachedCanDefrag; }
        uint32_t GetCachedId() const { return muCachedId; }

        // DWARF CgsResourceType.h:346 / :362 (public member templates, `T* FixUpPointer(const T*, const void*) const`):
        // the pointer-rebase helpers of the sound map, the voice hierarchy and the renderable resource types
        // (the _compile dumps instantiate FixUpPointer<StaticSoundEntity> / <SubRegionDescriptor> for the sound map).
        // They are NOT the rw::RwPtr helpers: ARTIST's sound-map FixUp adds with the base first at one site and the
        // pointer first at the other (0x826775E8 / 0x826775F0), which the RwPtr family does not produce.
        template<class PointerType> PointerType* FixUpPointer(const PointerType* lpPointer, const void* lpBase) const;
        template<class PointerType> PointerType* FixDownPointer(const PointerType* lpPointer, const void* lpBase) const;

        // Placement-new override that carves a Type out of a RenderWare resource allocator.
        // DWARF declares it in this header (CgsResourceType.h:314, no .cpp definition), so the body is
        // header-inline: ARTIST expands it inside PoolModule::Construct (0x828FC190..0x828FC1C4) and keeps one
        // out-of-line copy (0x82666180) for the callers whose unit the XDK declines to inline it into.
        // It builds a five-entry resource descriptor whose first entry is {m_size = luSize, m_alignment = 4}
        // and returns the main-memory base pointer of the carved resource.
        static void* operator new(size_t luSize, rw::IResourceAllocator* lpAllocator)
        {
            return lpAllocator->AllocateMemoryResource(static_cast<uint32_t>(luSize), 4, 0);
        }

    protected:
        void ReBaseTechniqueFixupWithOffset(void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest, ResourceDescriptor& lrSize, s32 liMemType) const;
        void ReBaseTechniqueFixDownAndCopy(void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest, ResourceDescriptor& lrSize, s32 liMemType) const;

    private:
        bool     mbCachedCanDefrag;
        uint32_t muCachedId;
    };

    template<class PointerType> inline PointerType* Type::FixUpPointer(const PointerType* lpPointer, const void* lpBase) const
    {
        return reinterpret_cast<PointerType*>(reinterpret_cast<intptr_t>(lpPointer) + reinterpret_cast<intptr_t>(lpBase));
    }

    template<class PointerType> inline PointerType* Type::FixDownPointer(const PointerType* lpPointer, const void* lpBase) const
    {
        return reinterpret_cast<PointerType*>(reinterpret_cast<intptr_t>(lpPointer) - reinterpret_cast<intptr_t>(lpBase));
    }
}

#endif
