#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabase.h"
#define CGS_ARTIST_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"     // GetEaStlAllocator()
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h"  // AttribSysPackageAllocator::Free(void*,s32,const char*)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/export/attribexportmanager.h" // Class/CollectionExportPolicy
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"            // Attrib::Database (CollectGarbage member + sThis)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribdatabaseprivate.h" // Attrib::DatabasePrivate + LoadData views
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribclassprivate.h"    // ClassLoadData + ClassPrivate + ClassStaticDesc seam
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.h"       // Attrib::Vault (Export / policy dispatch)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"          // Attrib::Alloc
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"          // hash64 (type-key globals)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                  // CGS_ASSERT

#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy (Attrib::Free)

#include <cstring>   // strlen (type-key hashing)
#include <xtl.h>     // XMemCpy (ClassExportPolicy::Initialize copies the static block through it, ARTIST 0x8280EF08)
#include <new>       // placement new (DatabasePrivate over the Alloc'd block)

namespace Attrib
{
    // The generated codegen entry points the registry bring-up rides
    // (GameSource/AttribSys/Generated/codegen.cpp): the shared default-data
    // area, and -- once the generated tables are recovered -- the per-type
    // handler lookup. Declared here against that TU.
    void* DefaultDataArea(u32 luSize);

    namespace
    {
        // TypeDesc::NameToType (codegen @0x821F0150) is `StringToKey(name)` --
        // the full 64-bit hash on this spine (the serialised Definition mType
        // fields carry hash64 of the type names). Routed through the real
        // lookup8 hash (attribhash64.cpp) here because the codegen placeholder
        // TU still models a 32-bit key path.
        u64 TypeDesc_NameToType64(const char* lpcName)
        {
            return StringToKey64(reinterpret_cast<const u8*>(lpcName), static_cast<u32>(strlen(lpcName)),
                          KU_ATTRIB_STRING_TO_KEY_SEED);
        }

        // TypeDesc::Lookup (codegen @0x821F00E8) -- the generated type-handler
        // binary search. Recovered 2026-09-15 (codegen.cpp): one entry, "Attrib::RefSpec".
        void* TypeDesc_LookupHandler(u64 luType)
        {
            // 2026-09-15: the generated table is recovered (codegen.cpp) -- one entry, the
            // Attrib::RefSpec handler. Every RefSpec-typed node now gets Clean/Release.
            return TypeDesc::Lookup(luType);
        }
    }
}

// =============================================================================
// AttribSys database container helpers -- reconstructed from BURNOUT_X360_ARTIST.XEX.
// The registry owns both pointer-list instantiations. ARTIST callers distinguish
// their node creation, node release, and clear methods by the bag's type.
template eastl::ListNode<const Attrib::Collection*>*
eastl::list<const Attrib::Collection*, CgsAttribSys::AttribSysPackageAllocator>::DoCreateNode(
    const Attrib::Collection* const&);
template eastl::ListNode<const Attrib::Class*>*
eastl::list<const Attrib::Class*, CgsAttribSys::AttribSysPackageAllocator>::DoCreateNode(
    const Attrib::Class* const&);
template void eastl::ListBase<const Attrib::Collection*, CgsAttribSys::AttribSysPackageAllocator>::DoFreeNode(
    eastl::ListNode<const Attrib::Collection*>*);
template void eastl::ListBase<const Attrib::Class*, CgsAttribSys::AttribSysPackageAllocator>::DoFreeNode(
    eastl::ListNode<const Attrib::Class*>*);
template void eastl::ListBase<const Attrib::Collection*, CgsAttribSys::AttribSysPackageAllocator>::DoClear();
template void eastl::ListBase<const Attrib::Class*, CgsAttribSys::AttribSysPackageAllocator>::DoClear();

// The vector helpers retain the shared AttribSys allocator's byte census.

