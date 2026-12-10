#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribloadandgo.h"
#include <new>                                              // ::new (placement)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"       // CgsCore::SPrintf
#include "SDKs/EATech/include/EASTL/algorithm.h"           // eastl::lower_bound
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttribHashMapTablePolicy.h" // HashMapTablePolicy
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/export/attribexportmanager.h" // Attrib::ExportManager
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsys.h"          // Attrib::Database (Initialize/Deinitialize GC pass)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h" // Attrib::Alloc
#define CGS_ARTIST_FILE "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\AttribSys/runtime/common/attribloadandgo.cpp"
#define CGS_ARTIST_FILE_ATTRIBSYS_H "..\\..\\..\\SDKs\\Packages\\AttribSys\\1.2.1.2\\attribsys/runtime/attribsys.h"
// Attrib::Vault::DataBlock member functions, reconstructed store-for-store from
// BURNOUT_X360_ARTIST.XEX (AttribSys v1.2.1.2):
//
//   Set          @ 0x82803210  bind a payload block (data ptr + 24-bit size + 8-bit kind)
//   ReleaseAsset @ 0x82803298  fire the GC release callback (if the block owns a live asset)
//                              then clear the block

// ReleaseAsset @ 0x82803298. Fire the host GC callback only when this block still owns a live
// asset (mData set AND kind byte non-zero). Then clear the block (mpData = 0; packed kind|size = 0).
void Attrib::Vault::DataBlock::ReleaseAsset(Vault::AssetID lAssetId, IGarbageCollector* lpGC)
{
    const bool lbReleaseAsset = (mpData != 0) && (GetKind() != 0);
    if (lbReleaseAsset)
    {
        // X360: gc->vtable[1](kind, id, data, size). r6 (lpData) still holds mData from the
        // earlier lwz r6,0(r31), so the natural block being freed is mpData.
        lpGC->ReleaseData(GetKind(), lAssetId, mpData, GetSize());
    }

    mpData = 0;
    mSize = 0;
    mKind = 0;
}

// The AttribSys assert scratch buffer (ARTIST byte_8300FEC8, 0x400 bytes; the same buffer attribsupport.cpp's
// AssertOnClassCheck formats into, and which the Vault constructor, ExportManager's constructor and DataBlock::Set
// fill before their checks).
static char sacAssertMessage[1024];

// Set @ 0x82803210. AttribSys packs the block size into 24 bits alongside an 8-bit kind tag,
// hard-limiting a single block to 0xFFFFFF bytes. The X360 formats the message into the scratch buffer with the size
// BEFORE the check (SPrintf 0x82803248, then `cmplw r31,0xFFFFFF ; ble`), so an inlined Set(NULL, 0, 0) keeps the
// SPrintf call and drops only the assert (Vault::ClearExport 0x82808344). Message text is X360 rodata, verbatim.
void Attrib::Vault::DataBlock::Set(void* lpData, unsigned int luSize, u8 lu8Kind)
{
    CgsCore::SPrintf(sacAssertMessage, sizeof(sacAssertMessage),
                     "AttribSys implementation limits file size to 24 MB (%d byte block encountered)",
                     static_cast<int>(luSize));
    CGS_ASSERT_AT(luSize <= 0xFFFFFF, sacAssertMessage, CGS_ARTIST_FILE, 198);

    mpData = lpData;
    // The size field is a read-modify-write that keeps the existing kind byte (rlwimi), then the kind byte is
    // stored on its own (stb) -- store-for-store with the X360 body (0x82803278..0x82803288).
    mSize = luSize;
    mKind = lu8Kind;
}

// Vault's class operator delete (DWARF attribloadandgo.h:130; private). The compiler builds Attrib::Vault's scalar
// deleting destructor 0x8280F098 from it: ~Vault(), then -- when the low should-free bit of the deleting flag is
// set -- operator delete(this, sizeof(Vault)), which returns the 88-byte (0x58) vault to the AttribSys package
// allocator with Attrib::Free (0x82804270: the census update, then the null / size guarded allocator Free; ARTIST
// inlines it there, cmplwi r30,0 / beq before the GetAttribS()->Free(this,88,0)). It is called from Vault::Release
// (DWARF attribloadandgo.cpp:537: the Release body calls operator delete) by ClassPrivate's live-class refcount
// teardown, CgsAttribSys::VaultSlot::DoUnload, Attrib::Collection::~Collection and DatabaseExportPolicy::Deinitialize.
// Twin of the Collection scalar deleting destructor (vechashmap.cpp @ 0x8280C510), size 88 vs 40.
void Attrib::Vault::operator delete(void* lpBlock, size_t lnBytes)
{
    Attrib::Free(lpBlock, lnBytes, NULL);
}

