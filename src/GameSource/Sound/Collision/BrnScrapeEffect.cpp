#include "GameSource/Sound/Collision/BrnScrapeEffect.h"
#include "GameSource/Sound/BrnAutoGenAemsParameterIndexes.h"
#include "GameSource/Sound/BrnAutoGenAemsSendIndexes.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"
#include "GameShared/GameClasses/Sound/Logic/CgsSoundLogicModule.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameSource/Sound/Collision/BrnCollisionControl.h"
#include "GameSource/Sound/Collision/BrnCollisionEffect.h"
#include "GameSource/Sound/Collision/BrnCollisionState.h"
#include "GameSource/Sound/Collision/BrnCollisionStateManager.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/BrnEntityTypes.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [DIAG] gpDebugPrint

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST compiled this file through the GameSource unity file; its asserts carry this path.
#define BRN_SCRAPEEFFECT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Collision/BrnScrapeEffect.cpp"

// =============================================================================
// BrnSound::Logic::Collision::ScrapeEffect -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnScrapeEffect.h for the class
// shape (DWARF: BrnScrapeEffect.h/.cpp) and the X360-32-bit-vs-host-64-bit offset note.
//
// This TU SHIPS the scalar deleting destructor @ 0x826E8A28 (its ~ScrapeEffect anchor).
//
// MapScrapeToMaterial @ 0x8269EC18 is verified store-for-store (both prior blockers
// resolved: CgsEntityId.h is 8/14/10; RootInputBuffer::GetPlayerActiveRaceCarIndex is
// committed) and its DWARF signature (private `u8 ... const`) is declared in the header.
// The BODY is left PARTIAL/deferred here for one reason only: a faithful body must call
// SoundLogicModule::GetBrnInputStructure(), which drags in the StateManager RTTI subtree
// (CgsEnvironment.h -> CgsStateManager.h), while ScrapeEffect's own base pulls the effect
// RTTI subtree (BrnEffectObject.h -> CgsEffectBase.h). Those two subtrees each define an
// INCOMPATIBLE CgsSound::Logic::ClassTypeInfo<T> (Variant A `typeName/baseTypeInfo` with
// ctor vs Variant B `mpcTypeName/mpfnCreateObject` aggregate), so co-including them in one
// TU is a pre-existing C2953 ODR fork. Unblocking cleanly needs a tree-wide ClassTypeInfo
// unification (out of this wave's scope), NOT an offset-hack/fabrication -- so per HARD
// RULE 6 the body stays deferred (declared-only) until that reconciliation lands.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

u32 KI_SPEW_SCRAPE_INFO = 0; // ARTIST 0x82FFB8E8
u32 KI_DRAW_SCRAPES = 0;    // 0x82FFB8EC

namespace
{
const u8  KI_MATERIAL_AI = 1;                     // DWARF cpp:35 const uint8_t (MapScrapeToMaterial's buckets)
const u8  KI_MATERIAL_TRAFFIC = 2;                // cpp:36
}

// DWARF BrnScrapeEffect.cpp:32..43 -- the scrape voice's start delay and intensity shaping: plain
// (non-const) float32_t tunables, which is why ARTIST holds them in writable .data and loads each
// one from memory (values read from the image, in declaration order). DWARF gives the first external
// linkage and the four after it internal linkage.
f32 KF_TIME_DELAY_BEFORE_SCRAPES = 0.15f;         // cpp:32, 0x82F2CED8 = 0x3E19999A
static f32 KF_AEMS_FRICTION_SCALE_UP = 250.0f;    // cpp:39, 0x82F2CEDC = 0x437A0000
static f32 KF_RAMP_DOWN_TIME = 0.25f;             // cpp:40, 0x82F2CEE0 = 0x3E800000
static f32 KF_AI_SCALING_UP = 10.0f;              // cpp:42, 0x82F2CEE4 = 0x41200000
static f32 KF_WORLD_SCALING_UP = 2.5f;            // cpp:43, 0x82F2CEE8 = 0x40200000

