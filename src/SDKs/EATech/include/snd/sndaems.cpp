// ============================================================================
// SDKs/EATech/include/snd/sndaems.cpp
//
// Snd9::Aems AEMS module-bank manager bodies. Reconstructed from
// BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for every offset,
// width and side-effect. No LegacySrc source and no DecFIGS DWARF exist for this TU.
//   Snd9::Aems::BeginRemoveModuleBank    @ 0x82B72250
//   Snd9::Aems::IsModuleBankRemoved      @ 0x82B71720
//   Snd9::Aems::SetSamplePlayerFactory   @ 0x82B6FCD0
//
// The `_savegprlr_23` / `_restgprlr_23` calls in the pseudocode are the compiler's
// register save/restore prologue/epilogue helpers -- not source-level calls -- so
// they are dropped. System::spInstance (ARTIST 0x83271928) is the shared rwaudio System singleton (same
// global reached by Decoder.cpp / PlugIn.cpp), whose Lock/Unlock guard the registry
// walks and whose deferred-command ring receives the queued remove command.
// ============================================================================

#include "SDKs/EATech/include/snd/sndaems.h"
#include "SDKs/EATech/include/snd/sndsys.h" // SNDSYS_entercritical / SNDSYS_leavecritical

#include "SDKs/Csis/CsisClass.h"   // Csis::ClassHandle, Csis::ClassClientNode, Csis::Class::UnsubscribeConstructorFast
#include "SDKs/Csis/CsisFunction.h"
#include "SDKs/Csis/CsisFunctionHandle.h"
#include "SDKs/Csis/CsisGlobalVariable.h"
#include "SDKs/Csis/CsisGlobalVariableHandle.h"
#include "rw/audio/core/PlugIn.h"  // rw::audio::core::System (Lock / Unlock / Free + command ring)
#include "rw/audio/core/TimerHandle.h"
#include "rw/audio/core/TimerManager.h"

#include <algorithm>
#include <cmath>
#include "types.hpp"
#include <cstring>
#include <limits>

// iSNDrandom and iSNDsin belong to the audio MAP's other bulk object (rwaudiocore_9), not to the AEMS object: see
// sndrandom.cpp. The MAP lists both with C++ linkage (?iSNDrandom@@YAIXZ, ?iSNDsin@@YAHH@Z).
u32 iSNDrandom();
int iSNDsin(int aiAngle);
// The audio MAP lists SNDAEMSI_CreateModuleInstance with C++ linkage and the Csis constructor-client signature
// (?SNDAEMSI_CreateModuleInstance@@YAXPAVClass@Csis@@PATParameter@2@PAX@Z).
void SNDAEMSI_CreateModuleInstance(Csis::Class* apClass,
                                   Csis::Parameter* apParameters,
                                   void* apModule);

// The audio MAP names the AEMS update callbacks' state types in namespace AemsDef
// (?SNDAEMSI_UpdateClassDestructor@@YAHPAUClassDestructorState@AemsDef@@@Z and its siblings
// UpdateClassData / UpdateGlobalVariable / UpdateFunction). The four blocks below are the per-instance
// Csis subscription records that the client callbacks beneath them fill, at the offsets ARTIST's asm encodes.
namespace AemsDef
{
struct ClassDestructorState
{
    Csis::ClassClientNode mClient;
    u32 muTriggered;
};

struct ClassDataState
{
    Csis::ClassClientNode mClient;
    u8 muParameterCount;
    s32 maParameters[1];
};

struct GlobalVariableState
{
    Csis::GlobalVariableHandle mHandle;
    Csis::GlobalVariableSubscriber mClient;
    Csis::Parameter mValue;
};

struct FunctionState
{
    Csis::Function mFunction;
    Csis::Function::Subscriber mClient;
    u8 muParameterCount;
    u8 mbTriggered;
    Csis::Parameter maParameters[1];
};

CGS_STATIC_ASSERT(offsetof(ClassDestructorState, muTriggered) == 0x10, "ARTIST destructor flag");
CGS_STATIC_ASSERT(offsetof(ClassDataState, maParameters) == 0x14, "ARTIST class data");
CGS_STATIC_ASSERT(offsetof(GlobalVariableState, mValue) == 0x18, "ARTIST global value");
CGS_STATIC_ASSERT(offsetof(FunctionState, maParameters) == 0x1C, "ARTIST function parameters");
}

// The state types of the table callbacks that follow, in namespace AemsDef as the audio MAP names them
// (?SNDAEMSI_updatecounter@@YAHPAUCOUNTERSTATE@AemsDef@@@Z and the rest of the group). Every offset is the one
// ARTIST's asm for that callback encodes; the byte-sized fields are read with lbz.
namespace AemsDef
{
struct CREATESTATE
{
    s32 miFlag; // +0x00
};

struct PLAYERINPUT
{
    u8 muSelector;
    u8 maPadding[3];
    s32 miPrevious;
    s32 miValue;
};

// The sample-player component's state (the audio MAP names it PLAYERSTATE): the player callbacks, the destroy
// callback and the sample-player factory's input accessor all read it.
struct PLAYERSTATE
{
    Snd9::Aems::ModuleBank* mpBank;
    const s32* mpSampleSelectorTable;
    Snd9::IAemsSamplePlayer* mpPlayer;
    s8 miCurrentControl; // ARTIST 0x82B72D50 sign-extends it (`lbz ; extsb`) before comparing it with the clamped control
    u8 muPreviousControl;
    u8 muInputCount;
    u8 mbHasSampleOutputs;
    u8 maPadding1C[1];
    u8 muOutputCount;
    u8 maPadding1E[2];
    s32 miSampleIndex;
    s32 miDesiredControl;
    PLAYERINPUT maInputs[1];
};

CGS_STATIC_ASSERT((sizeof(PLAYERINPUT) == 12), "native AEMS player input");
CGS_STATIC_ASSERT((offsetof(PLAYERSTATE, maInputs) == 0x1C), "native AEMS player block");

// The destroy callback's state sits miDestroyDataOffset bytes into every module instance (CreateModuleInstance fills
// the first three words, BeginRemoveModuleBank sets the flag).
struct DESTROYSTATE
{
    Snd9::Aems::ModuleRecord* mpModule; // +0x00
    u8* mpInstance;                     // +0x04
    Csis::Class* mpClass;               // +0x08
    s32 miDestroyPending;               // +0x0C
};

struct CallFunctionState
{
    struct Range
    {
        s32 miMinimum;
        s32 miMaximum;
    };

    Csis::Function mFunction; // +0x00
    u8 mbHasRanges;           // +0x08
    u8 muParameterCount;      // +0x09
    Range maRanges[1];        // +0x0C: muParameterCount ranges when mbHasRanges, then the call flag and the parameters
};

struct ControlClassState
{
    struct Range
    {
        s32 miMinimum;
        s32 miMaximum;
    };

    Csis::ClassHandle mHandle; // +0x00
    Csis::Class* mpClass;      // +0x08
    u8 mbHasRanges;            // +0x0C
    u8 muParameterCount;       // +0x0D
    Range maRanges[1];         // +0x10: ranges, then the create flag, the release flag and the parameters
};

struct SetGlobalVariableState
{
    Csis::GlobalVariableHandle mHandle; // +0x00
    s32 miMinimum;                      // +0x08
    s32 miMaximum;                      // +0x0C
    s32 miPrevious;                     // +0x10
    s32 miInput;                        // +0x14
};

struct COUNTERSTATE
{
    s32 miMinimum; // +0x00
    s32 miMaximum; // +0x04
    s32 miCurrent; // +0x08
    s8 miStep;     // +0x0C (lbz ; extsb)
    s32 miEnabled; // +0x10
    s32 miInput;   // +0x14
};

struct RANDOMSTATE
{
    s32 miMinimum; // +0x00
    s32 miRange;   // +0x04
    s32 miCurrent; // +0x08
    s32 miTrigger; // +0x0C
};

struct RANDOMSHUFFLESTATE
{
    u16 muTriggerOffset; // +0x00
    u8 muValueWidth;     // +0x02
    s8 miCycleComplete;  // +0x03 (lbz ; extsb)
    s32 miBase;          // +0x04
    u16 muCursor;        // +0x08
    u16 muLimit;         // +0x0A
    s32 miCurrent;       // +0x0C
    u8 maValues[1];      // +0x10: bytes, or halfwords when muValueWidth is not 1
};

struct RANDOMWEIGHTEDSTATE
{
    const s8* mpWeights; // +0x00: the weights start 0x10 bytes into the table
    s32 miBase;          // +0x04
    s32 miCount;         // +0x08
    s32 miCurrent;       // +0x0C
    s32 miTrigger;       // +0x10
};

struct DELAYTRIGSTATE
{
    f32 mfElapsed;            // +0x00
    u8 mbOutput;              // +0x04
    s32 miTrigger;            // +0x08
    s32 miDelayMilliseconds;  // +0x0C
};

struct MERGETRIGSTATE
{
    u8 muInputCount;  // +0x00
    s32 maInputs[1];  // +0x04
};

struct ENVELOPESTATE
{
    struct Point
    {
        f32 mfValue; // +0x00
        f32 mfTime;  // +0x04
    };