// GetExportData @ 0x82803420. The payload pointer of exported data block luIndex.
// The X360 asserts the index against the loaded export count (+0x44 = mNumExports)
// then returns mExportData[luIndex].mpData (the DataBlock array has an 8-byte stride;
// only the first word -- the payload pointer -- is read).
void* Attrib::Vault::GetExportData(unsigned int luIndex) const
{
    CGS_ASSERT_AT(luIndex < mNumExports,
        "Attrib::Vault given bad index.",
            CGS_ARTIST_FILE,
            526 /* ARTIST 0x82803450 */);
    return mExportData[luIndex].GetData();
}

// ResolveDependency @ 0x82803338. Bind a resolved dependency's payload into the
// vault. Dependency data blocks live in the shared mDepData array AFTER the vault's
// own block at [0], so dependency luIndex maps to mDepData[luIndex + 1] (the X360
// computes mDepData + 8*luIndex + 8). If that block was not already fully resolved
// (a live payload AND a non-zero kind) the resolved-dependency counter advances.
// The store itself is DataBlock::Set, which re-checks the 24-bit size limit.
void Attrib::Vault::ResolveDependency(unsigned int luIndex, void* lpData,
                                      unsigned int luSize, u8 lbIsAsset)
{
    CGS_ASSERT_AT((luIndex + 1) < mNumDependencies, "Attrib::Vault invalid dependency index.", CGS_ARTIST_FILE, 336);

    // DWARF lists no local for the block (D20): the body calls DataBlock::Inited and DataBlock::Set on the indexed
    // element (ARTIST computes mDepData + 8 * luIndex once and addresses the block at +8 for each of them).
    if (!mDepData[luIndex + 1].Inited())
        ++mResolvedCount;

    CGS_ASSERT_AT(lbIsAsset != 0, "Kind of zero is not allowed", CGS_ARTIST_FILE, 341);

    mDepData[luIndex + 1].Set(lpData, luSize, lbIsAsset);
}

// ExportManager::AddExportPolicy @ 0x82803138. Append one (type -> policy) row to the
// Database's reserved, TypeID-sorted policy table. The X360 asserts the reserved table
// is not already full, writes {type, policy} into the next free slot, then bumps the
// live count. The slot is taken from the OLD count before it is incremented (store-for-
// store with the X360, which computes &table[count] then stores count+1 first).
void Attrib::ExportManager::AddExportPolicy(TypeID luType, IExportPolicy* lpPolicy)
{
    CGS_ASSERT_AT(mNumPolicies < mMaxPolicies,
        "ExportManager::AddExportPolicy -- insufficient entries reserved in policy table.",
            CGS_ARTIST_FILE,
            46 /* ARTIST 0x82803168 */);


    ExportPolicyPair& lrSlot = mpPolicies[mNumPolicies];
    ++mNumPolicies;

    lrSlot.mType   = luType;
    lrSlot.mPolicy = lpPolicy;
}

// ExportManager::PrepareToDeinitialize @ 0x828031A8. Fan the per-policy pre-deinitialize
// hook out to every registered policy in the (sorted) policy table. The X360 walks the live
// table [0, mNumPolicies) and, for each row, virtual-dispatches through the policy's vtable
// (slot 7) with the vault; there is no per-row null guard. The vault is passed straight
// through untouched.
void Attrib::ExportManager::PrepareToDeinitialize(const Vault& lrVault)
{
    // The per-policy hook is non-const (DWARF IExportPolicy:82 takes Vault&);
    // the X360 manager hands the same vault pointer straight through this const
    // boundary.
    for (unsigned int luIndex = 0; luIndex < mNumPolicies; ++luIndex)
        mpPolicies[luIndex].mPolicy->PrepareToDeinitialize(const_cast<Vault&>(lrVault));
}

