#ifndef CGS_SOUND_PLAYBACK_CGSREGISTRY_H
#define CGS_SOUND_PLAYBACK_CGSREGISTRY_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include <cstddef>

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"

// ARTIST's __FILE__ for this header (the unity include form), written as the asserts below bake it.
#define CGS_ARTIST_CGSREGISTRY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsRegistry.h"

// CgsSound::Playback::Registry - a fixed-capacity, open-addressed hash table of
// Entity pointers laid out over a single externally-supplied data blob (the
// canonical DWARF home is CgsRegistry.h:55). This file models the slice the
// boot-trace Registry TU needs: the RegistrySpec, a minimal Entity, and the
// Registry's data layout + the (RegistrySpec) ctor and AddEntity.
namespace CgsSound
{
namespace Playback
{

struct Registry;

// CgsDataStructures.h:106. One registry entry: an interned name plus an interned
// type-name. FLAG: MINIMAL home for the Registry TU only -- the full Entity
// (CgsDataStructures.h: Entity(Name)/Entity(Name,Name)/operator==/GetName/SetName/
// GetTypeName/EndianSwap and its ContentClass/ContentType/... subclasses) is
// DEFERRED to its own CgsDataStructures.* TU. Modelled member-for-member by NAME:
// mName @ +0, mTypeName @ +4 on X360 (each a 4-byte Name). Registry::AddEntity
// reads mName.GetValue() (the X360 `*a2`) and tests mTypeName.GetValue() != 0
// (the X360 `a2[1]`), so only those two members and their order are load-bearing.
struct Entity
{
    Name mName;      // CgsDataStructures.h:201  (+0) interned entry name
    Name mTypeName;  // CgsDataStructures.h:202  (+4) interned entry type-name

    // DWARF CgsDataStructures.h:109 / :114: the only constructors (there is no default one). The type name
    // is stored by the base initialiser, ahead of the derived members' stores: ARTIST's
    // VoiceSchema::VoiceSchema 0x82691E98 stores +4 first and leaves mName (+0) untouched.
    Entity(Name lTypeName) : mTypeName(lTypeName) {}
    Entity(Name lName, Name lTypeName) : mName(lName), mTypeName(lTypeName) {}

    bool operator==(const Entity& lrOther) const
    {
        return (lrOther.mName == mName) && (lrOther.mTypeName == mTypeName);
    }

    // CgsDataStructures.h (DWARF, part of the deferred Entity surface above). The
    // interned entry name accessor. FLAG (additive home-grow): the SpliceBankStatistics
    // TTY dump reads a ContentSpec's name via GetName() (X360 SpliceBankStatistics::
    // DumpToTty inlines the `*(spec + 0)` mName read). DWARF CgsDataStructures.h:145 returns
    // the Name BY VALUE (`Name GetName() const`): DumpToTty 0x826A2FE0 copies it into a stack
    // temporary and streams that through operator<<(StrStreamBase&, const Name&).
    Name GetName() const { return mName; }
    Name GetTypeName() const { return mTypeName; }

    // CgsDataStructures.h:178/187/198 (DWARF). The serialization member-pointer
    // fixup helpers, static templates on Entity. A serialized entity stores every
    // referenced entity pointer as a low-bit-tagged interned-Name index; these
    // convert between that index form and a live pointer:
    //   Resolve   -- index -> live pointer (look the Name up in the registry)
    //   Unresolve -- live pointer -> index (re-tag)
    //   Relocate  -- rebase a live pointer between two registry data blobs
    // The fixer TUs (EntityFixer<ContentType>::Do*, EntityFixer<SlotSchema>::Do*)
    // call these as Entity::ResolveMemberPointer<ContentClass>(&slot, registry),
    // etc. FLAG (DEFER): declared-only -- bodied in their own Entity TU.
    template <typename T>
    static void ResolveMemberPointer(const T** appMember, const Registry& arRegistry);
    template <typename T>
    static void UnresolveMemberPointer(const T** appMember);
    template <typename T>
    static void RelocateMemberPointer(const T** appMember, u8* apu8Base,
                                      const Registry& arTo,
                                      const Registry& arFrom);
};

// CgsDataStructures.h:178/187/198 (DWARF). Namespace-scope free-function template
// forms of the member-pointer fixup helpers. Several fixers (EntityFixer<VoiceSpec>,
// EntityFixer<VoiceSchema>, EntityFixer<FeatureSchema>) call the UNqualified free
// templates rather than the Entity:: statics -- the X360 mangling attests both
// exist. FLAG (DEFER): declared-only, bodied in their own TU.
template <typename T>
void ResolveMemberPointer(const T** appMember, const Registry& arRegistry);
template <typename T>
void UnresolveMemberPointer(const T** appMember);
template <typename T>
void RelocateMemberPointer(const T** appMember, u8* apu8Base,
                           const Registry& arTo, const Registry& arFrom);

// CgsRegistry.h:42. The sizing descriptor passed to Registry construction.
struct RegistrySpec
{
    u32    mu32EntityCount;     // CgsRegistry.h:43  hash-table slot count
    size_t muDataSize;          // CgsRegistry.h:44  entity data-blob byte size
    size_t muStringTableSize;   // CgsRegistry.h:45  string-table byte size

