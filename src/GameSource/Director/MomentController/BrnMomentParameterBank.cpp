// Out-of-line bodies for BrnDirector::MomentParameterBank -- the fixed bank of pre-authored
// per-moment tuning records MomentController::NewMoment hands to a freshly-allocated moment.
//
// Bodied here:
//   BrnDirector::MomentParameterBank::Construct
//   BrnDirector::MomentParameterBank::GetParameters
//
// ============================================================================================
// ODR RECONCILE, 2026-08-23 (jump/stunt cutaway-camera wave). THIS TU USED TO BE A FORK.
//
// It did not include BrnMomentParameterBank.h at all. Instead it re-declared, LOCALLY, its own
//   struct Moment { struct Parameters {}; };
//   struct MomentHardStop / MomentBystanderSeesAction / MomentTumbling  (each with a nested
//                                                                        Parameters)
//   class  MomentParameterBank { ... };
// -- i.e. six types that all have real homes elsewhere, one of them (MomentParameterBank) held
// BY VALUE inside MomentController. Two concrete consequences, both real:
//
//   1. THE CLASS-KEY ODR FORK the GROUP F DELETE-WHEN named. BrnMoment.h spells
//      `class Moment::Parameters`; this file spelled `struct`. MSVC mangles the class key into
//      the name, so GetParameters was emitted here as `...@@QEAAPEAUParameters@Moment@...`
//      (U == struct) while every caller compiled against the header referenced
//      `...PEAVParameters@Moment@...` (V == class). Two symbols for one function: the caller's
//      would have been UNRESOLVED the moment anything called it through the real header.
//
//   2. THE FIELD NAMES WERE SWAPPED, AND THE VALUES HAD BEEN "FIXED" TO COMPENSATE.
//      The fork spelled the bystander record {mbClose, mbTakedown, mbCrash} and the tumbling
//      record {meCameraType, mbTakedown, mbCrash}. The the declaration (and the real homes) have
//      {mbCloseCamera, mbCrashMoment, mbTakedownMoment} and {meSubType, mbCrashMoment,
//      mbTakedownMoment} -- i.e. CRASH IS THE FIRST BOOL, TAKEDOWN THE SECOND, in both.
//      Because the fork had them the other way round, two entries carried FLAG comments
//      announcing that "ARTIST disagrees with our prior value" and flipped the value to match
//      the console code byte. Those FLAGs were the SYMPTOM, not a finding: the bytes were always right,
//      the labels were wrong. Read with the correct names,'s final stores are
//      exactly what each parameter ID is called --
//          BYSTANDER_CLOSE_TAKEDOWN_ONLY  -> close=1  crash=0  takedown=1
//          BYSTANDER_FAR_CRASH_ONLY       -> close=0  crash=1  takedown=0
//          TUMBLING_*_CRASH_ONLY          -> crash=1  takedown=0
//          TUMBLING_*_TAKEDOWN_ONLY       -> crash=0  takedown=1
//      -- which the swapped names made read as nonsense. EVERY BYTE THIS FILE WRITES IS
//      UNCHANGED BY THIS COMMIT; only the names and the types are now the real ones.
// ============================================================================================
//
// Console layout (the store offsets -- provenance only; nothing here casts by them):
//     +0x00 f32   mParamsHardStopDefault.mfDuration
//     +0x04 f32   mParamsHardStopDefault.mfSpeedDiffThreshold
//   +0x08..0x0A mParamsBystanderCloseTakedownOnly            (3 bools)
//   +0x0B..0x0D mParamsBystanderFarCrashOnly                 (3 bools)
//   +0x10 +0x18 +0x20 +0x28 +0x30 +0x38 +0x40   the seven tumbling records (8 bytes each:
//                                               s32 subtype at +0, bools at +4 / +5)
//   sizeof == 0x48 == 72. The 2-byte hole at +0x0E..+0x0F is the alignment the compiler
//   inserts between the last 3-byte bystander record and the 4-byte-aligned tumbling block;
//   the fork spelled it as an explicit `u8 mPadE[2]` member, which is not needed once the real
//   records are used.
//
// FAITHFUL OMISSION (unchanged from the fork, restated so it is not mistaken for a defect):
// the console code emits each record's `Parameters::Construct()` defaults inline and then immediately
// overwrites EVERY field of that record with the explicit value below -- verified store-for-
// store for all nine records. The defaults are therefore dead stores with no observable
// effect. Calling the real Parameters::Construct() here would add two unresolved externals
// (both are declaration-only, their own ledger functions) and change nothing, so the explicit
// assignment is written directly, as before.
//
// VERIFIED 2026-08-23 (was carried as an unchecked inherited value): the two hard-stop floats
// are READ, not guessed. The exported listing carries no read-only data, so the console
// image was unpacked and the two read-only-data slots read directly --
//     3.0f -> mfDuration            (+0x00)
//     5.0f -> mfSpeedDiffThreshold  (+0x04)
// which matches what this TU has always shipped. The NAMES are the declaration's

#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/MomentController/BrnMomentParameterBank.h"

