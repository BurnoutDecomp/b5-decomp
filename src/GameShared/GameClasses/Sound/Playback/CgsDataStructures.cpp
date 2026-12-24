// ============================================================================
// CgsDataStructures.cpp -- CgsSound::Playback::IEntityFixer runtime bodies.
//
// Bodied store-for-store from the X360 asm. The single function recon'd in this
// TU is IEntityFixer::GetFixer @ 0x826809B0.
//
// dep_flags: none un-homed -- Name comes from CgsCommon.h, Entity/Registry from
// CgsRegistry.h (both committed sibling homes). The concrete EntityFixer<T>
// subclasses and the ctor/dtor that maintain spHead are DEFERRED to their own
// TU(s); spHead itself is defined here (its DWARF home is CgsDataStructures.cpp:38).
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"
#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h"

namespace CgsSound
{
namespace Playback
{

// CgsDataStructures.cpp:38. The static head of the fixer registration list (the
// X360 global dword_82FFB9DC). Concrete fixers link themselves on via their ctor
// (DEFERRED). Starts empty.
const IEntityFixer* IEntityFixer::spHead = 0;

IEntityFixer::IEntityFixer()
    : mpNext(spHead)
{
    spHead = this;
}

// DWARF cpp:41..:48. Each class's type name is followed by its fixer, whose base constructor links it into spHead
// (ARTIST slots 0x82CD218C..0x82CD21C8 alternate the two).
const Name ContentClass::SK_TYPE_NAME("~ContentClass~");
namespace { const EntityFixer<ContentClass> sContentClassFixer; }
const Name ContentType::SK_TYPE_NAME("~ContentType~");
namespace { const EntityFixer<ContentType> sContentTypeFixer; }
const Name ParameterSchema::SK_TYPE_NAME("~ParameterSchema~");
namespace { const EntityFixer<ParameterSchema> sParameterSchemaFixer; }
const Name SlotSchema::SK_TYPE_NAME("~SlotSchema~");
namespace { const EntityFixer<SlotSchema> sSlotSchemaFixer; }
const Name FeatureSchema::SK_TYPE_NAME("~FeatureSchema~");
namespace { const EntityFixer<FeatureSchema> sFeatureSchemaFixer; }
const Name VoiceSchema::SK_TYPE_NAME("~VoiceSchema~");
namespace { const EntityFixer<VoiceSchema> sVoiceSchemaFixer; }
const Name VoiceSpec::SK_TYPE_NAME("~VoiceSpec~");
namespace { const EntityFixer<VoiceSpec> sVoiceSpecFixer; }
const Name ContentSpec::SK_TYPE_NAME("~ContentSpec~");
namespace { const EntityFixer<ContentSpec> sContentSpecFixer; }

// IEntityFixer::GetFixer @ 0x826809B0
//
// X360 control flow reproduced exactly:
//   v2 = spHead (dword_82FFB9DC); if (!v2) return 0;
//   loop:
//     v2->DoGetTypeName() -> v4   ((**v2)(&v4, v2): vtable slot 0, Name by value)
//     if (aName == v4) return v2;
//     v2 = v2->mpNext (*(v2 + 4));
//     if (!v2) return 0;
//
// `aName` is passed by value (4-byte Name); the X360 ABI hands the small struct
// in via a hidden pointer, which is why the asm dereferences r3 (`*a1`). The
// per-fixer type Name is fetched through the vtable into a stack local and the
// match is on the interned hash word (Name::GetValue).
const IEntityFixer* IEntityFixer::GetFixer(Name aName)
{
    // spHead is dword_82FFB9DC; each fixer's type Name comes through vtable slot 0 into a stack local and is matched on its
    // interned hash word (`cmplw *a1, v4`); the next fixer is `lwz r31, 4(r31)` (mpNext).
    for (const IEntityFixer* lpFixer = spHead; lpFixer != 0; lpFixer = lpFixer->mpNext)
    {
        const Name lTypeName = lpFixer->DoGetTypeName();
        if (aName.GetValue() == lTypeName.GetValue())
            return lpFixer;
    }
    return 0;
}

// ============================================================================
// CgsSound::Playback::ContentType::GetContentClass  @ 0x82691778
//
// Return the resolved ContentClass this ContentType points at. Two debug guards:
// mpContentClass must be non-null (CgsDataStructures.h:499) and fully resolved --
// the low bit identifies an unresolved Name (:500). The diagnostic streams
// that Name into the original message.
// Called by Slot::Attach.
// ============================================================================
const ContentClass& ContentType::GetContentClass() const
{
    CGS_ASSERT_AT(mpContentClass, "mpContentClass", CGS_ARTIST_FILE, 499);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(mpContentClass) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name(reinterpret_cast<uintptr_t>(mpContentClass)) << " found in a pointer context.)",
        CGS_ARTIST_FILE, 500);
    return *mpContentClass;
}

// ============================================================================
// EntityFixer<ContentType> fix hooks  (X360 @ 0x826918C8 / 0x82691878 /
// 0x826ABE58 / 0x826ABD78 / 0x826ABDF0). Each asserts the fixed entity's mTypeName
// equals ContentType::SK_TYPE_NAME; the relocate/resolve/unresolve hooks then
// fix the ContentType's mpContentClass member pointer between registries.
// ============================================================================
template <>
void EntityFixer<ContentType>::DoFixDown(Entity& arEntity) const
{
    CGS_ASSERT_AT(arEntity.mTypeName.GetValue() == ContentType::SK_TYPE_NAME.GetValue(), "ContentType::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 592);
}

template <>
void EntityFixer<ContentType>::DoFixUp(Entity& arEntity) const
{
    CGS_ASSERT_AT(arEntity.mTypeName.GetValue() == ContentType::SK_TYPE_NAME.GetValue(), "ContentType::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 583);
}

template <>
void EntityFixer<ContentType>::DoRelocate(Entity& arEntity, u8* apu8Base,
                                          const Registry& arFrom,
                                          const Registry& arTo) const
{
    CGS_ASSERT_AT(arEntity.mTypeName.GetValue() == ContentType::SK_TYPE_NAME.GetValue(), "ContentType::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 567);

    Entity::RelocateMemberPointer<ContentClass>(
        &static_cast<ContentType&>(arEntity).mpContentClass, apu8Base, arFrom, arTo);
}

template <>
void EntityFixer<ContentType>::DoResolve(Entity& arEntity,
                                         const Registry& arRegistry) const
{
    CGS_ASSERT_AT(arEntity.mTypeName.GetValue() == ContentType::SK_TYPE_NAME.GetValue(), "ContentType::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 541);

    Entity::ResolveMemberPointer<ContentClass>(
        &static_cast<ContentType&>(arEntity).mpContentClass, arRegistry);
}

template <>
void EntityFixer<ContentType>::DoUnresolve(Entity& arEntity) const
{
    CGS_ASSERT_AT(arEntity.mTypeName.GetValue() == ContentType::SK_TYPE_NAME.GetValue(), "ContentType::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 552);

    Entity::UnresolveMemberPointer<ContentClass>(
        &static_cast<ContentType&>(arEntity).mpContentClass);
}

}
}
