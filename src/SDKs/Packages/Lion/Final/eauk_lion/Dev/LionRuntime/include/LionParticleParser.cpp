// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.cpp
//
// The data of Lion's particle parser (DecFIGS DWARF LionParticleParser.cpp:26-449): 13 key-string tables
// (the mode and enum names the .lef text uses) and the four member-token tables of cParticleDescriptor /
// cParticleBehaviour / cParticleMaterial / cParticleWaveForm, which cParticleBehaviour::Delocate
// @0x8290C9E0 and cParticleMaterial::Delocate @0x82909A70 hand to cLionTokenTable::EndianTwiddle. The
// parser's own functions (TextLoad ...) are not in the image, so only this data is reconstructed. Every
// string, key, offset and flag below is read from ARTIST with tools/re/x360rd.py.
//
// STARTUP. The X360 compiler stores each table's {count, array} / {array} statically in .data and runs
// one initialiser per object, in definition order (_cinit slots 0x82CD30B8 .. 0x82CD30F8):
//   key tables  (13)  `b cKeyStringTable::BuildHashes`           0x82C704C0 .. 0x82C70580, 12 bytes each
//   token tables (4)  `bl cLionTokenTable::BuildHashes; bl atexit(blr thunk)`  0x82C70590 / 5C8 / 600 / 638
// Table objects, in order (ARTIST .data):
//   Mode 0x82F369CC {5}, Shape 69D4 {10}, AlphaTest 69DC {8}, Blend 69E4 {26}, ZTest 69EC {6}, WaveType 69F4 {8},
//   BehWave 69FC {5}, BehRgbaVar 6A04 {3}, UVOption 6A0C {3}, CollisionType 6A14 {3}, TexAnimOptions 6A1C {4},
//   Shader 6A24 {3}, NormalOption 6A2C {4}; token tables 0x82F36A34 -> sLionMemberToken[23] @0x82F34F30,
//   0x82F36A38 -> [89] @0x82F35100, 0x82F36A3C -> [47] @0x82F357F8, 0x82F36A40 -> [14] @0x82F35BC8.
// An enum-valued token (SHAPE, BLEND_MODE ...) holds the address of its key table in mValue.
//
// OPEN: _cinit slot 0x82CD30B4 (initialiser 0x82C704B0: `atexit(0x82C75830)`, thunk = `blr`) sits before the
// mode table, where DWARF puts cLionParticleParser::mSingleton (LionParticleParser.cpp:26), so it is that
// object's destructor registration. DWARF declares no constructor or destructor for the class (its members
// are mpAllocator, mAlphaReScale, mRGBReScale), so the definition below has no such registration.
//
// CROSS-CHECK: the descriptor table's ten FLAG tokens carry the flag bit each name selects, and every one
// matches the DecFIGS enum cParticleDescriptor::eParticleDescriptorFlag exactly (CELL_RENDER_FLAG 8 ==
// eDO_CELLRENDER, DO_REPEAT 4 == eDO_REPEAT, DYNAMIC_PLACEMENT_FLAG 0x10 == eDO_DYNAMICPLACE, ORIENT_TO_CAMERA_FLAG
// 0x40 == eDO_FACECAMERA, DO_USE_MATRICES 0x20, DO_WORLD_ACC 0x80, DO_IGNORE_ROT 0x100, DO_PHYSICS 0x200,
// DO_PREFORM 0x4000, DISABLED_FLAG 0x8000).
// ============================================================================

// The header must come first: it declares the four token tables extern, so the definitions below keep
// external linkage.
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionParticleParser.h"
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionTokeniser.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

// LionParticleParser.cpp:29
static sKeyString gLionParticleParserRGBVarStrings[3] =
{
    { 0, "NONE", 0 },
    { 1, "INDEPENDENT", 0 },
    { 2, "LINEAR", 0 },
};

// LionParticleParser.cpp:36
static sKeyString gLionParticleParserModeString[5] =
{
    { 0, "null", 0 },
    { 1, "DESCRIPTOR", 0 },
    { 2, "BEHAVIOUR", 0 },
    { 3, "MATERIAL", 0 },
    { 4, "WAVEFORM", 0 },
};