ScrapeEffect::ScrapeEffect()
    : BrnSound::Logic::BrnEffectObject()
    , mpCollision3DControl(0)
    , mpCollisionControl(0)
    , mScrapeVoice()
{
    // ARTIST 0x826D3608..0x826D3698 writes only the two control pointers (+0x5C / +0x60) besides the base and the
    // VoiceWrapper call: the scrape parameters and mbPlaying are set when a scrape starts.
}

// ---------------------------------------------------------------------------
// ~ScrapeEffect  (the out-of-line anchor the scalar deleting destructor @ 0x826E8A28
// forwards to).
//
//   0x826E8A44  bl   ScrapeEffect::~ScrapeEffect()   ; real virtual dtor body
//   0x826E8A48  if (a2 & 1) { free via off_82FFB954 (slot +0x14) }
//   0x826E8A90  return this
//
// Same shape as the committed Brn3DEffectControl / Passby3DControl scalar deleting
// destructors: the compiler-emitted wrapper calls the real virtual destructor and then
// conditionally frees the object through the global sound allocator (off_82FFB954) when
// bit0 of the second arg is set. The real member teardown (mScrapeVoice + base settle)
// is produced by the inherited BrnEffectObject base chain + the embedded VoiceWrapper
// member dtor (BY NAME), so this anchor body is empty; the host toolchain re-synthesises
// the deleting-destructor thunk from this virtual destructor + operator delete. The raw
// allocator vtable call is NOT reproduced and no allocator is fabricated.
// ---------------------------------------------------------------------------
ScrapeEffect::~ScrapeEffect()
{
}

CgsSound::Logic::EffectObject* ScrapeEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) ScrapeEffect();
    else
        return new (sTypeInfo.typeName, true) ScrapeEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
ScrapeEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>*
ScrapeEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2F93C: {0x50010, "ScrapeEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> ScrapeEffect::sTypeInfo(
    0x50010, "ScrapeEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &ScrapeEffect::CreateObject);

const char* ScrapeEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}

s32 ScrapeEffect::GetController(s32 aiIndex)
{
    // ARTIST 0x826885C0: a switch over the controller slot (unsigned range test).
    switch (aiIndex)
    {
    case 0:
        return 0;
    case 1:
        return 1;
    default:
        return -1;
    }
}

void ScrapeEffect::AttachController(CgsSound::Logic::EffectBase* apController)
{
    // ARTIST 0x826885E8: no null test; a switch whose default streams the controller id.
    switch (apController->GetEffectID())
    {
    case 0:
        mpCollisionControl = static_cast<CollisionControl*>(apController);
        break;
    case 1:
        mpCollision3DControl = static_cast<Collision3DControl*>(apController);
        break;
    default:
        CGS_FAIL_STREAM_AT("Cound't attach controller " << apController->GetId(),
                             BRN_SCRAPEEFFECT_CPP_FILE, 139);
        break;
    }
}

bool ScrapeEffect::Attach()
{
    CgsSound::Logic::EffectBase::Attach();
    mbPlaying = false;
    return true;
}

f32 ScrapeEffect::GetPitch() const
{
    return const_cast<ScrapeEffect*>(this)->GetMixerOutputValue(
        1, Nicotine::DMixIO::DMX_PITCH);
}

// ARTIST 0x826886C0 (152 B, DWARF cpp:427): the volume the mixer holds for the scraping material -- the dynamic mixer's
// output 3 against a car (KI_MATERIAL_AI), 4 against traffic (KI_MATERIAL_TRAFFIC), 2 against the world. The
// material is miParam_AEMS_material_b (the byte at +0x54, the member after material_a at +0x50); the three outputs are
// the literals the calls load (li r4,3 at 0x826886E8; li r4,4 / li r4,2 at 0x82688738 / 0x82688740), and the call
// itself is EffectBase::GetMixerOutputValue (0x82680720), inlined for the first read and called for the others.
f32 ScrapeEffect::GetGain() const
{
    if (miParam_AEMS_material_b == KI_MATERIAL_AI)
        return GetMixerOutputValue(3, Nicotine::DMixIO::DMX_VOL);
    if (miParam_AEMS_material_b == KI_MATERIAL_TRAFFIC)
        return GetMixerOutputValue(4, Nicotine::DMixIO::DMX_VOL);
    return GetMixerOutputValue(2, Nicotine::DMixIO::DMX_VOL);
}

