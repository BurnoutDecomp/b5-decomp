#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/Engines/BrnDualGinsuEffect.h"
#include <cstdlib>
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

// DWARF BrnDualGinsuEffect.cpp:73..:79 (no `extern`: internal linkage): `const Name K_PanningDistance` .. `K_PanningLfeLevel`,
// built by the TU's dynamic initialisers; ARTIST reads each from its .bss slot (UpdateParams 0x826B3808: `lis r11, -0x7d00;
// lwz r11, -0x4228(r11)`). The strings are the ones the named parameters carry.
static const CgsSound::Playback::Name K_PanningDistance("PanningDistance");
static const CgsSound::Playback::Name K_PanningSize("PanningSize");
static const CgsSound::Playback::Name K_PanningTwist("PanningTwist");
static const CgsSound::Playback::Name K_PanningCentreLevel("PanningCentreLevel");
static const CgsSound::Playback::Name K_PanningMainLevel("PanningMainLevel");
static const CgsSound::Playback::Name K_PanningLfeLevel("PanningLfeLevel");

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

    // Multiply the GAIN output in place (mafOutputs[+4] == mafOutputs[E_GAIN]).
    mafOutputs[E_GAIN] = lfResult * mafOutputs[E_GAIN];

    // Range-check the just-written output (indexed by the graph's output axis).
    CGS_ASSERT_AT(mafOutputs[lGraph.mi8YAxis] >= KF_ZERO && mafOutputs[lGraph.mi8YAxis] <= KF_ONE,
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

    mafOutputs[E_PITCH] = lfResult;
}

