#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h"

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // shared AttribSys census-free
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h"           // CollectionList
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"           // Attrib::Collection (~Collection)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"  // ClassPrivate layout refcount
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                             // CGS_ASSERT

// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2).
//   Attrib::DatabasePrivate::`scalar deleting destructor' @ 0x8280CA40
//
// The X360 thunk is MSVC's scalar deleting destructor for the vtbl'd DatabasePrivate
// registry impl (the private object behind Attrib::Database; DWARF: struct
// Attrib::DatabasePrivate : public Database, sizeof == 172 / 0xAC). It runs the real
// virtual ~DatabasePrivate() (bl @ 0x8280CA5C, a separate AttribSys TU), then -- when the
// low should-free bit of the deleting flag is set -- decrements the shared AttribSys
// live-byte census by 172, refreshes the peak, NULL-checks the block (cmplwi r30,0 / beq
// at the X360 site), and only then frees the 172-byte object through the AttribSys package
// allocator with a NULL diagnostic tag, returning this. Because THIS site null-guards the
// free (unlike the sibling Database @ 0x828057A8 / ExportPolicy sites, which free
// unconditionally via FreeWithCensus), the free is routed through the null-guarded
// FreeWithCensusIf helper; the census decrement itself is unconditional inside the
// should-free branch. The compiler synthesises the deleting thunk from the virtual
// ~DatabasePrivate() plus the class operator delete bodied below.
namespace Attrib
{
    static const char KAC_ARTIST_QUEUE_FILE[] =
        "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp";

    namespace
    {
        bool IsReferenced(const Collection& lrObject)
        {
            return lrObject.GetRefCount() != 0;
        }

        bool IsReferenced(const Class& lrObject)
        {
            const ClassPrivate* lpPrivate = lrObject.GetPrivates();
            return lpPrivate->mLayoutTable.GetRefCount() != 0;
        }
    }

    // DecFIGS CgsAttribSysUnity.cpp identifies find and push_back on the two bags.
    template <typename T>
    void DatabasePrivate::QueueForDelete(const T* lpObject,
                                         eastl::list<const T*, CgsAttribSys::AttribSysPackageAllocator>& lrQueue)
    {
        CGS_ASSERT_AT(lpObject && !IsReferenced(*lpObject),
            "Cannot queue NULL or referenced object for delete.",
            "..\\\\..\\\\..\\\\SDKs\\\\Packages\\\\AttribSys\\\\1.2.1.2\\\\AttribSys/runtime/common/attribdatabase.cpp",
            76 /* ARTIST 0x8280BEF0, 0x8280BFC4 */);

        if (eastl::find(lrQueue.begin(), lrQueue.end(), lpObject) == lrQueue.end())
            lrQueue.push_back(lpObject);
    }

    template void DatabasePrivate::QueueForDelete<Collection>(const Collection*, CollectionList&);
    template void DatabasePrivate::QueueForDelete<Class>(const Class*, ClassList&);

    // The typed bags and the compiled-type vector release their own storage.
    // The class and type-table teardown at ARTIST 0x8280C948 remains separate.
    DatabasePrivate::~DatabasePrivate()
    {
    }

    // operator delete @ the deleting-destructor's free site. Decrements the shared
    // AttribSys live-byte census by sizeof(DatabasePrivate) (=172), refreshes the peak,
    // then -- only when the block is non-NULL -- frees it through the AttribSys package
    // allocator with a NULL diagnostic tag (GetAttribS()->Free(this, 172, 0)). Routed
    // through the shared null-guarded census-free helper (matching the cmplwi r30,0 / beq
    // the X360 emits before the free) so the two census counters (dword_83011BFC /
    // dword_83011BF8) stay defined exactly once.
    void DatabasePrivate::operator delete(void* lpBlock, size_t lnBytes)
    {
        HashMapTablePolicy::FreeWithCensusIf(lpBlock, lnBytes, NULL);
    }

    template <>
    void DatabasePrivate::CollectGarbageBag<Collection>(CollectionList& lrQueue)
    {
        while (!lrQueue.empty())
        {
            Collection* lpCollection = const_cast<Collection*>(lrQueue.front());
            CGS_ASSERT_AT(lpCollection != NULL, "NULL object found in garbage bag.",
                          KAC_ARTIST_QUEUE_FILE, 88);

            if (lpCollection->GetRefCount() == 0)
            {
                lpCollection->~Collection();
                HashMapTablePolicy::FreeWithCensus(lpCollection, sizeof(Collection), NULL);
            }
            lrQueue.pop_front();
        }
    }
}
