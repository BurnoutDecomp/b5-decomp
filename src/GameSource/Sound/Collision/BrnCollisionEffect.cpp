#include "GameSource/Sound/Collision/BrnCollisionEffect.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameSource/Sound/Collision/BrnCollisionControl.h"
#include "GameSource/Sound/Collision/BrnCollisionState.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h"
#include "GameSource/AttribSys/Generated/classes/crashbin.h"
#include "GameSource/AttribSys/Generated/classes/propscrashbin.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"
#include "GameSource/World/BrnEntityTypes.h"   // BrnWorld::E_ENTITYTYPE_* (CalculateIntensity)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_COLLISIONEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Collision/BrnCollisionEffect.cpp"

// =============================================================================
// BrnSound::Logic::Collision::CollisionEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnCollisionEffect.h for the
// base-reuse rationale and the X360-32-bit-vs-host-64-bit offset note.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

volatile s32 KI_SPEW_COLLISION_INFO = 0;      // ARTIST 0x82FFB8D8
volatile s32 KI_SPEW_COLLISION_BIN_LOGIC = 0; // 0x82FFB8DC
// DWARF BrnCollisionEffect.cpp:45..50: the ducking intensities, plain float32_t with external
// linkage (ARTIST writable .data in declaration order, each loaded from memory by
// CalculateIntensity 0x82688240).
f32 KF_BASE_VALUE = 25.0f;                    // cpp:45, flt_82F2CEC4
f32 KF_PROP_DUCKING = 12.0f;                  // cpp:47, flt_82F2CEC8 (E_PROP pipeline)
f32 KF_AGGRESSIVE_DRIVING_DUCKING = 100.0f;   // cpp:48, flt_82F2CECC (race car vs race car)
f32 KF_CAR_VS_WORLD_DUCKING = 100.0f;         // cpp:49, flt_82F2CED0 (race car vs world)
f32 KF_TRAFFIC_DUCKING = 100.0f;              // cpp:50, flt_82F2CED4 (either side traffic)
s32 KI_DEBUG_DUCKING = 0;                   // cpp:52, 0x82FFB8E0

// ---------------------------------------------------------------------------
// CollisionEffect  @ 0x826AFD20  (field-init ctor)
//
//   stfs f0(=0.0), 0x20(this)            ; base mfRunningTime/mfDeltaTime region
//   stfs f0,       0x1C(this)            ; base field
//   stw  off_820AE954, 4(this)           ; (transient) IResourceRequester sub-vptr
//   sth  0, 0x10 ; stw 0, 0xC ; stw 0, 0x34 ; stw 0, 8 ; stb 0, 0x30 ; stw 0,0x28
//   stw  0, 0x24 ; sth 0, 0x12           ; base + leaf zero-init region
//   stw  off_820B1390, 0(this)           ; primary vptr (CollisionEffect vtable)
//   stw  off_820B135C, 4(this)           ; IResourceRequester sub-object vptr (final)
//   stw  0, 0x38 ; stw 0, 0x3C           ; mePrepareState / mbFirstUpdate+mbUseAzimuth
//   stw  &off_820B0E20, 0x44(this)       ; mCrashVoice vtable (Voice vptr @ +0x44)
//   stw  0, 0x48 ; stw 0, 0x4C           ; mCrashVoice handle/owner words
//   stfs f0(=0.0),  0x50(this)           ; mfIntensity = 0.0f
//   stw  5,         0x54(this)           ; meNicotineVolumeSlider = 5
//   stw  5,         0x58(this)           ; meNicotinePitchSlider  = 5
//   stfs f13(=1.0), 0x5C(this)           ; mSizeSettings.mfVolume = 1.0f
//   stfs f13,       0x60(this)           ; mSizeSettings.mfPitch  = 1.0f
//
// The leading vptr stores (+0/+4) and the base-region zero stores are the
// compiler-emitted base sub-object construction (BrnEffectObject's own ctor chain),
// produced implicitly here by the base default ctor. This body sets the LEAF
// members the X360 explicitly initialises. The EffectBase sub-object sits at +4 (the
// off_820B135C vtable holds its virtuals), so the +0x34 store is EffectBase::mpDynamicMixIo
// (EffectBase+0x30, base region) and mpCollisionControl is the +0x38 store (EffectBase+0x34,
// AttachController @0x8268812C) -- FX-VOICEPOOL 2026-09-24; see GetGain.
// ---------------------------------------------------------------------------
CollisionEffect::CollisionEffect()
    : mpCollisionControl(0)         // stw 0, 0x38
    , mePrepareState(E_PREPARE_STATE_CONSTRUCT_VOICE) // stw 0, 0x3C
    // mbFirstUpdate (+0x40) / mbUseAzimuth (+0x41): not initialised here; ARTIST 0x826AFD20
    // stores neither, Attach 0x826F8218 sets both.
    , mfIntensity(0.0f)                   // stfs 0.0, 0x50
    , meNicotineVolumeSlider(AttribSys::Enums::eCollisionMixerSliders::VolCar2Car)   // stw 5, 0x54
    , meNicotinePitchSlider(AttribSys::Enums::eCollisionMixerSliders::VolCar2Car)    // stw 5, 0x58
    // mCrashVoice: default-constructed (Voice vptr @ +0x44 + nulled handle/owner)
    // mSizeSettings: default-constructed (mfVolume/mfPitch = 1.0f -> +0x5C/+0x60)
{
}

