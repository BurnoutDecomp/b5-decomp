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
#include "SDKs/EATech/include/snd/snd_panning_x360.h" // sndgs.aemsrestore (written by SNDAEMSI_resolvemodulebank)
#include "SDKs/EATech/include/snd/sndaemssampleplayer.h" // Snd9::AemsStandardSamplePlayer / AemsStandardSamplePlayerFactory

#include "SDKs/Csis/CsisClass.h"   // Csis::ClassHandle, Csis::ClassClientNode, Csis::Class::UnsubscribeConstructorFast
#include "SDKs/Csis/CsisFunction.h"
#include "SDKs/Csis/CsisFunctionHandle.h"
#include "SDKs/Csis/CsisGlobalVariable.h"
#include "SDKs/Csis/CsisGlobalVariableHandle.h"
#include "rw/audio/core/PlugIn.h"  // rw::audio::core::System (Lock / Unlock / Free + command ring)
#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/Gain.h"
#include "rw/audio/core/Iir2Filters.h" // HighPassIir2 / LowPassIir2
#include "rw/audio/core/Rechannel.h"
#include "rw/audio/core/Resample.h"
#include "rw/audio/core/Route.h"
#include "rw/audio/core/Send.h"
#include "rw/audio/core/SubMix.h"
#include "rw/audio/core/Voice.h"
#include "rw/audio/core/Xas1Dec.h"
#include "rw/audio/core/XasDec.h"
#include "rw/audio/core/plugins/Pan2D.h"
#include "rw/audio/core/plugins/SndPlayer1.h"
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
// The audio MAP's ?SNDAEMSI_restore@@YAXXZ (ARTIST 0x82B715E0, 108 B): the AEMS shutdown hook SNDAEMSI_resolvemodulebank
// installs in sndgs.aemsrestore (defined with the sample-player factory below).
void SNDAEMSI_restore();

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

// The sample-player component's state (the audio MAP names it PLAYERSTATE): the player callbacks, the destroy
// callback and the sample-player factory's input accessor all read it.
struct PLAYERSTATE
{
    ModuleBank* mpBank;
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
    PLAYERINPUTSTATE maInputs[1];
};

CGS_STATIC_ASSERT((offsetof(PLAYERSTATE, maInputs) == 0x1C), "native AEMS player block");

// One 12-byte record of a player's sample selector table (the audio PDB's AemsDef::Snd10SampleEntry: short sampleNum,
// unsigned char priority, unsigned char azimuth[5], int streamFileOffset). Snd9::PlayerPlay takes it by const reference.
struct Snd10SampleEntry
{
    s16 miSampleNum;        // +0x00
    u8 muPriority;          // +0x02
    u8 maAzimuth[5];        // +0x03
    s32 miStreamFileOffset; // +0x08
};

CGS_STATIC_ASSERT((sizeof(Snd10SampleEntry) == 12), "native AEMS sample entry");

// The audio PDB's AemsDef::InterfaceType, AemsDef::InterfaceReference (12 bytes) and the two fixup tables a bank carries
// (AemsDef::InterfaceFixupHeader, AemsDef::STATICDATAFIXUPHEADER); the offsets are relative to the bank image.
enum InterfaceType
{
    INTERFACETYPE_GLOBALVARIABLE = 0,
    INTERFACETYPE_CLASS = 1,
    INTERFACETYPE_FUNCTION = 2
};

struct InterfaceReference
{
    s32 miHandleOffset; // +0x00 handleOffset
    s32 miIDOffset;     // +0x04 IDOffset
    u8 muType;          // +0x08 type
    u8 maPadding[3];    // +0x09 pad
};

struct InterfaceFixupHeader
{
    s32 miNumFixups;                  // +0x00 numFixups
    InterfaceReference maReferences[1]; // +0x04 reference
};

struct STATICDATAFIXUPHEADER
{
    s32 miNumFixups; // +0x00 numfixups
    u32 maFixups[1]; // +0x04 fixup
};

CGS_STATIC_ASSERT((sizeof(InterfaceReference) == 12), "native AEMS interface reference");
CGS_STATIC_ASSERT((offsetof(Snd10SampleEntry, miStreamFileOffset) == 0x08), "native AEMS sample entry stream offset");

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

// The audio PDB's file-scope statics of the AEMS object (S_LDATA32), in the order ARTIST lays them out in .bss
// (0x83277500..0x832775EC, contiguous: the legacy azimuth table ends at 0x83277590 where gpAemsFxBusSubMix starts, and
// the three PlugInConfig records fill the gap to gpMasteringSubMix). The standard sample-player factory's CreateInstance
// reaches them from one anchor register (0x83277590) and the registration block below fills them on its first call.
// typedef IAemsSamplePlayer::LegacyAzimuthData = int[6][6]; SNDAEMSI_resolvemodulebank fills the table on the first bank
// (0x82B717F0..0x82B71830).
static int gLegacyAzimuths[36];                                  // 0x83277500
static rw::audio::core::PlugIn* gpAemsFxBusSubMix;               // 0x83277590 (nothing in ARTIST ever stores it: always null)
// The sub-mix voice's three stages (SubMix, Pan2D, Send), the table every panner voice is created from (the game's twin
// AemsRWSampleFactory keeps the same records as mAemsSubMixPlugInConfig[3], DWARF CgsAemsInterfaceImplementation.h:84).
// PROVISIONAL NAME: the PDB's module stream lists no static for it, so it is not a file-local one: ARTIST addresses it from
// its own anchor register (0x83277594, `lis ; addi r29`) while every static below hangs off the 0x83277590 anchor, and
// the XDK reproduces that split only when the array has external linkage (62.0 against 51.5 with `static`).
rw::audio::core::PlugInConfig gAemsSubMixPlugInConfig[3]; // 0x83277594
static rw::audio::core::PlugIn* gpMasteringSubMix;               // 0x832775B8
static bool gAreLegacyAzimuthsInitialized;                       // 0x832775BC
static bool gAemsPlugInsRegistered;                              // 0x832775BD
static rw::audio::core::PlugInRegistry* gpPlugInRegistry;        // 0x832775C0
static rw::audio::core::PlugInDescRunTime* gGainHandle;          // 0x832775C4
static rw::audio::core::PlugInDescRunTime* gHighPassIir2Handle;  // 0x832775C8
static rw::audio::core::PlugInDescRunTime* gLowPassIir2Handle;   // 0x832775CC
static rw::audio::core::PlugInDescRunTime* gPan2DHandle;         // 0x832775D0
static rw::audio::core::PlugInDescRunTime* gRouteHandle;         // 0x832775D4
static rw::audio::core::PlugInDescRunTime* gSendHandle;          // 0x832775D8
static rw::audio::core::PlugInDescRunTime* gSndPlayer1Handle;    // 0x832775DC
static rw::audio::core::PlugInDescRunTime* gRechannelHandle;     // 0x832775E0
static rw::audio::core::PlugInDescRunTime* gResampleHandle;      // 0x832775E4
static rw::audio::core::PlugInDescRunTime* gSubMixHandle;        // 0x832775E8

