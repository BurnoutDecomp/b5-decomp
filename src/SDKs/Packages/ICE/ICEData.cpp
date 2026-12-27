// ============================================================================
// SDKs/Packages/ICE/ICEData.cpp
//
// The ICE camera-take runtime TU: the global element-description schema table +
// per-channel index records (InitICEDescriptions), the ICEElementDescription
// encode/decode/raw machinery, the ICEChannel interval queries, the ICETakeData
// size/serialisation helpers, and the live ICETake evaluation engine.
//
// Built against the FROZEN committed layouts in ICEData.hpp / ICEDataEnums.hpp /
// ICEPoint.hpp. The 24 function bodies are ASSEMBLED here in dependency
// order: the static schema globals (InitICEDescriptions group) come FIRST so the
// ICETakeData / ICETake bodies that read ICEElementDescriptions[] /
// gaICEElementChannels[] see their definitions, then ICEElementDescription,
// ICEChannel, ICETakeData, and ICETake.
//
// Dependency homes wired below are MINIMAL declaration-only slices (the per-TU
// `cl /c` gate does not link): ICEMath.hpp (Round/Clamp), ICEMemory.hpp (the ICE
// edit-buffer allocator + singleton), rw/core/stdc/stdc.h (MemClear/MemCopy), and
// CgsHeapMalloc.h (the edit-heap Free). See the FLAGs at each use site.
// ============================================================================

#include "SDKs/Packages/ICE/ICEData.hpp"          // pulls ICEDataEnums.hpp + ICEPoint.hpp
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h" // CGS_ASSERT
#include "SDKs/Packages/ICE/ICEMath.hpp"           // ICE::ICEMath::Round / Clamp (minimal slice)
#include "SDKs/Packages/ICE/ICEMemory.hpp"         // ICE::spICEMemory (ICE::ICEMemory*) / ICEMemory::GetMemory / mEditHeap
#include "rw/core/stdc/stdc.h"                      // rw::core::stdc::MemClear / MemCopy (minimal slice)
#include "SDKs/Packages/ICE/ICEFile.hpp"            // ICE::ICEFileHandler (ICETakeData::SaveData sink)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // [DIAG] CgsDev::Log::gpDebugPrint (key-bounds trace)

#include <cstring>                                  // memset (ICETakeData::Construct)
#include "types.hpp"                                  // uintptr_t (SetDataPointers alignment math)
#define CGS_ARTIST_FILE_ICEDATA_CPP "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp"
#define CGS_ARTIST_FILE_ICEDATA_HPP "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\ice\\ICEData.hpp"


// =============================================================================
// GROUP 1 -- the static element-description schema + per-channel index records +
// ICE::InitICEDescriptions.
//
// LAYOUT NOTES:
// InitICEDescriptions does NOT populate the element-description field immediates.
// The 48-entry table `ICEElementDescriptions` is a STATICALLY INITIALIZED .data
// array (88 bytes == 0x58 == frozen sizeof(ICEElementDescription)
// per entry); it is declared with the aggregate initializer below and
// the compiler emits it directly into .data. InitICEDescriptions only does runtime
// CHANNEL BOOKKEEPING: it (loop 1) seeds each of the 12 per-channel index records
// with its channel name + zeroed counts, then (loop 2) calls Prepare() on every
// element and files each element index into its channel's key-list (elements 0..27)
// or interval-list (elements 28..47).
//
// The full table -- tags, display names, ALL numeric fields, and the discreet token
// tables -- is reproduced from the .data image. Nothing here is a placeholder.
//
// eICE_NUM_ELEMENTS == 48: (a) the .data table spans 48 * 88 bytes, (b) loop 2's bound
// stops after 48 iterations, (c) matches ICETake's mValues[48].
//
// FLAG: mpTag/mpDisplayName/mpTokens are non-const char*/char** in the frozen header;
// the data is read-only .rodata at runtime, hence the const_cast<char*> wrappers. If
// the frozen header later moves to const char*, drop the casts.
//
// FLAG: mDefault/mMin/mMax use the ICEValue(f32) ctor for eICE_FLOAT/eICE_FIXED and
// the ICEValue(s32) ctor for eICE_INT/eICE_UINT/eICE_HASH so the raw 4 bytes match
// the .data image exactly (e.g. an eICE_UINT max of 100 is the integer 0x00000064).
// =============================================================================