// ---------------------------------------------------------------------------
// ~CollisionEffect  @ 0x826C90D8  (the X360 `vector deleting destructor')
//
//   bl   CollisionEffect::~CollisionEffect          ; chain to the real dtor
//   if (a2 & 1) {                                   ; the `delete' half
//       memset(&local[1], 0, 16); local[0] = this;
//       (*(*off_82FFB954 + 0x14))(off_82FFB954, local) ; free via MemBase allocator
//   }
//   return this
//
// The leaf destructor adds no teardown of its own: the X360 inner ~CollisionEffect
// is the inherited BrnEffectObject dual-base settle (both vptr stores + the
// attach/detach/resources-ready member clears), identical store-for-store to the
// committed BrnEffectObject dtor @ 0x826AF4C8 and the sibling SingleGinsuEffect
// dtor. In reconstructed C++ the dual-base settle and the deleting-destructor thunk
// are compiler-synthesised from the virtual dtor declared in the header, so the
// hand-written body is empty.
// FLAG: the (a2 & 1) tail frees the object through the global sound MemBase
// allocator (off_82FFB954); that allocator's vtable call is not homed here, so the
// `delete' half of the vector deleting destructor is left to the host toolchain
// rather than reproducing the raw allocator vtable dispatch.
// ---------------------------------------------------------------------------
CollisionEffect::~CollisionEffect()
{
}

CgsSound::Logic::EffectObject* CollisionEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) CollisionEffect();
    else
        return new (sTypeInfo.typeName, true) CollisionEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
CollisionEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
CollisionEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST table order (0x82CD204C, then 0x82CD2050): the control's descriptor precedes the effect's.
// ARTIST 0x82F2F90C: {0x50010, "Collision3DControl", Brn3DUserSpaceEffectControl, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectControl>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl> Collision3DControl::sTypeInfo(
    0x50010, "Collision3DControl", &BrnSound::Logic::Brn3DUserSpaceEffectControl::sTypeInfo, &Collision3DControl::CreateObject);

// ARTIST 0x82F2F91C: {0x50000, "CollisionEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> CollisionEffect::sTypeInfo(
    0x50000, "CollisionEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &CollisionEffect::CreateObject);

const char* CollisionEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 CollisionEffect::GetController(s32 aiIndex)
{
    return aiIndex == 0 ? 0 : -1;
}

void CollisionEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x82688078: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpCollisionControl = static_cast<CollisionControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_COLLISIONEFFECT_CPP_FILE, 193);
        break;
    }
}

bool CollisionEffect::Prepare(CgsSound::Logic::State* apState)
{
    switch (mePrepareState)
    {
    case E_PREPARE_STATE_CONSTRUCT_VOICE:
        if (!CgsSound::Logic::EffectBase::Prepare(apState))
            return false;

        mCrashVoice.Construct(
            GetLogicModule(), GetLogicModule()->GetUniqueId(),
            static_cast<u32>(CgsSound::Playback::SplicerFactory::SK_NAME.GetValue()),
            static_cast<u32>(CgsSound::Playback::Name::MakeHash(
                "SplicerVoiceSpec")));
        mePrepareState = E_PREPARE_STATE_CONNECT_VOICE;
        // ARTIST falls through: a voice created synchronously can be connected on
        // this pass; an asynchronously created voice returns false until ready.
    case E_PREPARE_STATE_CONNECT_VOICE:
    {
        if (!mCrashVoice.IsReady())
            return false;

        BrnSound::Logic::GlobalStateManager* lpGlobalStateManager =
            static_cast<BrnSound::Logic::GlobalStateManager*>(
                GetLogicModule()->GetEnvironment().GetStateManager(0));
        CGS_ASSERT(lpGlobalStateManager != 0, "lpGlobalStateManager");
        if (!lpGlobalStateManager)
            return false;

        const s32 liCollisionSubmixIdent =
            lpGlobalStateManager->GetSubmixVoice(
                BrnSound::Logic::GlobalStateManager::E_SUBMIX_VOICE_COLLISION)
                .GetIdent();
        mCrashVoice.Connect(
            static_cast<u32>(
                CgsSound::Playback::K_DefaultSendName.GetValue()),
            static_cast<u32>(liCollisionSubmixIdent));
        return true;
    }
    default:
        return true;
    }
}