// The default factory object (ARTIST 0x82F87E60, vtable 0x8214B304) and the process-global factory pointer (0x82F87DBC),
// which starts out pointing at it; Aems::SetSamplePlayerFactory replaces it and SNDAEMSI_restore puts it back.
static AemsStandardSamplePlayerFactory gAemsStandardSamplePlayerFactory;
static IAemsSamplePlayerFactory* gAemsSamplePlayerFactory = &gAemsStandardSamplePlayerFactory;

namespace Aems
{

// Result of BeginRemoveModuleBank when no registered bank matches the handle
// (X360: `li r31, -0xA`, the audio PDB's Snd9::RESULT_ERR_INVPARAM).
static const s32 KI_MODULE_BANK_NOT_FOUND = RESULT_ERR_INVPARAM;

// The audio PDB's Snd9::Aems::GetDrySubMix / SetDrySubMix / GetFxBusSubMix / SetFxBusSubMix (inline: ARTIST holds no
// out-of-line copy). The dry bus is the System's mastering sub-mix, cached once the AEMS system is initialised; ARTIST
// reads the flag byte before the cache at every use (0x82B724B4, 0x82B7298C ...).
inline rw::audio::core::PlugIn* GetDrySubMix()
{
    if (!sndgs.installed)
        return 0;
    return gpMasteringSubMix;
}

inline void SetDrySubMix(rw::audio::core::PlugIn* apSubMix)
{
    if (sndgs.installed)
        gpMasteringSubMix = apSubMix;
}

inline rw::audio::core::PlugIn* GetFxBusSubMix()
{
    if (!sndgs.installed)
        return 0;
    return gpAemsFxBusSubMix;
}

inline void SetFxBusSubMix(rw::audio::core::PlugIn* apSubMix)
{
    if (sndgs.installed)
        gpAemsFxBusSubMix = apSubMix;
}

// The process-global AEMS module-bank registry (0x832775F0, behind gInstanceUpdateList at 0x832775EC): a ListDStack
// whose head is the address of the first bank's embedded link (bank +0x50), not the bank base. Banks are pushed onto
// it by SNDAEMS_addmodulebank, removed by RemoveModuleBankHandler.
rw::audio::core::ListDStack gModuleBankList;

namespace
{

// ARTIST 0x832775EC: the live instances of every module, newest first (the bank registry head follows it at +4).
rw::audio::core::ListDStack gInstanceUpdateList;

rw::audio::core::TimerHandle gAemsTimerHandle;
bool gbAemsTimerAdded = false;
f32 gfAemsTimerPeriod = -1.0f;
f32 gfAemsStepMilliseconds = 0.0f;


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

void RemoveAemsTimer()
{
    if (!gbAemsTimerAdded)
        return;
    rw::audio::core::System::GetInstance()->mTimerManager.RemoveTimer(&gAemsTimerHandle);
    gbAemsTimerAdded = false;
    gfAemsTimerPeriod = -1.0f;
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
    for (rw::audio::core::ListDNode* lpLink = gModuleBankList.GetHead(); lpLink; lpLink = lpLink->pnext)
    {
        ModuleBank* lpCandidate = ModuleBankFromLink(lpLink);
        if (lpCandidate->miModuleBankHandle == aiBankHandle)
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
            reinterpret_cast<u8*>(lpBank) + lpBank->miModuleOffset);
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
        if (lpBank->mpStreamFilePath)
        {
            lpSystem->Free(lpBank->mpStreamFilePath, 0);
        }
        lpBank->miBankState = BANKSTATE_REMOVING;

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
    // ARTIST 0x82B71738: while Snd9's system flag (byte_83277864 == sndgs.installed, anchored with the Snd9
    // globals at 0x83277838) is clear there are no live banks: report removed without touching the lock.
    if (!sndgs.installed)
        return true;

    rw::audio::core::System* lpSystem = rw::audio::core::System::GetInstance();
    lpSystem->Lock();

    bool lbRemoved = true;
    for (rw::audio::core::ListDNode* lpLink = gModuleBankList.GetHead(); lpLink; lpLink = lpLink->pnext)
    {
        if (aiBankHandle == ModuleBankFromLink(lpLink)->miModuleBankHandle)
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
    gAemsSamplePlayerFactory = apFactory;
    return apFactory;
}

} // namespace Aems

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayerFactory::Release @ 0x82B72150
// ----------------------------------------------------------------------------
void AemsStandardSamplePlayerFactory::Release()
{
    gAemsPlugInsRegistered = false;
}

// ----------------------------------------------------------------------------
// Snd9::AemsStandardSamplePlayerFactory::CreateInstance @ 0x82B72448 (the PDB: 2,364 B in its own build)
//
// STUCK 67.4 (1,984 B against ARTIST's 1,992): every call, record, constant and branch is ARTIST's (the instruction
// stream with register numbers, immediates and targets erased matches at 0.94). What differs is register allocation and
// scheduling: ARTIST keeps the constants 0 and 6 in r26 and r24 for the whole body (ours r24 and r26), loads gSendHandle
// once right after GetFileInfo (0x82B72680), and writes the multi-channel Route records with indexed stores from three
// frame bases (`slwi r11,r4,0 ; mulli ; stwx`, 0x82B727A0..0x82B727D4) where the XDK strength-reduces them to one
// pointer; the Snd9 flag byte is reached as `0x83277838 + 0x2c` (one anchor shared with the rwaudiocore_9 statics, the
// SNDDRV_getsamplechan anchor of logs/sdk.md round 21) where ours loads sndgs.installed through its own symbol.
// Facts the asm and the PDB fix: New2<AemsStandardSamplePlayer> then a second construction of the same block
// (constructor calls 0x82B72654 and 0x82B72668), the PDB label `abort` (both voice-creation failures share one tail),
// the three PlugInConfig records of the panner voice (an external table), if / else arms with the multi-channel arm first.
// ----------------------------------------------------------------------------
IAemsSamplePlayer* AemsStandardSamplePlayerFactory::CreateInstance(void* pRamSample, int samplePriority,
                                                                   const int* pSampleAzimuths,
                                                                   const char* pStreamFilePath, int streamFileOffset,
                                                                   const AemsPlayerInputAccessor*)
{
    rw::audio::core::System* pSystem = rw::audio::core::System::GetInstance();
    if (!gAemsPlugInsRegistered)
    {
        pSystem->Lock();
        gpPlugInRegistry = rw::audio::core::System::GetPlugInRegistry(pSystem);
        if (!Aems::GetDrySubMix())
            Aems::SetDrySubMix(pSystem->GetMasteringSubMix());
        gGainHandle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Gain::GetPlugInDescRunTime());
        gHighPassIir2Handle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::HighPassIir2::GetPlugInDescRunTime());
        gLowPassIir2Handle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::LowPassIir2::GetPlugInDescRunTime());
        gPan2DHandle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Pan2D::GetPlugInDescRunTime());
        gRouteHandle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Route::GetPlugInDescRunTime());
        gSndPlayer1Handle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::SndPlayer1::GetPlugInDescRunTime());
        gRechannelHandle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Rechannel::GetPlugInDescRunTime());
        gResampleHandle = gpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Resample::GetPlugInDescRunTime());
        gSendHandle = gpPlugInRegistry->GetPlugInHandle(rw::audio::core::Send::GUID);
        gSubMixHandle = gpPlugInRegistry->GetPlugInHandle(rw::audio::core::SubMix::KU_GUID);
        rw::audio::core::DecoderRegistry* pDecoderRegistry = rw::audio::core::System::GetDecoderRegistry(pSystem);
        pDecoderRegistry->RegisterDecoder(rw::audio::core::XasDec::GetDecoderDesc());
        pDecoderRegistry->RegisterDecoder(rw::audio::core::Xas1Dec::GetDecoderDesc());
        pSystem->Unlock();

        gAemsSubMixPlugInConfig[0].plugInHandle = gSubMixHandle;
        gAemsSubMixPlugInConfig[0].pConstructorParams = 0;
        gAemsSubMixPlugInConfig[0].outputChannels = 1;
        gAemsSubMixPlugInConfig[1].plugInHandle = gPan2DHandle;
        gAemsSubMixPlugInConfig[1].pConstructorParams = 0;
        gAemsSubMixPlugInConfig[1].outputChannels = 6;
        gAemsSubMixPlugInConfig[2].plugInHandle = gSendHandle;
        gAemsSubMixPlugInConfig[2].pConstructorParams = 0;
        gAemsSubMixPlugInConfig[2].outputChannels = 6;
        gAemsPlugInsRegistered = true;
    }

    AemsStandardSamplePlayer* pThis = 0;
    pSystem->New2(&pThis, 0, 0, 16, 0);
    if (!pThis)
        return 0;
    // ARTIST constructs the block a second time here (bl 0x82B71C70 at 0x82B72654 inside New2, again at 0x82B72668).
    pThis = new (pThis) AemsStandardSamplePlayer;

    rw::audio::core::SndPlayer1::FileInfo fileInfo;
    rw::audio::core::SndPlayer1::GetFileInfo(pRamSample, &fileInfo);
    pThis->mNumChannels = fileInfo.numChannels;
    pThis->mSampleLength = static_cast<double>(fileInfo.numSamples) / static_cast<double>(fileInfo.sampleRate);

    // The main voice's stages: the sample-player source, the channel remap, the resample (pitch) stage, the two
    // filters, the optional wet send to the FX bus, the gain stage, then either one Pan2D and the dry Send (mono) or
    // one Route per channel.
    rw::audio::core::PlugInConfig mainPlugInConfig[14];
    mainPlugInConfig[0].pConstructorParams = 0;
    mainPlugInConfig[0].plugInHandle = gSndPlayer1Handle;
    mainPlugInConfig[0].outputChannels = pThis->mNumChannels;
    mainPlugInConfig[1].pConstructorParams = 0;
    mainPlugInConfig[1].plugInHandle = gRechannelHandle;
    mainPlugInConfig[1].outputChannels = pThis->mNumChannels;
    mainPlugInConfig[2].pConstructorParams = 0;
    mainPlugInConfig[2].plugInHandle = gResampleHandle;
    mainPlugInConfig[2].outputChannels = pThis->mNumChannels;
    mainPlugInConfig[3].pConstructorParams = 0;
    mainPlugInConfig[3].plugInHandle = gHighPassIir2Handle;
    mainPlugInConfig[3].outputChannels = pThis->mNumChannels;
    mainPlugInConfig[4].pConstructorParams = 0;
    mainPlugInConfig[4].plugInHandle = gLowPassIir2Handle;
    mainPlugInConfig[4].outputChannels = pThis->mNumChannels;
    int numStages = 5;
    int sendWetIndex = -1;
    if (Aems::GetFxBusSubMix())
    {
        mainPlugInConfig[5].pConstructorParams = 0;
        mainPlugInConfig[5].plugInHandle = gSendHandle;
        mainPlugInConfig[5].outputChannels = pThis->mNumChannels;
        sendWetIndex = 5;
        numStages = 6;
    }
    const int gainIndex = numStages;
    mainPlugInConfig[gainIndex].pConstructorParams = 0;
    mainPlugInConfig[gainIndex].plugInHandle = gGainHandle;
    mainPlugInConfig[gainIndex].outputChannels = pThis->mNumChannels;
    ++numStages;
    int panIndex = -1;
    int sendDryIndex = -1;
    int mainRouteIndex[6];
    if (pThis->mNumChannels > 1)
    {
        for (int liChannel = 0; liChannel < pThis->mNumChannels; ++liChannel)
        {
            mainRouteIndex[liChannel] = numStages;
            mainPlugInConfig[numStages].pConstructorParams = 0;
            mainPlugInConfig[numStages].plugInHandle = gRouteHandle;
            mainPlugInConfig[numStages].outputChannels = pThis->mNumChannels;
            ++numStages;
        }
    }
    else
    {
        panIndex = numStages;
        mainPlugInConfig[panIndex].pConstructorParams = 0;
        mainPlugInConfig[panIndex].plugInHandle = gPan2DHandle;
        mainPlugInConfig[panIndex].outputChannels = 6;
        sendDryIndex = numStages + 1;
        mainPlugInConfig[sendDryIndex].pConstructorParams = 0;
        mainPlugInConfig[sendDryIndex].plugInHandle = gSendHandle;
        mainPlugInConfig[sendDryIndex].outputChannels = 6;
        numStages += 2;
    }

    rw::audio::core::PlugIn** mainPlugInPtrs;
    pThis->mpVoice = rw::audio::core::Voice::CreateInstance(0, numStages, mainPlugInConfig, &mainPlugInPtrs, rw::audio::core::System::GetInstance());
    if (!pThis->mpVoice)
        goto abort;
    pThis->mpVoice->mpName = "Aems Player";
    pThis->mpSndPlayer = mainPlugInPtrs[0];
    pThis->mpResample = mainPlugInPtrs[2];
    pThis->mpHighPass = mainPlugInPtrs[3];
    pThis->mpLowPass = mainPlugInPtrs[4];
    pThis->mpGain = mainPlugInPtrs[gainIndex];

    rw::audio::core::PlugIn* pRoute[6];
    if (pThis->mNumChannels > 1)
    {
        for (int liChannel = 0; liChannel < pThis->mNumChannels; ++liChannel)
            pRoute[liChannel] = mainPlugInPtrs[mainRouteIndex[liChannel]];
    }

    // 0.01f: ARTIST .rdata 0x82002138 (0x3C23D70A), loaded by `lfs f0,0x2138(r11)` at 0x82B72900 (the sample priority
    // is in hundredths).
    const float priority = static_cast<float>(samplePriority) * 0.01f;
    rw::audio::core::Voice::SetPriority(pThis->mpVoice, priority);

    rw::audio::core::SndPlayer1::PlayParams playParams;
    playParams.startTime = 0.0;
    playParams.streamFileOffset = static_cast<double>(streamFileOffset);
    playParams.pStreamFilePath = pStreamFilePath;
    playParams.pRamData = pRamSample;
    playParams.streamPoolGuid = 0x41454D53; // 'AEMS'
    playParams.expelMode = 1.0f;
    if (playParams.streamFileOffset < 0.0)
        playParams.streamFileOffset = 0.0;
    playParams.requestHandle = 0.0f;
    pThis->mpSndPlayer->Event(0, &playParams);
    pThis->mRequestHandle = playParams.requestHandle;

    if (Aems::GetFxBusSubMix())
    {
        pThis->mpSendWet = mainPlugInPtrs[sendWetIndex];
        rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
        connectByPointerParams.pSubMix = Aems::GetFxBusSubMix();
        pThis->mpSendWet->Event(0, &connectByPointerParams);
        rw::audio::core::PlugIn::SetAttribute(pThis->mpSendWet, 0, 0.0f);
    }
    else
    {
        pThis->mpSendWet = 0;
    }

    pThis->mNumPannerVoices = pThis->mNumChannels;
    if (pThis->mNumChannels == 6)
    {
        pThis->mNumPannerVoices = 5;
        rw::audio::core::Route::ConnectByPointerParams routeConnectByPointerParams;
        routeConnectByPointerParams.pSubMix = Aems::GetDrySubMix();
        routeConnectByPointerParams.sourceChannel = 5.0f;
        routeConnectByPointerParams.targetChannel = 5.0f;
        routeConnectByPointerParams.numChannels = 1.0f;
        pRoute[5]->Event(0, &routeConnectByPointerParams);
    }

    if (pThis->mNumChannels > 1)
    {
        // The audio PDB lists these as CreateInstance's locals: pSubMix and pSendDry are both LF_ARRAY of 20 B (five
        // PlugIn*, frame offsets 384 / 448), next to pRoute (24 B, offset 416) and mainRouteIndex (int[6], offset 384).
        rw::audio::core::PlugIn* pSubMix[5];
        rw::audio::core::PlugIn* pSendDry[5];
        rw::audio::core::PlugIn** subMixVoicePtrs;
        for (int liVoice = 0; liVoice < pThis->mNumPannerVoices; ++liVoice)
        {
            pThis->mpPannerVoice[liVoice] = rw::audio::core::Voice::CreateInstance(1, 3, gAemsSubMixPlugInConfig, &subMixVoicePtrs, rw::audio::core::System::GetInstance());
            if (!pThis->mpPannerVoice[liVoice])
                goto abort;
            pThis->mpPannerVoice[liVoice]->mpName = "Aems Panner";
            pThis->mpPan2D[liVoice] = subMixVoicePtrs[1];
            pSubMix[liVoice] = subMixVoicePtrs[0];
            pSendDry[liVoice] = subMixVoicePtrs[2];
            rw::audio::core::Voice::SetPriority(pThis->mpPannerVoice[liVoice], priority);
            // 0.0054931641f = 360 / 65536: ARTIST .rdata 0x820AD9B0 (0x3BB40000, `lfs f29,-0x2650(r11)` at 0x82B72A6C), the
            // azimuth unit scale; the mono arm reads the same word at 0x82B72BC4.
            rw::audio::core::PlugIn::SetAttribute(pThis->mpPan2D[liVoice], 0, static_cast<float>(pSampleAzimuths[liVoice]) * 0.0054931641f);
            rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
            connectByPointerParams.pSubMix = Aems::GetDrySubMix();
            pSendDry[liVoice]->Event(0, &connectByPointerParams);
            rw::audio::core::Route::ConnectByPointerParams routeConnectByPointerParams;
            routeConnectByPointerParams.pSubMix = pSubMix[liVoice];
            routeConnectByPointerParams.sourceChannel = static_cast<float>(liVoice);
            routeConnectByPointerParams.targetChannel = 0.0f;
            routeConnectByPointerParams.numChannels = 1.0f;
            pRoute[liVoice]->Event(0, &routeConnectByPointerParams);
        }
    }
    else
    {
        pThis->mpPan2D[0] = mainPlugInPtrs[panIndex];
        rw::audio::core::PlugIn* pSendDry = mainPlugInPtrs[sendDryIndex];
        // 0.0054931641f: ARTIST .rdata 0x820AD9B0 (see the multi-channel arm).
        rw::audio::core::PlugIn::SetAttribute(pThis->mpPan2D[0], 0, static_cast<float>(pSampleAzimuths[0]) * 0.0054931641f);
        rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
        connectByPointerParams.pSubMix = Aems::GetDrySubMix();
        pSendDry->Event(0, &connectByPointerParams);
    }
    return pThis;

    // The X360 audio PDB lists a source label `abort` in this function (its code sits right behind the final return);
    // both voice-creation failures jump to it.