    // CgsRegistry.h:47. Only the string table has a default: Module::Prepare 0x826E933C..0x826E9358 stores one zero per spec.
    RegistrySpec() : muStringTableSize(0) {}
};

// CgsRegistry.h:55. Open-addressed Entity-pointer hash table.
//
// HOST-WIDTH FLAG: on the X360 every member below is 4 bytes and the slot array
// begins immediately after muNameHashMask at +0x1C (the asm `addi r9, r23, 0x1C`
// and word indices a1[0..6], slots at a1[7+]). On the 64-bit host the pointer
// members widen to 8 bytes, so those absolute X360 offsets do NOT hold -- members
// are pinned BY NAME and SEQUENCE only, never by static_assert on absolute offset.
struct Registry
{
    // CgsRegistry.h:146. Walks the occupied slots: a new iterator and ++ both step over the empty ones, unbounded, as ARTIST's
    // expansion in GenericRwacFactory::AddRegistry does (0x826C1B10..0x826C1B34, 0x826C1BB0..0x826C1BCC).
    struct iterator
    {
        iterator() : mppEntity(0) {}
        iterator(const Entity** appEntity) : mppEntity(appEntity)
        {
            while (*mppEntity == 0)
                ++mppEntity;
        }
        const Entity& operator*() const { return **mppEntity; }
        const Entity* operator->() const { return *mppEntity; }
        iterator& operator++()
        {
            ++mppEntity;
            while (*mppEntity == 0)
                ++mppEntity;
            return *this;
        }
        bool operator==(const iterator& arOther) const { return mppEntity == arOther.mppEntity; }
        bool operator!=(const iterator& arOther) const { return mppEntity != arOther.mppEntity; }

    private:
        const Entity** mppEntity;   // CgsRegistry.h:177
    };

private:
    friend struct Entity;

    u32        mu32EntityCount;     // CgsRegistry.h:232  (a1[0]) live entry count
    u32        mu32EntityCapacity;  // CgsRegistry.h:233  (a1[1]) slot-array length
    size_t     muDataSize;          // CgsRegistry.h:234  (a1[2]) entity-blob size
    u8*        mpu8Data;            // CgsRegistry.h:235  (a1[3]) entity-blob start
    size_t     muStringTableSize;   // CgsRegistry.h:236  (a1[4]) string-table size
    char*      mpcStringTable;      // CgsRegistry.h:237  (a1[5]) string-table start
    uintptr_t  muNameHashMask;      // CgsRegistry.h:239  (a1[6]) capacity-1 mask

    // CgsRegistry.h. The open-addressing slot array. On X360 it is the words at
    // a1[7..] (in-place, contiguous with the header in the supplied blob). Modelled
    // as a trailing 1-length array so GetFirstEntity()/the probe loops can index it
    // BY NAME; the real length is mu32EntityCapacity. FLAG (host-width: the X360
    // header occupies 0x1C bytes before this; host header is wider, but AddEntity
    // never assumes the blob byte size, so the named indexing stays faithful).
    const Entity* mapEntity[1];

public:
private:

    const Entity** GetFirstEntity() { return mapEntity; }
    const Entity* const* GetFirstEntity() const { return mapEntity; }
    u8* GetDataStart()
    {
        return reinterpret_cast<u8*>(mapEntity + mu32EntityCapacity);
    }
    const u8* GetDataStart() const
    {
        return reinterpret_cast<const u8*>(mapEntity + mu32EntityCapacity);
    }
    char* GetStringTableStart()
    {
        return muStringTableSize != 0
            ? reinterpret_cast<char*>(GetDataStart() + muDataSize)
            : 0;
    }

public:
    // CgsRegistry.h:123
    const char* GetStringTableStart() const
    {
        if (muStringTableSize != 0)
            return reinterpret_cast<const char*>(GetDataStart() + muDataSize);
        return 0;
    }

private:

    // CgsRegistry.h:230 / X360 @0x826A22A8. Return the corresponding entity in
    // the copy beginning at apu8Base and relocate its nested member pointers.
    const Entity* Import(u8* apu8Base, const Entity& arEntity,
                         const Registry& arFrom) const;

public:
    // CgsRegistry.h:73. Build the table in place over a supplied blob.
    explicit Registry(const RegistrySpec& lSpec);

    // CgsRegistry.h:97. Insert an Entity pointer by open addressing. Returns true
    // on success, false if the table is full. Bodied store-for-store from the
    // X360 AddEntity @ 0x82692DA0.
    bool AddEntity(const Entity& lEntity);

    // CgsRegistry.h:95/97/137/204/211. The runtime registry operations used by
    // Module::AddRegistry and the factory merge path.
    Registry& operator+=(Registry& lOther);

    // CgsRegistry.h:62 -- the bytes a registry built from the given spec occupies.
    static size_t GetAllocationSize(const RegistrySpec& lRegistrySpec)
    {
        return offsetof(Registry, mapEntity) + lRegistrySpec.mu32EntityCount * sizeof(const Entity*)
             + lRegistrySpec.muDataSize + lRegistrySpec.muStringTableSize;
    }

    // DWARF CgsRegistry.h:105..120
    u32    GetEntityCount() const          { return mu32EntityCount; }
    u32    GetAvailableEntityCount() const { return mu32EntityCapacity - mu32EntityCount; }
    size_t GetUsedSpace() const            { return mpu8Data - GetDataStart(); }
    size_t GetAvailableSpace() const       { return muDataSize - GetUsedSpace(); }
    size_t GetUsedStringTable() const
    {
        if (muStringTableSize != 0)
            return mpcStringTable - GetStringTableStart();
        return 0;
    }
    size_t GetAvailableStringTable() const { return muStringTableSize - GetUsedStringTable(); }

    // Header-inline (ARTIST has no out-of-line Registry::Contains; it is expanded into the
    // Entity::RelocateMemberPointer copies, 0x826A6148 etc.: `data start <= entity && data end > entity`; ARTIST's
    // compares keep the registry bound as the first operand, `cmplw start, entity ; bgt`).
    bool Contains(const Entity& arEntity) const
    {
        const u8* lpu8Entity = reinterpret_cast<const u8*>(&arEntity);
        return GetDataStart() <= lpu8Entity && mpu8Data > lpu8Entity;
    }
    void FixUp();
    void Resolve(const Registry& arRegistry);

    // CgsRegistry.h (DWARF). Type-checked entity lookup by interned Name. The X360
    // `bl Registry::GetEntity<T>` body is reconstructed out-of-line below (ONE shared
    // template body; the explicit instantiations live in CgsRegistry.cpp). Non-const
    // Name& per DWARF. Returns 0 when the name is not present.
    template <typename T>
    const T* GetEntity(Name arName) const;

    // FLAG (additive accessor exposure, 2026-08-25 wave 4): named access for the
    // three serialised-size words RegistryResourceType::GetSerialisedResourceDescriptor
    // @0x82667DE8 reads (the X360 a3[1]/a3[2]/a3[4] word reads -- wrong on the host
    // where the pointer members widen, hence by name).
    iterator begin() { return iterator(mapEntity); }
    iterator end() { return iterator(mapEntity + mu32EntityCapacity); }