    u16 muControlOffset;  // +0x00
    s8 miPreviousControl; // +0x02 (ARTIST 0x82B707E4 tests it against 0 with `cmplwi cr6`: a signed byte, see RANGETRIGSTATE)
    u8 muPoint;           // +0x03
    f32 mfTimeRemaining;  // +0x04
    f32 mfStep;           // +0x08
    f32 mfValue;          // +0x0C
    u8 muPointCount;      // +0x10
    u16 muReleasePoint;   // +0x12
    Point maPoints[1];    // +0x14
};

struct TABLEHEADER
{
    u8 muElementType;   // +0x00: 1 is a signed byte, 2 a signed halfword, anything else a word
    u16 muElementCount; // +0x02
    s32 miMinimum;      // +0x04
    s32 miMaximum;      // +0x08
    f32 mfScale;        // +0x0C
    u8 maValues[1];     // +0x10
};

struct TABLESTATE
{
    const TABLEHEADER* mpTable; // +0x00
    s32 miPreviousInput;        // +0x04
    s32 miOutput;               // +0x08
    s32 miInput;                // +0x0C
};

struct DELAYLINESTATE
{
    u16 muInputOffset; // +0x00
    u16 muLength;      // +0x02
    u16 muWrite;       // +0x04
    u16 muRead;        // +0x06
    s32 miPreviousDelay; // +0x08
    s32 maSamples[1];  // +0x0C
};

struct DELAYLINEINPUT
{
    s32 miValue; // +0x00
    s32 miDelay; // +0x04
};

struct SCALESTATE
{
    u8 muInputCount; // +0x00
    f32 mfScale;     // +0x04
    s32 maInputs[1]; // +0x08
};

struct SCALE2STATE
{
    f32 mfScale;  // +0x00
    s32 miInput0; // +0x04
    s32 miInput1; // +0x08
};

struct ADDSTATE
{
    u8 muInputCount; // +0x00
    s32 maInputs[1]; // +0x04
};

struct ADDMAXSTATE
{
    u8 muInputCount; // +0x00
    s32 miMaximum;   // +0x04
    s32 maInputs[1]; // +0x08
};

struct OSCILLATORSTATE
{
    u8 muWaveform;    // +0x00
    f32 mfPhase;      // +0x04
    s32 miFrequency;  // +0x08
    s32 miAmplitude;  // +0x0C
};

struct RAMPSTATE
{
    f32 mfCurrent;        // +0x00
    f32 mfDeltaPerTick;   // +0x04
    s32 miPreviousTarget; // +0x08
    s32 miPreviousDuration; // +0x0C
    s32 miDuration;       // +0x10
    s32 miTicks;          // +0x14
    s32 miTarget;         // +0x18
};

struct RANGETRIGSTATE
{
    s32 miEnterMinimum; // +0x00
    s32 miEnterMaximum; // +0x04
    s32 miResetMinimum; // +0x08
    s32 miResetMaximum; // +0x0C
    // ARTIST 0x82B70664..0x82B7066C tests the byte with `lbz ; cmplwi cr6,r10,0 ; bne cr6` and no extsb. The size-build compiler
    // (cl 14.00.6502 /Os, as the whole snd folder is built, see build_x360.py) emits exactly that for a SIGNED byte
    // test and a cr0 `cmplwi` for an unsigned one (toy-verified), so the flag is a signed char like COUNTERSTATE::miStep.
    s8 mbLatched;       // +0x10
    u8 mbOutput;        // +0x11
    u8 maPadding[2];    // +0x12
    s32 miInput;        // +0x14
};

// ARTIST 0x82B70730..778: trigger offset halfword +0, count byte +2, current state word +4.
struct STATEGENSTATE
{
    u16 muTriggerOffset; // +0x00
    u8 muCount;          // +0x02
    u8 muPadding;        // +0x03
    s32 miCurrent;       // +0x04
    s32 maStates[1];     // +0x08
};

struct DEMUXSTATE
{
    u8 muOutputCount;        // +0x00
    u8 muPadding;            // +0x01
    s16 miPreviousSelection; // +0x02
    s32 miSelection;         // +0x04
    s32 maValues[2];         // +0x08: the input value, then the one-based outputs
};

// Mux, Min and Max share one layout: an input count byte, then the inputs from +0x04.
struct MUXSTATE
{
    u8 muInputCount; // +0x00
    u8 maPadding[3]; // +0x01
    s32 maInputs[1]; // +0x04
};

struct MINSTATE
{
    u8 muInputCount; // +0x00
    u8 maPadding[3]; // +0x01
    s32 maInputs[1]; // +0x04
};

struct MAXSTATE
{
    u8 muInputCount; // +0x00
    u8 maPadding[3]; // +0x01
    s32 maInputs[1]; // +0x04
};

// The two-operand arithmetic callbacks read their operands from +0x00 and +0x04.
struct MIN2STATE { s32 miFirst; s32 miSecond; };
struct MAX2STATE { s32 miFirst; s32 miSecond; };
struct ADD2STATE { s32 miFirst; s32 miSecond; };
struct SUBTRACTSTATE { s32 miMinuend; s32 miSubtrahend; };
struct MULTIPLYSTATE { s32 miFirst; s32 miSecond; };
struct DIVIDESTATE { s32 miDividend; s32 miDivisor; };
struct MODULOSTATE { s32 miDividend; s32 miDivisor; };

// The bounded forms read their bound from +0x00 and the operands from +0x04 and +0x08.
struct SUBTRACTMINSTATE { s32 miMinimum; s32 miMinuend; s32 miSubtrahend; };
struct MULTIPLYMAXSTATE { s32 miMaximum; s32 miFirst; s32 miSecond; };

CGS_STATIC_ASSERT(offsetof(CallFunctionState, maRanges) == 0x0C, "ARTIST call-function ranges");
CGS_STATIC_ASSERT(offsetof(ControlClassState, maRanges) == 0x10, "ARTIST control-class ranges");
CGS_STATIC_ASSERT(offsetof(SetGlobalVariableState, miInput) == 0x14, "ARTIST set-global input");
CGS_STATIC_ASSERT(offsetof(COUNTERSTATE, miEnabled) == 0x10, "ARTIST counter enable");
CGS_STATIC_ASSERT(offsetof(RANDOMSHUFFLESTATE, maValues) == 0x10, "ARTIST shuffle values");
CGS_STATIC_ASSERT(offsetof(RANDOMWEIGHTEDSTATE, miTrigger) == 0x10, "ARTIST weighted trigger");
CGS_STATIC_ASSERT(offsetof(DELAYTRIGSTATE, miDelayMilliseconds) == 0x0C, "ARTIST delay trigger");
CGS_STATIC_ASSERT(offsetof(ENVELOPESTATE, maPoints) == 0x14, "ARTIST envelope points");
CGS_STATIC_ASSERT(offsetof(TABLEHEADER, maValues) == 0x10, "ARTIST table values");
CGS_STATIC_ASSERT(offsetof(DELAYLINESTATE, maSamples) == 0x0C, "ARTIST delay-line samples");
CGS_STATIC_ASSERT(offsetof(SCALESTATE, maInputs) == 0x08, "ARTIST scale inputs");
CGS_STATIC_ASSERT(offsetof(ADDMAXSTATE, maInputs) == 0x08, "ARTIST add-max inputs");
CGS_STATIC_ASSERT(offsetof(RAMPSTATE, miTarget) == 0x18, "ARTIST ramp target");
}

// ARTIST inlines this rounding (fcmpu against 0, +-0.5, fctiwz) wherever a callback returns a float result.
static inline s32 RoundAems(f32 afValue)
{
    if (afValue >= 0.0f)
        return static_cast<s32>(afValue + 0.5f);
    return static_cast<s32>(afValue - 0.5f);
}

// ARTIST clamps component parameters and table inputs in one shape at five sites (0x82B70130, 0x82B70198, 0x82B701E4,
// 0x82B70338, 0x82B7099C): both bounds are loaded ahead of the first compare. The original's name for it is unknown.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B7099C.
static inline s32 ClampAems(s32 aiValue, s32 aiMinimum, s32 aiMaximum)
{
    if (aiValue < aiMinimum)
        return aiMinimum;
    if (aiValue > aiMaximum)
        return aiMaximum;
    return aiValue;
}

// The table callbacks, declared for the update table of Snd9::Aems; their bodies follow the namespaces below.
int SNDAEMSI_UpdateGlobalVariable(AemsDef::GlobalVariableState* apState);
int SNDAEMSI_updatecreate(AemsDef::CREATESTATE* apState);
int SNDAEMSI_updatedestroy(AemsDef::DESTROYSTATE* apState);
int SNDAEMSI_playerresetoutputs(AemsDef::PLAYERSTATE* apState);
int SNDAEMSI_updateplayer(AemsDef::PLAYERSTATE* apState);
int UpdateCallFunction(AemsDef::CallFunctionState* apState);
int SNDAEMSI_updatecounter(AemsDef::COUNTERSTATE* apState);
int SNDAEMSI_updaterandom(AemsDef::RANDOMSTATE* apState);
int SNDAEMSI_updaterandomshuffle(AemsDef::RANDOMSHUFFLESTATE* apState);
int SNDAEMSI_updaterandomweighted(AemsDef::RANDOMWEIGHTEDSTATE* apState);
int SNDAEMSI_updatedelaytrig(AemsDef::DELAYTRIGSTATE* apState);
int SNDAEMSI_updatemerge(AemsDef::MERGETRIGSTATE* apState);
int SNDAEMSI_updateenvelope(AemsDef::ENVELOPESTATE* apState);
int SNDAEMSI_updatetable(AemsDef::TABLESTATE* apState);
int SNDAEMSI_updatedelayline(AemsDef::DELAYLINESTATE* apState);
int SNDAEMSI_updatescale(AemsDef::SCALESTATE* apState);
int SNDAEMSI_updatescale2(AemsDef::SCALE2STATE* apState);
int SNDAEMSI_updateadd(AemsDef::ADDSTATE* apState);
int SNDAEMSI_updateoscillator(AemsDef::OSCILLATORSTATE* apState);
int SNDAEMSI_updateramp(AemsDef::RAMPSTATE* apState);
int SNDAEMSI_updateaddmax(AemsDef::ADDMAXSTATE* apState);
int UpdateControlClass(AemsDef::ControlClassState* apState);
int SNDAEMSI_UpdateClassDestructor(AemsDef::ClassDestructorState* apState);
int SNDAEMSI_UpdateClassData(AemsDef::ClassDataState* apState);
int SNDAEMSI_updaterangetrig(AemsDef::RANGETRIGSTATE* apState);
int SNDAEMSI_updatestategen(AemsDef::STATEGENSTATE* apState);
int SNDAEMSI_updatemux(AemsDef::MUXSTATE* apState);
int SNDAEMSI_updatedemux(AemsDef::DEMUXSTATE* apState);
int SNDAEMSI_updatemin(AemsDef::MINSTATE* apState);
int SNDAEMSI_updatemax(AemsDef::MAXSTATE* apState);
int SNDAEMSI_updatesubtract(AemsDef::SUBTRACTSTATE* apState);
int SNDAEMSI_updatemultiply(AemsDef::MULTIPLYSTATE* apState);
int SNDAEMSI_updatedivide(AemsDef::DIVIDESTATE* apState);
int SNDAEMSI_updatemodulo(AemsDef::MODULOSTATE* apState);
int SNDAEMSI_updatesubtractmin(AemsDef::SUBTRACTMINSTATE* apState);
int SNDAEMSI_updatemultiplymax(AemsDef::MULTIPLYMAXSTATE* apState);
int SNDAEMSI_updatemin2(AemsDef::MIN2STATE* apState);
int SNDAEMSI_updatemax2(AemsDef::MAX2STATE* apState);
int SNDAEMSI_updateadd2(AemsDef::ADD2STATE* apState);
int UpdateFunction(AemsDef::FunctionState* apState);
int UpdateSetGlobalVariable(AemsDef::SetGlobalVariableState* apState);

// The audio MAP lists the four Csis client callbacks below as global functions of the AEMS object
// (?SNDAEMSI_SetGlobalVariable@@YAXPATParameter@Csis@@PAX@Z, ?SNDAEMSI_SetClassDestructor@@YAXPAVClass@Csis@@PAX@Z,
// ?SNDAEMSI_SetClassData@@YAXPATParameter@Csis@@PAX@Z, ?CsisFunctionCallback@@YAXPATParameter@Csis@@PAX@Z).
// ARTIST 82B71360 / 82B71370 / 82B71380 / 82B713C0.
void SNDAEMSI_SetGlobalVariable(Csis::Parameter* apValue, void* apClientData)
{
    static_cast<AemsDef::GlobalVariableState*>(apClientData)->mValue.iVal = apValue->iVal;
}

void SNDAEMSI_SetClassDestructor(Csis::Class*, void* apClientData)
{
    static_cast<AemsDef::ClassDestructorState*>(apClientData)->muTriggered = 1;
}

void SNDAEMSI_SetClassData(Csis::Parameter* apParameters, void* apClientData)
{
    AemsDef::ClassDataState* lpState = static_cast<AemsDef::ClassDataState*>(apClientData);
    const s32* lpParameters = reinterpret_cast<const s32*>(apParameters);
    for (s32 liParameter = 0; liParameter < lpState->muParameterCount; ++liParameter)
        lpState->maParameters[liParameter] = lpParameters[liParameter];
}

