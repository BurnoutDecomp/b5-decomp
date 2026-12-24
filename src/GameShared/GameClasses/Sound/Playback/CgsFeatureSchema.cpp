// ============================================================================
// CgsFeatureSchema.cpp -- CgsSound::Playback::FeatureSchema resolved-sub-schema
// accessors.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   GetParameterSchema     @ 0x82691AB8
//   GetSlotSchema          @ 0x82691BE0
//   GetSlotSchemaAddress   @ 0x82680A30
//
// The ParameterSchema* then SlotSchema* pointers share one trailing flexible array
// (dword +5): parameters occupy [5 .. 5+ParameterSchemaCount), slots follow. Each
// accessor bounds-checks the index and (for the pointer accessors) asserts the slot
// is present and resolved -- the low bit is the serialized "unresolved index" tag.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#define CGS_ARTIST_CGSDATASTRUCTURES_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h"
namespace CgsSound
{
namespace Playback
{

// @ 0x82691AB8.
const ParameterSchema* FeatureSchema::GetParameterSchema(u32 lu32I) const
{
    CGS_ASSERT_AT(lu32I < mu32ParameterSchemaCount,
               "lu32I < mu32ParameterSchemaCount", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1053);

    const ParameterSchema* lpSchema = reinterpret_cast<const ParameterSchema*>(mapSchema[lu32I]);
    CGS_ASSERT_AT(lpSchema, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 946);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(lpSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(lpSchema) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 947);
    return lpSchema;
}

// @ 0x82691BE0.
const SlotSchema* FeatureSchema::GetSlotSchema(u32 lu32I) const
{
    const SlotSchema* lpSchema = *GetSlotSchemaAddress(lu32I);
    CGS_ASSERT_AT(lpSchema, "lpSchema", CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1007);
    CGS_ASSERT_STREAM_AT((reinterpret_cast<uintptr_t>(lpSchema) & 1) == 0,
        "This Data Structure is not resolved. (Name "
            << Name::PointerToName(lpSchema) << " found in a pointer context.)",
        CGS_ARTIST_CGSDATASTRUCTURES_H_FILE, 1008);
    return lpSchema;
}

// @ 0x82680A30. Const address of slot au32Index (dereferenced by GetSlotSchema).
// Slots follow the parameter sub-array: slot i lives at dword
// (5 + mu32ParameterSchemaCount + i) == mapSchema[mu32ParameterSchemaCount + i].
const SlotSchema* const* FeatureSchema::GetSlotSchemaAddress(u32 au32Index) const
{
    CGS_ASSERT_AT(au32Index < mu32SlotSchemaCount,
        "lu32I < mu32SlotSchemaCount",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h", 1066 /* ARTIST 0x82680A60 */);


    return reinterpret_cast<const SlotSchema* const*>(
               &mapSchema[mu32ParameterSchemaCount + au32Index]);
}

} // namespace Playback
} // namespace CgsSound