abort:
    pThis->Release();
    return 0;
}

// ----------------------------------------------------------------------------
// SNDAEMSI_restore @ 0x82B715E0 (the audio MAP's ?SNDAEMSI_restore@@YAXXZ)
// ----------------------------------------------------------------------------
} // namespace Snd9

void SNDAEMSI_restore()
{
    using namespace Snd9;
    if (gAemsSamplePlayerFactory)
    {
        gAemsSamplePlayerFactory->Release();
        if (gAemsSamplePlayerFactory != &gAemsStandardSamplePlayerFactory)
        {
            gAemsSamplePlayerFactory = &gAemsStandardSamplePlayerFactory;
            gAemsSamplePlayerFactory->Release();
        }
    }
}

namespace Snd9
{

// The 36 source bytes the table is filled from, each scaled by 256 (ARTIST .rdata 0x8214B360..0x8214B384: read with
// x360rd, the old statically initialised table's values divided by 256).
// PROVISIONAL NAME: no DWARF/PDB/SDK name found; ARTIST 0x8214B360.
static const u8 kLegacyAzimuthBytes[36] =
{
    0x00, 0x01, 0x01, 0x01, 0x01, 0x01,
    0xE0, 0x20, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0xE0, 0x20, 0xA0, 0x60, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0xE0, 0x00, 0x20, 0xA0, 0x60, 0x00
};

// The audio PDB's Snd9::PlayerSetInput(IAemsSamplePlayer* pSamplePlayer, InputSelector input, int value), a file-local
// function; ARTIST 0x82B6FCE0 (288 B). A switch over the input selector (byte jump table at 0x8214B2F8) whose arms each
// end in their own SetInput call: the pitch input clamps to 0..0xFFFF (its own arm: the selector is the constant 0), the
// low-pass and high-pass inputs clamp alike in a second arm, volume, wet send and dry level to 0..0x7FFF, the azimuth
// goes through SetAzimuth with the legacy azimuth table (0x83277500), time multiplier, elevation and the user inputs
// (9..136) are passed through, and any other selector is ignored.
static void PlayerSetInput(IAemsSamplePlayer* apSamplePlayer, u32 auInput, s32 aiValue)
{
    if (!apSamplePlayer)
        return;
    switch (auInput)
    {
    case IAemsSamplePlayer::PLAYER_INPUT_PITCHMULT:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0xFFFF)
            aiValue = 0xFFFF;
        apSamplePlayer->SetInput(IAemsSamplePlayer::PLAYER_INPUT_PITCHMULT, aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_VOL:
    case IAemsSamplePlayer::PLAYER_INPUT_FXWET0:
    case IAemsSamplePlayer::PLAYER_INPUT_DRYLEVEL:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0x7FFF)
            aiValue = 0x7FFF;
        apSamplePlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auInput), aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_AZIMUTH:
        apSamplePlayer->SetAzimuth(aiValue, gLegacyAzimuths);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_LOWPASS:
    case IAemsSamplePlayer::PLAYER_INPUT_HIGHPASS:
        if (aiValue < 0)
            aiValue = 0;
        else if (aiValue > 0xFFFF)
            aiValue = 0xFFFF;
        apSamplePlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auInput), aiValue);
        break;
    case IAemsSamplePlayer::PLAYER_INPUT_TIMEMULT:
    case IAemsSamplePlayer::PLAYER_INPUT_ELEVATION:
        apSamplePlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auInput), aiValue);
        break;
    default:
        if (auInput - IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST <=
            IAemsSamplePlayer::PLAYER_INPUT_USER_LAST - IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST)
            apSamplePlayer->SetInput(static_cast<IAemsSamplePlayer::InputSelector>(auInput), aiValue);
        break;
    }
}

