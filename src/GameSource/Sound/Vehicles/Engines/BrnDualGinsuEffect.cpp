#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnDualGinsuEffect.h"
#include <cstdlib>
#include <cstring>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Sound/Vehicles/Engines/BrnHybridExhaustControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"
#include "GameSource/Sound/Vehicles/BrnAIVehicleStateManager.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"          // PlayerVoice::SK_PLAYER_SLOT_NAME
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"  // GenericRwacFactory::SK_NAME
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Module/LogicModule/Brn3DEffectControl.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEnginesNames.h"            // K_DefaultSendName (DWARF cpp:70)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"         // SubmixVoiceSpec send names
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"    // AICarSubmixVoiceSpec parameter names

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Clamp (UpdateGainGraph, DWARF `using namespace rw::math::fpu`)

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_DUALGINSUEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Engines/BrnDualGinsuEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Engines::DualGinsuEffect -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The graph evaluators reuse the committed
// serialized Graph / Point layout (BrnSoundLoopModelData.h) BY NAME. Principal bodies:
//   LoopOutputs::UpdateGainGraph   @ 0x82699F90  (preserved)
//   LoopOutputs::Update            @ 0x826B3DD8  (preserved)
//   AttachPartialToVoice           @ 0x826EC090
//   GetFreeLoopModelVoice          @ 0x826E0F78
//   `scalar deleting destructor'   @ 0x826E0EF0  (-> ~DualGinsuEffect anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// ARTIST menu backing cells shared with DebugComponent::OnActivate.
s32 KI_DEBUG_PITCH_BELOW_IDLE_DECEL_GINSU = 0; // dword_82FFB884
s32 KI_DEBUG_PRINT_RPM_OUTPUT = 0;             // dword_82FFB888
s32 KI_DEBUG_PRINT_LOOP_OUTPUT = 0;            // dword_82FFB88C
s32 KI_DEBUG_DUMP_LOOP_DATA = 0;               // dword_82FFB890
f32 KF_MIN_PITCH = 0.0f;                       // 0x82FFB894 (DWARF cpp:41)
f32 KF_MAX_PITCH = 4.0f;                       // 0x82F2CCCC (DWARF cpp:42)
f32 KF_VOLUME_TOLERANE = 0.01f;                // 0x82F2CCD0 (DWARF cpp:44; the name's spelling is DWARF's)
bool KB_GINSU_PAUSE_ENABLED = false;           // 0x82FFB86D (DWARF cpp:46)
bool KF_PANNING_ON = true;                      // byte_82F2CCD4
f32 KF_PANNING_DISTANCE = 0.75f;               // flt_82F2CCD8
f32 KF_PANNING_SIZE = 1.0f;                     // flt_82F2CCDC
f32 KF_PANNING_TWIST = 0.0f;                   // flt_82FFB898
f32 KF_PANNING_CENTRELEVEL = 1.0f;             // flt_82F2CCE0
f32 KF_PANNING_MAINLEVEL = 1.0f;               // flt_82F2CCE4
f32 KF_PANNING_LFELEVEL = 1.0f;                // flt_82F2CCE8
s32 KI_DEBUG_SPEW_AI_ENGINE_INFO = -1;          // dword_82F2CCFC
f32 KF_DEBUG_SHUFFLE_PITCH = 1.0f;              // flt_82F2CD00
f32 KF_HARDCODE_RPM = 0.0f;                     // flt_82FFB8A0

// ARTIST reads the interned slot / factory names from their statics PlayerVoice::SK_PLAYER_SLOT_NAME
// (0x830080A8) and GenericRwacFactory::SK_NAME (0x83008650) at every use; no file-scope copies.
static const u32 guSend01Name = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("Send01"));
static const u32 guReverbSendName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("ReverbSend"));
static const u32 guGinsuSlotName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("GinsuSlot"));
static const u32 guLoopPitchParameterName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash(
        "~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~"));
static const u32 guGinsuFrequencyName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("GinsuFrequency"));
static const u32 guGinsuSetPitchName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("GinsuSetPitch"));
static const u32 guGinsuSetShuffleWidthName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("GinsuSetShuffleWidth"));
static const u32 guGinsuPauseName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("GinsuPause"));

// DWARF BrnDualGinsuEffect.cpp:71..:107 (no `extern`: internal linkage): the file's `const Name` objects, built by the TU's
// dynamic initialisers in this order (ARTIST 0x82C61F78..0x82C62398); each is read from its .bss slot (UpdateParams
// 0x826B3808: `lis r11, -0x7d00; lwz r11, -0x4228(r11)`). K_DefaultSendName (:70) is BrnEnginesNames.h's shared object. The
// strings are the image's own (0x82C6xxxx initialisers' MakeHash arguments); addresses are the objects' ARTIST slots.
static const CgsSound::Playback::Name K_GinsuSlotName("GinsuSlot");                 // 0x830060C4
static const CgsSound::Playback::Name K_PanningAngle("PanningAngle");               // 0x8300A6F0
static const CgsSound::Playback::Name K_PanningDistance("PanningDistance");         // 0x82FFBDD8
static const CgsSound::Playback::Name K_PanningSize("PanningSize");                 // 0x83006020
static const CgsSound::Playback::Name K_PanningTwist("PanningTwist");               // 0x830083FC
static const CgsSound::Playback::Name K_PanningCentreLevel("PanningCentreLevel");   // 0x83008384
static const CgsSound::Playback::Name K_PanningMainLevel("PanningMainLevel");       // 0x83005F20
static const CgsSound::Playback::Name K_PanningLfeLevel("PanningLfeLevel");         // 0x83005FB8
static const CgsSound::Playback::Name K_SimplePanningAzimuth("SimplePanningAzimuth");         // 0x83008188
static const CgsSound::Playback::Name K_SimplePanningRadius("SimplePanningRadius");           // 0x83005F2C
static const CgsSound::Playback::Name K_SimplePanningCentreLevel("SimplePanningCentreLevel"); // 0x8300602C
static const CgsSound::Playback::Name K_SimplePanningMainLevel("SimplePanningMainLevel");     // 0x82FFDF18
static const CgsSound::Playback::Name K_SimplePanningLfeLevel("SimplePanningLfeLevel");       // 0x83008338
static const CgsSound::Playback::Name K_REVERSE_WHINE_NAME(
    "gamedb://burnout5/Burnout/Sound/GlobalWaves/ReverseWhine.wav.WaveFile?ID=584565");       // 0x830083F0
static const CgsSound::Playback::Name K_CutoffFreq("CutoffFreq");                   // 0x8300815C
static const CgsSound::Playback::Name K_LoopSendName("Send01");                     // 0x83005FD0
static const CgsSound::Playback::Name K_ReverbSendName("ReverbSend");               // 0x83008174
static const CgsSound::Playback::Name K_VoiceSpecName("LoopVoiceSpec");             // 0x83008078
static const CgsSound::Playback::Name K_LowShelfFreq("LowShelfFreq");               // 0x830060A0
static const CgsSound::Playback::Name K_LowShelfGain("LowShelfGain");               // 0x83008350
static const CgsSound::Playback::Name K_HighShelfFreq("HighShelfFreq");             // 0x830060C8
static const CgsSound::Playback::Name K_HighShelfGain("HighShelfGain");             // 0x83008310
static const CgsSound::Playback::Name K_PeakingFreq("PeakingFreq");                 // 0x830082F0
static const CgsSound::Playback::Name K_PeakingGain("PeakingGain");                 // 0x82FFBDDC
static const CgsSound::Playback::Name K_PeakingQ("PeakingQ");                       // 0x82FFBDD4