void CsisFunctionCallback(Csis::Parameter* apParameters, void* apClientData)
{
    AemsDef::FunctionState* lpState = static_cast<AemsDef::FunctionState*>(apClientData);
    for (s32 liParameter = 0; liParameter < lpState->muParameterCount; ++liParameter)
        lpState->maParameters[liParameter].iVal = apParameters[liParameter].iVal;
    lpState->mbTriggered = 1;
}

namespace Snd9
{
namespace Aems
{

// Result of BeginRemoveModuleBank when no registered bank matches the handle
// (X360: `li r31, -0xA`).
static const s32 KI_MODULE_BANK_NOT_FOUND = -10;

// The process-global AEMS module-bank registry head (off_832775F0). Holds the
// address of the first bank's embedded link (bank +0x50), not the bank base. Banks
// are pushed onto it by the SNDAEMSI create path (its own TU); the remove/query
// paths here only read it. Null until the first bank registers.
ModuleBankLink* gpModuleBankListHead = 0;

// Whether the AEMS module system is active (byte_83277864). While false the query
// path short-circuits (every bank reports removed). Set by AEMS init (its own TU).
bool gbAemsActive = false;

// The process-global AEMS sample-player factory (off_82F87DBC), installed by
// SetSamplePlayerFactory.
IAemsSamplePlayerFactory* gpSamplePlayerFactory = 0;

namespace
{

struct CsisRelocationRecord
{
    u32 muTargetOffset;
    u32 muInterfaceIdOffset;
    u8 muKind;
    u8 maPadding[3];
};

CGS_STATIC_ASSERT((sizeof(CsisRelocationRecord) == 12),
              "native AEMS CSIS relocation record");

// ARTIST 0x832775EC: the live instances of every module, newest first (the bank registry head follows it at +4).
rw::audio::core::ListDStack gInstanceUpdateList;

rw::audio::core::TimerHandle gAemsTimerHandle;
bool gbAemsTimerAdded = false;
f32 gfAemsTimerPeriod = -1.0f;
f32 gfAemsStepMilliseconds = 0.0f;
s32 giAemsUpdateInterval = 1;
s32 giAemsUpdateCountdown = 1;


bool ValidSpan(const ModuleBank* apBank, u32 auOffset, size_t auBytes)
{
    return auOffset <= apBank->muTotalSize &&
           auBytes <= static_cast<size_t>(apBank->muTotalSize - auOffset);
}

bool ValidResidentSpan(const ModuleBank* apBank, u32 auOffset, size_t auBytes)
{
    return auOffset <= apBank->muResidentSize &&
           auBytes <= static_cast<size_t>(apBank->muResidentSize - auOffset);
}

bool ApplyPointerRelocations(ModuleBank* apBank, const ModuleBank* apSource)
{
    if (!ValidSpan(apSource, apSource->muPointerRelocOffset, sizeof(u32)))
        return false;
    u8* lpBase = reinterpret_cast<u8*>(apBank);
    const u8* lpSource = reinterpret_cast<const u8*>(apSource);
    const u32* lpTable = reinterpret_cast<const u32*>(
        lpSource + apSource->muPointerRelocOffset);
    const u32 luCount = lpTable[0];
    if (!ValidSpan(apSource, apSource->muPointerRelocOffset + sizeof(u32),
                   sizeof(u32) * luCount))
        return false;
    for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
    {
        const u32 luTarget = lpTable[luIndex + 1];
        if (!ValidResidentSpan(apBank, luTarget, sizeof(uintptr_t)))
            return false;
        uintptr_t& lruValue = *reinterpret_cast<uintptr_t*>(lpBase + luTarget);
        lruValue += reinterpret_cast<uintptr_t>(lpBase);
    }
    return true;
}

bool ApplyCsisRelocations(ModuleBank* apBank, const ModuleBank* apSource)
{
    if (!ValidSpan(apSource, apSource->muCsisRelocOffset, sizeof(u32)))
        return false;
    u8* lpBase = reinterpret_cast<u8*>(apBank);
    const u8* lpSource = reinterpret_cast<const u8*>(apSource);
    const u8* lpTable = lpSource + apSource->muCsisRelocOffset;
    const u32 luCount = *reinterpret_cast<const u32*>(lpTable);
    if (!ValidSpan(apSource, apSource->muCsisRelocOffset + sizeof(u32),
                   static_cast<size_t>(luCount) * 12u))
        return false;

    for (u32 luIndex = 0; luIndex < luCount; ++luIndex)
    {
        const CsisRelocationRecord& lrEntry =
            reinterpret_cast<const CsisRelocationRecord*>(lpTable + sizeof(u32))[luIndex];
        const u32 luTarget = lrEntry.muTargetOffset;
        const u32 luId = lrEntry.muInterfaceIdOffset;
        const u8 luKind = lrEntry.muKind;
        if (!ValidResidentSpan(apBank, luTarget, sizeof(Csis::ClassHandle)) ||
            !ValidSpan(apSource, luId, 5))
            return false;

        Csis::InterfaceId lId;
        lId.muSystemId = *reinterpret_cast<const u16*>(lpSource + luId + 0x00);
        lId.muInterfaceId = *reinterpret_cast<const u16*>(lpSource + luId + 0x02);
        lId.mpName = reinterpret_cast<const char*>(lpSource + luId + 0x04);

        // ARTIST 82B71964 and XB1 14096C69E: serialized kind 0 is a global,
        // kind 1 a class, and the remaining kind a function. Class relocations
        // must resolve the constructor list that the module subscribes below.
        if (luKind == 0)
            reinterpret_cast<Csis::GlobalVariableHandle*>(lpBase + luTarget)->SetFast(&lId);
        else if (luKind == 1)
            reinterpret_cast<Csis::ClassHandle*>(lpBase + luTarget)->SetFast(&lId);
        else
            reinterpret_cast<Csis::FunctionHandle*>(lpBase + luTarget)->SetFast(&lId);

        // XB1 sub_14096C510 dispatches each relocation and deliberately ignores
        // the resolver's return value.  CSIS content and AEMS banks are streamed
        // independently, so an interface may not be subscribed yet when the bank
        // first arrives; that is not a malformed-bank result at this layer.
    }
    return true;
}


// The native loader expands byte_140C3D3D8 into these 36 fixed-point values
// (sub_14096C510: each unsigned byte << 8) before the first bank is linked.
int gaLegacyAzimuths[36] =
{
    0x0000, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100,
    0xE000, 0x2000, 0x0100, 0x0100, 0x0100, 0x0100,
    0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100,
    0xE000, 0x2000, 0xA000, 0x6000, 0x0100, 0x0100,
    0x0100, 0x0100, 0x0100, 0x0100, 0x0100, 0x0100,
    0xE000, 0x0000, 0x2000, 0xA000, 0x6000, 0x0000
};

/// ARTIST 0x82B6FCE0 (288 B): a switch over the input selector (byte jump table at 0x8214B2F8) whose arms each end in
// their own SetInput call: the pitch input clamps to 0..0xFFFF (its own arm: the selector is the constant 0), the
// low-pass and high-pass inputs clamp alike in a second arm, volume, wet send and dry level to 0..0x7FFF, the azimuth
// goes through SetAzimuth with the native azimuth table (0x83277500), time multiplier, elevation and the user inputs
// (9..136) are passed through, and any other selector is ignored.
void SetPlayerInput(IAemsSamplePlayer* apPlayer, u32 auSelector, s32 aiValue)
{
    if (!apPlayer)
        return;
    switch (auSelector)
    {
    case IAemsSamplePlayer::PLAYER_INPUT_PITCHMULT:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0xFFFF)
            aiValue = 0xFFFF;
        apPlayer->SetInput(IAemsSamplePlayer::PLAYER_INPUT_PITCHMULT, aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_VOL:
    case IAemsSamplePlayer::PLAYER_INPUT_FXWET0:
    case IAemsSamplePlayer::PLAYER_INPUT_DRYLEVEL:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0x7FFF)
            aiValue = 0x7FFF;
        apPlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auSelector), aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_AZIMUTH:
        apPlayer->SetAzimuth(aiValue, gaLegacyAzimuths);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_LOWPASS:
    case IAemsSamplePlayer::PLAYER_INPUT_HIGHPASS:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0xFFFF)
            aiValue = 0xFFFF;
        apPlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auSelector), aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_TIMEMULT:
    case IAemsSamplePlayer::PLAYER_INPUT_ELEVATION:
        apPlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auSelector), aiValue);
        break;
    default:
        if (auSelector - IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST <=
            IAemsSamplePlayer::PLAYER_INPUT_USER_LAST - IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST)
            apPlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auSelector), aiValue);
        break;
    }
}

s32* PlayerOutputData(AemsDef::PLAYERSTATE* apBlock)
{
    return reinterpret_cast<s32*>(apBlock->maInputs + apBlock->muInputCount);
}


/// ARTIST 0x82B72C10. The bank's data is big-endian, read as native words (the x64 build swaps them); the selection
// record is 12 bytes: an s16 sample index, the player kind at +2, six output bytes from +3 and a stream offset word at +8.
IAemsSamplePlayer* CreateSamplePlayer(AemsDef::PLAYERSTATE* apBlock,
                                      const u8* apSelection)
{
    AemsDef::PLAYERINPUT* lpInput = apBlock->maInputs;
    IAemsSamplePlayer* lpPlayer = 0;
    if (gpSamplePlayerFactory)
    {
        const u8* lpSampleBank = static_cast<const u8*>(apBlock->mpBank->mpSampleBank);
        const u8* lpSample = lpSampleBank + *reinterpret_cast<const u32*>(
            lpSampleBank + 12 + sizeof(u32) * *reinterpret_cast<const s16*>(apSelection));
        int laiOutputs[6];
        for (s32 liOutput = 0; liOutput < 6; ++liOutput)
            laiOutputs[liOutput] = static_cast<int>(apSelection[3 + liOutput]) << 8;

        AemsPlayerInputAccessor lAccessor;
        lAccessor.mpRecords = reinterpret_cast<AemsPlayerInputAccessor::Input*>(lpInput);
        lAccessor.muCount = apBlock->muInputCount;

        lpPlayer = gpSamplePlayerFactory->CreateInstance(
            const_cast<u8*>(lpSample), apSelection[2], laiOutputs,
            static_cast<const char*>(apBlock->mpBank->mpAllocatedBlock),
            apBlock->mpBank->miStreamFileOffset + *reinterpret_cast<const s32*>(apSelection + 8), &lAccessor);
    }
    if (!lpPlayer)
    {
        ::SNDAEMSI_playerresetoutputs(apBlock);
        return 0;
    }
    for (s32 liInput = 0; liInput < apBlock->muInputCount; ++liInput, ++lpInput)
    {
        SetPlayerInput(lpPlayer, lpInput->muSelector, lpInput->miValue);
        lpInput->miPrevious = lpInput->miValue;
    }
    return lpPlayer;
}