// ---------------------------------------------------------------------------
// The .vlt chunk fourCCs, read as native u32 words. The serialised container
// stores them so this compare works on either endianness of the DATA once the
// blob matches the host (the LE port flips them like any u32; BPR's shipped LE
// vaults prove the convention -- 'Vers' arrives as 'sreV' bytes).
// ---------------------------------------------------------------------------
static const u32 KU_CHUNK_VERS = 0x56657273u;   // 'Vers'
static const u32 KU_CHUNK_DEPN = 0x4465704Eu;   // 'DepN'
static const u32 KU_CHUNK_EXPN = 0x4578704Eu;   // 'ExpN'
static const u32 KU_CHUNK_PTRN = 0x5074724Eu;   // 'PtrN'

// Vault ctor @ 0x8280A2E8. Construct the in-memory view of one serialised .vlt
// image: walk the chunk stream to find Vers/DepN/ExpN/PtrN (StrN/DatN are not
// captured -- DatN is only ever reached through the ExpN entry offsets), count
// the export slots (the serialised seed plus one per policy-exported entry),
// carve the shared DataBlock/AssetID arrays (dependencies first, exports after),
// copy the dependency ids out of DepN, and bind the vault's own image as
// dependency block [0] (kind = lbType), which counts as the first resolved
// dependency.
Attrib::Vault::Vault(ExportManager& lExportMgr, AssetID lAssetId, void* lpData,
                     unsigned int luSize, u8 lbType, IGarbageCollector* lpGC)
    : mExportMgr(lExportMgr)
{
    (void)lAssetId;   // the X360 ctor zeroes mUserID regardless (SetUserID re-stamps it)

    mVersion = 0;
    mUserID = 0;
    mRefCount = 1;
    mGC = lpGC;
    // The constructor clears only the fields the original does (PS3 DecFIGS 0xAF5A70 stores +0, +8, +16, +20, +24, +28, +32, +44, +48, +52,
    // +56, +68, +72, +76, +80, +81); mDepIDs / mNumDependencies / mExportData / mExportIDs are written before any read
    // (ARTIST 0x8280A2E8 has no store to +36, +40, +60 or +64 ahead of the chunk walk).
    mDependencies = NULL;
    mDepData = NULL;
    mResolvedCount = 0;
    mPointers = NULL;
    mTransientData = NULL;
    mExports = NULL;
    mNumExports = 0;
    mNumAllocExports = 0;
    mNumLoadedExports = 0;
    mInited = false;
    mDeinited = false;

    // ---- chunk walk (cursor advances by each chunk's whole size) ----
    u8* lpCursor = static_cast<u8*>(lpData);
    u8* lpEnd = lpCursor + luSize;
    while (lpCursor < lpEnd)
    {
        ChunkBlock* lpChunk = reinterpret_cast<ChunkBlock*>(lpCursor);
        switch (lpChunk->muFourCC)
        {
            case KU_CHUNK_VERS:
                mVersion = *reinterpret_cast<const u64*>(lpCursor + 8);   // serialized .vlt blob: Vers payload after the 8-byte chunk header
                break;
            case KU_CHUNK_DEPN:
                mDependencies = reinterpret_cast<DependencyNode*>(lpChunk);
                break;
            case KU_CHUNK_EXPN:
                mExports = reinterpret_cast<ExportNode*>(lpChunk);
                break;
            case KU_CHUNK_PTRN:
                mPointers = lpChunk;
                break;
            default:   // StrN / DatN: not captured
                break;
        }
        lpCursor += lpChunk->muSize;
    }

    CGS_ASSERT_AT(mDependencies != NULL && mPointers != NULL && mExports != NULL,
               "Attrib::Vault could not find required chunk.", CGS_ARTIST_FILE, 249);

    mTransientData = static_cast<u8*>(lpData);
    // PS3 line table (attribloadandgo.cpp:253 / :254 / :255): the two counts are read and the allocation counter is
    // cleared before exportTable is formed (:258).
    mNumDependencies = static_cast<unsigned int>(mDependencies->mCount);
    mNumLoadedExports = static_cast<unsigned int>(mExports->mCount);
    mNumAllocExports = 0;
    const ExportEntry* exportTable = mExports->GetEntries();

    // Export-slot count: the serialised seed, plus one per entry whose type has
    // a registered policy that answers IsExported (the Database entry does; the
    // Class/Collection policies' IsExported is the folded `return false`).
    // DWARF attribloadandgo.cpp:258 / :259 / :261: exportTable, the loop index and the policy.
    for (unsigned int i = 0; i < mNumLoadedExports; ++i)
    {
        IExportPolicy* policy = mExportMgr.GetExportPolicy(exportTable[i].muTypeId);
        if (policy != NULL && policy->IsExported(exportTable[i].muTypeId))
            ++mNumAllocExports;
    }

    // Shared block arrays: dependencies first, the export span right after.
    // (X360 8-byte DataBlock / 8-byte AssetID strides; the x64 DataBlock widens,
    // so the carve is sizeof-based rather than the literal 8.)
    // DWARF attribloadandgo.cpp:270 / :277 list the two loop indexes `i` and no block-count local: ARTIST reads
    // mNumAllocExports and mNumDependencies again for every size and every loop test (0x8280A4D8 / 0x8280A53C), and
    // mDependencies again for every id (0x8280A594).
    mDepData = static_cast<DataBlock*>(
        Attrib::Alloc(sizeof(DataBlock) * (mNumAllocExports + mNumDependencies), "Attrib::DataBlocks"));
    mExportData = mDepData + mNumDependencies;
    for (unsigned int i = 0; i < mNumAllocExports + mNumDependencies; ++i)
    {
        // ARTIST constructs each block in the raw array (a null-tested placement new, 0x8280A520) before binding
        // any dependency.
        ::new (&mDepData[i]) DataBlock();
    }

    mDepIDs = static_cast<AssetID*>(
        Attrib::Alloc(sizeof(AssetID) * (mNumAllocExports + mNumDependencies), "Attrib::AssetIDs"));
    mExportIDs = mDepIDs + mNumDependencies;
    for (unsigned int i = 0; i < mNumDependencies; ++i)
        mDepIDs[i] = mDependencies->GetIds()[i];

    // Bind the vault's own serialised image as dependency block [0].
    CGS_ASSERT_AT(lbType != 0, "Kind of zero is not allowed", CGS_ARTIST_FILE, 281);
    mDepData[0].Set(lpData, luSize, lbType);
    ++mResolvedCount;
}

