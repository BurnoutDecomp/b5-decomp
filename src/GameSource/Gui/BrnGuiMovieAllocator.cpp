#include "GameSource/Gui/BrnGuiMovieAllocator.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace BrnGui
{
    // (the destructor is the implicit one, see the header)

    // MovieAllocator::Construct is header-inline (ARTIST has no out-of-line copy;
    // MovieManager::Construct @0x824F95F0..95F4 resets the contained linear
    // allocator directly). These lines keep this file's line count for the
    // __LINE__ of its asserts.
    //

    // ARTIST 824F9780: both five-lane arguments are passed by value and read by lane number.
    bool MovieAllocator::Prepare(rw::Resource lResource, rw::ResourceDescriptor lDescriptor)
    {
        mMainAllocator.Construct(lResource.GetBaseResource(0),
            static_cast<s32>(lDescriptor.GetBaseResourceDescriptor(0).GetSize()));
        miMainAlignment = static_cast<s32>(lDescriptor.GetBaseResourceDescriptor(0).GetAlignment());
        // ARTIST824F97C8..97DC always creates the graphics arena, including
        // a zero-length region, before setting its requested alignment.
        mGraphicsAllocator.Create(lResource.GetBaseResource(2),
            lDescriptor.GetBaseResourceDescriptor(2).GetSize());
        mGraphicsAllocator.SetAlignment(lDescriptor.GetBaseResourceDescriptor(2).GetAlignment());
        return true;
    }

    // The two original allocator teardowns are inlined at 82507BB4..BBC4.
    bool MovieAllocator::Release()
    {
        mMainAllocator.Destruct();
        mGraphicsAllocator.Destruct();
        return true;
    }

    void MovieAllocator::Destruct()
    {
        Release();
    }

    // ARTIST 824F9808: zero all five lanes, then allocate main and graphics.
    rw::Resource MovieAllocator::DoAllocate(const rw::ResourceDescriptor& lResourceDescriptor, const char*)
    {
        rw::Resource lResource;
        // DecFIGS BrnGuiMovieManager.cpp:1084 and :1087 give the two size locals.
        // ARTIST 0x824F9820-0x824F9834 fetches both sizes before allocation.
        const u32 luMainMemory = lResourceDescriptor.GetBaseResourceDescriptor(0).GetSize();
        const u32 luGraphicsMemory = rw::BaseResourceDescriptor(lResourceDescriptor.GetBaseResourceDescriptor(2)).GetSize();
        if (luMainMemory != 0)
        {
            lResource.GetMemoryResource() = mMainAllocator.Malloc(static_cast<s32>(luMainMemory), miMainAlignment);
        }
        if (luGraphicsMemory != 0)
        {
            lResource.GetPhysicalMemoryResource() = mGraphicsAllocator.Malloc(luGraphicsMemory);
        }
        return lResource;
    }

    // ARTIST 824F9898: individual frees affect only main memory. The graphics
    // region, including movie texture storage, belongs to the enclosing arena.
    void MovieAllocator::DoFree(const rw::Resource& lrResource)
    {
        // ARTIST's asserts name BrnGuiMovieManager.cpp:1129/1134 (DoFree's original home) and
        // compare signed (cmpwi): they read rw::Resource's header-inline
        // GetPhysicalMemoryResource() / GetMemoryResource() (DecFIGS resourcetarget.h:313/:322).
        CGS_ASSERT_AT(lrResource.GetPhysicalMemoryResource() == 0, "lResource.GetPhysicalMemoryResource() == 0",
                      "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.cpp", 1129);
        CGS_ASSERT_AT(lrResource.GetMemoryResource() != 0, "lResource.GetMemoryResource()",
                      "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.cpp", 1134);
        mMainAllocator.Free(lrResource.GetMemoryResource());
    }

    void MovieAllocator::DoFreeDisposable(rw::Resource&)
    {
        CGS_FAIL_AT(
            "Not implemented",
                "..\\..\\..\\GameSource\\Gui/BrnGuiMovieManager.cpp", 1151 /* ARTIST 0x824F1914 */); // ARTIST 824F1900.

    }
}
