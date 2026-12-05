#include "GameShared/GameClasses/System/Resource/CgsBinaryFileResource.h"
#include "GameShared/GameClasses/System/Resource/CgsAlignedBinaryFileResource.h"
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5> complete for the body

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x828EC990
//   (CgsResource::BinaryFileResourceType::GetSerialisedResourceDescriptor)
//
// Five-entry descriptor: entry 0 is { size = lpResource[0] + lpResource[1], alignment 4 };
// the remaining four are { 0, 1 }. The two leading u32s of the serialised binary-file
// resource are a header length and a payload length whose sum is the total block size.
// (The Hex-Rays pseudocode hides the 64-bit first store of { size, align=4 }; the layout
// is recovered from the PPC asm: the final `std` writes size@+0 / 4@+4, overwriting the
// {0,1} placeholders the earlier word stores wrote for entry 0.) Sibling of
// TextFileResourceType, which uses lpResource[0] + 5.

namespace CgsResource
{
    // A plain binary-file resource has no pointers to relocate, so the ctor leaves the Type defaults
    // and FixUp/FixDown are no-ops; concrete handlers (e.g. LuaCodeResourceType) add only GetTypeID.
    // Defining the full override set here lets BinaryFileResourceType's vtable link once a concrete
    // subclass is instantiated/registered.
    BinaryFileResourceType::BinaryFileResourceType()
        : Type()
    {
    }

    AlignedBinaryFileResourceType::AlignedBinaryFileResourceType()
        : BinaryFileResourceType()
    {
    }

    // Base id sentinel -- every concrete handler overrides this with its registry id.
    uint32_t BinaryFileResourceType::GetTypeID() const
    {
        return 0xFFFFFFFFu;
    }

    // Raw binary payloads carry no fix-up-able pointers -> both relocation passes are no-ops.
    void BinaryFileResourceType::FixUp(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
    }

    void BinaryFileResourceType::FixDown(void* /*lpResource*/, const rw::Resource& /*lrResource*/) const
    {
    }

    ResourceDescriptor BinaryFileResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        // DWARF cpp:63 `lpBinaryResource`: the record's payload size plus its header size (r8 = +0, r9 = +4).
        const BinaryFileResource* lpBinaryResource = static_cast<const BinaryFileResource*>(lpResource);
        const u32 luSize = lpBinaryResource->GetSize();

        // A returned temporary, DWARF resourcetarget.h:105: ARTIST seeds all five entries (0x828EC9A4..0x828EC9D8) and
        // replaces entry 0 with the {size, 4} temporary (0x828EC9CC..0x828EC9DC).
        return ResourceDescriptor(luSize, BinaryFileResource::ALIGNMENT);
    }
}
