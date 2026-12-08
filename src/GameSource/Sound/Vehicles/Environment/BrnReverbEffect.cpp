#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameSource/AttribSys/Generated/classes/reverbparams.h"
#include "GameSource/Sound/Vehicles/Environment/BrnReverbEffect.h"
#include "GameSource/Sound/Vehicles/Environment/BrnEnclosureControl.h"
#include "GameSource/Sound/Vehicles/Environment/BrnEnvironmentNames.h"   // K_DefaultSendName (DWARF cpp:40, shared with CarStereoEffect)
#include "GameSource/Sound/Vehicles/Engines/BrnPhysicsControl.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/AttribSys/Enums/eImpactTime.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SharedClasses/Trigger/BrnGenericRegion.h"
#include "GameSource/Sound/BrnDebugComponent.h"   // DebugComponent::mLogCombined (ARTIST 0x82F2F9BC)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf (the debug read-out)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"

// ARTIST's assert path for this unity member (__FILE__ inside BrnSoundUnity).
#define BRN_REVERBEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Environment/BrnReverbEffect.cpp"

// =============================================================================
// BrnSound::Vehicles::Environment::ReverbEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Recon'd function set:
//   CreateObject(u32)              @ 0x826D1438  (the factory hook)
//   ReverbEffect()                 @ 0x826BA458  (MSVC inlined full-object ctor)
//   `vector deleting destructor'   @ 0x826BA4E8  (-> ~ReverbEffect anchor)
// =============================================================================

// DWARF AttribSys/Enums/eReverbTypes.cpp:9 `extern const char *[12] gaNames`: the preset names, an initialised table in
// ARTIST's data at 0x82F2CF90 (strings 0x820A95B8..0x820A94D0). Its one reader is ReverbEffect::UpdateParams's debug read-out.
namespace AttribSys { namespace Enums { namespace eReverbTypes {
const char* gaNames[KI_NUM_ENUMS] =
{
    "ReverbTypeNone", "ReverbTypeTunnel", "ReverbTypeOverpass", "ReverbTypeBridge", "ReverbTypeWarehouse",
    "ReverbTypeLargeOverheadObject", "ReverbTypeNarrowAlley", "ReverbTypeUrban", "ReverbTypeRural",
    "ReverbTypeImpactTime", "ReverbTypeSuperSloMo", "ReverbTypeCount"
};
} } }