// The audio PDB's Snd9::PlayerUpdate(PLAYERSTATE* pPlayerState), a file-local function (local `int playerOutputs[11]`);
// ARTIST 0x82B72160 (236 B). The output words sit right behind the input records, so the input pointer left by the loop
// is the output pointer; the player's output block is read as it comes (the asm does not clear it first).
static s32 PlayerUpdate(AemsDef::PLAYERSTATE* apPlayerState)
{
    AemsDef::PLAYERINPUTSTATE* lpInput = apPlayerState->maInputs;
    for (s32 liInput = 0; liInput < apPlayerState->muInputCount; ++liInput, ++lpInput)
    {
        if (lpInput->value != lpInput->settings.prevvalue)
        {
            PlayerSetInput(apPlayerState->mpPlayer, lpInput->settings.type, lpInput->value);
            lpInput->settings.prevvalue = lpInput->value;
        }
    }

    int laiPlayerOutputs[11];
    apPlayerState->mpPlayer->GetOutputs(11, laiPlayerOutputs);
    if (!laiPlayerOutputs[0])
        return ::SNDAEMSI_playerresetoutputs(apPlayerState);

    s32* lpOutputs = reinterpret_cast<s32*>(lpInput);
    if (apPlayerState->mbHasSampleOutputs)
    {
        lpOutputs[1] = laiPlayerOutputs[2];
        lpOutputs[0] = laiPlayerOutputs[1];
        lpOutputs += 2;
    }
    if (apPlayerState->muOutputCount)
    {
        for (s32 liOutput = 0; liOutput < 8; ++liOutput)
            lpOutputs[liOutput] = laiPlayerOutputs[3 + liOutput];
    }
    return 1;
}

