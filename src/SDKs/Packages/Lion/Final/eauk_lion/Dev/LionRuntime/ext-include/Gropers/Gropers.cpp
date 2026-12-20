// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/ext-include/Gropers/Gropers.cpp
//
// The data of Lion's "Gropers" (DecFIGS DWARF Gropers.cpp:130-402, namespace GROPERS; all of it has external
// linkage): ten key-string tables (the render-state names a groper pass is written with) and the seven
// member-token tables of cGroper, cGroperBindGroup, cGroperBinding, the pass, cGroperState, the UV set and
// the wave form. The groper functions are not in the image, so only this data is reconstructed. Every string,
// key, offset and flag is read from ARTIST with tools/re/x360rd.py.
//
// This file is the last member of Lion_Unity.cpp (evidence there).
//
// STARTUP. Static {count, array} / {array} in .data, then one initialiser per object in definition order
// (_cinit slots 0x82CD3124 .. 0x82CD3164):
//   key tables (10)   `b cKeyStringTable::BuildHashes`                          0x82C70830 .. 0x82C708C0, 12 bytes
//   token tables (7)  `bl cLionTokenTable::BuildHashes; bl atexit(blr thunk)`   0x82C708D0 .. 0x82C70A20, 52 bytes
// Key table objects (ARTIST .data): AlphaTestMode 0x82F36A5C {8}, BlendMode 6A64 {26}, CullType 6A6C {4},
// GropeType 6A74 {3}, PassWave 6A7C {4}, Surface 6A84 {2}, TextureMode 6A8C {8}, UVType 6A94 {7}, WaveType 6A9C {8},
// ZTestMode 6AA4 {6}. Token table objects: 0x82F36AAC (gGroperTokenTable) .. 0x82F36AC4 (gGroperWaveTokenTable) point
// to the arrays 0x82F36220, 36248, 362C0, 36310, 367AC, 367D8, 36890. An enum-valued token holds the address of its
// key table in mValue.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

