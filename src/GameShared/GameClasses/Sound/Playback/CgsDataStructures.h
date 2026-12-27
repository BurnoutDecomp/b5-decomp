#ifndef CGS_SOUND_PLAYBACK_CGSDATASTRUCTURES_H
#define CGS_SOUND_PLAYBACK_CGSDATASTRUCTURES_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"

// ARTIST's __FILE__ for this header (the unity include form): the EntityFixer<T> hooks assert at its lines.
#define CGS_ARTIST_CGSDATASTRUCTURES_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h"
// ARTIST's __FILE__ for CgsGenericRwacDataStructures.h (DWARF Rwac/CgsGenericRwacDataStructures.h declares
// GetPluginInfoAddress / GetParameterMapAddress / GetSlotMapAddress): GenericRwacFactory::SetupConfig
// 0x826D8C98 loads this string for the three accessors' asserts at :371 / :382 / :395.
#ifndef CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE
#define CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacDataStructures.h"
#endif

namespace rw { namespace audio { namespace core { class PlugInRegistry; } } }

// CgsSound::Playback::IEntityFixer -- the base of the sound-playback "entity
// fixer" type-handler hierarchy (canonical DWARF home CgsDataStructures.h:210).
//
// Every concrete fixer is an EntityFixer<T> subclass (AemsVoiceCsisClass,
// ContentClass, ContentSpec, VoiceSpec, VoiceSchema, FeatureSchema, SlotSchema,
// ParameterSchema, ContentType, ...). Each instance self-registers by pushing
// itself onto a single static intrusive singly-linked list (spHead, chained
// through mpNext) so the Registry can look one up by its type Name. The virtual
// interface (DoGetTypeName + Do{Unresolve,Resolve,Relocate,FixUp,FixDown}) is
// what makes a fixer polymorphic over the entity payload it serialises.
//
// FLAG: MINIMAL home for the boot-trace GetFixer TU only. Modelled member-for-
// member BY NAME: the vtable pointer (implicit), mpNext @ +4, and the static list
// head spHead. The full non-virtual surface (GetTypeName/Unresolve/Resolve/
// Relocate/FixUp/FixDown forwarders, the ctor that pushes onto spHead, the dtor
// that unlinks, and every EntityFixer<T> subclass + its SK_TYPE_NAME) is DEFERRED
// to its own CgsDataStructures.* TU(s); add only when a TU needs it. The virtuals
// are declared (pure) so slot 0 == DoGetTypeName matches the X360 vtable call in
// GetFixer; their bodies live with the concrete subclasses, not here.

namespace CgsSound
{
namespace Playback
{

// DWARF CgsDataStructures.h:85. The kind of voice a VoiceSpec describes (VoiceSpec::
// GetVoiceType, the factories' DoCreateVoice switch).
enum EVoiceType
{
    E_PLAYER_VOICE = 0,
    E_SUBMIX_VOICE = 1,
    E_MASTER_VOICE = 2,
    E_VOICE_TYPE_COUNT = 3
};

// DWARF CgsDataStructures.h:1773. How a piece of playback content gets loaded --
// the IContentLoadService::DoServiceContentLoadRequest method selector (the
// Module's override @0x826F9F88 services only the RESOURCE_MODULE method,
// returning false for anything else).
enum EContentLoadMethod
{
    E_CONTENT_LOAD_INVALID         = 0,
    E_CONTENT_LOAD_RESOURCE_MODULE = 1,
};

// CgsDataStructures.h:210
struct IEntityFixer
{
public:
    // CgsDataStructures.h:301. FLAG: ctor not in this TU's set (it pushes onto
    // spHead). Defaulted here for shape so the type is constructible in the embed
    // check; the real push-onto-spHead ctor is DEFERRED to the CgsDataStructures
    // TU. Declared protected-style intent but kept public for the placeholder.
    IEntityFixer();
    // No destructor: DWARF lists none for IEntityFixer, and ARTIST's GetFixer calls DoGetTypeName through vtable slot 0
    // (0x826809E4 `lwz r11, 0(r11)`), which a leading virtual destructor would move to slot 1.

    // CgsDataStructures.h:310. Walk the static spHead list and return the first
    // registered fixer whose type Name equals aName, or null. STATIC member (the
    // X360 reads the global spHead, never a `this`). Bodied store-for-store from
    // the X360 GetFixer @ 0x826809B0.
    static const IEntityFixer* GetFixer(Name aName);