static const u32 guPanningAngleName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningAngle"));
static const u32 guPanningDistanceName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningDistance"));
static const u32 guPanningSizeName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningSize"));
static const u32 guPanningTwistName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningTwist"));
static const u32 guPanningCentreLevelName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningCentreLevel"));
static const u32 guPanningMainLevelName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningMainLevel"));
static const u32 guPanningLfeLevelName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PanningLfeLevel"));
static const u32 guCutoffFreqName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("CutoffFreq"));
// ARTIST CRT @ 0x82C63BD8: AICarSubmixVoiceSpec parameter 0.
static const u32 guAILowPassFrequencyName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("LowPassFrequency"));
static const u32 guLowShelfFreqName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("LowShelfFreq"));
static const u32 guLowShelfGainName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("LowShelfGain"));
static const u32 guHighShelfFreqName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("HighShelfFreq"));
static const u32 guHighShelfGainName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("HighShelfGain"));
static const u32 guPeakingFreqName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PeakingFreq"));
static const u32 guPeakingGainName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PeakingGain"));
static const u32 guPeakingQName = static_cast<u32>(
    CgsSound::Playback::Name::MakeHash("PeakingQ"));

// ---------------------------------------------------------------------------
// FLT_EPSILON, the IsZero threshold the X360 build inlines for RwMathFPU::IsZero.
static const f32 KF_FLT_EPSILON = 1.192092896e-7f;
static const f32 KF_ZERO = 0.0f;
static const f32 KF_ONE  = 1.0f;

// RwMathFPU::IsZero -- |afValue| < FLT_EPSILON (matches the inlined +/-epsilon compare).
static inline bool IsZero( f32 afValue )
{
    return !(afValue > KF_FLT_EPSILON) && !(afValue < -KF_FLT_EPSILON);
}

// ARTIST 0x82F2F5E8: {0x10000, "DualGinsuEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> DualGinsuEffect::sTypeInfo(
    0x10000, "DualGinsuEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &DualGinsuEffect::CreateObject);

CgsSound::Logic::EffectObject* DualGinsuEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) DualGinsuEffect();
    else
        return new (sTypeInfo.typeName, true) DualGinsuEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* DualGinsuEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* DualGinsuEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* DualGinsuEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// DWARF BrnDualGinsuEffect.h:189 (constructor). ARTIST 0x826C8980 writes the three control pointers, runs the
// members' own constructors (Voice x3, LoopOutputs x10 = thirty 1.0f stores, Content x10, VoiceWrapper x2, Voice x2,
// DataPoint<f32> x3), zeroes miNumberOfLoops, then the body statements. The PS3 line table
// (DecFIGS_Burnout_Internal_PS3.ELF.lineinfo.json, the constructor inlined into CreateObject 0x8B11A0) gives the
// statement lines of BrnDualGinsuEffect.h: 349 the prepare state (+0x44), then 351 mfLowShelfFreq, 352
// mfLowShelfGain, 354 mfHighShelfFreq, 355 mfHighShelfGain, 357 mfMinRpm, 358 mfDecelMinRpm, 360 mfPeakingFreq, 361
// mfPeakingGain, 362 mfPeakingQ: body assignments in that text order, which is ARTIST's store order too (0x826C8B7C..
// 0x826C8BA0: +0x44, 0x2CC, 0x2D0, 0x2D4, 0x2D8, 0x2C4, 0x2C8, 0x2DC, 0x2E0, 0x2E4); an init list would store them in
// declaration order (mfMinRpm first).
// It never writes maiVoiceToPartial / maiPartialToVoice / mapLoopContentSpecs (Prepare fills them, as the
// -1 assignments there show), the submix indices, the resource handles, mSubmixIdent or miAIEngineIndex.
DualGinsuEffect::DualGinsuEffect()
    : mpHybridControl(0)
    , mpPhysicsControl(0)
    , mpEngineControl(0)
    , miNumberOfLoops(0)
{
    meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_NONE;
    mfLowShelfFreq = 0.0f;
    mfLowShelfGain = 0.0f;
    mfHighShelfFreq = 0.0f;
    mfHighShelfGain = 0.0f;
    mfMinRpm = 0.0f;
    mfDecelMinRpm = 0.0f;
    mfPeakingFreq = 0.0f;
    mfPeakingGain = 0.0f;
    mfPeakingQ = 0.0f;
}

// ---------------------------------------------------------------------------
// DualGinsuEffect::LoopOutputs::UpdateGainGraph  @ 0x82699F90
// ---------------------------------------------------------------------------
// DWARF BrnDualGinsuEffect.h:152 `bool UpdateGainGraph(float32_t, const Graph &)` (cpp:1066 `(float32_t lfInput, const Graph&
// lGraph)`, body hint cpp:1068 `using namespace rw::math::fpu`; locals `uint8_t i` :1078, `lfDeltaX` :1089, `lfResult` :1090).
// The parameter is the f32 ARTIST reads without a frsp (0x82699FAC `fmr f31, f1`); the points pointer is read from lGraph
// again after each assert call (0x8269A034 / 0x8269A108), and the segment search runs on the one byte counter `i`
// (0x8269A094 `clrlwi r8, r10, 24`).
bool DualGinsuEffect::LoopOutputs::UpdateGainGraph( f32 lfInput,
                                                    const BrnSound::Vehicles::Engines::Graph& lGraph )
{
    CGS_ASSERT_AT(lGraph.mu8NumOfPoints > 1, "lGraph.mu8NumOfPoints > 1", BRN_DUALGINSUEFFECT_CPP_FILE, 1070);
    CGS_ASSERT_AT(lGraph.mi8XAxis != LoopInputs::E_UNKNOWN, "lGraph.mi8XAxis != LoopInputs::E_UNKNOWN", BRN_DUALGINSUEFFECT_CPP_FILE, 1071);
    CGS_ASSERT_AT(lGraph.mi8YAxis != E_UNKNOWN, "lGraph.mi8YAxis != E_UNKNOWN", BRN_DUALGINSUEFFECT_CPP_FILE, 1072);

    // Clamp the input into [points[0].x, points[last].x]: rw::math::fpu::Clamp, the two fsel of 0x8269A058..0x8269A064.
    lfInput = rw::math::fpu::Clamp(lfInput, lGraph.mpaPoints[0].mfXpos,
                                   lGraph.mpaPoints[lGraph.mu8NumOfPoints - 1].mfXpos);

    // Find the segment [points[i].x, points[i+1].x) the clamped value falls in.
    u8 i;
    for ( i = 0; i < lGraph.mu8NumOfPoints - 1; ++i )
    {
        if ( lfInput >= lGraph.mpaPoints[i].mfXpos && lfInput < lGraph.mpaPoints[i + 1].mfXpos )
            break;
    }

    // Linear interpolation across the chosen segment.
    const f32 lfDeltaX = lGraph.mpaPoints[i + 1].mfXpos - lGraph.mpaPoints[i].mfXpos;
    CGS_ASSERT_AT(!IsZero(lfDeltaX), "!RwMathFPU::IsZero( lfDeltaX )", BRN_DUALGINSUEFFECT_CPP_FILE, 1093);

    const f32 lfResult = (((lfInput - lGraph.mpaPoints[i].mfXpos) / lfDeltaX) *
                          (lGraph.mpaPoints[i + 1].mfYpos - lGraph.mpaPoints[i].mfYpos)) +
                         lGraph.mpaPoints[i].mfYpos;

    CGS_ASSERT_AT(lGraph.mi8YAxis == E_GAIN, "lGraph.mi8YAxis == E_GAIN", BRN_DUALGINSUEFFECT_CPP_FILE, 1101);

    // Multiply the GAIN output in place (mafData[+4] == mafData[E_GAIN]).
    mafData[E_GAIN] = lfResult * mafData[E_GAIN];

    // Range-check the just-written output (indexed by the graph's output axis).
    CGS_ASSERT_AT(mafData[lGraph.mi8YAxis] >= KF_ZERO && mafData[lGraph.mi8YAxis] <= KF_ONE,
        "Volume out of range?! You got your data right?!", BRN_DUALGINSUEFFECT_CPP_FILE, 1108);

    return !IsZero(lfResult);
}

