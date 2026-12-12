#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h"

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy (Attrib::Free)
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
// allocator with a NULL diagnostic tag, returning this. The free is Attrib::Free(this, 172, 0)
// (census update, then the null / size guarded allocator Free). The compiler synthesises the
// deleting thunk from the virtual ~DatabasePrivate() plus the class operator delete bodied below.
namespace Attrib
{
    // A string literal at each use, not a file-scope array (see KAC_ARTIST_DATABASE_FILE in attribdatabase.cpp).
#define KAC_ARTIST_QUEUE_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp"

    // DecFIGS CgsAttribSysUnity.cpp identifies find and push_back on the two bags. IsReferenced is
    // Collection's (attribprivate.h:238) and Class's (attribclass.cpp:31) own member; ARTIST
    // materialises its bool (0x8280BED0 / 0x8280BFA4: subfic/subfe/clrlwi) before the test.
    template <typename T>
    void DatabasePrivate::QueueForDelete(const T* lpObject,
                                         eastl::list<const T*, CgsAttribSys::AttribSysPackageAllocator>& lrQueue)
    {
        CGS_ASSERT_AT(lpObject && !lpObject->IsReferenced(),
            "Cannot queue NULL or referenced object for delete.",
            "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp",
            76 /* ARTIST 0x8280BEF0, 0x8280BFC4 */);

        if (eastl::find(lrQueue.begin(), lrQueue.end(), lpObject) == lrQueue.end())
            lrQueue.push_back(lpObject);
    }

    template void DatabasePrivate::QueueForDelete<Collection>(const Collection*, CollectionList&);
    template void DatabasePrivate::QueueForDelete<Class>(const Class*, ClassList&);

    // DatabasePrivate::~DatabasePrivate (ARTIST 0x8280C948) is defined beside the constructor in attribdatabase.cpp,
    // where DWARF places its assert (attribdatabase.cpp:68).

    // operator delete @ the deleting-destructor's free site: Attrib::Free(this, 172, 0), the census update
    // and then (only when the block is non-NULL: the cmplwi r30,0 / beq the X360 emits) the AttribSys
    // package allocator's Free with a NULL diagnostic tag.
    void DatabasePrivate::operator delete(void* lpBlock, size_t lnBytes)
    {
        Attrib::Free(lpBlock, lnBytes, NULL);
    }

    template <>
    void DatabasePrivate::CollectGarbageBag<Collection>(CollectionList& lrQueue)
    {
        while (!lrQueue.empty())
        {
            Collection* lpCollection = const_cast<Collection*>(lrQueue.front());
            CGS_ASSERT_AT(lpCollection != NULL, "NULL object found in garbage bag.",
                          KAC_ARTIST_QUEUE_FILE, 88);

            if (lpCollection->GetRefs() == 0)
            {
                lpCollection->~Collection();
                Attrib::Free(lpCollection, sizeof(Collection), NULL);
            }
            lrQueue.pop_front();
        }
    }
}