// ---------------------------------------------------------------------------
// DualGinsuEffect::LoopOutputs::Update  @ 0x826B3DD8
// ---------------------------------------------------------------------------
s32 DualGinsuEffect::LoopOutputs::Update( f32 lfRpm, f32 lfAccelerator,
                                          const BrnSound::Vehicles::Engines::Partial& lPartial )
{
    // Reset all three outputs to 1.0 (stfs flt_82001C98 at +0/+4/+8).
    mafOutputs[E_UNKNOWN] = KF_ONE;
    mafOutputs[E_GAIN]    = KF_ONE;
    mafOutputs[E_PITCH]   = KF_ONE;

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

        return 1;
    }

    return 0;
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

        if (mLoopModelOutput[maiVoiceToPartial[liVoiceIndex]].mafOutputs[LoopOutputs::E_GAIN] < lfLeastGainOnVoice)
        {
            lfLeastGainOnVoice   = mLoopModelOutput[maiVoiceToPartial[liVoiceIndex]].mafOutputs[LoopOutputs::E_GAIN];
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

void DualGinsuEffect::SetupLoadData()
{
    if (GetStateId() != 1)
    {
        SetAttachState(CgsSound::Logic::EffectBase::E_ATTACH_STATE_PREPARING);
        return;
    }

    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    CGS_ASSERT(mpHybridControl != 0, "mpHybridControl");
    if (!mpPhysicsControl || !mpHybridControl)
        return;

    // ARTIST @ 0x826E41D8 reads the LoopModel through mpHybridControl (+0x34),
    // whose attribute instance is +0x4C. PhysicsControl owns the exhaust
    // collection and therefore cannot be used for the engine effect here.
    const Attrib::Gen::vehicleengine& lrAttribs =
        mpHybridControl->GetVehicleEngineAttributes();
    const char* lpcLoopModel = lrAttribs.LoopModel();
    CGS_ASSERT(lpcLoopModel != 0 && *lpcLoopModel != '\0', "Bad Engine Data");
    if (!lpcLoopModel || !*lpcLoopModel)
        return;

    LoadAsset(lpcLoopModel, E_SOUND_DATA_POOL,
              BrnSound::Logic::ResourceRegistrar::E_DATA);
}

// [DIAG] NOT IN THE X360 BINARY -- one env read for the prepare narration below.

bool DualGinsuEffect::Attach()
{
    CgsSound::Logic::Module* lpModule = GetLogicModule();
    CGS_ASSERT(lpModule != 0, "mpLogicModule");
    if (!lpModule)
        return false;

    switch (meDualGinsuPrepareState)
    {
    case E_GINSU_PREPARE_STATE_NONE:
        if (!CgsSound::Logic::EffectBase::Attach())
            return false;
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_INITIALIZE_SUBMIX;
        // ARTIST falls through and creates the submix in the same tick.
    case E_GINSU_PREPARE_STATE_INITIALIZE_SUBMIX:
        // ARTIST @ 0x826F14C0: AI sources feed the reverb submix first,
        // then its dry send feeds the spatial car submix.
        if (GetStateId() == 2)
        {
            mAICarReverbSubmix.Construct(lpModule, lpModule->GetUniqueId(),
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(CgsSound::Playback::Name::MakeHash(
                    "AIReverbSubmixvoiceSpec")));
            mSubmixIdent = static_cast<u32>(mAICarReverbSubmix.GetIdent());
            mCarSubmix.Construct(lpModule, lpModule->GetUniqueId(),
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(CgsSound::Playback::Name::MakeHash(
                    "AICarSubmixVoiceSpec")));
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
            miCarSubmixLowShelfFreq = miCarSubmixLowShelfGain = -1;
            miCarSubmixHighShelfFreq = miCarSubmixHighShelfGain = -1;
            miCarSubmixPeakingFreq = miCarSubmixPeakingGain = miCarSubmixPeakingQ = -1;
        }
        else if (GetStateId() == 1)
        {
            mCarSubmix.Construct(lpModule, lpModule->GetUniqueId(),
                static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                static_cast<u32>(CgsSound::Playback::Name::MakeHash(
                    "PlayerCarSubmixVoiceSpec")));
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
        }
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_CREATE_VOICES;
        return false;

    case E_GINSU_PREPARE_STATE_WAIT_FOR_CREATE:
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_CREATE_VOICES;
        return false;

    case E_GINSU_PREPARE_STATE_CREATE_VOICES:
    {
        mCarSubmix.Connect(guSend01Name, 1);
        if (GetStateId() == 1)
            mCarSubmix.Connect(guReverbSendName, 2);
        else
        {
            mAICarReverbSubmix.Connect(guReverbSendName, 2);
            mAICarReverbSubmix.Connect(guSend01Name,
                static_cast<u32>(mCarSubmix.GetIdent()));
        }

        mCarSubmix.SetParameter(miCarSubmixPanningDistanceIndex, 0.75f,
                                &guPanningDistanceName);
        mCarSubmix.SetParameter(miCarSubmixPanningSizeIndex, 1.0f,
                                &guPanningSizeName);
        mCarSubmix.SetParameter(miCarSubmixPanningTwistIndex, 0.0f,
                                &guPanningTwistName);
        mCarSubmix.SetParameter(miCarSubmixPanningCentreLevelIndex, 1.0f,
                                &guPanningCentreLevelName);
        mCarSubmix.SetParameter(miCarSubmixPanningMainLevelIndex, 1.0f,
                                &guPanningMainLevelName);
        mCarSubmix.SetParameter(miCarSubmixPanningLfeLevelIndex, 1.0f,
                                &guPanningLfeLevelName);

        CGS_ASSERT(mpHybridControl != 0, "mpHybridControl");
        if (!mpHybridControl)
            return false;
        const Attrib::Gen::vehicleengine& lrAttribs =
            mpHybridControl->GetVehicleEngineAttributes();
        mfLowShelfFreq = lrAttribs.EQ_LowShelf_Freq();
        mfLowShelfGain = lrAttribs.EQ_LowShelf_Gain();
        mfHighShelfFreq = lrAttribs.EQ_HighShelf_Freq();
        mfHighShelfGain = lrAttribs.EQ_HighShelf_Gain();
        mfPeakingFreq = lrAttribs.EQ_Peaking_Freq();
        mfPeakingGain = lrAttribs.EQ_Peaking_Gain();
        mfPeakingQ = lrAttribs.EQ_Peaking_Q();
        mfMinRpm = lrAttribs.MinRpm();
        mfDecelMinRpm = lrAttribs.DecelMinRpm();

        AIVehicleStateManager* lpAIManager = 0;
        char lacBundleName[64];
        const char* lpcBundleName = 0;
        if (GetStateId() == 2)
        {
            const char* lpcComponent = mpPhysicsControl->GetEngineComponentName(
                VehicleState::E_EXHAUST);
            CgsCore::SPrintf(lacBundleName, sizeof(lacBundleName), "Engines\\%08x.bundle",
                         CgsResource::ID::HashString(
                             reinterpret_cast<const u8*>(lpcComponent)));
            lpcBundleName = lacBundleName;
            lpAIManager = static_cast<AIVehicleStateManager*>(
                lpModule->GetEnvironment().GetStateManager(2));
            CGS_ASSERT(lpAIManager != 0, "lpAIStateManager");
            miAIEngineIndex = (std::max)(0, (std::min)(
                AIVehicleStateManager::KI_NUMBER_OF_AUDIO_AI_ENGINES - 1,
                static_cast<s32>(VehicleStateManager::GetAIEngineAssignment(
                    mpPhysicsControl->GetAttachInfo().miVehicleIndex)) - 1));
        }
        mLoopModelResource = GetAsset(lpcBundleName, lrAttribs.LoopModel());

        CgsResource::ResourcePtr<LoopModelData> lLoopModel(mLoopModelResource);
        if (!lLoopModel.HasMemoryResource())
            return false;
        const LoopModelData* lpLoopModel = lLoopModel.GetMemoryResource();
        miNumberOfLoops = lpLoopModel->muNumOfPartials;
        CGS_ASSERT_AT(miNumberOfLoops > 0 && miNumberOfLoops <= KI_MAX_LOOPS,
                   "miNumberOfLoops <= KI_MAX_LOOPS && miNumberOfLoops > 0", BRN_DUALGINSUEFFECT_CPP_FILE, 629);
        if (!miNumberOfLoops || miNumberOfLoops > KI_MAX_LOOPS)
            return false;

        const u32 luLoopVoiceSpec = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("LoopVoiceSpec"));
        for (s32 liVoice = 0; liVoice < KI_LOOP_VOICE_COUNT; ++liVoice)
        {
            mLoopModelVoice[liVoice].Construct(lpModule, lpModule->GetUniqueId(),
                                               static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                                               luLoopVoiceSpec);
            maiVoiceToPartial[liVoice] = -1;
        }
        for (s32 liPartial = 0; liPartial < KI_MAX_LOOPS; ++liPartial)
            maiPartialToVoice[liPartial] = -1;

        for (u32 liPartial = 0; liPartial < miNumberOfLoops; ++liPartial)
        {
            if (lpAIManager)
                mapLoopContentSpecs[liPartial] =
                    lpAIManager->GetLoopModelContent(miAIEngineIndex, liPartial);
            else
            {
                maLoopContentSpecs[liPartial].Construct(
                    lpModule, static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue()),
                    lpLoopModel->mpaPartials[liPartial].mWaveName.GetValue());
                mapLoopContentSpecs[liPartial] = &maLoopContentSpecs[liPartial];
            }
        }

        CgsSound::Logic::VoiceWrapper::CreateParams lParams;
        lParams.mpLogicModule = lpModule;
        lParams.mFactoryName = static_cast<u32>(CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue());
        lParams.mVoiceSpecName = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("GinsuVoiceSpec"));
        lParams.mSlotName = guGinsuSlotName;
        lParams.mSendName = guSend01Name;
        lParams.mSubMixVoiceID = mSubmixIdent;
        lParams.miSendIndex = 0;
        // [DIAG] NOT IN THE X360 BINARY -- BRN_GINSU_DIAG=1.

        if (lpAIManager)
            lParams.mpContent = lpAIManager->GetAccelGinsuContent(miAIEngineIndex);
        else
            lParams.mContentSpecName = static_cast<u32>(
                CgsSound::Playback::Name::MakeHash(lrAttribs.GinsuFileAccel()));
        mAccelGinsuVoice.Create(lParams);
        mAccelGinsuVoice.Play(0);

        if (lpAIManager)
            lParams.mpContent = lpAIManager->GetDecelGinsuContent(miAIEngineIndex);
        else
            lParams.mContentSpecName = static_cast<u32>(
                CgsSound::Playback::Name::MakeHash(lrAttribs.GinsuFileDecel()));
        mDecelGinsuVoice.Create(lParams);
        mDecelGinsuVoice.Play(0);

        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_VOICES_ARE_PLAYING;
        return false;
    }

    case E_GINSU_PREPARE_STATE_VOICES_ARE_PLAYING:
        for (u32 liPartial = 0; GetStateId() != 2 && liPartial < miNumberOfLoops; ++liPartial)
        {
            if (!mapLoopContentSpecs[liPartial] ||
                !mapLoopContentSpecs[liPartial]->IsLoaded())
            {
                // [DIAG] NOT IN THE X360 BINARY -- BRN_GINSU_DIAG=1: a partial that never
                // loads parks the whole engine effect here for ever (no Ginsu note at all).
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

        for (s32 liVoice = 0; liVoice < KI_LOOP_VOICE_COUNT; ++liVoice)
            mLoopModelVoice[liVoice].Connect(guSend01Name, mSubmixIdent);
        meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_FINISHED;
        return true;

    case E_GINSU_PREPARE_STATE_FINISHED:
        return true;
    }
    return true;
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

void DualGinsuEffect::ProcessUpdate()
{
    if (meDualGinsuPrepareState != E_GINSU_PREPARE_STATE_FINISHED ||
        !mCarSubmix.GetVoiceObject())
        return;

    const f32 lfCutoff = GetRWACMixerOutputValue(4, Nicotine::DMixIO::DMX_FREQ);
    f32 lfPanningAngle =
        GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_AZIM);
    if (!KF_PANNING_ON)
        lfPanningAngle = 0.0f;
    const f32 lfSubmixGain =
        GetRWACMixerOutputValue(5, Nicotine::DMixIO::DMX_VOL);

    mCarSubmix.SetParameter(miCarSubmixPanningAngleIndex, lfPanningAngle,
                            &guPanningAngleName);
    if (GetStateId() == 1)
    {
        mCarSubmix.SetParameter(miCarSubmixLowShelfFreq, mfLowShelfFreq,
                                &guLowShelfFreqName);
        mCarSubmix.SetParameter(miCarSubmixLowShelfGain, mfLowShelfGain,
                                &guLowShelfGainName);
        mCarSubmix.SetParameter(miCarSubmixHighShelfFreq, mfHighShelfFreq,
                                &guHighShelfFreqName);
        mCarSubmix.SetParameter(miCarSubmixHighShelfGain, mfHighShelfGain,
                                &guHighShelfGainName);
        mCarSubmix.SetParameter(miCarSubmixPeakingFreq, mfPeakingFreq,
                                &guPeakingFreqName);
        mCarSubmix.SetParameter(miCarSubmixPeakingGain, mfPeakingGain,
                                &guPeakingGainName);
        mCarSubmix.SetParameter(miCarSubmixPeakingQ, mfPeakingQ,
                                &guPeakingQName);
        mCarSubmix.SetGain(miCarSubmixReverbIndex, lfSubmixGain,
                           &guReverbSendName);
    }
    else
    {
        mAICarReverbSubmix.SetGain(1, lfSubmixGain, &guReverbSendName);
    }
    mCarSubmix.SetParameter(miCarSubmixCutoffFreq, lfCutoff,
                            GetStateId() == 1 ? &guCutoffFreqName :
                                                &guAILowPassFrequencyName);

    // ARTIST @0x826FC7C8: the engine index comes from EntityId bits 10..23.
    // KI_DEBUG_PRINT_RPM_OUTPUT enables the detailed line for the player; otherwise
    // KI_DEBUG_SPEW_AI_ENGINE_INFO selects the matching AI engine slot. The selected
    // slot also posts the queued green DrawSphere control message.
    const u32 luEntityId = static_cast<u32>(mpPhysicsControl->GetRawPhysicsData()->mEntityId);
    const s32 liEngineIndex = static_cast<s32>((luEntityId >> 10) & 0x3FFFu);
    if (liEngineIndex == KI_DEBUG_SPEW_AI_ENGINE_INFO)
    {
        BrnSound::Logic::Brn3DEffectControl::DrawSphere lSphere;
        lSphere.mfHeightOffset = 2.0f;
        lSphere.mfRadius = 2.0f;
        lSphere.mfDurationVisible = 1.0f;
        lSphere.mpDebugString = 0;

        CgsSound::Io::Message<BrnSound::Logic::Brn3DEffectControl::DrawSphere> lMessage;
        lMessage.Construct(1,
            static_cast<u16>((GetId() >> 16) & 0xFF),
            static_cast<u16>((GetId() >> 11) & 0x1F),
            7, CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
        lMessage.mData = lSphere;
        GetLogicModule()->PostMessage(lMessage);
    }

    if ((KI_DEBUG_PRINT_RPM_OUTPUT != 0 && GetStateId() == 1) ||
        liEngineIndex == KI_DEBUG_SPEW_AI_ENGINE_INFO)
    {
        CgsDev::Log::LogCombined& lrLog =
            BrnSound::Debug::DebugComponent::mLogCombined;
        lrLog << ((GetId() & 0x7F0) == 0 ? "[Eng " : "[Exh ")
              << mfRunningTime << "]"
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

void DualGinsuEffect::DetachPartialFromVoice(s32 aiVoice)
{
    CGS_ASSERT(aiVoice >= 0 && aiVoice < KI_LOOP_VOICE_COUNT,
               "liVoice >= 0 && liVoice < KI_LOOP_VOICE_COUNT");
    if (aiVoice < 0 || aiVoice >= KI_LOOP_VOICE_COUNT)
        return;

    const s32 liPartial = maiVoiceToPartial[aiVoice];
    if (liPartial == -1)
        return;

    mLoopModelVoice[aiVoice].Stop();
    mLoopModelVoice[aiVoice].Detach(static_cast<s32>(CgsSound::Playback::PlayerVoice::SK_PLAYER_SLOT_NAME.GetValue()));
    maiPartialToVoice[liPartial] = -1;
    maiVoiceToPartial[aiVoice] = -1;
}

void DualGinsuEffect::UpdateLoopModelParams()
{
    CGS_ASSERT(mpHybridControl != 0, "mpHybridControl");
    CGS_ASSERT(mpPhysicsControl != 0, "mpPhysicsControl");
    if (!mpHybridControl || !mpPhysicsControl ||
        mLoopModelResource == CgsResource::NULLResourceHandle)
        return;

    CgsResource::ResourcePtr<LoopModelData> lLoopModel(mLoopModelResource);
    if (!lLoopModel.HasMemoryResource())
        return;
    const LoopModelData* lpLoopModel = lLoopModel.GetMemoryResource();

    if (KI_DEBUG_DUMP_LOOP_DATA != 0)
    {
        CgsDev::Log::LogCombined& lrLog =
            BrnSound::Debug::DebugComponent::mLogCombined;
        lrLog << "---------- ["
              << ((GetId() & 0x7F0) == 0 ? "Eng]" : "Exh]")
              << "----------\n";
        lpLoopModel->DebugDumpContentsToTty();
    }

    const bool lbPrintLoopOutput = KI_DEBUG_PRINT_LOOP_OUTPUT != 0;
    CgsDev::Log::LogCombined* lpLog = lbPrintLoopOutput
        ? &BrnSound::Debug::DebugComponent::mLogCombined : 0;
    if (lpLog != 0)
        *lpLog << "[" << ((GetId() & 0x7F0) == 0 ? "Eng]" : "Exh]");

    f32 lfRpm = mpHybridControl->GetGinsuRPM();
    mfLoopModelRPM.Update(lfRpm); // ARTIST stores raw history before the local override.
    if (KF_HARDCODE_RPM != 0.0f)
        lfRpm = KF_HARDCODE_RPM;
    CGS_ASSERT(mpEngineControl != 0, "mpEngineControl");
    if (!mpEngineControl)
        return;
    const f32 lfAccelerator =
        mpEngineControl->GetAudioThrottle().GetCurrent();
    const f32 lfPitchScale =
        GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH) *
        mpEngineControl->GetAudioPitch();
    const f32 lfGainScale =
        GetRWACMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL) *
        mpHybridControl->GetFinalEngineVolume().Loop;

    CGS_ASSERT_AT(miNumberOfLoops == KI_MAX_LOOPS,
               "miNumberOfLoops == KI_MAX_LOOPS", BRN_DUALGINSUEFFECT_CPP_FILE, 846);
    const u32 luLoopCount = miNumberOfLoops < KI_MAX_LOOPS
        ? miNumberOfLoops : static_cast<u32>(KI_MAX_LOOPS);
    for (u32 liPartial = 0; liPartial < luLoopCount; ++liPartial)
    {
        LoopOutputs& lrOutput = mLoopModelOutput[liPartial];
        if (lrOutput.Update(lfRpm, lfAccelerator,
                            lpLoopModel->mpaPartials[liPartial]))
        {
            if (maiPartialToVoice[liPartial] == -1)
            {
                const s32 liVoice = GetFreeLoopModelVoice(
                    lrOutput.mafOutputs[LoopOutputs::E_GAIN]);
                if (liVoice != -1)
                    AttachPartialToVoice(static_cast<s32>(liPartial), liVoice);
            }

            const s32 liVoice = maiPartialToVoice[liPartial];
            if (liVoice != -1)
            {
                const f32 lfGain =
                    lrOutput.mafOutputs[LoopOutputs::E_GAIN] * lfGainScale;
                const f32 lfPitch = (std::max)(0.0f, (std::min)(4.0f,
                    lrOutput.mafOutputs[LoopOutputs::E_PITCH] * lfPitchScale));
                mLoopModelVoice[liVoice].SetGain(0, lfGain, &guSend01Name);
                mLoopModelVoice[liVoice].SetParameter(
                    0, lfPitch, &guLoopPitchParameterName);
            }
        }
        else if (maiPartialToVoice[liPartial] != -1)
        {
            DetachPartialFromVoice(maiPartialToVoice[liPartial]);
        }

        if (lpLog != 0)
        {
            *lpLog << "(" << lrOutput.mafOutputs[LoopOutputs::E_PITCH]
                   << "),(" << lrOutput.mafOutputs[LoopOutputs::E_GAIN]
                   << ")\t";
        }
    }
    if (lpLog != 0)
        *lpLog << "]\n";
}

void DualGinsuEffect::UpdateAccelGinsu()
{
    if (!mpHybridControl)
        return;

    f32 lfRpm = mpHybridControl->GetGinsuRPM();
    if (KF_HARDCODE_RPM != 0.0f)
        lfRpm = KF_HARDCODE_RPM;
    CGS_ASSERT(mpEngineControl != 0, "mpEngineControl");
    if (!mpEngineControl)
        return;
    f32 lfPitch = GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH) *
        mpEngineControl->GetAudioPitch();
    if (lfRpm < mfMinRpm)
    {
        lfPitch = (lfPitch / mfMinRpm) * lfRpm;
        // ARTIST 0x826B39AC..B4 reloads the minimum into f0, then fsel
        // holds the synth at that minimum. Only the external pitch falls below
        // it; lowering both frequency and pitch scales the engine note twice.
        lfRpm = mfMinRpm;
    }
    mfAccelGinsuRPM.Update(lfRpm);

    const f32 lfGain =
        GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL) *
        mpHybridControl->GetFinalEngineVolume().AccelGinsu;
    // [DIAG] NOT IN THE X360 BINARY (BRN_ENGINE_GAIN_DIAG=1). "No engine sound" has two
    // independent causes at this one line and they look identical from outside: a wrong RPM
    // (the synth plays the wrong note) or a zero GAIN (the synth plays nothing at all).
    // lfGain is the PRODUCT of the dynamic mixer's engine VOL output and the hybrid
    // control's own AccelGinsu volume -- either being 0 silences the engine while the rest
    // of the mix carries on, which is exactly the reported symptom. Print both factors
    // separately, plus the RPM actually handed to the Ginsu. One line per ~1 s.

    mAccelGinsuVoice.SetParameter(3, 0.0f, &guGinsuPauseName);
    mAccelGinsuVoice.SetGain(0, lfGain, &guSend01Name);
    mAccelGinsuVoice.SetParameter(0, lfRpm, &guGinsuFrequencyName);
    mAccelGinsuVoice.SetParameter(1, lfPitch, &guGinsuSetPitchName);
    mAccelGinsuVoice.SetParameter(2, KF_DEBUG_SHUFFLE_PITCH,
                                  &guGinsuSetShuffleWidthName);
}