// DWARF BrnDualGinsuEffect.h:157 `void UpdatePitchGraph(float32_t, const Graph &)` (cpp:1124 `(float32_t lfInput, const
// Graph& lGraph)`, locals `lfDeltaX` :1131, `lfResult` :1132). ARTIST 0x8269A1E8: the point-count assert (:1126), the
// clamp and the delta, the zero-delta assert (:1135), the interpolation, then the axis assert (:1143) and the single
// store of the PITCH output (0x8269A2F0 stores after the last assert).
void DualGinsuEffect::LoopOutputs::UpdatePitchGraph(
    f32 lfInput, const BrnSound::Vehicles::Engines::Graph& lGraph)
{
    CGS_ASSERT_AT(lGraph.mu8NumOfPoints == 2, "lGraph.mu8NumOfPoints == 2", BRN_DUALGINSUEFFECT_CPP_FILE, 1126);

    lfInput = rw::math::fpu::Clamp(lfInput, lGraph.mpaPoints[0].mfXpos, lGraph.mpaPoints[1].mfXpos);

    const f32 lfDeltaX = lGraph.mpaPoints[1].mfXpos - lGraph.mpaPoints[0].mfXpos;
    CGS_ASSERT_AT(!IsZero(lfDeltaX), "!RwMathFPU::IsZero( lfDeltaX )", BRN_DUALGINSUEFFECT_CPP_FILE, 1135);

    const f32 lfResult = (((lfInput - lGraph.mpaPoints[0].mfXpos) / lfDeltaX) *
                          (lGraph.mpaPoints[1].mfYpos - lGraph.mpaPoints[0].mfYpos)) +
                         lGraph.mpaPoints[0].mfYpos;

    CGS_ASSERT_AT(lGraph.mi8YAxis == E_PITCH, "lGraph.mi8YAxis == E_PITCH", BRN_DUALGINSUEFFECT_CPP_FILE, 1143);

    mafData[E_PITCH] = lfResult;
}

// ---------------------------------------------------------------------------
// DualGinsuEffect::LoopOutputs::Update  @ 0x826B3DD8
// ---------------------------------------------------------------------------
bool DualGinsuEffect::LoopOutputs::Update( f32 lfRpm, f32 lfAccelerator,
                                          const BrnSound::Vehicles::Engines::Partial& lPartial )
{
    // Reset all three outputs to 1.0 (stfs flt_82001C98 at +0/+4/+8).
    mafData[E_UNKNOWN] = KF_ONE;
    mafData[E_GAIN]    = KF_ONE;
    mafData[E_PITCH]   = KF_ONE;

    // The asserts and the calls read lPartial.mpaGraphs afresh each time (ARTIST reloads `lwz 4(r30)` before
    // every use: the assert texts name `lPartial.mpaGraphs[n]`), never through a hoisted local.
    CGS_ASSERT_AT(lPartial.mu8NumOfGraphs == 3, "lPartial.mu8NumOfGraphs == 3", BRN_DUALGINSUEFFECT_CPP_FILE, 1034);

    // graph[1]: RPM -> GAIN.
    CGS_ASSERT_AT(lPartial.mpaGraphs[1].mi8XAxis == LoopInputs::E_RPM, "lPartial.mpaGraphs[1].mi8XAxis == LoopInputs::E_RPM", BRN_DUALGINSUEFFECT_CPP_FILE, 1035);
    CGS_ASSERT_AT(lPartial.mpaGraphs[1].mi8YAxis == E_GAIN, "lPartial.mpaGraphs[1].mi8YAxis == LoopOutputs::E_GAIN", BRN_DUALGINSUEFFECT_CPP_FILE, 1036);

    if ( UpdateGainGraph(lfRpm, lPartial.mpaGraphs[1]) )
    {
        // graph[2]: ACCELERATOR -> GAIN.
        CGS_ASSERT_AT(lPartial.mpaGraphs[2].mi8XAxis == LoopInputs::E_ACCELERATOR, "lPartial.mpaGraphs[2].mi8XAxis == LoopInputs::E_ACCELERATOR", BRN_DUALGINSUEFFECT_CPP_FILE, 1041);
        CGS_ASSERT_AT(lPartial.mpaGraphs[2].mi8YAxis == E_GAIN, "lPartial.mpaGraphs[2].mi8YAxis == LoopOutputs::E_GAIN", BRN_DUALGINSUEFFECT_CPP_FILE, 1042);
        UpdateGainGraph(lfAccelerator, lPartial.mpaGraphs[2]);

        // graph[0]: RPM -> PITCH.
        CGS_ASSERT_AT(lPartial.mpaGraphs[0].mi8XAxis == LoopInputs::E_RPM, "lPartial.mpaGraphs[0].mi8XAxis == LoopInputs::E_RPM", BRN_DUALGINSUEFFECT_CPP_FILE, 1045);
        CGS_ASSERT_AT(lPartial.mpaGraphs[0].mi8YAxis == E_PITCH, "lPartial.mpaGraphs[0].mi8YAxis == LoopOutputs::E_PITCH", BRN_DUALGINSUEFFECT_CPP_FILE, 1046);
        UpdatePitchGraph(lfRpm, lPartial.mpaGraphs[0]);

        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// DualGinsuEffect::AttachPartialToVoice  @ 0x826EC090
//   maiVoiceToPartial[liVoice]   = liPartial;
//   maiPartialToVoice[liPartial] = liVoice;
//   DualGinsuEffect_AttachVoiceContent(&mLoopModelVoice[liVoice], guLoopModelSlotName,
//                                      mapLoopContentSpecs[liPartial]);
//   mLoopModelVoice[liVoice].Play(0);
//
// DWARF BrnDualGinsuEffect.h:425. Bind the partial<->voice mapping both ways, attach the loop-model content spec
// (the slot name is PlayerVoice::SK_PLAYER_SLOT_NAME, ARTIST 0x826EC0C8), then start the voice. ARTIST's 120 B
// copy has no null test and no assert on the content pointer.
// ---------------------------------------------------------------------------
void DualGinsuEffect::AttachPartialToVoice(s32 liPartial, s32 liVoice)
{
    maiVoiceToPartial[liVoice]   = liPartial;
    maiPartialToVoice[liPartial] = liVoice;

    CgsSound::Logic::Voice* lpVoice = &mLoopModelVoice[liVoice];
    const CgsSound::Logic::Content* lpContent = mapLoopContentSpecs[liPartial];
    lpVoice->Attach(static_cast<s32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue()), *lpContent);

    lpVoice->Play(0);
}

// ---------------------------------------------------------------------------
// DualGinsuEffect::GetFreeLoopModelVoice  @ 0x826E0F78
//
// Scan the KI_LOOP_VOICE_COUNT active loop-voice slots for the one whose assigned
// partial has the quietest GAIN output. If that minimum gain is below the caller's
// threshold (afThreshold), stop+detach that voice, clear its partial<->voice mapping
// both ways, and return the freed slot index. Otherwise return -1 (nothing evicted).
// The scan stops early at the first maiVoiceToPartial[i] == -1 (an unused slot),
// returning that slot, and only evicts once all KI_LOOP_VOICE_COUNT slots are examined.
// ---------------------------------------------------------------------------
s32 DualGinsuEffect::GetFreeLoopModelVoice(f32 lfGain)
{
    // DWARF (BrnSoundUnity, BrnDualGinsuEffect.h:396..399): liVoiceWithLeastGain, lfLeastGainOnVoice and the
    // loop's liVoiceIndex. A free slot is returned at once (ARTIST 0x826E0FA8 branches out with r3 = the
    // index); the eviction writes the voice's Stop/Detach and both map clears in line, detaching by the
    // PlayerVoice::SK_PLAYER_SLOT_NAME static (0x830080A8).
    s32 liVoiceWithLeastGain = -1;
    f32 lfLeastGainOnVoice   = 1.0f;
    for (s32 liVoiceIndex = 0; liVoiceIndex < KI_LOOP_VOICE_COUNT; ++liVoiceIndex)
    {
        if (maiVoiceToPartial[liVoiceIndex] == -1)
            return liVoiceIndex;

        if (mLoopModelOutput[maiVoiceToPartial[liVoiceIndex]].GetOutput(LoopOutputs::E_GAIN) < lfLeastGainOnVoice)
        {
            lfLeastGainOnVoice   = mLoopModelOutput[maiVoiceToPartial[liVoiceIndex]].GetOutput(LoopOutputs::E_GAIN);
            liVoiceWithLeastGain = liVoiceIndex;
        }
    }

    if (lfGain > lfLeastGainOnVoice)
    {
        mLoopModelVoice[liVoiceWithLeastGain].Stop();
        mLoopModelVoice[liVoiceWithLeastGain].Detach(
            static_cast<s32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue()));
        maiPartialToVoice[maiVoiceToPartial[liVoiceWithLeastGain]] = -1;
        maiVoiceToPartial[liVoiceWithLeastGain] = -1;
        return liVoiceWithLeastGain;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// ~DualGinsuEffect  @ 0x826E0EF0  (anchor for the X360 `scalar deleting destructor').
// Forwards to the inherited BrnEffectObject teardown (dual-base settle) + the embedded
// Voice/VoiceWrapper member dtors (compiler-synthesised); this leaf adds nothing. The
// (a2 & 1) allocator-free tail is left to the host toolchain (off_82FFB954 not homed).
// ---------------------------------------------------------------------------
DualGinsuEffect::~DualGinsuEffect()
{
}

s32 DualGinsuEffect::GetController(s32 aiSlot)
{
    // ARTIST 0x82684E88: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 6;
    case 1:
        return 0;
    case 2:
        return 4;
    default:
        return -1;
    }
}

void DualGinsuEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82684EC0: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl = static_cast<PhysicsControl*>(apController);
        break;
    case 4:
        mpEngineControl = static_cast<EngineControl*>(apController);
        break;
    case 6:
        mpHybridControl = static_cast<HybridExhaustControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_DUALGINSUEFFECT_CPP_FILE, 211);
        break;
    }
}