    Name GetTypeName() const { return DoGetTypeName(); }
    void Unresolve(Entity& arEntity) const { DoUnresolve(arEntity); }
    void Resolve(Entity& arEntity, const Registry& arRegistry) const
    {
        DoResolve(arEntity, arRegistry);
    }
    void Relocate(Entity& arEntity, u8* apu8Base,
                  const Registry& arTo, const Registry& arFrom) const
    {
        DoRelocate(arEntity, apu8Base, arTo, arFrom);
    }
    void FixUp(Entity& arEntity) const { DoFixUp(arEntity); }
    void FixDown(Entity& arEntity) const { DoFixDown(arEntity); }

protected:
    // ----- virtual interface (DWARF order; slot 0 == DoGetTypeName) -----
    // Slot 0 is the one GetFixer calls: it returns this fixer's type Name (by
    // value, via the X360 hidden return-pointer in r3). FLAG: pure here -- bodies
    // live with the concrete EntityFixer<T> subclasses (DEFERRED).
    virtual Name DoGetTypeName() const = 0;                 // CgsDataStructures.h:264
    virtual void DoUnresolve(Entity& arEntity) const = 0;   // :268
    virtual void DoResolve(Entity& arEntity,
                           const Registry& arRegistry) const = 0;        // :273
    virtual void DoRelocate(Entity& arEntity, u8* apu8Base,
                            const Registry& arFrom,
                            const Registry& arTo) const = 0;             // :284
    virtual void DoFixUp(Entity& arEntity) const = 0;       // :288
    virtual void DoFixDown(Entity& arEntity) const = 0;     // :292

private:
    // CgsDataStructures.h:295. Next fixer in the static registration list (+4 on
    // X360, read as `*(v2 + 4)` in GetFixer). Const-pointer to match the DWARF.
    const IEntityFixer* mpNext;

    // CgsDataStructures.h:296 / CgsDataStructures.cpp:38. The single static head of
    // the intrusive registration list (the X360 global dword_82FFB9DC). Defined in
    // CgsDataStructures.cpp. FLAG: the ctor/dtor that maintain it are DEFERRED.
    static const IEntityFixer* spHead;
};

// ============================================================================
// ADDITIVE HOME-GROW (Sound group): CgsSound::Playback::FeatureSchema +
// CgsSound::Playback::VoiceSchema -- the runtime "voice schema" entity and its
// per-feature sub-schema, both Entity subclasses (DWARF CgsDataStructures.h:887
// and :1233). Added for the VoiceSchema TU (ctor @ 0x82691E98 + SetFeatureSchema
// @ 0x82692058). These compose with the committed Entity (CgsRegistry.h) and Name
// (CgsCommon.h) sibling homes -- NOT forked. The existing IEntityFixer surface
// above is untouched.
//
// LAYOUT (X360, all words 4 bytes; matches the ctor/SetFeatureSchema asm):
//   Entity base:  mName @ +0, mTypeName @ +4   (CgsRegistry.h Entity)
//   VoiceSchema adds:
//     +0x8  mu32FeatureSchemaCount   (ctor: a1[2] = count arg)
//     +0xC  mu32SlotCount            (ctor 0; SetFeatureSchema += feature SlotSchemaCount)
//     +0x10 mu32ParameterCount       (ctor 0; SetFeatureSchema += feature ParameterSchemaCount)
//     +0x14 mu32OutputParamCount     (ctor 0; SetFeatureSchema += feature OutputParamCount)
//     +0x18 mapFeatureSchema[]       (flexible array of const FeatureSchema*, a1+6 dwords)
//   FeatureSchema adds (only the 3 counts this TU reads are modelled BY NAME):
//     +0x8  mu32ParameterSchemaCount (SetFeatureSchema reads *(schema+8))
//     +0xC  mu32SlotSchemaCount      (SetFeatureSchema reads *(schema+12))
//     +0x10 mu32OutputParamCount     (SetFeatureSchema reads *(schema+16))
// HOST-WIDTH FLAG: the flexible FeatureSchema* array widens on a 64-bit host;
// members are pinned BY NAME and SEQUENCE only -- absolute offsets not asserted.
// ============================================================================

// CgsDataStructures.h:887. FLAG: MINIMAL home-grow -- only the three allocation-
// accounting counts that the VoiceSchema TU reads are modelled BY NAME; the full
// FeatureSchema surface (GetAllocationSize/ctor/Get/SetParameterSchema/
// Get/SetSlotSchema/... and its own flexible ParameterSchema*/SlotSchema* arrays)
// is DEFERRED to the FeatureSchema TU. The leading three counts match the DWARF
// member order (CgsDataStructures.h:1075-1077) and the +8/+0xC/+0x10 asm reads.
// Forward declarations for the FeatureSchema flexible-array element types. Full
// homes below (ParameterSchema/SlotSchema are Entity subclasses).
struct ParameterSchema;
struct SlotSchema;

struct FeatureSchema : public Entity
{
    // CgsDataStructures.h (DWARF). This fixer/entity's interned type-name -- the
    // fixer hooks compare a fixed entity's mTypeName against it. DECLARED for the
    // fixer TUs; the interned-Name DEFINITION lives with the registration TU
    // (DEFERRED). FLAG.
    static const Name SK_TYPE_NAME;

    u32 mu32ParameterSchemaCount;   // CgsDataStructures.h:1075  (+0x8)
    u32 mu32SlotSchemaCount;        // CgsDataStructures.h:1076  (+0xC)
    u32 mu32OutputParamCount;       // CgsDataStructures.h:1077  (+0x10)

    u32 GetParameterSchemaCount() const { return mu32ParameterSchemaCount; }
    u32 GetSlotSchemaCount() const      { return mu32SlotSchemaCount; }
    u32 GetOutputParamCount() const     { return mu32OutputParamCount; }