// ARTIST 0x82B72160. The output words sit right behind the input records, so the input pointer left by the loop is the
// output pointer; the player's output block is read as it comes (the asm does not clear it first).
s32 RefreshSamplePlayer(AemsDef::PLAYERSTATE* apBlock)
{
    AemsDef::PLAYERINPUT* lpInput = apBlock->maInputs;
    for (s32 liInput = 0; liInput < apBlock->muInputCount; ++liInput, ++lpInput)
    {
        if (lpInput->miValue != lpInput->miPrevious)
        {
            SetPlayerInput(apBlock->mpPlayer, lpInput->muSelector, lpInput->miValue);
            lpInput->miPrevious = lpInput->miValue;
        }
    }

    int laiOutputs[12];
    apBlock->mpPlayer->GetOutputs(11, laiOutputs);
    if (!laiOutputs[0])
        return ::SNDAEMSI_playerresetoutputs(apBlock);

    s32* lpOutputs = reinterpret_cast<s32*>(lpInput);
    if (apBlock->mbHasSampleOutputs)
    {
        lpOutputs[1] = laiOutputs[2];
        lpOutputs[0] = laiOutputs[1];
        lpOutputs += 2;
    }
    if (apBlock->muOutputCount)
    {
        for (s32 liOutput = 0; liOutput < 8; ++liOutput)
            lpOutputs[liOutput] = laiOutputs[3 + liOutput];
    }
    return 1;
}

typedef s32 (*AemsUpdateFunction)(void*);

// The audio MAP lists the table as `unsigned int sndaemsfuncs[]` (?sndaemsfuncs@@3PAIA); ARTIST 0x82F87DC0 holds
// the update callbacks in .data in the order the bytecode's opcode selects. The callbacks take their own AemsDef
// state types, hence the casts.
AemsUpdateFunction gapAemsUpdateFunctions[40] =
{
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_UpdateClassDestructor),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_UpdateClassData),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_UpdateGlobalVariable),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatecreate),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatedestroy),
    reinterpret_cast<AemsUpdateFunction>(&::UpdateCallFunction),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatecounter),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updaterandom),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updaterandomshuffle),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updaterandomweighted),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updaterangetrig),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatedelaytrig),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatestategen),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemerge),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateenvelope),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatetable),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatedelayline),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemux),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatedemux),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemin),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemax),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatescale),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateadd),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatesubtract),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemultiply),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatedivide),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemodulo),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateplayer),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateoscillator),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateramp),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateaddmax),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatesubtractmin),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemultiplymax),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemin2),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatemax2),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updatescale2),
    reinterpret_cast<AemsUpdateFunction>(&::SNDAEMSI_updateadd2),
    reinterpret_cast<AemsUpdateFunction>(&::UpdateFunction),
    reinterpret_cast<AemsUpdateFunction>(&::UpdateControlClass),
    reinterpret_cast<AemsUpdateFunction>(&::UpdateSetGlobalVariable)
};

struct ModuleInstanceHeader
{
    rw::audio::core::ListDNode mModuleLink;
    rw::audio::core::ListDNode mUpdateLink;
    const u8* mpProgram;
    u8* mpData;
};

struct BytecodeAssignment
{
    s32 miSourceOffset;
    s32 miDestinationOffset;
};

void InterpretModule(ModuleInstanceHeader* apInstance)
{
    const u8* lpProgram = apInstance->mpProgram;
    u8* lpData = apInstance->mpData;
    while (lpProgram && lpProgram[0] != 0xFFu)
    {
        const u8 luOpcode = lpProgram[0];
        const u8 luAssignmentCount = lpProgram[1];
        if (luOpcode >= 40)
            return;
        const s32 liResult = gapAemsUpdateFunctions[luOpcode](lpData);
        const BytecodeAssignment* lpAssignments =
            reinterpret_cast<const BytecodeAssignment*>(lpProgram + 4);
        for (u8 luAssignment = 0; luAssignment < luAssignmentCount;
             ++luAssignment)
        {
            const BytecodeAssignment& lrAssignment = lpAssignments[luAssignment];
            s32* lpDestination = reinterpret_cast<s32*>(
                lpData + lrAssignment.miDestinationOffset);
            *lpDestination = lrAssignment.miSourceOffset == -1
                ? liResult
                : *reinterpret_cast<const s32*>(
                    lpData + lrAssignment.miSourceOffset);
        }
        const s32* lpDataDisplacement = reinterpret_cast<const s32*>(
            lpAssignments + luAssignmentCount);
        lpData += *lpDataDisplacement;
        lpProgram = reinterpret_cast<const u8*>(lpDataDisplacement + 1);
    }
}

void AemsTimerCallback(void*, f32 afPeriod)
{
    if (afPeriod <= 0.0f)
        afPeriod = 256.0f / 48000.0f;
    if (afPeriod != gfAemsTimerPeriod)
    {
        gfAemsTimerPeriod = afPeriod;
        const f32 lfTargetPeriod = 1.0f / 41.599998474121094f;
        giAemsUpdateInterval = (std::max)(1,
            static_cast<s32>(std::ceil(lfTargetPeriod / afPeriod)) - 1);
        giAemsUpdateCountdown = giAemsUpdateInterval;
        gfAemsStepMilliseconds = static_cast<f32>(giAemsUpdateInterval) *
                                 afPeriod * 1000.0f;
    }
    if (--giAemsUpdateCountdown != 0)
        return;
    giAemsUpdateCountdown = giAemsUpdateInterval;

    rw::audio::core::ListDNode* lpLink = gInstanceUpdateList.GetHead();
    while (lpLink)
    {
        rw::audio::core::ListDNode* lpNext = lpLink->pnext;
        ModuleInstanceHeader* lpInstance = reinterpret_cast<ModuleInstanceHeader*>(
            reinterpret_cast<u8*>(lpLink) - offsetof(ModuleInstanceHeader, mUpdateLink));
        InterpretModule(lpInstance);
        lpLink = lpNext;
    }
}

bool AddAemsTimer()
{
    if (gbAemsTimerAdded)
        return true;
    // The timer record is carved from the audio System's allocator, which the add-bank
    // path only touches inside the System critical section.
    rw::audio::core::System::GetInstance()->Lock();
    const bool lbFailed = rw::audio::core::System::GetInstance()->mTimerManager.AddTimer(
            &gAemsTimerHandle,
            &AemsTimerCallback, 0, "Aems Modules", rw::audio::core::TIMERSTAGE_BEFORECOMMANDS,
            rw::audio::core::TIMERVISIBILITY_SHOWN);
    rw::audio::core::System::GetInstance()->Unlock();
    if (lbFailed)
        return false;
    gbAemsTimerAdded = true;
    return true;
}

void RemoveAemsTimer()
{
    if (!gbAemsTimerAdded)
        return;
    rw::audio::core::System::GetInstance()->mTimerManager.RemoveTimer(&gAemsTimerHandle);
    gbAemsTimerAdded = false;
    gfAemsTimerPeriod = -1.0f;
}
}

// C++03 form of the existing admission rollback; same subscribed prefix/order.
void RollbackConstructors(ModuleBank* bank, u16 count)
{
    ModuleRecord* module = reinterpret_cast<ModuleRecord*>(reinterpret_cast<u8*>(bank) + bank->muModuleTableOffset);
    for (u16 i = 0; i < count; ++i)
    {
        Csis::Class::UnsubscribeConstructorFast(&module->mClassHandle, &module->mConstructorNode);
        module = NextModuleRecord(module);
    }
}

// One record slot queued into the audio System's deferred-command ring by
// BeginRemoveModuleBank; replayed on the audio thread by Snd9::RemoveModuleBankHandler.
// ARTIST uses three native words: handler, reserved, bank handle.
// Offsets in the member comments are the console ones the asm encodes.
struct RemoveModuleBankCommand : rw::audio::core::Command
{
    s32   miBankHandle;                  // +0x08  the removed bank's handle
};

CGS_STATIC_ASSERT((sizeof(RemoveModuleBankCommand) == 12),
              "native AEMS remove command");

// ----------------------------------------------------------------------------
// Snd9::Aems::BeginRemoveModuleBank @ 0x82B72250
// ----------------------------------------------------------------------------
s32 BeginRemoveModuleBank(s32 aiBankHandle)
{
    rw::audio::core::System* lpSystem = rw::audio::core::System::GetInstance();
    lpSystem->Lock();

    // Locate the registered bank whose handle matches (registry is threaded through
    // each bank's embedded +0x50 link, so recover the owning bank with container-of).
    ModuleBank* lpBank = 0;
    for (ModuleBankLink* lpLink = gpModuleBankListHead; lpLink; lpLink = lpLink->mpNext)
    {
        ModuleBank* lpCandidate = ModuleBankFromLink(lpLink);
        if (lpCandidate->miBankHandle == aiBankHandle)
        {
            lpBank = lpCandidate;
            break;
        }
    }

    s32 liResult;
    if (!lpBank)
    {
        liResult = KI_MODULE_BANK_NOT_FOUND;
    }
    else
    {
        ModuleRecord* lpRecord = reinterpret_cast<ModuleRecord*>(
            reinterpret_cast<u8*>(lpBank) + lpBank->muModuleTableOffset);
        for (u32 luModule = 0; luModule < lpBank->muModuleCount; ++luModule)
        {
            Csis::Class::UnsubscribeConstructorFast(
                &lpRecord->mClassHandle, &lpRecord->mConstructorNode);

            u8* lpInstance = reinterpret_cast<u8*>(lpRecord->mInstanceList.GetHead());
            while (lpInstance)
            {
                u8* lpNext = *reinterpret_cast<u8**>(lpInstance);
                AemsDef::DESTROYSTATE* lpSubscriber =
                    reinterpret_cast<AemsDef::DESTROYSTATE*>(
                        lpInstance + lpRecord->miDestroyDataOffset);
                lpSubscriber->miDestroyPending = 1;
                SNDAEMSI_updatedestroy(lpSubscriber);
                lpInstance = lpNext;
            }
            lpRecord = NextModuleRecord(lpRecord);
        }

        // Free the bank's auxiliary allocation, mark it removed, and queue a deferred
        // RemoveModuleBankHandler command onto the System's command ring (one
        // RemoveModuleBankCommand slot -- 12 bytes on the X360).
        if (lpBank->mpAllocatedBlock)
        {
            lpSystem->Free(lpBank->mpAllocatedBlock, 0);
        }
        lpBank->miRemoved = 1;

        const u32 luCursor = lpSystem->muDeferredRingCursor;
        RemoveModuleBankCommand* lpCmd = reinterpret_cast<RemoveModuleBankCommand*>(
            lpSystem->mpDeferredRingBase + luCursor);
        // ARTIST 82B72358 advances by the native 12-byte command.
        lpSystem->muDeferredRingCursor =
            luCursor + static_cast<u32>(sizeof(RemoveModuleBankCommand)); // X360: +0xC
        lpCmd->handler  = &Snd9::RemoveModuleBankHandler;
        lpCmd->pObject   = 0;
        lpCmd->miBankHandle = aiBankHandle;
        liResult = 0;
    }

    lpSystem->Unlock();
    return liResult;
}

