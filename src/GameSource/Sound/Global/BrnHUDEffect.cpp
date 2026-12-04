#include "GameSource/Sound/Global/BrnHUDEffect.h"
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
bool KB_HUD_SPEW_MESSAGES = false; // ARTIST82FFB8D0, DecFIGS BrnHUDEffect.cpp:27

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
// HUDEffect::GameModeData::GameModeData  @ 0x826AFE88  (the DWARF Construct)
//
//   for ( i = 0; i < 10; ++i ) *(4*i + this) = 0.0;   ; mEventScoreDelta.maPoints
//   *(this+44) = 0.0;  *(this+40) = 0;                 ; mfAverage / muNextPoint
//   *(this+48..60) = 0.0;                              ; time-remaining / boost DPs
//   *(this+68..104) = 0;                               ; stunt + showtime DPs
//
// The X360 ctor zeroes every field it touches (it does NOT write +64
// mfTimeSinceScoreTick nor +108 mbTimeExtended -- those are left as Reset's job).
// Reconstructed as explicit member zeroing in DWARF order.
// ---------------------------------------------------------------------------
HUDEffect::GameModeData::GameModeData()
{
    // mEventScoreDelta: zero the 10 sample points, the next-point index and the
    // cached average (the i<10 loop + the +40/+44 stores).
    for (u32 lu = 0; lu < 10u; ++lu)
    {
        mEventScoreDelta.maPoints[lu] = 0.0f;
    }
    mEventScoreDelta.muNextPoint = 0;
    mEventScoreDelta.mfAverage   = 0.0f;

    mEventTimeRemaining.Flush(0.0f);   // +48,+52
    mEventBoostAmount.Flush(0.0f);     // +56,+60

    mStuntScore.Flush(0);              // +68,+72
    mStuntComboMultiplier.Flush(0);    // +76,+80
    mStuntResultScore.Flush(0);        // +84,+88

    mShowtimeScore.Flush(0.0f);        // +92,+96
    mShowtimeBoostDelta.Flush(0.0f);   // +100,+104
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

// PROVISIONAL NAMES: no DWARF/PS3/SDK name found (GetSlipstreamAmount is X360-only); ARTIST
// 0x82686BA8 loads both from one anchor (`addi r11,r11,-0x5ac0; lfs f0,-4(r11); lfs f13,0(r11)`),
// so they are adjacent named .rdata consts: 25.0 at 0x820AA53C, 1/15 (0x3D888889) at 0x820AA540.
static const f32 KF_SLIPSTREAM_SPEED_FACTOR_START = 25.0f;
static const f32 KF_SLIPSTREAM_SPEED_FACTOR_SCALE = 1.0f / 15.0f;

// ---------------------------------------------------------------------------
// HUDEffect::HUDEffect (Construct)  @ 0x826E1940
//
// MSVC's INLINED full-object constructor: it does NOT `bl` a base ctor; it installs the
// BrnEffectObject dual leaf-vptr pair (this+0 primary off_820B588C, this+4
// IResourceRequester off_820B5858) and zero-inits the base members directly, then
// tail-constructs the embedded sub-objects. The native stream is +0x3A0..+0x3FF,
// the separately owned slipstream Average<10,f32> is +0x400..+0x42F, and
// GameModeData begins at +0x430. The typed members below reproduce those extents;
// the Average member's identifier is descriptive because DecFIGS does not name it.
// ---------------------------------------------------------------------------
HUDEffect::HUDEffect()
    : BrnEffectObject()   // dual vptr install (this+0 / this+4) + base member zero-init, BY NAME
    // Member constructors initialize MusicStream, mSlipstreamAverage, and GameModeData
    // in declaration order; GameModeData's explicit constructor is the ARTIST tail call.
{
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
f64 HUDEffect::GetSlipstreamAmount(Vector3 lPlayerPosition,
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

    return static_cast<f64>((lfDistanceFactor * gfSlipstreamScale) * lfSpeedFactor);
}

// =============================================================================
// GUI-STING AND GAME-MODE HUD AUDIO LANES. SoundLogicModule::ProcessGuiEvents
// case 456 posts sound message 5 to this effect. UpdateParams also drives the
// original convoy slipstream stream and game-mode score cues.
// =============================================================================

namespace
{
    // [DIAG] NOT IN THE X360 BINARY -- per-family line budgets.
    u32 guHudDiagAttach = 0;
    u32 guHudDiagMessages = 0;
    u32 guHudDiagPlays = 0;
    u32 guHudDiagVoices = 0;
    u32 guHudDiagModes = 0;
    u32 guHudDiagCues = 0;
    s32 giHudDiagLastMode = -2;   // -2: nothing seen yet (-1 is E_MODE_NONE)
}

// ---------------------------------------------------------------------------
// HUDEffect::Attach()  @ 0x8269C3C8
//
// X360 store-for-store (r31 == the EffectBase sub-object, i.e. `this + 4`):
//   *(a1 + 14)   += 1                      ; base attach counter (halfword)
//   *(a1 + 36)    = 0                      ; base word
//   Attrib::Instance::ChangeWithDefault(a1 + 1180, *(*(a1 + 40) + 79116) + 1280);
//                                          ; mHudMessageData <- BurnoutGlobalData
//                                          ;   +0x500 == the mHudMessages RefSpec
//   *(a1 + 1204)  = 0                      ; mLastPlayedEvent.miAdditionalInformation
//   *(a1 + 1212)  = 0 (64-bit)             ; mLastPlayedEvent.mHudMessageId
//   *(a1 + 1200)  = 7                      ; mLastPlayedEvent.miAction     = 7
//   *(a1 + 1196)  = 3                      ; mLastPlayedEvent.miComponentType = 3
//   *(a1 + 1228)  = 0.5                    ; mfTimeSinceLastTrigger = 0.5 (armed:
//                                          ;   IsReTrigger's guard is `< 0.5`, so a
//                                          ;   freshly attached effect never reports
//                                          ;   a re-trigger)
//   *(a1 + 1220)  = 0 (64-bit)             ; mLastReceivedHudMessage
//   4x over v5 = a1+640 stepping 92:       ; maGameModeVoices[4]
//       *(v5 - 4) = 1.0 ; *v5 = 1.0 ; *(v5 + 4) = 3
//                                          ; mfClientVolume / mfClientPitch /
//                                          ; mu8MixerOutput = 3
//   3x over v6 = a1+551:                   ; maVoices[3]
//       *(v6 - 3) = 3   ; *v6++ = 0        ; mau8MixerOutputs = 3, mau8ChokeGroups = 0
//   the MusicStream block (native +0x3A0..+0x3FF) reset to stopped/silent,
//   LP 96000 Hz, priority 2, no pause/queue, stages/output slot 0
//   the standalone slipstream Average (+0x400..+0x42F) zeroed
//   return 1
//
// The X360 does NOT call the base EffectBase::Attach here: it inlines the two
// base stores (the +14 counter and the +36 word). Expressed by name as the base
// call, which performs exactly those.
// ---------------------------------------------------------------------------
bool HUDEffect::Attach()
{
    if (!CgsSound::Logic::EffectBase::Attach())
        return false;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    // No null test: ARTIST loads the module (+0x28) and its global data and calls
    // ChangeWithDefault unconditionally (0x8269C400..0x8269C40C), as the PS3 body does.
    mHudMessageData.ChangeWithDefault(lpModule->GetGlobalData().HudMessages());

    // The "nothing has been played yet" sentinel the X360 seeds: component type 3
    // and action 7 are outside the 1/2 range Notify handles, so the first real
    // event can never match mLastPlayedEvent.
    mLastPlayedEvent.miAdditionalInformation = 0;   // (+0xC is layout padding: ARTIST never stores it)
    mLastPlayedEvent.mHudMessageId           = 0;
    mLastPlayedEvent.miAction                = 7;
    mLastPlayedEvent.miComponentType         = 3;
    mfTimeSinceLastTrigger                   = 0.5f;
    mLastReceivedHudMessage                  = 0;

    for (s32 liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)
    {
        maGameModeVoices[liVoice].mfClientVolume = 1.0f;
        maGameModeVoices[liVoice].mfClientPitch  = 1.0f;
        maGameModeVoices[liVoice].mu8MixerOutput = 3;
    }
    for (s32 liVoice = 0; liVoice < E_NUM_VOICES; ++liVoice)
    {
        mau8MixerOutputs[liVoice] = 3;
        mau8ChokeGroups[liVoice]  = 0;
    }

    // ARTIST writes the MusicStream fields directly, without changing its
    // CreateParams. The checkpoint Prepare(u32) resets those same stream fields;
    // Attach additionally resets the two stage words. ARTIST stores nothing at +0x3F4
    // (mbInternalPause) here: its byte stores in this block run +0x3F5..+0x3F8.
    mMusicStream.ResetVoiceStages();
    (void)mMusicStream.Prepare(2);

    // This Average is distinct from GameModeData::mEventScoreDelta (which starts
    // at +0x430). X360 Attach stores the mean first, then its ten samples, then cursor:
    // that is Average::Flush(0.0f) (0x8269C4D8..0x8269C4F8, u8 counted loop).
    mSlipstreamAverage.Flush(0.0f);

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
    UpdateGameModeHud(static_cast<Module::SoundLogicModule*>(mpLogicModule));   // @0x82703818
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
    Module::SoundLogicModule* lpModule =
        static_cast<Module::SoundLogicModule*>(mpLogicModule);
    Module::Io::LogicInputBuffer* lpInputBuffer = lpModule->GetBrnInputStructure();
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameMode =
        lpInputBuffer->GetGameModeInterface();
    const BrnSound::Logic::FrameInformation& lrFrame = lpModule->GetFrameInformation();
    const s32 liMode = lpGameMode->miCurrentGameModeType;
    const bool lbSlipstreamMode =
        liMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN ||
        liMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE ||
        liMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END;

    if (lrFrame.mbInConvoy && !mMusicStream.IsPlayingOrQueued() && lbSlipstreamMode)
    {
        const CgsSound::Playback::Name lStreamName(
            static_cast<uintptr_t>(CgsSound::Playback::Name::MakeHash("SlipStream")));
        mMusicStream.Queue(lStreamName, mpLogicModule, 17);
        // The X360 passes tag 24 directly; DecFIGS' enum currently names 0..23.
        PlaySound(static_cast<ePresentationSampleTags>(24), 17);
    }
    else if (!lrFrame.mbInConvoy && mMusicStream.IsPlayingOrQueued())
    {
        mMusicStream.StopAndUnqueue(1.0f);
    }

    Streaming::StreamingStateManager* lpStreamingStateManager =
        static_cast<Streaming::StreamingStateManager*>(
            lpModule->GetEnvironment().GetStateManager(6));
    mMusicStream.Update(lpStreamingStateManager, afDeltaTime);

    const s32 liModeAfterStreamUpdate = lpGameMode->miCurrentGameModeType;
    const bool lbSlipstreamModeAfterStreamUpdate =
        liModeAfterStreamUpdate == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN ||
        liModeAfterStreamUpdate == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE ||
        liModeAfterStreamUpdate == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END;

    if (lbSlipstreamModeAfterStreamUpdate)
    {
        f32 lfSlipstreamAmount = 0.0f;
        Module::Io::LogicInputBuffer* lpVehicleInputBuffer =
            lpModule->GetBrnInputStructure();
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*
            lpVehicleInterface = lpVehicleInputBuffer->GetVehicleInterface();
        // ARTIST @0x82701DD8 copies the read-locked input interface into its
        // 0x28F0-byte stack value via the existing 0x826BB258 copy constructor.
        BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface
            lrVehicles(*lpVehicleInterface);
        const s32 liFrontCarIndex = lrFrame.miCarInFrontIndex;

        if (liFrontCarIndex != -1 && lrVehicles.IsPlayerCarActive() &&
            lrVehicles.IsRaceCarActive(static_cast<EActiveRaceCarIndex>(liFrontCarIndex)) &&
            !lrVehicles.GetPlayerRaceCarState()->mbCrashing)
        {
            CGS_ASSERT_AT(liFrontCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                       "Invalid RaceCarIndex", CGS_ARTIST_BRNHUDEFFECT_FILE, 888);
            const BrnPhysics::Vehicle::RaceCarState* lpFrontCar =
                lrVehicles.GetRaceCarState(
                    static_cast<EActiveRaceCarIndex>(liFrontCarIndex));
            CGS_ASSERT_AT(lpFrontCar != 0,
                       "Cannot find the RaceCarState for the Car in front of the player in the convoy", CGS_ARTIST_BRNHUDEFFECT_FILE, 890);

            const Vector3 lFrontVelocity = lpFrontCar->mLinearVelocity;
            const Vector3 lFrontDirection = rw::math::vpu::NormalizeFast(lFrontVelocity);
            const Vector3 lFrontPredictedPosition =
                lpFrontCar->mTransform.Pos() + lFrontDirection * 2.0f;
            const Vector3 lPlayerPosition = lrVehicles.GetPlayerPosition();
            // ARTIST passes these positions in v1/v2 despite the older helper's
            // velocity-oriented local names; v3 is the negated front direction.
            lfSlipstreamAmount = static_cast<f32>(GetSlipstreamAmount(
                lPlayerPosition, lFrontPredictedPosition, -lFrontDirection));
        }

        mSlipstreamAverage.Record(lfSlipstreamAmount);
        SetMixerInputValue(1, lrFrame.mbInConvoy ? 0x7FFF : 0);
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
// THE SCORING INTERFACE IS AN OPAQUE BLOB IN THIS TREE (u8 mData[0xAB0], the exact bytes
// SetScoringInterface XMemCpy's), so the five fields these bodies read are reached through
// the file-local cursor below, at the console's own offsets. It is a fixed-width POD block
// -- no member widens on the host -- so the offsets stay valid; this is the same
// external-record boundary the committed GUI states use over their opaque event payloads.
// ---------------------------------------------------------------------------
namespace
{
    // The five ScoringOutputInterface fields the HUD audio reads, at the offsets the X360
    // bodies load them from. Named for what their readers do with them.
    struct ScoringCursor
    {
        const u8* mpBase;

        s32 Word(u32 luOffset) const
        {
            return *reinterpret_cast<const s32*>(mpBase + luOffset);
        }
        f32 Float(u32 luOffset) const
        {
            return *reinterpret_cast<const f32*>(mpBase + luOffset);
        }

        // UpdateStuntRun @0x82701598
        s32 StuntComboMultiplier() const { return Word(0xA70u); }   // *(a2 + 2672)
        s32 StuntRunSentinel()     const { return Word(0xA7Cu); }   // *(a2 + 2684), -1 == idle
        s32 StuntScore()           const { return Word(0xA80u); }   // *(a2 + 2688)

        // The event clock. ⭐ These four are NAMED on the producer side -- the same words
        // are GameStateModuleIO::ScoringOutputInterface's mfModeTimeElapsed (+0xA90),
        // mfModeTimeRemaining (+0xA94, which BrnGameStateModule.cpp calls "THE number the
        // stunt-run HUD clock counts down"), mfCurrentTargetModeTime (+0xA98) and
        // mbTimerActive (+0xAA8), written by GameStateModule::CopyScoringDataToOutput
        // behind ScoringSystem::IsTimeLimitActive(). The SOUND side keeps the block opaque
        // on purpose, hence this cursor; the offsets are the producer's own.
        // UpdateGameModeHud's mode-5 arm takes the remaining time as (duration - elapsed)
        // @0x82702800; UpdateRoadRage and UpdateStuntRun read +0xA94 directly.
        f32 EventElapsed()   const { return Float(0xA90u); }        // v6[676]
        f32 TimeRemaining()  const { return Float(0xA94u); }        // *(a2 + 2708)
        f32 EventDuration()  const { return Float(0xA98u); }        // v6[678]
        bool IsTimedEvent()  const { return mpBase[0xAA8u] != 0; }  // *(v6 + 2728)
    };

    // DWARF BrnHUDEffect.cpp:30..39: KF_RE_TRIGGER_TIME is the one const (a literal: ARTIST
    // .rdata 0x82004A20); the stunt-rate thresholds, the tick spacing and the showtime boost
    // threshold are plain float32_t with internal linkage (ARTIST writable .data, in
    // declaration order, each loaded from memory).
    const f32 KF_RE_TRIGGER_TIME         = 10.0f;   // cpp:30, flt_82004A20 -- the countdown window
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
        // [DIAG] NOT IN THE X360 BINARY -- the cue witness (BRN_HUD_SOUND_DIAG=1).

        PlaySound(lTag, au8MixerOutput);
    }
}

// ---- UpdateEventTimeRemaining   @ 0x826FE400 ------------------------------------
// The shared countdown cue: tick once per whole second as the clock falls through the last
// afWindow seconds. The X360 floors the time with an `fsel` pair rather than a call, and
// that floor is the whole trick -- mEventTimeRemaining holds the FLOORED value, so
// "current < previous" is true exactly once per second rather than every frame.
//
// The sample INDEX is the second itself, clamped into the tag's own first/last range, so a
// bank with N samples counts down the last N seconds and repeats the last one below that.
void HUDEffect::UpdateEventTimeRemaining(f32 afTimeRemaining, f32 afWindow,
                                         ePresentationSampleTags aeTag, u8 au8MixerOutput)
{
    mGameModeData.mEventTimeRemaining.mPreviousValue =
        mGameModeData.mEventTimeRemaining.mCurrentValue;

    // X360 0x826FE41C..0x826FE438: the branchless round-to-integer idiom (`fsel` picks the
    // round magic for a non-negative input and 0.0 otherwise, then `x - magic + magic`, then
    // a second `fsel` corrects a round-up back down). For a NON-NEGATIVE input that is a
    // floor; for a negative one the first fsel selects 0.0, so the value passes through
    // unrounded. Both halves are spelled out rather than replaced with std::floor, because
    // std::floor would turn a negative clock into the NEXT whole second down and change
    // which frame the "current < previous" edge lands on.
    const f32 lfFloored = (afTimeRemaining >= 0.0f)
        ? static_cast<f32>(static_cast<s32>(afTimeRemaining))
        : afTimeRemaining;
    mGameModeData.mEventTimeRemaining.mCurrentValue = lfFloored;

    const f32 lfPrevious = mGameModeData.mEventTimeRemaining.mPreviousValue;
    if (lfFloored >= 0.0f && lfFloored <= afWindow &&
        lfFloored < lfPrevious && (lfFloored - lfPrevious) > -2.0f)
    {
        Attrib::Gen::sampletags lTags(
            const_cast<Attrib::Collection*>(
                const_cast<Attrib::RefSpec&>(
                    static_cast<Module::SoundLogicModule*>(mpLogicModule)
                        ->GetSampleTags(4u)).GetCollection()), 0);

        const u32 luTag   = static_cast<u32>(aeTag);
        const s16 li16First = *static_cast<const s16*>(lTags.FirstIndices(luTag));
        const s16 li16Last  = lTags.LastIndices(luTag);

        BrnEffectObject::SampleTag lSampleTag;
        lSampleTag.mfVolume = *static_cast<const f32*>(lTags.Volumes(luTag));
        lSampleTag.miSampleIndex = static_cast<s16>(CgsSound::Utils::IntClamp(
            static_cast<s32>(lfFloored) + li16First, li16First, li16Last));

        PlaySound(lSampleTag, au8MixerOutput);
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
    if (lpInputBuffer->GetVehicleInterface()->IsPlayerCarActive())
    {
        const EActiveRaceCarIndex lePlayerIndex = lpInputBuffer->GetVehicleInterface()->GetPlayerActiveRaceCarIndex();   // :705
        const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostInfo =
            lpInputBuffer->GetVehicleInterface()->GetBoostOutputInfoN(lePlayerIndex);                                    // :706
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
void HUDEffect::UpdateRoadRage(const Module::Io::RootInputBuffer::ScoringOutputInterface* apScoring)
{
    const ScoringCursor lScoring = { reinterpret_cast<const u8*>(apScoring) };

    UpdateEventTimeRemaining(lScoring.TimeRemaining(), KF_RE_TRIGGER_TIME,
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
void HUDEffect::UpdateStuntRun(const Module::Io::RootInputBuffer::ScoringOutputInterface* apScoring)
{
    const ScoringCursor lScoring = { reinterpret_cast<const u8*>(apScoring) };

    Module::SoundLogicModule* lpModule =
        static_cast<Module::SoundLogicModule*>(mpLogicModule);
    const Module::Io::RootInputBuffer::GuiAudioEventResults* lpResults =
        lpModule->GetBrnInputStructure()->GetGuiAudioEventResults();

    // The live stunt score, or zero while the run is idle (the -1 sentinel).
    mGameModeData.mStuntScore.Update(
        lScoring.StuntRunSentinel() == -1 ? 0 : lScoring.StuntScore());
    mGameModeData.mEventScoreDelta.Record(
        static_cast<f32>(mGameModeData.mStuntScore.mCurrentValue -
                         mGameModeData.mStuntScore.mPreviousValue));

    // ⚠️ THE TICK RATE COMES FROM THE *RESULT* SCORE WHEN ONE IS LANDING, and from the
    // running average otherwise. The X360 takes the result delta only when the result score
    // went UP from a non-zero previous value -- i.e. while a landed run is counting up.
    const s32 liPreviousResult = mGameModeData.mStuntResultScore.mCurrentValue;
    mGameModeData.mStuntResultScore.Update(lpResults->miStuntResultScore);
    f32 lfRate;
    if (mGameModeData.mStuntResultScore.mCurrentValue > liPreviousResult &&
        liPreviousResult > 0)
    {
        lfRate = static_cast<f32>(mGameModeData.mStuntResultScore.mCurrentValue -
                                  mGameModeData.mStuntResultScore.mPreviousValue);
    }
    else
    {
        lfRate = mGameModeData.mEventScoreDelta.GetAverage();
    }

    if (mGameModeData.mfTimeSinceScoreTick > KF_STUNT_TICK_SPACING)
    {
        s32 leTag = -1;
        if (lfRate >= KF_STUNT_DELTA_FAST)
        {
            leTag = E_SPLICE_STUNT_SCORE_FAST;
        }
        else if (lfRate >= KF_STUNT_DELTA_MEDIUM)
        {
            leTag = E_SPLICE_STUNT_SCORE_MEDIUM;
        }
        else if (lfRate >= KF_STUNT_DELTA_SLOW)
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
    if (lScoring.StuntComboMultiplier() > 1)
    {
        if (mLastReceivedHudMessage == KU_HUD_MESSAGE_STUNT_MULTIPLIER)
        {
            mLastReceivedHudMessage = 0;
            mGameModeData.mStuntComboMultiplier.Update(lScoring.StuntComboMultiplier());

            Attrib::Gen::sampletags lTags(
                const_cast<Attrib::Collection*>(
                    const_cast<Attrib::RefSpec&>(
                        lpModule->GetSampleTags(4u)).GetCollection()), 0);

            const u32 luTag = static_cast<u32>(E_SPLICE_STUNT_MULTIPLIERS);
            const s16 li16First = *static_cast<const s16*>(lTags.FirstIndices(luTag));

            const s16 li16Last = lTags.LastIndices(luTag);

            BrnEffectObject::SampleTag lSampleTag;
            lSampleTag.mfVolume = *static_cast<const f32*>(lTags.Volumes(luTag));
            // X360 0x827017AC..0x827017D0: IntClamp(first - previous + current - 1,
            // first, last). The index walks the multiplier bank by HOW FAR the multiplier
            // moved, so x1->x2 and x3->x4 pick different samples, and the clamp keeps it
            // inside the tag's own range.
            lSampleTag.miSampleIndex = static_cast<s16>(CgsSound::Utils::IntClamp(
                li16First - mGameModeData.mStuntComboMultiplier.mPreviousValue +
                mGameModeData.mStuntComboMultiplier.mCurrentValue - 1,
                li16First, li16Last));

            PlaySound(lSampleTag, KU8_MIXER_OUTPUT_STUNT);
        }
    }
    else
    {
        mGameModeData.mStuntComboMultiplier.Update(lScoring.StuntComboMultiplier());
    }

    // ⚠️ THE TAG REALLY IS THE ROAD-RAGE ONE (X360 0x82701818 `li r6, 0x15`), on the STUNT
    // mixer output. Tag 21 is the generic last-ten-seconds countdown bank and all three
    // timed lanes reuse it -- E_SPLICE_EVENT_COUNTDOWN (14) is a different cue and is NOT
    // what any of these pass. Do not "correct" this to 14.
    UpdateEventTimeRemaining(lScoring.TimeRemaining(), KF_RE_TRIGGER_TIME,
                             E_SPLICE_ROAD_RAGE_COUNT_DOWN, KU8_MIXER_OUTPUT_STUNT);
}

// ---- UpdateGameModeHud   @ 0x82702670 -------------------------------------------
// The lane's dispatcher. The mode numbers are the scoring system's, taken from the input
// buffer's GameModeOutputInterface: its word at +0x08 is the CURRENT mode and the one at
// +0x00 is the mode the block was last reset for.
void HUDEffect::UpdateGameModeHud(Module::SoundLogicModule* apModule)
{
    CGS_ASSERT_AT(apModule != 0, "lpLogicModule", CGS_ARTIST_BRNHUDEFFECT_FILE, 542);                       // cpp:542
    CGS_ASSERT(apModule->GetBrnInputStructure(), "mpBrnLogicInputBuffer");

    Module::Io::RootInputBuffer* lpInputBuffer = apModule->GetBrnInputStructure();
    const Module::Io::RootInputBuffer::GameModeOutputInterface* lpGameMode =
        lpInputBuffer->GetGameModeInterface();
    const Module::Io::RootInputBuffer::ScoringOutputInterface* lpScoring =
        lpInputBuffer->GetScoringInterface();
    CGS_ASSERT_AT(lpGameMode && lpScoring,
               "( lpGameModeInterface ) && ( lpScoringInterface )", CGS_ARTIST_BRNHUDEFFECT_FILE, 547);   // cpp:547
    if (!lpGameMode || !lpScoring)
    {
        return;
    }

    const s32 liCurrentMode = lpGameMode->miCurrentGameModeType;

    // A new mode starts from a clean block -- otherwise the first frame's score delta is
    // the whole of the previous event's score.
    if (liCurrentMode != lpGameMode->miPreviousGameModeType)
    {
        mGameModeData.Reset();
    }

    // [DIAG] NOT IN THE X360 BINARY -- opt-in witness (BRN_HUD_SOUND_DIAG=1) that this
    // lane is being reached AND which mode it dispatched to. It fires on CHANGE only, so
    // a whole event costs one line.

    switch (liCurrentMode)
    {
    case KI_MODE_OFFLINE_SHOWTIME:
    case KI_MODE_ONLINE_SHOWTIME:
        UpdateShowtime(lpScoring);
        break;

    case KI_MODE_ROAD_RAGE:
        UpdateRoadRage(lpScoring);
        break;

    case KI_MODE_BURNING_ROUTE:
    {
        const ScoringCursor lScoring = { reinterpret_cast<const u8*>(lpScoring) };
        if (lScoring.IsTimedEvent())
        {
            UpdateEventTimeRemaining(lScoring.EventDuration() - lScoring.EventElapsed(),
                                     KF_RE_TRIGGER_TIME,
                                     E_SPLICE_ROAD_RAGE_COUNT_DOWN,
                                     KU8_MIXER_OUTPUT_ROAD_RAGE);
        }
        break;
    }

    case KI_MODE_STUNT_ATTACK:
        UpdateStuntRun(lpScoring);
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
    const u32 luSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());   // ARTIST dword_8300866C, 0x826E7304 / 0x826E73E8
    const u32 luSplicerPitchName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));

    for (s32 liVoice = 0; liVoice < E_NUM_VOICES; ++liVoice)
    {
        CgsSound::Logic::VoiceWrapper& lrVoice = maVoices[liVoice];
        lrVoice.Update();

        const s32 liState = lrVoice.GetState();
        if (liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED ||
            liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE)
            continue;

        CGS_ASSERT_AT(mau8MixerOutputs[liVoice] <= 0x12,
                   "mau8MixerOutputs[ liVoice ] <= AttribSys::Enums::HudOutput::KI_MAX_VALUE", CGS_ARTIST_BRNHUDEFFECT_FILE, 129);
        const f32 lfGain = GetMixerOutputValue(mau8MixerOutputs[liVoice],
                                               Nicotine::DMixIO::DMX_VOL) / 32767.0f;
        if (lrVoice.HasLiveVoice())
            lrVoice.SetGain(0, lfGain, &luSendName);

    }

    for (s32 liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)
    {
        CustomHudVoice& lrHudVoice = maGameModeVoices[liVoice];
        lrHudVoice.mVoice.Update();

        const s32 liState = lrHudVoice.mVoice.GetState();
        if (liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED ||
            liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE)
            continue;

        CGS_ASSERT_AT(lrHudVoice.mu8MixerOutput <= 0x12,
                   "lHudVoice.mu8MixerOutput <= AttribSys::Enums::HudOutput::KI_MAX_VALUE", CGS_ARTIST_BRNHUDEFFECT_FILE, 143);
        const f32 lfGain = GetMixerOutputValue(lrHudVoice.mu8MixerOutput,
                                               Nicotine::DMixIO::DMX_VOL) / 32767.0f;
        if (lrHudVoice.mVoice.HasLiveVoice())
        {
            lrHudVoice.mVoice.SetGain(0, lrHudVoice.mfClientVolume * lfGain, &luSendName);
            lrHudVoice.mVoice.SetParameter(0, lrHudVoice.mfClientPitch, &luSplicerPitchName);
        }
    }

    SetMixerInputValue(0, 0);

    mMusicStream.SetVolume(
        GetMixerOutputValue(mMusicStream.GetOutputSlot(),
                            Nicotine::DMixIO::DMX_VOL) / 32767.0f);
    mMusicStream.SetHighPassFreq(0.0f);
    mMusicStream.SetLowPassFreq(96000.0f);
}

// ---------------------------------------------------------------------------
// HUDEffect::IsReTrigger(const GuiAudioEvent*) const  @ 0x82686858
//
//   assert( lpAudioEvent );                                  ; cpp:371
//   lfSince = mfTimeSinceLastTrigger;
//   if ( lpAudioEvent->miComponentType == 1 )
//       return lfSince < 0.5 && lpAudioEvent->mHudMessageId.low
//                                 == mLastPlayedEvent.mHudMessageId.low;
//   return lfSince < 0.5
//       && lpAudioEvent->miComponentType         == mLastPlayedEvent.miComponentType
//       && lpAudioEvent->miAction                == mLastPlayedEvent.miAction
//       && lpAudioEvent->miAdditionalInformation == mLastPlayedEvent.miAdditionalInformation;
//
// The X360 compares only the LOW word of the CgsID in the type-1 arm
// (`a2[5] == *(a1 + 1220)`, i.e. the second word of each 8-byte id). Kept.
// ---------------------------------------------------------------------------
bool HUDEffect::IsReTrigger(const GuiAudioEventRecord* apAudioEvent) const
{
    CGS_ASSERT_AT(apAudioEvent != 0, "lpAudioEvent", CGS_ARTIST_BRNHUDEFFECT_FILE, 371);
    if (!apAudioEvent)
        return false;

    if (mfTimeSinceLastTrigger >= 0.5f)
        return false;

    if (apAudioEvent->miComponentType == 1)
    {
        return static_cast<u32>(apAudioEvent->mHudMessageId) ==
               static_cast<u32>(mLastPlayedEvent.mHudMessageId);
    }

    return apAudioEvent->miComponentType == mLastPlayedEvent.miComponentType &&
           apAudioEvent->miAction == mLastPlayedEvent.miAction &&
           apAudioEvent->miAdditionalInformation ==
               mLastPlayedEvent.miAdditionalInformation;
}

// ---------------------------------------------------------------------------
// HUDEffect::FindEventMapping(...)  @ 0x82686928  (DWARF cpp:402)
//
//   assert( lpAudioEvent );                                          ; cpp:422
//   assert( component.NumMappings() < 256, "Component reported N mappings,
//           which is too many." );                                   ; cpp:424
//   if ( lpAudioEvent->miAction != 0 ) return false;   ; only action 0 maps
//   for ( i = 0; i < component.NumMappings(); ++i )
//       if ( component.MessageIds(i).low == lpAudioEvent->mHudMessageId.low ) {
//           liFirst = component.SpliceIndices(i);
//           liLast  = component.LastSpliceIndices(i);
//           liRange = liLast - liFirst + 1;             ; twllei 0 / twlgei -1 ==
//                                                        ; the PPC divide-by-zero +
//                                                        ; overflow traps on `%`
//           ariSpliceIndex   = mau8RoundRobins[i] % liRange + liFirst;
//           ++mau8RoundRobins[i];
//           aru8MixerOutput  = component.MixerOutputs(i);
//           aru8ChokeGroup   = component.ChokeGroups(i);
//           return true;                                ; loop exits on the flag
//       }
//   return false;
//
// Like IsReTrigger, only the LOW word of each 8-byte MessageIds element is
// compared (`*(v24 + 4)`), against the GuiAudioEvent's own low word.
// ---------------------------------------------------------------------------
bool HUDEffect::FindEventMapping(const Attrib::Gen::presentationcomponent& arComponent,
                                 const GuiAudioEventRecord* apAudioEvent,
                                 s32& ariSpliceIndex, u8& aru8MixerOutput,
                                 u8& aru8ChokeGroup)
{
    CGS_ASSERT_AT(apAudioEvent != 0, "lpAudioEvent", CGS_ARTIST_BRNHUDEFFECT_FILE, 422);
    if (!apAudioEvent)
        return false;

    const u32 luNumMappings = arComponent.NumMappings();
    CGS_ASSERT(luNumMappings < static_cast<u32>(KI_MAX_MAPPINGS),
               "Component reported too many mappings.");

    if (apAudioEvent->miAction != 0)
        return false;

    const u32 luWantedId = static_cast<u32>(apAudioEvent->mHudMessageId);
    for (u32 luMapping = 0; luMapping < luNumMappings; ++luMapping)
    {
        if (static_cast<u32>(arComponent.MessageIds(luMapping)) != luWantedId)
            continue;

        const s32 liFirstSplice = static_cast<s32>(arComponent.SpliceIndices(luMapping));
        const s32 liLastSplice  = static_cast<s32>(arComponent.LastSpliceIndices(luMapping));
        const s32 liRange = liLastSplice - liFirstSplice + 1;
        if (liRange <= 0)
            return false;   // the console TRAPS here (twllei); a bad table is data-side

        ariSpliceIndex = (mau8RoundRobins[luMapping] % liRange) + liFirstSplice;
        ++mau8RoundRobins[luMapping];
        aru8MixerOutput = arComponent.MixerOutputs(luMapping);
        aru8ChokeGroup  = arComponent.ChokeGroups(luMapping);
        return true;
    }
    return false;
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

// ---------------------------------------------------------------------------
// HUDEffect::Notify(const MessageHeader*)  @ 0x826F5F68  (DWARF cpp:234)
//
//   assert( lpMessageHeader );                                       ; cpp:256
//   assert( GetEventId() == E_SOUNDMESSAGE_GUIAUDIO_EVENT );          ; cpp:257
//   switch ( event.miComponentType ) {
//     case 1:   ; a HUD MESSAGE -- look the CgsID up in the mapping table
//       lbFound = FindEventMapping(mHudMessageData, &event, liSplice,
//                                  lu8MixerOutput, lu8ChokeGroup);
//       if ( event.miAction == 0 )  mLastReceivedHudMessage = event.mHudMessageId;
//       break;
//     case 2:   ; a PAUSE/GUI COMPONENT -- no table, a fixed two-splice pair
//       if ( (module dispatch slot 0 flag & 2) == 0 ) {
//           lu8ChokeGroup  = 0;
//           lu8MixerOutput = 3;
//           liSplice       = event.miAction ? 2 : 1;
//           lbFound        = true;
//       }
//       break;
//   }
//   if ( !lbFound ) return;
//   if ( IsReTrigger(&event) ) return;                ; the 0.5 s guard
//   liFreeVoice = GetFreeVoice(lu8ChokeGroup);
//   if ( liFreeVoice == -1 ) return;
//   assert( liFreeVoice >= 0 );                                      ; cpp:315
//   assert( liFreeVoice < E_NUM_VOICES );                            ; cpp:316
//   mLastPlayedEvent        = event;          ; three ld/std pairs @0x826F61E8..
//   mfTimeSinceLastTrigger  = 0.0;
//   maVoices[liFreeVoice].Create({ module, 0, ~SplicerFactory::SK_NAME~,
//                                  SplicerVoiceSpec,
//                                  &stateManager->GetPresentationSpliceBank(), 0,
//                                  ~SplicerPlayerVoice::Slot~, Send01, submix 1,
//                                  0, 0, sendIndex 0 });
//   maVoices[liFreeVoice].Play(liSplice);
//   if ( live voice ) SetParameter(0 /* ~SplicerPlayerVoice::Pitch~ */, 1.0);
//   mau8MixerOutputs[liFreeVoice] = lu8MixerOutput;
//   mau8ChokeGroups[liFreeVoice]  = lu8ChokeGroup;
//   SetMixerInputValue(0, 0x7FFF);            ; claim the HUD mixer input
//
// The CreateParams stack image is @0x826F61C4..0x826F6270 and the splice bank is
// `*(mpState + 0x24) + 0xBC` == StateManager::mPresentationSpliceBank, the same
// Content the committed PresentationEffect::Play uses.
//
// The original byte_82FFB8D0 gates the received/re-trigger lines through the
// Sound component's combined sink, independently of the optional PC witness.
// ---------------------------------------------------------------------------
void HUDEffect::Notify(const CgsSound::Io::MessageHeader* apMessageHeader)
{
    CGS_ASSERT_AT(apMessageHeader != 0, "lpMessageHeader", CGS_ARTIST_BRNHUDEFFECT_FILE, 256);
    if (!apMessageHeader)
        return;
    CGS_ASSERT_AT(apMessageHeader->GetEventId() == 5,
               "lpMessageHeader->GetEventId() == E_SOUNDMESSAGE_GUIAUDIO_EVENT", CGS_ARTIST_BRNHUDEFFECT_FILE, 257);
    if (apMessageHeader->GetEventId() != 5)
        return;

    const CgsSound::Io::Message<GuiAudioEventRecord>* lpMessage =
        static_cast<const CgsSound::Io::Message<GuiAudioEventRecord>*>(apMessageHeader);
    const GuiAudioEventRecord& lrEvent = lpMessage->mData;
    char lacMessageId[24];
    CgsIDUnCompress(lrEvent.mHudMessageId, lacMessageId);
    if (KB_HUD_SPEW_MESSAGES)
        BrnSound::Debug::DebugComponent::mLogCombined << "[HUD] Received "
            << lacMessageId << "\tat [" << mfRunningTime << "].\n";

    bool lbFound        = false;
    s32  liSpliceIndex  = 0;
    u8   lu8MixerOutput = 3;
    u8   lu8ChokeGroup  = 0;

    if (lrEvent.miComponentType == 1)
    {
        lbFound = FindEventMapping(mHudMessageData, &lrEvent, liSpliceIndex,
                                   lu8MixerOutput, lu8ChokeGroup);
        if (lrEvent.miAction == 0)
            mLastReceivedHudMessage = lrEvent.mHudMessageId;
    }
    else if (lrEvent.miComponentType == 2)
    {
        // ARTIST @0x826F60B0 tests bit 1 of the module dispatch flags. The mixer
        // slot is the constant 3 already in r10 (`stb r10` @0x826F60DC).
        // Hex-Rays incorrectly aliases that register with the module flags load.
        const BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<const BrnSound::Module::SoundLogicModule*>(GetLogicModule());
        if (lpModule && (lpModule->GetFrameInformation().maPaused.GetBitField(0) & 2u) == 0)
        {
            lu8ChokeGroup  = 0;
            lu8MixerOutput = 3;
            liSpliceIndex  = (lrEvent.miAction != 0) ? 2 : 1;
            lbFound        = true;
        }
    }

    if (!lbFound)
    {

        return;
    }

    if (IsReTrigger(&lrEvent))
    {
        if (KB_HUD_SPEW_MESSAGES)
            BrnSound::Debug::DebugComponent::mLogCombined << "[HUD] Ignoring "
                << lacMessageId << "\tat [" << mfRunningTime << "] due to re-trigger.\n";

        return;
    }

    const s32 liFreeVoice = GetFreeVoice(lu8ChokeGroup);
    if (liFreeVoice == -1)
    {

        return;
    }
    CGS_ASSERT_AT(liFreeVoice >= 0, "liFreeVoice >= 0", CGS_ARTIST_BRNHUDEFFECT_FILE, 315);
    CGS_ASSERT_AT(liFreeVoice < E_NUM_VOICES, "liFreeVoice < E_NUM_VOICES", CGS_ARTIST_BRNHUDEFFECT_FILE, 316);

    mLastPlayedEvent       = lrEvent;
    mfTimeSinceLastTrigger = 0.0f;

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    BuildSplicerVoiceParams(lParams);

    maVoices[liFreeVoice].Create(lParams);
    maVoices[liFreeVoice].Play(static_cast<u32>(liSpliceIndex));
    if (maVoices[liFreeVoice].HasLiveVoice())
    {
        const u32 luSplicerPitchName = static_cast<u32>(
            CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Pitch~"));
        maVoices[liFreeVoice].SetParameter(0, 1.0f, &luSplicerPitchName);
    }
    mau8MixerOutputs[liFreeVoice] = lu8MixerOutput;
    mau8ChokeGroups[liFreeVoice]  = lu8ChokeGroup;
    SetMixerInputValue(0, 0x7FFF);

}

// ---------------------------------------------------------------------------
// The splicer-voice CreateParams both voice lanes build (the X360 emits the same
// twelve stack stores in Notify @0x826F61C4 and PlaySound @0x826F6338; the
// factory / spec / slot / send names and the presentation splice bank are
// identical, only the target wrapper differs).
// ---------------------------------------------------------------------------
void HUDEffect::BuildSplicerVoiceParams(CgsSound::Logic::VoiceWrapper::CreateParams& arParams)
{
    GlobalStateManager* lpGlobal = static_cast<GlobalStateManager*>(
        GetStateBase() ? GetStateBase()->GetStateManager() : 0);

    arParams.Clear();
    arParams.mpLogicModule = GetLogicModule();
    arParams.mFactoryName  = static_cast<u32>(
        CgsSound::Playback::SplicerFactory::SK_NAME.GetValue());
    arParams.mVoiceSpecName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("SplicerVoiceSpec"));
    arParams.mpContent       = lpGlobal ? &lpGlobal->GetPresentationSpliceBank() : 0;
    arParams.mContentSpecName = 0;
    arParams.mSlotName = static_cast<u32>(
        CgsSound::Playback::Name::MakeHash("~SplicerPlayerVoice::Slot~"));
    arParams.mSendName = static_cast<u32>(
        CgsSound::Playback::K_DefaultSendName.GetValue());
    arParams.mSubMixVoiceID = 1;
    arParams.miSendIndex    = 0;
}

// ---------------------------------------------------------------------------
// HUDEffect::PlaySound(const SampleTag&, u8)  @ 0x826F6338  (DWARF cpp:911)
//
// The GAME-MODE lane's voice start (score ticks, countdown, stunt/showtime
// stings). Picks a maGameModeVoices[] slot whose wrapper state is FINISHED or
// IDLE, creates the same splicer voice Notify does, plays the tag's sample
// index, and stamps the slot's client volume/pitch/mixer output:
//   liSlot = -1;
//   for i in 0..3: if ( state == FINISHED || state == IDLE ) liSlot = i;
//   if ( liSlot == -1 ) return;                ; every game-mode voice busy
//   maGameModeVoices[liSlot].mVoice.Create({...same params as Notify...});
//   maGameModeVoices[liSlot].mVoice.Play(arTag.miSampleIndex);
//   maGameModeVoices[liSlot].mfClientVolume = arTag.mfVolume;
//   maGameModeVoices[liSlot].mfClientPitch  = 1.0;
//   maGameModeVoices[liSlot].mu8MixerOutput = au8MixerOutput;
//
// The X360's slot scan keeps the LAST free slot it sees (it assigns without
// breaking out), so a run of free slots picks the highest index. Kept verbatim.
// ---------------------------------------------------------------------------
void HUDEffect::PlaySound(const BrnEffectObject::SampleTag& arTag, u8 au8MixerOutput)
{
    s32 liSlot = -1;
    for (s32 liVoice = 0; liVoice < E_NUM_GAME_MODE_VOICES; ++liVoice)
    {
        const s32 liState = maGameModeVoices[liVoice].mVoice.GetState();
        if (liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_FINISHED ||
            liState == CgsSound::Logic::VoiceWrapper::E_UPDATE_STAGE_IDLE)
            liSlot = liVoice;
    }
    if (liSlot == -1)
        return;

    CgsSound::Logic::VoiceWrapper::CreateParams lParams;
    BuildSplicerVoiceParams(lParams);

    CustomHudVoice& lrHudVoice = maGameModeVoices[liSlot];
    lrHudVoice.mVoice.Create(lParams);
    lrHudVoice.mVoice.Play(static_cast<u32>(arTag.miSampleIndex));
    lrHudVoice.mfClientVolume = arTag.mfVolume;
    lrHudVoice.mfClientPitch  = 1.0f;
    lrHudVoice.mu8MixerOutput = au8MixerOutput;

}

} // namespace Logic
} // namespace BrnSound