void DualGinsuEffect::UpdateDecelGinsu()
{
    if (!mpHybridControl)
        return;

    f32 lfRpm = mpHybridControl->GetGinsuRPM();
    if (KF_HARDCODE_RPM != 0.0f)
        lfRpm = KF_HARDCODE_RPM;
    CGS_ASSERT(mpEngineControl != 0, "mpEngineControl");
    if (!mpEngineControl)
        return;
    f32 lfPitch =
        GetRWACMixerOutputValue(3, Nicotine::DMixIO::DMX_PITCH) *
        mpEngineControl->GetAudioPitch();
    if (KI_DEBUG_PITCH_BELOW_IDLE_DECEL_GINSU != 0 &&
        lfRpm < mfDecelMinRpm)
    {
        // ARTIST 0x826B3C14..24 applies the same frequency floor to decel
        // when the original debug option is enabled. It scales pitch, not gain.
        lfPitch = (lfPitch / mfDecelMinRpm) * lfRpm;
        lfRpm = mfDecelMinRpm;
    }
    mfDecelGinsuRPM.Update(lfRpm);

    const f32 lfGain =
        GetRWACMixerOutputValue(1, Nicotine::DMixIO::DMX_VOL) *
        mpHybridControl->GetFinalEngineVolume().DecelGinsu;
    mDecelGinsuVoice.SetParameter(3, 0.0f, &guGinsuPauseName);
    mDecelGinsuVoice.SetGain(0, lfGain, &guSend01Name);
    mDecelGinsuVoice.SetParameter(0, lfRpm, &guGinsuFrequencyName);
    mDecelGinsuVoice.SetParameter(1, lfPitch, &guGinsuSetPitchName);
    mDecelGinsuVoice.SetParameter(2, KF_DEBUG_SHUFFLE_PITCH,
                                  &guGinsuSetShuffleWidthName);
}