namespace BrnSound
{
namespace Vehicles
{
namespace Environment
{

// ---------------------------------------------------------------------------
// ReverbEffect::CreateObject(u32)  @ 0x826D1438   (the factory hook)
// Allocates a 120-byte (0x78) block via CgsSound::MemBase::operator new(size, tag,
// flavour) tagged "ReverbEffect" and constructs a ReverbEffect, upcast to the primary
// EffectObject* (+4). `a1` only selects the operator-new flavour (0/1).
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::EffectObject* ReverbEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) ReverbEffect();
    else
        return new (sTypeInfo.typeName, true) ReverbEffect();
}

// ---------------------------------------------------------------------------
// ReverbEffect::ReverbEffect  @ 0x826BA458   (the leaf constructor)
//
// MSVC's INLINED full-object constructor: it does NOT `bl` a base ctor -- it inlines the
// BrnEffectObject dual-base zero-init + installs the two leaf vptrs directly, then
// inlines the default construction of the two embedded sub-objects.
//
// NOTE (refutes the naive read): the four scalar leaf floats mfTime/mfSpaceSize/
// mfBrightness/mfGain, meReverbState, mpEnclosureControl and mpPhysicsControl are NOT
// written by this ctor -- they are left uninitialized by the X360 code. Do NOT add
// initializers for them; doing so would fabricate stores the binary does not emit. The
// only leaf effects are the two embedded-member default constructions (InterpolateLine
// @+0x48 with mbComplete=true -> stb 1, and DataPoint @+0x68 zeroed).
// ---------------------------------------------------------------------------
// ARTIST 0x82F2F7F8: {0x100D0, "ReverbEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> ReverbEffect::sTypeInfo(
    0x100D0, "ReverbEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &ReverbEffect::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* ReverbEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* ReverbEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* ReverbEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

ReverbEffect::ReverbEffect()
    : BrnSound::Logic::BrnEffectObject()  // installs both vptrs + zero-inits the base region (BY NAME)
    // mInterpolateReverb: default-constructed -> stores @+0x48..+0x60 (mbComplete=true -> stb 1)
    // mReverbType:        default-constructed -> zeros @+0x68/+0x6C
    // mfTime/mfSpaceSize/mfBrightness/mfGain/meReverbState/mpEnclosureControl/
    // mpPhysicsControl: intentionally UNINITIALIZED (the X360 ctor writes nothing here).
{
}

// ---------------------------------------------------------------------------
// ReverbEffect::Attach
//
// Starts from the neutral preset (no time, space 15, full brightness and gain), a
// settled level-1 interpolator, no transition, and a "no preset yet" type so the first
// update always selects one.
// ---------------------------------------------------------------------------
bool ReverbEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    CGS_ASSERT_AT(mpEnclosureControl != 0, "mpEnclosureControl", BRN_REVERBEFFECT_CPP_FILE, 87);
    mfTime       = 0.0f;
    mfSpaceSize  = 15.0f;
    mfBrightness = 1.0f;
    mfGain       = 1.0f;
    mInterpolateReverb.Initialize(1.0f, 1.0f, 0.0f, CgsSound::Utils::Curve::E_LINEAR);
    meReverbState = E_REVERB_STATE_NONE;
    mReverbType.Flush(AttribSys::Enums::eReverbTypes::ReverbTypeCount);
    return true;
}

// Controller slot 0 is the enclosure control, slot 1 the physics control.
s32 ReverbEffect::GetController(s32 aiIndex)
{
    // ARTIST 0x82686460: a switch over the controller slot (unsigned range test).
    switch (aiIndex)
    {
    case 0:
        return 10;
    case 1:
        return 0;
    default:
        return -1;
    }
}

void ReverbEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    const s32 liEffectId = apController->GetEffectID();
    if (liEffectId == 0)
    {
        mpPhysicsControl =
            static_cast<const BrnSound::Vehicles::Engines::PhysicsControl*>(apController);
        return;
    }
    CGS_ASSERT(liEffectId == 10, "Unexpected control.");
    if (liEffectId == 10)
        mpEnclosureControl = static_cast<const EnclosureControl*>(apController);
}

// ---------------------------------------------------------------------------
// ReverbEffect::GetActiveReverb
//
// Very slow impact time selects the super-slow-motion preset and any other impact time
// the impact preset. In normal time the sound-enclosure regions at the car decide;
// the later region in the list wins when several are active.
// ---------------------------------------------------------------------------
AttribSys::Enums::eReverbTypes::eReverbTypes ReverbEffect::GetActiveReverb() const
{
    using namespace AttribSys::Enums::eReverbTypes;
    using BrnTrigger::GenericRegion;

    const AttribSys::Enums::eImpactTime::eImpactTime leImpactTime =
        static_cast<const BrnSound::Module::SoundLogicModule*>(mpLogicModule)
            ->GetFrameInformation().meImpactTime.GetCurrent();
    if (leImpactTime == AttribSys::Enums::eImpactTime::VSlow)
        return ReverbTypeSuperSloMo;
    if (leImpactTime != AttribSys::Enums::eImpactTime::False)
        return ReverbTypeImpactTime;

    const EntityTriggerInfo& lrTriggers =
        mpEnclosureControl->GetTriggerInfo(E_TRIGGER_POSITION_AT_ENTITY);
    eReverbTypes leReverb = ReverbTypeNone;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_TUNNEL))
        leReverb = ReverbTypeTunnel;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_OVERPASS))
        leReverb = ReverbTypeOverpass;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_BRIDGE))
        leReverb = ReverbTypeBridge;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_WAREHOUSE))
        leReverb = ReverbTypeWarehouse;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_LARGE_OVERHEAD_OBJECT))
        leReverb = ReverbTypeLargeOverheadObject;
    if (lrTriggers.IsTypeActive(GenericRegion::E_TYPE_NARROW_ALLEY))
        leReverb = ReverbTypeNarrowAlley;
    return leReverb;
}

