#include "GameSource/Sound/Global/BrnHUDEffect.h"
#include "GameSource/Sound/BrnAutoGenDefaultEntitesParameterIndexes.h"   // SplicerVoiceSpec parameter names (0x8300832C)
#include "GameSource/Sound/BrnAutoGenDefaultEntitesSendIndexes.h"   // SplicerVoiceSpec send name (0x8300866C)
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/Core/CgsID.h"
// ---- the game-mode HUD audio lane's callees (2026-09-16) -------------------
#include "GameSource/AttribSys/Generated/classes/sampletags.h"   // FirstIndices/LastIndices/Volumes
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"   // CgsSound::Utils::IntClamp
#include "GameSource/Director/Camera/BrnCameraState.h"          // CameraState::E_FLAG_TAKEDOWN_CAMERA
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"              // CGS_ASSERT
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"         // CgsSound::Io::Message / MessageHeader
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"        // State -> StateManager walk
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"    // Name::MakeHash / PlayerVoice slot names
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h" // K_DefaultSendName
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameSource/Sound/Global/BrnGlobalStateManager.h"      // GetPresentationSpliceBank
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Streaming/BrnStreamingStateManager.h"
#include "GameSource/GameState/BrnGameStateSharedIO.h" // EGameModeType values (12/14/17 gate)
#include "rw/math/vpu/vector3_operation.h"   // rw::math::vpu::Dot + operator-(Vec,Vec) + operator*(Vec,float)
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::IsZero (UpdateShowtime)
#include <xboxmath.h>                         // native XMVectorCos/XMVectorReplicate initializer
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#define CGS_ARTIST_BRNHUDEFFECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Global/BrnHUDEffect.cpp"
// =============================================================================
// BrnSound::Logic::HUDEffect::GameModeData -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnHUDEffect.h for the layout
// rationale and the X360-32-bit-vs-host-64-bit offset note.
//
// This TU's recon'd function set is exactly two entries:
//   GameModeData::GameModeData (Construct)  @ 0x826AFE88
//   GameModeData::Reset                     @ 0x826977D8
//
// dep_flags: none un-homed for THIS TU. Every member written is modelled BY NAME
// in the owning header (the Average<10,f32> / DataPoint<T> generics live in the
// committed CgsSoundUtils home).
// =============================================================================

namespace BrnSound
{
namespace Logic
{
static bool KB_HUD_SPEW_MESSAGES = false; // ARTIST82FFB8D0, DecFIGS BrnHUDEffect.cpp:27

// The two startup-computed slipstream constants precede HUDEffect::sTypeInfo in ARTIST's table (0x82CD1FEC / 0x82CD1FF0, then
// the descriptor's thunk 0x82CD1FF4), so they are defined ahead of it.
// Runtime-initialised module globals mirroring the X360 .data slots
// HUDEffect::GetSlipstreamAmount reads (the shared 0.0/1.0 singletons are in the
// 0x8200_xxxx rodata range; these two live in the 0x8300_xxxx MUTABLE data segment,
// so they are runtime-initialised FILE-SCOPE GLOBALS, not function-local constants):
//   * flt_830060C0 is written by sub_82C62DB8 as XMVectorCos(0.346f); raw literal
//     0x8209D74C is 0x3EB126E9 and the native XMVectorCos result is 0x3F70D421.
//   * CRT thunk 0x82C62E08 computes flt_830083E4 as
//     1.0f / (1.0f - gfSlipstreamConeCos), then stores it in the mutable data slot.
static f32 gfSlipstreamConeCos = XMVectorCos(XMVectorReplicate(0.346f)).x; // flt_830060C0
static f32 gfSlipstreamScale   = 1.0f / (1.0f - gfSlipstreamConeCos); // flt_830083E4

CgsSound::Logic::EffectObject* HUDEffect::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) HUDEffect();
    else
        return new (sTypeInfo.typeName, true) HUDEffect();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* HUDEffect::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject>* HUDEffect::GetTypeInfo() const
{
    return &sTypeInfo;
}

// ARTIST 0x82F2F88C: {0x10, "HUDEffect", BrnEffectObject, CreateObject}, registered by
// its startup thunk through ClassTypeInfo<EffectObject>::AddToClassTypeInfoArray.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::EffectObject> HUDEffect::sTypeInfo(
    0x10, "HUDEffect", &BrnSound::Logic::BrnEffectObject::sTypeInfo, &HUDEffect::CreateObject);

const char* HUDEffect::GetTypeName() const
{
    return sTypeInfo.typeName;
}


// ---------------------------------------------------------------------------
// HUDEffect::GameModeData::GameModeData  @ 0x826AFE88  (DWARF BrnHUDEffect.h:290..:327 lists Construct() and
// Reset() only: no constructor body, and Construct's call list is empty)
//
// ARTIST's 108 B body is the members' own constructors run once, in declaration order, and nothing else:
//   Average<10,f32>::Average   the 10 `stfsx f0` stores of a byte loop, the average (+0x2C), the next point (+0x28)
//   DataPoint<f32>()           mEventTimeRemaining +0x30/+0x34, mEventBoostAmount +0x38/+0x3C
//   DataPoint<s32>()           +0x44..+0x58 (stunt score, combo multiplier, result score)
//   DataPoint<f32>()           +0x5C..+0x68 (showtime score, boost delta)
// It writes neither +0x40 (mfTimeSinceScoreTick) nor +0x6C (mbTimeExtended): those are Reset's job. A second copy of
// the zeroing in a constructor body (the former explicit Flush calls) doubled the function to 200 B.
// ---------------------------------------------------------------------------
HUDEffect::GameModeData::GameModeData()
{
}

// ---------------------------------------------------------------------------
// HUDEffect::GameModeData::Reset  @ 0x826977D8
//
//   *(this+44) = 0.0;                       ; mEventScoreDelta.mfAverage
//   do { *(4*v1 + this) = 0.0; } while (v1 < 10);  ; maPoints
//   *(this+40) = 0;                          ; muNextPoint
//   *(this+48..60) = 0.0;                    ; time-remaining / boost DPs
//   *(this+64) = 0.0;                        ; mfTimeSinceScoreTick
//   *(this+68) = 0; *(this+72) = 0;          ; mStuntScore
//   *(this+76) = 1; *(this+80) = 1;          ; mStuntComboMultiplier = 1 (cur+prev)
//   *(this+84) = 0; *(this+88) = 0;          ; mStuntResultScore
//   *(this+92..104) = 0.0;                   ; showtime DPs
//   *(this+108) = 1;                         ; mbTimeExtended = true
//
// Reset differs from Construct: it ALSO clears mfTimeSinceScoreTick (+64), defaults
// the stunt combo multiplier to 1 (both current and previous words), and sets
// mbTimeExtended true.
// ---------------------------------------------------------------------------
void HUDEffect::GameModeData::Reset()
{
    mEventScoreDelta.mfAverage = 0.0f;
    // ARTIST 0x826977EC..0x82697800: the counter is a byte (`addi ; clrlwi r11,r9,24 ; cmplwi 10`) and each
    // slot is a float store (`stfsx f0`), not the integer-zero count loop a u32 counter turns into.
    for (u8 lu = 0; lu < 10u; ++lu)
    {
        mEventScoreDelta.maPoints[lu] = 0.0f;
    }
    mEventScoreDelta.muNextPoint = 0;

    mEventTimeRemaining.Flush(0.0f);   // +48,+52
    mEventBoostAmount.Flush(0.0f);     // +56,+60

    mfTimeSinceScoreTick = 0.0f;       // +64

    mStuntScore.Flush(0);              // +68,+72
    mStuntComboMultiplier.Flush(1);    // +76,+80  (combo defaults to 1)
    mStuntResultScore.Flush(0);        // +84,+88

    mShowtimeScore.Flush(0.0f);        // +92,+96
    mShowtimeBoostDelta.Flush(0.0f);   // +100,+104

    mbTimeExtended = true;             // +108
}