    // CgsDataStructures.h. The ParameterSchema* then SlotSchema* pointers share one
    // trailing flexible array starting at dword +5 (+0x14): parameters occupy
    // [5 .. 5+ParameterSchemaCount), slots follow. FLAG (host-width: the element
    // widens to 8 bytes on a 64-bit host, so +0x14 is X360-only -- pinned BY NAME).
    const void* mapSchema[1];       // CgsDataStructures.h (+0x14)

    // @ 0x82691AB8 / 0x82691BE0. Resolved sub-schema accessors (assert in-range +
    // resolved -- low tag bit clear). Bodied in CgsFeatureSchema.cpp.
    const ParameterSchema* GetParameterSchema(u32 au32Index) const;
    const SlotSchema*      GetSlotSchema(u32 au32Index) const;

    // CgsDataStructures.h:1051 / :1064. Address of one entry, with the range assert; the fixers and the two
    // accessors above share them. Parameters start at mapSchema[0], slots after the last parameter.
    const ParameterSchema** GetParameterSchemaAddress(u32 lu32I) const;
    // @ 0x82680A30.
    const SlotSchema** GetSlotSchemaAddress(u32 lu32I) const;
};

// CgsDataStructures.h:1233. A playback voice schema: an Entity carrying a count
// of FeatureSchema sub-schemas plus the running totals of the slots/parameters/
// output-params those features contribute. The FeatureSchema pointers live in a
// trailing flexible array right after the header (the X360 `a1 + 6` dword base).
struct VoiceSchema : public Entity
{
    // CgsDataStructures.h:1236. The interned type-name the ctor seeds mTypeName
    // from (the X360 static word dword_83008280). DECLARED here for the ctor to
    // reference BY NAME; its DEFINITION (the interned-Name initializer) lives with
    // the EntityFixer<VoiceSchema> registration TU and is DEFERRED -- resolved at
    // TU consolidation, NOT defined in this TU. FLAG.
    static const Name SK_TYPE_NAME;

    // CgsDataStructures.h:1257. Construct for aFeatureSchemaCount features: store
    // the count, zero the running totals, and null every feature slot. Bodied
    // store-for-store from the X360 ctor @ 0x82691E98.
    explicit VoiceSchema(u32 au32FeatureSchemaCount);

    // DWARF CgsDataStructures.h:1240 / :1247, header-inline: the carve for a schema of
    // lu32FeatureSchemaCount features ((count + 6) * 4 on the X360, AemsPlayerVoice ctor
    // 0x826DA364..0x826DA36C).
    static size_t GetAllocationSize(u32 lu32FeatureSchemaCount)
    {
        return sizeof(VoiceSchema) + sizeof(const FeatureSchema*) * (lu32FeatureSchemaCount - 1);
    }
    size_t GetAllocatedSize() const { return GetAllocationSize(mu32FeatureSchemaCount); }

    // CgsDataStructures.h:1271.
    u32 GetFeatureSchemaCount() const { return mu32FeatureSchemaCount; }

    // DWARF :322 (real out-of-line symbol -- AemsPlayerVoice::GetClientAllocationSize
    // @0x826A2B58 `bl VoiceSchema::GetFeatureSchema`). The resolved feature at
    // au32Index. FLAG (DEFER): declared-only -- bodied with the schema slices.
    const FeatureSchema& GetFeatureSchema(u32 au32Index) const;

    // CgsDataStructures.h:1342 / :1348 / :1354.
    u32 GetSlotCount() const        { return mu32SlotCount; }
    u32 GetParameterCount() const   { return mu32ParameterCount; }
    u32 GetOutputParamCount() const { return mu32OutputParamCount; }

    // CgsDataStructures.h:1289. Install the FeatureSchema at index au32Index:
    // back out the previously-installed (resolved) feature's contributions to the
    // running totals, store the new pointer, then add the new feature's totals.
    // Bodied store-for-store from the X360 SetFeatureSchema @ 0x82692058.
    void SetFeatureSchema(u32 au32Index, const FeatureSchema& arSchema);

    // CgsDataStructures.h:1362. Address of feature-schema slot au32Index in the
    // trailing flexible array (the X360 `&v3[a2 + 6]`). Named accessor replacing
    // the raw dword index. PUBLIC: the EntityFixer<VoiceSchema> resolve/relocate
    // hooks fix these slot pointers in place.
    const FeatureSchema** GetFeatureSchemaAddress(u32 au32Index)
    {
        const FeatureSchema** lppSchema = &mapFeatureSchema[au32Index];
        return lppSchema;
    }