// Initial values at 82F2CE20/82F2CE1C and 82FFB8C9; original debug variables.
f32 KF_REVERB_INTERP_TIME_MAX = 500.0f;
f32 KF_REVERB_INTERP_TIME_MIN = 100.0f;
bool KB_DEBUG_REVERB_ZONE = false;

// DWARF BrnReverbEffect.cpp:36..:38: interned names built by sub_82C62BD8 / sub_82C62C38 / sub_82C62C68 (0x83008668, 0x83008600,
// 0x830082DC); K_DefaultSendName (:40, 0x8300A6E8, sub_82C62C98) follows them in BrnEnvironmentNames.h. ReverbEffect never reads
// them (ARTIST 0x826BA590 reads GlobalReverbVoiceSpec's name arrays instead); CarStereoEffect::Attach reads K_DefaultSendName.
static const CgsSound::Playback::Name K_ParamReverbTime("ParamReverbTime");
static const CgsSound::Playback::Name K_ParamReverbSpaceSize("ParamReverbSpaceSize");
static const CgsSound::Playback::Name K_ParamReverbBrightness("ParamReverbBrightness");

// ARTIST 826D1498. The physics pointer is the full PhysicsControl; +0x128
// is mSpeedMPH.current (its UpdateParams stores it at adjusted-this+0x124).
void ReverbEffect::UpdateParams(f32 lf32TimeStep)
{
    using namespace CgsSound::Utils;
    const AttribSys::Enums::eReverbTypes::eReverbTypes leActiveReverb = GetActiveReverb();
    mReverbType.Update(leActiveReverb);
    if (mReverbType.HasChanged())
    {
        meReverbState = E_REVERB_STATE_INTERPOLATING;
        // 60.0f: ARTIST 0x82004C6C (loaded at 0x826D150C); 0.0f: 0x82001CC0.
        SlopeParams lParams(0.0f, 60.0f, KF_REVERB_INTERP_TIME_MAX, KF_REVERB_INTERP_TIME_MIN);
        Slope lSlope(lParams);
        const f32 lfInterpTime = lSlope.GetValue(mpPhysicsControl->GetPhysicsData().mSpeedMPH.GetCurrent())
                                 * mInterpolateReverb.GetValueFloat();
        mInterpolateReverb.Initialize(mInterpolateReverb.GetValueFloat(), 0.0f, lfInterpTime, Curve::E_POWER);
    }

    mInterpolateReverb.Update(lf32TimeStep);
    if (meReverbState == E_REVERB_STATE_INTERPOLATING && mInterpolateReverb.IsFinished())
    {
        BrnSound::Module::SoundLogicModule* lpLogicModule = static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_REVERBEFFECT_CPP_FILE, 226);
        const Attrib::RefSpec& lReverbParamsRefSpec = lpLogicModule->GetGlobalData().ReverbSettings(leActiveReverb);
        Attrib::Gen::reverbparams lReverbParams(lReverbParamsRefSpec);
        mfTime = lReverbParams.Time();
        mfSpaceSize = lReverbParams.SpaceSize();
        mfBrightness = lReverbParams.Brightness();
        mfGain = lReverbParams.Gain();
        mInterpolateReverb.Initialize(1.0f, 1.0f, 0.0f, Curve::E_LINEAR);
        meReverbState = E_REVERB_STATE_NONE;
    }

    if (KB_DEBUG_REVERB_ZONE)
    {
        BrnSound::Module::SoundLogicModule* lpLogicModule = static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule);
        CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", BRN_REVERBEFFECT_CPP_FILE, 253);
        const Attrib::RefSpec& lReverbParamsRefSpec = lpLogicModule->GetGlobalData().ReverbSettings(mReverbType.GetCurrent());
        Attrib::Gen::reverbparams lReverbParams(lReverbParamsRefSpec);
        mfTime = lReverbParams.Time();
        mfSpaceSize = lReverbParams.SpaceSize();
        mfBrightness = lReverbParams.Brightness();
        mfGain = lReverbParams.Gain();
        BrnSound::Debug::DebugComponent::mLogCombined << "[Time]: " << mfTime << "[Space]: " << mfSpaceSize
            << "[Bright]: " << mfBrightness << "[Gain]: " << mfGain << "\n";
        char lacBuffer[32];
        CgsCore::SPrintf(lacBuffer, sizeof(lacBuffer), "%s", AttribSys::Enums::eReverbTypes::gaNames[mReverbType.GetCurrent()]);
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender& lDebugRender = lDebugInterface.Get2dRender();
        // 900.0f / 50.0f / 40.0f: ARTIST 0x8200D5F8 / 0x820AA504 / 0x82004D0C (loaded at 0x826D17EC / 0x826D1804 / 0x826D1818).
        lDebugRender.Draw2DText(lacBuffer, rw::math::vpu::Vector2(900.0f, 50.0f), 40.0f, rw::RGBA(160, 255, 0, 255));
    }
}