namespace ICE
{

// eICE_NUM_ELEMENTS (48) and the extern ICEElementDescriptions[] declaration now
// live in ICEDataEnums.hpp so every ICE TU shares the one schema table.

// -----------------------------------------------------------------------------
// ICE_EPSILON -- the ICE package's shared float tolerance (ICEData.hpp:54 declares
// it extern; this is its definition).
//
// VALUE RECOVERED, not guessed: it is the X360 .rodata slot flt_8207AB94, which
// exactly six functions load. In two of them Hex-Rays folded the literal into the
// pseudocode -- ICE::Cubic1D::Update @0x8252CE70 (`if ( *(result + 36) <=
// 0.0000099999997 )`, and its asm loads flt_8207AB94 for that very compare at
// 0x8252CF24/0x8252CF2C) and ICEAuthor::JumpToNextKey @0x825381C0 -- so the slot's
// value prints as 0.0000099999997, i.e. the float nearest 1e-5 (0x3727C5AC).
// The other four users are the two epsilon guards in ICETake::GetSlope @0x825303C0,
// the `size > ICE_EPSILON` assert in the private ICETake::SetParameter @0x82530668
// (ICEData.cpp:2473), JumpToPreviousKey and ICEAuthor::DeleteTakeSegment.
// -----------------------------------------------------------------------------

// eICE_NUM_CHANNELS == 12 (see docs/ICEData.md ICEChannels). The 12 channel names, in
// channel order, seeded into the per-channel index records by InitICEDescriptions loop 1.
// (A .rodata string list.)
static const s32 eICE_NUM_CHANNELS = 12;
static const char* KAPC_ICE_CHANNEL_NAMES[eICE_NUM_CHANNELS] =
{
    "MAIN", "BLEND", "RAWFOCUS", "SHAKE", "TIME", "TAG",
    "OVERLAY", "LETTERBOX", "FADE", "POSTFX", "ASSEMBLY", "SHAKE_DATA"
};

// -----------------------------------------------------------------------------
// Discreet-value token tables (eICE_UINT elements): ICEBoolNames, ICESpaceNames, BlendCurveNames,
// InterpolationMethodNames, ICEShakeTypeNames and ICEFadeColorNames, declared in ICEDataEnums.hpp and defined in
// ICEDataEnums.cpp (their DWARF home).
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
// THE GLOBAL ELEMENT-DESCRIPTIONS TABLE (statically initialized).
// Field order matches the frozen ICEElementDescription:
//   mpTag, mpDisplayName, miChannelNumber, mDataType, miDataBits,
//   mDefault, mMin, mMax,
//   mfQuantSlotsLo, mfQuantRangeLo, mfQuantSlotsHi, mfQuantRangeHi,   (all 0 on disk --
//                                                                      Prepare() fills these)
//   miCubicLinear, miTangentScale, mInputType, miIncButton, miDecButton,
//   mfIncDecSpeed, mfIncDecAccel, mfIncDecDecel,
//   mpTokens, miTokens
// -----------------------------------------------------------------------------
ICEElementDescription ICEElementDescriptions[eICE_NUM_ELEMENTS] =
{
    // [0] EYE_X -- channel 0 (MAIN)
    { const_cast<char*>("EYE_X"), const_cast<char*>("Eye X"), 0, eICE_FLOAT, 32,
      ICEValue(0.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      28, 7, eICE_INPUT_ANALOG, 0, 0,
      0.0010000000474974513f, 0.0010000000474974513f, 0.0010000000474974513f,
      0, 0 },
    // [1] EYE_Y -- channel 0 (MAIN)
    { const_cast<char*>("EYE_Y"), const_cast<char*>("Eye Y"), 0, eICE_FLOAT, 32,
      ICEValue(5.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      28, 7, eICE_INPUT_ANALOG, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [2] EYE_Z -- channel 0 (MAIN)
    { const_cast<char*>("EYE_Z"), const_cast<char*>("Eye Z"), 0, eICE_FLOAT, 32,
      ICEValue(-8.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      28, 7, eICE_INPUT_ACCELERATED, 0, 0,
      0.0010000000474974513f, 0.0010000000474974513f, 0.0010000000474974513f,
      0, 0 },
    // [3] LOOK_X -- channel 0 (MAIN)
    { const_cast<char*>("LOOK_X"), const_cast<char*>("Look X"), 0, eICE_FLOAT, 32,
      ICEValue(0.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      29, 8, eICE_INPUT_ANALOG, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [4] LOOK_Y -- channel 0 (MAIN)
    { const_cast<char*>("LOOK_Y"), const_cast<char*>("Look Y"), 0, eICE_FLOAT, 32,
      ICEValue(0.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      29, 8, eICE_INPUT_ANALOG, 20, 18,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [5] LOOK_Z -- channel 0 (MAIN)
    { const_cast<char*>("LOOK_Z"), const_cast<char*>("Look Z"), 0, eICE_FLOAT, 32,
      ICEValue(0.0f), ICEValue(-100000.0f), ICEValue(100000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      29, 8, eICE_INPUT_ACCELERATED, 0, 0,
      2.0f, 0.10000000149011612f, 2.0f,
      0, 0 },
    // [6] DUTCH -- channel 0 (MAIN)
    { const_cast<char*>("DUTCH"), const_cast<char*>("Dutch"), 0, eICE_FIXED, 10,
      ICEValue(0.0f), ICEValue(-0.25f), ICEValue(0.25f),
      0.0f, 0.0f, 0.0f, 0.0f,
      28, 7, eICE_INPUT_ACCELERATED, 16, 14,
      0.10000000149011612f, 0.009999999776482582f, 0.10000000149011612f,
      0, 0 },
    // [7] TANGENT_EYE -- channel 0 (MAIN)
    { const_cast<char*>("TANGENT_EYE"), const_cast<char*>("Tangent Eye"), 0, eICE_FIXED, 6,
      ICEValue(1.0f), ICEValue(0.0f), ICEValue(8.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ANALOG, -1, -1,
      2.0f, 1.0f, 1.0f,
      0, 0 },
    // [8] TANGENT_LOOK -- channel 0 (MAIN)
    { const_cast<char*>("TANGENT_LOOK"), const_cast<char*>("Tangent Look"), 0, eICE_FIXED, 6,
      ICEValue(1.0f), ICEValue(0.0f), ICEValue(8.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ANALOG, -1, -1,
      2.0f, 1.0f, 1.0f,
      0, 0 },
    // [9] LENS_LENGTH -- channel 0 (MAIN)
    { const_cast<char*>("LENS_LENGTH"), const_cast<char*>("Lens Length"), 0, eICE_FIXED, 9,
      ICEValue(24.0f), ICEValue(5.0f), ICEValue(500.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      28, 7, eICE_INPUT_ANALOG, 10, 12,
      15.0f, 5.0f, 30.0f,
      0, 0 },
    // [10] CAMERA_BLEND_AMOUNT -- channel 1 (BLEND)
    { const_cast<char*>("CAMERA_BLEND_AMOUNT"), const_cast<char*>("Camera Blend Amount"), 1, eICE_UINT, 7,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)100),
      0.0f, 0.0f, 0.0f, 0.0f,
      -2, -1, eICE_INPUT_DISCREET, 36, 35,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [11] CAMERA_LAG_AMOUNT -- channel 1 (BLEND)
    { const_cast<char*>("CAMERA_LAG_AMOUNT"), const_cast<char*>("Camera Lag Amount"), 1, eICE_UINT, 7,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)100),
      0.0f, 0.0f, 0.0f, 0.0f,
      -2, -1, eICE_INPUT_DISCREET, 32, 31,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [12] NEAR_FOCUS -- channel 2 (RAWFOCUS)
    { const_cast<char*>("NEAR_FOCUS"), const_cast<char*>("Near Focus"), 2, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(10000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      38, 16, eICE_INPUT_ACCELERATED, 32, 31,
      20.0f, 1.0f, 50.0f,
      0, 0 },
    // [13] FAR_FOCUS -- channel 2 (RAWFOCUS)
    { const_cast<char*>("FAR_FOCUS"), const_cast<char*>("Far Focus"), 2, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(10000.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      38, 16, eICE_INPUT_ACCELERATED, 36, 35,
      20.0f, 1.0f, 50.0f,
      0, 0 },
    // [14] BLUR_FALLOFF -- channel 2 (RAWFOCUS)
    { const_cast<char*>("BLUR_FALLOFF"), const_cast<char*>("Blur Falloff"), 2, eICE_FIXED, 7,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      38, 16, eICE_INPUT_ACCELERATED, 12, 10,
      0.20000000298023224f, 0.019999999552965164f, 0.20000000298023224f,
      0, 0 },
    // [15] BLUR_INTENSITY -- channel 2 (RAWFOCUS)
    { const_cast<char*>("BLUR_INTENSITY"), const_cast<char*>("Blur Intensity"), 2, eICE_FIXED, 7,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      38, 16, eICE_INPUT_ACCELERATED, 16, 14,
      0.20000000298023224f, 0.019999999552965164f, 0.20000000298023224f,
      0, 0 },
    // [16] TANGENT_RAWFOCUS -- channel 2 (RAWFOCUS)
    { const_cast<char*>("TANGENT_RAWFOCUS"), const_cast<char*>("Tangent Focus"), 2, eICE_FIXED, 6,
      ICEValue(1.0f), ICEValue(0.0f), ICEValue(8.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ANALOG, -1, -1,
      2.0f, 1.0f, 1.0f,
      0, 0 },
    // [17] SHAKE_AMPLITUDE -- channel 3 (SHAKE)
    { const_cast<char*>("SHAKE_AMPLITUDE"), const_cast<char*>("Shake Amplitude"), 3, eICE_FIXED, 7,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 32, 31,
      0.20000000298023224f, 0.05000000074505806f, 0.20000000298023224f,
      0, 0 },
    // [18] SHAKE_FREQUENCY -- channel 3 (SHAKE)
    { const_cast<char*>("SHAKE_FREQUENCY"), const_cast<char*>("Shake Frequency"), 3, eICE_FIXED, 7,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 36, 35,
      0.20000000298023224f, 0.05000000074505806f, 0.20000000298023224f,
      0, 0 },
    // [19] TIME_SCALE -- channel 4 (TIME)
    { const_cast<char*>("TIME_SCALE"), const_cast<char*>("Time Scale"), 4, eICE_UINT, 7,
      ICEValue((s32)100), ICEValue((s32)0), ICEValue((s32)100),
      0.0f, 0.0f, 0.0f, 0.0f,
      -2, -1, eICE_INPUT_DISCREET, 36, 35,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [20] LETTERBOX -- channel 7 (LETTERBOX)
    { const_cast<char*>("LETTERBOX"), const_cast<char*>("Letterbox"), 7, eICE_UINT, 7,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)100),
      0.0f, 0.0f, 0.0f, 0.0f,
      -2, -1, eICE_INPUT_DISCREET, 36, 35,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [21] FADE -- channel 8 (FADE)
    { const_cast<char*>("FADE"), const_cast<char*>("Fade"), 8, eICE_UINT, 7,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)100),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_DISCREET, 36, 35,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [22] SHAKE_QUAT_X -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_QUAT_X"), const_cast<char*>("SHAKE_QUAT_X"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [23] SHAKE_QUAT_Y -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_QUAT_Y"), const_cast<char*>("SHAKE_QUAT_Y"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [24] SHAKE_QUAT_Z -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_QUAT_Z"), const_cast<char*>("SHAKE_QUAT_Z"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [25] SHAKE_POS_X -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_POS_X"), const_cast<char*>("SHAKE_POS_X"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [26] SHAKE_POS_Y -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_POS_Y"), const_cast<char*>("SHAKE_POS_Y"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [27] SHAKE_POS_Z -- channel 11 (SHAKE_DATA)
    { const_cast<char*>("SHAKE_POS_Z"), const_cast<char*>("SHAKE_POS_Z"), 11, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(-1.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ACCELERATED, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // --- elements 28..47 are "interval" descriptions (filed into the channel's
    //     interval-list by loop 2's i >= 28 branch) ---
    // [28] CUBIC_EYE -- channel 0 (MAIN)
    { const_cast<char*>("CUBIC_EYE"), const_cast<char*>("Cubic Eye"), 0, eICE_UINT, 1,
      ICEValue((s32)1), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [29] CUBIC_LOOK -- channel 0 (MAIN)
    { const_cast<char*>("CUBIC_LOOK"), const_cast<char*>("Cubic Look"), 0, eICE_UINT, 1,
      ICEValue((s32)1), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [30] SPACE_EYE -- channel 0 (MAIN)
    { const_cast<char*>("SPACE_EYE"), const_cast<char*>("Eye Space"), 0, eICE_UINT, 4,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)14),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICESpaceNames, 14 },
    // [31] SPACE_LOOK -- channel 0 (MAIN)
    { const_cast<char*>("SPACE_LOOK"), const_cast<char*>("Look Space"), 0, eICE_UINT, 4,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)14),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICESpaceNames, 14 },
    // [32] AVATAR_EYE -- channel 0 (MAIN)
    { const_cast<char*>("AVATAR_EYE"), const_cast<char*>("Avatar Eye"), 0, eICE_UINT, 5,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)31),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [33] AVATAR_LOOK -- channel 0 (MAIN)
    { const_cast<char*>("AVATAR_LOOK"), const_cast<char*>("Avatar Look"), 0, eICE_UINT, 5,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)31),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [34] CONSTRAIN_TO_CARS -- channel 0 (MAIN)
    { const_cast<char*>("CONSTRAIN_TO_CARS"), const_cast<char*>("Constrain to Cars"), 0, eICE_UINT, 1,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [35] CONSTRAIN_TO_WORLD -- channel 0 (MAIN)
    { const_cast<char*>("CONSTRAIN_TO_WORLD"), const_cast<char*>("Constrain to World"), 0, eICE_UINT, 1,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [36] BLEND_CURVE -- channel 1 (BLEND)
    { const_cast<char*>("BLEND_CURVE"), const_cast<char*>("Blend Curve"), 1, eICE_UINT, 3,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)4),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      BlendCurveNames, 4 },
    // [37] INTERPOLATE_TYPE -- channel 1 (BLEND)
    { const_cast<char*>("INTERPOLATE_TYPE"), const_cast<char*>("Interpolate Type"), 1, eICE_UINT, 2,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)2),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      InterpolationMethodNames, 2 },
    // [38] CUBIC_RAWFOCUS -- channel 2 (RAWFOCUS)
    { const_cast<char*>("CUBIC_RAWFOCUS"), const_cast<char*>("Cubic Focus"), 2, eICE_UINT, 1,
      ICEValue((s32)1), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [39] RAWFOCUS_OVERRIDE -- channel 2 (RAWFOCUS)
    { const_cast<char*>("RAWFOCUS_OVERRIDE"), const_cast<char*>("Override"), 2, eICE_UINT, 1,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 },
    // [40] SHAKE_TYPE -- channel 3 (SHAKE).  FLAG: display name is literally "Shack Type"
    //      in the shipped .data (a source typo); preserved verbatim.
    { const_cast<char*>("SHAKE_TYPE"), const_cast<char*>("Shack Type"), 3, eICE_UINT, 5,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)6),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEShakeTypeNames, 6 },
    // [41] EVENT_TAG -- channel 5 (TAG).  eICE_HASH max == 0xFFFFFFFF.
    { const_cast<char*>("EVENT_TAG"), const_cast<char*>("Event Tag"), 5, eICE_HASH, 32,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)-1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [42] OVERLAY -- channel 6 (OVERLAY)
    { const_cast<char*>("OVERLAY"), const_cast<char*>("Overlay"), 6, eICE_UINT, 4,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)15),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [43] FADE_TO_COLOR -- channel 8 (FADE)
    { const_cast<char*>("FADE_TO_COLOR"), const_cast<char*>("Fade to"), 8, eICE_UINT, 3,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)5),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEFadeColorNames, 5 },
    // [44] POSTFX_HOOK -- channel 9 (POSTFX).  eICE_UINT max == 0xFFFFFFFF.
    { const_cast<char*>("POSTFX_HOOK"), const_cast<char*>("PostFX Hook"), 9, eICE_UINT, 32,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)-1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      0, 0 },
    // [45] TAKE_START -- channel 10 (ASSEMBLY)
    { const_cast<char*>("TAKE_START"), const_cast<char*>("Take Start"), 10, eICE_FIXED, 16,
      ICEValue(0.0f), ICEValue(0.0f), ICEValue(1.0f),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ANALOG, 0, 0,
      1.0f, 1.0f, -1.0f,
      0, 0 },
    // [46] TAKE_NUMBER -- channel 10 (ASSEMBLY).  eICE_UINT max == 0xFFFFFFFF.
    { const_cast<char*>("TAKE_NUMBER"), const_cast<char*>("Take Number"), 10, eICE_UINT, 32,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)-1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_ANALOG, 0, 0,
      1.0f, 1.0f, -1.0f,
      0, 0 },
    // [47] CONTAINS_SUBTAKE -- channel 10 (ASSEMBLY)
    { const_cast<char*>("CONTAINS_SUBTAKE"), const_cast<char*>("Contains Subtake"), 10, eICE_UINT, 1,
      ICEValue((s32)0), ICEValue((s32)0), ICEValue((s32)1),
      0.0f, 0.0f, 0.0f, 0.0f,
      -1, -1, eICE_INPUT_BOOL, 0, 0,
      1.0f, 1.0f, 1.0f,
      ICEBoolNames, 2 }
};

// -----------------------------------------------------------------------------
// Named slots into the two tables above, used by the public ICETake::SetParameter
// (which reaches them as raw mValues[] byte offsets in the asm). Each name is read
// straight off the table entry at that index -- nothing is inferred.
//   channel 10 == "ASSEMBLY" in KAPC_ICE_CHANNEL_NAMES
//   [17] SHAKE_AMPLITUDE / [18] SHAKE_FREQUENCY   (channel 3, SHAKE)
//   [45] TAKE_START / [46] TAKE_NUMBER / [47] CONTAINS_SUBTAKE   (channel 10)
// -----------------------------------------------------------------------------
static const s32 KI_ICE_ELEMENT_SHAKE_AMPLITUDE      = 17;
static const s32 KI_ICE_ELEMENT_SHAKE_FREQUENCY      = 18;

// -----------------------------------------------------------------------------
// Per-channel element-index records (a global, 12 * 204 bytes).
// InitICEDescriptions seeds these from the table above so the take-evaluation code can,
// for a given channel, walk just the elements that belong to it -- split into the
// "key" elements (description index < 28) and "interval" elements (index >= 28).
//
// Layout proven from InitICEDescriptions field offsets (+0x00/+0x04/+0x08/+0x78/+0x7C)
// and ICETake::SetParameter's reads of the same global:
//   sizeof == 204 == 4 + 4 + 28*4 + 4 + 20*4.
//
// FLAG: ICEElementChannel/gaICEElementChannels modeled here; move to its real home +
// grow when that TU lands. This struct + global is a SEPARATE, not-yet-reconstructed
// global (shared with the ICETake evaluation TUs); modelled here only so
// InitICEDescriptions + ICETake::SetParameter compile against one definition. When its
// real home/name surfaces, MOVE this there and GROW that header (do NOT keep a fork).
// -----------------------------------------------------------------------------
ICEElementChannel gaICEElementChannels[eICE_NUM_CHANNELS];

// -----------------------------------------------------------------------------
// ICE::InitICEDescriptions
//
// Runtime initializer for the ICE element-description system. Does NOT build the
// description table (that is statically initialized above) -- it builds the per-channel
// index records: clears each channel record and sets its name (loop 1), then runs
// Prepare() on every element and files each element index into its channel's key- or
// interval-list (loop 2).
//
// Prepare is logically void (the frozen header declares it void) and its return value
// is never used (the sole caller BrnDirector::ICEWrapper::Prepare ignores it), so this
// is implemented as void.
// -----------------------------------------------------------------------------
void InitICEDescriptions()
{
    // Name the channels and empty their element lists.
    for (s32 i = 0; i < eICE_NUM_CHANNELS; ++i)
    {
        gaICEElementChannels[i].mpName = KAPC_ICE_CHANNEL_NAMES[i];
        gaICEElementChannels[i].miNumIntervalElements = 0;
        gaICEElementChannels[i].miNumKeyElements = 0;
    }

    // Prepare every element and file it under its channel: the first 28 are key elements, the rest interval elements.
    for (s32 liLoop = 0; liLoop < eICE_NUM_ELEMENTS; ++liLoop)
    {
        ICEElementDescriptions[liLoop].Prepare();
        s32 liChannelNumber = ICEElementDescriptions[liLoop].miChannelNumber;
        ICEElementChannel& lDescription = gaICEElementChannels[liChannelNumber];
        if (liLoop < 28)
            lDescription.maiKeyElements[lDescription.miNumKeyElements++] = liLoop;
        else
            lDescription.maiIntervalElements[lDescription.miNumIntervalElements++] = liLoop;
    }
}

} // namespace ICE


// =============================================================================
// GROUP 2 -- ICE::ICEElementDescription bodies (7): Encode, Decode, GetRawInt,
// SetRawInt, GetValue, SetValue, Prepare.
//
// Reconstructed against the frozen layout in SDKs/Packages/ICE/ICEDataEnums.hpp.
// The eICE_FIXED quantization in Encode/Decode and the slot/range precompute in
// Prepare match docs/ICEData.md; GetRawInt/SetRawInt are big-endian bit-stream
// read/write.
// =============================================================================

namespace ICE
{

// ---------------------------------------------------------------------------
// Encode -- the eICE_FIXED quantiser: the inverse of Decode. Clamp the float into
// [mMin, mMax], take its offset from mDefault, map that offset to a slot index (the
// hi range for non-negative offsets, the lo range otherwise) biased by
// mfQuantSlotsLo, and round the slot to the nearest integer.
//   clamped = Clamp(value, mMin, mMax);
//   offset  = clamped - mDefault;
//   slot    = (offset >= 0) ? mfQuantSlotsHi * offset / mfQuantRangeHi + mfQuantSlotsLo
//                           : mfQuantSlotsLo * offset / mfQuantRangeLo + mfQuantSlotsLo;
//   return round-to-nearest(slot);
// (mDefault @+0x14, mMin @+0x18, mMax @+0x1C, mfQuantSlotsLo @+0x20,
//  mfQuantRangeLo @+0x24, mfQuantSlotsHi @+0x28, mfQuantRangeHi @+0x2C.) The round
// is done inline: truncate toward zero, then bias the truncation down to a floor and
// add one when the fractional part is >= 0.5 -- ICEMath::RoundFloatToInt (header-inline, ICEMath.hpp:274).
// ---------------------------------------------------------------------------
u32 ICEElementDescription::Encode(f32 lfValue) const
{
    const f32 lfVal = ICEMath::Clamp(lfValue, mMin.GetFloat(), mMax.GetFloat()) - mDefault.GetFloat();

    if (lfVal < 0.0f)
        return ICEMath::RoundFloatToInt((mfQuantSlotsLo * lfVal) / mfQuantRangeLo + mfQuantSlotsLo);
    return ICEMath::RoundFloatToInt((mfQuantSlotsHi * lfVal) / mfQuantRangeHi + mfQuantSlotsLo);
}

// ---------------------------------------------------------------------------
// Decode. The eICE_FIXED dequantiser: map a quantised integer slot
// back to a float using the precomputed (Prepare'd) lo/hi slot counts and value
// spans. Matches docs/ICEData.md eICE_FIXED:
//   result = mDefault;
//   if ((value - quantSlotsLo) >= 0) result += quantRangeHi*(value-quantSlotsLo)/quantSlotsHi;
//   else                             result += quantRangeLo*(value-quantSlotsLo)/quantSlotsLo;
// where mfQuantSlotsLo=value@+0x20, mfQuantRangeLo=+0x24, mfQuantSlotsHi=+0x28,
// mfQuantRangeHi=+0x2C, mDefault=+0x14. The slot index is converted as a signed
// int to f32 (sign-extend to 64-bit, then integer-to-float).
// ---------------------------------------------------------------------------
f32 ICEElementDescription::Decode(u32 luEncoded) const
{
    // ARTIST 0x8252BCE8 converts the stored slot as a signed 32-bit word.
    const f32 lfSlot = static_cast<f32>(static_cast<s32>(luEncoded));
    const f32 lfSlotsLo = mfQuantSlotsLo;
    const f32 lfOffset = lfSlot - lfSlotsLo;

    // Select the scaling interval by the offset from the default slot.
    if (lfOffset < 0.0f)
    {
        const f32 lfScaledLo = mfQuantRangeLo * lfOffset;
        return lfScaledLo / lfSlotsLo + mDefault.GetFloat();
    }

    // Zero offset uses the upper interval, as in the original branch.
    const f32 lfScaledHi = mfQuantRangeHi * lfOffset;
    return lfScaledHi / mfQuantSlotsHi + mDefault.GetFloat();
}

// ---------------------------------------------------------------------------
// GetRawInt. Read one element's miDataBits-wide value out of the
// packed element-data buffer as a big-endian bit field. liIndex selects the
// (liIndex)th value of width miDataBits within lpElementData. Returns the raw,
// right-justified bits (no sign extension -- that is done by the caller for
// eICE_INT). docs: "All values are big endian except eICE_FLOAT".
// ---------------------------------------------------------------------------
u32 ICEElementDescription::GetRawInt(u8* lpElementData, s32 liIndex) const
{
    // ARTIST 0x8252BD60 builds the unshifted mask in a 64-bit register.
    // Visit the last touched byte first, then move toward higher-significance bytes.
    const s32 liBitSize = miDataBits;
    const s32 liBitStart = liBitSize * liIndex;
    const s32 liBitEnd = liBitStart + liBitSize;

    const u64 lu64Mask = (u64(1) << liBitSize) - 1;
    const s32 liByteEnd = (liBitEnd + 7) >> 3;
    const s32 liByteStart = liBitStart >> 3;
    const s32 liByteCount = liByteEnd - liByteStart;

    s32 liShift = (liByteEnd << 3) - liBitEnd;
    u8* const lpData = lpElementData + liByteStart;
    s32 liByte = liByteCount - 1;
    u32 luValue = 0;
    u64 lu64Window = lu64Mask << liShift;

    if (liByte >= 0)
    {
        do
        {
            u32 luPart = lpData[liByte] & static_cast<u32>(lu64Window);
            if (liShift > 0)
            {
                luPart >>= liShift;
            }
            else if (liShift < 0)
            {
                luPart <<= -liShift;
            }
            --liByte;
            liShift -= 8;
            luValue |= luPart;
            lu64Window >>= 8;
        }
        while (liByte >= 0);
    }
    return luValue;
}

// ---------------------------------------------------------------------------
// SetRawInt. The inverse of GetRawInt: store luValue as a
// big-endian miDataBits-wide field into lpElementData at slot liIndex, preserving
// the surrounding bits. The shift amount here is liShiftLeft (positive) where
// GetRawInt's liShiftRight could go negative; same byte span.
// ---------------------------------------------------------------------------
void ICEElementDescription::SetRawInt(u8* lpElementData, s32 liIndex, u32 luValue) const
{
    // ARTIST 0x8252BE28 aligns the field mask and payload to the last byte.
    // The complemented mask preserves the bits outside the field as each byte is updated.
    const s32 liBitSize = miDataBits;
    const s32 liBitStart = liBitSize * liIndex;
    const s32 liBitEnd = liBitStart + liBitSize;

    const u64 lu64Mask = (u64(1) << liBitSize) - 1;
    const s32 liByteEnd = (liBitEnd + 7) >> 3;
    const s32 liByteStart = liBitStart >> 3;
    const s32 liByteCount = liByteEnd - liByteStart;

    s32 liShift = (liByteEnd << 3) - liBitEnd;
    u8* const lpData = lpElementData + liByteStart;
    s32 liByte = liByteCount - 1;

    // Align the payload and the keep mask to the same byte boundary.
    u64 lu64Keep = ~(lu64Mask << liShift);
    u64 lu64Window = static_cast<u64>(luValue) << liShift;

    for (; liByte >= 0; --liByte)
    {
        // Each write uses the low eight bits of the shifted windows.
        u8 lu8Cleared = static_cast<u8>(lu64Keep & static_cast<u64>(lpData[liByte]));
        lpData[liByte] = static_cast<u8>(lu8Cleared | static_cast<u8>(lu64Window));

        lu64Window >>= 8;
        lu64Keep >>= 8;
    }
}

// ---------------------------------------------------------------------------
// GetValue. Read+interpret one element's value from the packed
// element-data buffer, dispatching on mDataType:
//   eICE_INT (0)   : sign-extend the miDataBits raw int into 32 bits.
//   eICE_UINT (1)  : raw bits (token index; the token table indirection is done
//                    by a higher layer -- this returns the raw int).
//   eICE_HASH (2)  : raw bits as an unsigned int.
//   eICE_FIXED (3) : Decode() the raw slot to a float.
//   eICE_FLOAT (4) : reinterpret the 32-bit native-endian word as IEEE float.
//   default        : mDefault (returned as the raw int word).
// liIndex is the value index within lpElementData. (lpElementData is u8* for the
// bit-stream cases; the eICE_FLOAT path indexes it as a 32-bit word array.)
// ---------------------------------------------------------------------------
ICEValue ICEElementDescription::GetValue(u8* lpElementData, s32 liIndex) const
{
    switch (mDataType)
    {
        case eICE_INT:
        {
            // Sign-extend the miDataBits-wide field: shift up to the top then
            // arithmetic-shift back down.
            s32 liShift = 32 - miDataBits;
            s32 liRaw   = ((s32)GetRawInt(lpElementData, liIndex) << liShift) >> liShift;
            return ICEValue(liRaw);
        }

        case eICE_UINT:
        case eICE_HASH:
        {
            return ICEValue(GetRawInt(lpElementData, liIndex));
        }

        case eICE_FIXED:
        {
            u32 luRaw = GetRawInt(lpElementData, liIndex);
            return ICEValue(Decode(luRaw));
        }

        case eICE_FLOAT:
        {
            // Native-endian 32-bit IEEE float (docs: eICE_FLOAT is native endian).
            const f32* lpFloatData = reinterpret_cast<const f32*>(lpElementData);
            return ICEValue(lpFloatData[liIndex]);
        }

        default:
        {
            return mDefault;
        }
    }
}

// ---------------------------------------------------------------------------
// SetValue. Write one element's value into the packed element-data
// buffer, dispatching on mDataType:
//   eICE_INT / eICE_UINT / eICE_HASH (0,1,2): store the raw int bits directly.
//   eICE_FIXED (3) : Encode() the float to a quantised slot, then store the bits.
//   eICE_FLOAT (4) : store the float word natively.
//   default        : no-op.
// The int/float is read through the ICEValue argument (lrValue): the int
// cases pass lrValue.GetSignedInt() to SetRawInt; the float cases read
// lrValue.GetFloat(). The eICE_FIXED branch calls Encode (GROUP 2 above).
// ---------------------------------------------------------------------------
void ICEElementDescription::SetValue(u8* lpData, s32 liIndex, const ICEValue& lValue) const
{
    switch (mDataType)
    {
        case eICE_INT:
        case eICE_UINT:
        case eICE_HASH:
        {
            SetRawInt(lpData, liIndex, lValue.GetUnsignedInt());
            break;
        }

        case eICE_FIXED:
        {
            u32 luEncoded = Encode(lValue.GetFloat());
            SetRawInt(lpData, liIndex, luEncoded);
            break;
        }

        case eICE_FLOAT:
        {
            // DWARF ICEData.cpp:289 lists this one local.
            f32* lpFloatData = (f32*)lpData;
            lpFloatData[liIndex] = lValue.GetFloat();
            break;
        }

        default:
            break;
    }
}

// ---------------------------------------------------------------------------
// Prepare. Validate the description and precompute the eICE_FIXED
// quantisation slot/range fields. The four quant fields are zeroed up front, then
// (for eICE_FIXED) filled per docs/ICEData.md:
//   quantRangeLo = mDefault - mMin;          (mfQuantRangeLo @+0x24)
//   quantRangeHi = mMax - mDefault;          (mfQuantRangeHi @+0x2C)
//   maxValue     = (1 << miDataBits) - 1;
//   quantSlotsHi = Round(quantRangeHi * maxValue / (mMax - mMin));  (mfQuantSlotsHi @+0x28)
//   quantSlotsLo = maxValue - quantSlotsHi;                          (mfQuantSlotsLo @+0x20)
// eICE_FLOAT forces miDataBits = 32. eICE_INT is asserted "not to be trusted".
// (CGS_ASSERT used; ICE::ICEMath::Round is declared in ICEMath.hpp.)
// ---------------------------------------------------------------------------
void ICEElementDescription::Prepare()
{
    CGS_ASSERT_AT(mDataType < eICE_NUM_DATA_TYPES, "mDataType < eICE_NUM_DATA_TYPES", CGS_ARTIST_FILE_ICEDATA_CPP, 107);
    CGS_ASSERT_AT(mInputType < eICE_NUM_INPUT_TYPES, "mInputType < eICE_NUM_INPUT_TYPES", CGS_ARTIST_FILE_ICEDATA_CPP, 108);
    CGS_ASSERT_AT(miChannelNumber < eICE_NUM_CHANNELS, "miChannelNumber < eICE_NUM_CHANNELS", CGS_ARTIST_FILE_ICEDATA_CPP, 109);

    // miDataBits must already equal Clamp(miDataBits, 1, 32) (DWARF ICEData.cpp:105 lists ICEMath::Clamp as its first call).
    CGS_ASSERT_AT(miDataBits == ICEMath::Clamp(miDataBits, 1, 32), "miDataBits == ICEMath::Clamp( miDataBits, 1, 32)", CGS_ARTIST_FILE_ICEDATA_CPP, 110);


    // The cubic-linear / tangent-scale element indices must point at descriptions
    // in this element's own channel. ICEElementDescriptions[] is the global element
    // table (indexed by element number; entry stride is the description size). It is
    // owned by this TU (the GROUP 1 global above).
    //
    // ⚠️⚠️ THE GUARD IS UNSIGNED, AND IT MATTERS. It used to be spelled `miCubicLinear <=
    // 0x2F` on an s32 -- a SIGNED test -- and 32 of the 48 table rows carry the "no such
    // element" sentinel -1 in both slots. Signed, -1 passes the guard, the inner
    // `< eICE_NUM_ELEMENTS` tripwire also passes (-1 < 48), and the line below then evaluates
    // ICEElementDescriptions[-1]: an OUT-OF-BOUNDS READ 88 bytes before the table, whose
    // garbage never matches miChannelNumber, so the assert fires for every sentinel row.
    // MEASURED the first time this function ever ran on PC: 78 + 78 asserts in one boot.
    //
    // The console's own test @0x8252EEF0 is the `subfic/subfe/addi` carry idiom over the
    // value the preceding `lwz` ZERO-EXTENDED into a 64-bit register -- i.e. exactly
    // `(u32)miCubicLinear <= 0x2Fu`, which -1 (0xFFFFFFFF) fails, so the console skips both
    // checks for a sentinel row. Reproduced as the unsigned compare it is. The INNER tripwire
    // stays SIGNED (`cmpwi r11, 0x30` / `blt` at 0x8252EF14): the two comparisons genuinely
    // differ in signedness, which is why the outer one reads like a duplicate of the inner one
    // and is not.
    if (IsElementValid(miCubicLinear))
    {
        CGS_ASSERT_AT(miCubicLinear < eICE_NUM_ELEMENTS, "this->miCubicLinear < eICE_NUM_ELEMENTS", CGS_ARTIST_FILE_ICEDATA_CPP, 114);
        CGS_ASSERT_AT(miChannelNumber == ICEElementDescriptions[miCubicLinear].miChannelNumber,
                   "this->miChannelNumber == ICE::ICEElementDescriptions[ miCubicLinear].miChannelNumber", CGS_ARTIST_FILE_ICEDATA_CPP, 115);
    }
    if (IsElementValid(miTangentScale))


    {
        CGS_ASSERT_AT(miTangentScale < eICE_NUM_ELEMENTS, "miTangentScale < eICE_NUM_ELEMENTS", CGS_ARTIST_FILE_ICEDATA_CPP, 120);
        CGS_ASSERT_AT(miChannelNumber == ICEElementDescriptions[miTangentScale].miChannelNumber,
                   "miChannelNumber == ICE::ICEElementDescriptions[ miTangentScale].miChannelNumber", CGS_ARTIST_FILE_ICEDATA_CPP, 121);
    }

    // Zero the precomputed quantisation fields (only eICE_FIXED fills them).
    mfQuantRangeLo = 0.0f;
    mfQuantRangeHi = 0.0f;
    mfQuantSlotsLo = 0.0f;
    mfQuantSlotsHi = 0.0f;

    switch (mDataType)
    {
        case eICE_FLOAT:
        {
            CGS_ASSERT_AT(mMax.GetFloat() >= mMin.GetFloat(), "mMax.GetFloat() >= mMin.GetFloat()", CGS_ARTIST_FILE_ICEDATA_CPP, 133);
            miDataBits = 32;
            break;
        }

        case eICE_FIXED:
        {
            f32 lfMin     = mMin.GetFloat();
            f32 lfMax     = mMax.GetFloat();
            f32 lfDefault = mDefault.GetFloat();

            CGS_ASSERT_AT(lfMax > lfMin, "lfMax > lfMin", CGS_ARTIST_FILE_ICEDATA_CPP, 144);
            // Default must already be clamped into [lfMin, lfMax].
            CGS_ASSERT_AT(lfDefault == ICEMath::Clamp(lfDefault, lfMin, lfMax),
                       "lfDefault == ICEMath::Clamp( lfDefault, lfMin, lfMax)", CGS_ARTIST_FILE_ICEDATA_CPP, 145);

            // ARTIST keeps lfSlotsTotal in f31 across the ICEMath::Round call (frsp f31,f12 at 0x8252F114): Round is
            // header-defined (ICEMath.hpp:273), so the call has no usable register footprint.
            f32 lfSlotsTotal = ICEMath::IntToFloat(((s32)1 << miDataBits) - 1); // DWARF ICEData.cpp:150


            mfQuantRangeLo = lfDefault - lfMin;   // @+0x24
            mfQuantRangeHi = lfMax - lfDefault;   // @+0x2C

            mfQuantSlotsHi = ICEMath::Round((mfQuantRangeHi * lfSlotsTotal) / (lfMax - lfMin)); // @+0x28
            mfQuantSlotsLo = lfSlotsTotal - mfQuantSlotsHi;  // @+0x20
            break;
        }

        case eICE_INT:
        {
            CGS_FAIL_AT(
                       "Hopefully we'll never see this, because eICE_INT is not to be trusted - JonE", CGS_ARTIST_FILE_ICEDATA_CPP, 159);
            s32 lfMin = 1 << (miDataBits - 1); // DWARF ICEData.cpp:161 (an int32_t named lfMin)
            CGS_ASSERT_AT(mMax.GetSignedInt() <= ~lfMin, "mMax.GetSignedInt() <= ~lfMin", CGS_ARTIST_FILE_ICEDATA_CPP, 162);
            CGS_ASSERT_AT(mMin.GetSignedInt() >= lfMin, "mMin.GetSignedInt() >= lfMin", CGS_ARTIST_FILE_ICEDATA_CPP, 163);
            break;
        }

        case eICE_UINT:
        case eICE_HASH:
        {
            u32 lfMax = 0xFFFFFFFFu >> (32 - miDataBits); // DWARF ICEData.cpp:172 (a uint32_t named lfMax)
            CGS_ASSERT_AT(mMax.GetUnsignedInt() <= lfMax, "mMax.GetUnsignedInt() <= lfMax", CGS_ARTIST_FILE_ICEDATA_CPP, 173);

            break;
        }

        default:
            break;
    }
}

} // namespace ICE


// =============================================================================
// GROUP 3 -- ICE::ICEChannel bodies (5): GetIntervalParameter, GetIntervalBracket,
// GetIntervalSize, IsHardCut, SetParameter.
//
// Frozen layout (ICEDataEnums.hpp): ICEChannel { u16 mu16Keys @0; u16 mu16Intervals @2;
//   u16 mu16CurrentInterval @4; u16* mpKeyIndices @8; ICEParameter* mpParameters @C }.
// Constants used: 0.0f, 1.0f, and the parameter dequantiser 1/65535
// (== 1/ICE_PARAMETER_MAX; the same factor ICEParameter::GetValue divides by).
// =============================================================================

namespace ICE
{

// ICE::ICEChannel::Prepare   (DWARF ICEData.cpp:399): back to "no data, no current interval". ARTIST expands it in
// ICETake::SetDataPointers (0x8252FDC4..0x8252FDD4).
void ICEChannel::Prepare()
{
    mu16Keys = 0;
    mu16Intervals = 0;
    mpKeyIndices = 0;
    mpParameters = 0;
    mu16CurrentInterval = ICE_INVALID_INTERVAL;
}

// ICE::ICEChannel::SetIntervalKey(u16, s16)   (DWARF ICEData.cpp:554): only the inner boundaries but the last store their
// key. ARTIST expands it in ICETake::ChangeSize (0x8253B810..0x8253B83C, 0x8253BF9C..0x8253BFC4).
void ICEChannel::SetIntervalKey(u16 lu16Interval, s16 li16Key)
{
    if (lu16Interval > 0 && lu16Interval < mu16Intervals - 1)
        mpKeyIndices[lu16Interval - 1] = li16Key;
}

// ICE::ICEChannel::SetIntervalParameter(u16, f32)   (DWARF ICEData.cpp:589): the outer boundaries are implicit. ARTIST
// expands it in ICETake::ChangeSize (0x8253B7D0..0x8253B7F8) and MoveParameter (0x8252C8E4..0x8252C908).
void ICEChannel::SetIntervalParameter(u16 lu16Interval, f32 lfParam)
{
    if (lu16Interval > 0 && lu16Interval < mu16Intervals)
        mpParameters[lu16Interval - 1].SetValue(lfParam);
}

// ICE::ICEChannel::GetIntervalParameter(u16) const
//
// The unit-interval parameter (in [0,1]) at the boundary indexed by lu16Interval.
// Boundary 0 is the take start (0.0); boundary >= mu16Intervals is the take end
// (1.0); every interior boundary reads the packed parameter stored for the prior
// interval (mpParameters[lu16Interval - 1]) and dequantises it back to the unit
// interval. mpParameters entries are u16-packed ICEParameter records, so the read
// is the same packed-value / 65535 dequantise ICEParameter::GetValue performs.
f32 ICEChannel::GetIntervalParameter(u16 lu16Interval) const
{
    if (lu16Interval < 1)
        return 0.0f;

    if (lu16Interval >= mu16Intervals)
        return 1.0f;

    return mpParameters[lu16Interval - 1].GetValue();
}

// ICE::ICEChannel::GetIntervalBracket(f32*, f32*) const   @0x8252D6B8
//
// Returns the [start,end] parameter values bracketing the channel's CURRENT interval.
// When no interval is current (mu16CurrentInterval == 0xFFFF) the bracket is the full
// unit range.
//
// ⭐ OVERLOAD CORRECTED 2026-08-01. This body used to be attached to the
// GetIntervalBracket(u16, f32*, f32*) sibling, with a comment noting that the u16
// argument was ignored. It is not ignored -- it was never there: 0x8252D6B8 takes
// exactly THREE registers (r3 = this, r4 = lpfStart, r5 = lpfEnd) and reads the
// interval from `lhz r9, 4(r3)` == mu16CurrentInterval, and its ONE caller,
// ICETake::Delete @0x8253C528, calls it with three registers too
// (0x8253C5C4-0x8253C5D0). Both overloads are DWARF-declared (ICEDataEnums.hpp:397
// and :399); this is the :399 one. The interval-argument sibling has no X360 body
// and no caller in the tree, so it stays declaration-only rather than being given
// this one's semantics.
//
// The console writes the END first (the 0x8252D708 call returns into `stfs f1,
// 0(r5)`) and the START second; order preserved.
// (Its body is in the class, ICEDataEnums.hpp.)

// ICE::ICEChannel::GetIntervalBracket(u16, f32*, f32*) const   (DWARF ICEData.cpp:624, parameters lu16Interval / lpOne / lpTwo)
//
// The interval-argument overload: the sentinel 0xFFFF brackets the whole take (0..1); otherwise the END comes first (the
// interval + 1 boundary, stored through lpTwo) and the START second. ARTIST holds no standalone copy: its one body is the
// inline of this call in ICETake::GetIntervalBracket 0x8252D780 (ICEData.hpp:293 forwards here), which tests the interval
// against 0xFFFF, stores 0.0f / 1.0f (0x82001CC0 / 0x82001C98) and calls GetIntervalParameter for interval + 1 then interval.
void ICEChannel::GetIntervalBracket(u16 lu16Interval, f32* lpOne, f32* lpTwo) const
{
    if (lu16Interval == 0xFFFF)
    {
        *lpOne = 0.0f;
        *lpTwo = 1.0f;
    }
    else
    {
        *lpTwo = GetIntervalParameter((u16)(lu16Interval + 1));
        *lpOne = GetIntervalParameter(lu16Interval);
    }
}

// ICE::ICEChannel::GetIntervalSize(u16) const
//
// Width of the interval that starts at lu16Interval: the parameter delta between the
// next key and this one. The 0xFFFF sentinel (no/invalid interval) yields the full 1.0.
f32 ICEChannel::GetIntervalSize(u16 lu16Interval) const
{
    if (lu16Interval == 0xFFFF)
        return 1.0f;

    const f32 lfEnd   = GetIntervalParameter((u16)(lu16Interval + 1));
    const f32 lfStart = GetIntervalParameter(lu16Interval);
    return lfEnd - lfStart;
}

// ICE::ICEChannel::IsHardCut(u16, s32) const
//
// Detects a discontinuous ("hard cut") interval. liElement selects a neighbouring
// interval (offset 2*liElement, so 0 = this interval, -1/+1 = the prior/next pair edge);
// lu16Interval is the interval whose edge we compare against.
//
// It is a hard cut when either:
//   (a) the neighbour index falls outside the valid interval range [0, mu16Intervals-1], or
//   (b) the key indices bracketing the two interval edges differ by more than one key
//       (i.e. a key was skipped between them -> a discontinuity in the key run).
bool ICEChannel::IsHardCut(u16 lu16Interval, s32 liElement) const
{
    // DWARF ICEData.cpp:517 / :519: the one local is `int16_t li16Neighbour`, and the calls are ICEMath::Clamp and
    // rw::math::vpu::Min<int32_t>. ARTIST 0x8252F5C8 sign-extends the interval first (extsh), adds 2 * liElement - 1,
    // and inlines GetKeyIndex for both edges.
    s16 li16Neighbour = lu16Interval;
    li16Neighbour = 2 * liElement + li16Neighbour - 1;

    // Clamp the neighbour into [0, mu16Intervals - 1]; if clamping changed it, the
    // requested neighbour was out of range -> treat as a hard cut.
    if (li16Neighbour != ICEMath::Clamp(li16Neighbour, 0, mu16Intervals - 1))
        return true;

    const s16 li16KeyHere      = GetKeyIndex(lu16Interval);
    const s16 li16KeyNeighbour = GetKeyIndex(li16Neighbour);

    s32 liKeyDelta = (s32)li16KeyHere - (s32)li16KeyNeighbour;
    if (liKeyDelta < 0)
        liKeyDelta = -liKeyDelta;

    return liKeyDelta > 1;
}

// ICE::ICEChannel::SetParameter(f32, f32*, f32*)   ARTIST 0x8252F2E8, DWARF ICEData.cpp:433
//
// Locate the interval that contains the playback parameter lfParam, write the unit-interval bracket
// of that interval back through *lpStart / *lpEnd, advance mu16CurrentInterval to the located interval
// and return whether it changed. The locals and their order are DWARF's (lIceParamMin / lIceParamMax /
// lNewInterval :435..:437, lIceParam :441, lMin / lMax :449 / :450, lIntervalMin / lIntervalMax /
// lfParamMin / lfParamMax :463..:466, lIntervalMid / lIceParamMid :475 / :476); the bracket is
// tracked as packed ICEParameters. The calls DWARF lists are ICEParameter's constructor (SetValue,
// out of line in ARTIST), ICEMath::Clamp (the integer form for the cached interval, the float form for
// the clamp), RoundFloatToInt and Min<float> (the inlined SetValue).
bool ICEChannel::SetParameter(f32 lfParam, f32* lpStart, f32* lpEnd)
{
    ICEParameter lIceParamMin(0.0f);
    ICEParameter lIceParamMax(1.0f);
    u16 lNewInterval = 0xFFFF;

    if (mu16Intervals != 0)
    {
        ICEParameter lIceParam(lfParam);

        // FAST PATH: the cached interval, when it is in range and still brackets lfParam.
        if ((s32)mu16CurrentInterval == ICEMath::Clamp((s32)mu16CurrentInterval, 0, (s32)mu16Intervals - 1))
        {
            const ICEParameter& lMin = GetIntervalParameter(mu16CurrentInterval);
            const ICEParameter& lMax = GetIntervalParameter(mu16CurrentInterval + 1);
            bool lbHardRangeEnd = true;   // DWARF :451; both builds hold only the <= test (0x8252F3DC)
            bool lbLessThanMax = lbHardRangeEnd ? lIceParam <= lMax : lIceParam < lMax;   // :452; the < arm is inferred from the two names, no build compiles it
            if (lbLessThanMax && lIceParam >= lMin)
            {
                lIceParamMin = lMin;
                lIceParamMax = lMax;
                lNewInterval = mu16CurrentInterval;
            }
        }

        // SLOW PATH: binary search over the interval boundaries.
        if (lNewInterval == 0xFFFF)
        {
            u16 lIntervalMin = 0;
            u16 lIntervalMax = (u16)(mu16Intervals - 1);
            f32 lfParamMin = GetIntervalParameter(lIntervalMin);
            f32 lfParamMax = GetIntervalParameter((u16)(lIntervalMax + 1));

            if (lfParam == ICEMath::Clamp(lfParam, lfParamMin, lfParamMax))
            {
                lIceParamMin.SetValue(lfParamMin);
                lIceParamMax.SetValue(lfParamMax);

                while (lIntervalMin < lIntervalMax)
                {
                    u16 lIntervalMid = (u16)(lIntervalMin + ((lIntervalMax - lIntervalMin) >> 1));
                    const ICEParameter& lIceParamMid = GetIntervalParameter(lIntervalMid + 1);
                    if (lIceParam < lIceParamMid)
                    {
                        lIceParamMax = lIceParamMid;
                        lIntervalMax = lIntervalMid;
                    }
                    else
                    {
                        lIceParamMin = lIceParamMid;
                        lIntervalMin = (u16)(lIntervalMid + 1);
                    }
                }

                lNewInterval = lIntervalMin;
            }
        }
    }

    *lpEnd   = lIceParamMax.GetValue();
    *lpStart = lIceParamMin.GetValue();

    if (mu16CurrentInterval != lNewInterval)
    {
        mu16CurrentInterval = lNewInterval;
        return true;
    }
    return false;
}

} // namespace ICE


// ICETakeData::operator==   DWARF ICEData.cpp:983 (locals luSize :985, lpA :988, lpB :989; calls ICEMath::MemCmp).
// ARTIST holds no out-of-line copy: the unity inlines it into ICETake::DataChanged (0x825340B8..0x825340E4).
// Two takes are equal when their serialised sizes match and the payloads past the 8-byte node base match.
namespace ICE {

bool ICETakeData::operator==(const ICETakeData& lRhs)
{
    u32 luSize = ComputeActualSize();
    if (luSize != lRhs.ComputeActualSize())
        return false;

    const u8* lpA = (const u8*)this + 8;
    const u8* lpB = (const u8*)&lRhs + 8;
    return 0 == ICEMath::MemCmp(lpA, lpB, luSize - 8);
}

} // namespace ICE

// =============================================================================
// GROUP 4 -- ICE::ICETakeData bodies (5): ComputeActualSize, ComputeEditSize,
// Construct, operator=, FixDown.
//
// The five bodies:
//   ICETakeData::Construct
//   ICETakeData::ComputeEditSize
//   ICETakeData::ComputeActualSize
//   ICETakeData::FixDown
//   ICETakeData::operator=
//
// The Compute*Size pair walks the static schema table ICE::ICEElementDescriptions
// (GROUP 1 above; eICE_NUM_ELEMENTS == 48). The element's required value count is
// keyed off the take's mElementCounts[channel]: element index < 28 uses mu16Keys,
// index >= 28 uses mu16Intervals. Per-element on-disk value bytes =
// ((miDataBits * count + 31) >> 3) & ~3, accumulated 4-byte-aligned over all 48.
// =============================================================================

namespace ICE {

// ---------------------------------------------------------------------------
// ICETakeData::ComputeActualSize
//
// On-disk size of THIS take: the 100-byte fixed header (bTNode + miGuid + name +
// mfLength + muAllocated + mElementCounts[12]), then the variable-data block:
//   totalIndices    = sum over 12 channels of max(mu16Intervals - 2, 0)
//   totalParameters = sum over 12 channels of max(mu16Intervals - 1, 0)
//   header(100) + 2*totalIndices  (u16 index list)
//               + 2*totalParameters (ICEParameter list), padded to 4 bytes
// then the per-element value bytes appended (each rounded up to 4), using the REAL
// per-channel counts in mElementCounts.
// ---------------------------------------------------------------------------
u32 ICETakeData::ComputeActualSize() const
{
    s32 liTotalIndices    = 0;
    s32 liTotalParameters = 0;

    for ( s32 liChannel = 0; liChannel < 12; ++liChannel )
    {
        const s32 liIntervals = mElementCounts[liChannel].mu16Intervals;
        CGS_ASSERT_AT(liIntervals < 10000,
            "num_intervals < 10000",
            "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp",
            1072);

        // max(intervals - 2, 0) indices and max(intervals - 1, 0) parameters.
        liTotalIndices += ICEMath::Max(0, liIntervals - 2);
        liTotalParameters += ICEMath::Max(0, liIntervals - 1);
    }

    // Header (100) + index list (u16 each) rounded to even, + parameter list (u16
    // each), the whole variable header rounded up to a 4-byte boundary.
    u32 luSize = (u32)((((2 * liTotalIndices + 101) & ~1) + 2 * liTotalParameters + 3) & ~3);

    // Append each element's packed value run, rounded up to 4 bytes.
    for ( s32 liElement = 0; liElement < eICE_NUM_ELEMENTS; ++liElement )
    {
        const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];
        const bool lbIsKey = liElement < 28;
        const ICE_KEY_INDEX lu16Count = lbIsKey ? mElementCounts[lrDesc.miChannelNumber].mu16Keys
                                               : mElementCounts[lrDesc.miChannelNumber].mu16Intervals;
        luSize += ((lrDesc.miDataBits * lu16Count + 31) >> 3) & ~3;
    }

    CGS_ASSERT_AT(luSize < (2 * 1024), "size < (2*1024)",
        "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp",
        1093);
    return luSize;
}

// ---------------------------------------------------------------------------
// ICETakeData::ComputeEditSize
//
// Edit-buffer size: identical shape to ComputeActualSize but using the FIXED edit
// caps instead of the real counts -- every channel is sized for the maximum editable
// run (ICE_MAX_EDIT_INTERVALS = 99 intervals -> 97 indices + 98 parameters; key runs
// at ICE_MAX_EDIT_KEYS = 100). The header + index + parameter region is therefore the
// constant 4780 (== ((100 + 2*(12*97) + 2*(12*98)) rounded)), and each element's value
// run is sized with count = 100 (key element, index < 28) or 99 (interval, index >= 28).
//
// (Note the value-run rounding uses +7 here vs +31 in ComputeActualSize -- the edit
//  path rounds the bit count up to the next BYTE; ComputeActualSize rounds the packed
//  on-disk run up to the next 4-BYTE word. Both then mask the running size to ~3.)
// ---------------------------------------------------------------------------
u32 ICETakeData::ComputeEditSize()
{
    // 100-byte header + max-cap index list (97/channel) + parameter list (98/channel).
    u32 luSize = 4780;

    for ( s32 liElement = 0; liElement < eICE_NUM_ELEMENTS; ++liElement )
    {
        const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];

        // Size each run at its edit capacity.
        const bool lbIsKey = liElement < 28;
        const s32 liCount = lbIsKey ? ICE_MAX_EDIT_KEYS : ICE_MAX_EDIT_INTERVALS;

        luSize = (u32)((((lrDesc.miDataBits * liCount + 7) >> 3) + luSize + 3) & ~3);
    }

    return luSize;
}

// ---------------------------------------------------------------------------
// ICETakeData::Construct
//
// Zero-init: clear the bTNode base (8 bytes) and miGuid, clear the 32-byte take-name
// buffer, set mfLength = 1.0, muAllocated = 1, zero all 12 mElementCounts, then clear
// the edit-buffer variable-data region from offset 100 up to ComputeEditSize().
// ---------------------------------------------------------------------------
void ICETakeData::Construct()
{
    bTNode<ICETakeData>::Construct();
    miGuid = 0;

    // Clear the 32-byte take name.
    rw::core::stdc::MemClear(macTakeName, KI_MAX_TAKENAME_LENGTH);

    mfLength    = 1.0f;
    muAllocated = 1;

    for ( s32 liChannel = 0; liChannel < 12; ++liChannel )
    {
        mElementCounts[liChannel].mu16Keys      = 0;
        mElementCounts[liChannel].mu16Intervals = 0;
    }

    // Zero the variable-data / edit region beyond the fixed 100-byte header.
    const u32 luEditSize = ComputeEditSize();
    memset((u8*)this + 100, 0, luEditSize - 100);
}

// ---------------------------------------------------------------------------
// ICETakeData::operator=
//
// Copy the take name (32 bytes), miGuid, and mfLength, then bulk-copy the variable
// data + mElementCounts block from offset 52 up to the SOURCE's ComputeActualSize()
// (so exactly the source's on-disk payload, mElementCounts + variable data, is
// copied). The bTNode base (Next/Prev) is intentionally NOT copied.
// ---------------------------------------------------------------------------
ICETakeData& ICETakeData::operator=(const ICETakeData& lrOther)
{
    rw::core::stdc::MemCopy(macTakeName, lrOther.macTakeName, KI_MAX_TAKENAME_LENGTH);
    miGuid   = lrOther.miGuid;
    mfLength = lrOther.mfLength;

    // Copy mElementCounts (@0x34) + the variable-data tail, sized by the source's
    // actual on-disk size. luSize is the payload length from offset 52 (0x34) onward.
    const u32 luSize = lrOther.ComputeActualSize() - 52;
    rw::core::stdc::MemCopy(&mElementCounts[0], &lrOther.mElementCounts[0], luSize);

    CGS_ASSERT_AT(luSize < (2 * 1024),
        "luSize < (2*1024)",
            "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 1013 /* ARTIST 0x82532BC0 */);
    return *this;
}

// ---------------------------------------------------------------------------
// ICETakeData::FixUp
//
// RECOVERED 2026-08-01. The X360 symbol for this body is FOLDED: the per-entry call in
// DictionaryResourceType<ICE::ICETakeData>::FixUp @0x82665FF8 targets 0x82839600, which
// IDA labels CgsGeometric::PolygonSoupListSpatialMap::Construct -- an ICF fold, because
// the two functions compile to the identical four instructions:
//     0x82839600  li   r11, 0
//     0x82839604  stw  r11, 0(r3)
//     0x82839608  stw  r11, 4(r3)
//     0x8283960C  blr
// i.e. zero the first two words of the take and return. Those two words are the bTNode
// base's Next/Prev links, and this is the exact mirror of FixDown's first action ("null
// the intrusive-tree links ... they are rebuilt on load"). The resource argument is
// unread -- the loaded take needs no pointer relocation, because ICETake::SetDataPointers
// derives every channel pointer from the take base at USE time (see its body below).
//
// So relocate-on-load for a take is: unlink it. Nothing else.
// ---------------------------------------------------------------------------
void ICETakeData::FixUp(const CgsResource::Resource&)
{
    bTNode<ICETakeData>::Construct();
}

// ---------------------------------------------------------------------------
// ICETakeData::FixDown
//
// Serialization fix-DOWN: turn live (in-memory, pointer-bearing) take data back into
// the relocatable on-disk form. Clears the bTNode base pointers (Next/Prev @0x00,
// @0x04), then drives the rebind through a temporary ICETake:
//   1. ICETake::SetDataPointers(this, /*edit=*/false) -- bind the live channel
//      pointers over this take's data so the per-channel counts can be validated.
//   2. Validate every element description tagged eICE_FLOAT (mDataType == eICE_FLOAT
//      == 4): the value count for that element (mu16Keys for index>=28, else
//      mu16Intervals) must stay under 5000.
//   3. ICETake::SetDataPointers(0, false) -- unbind (relocate the pointers back to
//      null / serialized form).
// The pointer "relocation" is performed entirely inside ICETake::SetDataPointers; the
// only direct pointer write here is zeroing the two bTNode link words.
// ---------------------------------------------------------------------------
void ICETakeData::FixDown(const CgsResource::Resource&)
{
    bTNode<ICETakeData>::Construct();

    ICETake lTake;
    lTake.SetDataPointers(this, false);    // bind live pointers over this take's data

    // The console's byte-swap loops (DWARF j at ICEData.cpp:1214 / :1227 / :1229) are empty on a big-endian host.
    for (s32 i = 0; i < eICE_NUM_ELEMENTS; ++i)
    {
        const ICEElementDescription& element_description = ICEElementDescriptions[i];
        if (element_description.mDataType == eICE_FLOAT)
        {
            f32* data = (f32*)lTake.GetElementData(i);   // DWARF ICEData.cpp:1210
            s32 channel = element_description.miChannelNumber;
            s32 num_data = i < 28 ? GetNumKeys(channel) : GetNumIntervals(channel);
            CGS_ASSERT_AT(num_data < 5000, "num_data < 5000", CGS_ARTIST_FILE_ICEDATA_CPP, 1213);
            for (s32 j = 0; j < num_data; ++j)
            {
            }
            (void)data;
        }
    }

    for (s32 i = 0; i < 12; ++i)
    {
        ICE_KEY_INDEX num_intervals = lTake.GetNumIntervals(i);
        ICE_KEY_INDEX num_keyIndices = ICEMath::Max(0, num_intervals - 2);
        ICE_KEY_INDEX num_Parameters = ICEMath::Max(0, num_intervals - 1);
        ICEParameter* pParameters = lTake.GetParameterData(i);
        for (s32 j = 0; j < num_Parameters; ++j)
        {
        }
        ICE_KEY_INDEX* pKeyIndices = lTake.GetKeyData(i);
        for (s32 j = 0; j < num_keyIndices; ++j)
        {
        }
    }

    lTake.SetDataPointers(0, false);   // unbind: relocate pointers back to serialized form
}

} // namespace ICE


// =============================================================================
// GROUP 5 -- ICE::ICETake bodies (15): Construct, NewEditBuffer, FreeEditBuffer,
// SetDataPointers, SetSubTake(ptr), SetSubTake(guid), GetValue(2-arg), SetValue,
// GetValueFloat(1-arg + 2-arg), GetValueInt(1-arg + 2-arg), GetSlope,
// SetParameter (private per-channel 3-arg) and SetParameter (PUBLIC 3-arg).
//
// Built against the frozen layout in ICEData.hpp (ICETake), ICEDataEnums.hpp
// (ICEChannel, ICEElementDescription, ICEValue), and ICEPoint.hpp (Cubic1D).
//
// ⭐ FOUR OF THESE WERE RECOVERED FROM UNNAMED SUBS (2026-08-01, ICE take-runtime
// wave). The X360 export set carries their bodies but not their symbol names, so
// an earlier pass concluded they "have no body anywhere" and the whole TU stayed
// out of the exe source list. Each is pinned by its caller set, not by a guess:
//   sub_8252F848 -> ICETake::GetValueFloat(s32, u16) const   (called by GetSlope,
//                   the private SetParameter, KeyAnimShakeController::Update,
//                   CameraShakeICEController::Update, 6 ICEAuthor/ICEController ops)
//   sub_8252F8F0 -> ICETake::GetValueInt(s32, u16) const
//   sub_82534118 -> ICETake::SetParameter(f32, bool, bool)   (called by
//                   KeyAnimController::Prepare/Update, ICEWrapper::PlayMovie,
//                   ICETake::Construct/NewEditBuffer/PopUndo/ChangeSize/SetSubTake)
//   sub_82533360 -> ICETake::SetSubTake(s32, bool)           (its own assert names
//                   "..\..\..\SDKs\Packages\ICE\ICEData.cpp" line 2575, so this TU
//                   is its home on the console's own evidence)
//
// External symbols this TU provides / references:
//   * ICE::ICEElementDescriptions[] + eICE_NUM_ELEMENTS  -- GROUP 1 above.
//   * ICE::gaICEElementChannels (ICEElementChannel[12])  -- GROUP 1 above (see FLAG).
//   * ICE::ICEMemory::GetMemory + ICE::spICEMemory (the ICE::ICEMemory* singleton)
//     + its embedded mEditHeap (CgsMemory::HeapMalloc at +0x520) -- ICEMemory.hpp.
//   * CGS_ASSERT; ICE_INVALID_INTERVAL / ICE_EPSILON (frozen header constants).
//   * ICETake private helpers MarkChannelFromSubTake / FlushUndo;
//     ICETakeData::Construct / ComputeEditSize / GetElementCounts / IsAllocated;
//     ICEChannel / Cubic1D accessors -- all frozen.
// =============================================================================

namespace ICE {

// Reset the channel before the take binds key and parameter data.
void ICEChannel::Construct()
{
    SetNumKeys(0);
    SetNumIntervals(0);
    SetKeyData(0);
    SetParameterData(0);
    SetCurrentInterval(ICE_INVALID_INTERVAL);
}

// ---------------------------------------------------------------------------
// ICETake::Construct(const IResourceManager*)
//
// Lifecycle init for a live take: store the resource-manager pointer, clear the
// playback parameters, reset every runtime channel to "no data", then bind the
// (still-null) data pointers and seed the parameter to 0.
//
// ARTIST 0x8253B374 self-links the undo head at +0x72C.
// The undo routines use that sentinel to stop walking the list.
//
// The channel loop inlines ICEChannel::Construct, as DecFIGS records.
// The reset uses the invalid interval sentinel and clears both data pointers.
// ARTIST then binds null take data and seeds the parameter with SetParameter.
// ---------------------------------------------------------------------------
void ICETake::Construct(const IResourceManager* lpResourceManager)
{
    // Self-link the undo-history head (empty list == head points at itself).
    mUndoList.Construct();

    mfParameter    = 0.0f;
    mpResourceManager = lpResourceManager;
    mfSubParameter = 0.0f;
    mbNewSubTakeThisFrame = false;

    // Reset all 12 runtime channels: no keys/intervals, no current interval
    // (0xFFFF sentinel), null key/parameter pointers.
    for (s32 liChannel = 0; liChannel < 12; ++liChannel)
    {
        mChannels[liChannel].Construct();
    }

    // Bind the (null) data pointers, then seed the playback parameter to 0.
    SetDataPointers(0, false);
    SetParameter(0.0f, /*lbForce=*/true, /*lbWrap=*/false);  // all-channels parameter seed (this,_,1,0,0.0)
}

// ---------------------------------------------------------------------------
// ICETake::NewEditBuffer()
//
// Allocate a fresh editable take-data buffer sized for the maximum editable run,
// construct it, bind the live channel/element pointers over it (edit mode), seed
// the parameter, and clear the undo history.
//
// ALLOCATOR: this is the member call spICEMemory->GetMemory(size), where spICEMemory
// is the ICE memory-manager singleton (an ICE::ICEMemory*). GetMemory allocates from
// the manager's embedded edit heap (mEditHeap, +0x520). Both are owned by the ICE
// memory TU (ICEMemory.hpp).
// ---------------------------------------------------------------------------
void ICETake::NewEditBuffer()
{
    const u32 luEditSize = ICETakeData::ComputeEditSize();

    ICETakeData* lpEditData = (ICETakeData*)spICEMemory->GetMemory(luEditSize);
    lpEditData->Construct();

    // The fresh edit buffer is bound as the PRIMARY take data (lbEdit=false ->
    // mpTakeData=buf, mpSubTakeData=0), which is what FreeEditBuffer later frees via
    // mpTakeData. (NOT edit mode.)
    SetDataPointers(lpEditData, false);
    // Seed the playback parameter across all channels (see Construct's FLAG).
    SetParameter(0.0f, /*lbForce=*/true, /*lbWrap=*/false);
    FlushUndo();
}

// ---------------------------------------------------------------------------
// ICETake::FreeEditBuffer()
//
// Release the editable take-data buffer (if one is allocated), drop the pointer,
// and clear the undo history. muAllocated != 0 marks a heap-owned edit buffer
// (vs. a resource-owned, non-freeable take).
//
// ALLOCATOR: this frees through spICEMemory's embedded edit heap at +0x520
// (spICEMemory->mEditHeap), the SAME heap GetMemory allocated the buffer from.
// Free is a member of that heap: spICEMemory->mEditHeap.Free(block).
// ---------------------------------------------------------------------------
void ICETake::FreeEditBuffer()
{
    ICETakeData* lpTakeData = mpTakeData;
    if (lpTakeData != 0 && lpTakeData->IsAllocated())
    {
        spICEMemory->mEditHeap.Free(lpTakeData);
        mpTakeData = 0;
        FlushUndo();
    }
}

// ---------------------------------------------------------------------------
// ICETake::SetDataPointers(ICETakeData*, bool)
//
// Bind (or, when lpTakeData == 0, unbind) the runtime channel and element pointers
// into a serialised ICETakeData's variable-data block. lbEdit selects sub-take
// edit semantics: channels with no source data in the primary take are marked as
// coming from the sub-take (mxSubTakeChannels bit set) and are the ONLY channels
// bound to the incoming (sub-take) data -- the primary-supplied channels and the
// assembly channel keep their primary binding (sense corrected 2026-08-05; see
// the pass-2 note below).
//
// FLAG (offsets): the index/parameter/value base arithmetic is matched store-for-store
// against the asm (index base = take+100; parameter base = even-align(index_base +
// 2*totalIndices); value base = 4-align(parameter base + 2*totalParameters)). Each
// element's value run advances the cursor by ((miDataBits * count + 31) >> 3) & ~3.
// ---------------------------------------------------------------------------
void ICETake::SetDataPointers(ICETakeData* lpTakeData, bool lbIsSubTake)
{
    mxSubTakeChannels = 0;

    if (lpTakeData == 0)
    {
        for (s32 i = 0; i < 12; ++i)
        {
            // A sub-take drives only the channels the primary take leaves empty, never the assembly channel.
            if (lbIsSubTake)
            {
                if (i == KI_ICE_ASSEMBLY_CHANNEL || mpTakeData->HasChannelData(i))
                    continue;
                MarkChannelFromSubTake(i);
            }
            mChannels[i].Prepare();
        }

        for (s32 i = 0; i < eICE_NUM_ELEMENTS; ++i)
        {
            s32 channel_number = ICEElementDescriptions[i].miChannelNumber;
            if (!lbIsSubTake || (mxSubTakeChannels & (1 << channel_number)) != 0)
            {
                mValues[i] = (s32)0;
                mpElementData[i] = 0;
            }
        }
    }
    else
    {
        s32 liTotalIndices = 0;
        s32 liTotalParameters = 0;
        for (s32 i = 0; i < 12; ++i)
        {
            s32 liNumIntervals = lpTakeData->GetNumIntervals(i);
            liTotalIndices += ICEMath::Max(0, liNumIntervals - 2);
            liTotalParameters += ICEMath::Max(0, liNumIntervals - 1);
        }

        // The key indices follow the 100-byte header, then the parameters (2-byte aligned), then the element data
        // (4-byte aligned).
        ICETakeData::ICE_KEY_INDEX* lpKeyIndices = (ICETakeData::ICE_KEY_INDEX*)((u8*)lpTakeData + 100);
        ICEParameter* lpKeyParameters = (ICEParameter*)(((uintptr_t)(lpKeyIndices + liTotalIndices) + 1) & ~1);
        u8* lpElementData = (u8*)(((uintptr_t)(lpKeyParameters + liTotalParameters) + 3) & ~3);

        for (s32 i = 0; i < 12; ++i)
        {
            ICETakeData::ICE_KEY_INDEX lu16NumIntervals = lpTakeData->GetNumIntervals(i);
            ICETakeData::ICE_KEY_INDEX lu16NumKeys = lpTakeData->GetNumKeys(i);

            if (!lbIsSubTake || (i != KI_ICE_ASSEMBLY_CHANNEL && !mpTakeData->HasChannelData(i)))
            {
                if (lbIsSubTake)
                    MarkChannelFromSubTake(i);

                mChannels[i].SetParameterData(lpKeyParameters);
                mChannels[i].SetNumIntervals(lu16NumIntervals);
                mChannels[i].SetKeyData(lpKeyIndices);
                mChannels[i].SetNumKeys(lu16NumKeys);
            }

            lpKeyIndices += ICEMath::Max(0, lu16NumIntervals - 2);
            lpKeyParameters += ICEMath::Max(0, lu16NumIntervals - 1);
        }

        for (s32 i = 0; i < eICE_NUM_ELEMENTS; ++i)
        {
            s32 channel_number = ICEElementDescriptions[i].miChannelNumber;
            if (!lbIsSubTake || (mxSubTakeChannels & (1 << channel_number)) != 0)
                mpElementData[i] = lpElementData;

            s32 liNumEntries = i < 28 ? lpTakeData->GetNumKeys(channel_number) : lpTakeData->GetNumIntervals(channel_number);
            lpElementData += ((ICEElementDescriptions[i].miDataBits * liNumEntries + 31) >> 3) & ~3;
        }
    }

    if (lbIsSubTake)
    {
        mpSubTakeData = lpTakeData;
    }
    else
    {
        mpTakeData    = lpTakeData;
        mpSubTakeData = 0;
    }
}

// ---------------------------------------------------------------------------
// ICETake::SetSubTake(s32 liGuid, bool lbForce)   @0x82533360 (X360 sub_82533360)
//
// Resolve a take id through the bound resource manager and bind the result as this
// take's SUB-take. Its own assert names this file and line 2575, which is how the
// unnamed sub is pinned to this TU.
//
//     lwz r3, 0(r31)    ; mpResourceManager
//     lwz r11, 0(r3)    ; vptr
//     lwz r11, 0(r11)   ; vtable slot 0 == IResourceManager::GetTakeData(s32) -- see the
//                       ; slot-identification note on the body below (an earlier reading
//                       ; called this slot the ID overload; the image's vtable says no)
//     bctrl             ; r4 (the guid) is NOT reloaded -- the caller already left
//                       ; it there, so the argument passes straight through
//     assert(result, "lpSubTakeData", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 2575)
//     SetDataPointers(result, /*lbEdit=*/1)
//     if (lbForce) SetParameter(0.0f, true, true)
//
// NOTE the asymmetry with the pointer overload below: this one does NOT go through
// it (no branch to 0x82530E00) -- it calls SetDataPointers itself. Preserved.
// ---------------------------------------------------------------------------
    // ⭐ WHICH OVERLOAD SLOT 0 IS (2026-08-05, the junkyard-reveal wave). The vtable the
    // dispatch above indexes is at 0x820CEA3C in the image: slot 0 = 0x821F6A60, slot 1 =
    // GetTakeData(CgsResource::ID) @0x821F6A00. 0x821F6A60 is UNNAMED in the export set (a
    // known hole class) but its body is nine instructions: the ICEAuthor edited-take overlay,
    // then `bl 0x8267BEC0` == ICEList::GetICETakeDataFromGuid -- i.e. slot 0 is
    // **GetTakeData(s32 liGuid)**, the take-NUMBER resolve (MSVC lays adjacent overloaded
    // virtuals into the vtable in reverse declaration order, which is how the second-declared
    // s32 overload lands at slot 0). So this plain overload-resolved call IS the console
    // dispatch. MEASURED (BrnGame.log [ice-subtake]): DMV_IntroA's assembly names sub-take
    // id 606019 == GameIntro_01_NewWoosh's miGuid -- the guid space, NOT the dictionary-key
    // space, exactly as that body implies. An interim revision routed this through the ID
    // overload (dictionary keys are name-hashes) and every resolve missed; do not repeat it.
void ICETake::SetSubTake(s32 liGuid, bool lbForce)
{
    const ICETakeData* lpSubTakeData = mpResourceManager->GetTakeData(liGuid);

    CGS_ASSERT_AT(lpSubTakeData != 0, "lpSubTakeData", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 2575);

    SetDataPointers(const_cast<ICETakeData*>(lpSubTakeData), true);

    if (lbForce)
    {
        SetParameter(0.0f, /*lbForce=*/true, /*lbWrap=*/true);
    }
}

// ---------------------------------------------------------------------------
// ICETake::SetSubTake(const ICETakeData*, bool)   @0x82530E00
//
// Bind a sub-take's data pointers (edit mode), then (if lbForce) re-seed the
// sub-take parameter so the new sub-take takes effect this frame.
// ---------------------------------------------------------------------------
void ICETake::SetSubTake(const ICETakeData* lpSubTakeData, bool lbForce)
{
    SetDataPointers(const_cast<ICETakeData*>(lpSubTakeData), true);
    if (lbForce)
    {
        // Re-apply the parameter so the freshly bound sub-take is evaluated this
        // frame: the all-channels parameter seed (this, _, 1, 1, 0.0f) -- i.e. the
        // public SetParameter(f32,bool,bool) with lbForce and lbWrap both set.
        SetParameter(0.0f, /*lbForce=*/true, /*lbWrap=*/true);
    }
}

// ---------------------------------------------------------------------------
// ICETake::GetValue(s32 liElementNumber, u16 lu16Index) const
//
// Read one sample from the packed element buffer. The element description selects
// its channel and the signed channel count that bounds this key or interval index.
// A channel with no intervals returns the element description's default value.
// ---------------------------------------------------------------------------
ICEValue ICETake::GetValue(s32 liElementNumber, u16 lu16Index) const
{
    CGS_ASSERT_AT(liElementNumber < eICE_NUM_ELEMENTS,
        "liElementNumber < eICE_NUM_ELEMENTS", "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 836);

    const ICEElementDescription& lElement = ICEElementDescriptions[liElementNumber];
    const ICEChannel& lChannel = mChannels[lElement.miChannelNumber];
    if (lChannel.HasData())
    {
        const bool is_key = liElementNumber < 28;
        CGS_ASSERT_AT(lu16Index < ( is_key ? lChannel.GetNumKeys() : lChannel.GetNumIntervals()),
            "lu16Index < ( is_key ? lChannel.GetNumKeys() : lChannel.GetNumIntervals())",
            "..\\..\\..\\SDKs\\Packages\\ICE\\ICEData.cpp", 844);
        return lElement.GetValue(mpElementData[liElementNumber], lu16Index);
    }
    return lElement.mDefault;
}

// ---------------------------------------------------------------------------
// ICETake::SetValue(s32 liChannel, u16 lu16Key, ICEValue lValue)
//
// Write lValue into element liChannel (element index) at sample lu16Key, encoding
// it into the bound element-data buffer per the element's data type. (liChannel
// matches the frozen declaration but indexes the element-description table.)
// ---------------------------------------------------------------------------
void ICETake::SetValue(s32 liChannel, u16 lu16Key, ICEValue lValue)
{
    CGS_ASSERT_AT(liChannel < eICE_NUM_ELEMENTS,
        "liElementNumber < eICE_NUM_ELEMENTS", CGS_ARTIST_FILE_ICEDATA_CPP, 865);

    const ICEElementDescription& lrDesc = ICEElementDescriptions[liChannel];
    const ICEChannel& lrChannel = mChannels[lrDesc.miChannelNumber];

    // is_key for the first 28 elements (GetNumKeys), interval elements otherwise.
    const bool lbIsKey = liChannel < 28;
    CGS_ASSERT_AT(lu16Key < (lbIsKey ? lrChannel.GetNumKeys() : lrChannel.GetNumIntervals()),
        "lu16Index < ( lbIsKey ? lChannel.GetNumKeys() : lChannel.GetNumIntervals())",
        CGS_ARTIST_FILE_ICEDATA_CPP, 870);

    lrDesc.SetValue(mpElementData[liChannel], lu16Key, lValue);
}

// ---------------------------------------------------------------------------
// ICETake::GetValueFloat(s32, u16) const   @0x8252F848  (X360 sub_8252F848)
//
// The value of element liChannel AT SAMPLE lu16Key as a float. Unlike the 1-arg
// sibling below (which reads the already-evaluated mValues[] table), this one
// decodes the element out of the bound data buffer through GetValue, then applies
// the same IsFloat interpretation. The asm is GetValue into a stack ICEValue, then
// the identical `mDataType == 3 || mDataType == 4` test and the same
// int->float fcfid/frsp conversion as the 1-arg form:
//     bl ICE::ICETake::GetValue                          (0x8252F86C)
//     lwz r11, 0xC(&ICEElementDescriptions[liChannel])   (0x8252F880, 0x58 stride)
//     cmpwi 3 / cmpwi 4  -> IsFloat                      (0x8252F884-0x8252F894)
//     lfs  f1, <slot>    | lwz+extsw+fcfid+frsp          (0x8252F8A8 / 0x8252F8C0)
// ---------------------------------------------------------------------------
f32 ICETake::GetValueFloat(s32 liChannel, u16 lu16Key) const
{
    const ICEValue lValue = GetValue(liChannel, lu16Key);

    if (ICEElementDescriptions[liChannel].IsFloat())
        return lValue.GetFloat();

    // Non-float element: convert the stored signed int to float.
    return (f32)lValue.GetSignedInt();
}

// ---------------------------------------------------------------------------
// ICETake::GetValueInt(s32, u16) const   @0x8252F8F0  (X360 sub_8252F8F0)
//
// The value of element liChannel at sample lu16Key as an int: GetValue, then the
// same rounding the 1-arg sibling applies (truncate toward zero, bias down to a
// floor, +1 once the fractional part reaches 0.5) for a float-decoding element,
// or the stored int verbatim otherwise.
// ---------------------------------------------------------------------------
s32 ICETake::GetValueInt(s32 liChannel, u16 lu16Key) const
{
    ICEValue lValue = GetValue(liChannel, lu16Key);
    const ICEElementDescription& lElement = ICEElementDescriptions[liChannel];

    return lElement.IsFloat() ? ICEMath::RoundFloatToInt(lValue.GetFloat()) : lValue.GetSignedInt();
}

// ---------------------------------------------------------------------------
// ICETake::GetValueFloat(s32) const   @0x8252C0B8
//
// The decoded value of element liElement as a float, read straight out of the
// take's per-element value table mValues[liElement] (@+0x14). (The parameter is
// named liChannel in the frozen declaration but indexes the element table.) The
// element's data type decides the interpretation: a float-decoding element
// (eICE_FIXED or eICE_FLOAT, ICEElementDescription::IsFloat) returns the stored
// word as an IEEE float; any other type returns its stored int converted to float.
// ---------------------------------------------------------------------------
f32 ICETake::GetValueFloat(s32 liChannel) const
{
    const ICEValue& lrValue = mValues[liChannel];

    if (ICEElementDescriptions[liChannel].IsFloat())
        return lrValue.GetFloat();
    return (f32)lrValue.GetSignedInt();
}

// ---------------------------------------------------------------------------
// ICETake::GetValueInt(s32) const
//
// The decoded value of element liElement as an int, read straight out of the take's
// per-element value table mValues[liElement] (@+0x14). (The parameter is named
// liChannel in the frozen declaration but indexes the element table.) A float-
// decoding element (IsFloat) returns the stored float rounded to the nearest int;
// any other type returns its stored int directly.
// ---------------------------------------------------------------------------
s32 ICETake::GetValueInt(s32 liChannel) const
{
    const ICEValue& lValue = mValues[liChannel];
    const ICEElementDescription& lElement = ICEElementDescriptions[liChannel];

    return lElement.IsFloat() ? ICEMath::RoundFloatToInt(lValue.GetFloat()) : lValue.GetSignedInt();
}

// ---------------------------------------------------------------------------
// ICETake::GetSlope   (private; DWARF ICEData.cpp:2350 to :2400 names the parameters and locals)
//
// The tangent of element liElement's cubic at one end of an interval of its channel (which_key 0: the start key, 1: the
// end key). The base slope is the cubic's own value delta; at a shared key it blends with the neighbour interval's, and the
// element's tangent-scale partner multiplies the result.
// ---------------------------------------------------------------------------
f32 ICETake::GetSlope(s32 liElement, s32 channel, ICETakeData::ICE_KEY_INDEX interval, s32 which_key) const
{
    // The follower's own value delta is the slope of a linear element and the fallback at a hard cut.
    f32 lfSlope = mCubics[liElement].GetValDesired() - mCubics[liElement].GetVal();
    s32 liCubicLinearElement = ICEElementDescriptions[liElement].miCubicLinear;
    bool lbUseCubic = liCubicLinearElement != -2;

    if (IsElementValid(liCubicLinearElement))
        lbUseCubic &= GetValue(liCubicLinearElement, interval).GetBool();

    if (lbUseCubic)
    {
        s32 neighbour_interval = interval + (which_key ? 1 : -1);
        ICETakeData::ICE_KEY_INDEX current_key = mChannels[channel].GetKeyIndex(interval) + which_key;

        if (neighbour_interval == ICEMath::Clamp(neighbour_interval, 0, mChannels[channel].GetNumIntervals() - 1))
        {
            ICETakeData::ICE_KEY_INDEX neighbour_start_key = mChannels[channel].GetKeyIndex(neighbour_interval);
            ICETakeData::ICE_KEY_INDEX adjacent_key = neighbour_start_key + (which_key ^ 1);

            // Shared key, no cut: blend the two intervals' slopes by their sizes.
            if (current_key == adjacent_key)
            {
                f32 v1 = GetValueFloat(liElement, neighbour_start_key + 1);
                f32 v0 = GetValueFloat(liElement, neighbour_start_key);

                f32 current_weight = 0.0f;
                f32 neighbour_weight = 1.0f;
                f32 current_interval_size = mChannels[channel].GetIntervalSize(interval);
                f32 neighbour_interval_size = mChannels[channel].GetIntervalSize(neighbour_interval);
                f32 total_interval_size = current_interval_size + neighbour_interval_size;
                if (total_interval_size > ICE_EPSILON)
                {
                    neighbour_weight = neighbour_interval_size / total_interval_size;
                    current_weight = 1.0f - neighbour_weight;
                }
                if (neighbour_interval_size > ICE_EPSILON)
                    current_weight *= current_interval_size / neighbour_interval_size;

                lfSlope = lfSlope * neighbour_weight + (v1 - v0) * current_weight;
            }
        }

        f32 tangent_scale = 1.0f;
        s32 tangent_scale_element = ICEElementDescriptions[liElement].miTangentScale;
        if (IsElementValid(tangent_scale_element))
            tangent_scale = GetValueFloat(tangent_scale_element, current_key);

        return lfSlope * tangent_scale;
    }
    return lfSlope;
}

// ---------------------------------------------------------------------------
// ICETake::SetParameter(s32 liChannel, f32 lfParameter, bool lbForce)
//   (PRIVATE overload)
//
// Advance one channel to playback parameter lfParameter. First update the channel's
// current interval (ICEChannel::SetParameter); if it changed (or lbForce), rebuild
// the per-element Hermite cubic followers for that interval's bracketing keys, then
// evaluate every element in the channel at the normalised position within the
// interval and write the decoded value into mValues[].
//
// FLAG (gaICEElementChannels): the per-channel element schedule (a global) is the
// SAME static record InitICEDescriptions seeds and GROUP 1
// models as ICE::gaICEElementChannels -- referenced here so consolidation links to
// one definition (do NOT re-fork; move + grow when its real home lands).
// ---------------------------------------------------------------------------
bool ICETake::SetParameter(s32 channel_number, f32 param, bool force_refresh)
{
    f32 start, end;
    ICEChannel& channel = mChannels[channel_number];
    const ICEElementChannel& channel_description = gaICEElementChannels[channel_number];
    bool new_interval = channel.SetParameter(param, &start, &end);

    if (new_interval || force_refresh)
    {
        s32 num_keys = channel_description.miNumKeyElements;
        if (channel.HasData())
        {
            // Fit every key element's cubic across the interval that holds the parameter.
            ICETakeData::ICE_KEY_INDEX interval_number = channel.GetCurrentInterval();
            ICETakeData::ICE_KEY_INDEX key_number = channel.GetKeyIndex(interval_number);
            for (s32 i = 0; i < num_keys; ++i)
            {
                s32 element_number = channel_description.maiKeyElements[i];
                mCubics[element_number].SetVal(GetValueFloat(element_number, key_number));
                mCubics[element_number].SetValDesired(GetValueFloat(element_number, key_number + 1));
                mCubics[element_number].SetdVal(GetSlope(element_number, channel_number, interval_number, 0));
                mCubics[element_number].SetdValDesired(GetSlope(element_number, channel_number, interval_number, 1));
                mCubics[element_number].MakeCoeffs();
            }
        }
        else
        {
            // No data: a flat cubic at the element's default.
            for (s32 i = 0; i < num_keys; ++i)
            {
                s32 element_number = channel_description.maiKeyElements[i];
                f32 default_value = ICEElementDescriptions[element_number].GetDefaultFloat();
                mCubics[element_number].SetValDesired(default_value);
                mCubics[element_number].SetVal(default_value);
                mCubics[element_number].SetdValDesired(0.0f);
                mCubics[element_number].SetdVal(0.0f);
                mCubics[element_number].MakeCoeffs();
            }
        }

        s32 num_intervals = channel_description.miNumIntervalElements;
        for (s32 i = 0; i < num_intervals; ++i)
        {
            s32 element_number = channel_description.maiIntervalElements[i];
            mValues[element_number] = GetValue(element_number, channel.GetCurrentInterval());
        }
    }

    f32 size = end - start;
    CGS_ASSERT_AT(size > ICE_EPSILON, "size > ICE_EPSILON", CGS_ARTIST_FILE_ICEDATA_CPP, 2473);
    f32 norm_param = (param - start) / size;
    s32 num_keys = channel_description.miNumKeyElements;
    for (s32 i = 0; i < num_keys; ++i)
    {
        s32 element_number = channel_description.maiKeyElements[i];
        f32 value_float = mCubics[element_number].GetVal(norm_param);
        if (ICEElementDescriptions[element_number].IsFloat())
            mValues[element_number].Set(value_float);
        else
            mValues[element_number].Set(ICEMath::RoundFloatToInt(value_float));
    }

    return new_interval;
}

// ---------------------------------------------------------------------------
// ICETake::SetParameter(f32 lfParameter, bool lbForce, bool lbWrap)
//   (PUBLIC overload)   @0x82534118  (X360 sub_82534118)
//
// ⭐ THE TAKE-LEVEL PLAYBACK DRIVER. This is what BrnDirector::KeyAnimController
// (Prepare + Update) and BrnDirector::ICEWrapper::PlayMovie call once per frame to
// advance a camera take; the private per-channel SetParameter above is its worker.
//
// Structure, instruction for instruction from 0x82534118:
//   1. clamp lfParameter into [0,1] with the fsel pair at 0x82534130-0x82534160
//      (f29 = flt_82001CC0 = 0.0f low bound, f31 = flt_82001C98 = 1.0f high bound
//      -- the same two rodata slots ICEChannel::GetIntervalBracket stores as its
//      0.0/1.0 bracket). That is ICEMath::Clamp(v, 0, 1).
//   2. unless lbForce, bail out when the clamped value already equals mfParameter
//      -- but STILL fall through the common tail, which stores
//      mbNewSubTakeThisFrame = 0 and returns 0 (`beq cr6, loc_825342C4`).
//   3. store mfParameter, then choose one of two paths on the ASSEMBLY channel
//      (channel 10, read as `lhz r11, 0x176(r31)` == mChannels[10].mu16Intervals):
//        * assembly channel empty OR lbWrap -> drive all 12 channels at
//          mfParameter with the caller's lbForce (loc_825342A0).
//        * otherwise -> the assembly path below.
//   4. assembly path: advance channel 10 first and keep its "changed" result; that
//      result is BOTH the return value and mbNewSubTakeThisFrame. Then, if the
//      take says it has a sub-take (element 47 CONTAINS_SUBTAKE), bind the sub-take
//      named by element 46 (TAKE_NUMBER, the guid) and map the assembly-local
//      parameter into the sub-take's own timeline:
//              sub = (param - assemblyIntervalStart) * (takeLen / subTakeLen)
//                    + element45 (TAKE_START)
//          clamped into [0,1] and stored as mfSubParameter. Every channel except 10
//          is then advanced at mfSubParameter if it is flagged sub-take-sourced
//          (mxSubTakeChannels bit) or at mfParameter otherwise; a sub-take-sourced
//          channel is forced when EITHER the assembly channel changed this frame or
//          the caller asked (0x8253424C-0x82534264).
//      If there is no sub-take, the two SHAKE elements (17 SHAKE_AMPLITUDE and
//      18 SHAKE_FREQUENCY, `stfs f29, 0x58/0x5C(r31)`) are zeroed instead.
//
// The three element indices are pinned by the mValues[] base (+0x14, 4-byte
// stride): 0xD0 -> [47] CONTAINS_SUBTAKE, 0xCC -> [46] TAKE_NUMBER, 0xC8 -> [45]
// TAKE_START -- all three are channel-10 (ASSEMBLY) elements in the schema table at
// the top of this TU, which is exactly what an assembly track needs.
// ---------------------------------------------------------------------------
bool ICETake::SetParameter(f32 lfParameter, bool lbForce, bool lbWrap)
{
    const f32 lfClamped = ICEMath::Clamp(lfParameter, 0.0f, 1.0f);

    // The channel-10 result: the return value AND mbNewSubTakeThisFrame. Stays
    // false on the all-channels path and on the unchanged-parameter early-out.
    bool assemChnlNewInterval = false;

    if (lbForce || mfParameter != lfClamped)
    {
        mfParameter = lfClamped;

        if (!mChannels[KI_ICE_ASSEMBLY_CHANNEL].HasData() || lbWrap)
        {
            // No assembly track (or the caller asked for the flat drive): every
            // channel runs on the take's own parameter.
            for (s32 liChannel = 0; liChannel < eICE_NUM_CHANNELS; ++liChannel)
            {
                SetParameter(liChannel, lfClamped, lbForce);
            }
        }
        else
        {
            assemChnlNewInterval = SetParameter(KI_ICE_ASSEMBLY_CHANNEL, lfClamped, lbForce);

            if (GetValue(KI_ICE_ELEMENT_CONTAINS_SUBTAKE).GetSignedInt() != 0)
            {
                // Bind the sub-take the assembly track currently names (not forced:
                // this is the per-frame follow, not a seek).
                SetSubTake(GetValue(KI_ICE_ELEMENT_TAKE_NUMBER).GetSignedInt(), false);

                f32 sub_param;
                if (mpSubTakeData != 0)
                {
                    const f32 sub_start = GetValue(KI_ICE_ELEMENT_TAKE_START).GetFloat();
                    const f32 top_start = mChannels[KI_ICE_ASSEMBLY_CHANNEL].GetIntervalStart();
                    const f32 sub_coef = mpTakeData->GetLength() / mpSubTakeData->GetLength();

                    sub_param = (lfClamped - top_start) * sub_coef + sub_start;
                }
                else
                {
                    sub_param = lfClamped;
                }
                mfSubParameter = ICEMath::Clamp(sub_param, 0.0f, 1.0f);

                for (s32 liChannel = 0; liChannel < eICE_NUM_CHANNELS; ++liChannel)
                {
                    if (liChannel == KI_ICE_ASSEMBLY_CHANNEL)
                        continue;

                    if ((mxSubTakeChannels & (1 << liChannel)) != 0)
                    {
                        SetParameter(liChannel, mfSubParameter,
                                     assemChnlNewInterval || lbForce);
                    }
                    else
                    {
                        SetParameter(liChannel, mfParameter, lbForce);
                    }
                }
            }
            else
            {
                // No sub-take under the playhead: silence the shake pair.
                mValues[KI_ICE_ELEMENT_SHAKE_AMPLITUDE] = 0.0f;
                mValues[KI_ICE_ELEMENT_SHAKE_FREQUENCY] = 0.0f;
            }
        }
    }

    mbNewSubTakeThisFrame = assemChnlNewInterval;
    return assemChnlNewInterval;
}

} // namespace ICE

// ============================================================================
// ICE::ICETakeData::SaveData -- the debug XML/text dumper. Walks the take through
// a scratch ICETake and prints
// the decoded values via ICEFileHandler::FilePrintf. NOT the binary byte-stream
// writer (that is SetDataPointers / ComputeActualSize).
// ============================================================================
namespace ICE
{

// ICE::Precision -- number of significant decimal digits to display for a value.
// The integer magnitude scan starts at seven digits and reduces the budget by
// one per power of ten, to a minimum of one. The extraction loop shifts the
// fractional part one place per iteration until it reaches zero or runs out
// of budget. Keep each multiply and subtract in single precision, as on
// the native processor.
int Precision(f32 lfValue)
{
    // ARTIST 0x8252C440 and 0x8252C4A8 round each decimal shift to f32.

    // The integer magnitude bounds the fractional digits extracted.
    f32 lfScaled = lfValue;
    s32 liDigitBudget = 7;
    while (lfScaled > 1.0f)
    {
        if (liDigitBudget <= 1)
            break;
        lfScaled = lfScaled * 0.1f;
        --liDigitBudget;
    }

    s32 liResult = 1;

    // Fractional part of the input value via truncate-then-floor: (f32)(s32)x
    // truncates toward zero; if the truncation rose above the value (negative case)
    // step it down by one to get the true floor.
    f32 lfFloor = (f32)(s32)lfValue;
    if (lfFloor > lfValue)
        lfFloor = lfFloor - 1.0f;
    f32 lfFraction = lfValue - lfFloor;

    if (liDigitBudget > 1)
    {
        do
        {
            if (lfFraction == 0.0f)
                break;

            const f32 lfShifted = lfFraction * 10.0f;
            ++liResult;

            f32 lfDigitFloor = (f32)(s32)lfShifted;
            if (lfDigitFloor > lfShifted)
                lfDigitFloor = lfDigitFloor - 1.0f;

            lfFraction = lfShifted - lfDigitFloor;
        }
        while (liResult < liDigitBudget);
    }

    return liResult;
}

void ICETakeData::SaveData(ICEFileHandler* lpHandler, s32 liTakeNumber)
{
    ICETake lTake;
    lTake.SetDataPointers(this, false);   // bind live pointers over this take's data

    // ---- Header tags ----
    lpHandler->FilePrintf("<DATASIZE>%d</DATASIZE>\n", ComputeActualSize());
    lpHandler->FilePrintf("<TAKE_NUMBER>%d</TAKE_NUMBER>\n", liTakeNumber);
    lpHandler->FilePrintf("<LENGTH>%f</LENGTH>\n", mfLength);

    // ---- Per-channel descriptions ----
    for (s32 liChannel = 0; liChannel < 12; ++liChannel)
    {
        const u16 lu16NumIntervals = GetNumIntervals(liChannel);
        const u16 lu16NumKeys = GetNumKeys(liChannel);
        if (lu16NumIntervals != 0)
        {
            lpHandler->FilePrintf(
                "<CHANNEL_DESCRIPTION name=\"%s\" index=\"%d\"> <NUMINTERVALS>%d</NUMINTERVALS>"
                "  <NUMKEYS>%d</NUMKEYS></CHANNEL_DESCRIPTION>\n",
                gaICEElementChannels[liChannel].mpName,
                liChannel,
                lu16NumIntervals,
                lu16NumKeys);
        }
    }

    // ---- Per-channel key-index + parameter dumps (from the runtime channels) ----
    for (s32 liChannel = 0; liChannel < 12; ++liChannel)
    {
        // The loop count is the channel's interval count taken from the take header
        // (mElementCounts[ch].mu16Intervals). The bracket reads below use the runtime
        // channel the scratch take bound (GetNumIntervals/GetKeyData/GetNumKeys/
        // GetParameterData), exactly as the asm reads the bound ICEChannel.
        const u16 lu16Intervals = mElementCounts[liChannel].mu16Intervals;
        if (lu16Intervals == 0)
            continue;

        lpHandler->FilePrintf("<CHANNEL name=\"%s\" index=\"%d\">",
                              gaICEElementChannels[liChannel].mpName, liChannel);

        // --- KEY_INDICIES: the key index at the left edge of each interval ---
        lpHandler->FilePrintf("<KEY_INDICIES>");
        for (u16 lu16Interval = 0; lu16Interval < lu16Intervals; ++lu16Interval)
        {
            lpHandler->FilePrintf("<INTERVAL_KEY interval=\"%d\">%d</INTERVAL_KEY>\n",
                                  lu16Interval, lTake.GetIntervalKey(liChannel, lu16Interval));
        }
        lpHandler->FilePrintf("</KEY_INDICIES>");

        // --- PARAMETERS: the unit-interval parameter at each interval start ---
        // The last pass (interval == count) prints the implicit 1.0 end parameter.
        lpHandler->FilePrintf("<PARAMETERS>");
        for (u16 lu16Interval = 0; lu16Interval <= lu16Intervals; ++lu16Interval)
        {
            lpHandler->FilePrintf("<INTERVAL_START interval=\"%d\">%f</INTERVAL_START>",
                                  lu16Interval, lTake.GetIntervalStart(liChannel, lu16Interval));
        }
        lpHandler->FilePrintf("</PARAMETERS>");

        lpHandler->FilePrintf("</CHANNEL>");
    }

    // ---- Per-element value dumps ----
    for (s32 liElement = 0; liElement < eICE_NUM_ELEMENTS; ++liElement)
    {
        const ICEElementDescription& lrDesc = ICEElementDescriptions[liElement];

        // An interval element (index >= 28) has a value per interval, a key element one per key.
        const s32 liChannel = lrDesc.miChannelNumber;
        const s32 liCount   = (liElement < 28) ? GetNumKeys(liChannel) : GetNumIntervals(liChannel);
        if (liCount <= 0)
            continue;

        const char* lpcName = lrDesc.mpTag;
        lpHandler->FilePrintf("<ELEMENT name=\"%s\" index=\"%d\">\n", lpcName, liElement);

        for (s32 liValue = 0; liValue < liCount; ++liValue)
        {
            lpHandler->FilePrintf("<VALUE index=\"%d\">", liValue);

            if (lrDesc.IsFloat())
            {
                // FIXED/FLOAT: read the decoded scalar (FIXED is dequantised to float;
                // FLOAT is the native word reinterpreted), then format via ICE::Precision.
                const f32 lfValue = lTake.GetValueFloat(liElement, (u16)liValue);

                // ARTIST passes the digit count as an int to the first %f (r5, 0x82533154) and the value's bits to the %x
                // (r7, 0x8253314C).
                lpHandler->FilePrintf("<FLOAT precision=\"%f\" string=\"%f\">%x</FLOAT>",
                                      Precision(lfValue), lfValue, reinterpret_cast<const u32&>(lfValue));
            }
            else if (lrDesc.mDataType == eICE_HASH)
            {
                const s32 liRaw = lTake.GetValueInt(liElement, (u16)liValue);
                // FLAG (shipped quirk): the asm suppresses <HASH> output for the single
                // eICE_HASH element EVENT_TAG (ICEElementDescriptions[41]) via the guard
                // `&ICEElementDescriptions[41] != &lrDesc`. Since 41 is the ONLY HASH
                // element this means <HASH> is effectively never emitted; preserved verbatim.
                // The event tag (41): ARTIST compares its address with the element's as a signed word (0x82533194), the loop index's test.
                if (41 != liElement)
                {
                    lpHandler->FilePrintf("<HASH>%x</HASH>", liRaw);
                }
            }
            else   // eICE_INT / eICE_UINT (token-table lookup)
            {
                bool lbPrinted = false;
                const s32 liRaw = lTake.GetValueInt(liElement, (u16)liValue);

                if (lrDesc.mpTokens != 0)
                {
                    if (liRaw < lrDesc.miTokens)
                    {
                        lpHandler->FilePrintf("<INT text=\"%s\">%d</INT>", lrDesc.mpTokens[liRaw], liRaw);
                        lbPrinted = true;
                    }
                    else
                    {
                        CGS_FAIL_STREAM_AT("Could not find token value" << liRaw << "saving" << lpcName << ".\n",
                                           CGS_ARTIST_FILE_ICEDATA_CPP, 1401);
                    }
                }

                if (!lbPrinted)
                {
                    lpHandler->FilePrintf("<UNKNOWN>%d</UNKNOWN>", liRaw);
                }
            }

            lpHandler->FilePrintf("</VALUE>\n");
        }

        lpHandler->FilePrintf("</ELEMENT>\n");
    }

    // ---- Unbind the scratch take ----
    lTake.SetDataPointers(0, false);
}

} // namespace ICE

#undef CGS_ARTIST_FILE_ICEDATA_CPP
#undef CGS_ARTIST_FILE_ICEDATA_HPP