    // The three running totals the resolve/unresolve fixers recompute in place
    // (serialization-managed accumulators, mutated by EntityFixer<VoiceSchema>).
    u32 mu32FeatureSchemaCount;     // CgsDataStructures.h:1373  (+0x8)
    u32 mu32SlotCount;              // CgsDataStructures.h:1374  (+0xC)
    u32 mu32ParameterCount;         // CgsDataStructures.h:1375  (+0x10)
    u32 mu32OutputParamCount;       // CgsDataStructures.h:1376  (+0x14)

private:
    // CgsDataStructures.h. The trailing flexible array of resolved/unresolved
    // FeatureSchema pointers. On X360 it begins at +0x18 (the `a1 + 6` dword base
    // in the ctor and `&v3[a2 + 6]` in SetFeatureSchema). Modelled as a 1-length
    // trailing array so the slots can be indexed BY NAME; the real length is
    // mu32FeatureSchemaCount. FLAG (host-width: the array element widens to 8 bytes
    // on a 64-bit host, so the +0x18 base is X360-only -- pinned BY NAME).
    const FeatureSchema* mapFeatureSchema[1];
};

// ============================================================================
// ADDITIVE HOME-GROW (Sound group, Wave 6): the remaining CgsSound::Playback
// serialised-entity types the ContentType/ContentSpec/SlotSchema/ParameterSchema/
// VoiceSpec fixer + accessor TUs read, plus the EntityFixer<T> concrete-fixer
// template. All are Entity subclasses (mName @+0, mTypeName @+4, committed
// CgsRegistry.h) -- NOT forked. Members are pinned BY NAME + SEQUENCE (host-width
// FLAG: pointer members widen on the 64-bit host; no absolute-offset static_assert).
// Each SK_TYPE_NAME is DECLARED here for the fixer type-name compares; its interned
// DEFINITION lives with the registration TU (DEFERRED).
// ============================================================================

// CgsDataStructures.h. Parameter direction, compared by EntityFixer<FeatureSchema>::
// DoResolve when it recomputes the output-parameter total.
enum EParameterDirection
{
    E_PARAMETER_INPUT  = 0,
    E_PARAMETER_OUTPUT = 1
};

// CgsDataStructures.h:382 (DWARF). The content-class entity a ContentType / Slot /
// SlotSchema resolves to. Modelled minimally -- only used as the T of the member-
// pointer relocators (its layout is not read by any Wave-6 TU).
struct ContentClass : public Entity
{
    static const Name SK_TYPE_NAME;   // FLAG: definition DEFERRED.
};

template <typename T> struct EntityFixer;

// CgsGenericRwacDataStructures.h. The generic-RWAC "feature implementation"
// entity: a feature-schema name plus three trailing tables (plug-in infos, parameter
// maps, slot maps) laid out after the fixed head. SK_TYPE_NAME and the fixer instance
// are defined in CgsGenericRwacFactory.cpp; the fixer's Unresolve clears the resolved
// plug-in handles through the private table accessor, hence the friend.
struct GenericRwacFeatureImplementation : public Entity
{
    friend struct EntityFixer<GenericRwacFeatureImplementation>;

    struct PluginInfo
    {
        u32   mGuid;
        void* mHandle;
        u32   mu32OutputChannels;
        void EndianSwap() {}   // DWARF :63; the build is big-endian like the data
    };
    struct ParameterMap
    {
        Name mName;
        u16  mu16PluginOffset;
        u16  mu16Attribute;
        void EndianSwap() {}   // DWARF :77; the build is big-endian like the data
    };
    struct SlotMap
    {
        Name mName;
        Name mRuntimeClass;
        u16  mu16PluginOffset;
        void EndianSwap() {}   // DWARF :92; the build is big-endian like the data
    };

    static const Name SK_TYPE_NAME;

    Name GetFeatureSchemaName() const { return mFeatureSchemaName; }
    // DWARF CgsGenericRwacDataStructures.h:183..347. GenericRwacFactory::SetupConfig (0x826D8C98) shows both the
    // accessor's own index assert and the address helper's (:371 / :382 / :395) at every read.
    u32 GetPluginInfoCount() const { return mu32PluginInfoCount; }
    u32 GetParameterMapCount() const { return mu32ParameterMapCount; }
    u32 GetSlotMapCount() const { return mu32SlotMapCount; }

    void* GetPluginInfoHandle(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32PluginInfoCount, "lu32I < mu32PluginInfoCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 185);
        const PluginInfo* lpInfo = GetPluginInfoAddress(au32Index);
        return lpInfo->mHandle;
    }
    u32 GetPluginInfoOutputChannels(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32PluginInfoCount, "lu32I < mu32PluginInfoCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 220);
        const PluginInfo* lpInfo = GetPluginInfoAddress(au32Index);
        return lpInfo->mu32OutputChannels;
    }
    Name GetParameterMapName(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32ParameterMapCount, "lu32I < mu32ParameterMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 241);
        const ParameterMap* lpMap = GetParameterMapAddress(au32Index);
        return lpMap->mName;
    }
    u32 GetParameterMapOffset(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32ParameterMapCount, "lu32I < mu32ParameterMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 262);
        const ParameterMap* lpMap = GetParameterMapAddress(au32Index);
        return lpMap->mu16PluginOffset;
    }
    u32 GetParameterMapAttribute(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32ParameterMapCount, "lu32I < mu32ParameterMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 284);
        const ParameterMap* lpMap = GetParameterMapAddress(au32Index);
        return lpMap->mu16Attribute;
    }
    Name GetSlotMapName(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32SlotMapCount, "lu32I < mu32SlotMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 306);
        const SlotMap* lpMap = GetSlotMapAddress(au32Index);
        return lpMap->mName;
    }
    Name GetSlotMapRuntimeClass(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32SlotMapCount, "lu32I < mu32SlotMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 327);
        const SlotMap* lpMap = GetSlotMapAddress(au32Index);
        return lpMap->mRuntimeClass;
    }
    u32 GetSlotMapOffset(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32SlotMapCount, "lu32I < mu32SlotMapCount",
                      CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 349);
        const SlotMap* lpMap = GetSlotMapAddress(au32Index);
        return lpMap->mu16PluginOffset;
    }