// ---------------------------------------------------------------------------
// ScrapeEffect::GetIntensity(CollisionState*, const ScrapeInfo&)  @ 0x826BD620  (DWARF cpp:360)
//
// How hard the scrape grinds, from the two sides' RELATIVE VELOCITY (refreshed every frame by
// CollisionStateManager::UpdateScrapeHistory), not the contact impulse:
//   |mRelativeVelocity| (vmsum3fp128 + the rsqrte refinement; a zero length stays 0, vsel)
//     * KF_AEMS_FRICTION_SCALE_UP
//     * KF_AI_SCALING_UP against a car or traffic (material_b 1 or 2: `addi -1 ; cmplwi 1 ; bgt`),
//       else KF_WORLD_SCALING_UP outside a fatality (the collision manager's meFatality == E_FATAL_OFF,
//       `lwz 0x24(state) ; lwzx +0x81E0`), else 1
//     * (1 - min(age, KF_RAMP_DOWN_TIME) / KF_RAMP_DOWN_TIME), age = now - the scrape's stamp (`fsel`:
//       a NaN age takes KF_RAMP_DOWN_TIME, i.e. 0).
// "now" is the collision manager's clock (`lfs 4(mgr)`); StateManager::UpdateParams stamps it into
// every state (mfCurTime) right before the state -- and so this effect -- updates, and the base's
// GetCurTime() accessor (DWARF CgsStateManager.h:229) is not in this tree, so the state's copy is read.
// The PC returned the contact impulse (mfIntensity).
// ---------------------------------------------------------------------------
f32 ScrapeEffect::GetIntensity(CollisionState* apState, const ScrapeInfo& arScrapeInfo)
{
    const Vector3& lrVelocity = arScrapeInfo.mRelativeVelocity;
    f32 lfIntensity = std::sqrt(lrVelocity.mV.x * lrVelocity.mV.x + lrVelocity.mV.y * lrVelocity.mV.y +
                                lrVelocity.mV.z * lrVelocity.mV.z) * KF_AEMS_FRICTION_SCALE_UP;
    const CollisionStateManager* lpManager =
        static_cast<const CollisionStateManager*>(apState->GetStateManager());
    if (miParam_AEMS_material_b == KI_MATERIAL_AI || miParam_AEMS_material_b == KI_MATERIAL_TRAFFIC)
        lfIntensity = KF_AI_SCALING_UP * lfIntensity;
    else if (lpManager->GetFrameInformation().meFatality.GetCurrent() == E_FATAL_OFF)
        lfIntensity = KF_WORLD_SCALING_UP * lfIntensity;
    const f32 lfAge = apState->GetCurTime() - arScrapeInfo.mfTimeStamp;
    const f32 lfRamp = (KF_RAMP_DOWN_TIME - lfAge >= 0.0f) ? lfAge : KF_RAMP_DOWN_TIME;
    return (1.0f - lfRamp / KF_RAMP_DOWN_TIME) * lfIntensity;
}