// The audio MAP's ?PlayerPlay@Snd9@@YAPAVIAemsSamplePlayer@1@PAUPLAYERSTATE@AemsDef@@ABUSnd10SampleEntry@4@@Z; ARTIST
// 0x82B72C10 (260 B). The bank's sample table is read as native words (the x64 build swaps them). ARTIST's output loop
// runs six times (`cmpwi r8,6`) over the PDB's azimuth[5]: the sixth byte read is streamFileOffset's first.
IAemsSamplePlayer* PlayerPlay(AemsDef::PLAYERSTATE* apPlayerState, const AemsDef::Snd10SampleEntry& arSnd10SampleEntry)
{
    AemsDef::PLAYERINPUTSTATE* lpInput = apPlayerState->maInputs;
    IAemsSamplePlayer* lpPlayer = 0;
    if (gAemsSamplePlayerFactory)
    {
        const u8* lpSampleBank = static_cast<const u8*>(apPlayerState->mpBank->mpSnd10SampleBankHeader);
        const u8* lpSample = lpSampleBank + *reinterpret_cast<const u32*>(
            lpSampleBank + 12 + sizeof(u32) * arSnd10SampleEntry.miSampleNum);
        int laiSampleAzimuths[6];
        for (s32 liAzimuth = 0; liAzimuth < 6; ++liAzimuth)
            laiSampleAzimuths[liAzimuth] = static_cast<int>(arSnd10SampleEntry.maAzimuth[liAzimuth]) << 8;

        AemsPlayerInputAccessor lInputAccessor(apPlayerState->muInputCount, lpInput);

        lpPlayer = gAemsSamplePlayerFactory->CreateInstance(
            const_cast<u8*>(lpSample), arSnd10SampleEntry.muPriority, laiSampleAzimuths,
            apPlayerState->mpBank->mpStreamFilePath,
            apPlayerState->mpBank->miStreamFileOffset + arSnd10SampleEntry.miStreamFileOffset, &lInputAccessor);
    }
    if (!lpPlayer)
    {
        ::SNDAEMSI_playerresetoutputs(apPlayerState);
        return 0;
    }
    for (s32 liInput = 0; liInput < apPlayerState->muInputCount; ++liInput, ++lpInput)
    {
        PlayerSetInput(lpPlayer, lpInput->settings.type, lpInput->value);
        lpInput->settings.prevvalue = lpInput->value;
    }
    return lpPlayer;
}