// ---------------------------------------------------------------------------
// GetSizeSpecificSettings<T>  crashbin @0x826AABC8 / propscrashbin @0x826AAC88 (identical code)
//
//   lwz r11,0x38(r4)   ; meSize
//   0 Large  -> layout+0x08 / +0x18 (Volumes().z / Pitch().z)
//   1 Medium -> layout+0x04 / +0x14 (.y)
//   2 Small  -> layout+0x00 / +0x10 (.x)
//   >= 3     -> assert "Bad Size" (cpp:611), settings left as they were
// ---------------------------------------------------------------------------
template <typename T>
void CollisionEffect::GetSizeSpecificSettings(const OutputCollision& arCollision, const T& arBin,
                                              SizeSpecificSettings& arSettings) const
{
    switch (arCollision.meSize)
    {
    case E_SIZE_LARGE:
        arSettings.mfVolume = arBin.Volumes().mV.z;
        arSettings.mfPitch = arBin.Pitch().mV.z;
        break;
    case E_SIZE_MEDIUM:
        arSettings.mfVolume = arBin.Volumes().mV.y;
        arSettings.mfPitch = arBin.Pitch().mV.y;
        break;
    case E_SIZE_SMALL:
        arSettings.mfVolume = arBin.Volumes().mV.x;
        arSettings.mfPitch = arBin.Pitch().mV.x;
        break;
    default:
        CGS_FAIL_AT("Bad Size", BRN_COLLISIONEFFECT_CPP_FILE, 611);
        break;
    }
}

// ---------------------------------------------------------------------------
// InitWork<T>  crashbin @0x826EB240 / propscrashbin @0x826EB368 (DWARF BrnCollisionEffect.h:126)
//
//   T lBin(arCollision.mBinKey, 0)                      ; ld r4,0x90(r29) -> the bin ctor
//   lpStateManager = the state's manager (+0x24)        ; assert "lpStateManager" (cpp:541)
//   mCrashVoice.Attach("~SplicerPlayerVoice::Slot~", the manager's splicer bank [meBankType])
//   mCrashVoice.SetGain(0, 0.0, "Send01")               ; 0x826EB2D4..0x826EB2F4: the voice starts
//                                                       ;   silent -- ProcessUpdate sets its gain
//   mCrashVoice.Play(arCollision.miSampleID)            ; lwz r4,0xD8(r29)
//   meNicotinePitchSlider = 1 ; meNicotineVolumeSlider = the bin's MixerSlider (layout +0x16C)
//   assert meNicotineVolumeSlider > eCollisionMixerSliders::CollisionCutoff (cpp:561)
//   GetSizeSpecificSettings<T>(arCollision, lBin, mSizeSettings)
// ---------------------------------------------------------------------------
template <typename T>
void CollisionEffect::InitWork(CollisionState* lpCollisionState, const OutputCollision& lOutputCollision)
{
    using namespace SendIndexes::SplicerVoiceSpec;   // DWARF BrnCollisionEffect.cpp:536

    T lCrashBin(lOutputCollision.mBinKey, 0);        // cpp:538
    CollisionStateManager* lpStateManager = lpCollisionState->GetCollisionStateManager();   // cpp:540
    CGS_ASSERT_AT(lpStateManager != 0, "lpStateManager", BRN_COLLISIONEFFECT_CPP_FILE, 541);

    // cpp:546 `lSpliceBank`: the bank address (manager + 0x8228 + 12 * type, 0x826EB2A4..0x826EB2B8) is
    // formed before the slot name is hashed, and GetSplicerBank carries no assert (none is emitted inline).
    const CgsSound::Logic::Content& lSpliceBank =
        lpStateManager->GetSplicerBank(static_cast<ECollisionSpliceBankType>(lOutputCollision.meBankType));
    mCrashVoice.Attach(static_cast<s32>(CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue()), lSpliceBank);   // cpp:549
    mCrashVoice.SetGain(0, 0.0f, gaSplicerVoiceSpecSendNames[0]);   // 0x8300866C, 0x826EB2E8
    mCrashVoice.Play(lOutputCollision.miSampleID);                  // cpp:552

    meNicotineVolumeSlider = lCrashBin.MixerSlider();                                   // cpp:558
    meNicotinePitchSlider = AttribSys::Enums::eCollisionMixerSliders::CollisionPitch;   // cpp:559
    CGS_ASSERT_AT(meNicotineVolumeSlider > AttribSys::Enums::eCollisionMixerSliders::CollisionCutoff,
                  "meNicotineVolumeSlider > AttribSys::Enums::eCollisionMixerSliders::CollisionCutoff",
                  BRN_COLLISIONEFFECT_CPP_FILE, 561);

    GetSizeSpecificSettings<T>(lOutputCollision, lCrashBin, mSizeSettings);             // cpp:564
}

