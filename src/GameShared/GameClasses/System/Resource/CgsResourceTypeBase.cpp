#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "rw/rwcore_structs.h"   // rw::Resource, rw::BaseResourceDescriptors<5> (= ResourceDescriptor)
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"

// Default bodies for the CgsResource::Type polymorphic base. Concrete handlers (RwRaster, Font, ...)
// override the virtuals they implement; whatever they leave alone falls through to these no-op /
// identity defaults. The X360 caches CanDefrag()+GetTypeID() into mbCachedCanDefrag/muCachedId via a
// (non-virtual) InitCachedValues run after each handler is constructed (RegisterResourceTypes
// @0x82667EA8 news each handler then calls it); TypeRegistry::Register is our equivalent seam. The
// ctor still leaves safe defaults so an unregistered Type behaves like the old deferred state.

namespace CgsResource
{
    const char* KAPC_DEBUGRESOURCECATEGORYNAMES[E_DEBUGRESOURCECATEGORY_COUNT + 1] =   // ARTIST 0x82F340CC..0x82F340E4
    {
        "Overhead",
        "Materials",
        "Mesh",
        "Texture",
        "Misc",
        "Debug",
        "Total",
    };

    uint32_t Type::GetTypeID() const
    {
        return 0xFFFFFFFFu;   // every concrete handler overrides this with its registry id
    }

    ResourceDescriptor Type::GetSerialisedResourceDescriptor(const void* /*lpResource*/) const
    {
        return ResourceDescriptor();
    }

    bool Type::DeSerialise(void* /*lpResource*/) const
    {
        return true;
    }

    void Type::FixDown(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
        CGS_FAIL_STREAM_AT("This function has been made temporarilly none-pure so we can start writing defragging, but should never get called. You need to write it!\n",
                           "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceType.cpp", 216);
    }

    void Type::FixUp(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
    }

    void Type::PostFixUp(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
    }

    // ARTIST 828EDFC0: apply the moved memory lane's address delta through
    // the resource's virtual FixUp. Other lanes carry zero offsets.
    void Type::ReBase(void* lpResource, rw::Resource& lrSource, rw::Resource& lrDest,
                      ResourceDescriptor& /*lrSize*/, s32 liMemType) const
    {
        rw::Resource lOffset(static_cast<void*>(0));
        const u32 luDelta = reinterpret_cast<u32>(lrDest.m_baseResources[liMemType])
                          - reinterpret_cast<u32>(lrSource.m_baseResources[liMemType]);
        lOffset.m_baseResources[liMemType] = reinterpret_cast<void*>(luDelta);
        FixUp(lpResource, lOffset);
    }

    uint32_t Type::GetImportCount(const void* /*lpResource*/) const
    {
        return 0;
    }

    void Type::GetImportPointer(const void* /*lpResource*/, uint32_t /*luIndex*/,
                                uint32_t* lpuOffset, const void** lppValue) const
    {
        if (lpuOffset != 0) *lpuOffset = 0;
        if (lppValue != 0)  *lppValue = 0;
    }

    // X360 ground truth (ARTIST .i64, 2026-08-24): every one of the 76 registered handler
    // vtables points its CanDefrag slot (index 9, vtable+0x24) at the same 0x82C296C8
    // `li r3, 1; blr` -- CanDefrag is TRUE for every resource type, no handler overrides
    // it to false. The pool therefore allocates EVERY resource from the top of its heap
    // (Pool::AllocateMemoryForResource 0x828FDAC8 reads the cached Type+4 flag), and the
    // world/car/traffic pools defragment (CreatePools forces allow-defrag for ids 3/4/15).
    // The old `return false` here silently flipped every allocation to the bottom leg and
    // starved the (future) defragmenter of candidates.
    bool Type::CanDefrag() const
    {
        return true;
    }

    bool Type::DebugValidate(const void* /*lpResource*/) const
    {
        return true;
    }

    EDebugResourceCategory Type::GetDebugResourceCategory() const
    {
        return E_DEBUGRESOURCECATEGORY_MISC;
    }

    // ARTIST 0x828D9500 caches the virtual values and reports non-defragmentable types.
    void Type::InitCachedValues()
    {
        mbCachedCanDefrag = CanDefrag();
        muCachedId = GetTypeID();
        // PS3 lines 57 and 59: the message macro stands inside the test.
        if (!mbCachedCanDefrag)
        {
            if (CgsDev::Message::gxMessageFilterFlags & CgsDev::Message::KX_FILTER_GLOBAL)
                *CgsDev::Log::gpDebugPrint << "Type found that can't defrag\n";
        }
    }
}