// LionParticleParser.cpp:45
static sKeyString gLionParticleParserBehWaveStrings[5] =
{
    { 0, "WAVEFORM_ALPHA", 0 },
    { 1, "WAVEFORM_RGB", 0 },
    { 2, "WAVEFORM_X", 0 },
    { 3, "WAVEFORM_Y", 0 },
    { 4, "WAVEFORM_Z", 0 },
};

// LionParticleParser.cpp:54
static sKeyString gLionParticleShapeStrings[10] =
{
    { 0, "SPRITE", 0 },
    { 1, "QUAD", 0 },
    { 2, "BOX", 0 },
    { 3, "TILT", 0 },
    { 4, "AXIS", 0 },
    { 5, "RIBBON_QUAD", 0 },
    { 6, "RIBBON_TILT", 0 },
    { 7, "RIBBON_AXIS", 0 },
    { 8, "MESH", 0 },
    { 9, "MESH_SPRITES", 0 },
};

// LionParticleParser.cpp:72
static sKeyString gLionParticleCollisionTypeStrings[3] =
{
    { 0, "SPHERE", 0 },
    { 1, "BOUNDING_BOX", 0 },
    { 2, "MESH", 0 },
};

// LionParticleParser.cpp:81
static sKeyString gLionParticleAlphaTestModeStrings[8] =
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

// LionParticleParser.cpp:93
static sKeyString gLionParticleBlendModeStrings[26] =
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

// LionParticleParser.cpp:123
static sKeyString gLionParticleZTestModeStrings[6] =
{
    { 0, "NEVER", 0 },
    { 1, "ALWAYS", 0 },
    { 2, "GEQUAL", 0 },
    { 3, "GREATER", 0 },
    { 4, "LEQUAL", 0 },
    { 5, "LESS", 0 },
};

// LionParticleParser.cpp:135
static sKeyString gLionParticleTexAnimOptions[4] =
{
    { 0, "NONE", 0 },
    { 1, "RANDOM_PLAYBACK", 0 },
    { 2, "PLAYBACK_ONCE", 0 },
    { 3, "PLAY_OVER_LIFTIME", 0 },
};

// LionParticleParser.cpp:144
static sKeyString gLionParticleShaderStrings[3] =
{
    { 0, "LION", 0 },
    { 1, "LION_NORM", 0 },
    { 2, "LION_WARP", 0 },
};

// LionParticleParser.cpp:151
static sKeyString gLionParticleNormalOptionStrings[4] =
{
    { 0, "NONE", 0 },
    { 1, "LOCATOR", 0 },
    { 2, "LOCATOR_VEL", 0 },
    { 3, "PARTICLE_VEL", 0 },
};

// LionParticleParser.cpp:161
static sKeyString gLionParticleUVOptionStrings[3] =
{
    { 0, "NORMAL", 0 },
    { 1, "FLIPPED", 0 },
    { 2, "RANDOM", 0 },
};

// LionParticleParser.cpp:168
static sKeyString gLionParticleWaveTypeStrings[8] =
{
    { 0, "null", 0 },
    { 1, "NOISE", 0 },
    { 2, "NOISE_SMOOTH", 0 },
    { 4, "SAW", 0 },
    { 5, "SAW_INV", 0 },
    { 3, "SQUARE", 0 },
    { 6, "SIN", 0 },
    { 7, "TRIANGLE", 0 },
};

