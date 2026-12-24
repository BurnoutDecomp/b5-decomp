#include "GameSource/Sound/Module/LogicModule/BrnLogicConstants.h"  // K_ReverbSendName
#include "GameSource/World/BrnWorldSurfaceConstants.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnRoadNoise.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameSource/AttribSys/Generated/classes/audiosurface.h"
#include "GameSource/AttribSys/Generated/classes/surface.h"
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Vehicles/Wheels/BrnWheelControl.h"
#include "SDKs/EATech/include/Nicotine/DMixIO.hpp"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"

#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"   // K_SURFACES_BANK_NAME
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"     // CGS_ASSERT_STREAM_AT
#include "rw/math/vpu/vector4_operation.h"                       // IsZero

// ARTIST 0x820B7428: the assert file (__FILE__) of this unity member.
#define CGS_ARTIST_BRNROADNOISE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Wheels/BrnRoadNoise.cpp"

// =============================================================================
// BrnSound::Vehicles::Wheels::RoadnoiseEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX + DWARF (BrnRoadNoise.h,
// CgsSoundUtils.h for PathLine<2>/Curve::ECurveType).
//
// Bodied here:
//   RoadnoiseEffect::RoadnoiseEffect               @ 0x826E56C0  (full-object ctor)
//   RoadnoiseEffect::TransitionEnvelope::Setup     @ 0x826B8738  (real)
//   RoadnoiseEffect::`vector deleting destructor'  @ 0x826E5AC8  (-> ~RoadnoiseEffect anchor)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Wheels
{

static const rw::RGBA K_SURFACE_TYPE_DRAW_COLOUR(160, 255, 0, 255);   // DWARF BrnRoadNoise.cpp:40, ARTIST 0x82F2F770
bool KB_SURFACE_TYPE_DRAW = false; // byte_82FFB8BD

// ---------------------------------------------------------------------------
// RoadnoiseEffect::RoadnoiseEffect  @ 0x826E56C0   (DWARF BrnRoadNoise.h:189)
//
// ARTIST's constructor writes only what the members' own constructors and the DWARF member
// list account for, in declaration order:
//  * BrnEffectObject base (0x826E56D4..0x826E5748).
//  * mpWheelControl / mpPhysicsControl = 0 (+0x38 / +0x3C).
//  * maLoopEnvelope[2] (+0x48, stride 0x40): TransitionEnvelope() inlined per element, PathLine<2>
//    constructor first (ClearStages inlined, stb 1 @ +0x34), then DataPoint<f32>(1.0f) (stfs +0x38 /
//    +0x3C), then PathLine<2>::Initialize (ClearStages inlined again, AddStage called out of line,
//    mfCurrentValue = 1.0f): see TransitionEnvelope's constructor in the header.
//  * mRoadNoiseVoice[2] (+0xC8, stride 0x50): VoiceWrapper::VoiceWrapper called per element.
//  * muRoadnoiseLoop[2] (+0x16C..0x178): DataPoint<s32> default constructors (four zero words).
//  * mTransitionsSounds[3] (+0x17C, stride 0x54): VoiceWrapper::VoiceWrapper per element; ARTIST does not
//    write meSide (+0x50 of each), mafLoopBaseVolume (+0x40 / +0x44) or anything else.
//  * miLastVoiceUsed = 0 (+0x278), mSurfaceList = surfacelist(0, 0) (+0x27C), and last the two
//    muSurfaceID bytes (+0x168 / +0x169) as constructor-body stores.
// ---------------------------------------------------------------------------
RoadnoiseEffect::RoadnoiseEffect()
    : mpWheelControl( 0 )
    , mpPhysicsControl( 0 )
    , miLastVoiceUsed( 0 )
    , mSurfaceList( 0, 0 )
{
    muSurfaceID[0] = 0; // stb r31, 0x168(this)
    muSurfaceID[1] = 0; // stb r31, 0x169(this)
}

// ---------------------------------------------------------------------------
// RoadnoiseEffect::TransitionEnvelope::Setup  @ 0x826B8738
//   DWARF BrnRoadNoise.h:148 -> void Setup(float32_t, float32_t, float32_t)
//   (args: attack-time [s], release-time [s], peak-level offset)
//
// Build a two-stage volume envelope on mManilla, seeded from the envelope's current
// volume, then linked back down to unity:
//   mManilla.ClearStages();  (twice, verbatim X360)
//   start = mVolume.GetCurrent();
//   mManilla.AddStage(start, peakOffset + 1.0f, attack * 1000.0f, E_ONE_MINUS_EQPWR);
//   mManilla.mfCurrentValue = start;
//   mManilla.AddLinkedStage(1.0f, release * 1000.0f, E_POWER);
//
// flt_82009E10 == 1000.0f (seconds->milliseconds), flt_82001C98 == 1.0f. Curve values
// per DWARF: E_ONE_MINUS_EQPWR == 3, E_POWER == 1. The X360 issues ClearStages twice
// back-to-back (second immediately after reloading the current volume) -- reproduced.
// ---------------------------------------------------------------------------
void RoadnoiseEffect::TransitionEnvelope::Setup( f32 lfAttackTime,
                                                 f32 lfReleaseTime,
                                                 f32 lfPeakLevelOffset )
{
    const f32 KF_SECONDS_TO_MS = 1000.0f; // flt_82009E10

    mManilla.ClearStages();

    const f32 lfStartLevel = mVolume.GetCurrent(); // lfs f31, 0x38(this)
    mManilla.ClearStages();                        // second clear (X360)

    mManilla.AddStage( lfStartLevel,
                       lfPeakLevelOffset + 1.0f,
                       lfAttackTime * KF_SECONDS_TO_MS,
                       CgsSound::Utils::Curve::E_ONE_MINUS_EQPWR ); // curve == 3

    mManilla.mfCurrentValue = lfStartLevel; // stfs f31, 0x30(this)

    mManilla.AddLinkedStage( 1.0f,
                             lfReleaseTime * KF_SECONDS_TO_MS,
                             CgsSound::Utils::Curve::E_POWER ); // curve == 1
}

// ---------------------------------------------------------------------------
// ~RoadnoiseEffect  @ 0x826E5AC8  (anchor for the X360 `vector deleting destructor').
// The observable teardown (BrnEffectObject base settle + embedded member dtors) is the
// inherited base destructor chain (BY NAME); this leaf anchor adds nothing of its own.
// It is the class's vtable emission point. The (a2 & 1) allocator-free tail is
// re-synthesised by the host toolchain.
// ---------------------------------------------------------------------------
RoadnoiseEffect::~RoadnoiseEffect()
{
}

// ARTIST 0x82F2F760: {0x100A0, "RoadnoiseEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> RoadnoiseEffect::sTypeInfo(
    0x100A0, "RoadnoiseEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &RoadnoiseEffect::CreateObject);

CgsSound::Logic::EffectObject* RoadnoiseEffect::CreateObject(u32 luAllocator)
{
    if (luAllocator == 0)
        return new (sTypeInfo.typeName, false) RoadnoiseEffect();
    else
        return new (sTypeInfo.typeName, true) RoadnoiseEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* RoadnoiseEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* RoadnoiseEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* RoadnoiseEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 RoadnoiseEffect::GetController(s32 aiSlot)
{
    // ARTIST 0x82685AD0: a switch over the controller slot (unsigned range test).
    switch (aiSlot)
    {
    case 0:
        return 1;
    case 1:
        return 0;
    default:
        return -1;
    }
}

void RoadnoiseEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    switch (apController->GetEffectID())
    {
    case 0:
        mpPhysicsControl =
            static_cast<BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        break;
    case 1:
        mpWheelControl = static_cast<WheelControl*>(apController);
        break;
    default:
        break;
    }
}

// DWARF BrnRoadNoise.cpp:374, locals lpPlayerStateManager :381, lSampleSurface :391, lSampleColour :392, lParams :399, lCnt :418.
bool RoadnoiseEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())                                             // :376
        return false;

    CgsSound::Logic::StateManager* lpPlayerStateManager =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetEnvironment().GetStateManager(1);   // :381

    mSurfaceList.ChangeWithDefault(BrnWorld::K_SURFACE_LIST_KEY);                           // :387
    {
        // The generated accessor returns the default area for a missing element (ARTIST 0x826F4A04..0x826F4A10).
        const void* lpSampleRef = mSurfaceList.Surfaces(1);
        if (lpSampleRef == 0)
            lpSampleRef = Attrib::DefaultDataArea(sizeof(Attrib::RefSpec));
        Attrib::Gen::surface lSampleSurface(
            const_cast<Attrib::Collection*>(static_cast<const Attrib::RefSpec*>(lpSampleRef)->GetCollection()), 0);   // :391
        rw::math::vpu::Vector4 lSampleColour = lSampleSurface.DebugRenderColor();           // :392
        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lSampleColour), "Surface list appears to be corrupt",
                             CGS_ARTIST_BRNROADNOISE_CPP_FILE, 393);
    }

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;                                    // :399
    lParams.mpLogicModule = GetLogicModule();                                               // :400
    lParams.mFactoryName =
        static_cast<u32>(CgsSound::Playback::AemsFactory::SK_NAME.GetValue());              // :402
    lParams.mVoiceSpecName =
        static_cast<u32>(CgsSound::Playback::Name("AEMS_surface_class").GetValue());        // :403
    CGS_ASSERT_AT(lpPlayerStateManager->GetContent(K_SURFACES_BANK_NAME),
                  "lpPlayerStateManager->GetContent( K_SURFACES_BANK_NAME )", CGS_ARTIST_BRNROADNOISE_CPP_FILE, 405);
    lParams.mContentSpecName = 0;                                                           // :407
    lParams.mpContent = lpPlayerStateManager->GetContent(K_SURFACES_BANK_NAME);             // :408
    lParams.mSlotName = static_cast<u32>(CgsSound::Playback::Name("AEMS_Slot").GetValue()); // :409
    lParams.mSendName = static_cast<u32>(CgsSound::Playback::Name("Send01").GetValue());    // :411
    lParams.miSendIndex = 0;                                                                // :412
    lParams.mSubMixVoiceID = 1;                                                             // :413
    lParams.mReverbSendName = static_cast<u32>(BrnSound::Logic::K_ReverbSendName.GetValue());   // :415, 0x83008170
    lParams.mReverbSubMixVoiceID = 2;                                                       // :416

    for (s32 lCnt = 0; lCnt < E_MAX_SIDES; ++lCnt)                                          // :418
    {
        mRoadNoiseVoice[lCnt].Create(lParams);
        mRoadNoiseVoice[lCnt].Play(0);
    }
    return true;
}