bool DualGinsuEffect::Detach()
{
    mAccelGinsuVoice.Release();
    mDecelGinsuVoice.Release();

    for (s32 liVoice = 0; liVoice < KI_LOOP_VOICE_COUNT; ++liVoice)
    {
        if (maiVoiceToPartial[liVoice] != -1)
            DetachPartialFromVoice(liVoice);
        if (mLoopModelVoice[liVoice].GetVoiceObject())
        {
            if (mLoopModelVoice[liVoice].IsPlaying())
                mLoopModelVoice[liVoice].Stop();
            mLoopModelVoice[liVoice].Destruct();
        }
    }
    for (s32 liPartial = 0; liPartial < KI_MAX_LOOPS; ++liPartial)
    {
        if (maLoopContentSpecs[liPartial].IsCreated())
            maLoopContentSpecs[liPartial].Destruct();
        mapLoopContentSpecs[liPartial] = 0;
        maiPartialToVoice[liPartial] = -1;
    }

    if (mCarSubmix.GetVoiceObject())
    {
        if (mCarSubmix.IsPlaying())
            mCarSubmix.Stop();
        mCarSubmix.Destruct();
    }
    if (mAICarReverbSubmix.GetVoiceObject())
    {
        if (mAICarReverbSubmix.IsPlaying())
            mAICarReverbSubmix.Stop();
        mAICarReverbSubmix.Destruct();
    }

    mLoopModelResource.Clear();
    mAccGinsuResource.Clear();
    mDecGinsuResource.Clear();
    mAttribs.Clear();
    miNumberOfLoops = 0;
    meDualGinsuPrepareState = E_GINSU_PREPARE_STATE_NONE;
    return BrnSound::Logic::BrnEffectObject::Detach();
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