// ---------------------------------------------------------------------------
// CalculateIntensity  @ 0x82688240  (DWARF BrnCollisionEffect.cpp:434)
//
//   x = arCollision.mNormalizedImpulse.x                ; lfs f31,0x80(r31)
//   meAction (+0x30) != Collision                        -> 0.0 (flt_82001CC0)
//   mePipeline (+4) E_PROP                               -> flt_82F2CEC8 (12.0) * x
//   anything but E_REGULAR / E_PROP                      -> assert "Bad pipeline" (cpp:453), then regular
//   regular: the owner bytes of maEntityID[0] / [1] (lbz +0x18 / +0x1C, BrnWorld entity types)
//     A race car: B world -> flt_82F2CED0, B race car -> flt_82F2CECC, B traffic -> flt_82F2CED4
//                 (all 100.0), any other B -> 0.0
//     A traffic  -> flt_82F2CED4 (100.0)
//     A world, A >= 3 -> 0.0
//     result = (K - flt_82F2CEC4 (25.0)) * x + 25.0      ; fsubs / fmadds 0x82688418..0x8268841C
//   The "ducking: ..." lines use the original Sound combined log and live menu flag.
// ---------------------------------------------------------------------------
// DWARF locals: lfIntensity (cpp:442), lfNormalizeion (:444), leId / leIdB (:458 / :459). PS3 lines: the pipeline switch
// :451 (its default asserts :453 and falls into the regular arm), the owner switch :461 with the world arm :465, the race
// car's if chain on the other side :471..:488, traffic :495, any other owner :500, the prop arm :507, the last print :511.
f32 CollisionEffect::CalculateIntensity(const OutputCollision& lOutputCollision)
{
    f32 lfIntensity;
    f32 lfNormalizeion = lOutputCollision.mNormalizedImpulse.GetFloat();
    if (lOutputCollision.meAction != AttribSys::Enums::eAction::Collision)
        return 0.0f;

    switch (lOutputCollision.mePipeline)
    {
    default:
        CGS_FAIL_AT("Bad pipeline", BRN_COLLISIONEFFECT_CPP_FILE, 453);
        // fall through
    case InputCollision::E_REGULAR:
    {
        BrnWorld::EEntityTypeID leId = static_cast<BrnWorld::EEntityTypeID>(lOutputCollision.maEntityID[0].GetOwner());
        BrnWorld::EEntityTypeID leIdB = static_cast<BrnWorld::EEntityTypeID>(lOutputCollision.maEntityID[1].GetOwner());
        switch (leId)
        {
        case BrnWorld::E_ENTITYTYPE_WORLD:
            if (KI_DEBUG_DUCKING)
                BrnSound::Debug::DebugComponent::mLogCombined << "ducking: unknown. E_ENTITYTYPE_WORLD\n";
            return 0.0f;
        case BrnWorld::E_ENTITYTYPE_RACECAR:
            if (leIdB == BrnWorld::E_ENTITYTYPE_WORLD)
            {
                if (KI_DEBUG_DUCKING)
                    BrnSound::Debug::DebugComponent::mLogCombined << "ducking: E_ENTITYTYPE_RACECAR vs  E_ENTITYTYPE_WORLD";
                lfIntensity = (KF_CAR_VS_WORLD_DUCKING - KF_BASE_VALUE) * lfNormalizeion + KF_BASE_VALUE;
            }
            else if (leIdB == BrnWorld::E_ENTITYTYPE_RACECAR)
            {
                if (KI_DEBUG_DUCKING)
                    BrnSound::Debug::DebugComponent::mLogCombined << "ducking: E_ENTITYTYPE_RACECAR vs  E_ENTITYTYPE_RACECAR";
                lfIntensity = (KF_AGGRESSIVE_DRIVING_DUCKING - KF_BASE_VALUE) * lfNormalizeion + KF_BASE_VALUE;
            }
            else if (leIdB == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
            {
                if (KI_DEBUG_DUCKING)
                    BrnSound::Debug::DebugComponent::mLogCombined << "ducking: E_ENTITYTYPE_RACECAR vs  E_ENTITYTYPE_TRAFFIC_VEHICLE";
                lfIntensity = (KF_TRAFFIC_DUCKING - KF_BASE_VALUE) * lfNormalizeion + KF_BASE_VALUE;
            }
            else
            {
                if (KI_DEBUG_DUCKING)
                    BrnSound::Debug::DebugComponent::mLogCombined << "ducking: unknown. E_ENTITYTYPE_RACECAR\n";
                return 0.0f;
            }
            break;
        case BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE:
            if (KI_DEBUG_DUCKING)
                BrnSound::Debug::DebugComponent::mLogCombined << "ducking: E_ENTITYTYPE_TRAFFIC_VEHICLE";
            lfIntensity = (KF_TRAFFIC_DUCKING - KF_BASE_VALUE) * lfNormalizeion + KF_BASE_VALUE;
            break;
        default:
            if (KI_DEBUG_DUCKING)
                BrnSound::Debug::DebugComponent::mLogCombined << "ducking: unknown. default entity id type" << leId << "\n";
            return 0.0f;
        }
        break;
    }
    case InputCollision::E_PROP:
        if (KI_DEBUG_DUCKING)
            BrnSound::Debug::DebugComponent::mLogCombined << "ducking: InputCollision::E_PROP";
        lfIntensity = KF_PROP_DUCKING * lfNormalizeion;
        break;
    }

    if (KI_DEBUG_DUCKING)
        BrnSound::Debug::DebugComponent::mLogCombined << " " << lfIntensity << "\n";
    return lfIntensity;
}

// ---------------------------------------------------------------------------
// Attach  @ 0x826F8218  (runs on the EffectBase sub-object, vtable off_820B135C)
//
//   mbUseAzimuth = 1 ; EffectBase::Attach() (+0x24 = 0, ++attach count)
//   control finished (+0x34 -> +0xA0)          -> return 1
//   assert mCrashVoice.IsCreated() (cpp:383)
//   state = EffectBase::mpState (+8); collision = the state's output collision (+0x60)
//   mePipeline 0 -> InitWork<crashbin>, 1 -> InitWork<propscrashbin>,
//   else assert "Bad pipeline" (cpp:390) and InitWork<crashbin>
//   i = max(CalculateIntensity(collision) * flt_820B78E0 (327.67), 0)      ; fneg / fsel
//   SetMixerInputValue(0, 0x7FFF)
//   SetMixerInputValue(1, fctiwz(min(i, flt_820AD310 (32767.0))))        ; fsubs / fsel / fctiwz
//   collision.meFatality (+0x3C) == E_FATAL_START -> mbUseAzimuth = 0     ; 0x826F8334..0x826F8340
//   mbFirstUpdate = 1 ; return 1
//
// FX-VOICEPOOL 2026-09-24: the PC sent 32767 - min(32767, max(0, x) * 327.67) as the ducking
// input (inverted, and without CalculateIntensity's 25..100 shaping -- every hit near full
// scale), started the voice at its previous gain (no SetGain(0) before Play), dropped the
// azimuth on meAction == Detach instead of meFatality == E_FATAL_START, and stored an
// mfIntensity the console's Attach never writes.
// ---------------------------------------------------------------------------
bool CollisionEffect::Attach()
{
    const f32 KF_INTENSITY_TO_MIXER = 327.67001f;   // flt_820B78E0 (0x43A3D5C3)
    const f32 KF_MIXER_INPUT_MAX = 32767.0f;        // flt_820AD310

    mbUseAzimuth = true;
    CgsSound::Logic::EffectBase::Attach();
    if (mpCollisionControl->GetCollisionFinished())
        return true;

    CGS_ASSERT_AT(mCrashVoice.IsCreated(), "mCrashVoice.IsCreated()", BRN_COLLISIONEFFECT_CPP_FILE, 383);
    CollisionState* lpCollisionState = static_cast<CollisionState*>(GetStateBase());
    const OutputCollision& lOutputCollision = lpCollisionState->GetOutputCollision();
    switch (lOutputCollision.mePipeline)
    {
    default:
        CGS_FAIL_AT("Bad pipeline", BRN_COLLISIONEFFECT_CPP_FILE, 390);
        // fall through (PS3 cpp:390 / :391)
    case InputCollision::E_REGULAR:
        InitWork<Attrib::Gen::crashbin>(lpCollisionState, lOutputCollision);
        break;
    case InputCollision::E_PROP:
        InitWork<Attrib::Gen::propscrashbin>(lpCollisionState, lOutputCollision);
        break;
    }

    // DWARF: fpu::Clamp<float>; ARTIST 0x826F82EC..0x826F8330 splits it around the first call (`fneg`, `fsel`; `fsubs`, `fsel`;
    // fctiwz truncates toward zero).
    const f32 lIntensity = rw::math::fpu::Clamp(CalculateIntensity(lOutputCollision) * KF_INTENSITY_TO_MIXER, 0.0f, KF_MIXER_INPUT_MAX);
    SetMixerInputValue(0, 0x7FFF);
    SetMixerInputValue(1, static_cast<s32>(lIntensity));

    if (lOutputCollision.meFatality == E_FATAL_START)
        mbUseAzimuth = false;
    mbFirstUpdate = true;

    return true;
}

void CollisionEffect::UpdateParams(f32 /*afDeltaTime*/)
{
}

// @ 0x826BCFE0. DWARF locals: lf32Volume / lf32Pitch / lf32Azimuth (cpp:282..:284), lpCollisionState (:301), lOutputCollision
// (:302), luOrientationLog2 / luActionLog2 / luImpactTimeLog2 (:306..:308); one print statement (:311).
void CollisionEffect::ProcessUpdate()
{
    using namespace ParameterIndexes::SplicerVoiceSpec;
    using namespace SendIndexes::SplicerVoiceSpec;

    SetMixerInputValue(0, 0);                                                                  // :272
    if (mpCollisionControl->GetCollisionFinished())                                            // :276
        return;

    f32 lf32Volume = GetGain();
    f32 lf32Pitch = GetPitch();
    f32 lf32Azimuth = 0.0f;
    if (mbUseAzimuth)                                                                          // :286
        lf32Azimuth = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_AZIM);

    if (mbFirstUpdate)                                                                         // :295
    {
        mbFirstUpdate = false;                                                                 // :299
        CollisionState* lpCollisionState = static_cast<CollisionState*>(GetStateBase());
        const OutputCollision& lOutputCollision = lpCollisionState->GetOutputCollision();
        if (KI_SPEW_COLLISION_INFO)                                                            // :304
        {
            u32 luOrientationLog2 = DebugFlagIndex(lOutputCollision.meOrientation);
            u32 luActionLog2 = DebugFlagIndex(lOutputCollision.meAction);
            u32 luImpactTimeLog2 = DebugFlagIndex(lOutputCollision.meImpactTime);
            BrnSound::Debug::DebugComponent::mLogCombined                                      // :311
                << "[Collision:" << lpCollisionState->GetCurTime() << "]" << "\t"
                << " Material A: " << lpCollisionState->GetCollisionStateManager()->Debug_GetMaterialName(lOutputCollision.maMaterial[0], lOutputCollision.mePipeline) << "\t"
                << " Material B: " << lpCollisionState->GetCollisionStateManager()->Debug_GetMaterialName(lOutputCollision.maMaterial[1], InputCollision::E_REGULAR) << "\t"
                << " EntityA: " << static_cast<u32>(lOutputCollision.maEntityID[0])
                << " EntityB: " << static_cast<u32>(lOutputCollision.maEntityID[1])
                << " SampleID:" << lOutputCollision.miSampleID << "\t"
                << " From bin: " << lOutputCollision.miBinIndex << "\t"
                << " Impulse:" << lOutputCollision.maParameter[0].GetFloat() << "\t"
                << " Normalized: " << lOutputCollision.mNormalizedImpulse.GetFloat() << "\t"
                << " Volume: " << lf32Volume << "\t"
                << " Pitch: " << lf32Pitch << "\t"
                << " Azimuth: " << lf32Azimuth << "\t"
                << " Orientation:" << KAPC_ORIENTATION_NAMES[luOrientationLog2] << "\t"
                << " Action: " << KAPC_ACTION_NAMES[luActionLog2] << "\t"
                << " Distance: " << static_cast<f32>(rw::math::fpu::Sqrt(lOutputCollision.maParameter[1])) << "\t"
                << " Fatal:" << KAPC_FATALITY_NAMES[lOutputCollision.meFatality]
                << " ImpT:" << KAPC_IMPACT_TIME_NAMES[luImpactTimeLog2] << "\t"
                << "\n";
        }
    }

    if (mCrashVoice.IsPlaying())                                                               // :334
    {
        mCrashVoice.SetGain(0, lf32Volume, gaSplicerVoiceSpecSendNames[0]);
        mCrashVoice.SetParameter(1, lf32Azimuth, gaSplicerVoiceSpecParameterNames[1]);
        mCrashVoice.SetParameter(0, lf32Pitch, gaSplicerVoiceSpecParameterNames[0]);
    }
    else
    {
        mpCollisionControl->SetCollisionFinished(true);
    }
}