    void ResolvePluginInfoHandle(u32 au32Index,
                                 rw::audio::core::PlugInRegistry* apRegistry) const;

private:
    PluginInfo* GetPluginInfoAddress(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32PluginInfoCount,
                      "lu32I < mu32PluginInfoCount", CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 371);
        PluginInfo* lpPluginInfo = const_cast<PluginInfo*>(reinterpret_cast<const PluginInfo*>(this + 1))
             + au32Index;
        return lpPluginInfo;
    }

    ParameterMap* GetParameterMapAddress(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32ParameterMapCount,
                      "lu32I < mu32ParameterMapCount", CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 382);
        ParameterMap* lpParameterMap = const_cast<ParameterMap*>(reinterpret_cast<const ParameterMap*>(
            reinterpret_cast<const PluginInfo*>(this + 1) + mu32PluginInfoCount)) + au32Index;
        return lpParameterMap;
    }

    SlotMap* GetSlotMapAddress(u32 au32Index) const
    {
        CGS_ASSERT_AT(au32Index < mu32SlotMapCount,
                      "lu32I < mu32SlotMapCount", CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 395);
        SlotMap* lpSlotMap = const_cast<SlotMap*>(reinterpret_cast<const SlotMap*>(
            reinterpret_cast<const ParameterMap*>(
                reinterpret_cast<const PluginInfo*>(this + 1) + mu32PluginInfoCount) + mu32ParameterMapCount)) + au32Index;
        return lpSlotMap;
    }

    Name mFeatureSchemaName;
    u32  mu32PluginInfoCount;
    u32  mu32ParameterMapCount;
    u32  mu32SlotMapCount;
};

// CgsDataStructures.h:440 (DWARF). ContentType : public Entity. Carries the resolved
// ContentClass* it points at, at +8.
struct ContentType : public Entity
{
    static const Name SK_TYPE_NAME;   // FLAG: definition DEFERRED.

    // @ 0x82691778. Return the resolved ContentClass; asserts present + resolved
    // (low tag bit clear). Bodied in CgsDataStructures.cpp.
    const ContentClass& GetContentClass() const;

    // CgsDataStructures.h:531 (+0x8). The resolved content class. On disk an
    // index with bit0 set as the "unresolved / pointer-context" sentinel; once
    // resolved a real ContentClass*. DWARF name+type.
    const ContentClass* mpContentClass;   // (+0x8)
};

// CgsDataStructures.h (DWARF). A parameter sub-schema entity: an Entity carrying its
// direction. Only GetDirection() is read (by EntityFixer<FeatureSchema>::DoResolve).
struct ParameterSchema : public Entity
{
    static const Name SK_TYPE_NAME;   // FLAG: definition DEFERRED.

    EParameterDirection GetDirection() const
    {
        return static_cast<EParameterDirection>(mu32Direction);
    }

    // DecFIGS CgsDataStructures.h:698-700, also visible in every serialized
    // PlaybackRegistry/SoundEntity record.  The earlier minimal home put the
    // direction at +8 and therefore read the minimum float as an enum.
    float mf32Minimum;
    float mf32Maximum;
    u32   mu32Direction;
};

// CgsDataStructures.h (DWARF). A slot sub-schema entity carrying a resolved
// ContentClass* at +8 (same layout role as ContentType::mpContentClass).
struct SlotSchema : public Entity
{
    static const Name SK_TYPE_NAME;   // FLAG: definition DEFERRED.

    const ContentClass** GetContentClassAddress()
    {
        return &mpContentClass;
    }

    // @ 0x82691918, CgsDataStructures.h:778.
    const ContentClass& GetContentClass() const;

    const ContentClass* mpContentClass;   // (+0x8)
};

// CgsDataStructures.h:1631+ (DWARF). VoiceSpec : public Entity. The serialised voice
// specification: a resolved VoiceSchema* (at +8) plus a send-unit count byte. The
// count accessors forward the schema's accumulated totals; the fixers walk the send
// table by mu8SendCount.
struct VoiceSpec : public Entity
{
    static const Name SK_TYPE_NAME;

    // @ 0x82692398 / 0x82692498 / 0x82692598. Resolved-schema count forwarders
    // (assert mpVoiceSchema present + resolved). Bodied in CgsVoiceSpec.cpp.
    u32 GetSlotCount() const;
    u32 GetParameterCount() const;
    u32 GetOutputParameterCount() const;