// ARTIST 826BA590: every frame sends the preset's three parameters and the
// interpolated wet gain to the live global reverb voice (id 2).
void ReverbEffect::ProcessUpdate()
{
    CgsSound::Logic::Voice& lReverbVoice =
        static_cast<BrnSound::Module::SoundLogicModule*>(mpLogicModule)->GetGlobalReverbVoice();
    // The names are GlobalReverbVoiceSpec's parameter array (0x82FFBEC0) and send array (0x83008450).
    lReverbVoice.SetParameter(0, mfTime, ParameterIndexes::GlobalReverbVoiceSpec::gaGlobalReverbVoiceSpecParameterNames[0]);
    lReverbVoice.SetParameter(1, mfSpaceSize, ParameterIndexes::GlobalReverbVoiceSpec::gaGlobalReverbVoiceSpecParameterNames[1]);
    lReverbVoice.SetParameter(2, mfBrightness, ParameterIndexes::GlobalReverbVoiceSpec::gaGlobalReverbVoiceSpecParameterNames[2]);
    const f32 lfVolume = GetRWACMixerOutputValue(0, Nicotine::DMixIO::DMX_VOL);
    lReverbVoice.SetGain(0, mInterpolateReverb.GetValueFloat() * mfGain * lfVolume,
                         SendIndexes::GlobalReverbVoiceSpec::gaGlobalReverbVoiceSpecSendNames[0]);
}

// ---------------------------------------------------------------------------
// ~ReverbEffect  @ 0x826BA4E8  (anchor for the X360 `vector deleting destructor').
// This X360 body is store-for-store identical to the committed BrnEffectObject dtor
// @ 0x826AF4C8 -- the same dual-vptr settle + the same attach/detach/resources-ready
// clears. In reconstructed C++ that dual-base settle and the deleting-destructor thunk
// are compiler-synthesised from the virtual dtor declared in the header, so the leaf
// body is empty. The (a2 & 1) allocator-free tail is left to the host toolchain.
// ---------------------------------------------------------------------------
// (~ReverbEffect is implicit: see the header.)

} // namespace Environment
} // namespace Vehicles
} // namespace BrnSound

#undef BRN_REVERBEFFECT_CPP_FILE