u8 ScrapeEffect::MapScrapeToMaterial(const ScrapeInfo& arScrapeInfo) const
{
    // DWARF BrnScrapeEffect.cpp:167 leIndex / :170 leA. ARTIST 0x8269EC34..0x8269EC64: the input-buffer accessor's own assert
    // (line 0x1B0) is the only null test, and the player index is compared as a signed int against each entity's index.
    const BrnSound::Module::Io::LogicInputBuffer* lpInput =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
            ->GetBrnInputStructure();
    const ::EActiveRaceCarIndex leIndex =
        lpInput->GetPlayerActiveRaceCarIndex();
    const CgsSceneManager::EntityId lEntityA(static_cast<u32>(arScrapeInfo.mEntityIdA));
    const CgsSceneManager::EntityId lEntityB(static_cast<u32>(arScrapeInfo.mEntityIdB));

    // DWARF BrnScrapeEffect.cpp:170 leA / :171 leB / :173 leScrapeMaterial (all BrnWorld::EEntityTypeID, an int enum): the
    // owners are compared as signed ints (cmpwi at 0x8269EC7C / 0x8269EC98).
    const BrnWorld::EEntityTypeID leA = static_cast<BrnWorld::EEntityTypeID>(lEntityA.GetOwner());
    const BrnWorld::EEntityTypeID leB = static_cast<BrnWorld::EEntityTypeID>(lEntityB.GetOwner());
    BrnWorld::EEntityTypeID leScrapeMaterial = BrnWorld::E_ENTITYTYPE_WORLD;
    if (leA == BrnWorld::E_ENTITYTYPE_RACECAR && leIndex == static_cast<s32>(lEntityA.GetEntityIndex()))
        leScrapeMaterial = leB;
    else if (leB == BrnWorld::E_ENTITYTYPE_RACECAR && leIndex == static_cast<s32>(lEntityB.GetEntityIndex()))
        leScrapeMaterial = leA;

    switch (leScrapeMaterial)
    {
    case 0:
        return 0;
    case 1:
        return 1;
    case 2:
        return 2;
    default:
        return 0;
    }
}