// Initialize @ 0x8280A660. Commit a fully resolved vault into the live attribute
// database: (1) apply the PtrN fixup records, (2) hand every serialised export
// to its type's policy (the policies build the DatabasePrivate / ClassPrivate /
// Collection objects), then (3) release the vault's own image block (the GC
// callback; the serialised .vlt is no longer needed once the fixed-up payloads
// have been consumed) and drop the consumed chunk pointers.
void Attrib::Vault::Initialize()
{
    CGS_ASSERT_AT(!HasUnresolvedDependency(),
               "Attrib::Vault has unresolved dependency on call to initialize.", CGS_ARTIST_FILE, 363);
    CGS_ASSERT_AT(!mInited, "Attrib::Vault initialized more than once.", CGS_ARTIST_FILE, 364);

    // ---- (1) PtrN fixups: records after the chunk header, until an unknown type ----
    // DWARF attribloadandgo.cpp:367..:375 and :401 / :402 list this body's locals: fixuptarget, fixupsize, depcount (the
    // dependency count, held in a register across the loop: ARTIST loads it once, 0x8280A6D4), endOfPtrs, ptr and
    // targetptr; the cross-vault arm adds depVault and exportindex.
    char* fixuptarget = NULL;
    unsigned int fixupsize = 0;
    unsigned int depcount = mNumDependencies;
    bool endOfPtrs = false;
    const PointerNode* ptr =
        reinterpret_cast<const PointerNode*>(reinterpret_cast<u8*>(mPointers) + 8);
    while (!endOfPtrs)
    {
        // The slot address is formed before the dispatch (DWARF :375's block): ARTIST reads the record's slot offset
        // once ahead of the jump table (0x8280A6FC) and the arms store through it.
        char** targetptr = reinterpret_cast<char**>(fixuptarget + ptr->muSlotOffset);
        switch (ptr->muType)
        {
            case 1:
                // Zero the slot in the current block.
                *targetptr = NULL;
                break;

            case 2:
                // Select the current block (a resolved dependency's data).
                CGS_ASSERT_AT(ptr->muDepIndex < depcount,
                           "Attrib::Vault dependency reference has invalid index.", CGS_ARTIST_FILE, 388);
                fixuptarget = static_cast<char*>(mDepData[ptr->muDepIndex].GetData());
                fixupsize = mDepData[ptr->muDepIndex].GetSize();
                break;

            case 3:
            {
                // Pointer fixup: *(current + slot) = dep[idx].data + dataOffset (X360 stwx of one word).
                CGS_ASSERT_AT(ptr->muDepIndex < depcount,
                           "Attrib::Vault dependency reference has invalid index.", CGS_ARTIST_FILE, 394);
                CGS_ASSERT_AT(ptr->muSlotOffset <= fixupsize - 4,
                           "Attrib::Vault has invalid fixup offset.", CGS_ARTIST_FILE, 395);
                *targetptr = static_cast<char*>(mDepData[ptr->muDepIndex].GetData()) + ptr->muDataOffset;
                break;
            }

            case 4:
            {
                // Cross-vault export import: the dependency's data is another
                // Attrib::Vault; find its export whose id's low doubleword-half
                // matches the record (the X360 compares the 32-bit word at BE +4
                // == the truncated id) and store that export's payload pointer.
                CGS_ASSERT_AT(ptr->muDepIndex < depcount,
                           "Attrib::Vault dependency reference has invalid index.", CGS_ARTIST_FILE, 399);
                CGS_ASSERT_AT(ptr->muSlotOffset <= fixupsize - 4,
                           "Attrib::Vault has invalid fixup offset.", CGS_ARTIST_FILE, 400);
                const Vault* depVault = static_cast<const Vault*>(mDepData[ptr->muDepIndex].GetData());
                unsigned int exportindex = depVault->FindExportID(ptr->muDataOffset);
                if (exportindex != 0xFFFFFFFFu)
                    *targetptr = static_cast<char*>(depVault->GetExportData(exportindex));
                break;
            }

            default:
                endOfPtrs = true;   // the type-0 terminator record
                break;
        }
        ++ptr;
    }

    // ---- (2) initialize every serialised export through its policy ----
    // The X360 captures the entry cursor, then drops mExports before the loop.
    // DWARF attribloadandgo.cpp:415 / :419 / :421: exportTable, i and policy. The bound is the member, read again at
    // every iteration (ARTIST 0x8280A944 `lwz r11,0x4c(r29)`).
    const ExportEntry* exportTable = mExports->GetEntries();
    mExports = NULL;
    for (unsigned int i = 0; i < mNumLoadedExports; ++i)
    {
        IExportPolicy* policy = mExportMgr.GetExportPolicy(exportTable[i].muTypeId);
        if (policy != NULL)
        {
            policy->Initialize(*this, exportTable[i].muTypeId, exportTable[i].muExportId,
                               mTransientData + exportTable[i].muOffset, exportTable[i].muSize);
        }
    }

    // ---- (3) release the vault's own image block; drop the consumed chunks ----
    mDepData[0].ReleaseAsset(mDepIDs[0], mGC);
    mDependencies = NULL;
    mPointers = NULL;
    mInited = true;
}