// ARTIST 0x826E41D8 (356 B). Only the player engine (state 1) loads data: the loop model name comes from the hybrid control's
// engine attributes, re-read at every use (0x826E4208 / 0x826E428C / 0x826E4318), and is asserted set (DWARF lStrStream :430) and
// non-empty (:431, the inline strcmp against "" at 0x820046A7) before LoadAsset(name, 6, 0) (0x826E4320). Any other state just
// moves to the PREPARING attach state (0x826E432C). No null guards of ours.
void DualGinsuEffect::SetupLoadData()
{
    if (GetStateId() == 1)
    {
        CGS_ASSERT_STREAM_AT(mpHybridControl->GetVehicleEngineAttributes().LoopModel() != 0, "Bad Engine Data",
                             BRN_DUALGINSUEFFECT_CPP_FILE, 430);
        CGS_ASSERT_STREAM_AT(std::strcmp(mpHybridControl->GetVehicleEngineAttributes().LoopModel(), "") != 0, "Bad Engine Data",
                             BRN_DUALGINSUEFFECT_CPP_FILE, 431);
        LoadAsset(mpHybridControl->GetVehicleEngineAttributes().LoopModel(), E_SOUND_DATA_POOL,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
    }
    else
    {
        SetAttachState(CgsSound::Logic::EffectBase::E_ATTACH_STATE_PREPARING);
    }
}

// ARTIST 0x826F14C0 (2,620 B). The prepare state machine: every case stores its own state and falls into the next, and
// no guard or assert of ours is left (DWARF locals lRwacFactory :471, lacPath :594, lpAIVehicleStateManager :608 / :667,
// lpVehicleState :612, lLoopModelData :622, liVoiceIndex :634, luPartialIndex :644, i :653 / :665, lCreateAccelParams :679,
// lVoiceSpecName :682, lContentSpecName :684, lCreateDecelParams :718, liLoop :757, liIndex :787).
//   NONE / INITIALIZE_SUBMIX: EffectBase::Attach's counter and detach-state stores, then the submix voices: the player's
//     PlayerCarSubmixVoiceSpec, or the AI reverb submix and AICarSubmixVoiceSpec (its identifier is the AI reverb submix's), with
//     the parameter / send indices of each spec.
//   WAIT_FOR_CREATE: straight on to CREATE_VOICES.
//   CREATE_VOICES: connect the submix sends, set the panning from the KF_PANNING_* tunables, copy the engine attributes,
//     load the loop model asset (the AI engine's bundle path for state 2), create the three loop voices and the content
//     specs, then the accel and decel Ginsu voices (each plays at once).
//   VOICES_ARE_PLAYING: wait for every loop content spec (player engines) and both Ginsu voices, then connect the loop
//     voices to the submix.
bool DualGinsuEffect::Attach()
{
    switch (meDualGinsuPrepareState)
    {
    case E_GINSU_PREPARE_STATE_NONE:
        CgsSound::Logic::EffectBase::Attach();
        // fall through
    case E_GINSU_PREPARE_STATE_INITIALIZE_SUBMIX:
    {
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_INITIALIZE_SUBMIX;
        CgsSound::Logic::Command::QueueElement lRwacFactory = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
        if (GetStateId() == 1)
        {
            mCarSubmix.Construct(GetLogicModule(), lRwacFactory,
                                 static_cast<u32>(CgsSound::Playback::Name("PlayerCarSubmixVoiceSpec").GetValue()));
            miCarSubmixSend01Index = 0;
            miCarSubmixReverbIndex = 1;
            miCarSubmixPanningAngleIndex = 8;
            miCarSubmixPanningDistanceIndex = 9;
            miCarSubmixPanningSizeIndex = 10;
            miCarSubmixPanningTwistIndex = 11;
            miCarSubmixPanningCentreLevelIndex = 12;
            miCarSubmixPanningMainLevelIndex = 13;
            miCarSubmixPanningLfeLevelIndex = 14;
            miCarSubmixCutoffFreq = 7;
            miCarSubmixLowShelfFreq = 3;
            miCarSubmixLowShelfGain = 4;
            miCarSubmixHighShelfFreq = 5;
            miCarSubmixHighShelfGain = 6;
            miCarSubmixPeakingFreq = 0;
            miCarSubmixPeakingGain = 1;
            miCarSubmixPeakingQ = 2;
            mSubmixIdent = static_cast<u32>(mCarSubmix.GetIdent());
            meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_CREATE_VOICES;
            return false;
        }
        else if (GetStateId() == 2)
        {
            mAICarReverbSubmix.Construct(GetLogicModule(), lRwacFactory,
                                         static_cast<u32>(CgsSound::Playback::Name("AIReverbSubmixvoiceSpec").GetValue()));
            mSubmixIdent = static_cast<u32>(mAICarReverbSubmix.GetIdent());
            mCarSubmix.Construct(GetLogicModule(), lRwacFactory,
                                 static_cast<u32>(CgsSound::Playback::Name("AICarSubmixVoiceSpec").GetValue()));
            miCarSubmixSend01Index = 0;
            miCarSubmixReverbIndex = -1;
            miCarSubmixPanningAngleIndex = 3;
            miCarSubmixPanningDistanceIndex = 4;
            miCarSubmixPanningSizeIndex = 5;
            miCarSubmixPanningTwistIndex = 6;
            miCarSubmixPanningCentreLevelIndex = 7;
            miCarSubmixPanningMainLevelIndex = 8;
            miCarSubmixPanningLfeLevelIndex = 9;
            miCarSubmixCutoffFreq = 0;
            miCarSubmixLowShelfFreq = -1;
            miCarSubmixLowShelfGain = -1;
            miCarSubmixHighShelfFreq = -1;
            miCarSubmixHighShelfGain = -1;
            miCarSubmixPeakingFreq = -1;
            miCarSubmixPeakingGain = -1;
            miCarSubmixPeakingQ = -1;
        }
    }
    // fall through
    case E_GINSU_PREPARE_STATE_WAIT_FOR_CREATE:
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_CREATE_VOICES;
        return false;

    case E_GINSU_PREPARE_STATE_CREATE_VOICES:
    {
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_CREATE_VOICES;
        if (GetStateId() == 1)
        {
            mCarSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()), 1);
            mCarSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("ReverbSend").GetValue()), 2);
        }
        else
        {
            mCarSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()), 1);
            mAICarReverbSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("ReverbSend").GetValue()), 2);
            mAICarReverbSubmix.Connect(static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue()),
                                       static_cast<u32>(mCarSubmix.GetIdent()));
        }

        mCarSubmix.SetParameter(miCarSubmixPanningDistanceIndex, KF_PANNING_DISTANCE, K_PanningDistance);
        mCarSubmix.SetParameter(miCarSubmixPanningSizeIndex, KF_PANNING_SIZE, K_PanningSize);
        mCarSubmix.SetParameter(miCarSubmixPanningTwistIndex, KF_PANNING_TWIST, K_PanningTwist);
        mCarSubmix.SetParameter(miCarSubmixPanningCentreLevelIndex, KF_PANNING_CENTRELEVEL, K_PanningCentreLevel);
        mCarSubmix.SetParameter(miCarSubmixPanningMainLevelIndex, KF_PANNING_MAINLEVEL, K_PanningMainLevel);
        mCarSubmix.SetParameter(miCarSubmixPanningLfeLevelIndex, KF_PANNING_LFELEVEL, K_PanningLfeLevel);

        mfLowShelfFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_LowShelf_Freq();
        mfLowShelfGain = mpHybridControl->GetVehicleEngineAttributes().EQ_LowShelf_Gain();
        mfHighShelfFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_HighShelf_Freq();
        mfHighShelfGain = mpHybridControl->GetVehicleEngineAttributes().EQ_HighShelf_Gain();
        mfMinRpm = mpHybridControl->GetVehicleEngineAttributes().MinRpm();
        mfDecelMinRpm = mpHybridControl->GetVehicleEngineAttributes().DecelMinRpm();
        mfPeakingFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Freq();
        mfPeakingGain = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Gain();
        mfPeakingQ = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Q();

        char lacPath[64];
        if (GetStateId() == 2)
        {
            EngineControl::GenerateEngineBundlePath(mpPhysicsControl->GetEngineComponentName(VehicleState::E_EXHAUST), lacPath);
            mLoopModelResource = GetAsset(lacPath, mpHybridControl->GetVehicleEngineAttributes().LoopModel());
        }
        else
        {
            mLoopModelResource = GetAsset(0, mpHybridControl->GetVehicleEngineAttributes().LoopModel());
        }

        AIVehicleStateManager* lpAIVehicleStateManager = 0;
        if (GetStateId() == 2)
        {
            const VehicleState* lpVehicleState = static_cast<const VehicleState*>(GetStateBase());
            lpAIVehicleStateManager = static_cast<AIVehicleStateManager*>(GetLogicModule()->GetEnvironment().GetStateManager(2));
            miAIEngineIndex = static_cast<s32>(VehicleStateManager::GetAIEngineAssignment(lpVehicleState->GetAttachInfo().miVehicleIndex)) - 1;
            miAIEngineIndex = CgsSound::Utils::IntClamp(miAIEngineIndex, 0, AIVehicleStateManager::KI_NUMBER_OF_AUDIO_AI_ENGINES - 1);
        }

        {
            CgsResource::ResourcePtr<LoopModelData> lLoopModelData(mLoopModelResource);
            miNumberOfLoops = lLoopModelData->muNumOfPartials;
            CGS_ASSERT_AT(miNumberOfLoops <= KI_MAX_LOOPS && miNumberOfLoops > 0,
                          "miNumberOfLoops <= KI_MAX_LOOPS && miNumberOfLoops > 0", BRN_DUALGINSUEFFECT_CPP_FILE, 629);
            for (s32 liVoiceIndex = 0; liVoiceIndex < KI_LOOP_VOICE_COUNT; ++liVoiceIndex)
            {
                mLoopModelVoice[liVoiceIndex].Construct(GetLogicModule(),
                                                        static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                                                        static_cast<u32>(K_VoiceSpecName.GetValue()));
                maiVoiceToPartial[liVoiceIndex] = -1;
            }
            for (u32 luPartialIndex = 0; luPartialIndex < KI_MAX_LOOPS; ++luPartialIndex)
                maiPartialToVoice[luPartialIndex] = -1;
            if (GetStateId() != 2)
            {
                for (u32 i = 0; i < miNumberOfLoops; ++i)
                {
                    maLoopContentSpecs[i].Construct(GetLogicModule(),
                                                    static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                                                    lLoopModelData->mpaPartials[i].mWaveName.GetValue());
                    mapLoopContentSpecs[i] = &maLoopContentSpecs[i];
                }
            }
            else
            {
                for (u32 i = 0; i < miNumberOfLoops; ++i)
                {
                    AIVehicleStateManager* lpAIVehicleStateManager = static_cast<AIVehicleStateManager*>(GetLogicModule()->GetEnvironment().GetStateManager(2));
                    mapLoopContentSpecs[i] = lpAIVehicleStateManager->GetLoopModelContent(miAIEngineIndex, i);
                }
            }
        }

        {
            CgsSound::Logic::VoiceWrapper::CreateParams lCreateAccelParams;
            CgsSound::Playback::Name lVoiceSpecName("GinsuVoiceSpec");
            CgsSound::Playback::Name lContentSpecName(mpHybridControl->GetVehicleEngineAttributes().GinsuFileAccel());
            lCreateAccelParams.mpLogicModule = GetLogicModule();
            lCreateAccelParams.mFactoryName = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
            lCreateAccelParams.mVoiceSpecName = static_cast<u32>(lVoiceSpecName.GetValue());
            if (GetStateId() == 2)
                lCreateAccelParams.mpContent = lpAIVehicleStateManager->GetAccelGinsuContent(miAIEngineIndex);
            else
                lCreateAccelParams.mContentSpecName = static_cast<u32>(lContentSpecName.GetValue());
            lCreateAccelParams.mSubMixVoiceID = mSubmixIdent;
            lCreateAccelParams.mSlotName = static_cast<u32>(K_GinsuSlotName.GetValue());
            lCreateAccelParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
            lCreateAccelParams.miSendIndex = 0;
            mAccelGinsuVoice.Create(lCreateAccelParams);
            mAccelGinsuVoice.Play(0);
        }
        {
            CgsSound::Logic::VoiceWrapper::CreateParams lCreateDecelParams;
            CgsSound::Playback::Name lVoiceSpecName("GinsuVoiceSpec");
            CgsSound::Playback::Name lContentSpecName(mpHybridControl->GetVehicleEngineAttributes().GinsuFileDecel());
            lCreateDecelParams.mpLogicModule = GetLogicModule();
            lCreateDecelParams.mFactoryName = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
            lCreateDecelParams.mVoiceSpecName = static_cast<u32>(lVoiceSpecName.GetValue());
            if (GetStateId() == 2)
                lCreateDecelParams.mpContent = lpAIVehicleStateManager->GetDecelGinsuContent(miAIEngineIndex);
            else
                lCreateDecelParams.mContentSpecName = static_cast<u32>(lContentSpecName.GetValue());
            lCreateDecelParams.mSubMixVoiceID = mSubmixIdent;
            lCreateDecelParams.mSlotName = static_cast<u32>(K_GinsuSlotName.GetValue());
            lCreateDecelParams.mSendName = static_cast<u32>(K_DefaultSendName.GetValue());
            lCreateDecelParams.miSendIndex = 0;
            mDecelGinsuVoice.Create(lCreateDecelParams);
            mDecelGinsuVoice.Play(0);
        }
    }
    // fall through
    case E_GINSU_PREPARE_STATE_VOICES_ARE_PLAYING:
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_VOICES_ARE_PLAYING;
        if (GetStateId() != 2)
        {
            for (u32 liLoop = 0; liLoop < KI_MAX_LOOPS; ++liLoop)
            {
                if (!maLoopContentSpecs[liLoop].IsLoaded())
                    return false;
            }
        }
        mDecelGinsuVoice.Update();
        mAccelGinsuVoice.Update();
        if ((mDecelGinsuVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING &&
             mDecelGinsuVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED) ||
            (mAccelGinsuVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING &&
             mAccelGinsuVoice.GetUpdateStage() != CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED))
            return false;
        for (s32 liIndex = 0; liIndex < KI_LOOP_VOICE_COUNT; ++liIndex)
            mLoopModelVoice[liIndex].Connect(static_cast<u32>(K_LoopSendName.GetValue()), mSubmixIdent);
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_FINISHED;
        return true;

    case E_GINSU_PREPARE_STATE_FINISHED:
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_FINISHED;
        return true;

    default:
        return true;
    }
}