bool CollisionEffect::Detach()
{
    // ARTIST 0x826F8370: the crash voice is stopped and detached unconditionally (no voice-object
    // test), and the DMix endpoint member is tested directly (cmplwi on +0x30; the inline
    // GetDMixIOPtr() would give cmpwi).
    mCrashVoice.Stop();
    mCrashVoice.Detach(static_cast<s32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~")));
    if (mpDynamicMixIo)
        mpDynamicMixIo->SetDMixInput(1, 0);
    return BrnSound::Logic::BrnEffectObject::Detach();
}

// ---------------------------------------------------------------------------
// GetGain  @ 0x82688138
//
//   lwz  r3, 0x34(this)       ; r3 = EffectBase::mpDynamicMixIo -- the EFFECT's own endpoint
//   lwz  r4, 0x54(this)       ; r4 = meNicotineVolumeSlider
//   cmplwi r3, 0
//   beq  zero                 ; no endpoint -> gain contribution 0
//     li   r5, 0              ; preset = 0  (DMX_VOL)
//     bl   Nicotine::DMixIO::GetDMixOutput(r3, r4, 0)
//     extsw r11, r3           ; SIGN-extend the s32 result
//     fcfid / frsp            ; (s64)->f64->f32
//     fmuls f0, f12, flt_820AA8F8   ; * 3.0518509e-05 (0x38000100, the Q15 scale)
//     b    tail
//   zero:
//     lfs  f0, flt_82001CC0   ; f0 = 0.0
//   tail:
//   lfs  f13, 0x5C(this)      ; f13 = mSizeSettings.mfVolume
//   fmuls f1, f13, f0         ; return mfVolume * scaledMixerOutput
//   blr
//
// Reads the effect's dynamic-mixer output for the volume slider, converts the signed
// Q15 mixer value to a normalised f32, and scales it by the size-specific volume.
// When the effect has no endpoint the mixer contribution is 0.0f (so the gain is 0).
//
// WHOSE ENDPOINT (FX-VOICEPOOL, 2026-09-24). `this` here is the primary object (ProcessUpdate
// @0x826BCFE0 calls it with `addi r31,r30,-4`); CollisionEffect's EffectBase sub-object sits at
// +4 (its vtable off_820B135C, stored by the ctor at 0x826AFD8C, holds AttachController,
// Attach, ProcessUpdate and Detach), so +0x34 is EffectBase+0x30 = mpDynamicMixIo, the
// endpoint DynamicMixer::ConnectDMixIO gives the EFFECT (SetDMixIOPtr @0x826808D8
// `stw r31,0x30(this)`). The control lives one word further (EffectBase+0x34 = +0x38,
// AttachController @0x8268812C). The PC read the CONTROL's endpoint here, which the mix map
// never connects: gain and pitch were 0 on every crash voice -- silent, and at pitch 0 the
// splice clock never reached the end of a sample, so no crash voice ever finished and the
// seven collision states filled after seven impacts.
// ---------------------------------------------------------------------------
f32 CollisionEffect::GetGain() const
{
    // DWARF local lf32Volume (BrnCollisionEffect.cpp:233); the inlined EffectBase::
    // GetRWACMixerOutputValue (CgsEffectBase.h:874) folds to its DMX_VOL (Q15) case.
    const f32 lf32Volume = mSizeSettings.mfVolume *
        GetRWACMixerOutputValue(meNicotineVolumeSlider, Nicotine::DMixIO::DMX_VOL);
    return lf32Volume;
}

// ---------------------------------------------------------------------------
// GetPitch  @ 0x826881B0
//
//   lwz  r3, 0x34(r31)        ; EffectBase::mpDynamicMixIo -- the effect's own endpoint (see GetGain)
//   lwz  r4, 0x58(r31)        ; meNicotinePitchSlider
//   lfs  f31, flt_82001CC0    ; 0.0
//   cmplwi r3, 0 ; beq none
//     li r5, 1 ; bl Nicotine::DMixIO::GetDMixOutput(r3, r4, DMX_PITCH)
//     extsw / fcfid / frsp ; fmuls f13, f13, flt_820AA8F4   ; * 0.000244140625 (Q12)
//   none: f13 = f31 (0.0)
//   lfs  f0, 0x60(r31)        ; mSizeSettings.mfPitch
//   fcmpu f0, f31 ; bne keep  ; a size pitch of 0.0 ...
//   lfs  f0, flt_82001C98     ; ... is taken as 1.0
//   keep: fmuls f1, f0, f13
// ---------------------------------------------------------------------------
f32 CollisionEffect::GetPitch() const
{
    // DWARF local lf32Pitch (BrnCollisionEffect.cpp:252) and the inlined EffectBase::
    // GetRWACMixerOutputValue (CgsEffectBase.h:874, DMX_PITCH: Q12). A size pitch of 0.0
    // is taken as 1.0 (flt_82001C98).
    const f32 lf32Pitch = GetRWACMixerOutputValue(meNicotinePitchSlider, Nicotine::DMixIO::DMX_PITCH);
    f32 lfSizePitch = mSizeSettings.mfPitch;
    if (lfSizePitch == 0.0f)
        lfSizePitch = 1.0f;
    return lfSizePitch * lf32Pitch;
}


// =============================================================================
// BrnSound::Logic::Collision::Collision3DControl -- out-of-line bodies.
// (Added to the existing CollisionEffect TU home; both classes share the DWARF
//  source BrnCollisionEffect.h. See the header for the inheritance rationale.)
//
// This slice's recon'd function set is three entries:
//   Collision3DControl()           @ 0x826E88D0
//   CreateObject(u32)              @ 0x826F80E8
//   `scalar deleting destructor'   @ 0x826F8168
// =============================================================================

// ---------------------------------------------------------------------------
// Collision3DControl::Collision3DControl  @ 0x826E88D0
//
//   bl   Brn3DEffectControl::Brn3DEffectControl   ; GRANDPARENT ctor (mEngineDataAtrib etc.)
//   li   r10, 0 ; stw r10, 0xD0(r31)              ; mpTransform            = nullptr
//   stw  &off_820B6240, 0(r31)                    ; primary vptr (implicit)
//   stvx128 v0, r31, 0xE0                          ; mPositionInUserSpace   = {0,0,0}
//   stvx128 v0, r31, 0xF0                          ; mDirectionInUserSpace  = {0,0,0}
//   stvx128 v0, r31, 0x100                         ; mGeneratedPosition     = {0,0,0}
//   stvx128 v0, r31, 0x110                         ; mGeneratedDirection    = {0,0,0}
//   return r31
//
// The X360 body INLINES the Brn3DUserSpaceEffectControl construction: it calls the
// grandparent Brn3DEffectControl() directly, then nulls mpTransform (+0xD0) and
// zero-inits the four 16-byte Vector3s (+0xE0/+0xF0/+0x100/+0x110). Delegating to
// Brn3DUserSpaceEffectControl() (which chains Brn3DEffectControl() + nulls mpTransform
// + SetZero()s the four Vector3s) reproduces that sequence BY NAME; Collision3DControl
// adds NO members of its own. The +0(vptr) store is the compiler-emitted leaf
// final-overrider vptr write (the RTTI table off_820B6240 is DEFERRED to its own TU).
// ---------------------------------------------------------------------------
Collision3DControl::Collision3DControl()
    : Brn3DUserSpaceEffectControl() // chains Brn3DEffectControl() + nulls mpTransform + SetZero()s the 4 Vector3s
{
}

// ---------------------------------------------------------------------------
// Collision3DControl::CreateObject(u32)  @ 0x826F80E8   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(288, "Collision3DControl", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(288, "Collision3DControl", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 288-byte (0x120) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "Collision3DControl" and placement-constructs a
// Collision3DControl into it. Both arms call the SAME size+ctor; the `a1` argument
// only selects the operator-new flavour (0/1). DWARF (BrnCollisionEffect.h:199)
// attests `EffectControl* CreateObject(uint32_t)` (non-virtual, non-const).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectControl* Collision3DControl::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) Collision3DControl();
    else
        return new (sTypeInfo.typeName, true) Collision3DControl();
}