// The audio MAP's ?InterpretModule@Snd9@@YAXPAX0@Z (the PDB's two parameters, pCode and pData, are the cursors itself);
// ARTIST 0x82B71AD8 (168 B), called per live module instance by AemsFactory::UpdateAEMSPatches (0x826A2CD8) with the
// instance's program (+0x10) and data (+0x14). The program is a list of steps: an opcode byte (the index into the update
// table sndaemsfuncs, 0x82F87DC0), an assignment count byte, two pad bytes, `count` {source offset, destination offset}
// pairs (a source of -1 stores the step's result) and the displacement the data cursor advances by; 0xFF ends it.
void InterpretModule(void* apCode, void* apData)
{
    u8* lpCode = static_cast<u8*>(apCode);
    u8* lpData = static_cast<u8*>(apData);
    while (*lpCode != 0xFF)
    {
        s32 liResult = Aems::gapAemsUpdateFunctions[*lpCode](lpData);
        s32* lpAssignment = reinterpret_cast<s32*>(lpCode + 4);
        for (s32 liAssignment = 0; liAssignment < lpCode[1]; ++liAssignment, lpAssignment += 2)
        {
            s32 liSource = lpAssignment[0];
            s32 liDestination = lpAssignment[1];
            if (liSource == -1)
                *reinterpret_cast<s32*>(lpData + liDestination) = liResult;
            else
                *reinterpret_cast<s32*>(lpData + liDestination) = *reinterpret_cast<s32*>(lpData + liSource);
        }
        lpData += *lpAssignment;
        lpCode = reinterpret_cast<u8*>(lpAssignment + 1);
    }
}