// DWARF BrnRoadNoise.cpp:143, locals liSideIndex :153, liFrontWheel :156, liBackWheel :157, lWheelSurfaceFront :161,
// lWheelSurfaceBack :162, lWheelChanging :168, lOntoSurface / lOffOfSurface :170, lSurface / lAudioSurface :177 / :178 and
// :194 / :195, lCnt :212. ARTIST 0x826E5BB0.
void RoadnoiseEffect::UpdateParams(f32 lf32TimeStep)
{
    SetMixerInputValue(0, 0);                                                               // :151

    for (s32 liSideIndex = 0; liSideIndex < E_MAX_SIDES; ++liSideIndex)                     // :153
    {
        s32 liFrontWheel = (liSideIndex == E_LEFT_HAND_SIDE) ? 0 : 1;                       // :156
        s32 liBackWheel = (liSideIndex == E_LEFT_HAND_SIDE) ? 2 : 3;                        // :157
        CgsSound::Utils::DataPoint<u8> lWheelSurfaceFront = mpWheelControl->GetSingleWheelStatus(liFrontWheel).mSurfaceType;
        CgsSound::Utils::DataPoint<u8> lWheelSurfaceBack = mpWheelControl->GetSingleWheelStatus(liBackWheel).mSurfaceType;

        if (lWheelSurfaceFront.HasChanged())                                                // :166
        {
            CgsSound::Utils::DataPoint<u8> lWheelChanging = lWheelSurfaceFront;             // :168
            u8 lOntoSurface = lWheelChanging.GetCurrent();                                  // :170 (ARTIST 0x826E5C90: no sign extension)
            u8 lOffOfSurface = lWheelChanging.GetPrevious();
            {
                const void* lpSurfaceRef = mSurfaceList.Surfaces(lOntoSurface);
                if (lpSurfaceRef == 0)
                    lpSurfaceRef = Attrib::DefaultDataArea(sizeof(Attrib::RefSpec));
                Attrib::Gen::surface lSurface(*static_cast<const Attrib::RefSpec*>(lpSurfaceRef));   // :177
                Attrib::Gen::audiosurface lAudioSurface(lSurface.AudioSurface());           // :178
                mpWheelControl->SetRoadnoiseLoop(muRoadnoiseLoop[liSideIndex] = lAudioSurface.mRoadnoiseLoop(),
                                                 static_cast<u8>(liSideIndex));             // :180 / :181
                maLoopEnvelope[liSideIndex].Setup(lAudioSurface.EnvelopeAttackTime(),
                                                  lAudioSurface.EnvelopeDecayTime(),
                                                  lAudioSurface.EnvelopeVolume());          // :187
                mafLoopBaseVolume[liSideIndex] = lAudioSurface.SurfaceLoopVolume();         // :189
            }
            {
                const void* lpSurfaceRef = mSurfaceList.Surfaces(lOffOfSurface);
                if (lpSurfaceRef == 0)
                    lpSurfaceRef = Attrib::DefaultDataArea(sizeof(Attrib::RefSpec));
                Attrib::Gen::surface lSurface(*static_cast<const Attrib::RefSpec*>(lpSurfaceRef));   // :194
                Attrib::Gen::audiosurface lAudioSurface(lSurface.AudioSurface());           // :195
            }
            muSurfaceID[liSideIndex] = lOntoSurface;                       // :201
            SetMixerInputValue(0, 0x7FFF);                                                  // :203
        }

        mRoadNoiseVoice[liSideIndex].Update();                                              // :207
        maLoopEnvelope[liSideIndex].Update(lf32TimeStep);                                   // :208
    }

    for (s32 lCnt = 0; lCnt < KI_NUMBER_OF_TRANSITION_VOICES; ++lCnt)                       // :212
        mTransitionsSounds[lCnt].mTransitionVoice.Update();                                 // :214

    if (KB_SURFACE_TYPE_DRAW)                                                               // :217
        DrawDebug();                                                                        // :219
}

