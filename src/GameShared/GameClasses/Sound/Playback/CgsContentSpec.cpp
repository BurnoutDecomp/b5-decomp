// ============================================================================
// CgsContentSpec.cpp -- CgsSound::Playback::ContentSpec accessors.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   CgsSound::Playback::ContentSpec::GetContentType @ 0x826927C8
//   CgsSound::Playback::ContentSpec::GetPathZone    @ 0x826928C8
//
// Layout is DWARF-authoritative (CgsDataStructures.h:425): ContentSpec : Entity,
// with mpContentType @ +8, mu16PathLength @ +0xC, mu8LoadMethod @ +0xE,
// mu8LoadTime @ +0xF, then the inline full-path buffer (GetPath()/GetPathZone read
// `this + 16`). Every field is addressed BY NAME (no raw-offset arithmetic).
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsDataStructures.h"
#include "GameShared/GameClasses/Sound/Playback/CgsContent.h"
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h" // ContentType::GetContentClass etc.

#include <cstring>
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

namespace CgsSound
{
namespace Playback
{

} // namespace Playback
} // namespace CgsSound

#undef CGS_ARTIST_FILE