    // The trailing send/tail-unit count byte the operator-new size math and the
    // fixer send loops read (lbz 0xC(spec)). Two names for the same byte (send count
    // for the RWAC voice, tail-unit count for the AEMS voice) -- both forward it.
    // (Confirmed 2026-08-25 wave 6: AemsPlayerVoice::operator new @0x826C2270 reads
    // this same +0xC byte -- the AEMS-side rival's separate mu8TailUnitCount member
    // was an invention.)
    u32 GetSendCount() const     { return mu8SendCount; }
    u32 GetTailUnitCount() const { return mu8SendCount; }

    // DWARF CgsDataStructures.h:1533, header-inline (ARTIST reads the +0xF byte at every
    // site, e.g. GenericRwacFactory::DoCreateVoice 0x826FA49C).
    EVoiceType GetVoiceType() const { return static_cast<EVoiceType>(mu8VoiceType); }
    u32 GetChannelCount() const { return mu8ChannelCount; }
    u32 GetProcessingStage() const { return mu8ProcessingStage; }

    // DWARF :380 (real out-of-line symbol -- `bl VoiceSpec::GetVoiceSchema` in
    // AemsPlayerVoice::GetClientAllocationSize @0x826A2B58 / operator new).
    // FLAG (DEFER): declared-only -- bodied with the spec slices (asserts the
    // schema present + resolved, like the count forwarders above).
    const VoiceSchema& GetVoiceSchema() const;

    // DWARF CgsDataStructures.h:1510 / :1517 / :1540 / :1555, header-inline (the AemsPlayerVoice
    // ctor copies a spec with them: (sends + 4) * 4 bytes at 0x826DA338..0x826DA350, then
    // stores the schema (+8) and the voice type (+0xF), 0x826DA400 / 0x826DA404).
    static size_t GetAllocationSize(u32 lu32SendCount)
    {
        return sizeof(VoiceSpec) + sizeof(Name) * (lu32SendCount - 1);
    }
    size_t GetAllocatedSize() const { return GetAllocationSize(mu8SendCount); }
    void SetVoiceType(EVoiceType leVoiceType) { mu8VoiceType = static_cast<u8>(leVoiceType); }
    void SetVoiceSchema(const VoiceSchema& lVoiceSchema) { mpVoiceSchema = &lVoiceSchema; }