// Deinitialize @ 0x8280E6F0. Tear the vault back out of the live database: fan
// the per-policy pre-deinitialize hook out, run each initialized export's policy
// Deinitialize (the export DataBlock's kind byte is the policy index Export()
// stamped), collect the database garbage, then release the remaining dependency
// blocks (the bin/asset payloads; block [0] was already released by Initialize).
void Attrib::Vault::Deinitialize()
{
    CGS_ASSERT_AT(mInited && !mDeinited,
               "Attrib::Vault deinitializing unintialized or deinitialized vault", CGS_ARTIST_FILE, 454);

    if (mRefCount > 0)
    {
        // X360 hands (mgr, vault) through the const boundary; the manager fans
        // the non-const per-policy hook out.
        const_cast<ExportManager&>(mExportMgr).PrepareToDeinitialize(*this);

        for (unsigned int d = mNumExports; d > 0; )
        {
            --d;
            // DWARF lists only `d` (attribloadandgo.cpp:473): the kind byte is read for each of the two lookups (ARTIST
            // loads it again at 0x8280E79C) and the by-reference type argument is the call's own temporary.
            IExportPolicy* lpPolicy = mExportMgr.GetExportPolicyByIndex(mExportData[d].GetKind());
            if (lpPolicy != NULL)
                lpPolicy->Deinitialize(*this, mExportMgr.GetExportPolicyTypeByIndex(mExportData[d].GetKind()), mExportIDs[d]);
        }
    }

    Database::Get().CollectGarbage();

    mDeinited = true;
    for (unsigned int luIndex = 1; luIndex < mNumDependencies; ++luIndex)
        mDepData[luIndex].ReleaseAsset(mDepIDs[luIndex], mGC);
}