// ----------------------------------------------------------------------------
// Snd9::Aems::IsModuleBankRemoved @ 0x82B71720
// ----------------------------------------------------------------------------
bool IsModuleBankRemoved(s32 aiBankHandle)
{
    // While the AEMS system is inactive there are no live banks: report removed
    // without touching the registry lock.
    if (!gbAemsActive)
    {
        return true;
    }

    rw::audio::core::System* lpSystem = rw::audio::core::System::GetInstance();
    lpSystem->Lock();

    bool lbRemoved = true;
    for (ModuleBankLink* lpLink = gpModuleBankListHead; lpLink; lpLink = lpLink->mpNext)
    {
        if (ModuleBankFromLink(lpLink)->miBankHandle == aiBankHandle)
        {
            lbRemoved = false;
            break;
        }
    }

    lpSystem->Unlock();
    return lbRemoved;
}

// ----------------------------------------------------------------------------
// Snd9::Aems::SetSamplePlayerFactory @ 0x82B6FCD0
// ----------------------------------------------------------------------------
IAemsSamplePlayerFactory* SetSamplePlayerFactory(IAemsSamplePlayerFactory* apFactory)
{
    gpSamplePlayerFactory = apFactory;
    return apFactory;
}

} // namespace Aems

// ----------------------------------------------------------------------------
// Snd9::RemoveModuleBankHandler @0x82B71650 / XB1 native-8 sub_14096C1F0.
// ----------------------------------------------------------------------------
int RemoveModuleBankHandler(rw::audio::core::Command * apCommand)
{
    Aems::RemoveModuleBankCommand* lpCommand =
        static_cast<Aems::RemoveModuleBankCommand*>(apCommand);

    for (Aems::ModuleBankLink* lpLink = Aems::gpModuleBankListHead;
         lpLink; lpLink = lpLink->mpNext)
    {
        Aems::ModuleBank* lpBank = Aems::ModuleBankFromLink(lpLink);
        if (lpBank->miBankHandle != lpCommand->miBankHandle)
            continue;

        if (lpLink == Aems::gpModuleBankListHead)
            Aems::gpModuleBankListHead = lpLink->mpNext;
        if (lpLink->mpPrev)
            lpLink->mpPrev->mpNext = lpLink->mpNext;
        if (lpLink->mpNext)
            lpLink->mpNext->mpPrev = lpLink->mpPrev;
        break;
    }
    if (!Aems::gpModuleBankListHead)
    {
        Aems::RemoveAemsTimer();
        Aems::gbAemsActive = false;
    }
    return static_cast<int>(sizeof(Aems::RemoveModuleBankCommand));
}

} // namespace Snd9

// ----------------------------------------------------------------------------
// The AEMS update callbacks, global C++ functions of the AEMS object in the audio MAP. Each takes the instance
// data of one module component (AemsDef::*STATE) and returns the component's output value.
// ----------------------------------------------------------------------------
using Snd9::Aems::gfAemsStepMilliseconds;

// The audio MAP names every one of these (SNDAEMSI_UpdateClassDestructor, SNDAEMSI_updaterangetrig, SNDAEMSI_updatestategen,
// SNDAEMSI_updatemux, ...). The whole snd folder is the size build (build_x360.py PATH_FLAGS), as ARTIST's range shows.
int SNDAEMSI_UpdateClassDestructor(AemsDef::ClassDestructorState* apState)
{
    const s32 liResult = static_cast<s32>(apState->muTriggered);
    apState->muTriggered = 0;
    return liResult;
}

int SNDAEMSI_UpdateClassData(AemsDef::ClassDataState* apState)
{
    return apState->maParameters[0];
}

int SNDAEMSI_updaterangetrig(AemsDef::RANGETRIGSTATE* apState)
{
    if (apState->miInput >= apState->miEnterMinimum &&
        apState->miInput <= apState->miEnterMaximum)
    {
        if (!apState->mbLatched)
        {
            apState->mbLatched = 1;
            apState->mbOutput = 1;
            return 1;
        }
    }
    else if (apState->miInput >= apState->miResetMinimum &&
             apState->miInput <= apState->miResetMaximum)
    {
        apState->mbLatched = 0;
    }
    apState->mbOutput = 0;
    return 0;
}

int SNDAEMSI_updatestategen(AemsDef::STATEGENSTATE* apState)
{
    const s32* lpTrigger = reinterpret_cast<const s32*>(
        reinterpret_cast<const u8*>(apState) + apState->muTriggerOffset);
    for (s32 liIndex = 0; liIndex < apState->muCount; ++liIndex, ++lpTrigger)
    {
        if (*lpTrigger)
        {
            apState->miCurrent = apState->maStates[liIndex];
            break;
        }
    }
    return apState->miCurrent;
}

int SNDAEMSI_updatemux(AemsDef::MUXSTATE* apState)
{
    const s32 liSelection = apState->maInputs[0];
    if (liSelection > 0 && liSelection <= apState->muInputCount)
        return apState->maInputs[liSelection];
    return 0;
}

int SNDAEMSI_updatedemux(AemsDef::DEMUXSTATE* apState)
{
    apState->maValues[apState->miPreviousSelection] = 0;
    const s32 liSelection = apState->miSelection;
    if (liSelection > 0 && liSelection <= apState->muOutputCount)
    {
        apState->maValues[liSelection] = apState->maValues[0];
        apState->miPreviousSelection = static_cast<s16>(apState->miSelection);
    }
    return apState->maValues[1];
}

int SNDAEMSI_updatemin(AemsDef::MINSTATE* apState)
{
    s32 liCount = apState->muInputCount;
    s32 liValue = apState->maInputs[0];
    if (liCount > 1)
    {
        const s32* lpInput = apState->maInputs + 1;
        --liCount;
        do
        {
            const s32 liInput = *lpInput;
            if (liInput < liValue)
                liValue = liInput;
            ++lpInput;
        } while (--liCount);
    }
    return liValue;
}

int SNDAEMSI_updatemax(AemsDef::MAXSTATE* apState)
{
    s32 liCount = apState->muInputCount;
    s32 liValue = apState->maInputs[0];
    if (liCount > 1)
    {
        const s32* lpInput = apState->maInputs + 1;
        --liCount;
        do
        {
            const s32 liInput = *lpInput;
            if (liInput > liValue)
                liValue = liInput;
            ++lpInput;
        } while (--liCount);
    }
    return liValue;
}

int SNDAEMSI_updatesubtract(AemsDef::SUBTRACTSTATE* apState)
{
    return apState->miMinuend - apState->miSubtrahend;
}

int SNDAEMSI_updatemultiply(AemsDef::MULTIPLYSTATE* apState)
{
    return apState->miFirst * apState->miSecond;
}

int SNDAEMSI_updatedivide(AemsDef::DIVIDESTATE* apState)
{
    const s32 liDivisor = apState->miDivisor;
    if (liDivisor)
        return apState->miDividend / liDivisor;
    return 0;
}

int SNDAEMSI_updatemodulo(AemsDef::MODULOSTATE* apState)
{
    const s32 liDivisor = apState->miDivisor;
    if (liDivisor)
        return apState->miDividend % liDivisor;
    return 0;
}

int SNDAEMSI_updatesubtractmin(AemsDef::SUBTRACTMINSTATE* apState)
{
    const s32 liValue = apState->miMinuend - apState->miSubtrahend;
    const s32 liMinimum = apState->miMinimum;
    if (liValue >= liMinimum)
        return liValue;
    return liMinimum;
}

int SNDAEMSI_updatemultiplymax(AemsDef::MULTIPLYMAXSTATE* apState)
{
    const s32 liValue = apState->miFirst * apState->miSecond;
    const s32 liMaximum = apState->miMaximum;
    if (liValue <= liMaximum)
        return liValue;
    return liMaximum;
}

int SNDAEMSI_updatemin2(AemsDef::MIN2STATE* apState)
{
    const s32 liFirst = apState->miFirst;
    const s32 liSecond = apState->miSecond;
    if (liFirst >= liSecond)
        return liSecond;
    return liFirst;
}

int SNDAEMSI_updatemax2(AemsDef::MAX2STATE* apState)
{
    const s32 liFirst = apState->miFirst;
    const s32 liSecond = apState->miSecond;
    if (liFirst <= liSecond)
        return liSecond;
    return liFirst;
}

int SNDAEMSI_updateadd2(AemsDef::ADD2STATE* apState)
{
    return apState->miFirst + apState->miSecond;
}

int UpdateFunction(AemsDef::FunctionState* apState)
{
    const s32 liResult = apState->mbTriggered;
    apState->mbTriggered = 0;
    return liResult;
}

// ARTIST 0x82AD5770 (folded with AptTarget::GetAnimationTarget: the table slot 2 at 0x82F87DC8 points here).
int SNDAEMSI_UpdateGlobalVariable(AemsDef::GlobalVariableState* apState)
{
    return apState->mValue.iVal;
}

// ARTIST 0x82B6FE78 (byte-identical to a function of the XDK's xuirender.lib, so the ledger counts it as `sdk`).
int SNDAEMSI_updatecreate(AemsDef::CREATESTATE* apState)
{
    const s32 liResult = apState->miFlag;
    apState->miFlag = 0;
    return liResult;
}

// ARTIST 0x82B700E0.
int UpdateCallFunction(AemsDef::CallFunctionState* apState)
{
    s32* lpRuntime;
    if (apState->mbHasRanges)
    {
        AemsDef::CallFunctionState::Range* lpRange = apState->maRanges;
        lpRuntime = reinterpret_cast<s32*>(lpRange + apState->muParameterCount);
        for (s32 liParameter = 0; liParameter < apState->muParameterCount; ++liParameter)
        {
            lpRuntime[1 + liParameter] = ClampAems(lpRuntime[1 + liParameter], lpRange[liParameter].miMinimum,
                                                   lpRange[liParameter].miMaximum);
        }
    }
    else
    {
        lpRuntime = reinterpret_cast<s32*>(apState->maRanges);
    }
    if (lpRuntime[0])
        apState->mFunction.CallFast(reinterpret_cast<Csis::Parameter*>(lpRuntime + 1));
    return 0;
}

// ARTIST 0x82B70190.
int UpdateControlClass(AemsDef::ControlClassState* apState)
{
    AemsDef::ControlClassState::Range* lpRange = 0;
    s32* lpRuntime;
    if (apState->mbHasRanges)
    {
        lpRange = apState->maRanges;
        lpRuntime = reinterpret_cast<s32*>(lpRange + apState->muParameterCount);
    }
    else
    {
        lpRuntime = reinterpret_cast<s32*>(apState->maRanges);
    }
    if (lpRuntime[1])
    {
        if (apState->mpClass)
        {
            apState->mpClass->Release();
            apState->mpClass = 0;
        }
    }
    else if (lpRuntime[0])
    {
        if (!apState->mpClass)
        {
            if (apState->mbHasRanges)
            {
                for (s32 liParameter = 0; liParameter < apState->muParameterCount; ++liParameter)
                    lpRuntime[2 + liParameter] = ClampAems(lpRuntime[2 + liParameter], lpRange[liParameter].miMinimum,
                                                           lpRange[liParameter].miMaximum);
            }
            if (Csis::Class::CreateInstanceFast(&apState->mHandle, lpRuntime + 2, &apState->mpClass) < 0)
                apState->mpClass = 0;
        }
    }
    else if (apState->mpClass)
    {
        if (apState->mbHasRanges)
        {
            for (s32 liParameter = 0; liParameter < apState->muParameterCount; ++liParameter)
                lpRuntime[2 + liParameter] = ClampAems(lpRuntime[2 + liParameter], lpRange[liParameter].miMinimum,
                                                       lpRange[liParameter].miMaximum);
        }
        apState->mpClass->SetMemberDataFast(lpRuntime + 2);
    }
    if (apState->mpClass)
    {
        s32 liRefCount;
        apState->mpClass->GetRefCount(&liRefCount);
        return liRefCount;
    }
    return 0;
}