    // DWARF CgsDataStructures.h:1664 / :1615, header-inline (the Voice constructor, 0x826C0A98..0x826C0ABC).
    const Name* GetSendNameAddress(u32 lu32I) const
    {
        CGS_ASSERT_AT(lu32I < mu8SendCount, "lu32I < mu8SendCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1666);
        const Name* lpName = &mapSendName[lu32I];
        return lpName;
    }
    Name GetSendName(u32 lu32I) const { return *GetSendNameAddress(lu32I); }

    // CgsDataStructures.h (+0x8). The resolved voice schema. Low tag bit set while
    // still a serialized index; a live VoiceSchema* once resolved.
    const VoiceSchema* mpVoiceSchema;   // (+0x8)
    u8                 mu8SendCount;    // (+0xC)
    u8                 mu8ProcessingStage;
    u8                 mu8ChannelCount;
    u8                 mu8VoiceType;
    Name               mapSendName[1];
};

// ============================================================================
// CgsDataStructures.h (DWARF). EntityFixer<T> -- the concrete per-entity fixer,
// an IEntityFixer subclass parameterised on the entity type T it serialises. Every
// Do* override compares the fixed entity's mTypeName against T::SK_TYPE_NAME, then
// walks/relocates T's member pointers. The bodies are bodied per-T in their own
// fixer TUs (CgsVoiceSchemaFixer.cpp, CgsFeatureSchemaFixer.cpp, CgsSlotSchema.cpp,
// CgsParameterSchemaFixer.cpp, CgsVoiceSpec.cpp, CgsContentSpecFixer.cpp, and the
// ContentType overrides in CgsDataStructures.cpp). Declared here so those out-of-
// line definitions have a class to attach to; the ctor/dtor that self-register on
// IEntityFixer::spHead are DEFERRED.
// ============================================================================
template <typename T>
struct EntityFixer : public IEntityFixer
{
    // IEntityFixer virtual interface, specialised per T. Bodied in the per-T TUs.
    virtual Name DoGetTypeName() const;
    virtual void DoUnresolve(Entity& arEntity) const;
    virtual void DoResolve(Entity& arEntity, const Registry& arRegistry) const;
    virtual void DoRelocate(Entity& arEntity, u8* apu8Base,
                            const Registry& arFrom, const Registry& arTo) const;
    virtual void DoFixUp(Entity& arEntity) const;
    virtual void DoFixDown(Entity& arEntity) const;
};

struct ContentSpec;

template <typename T>
Name EntityFixer<T>::DoGetTypeName() const
{
    return T::SK_TYPE_NAME;
}

template <typename T>
void EntityFixer<T>::DoUnresolve(Entity& arEntity) const
{
    CGS_ASSERT(arEntity.mTypeName == T::SK_TYPE_NAME,
               "T::SK_TYPE_NAME == lEntity.GetTypeName()");
}

template <typename T>
void EntityFixer<T>::DoResolve(Entity& arEntity, const Registry&) const
{
    CGS_ASSERT(arEntity.mTypeName == T::SK_TYPE_NAME,
               "T::SK_TYPE_NAME == lEntity.GetTypeName()");
}

template <typename T>
void EntityFixer<T>::DoRelocate(Entity& arEntity, u8*,
                                const Registry&, const Registry&) const
{
    CGS_ASSERT(arEntity.mTypeName == T::SK_TYPE_NAME,
               "T::SK_TYPE_NAME == lEntity.GetTypeName()");
}

template <typename T>
void EntityFixer<T>::DoFixUp(Entity& arEntity) const
{
    CGS_ASSERT(arEntity.mTypeName == T::SK_TYPE_NAME,
               "T::SK_TYPE_NAME == lEntity.GetTypeName()");
}

template <typename T>
void EntityFixer<T>::DoFixDown(Entity& arEntity) const
{
    CGS_ASSERT(arEntity.mTypeName == T::SK_TYPE_NAME,
               "T::SK_TYPE_NAME == lEntity.GetTypeName()");
}

// Explicit-specialization declarations prevent a TU that constructs a fixer
// from instantiating the generic no-field hook in place of the recovered body.
template <> void EntityFixer<ContentType>::DoUnresolve(Entity&) const;
template <> void EntityFixer<ContentType>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<ContentType>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<ContentType>::DoFixUp(Entity&) const;
template <> void EntityFixer<ContentType>::DoFixDown(Entity&) const;

template <> void EntityFixer<ParameterSchema>::DoFixUp(Entity&) const;
template <> void EntityFixer<ParameterSchema>::DoFixDown(Entity&) const;

template <> void EntityFixer<SlotSchema>::DoUnresolve(Entity&) const;
template <> void EntityFixer<SlotSchema>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<SlotSchema>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<SlotSchema>::DoFixUp(Entity&) const;
template <> void EntityFixer<SlotSchema>::DoFixDown(Entity&) const;

template <> void EntityFixer<FeatureSchema>::DoUnresolve(Entity&) const;
template <> void EntityFixer<FeatureSchema>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<FeatureSchema>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<FeatureSchema>::DoFixUp(Entity&) const;
template <> void EntityFixer<FeatureSchema>::DoFixDown(Entity&) const;

template <> void EntityFixer<GenericRwacFeatureImplementation>::DoUnresolve(Entity&) const;
template <> void EntityFixer<GenericRwacFeatureImplementation>::DoFixUp(Entity&) const;
template <> void EntityFixer<GenericRwacFeatureImplementation>::DoFixDown(Entity&) const;

template <> void EntityFixer<VoiceSchema>::DoUnresolve(Entity&) const;
template <> void EntityFixer<VoiceSchema>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<VoiceSchema>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<VoiceSchema>::DoFixUp(Entity&) const;
template <> void EntityFixer<VoiceSchema>::DoFixDown(Entity&) const;

template <> void EntityFixer<VoiceSpec>::DoUnresolve(Entity&) const;
template <> void EntityFixer<VoiceSpec>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<VoiceSpec>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<VoiceSpec>::DoFixUp(Entity&) const;
template <> void EntityFixer<VoiceSpec>::DoFixDown(Entity&) const;

template <> Name EntityFixer<ContentSpec>::DoGetTypeName() const;
template <> void EntityFixer<ContentSpec>::DoUnresolve(Entity&) const;
template <> void EntityFixer<ContentSpec>::DoResolve(Entity&, const Registry&) const;
template <> void EntityFixer<ContentSpec>::DoRelocate(Entity&, u8*, const Registry&, const Registry&) const;
template <> void EntityFixer<ContentSpec>::DoFixUp(Entity&) const;
template <> void EntityFixer<ContentSpec>::DoFixDown(Entity&) const;

}
}

namespace CgsSound { namespace Playback {
inline const ContentClass& ContentType::GetContentClass() const
{
    CGS_ASSERT_AT(mpContentClass, "mpContentClass", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 499);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpContentClass) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpContentClass)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 500);
    return *mpContentClass;
}

// @ 0x82691918, CgsDataStructures.h:778.
inline const ContentClass& SlotSchema::GetContentClass() const
{
    CGS_ASSERT_AT(mpContentClass, "mpContentClass", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 780);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpContentClass) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(mpContentClass) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 781);
    return *mpContentClass;
}
}}