// Export @ 0x8280A988. Register one initialized export's live data into the next
// free slot: store the export id, resolve the type's policy index (it becomes
// the DataBlock kind byte -- 0xFF when the type has no policy -- so Deinitialize
// can dispatch), and bind {lpData, luSize} into the slot.
void Attrib::Vault::Export(const TypeID& lrType, const ExportID& lrExport,
                           void* lpData, unsigned int luSize)
{
    CGS_ASSERT_AT(mNumExports < mNumAllocExports,
               "Attrib::Vault::Export called more times than IsExported returned true.", CGS_ARTIST_FILE, 479);

    const unsigned int luIndex = mNumExports;
    ++mNumExports;
    mExportIDs[luIndex] = lrExport;

    mExportData[luIndex].Set(lpData, luSize, static_cast<u8>(mExportMgr.GetExportPolicyIndex(lrType)));
}

// ClearExport. Reset the export DataBlock registered under lrExport.
// FindExportID is inlined (a linear scan of mExportIDs, ~0 on a miss) and so is
// DataBlock::Set(NULL, 0, 0): the console still formats the 24-bit size-limit
// message into the assert buffer, then clears the payload pointer, the 24-bit
// size and the kind byte. An id that is not registered leaves the vault untouched.
void Attrib::Vault::ClearExport(const ExportID& lrExport)
{
    const unsigned int luIndex = FindExportID(lrExport);
    if (luIndex < mNumExports)
        mExportData[luIndex].Set(NULL, 0, 0);
}

// ExportManager ctor (inlined by the X360 into Database::GetExportPolicies
// @0x8280DC70): reserve a fixed policy table. The reserve>254 guard's message is
// SPrintf'd into the assert buffer at the X360 site before the check.
Attrib::ExportManager::ExportManager(unsigned int luReserve)
{
    // The PS3 line table puts the check at attribloadandgo.cpp:35 (0xAF4E70, after the SPrintf of the message into the format
    // buffer; ARTIST's inlined copy in Database::GetExportPolicies 0x8280DC70 folds the test away for its constant 3).
    CGS_ASSERT_AT(luReserve <= 254,
               "Attrib::ExportManager does not support reserving or adding more than 254 policies (%d requested).", CGS_ARTIST_FILE, 35);
    mMaxPolicies = luReserve;
    mNumPolicies = 0;
    mpPolicies = static_cast<ExportPolicyPair*>(
        Attrib::Alloc(sizeof(ExportPolicyPair) * luReserve, "Attrib::ExportPolicyPair"));
}

// The pair ordering quick_sort/lower_bound use: ascending TypeID.
bool Attrib::ExportManager::ExportPolicyPair::operator<(const ExportPolicyPair& lrOther) const
{
    return mType < lrOther.mType;
}

// SortPolicies -- the eastl::quick_sort<ExportPolicyPair*> instantiation
// Database::GetExportPolicies runs over the (tiny) pair table; an insertion
// sort is the same observable ordering for the sorted-table contract.
void Attrib::ExportManager::SortPolicies()
{
    for (unsigned int luIndex = 1; luIndex < mNumPolicies; ++luIndex)
    {
        const ExportPolicyPair lPair = mpPolicies[luIndex];
        unsigned int luSlot = luIndex;
        while (luSlot > 0 && lPair < mpPolicies[luSlot - 1])
        {
            mpPolicies[luSlot] = mpPolicies[luSlot - 1];
            --luSlot;
        }
        mpPolicies[luSlot] = lPair;
    }
}

// GetExportPolicyIndex (DWARF attribloadandgo.h:112) -- the eastl::lower_bound
// instantiation (@0x82808FE8) the X360 inlines at every Vault dispatch site.
// NB the X360 sites use the raw lower_bound result with only a `< end` guard,
// NO key-equality re-check (Vault ctor @0x8280A308 / Initialize @0x8280A8xx /
// Export @0x8280AA0x) -- an absent type whose lower bound lands on a bigger key
// would dispatch that bigger key's policy. Reproduced verbatim; every type the
// shipped schema/vault data stores has an exact policy row, so the branch is
// value-identical on real data.
unsigned int Attrib::ExportManager::GetExportPolicyIndex(TypeID luType) const
{
    ExportPolicyPair* lpBegin = mpPolicies;
    ExportPolicyPair* lpEnd = lpBegin + mNumPolicies;
    ExportPolicyPair* lpFound = eastl::lower_bound(lpBegin, lpEnd, ExportPolicyPair(luType, NULL));
    if (lpFound < lpEnd)
        return static_cast<unsigned int>(lpFound - lpBegin);
    return 0xFFFFFFFFu;   // ARTIST 0x8280AA3C: li r10,-1 when the search ran off the table
}