// ARTIST 0x82B70338 (unnamed in the export; the audio MAP lists UpdateSetGlobalVariable, table slot 39).
int UpdateSetGlobalVariable(AemsDef::SetGlobalVariableState* apState)
{
    if (apState->miPrevious != apState->miInput)
    {
        apState->miPrevious = apState->miInput;
        Csis::Parameter lValue;
        lValue.iVal = ClampAems(apState->miInput, apState->miMinimum, apState->miMaximum);
        Csis::GlobalVariable::SetFast(&apState->mHandle, &lValue);
    }
    return 0;
}

// ARTIST 0x82B703A0.
int SNDAEMSI_updatecounter(AemsDef::COUNTERSTATE* apState)
{
    s32 liOutput;
    if (apState->miInput >= apState->miMinimum && apState->miInput <= apState->miMaximum)
    {
        liOutput = apState->miInput;
    }
    else
    {
        if (apState->miEnabled > 0)
        {
            apState->miCurrent += apState->miStep;
            if (apState->miCurrent > apState->miMaximum)
                apState->miCurrent = apState->miMinimum;
            else if (apState->miCurrent < apState->miMinimum)
                apState->miCurrent = apState->miMaximum;
        }
        liOutput = apState->miCurrent;
    }
    return liOutput;
}

// ARTIST 0x82B70408: no range guard; the unsigned modulo traps on a zero range (`twi 6,r11,0`).
int SNDAEMSI_updaterandom(AemsDef::RANDOMSTATE* apState)
{
    if (apState->miTrigger == 0)
        return apState->miCurrent;
    const s32 liValue = static_cast<s32>(iSNDrandom() % static_cast<u32>(apState->miRange)) + apState->miMinimum;
    apState->miCurrent = liValue;
    return liValue;
}

// ARTIST 0x82B70468: the pick is swapped into place through miCurrent, which is reloaded after each store.
int SNDAEMSI_updaterandomshuffle(AemsDef::RANDOMSHUFFLESTATE* apState)
{
    if (*reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(apState) + apState->muTriggerOffset) == 0)
        return apState->miCurrent;

    const u16 luCursor = apState->muCursor;
    const u32 luPick = luCursor + iSNDrandom() % static_cast<u32>(apState->muLimit - apState->miCycleComplete - luCursor);
    if (apState->muValueWidth == 1)
    {
        apState->miCurrent = apState->maValues[luPick];
        apState->maValues[luPick] = apState->maValues[luCursor];
        apState->maValues[apState->muCursor] = static_cast<u8>(apState->miCurrent);
    }
    else
    {
        u16* lpValues = reinterpret_cast<u16*>(apState);
        apState->miCurrent = lpValues[8 + luPick];
        lpValues[8 + luPick] = lpValues[8 + luCursor];
        lpValues[8 + apState->muCursor] = static_cast<u16>(apState->miCurrent);
    }
    const u16 luNext = static_cast<u16>(apState->muCursor + 1);
    const s32 liResult = apState->miBase + apState->miCurrent;
    apState->muCursor = luNext;
    apState->miCurrent = liResult;
    if (luNext >= apState->muLimit)
    {
        apState->muCursor = 0;
        apState->miCycleComplete = 1;
    }
    else
    {
        apState->miCycleComplete = 0;
    }
    return liResult;
}

// ARTIST 0x82B70598.
int SNDAEMSI_updaterandomweighted(AemsDef::RANDOMWEIGHTEDSTATE* apState)
{
    if (apState->miTrigger)
    {
        u32 luTotal = 0;
        const u32 luPick = iSNDrandom() % 100u;
        const s8* lpTable = apState->mpWeights;
        for (s32 liIndex = 0; liIndex < apState->miCount; ++liIndex)
        {
            luTotal += lpTable[0x10 + liIndex];
            if (luTotal > luPick)
            {
                apState->miCurrent = apState->miBase + liIndex;
                break;
            }
        }
    }
    return apState->miCurrent;
}

// ARTIST 0x82B706B0.
int SNDAEMSI_updatedelaytrig(AemsDef::DELAYTRIGSTATE* apState)
{
    if (apState->miTrigger)
        apState->mfElapsed = 0.0f;
    if (apState->mfElapsed >= 0.0f)
    {
        if (apState->mfElapsed >= static_cast<f32>(apState->miDelayMilliseconds))
        {
            apState->mfElapsed = -1.0f;
            apState->mbOutput = 1;
            return 1;
        }
        apState->mfElapsed += gfAemsStepMilliseconds;
    }
    apState->mbOutput = 0;
    return 0;
}

// ARTIST 0x82B70788.
int SNDAEMSI_updatemerge(AemsDef::MERGETRIGSTATE* apState)
{
    for (s32 liInput = 0; liInput < apState->muInputCount; ++liInput)
    {
        if (apState->maInputs[liInput])
            return 1;
    }
    return 0;
}

// ARTIST 0x82B707C8.
// The audio MAP lists SNDAEMSI_envelopeprogramsegment (void, ENVELOPESTATE*) before updateenvelope; ARTIST has no
// out-of-line copy and repeats its body at the three sites below (0x82B707F4.., 0x82B70838.., 0x82B708C0..).
void SNDAEMSI_envelopeprogramsegment(AemsDef::ENVELOPESTATE* apState)
{
    apState->mfTimeRemaining = apState->maPoints[apState->muPoint].mfTime;
    apState->mfStep = (apState->maPoints[apState->muPoint + 1].mfValue - apState->mfValue) / apState->mfTimeRemaining;
    apState->mfStep *= gfAemsStepMilliseconds;
}

// The control word the envelope follows sits muControlOffset bytes into its own state. ARTIST reads it again at every
// test of the chain (0x82B707D0.. one load, but the CFG is not threaded: 0x82B707E8 branches to the `== 3` test
// 0x82B70810 and 0x82B70884 repeats the `== 1 || == 3` test), which the XDK reproduces only when each test reads it
// itself; kept in a local the tests are jump-threaded (88.9 -> exact).
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82B707D0.
static inline s32 EnvelopeControl(const AemsDef::ENVELOPESTATE* apState)
{
    return *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(apState) + apState->muControlOffset);
}

int SNDAEMSI_updateenvelope(AemsDef::ENVELOPESTATE* apState)
{
    if (EnvelopeControl(apState) == 1 && apState->miPreviousControl == 0)
    {
        apState->mfValue = apState->maPoints[0].mfValue;
        apState->muPoint = 0;
        SNDAEMSI_envelopeprogramsegment(apState);
    }
    else if (EnvelopeControl(apState) == 3 && apState->miPreviousControl != 3 &&
             apState->muPoint < static_cast<s16>(apState->muReleasePoint))
    {
        apState->muPoint = static_cast<u8>(apState->muReleasePoint);
        SNDAEMSI_envelopeprogramsegment(apState);
    }
    else if ((EnvelopeControl(apState) == 1 || EnvelopeControl(apState) == 3) && apState->muPoint < apState->muPointCount)
    {
        apState->mfTimeRemaining -= gfAemsStepMilliseconds;
        if (apState->mfTimeRemaining <= 0.0f)
        {
            apState->mfValue = apState->maPoints[apState->muPoint + 1].mfValue;
            ++apState->muPoint;
            if (apState->muPoint < apState->muPointCount)
            {
                SNDAEMSI_envelopeprogramsegment(apState);
            }
            else
            {
                apState->mfValue = 0.0f;
            }
        }
        else
        {
            apState->mfValue += apState->mfStep;
        }
    }
    else if (EnvelopeControl(apState) != 2)
    {
        apState->mfValue = 0.0f;
    }
    apState->miPreviousControl = static_cast<s8>(EnvelopeControl(apState));
    return RoundAems(apState->mfValue);
}

namespace
{
// The element read the table callback inlines three times (ARTIST 0x82B709E8 / 0x82B70A00 / 0x82B70A10).
inline s32 ReadTableElement(const AemsDef::TABLEHEADER* apTable, s32 aiIndex)
{
    if (apTable->muElementType == 2)
        return reinterpret_cast<const s16*>(apTable->maValues)[aiIndex];
    if (apTable->muElementType == 1)
        return reinterpret_cast<const s8*>(apTable->maValues)[aiIndex];
    return reinterpret_cast<const s32*>(apTable->maValues)[aiIndex];
}
}

// ARTIST 0x82B70980.
int SNDAEMSI_updatetable(AemsDef::TABLESTATE* apState)
{
    if (apState->miInput != apState->miPreviousInput)
    {
        const AemsDef::TABLEHEADER* lpTable = apState->mpTable;
        apState->miPreviousInput = apState->miInput;
        s32 liInput = apState->miInput;
        const s32 liMinimum = lpTable->miMinimum;
        const s32 liMaximum = lpTable->miMaximum;
        if (liInput < liMinimum)
            liInput = liMinimum;
        else if (liInput > liMaximum)
            liInput = liMaximum;
        const s32 liOffset = liInput - lpTable->miMinimum;
        if (lpTable->mfScale == 1.0f)
        {
            apState->miOutput = ReadTableElement(lpTable, liOffset);
        }
        else
        {
            const f32 lfPosition = static_cast<f32>(liOffset) * lpTable->mfScale;
            const s32 liIndex = RoundAems(lfPosition - 0.5f);
            const f32 lfFraction = lfPosition - static_cast<f32>(liIndex);
            s32 liNext = liIndex + 1;
            if (liNext >= lpTable->muElementCount)
                liNext = lpTable->muElementCount - 1;
            f32 lfFirst;
            f32 lfSecond;
            if (lpTable->muElementType == 2)
            {
                lfFirst = static_cast<f32>(reinterpret_cast<const s16*>(lpTable->maValues)[liIndex]);
                lfSecond = static_cast<f32>(reinterpret_cast<const s16*>(lpTable->maValues)[liNext]);
            }
            else if (lpTable->muElementType == 1)
            {
                lfFirst = static_cast<f32>(reinterpret_cast<const s8*>(lpTable->maValues)[liIndex]);
                lfSecond = static_cast<f32>(reinterpret_cast<const s8*>(lpTable->maValues)[liNext]);
            }
            else
            {
                lfFirst = static_cast<f32>(reinterpret_cast<const s32*>(lpTable->maValues)[liIndex]);
                lfSecond = static_cast<f32>(reinterpret_cast<const s32*>(lpTable->maValues)[liNext]);
            }
            apState->miOutput = RoundAems((lfSecond - lfFirst) * lfFraction + lfFirst);
        }
    }
    return apState->miOutput;
}