    u32    GetEntityCapacity() const  { return mu32EntityCapacity; }
    size_t GetDataSize() const        { return muDataSize; }
    size_t GetStringTableSize() const { return muStringTableSize; }
    // CgsRegistry.h:67. The whole in-place image: the 7-word header, the slot array, the data
    // blob and the string table (ARTIST: `(capacity + 7) * 4 + muStringTableSize + muDataSize`,
    // read inline by SplicerFactory::SplicerFactory at 0x826DB080..0x826DB09C).
    size_t GetAllocatedSize() const
    {
        const size_t luHeaderBytes = static_cast<size_t>(
            reinterpret_cast<const u8*>(mapEntity) -
            reinterpret_cast<const u8*>(this));
        return luHeaderBytes + sizeof(mapEntity[0]) * mu32EntityCapacity
             + muDataSize + muStringTableSize;
    }
    size_t GetSerialisedSize() const { return GetAllocatedSize(); }
    const Entity* GetEntityAtSlot(u32 au32Index) const
    {
        return au32Index < mu32EntityCapacity ? mapEntity[au32Index] : 0;
    }

    // Debug-TTY dump of the table (caller: Module::DumpRegistries).
    void Dump();
};

// =============================================================================
// Registry::GetEntity<T>  (X360 family @ 0x8268E388 .. 0x826906A8; representative
// GetEntity<ContentClass> @ 0x8268FFA0). ONE shared out-of-line template body --
// every instantiation is identical apart from T::SK_TYPE_NAME (the X360 per-type
// static type-name word `dword_XXXX` loaded once before the probe). Reconstructed
// store-for-store from the asm:
//
//   lppSlot   = this + 0x1C            (the open-addressing slot array, GetFirstEntity)
//   maskedHash = (name >> 1) & mask    ((*a2 >> 1) & *(this+0x18))
//   assert maskedHash < capacity       (CgsRegistry.h:432 "Masked hash ...")
//   typeName  = T::SK_TYPE_NAME        (the per-T static word read into r7)
//   -- forward probe [maskedHash, capacity): first empty slot => miss (return 0);
//      first slot whose mName == name AND mTypeName == typeName => hit (return it);
//      running past capacity falls through to the wrap span.
//   -- wrap probe [0, maskedHash): same empty-slot/match test; exhausting => miss.
//
// The matched slot is returned as the raw Entity* re-typed to T* -- the X360 does
// `result = mapEntity[i]` with NO pointer adjustment (Entity is the sole base at
// offset 0 for every element type), so reinterpret_cast is the faithful form and
// also tolerates element types modelled as standalone (non-Entity-derived) structs.
// =============================================================================
template <typename T>
const T* Registry::GetEntity(Name arName) const
{
    // DWARF CgsRegistry.h:426..435: lppEntity (GetFirstEntity()), luNameHash, luMaskedHash, the streamed
    // assert at :432, luStart, luIndex; the probe compares Name::operator== twice (name, then type).
    const Entity* const* lppEntity = GetFirstEntity();
    const uintptr_t luNameHash = arName.GetValue();
    const uintptr_t luMaskedHash = (luNameHash >> 1) & muNameHashMask;
    // ARTIST streams this message at CgsRegistry.h:432 (0x8268F988 / 0x8268FAF0 / 0x8268FCC8: an inlined
    // operator<<(const char*) of exactly this literal).
    CGS_ASSERT_STREAM_AT(luMaskedHash < mu32EntityCapacity, "Masked hash has gone out of range\n",
        "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsRegistry.h", 432);

    // Forward probe [luStart, capacity), then the wrap span [0, luStart): the first empty slot is a miss,
    // the first slot with this name and type is the hit.
    const u32 luStart = static_cast<u32>(luMaskedHash);
    u32 luIndex = luStart;
    for (; luIndex < mu32EntityCapacity; ++luIndex)
    {
        if (lppEntity[luIndex] == 0)
        {
            return 0;
        }
        if (lppEntity[luIndex]->mName == arName && lppEntity[luIndex]->mTypeName == T::SK_TYPE_NAME)
        {
            return reinterpret_cast<const T*>(lppEntity[luIndex]);
        }
    }
    for (luIndex = 0; luIndex < luStart; ++luIndex)
    {
        if (lppEntity[luIndex] == 0)
        {
            return 0;
        }
        if (lppEntity[luIndex]->mName == arName && lppEntity[luIndex]->mTypeName == T::SK_TYPE_NAME)
        {
            return reinterpret_cast<const T*>(lppEntity[luIndex]);
        }
    }
    return 0;
}

// =============================================================================
// Serialized member-pointer helpers (X360 CgsRegistry.h:753-805 family).
// A low-bit-set value is an unresolved Name. A live pointer must name the right
// entity type. During a registry merge, pointers already in the destination stay
// put; pointers into the source are imported at the same data-blob displacement.
// =============================================================================
// The three Entity helpers assert on the member slot at ARTIST's CgsRegistry.h lines (Resolve 758/759,
// Unresolve 731/732/736, Relocate 789/790/794/800: 0x826A6D90 / 0x826A6070 / 0x826A6148), then branch on the
// slot's low bit; there is no early return.
template <typename T>
void Entity::ResolveMemberPointer(const T** appMember, const Registry& arRegistry)
{
    CGS_ASSERT_AT(appMember != 0, "lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 758);
    CGS_ASSERT_AT(*appMember != 0, "*lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 759);
    if ((reinterpret_cast<uintptr_t>(*appMember) & 1u) != 0u)
    {
        Name lName(reinterpret_cast<uintptr_t>(*appMember));                 // DWARF h:760
        const T* lpEntity = arRegistry.GetEntity<T>(lName);                  // DWARF h:764
        if (lpEntity != 0)
            *appMember = lpEntity;
    }
}

template <typename T>
void Entity::UnresolveMemberPointer(const T** appMember)
{
    CGS_ASSERT_AT(appMember != 0, "lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 731);
    CGS_ASSERT_AT(*appMember != 0, "*lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 732);
    if ((reinterpret_cast<uintptr_t>(*appMember) & 1u) == 0u)
    {
        CGS_ASSERT_AT(T::SK_TYPE_NAME == (*appMember)->mTypeName,
                      "T::SK_TYPE_NAME == (*lppEntity)->GetTypeName()", CGS_ARTIST_CGSREGISTRY_H_FILE, 736);
        if (*appMember != 0)
        {
            const Name lName = (*appMember)->mName;                          // DWARF h:740
            *appMember = reinterpret_cast<const T*>(lName.GetValue());
        }
    }
}

template <typename T>
void Entity::RelocateMemberPointer(const T** appMember, u8* apu8Base,
                                   const Registry& arTo,
                                   const Registry& arFrom)
{
    CGS_ASSERT_AT(appMember != 0, "lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 789);
    CGS_ASSERT_AT(*appMember != 0, "*lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 790);
    if ((reinterpret_cast<uintptr_t>(*appMember) & 1u) == 0u)
    {
        CGS_ASSERT_AT(T::SK_TYPE_NAME == (*appMember)->mTypeName,
                      "T::SK_TYPE_NAME == (*lppEntity)->GetTypeName()", CGS_ARTIST_CGSREGISTRY_H_FILE, 794);
        if (*appMember != 0)
        {
            if (!arTo.Contains(**appMember))
            {
                CGS_ASSERT_AT(arFrom.Contains(**appMember),
                              "lRegistryFrom.Contains(**lppEntity)", CGS_ARTIST_CGSREGISTRY_H_FILE, 800);
                *appMember = reinterpret_cast<const T*>(
                    arTo.Import(apu8Base, **appMember, arFrom));
            }
        }
    }
}

template <typename T>
void ResolveMemberPointer(const T** appMember, const Registry& arRegistry)
{
    Entity::ResolveMemberPointer<T>(appMember, arRegistry);
}

template <typename T>
void UnresolveMemberPointer(const T** appMember)
{
    Entity::UnresolveMemberPointer<T>(appMember);
}

template <typename T>
void RelocateMemberPointer(const T** appMember, u8* apu8Base,
                           const Registry& arTo, const Registry& arFrom)
{
    Entity::RelocateMemberPointer<T>(appMember, apu8Base, arTo, arFrom);
}

}
}

namespace CgsSound { namespace Playback {
inline Registry::Registry(const RegistrySpec& lSpec)
{
    // *a1 = 0; a1[1] = *a2; a1[2] = a2[1]; a1[4] = a2[2].
    mu32EntityCount    = 0;
    mu32EntityCapacity = lSpec.mu32EntityCount;
    muDataSize         = lSpec.muDataSize;
    muStringTableSize  = lSpec.muStringTableSize;

    // Zero every hash-table slot. X360: the `do { *v3 = 0; ... } while (v4 <
    // capacity)` loop over a1[7..7+capacity).
    const Entity** lppSlot = GetFirstEntity();
    for (u32 luI = 0; luI < mu32EntityCapacity; ++luI)
    {
        lppSlot[luI] = 0;
    }

    // mpu8Data = address just past the slot array (X360: this + (capacity + 7)
    // words). FLAG (host-width): derived from the named slot array end rather than
    // the X360 `4 * (capacity + 7)` byte offset.
    mpu8Data = GetDataStart();

    // mpcStringTable = mpu8Data + muDataSize when a string table exists, else null.
    // X360: `if (muStringTableSize) v9 = a1 + muDataSize + v7; else v9 = 0`.
    mpcStringTable = GetStringTableStart();   // null when there is no string table (the accessor's own test)

    // assert rw::IsMemAligned(mpu8Data, KU32_DEFAULT_ALIGNMENT) (CgsRegistry.h:289).
    // X360: `(v8 & 3) != 0` -> the data pointer must be 4-byte aligned. FLAG: the
    // rw::IsMemAligned/KU32_DEFAULT_ALIGNMENT pair is not yet homed in src; the
    // low-2-bits test below is the faithful X360 predicate for the default
    // (4-byte) alignment it was instantiated with.
    CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(mpu8Data) & 3u) == 0u,
               "rw::IsMemAligned(mpu8Data, KU32_DEFAULT_ALIGNMENT)", CGS_ARTIST_CGSREGISTRY_H_FILE, 289);

    // assert capacity > 0 and a power of two (CgsRegistry.h:293).
    // X360: fail when `!v10 || ((v10 - 1) & v10) != 0`.
    CGS_ASSERT_STREAM_AT(mu32EntityCapacity != 0 &&
                   ((mu32EntityCapacity - 1) & mu32EntityCapacity) == 0,
               "Length of hash table must be more than 0 and a power of 2\n", CGS_ARTIST_CGSREGISTRY_H_FILE, 293);

    // a1[6] = capacity - 1.
    muNameHashMask = mu32EntityCapacity - 1;
}

inline bool Registry::AddEntity(const Entity& lEntity)
{
    if (mu32EntityCount < mu32EntityCapacity)
    {
        CGS_ASSERT_STREAM_AT(lEntity.mTypeName.GetValue() != 0, "Improperly initialized Entity.",
                             CGS_ARTIST_CGSREGISTRY_H_FILE, 305);

        uintptr_t luNameHash = lEntity.mName.GetValue();
        uintptr_t luMaskedHash = (luNameHash >> 1) & muNameHashMask;
        CGS_ASSERT_STREAM_AT(luMaskedHash < mu32EntityCapacity, "Masked hash has gone out of range\n",
                             CGS_ARTIST_CGSREGISTRY_H_FILE, 311);

        // The first empty slot from the masked hash on, wrapping round to the start.
        u32 luStart = static_cast<u32>(luMaskedHash);
        u32 luIndex;
        const Entity** lppEntity = GetFirstEntity();
        for (luIndex = luStart; luIndex < mu32EntityCapacity; ++luIndex)
        {
            if (lppEntity[luIndex] == 0)
            {
                lppEntity[luIndex] = &lEntity;
                ++mu32EntityCount;
                return true;
            }
        }
        for (luIndex = 0; luIndex < luStart; ++luIndex)
        {
            if (lppEntity[luIndex] == 0)
            {
                lppEntity[luIndex] = &lEntity;
                ++mu32EntityCount;
                return true;
            }
        }
    }
    return false;
}
}}

#endif // CGS_SOUND_PLAYBACK_CGSREGISTRY_H