// ARTIST holds ONE out-of-line instance of the policy search (0x82808FE8), called from Vault::Export and the inlined
// GetExportPolicyIndex copies.
template Attrib::ExportManager::ExportPolicyPair* eastl::lower_bound(Attrib::ExportManager::ExportPolicyPair*,
    Attrib::ExportManager::ExportPolicyPair*, const Attrib::ExportManager::ExportPolicyPair&);

// GetExportPolicy (DWARF attribloadandgo.h:109) -- the pointer form; NULL when
// the type has no exact policy row.
// ARTIST's inlined copies (Vault::Initialize 0x8280A8F8..0x8280A90C) keep the lower_bound pointer and test it against the end
// of the table (`cmplw r3,r30 ; bge`) before reading the policy word at +8: no index round trip.
Attrib::IExportPolicy* Attrib::ExportManager::GetExportPolicy(TypeID luType) const
{
    ExportPolicyPair* lpEnd = mpPolicies + mNumPolicies;
    ExportPolicyPair* lpFound = eastl::lower_bound(mpPolicies, lpEnd, ExportPolicyPair(luType, NULL));
    if (lpFound < lpEnd)
        return lpFound->mPolicy;
    return NULL;
}

// GetExportPolicyByIndex / GetExportPolicyTypeByIndex (DWARF attribloadandgo.cpp:64 / :72).
Attrib::IExportPolicy* Attrib::ExportManager::GetExportPolicyByIndex(unsigned int luIndex) const
{
    if (luIndex < mNumPolicies)
        return mpPolicies[luIndex].mPolicy;
    return NULL;
}

Attrib::TypeID Attrib::ExportManager::GetExportPolicyTypeByIndex(unsigned int luIndex) const
{
    if (luIndex < mNumPolicies)
        return mpPolicies[luIndex].mType;
    return 0;
}

// ~Vault @ 0x8280EF38. Destroy a loaded vault. If it is still live (initialized and not yet
// deinitialized) it is torn down first (Deinitialize). Then the destructor asserts every
// export block was cleared by that deinitialize -- a leftover live payload means a dangling
// reference -- before returning the two shared block arrays (the DataBlocks and their AssetIDs)
// to the AttribSys package allocator. Both arrays hold (mNumDependencies + mNumAllocExports)
// eight-byte entries, so each free is 8*(that count) bytes; the census update and the NULL-guarded
// package-allocator free the X360 inlines are Attrib::Free's. Diagnostic tags are the X360 rodata, verbatim.
Attrib::Vault::~Vault()
{
    if (mInited && !mDeinited)
        Deinitialize();

    // Dangling-reference guard: after deinitialize every export DataBlock must have had its
    // payload pointer cleared. (Empty export set trivially satisfies this.)
    bool lbExportsCleared = true;
    for (unsigned int luIndex = 0; luIndex < mNumExports; ++luIndex)
    {
        if (mExportData[luIndex].GetData() != 0)
        {
            lbExportsCleared = false;
            break;
        }
    }
    CGS_ASSERT_AT(lbExportsCleared,
               "Attrib::Vault destructor failed to clear exports after deinitialize; likely problem with dangling references.", CGS_ARTIST_FILE, 291);

    // Both shared arrays were allocated one slot per (dependency + reserved
    // export) by the ctor (8-byte X360 strides; the x64 DataBlock widens, so the
    // byte counts are sizeof-based to mirror the ctor's Alloc exactly and keep
    // the shared byte census balanced).
    const size_t lnBlockCount = static_cast<size_t>(mNumDependencies + mNumAllocExports);
    Attrib::Free(mDepData, sizeof(DataBlock) * lnBlockCount, "Attrib::DataBlocks");
    Attrib::Free(mDepIDs, sizeof(AssetID) * lnBlockCount, "Attrib::AssetIDs");
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_ATTRIBSYS_H