// =============================================================================
// BrnSound::Logic::HUDEffect -- the enclosing effect leaf (grown surface).
// =============================================================================

// DWARF BrnHUDEffect.cpp:30 `const float32_t KF_RE_TRIGGER_TIME` (0.5); ARTIST 0x820AA538.
static const f32 KF_RE_TRIGGER_TIME = 0.5f;

// PROVISIONAL NAMES: no DWARF/PS3/SDK name found (GetSlipstreamAmount is X360-only); ARTIST
// 0x82686BA8 loads both from one anchor (`addi r11,r11,-0x5ac0; lfs f0,-4(r11); lfs f13,0(r11)`),
// so they are adjacent named .rdata consts: 25.0 at 0x820AA53C, 1/15 (0x3D888889) at 0x820AA540.
static const f32 KF_SLIPSTREAM_SPEED_FACTOR_START = 25.0f;
static const f32 KF_SLIPSTREAM_SPEED_FACTOR_SCALE = 1.0f / 15.0f;
// PROVISIONAL NAME: ARTIST's block holds one more 2.0 here, before BrnMusicEffect.cpp's KF_MUSIC_FADE_TIME (0x820AA548). Nothing reads
// it and neither DWARF nor the PS3 build has it; an unread word stays in the block only when the constant is external.
extern const f32 KF_UNREAD_820AA544 = 2.0f;

// @ 0x826E1940 (DWARF BrnHUDEffect.h:403).
HUDEffect::HUDEffect()
{
    s32 liIndex;   // :406
    for (liIndex = 0; liIndex < E_NUM_GAME_MODE_VOICES; ++liIndex)
    {
        maGameModeVoices[liIndex].Construct();
    }
    for (liIndex = 0; liIndex < E_NUM_VOICES; ++liIndex)
    {
        mau8MixerOutputs[liIndex] = 3;
        mau8ChokeGroups[liIndex]  = 0;
    }
    for (liIndex = 0; liIndex < KI_MAX_MAPPINGS; ++liIndex)
    {
        mau8RoundRobins[liIndex] = 0;
    }
    mGameModeData.Construct();
    mfTimeSinceLastTrigger  = 0.0f;
    mLastReceivedHudMessage = 0;
    muRoundRobin            = 0;
    mMusicStream.Construct();
}

// ---------------------------------------------------------------------------
// ~HUDEffect  (the out-of-line anchor the vector deleting destructor @ 0x826E1E00 and
// its adjustor{4} @ 0x826E1BC0 forward to). Both are MSVC compiler-synthesised thunks
// over this virtual destructor: the vector deleting destructor calls this leaf dtor then
// conditionally frees via the global sound MemBase allocator (off_82FFB954, slot +0x14),
// and the adjustor{4} recovers the primary `this` from the +4 IResourceRequester
// sub-object pointer. The observable member teardown lives in the inherited BrnEffectObject
// base chain (this slice defers the un-homed leaf members), so this anchor body is empty;
// the host toolchain re-synthesises both thunks from this class's dual base + virtual
// dtor. No fabricated allocator is added.
// ---------------------------------------------------------------------------
HUDEffect::~HUDEffect()
{
}

// ---------------------------------------------------------------------------
// HUDEffect::GetSlipstreamAmount  @ 0x82686BA8
//
// Slipstream-audio proximity/alignment weight. `this` (r3) is unused; the three
// Vector3 args arrive in vector registers v1/v2/v3:
//   v1 = player position, v2 = predicted front-car position,
//   v3 = negated normalized front-car direction (caller vxor128 sign-flip).
//
// ASM (0x82686BA8-0x82686C5C), store-for-store:
//   relPos  = v1 - v2                                     ; vsubfp
//   distSq  = Dot3(relPos, relPos)                         ; vmsum3fp128
//   projRaw = Dot3(v3, relPos)                             ; vmsum3fp128
//   invDist = reciprocal-root(distSq)                      ; vrsqrtefp + 1 NR step
//   t1 = 1.0 - (projRaw - 25.0) * (1/15), saturate01       ; two fsel
//   unitRelPos = relPos * invDist                          ; normalize
//   projNorm   = Dot3(unitRelPos, v3)                      ; vmsum3fp128
//   t2 = saturate01(projNorm - gfSlipstreamConeCos)        ; two fsel
//   return (t2 * gfSlipstreamScale) * t1
//
// The relative-position normalization uses the named NormalizeFast helper, whose
// one reciprocal-root refinement matches this ARTIST body's vrsqrtefp + NR step.
// FLAG (fsel-faithful clamps): both saturate pairs reproduce the PPC
//   `fsel(a,b,c) == (a >= 0.0f) ? b : c` sense exactly (NOT std::clamp).
// These are runtime-initialised file-scope globals, not rodata literals. The X360
// CRT writer for gfSlipstreamScale is 0x82C62E08; see the definitions above.
// ---------------------------------------------------------------------------
f32 HUDEffect::GetSlipstreamAmount(Vector3 lPlayerPosition,
                                  Vector3 lFrontPredictedPosition,
                                  Vector3 lNegatedFrontDirection)
{
    const Vector3 lRelativePosition = lPlayerPosition - lFrontPredictedPosition;   // v0 = v1 - v2

    const f32 lfProjRaw = rw::math::vpu::Dot(lNegatedFrontDirection, lRelativePosition); // vmsum3fp128 v10,v3,v0

    // t1 = 1.0 - (projRaw - 25.0) * (1/15), then saturate to [0,1] (two fsel).
    f32 lfSpeedFactor = 1.0f - (lfProjRaw - KF_SLIPSTREAM_SPEED_FACTOR_START) * KF_SLIPSTREAM_SPEED_FACTOR_SCALE;
    lfSpeedFactor = ((-lfSpeedFactor) >= 0.0f) ? 0.0f : lfSpeedFactor;                 // fsel: lower clamp -> 0
    lfSpeedFactor = ((1.0f - lfSpeedFactor) >= 0.0f) ? lfSpeedFactor : 1.0f;           // fsel: upper clamp -> 1

    const Vector3 lUnitRelativePosition = rw::math::vpu::NormalizeFast(lRelativePosition);
    const f32 lfProjNorm = rw::math::vpu::Dot(lUnitRelativePosition, lNegatedFrontDirection); // vmsum3fp128 v0,v0,v3

    // t2 = saturate01(projNorm - coneCos) (two fsel).
    f32 lfDistanceFactor = lfProjNorm - gfSlipstreamConeCos;
    lfDistanceFactor = ((-lfDistanceFactor) >= 0.0f) ? 0.0f : lfDistanceFactor;        // fsel: lower clamp -> 0
    lfDistanceFactor = ((1.0f - lfDistanceFactor) >= 0.0f) ? lfDistanceFactor : 1.0f;  // fsel: upper clamp -> 1

    return (lfDistanceFactor * gfSlipstreamScale) * lfSpeedFactor;
}

// =============================================================================
// GUI-STING AND GAME-MODE HUD AUDIO LANES. SoundLogicModule::ProcessGuiEvents
// case 456 posts sound message 5 to this effect. UpdateParams also drives the
// original convoy slipstream stream and game-mode score cues.
// =============================================================================

