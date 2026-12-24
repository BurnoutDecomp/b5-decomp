// ============================================================================
// CgsVoiceSchemaFixer.cpp -- CgsSound::Playback::EntityFixer<VoiceSchema> hooks.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   DoFixDown  @ 0x82692200   DoFixUp   @ 0x82692168
//   DoRelocate @ 0x826AC610   DoResolve @ 0x826AC438   DoUnresolve @ 0x826AC550
//
// Each hook asserts the fixed entity's mTypeName == VoiceSchema::SK_TYPE_NAME then
// walks the feature-schema slots. Resolve/Unresolve recompute the running totals
// (slot/parameter/output-param counts) SetFeatureSchema accumulates; Relocate rebases
// every feature-slot pointer via the free RelocateMemberPointer<FeatureSchema> helper.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

namespace CgsSound
{
namespace Playback
{

const FeatureSchema& VoiceSchema::GetFeatureSchema(u32 lu32I) const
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

template <>
void EntityFixer<VoiceSchema>::DoFixDown(Entity& arEntity) const
{
    VoiceSchema& lrSchema = static_cast<VoiceSchema&>(arEntity);

    CGS_ASSERT_AT(lrSchema.mTypeName.GetValue() == VoiceSchema::SK_TYPE_NAME.GetValue(), "VoiceSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1477);

    for (u32 lu32I = 0; lu32I < lrSchema.GetFeatureSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrSchema.GetFeatureSchemaCount(), "lu32I < mu32FeatureSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
    }
}

template <>
void EntityFixer<VoiceSchema>::DoFixUp(Entity& arEntity) const
{
    VoiceSchema& lrSchema = static_cast<VoiceSchema&>(arEntity);

    for (u32 lu32I = 0; lu32I < lrSchema.GetFeatureSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrSchema.GetFeatureSchemaCount(), "lu32I < mu32FeatureSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
    }

    CGS_ASSERT_AT(lrSchema.mTypeName.GetValue() == VoiceSchema::SK_TYPE_NAME.GetValue(), "VoiceSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1468);
}

template <>
void EntityFixer<VoiceSchema>::DoRelocate(Entity& arEntity, u8* apu8Base,
                                          const Registry& arFrom,
                                          const Registry& arTo) const
{
    VoiceSchema& lrSchema = static_cast<VoiceSchema&>(arEntity);

    CGS_ASSERT_AT(lrSchema.mTypeName.GetValue() == VoiceSchema::SK_TYPE_NAME.GetValue(), "VoiceSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1437);

    for (u32 lu32I = 0; lu32I < lrSchema.GetFeatureSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrSchema.GetFeatureSchemaCount(), "lu32I < mu32FeatureSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
        RelocateMemberPointer<FeatureSchema>(
            lrSchema.GetFeatureSchemaAddress(lu32I), apu8Base, arFrom, arTo);
    }
}

template <>
void EntityFixer<VoiceSchema>::DoResolve(Entity& arEntity,
                                         const Registry& arRegistry) const
{
    VoiceSchema& lrSchema = static_cast<VoiceSchema&>(arEntity);

    CGS_ASSERT_AT(lrSchema.mTypeName.GetValue() == VoiceSchema::SK_TYPE_NAME.GetValue(), "VoiceSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1386);

    lrSchema.mu32SlotCount        = 0;   // stw 0, 0xC(r31)
    lrSchema.mu32ParameterCount   = 0;   // stw 0, 0x10(r31)
    lrSchema.mu32OutputParamCount = 0;   // stw 0, 0x14(r31)

    for (u32 lu32I = 0; lu32I < lrSchema.GetFeatureSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrSchema.GetFeatureSchemaCount(), "lu32I < mu32FeatureSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);

        const FeatureSchema** lppSlot = lrSchema.GetFeatureSchemaAddress(lu32I);
        ResolveMemberPointer<FeatureSchema>(lppSlot, arRegistry);

        if (*lppSlot != 0 &&
            (reinterpret_cast<uintptr_t>(*lppSlot) & 1) == 0)   // resolved slot?
        {
            lrSchema.mu32SlotCount        += (*lppSlot)->GetSlotSchemaCount();
            lrSchema.mu32ParameterCount   += (*lppSlot)->GetParameterSchemaCount();
            lrSchema.mu32OutputParamCount += (*lppSlot)->GetOutputParamCount();
        }
    }
}

template <>
void EntityFixer<VoiceSchema>::DoUnresolve(Entity& arEntity) const
{
    VoiceSchema& lrSchema = static_cast<VoiceSchema&>(arEntity);

    CGS_ASSERT_AT(lrSchema.mTypeName.GetValue() == VoiceSchema::SK_TYPE_NAME.GetValue(), "VoiceSchema::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1413);

    for (u32 lu32I = 0; lu32I < lrSchema.GetFeatureSchemaCount(); ++lu32I)
    {
        CGS_ASSERT_AT(lu32I < lrSchema.GetFeatureSchemaCount(), "lu32I < mu32FeatureSchemaCount",
                  CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1364);
        UnresolveMemberPointer<FeatureSchema>(lrSchema.GetFeatureSchemaAddress(lu32I));
    }

    lrSchema.mu32SlotCount        = 0;   // stw r26, 0xC(r31)
    lrSchema.mu32ParameterCount   = 0;   // stw r26, 0x10(r31)
    lrSchema.mu32OutputParamCount = 0;   // stw r26, 0x14(r31)
}

} // namespace Playback
} // namespace CgsSound
