// ============================================================================
// CgsAemsDataStructures.cpp -- CgsSound::Playback::AemsVoiceCsisClass and its fixer.
//
// Definition home for AemsVoiceCsisClass::SK_TYPE_NAME and the two fix hooks of its
// EntityFixer<AemsVoiceCsisClass> instance, bodied from BURNOUT_X360_ARTIST.XEX:
//   EntityFixer<AemsVoiceCsisClass>::DoFixUp   @ 0x8268AAC0
//   EntityFixer<AemsVoiceCsisClass>::DoFixDown @ 0x8268AB10
//
// Each hook reads the entity's interned type-name (Entity.mTypeName -- the X360
// `lwz r10,4(r4)`) and asserts it equals this fixer's SK_TYPE_NAME interned hash
// (the X360 global 0x82FFBD90 -- `lwz r11,-0x4270(r11)`). The compare is
// `cmplw cr6,r10,r11; beq <return>`; on inequality the Begin/Fire/End assert
// sequence runs with the message
//   "AemsVoiceCsisClass::SK_TYPE_NAME == lEntity.GetTypeName()"
// at CgsAemsDataStructures.h:163 (DoFixUp, `li r5,0xa3`) and :172 (DoFixDown, `li r5,0xac`),
// the header path ARTIST loads from 0x820ADA38. The body IS the assert: on a matching
// type-name nothing else happens (the fix-up / fix-down field walk is empty for this
// entity in this build). They are the fixer's hooks, the same shape as every other
// EntityFixer<T> specialisation (CgsParameterSchemaFixer.cpp), not members of the
// entity class.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsDataStructures.h"
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

namespace CgsSound
{
namespace Playback
{

// CgsAemsDataStructures.h. The fixer's interned type Name (the X360 global
// 0x82FFBD90). Constructing a Name from the type-name string interns it
// (MakeHash -> Store), so GetValue() yields the hash the X360 holds in that word.
const Name AemsVoiceCsisClass::SK_TYPE_NAME = Name("~AemsVoiceCsisClass~");

// Declared ahead of the fixer instance below so its vtable takes these bodies, not the
// generic no-field hooks of the EntityFixer<T> template.
template <>
void EntityFixer<AemsVoiceCsisClass>::DoFixUp(Entity& arEntity) const
{
    CGS_ASSERT_AT(AemsVoiceCsisClass::SK_TYPE_NAME == arEntity.mTypeName,
                  "AemsVoiceCsisClass::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSAEMSDATASTRUCTURES_H_FILE, 163);
}

template <>
void EntityFixer<AemsVoiceCsisClass>::DoFixDown(Entity& arEntity) const
{
    CGS_ASSERT_AT(AemsVoiceCsisClass::SK_TYPE_NAME == arEntity.mTypeName,
                  "AemsVoiceCsisClass::SK_TYPE_NAME == lEntity.GetTypeName()",
                  CGS_ARTIST_CGSAEMSDATASTRUCTURES_H_FILE, 172);
}

namespace
{
    const EntityFixer<AemsVoiceCsisClass> sAemsVoiceCsisClassFixer;
}

} // namespace Playback
} // namespace CgsSound
