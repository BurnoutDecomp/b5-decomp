// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionConvert.cpp
//
// The tables of Lion's effect converter (DecFIGS DWARF LionConvert.cpp:140-191; every one has external
// linkage). ARTIST keeps them in .data and runs one start-up initialiser per key table, `b
// cKeyStringTable::BuildHashes` (0x82C70480 / 0x82C70490 / 0x82C704A0, _cinit slots 0x82CD30A8 / 30AC / 30B0).
// The converter's own functions are not in the image, so only the data is reconstructed here. Everything
// below is read from ARTIST with tools/re/x360rd.py:
//   gLionConvertDesToBeh   char*[8]       @0x82F34A5C   gLionConvertBehToDes   char*[4]    @0x82F34A7C
//   gLionConvertBehWaveStrings      [5]   @0x82F34894   gLionConvertBehWaveTable      {5, 0x82F34894} @0x82F369BC
//   gLionConvertBehWaveFlagStrings  [5]   @0x82F34A8C   gLionConvertBehWaveFlagTable  {5, 0x82F34A8C} @0x82F369C4
//   gLionConvertChunkStrings        [6]   @0x82F34AC8   gLionConvertChunkTable        {6, 0x82F34AC8} @0x82F369B4
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionConvert.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

// LionConvert.cpp:140
char* gLionConvertDesToBeh[8] =
{
    "CELL_SIZE",
    "RGBA",
    "RGBA_INTERPOLANT",
    "RGBA_VARIANCE",
    "SCALE",
    "WAVEFORM_ALPHA",
    "WAVEFORM_RGB",
    0,
};

// LionConvert.cpp:152
char* gLionConvertBehToDes[4] =
{
    "DO_CLONE",
    "DO_INHERIT_VEL",
    "SHAPE",
    0,
};

// LionConvert.cpp:160
sKeyString gLionConvertBehWaveStrings[5] =
{
    { 0, "WAVEFORM_ALPHA", 0 },
    { 1, "WAVEFORM_RGB", 0 },
    { 2, "WAVEFORM_X", 0 },
    { 3, "WAVEFORM_Y", 0 },
    { 4, "WAVEFORM_Z", 0 },
};

// LionConvert.cpp:169
sKeyString gLionConvertBehWaveFlagStrings[5] =
{
    { 0, "DO_WAVEALPHA=1\n", 0 },
    { 1, "DO_RGB=1\n", 0 },
    { 2, "DO_X=1\n", 0 },
    { 3, "DO_Y=1\n", 0 },
    { 4, "DO_Z=1\n", 0 },
};

// LionConvert.cpp:178
sKeyString gLionConvertChunkStrings[6] =
{
    { 0, "null", 0 },
    { 1, "BEHAVIOUR", 0 },
    { 2, "DESCRIPTOR", 0 },
    { 3, "MATERIAL", 0 },
    { 4, "WAVEFORM", 0 },
    { 5, "EFFECT", 0 },
};

// LionConvert.cpp:189
cKeyStringTable gLionConvertChunkTable(gLionConvertChunkStrings, 6);
// LionConvert.cpp:190
cKeyStringTable gLionConvertBehWaveTable(gLionConvertBehWaveStrings, 5);
// LionConvert.cpp:191
cKeyStringTable gLionConvertBehWaveFlagTable(gLionConvertBehWaveFlagStrings, 5);

cLionConvert cLionConvert::mSingleton;   // ARTIST 0x830ED930.

// LionConvert.cpp:208
void cLionConvert::AppInit(EA::Allocator::ITaggedAllocator* apAllocator)
{
    mpAllocator = apAllocator;
}