// ARTIST 0x826B3770 (404 B) has no guard and no assert: it refreshes the authored EQ and RPM thresholds from the hybrid
// control's engine attributes in the member declaration order of DWARF h:260..:271 (the LowShelf pair, the HighShelf pair,
// MinRpm / DecelMinRpm, the Peaking trio: 0x826B3788..0x826B380C, one reload of the attribute pointer per statement), then
// writes the six fixed PlayerCarSubmix panning coefficients, each name copied from its file-scope K_ object.
void DualGinsuEffect::UpdateParams(f32 lf32TimeStep)
{
    mfLowShelfFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_LowShelf_Freq();
    mfLowShelfGain = mpHybridControl->GetVehicleEngineAttributes().EQ_LowShelf_Gain();
    mfHighShelfFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_HighShelf_Freq();
    mfHighShelfGain = mpHybridControl->GetVehicleEngineAttributes().EQ_HighShelf_Gain();
    mfMinRpm = mpHybridControl->GetVehicleEngineAttributes().MinRpm();
    mfDecelMinRpm = mpHybridControl->GetVehicleEngineAttributes().DecelMinRpm();
    mfPeakingFreq = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Freq();
    mfPeakingGain = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Gain();
    mfPeakingQ = mpHybridControl->GetVehicleEngineAttributes().EQ_Peaking_Q();

    mCarSubmix.SetParameter(miCarSubmixPanningDistanceIndex, KF_PANNING_DISTANCE, K_PanningDistance);
    mCarSubmix.SetParameter(miCarSubmixPanningSizeIndex, KF_PANNING_SIZE, K_PanningSize);
    mCarSubmix.SetParameter(miCarSubmixPanningTwistIndex, KF_PANNING_TWIST, K_PanningTwist);
    mCarSubmix.SetParameter(miCarSubmixPanningCentreLevelIndex, KF_PANNING_CENTRELEVEL, K_PanningCentreLevel);
    mCarSubmix.SetParameter(miCarSubmixPanningMainLevelIndex, KF_PANNING_MAINLEVEL, K_PanningMainLevel);
    mCarSubmix.SetParameter(miCarSubmixPanningLfeLevelIndex, KF_PANNING_LFELEVEL, K_PanningLfeLevel);
}