// @ 0x8269C3C8 (DWARF BrnHUDEffect.cpp:158). The stream and its average are X360-only; ARTIST stores nothing at +0x3F4
// (mbInternalPause) here.
bool HUDEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    // No null test: ARTIST loads the module (+0x28) and its global data and calls ChangeWithDefault unconditionally
    // (0x8269C400..0x8269C40C), as the PS3 body does.
    mHudMessageData.ChangeWithDefault(GetBrnLogicModule()->GetGlobalData().HudMessages());

    // Component type 3 and action 7 match no real event.
    mLastPlayedEvent.ConstructHudMessage(3, 7, 0, static_cast<CgsID>(0));   // :169
    mLastReceivedHudMessage = 0;
    mfTimeSinceLastTrigger  = KF_RE_TRIGGER_TIME;

    s32 liIndex;   // :173, shared by both loops
    for (liIndex = 0; liIndex < E_NUM_GAME_MODE_VOICES; ++liIndex)
    {
        maGameModeVoices[liIndex].Prepare();
    }
    for (liIndex = 0; liIndex < E_NUM_VOICES; ++liIndex)
    {
        mau8MixerOutputs[liIndex] = 3;
        mau8ChokeGroups[liIndex]  = 0;
    }

    (void)mMusicStream.Prepare(2);
    mSlipstreamAverage.Flush(0.0f);   // ARTIST 0x8269C4D8..0x8269C4F8

    return true;
}

// ---------------------------------------------------------------------------
// HUDEffect::Detach()  @ 0x826F5EF0
//
//   if ( BrnSound::Logic::BrnEffectObject::Detach(a1) ) {
//       3x VoiceWrapper::Release(a1 + 308 + 80*i);      ; maVoices
//       4x VoiceWrapper::Release(a1 + 556 + 92*i);      ; maGameModeVoices
//       return 1;
//   }
//   return 0;
// ---------------------------------------------------------------------------
bool HUDEffect::Detach()
{
    if (!BrnSound::Logic::BrnEffectObject::Detach())
        return false;

    for (s32 liVoice = 0; liVoice < E_NUM_VOICES; ++liVoice)
        maVoices[liVoice].Release();
    for (s32 liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)
        maGameModeVoices[liVoice].mVoice.Release();
    return true;
}

// ---------------------------------------------------------------------------
// HUDEffect::UpdateParams(f32)   @ 0x827037E0
//
// The ARTIST body adds dt to the re-trigger timer, calls UpdateSlipStreaming(dt),
// then dispatches UpdateGameModeHud(module).
// ---------------------------------------------------------------------------
void HUDEffect::UpdateParams(f32 af32DeltaTime)
{
    mfTimeSinceLastTrigger += af32DeltaTime;
    UpdateSlipStreaming(af32DeltaTime);  // @0x8270380C
    UpdateGameModeHud(GetBrnLogicModule());   // @0x82703818
}

// ---------------------------------------------------------------------------
// HUDEffect::UpdateSlipStreaming(f32) @ 0x82701BA8.
//
// ARTIST gates queue/stop on FrameInformation::mbInConvoy and the live online
// mode. When the mode is 12, 14, or 17 it samples the player/front-car geometry
// into the distinct Average at +0x400 and drives mixer inputs 1/2. The stream
// runs through state manager 6 every frame, including outside those modes.
// ---------------------------------------------------------------------------
void HUDEffect::UpdateSlipStreaming(f32 afDeltaTime)
{
    const FrameInformation& lFrameInformation = GetBrnLogicModule()->GetFrameInformation();
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        GetBrnLogicModule()->GetBrnInputStructure()->GetGameModeInterface();

    if (lFrameInformation.mbInConvoy == true && !mMusicStream.IsPlaying() &&
        BrnGameState::GameStateModuleIO::IsOnlineStuntRun(lpGameModeInterface->GetCurrentState()->GetGameModeType()))
    {
        mMusicStream.Queue(CgsSound::Playback::Name("SlipStream"), GetLogicModule(), 17);
        // The X360 passes tag 24 directly; DecFIGS' enum currently names 0..23.
        PlaySound(static_cast<ePresentationSampleTags>(24), 17);
    }
    else if (lFrameInformation.mbInConvoy == false && mMusicStream.IsPlaying() == true)
    {
        mMusicStream.FadeOut(1.0f);
    }

    mMusicStream.Update(
        static_cast<Streaming::StreamingStateManager*>(GetBrnLogicModule()->GetEnvironment().GetStateManager(6)),
        afDeltaTime);

    if (BrnGameState::GameStateModuleIO::IsOnlineStuntRun(lpGameModeInterface->GetCurrentState()->GetGameModeType()))
    {
        // ARTIST 0x82701DD8 copies the interface into a 0x28F0-byte stack value (copy constructor 0x826BB258).
        BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface lVehicleInterface(
            GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface());
        const EActiveRaceCarIndex leCarInFrontIndex = static_cast<EActiveRaceCarIndex>(lFrameInformation.miCarInFrontIndex);
        f32 lfSlipstreamAmount;
        if (leCarInFrontIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID && lVehicleInterface.IsPlayerCarActive() &&
            lVehicleInterface.IsRaceCarActive(leCarInFrontIndex) &&
            !lVehicleInterface.GetPlayerRaceCarState()->mbCrashing)
        {
            CGS_ASSERT_AT(lFrameInformation.miCarInFrontIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "Invalid RaceCarIndex", CGS_ARTIST_BRNHUDEFFECT_FILE, 888);
            const BrnPhysics::Vehicle::RaceCarState* lpCarInFront = lVehicleInterface.GetRaceCarState(leCarInFrontIndex);
            CGS_ASSERT_AT(lpCarInFront != 0,
                       "Cannot find the RaceCarState for the Car in front of the player in the convoy", CGS_ARTIST_BRNHUDEFFECT_FILE, 890);

            const Vector3 lDirection = rw::math::vpu::NormalizeFast(lpCarInFront->mLinearVelocity);
            Vector3 lPosition = lpCarInFront->mTransform.Pos();
            lPosition += lDirection * 2.0f;
            lfSlipstreamAmount = GetSlipstreamAmount(lVehicleInterface.GetPlayerPosition(), lPosition, -lDirection);
        }
        else
        {
            lfSlipstreamAmount = 0.0f;
        }

        mSlipstreamAverage.Record(lfSlipstreamAmount);
        SetMixerInputValue(1, lFrameInformation.mbInConvoy ? 0x7FFF : 0);
        SetMixerInputValue(2, static_cast<s32>(mSlipstreamAverage.GetAverage() * 32767.0f));
    }
}

// ---------------------------------------------------------------------------
// The GAME-MODE HUD AUDIO LANE.
//
// The console's dispatch is UpdateGameModeHud @0x82702670: it takes the live game mode from
// the input buffer's GameModeOutputInterface, resets the per-mode block when the mode
// changes, and hands off to one updater per scoring mode. Every cue these play goes through
// PlaySound(ePresentationSampleTags, u8), i.e. the presentation splice bank.
//
// The scoring snapshot the updaters read is GameStateModuleIO::ScoringOutputInterface (the DWARF
// typedef RootInputBuffer::ScoringOutputInterface); its members are read by name.
// ---------------------------------------------------------------------------
namespace
{
    // DWARF BrnHUDEffect.cpp:30..39: KF_RE_TRIGGER_TIME is the one const (defined above, ARTIST
    // .rdata 0x82004A20); the stunt-rate thresholds, the tick spacing and the showtime boost
    // threshold are plain float32_t with internal linkage (ARTIST writable .data, in
    // declaration order, each loaded from memory).
    static f32 KF_STUNT_DELTA_FAST              = 3.5f;    // cpp:32, flt_82F2CE48
    static f32 KF_STUNT_DELTA_MEDIUM            = 1.5f;    // cpp:33, flt_82F2CE4C
    static f32 KF_STUNT_DELTA_SLOW              = 1.0f;    // cpp:34, flt_82F2CE50
    static f32 KF_STUNT_TICK_SPACING            = 0.379f;  // cpp:36, flt_82F2CE54 -- seconds between ticks
    static f32 KF_SHOWTIME_BOOST_THRESHOLD      = 0.1f;    // cpp:39, flt_82F2CE58