// DWARF BrnRoadNoise.cpp:501, locals KI_MAX_DEBUG_STRING_LENGTH :504, lDebugInterface :506, lDebugRender :507, lDrawPos :509,
// lacBuffer :511, liSide :513. ARTIST 0x8269ADB8.
void RoadnoiseEffect::DrawDebug() const
{
    const s32 KI_MAX_DEBUG_STRING_LENGTH = 16;
    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
    // 900.0 at 0x8200D5F8, 50.0 at 0x820AA504, 25.0 at 0x820AA53C, 30.0 at 0x82004F5C.
    rw::math::vpu::Vector2 lDrawPos(900.0f, 50.0f);
    char lacBuffer[KI_MAX_DEBUG_STRING_LENGTH];
    for (s32 liSide = 0; liSide < E_MAX_SIDES; ++liSide)
    {
        CgsCore::SPrintf(lacBuffer, KI_MAX_DEBUG_STRING_LENGTH, "%d", muRoadnoiseLoop[liSide].GetCurrent());   // :516
        lDebugRender.Draw2DText(lacBuffer, lDrawPos, 25.0f, K_SURFACE_TYPE_DRAW_COLOUR);    // :517
        lDrawPos.SetY(lDrawPos.Y() + 30.0f);
    }
}

// DWARF BrnRoadNoise.cpp:265, locals lfReverbSend :272, lfSilderVolume :275, liSideIndex :277, lfEnvelopeVolume :282,
// lfBaseVoume :283, lfAz :310, lfVol :311, lfTransitionVol :312. ARTIST 0x826B87D0.
void RoadnoiseEffect::ProcessUpdate()
{
    using namespace BrnSound::ParameterIndexes::AEMS_surface_class;
    using namespace BrnSound::SendIndexes::AEMS_surface_class;

    f32 lfReverbSend = GetRWACMixerOutputValue(8, Nicotine::DMixIO::DMX_VOL);
    f32 lfSilderVolume = GetMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);

    for (s32 liSideIndex = 0; liSideIndex < E_MAX_SIDES; ++liSideIndex)                     // :277
    {
        f32 lfEnvelopeVolume = maLoopEnvelope[liSideIndex].mVolume;                         // :282
        f32 lfBaseVoume = mafLoopBaseVolume[liSideIndex];                                   // :283
        f32 lfAz = GetMixerOutputValue(liSideIndex + 3, Nicotine::DMixIO::DMX_AZIM);        // :310
        f32 lfVol = rw::math::fpu::Clamp(
            lfBaseVoume * lfEnvelopeVolume * lfSilderVolume * rw::math::fpu::SQRT_HALF, 0.0f, 32767.0f);   // :311, 0x820AA0FC
        f32 lfTransitionVol = GetMixerOutputValue(6, Nicotine::DMixIO::DMX_VOL);            // :312

        mRoadNoiseVoice[liSideIndex].SetParameter(6, lfAz, gaAEMS_surface_classParameterNames[6]);
        mRoadNoiseVoice[liSideIndex].SetParameter(1, lfVol, gaAEMS_surface_classParameterNames[1]);
        mRoadNoiseVoice[liSideIndex].SetParameter(8, lfTransitionVol, gaAEMS_surface_classParameterNames[8]);
        mRoadNoiseVoice[liSideIndex].SetParameter(0, GetMixerOutputValue(liSideIndex + 1, Nicotine::DMixIO::DMX_PITCH),
                                                  gaAEMS_surface_classParameterNames[0]);
        mRoadNoiseVoice[liSideIndex].SetParameter(3, mpPhysicsControl->GetPhysicsData().mVelocityMagnitude,
                                                  gaAEMS_surface_classParameterNames[3]);
        mRoadNoiseVoice[liSideIndex].SetParameter(4, static_cast<f32>(muRoadnoiseLoop[liSideIndex].GetCurrent()),
                                                  gaAEMS_surface_classParameterNames[4]);
        mRoadNoiseVoice[liSideIndex].SetParameter(5, static_cast<f32>(muRoadnoiseLoop[liSideIndex].GetCurrent()),
                                                  gaAEMS_surface_classParameterNames[5]);
        mRoadNoiseVoice[liSideIndex].SetParameter(7, static_cast<f32>(muRoadnoiseLoop[liSideIndex].GetPrevious()),
                                                  gaAEMS_surface_classParameterNames[7]);
        mRoadNoiseVoice[liSideIndex].SetGain(1, lfReverbSend, gaAEMS_surface_classSendNames[1]);
        mRoadNoiseVoice[liSideIndex].SetGain(0, 2.0f, gaAEMS_surface_classSendNames[0]);
    }
}