// ARTIST 0x826FC7C8 (1,492 B). No guard: the body starts with the dynamic mixer reads (DWARF locals lfCutoffFrequency :282,
// lfPanningAngle :287, lfReverbSend :305, lEntitiyIndex :340, lMessage :348) and sets the submix parameters through the
// file-scope `const Name` objects, each copied by value into a stack slot (0x826FC8B4 .. 0x826FCA74). The player submix
// (state 1) takes the EQ set and the ReverbSend gain, the AI submix only the reverb send from SubmixVoiceSpec's send names;
// the two arms end in the same cutoff call, which the compiler merges (0x826FCA64). The debug draw posts a
// Message<DrawSphere> whose payload fields are stored one by one (0x826FCB1C..0x826FCB50).
void DualGinsuEffect::ProcessUpdate()
{
    f32 lfCutoffFrequency = GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_FREQ);
    f32 lfPanningAngle = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_AZIM);
    // PS3 :290 / :292 / :296: one SetParameter per arm, the second with the constant 0.0f; the XDK merges the two calls'
    // tail (0x826FC8A8).
    if (KF_PANNING_ON)
        mCarSubmix.SetParameter(miCarSubmixPanningAngleIndex, lfPanningAngle, K_PanningAngle);
    else
        mCarSubmix.SetParameter(miCarSubmixPanningAngleIndex, 0.0f, K_PanningAngle);

    f32 lfReverbSend = GetRWACMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL);
    if (GetStateId() == 1)
    {
        mCarSubmix.SetParameter(miCarSubmixLowShelfFreq, mfLowShelfFreq, K_LowShelfFreq);
        mCarSubmix.SetParameter(miCarSubmixLowShelfGain, mfLowShelfGain, K_LowShelfGain);
        mCarSubmix.SetParameter(miCarSubmixHighShelfFreq, mfHighShelfFreq, K_HighShelfFreq);
        mCarSubmix.SetParameter(miCarSubmixHighShelfGain, mfHighShelfGain, K_HighShelfGain);
        mCarSubmix.SetParameter(miCarSubmixPeakingFreq, mfPeakingFreq, K_PeakingFreq);
        mCarSubmix.SetParameter(miCarSubmixPeakingGain, mfPeakingGain, K_PeakingGain);
        mCarSubmix.SetParameter(miCarSubmixPeakingQ, mfPeakingQ, K_PeakingQ);
        mCarSubmix.SetGain(miCarSubmixReverbIndex, lfReverbSend, K_ReverbSendName);
        mCarSubmix.SetParameter(miCarSubmixCutoffFreq, lfCutoffFrequency, K_CutoffFreq);
    }
    else
    {
        mAICarReverbSubmix.SetGain(1, lfReverbSend, BrnSound::SendIndexes::SubmixVoiceSpec::gaSubmixVoiceSpecSendNames[1]);
        mCarSubmix.SetParameter(miCarSubmixCutoffFreq, lfCutoffFrequency,
                                BrnSound::ParameterIndexes::AICarSubmixVoiceSpec::gaAICarSubmixVoiceSpecParameterNames[0]);
    }

    // ARTIST @0x826FCA78: the engine index comes from EntityId bits 10..23 of the physics control's raw data (the header
    // accessor's own assert, BrnPhysicsControl.h:475, 0x826FCA88). KI_DEBUG_SPEW_AI_ENGINE_INFO selects the matching AI
    // engine slot, which also posts the queued green DrawSphere control message (0x826FCAF8).
    s32 lEntitiyIndex = static_cast<s32>((static_cast<u32>(mpPhysicsControl->GetRawPhysicsData()->mEntityId) >> 10) & 0x3FFFu);
    // PS3 :342: one test guards both the sphere post (:346) and the print (:367).
    if ((KI_DEBUG_PRINT_RPM_OUTPUT != 0 && GetStateId() == 1) ||
        lEntitiyIndex == KI_DEBUG_SPEW_AI_ENGINE_INFO)
    {
        if (lEntitiyIndex == KI_DEBUG_SPEW_AI_ENGINE_INFO)
        {
            CgsSound::Io::Message<BrnSound::Logic::Brn3DEffectControl::DrawSphere> lMessage;
            lMessage.Construct(1);                                                    // PS3 :350 MessageHeader::Construct(int16)
            lMessage.SetDestination(static_cast<u16>((GetId() >> 16) & 0xFF),         // PS3 :355 SetDestination
                                    static_cast<u16>((GetId() >> 11) & 0x1F),
                                    7, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
            lMessage.mData.mfHeightOffset = 2.0f;
            lMessage.mData.mfRadius = 2.0f;
            lMessage.mData.mfDurationVisible = 1.0f;
            lMessage.mData.mpDebugString = 0;
            GetLogicModule()->PostMessage(lMessage);
        }

        // PS3 :367 / :370: the engine / exhaust tag is chosen by an if / else of two stream statements, so each inlined
        // operator<<(const char*) keeps its literal non-null (no `<NULLSTRING>` test, 0x826FCB94 / 0x826FCBA0).
        if ((GetId() & 0x7F0) == 0)
            BrnSound::Debug::DebugComponent::mLogCombined << "[Eng ";
        else
            BrnSound::Debug::DebugComponent::mLogCombined << "[Exh ";
        BrnSound::Debug::DebugComponent::mLogCombined << mfRunningTime << "]"
              << " [HybGinsuRPM] " << mpHybridControl->GetGinsuRPM()
              << " [CBGinsuRPMA] " << mfAccelGinsuRPM.GetCurrent()
              << " [CBGinsuRPMD] " << mfDecelGinsuRPM.GetCurrent()
              << " [LoopModelRPM]" << mfLoopModelRPM.GetCurrent()
              << " [DeltaRPM]" << mpHybridControl->GetDeltaRPM()
              << " [Accel Vol ] " << mpHybridControl->GetFinalEngineVolume().AccelGinsu
              << " [Decel  Vol ] " << mpHybridControl->GetFinalEngineVolume().DecelGinsu
              << " [Loop Vol ] " << mpHybridControl->GetFinalEngineVolume().Loop
              << " [pch] " << mpEngineControl->GetAudioPitch() << "\n";
    }

    UpdateAccelGinsu();
    UpdateDecelGinsu();
    UpdateLoopModelParams();
}