    // The X360 compares the previous boost delta against +/-FLT_EPSILON to mean "was zero".
    const f32 KF_EPSILON = 1.1920929e-7f;

    // The HUD message CgsID UpdateStuntRun consumes for the multiplier sting. The X360
    // stages it as a 64-bit immediate (0x82701740: lis 0x5AB7 / ori 0xC340, lis 0xB939 /
    // ori 0x0CF4, rldimi), compares it against mLastReceivedHudMessage and CLEARS that
    // member on a hit so the sting fires once per message.
    const CgsID KU_HUD_MESSAGE_STUNT_MULTIPLIER = 0xB9390CF45AB7C340ull;

    // The scoring modes this lane answers, as GameStateModuleIO::EGameModeType values.
    // The sound-side GameModeOutputInterface deliberately holds the word as an s32 so that
    // header stands alone, so the four the console switches on are named here.
    const s32 KI_MODE_OFFLINE_SHOWTIME = 2;    // E_MODE_OFFLINE_SHOWTIME
    const s32 KI_MODE_ROAD_RAGE        = 3;    // E_MODE_ROAD_RAGE
    const s32 KI_MODE_BURNING_ROUTE    = 5;    // E_MODE_BURNING_ROUTE -- the timed event
    const s32 KI_MODE_STUNT_ATTACK     = 7;    // E_MODE_STUNT_ATTACK
    const s32 KI_MODE_ONLINE_SHOWTIME  = 16;   // E_MODE_ONLINE_SHOWTIME

    // The mixer outputs each lane plays on (X360 `li r5/r7, N` at the call sites).
    const u8 KU8_MIXER_OUTPUT_ROAD_RAGE = 3;
    const u8 KU8_MIXER_OUTPUT_STUNT     = 17;
    const u8 KU8_MIXER_OUTPUT_SHOWTIME  = 18;
}

// ---- PlaySound(ePresentationSampleTags, u8)   @ 0x826FE540 ----------------------
// The splice-bank overload: resolve one sample out of the presentation bank (tag set 4)
// with the round-robin cursor, then hand it to the SampleTag overload.
// ⚠️ THE CURSOR ADVANCES WHETHER OR NOT THE LOOKUP SUCCEEDED -- the X360 increments
// this+0x4D4 between the call and the test (`bl GetSampleTag ; ++*(a1+1236) ; if (result)`).
void HUDEffect::PlaySound(ePresentationSampleTags aeTag, u8 au8MixerOutput)
{
    BrnEffectObject::SampleTag lTag;
    lTag.mfVolume      = 0.0f;
    lTag.miSampleIndex = 0;

    const bool lbResolved = GetSampleTag(4u, static_cast<u32>(aeTag), muRoundRobin, lTag);
    ++muRoundRobin;

    if (lbResolved)
    {
        PlaySound(lTag, au8MixerOutput);
    }
}

// ---- UpdateEventTimeRemaining   @ 0x826FE400 ------------------------------------
// The shared countdown cue: tick once per whole second as the clock falls through the last
// afWindow seconds. DWARF (BrnHUDEffect.cpp:840): the time is floored through the SDK's
// rw::math::fpu::Floor<float> (ARTIST 0x826FE41C..0x826FE460 is its inlined mantissa-bound
// sequence) into lfEventTimeRemainingFloor, which the DataPoint then holds, so
// "current < previous" is true exactly once per second rather than every frame.
//
// The sample INDEX is the second itself, clamped into the tag's own first/last range, so a
// bank with N samples counts down the last N seconds and repeats the last one below that.
void HUDEffect::UpdateEventTimeRemaining(f32 lfEventTimeRemaining, f32 lfSoundThreshold,
                                         ePresentationSampleTags leSampleTag, u8 lu8MixerOutput)
{
    const f32 lfEventTimeRemainingFloor = rw::math::fpu::Floor(lfEventTimeRemaining);   // :840
    mGameModeData.mEventTimeRemaining.Update(lfEventTimeRemainingFloor);

    if (lfEventTimeRemainingFloor >= 0.0f && lfEventTimeRemainingFloor <= lfSoundThreshold &&
        lfEventTimeRemainingFloor < mGameModeData.mEventTimeRemaining.GetPrevious() &&
        (lfEventTimeRemainingFloor - mGameModeData.mEventTimeRemaining.GetPrevious()) > -2.0f)
    {
        const Attrib::Gen::sampletags lSampleTags(   // :849
            GetBrnLogicModule()->GetSampleTags(AttribSys::Enums::eSampleTags::SampleTagPresentation), 0);

        const u32 luTag = static_cast<u32>(leSampleTag);
        const s16 li16IndexStart = lSampleTags.FirstIndices(luTag);   // :851
        const s16 li16IndexEnd = lSampleTags.LastIndices(luTag);      // :852
        const s16 liSampleIndex =                                     // :854
            static_cast<s16>(mGameModeData.mEventTimeRemaining.GetCurrent()) + li16IndexStart;

        BrnEffectObject::SampleTag lSampleTag;                        // :857
        lSampleTag.miSampleIndex = static_cast<s16>(
            CgsSound::Utils::IntClamp(liSampleIndex, li16IndexStart, li16IndexEnd));
        lSampleTag.mfVolume = lSampleTags.Volumes(luTag);

        PlaySound(lSampleTag, lu8MixerOutput);
    }
}