// ---------------------------------------------------------------------------
// ScrapeEffect::UpdateParams(f32)  @ 0x826F8578  (DWARF cpp:228)
//
//   mScrapeVoice.Update(); lpState = mpCollisionControl's state (asserted, cpp:237)
//   pitch = GetPitch() (the mixer's pitch output), volume = GetGain()
//   lifetime SCRAPE:
//     is_Crashing = the control's scrape is crashing ? 32767 : 0
//     not playing and the state attached more than KF_TIME_DELAY_BEFORE_SCRAPES ago
//       (`lfs 0x140 ; fadds ; fcmpu 0x4C ; bge` -- a NaN clock never starts it):
//         create + play the AEMS_ScrapeGranulator voice on the manager's scrape bank; volume 32767,
//         friction / normal / time 0, pitch 4095 (flt_820B7990), material_a 0, material_b =
//         MapScrapeToMaterial; playing; start stamp = now
//     otherwise (playing, or still inside the delay):
//         friction_stress = GetIntensity clamped to [0, 32767] (`fsel` twice: a NaN intensity
//         gives 32767), time_scraping = now - start stamp; normal_stress and material_a keep what
//         the start set (0)
//   lifetime just left SCRAPE: stop the voice, friction / normal / time 0
// The PC started the voice as soon as the clock passed the attach time, and while playing wrote
// friction = 32767 - intensity (inverted), normal = intensity and material_a = the orientation.
// The tail (0x826F8A3C..0x826F8A6C) configures the 3D control's original debug
// renderer (mbEnable = KI_DRAW_SCRAPES != 0; mfYOffset = 2.0).
// ---------------------------------------------------------------------------
void ScrapeEffect::UpdateParams(f32 /*lf32TimeStep*/)
{
    mScrapeVoice.Update();                                                              // cpp:234
    CollisionState* lpCollisionState = mpCollisionControl->GetCollisionState();         // cpp:236
    CGS_ASSERT_AT(lpCollisionState != 0, "lpCollisionState", BRN_SCRAPEEFFECT_CPP_FILE, 237);
    CgsSound::Utils::DataPoint<CollisionState::ELifetime> leLifeTime = lpCollisionState->GetLifetime();   // cpp:239

    mfParam_AEMS_pitch = GetPitch();
    mfParam_AEMS_volume = GetGain();

    if (leLifeTime.GetCurrent() == CollisionState::E_SCRAPE)                            // cpp:244
    {
        const CgsSound::Utils::DataPoint<ScrapeInfo>& lScrapeInfo = mpCollisionControl->GetScrapeInfo();  // cpp:248
        mfParam_AEMS_is_Crashing = lScrapeInfo.GetCurrent().mbCrashing ? 32767.0f : 0.0f;
        if (!mbPlaying &&                                                               // cpp:252
            lpCollisionState->GetTimeWeAttached() + KF_TIME_DELAY_BEFORE_SCRAPES < lpCollisionState->GetCurTime())
        {
            CollisionStateManager* lpStateManager = lpCollisionState->GetCollisionStateManager();   // cpp:256

            CgsSound::Logic::VoiceWrapper::CreateParams lParams;                        // cpp:258
            lParams.mpLogicModule = GetLogicModule();
            lParams.mFactoryName = CgsSound::Playback::AemsFactory::SK_NAME.GetValue();
            lParams.mVoiceSpecName = CgsSound::Playback::Name("AEMS_ScrapeGranulator").GetValue();
            lParams.mpContent = &lpStateManager->GetScrapeAemsBank();
            lParams.mContentSpecName = 0;
            lParams.mSlotName = CgsSound::Playback::Name("AEMS_Slot").GetValue();
            lParams.mSendName = CgsSound::Playback::Name("Send01").GetValue();
            lParams.mSubMixVoiceID = 1;
            lParams.miSendIndex = 0;
            mScrapeVoice.Create(lParams);                                               // cpp:273
            mScrapeVoice.Play(0);                                                       // cpp:274

            mfParam_AEMS_pitch = 4095.0f;
            mfParam_AEMS_volume = 32767.0f;
            mfParam_AEMS_friction_stress = 0.0f;
            mfParam_AEMS_normal_stress = 0.0f;
            mfParam_AEMS_time_scraping = 0.0f;
            mfParam_AEMS_material_a = 0.0f;
            miParam_AEMS_material_b = MapScrapeToMaterial(lScrapeInfo.GetCurrent());    // cpp:284
            if (KI_SPEW_SCRAPE_INFO)                                                    // cpp:289
                BrnSound::Debug::DebugComponent::mLogCombined << "[SCRAPE]" << "[" << GetInstanceId() << "]:" << "Start " << "\n";
            mfScrapeStartTimeStamp = lpCollisionState->GetCurTime();                    // cpp:291
            mbPlaying = true;
        }
        else
        {
            mfParam_AEMS_friction_stress = GetIntensity(lpCollisionState, lScrapeInfo.GetCurrent());
            mfParam_AEMS_friction_stress = rw::math::fpu::Clamp(mfParam_AEMS_friction_stress, 0.0f, 32767.0f);
            mfParam_AEMS_time_scraping = lpCollisionState->GetCurTime() - mfScrapeStartTimeStamp;   // cpp:308
            if (KI_SPEW_SCRAPE_INFO)                                                    // cpp:310
                BrnSound::Debug::DebugComponent::mLogCombined << "[SCRAPE]" << "[" << GetInstanceId() << "]:"
                    << "pitch: " << mfParam_AEMS_pitch << "\t"
                    << "volume: " << mfParam_AEMS_volume << "\t"
                    << "friction_stress: " << mfParam_AEMS_friction_stress << "\t"
                    << "normal_stress: " << mfParam_AEMS_normal_stress << "\t"
                    << "time_scraping: " << mfParam_AEMS_time_scraping << "\t"
                    << "material_a: " << mfParam_AEMS_material_a << "\t"
                    << "matrial_b: " << miParam_AEMS_material_b << "\t"
                    << "is_Crashing: " << mfParam_AEMS_is_Crashing << "\t"
                    << "\n";
        }
    }
    else if (leLifeTime.HasChangedFrom(CollisionState::E_SCRAPE))
    {
        if (KI_SPEW_SCRAPE_INFO)                                                        // cpp:327
            BrnSound::Debug::DebugComponent::mLogCombined << "[SCRAPE]" << "[" << GetInstanceId() << "]:" << "Stop." << "\n";
        mScrapeVoice.Stop();                                                            // cpp:329
        mfParam_AEMS_friction_stress = 0.0f;
        mfParam_AEMS_normal_stress = 0.0f;
        mfParam_AEMS_time_scraping = 0.0f;
    }

    if (mpCollision3DControl)                                                           // cpp:337
    {
        mpCollision3DControl->mDebugRenderingMessageData.mbEnable = KI_DRAW_SCRAPES != 0;
        mpCollision3DControl->mDebugRenderingMessageData.mfYOffset = 2.0f;
    }
}