// ----------------------------------------------------------------------------
// Snd9::RemoveModuleBankHandler @0x82B71650 / XB1 native-8 sub_14096C1F0.
// ----------------------------------------------------------------------------
int RemoveModuleBankHandler(rw::audio::core::Command * apCommand)
{
    Aems::RemoveModuleBankCommand* lpCommand =
        static_cast<Aems::RemoveModuleBankCommand*>(apCommand);

    for (rw::audio::core::ListDNode* lpLink = Aems::gModuleBankList.GetHead();
         lpLink; lpLink = lpLink->pnext)
    {
        Aems::ModuleBank* lpBank = Aems::ModuleBankFromLink(lpLink);
        if (lpBank->miModuleBankHandle != lpCommand->miBankHandle)
            continue;

        Aems::gModuleBankList.Remove(lpLink);
        break;
    }
    if (!Aems::gModuleBankList.GetHead())
    {
        Aems::RemoveAemsTimer();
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
// are the audio PDB's Snd9::PlayerPlay (0x82B72C10) and Snd9::PlayerUpdate (0x82B72160).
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
                const AemsDef::Snd10SampleEntry* lpSelection =
                    reinterpret_cast<const AemsDef::Snd10SampleEntry*>(apState->mpSampleSelectorTable + 1 + 3 * liIndex);
                if (static_cast<u16>(lpSelection->miSampleNum) != 0xFFFFu)
                {
                    apState->mpPlayer = Snd9::PlayerPlay(apState, *lpSelection);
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
        liControl = Snd9::PlayerUpdate(apState);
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

// The audio MAP's ?SNDAEMSI_createmodulebankhandle@@YAHXZ: the bank handle counter, a function-local static of the audio
// PDB (S_LDATA32 modulebankhandle; ARTIST 0x83277604). ARTIST has no out-of-line copy: SNDAEMS_addmodulebank inlines it
// (0x82B71BA0..0x82B71BBC, `addic.` on the incremented counter, then `li 1` when it wrapped negative).
int SNDAEMSI_createmodulebankhandle()
{
    static int modulebankhandle = 0;
    modulebankhandle++;
    if (modulebankhandle < 0)
        modulebankhandle = 1;
    return modulebankhandle;
}

// The audio MAP's ?SNDAEMSI_resolvemodulebank@@YAXPAUModuleBank@AemsDef@@PAUFUNCFIXUPHEADER@2@PADH@Z; ARTIST 0x82B717C8
// (780 B), called only by SNDAEMS_addmodulebank. The bank was copied to its final home by the caller; this links it:
// the legacy azimuth table (first bank only), the function fixups (relative displacements to the callbacks of
// sndaemsfuncs), the pointer fixups, the Csis interface handles, the per-module constructor subscriptions and the
// stream file path. The fixup tables are read from the ORIGINAL image, which pfuncfixupheader points into
// (`pfuncfixupheader - funcfixupoffset`, ARTIST 0x82B718D8).
void SNDAEMSI_resolvemodulebank(AemsDef::ModuleBank* apModuleBank, AemsDef::FUNCFIXUPHEADER* apFuncFixupHeader,
                                char* apStreamFileName, int aiStreamFileOffset)
{
    if (!Snd9::gAreLegacyAzimuthsInitialized)
    {
        for (int liIndex = 0; liIndex < 36; ++liIndex)
            Snd9::gLegacyAzimuths[liIndex] = Snd9::kLegacyAzimuthBytes[liIndex] << 8;
        Snd9::gAreLegacyAzimuthsInitialized = true;
    }
    sndgs.aemsrestore = &SNDAEMSI_restore;
    SNDSYS_entercritical();

    Snd9::Aems::gModuleBankList.Push(&apModuleBank->mLn);
    apModuleBank->miBankState = Snd9::BANKSTATE_ADDED;

    u8* lpBank = reinterpret_cast<u8*>(apModuleBank);
    for (s32 liFixup = 0; liFixup < apFuncFixupHeader->miNumFixups; ++liFixup)
    {
        u32* lpWord = reinterpret_cast<u32*>(lpBank + apFuncFixupHeader->maFixups[liFixup]);
        *lpWord = reinterpret_cast<u32>(Snd9::Aems::gapAemsUpdateFunctions[*lpWord]) - reinterpret_cast<u32>(lpWord) - 4;
    }

    const u8* lpSource = reinterpret_cast<const u8*>(apFuncFixupHeader) - apModuleBank->miFuncFixupOffset;
    const AemsDef::STATICDATAFIXUPHEADER* lpStaticDataFixups =
        reinterpret_cast<const AemsDef::STATICDATAFIXUPHEADER*>(lpSource + apModuleBank->miStaticDataFixupOffset);
    for (s32 liFixup = 0; liFixup < lpStaticDataFixups->miNumFixups; ++liFixup)
    {
        u32* lpWord = reinterpret_cast<u32*>(lpBank + lpStaticDataFixups->maFixups[liFixup]);
        *lpWord += reinterpret_cast<u32>(lpBank);
    }

    const AemsDef::InterfaceFixupHeader* lpInterfaceFixups =
        reinterpret_cast<const AemsDef::InterfaceFixupHeader*>(lpSource + apModuleBank->miInterfaceOffset);
    for (s32 liFixup = 0; liFixup < lpInterfaceFixups->miNumFixups; ++liFixup)
    {
        const AemsDef::InterfaceReference& lrReference = lpInterfaceFixups->maReferences[liFixup];
        const u16* lpId = reinterpret_cast<const u16*>(lpSource + lrReference.miIDOffset);
        Csis::InterfaceId lInterfaceId;
        lInterfaceId.systemCrc = lpId[0];
        lInterfaceId.interfaceCrc = lpId[1];
        // The interface record is two u16 CRCs followed by the NUL-terminated interface name, which InterfaceId points at (DWARF csis.h:96 pString);
        // the name is the bank's own bytes, so the u16 cursor is read back as a character pointer.
        lInterfaceId.pString = reinterpret_cast<const char*>(lpId + 2);
        if (lrReference.muType == AemsDef::INTERFACETYPE_GLOBALVARIABLE)
            reinterpret_cast<Csis::GlobalVariableHandle*>(lpBank + lrReference.miHandleOffset)->SetFast(&lInterfaceId);
        else if (lrReference.muType == AemsDef::INTERFACETYPE_CLASS)
            reinterpret_cast<Csis::ClassHandle*>(lpBank + lrReference.miHandleOffset)->SetFast(&lInterfaceId);
        else
            reinterpret_cast<Csis::FunctionHandle*>(lpBank + lrReference.miHandleOffset)->SetFast(&lInterfaceId);
    }

    Snd9::Aems::ModuleRecord* lpModule = reinterpret_cast<Snd9::Aems::ModuleRecord*>(lpBank + apModuleBank->miModuleOffset);
    for (s32 liModule = 0; liModule < apModuleBank->muModuleCount; ++liModule)
    {
        lpModule->mConstructorNode.mpClientData = lpModule;
        lpModule->mpProgram = lpBank + reinterpret_cast<u32>(lpModule->mpProgram);
        lpModule->mpInstanceTemplate = lpBank + reinterpret_cast<u32>(lpModule->mpInstanceTemplate);
        lpModule->mConstructorNode.mpfnConstructor = &SNDAEMSI_CreateModuleInstance;
        Csis::Class::SubscribeConstructorFast(&lpModule->mClassHandle, &lpModule->mConstructorNode);
        s32* lpOffsets = Snd9::Aems::ModuleRecordOffsets(lpModule);
        s32* lpOffset = lpOffsets;
        for (s32 liPlayer = 0; liPlayer < lpModule->muSamplePlayerCount; ++liPlayer, ++lpOffset)
            *reinterpret_cast<void**>(static_cast<u8*>(lpModule->mpInstanceTemplate) + *lpOffset) = apModuleBank;
        lpModule = reinterpret_cast<Snd9::Aems::ModuleRecord*>(
            lpOffsets + (lpModule->muAlternateCount + lpModule->muSamplePlayerCount));
    }

    if (apStreamFileName && *apStreamFileName)
    {
        apModuleBank->mpStreamFilePath = static_cast<char*>(
            rw::audio::core::System::GetInstance()->Alloc(std::strlen(apStreamFileName) + 1, "AEMS Stream File Path", 16, 0));
        std::strcpy(apModuleBank->mpStreamFilePath, apStreamFileName);
        apModuleBank->miStreamFileOffset = aiStreamFileOffset;
    }
    else
    {
        apModuleBank->mpStreamFilePath = 0;
    }
    SNDSYS_leavecritical();
}

// The audio MAP's ?SNDAEMS_addmodulebank@@YAHPAXPADHP6APAX0HH@Z@Z; ARTIST 0x82B71B80 (236 B), called by
// AemsContent::DoOnPostLoad. Gives the bank its handle, asks the caller's allocation hook for the bank's final home
// (resident part plus the padded sample bank) and, when that is a different block, copies both over before linking.
// Returns the handle, or RESULT_ERR_GENERAL when the hook returns nothing.
int SNDAEMS_addmodulebank(void* apBank, char* apStreamFileName, int aiStreamFileNameOffset,
                          void* (*apMallocCb)(void*, int, int))
{
    AemsDef::ModuleBank* lpBank = static_cast<AemsDef::ModuleBank*>(apBank);
    void* lpSampleBank = 0;
    AemsDef::ModuleBank* lpFinalBank = lpBank;
    lpBank->miModuleBankHandle = SNDAEMSI_createmodulebankhandle();
    if (lpBank->miSfxBankOffset != 0)
    {
        lpSampleBank = reinterpret_cast<u8*>(lpBank) + lpBank->miSfxBankOffset;
        lpBank->mpSnd10SampleBankHeader = lpSampleBank;
    }
    AemsDef::ModuleBank* lpNewBank = static_cast<AemsDef::ModuleBank*>(
        apMallocCb(lpBank, lpBank->miResidentSize + lpBank->miSfxBankSizePadded, lpBank->miTotalSize));
    if (!lpNewBank)
        return Snd9::RESULT_ERR_GENERAL;
    if (lpNewBank != lpBank)
    {
        std::memcpy(lpNewBank, lpBank, lpBank->miResidentSize);
        lpFinalBank = lpNewBank;
        if (lpNewBank->miSfxBankOffset != 0)
        {
            std::memcpy(reinterpret_cast<u8*>(lpNewBank) + lpNewBank->miResidentSize, lpSampleBank,
                        lpNewBank->miSfxBankSizePadded);
            lpNewBank->mpSnd10SampleBankHeader = reinterpret_cast<u8*>(lpNewBank) + lpNewBank->miSfxBankOffset;
        }
    }
    SNDAEMSI_resolvemodulebank(lpFinalBank,
                               reinterpret_cast<AemsDef::FUNCFIXUPHEADER*>(
                                   reinterpret_cast<u8*>(lpBank) + lpFinalBank->miFuncFixupOffset),
                               apStreamFileName, aiStreamFileNameOffset);
    return lpFinalBank->miModuleBankHandle;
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