// ---- UpdateShowtime   @ 0x82701830 ----------------------------------------------
// Showtime's two cues: a score TICK whose urgency comes from the averaged score rate, and a
// one-shot when the run earns a chunk of boost.
void HUDEffect::UpdateShowtime(const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoringInterface)
{
    Module::SoundLogicModule* lpModule =
        static_cast<Module::SoundLogicModule*>(mpLogicModule);
    Module::Io::RootInputBuffer* lpInputBuffer = lpModule->GetBrnInputStructure();
    CGS_ASSERT_AT(lpInputBuffer, "lpInputBuffer", CGS_ARTIST_BRNHUDEFFECT_FILE, 718);   // cpp:718

    // DWARF (BrnSoundUnity CU, UpdateShowtime): no local holds the vehicle interface; GetVehicleInterface() is called for
    // IsPlayerCarActive, GetPlayerActiveRaceCarIndex and GetBoostOutputInfoN each (ARTIST 0x827018B4 / 0x82701910 / 0x82701948),
    // and the boost record is read without a null test (`lfs f31, 0x10(r3)` at 0x82701954).
    f32 lfBoostAmount = 0.0f;   // :702
    if (lpInputBuffer->GetVehicleInterface().IsPlayerCarActive())
    {
        const EActiveRaceCarIndex lePlayerIndex = lpInputBuffer->GetVehicleInterface().GetPlayerActiveRaceCarIndex();   // :705
        const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostInfo =
            lpInputBuffer->GetVehicleInterface().GetBoostOutputInfoN(lePlayerIndex);                                    // :706
        lfBoostAmount = lpBoostInfo->mfBoostAmount;
    }

    const Module::Io::RootInputBuffer::GuiAudioEventResults& lEventResults = *lpInputBuffer->GetGuiAudioEventResults();   // :711

    mGameModeData.mShowtimeScore.Update(lEventResults.mfShowtimeScore);
    const f32 lfScoreDelta = mGameModeData.mShowtimeScore.GetDelta();   // :720
    mGameModeData.mEventScoreDelta.Record(lfScoreDelta);

    mGameModeData.mEventBoostAmount.Update(lfBoostAmount);
    mGameModeData.mShowtimeBoostDelta.Update(mGameModeData.mEventBoostAmount.GetDelta());

    const f32 lfRate = mGameModeData.mEventScoreDelta.GetAverage();
    if (mGameModeData.mfTimeSinceScoreTick > KF_STUNT_TICK_SPACING)
    {
        s32 leTag = -1;
        if (lfRate >= KF_STUNT_DELTA_FAST)
        {
            leTag = E_SPLICE_SHOWTIME_SCORE_FAST;
        }
        else if (lfRate >= KF_STUNT_DELTA_MEDIUM)
        {
            leTag = E_SPLICE_SHOWTIME_SCORE_MEDIUM;
        }
        else if (lfRate >= KF_STUNT_DELTA_SLOW)
        {
            leTag = E_SPLICE_SHOWTIME_SCORE_SLOW;
        }
        else if (mGameModeData.mShowtimeScore.GetDelta() > 0.0f)
        {
            // Scoring at all, however slowly, still ticks.
            leTag = E_SPLICE_SHOWTIME_SCORE_V_SLOW;
        }

        if (leTag != -1)
        {
            PlaySound(static_cast<ePresentationSampleTags>(leTag), KU8_MIXER_OUTPUT_SHOWTIME);
            mGameModeData.mfTimeSinceScoreTick = 0.0f;
        }
    }
    mGameModeData.mfTimeSinceScoreTick += mfDeltaTime;

    // The RISING EDGE of a boost chunk: the previous delta was zero and this one is not.
    if (rw::math::fpu::IsZero(mGameModeData.mShowtimeBoostDelta.GetPrevious()) &&
        mGameModeData.mShowtimeBoostDelta.mCurrentValue > KF_SHOWTIME_BOOST_THRESHOLD)
    {
        PlaySound(E_SPLICE_SHOWTIME_BOOST_EARN, KU8_MIXER_OUTPUT_SHOWTIME);
    }
}

// ---- UpdateRoadRage   @ 0x82701AA0 ----------------------------------------------
// Road Rage's clock: the shared countdown, plus the "time added" sting when a takedown
// finishes and the "time up" sting when the clock reaches zero.
void HUDEffect::UpdateRoadRage(const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoringInterface)
{
    UpdateEventTimeRemaining(lpScoringInterface->mfModeTimeRemaining, 10.0f /* 0x82004A20 */,
                             E_SPLICE_ROAD_RAGE_COUNT_DOWN, KU8_MIXER_OUTPUT_ROAD_RAGE);

    // The clock going UP is a takedown award; latch it and wait for the camera.
    if (mGameModeData.mEventTimeRemaining.mCurrentValue >
        mGameModeData.mEventTimeRemaining.mPreviousValue)
    {
        mGameModeData.mbTimeExtended = true;
    }

    // ⭐ THE STING WAITS FOR THE TAKEDOWN CAMERA TO END, not for the award. The X360 asks
    // the director camera's state whether E_FLAG_TAKEDOWN_CAMERA has just gone from set to
    // clear (`!IsFlagSet(11) && HasChanged(11)`, @0x82694478), so the cue lands as the
    // replay cuts back rather than underneath it.
    if (mGameModeData.mbTimeExtended)
    {
        Module::SoundLogicModule* lpModule =
            static_cast<Module::SoundLogicModule*>(mpLogicModule);
        Module::Io::RootInputBuffer* lpInputBuffer = lpModule->GetBrnInputStructure();
        const Module::Io::RootInputBuffer::DirectorCamera* lpCamera =
            lpInputBuffer->GetDirectorCamera();

        if (lpCamera->GetState().HasChangedToUnset(
                BrnDirector::Camera::CameraState::E_FLAG_TAKEDOWN_CAMERA))
        {
            mGameModeData.mbTimeExtended = false;
            PlaySound(E_SPLICE_ROAD_RAGE_TIME_ADD, KU8_MIXER_OUTPUT_ROAD_RAGE);
        }
    }

    if (mGameModeData.mEventTimeRemaining.mCurrentValue <= 0.0f &&
        mGameModeData.mEventTimeRemaining.mPreviousValue > 0.0f)
    {
        PlaySound(E_SPLICE_ROAD_RAGE_TIME_ENDED, KU8_MIXER_OUTPUT_ROAD_RAGE);
    }
}

