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

} // namespace Playback
} // namespace CgsSound