namespace Attrib
{

// =============================================================================
// Export-policy "should never happen" guards -- reconstructed from BURNOUT_X360_ARTIST.XEX
// (AttribSys v1.2.1.2, attribdatabase.cpp). A Class or Collection is never entered into the
// export table, so the Class/Collection export policies' per-export Clean / Deinitialize
// hooks (and the Collection's IsReferenced) are dead paths that only fire an assert if ever
// reached. Each X360 body is exactly an unconditional Begin/Fire/EndAssert of a verbatim
// rodata message (== CGS_ASSERT(false, msg)); the parameters are untouched. The remaining
// virtuals declared on these policies (IsExported/Initialize/AnyReferences/PrepareToClean/
// PrepareToDeinitialize, and the Class IsReferenced) carry real per-attribute logic and are
// reconstructed in their own AttribSys TUs.
// =============================================================================

static const char KAC_ARTIST_DATABASE_FILE[] =
    "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribdatabase.cpp";

// @ 0x82805620 (attribdatabase.cpp:274). Classes hold no export entries, so a per-export
// Clean is a programming error.
void ClassExportPolicy::Clean(Vault&, const TypeID&, const ExportID&)
{
    CGS_FAIL_AT("Classes should not have export entries!\n",
        KAC_ARTIST_DATABASE_FILE, 274 /* ARTIST 0x82805634 */);
}

// @ 0x82805660 (attribdatabase.cpp:292). Same guard on the per-export Deinitialize hook.
void ClassExportPolicy::Deinitialize(Vault&, const TypeID&, const ExportID&)
{
    CGS_FAIL_AT("Classes should not have export entries!\n",
        KAC_ARTIST_DATABASE_FILE, 292 /* ARTIST 0x82805674 */);
}

// @ 0x828056A0 (attribdatabase.cpp:341). A Collection is never placed in the export table,
// so IsReferenced can only be reached in error; it asserts and reports "not referenced".
bool CollectionExportPolicy::IsReferenced(const Vault&, const TypeID&, const ExportID&)
{
    CGS_FAIL_AT("Collections should not be in export table!\n",
        KAC_ARTIST_DATABASE_FILE, 341 /* ARTIST 0x828056B4 */);
    return false;
}

// @ 0x828056E0 (attribdatabase.cpp:366). Collections carry no export entries either; the
// per-export Clean hook is a dead path. (Shares the Class rodata message.)
void CollectionExportPolicy::Clean(Vault&, const TypeID&, const ExportID&)
{
    CGS_FAIL_AT("Classes should not have export entries!\n",
        KAC_ARTIST_DATABASE_FILE, 366 /* ARTIST 0x828056F4 */);
}

// @ 0x82805720 (attribdatabase.cpp:391). Same guard on the Collection per-export
// Deinitialize hook.
void CollectionExportPolicy::Deinitialize(Vault&, const TypeID&, const ExportID&)
{
    CGS_FAIL_AT("Classes should not have export entries!\n",
        KAC_ARTIST_DATABASE_FILE, 391 /* ARTIST 0x82805734 */);
}

// =============================================================================
// Attrib::Database::CollectGarbage @ 0x8280E5E0 -- reconstructed from BURNOUT_X360_ARTIST.XEX
// (AttribSys v1.2.1.2). Drain the database's two deferred-delete rings (collections, then
// classes) until neither still holds a queued node, then -- if the database was flagged to
// self-destruct on the last vault release -- destroy the singleton. Called by
// Attrib::Vault::Deinitialize, CgsAttribSys::VaultSlot::DoUnload,
// Attrib::DatabaseExportPolicy::Deinitialize and CgsAttribSys::AttribSysModule::Update.
//
// Wave note (2026-07-12): this was previously blocked on the un-homed DatabasePrivate layout
// and the CollectGarbageBag<> templates. DatabasePrivate is now homed (attribdatabaseprivate.h)
// and CollectGarbageBag<Attrib::Collection> is homed as the DatabasePrivate_CollectCollection
// GarbageBag free-function seam (attribdatabaseprivate.cpp); its Class twin is declared here as
// the matching cross-TU seam (its body lands with the Class garbage-bag TU), exactly as the
// committed AttribSys seam convention handles not-yet-landed helpers.
// =============================================================================

// gDatabaseSelfDestruct (X360 byte_83011BB2; DWARF attribdatabase.cpp:111). Set by
// Attrib::DatabaseExportPolicy::Deinitialize on the final vault drop and consumed + cleared
// here once the garbage bags are empty, so the deferred collection destroys the database
// singleton. Defined in this TU (its X360 home).
bool gDatabaseSelfDestruct = false;

// ARTIST 0x8280E5E0 counts the two uncached lists and reloads the class
// bag after collection destruction, which may queue another class.
void Database::CollectGarbage()
{
    while (mPrivates.mGarbageCollections.size() != 0 || mPrivates.mGarbageClasses.size() != 0)
    {
        DatabasePrivate::CollectGarbageBag(const_cast<CollectionList&>(mPrivates.mGarbageCollections));
        DatabasePrivate::CollectGarbageBag(const_cast<ClassList&>(mPrivates.mGarbageClasses));
    }

    if (gDatabaseSelfDestruct)
    {
        CGS_ASSERT_AT(sThis != NULL, "Attribute database not initialized.",
            "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/attribsys.h", 649 /* ARTIST 0x8280E690 */);
        delete sThis;
        sThis = NULL;
        gDatabaseSelfDestruct = false;
    }
}

// =============================================================================
// The export-policy singletons + granularity type keys (attribdatabase.cpp:396-405)
// and the export-policy bring-up (Attrib::Database::GetExportPolicies @0x8280DC70),
// the three policies' Initialize legs, and the DatabasePrivate registry ctor
// (@0x8280C598) -- reconstructed from BURNOUT_X360_ARTIST.XEX (attrib-sdk wave
// 2026-07-27).
// =============================================================================

// The granularity type keys (DWARF attribdatabase.cpp:396/399/402). The X360
// static initializers hash the LoadData type names (values verified against the
// serialised schema/world-vault ExpN entries: 0x0B38846845E9C175 /
// 0x2A7895AC4A876152 / 0xAD303B8F42B3307E).
TypeID gDatabaseType = StringToKey64(reinterpret_cast<const u8*>("Attrib::DatabaseLoadData"),
                              sizeof("Attrib::DatabaseLoadData") - 1,
                              KU_ATTRIB_STRING_TO_KEY_SEED);
TypeID gClassType = StringToKey64(reinterpret_cast<const u8*>("Attrib::ClassLoadData"),
                           sizeof("Attrib::ClassLoadData") - 1,
                           KU_ATTRIB_STRING_TO_KEY_SEED);
TypeID gCollectionType = StringToKey64(reinterpret_cast<const u8*>("Attrib::CollectionLoadData"),
                                sizeof("Attrib::CollectionLoadData") - 1,
                                KU_ATTRIB_STRING_TO_KEY_SEED);

// The policy singletons + the process export-policy table (attribdatabase.cpp:
// 397/400/403/405; X360 dword_83011BD0/BD4/BD8 + off_83011BDC).
DatabaseExportPolicy*   gDatabaseExportPolicy   = NULL;
ClassExportPolicy*      gClassExportPolicy      = NULL;
CollectionExportPolicy* gCollectionExportPolicy = NULL;
ExportManager*          gExportPolicies         = NULL;

// ---- the trivial policy virtuals the X360 linker ICF-folded ---------------
// DatabaseExportPolicy::IsExported == the folded `return true` (0x82C296C8):
// the database payload always claims an export slot.
bool DatabaseExportPolicy::IsExported(const TypeID&) { return true; }
// Class/Collection IsExported == the folded `return false` (0x827E2F38): class
// and collection payloads never occupy vault export slots (their Initialize
// builds registry objects instead).
bool ClassExportPolicy::IsExported(const TypeID&) { return false; }
bool CollectionExportPolicy::IsExported(const TypeID&) { return false; }
// DatabaseExportPolicy AnyReferences/IsReferenced-fold + empty clean hooks
// (vtable slots [3]/[5]/[6]/[7] == the folded `return false` / empty body).
bool DatabaseExportPolicy::AnyReferences(const Vault&) { return false; }
void DatabaseExportPolicy::PrepareToClean(Vault&) {}
void DatabaseExportPolicy::Clean(Vault&, const TypeID&, const ExportID&) {}
void DatabaseExportPolicy::PrepareToDeinitialize(Vault&) {}
// ClassExportPolicy::IsReferenced == the folded `return false` (0x827E2F38).
bool ClassExportPolicy::IsReferenced(const Vault&, const TypeID&, const ExportID&)
{
    return false;
}

// ---- the deferred heavy clean/teardown virtuals (own TUs; unreached on the
//      register path this wave lands) --------------------------------------
// @ 0x82807EC0 (attribdatabase.cpp:143; PS3 B02154). The database export is referenced while the DatabasePrivate it
// exported still holds registered classes (ARTIST: FindExportID and GetExportData inline, then `lhz 0xE(data)` != 0).
bool DatabaseExportPolicy::IsReferenced(const Vault& lrVault, const TypeID&, const ExportID& lrExport)
{
    unsigned int index = lrVault.FindExportID(lrExport);
    DatabasePrivate* db = static_cast<DatabasePrivate*>(lrVault.GetExportData(index));
    if (db)
        return db->mClasses.Count() > 0;
    return false;
}

// @ 0x8280F5D0 (attribdatabase.cpp:168; PS3 B08224). Last export of the vault: collect garbage, clear the export, check
// that every export slot is clear (assert :174, ARTIST 0x8280F66C), drop the vault's own reference (Release inlined;
// the vault deletes itself on the last one) and flag the database to self-destruct at the next CollectGarbage.
void DatabaseExportPolicy::Deinitialize(Vault& lrVault, const TypeID& lrType, const ExportID& lrExport)
{
    Database::Get().CollectGarbage();
    lrVault.ClearExport(lrExport);
    CGS_ASSERT_AT(lrVault.ExportsCleared(), "Failed to clear exports during Deinitialize.", CGS_ARTIST_FILE, 174);
    lrVault.Release(static_cast<::Attribute::Key>(lrType));
    gDatabaseSelfDestruct = true;
}

// @ 0x8280B2F0 (attribdatabase.cpp:213; PS3 B03230). Does any class still loaded from lrVault hold more than the
// vault's own layout reference? DWARF locals db :215, classkey :216, c :219.
bool ClassExportPolicy::AnyReferences(const Vault& lrVault)
{
    const Database& db = Database::Get();
    u64 classkey = db.GetFirstClass();
    while (classkey != 0)
    {
        ClassPrivate* c = static_cast<ClassPrivate*>(db.GetClass(classkey));
        if (c->GetSource() == &lrVault && c->GetRefs() > 1)
            return true;
        classkey = db.GetNextClass(classkey);
    }
    return false;
}
// @ 0x8280B450 (attribdatabase.cpp:234; PS3 B02FD0; DWARF locals db :235, classkey :236, c :238, sDesc :239,
// definitionKey :242, definition :244, dataptr :248, typeHandler :253, array :258, i :259): hand every static
// attribute of every class that has generated static data back to its type handler for cleaning (arrays element
// by element). The generated table is empty in the shipped image (GetStatic returns 0), so the inner walk is
// dead at run time; the code stays because GetStatic is out of line.
void ClassExportPolicy::PrepareToClean(Vault& v)
{
    const Database& db = Database::Get();
    for (u64 classkey = db.GetFirstClass(); classkey != 0; classkey = db.GetNextClass(classkey))
    {
        Class* c = db.GetClass(classkey);
        const ClassStaticDesc* sDesc = ClassStaticDesc::GetStatic(c->GetKey());
        if (sDesc != NULL)
        {
            for (u64 definitionKey = c->GetFirstDefinition(); definitionKey != 0; definitionKey = c->GetNextDefinition(definitionKey))
            {
                const Definition* definition = c->GetDefinition(definitionKey);
                if (definition->IsStatic())
                {
                    CGS_ASSERT_AT(definition->GetOffset() < sDesc->mSize,
                        "Invalid definition offset in static data!\n", CGS_ARTIST_FILE, 247);
                    if (sDesc->mStruct != NULL)
                    {
                        unsigned char* dataptr = static_cast<unsigned char*>(sDesc->mStruct) + definition->GetOffset();
                        ITypeHandler* typeHandler = db.GetTypeDesc(definition->GetType()).GetHandler();
                        if (typeHandler != NULL)
                        {
                            if (definition->IsArray())
                            {
                                Array* array = reinterpret_cast<Array*>(dataptr);
                                for (unsigned int i = 0; i < array->muNumElements; ++i)
                                    typeHandler->Clean(array->GetData(i));
                            }
                            else
                            {
                                typeHandler->Clean(dataptr);
                            }
                        }
                    }
                }
            }
        }
    }
}
// ScanForValidKey (attribprivate.h:383 / :386) is in attribclassprivate.h; ARTIST holds one instance per map.
    template u64 ScanForValidKey(const CollectionHashMap& lrMap, u32 luIndex);
    template u64 ScanForValidKey(const ClassTable& lrMap, u32 luIndex);
    template u64 ScanForValidKey(const HashMap& lrMap, u32 luIndex);
// ARTIST holds ONE out-of-line instance of the definition search (0x82808E68, called from PrepareToClean's two inline
// lookups and from RetrieveAttribDbDataPointer).
    template const Definition* eastl::lower_bound(const Definition*, const Definition*, const Definition&);

// @ 0x8280CB78. Release this vault's registry references; deletion stays deferred.
void ClassExportPolicy::PrepareToDeinitialize(Vault& lrVault)
{
    ClassTable& lrClasses = GetDatabasePrivate()->mClasses;
    u64 luKey = ScanForValidKey(lrClasses, 0xFFFFFFFFu);
    while (luKey != 0)
    {
        ClassPrivate* lpClass = static_cast<ClassPrivate*>(lrClasses.Find(luKey));
        if (lpClass->mSource == &lrVault)
        {
            lpClass->Release();
        }

        const u32 luIndex = lrClasses.FindIndex(luKey);
        if (!lrClasses.ValidIndex(luIndex))
            break;
        luKey = ScanForValidKey(lrClasses, luIndex);
    }
}
// Database::GetClass / GetFirstClass / GetNextClass (attribdatabase.cpp:451 / :461 / :466): the class key walk.
// ARTIST inlines them into the policies: FindIndex stays a call (0x828063C0), the first key and the next key go
// through ScanForValidKey 0x82808F60.
Class* Database::GetClass(u64 luKey) const
{
    return mPrivates.mClasses.Find(luKey);
}
u64 Database::GetFirstClass() const
{
    return ScanForValidKey(mPrivates.mClasses, 0xFFFFFFFFu);
}
u64 Database::GetNextClass(u64 luKey) const
{
    const u32 luIndex = mPrivates.mClasses.FindIndex(luKey);
    if (mPrivates.mClasses.ValidIndex(luIndex))
        return ScanForValidKey(mPrivates.mClasses, luIndex);
    return 0;
}

// @ 0x8280B728 (attribdatabase.cpp:319; PS3 B032D4).
bool CollectionExportPolicy::AnyReferences(const Vault& lrVault)
{
    const Database& db = Database::Get();
    u64 classkey = db.GetFirstClass();
    while (classkey != 0)
    {
        const Class* c = db.GetClass(classkey);
        u64 collectionkey = c->GetFirstCollection();
        while (collectionkey != 0)
        {
            const Collection* col = c->GetCollection(collectionkey);
            if (col->GetSource() == &lrVault && col->GetRefs() > 1)
                return true;
            collectionkey = c->GetNextCollection(collectionkey);
        }
        classkey = db.GetNextClass(classkey);
    }
    return false;
}
// @ 0x8280B9F8 (attribdatabase.cpp:345; PS3 B033E0): clean every collection loaded from this vault.
void CollectionExportPolicy::PrepareToClean(Vault& lrVault)
{
    const Database& db = Database::Get();
    for (u64 classkey = db.GetFirstClass(); classkey != 0; classkey = db.GetNextClass(classkey))
    {
        const Class* c = db.GetClass(classkey);
        for (u64 collectionkey = c->GetFirstCollection(); collectionkey != 0; collectionkey = c->GetNextCollection(collectionkey))
        {
            Collection* col = c->GetCollection(collectionkey);
            if (col->GetSource() == &lrVault)
                col->Clean();
        }
    }
}
// @ 0x8280CD80. Clean references in ALL collections before releasing this vault's own.
void CollectionExportPolicy::PrepareToDeinitialize(Vault& lrVault)
{
    ClassTable& lrClasses = GetDatabasePrivate()->mClasses;
    u64 luClassKey = ScanForValidKey(lrClasses, 0xFFFFFFFFu);
    while (luClassKey != 0)
    {
        Class* lpClass = lrClasses.Find(luClassKey);
        CollectionHashMap& lrCollections = lpClass->GetPrivates()->mCollections;
        u64 luKey = ScanForValidKey(lrCollections, 0xFFFFFFFFu);
        while (luKey != 0)
        {
            Collection* lpCollection = lrCollections.Find(luKey);
            lpCollection->Clean();
            if (lpCollection->mpSource == &lrVault)
            {
                lpCollection->Release();
            }

            const u32 luIndex = lrCollections.FindIndex(luKey);
            if (!lrCollections.ValidIndex(luIndex))
                break;
            luKey = ScanForValidKey(lrCollections, luIndex);
        }

        const u32 luClassIndex = lrClasses.FindIndex(luClassKey);
        if (!lrClasses.ValidIndex(luClassIndex))
            break;
        luClassKey = ScanForValidKey(lrClasses, luClassIndex);
    }
}

// Attrib::ClassStaticDesc::GetTable / GetStatic are generated code (DWARF codegen.cpp:113 / :120): their bodies are in
// GameSource/AttribSys/Generated/codegen.cpp, a unit of its own, so the calls below stay calls (ARTIST 0x8280EEDC).

// @ 0x8280DC70 -- Attrib::Database::GetExportPolicies. First call builds the
// process export-policy set: the 3-row ExportManager, the three policy
// singletons, one AddExportPolicy per granularity key, then a sort of the pair
// table by TypeID (the X360 runs the eastl quick_sort instantiation; three rows
// == a couple of swaps). NB `this` is UNTOUCHED -- the X360 site works even
// when called through the not-yet-initialized database singleton (RegisterSchema
// runs it before the DatabasePrivate exists).
ExportManager& Database::GetExportPolicies()
{
    if (gExportPolicies == NULL)
    {
        void* lpManagerBlock = Attrib::Alloc(sizeof(ExportManager), NULL);
        gExportPolicies = lpManagerBlock != NULL
                              ? new (lpManagerBlock) ExportManager(3u)
                              : NULL;

        void* lpBlock = Attrib::Alloc(sizeof(DatabaseExportPolicy), NULL);
        gDatabaseExportPolicy = lpBlock != NULL ? new (lpBlock) DatabaseExportPolicy() : NULL;
        lpBlock = Attrib::Alloc(sizeof(ClassExportPolicy), NULL);
        gClassExportPolicy = lpBlock != NULL ? new (lpBlock) ClassExportPolicy() : NULL;
        lpBlock = Attrib::Alloc(sizeof(CollectionExportPolicy), NULL);
        gCollectionExportPolicy = lpBlock != NULL ? new (lpBlock) CollectionExportPolicy() : NULL;

        gExportPolicies->AddExportPolicy(gDatabaseType, gDatabaseExportPolicy);
        gExportPolicies->AddExportPolicy(gClassType, gClassExportPolicy);
        gExportPolicies->AddExportPolicy(gCollectionType, gCollectionExportPolicy);
        gExportPolicies->SortPolicies();
    }
    return *gExportPolicies;
}

// @ 0x8280CAC8 -- DatabaseExportPolicy::Initialize: the schema's database export.
// Builds the DatabasePrivate registry over the serialised DatabaseLoadData,
// installs it as the process singleton, takes a vault reference, and registers
// the live registry as the vault's 'Attrib::Database' export.
void DatabaseExportPolicy::Initialize(Vault& lrVault, const TypeID& lrType,
                                      const ExportID& lrExport, void* lpData,
                                      unsigned int luSize)
{
    CGS_ASSERT_AT(luSize >= 0x10,
        "Invalid DatabaseLoadData.", CGS_ARTIST_FILE, 130);

    void* lpBlock = Attrib::Alloc(sizeof(DatabasePrivate), NULL);
    Database::sThis = lpBlock != NULL
        ? new (lpBlock) DatabasePrivate(*static_cast<const DatabaseLoadData*>(lpData))
        : NULL;

    lrVault.AddRef(0);
    lrVault.Export(lrType, lrExport, Database::sThis, 0);
}

// @ 0x8280EE38 -- ClassExportPolicy::Initialize: one schema class export. When
// the class is not already registered: copy any serialised static block over the
// generated static struct (none in the shipped schema), then build the
// ClassPrivate over the serialised ClassLoadData (it self-registers with the
// database class table).
void ClassExportPolicy::Initialize(Vault& lrVault, const TypeID& /*lrType*/,
                                   const ExportID& /*lrExport*/, void* lpData,
                                   unsigned int luSize)
{
    CGS_ASSERT_AT(luSize >= 0x28, "Invalid ClassLoadData.", CGS_ARTIST_FILE, 194);

    DatabasePrivate* lpPrivates = GetDatabasePrivate();
    const ClassLoadData* lpLoad = static_cast<const ClassLoadData*>(lpData);

    if (lpPrivates->mClasses.Find(lpLoad->mClass) == NULL)
    {
        if (lpLoad->mStaticData != 0 && lpLoad->mStaticSize > 0)
        {
            // The X360 looks the class up in the generated static-class table by its key and copies the
            // serialised static block over the generated struct (clamped to the generated size); DWARF locals
            // sDesc :200 and size :203, the size test is unsigned `> 0` (ARTIST 0x8280EED4 `ble`).
            const ClassStaticDesc* lpStatic = ClassStaticDesc::GetStatic(lpLoad->mClass);
            if (lpStatic != NULL)
            {
                const unsigned int luCopy = (lpLoad->mStaticSize < lpStatic->mSize) ? lpLoad->mStaticSize : lpStatic->mSize;
                XMemCpy(lpStatic->mStruct, lpLoad->GetStaticData(), luCopy);
            }
        }

        void* lpBlock = Attrib::Alloc(sizeof(ClassPrivate), NULL);   // X360 Alloc(56)
        if (lpBlock != NULL)
            new (lpBlock) ClassPrivate(*lpLoad, &lrVault);
    }
}

// The serialised CollectionLoadData now lives beside Attrib::Collection itself
// (attribinstance.h) -- the Collection load ctor @0x82809740 is homed in
// attribcollection.cpp as of the collection-load wave, so the two travel together.

// @ 0x8280A180 -- CollectionExportPolicy::Initialize: one data-vault collection
// export (the world vault's boostparams collections). Requires the owning class
// to be registered; skips when the collection already exists; otherwise builds
// the Collection over the serialised CollectionLoadData.
void CollectionExportPolicy::Initialize(Vault& lrVault, const TypeID& /*lrType*/,
                                        const ExportID& /*lrExport*/, void* lpData,
                                        unsigned int luSize)
{
    CGS_ASSERT_AT(luSize >= 0x30,
        "Invalid CollectionLoadData.", CGS_ARTIST_FILE, 309);

    DatabasePrivate* lpPrivates = GetDatabasePrivate();
    const CollectionLoadData* lpLoad = static_cast<const CollectionLoadData*>(lpData);

    Attrib::Class* lpClass = lpPrivates->mClasses.Find(lpLoad->mClass);
    if (lpClass != NULL)
    {
        // The X360 probes the class's collection table for the key first.
        ClassPrivate* lpClassPrivate =
            lpClass->GetPrivates();
        if (lpClassPrivate->mCollections.Find(lpLoad->mKey) == NULL)
        {
            void* lpBlock = Attrib::Alloc(sizeof(Collection), NULL);   // X360 Alloc(40)
            if (lpBlock != NULL)
                new (lpBlock) Collection(*lpLoad, &lrVault);
        }
    }
}

// =============================================================================
// Attrib::DatabasePrivate + the registry containers.
// =============================================================================

// Attrib::ClassTable ctor (inlined into the DatabasePrivate ctor on the X360):
// zero the VecHashMap header, then size the bucket array when a reserve is given.
ClassTable::ClassTable(unsigned int luReserve)
{
    ZeroHeaderForConstruct();
    if (luReserve != 0)
        Reserve(luReserve);
}

// TypeTable (the eastl::set<TypeDesc> seam) -- node-stable keyed insert/find
// with nodes from the AttribSys package allocator; see attribdatabaseprivate.h.
void TypeTable::Construct()
{
    mAnchor.mpRight = &mAnchor;
    mAnchor.mpLeft = &mAnchor;
    mAnchor.mpParent = NULL;
    mAnchor.mu8Color = 0; // ARTIST 0x8280C674
    muSize = 0;
}

TypeDesc* TypeTable::Insert(const TypeDesc& lrDesc)
{
    SetLink* lpParent = &mAnchor;
    SetLink** lppSlot = &mAnchor.mpParent;
    while (*lppSlot != NULL)
    {
        SetNode* lpNode = static_cast<SetNode*>(*lppSlot);
        lpParent = lpNode;
        if (mCompare(lrDesc.mType, lpNode->mValue.mType))
            lppSlot = &lpNode->mpLeft;
        else if (mCompare(lpNode->mValue.mType, lrDesc.mType))
            lppSlot = &lpNode->mpRight;
        else
            return &lpNode->mValue;   // unique-key set: keep the existing node
    }

    SetNode* lpNew = static_cast<SetNode*>(Attrib::Alloc(sizeof(SetNode), NULL));
    lpNew->mpLeft = NULL;
    lpNew->mpRight = NULL;
    lpNew->mpParent = lpParent;
    lpNew->mu8Color = 0;
    lpNew->mValue = lrDesc;
    *lppSlot = lpNew;
    if (muSize == 0 || (lpParent == mAnchor.mpLeft && lppSlot == &lpParent->mpLeft))
        mAnchor.mpLeft = lpNew;
    if (muSize == 0 || (lpParent == mAnchor.mpRight && lppSlot == &lpParent->mpRight))
        mAnchor.mpRight = lpNew;
    ++muSize;
    return &lpNew->mValue;
}

const TypeDesc* TypeTable::Find(u64 luType) const
{
    const SetLink* lpLink = mAnchor.mpParent;
    while (lpLink != NULL)
    {
        const SetNode* lpNode = static_cast<const SetNode*>(lpLink);
        if (mCompare(luType, lpNode->mValue.mType))
            lpLink = lpNode->mpLeft;
        else if (mCompare(lpNode->mValue.mType, luType))
            lpLink = lpNode->mpRight;
        else
            return &lpNode->mValue;
    }
    return NULL;
}

// @ 0x8280C598 -- DatabasePrivate ctor: build the registry from the schema's
// serialised DatabaseLoadData. Registers the class table (reserved to the
// schema's class count), the by-index compiled-type vector (numTypes + 1 for
// the NULL type), the keyed type set (the NULL type, then one TypeDesc per
// schema typename: key = hash64 of the name via TypeDesc::NameToType, byte size
// from the load record's size table, handler from the generated
// TypeDesc::Lookup), the two garbage rings, and primes the default data area.
Attrib::DatabasePrivate::DatabasePrivate(const DatabaseLoadData& lrLoad)
    : Database(*this)
    , mClasses(lrLoad.mNumClasses)
{
    mTypes.Construct();

    // The X360 body re-Reserves the class table to the load count (the ctor
    // seed already built it; Reserve asserts the table is not fixed-alloc).
    mClasses.Reserve(lrLoad.mNumClasses);

    mNumCompiledTypes = lrLoad.mNumTypes + 1;
    mCompiledTypes.reserve(mNumCompiledTypes);

    // Prime the shared default-data area for the largest schema type payload.
    Attrib::DefaultDataArea(lrLoad.mDefaultDataSize);

    // The NULL type: index 0, empty name, size 0, no handler.
    TypeDesc lNullDesc;
    lNullDesc.mType = 0;
    lNullDesc.mName = "";
    lNullDesc.mSize = 0;
    lNullDesc.mIndex = 0;
    lNullDesc.mHandler = NULL;
    mCompiledTypes.push_back(mTypes.Insert(lNullDesc));

    // One TypeDesc per schema typename (NUL-string walk; sizes parallel).
    const u32* lpSizes = lrLoad.GetTypeSizes();
    const char* lpcName = lrLoad.GetTypenames();
    for (unsigned int luIndex = 0; luIndex < lrLoad.mNumTypes; ++luIndex)
    {
        TypeDesc lDesc;
        lDesc.mType = TypeDesc_NameToType64(lpcName);
        lDesc.mName = lpcName;
        lDesc.mSize = lpSizes[luIndex];
        lDesc.mIndex = mCompiledTypes.size();
        lDesc.mHandler = static_cast<ITypeHandler*>(TypeDesc_LookupHandler(lDesc.mType));
        mCompiledTypes.push_back(mTypes.Insert(lDesc));

        while (*lpcName != '\0')
            ++lpcName;
        ++lpcName;
    }
}

// @ 0x82808118 -- Attrib::Database::GetTypeDesc: the keyed type-registry lookup
// (also resolves the generated handler via TypeDesc::Lookup on the X360 -- the
// stored row already carries it here). A miss falls back to the NULL type row
// (mCompiledTypes[0], the sentinel the DatabasePrivate ctor seeds first).
const TypeDesc& Database::GetTypeDesc(u64 luType) const
{
    const DatabasePrivate* lpPrivates = &mPrivates;
    const TypeDesc* lpDesc = lpPrivates->mTypes.Find(luType);
    if (lpDesc == NULL)
        lpDesc = lpPrivates->mCompiledTypes.data()[0];
    return *lpDesc;
}

// ARTIST Database::CollectGarbage calls the Class bag at 0x8280FA70.
template <>
void DatabasePrivate::CollectGarbageBag<Class>(ClassList& lrQueue)
{
    while (!lrQueue.empty())
    {
        const Class* lpOwner = lrQueue.front();
        CGS_ASSERT_AT(lpOwner != NULL, "NULL object found in garbage bag.",
                      KAC_ARTIST_DATABASE_FILE, 88);
        ClassPrivate* lpClass = lpOwner->GetPrivates();

        if (lpClass->mLayoutTable.GetRefs() == 0 && lpClass != NULL)
        {
            lpClass->~ClassPrivate();
            Attrib::Free(lpClass, sizeof(ClassPrivate), NULL);
        }
        lrQueue.pop_front();
    }
}

} // namespace Attrib

#undef CGS_ARTIST_FILE
