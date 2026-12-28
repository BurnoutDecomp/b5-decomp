#pragma once

// AttribSys runtime â€” Attrib::Database, the process-wide attribute database singleton.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2). The Key is 64-bit
// (DWARF attribsys.h:118 `typedef uint64_t HashInt`, :129 `Key`, :130 `Type`; ARTIST loads and
// compares every key whole), so this header reuses the one `::Attribute::Key` typedef of
// AttributeKey.h for Attrib::Key.
//
// Database is a vtbl'd object holding a single reference to its DatabasePrivate impl
// (mPrivates) and a private static self-pointer (sThis). Only the boot-traced slice is
// reconstructed here: the static accessor Get() and IsInitialized(); the rich query API
// (GetClass / AddType / CollectGarbage / ...) is declared-only because those bodies live
// in attribdatabase.cpp (their own TU). Out-of-line bodies + the sThis definition live in
// the attribsys.cpp companion.
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"

namespace Attrib
{
    // The class/attribute key: DWARF's 64-bit Attribute::Key (one typedef, in AttributeKey.h).
    // (Attribute::Key is the generated-code spelling; the heavy query API below is typed in
    // those Attribute:: aliases, grown in AttributeKey.h.)
    typedef ::Attribute::Key Key;   // 64-bit (DWARF attribsys.h:129 via :118 `uint64_t HashInt`), see AttributeKey.h

    // Forward declarations for the heavy query API (owned by attribdatabase.cpp / SDK).
    class Class;
    class ClassPrivate;
    struct Collection;
    class Array;
    struct Node;
    struct TypeDesc;   // class-key MUST be struct (attribarray.h defines struct TypeDesc; MSVC mangles U/V from the key)
    class ExportManager;
    struct DatabasePrivate;

    // The process-wide attribute database. A vtbl'd handle onto a DatabasePrivate impl,
    // with a private static self-pointer installed at construction.
    class Database
    {
    public:
        // DWARF attribsys.h:649 / :650 (header-inline: ARTIST holds a standalone copy 0x828021A0 and inlines the
        // body, assert included, into the export policies and the Vault sites).
        // Get: the installed database; asserts (attribsys.h:649, ARTIST 0x828021C8) and re-reads the pointer when
        // uninitialised. DWARF lists no local here; one makes the export policies keep the database instead of the address of
        // its mPrivates (ARTIST 0x8280CDD4, 0x8280CB78).
        static Database& Get()
        {
            if (!sThis)
            {
                CGS_FAIL_AT("Attribute database not initialized.",
                    "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/attribsys.h",
                    649 /* ARTIST 0x828021C8 */);
            }
            return *sThis;
        }
        // IsInitialized: true once a Database has been constructed.
        static bool IsInitialized() { return sThis != 0; }

        // --- declared-only query API (bodies in attribdatabase.cpp) ---
        // static on PC: the body never touches `this` and the X360 RegisterSchema
        // site calls it BEFORE the database singleton exists (@0x8280E4A0 calls
        // @0x8280DC70 with no valid this) -- semantic parity keeps it callable
        // pre-database without the Get() assert.
        static ExportManager& GetExportPolicies();
        void           ReleaseExportPolicies();
        // NOTE: fully qualify the top-level ::Attribute namespace here. Inside namespace
        // Attrib an unqualified `Attribute::` binds to the Attrib::Attribute cursor class
        // whenever attribute.h is also visible in the TU (as in attribute.cpp), which broke
        // these declarations. ::Attribute is AttributeKey.h's Key/Type namespace.
        // The class keys are 64-bit here (DWARF Attribute::Key is uint64_t, attribsys.h:118 / :129; ARTIST walks them with
        // cmpldi / mr of the whole doubleword), whatever width the ::Attribute::Key typedef carries.
        Class*           GetClass(u64 key) const;
        unsigned int     GetNumClasses() const;
        u64              GetFirstClass() const;
        u64              GetNextClass(u64 key) const;
        unsigned int     GetNumIndexedTypes() const;
        const TypeDesc&  GetIndexedTypeDesc(u16 index) const;
        // @ 0x82808118 -- the keyed type-registry lookup; takes the 64-bit type
        // key (hash64 of the type name) and falls back to the NULL type row when
        // the key is unregistered. Body: attribdatabase.cpp.
        const TypeDesc&  GetTypeDesc(u64 type) const;
        ::Attribute::Type AddType(const char* name, unsigned int bytes);
        void             CollectGarbage();
        void             DumpContents(::Attribute::Key key) const;

    private:
        // The concrete registry impl derives Database and self-installs as its
        // own mPrivates (the X360 ctor @0x8280C598 stores this at +4); the
        // GetDatabasePrivate() helper (attribclassprivate.h seam) reads the
        // private singleton the same way the X360 reads off_83011BC4->+4 inline.
        friend struct DatabasePrivate;
        friend class HashMap;
        friend class Array;
        friend struct Node;
        friend DatabasePrivate* GetDatabasePrivate();
        // DatabaseExportPolicy::Initialize (@0x8280CAC8) installs the freshly
        // built registry as the singleton (off_83011BC4 store).
        friend class DatabaseExportPolicy;

        // DWARF attribsys.h, bodies attribdatabase.cpp:514 / :519 / :544 / :549: the class and collection objects call
        // them. ARTIST has no standalone copy and expands them in ClassPrivate and Collection.
        friend class ClassPrivate;
        friend struct Collection;
        void Delete(const Collection* c);
        void Delete(const Class* c);
        bool AddClass(Class* c);
        void RemoveClass(const Class* c);

        explicit Database(DatabasePrivate& privates) : mPrivates(privates) {}
        Database(const Database& src);
        virtual ~Database();
        const Database& operator=(const Database& rhs);

        void* operator new(size_t bytes);
        void  operator delete(void* ptr, size_t bytes);
        void* operator new(size_t, void* ptr);
        void  operator delete(void*, void*);

        // +0: vptr (Database is virtual; ~Database is virtual in the X360 layout).
        const DatabasePrivate& mPrivates;   // attribsys.h:695

        // The singleton self-pointer (off_83011BC4 on X360). Defined in attribsys.cpp.
        static Database* sThis;              // attribdatabase.cpp:112

    };

    __forceinline DatabasePrivate* GetDatabasePrivate()
    {
        return const_cast<DatabasePrivate*>(&Database::Get().mPrivates);
    }
}