// LionParticleParser.cpp:181
static cKeyStringTable gLionParticleParserTokenTable(gLionParticleParserModeString, 5);
// LionParticleParser.cpp:182
static cKeyStringTable gLionParticleShapeTokenTable(gLionParticleShapeStrings, 10);
// LionParticleParser.cpp:183
static cKeyStringTable gLionParticleAlphaTestModeTokenTable(gLionParticleAlphaTestModeStrings, 8);
// LionParticleParser.cpp:184
static cKeyStringTable gLionParticleBlendModeTokenTable(gLionParticleBlendModeStrings, 26);
// LionParticleParser.cpp:185
static cKeyStringTable gLionParticleZTestModeTokenTable(gLionParticleZTestModeStrings, 6);
// LionParticleParser.cpp:186
static cKeyStringTable gLionParticleWaveTypeTokenTable(gLionParticleWaveTypeStrings, 8);
// LionParticleParser.cpp:187
static cKeyStringTable gLionParticleBehWaveTokenTable(gLionParticleParserBehWaveStrings, 5);
// LionParticleParser.cpp:188
static cKeyStringTable gLionParticleBehRgbaVarTokenTable(gLionParticleParserRGBVarStrings, 3);
// LionParticleParser.cpp:189
static cKeyStringTable gLionParticleUVOptionTokenTable(gLionParticleUVOptionStrings, 3);
// LionParticleParser.cpp:193
static cKeyStringTable gLionParticleCollisionTypeTokenTable(gLionParticleCollisionTypeStrings, 3);
// LionParticleParser.cpp:194
static cKeyStringTable gLionParticleTexAnimOptionsTokenTable(gLionParticleTexAnimOptions, 4);
// LionParticleParser.cpp:195
static cKeyStringTable gLionParticleShaderTokenTable(gLionParticleShaderStrings, 3);
// LionParticleParser.cpp:196
static cKeyStringTable gLionParticleNormalOptionTokenTable(gLionParticleNormalOptionStrings, 4);

