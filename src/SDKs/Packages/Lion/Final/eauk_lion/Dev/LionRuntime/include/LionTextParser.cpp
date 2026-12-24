// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTextParser.cpp
//
// The text parser's chunk names (DecFIGS DWARF LionTextParser.cpp:32 / :50; both static). ARTIST .data:
// sKeyString[12] @0x82F35CE0, cKeyStringTable {12, 0x82F35CE0} @0x82F36A44; the start-up initialiser
// 0x82C70670 (_cinit slot 0x82CD30FC) is `b cKeyStringTable::BuildHashes`. The parser's functions are not
// in the image, so only this data is reconstructed.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTextParser.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

// LionTextParser.cpp:32
static sKeyString gLionTextParserChunkStrings[12] =
{
    { 0, "NULL", 0 },
    { 1, "LION_EFFECT", 0 },
    { 2, "LION_FORCES", 0 },
    { 3, "LION_GEOM_EFFECT", 0 },
    { 4, "LION_LIGHT_EFFECT", 0 },
    { 5, "LION_PARTICLES", 0 },
    { 6, "LION_POSTPRO_EFFECT", 0 },
    { 7, "LION_EDITOR_METADATA", 0 },
    { 8, "BEHAVIOUR", 0 },
    { 9, "DESCRIPTOR", 0 },
    { 10, "MATERIAL", 0 },
    { 11, "WAVEFORM", 0 },
};

// LionTextParser.cpp:50
static cKeyStringTable gLionTextParserChunkTable(gLionTextParserChunkStrings, 12);

cLionTextParser cLionTextParser::mSingleton;   // ARTIST 0x83121C50.

// LionTextParser.cpp:68
void cLionTextParser::AppInit(EA::Allocator::ITaggedAllocator* apAllocator)
{
    mpAllocator = apAllocator;
}