namespace CgsSound { namespace Playback {
// @ 0x82691AB8.
inline const ParameterSchema* FeatureSchema::GetParameterSchema(u32 lu32I) const
{
    const ParameterSchema* lpSchema = *GetParameterSchemaAddress(lu32I);
    CGS_ASSERT_AT(lpSchema, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 946);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(lpSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(lpSchema) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 947);
    return lpSchema;
}

// @ 0x82691BE0.
inline const SlotSchema* FeatureSchema::GetSlotSchema(u32 lu32I) const
{
    const SlotSchema* lpSchema = *GetSlotSchemaAddress(lu32I);
    CGS_ASSERT_AT(lpSchema, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1007);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(lpSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(lpSchema) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1008);
    return lpSchema;
}

// CgsDataStructures.h:1051.
inline const ParameterSchema** FeatureSchema::GetParameterSchemaAddress(u32 lu32I) const
{
    CGS_ASSERT_AT(lu32I < mu32ParameterSchemaCount,
               "lu32I < mu32ParameterSchemaCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);

    const ParameterSchema** lppSchema = reinterpret_cast<const ParameterSchema**>(
               const_cast<const void**>(&mapSchema[lu32I]));
    return lppSchema;
}

// @ 0x82680A30, CgsDataStructures.h:1064. Slots follow the parameters in the one array.
inline const SlotSchema** FeatureSchema::GetSlotSchemaAddress(u32 lu32I) const
{
    CGS_ASSERT_AT(lu32I < mu32SlotSchemaCount,
               "lu32I < mu32SlotSchemaCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);

    const SlotSchema** lppSchema = reinterpret_cast<const SlotSchema**>(
               const_cast<const void**>(&mapSchema[mu32ParameterSchemaCount + lu32I]));
    return lppSchema;
}
}}

namespace CgsSound { namespace Playback {
inline VoiceSchema::VoiceSchema(u32 au32FeatureSchemaCount)
    : Entity(VoiceSchema::SK_TYPE_NAME)
{
    mu32FeatureSchemaCount = au32FeatureSchemaCount;    // 8(this)
    mu32SlotCount        = 0;                           // 0xC(this)
    mu32ParameterCount   = 0;                           // 0x10(this)
    mu32OutputParamCount = 0;                           // 0x14(this)

    // A plain `for` over the stored count (the entry test folds to `cmplwi r4,0 ; beq`); the loop bound is
    // the member, reloaded on every pass (0x82691EE8 / 0x82691F14), as is the slot's bounds assert
    // (the private accessor GetFeatureSchemaAddress, DWARF CgsDataStructures.h:1362, assert :1364).
    for (u32 lu32I = 0; lu32I < mu32FeatureSchemaCount; ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < mu32FeatureSchemaCount,
                   "lu32I < mu32FeatureSchemaCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
        mapFeatureSchema[lu32I] = 0;                    // stw r28, 0(r29) ; slot = null
    }
}

inline void VoiceSchema::SetFeatureSchema(u32 au32Index, const FeatureSchema& arSchema)
{
    CGS_ASSERT_AT(au32Index < mu32FeatureSchemaCount, "lu32I < mu32FeatureSchemaCount",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);

    const FeatureSchema** lppSlot = GetFeatureSchemaAddress(au32Index);  // &v3[a2+6]
    CGS_ASSERT_AT(lppSlot, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1292);

    const FeatureSchema* lpOld = *lppSlot;
    if (lpOld != 0 && (reinterpret_cast<uintptr_t>(lpOld) & 1) == 0)
    {
        mu32SlotCount        -= (*lppSlot)->GetSlotSchemaCount();             // -= *(old+12)
        mu32ParameterCount   -= (*lppSlot)->GetParameterSchemaCount();       // -= *(old+8)
        mu32OutputParamCount -= (*lppSlot)->GetOutputParamCount();           // -= *(old+16)
    }

    *lppSlot = &arSchema;                                                // stw r29, 0(r30)
    mu32SlotCount        += (*lppSlot)->GetSlotSchemaCount();            // += *(new+12)
    mu32ParameterCount   += (*lppSlot)->GetParameterSchemaCount();       // += *(new+8)
    mu32OutputParamCount += (*lppSlot)->GetOutputParamCount();          // += *(new+16)
}
}}

namespace CgsSound { namespace Playback {
inline const FeatureSchema& VoiceSchema::GetFeatureSchema(u32 lu32I) const
{
    CGS_ASSERT_AT(lu32I < mu32FeatureSchemaCount, "lu32I < mu32FeatureSchemaCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
    const FeatureSchema* lpSchema = mapFeatureSchema[lu32I];
    CGS_ASSERT_AT(lpSchema, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1281);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(lpSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(lpSchema) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1282);
    return *lpSchema;
}
}}

namespace CgsSound { namespace Playback {
inline const VoiceSchema& VoiceSpec::GetVoiceSchema() const
{
    CGS_ASSERT_AT(mpVoiceSchema, "mpVoiceSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1548);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpVoiceSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpVoiceSchema)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1549);
    return *mpVoiceSchema;
}

inline u32 VoiceSpec::GetSlotCount() const
{
    CGS_ASSERT_AT(mpVoiceSchema, "mpVoiceSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1631);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpVoiceSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpVoiceSchema)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1632);
    return mpVoiceSchema->GetSlotCount();
}

inline u32 VoiceSpec::GetParameterCount() const
{
    CGS_ASSERT_AT(mpVoiceSchema, "mpVoiceSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1639);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpVoiceSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpVoiceSchema)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1640);
    return mpVoiceSchema->GetParameterCount();
}

inline u32 VoiceSpec::GetOutputParameterCount() const
{
    CGS_ASSERT_AT(mpVoiceSchema, "mpVoiceSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1647);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpVoiceSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpVoiceSchema)) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1648);
    return mpVoiceSchema->GetOutputParamCount();
}
}}

#endif // CGS_SOUND_PLAYBACK_CGSDATASTRUCTURES_H
