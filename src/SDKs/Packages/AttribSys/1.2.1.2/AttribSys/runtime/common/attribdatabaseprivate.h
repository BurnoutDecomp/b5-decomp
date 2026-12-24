#pragma once

// AttribSys runtime -- Attrib::DatabasePrivate, the private implementation object behind
// the process attribute Attrib::Database (the class registry / garbage-collection engine).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2). DWARF
// (references/DecFIGS/dwarfdump/.../common/attribdatabase.cpp:265) attests
//   `struct Attrib::DatabasePrivate : public Database`   (X360 sizeof == 172 / 0xAC)
// with the named members below (attribdatabase.cpp:97-104):
//   mClasses            ClassTable (VecHashMap<Key,Class,TablePolicy,false,16u>)
//   mNumCompiledTypes   unsigned int
//   mCompiledTypes      TypeDescPtrVec (eastl::vector<const TypeDesc*>)
//   mTypes              TypeTable (eastl::set<TypeDesc>)
//   mGarbageCollections CollectionList (eastl::list<const Collection*>)
//   mGarbageClasses     ClassList (eastl::list<const Class*>)
// The ctor @0x8280C598 (from a serialised DatabaseLoadData) attests the member
// order/offsets on the X360: Database base {vptr@0, mPrivates@+4=self},
// mClasses@+8 (12B), mNumCompiledTypes@+20, mCompiledTypes@+24 (36B),
// mTypes@+60 (48B), garbage ring sentinels @+108/+140.

#include "types.hpp"
#include <cstddef>   // size_t

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"          // Attrib::Database base + TypeDesc fwd
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/vechashmap.h"          // VecHashMap_Attrib_Class_TablePolicy_0_16
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h" // CollectionList and ClassList
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"
#include "SDKs/EATech/include/EASTL/vector.h"
#include "SDKs/EATech/include/EASTL/set.h"

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribarray.h"     // Attrib::TypeDesc (the corrected u64-key row)

namespace Attrib
{
    class ITypeHandler;
    class Vault;

    // ------------------------------------------------------------------------
    // Attrib::ClassTable (DWARF attribdatabase.cpp:16) -- the class registry:
    // the committed VecHashMap<Key,Class,TablePolicy,false,16u> instantiation
    // plus the reserving ctor the DatabasePrivate ctor runs (ClassTable(n) =
    // zero the header, then RebuildTable(n) when n != 0 -- X360 @0x8280C5C4).
    // ------------------------------------------------------------------------
    struct ClassTable : public ::VecHashMap_Attrib_Class_TablePolicy_0_16
    {
        explicit ClassTable(unsigned int luReserve) : ::VecHashMap_Attrib_Class_TablePolicy_0_16(luReserve) {}
    };

    // ------------------------------------------------------------------------
    // Attrib::TypeDescPtrVec (DWARF attribdatabase.cpp:18) -- the by-index type
    // table: eastl::vector<const TypeDesc*, AttribSysPackageAllocator>. The
    // three-pointer control block is the committed AttribVectorBase shape; the
    // grow path is the committed AttribVectorReserve/Allocate/Free helper set.
    // ------------------------------------------------------------------------
    typedef eastl::vector<const TypeDesc*, CgsAttribSys::AttribSysPackageAllocator> TypeDescPtrVec;

    // ------------------------------------------------------------------------
    // Attrib::TypeTable (DWARF attribdatabase.cpp:17) -- the keyed type
    // registry: `struct TypeTable : public set<TypeDesc, less<TypeDesc>,
    // AttribSysPackageAllocator>`. The red-black tree is eastl's own (SDKs/EATech/
    // include/EASTL/set.h); ARTIST's insert / find / node helpers for this
    // instance are 0x8280BCB8, 0x82807140, 0x8280AB98, 0x82809108, 0x828074E0.
    // ------------------------------------------------------------------------
    struct TypeTable : public eastl::set<TypeDesc, eastl::less<TypeDesc>, CgsAttribSys::AttribSysPackageAllocator>
    {
    };

    // ------------------------------------------------------------------------
    // The serialised DatabaseLoadData (DWARF attribprivate.h:209, members
    // :211-214) -- the schema's database export payload (the first DatN record;
    // 16-byte head + the u32 type-size table). mTypenames is a 4-byte pointer
    // SLOT the vault PtrN fixup resolves to the typename strings in the schema
    // bin (the committed serialised-resource PointerFromU32 convention).
    // ------------------------------------------------------------------------
    struct DatabaseLoadData
    {
        u32 mNumClasses;      // attribprivate.h:211 (class-table reserve)
        u32 mDefaultDataSize; // attribprivate.h:212 (DefaultDataArea floor)
        u32 mNumTypes;        // attribprivate.h:213
        u32 mTypenames;       // attribprivate.h:214 (const char* slot, fixed up)

        // attribprivate.h:217 -- the type byte sizes follow the head directly.
        const u32* GetTypeSizes() const
        {
            return reinterpret_cast<const u32*>(this + 1);
        }
        const char* GetTypenames() const
        {
            return reinterpret_cast<const char*>(static_cast<uintptr_t>(mTypenames));
        }
    };