namespace GROPERS
{

// Gropers.cpp:130
sKeyString gGroperUVTypeStrings[7] =
{
    { 0, "none", 0 },
    { 1, "ROTATE", 0 },
    { 2, "SCALE", 0 },
    { 3, "SCROLL", 0 },
    { 4, "STRETCH", 0 },
    { 5, "TRANSFORM", 0 },
    { 6, "PROJECTED", 0 },
};

// Gropers.cpp:141
sKeyString gGroperAlphaTestModeStrings[8] =
{
    { 0, "NEVER", 0 },
    { 1, "ALWAYS", 0 },
    { 2, "LESS", 0 },
    { 3, "LEQUAL", 0 },
    { 4, "EQUAL", 0 },
    { 5, "GEQUAL", 0 },
    { 6, "GREATER", 0 },
    { 7, "NOTEQUAL", 0 },
};

// Gropers.cpp:153
sKeyString gGroperBlendModeStrings[26] =
{
    { 0, "COPYRGB", 0 },
    { 1, "SRCALPHA", 0 },
    { 2, "SRCALPHA_KEEP", 0 },
    { 3, "COPYALPHA", 0 },
    { 4, "DESTALPHA", 0 },
    { 5, "DESTALPHA_KEEP", 0 },
    { 6, "SRCALPHA_ADD", 0 },
    { 7, "DESTALPHA_ADD", 0 },
    { 8, "SRCALPHA_SUB", 0 },
    { 9, "DESTALPHA_SUB", 0 },
    { 10, "SRCDEST_5050", 0 },
    { 11, "SRCALPHA_ADD_KEEP", 0 },
    { 12, "DESTALPHA_ADD_KEEP", 0 },
    { 13, "COPYRGB_KEEP", 0 },
    { 14, "SRCINVALPHA", 0 },
    { 15, "SRCINVALPHA_KEEP", 0 },
    { 16, "DESTINVALPHA", 0 },
    { 17, "DESTINVALPHA_KEEP", 0 },
    { 18, "SRCALPHA_LIGHTMAP", 0 },
    { 19, "SRCALPHA_LIGHTMAP_KEEP", 0 },
    { 20, "ADD_SRCALPHA", 0 },
    { 21, "ADD_SRCALPHA_KEEP", 0 },
    { 22, "ZWRITE_ONLY", 0 },
    { 23, "SRCMINUSDEST", 0 },
    { 24, "DESTMINUSSRC", 0 },
    { 25, "SRCADDDEST", 0 },
};

// Gropers.cpp:183
sKeyString gGroperCullTypeStrings[4] =
{
    { 0, "DEFAULT", 0 },
    { 1, "DOUBLESIDED", 0 },
    { 2, "BACKFACED", 0 },
    { 3, "FRONTFACED", 0 },
};

// Gropers.cpp:191
sKeyString gGroperGropeTypeStrings[3] =
{
    { 0, "NONE", 0 },
    { 1, "CONST", 0 },
    { 2, "WAVE", 0 },
};

// Gropers.cpp:198
sKeyString gGroperPassWaveStrings[4] =
{
    { 0, "ALPHA", 0 },
    { 1, "ALPHATEST", 0 },
    { 2, "MIPMAPBIAS", 0 },
    { 3, "RGB", 0 },
};

// Gropers.cpp:206
sKeyString gGroperSurfaceStrings[2] =
{
    { 0, "TEXTURE", 0 },
    { 1, "ENVMAP", 0 },
};

// Gropers.cpp:212
sKeyString gGroperTextureModeStrings[8] =
{
    { 0, "POINTSAMPLE", 0 },
    { 1, "BILINEAR", 0 },
    { 2, "POINTSAMPLE_MIPMAPPED", 0 },
    { 3, "POINTSAMPLE_LINEARMIPMAPPED", 0 },
    { 4, "BILINEAR_MIPMAPPED", 0 },
    { 5, "TRILINEAR_MIPMAPPED", 0 },
    { 6, "ANISOTROPIC2_MIPMAPPED", 0 },
    { 7, "ANISOTROPIC4_MIPMAPPED", 0 },
};

// Gropers.cpp:224
sKeyString gGroperWaveTypeStrings[8] =
{
    { 0, "NONE", 0 },
    { 1, "NOISE", 0 },
    { 2, "NOISE_SMOOTH", 0 },
    { 4, "SAW", 0 },
    { 5, "SAW_INV", 0 },
    { 3, "SQUARE", 0 },
    { 6, "SIN", 0 },
    { 7, "TRIANGLE", 0 },
};

// Gropers.cpp:236
sKeyString gGroperZTestModeStrings[6] =
{
    { 0, "NEVER", 0 },
    { 1, "ALWAYS", 0 },
    { 2, "GEQUAL", 0 },
    { 3, "GREATER", 0 },
    { 4, "LEQUAL", 0 },
    { 5, "LESS", 0 },
};

// Gropers.cpp:246
cKeyStringTable gGroperAlphaTestModeTokenTable(gGroperAlphaTestModeStrings, 8);
// Gropers.cpp:247
cKeyStringTable gGroperBlendModeTokenTable(gGroperBlendModeStrings, 26);
// Gropers.cpp:248
cKeyStringTable gGroperCullTypeTokenTable(gGroperCullTypeStrings, 4);
// Gropers.cpp:249
cKeyStringTable gGroperGropeTypeTokenTable(gGroperGropeTypeStrings, 3);
// Gropers.cpp:250
cKeyStringTable gGroperPassWaveTokenTable(gGroperPassWaveStrings, 4);
// Gropers.cpp:251
cKeyStringTable gGroperSurfaceTokenTable(gGroperSurfaceStrings, 2);
// Gropers.cpp:252
cKeyStringTable gGroperTextureModeTokenTable(gGroperTextureModeStrings, 8);
// Gropers.cpp:253
cKeyStringTable gGroperUVTypeTokenTable(gGroperUVTypeStrings, 7);
// Gropers.cpp:254
cKeyStringTable gGroperWaveTypeTokenTable(gGroperWaveTypeStrings, 8);
// Gropers.cpp:255
cKeyStringTable gGroperZTestModeTokenTable(gGroperZTestModeStrings, 6);

// Gropers.cpp:258
sLionMemberToken gGroperTokens[2] =
{
    { E_LION_MEMBER_STRING  , 0x00000000,    4, "NAME", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:264
sLionMemberToken gGroperBindGroupTokens[6] =
{
    { E_LION_MEMBER_FLAG    , 0x00000001,   20, "FLAG_GLOBAL", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000002,   20, "FLAG_INSTANCING", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,   20, "FLAG_BASEMATERIAL", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,    4, "BASE_TEXTURE", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,    8, "SCUBI_NODE", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:275
sLionMemberToken gGroperBindingTokens[4] =
{
    { E_LION_MEMBER_FLAG    , 0x00000001,    0, "FLAG_CROSSFADE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,    4, "CROSSFADETIME", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,    8, "SCUBI_VAR", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:284
sLionMemberToken gGroperPassTokens[59] =
{
    { E_LION_MEMBER_U8      , (U32)&gGroperAlphaTestModeTokenTable,  201, "ALPHATESTMODE", 0 },
    { E_LION_MEMBER_U16     , (U32)&gGroperBlendModeTokenTable,  192, "BLENDMODE", 0 },
    { E_LION_MEMBER_U32     , (U32)&gGroperSurfaceTokenTable,  176, "SURFACE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperTextureModeTokenTable,  200, "TEXTUREMODE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperZTestModeTokenTable,  203, "ZTESTMODE", 0 },
    { E_LION_MEMBER_U16     , (U32)&gGroperCullTypeTokenTable,  156, "CULLTYPE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperGropeTypeTokenTable,  161, "ALPHAGROPE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperGropeTypeTokenTable,  163, "ALPHATESTGROPE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperGropeTypeTokenTable,  162, "MIPMAPBIASGROPE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gGroperGropeTypeTokenTable,  160, "RGBGROPE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000001,  164, "FLAG_ALPHATESTENABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000002,  164, "FLAG_ALPHAWRITEDISABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,  164, "FLAG_BIND", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000008,  164, "FLAG_LAYERGROUP", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,  164, "FLAG_RGBWRITEDISABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,  164, "FLAG_VERTEXMOD", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000040,  164, "FLAG_WRAPU", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000080,  164, "FLAG_WRAPV", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000100,  164, "FLAG_ZWRITE", 0 },
    { E_LION_MEMBER_U8      , 0x00000000,  202, "ALPHATESTVALUE", 0 },
    { E_LION_MEMBER_U16     , 0x00000000,  196, "BINDWIDTH", 0 },
    { E_LION_MEMBER_U16     , 0x00000000,  198, "BINDHEIGHT", 0 },
    { E_LION_MEMBER_S32     , 0x00000000,  168, "LAYER", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  172, "MIPMAPBIAS", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  188, "LAYERGROUPNAME", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  184, "RENDERREGIONNAME", 0 },
    { E_LION_MEMBER_S32     , 0x00000000,  180, "ZBIAS", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000001,  100, "FLAG_TEXTURE0_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000002,  100, "FLAG_TEXTURE1_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,  100, "FLAG_TEXTURE2_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000008,  100, "FLAG_TEXTURE3_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,  100, "FLAG_TEXTURE4_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,  100, "FLAG_TEXTURE5_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000040,  100, "FLAG_TEXTURE6_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000080,  100, "FLAG_TEXTURE7_BASE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000001,   96, "FLAG_DISABLED", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000002,   96, "FLAG_ANIM_PINGPONG", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,   96, "FLAG_INFINITE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000008,   96, "FLAG_INTERFRAMEBLEND", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,   96, "FLAG_LOOPING", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,   96, "FLAG_FOG", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  124, "ANIMSPEED", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  104, "DURATION", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  108, "FADEINTIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  112, "FADEOUTTIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  116, "LOOPTIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  120, "PAUSETIME", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  148, "RGBA0", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  152, "RGBA1", 0 },
    { E_LION_MEMBER_U8      , 0x00000000,  158, "TEXTURECOUNT", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   32, "TEXTURE0", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   36, "TEXTURE1", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   40, "TEXTURE2", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   44, "TEXTURE3", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   48, "TEXTURE4", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   52, "TEXTURE5", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   56, "TEXTURE6", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   60, "TEXTURE7", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:355
sLionMemberToken gGroperStateTokens[2] =
{
    { E_LION_MEMBER_STRING  , 0x00000000,    0, "GROPER", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:361
sLionMemberToken gGroperUVTokens[9] =
{
    { E_LION_MEMBER_U32     , (U32)&gGroperUVTypeTokenTable,  104, "TYPE", 0 },
    { E_LION_MEMBER_MATRIX  , 0x00000000,   16, "MATRIX", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   80, "BASEU", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   84, "BASEV", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   88, "SPEEDU", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   92, "SPEEDV", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   96, "QUANTISEU", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  100, "QUANTISEV", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:375
sLionMemberToken gGroperWaveTokens[14] =
{
    { E_LION_MEMBER_F32     , 0x00000000,   20, "AMP", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,    8, "BASE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   24, "CLAMP_MIN", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   28, "CLAMP_MAX", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   16, "FREQ", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   12, "PHASE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   44, "AMP_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   32, "BASE_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   48, "CLAMPMIN_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   52, "CLAMPMAX_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   40, "FREQ_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   36, "PHASE_VARIANCE", 0 },
    { E_LION_MEMBER_U32     , (U32)&gGroperWaveTypeTokenTable,    4, "TYPE", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// Gropers.cpp:396
cLionTokenTable gGroperTokenTable(gGroperTokens);
// Gropers.cpp:397
cLionTokenTable gGroperBindGroupTokenTable(gGroperBindGroupTokens);
// Gropers.cpp:398
cLionTokenTable gGroperBindingTokenTable(gGroperBindingTokens);
// Gropers.cpp:399
cLionTokenTable gGroperPassTokenTable(gGroperPassTokens);
// Gropers.cpp:400
cLionTokenTable gGroperStateTokenTable(gGroperStateTokens);
// Gropers.cpp:401
cLionTokenTable gGroperUVTokenTable(gGroperUVTokens);
// Gropers.cpp:402
cLionTokenTable gGroperWaveTokenTable(gGroperWaveTokens);

} // namespace GROPERS