// ---- UpdateStuntRun   @ 0x82701598 ----------------------------------------------
// Stunt Run's three cues: the score tick, the multiplier sting, and the shared countdown.
void HUDEffect::UpdateStuntRun(const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoringInterface)
{
    // DWARF BrnHUDEffect.cpp:589: the event results by reference, read through the header-inline GetBrnLogicModule
    // (no lpModule local: ARTIST reloads mpLogicModule at 0x82701774 for GetSampleTags).
    const Module::Io::RootInputBuffer::GuiAudioEventResults& lEventResults =
        *GetBrnLogicModule()->GetBrnInputStructure()->GetGuiAudioEventResults();

    // The live stunt score, or zero while the run is idle (the -1 sentinel).
    if (lpScoringInterface->maStunts[0].meStuntType != BrnGameState::E_STUNT_TYPE_INVALID)
        mGameModeData.mStuntScore.Update(lpScoringInterface->maStunts[0].miStuntScore);
    else
        mGameModeData.mStuntScore.Update(0);
    mGameModeData.mEventScoreDelta.Record(
        static_cast<f32>(mGameModeData.mStuntScore.mCurrentValue -
                         mGameModeData.mStuntScore.mPreviousValue));

    // ⚠️ THE TICK RATE COMES FROM THE *RESULT* SCORE WHEN ONE IS LANDING, and from the
    // running average otherwise. The X360 takes the result delta only when the result score
    // went UP from a non-zero previous value -- i.e. while a landed run is counting up.
    mGameModeData.mStuntResultScore.Update(lEventResults.miStuntResultScore);
    f32 lfStuntScoreDelta;   // :611
    if (mGameModeData.mStuntResultScore.GetCurrent() > mGameModeData.mStuntResultScore.GetPrevious() &&
        mGameModeData.mStuntResultScore.GetPrevious() > 0)
    {
        lfStuntScoreDelta = static_cast<f32>(mGameModeData.mStuntResultScore.GetDelta());
    }
    else
    {
        lfStuntScoreDelta = mGameModeData.mEventScoreDelta.GetAverage();
    }

    if (mGameModeData.mfTimeSinceScoreTick > KF_STUNT_TICK_SPACING)
    {
        s32 leTag = -1;
        if (lfStuntScoreDelta >= KF_STUNT_DELTA_FAST)
        {
            leTag = E_SPLICE_STUNT_SCORE_FAST;
        }
        else if (lfStuntScoreDelta >= KF_STUNT_DELTA_MEDIUM)
        {
            leTag = E_SPLICE_STUNT_SCORE_MEDIUM;
        }
        else if (lfStuntScoreDelta >= KF_STUNT_DELTA_SLOW)
        {
            leTag = E_SPLICE_STUNT_SCORE_SLOW;
        }
        else if ((mGameModeData.mStuntScore.mCurrentValue -
                  mGameModeData.mStuntScore.mPreviousValue) > 0)
        {
            leTag = E_SPLICE_STUNT_SCORE_V_SLOW;
        }

        if (leTag != -1)
        {
            PlaySound(static_cast<ePresentationSampleTags>(leTag), KU8_MIXER_OUTPUT_STUNT);
            mGameModeData.mfTimeSinceScoreTick = 0.0f;
        }
    }
    mGameModeData.mfTimeSinceScoreTick += mfDeltaTime;

    // The multiplier sting, gated on the HUD message rather than on the number: the sample
    // INDEX is the multiplier, clamped into the tag's range, so x2/x3/x4 are distinct cues.
    if (lpScoringInterface->miComboMultiplier <= 1)
    {
        mGameModeData.mStuntComboMultiplier.Update(lpScoringInterface->miComboMultiplier);
    }
    else
    {
        if (mLastReceivedHudMessage == KU_HUD_MESSAGE_STUNT_MULTIPLIER)
        {
            mLastReceivedHudMessage = 0;
            mGameModeData.mStuntComboMultiplier.Update(lpScoringInterface->miComboMultiplier);

            const Attrib::Gen::sampletags lSampleTags(   // :663
                GetBrnLogicModule()->GetSampleTags(AttribSys::Enums::eSampleTags::SampleTagPresentation), 0);

            const u32 luTag = static_cast<u32>(E_SPLICE_STUNT_MULTIPLIERS);
            const s16 li16IndexStart = lSampleTags.FirstIndices(luTag);                           // :665
            const s16 li16IndexEnd = lSampleTags.LastIndices(luTag);                                // :666
            // X360 0x827017AC..0x827017D0: IntClamp(first - previous + current - 1,
            // first, last). The index walks the multiplier bank by HOW FAR the multiplier
            // moved, so x1->x2 and x3->x4 pick different samples, and the clamp keeps it
            // inside the tag's own range.
            // DWARF's int16_t liSampleIndex (:668) holds the raw index, so the clamp's first argument is the
            // s16 value (ARTIST 0x827017CC `extsh r3,r10`; the PS3 call at :672 passes lInput the same way).
            const s16 liSampleIndex =                                                               // :668
                li16IndexStart - mGameModeData.mStuntComboMultiplier.GetPrevious() +
                mGameModeData.mStuntComboMultiplier.GetCurrent() - 1;

            BrnEffectObject::SampleTag lSampleTag;                                                  // :671
            lSampleTag.miSampleIndex = static_cast<s16>(
                CgsSound::Utils::IntClamp(liSampleIndex, li16IndexStart, li16IndexEnd));            // :672
            lSampleTag.mfVolume = lSampleTags.Volumes(luTag);

            PlaySound(lSampleTag, KU8_MIXER_OUTPUT_STUNT);
        }
    }

    // ⚠️ THE TAG REALLY IS THE ROAD-RAGE ONE (X360 0x82701818 `li r6, 0x15`), on the STUNT
    // mixer output. Tag 21 is the generic last-ten-seconds countdown bank and all three
    // timed lanes reuse it -- E_SPLICE_EVENT_COUNTDOWN (14) is a different cue and is NOT
    // what any of these pass. Do not "correct" this to 14.
    UpdateEventTimeRemaining(lpScoringInterface->mfModeTimeRemaining, 10.0f /* 0x82004A20 */,
                             E_SPLICE_ROAD_RAGE_COUNT_DOWN, KU8_MIXER_OUTPUT_STUNT);
}