// LionParticleParser.cpp:200
static sLionMemberToken gLionParticleParserDesTokens[23] =
{
    { E_LION_MEMBER_FLAG    , 0x00000008,   32, "CELL_RENDER_FLAG", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000100,   32, "DO_IGNORE_ROT", 0 },
    { E_LION_MEMBER_FLAG    , 0x00004000,   32, "DO_PREFORM", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,   32, "DO_REPEAT", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,   32, "DYNAMIC_PLACEMENT_FLAG", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000040,   32, "ORIENT_TO_CAMERA_FLAG", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,   32, "DO_USE_MATRICES", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000080,   32, "DO_WORLD_ACC", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000200,   32, "DO_PHYSICS", 0 },
    { E_LION_MEMBER_FLAG    , 0x00008000,   32, "DISABLED_FLAG", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   20, "EMITTER_LIFE_BASE", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,   28, "EMITTER_LIFE_INFINITE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   24, "EMITTER_LIFE_VARIANCE", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,   36, "LODGROUP", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,    4, "PAUSE_TIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,    8, "PAUSE_TIME_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   12, "REPEAT_TIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   16, "REPEAT_TIME_VARIANCE", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,   40, "RENDERGROUP", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   56, "NAME", 0 },
    { E_LION_MEMBER_U32     , (U32)&gLionParticleShapeTokenTable,   44, "SHAPE", 0 },
    { E_LION_MEMBER_U32     , (U32)&gLionParticleCollisionTypeTokenTable,   48, "COLLISION_TYPE", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// LionParticleParser.cpp:237
static sLionMemberToken gLionParticleParserBehTokens[89] =
{
    { E_LION_MEMBER_FLAG    , 0x00000200,  708, "DO_BURST", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000100,  708, "DO_DRAG", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000800,  708, "DO_INHERITVEL", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000001,  708, "DO_ROTATE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000008,  708, "DO_REVERSE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,  708, "DO_RADIAL", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,  708, "DO_OFFSETROT", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000040,  708, "DO_ROTXYZ", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000080,  708, "DO_SIZEXYZ", 0 },
    { E_LION_MEMBER_FLAG    , 0x00001000,  708, "DO_CLONE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00002000,  708, "DO_WAVEALPHA", 0 },
    { E_LION_MEMBER_FLAG    , 0x00004000,  708, "DO_WAVERGB", 0 },
    { E_LION_MEMBER_FLAG    , 0x00008000,  708, "DO_WAVEX", 0 },
    { E_LION_MEMBER_FLAG    , 0x00010000,  708, "DO_WAVEY", 0 },
    { E_LION_MEMBER_FLAG    , 0x00020000,  708, "DO_WAVEZ", 0 },
    { E_LION_MEMBER_FLAG    , 0x00040000,  708, "DO_COLOURSTEP0", 0 },
    { E_LION_MEMBER_FLAG    , 0x00080000,  708, "DO_COLOURSTEP1", 0 },
    { E_LION_MEMBER_FLAG    , 0x00100000,  708, "DO_COLOURSTEP2", 0 },
    { E_LION_MEMBER_FLAG    , 0x00200000,  708, "DO_COLOURSTEP3", 0 },
    { E_LION_MEMBER_FLAG    , 0x00400000,  708, "DO_ENDON_SPRITE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00800000,  708, "DO_ENDON_ACTIVE", 0 },
    { E_LION_MEMBER_FLAG    , 0x01000000,  708, "DO_PROPORTIONAL", 0 },
    { E_LION_MEMBER_FLAG    , 0x02000000,  708, "DO_EMITTER_WEIGHTING", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,    0, "ACC_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   16, "ACC_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   32, "AXIS_BASE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1128, "END_ON_ALPHA_FADE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1132, "END_ON_SCALE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1136, "END_ON_START_ANGLE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1140, "END_ON_END_ANGLE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   48, "OFFSETROTXYZ_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   64, "OFFSETROTXYZ_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   80, "OFFSETROTXYZ_VEL_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,   96, "OFFSETROTXYZ_VEL_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  112, "OFFSETROTXYZ_ACC_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  128, "OFFSETROTXYZ_ACC_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  256, "POS_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  272, "POS_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  240, "PIVOT_POINT", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  288, "RING_RADIUS", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  144, "ROTXYZ_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  160, "ROTXYZ_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  176, "ROTXYZ_VEL_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  192, "ROTXYZ_VEL_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  208, "ROTXYZ_ACC_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  224, "ROTXYZ_ACC_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  304, "SIZEXYZ_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  320, "SIZEXYZ_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  336, "SIZEXYZ_VEL_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  352, "SIZEXYZ_VEL_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  368, "SIZEXYZ_ACC_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  384, "SIZEXYZ_ACC_VARIANCE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  400, "VEL_BASE", 0 },
    { E_LION_MEMBER_VECTOR  , 0x00000000,  416, "VEL_VARIANCE", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  544, "COLOUR0", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  548, "COLOUR1", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  552, "COLOUR2", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  556, "COLOUR3", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  560, "COLOUR_TIME0", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  564, "COLOUR_TIME1", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  568, "COLOUR_TIME2", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  572, "COLOUR_TIME3", 0 },
    { E_LION_MEMBER_U32     , (U32)&gLionParticleBehRgbaVarTokenTable,  612, "RGBA_VARIANCE_MODE", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  528, "RGBA0", 0 },
    { E_LION_MEMBER_COLOUR  , 0x00000000,  532, "RGBA1", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  632, "ALPHA_FADEIN", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  636, "ALPHA_FADEOUT", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  640, "CELL_SIZE", 0 },
    { E_LION_MEMBER_U32     , 0x00000000, 1152, "RIBBON_PARTICLE_COUNT", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  644, "CLONE_SCALEIN_TIME", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1156, "DRAG_FACTOR_VEL", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1160, "DRAG_FACTOR_ROT", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1164, "DRAG_FACTOR_SCALE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  648, "DRAG_FACTOR", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  652, "MASS", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  680, "EMISSION_RATE_BASE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  684, "EMISSION_RATE_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1168, "EMITTER_START_WEIGHT", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1172, "EMITTER_END_WEIGHT", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1176, "EMITTER_VEL_WEIGHT", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  704, "EMISSION_COUNT_CLAMP", 0 },
    { E_LION_MEMBER_U32     , 0x00000000, 1124, "EMISSION_CLAMP_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  688, "LIFE_BASE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  692, "LIFE_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  696, "RADIUS", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  700, "SCALE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1144, "TIME_SCALE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000, 1148, "TIME_SCALE_VARIANCE", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// LionParticleParser.cpp:352
static sLionMemberToken gLionParticleParserMatTokens[47] =
{
    { E_LION_MEMBER_U8      , (U32)&gLionParticleAlphaTestModeTokenTable,   59, "ALPHA_TEST_MODE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleBlendModeTokenTable,   58, "BLEND_MODE", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleZTestModeTokenTable,   61, "Z_TEST_MODE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000001,   36, "FLAG_MULTIFRAME", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000002,   36, "FLAG_INTERFRAMEBLEND", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000004,   36, "ALPHA_TEST_ENABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000010,   36, "Z_TEST_ENABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000020,   36, "Z_WRITE_ENABLE", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000080,   36, "FLAG_LAYERGROUP", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000100,   36, "FLAG_WRAP_U", 0 },
    { E_LION_MEMBER_FLAG    , 0x00000200,   36, "FLAG_WRAP_V", 0 },
    { E_LION_MEMBER_FLAG    , 0x00002000,   36, "DO_MESH0", 0 },
    { E_LION_MEMBER_FLAG    , 0x00004000,   36, "DO_MESH1", 0 },
    { E_LION_MEMBER_FLAG    , 0x00008000,   36, "DO_MESH2", 0 },
    { E_LION_MEMBER_FLAG    , 0x00010000,   36, "DO_MESH3", 0 },
    { E_LION_MEMBER_FLAG    , 0x00020000,   36, "DO_MESH4", 0 },
    { E_LION_MEMBER_S32     , 0x00000000,   44, "FRAME_BASE", 0 },
    { E_LION_MEMBER_S32     , 0x00000000,   48, "FRAME_VARIANCE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  156, "FPS", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  160, "FPS_VARIANCE", 0 },
    { E_LION_MEMBER_U8      , 0x00000000,   56, "XFRAMES", 0 },
    { E_LION_MEMBER_U8      , 0x00000000,   57, "YFRAMES", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,   72, "RIBBON_TEX_STRETCH", 0 },
    { E_LION_MEMBER_U8      , 0x00000000,   60, "ALPHA_TEST_VALUE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  140, "NORMAL_BLEND_VALUE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  144, "KEY_LIGHT_VALUE", 0 },
    { E_LION_MEMBER_F32     , 0x00000000,  148, "IBL_VALUE", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   96, "MESH0", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  100, "MESH1", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  104, "MESH2", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  108, "MESH3", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,  112, "MESH4", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  116, "MESH_PERCENT0", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  120, "MESH_PERCENT1", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  124, "MESH_PERCENT2", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  128, "MESH_PERCENT3", 0 },
    { E_LION_MEMBER_U32     , 0x00000000,  132, "MESH_PERCENT4", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   28, "MESH", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   16, "TEXTURE", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   32, "LAYERGROUPNAME", 0 },
    { E_LION_MEMBER_STRING  , 0x00000000,   24, "NORMAL_MAP", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleTexAnimOptionsTokenTable,   65, "TEX_ANIM_OPTIONS", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleShaderTokenTable,   66, "SHADER", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleNormalOptionTokenTable,   67, "NORMAL_OPTION", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleUVOptionTokenTable,   63, "U_COORD_OPTION", 0 },
    { E_LION_MEMBER_U8      , (U32)&gLionParticleUVOptionTokenTable,   64, "V_COORD_OPTION", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// LionParticleParser.cpp:426
static sLionMemberToken gLionParticleParserWaveTokens[14] =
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
    { E_LION_MEMBER_U32     , (U32)&gLionParticleWaveTypeTokenTable,    4, "TYPE", 0 },
    { E_LION_MEMBER_NONE, 0, 0, 0, 0 },
};

// LionParticleParser.cpp:446
cLionTokenTable gLionParticleParserDesTokenTable(gLionParticleParserDesTokens);
// LionParticleParser.cpp:447
cLionTokenTable gLionParticleParserBehTokenTable(gLionParticleParserBehTokens);
// LionParticleParser.cpp:448
cLionTokenTable gLionParticleParserMatTokenTable(gLionParticleParserMatTokens);
// LionParticleParser.cpp:449
cLionTokenTable gLionParticleParserWaveTokenTable(gLionParticleParserWaveTokens);

cLionParticleParser cLionParticleParser::mSingleton;   // LionParticleParser.cpp:26, ARTIST 0x83121C54.

// LionParticleParser.cpp:463 (PS3 0xD1D7BC lines :465 / :467 / :468)
void cLionParticleParser::AppInit(EA::Allocator::ITaggedAllocator* apAllocator)
{
    mpAllocator   = apAllocator;
    mAlphaReScale = 1.0f;
    mRGBReScale   = 1.0f;
}