    // ------------------------------------------------------------------------
    // Attrib::DatabasePrivate (DWARF attribdatabase.cpp:35).
    // ------------------------------------------------------------------------
    struct DatabasePrivate : public Database
    {
        ClassTable     mClasses;             // attribdatabase.cpp:97  (X360 +8)
        unsigned int   mNumCompiledTypes;    // attribdatabase.cpp:99  (X360 +20)
        TypeDescPtrVec mCompiledTypes;       // attribdatabase.cpp:100 (X360 +24)
        TypeTable      mTypes;               // attribdatabase.cpp:101 (X360 +36)
        CollectionList mGarbageCollections;  // attribdatabase.cpp:103 (X360 +108)
        ClassList      mGarbageClasses;      // attribdatabase.cpp:104 (X360 +140)

        template <typename T>
        static void QueueForDelete(const T* lpObject,
                                   eastl::list<const T*, CgsAttribSys::AttribSysPackageAllocator>& lrQueue);

        template <typename T>
        static void CollectGarbageBag(eastl::list<const T*, CgsAttribSys::AttribSysPackageAllocator>& lrQueue)
        {
            // DWARF attribdatabase.cpp:84 .. :92: destroy every queued object nobody picked up again.
            while (!lrQueue.empty())
            {
                const T* lpObject = lrQueue.front();
                CGS_ASSERT_AT(lpObject != NULL, "NULL object found in garbage bag.",
                    "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp", 88);
                if (!lpObject->IsReferenced())
                    lpObject->Delete();
                lrQueue.pop_front();
            }
        }

        // @ 0x8280C598 -- build the registry from the schema's serialised
        // DatabaseLoadData: reserve the class table, seed the type registry with
        // the NULL type then one TypeDesc per schema typename (key = the hash64
        // of the name, size from the load data's size table, handler from the
        // generated TypeDesc::Lookup), publish each into the by-index vector,
        // and prime the default data area. Body: attribdatabase.cpp.
        explicit DatabasePrivate(const DatabaseLoadData& lrLoad);

        // @ 0x8280CA5C -- the real virtual destructor (releases the registry).
        // Deferred body (its own teardown TU); declared so the deleting thunk
        // (@0x8280CA40, attribdatabaseprivate.cpp) can synthesise.
        virtual ~DatabasePrivate();

        // The class operator delete the deleting-destructor thunk's free site
        // routes through. Defined in attribdatabaseprivate.cpp.
        static void operator delete(void* lpBlock, size_t lnBytes);
        // Placement form (DatabaseExportPolicy::Initialize constructs into an
        // Attrib::Alloc'd block); no-op release mirror.
        static void* operator new(size_t, void* lpPlacement) { return lpPlacement; }
        static void operator delete(void*, void*) {}
    };

    inline void Database::Delete(const Collection* c)
    {
        DatabasePrivate& lrPrivates = const_cast<DatabasePrivate&>(mPrivates);
        DatabasePrivate::QueueForDelete(c, lrPrivates.mGarbageCollections);
    }
    inline void Database::Delete(const Class* c)
    {
        DatabasePrivate& lrPrivates = const_cast<DatabasePrivate&>(mPrivates);
        DatabasePrivate::QueueForDelete(c, lrPrivates.mGarbageClasses);
    }
    inline bool Database::AddClass(Class* c)
    {
        return const_cast<DatabasePrivate&>(mPrivates).mClasses.Add(c->GetKey(), c);
    }
    inline void Database::RemoveClass(const Class* c)
    {
        ClassTable& lrClasses = const_cast<DatabasePrivate&>(mPrivates).mClasses;
        lrClasses.RemoveIndex(lrClasses.FindIndex(c->GetKey()));
    }

    inline const TypeDesc& Database::GetIndexedTypeDesc(u16 luIndex) const
    {
        const u32 luActualIndex = luIndex < mPrivates.mNumCompiledTypes ? luIndex : 0;
        // The native lookup calls the checked mutable vector subscript to read a const TypeDesc.
        return *const_cast<TypeDescPtrVec&>(mPrivates.mCompiledTypes)[luActualIndex];
    }

    CGS_STATIC_ASSERT(sizeof(TypeDescPtrVec) == 36, "ARTIST compiled-type vector size");
    CGS_STATIC_ASSERT(offsetof(DatabasePrivate, mCompiledTypes) == 0x18, "ARTIST compiled-type vector offset");
    CGS_STATIC_ASSERT(sizeof(TypeTable) == 48, "ARTIST type table size");
    CGS_STATIC_ASSERT(sizeof(DatabasePrivate) == 172, "ARTIST database size");
    CGS_STATIC_ASSERT(offsetof(DatabasePrivate, mGarbageCollections) == 0x6C, "ARTIST collection bag offset");
    CGS_STATIC_ASSERT(offsetof(DatabasePrivate, mGarbageClasses) == 0x8C, "ARTIST class bag offset");
}
