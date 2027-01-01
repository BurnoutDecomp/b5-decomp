// The X360 audio debug data names this file (cmn/createbasicmastervoice.cpp) and its one function,
// Util::CreateBasicMasteringVoice. No build we have keeps the function's code, so it stays a declaration (util.h).
//
// What ARTIST keeps of the file is its data, between CompressorLimiter1.cpp's 0.997 (0x8214AF04) and Decoder.cpp's string
// (0x8214AF34): util.h's five constants and two texts that no function reads. The texts stand here under provisional names.

#include "rw/audio/core/util.h"

extern const char KAC_UNREAD_8214AF1C[] = "Master";
extern const char KAC_UNREAD_8214AF24[] = "Basic Master";