// ARTIST 0x826F4C28: the BrnEffectObject leaves' detach-state switch (InAirEffect::Detach), each
// state stored as it is passed; the base Detach (inlined here) result is ignored and an
// out-of-range state returns false (0x826F4D10).
bool RoadnoiseEffect::Detach()
{
    switch (meDetachState)
    {
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_NONE;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_BEGIN;
        for (s32 liVoice = 0; liVoice < KI_NUMBER_OF_TRANSITION_VOICES; ++liVoice)
            mTransitionsSounds[liVoice].mTransitionVoice.Release();
        for (s32 liSide = 0; liSide < E_MAX_SIDES; ++liSide)
            mRoadNoiseVoice[liSide].Release();
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_UPDATING;
        // fall through
    case CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED:
        meDetachState = CgsSound::Logic::EffectBase::E_DETACH_STATE_FINISHED;
        BrnSound::Logic::BrnEffectObject::Detach();
        return true;
    default:
        return false;
    }
}

void RoadnoiseEffect::PlayTransitionSound(EWheelSide aeSide,
                                          u8,
                                          u8)
{
    miLastVoiceUsed = static_cast<u8>((miLastVoiceUsed + 1u) %
                                      KI_NUMBER_OF_TRANSITION_VOICES);
    TransitionSound& lrTransition = mTransitionsSounds[miLastVoiceUsed];
    const s32 liState = lrTransition.mTransitionVoice.GetState();
    if (liState >= CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_CREATE &&
        liState <= CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_PLAYING)
        lrTransition.mTransitionVoice.Release();
    lrTransition.meSide = aeSide;
}

} // namespace Wheels
} // namespace Vehicles
} // namespace BrnSound
