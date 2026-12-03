#include "GameSource/GameState/BrnCgsPlayerName.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CgsDev::Assert Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (over-length assert message)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"      // CgsCore::StrnCpy
#include <cstring>                                           // std::strlen / std::strncpy
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Players/CgsPlayerName.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::PlayerName::Construct @ 0x8230E9C0
//
// Validate and store a player name. Guards (verbatim baked file/line strings from the
// X360 binary): the name pointer is non-null, and the string fits in macName
// (strlen < KI_USERNAME_LENGTH == 16). The over-length asserts build their text through a
// CgsDev::StrStream over the global assert buffer (CGS_ASSERT_STREAM_AT). The second over-length check
// is the inlined StrnCpy<KI_USERNAME_LENGTH> bounds guard (CgsStringUtils.h:55), CgsCore::StrnCpy's
// own assert. The X360 `return strncpy(...)` is a void-function register artifact.

namespace CgsNetwork
{

void PlayerName::Construct(const char* lpcPlayerName)
{
    CGS_ASSERT_AT(lpcPlayerName, "lpcPlayerName", CGS_ARTIST_FILE, 86);
    CGS_ASSERT_STREAM_AT(std::strlen(lpcPlayerName) < static_cast<u32>(KI_USERNAME_LENGTH),
                         "Player name '" << lpcPlayerName << "' too long. Max length=" << static_cast<s32>(KI_USERNAME_LENGTH),
                         CGS_ARTIST_FILE, 87);
    CgsCore::StrnCpy(macName, lpcPlayerName, KI_USERNAME_LENGTH);
}

}

#undef CGS_ARTIST_FILE