// ARTIST 0x82B70B78.
int SNDAEMSI_updatedelayline(AemsDef::DELAYLINESTATE* apState)
{
    AemsDef::DELAYLINEINPUT* lpInput = reinterpret_cast<AemsDef::DELAYLINEINPUT*>(
        reinterpret_cast<u8*>(apState) + apState->muInputOffset);
    if (lpInput->miDelay != apState->miPreviousDelay)
    {
        apState->miPreviousDelay = lpInput->miDelay;
        if (lpInput->miDelay < 0)
            lpInput->miDelay = 0;
        s32 liSamples = static_cast<s32>(static_cast<f32>(lpInput->miDelay) / gfAemsStepMilliseconds + 0.5f);
        if (liSamples >= apState->muLength)
            liSamples = apState->muLength - 1;
        apState->muWrite = static_cast<u16>(apState->muRead + liSamples);
    }
    if (apState->muWrite >= apState->muLength)
        apState->muWrite = static_cast<u16>(apState->muWrite - apState->muLength);
    if (apState->muRead >= apState->muLength)
        apState->muRead = 0;
    apState->maSamples[apState->muWrite] = lpInput->miValue;
    const s32 liOutput = apState->maSamples[apState->muRead];
    ++apState->muWrite;
    ++apState->muRead;
    return liOutput;
}

// ARTIST 0x82B70DA8.
int SNDAEMSI_updatescale(AemsDef::SCALESTATE* apState)
{
    f32 lfProduct = static_cast<f32>(apState->maInputs[0]);
    for (s32 liInput = 1; liInput < apState->muInputCount; ++liInput)
        lfProduct *= static_cast<f32>(apState->maInputs[liInput]);
    return RoundAems(apState->mfScale * lfProduct);
}

// ARTIST 0x82B70E38.
int SNDAEMSI_updatescale2(AemsDef::SCALE2STATE* apState)
{
    return RoundAems(static_cast<f32>(apState->miInput1) * static_cast<f32>(apState->miInput0) * apState->mfScale);
}

// ARTIST 0x82B70EA8.
int SNDAEMSI_updateadd(AemsDef::ADDSTATE* apState)
{
    s32 liSum = apState->maInputs[0];
    for (s32 liInput = 1; liInput < apState->muInputCount; ++liInput)
        liSum += apState->maInputs[liInput];
    return liSum;
}

// ARTIST 0x82B70F88 (audio MAP: ?SNDAEMSI_playerresetoutputs@@YAHPAUPLAYERSTATE@AemsDef@@@Z): release the player and
// clear the two sample-output words that follow the input records.
int SNDAEMSI_playerresetoutputs(AemsDef::PLAYERSTATE* apState)
{
    if (apState->mpPlayer)
    {
        apState->mpPlayer->Release();
        apState->mpPlayer = 0;
    }
    if (apState->mbHasSampleOutputs)
    {
        s32* lpOutputs = reinterpret_cast<s32*>(apState->maInputs + apState->muInputCount);
        lpOutputs[1] = 0;
        lpOutputs[0] = 0;
    }
    return 0;
}

// ARTIST 0x82B72D18 (audio MAP: ?SNDAEMSI_updateplayer@@YAHPAUPLAYERSTATE@AemsDef@@@Z). The create and refresh helpers
// are the file-local CreateSamplePlayer (0x82B72C10) and RefreshSamplePlayer (0x82B72160).
int SNDAEMSI_updateplayer(AemsDef::PLAYERSTATE* apState)
{
    using namespace Snd9::Aems;
    s32 liControl = ClampAems(apState->miDesiredControl, 0, 2);
    if (liControl != apState->miCurrentControl)
    {
        if (liControl == 0)
        {
            if (apState->mpPlayer)
            {
                apState->mpPlayer->Release();
                apState->mpPlayer = 0;
                SNDAEMSI_playerresetoutputs(apState);
            }
        }
        else if (liControl == 1)
        {
            if (apState->mpPlayer)
            {
                apState->mpPlayer->Unpause();
            }
            else if (apState->miCurrentControl != 2 || apState->muPreviousControl != 1)
            {
                s32 liIndex = apState->miSampleIndex;
                if (liIndex >= apState->mpSampleSelectorTable[0])
                    liIndex = apState->mpSampleSelectorTable[0] - 1;
                else if (liIndex < 0)
                    liIndex = 0;
                const u8* lpSelection = reinterpret_cast<const u8*>(apState->mpSampleSelectorTable + 1 + 3 * liIndex);
                if (*reinterpret_cast<const u16*>(lpSelection) != 0xFFFFu)
                {
                    apState->mpPlayer = CreateSamplePlayer(apState, lpSelection);
                }
                else
                {
                    apState->mpPlayer = 0;
                    SNDAEMSI_playerresetoutputs(apState);
                }
            }
        }
        else if (apState->mpPlayer)
        {
            apState->mpPlayer->Pause();
        }
        apState->muPreviousControl = apState->miCurrentControl;
        apState->miCurrentControl = static_cast<s8>(liControl);
    }
    if (liControl == 1 && apState->mpPlayer)
        liControl = RefreshSamplePlayer(apState);
    if (!apState->mpPlayer)
        liControl = 0;
    return liControl;
}

// ARTIST 0x82B71000.
int SNDAEMSI_updateoscillator(AemsDef::OSCILLATORSTATE* apState)
{
    if (apState->miFrequency <= 0)
        return 0;
    const f32 lfStep = gfAemsStepMilliseconds / static_cast<f32>(apState->miFrequency);
    const f32 lfAmplitude = static_cast<f32>(apState->miAmplitude);
    while (apState->mfPhase >= 1.0f)
        apState->mfPhase -= 1.0f;
    f32 lfValue;
    if (apState->muWaveform == 0)
    {
        lfValue = static_cast<f32>(iSNDsin(RoundAems(apState->mfPhase * 1024.0f))) * lfAmplitude * 0.0000152587890625f;
    }
    else if (apState->muWaveform == 1)
    {
        if (apState->mfPhase >= 0.5f)
            lfValue = lfAmplitude;
        else
            lfValue = 0.0f;
    }
    else if (apState->muWaveform == 2)
    {
        lfValue = apState->mfPhase * lfAmplitude;
    }
    else
    {
        if (apState->mfPhase < 0.5f)
            lfValue = apState->mfPhase * lfAmplitude * 2.0f;
        else
            lfValue = (1.0f - apState->mfPhase) * lfAmplitude * 2.0f;
    }
    apState->mfPhase += lfStep;
    return RoundAems(lfValue);
}

// ARTIST 0x82B711A0.
int SNDAEMSI_updateramp(AemsDef::RAMPSTATE* apState)
{
    if (static_cast<f32>(apState->miTarget) == apState->mfCurrent)
        return apState->miTarget;
    if (apState->miTarget != apState->miPreviousTarget || apState->miDuration != apState->miPreviousDuration)
    {
        apState->miPreviousTarget = apState->miTarget;
        apState->miPreviousDuration = apState->miDuration;
        if (apState->miDuration <= 0)
        {
            apState->mfCurrent = static_cast<f32>(apState->miTarget);
            return apState->miTarget;
        }
        apState->mfDeltaPerTick = static_cast<f32>(apState->miTarget) - apState->mfCurrent;
        apState->mfDeltaPerTick = apState->mfDeltaPerTick / static_cast<f32>(apState->miDuration) * gfAemsStepMilliseconds * 0.000244140625f;
    }
    apState->mfCurrent = static_cast<f32>(apState->miTicks) * apState->mfDeltaPerTick + apState->mfCurrent;
    if (apState->mfDeltaPerTick >= 0.0f)
    {
        if (apState->mfCurrent > static_cast<f32>(apState->miTarget))
            apState->mfCurrent = static_cast<f32>(apState->miTarget);
    }
    else if (apState->mfCurrent < static_cast<f32>(apState->miTarget))
    {
        apState->mfCurrent = static_cast<f32>(apState->miTarget);
    }
    return RoundAems(apState->mfCurrent);
}

// ARTIST 0x82B712C0.
int SNDAEMSI_updateaddmax(AemsDef::ADDMAXSTATE* apState)
{
    s32 liSum = apState->maInputs[0];
    for (s32 liInput = 1; liInput < apState->muInputCount; ++liInput)
        liSum += apState->maInputs[liInput];
    if (liSum > apState->miMaximum)
        return apState->miMaximum;
    return liSum;
}

namespace
{
    s32 gNextModuleBankHandle = 0;
}