// ---------------------------------------------------------------------------
// ScrapeEffect::ProcessUpdate()  @ 0x826BD6F8  (DWARF cpp:470)
//
// While the voice is live (`lwz 0x38(voice) ; cmplwi ; beq` before each call) the nine AEMS
// parameters and the send gain go to it; the mixer input 0 takes friction_stress EVERY frame
// (`fctiwz` + SetMixerInputValue, 0x826BD900..0x826BD91C, after the last voice test) -- the PC
// returned before it whenever no voice was live, so the mixer kept a stale friction.
// ---------------------------------------------------------------------------
void ScrapeEffect::ProcessUpdate()
{
    using namespace BrnSound::ParameterIndexes::AEMS_ScrapeGranulator;
    using namespace BrnSound::SendIndexes::AEMS_ScrapeGranulator;
    mScrapeVoice.SetParameter(0, mfParam_AEMS_pitch, gaAEMS_ScrapeGranulatorParameterNames[0]);
    mScrapeVoice.SetParameter(1, mfParam_AEMS_volume, gaAEMS_ScrapeGranulatorParameterNames[1]);
    mScrapeVoice.SetParameter(2, mfParam_AEMS_friction_stress, gaAEMS_ScrapeGranulatorParameterNames[2]);
    mScrapeVoice.SetParameter(3, mfParam_AEMS_normal_stress, gaAEMS_ScrapeGranulatorParameterNames[3]);
    mScrapeVoice.SetParameter(4, mfParam_AEMS_time_scraping, gaAEMS_ScrapeGranulatorParameterNames[4]);
    mScrapeVoice.SetParameter(5, mfParam_AEMS_material_a, gaAEMS_ScrapeGranulatorParameterNames[5]);
    mScrapeVoice.SetParameter(8, GetMixerOutputValue(0, Nicotine::DMixIO::DMX_AZIM),
                              gaAEMS_ScrapeGranulatorParameterNames[8]);
    int32_t liScrapeMaterial = miParam_AEMS_material_b;
    if (liScrapeMaterial == 2)
        liScrapeMaterial = 1;
    mScrapeVoice.SetParameter(6, static_cast<f32>(liScrapeMaterial), gaAEMS_ScrapeGranulatorParameterNames[6]);
    mScrapeVoice.SetParameter(7, mfParam_AEMS_is_Crashing, gaAEMS_ScrapeGranulatorParameterNames[7]);
    mScrapeVoice.SetGain(0, 1.0f, gaAEMS_ScrapeGranulatorSendNames[0]);
    SetMixerInputValue(0, static_cast<s32>(mfParam_AEMS_friction_stress));
}

// @0x826F8A80 (cpp:544).
bool ScrapeEffect::Detach()
{
    if (mScrapeVoice.IsPlaying())                                                       // :546
    {
        if (KI_SPEW_SCRAPE_INFO)                                                        // :548
            BrnSound::Debug::DebugComponent::mLogCombined << "[SCRAPE]" << "[" << GetInstanceId() << "]:" << "Stop, Release, Detach." << "\n";
    }
    mScrapeVoice.Stop();                                                                // :551
    mScrapeVoice.Release();                                                             // :552
    return BrnSound::Logic::BrnEffectObject::Detach();
}


} // namespace Collision
} // namespace Logic
} // namespace BrnSound
