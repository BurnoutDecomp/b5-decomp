// On2 VP6 decoder: the start of a boolean (arithmetic) coded partition. ARTIST 0x82B5ABF0. The PS3 build
// keeps it with the encoder's half of the bool coder (0xE55E14-0xE56318), away from both the header reader and
// the VP6_DecodeBool family, and ARTIST's VP6_LoadFrameHeader calls it: it is a source of its own. No build
// names that source; the name is ours.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

extern "C"
{

void VP6_StartDecode(BOOL_CODER* br, const unsigned char* source)
{
    br->buffer = source;
    br->pos = 0;
    br->lowvalue = 0;
    br->range = 255;
    br->count = 8;
    br->value = Vp6ReadBigEndian32(source);
    br->pos = 4;
}

}