namespace BrnDirector
{

// The console bank is 0x48 bytes with the records at the offsets in the banner above. On this
// host the records are the real ones and the layout is checked by SHAPE, not by displacement.
CGS_STATIC_ASSERT((sizeof(MomentHardStop::Parameters) == 8),
              "MomentHardStop::Parameters layout drift");
CGS_STATIC_ASSERT((sizeof(MomentBystanderSeesAction::Parameters) == 3),
              "MomentBystanderSeesAction::Parameters layout drift");
CGS_STATIC_ASSERT((sizeof(MomentTumbling::Parameters) == 8),
              "MomentTumbling::Parameters layout drift");
CGS_STATIC_ASSERT((sizeof(MomentParameterBank) == 72),
              "MomentParameterBank layout drift");

// Seed all nine authored records. Store order below is the console's.
void MomentParameterBank::Construct()
{
    mParamsHardStopDefault.mfDuration           = 3.0f;   // +0x00
    mParamsHardStopDefault.mfSpeedDiffThreshold = 5.0f;   // +0x04

    // +0x08..0x0A -- final stores 1 / 0 / 1.
    mParamsBystanderCloseTakedownOnly.mbCloseCamera    = true;
    mParamsBystanderCloseTakedownOnly.mbCrashMoment    = false;
    mParamsBystanderCloseTakedownOnly.mbTakedownMoment = true;

    // +0x0B..0x0D -- final stores 0 / 1 / 0.
    mParamsBystanderFarCrashOnly.mbCloseCamera    = false;
    mParamsBystanderFarCrashOnly.mbCrashMoment    = true;
    mParamsBystanderFarCrashOnly.mbTakedownMoment = false;

    // +0x10 -- subtype 0, crash only.
    mParamsTumblingTruckingSideCrashOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_TRUCKING_SIDE;
    mParamsTumblingTruckingSideCrashOnly.mbCrashMoment    = true;
    mParamsTumblingTruckingSideCrashOnly.mbTakedownMoment = false;

    // +0x18 -- subtype 0, takedown only.
    mParamsTumblingTruckingSideTakedownOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_TRUCKING_SIDE;
    mParamsTumblingTruckingSideTakedownOnly.mbCrashMoment    = false;
    mParamsTumblingTruckingSideTakedownOnly.mbTakedownMoment = true;

    // +0x20 -- subtype 1, crash only.
    mParamsTumblingTruckingFrontCrashOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_TRUCKING_FRONT;
    mParamsTumblingTruckingFrontCrashOnly.mbCrashMoment    = true;
    mParamsTumblingTruckingFrontCrashOnly.mbTakedownMoment = false;

    // +0x28 -- subtype 2, crash only.
    mParamsTumblingFollowCrashOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_FOLLOW;
    mParamsTumblingFollowCrashOnly.mbCrashMoment    = true;
    mParamsTumblingFollowCrashOnly.mbTakedownMoment = false;

    // +0x30 -- subtype 3, crash only.
    mParamsTumblingLeadCrashOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_LEAD;
    mParamsTumblingLeadCrashOnly.mbCrashMoment    = true;
    mParamsTumblingLeadCrashOnly.mbTakedownMoment = false;

    // +0x38 -- subtype 3, takedown only.
    mParamsTumblingLeadTakedownOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_LEAD;
    mParamsTumblingLeadTakedownOnly.mbCrashMoment    = false;
    mParamsTumblingLeadTakedownOnly.mbTakedownMoment = true;

    // +0x40 -- subtype 4, crash only.
    mParamsTumblingSideCrashOnly.meSubType =
        MomentTumbling::Parameters::E_SUBTYPE_SIDE;
    mParamsTumblingSideCrashOnly.mbCrashMoment    = true;
    mParamsTumblingSideCrashOnly.mbTakedownMoment = false;
}

// Return the stored record for an id; NULL for E_PARAM_NONE (which is what every
// moment the roaming state registers asks for, so a NULL Parameters* reaching SetParameters is
// the console's own normal case, not a failure).
Moment::Parameters* MomentParameterBank::GetParameters(EMomentParamID leMomentParamID)
{
    // The ARTIST switch joins at 0x821F7500 with the selected pointer in r31.
    Moment::Parameters* lpParameters = NULL;
    switch (leMomentParamID)
    {
        case E_PARAM_NONE:
            lpParameters = NULL;
            break;
        case E_PARAM_HARD_STOP_DEFAULT:
            lpParameters = &mParamsHardStopDefault;
            break;
        case E_PARAM_BYSTANDER_CLOSE_TAKEDOWN_ONLY:
            lpParameters = &mParamsBystanderCloseTakedownOnly;
            break;
        case E_PARAM_BYSTANDER_FAR_CRASH_ONLY:
            lpParameters = &mParamsBystanderFarCrashOnly;
            break;
        case E_PARAM_TUMBLING_TRUCKING_SIDE_CRASH_ONLY:
            lpParameters = &mParamsTumblingTruckingSideCrashOnly;
            break;
        case E_PARAM_TUMBLING_TRUCKING_SIDE_TAKEDOWN_ONLY:
            lpParameters = &mParamsTumblingTruckingSideTakedownOnly;
            break;
        case E_PARAM_TUMBLING_TRUCKING_FRONT_CRASH_ONLY:
            lpParameters = &mParamsTumblingTruckingFrontCrashOnly;
            break;
        case E_PARAM_TUMBLING_FOLLOW_CRASH_ONLY:
            lpParameters = &mParamsTumblingFollowCrashOnly;
            break;
        case E_PARAM_TUMBLING_LEAD_CRASH_ONLY:
            lpParameters = &mParamsTumblingLeadCrashOnly;
            break;
        case E_PARAM_TUMBLING_LEAD_TAKEDOWN_ONLY:
            lpParameters = &mParamsTumblingLeadTakedownOnly;
            break;
        case E_PARAM_TUMBLING_SIDE_CRASH_ONLY:
            lpParameters = &mParamsTumblingSideCrashOnly;
            break;
        default:
            CGS_FAIL_AT("unhandled parameter type", "..\\..\\..\\GameSource\\Director/MomentController/BrnMomentParameterBank.cpp", 195);
            break;
    }
    return lpParameters;
}

} // namespace BrnDirector