// ---- UpdateGameModeHud   @ 0x82702670 -------------------------------------------
// The lane's dispatcher. The mode numbers are the scoring system's, taken from the input
// buffer's GameModeOutputInterface: its word at +0x08 is the CURRENT mode and the one at
// +0x00 is the mode the block was last reset for.
void HUDEffect::UpdateGameModeHud(const Module::SoundLogicModule* lpLogicModule)
{
    CGS_ASSERT_AT(lpLogicModule != 0, "lpLogicModule", CGS_ARTIST_BRNHUDEFFECT_FILE, 542);                  // cpp:542

    // DWARF cpp:526 / :527: each lookup goes through the module's const GetBrnInputStructure (two expansions of
    // its h:440 assert, ARTIST 0x827026C8 / 0x827026F8) and no local holds the buffer.
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameModeInterface =
        lpLogicModule->GetBrnInputStructure()->GetGameModeInterface();
    const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoringInterface =
        lpLogicModule->GetBrnInputStructure()->GetScoringInterface();
    CGS_ASSERT_AT(lpGameModeInterface && lpScoringInterface,
               "( lpGameModeInterface ) && ( lpScoringInterface )", CGS_ARTIST_BRNHUDEFFECT_FILE, 547);   // cpp:547

    // A new mode starts from a clean block -- otherwise the first frame's score delta is
    // the whole of the previous event's score.
    if (lpGameModeInterface->GetCurrentState()->GetGameModeType() != lpGameModeInterface->GetPreviousState()->GetGameModeType())
    {
        mGameModeData.Reset();
    }

    switch (lpGameModeInterface->GetCurrentState()->GetGameModeType())
    {
    // ARTIST lays the arms out as stunt run, road rage, the timed event, then the showtime pair (jump table
    // 0x8270278C: the arm addresses ascend in that order).
    case KI_MODE_STUNT_ATTACK:
        UpdateStuntRun(lpScoringInterface);
        break;

    case KI_MODE_ROAD_RAGE:
        UpdateRoadRage(lpScoringInterface);
        break;

    case KI_MODE_BURNING_ROUTE:
    {
        if (lpScoringInterface->mbTimerActive)
        {
            UpdateEventTimeRemaining(lpScoringInterface->mfCurrentTargetModeTime - lpScoringInterface->mfModeTimeElapsed,
                                     10.0f /* 0x82004A20 */,
                                     E_SPLICE_ROAD_RAGE_COUNT_DOWN,
                                     KU8_MIXER_OUTPUT_ROAD_RAGE);
        }
        break;
    }

    case KI_MODE_OFFLINE_SHOWTIME:
    case KI_MODE_ONLINE_SHOWTIME:
        UpdateShowtime(lpScoringInterface);
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// HUDEffect::ProcessUpdate()  @ 0x826E7220
//
// Pump the three GUI voices and the four game-mode voices, re-applying the
// dynamic-mixer gain each frame:
//   for i in 0..2:
//       maVoices[i].Update();
//       if ( state != FINISHED && state != IDLE ) {
//           assert( mau8MixerOutputs[i] <= 0x12 );   ; HudOutput::KI_MAX_VALUE
//           gain = mpDynamicMixIo ? GetDMixOutput(mau8MixerOutputs[i], 0) / 32767
//                                 : 0.0;
//           if ( the wrapper has a live voice ) voice.SetGain(0, gain);
//       }
//   for i in 0..3:
//       maGameModeVoices[i].mVoice.Update();
//       if ( state != FINISHED && state != IDLE ) {
//           assert( mu8MixerOutput <= 0x12 );
//           gain = ... as above, for THIS voice's mu8MixerOutput;
//           if live: SetGain(0, mfClientVolume * gain);
//                    SetParameter(0 /* ~SplicerPlayerVoice::Pitch~ */, mfClientPitch);
//       }
//   SetMixerInputValue(0, 0);                        ; release the HUD input slot
//   mMusicStream.mfVolume = GetDMixOutput(mMusicStream output slot, 0) / 32767;
//   mMusicStream.mfHighPassFrequency = 0.0;
//   mMusicStream.mfLowPassFrequency  = 96000.0;
//
// 0.000030518509 == 1/32767 (the Q15 -> linear conversion the committed
// EffectBase::GetMixerOutputValue already performs).
// ---------------------------------------------------------------------------
void HUDEffect::ProcessUpdate()
{
    // ARTIST 0x826E7270..0x826E7328 / 0x826E7358..: the alive test is VoiceWrapper::IsAlive (materialised bool), the mixer
    // output the RWAC form (1/32767 = 0x820AA8F8 scaled in the dmix-present arm), SetGain / SetParameter test the voice
    // object themselves (0x826E72FC, 0x826E73E0), and the names are SplicerVoiceSpec's send name (0x8300866C) and
    // SplicerVoiceSpec's pitch parameter name (0x8300832C).
    s32 liVoice;   // DWARF :114, shared by both loops
    for (liVoice = 0; liVoice < E_NUM_VOICES; ++liVoice)
    {
        maVoices[liVoice].Update();

        if (maVoices[liVoice].IsAlive())
        {
            CGS_ASSERT_AT(mau8MixerOutputs[liVoice] <= 0x12,
                       "mau8MixerOutputs[ liVoice ] <= AttribSys::Enums::HudOutput::KI_MAX_VALUE", CGS_ARTIST_BRNHUDEFFECT_FILE, 129);
            const f32 lfVolume = GetRWACMixerOutputValue(mau8MixerOutputs[liVoice], Nicotine::DMixIO::DMX_VOL);
            maVoices[liVoice].SetGain(0, lfVolume, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
        }
    }

    for (liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)
    {
        CustomHudVoice& lHudVoice = maGameModeVoices[liVoice];
        lHudVoice.mVoice.Update();

        if (lHudVoice.mVoice.IsAlive())
        {
            CGS_ASSERT_AT(lHudVoice.mu8MixerOutput <= 0x12,
                       "lHudVoice.mu8MixerOutput <= AttribSys::Enums::HudOutput::KI_MAX_VALUE", CGS_ARTIST_BRNHUDEFFECT_FILE, 143);
            const f32 lfMixerVolume = GetRWACMixerOutputValue(lHudVoice.mu8MixerOutput, Nicotine::DMixIO::DMX_VOL);
            lHudVoice.mVoice.SetGain(0, lHudVoice.mfClientVolume * lfMixerVolume, SendIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecSendNames[0]);
            lHudVoice.mVoice.SetParameter(
                0, lHudVoice.mfClientPitch, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
        }
    }

    SetMixerInputValue(0, 0);

    mMusicStream.SetVolume(
        GetRWACMixerOutputValue(mMusicStream.GetOutputSlot(),
                                Nicotine::DMixIO::DMX_VOL));
    mMusicStream.SetHighPassFreq(0.0f);
    mMusicStream.SetLowPassFreq(96000.0f);
}

// @ 0x82686858 (DWARF BrnHUDEffect.cpp:351). The type-1 arm compares the whole 64-bit id (`cmpld` 0x82686904).
bool HUDEffect::IsReTrigger(const BrnGui::GuiAudioEvent* lpAudioEvent) const
{
    CGS_ASSERT_AT(lpAudioEvent != 0, "lpAudioEvent", CGS_ARTIST_BRNHUDEFFECT_FILE, 371);
    bool lbResult = false;   // :355
    if (lpAudioEvent->GetComponentType() != 1)
    {
        if (mfTimeSinceLastTrigger < KF_RE_TRIGGER_TIME &&
            lpAudioEvent->GetComponentType() == mLastPlayedEvent.GetComponentType() &&
            lpAudioEvent->GetAction() == mLastPlayedEvent.GetAction() &&
            lpAudioEvent->GetAdditionalInformation() == mLastPlayedEvent.GetAdditionalInformation())
            lbResult = true;
    }
    else if (mfTimeSinceLastTrigger < KF_RE_TRIGGER_TIME && lpAudioEvent->GetHudMessageId() == mLastPlayedEvent.GetHudMessageId())
    {
        lbResult = true;
    }
    return lbResult;
}

// @ 0x82686928 (DWARF BrnHUDEffect.cpp:402). Only action 0 maps; each hit steps the row's round-robin counter through its
// splice range.
bool HUDEffect::FindEventMapping(const Attrib::Gen::presentationcomponent& lComponent,
                                 const BrnGui::GuiAudioEvent* lpAudioEvent,
                                 s32& liSampleOut, u8& lu8MixerOutputOut, u8& lu8ChokeGroupOut)
{
    CGS_ASSERT_AT(lpAudioEvent != 0, "lpAudioEvent", CGS_ARTIST_BRNHUDEFFECT_FILE, 422);
    CGS_ASSERT_STREAM_AT(lComponent.NumMappings() < KI_MAX_MAPPINGS,
                         "Component reported " << lComponent.NumMappings() << "mappings, which is too many.\n",
                         CGS_ARTIST_BRNHUDEFFECT_FILE, 424);

    bool lbFound = false;   // :408
    if (lpAudioEvent->GetAction() == 0)
    {
        for (s32 liMappingIndex = 0; !lbFound && liMappingIndex < lComponent.NumMappings(); ++liMappingIndex)   // :412
        {
            const CgsID lMappingId = lComponent.MessageIds(liMappingIndex);   // :415
            if (lpAudioEvent->GetHudMessageId() == lMappingId)
            {
                const u16 lu16FirstIndex = lComponent.SpliceIndices(liMappingIndex);       // :419
                const u16 lu16LastIndex  = lComponent.LastSpliceIndices(liMappingIndex);   // :420
                liSampleOut = mau8RoundRobins[liMappingIndex] % (lu16LastIndex - lu16FirstIndex + 1) + lu16FirstIndex;
                ++mau8RoundRobins[liMappingIndex];
                lu8MixerOutputOut = lComponent.MixerOutputs(liMappingIndex);
                lu8ChokeGroupOut  = lComponent.ChokeGroups(liMappingIndex);
                lbFound = true;
            }
        }
    }
    return lbFound;
}

// DWARF BrnHUDEffect.cpp:451, inlined in Notify (ARTIST 0x826F60D4..0x826F60F4).
bool HUDEffect::FindPauseEventMapping(const BrnGui::GuiAudioEvent* lpAudioEvent,
                                      s32& liSampleOut, u8& lu8MixerOutputOut, u8& lu8ChokeGroupOut) const
{
    lu8MixerOutputOut = 3;
    lu8ChokeGroupOut  = 0;
    if (lpAudioEvent->GetAction() == 0)
    {
        liSampleOut = 1;
    }
    else
    {
        liSampleOut = 2;
    }
    return true;
}

// ---------------------------------------------------------------------------
// HUDEffect::GetFreeVoice(u8)  @ 0x826D2530  (DWARF cpp:480)
//
//   liFree = -1;
//   for ( i = 0; i < 3; ++i ) {
//       lbBusy = ( state != FINISHED && state != IDLE );
//       if ( !lbBusy ) { liFree = i; continue; }
//       if ( au8ChokeGroup && mau8ChokeGroups[i] == au8ChokeGroup ) {
//           maVoices[i].Release();            ; CHOKE: steal the slot
//           if ( liFree == -1 ) liFree = i;
//       }
//   }
//   return liFree;
//
// The X360 flattens both arms into one
// `if (!v7 || a2 && ... && (Release(), v4 == -1))` so a free slot ALWAYS wins the
// assignment and a choked slot only claims it when nothing free was seen yet.
// ---------------------------------------------------------------------------
s32 HUDEffect::GetFreeVoice(u8 au8ChokeGroup)
{
    // DWARF locals liFreeIndex (cpp:482) / liVoice (cpp:484); the busy test is the inlined
    // VoiceWrapper::IsAlive (CgsVoice.h:816).
    s32 liFreeIndex = -1;
    for (s32 liVoice = 0; liVoice < E_NUM_VOICES; ++liVoice)
    {
        if (!maVoices[liVoice].IsAlive())
        {
            liFreeIndex = liVoice;
            continue;
        }
        if (au8ChokeGroup != 0 && mau8ChokeGroups[liVoice] == au8ChokeGroup)
        {
            maVoices[liVoice].Release();
            if (liFreeIndex == -1)
                liFreeIndex = liVoice;
        }
    }
    return liFreeIndex;
}

// @ 0x826F5F68 (DWARF BrnHUDEffect.cpp:234). Sound message 5: component type 1 is a HUD message looked up in the mapping
// table, type 2 a pause component, played only while the module is not paused.
void HUDEffect::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", CGS_ARTIST_BRNHUDEFFECT_FILE, 256);
    CGS_ASSERT_AT(lpMessageHeader->GetEventId() == 5,
               "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_GUIAUDIO_EVENT", CGS_ARTIST_BRNHUDEFFECT_FILE, 257);

    const CgsSound::Io::Message<BrnGui::GuiAudioEvent>* lpMessage =   // :241
        static_cast<const CgsSound::Io::Message<BrnGui::GuiAudioEvent>*>(lpMessageHeader);
    char lacNameString[KI_CGSID_STRING_LEN];   // :245
    CgsIDUnCompress(lpMessage->mData.GetHudMessageId(), lacNameString);
    if (KB_HUD_SPEW_MESSAGES)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "[HUD] Received " << lacNameString << "\tat ["
                                                      << mfRunningTime << "].\n";
    }

    s32  liSample       = 0;       // :254
    bool lbSampleFound  = false;   // :255
    u8   lu8MixerOutput = 3;       // :256
    u8   lu8ChokeGroup  = 0;       // :257

    switch (lpMessage->mData.GetComponentType())
    {
    case 1:
        lbSampleFound = FindEventMapping(mHudMessageData, &lpMessage->mData, liSample, lu8MixerOutput, lu8ChokeGroup);
        if (lpMessage->mData.GetAction() == 0)
        {
            mLastReceivedHudMessage = lpMessage->mData.GetHudMessageId();
        }
        break;

    case 2:
    {
        const FrameInformation& lFrameInformation = GetBrnLogicModule()->GetFrameInformation();   // :273
        if (!lFrameInformation.maPaused.IsBitSet(1))
        {
            lbSampleFound = FindPauseEventMapping(&lpMessage->mData, liSample, lu8MixerOutput, lu8ChokeGroup);
        }
        break;
    }
    }

    if (lbSampleFound)
    {
        if (!IsReTrigger(&lpMessage->mData))
        {
            const s32 liFreeVoice = GetFreeVoice(lu8ChokeGroup);   // :292
            if (liFreeVoice != -1)
            {
                CGS_ASSERT_AT(liFreeVoice >= 0, "liFreeVoice >= 0", CGS_ARTIST_BRNHUDEFFECT_FILE, 315);
                CGS_ASSERT_AT(liFreeVoice < E_NUM_VOICES, "liFreeVoice < E_NUM_VOICES", CGS_ARTIST_BRNHUDEFFECT_FILE, 316);

                mLastPlayedEvent       = lpMessage->mData;
                mfTimeSinceLastTrigger = 0.0f;

                CgsSound::Logic::VoiceWrapper::CreateParams lParams;   // :303
                GlobalStateManager* lpStateManager = static_cast<GlobalStateManager*>(GetStateBase()->GetStateManager());   // :305
                lParams.mpLogicModule    = GetLogicModule();
                lParams.mFactoryName     = CgsSound::Playback::SplicerFactory::SK_NAME.GetValue();
                lParams.mVoiceSpecName   = CgsSound::Playback::Name("SplicerVoiceSpec").GetValue();
                lParams.mSlotName        = CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue();
                lParams.mpContent        = &lpStateManager->GetPresentationSpliceBank();
                lParams.mContentSpecName = 0;
                lParams.mSendName        = CgsSound::Playback::K_DefaultSendName.GetValue();
                lParams.mSubMixVoiceID   = 1;
                lParams.miSendIndex      = 0;
                maVoices[liFreeVoice].Create(lParams);
                maVoices[liFreeVoice].Play(liSample);
                maVoices[liFreeVoice].SetParameter(
                    0, 1.0f, ParameterIndexes::SplicerVoiceSpec::gaSplicerVoiceSpecParameterNames[0]);
                mau8MixerOutputs[liFreeVoice] = lu8MixerOutput;
                mau8ChokeGroups[liFreeVoice]  = lu8ChokeGroup;
                SetMixerInputValue(0, 0x7FFF);
            }
        }
        else if (KB_HUD_SPEW_MESSAGES)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "[HUD] Ignoring " << lacNameString << "\tat ["
                                                          << mfRunningTime << "] due to re-trigger.\n";
        }
    }
}



// @ 0x826F6338 (DWARF BrnHUDEffect.cpp:911). The scan keeps the last free slot.
void HUDEffect::PlaySound(const BrnEffectObject::SampleTag& lSampleTag, u8 lu8MixerOutput)
{
    s32 liFreeVoice = -1;   // :915
    for (s32 liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)   // :917
    {
        if (!maGameModeVoices[liVoice].mVoice.IsAlive())
        {
            liFreeVoice = liVoice;
        }
    }

    if (liFreeVoice != -1)
    {
        CGS_ASSERT_AT(( liFreeVoice >= 0 ) && ( liFreeVoice < E_NUM_GAME_MODE_VOICES ),
                      "( liFreeVoice >= 0 ) && ( liFreeVoice < E_NUM_GAME_MODE_VOICES )", CGS_ARTIST_BRNHUDEFFECT_FILE, 1055);

        CgsSound::Logic::VoiceWrapper::CreateParams lParams;   // :930
        GlobalStateManager* lpStateManager = static_cast<GlobalStateManager*>(GetStateBase()->GetStateManager());   // :932
        lParams.mpLogicModule    = GetLogicModule();
        lParams.mFactoryName     = CgsSound::Playback::SplicerFactory::SK_NAME.GetValue();
        lParams.mVoiceSpecName   = CgsSound::Playback::Name("SplicerVoiceSpec").GetValue();
        lParams.mSlotName        = CgsSound::Playback::Name("~SplicerPlayerVoice::Slot~").GetValue();
        lParams.mpContent        = &lpStateManager->GetPresentationSpliceBank();
        lParams.mContentSpecName = 0;
        lParams.mSendName        = CgsSound::Playback::K_DefaultSendName.GetValue();
        lParams.miSendIndex      = 0;
        lParams.mSubMixVoiceID   = 1;

        CustomHudVoice& lHudVoice = maGameModeVoices[liFreeVoice];   // :947
        lHudVoice.mVoice.Create(lParams);
        lHudVoice.mVoice.Play(lSampleTag.miSampleIndex);
        lHudVoice.mfClientVolume = lSampleTag.mfVolume;
        lHudVoice.mfClientPitch  = 1.0f;
        lHudVoice.mu8MixerOutput = lu8MixerOutput;
    }
}

} // namespace Logic
} // namespace BrnSound