// ---------------------------------------------------------------------------
// ~Collision3DControl  @ 0x826F8168  (the X360 `scalar deleting destructor')
//
//   stw  &off_820B3670, 0(this)                    ; leaf vptr @ entry
//   bl   Attrib::Instance::~Instance(this + 0xB0)  ; destroy mEngineDataAtrib (base-owned)
//   li   r9, 3 ; stw r9, 0x24(this)                ; meDetachState = E_DETACH_STATE_FINISHED
//   stw  &off_820AA820, 0(this)                    ; final base vptr settle
//   stb  0, 0x2D(this)                             ; (un-homed byte flag) = 0
//   stw  0, 0x20(this)                             ; meAttachState = E_ATTACH_STATE_NONE
//   if (a2 & 1) { deallocate via off_82FFB954 (the global sound MemBase allocator) }
//   return this
//
// Every store above is produced by the compiler-generated virtual-destructor chain:
// the leaf vptr install, the intermediate Brn3DUserSpaceEffectControl teardown
// (trivial Vector3 members), and Brn3DEffectControl's destructor which tears down
// mEngineDataAtrib (@ +0xB0 via the committed Attrib::Instance::~Instance) and settles
// meDetachState/meAttachState + the final vptr. So this leaf body adds nothing of its
// own and is empty -- identical treatment to the sibling Passby3DControl dtor
// (BrnPassbyEffect.cpp @ 0x826E8ED0).
//
// FLAG: the (a2 & 1) tail invokes the global sound allocator (off_82FFB954) to free
// the object; that allocator is not homed here, so the `delete` half is left to the
// host toolchain (same treatment as the committed Brn3DEffectControl / Passby3DControl
// homes).
// ---------------------------------------------------------------------------
// (~Collision3DControl is implicit: see the header.)

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>*
Collision3DControl::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectControl>*
Collision3DControl::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* Collision3DControl::GetTypeName() const
{
    return sTypeInfo.typeName;
}


} // namespace Collision
} // namespace Logic
} // namespace BrnSound
