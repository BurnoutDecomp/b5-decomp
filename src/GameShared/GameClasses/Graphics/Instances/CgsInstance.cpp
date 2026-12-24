#include "GameShared/GameClasses/Graphics/Instances/CgsInstance.h"

#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed version assert
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (GetInstance bounds check)
#define CGS_ARTIST_CGSINSTANCE_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/Instances/CgsInstance.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsGraphics::InstanceList::FixUp       @ 0x827F9318 (load-time fix-up)
//   CgsGraphics::InstanceList::FixDown     @ 0x827F9478 (inverse load-time fix-up)
//   CgsGraphics::InstanceList::GetInstance @ 0x822A3D90 (indexed element accessor)
// Behaviour-faithful to the X360 pseudocode / asm. FixUp rebases the instance buffer
// slot up by the base address (only when non-zero) and tripwires the data version; FixDown is
// its inverse and additionally clears each instance's leading model handle (the model
// pointers are re-supplied by the bundle's import table on the way back in).
//
// The instance buffer slot is the console's 32-BIT on-disc slot -- see the layout note
// in CgsInstance.h. The relocation arithmetic runs in u32 exactly as the console does
// (the whole resource heap is reserved below 4 GB).

namespace CgsGraphics
{
    // X360 on-disk stride 80 == sizeof(Instance) (pinned by the header's static_assert).
    static const u32 kInstanceStride = sizeof(Instance);

    // DecFIGS CgsInstance.cpp:85. The PS3 body is a bare return; the list's loop over it leaves no code in ARTIST.
    void Instance::FixUp(void* /*lpBaseAddress*/)
    {
    }

    // DecFIGS CgsInstance.cpp:101; ARTIST 0x827F94A4 clears the model word of each element.
    void Instance::FixDown(void* /*lpBaseAddress*/)
    {
        mpModel.muSlot = 0;
    }

    // DecFIGS CgsInstance.cpp:152 (PS3 lines :155..:167), ARTIST 0x827F9318.
    void InstanceList::FixUp(void* lpBaseAddress)
    {
        if (mpaInstances)
        {
            mpaInstances = rw::RwPtrAddBasePtr<Instance>(mpaInstances, lpBaseAddress);
            for (u32 luCount = 0; luCount < muArraySize; ++luCount)
                mpaInstances[luCount].FixUp(lpBaseAddress);
        }
        CGS_ASSERT_STREAM_AT(muVersionNumber == KU_INSTANCE_DATA_VERSION_NUMBER,
            "Instance data version mismatch. Code version = " << KU_INSTANCE_DATA_VERSION_NUMBER
                << " Data version = " << muVersionNumber, CGS_ARTIST_CGSINSTANCE_FILE, 166);
    }

    // DecFIGS CgsInstance.cpp:179 (PS3 lines :181..:190), ARTIST 0x827F9478.
    void InstanceList::FixDown(void* lpBaseAddress)
    {
        if (mpaInstances)
        {
            for (u32 luCount = 0; luCount < muArraySize; ++luCount)
                mpaInstances[luCount].FixDown(lpBaseAddress);
            mpaInstances = rw::RwPtrSubtractBasePtr<Instance>(mpaInstances, lpBaseAddress);
        }
    }

    // GetInstance @ 0x822A3D90. Bounds-checks the index against muArraySize (a1[1],
    // the asm reads offset 4 -- the total entry count) and returns the address of the
    // luIndex-th Instance: mpaInstances + luIndex * 80. The asm computes the stride as
    // (luIndex + luIndex*4) << 4 == luIndex * 80 (CgsInstance.h:268 assert text).
    Instance* InstanceList::GetInstance(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muArraySize,
            "Instance index out of range",
                CGS_ARTIST_CGSINSTANCE_H_PATH, 268 /* ARTIST 0x822A3DC0 */);

        // ARTIST 0x822A3DD8..0x822A3DE8: the 80-byte element address as u32 arithmetic on the 4-byte slot.
        return reinterpret_cast<Instance*>(reinterpret_cast<uintptr_t>(mpaInstances) + luIndex * kInstanceStride);
    }
}