extern "C" s32 SNDAEMS_addmodulebank(void* apBank, s32 aiStreamFileOffset,
                                     s32 /*aiFlags*/,
                                     SNDAEMSModuleBankAllocator apAllocator)
{
    if (apBank == 0 || apAllocator == 0)
        return -6;

    Snd9::Aems::ModuleBank* lpSource =
        static_cast<Snd9::Aems::ModuleBank*>(apBank);
    if (std::memcmp(lpSource->maFileHeader, "ABKC", 4) != 0 ||
        lpSource->maFileHeader[8] != 5 ||
        lpSource->muTotalSize < sizeof(Snd9::Aems::ModuleBank) ||
        lpSource->muResidentSize < sizeof(Snd9::Aems::ModuleBank) ||
        lpSource->muResidentSize > lpSource->muTotalSize ||
        lpSource->muModuleTableOffset < sizeof(Snd9::Aems::ModuleBank) ||
        lpSource->muModuleTableOffset >= lpSource->muResidentSize)
        return -6;

    s32 liHandle = ++gNextModuleBankHandle;
    if (liHandle < 0)
    {
        gNextModuleBankHandle = 1;
        liHandle = 1;
    }
    lpSource->miBankHandle = liHandle;

    // The callback sizes and resident/sample copy are the exact add-bank contract.
    // The native-8 layout keeps these serialized scalar offsets in their ARTIST
    // positions; pointer-bearing runtime fields widen beginning at +0x40.
    const s32 liTotalSize = static_cast<s32>(lpSource->muTotalSize);
    const s32 liResidentSize = static_cast<s32>(lpSource->muResidentSize);
    const s32 liSampleOffset = static_cast<s32>(lpSource->muSampleOffset);
    const s32 liSampleSize = static_cast<s32>(lpSource->muSampleSize);

    if (liResidentSize <= 0 || liTotalSize < liResidentSize ||
        liSampleOffset < 0 || liSampleSize < 0)
        return -6;

    const u8* lpSourceSample = liSampleOffset != 0
        ? static_cast<const u8*>(apBank) + liSampleOffset : 0;
    lpSource->mpSampleBank = const_cast<u8*>(lpSourceSample);

    Snd9::Aems::ModuleBank* lpBank = static_cast<Snd9::Aems::ModuleBank*>(
        apAllocator(apBank, liResidentSize + liSampleSize, liTotalSize));
    if (lpBank == 0)
        return -6;

    if (lpBank != lpSource)
    {
        std::memcpy(lpBank, lpSource, static_cast<size_t>(liResidentSize));
        if (liSampleOffset != 0)
        {
            std::memcpy(static_cast<u8*>(static_cast<void*>(lpBank)) + liResidentSize,
                        lpSourceSample, static_cast<size_t>(liSampleSize));
            lpBank->mpSampleBank =
                static_cast<u8*>(static_cast<void*>(lpBank)) + liSampleOffset;
        }
    }

    const u8* lpSourceBase = reinterpret_cast<const u8*>(lpSource);
    if (!Snd9::Aems::ValidSpan(lpSource, lpSource->muFunctionRelocOffset, sizeof(u32)) ||
        *reinterpret_cast<const u32*>(lpSourceBase + lpSource->muFunctionRelocOffset) != 0 ||
        !Snd9::Aems::ApplyPointerRelocations(lpBank, lpSource) ||
        !Snd9::Aems::ApplyCsisRelocations(lpBank, lpSource))
        return -6;

    lpBank->miRemoved = 0;
    lpBank->mpAllocatedBlock = 0;
    lpBank->miStreamFileOffset = aiStreamFileOffset;

    Snd9::Aems::ModuleRecord* lpRecord =
        reinterpret_cast<Snd9::Aems::ModuleRecord*>(
            reinterpret_cast<u8*>(lpBank) + lpBank->muModuleTableOffset);
    u16 luSubscribedModules = 0;
    for (u16 luModule = 0; luModule < lpBank->muModuleCount; ++luModule)
    {
        const size_t luRecordOffset = reinterpret_cast<u8*>(lpRecord) -
                                      reinterpret_cast<u8*>(lpBank);
        const size_t luRecordSize = sizeof(Snd9::Aems::ModuleRecord) +
            sizeof(s32) * (lpRecord->muSamplePlayerCount + lpRecord->muAlternateCount);
        if (luRecordOffset > lpBank->muResidentSize ||
            luRecordSize > lpBank->muResidentSize - luRecordOffset)
        {
            Snd9::Aems::RollbackConstructors(lpBank, luSubscribedModules);
            return -6;
        }

        if (lpRecord->mpProgram)
            lpRecord->mpProgram = reinterpret_cast<u8*>(lpBank) +
                reinterpret_cast<uintptr_t>(lpRecord->mpProgram);
        if (lpRecord->mpInstanceTemplate)
            lpRecord->mpInstanceTemplate = reinterpret_cast<u8*>(lpBank) +
                reinterpret_cast<uintptr_t>(lpRecord->mpInstanceTemplate);

        lpRecord->mConstructorNode.mpfnConstructor = &SNDAEMSI_CreateModuleInstance;
        lpRecord->mConstructorNode.mpClientData = lpRecord;
        // XB1 sub_14096C510 calls the constructor subscription and continues
        // without inspecting its result.  Keep that ordering: bank admission is
        // independent of whether its CSIS class has arrived in the registry yet.
        Csis::Class::SubscribeConstructorFast(
            &lpRecord->mClassHandle, &lpRecord->mConstructorNode);
        ++luSubscribedModules;

        s32* lpOffsets = Snd9::Aems::ModuleRecordOffsets(lpRecord);
        for (u8 luPlayer = 0; luPlayer < lpRecord->muSamplePlayerCount; ++luPlayer)
        {
            const s32 liOffset = lpOffsets[luPlayer];
            if (liOffset < 0 || static_cast<u32>(liOffset) + sizeof(void*) >
                    lpRecord->muInstanceSize)
            {
                Snd9::Aems::RollbackConstructors(lpBank, luSubscribedModules);
                return -6;
            }
            *reinterpret_cast<void**>(
                reinterpret_cast<u8*>(lpRecord->mpInstanceTemplate) + liOffset) = lpBank;
        }
        lpRecord = Snd9::Aems::NextModuleRecord(lpRecord);
    }

    lpBank->mLink.mpNext = Snd9::Aems::gpModuleBankListHead;
    lpBank->mLink.mpPrev = 0;
    if (lpBank->mLink.mpNext)
        lpBank->mLink.mpNext->mpPrev = &lpBank->mLink;
    Snd9::Aems::gpModuleBankListHead = &lpBank->mLink;
    // Native sub_14096C510 returns the timer-manager status to its caller, but
    // SNDAEMS_addmodulebank (sub_14096C960) ignores that value and returns the
    // bank handle.  Do not turn timer registration into a bank-format failure.
    Snd9::Aems::AddAemsTimer();
    Snd9::Aems::gbAemsActive = true;
    return lpBank->miBankHandle;
}

// ARTIST 0x82B71408. The audio System's lock is taken through SNDSYS_entercritical / SNDSYS_leavecritical, and the body
// is the asm's: one `current < maximum` test, the allocation, the instance's links and then one Csis subscription per
// component the module has (the destructor client, the globals, the class data, the functions).
void SNDAEMSI_CreateModuleInstance(Csis::Class* apClass,
                                   Csis::Parameter* /*apParameters*/,
                                   void* apModule)
{
    using namespace Snd9::Aems;
    ModuleRecord* lpModule = static_cast<ModuleRecord*>(apModule);
    SNDSYS_entercritical();
    if (lpModule->muCurrentInstances < lpModule->muMaxInstances)
    {
        u8* lpInstance = static_cast<u8*>(rw::audio::core::System::GetInstance()->Alloc(
            lpModule->muInstanceSize, "AEMS Module Instance", 16, 0));
        if (lpInstance)
        {
            std::memcpy(lpInstance, lpModule->mpInstanceTemplate, lpModule->muInstanceSize);

            AemsDef::DESTROYSTATE* lpDestroy =
                reinterpret_cast<AemsDef::DESTROYSTATE*>(lpInstance + lpModule->miDestroyDataOffset);
            lpDestroy->mpModule = lpModule;
            lpDestroy->mpInstance = lpInstance;
            lpDestroy->mpClass = apClass;

            ModuleInstanceHeader* lpHeader = reinterpret_cast<ModuleInstanceHeader*>(lpInstance);
            lpModule->mInstanceList.Push(&lpHeader->mModuleLink);
            lpHeader->mpProgram = static_cast<const u8*>(lpModule->mpProgram);
            lpHeader->mpData = lpInstance + sizeof(ModuleInstanceHeader);
            gInstanceUpdateList.Push(&lpHeader->mUpdateLink);

            u8* lpCursor = lpHeader->mpData;
            if (lpModule->mbHasDestructor)
            {
                AemsDef::ClassDestructorState* lpState = reinterpret_cast<AemsDef::ClassDestructorState*>(lpCursor);
                lpState->mClient.mpClientData = lpCursor;
                lpState->mClient.mpfnDestructor = &SNDAEMSI_SetClassDestructor;
                apClass->SubscribeDestructorFast(&lpState->mClient);
                lpCursor += 0x14;
            }
            for (s32 liGlobal = 0; liGlobal < lpModule->muGlobalCount; ++liGlobal)
            {
                AemsDef::GlobalVariableState* lpState = reinterpret_cast<AemsDef::GlobalVariableState*>(lpCursor);
                lpState->mClient.pUserData = lpCursor;
                lpState->mClient.pfnCallback = &SNDAEMSI_SetGlobalVariable;
                Csis::GlobalVariable::SubscribeFast(&lpState->mHandle, &lpState->mClient);
                lpCursor += 0x1C;
            }
            if (lpModule->mbHasClassData)
            {
                AemsDef::ClassDataState* lpState = reinterpret_cast<AemsDef::ClassDataState*>(lpCursor);
                lpState->mClient.mpClientData = lpCursor;
                lpState->mClient.mpfnMemberData = &SNDAEMSI_SetClassData;
                apClass->SubscribeMemberDataFast(&lpState->mClient);
                lpCursor += 0x14 + sizeof(u32) * lpState->muParameterCount;
            }
            for (s32 liFunction = 0; liFunction < lpModule->muFunctionCount; ++liFunction)
            {
                AemsDef::FunctionState* lpState = reinterpret_cast<AemsDef::FunctionState*>(lpCursor);
                lpState->mClient.mpContext = lpCursor;
                lpState->mClient.mpfnCallback = &CsisFunctionCallback;
                lpState->mFunction.SubscribeFast(&lpState->mClient);
                lpCursor += 0x1C + sizeof(u32) * lpState->muParameterCount;
            }
            ++lpModule->muCurrentInstances;
        }
    }
    SNDSYS_leavecritical();
}

// ARTIST 0x82B6FE90 (audio MAP: ?SNDAEMSI_updatedestroy@@YAHPAUDESTROYSTATE@AemsDef@@@Z). Everything is read through the
// state each time, as the asm does (the module, instance and class words are reloaded around every call).
int SNDAEMSI_updatedestroy(AemsDef::DESTROYSTATE* apState)
{
    using namespace Snd9::Aems;
    if (apState->miDestroyPending)
    {
        u8* lpCursor = apState->mpInstance + 0x18;
        apState->mpModule->mInstanceList.Remove(reinterpret_cast<rw::audio::core::ListDNode*>(apState->mpInstance));
        gInstanceUpdateList.Remove(reinterpret_cast<rw::audio::core::ListDNode*>(apState->mpInstance + 8));

        if (apState->mpModule->mbHasDestructor)
        {
            apState->mpClass->UnsubscribeDestructorFast(reinterpret_cast<Csis::ClassClientNode*>(lpCursor));
            lpCursor += 0x14;
        }
        for (s32 liGlobal = 0; liGlobal < apState->mpModule->muGlobalCount; ++liGlobal)
        {
            Csis::GlobalVariable::UnsubscribeFast(
                reinterpret_cast<Csis::GlobalVariableHandle*>(lpCursor),
                reinterpret_cast<Csis::GlobalVariableSubscriber*>(lpCursor + 8));
            lpCursor += 0x1C;
        }
        if (apState->mpModule->mbHasClassData)
        {
            apState->mpClass->UnsubscribeMemberDataFast(reinterpret_cast<Csis::ClassClientNode*>(lpCursor));
            lpCursor += 0x14 + sizeof(u32) * lpCursor[0x10];
        }
        for (s32 liFunction = 0; liFunction < apState->mpModule->muFunctionCount; ++liFunction)
        {
            reinterpret_cast<Csis::Function*>(lpCursor)->UnsubscribeFast(
                reinterpret_cast<Csis::Function::Subscriber*>(lpCursor + 8));
            lpCursor += 0x1C + sizeof(u32) * lpCursor[0x18];
        }

        const s32* lpOffsets = ModuleRecordOffsets(apState->mpModule);
        for (s32 liPlayer = 0; liPlayer < apState->mpModule->muSamplePlayerCount; ++liPlayer)
        {
            AemsDef::PLAYERSTATE* lpBlock = reinterpret_cast<AemsDef::PLAYERSTATE*>(apState->mpInstance + *lpOffsets++);
            if (lpBlock->mpPlayer)
            {
                lpBlock->mpPlayer->Release();
                lpBlock->mpPlayer = 0;
            }
        }
        for (s32 liAlternate = 0; liAlternate < apState->mpModule->muAlternateCount; ++liAlternate)
        {
            AemsDef::ControlClassState* lpBlock =
                reinterpret_cast<AemsDef::ControlClassState*>(apState->mpInstance + *lpOffsets++);
            if (lpBlock->mpClass)
                lpBlock->mpClass->Release();
        }

        --apState->mpModule->muCurrentInstances;
        rw::audio::core::System::GetInstance()->Free(apState->mpInstance, 0);
    }
    return 0;
}