// ARTIST 0x826F1F00 (1,564 B). DWARF locals lfEnginePitch :808, lfEngineVolume :811, lLoopModelData :816, lfAccelerator :819, lfRpm
// :820, liPartialIndex :848, liFreeVoice :859, lfGain :868, lfPitch :869; no guard and no assert but the loop-count one (:846).
// The engine's audio pitch and the hybrid control's loop volume are read before the mixer outputs they multiply (0x826F1F24 /
// 0x826F1F78), the RPM history takes the hybrid control's Ginsu RPM (0x826F1FC8..0x826F1FE0) and the loop RPM is its new
// current value. All ten loop outputs are evaluated against the model's partials; a sounding one gets a voice, its gain and
// its clamped pitch, a silent one gives its voice back (DetachPartialFromVoice, expanded at 0x826F2328).
void DualGinsuEffect::UpdateLoopModelParams()
{
    f32 lfEnginePitch = mpEngineControl->GetAudioPitch() * GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH);
    f32 lfEngineVolume = mpHybridControl->GetFinalEngineVolume().Loop * GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL);
    mfLoopModelRPM.Update(mpHybridControl->GetGinsuRPM());
    CgsResource::ResourcePtr<LoopModelData> lLoopModelData(mLoopModelResource);
    f32 lfAccelerator = mpEngineControl->GetAudioThrottle().GetCurrent();
    f32 lfRpm = mfLoopModelRPM.GetCurrent();
    if (KF_HARDCODE_RPM != 0.0f)
        lfRpm = KF_HARDCODE_RPM;

    if (KI_DEBUG_DUMP_LOOP_DATA != 0)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "---------- [" << ((GetId() & 0x7F0) == 0 ? "Eng]" : "Exh]")
                                                      << "----------\n";
        lLoopModelData->DebugDumpContentsToTty();
    }
    if (KI_DEBUG_PRINT_LOOP_OUTPUT != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "[" << ((GetId() & 0x7F0) == 0 ? "Eng]" : "Exh]");

    CGS_ASSERT_AT(miNumberOfLoops == KI_MAX_LOOPS, "miNumberOfLoops == KI_MAX_LOOPS", BRN_DUALGINSUEFFECT_CPP_FILE, 846);
    for (s32 liPartialIndex = 0; liPartialIndex < KI_MAX_LOOPS; ++liPartialIndex)
    {
        if (mLoopModelOutput[liPartialIndex].Update(lfRpm, lfAccelerator, lLoopModelData->mpaPartials[liPartialIndex]))
        {
            if (maiPartialToVoice[liPartialIndex] == -1)
            {
                s32 liFreeVoice = GetFreeLoopModelVoice(mLoopModelOutput[liPartialIndex].GetOutput(LoopOutputs::E_GAIN));
                if (liFreeVoice != -1)
                    AttachPartialToVoice(liPartialIndex, liFreeVoice);
            }
            if (maiPartialToVoice[liPartialIndex] != -1)
            {
                f32 lfGain = mLoopModelOutput[liPartialIndex].GetOutput(LoopOutputs::E_GAIN) * lfEngineVolume;
                f32 lfPitch = rw::math::fpu::Clamp(mLoopModelOutput[liPartialIndex].GetOutput(LoopOutputs::E_PITCH) * lfEnginePitch,
                                                   KF_MIN_PITCH, KF_MAX_PITCH);
                mLoopModelVoice[maiPartialToVoice[liPartialIndex]].SetGain(
                    0, lfGain, BrnSound::SendIndexes::LoopVoiceSpec::gaLoopVoiceSpecSendNames[0]);
                mLoopModelVoice[maiPartialToVoice[liPartialIndex]].SetParameter(
                    0, lfPitch, BrnSound::ParameterIndexes::LoopVoiceSpec::gaLoopVoiceSpecParameterNames[0]);
            }
        }
        else if (maiPartialToVoice[liPartialIndex] != -1)
        {
            DetachPartialFromVoice(maiPartialToVoice[liPartialIndex]);
        }

        if (KI_DEBUG_PRINT_LOOP_OUTPUT != 0)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "(" << mLoopModelOutput[liPartialIndex].GetOutput(LoopOutputs::E_PITCH)
                                                          << ")," << "(" << mLoopModelOutput[liPartialIndex].GetOutput(LoopOutputs::E_GAIN)
                                                          << ")\t";
        }
    }
    if (KI_DEBUG_PRINT_LOOP_OUTPUT != 0)
        BrnSound::Debug::DebugComponent::mLogCombined << "]\n";
}

