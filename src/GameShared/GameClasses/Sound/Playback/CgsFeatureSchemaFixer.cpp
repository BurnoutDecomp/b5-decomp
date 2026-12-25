// ============================================================================
// CgsFeatureSchemaFixer.cpp -- CgsSound::Playback::EntityFixer<FeatureSchema> hooks.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   DoFixDown  @ 0x82691DB8   DoFixUp   @ 0x82691CD8
//   DoResolve  @ 0x826AC018   DoUnresolve @ 0x826AC1F0   DoRelocate @ 0x826AC308
//
// The fix-up/down hooks assert the type-name and walk the parameter+slot schema
// arrays (empty field body -> just the per-index bounds asserts). Resolve recomputes
// mu32OutputParamCount by resolving each parameter-schema member pointer and counting
// the resolved output-direction ones, then resolves each still-tagged slot-schema
// pointer by its interned Name in the registry. Unresolve is the inverse.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace CgsSound
{
namespace Playback
{

template <>
void EntityFixer<FeatureSchema>::DoFixDown(Entity& arEntity) const
{
    FeatureSchema& lrEntity = static_cast<FeatureSchema&>(arEntity);

    CGS_ASSERT_AT(lrEntity.mTypeName.GetValue() == FeatureSchema::SK_TYPE_NAME.GetValue(), "FeatureSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1203);

    for (u32 lu32I = 0; lu32I < lrEntity.GetParameterSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetParameterSchemaCount(), "lu32I < mu32ParameterSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);
    }

    for (u32 lu32J = 0; lu32J < lrEntity.GetSlotSchemaCount(); ++lu32J)
    {
        CGS_ASSERT_AT(lu32J < lrEntity.GetSlotSchemaCount(), "lu32I < mu32SlotSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);
    }
}

template <>
void EntityFixer<FeatureSchema>::DoFixUp(Entity& arEntity) const
{
    FeatureSchema& lrEntity = static_cast<FeatureSchema&>(arEntity);

    for (u32 lu32I = 0; lu32I < lrEntity.GetParameterSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetParameterSchemaCount(), "lu32I < mu32ParameterSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);
    }

    for (u32 lu32J = 0; lu32J < lrEntity.GetSlotSchemaCount(); ++lu32J)
    {
        CGS_ASSERT_AT(lu32J < lrEntity.GetSlotSchemaCount(), "lu32I < mu32SlotSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);
    }

    CGS_ASSERT_AT(lrEntity.mTypeName.GetValue() == FeatureSchema::SK_TYPE_NAME.GetValue(), "FeatureSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1194);
}

template <>
void EntityFixer<FeatureSchema>::DoResolve(Entity& arEntity, const Registry& arRegistry) const
{
    FeatureSchema& lrEntity = static_cast<FeatureSchema&>(arEntity);

    CGS_ASSERT_AT(lrEntity.mTypeName.GetValue() == FeatureSchema::SK_TYPE_NAME.GetValue(),
                  "FeatureSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1087);

    lrEntity.mu32OutputParamCount = 0;                              // stw 0, 0x10(r30)

    for (u32 lu32I = 0; lu32I < lrEntity.GetParameterSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetParameterSchemaCount(),
                      "lu32I < mu32ParameterSchemaCount",
                      CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);

        const ParameterSchema** lppParameter = lrEntity.GetParameterSchemaAddress(lu32I);
        ResolveMemberPointer<ParameterSchema>(lppParameter, arRegistry);  // free fn (DWARF :178)

        const ParameterSchema* lpParameter = *lppParameter;
        if (lpParameter != 0 &&
            (reinterpret_cast<uintptr_t>(lpParameter) & 1) == 0 &&          // resolved?
            lpParameter->GetDirection() == E_PARAMETER_OUTPUT)             // output?
        {
            ++lrEntity.mu32OutputParamCount;                           // ++0x10(r30)
        }
    }

    for (u32 lu32I = 0; lu32I < lrEntity.GetSlotSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetSlotSchemaCount(),
                      "lu32I < mu32SlotSchemaCount",
                      CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);

        const SlotSchema** lppEntity = lrEntity.GetSlotSchemaAddress(lu32I);
        // The inlined Entity::ResolveMemberPointer<SlotSchema> (CgsRegistry.h:758/759).
        CGS_ASSERT_AT(lppEntity != 0, "lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 758);
        CGS_ASSERT_AT(*lppEntity != 0, "*lppEntity", CGS_ARTIST_CGSREGISTRY_H_FILE, 759);

        if ((reinterpret_cast<uintptr_t>(*lppEntity) & 1) != 0)            // still tagged?
        {
            Name lNameTag(reinterpret_cast<uintptr_t>(*lppEntity));        // var_60 = *v10
            const SlotSchema* lpResolved =
                arRegistry.GetEntity<SlotSchema>(lNameTag);
            if (lpResolved != 0)
                *lppEntity = lpResolved;                                   // stw r3, 0(r31)
        }
    }
}

// @0x826AC308, the DoRelocate slot of this fixer's vtable (0x820AD684). Both arrays go through the shared
// RelocateMemberPointer copies (0x826A6500 for the parameter schemas, 0x826A6668 for the slot schemas).
template <>
void EntityFixer<FeatureSchema>::DoRelocate(Entity& arEntity, u8* apu8Base,
                                            const Registry& arTo,
                                            const Registry& arFrom) const
{
    FeatureSchema& lrEntity = static_cast<FeatureSchema&>(arEntity);

    CGS_ASSERT_AT(lrEntity.mTypeName.GetValue() == FeatureSchema::SK_TYPE_NAME.GetValue(), "FeatureSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1150);

    // One index for both walks: with an index of its own the second one adds in the other order (0x826AC404).
    u32 lu32I;
    for (lu32I = 0; lu32I < lrEntity.GetParameterSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetParameterSchemaCount(), "lu32I < mu32ParameterSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);
        RelocateMemberPointer<ParameterSchema>(
            lrEntity.GetParameterSchemaAddress(lu32I), apu8Base, arTo, arFrom);
    }

    for (lu32I = 0; lu32I < lrEntity.GetSlotSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetSlotSchemaCount(), "lu32I < mu32SlotSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);
        RelocateMemberPointer<SlotSchema>(
            lrEntity.GetSlotSchemaAddress(lu32I), apu8Base, arTo, arFrom);
    }
}

template <>
void EntityFixer<FeatureSchema>::DoUnresolve(Entity& arEntity) const
{
    FeatureSchema& lrEntity = static_cast<FeatureSchema&>(arEntity);

    CGS_ASSERT_AT(lrEntity.mTypeName.GetValue() == FeatureSchema::SK_TYPE_NAME.GetValue(), "FeatureSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1121);

    for (u32 lu32I = 0; lu32I < lrEntity.GetParameterSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetParameterSchemaCount(), "lu32I < mu32ParameterSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);
        UnresolveMemberPointer<ParameterSchema>(
            lrEntity.GetParameterSchemaAddress(lu32I));
    }

    lrEntity.mu32OutputParamCount = 0;                              // stw 0, 0x10(r31)

    for (u32 lu32I = 0; lu32I < lrEntity.GetSlotSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrEntity.GetSlotSchemaCount(), "lu32I < mu32SlotSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1066);
        UnresolveMemberPointer<SlotSchema>(
            lrEntity.GetSlotSchemaAddress(lu32I));
    }
}

} // namespace Playback
} // namespace CgsSound