// ARTIST 0x826B3908 (608 B). DWARF locals lRpmToUse :919, lfPitchToUse :928, lfVolumeToUse :942; no guard, no assert and no
// history update (the DataPoint members are only read, by ProcessUpdate's debug line). The hybrid control gives the Ginsu
// RPM (0x826B393C), KF_HARDCODE_RPM replaces it when set (0x826B392C), the pitch is the dynamic mixer's pitch output times the
// engine's audio pitch, and an RPM below mfMinRpm (0x826B3994) scales the pitch down and holds the frequency at the floor
// (rw::math::fpu::Max, DWARF call list: fsubs + fsel at 0x826B39B0). A silent voice is paused when KB_GINSU_PAUSE_ENABLED
// (rw::math::fpu::IsSimilar against the 0.01 tolerance, 0x826B3A08). The voice parameters go through the GinsuVoiceSpec name
// arrays (0x83008300 parameters, 0x83008100 send), each name copied by value into a stack slot.
void DualGinsuEffect::UpdateAccelGinsu()
{
    f32 lRpmToUse = mpHybridControl->GetGinsuRPM();
    if (KF_HARDCODE_RPM != 0.0f)
        lRpmToUse = KF_HARDCODE_RPM;
    f32 lfPitchToUse = mpEngineControl->GetAudioPitch() * GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH);
    if (lRpmToUse < mfMinRpm)
    {
        lfPitchToUse = (lfPitchToUse / mfMinRpm) * lRpmToUse;
        lRpmToUse = rw::math::fpu::Max(lRpmToUse, mfMinRpm);
    }
    f32 lfVolumeToUse = GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL) * mpHybridControl->GetFinalEngineVolume().AccelGinsu;
    if (rw::math::fpu::IsSimilar(lfVolumeToUse, 0.0f, KF_VOLUME_TOLERANE) && KB_GINSU_PAUSE_ENABLED)
    {
        mAccelGinsuVoice.SetParameter(3, 1.0f, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[3]);
        return;
    }
    mAccelGinsuVoice.SetParameter(3, 0.0f, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[3]);
    mAccelGinsuVoice.SetGain(0, lfVolumeToUse, BrnSound::SendIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecSendNames[0]);
    mAccelGinsuVoice.SetParameter(0, lRpmToUse, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[0]);
    mAccelGinsuVoice.SetParameter(1, lfPitchToUse, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[1]);
    mAccelGinsuVoice.SetParameter(2, KF_DEBUG_SHUFFLE_PITCH, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[2]);
}

// ARTIST 0x826B3B68 (624 B): UpdateAccelGinsu's body for the decel voice (members +0x20C, volume +0x120 of the hybrid
// control's final engine volume). The frequency floor applies only with the debug option KI_DEBUG_PITCH_BELOW_IDLE_DECEL_GINSU
// (0x826B3BFC) and uses mfDecelMinRpm (+0x2C8).
void DualGinsuEffect::UpdateDecelGinsu()
{
    f32 lRpmToUse = mpHybridControl->GetGinsuRPM();
    if (KF_HARDCODE_RPM != 0.0f)
        lRpmToUse = KF_HARDCODE_RPM;
    f32 lfPitchToUse = mpEngineControl->GetAudioPitch() * GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH);
    if (KI_DEBUG_PITCH_BELOW_IDLE_DECEL_GINSU != 0 && lRpmToUse < mfDecelMinRpm)
    {
        lfPitchToUse = (lfPitchToUse / mfDecelMinRpm) * lRpmToUse;
        lRpmToUse = rw::math::fpu::Max(lRpmToUse, mfDecelMinRpm);
    }
    f32 lfVolumeToUse = GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL) * mpHybridControl->GetFinalEngineVolume().DecelGinsu;
    if (rw::math::fpu::IsSimilar(lfVolumeToUse, 0.0f, KF_VOLUME_TOLERANE) && KB_GINSU_PAUSE_ENABLED)
    {
        mDecelGinsuVoice.SetParameter(3, 1.0f, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[3]);
        return;
    }
    mDecelGinsuVoice.SetParameter(3, 0.0f, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[3]);
    mDecelGinsuVoice.SetGain(0, lfVolumeToUse, BrnSound::SendIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecSendNames[0]);
    mDecelGinsuVoice.SetParameter(0, lRpmToUse, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[0]);
    mDecelGinsuVoice.SetParameter(1, lfPitchToUse, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[1]);
    mDecelGinsuVoice.SetParameter(2, KF_DEBUG_SHUFFLE_PITCH, BrnSound::ParameterIndexes::GinsuVoiceSpec::gaGinsuVoiceSpecParameterNames[2]);
}

// ARTIST 0x826F2520 (368 B; DWARF locals liVoiceIndex :1172, luLoopIndex :1187). A four-state detach: each case stores its
// own state and falls into the next. BEGIN gives back the three loop voices (stop when playing, detach the player slot by
// PlayerVoice::SK_PLAYER_SLOT_NAME, destruct), the content specs of a player engine, both Ginsu wrappers and the submixes;
// UPDATING has nothing of its own, FINISHED resets the prepare state and runs BrnEffectObject::Detach (inlined: the
// registrar's RemoveRequests for loaded data, then EffectBase::Detach's three stores). No resource handle or map is
// cleared here.
bool DualGinsuEffect::Detach()
{
    switch (meDetachState)
    {
    case E_DETACH_STATE_NONE:
        meDetachState = E_DETACH_STATE_NONE;
        // fall through
    case E_DETACH_STATE_BEGIN:
        meDetachState = E_DETACH_STATE_BEGIN;
        for (s32 liVoiceIndex = 0; liVoiceIndex < KI_LOOP_VOICE_COUNT; ++liVoiceIndex)
        {
            if (mLoopModelVoice[liVoiceIndex].IsCreated())
            {
                if (mLoopModelVoice[liVoiceIndex].IsPlaying())
                    mLoopModelVoice[liVoiceIndex].Stop();
                mLoopModelVoice[liVoiceIndex].Detach(static_cast<s32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue()));
                mLoopModelVoice[liVoiceIndex].Destruct();
            }
        }
        if (GetStateId() != 2)
        {
            for (u32 luLoopIndex = 0; luLoopIndex < KI_MAX_LOOPS; ++luLoopIndex)
                maLoopContentSpecs[luLoopIndex].Destruct();
        }
        mAccelGinsuVoice.Release();
        mDecelGinsuVoice.Release();
        mCarSubmix.Destruct();
        if (GetStateId() == 2)
            mAICarReverbSubmix.Destruct();
        // fall through
    case E_DETACH_STATE_UPDATING:
        meDetachState = E_DETACH_STATE_UPDATING;
        // fall through
    case E_DETACH_STATE_FINISHED:
        meDetachState = E_DETACH_STATE_FINISHED;
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_NONE;
        return BrnSound::Logic::BrnEffectObject::Detach();
    default:
        return false;
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
