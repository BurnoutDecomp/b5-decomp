// ============================================================================
// CgsAemsInterfaceImplementation.cpp -- CgsSound::Playback::AemsRWSamplePlayer dtor.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x826A2E80
//   (CgsSound::Playback::AemsRWSamplePlayer::`scalar deleting destructor')
//
//   *this = vtable;                  // off_820AB14C
//   if (a2 & 1) operator delete(this);
//
// The destructor reads NO data members -- every member of AemsRWSamplePlayer is a
// trivially-destructible pointer / float / double / enum / byte, and the base
// Snd9::IAemsSamplePlayer destructor is empty -- so the only work is the vtable store
// (which the compiler emits as part of running the destructor) plus the conditional
// operator delete (the scalar-deleting thunk). Defining the class destructor
// out-of-line emits exactly that sequence; the body is empty.
//
// NOTE: this TU owns the destructor only. The ctor and the Release/Pause/Unpause/
// SetInput/SetAzimuth/GetOutputs overrides are their own (not-yet-done) TUs and
// resolve at consolidation against this shared home.
// ============================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/AEMS/CgsAemsInterfaceImplementation.cpp"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsInterfaceImplementation.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsPlayerVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsEnvironment.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GetDefaultRwacSystem + RwacLock
#include "rw/audio/core/PlugIn.h"           // System / PlugInRegistry (GetPlugInHandle)
#include "rw/audio/core/DecoderRegistry.h"  // DecoderRegistry (the Xas/Xas1 registrations)
#include "rw/audio/core/Xas1Dec.h"          // Xas1Dec::GetDecoderDesc
#include "rw/audio/core/XasDec.h"           // XasDec::GetDecoderDesc
#include "rw/audio/core/Gain.h"             // the four live descriptor registrations
#include "rw/audio/core/plugins/Pan2D.h"
#include "rw/audio/core/Rechannel.h"
#include "rw/audio/core/Resample.h"         // LIVE with the phase-E callback wave
#include "rw/audio/core/Route.h"
#include "rw/audio/core/Send.h"
#include "rw/audio/core/SubMix.h"
#include "rw/audio/core/plugins/SndPlayer1.h"
#include "rw/audio/core/Voice.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace CgsSound
{
namespace Playback
{
    namespace
    {
        void AddStage(rw::audio::core::PlugInConfig* apStages, u32& arStage,
                      void* apContext, uintptr_t auHandle, u32 auOutputChannels)
        {
            apStages[arStage].pConstructorParams = apContext;
            apStages[arStage].plugInHandle = reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(auHandle);
            apStages[arStage].outputChannels = auOutputChannels;
            ++arStage;
        }
    }

    AemsRWSamplePlayer::AemsRWSamplePlayer(
        Environment& arEnvironment, AemsPlayerVoice* apPlayerVoice)
        : mEnvironment(arEnvironment),
          mpPlayerVoice(apPlayerVoice),
          mPitch(1.0f),
          mVol(1.0f),
          mDryLevel(1.0f),
          mWetLevel(0.0f),
          mRequestHandle(-1.0f),
          mSampleLength(0.0)
    {
        // ARTIST 0x8268A0DC..0x8268A124 initializes the voice links and plug-ins.
        // The factory assigns mpRwacSystem and the azimuth history when it configures the player.
        mpNext = 0;
        mpVoice = 0;
        mpSndPlayer = 0;
        mpResample = 0;
        mpSendWet = 0;
        mpGain = 0;
        mPauseState = PAUSESTATE_UNPAUSED;
        mNumChannels = 0;
        mNumPannerVoices = 0;
        for (int i = 0; i < sizeof(mpPannerVoice) / sizeof(mpPannerVoice[0]); ++i)
            mpPannerVoice[i] = 0;
        for (int i = 0; i < sizeof(mpPan2D) / sizeof(mpPan2D[0]); ++i)
            mpPan2D[i] = 0;

        CGS_ASSERT_AT(mpPlayerVoice, "mpPlayerVoice", CGS_ARTIST_FILE, 97);
        mpPlayerVoice->AddSamplePlayer(this);
    }

    // ------------------------------------------------------------------------
    // AemsRWSampleFactory ctor @ 0x826C26B8  (AEMS-cascade slice 2; the full
    // store-order decode is progress/scratch_dossiers/aems_factory_cascade_codex.md).
    // Console order: provisional IAems vptr, Factory base at overall +4 (its
    // AddFactory registers the SUBOBJECT pointer), final vptr pair (host:
    // compiler-emitted), then -- under the locked global system -- the plug-in
    // registry cache, six descriptor registrations, two handle lookups, the
    // Xas/Xas1 decoder registrations, the unlock, and the three config records.
    //
    // FLAG [the descriptor-record deferral, the RWAC-ctor precedent]: the six
    // RegisterPlugInRunTime calls (orders 9-14: Gain @0x82B97350 -> +0x3C,
    // Pan2D @0x82B984E8 -> +0x40, Route @0x82B9B258 -> +0x44, SndPlayer1
    // @0x82B9BE60 -> +0x4C, Rechannel @0x82B9A718 -> +0x50, Resample
    // @0x82B9A850 -> +0x54) CANNOT run: every vendor getter still returns a
    // placeholder single-pointer static, and registering one scribbles the
    // record's link fields over neighbouring globals (measured on the RWAC
    // pass). The handle members stay 0 until the PlugInDescRunTime records are
    // built host-side; GetPlugInHandle on the empty registry likewise returns
    // null into the two lookup members -- every consumer null-checks through
    // its guarded failure path.
    // ------------------------------------------------------------------------
    AemsRWSampleFactory::AemsRWSampleFactory(Name aName, Environment& arEnvironment)
        : Factory(aName, arEnvironment)
    {
        // ARTIST 0x826C2708..0x826C2710: the System singleton is read directly and locked with
        // System::Lock; System::Unlock follows the decoder registrations (0x826C27FC). No
        // RwacLock guard and no GetDefaultRwacSystem call appear in this body.
        rw::audio::core::System* lpSystem = rw::audio::core::System::GetInstance();
        lpSystem->Lock();
        {

            mpPlugInRegistry = rw::audio::core::System::GetPlugInRegistry(lpSystem);

            // Orders 9-14: the six descriptor registrations. FOUR are LIVE
            // (descriptor-record wave: real host records; RegisterPlugInRunTime
            // dupe-detects against the RWAC pass and hands back the existing
            // node, exactly the console behaviour). Route (record un-recovered)
            // and SndPlayer1 (no PC home) stay FLAG-deferred at 0.
            // Resample went LIVE with the phase-E callback wave 2026-08-28 (its
            // Process @0x82B9F3E8 and the raw-decoded LinearInterpolate
            // @0x82B9A918 are bodied); because the RWAC pass registers the same
            // record first, this call takes the console's dupe-detect path and
            // returns that existing node -- which is exactly the handle this
            // member is supposed to hold.
            mGainHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::Gain::GetPlugInDescRunTime())));       // @0x82B97350 -> +0x3C
            mPan2DHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::Pan2D::GetPlugInDescRunTime())));      // @0x82B984E8 -> +0x40
            mRouteHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::Route::GetPlugInDescRunTime())));     // @0x82B9B258 -> +0x44
            mSndPlayer1Handle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::SndPlayer1::GetPlugInDescRunTime()))); // @0x82B9BE60 -> +0x4C
            mRechannelHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::Rechannel::GetPlugInDescRunTime())));  // @0x82B9A718 -> +0x50
            mResampleHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->RegisterPlugInRunTime(
                    reinterpret_cast<rw::audio::core::PlugInDescRunTime*>(
                        rw::audio::core::Resample::GetPlugInDescRunTime())));   // @0x82B9A850 -> +0x54

            // Orders 15-16: the two handle lookups ('Sen0' 0x53656E30 -> +0x48,
            // 'Sub0' 0x53756230 -> +0x58). Read-only walks; null on the
            // still-empty registry.
            mSendHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->GetPlugInHandle(0x53656E30));
            mSubMixHandle = reinterpret_cast<uintptr_t>(
                mpPlugInRegistry->GetPlugInHandle(0x53756230));

            // The decoder registrations (real typed records): XasDec @0x82B91E80
            // then Xas1Dec @0x82B91E90 through RegisterDecoder @0x82B67CB0.
            rw::audio::core::DecoderRegistry* lpDecoderRegistry =
                rw::audio::core::System::GetDecoderRegistry(lpSystem);
            lpDecoderRegistry->RegisterDecoder(rw::audio::core::XasDec::GetDecoderDesc());
            lpDecoderRegistry->RegisterDecoder(rw::audio::core::Xas1Dec::GetDecoderDesc());
        }
        lpSystem->Unlock();

        // Orders 17-25: the three plug-in config records, exact console store
        // values -- {0, SubMix handle, 1ch}, {0, Pan2D handle, 6ch},
        // {0, Send handle, 6ch}. (The console's +0x18/+0x24/+0x30 handle loads
        // reload the members stored above.)
        maAemsSubMixPlugInConfig[0].mpInitialValue  = 0;
        maAemsSubMixPlugInConfig[0].muPlugInHandle  = mSubMixHandle;
        maAemsSubMixPlugInConfig[0].mu8ChannelCount = 1;
        maAemsSubMixPlugInConfig[1].mpInitialValue  = 0;
        maAemsSubMixPlugInConfig[1].muPlugInHandle  = mPan2DHandle;
        maAemsSubMixPlugInConfig[1].mu8ChannelCount = 6;
        // ARTIST 0x826C2834 stores the Send handle before its initial value.
        maAemsSubMixPlugInConfig[2].muPlugInHandle  = mSendHandle;
        maAemsSubMixPlugInConfig[2].mpInitialValue  = 0;
        maAemsSubMixPlugInConfig[2].mu8ChannelCount = 6;
    }

    // ------------------------------------------------------------------------
    // FLAG (DEFER) -- the two IAems-surface virtuals (own console bodies:
    // CreateInstance @0x826C28A0, Release with it). Emitting the class vtable
    // (the ctor above) demands link homes; each is an honest null/no-op until
    // the sample-player creation slice lands (its consumer is the Snd9 AEMS
    // layer's per-sample voice bring-up -- content-gated, nothing reaches it
    // before the content campaign).
    // ------------------------------------------------------------------------
    Snd9::IAemsSamplePlayer* AemsRWSampleFactory::CreateInstance(
        void* apParams, int aiNumOutputs, const int* apOutputs,
        const char* apcName, int aiValue,
        const Snd9::AemsPlayerInputAccessor* apAccessor)
    {
        CGS_ASSERT(apParams, "apParams");
        CGS_ASSERT(apAccessor, "apAccessor");
        if (!apParams || !apAccessor)
            return 0;

        Handle<Voice> lhVoice = GetEnvironment().GetVoice(
            static_cast<u32>(apAccessor->GetValueByType(
                Snd9::IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST)));
        Voice* lpBaseVoice = lhVoice.GetObject();
        if (!lpBaseVoice)
            return 0;
        AemsPlayerVoice* lpPlayerVoice =
            static_cast<AemsPlayerVoice*>(lpBaseVoice);

        rw::audio::core::System* lpSystem = GetDefaultRwacSystem();
        void* lpMemory = lpSystem->Alloc(
            static_cast<u32>(sizeof(AemsRWSamplePlayer)),
            "AemsRWSamplePlayer", 16, 0);
        if (!lpMemory)
        {
            return 0;
        }

        AemsRWSamplePlayer* lpPlayer = ::new (lpMemory)
            AemsRWSamplePlayer(GetEnvironment(), lpPlayerVoice);
        lpPlayer->mpRwacSystem = lpSystem;

        rw::audio::core::SndPlayer1::FileInfo lFileInfo = {};
        rw::audio::core::SndPlayer1::GetFileInfo(apParams, &lFileInfo);
        lpPlayer->mNumChannels = lFileInfo.numChannels;
        if (lFileInfo.sampleRate)
            lpPlayer->mSampleLength = static_cast<f64>(lFileInfo.numSamples) /
                                      static_cast<f64>(lFileInfo.sampleRate);
        CGS_ASSERT(lpPlayer->mNumChannels >= 1 &&
                   lpPlayer->mNumChannels <= AemsRWSamplePlayer::KU_MAX_SAMPLE_CHANNELS,
                   "mNumChannels");
        if (lpPlayer->mNumChannels < 1 ||
            lpPlayer->mNumChannels > AemsRWSamplePlayer::KU_MAX_SAMPLE_CHANNELS)
        {
            lpPlayer->Release();
            return 0;
        }

        f32 lfOne = 1.0f;
        rw::audio::core::PlugInConfig laMain[10] = {};
        u32 luStage = 0;
        const u32 luChannels = lpPlayer->mNumChannels;
        AddStage(laMain, luStage, &lfOne, mSndPlayer1Handle, luChannels);
        AddStage(laMain, luStage, 0, mRechannelHandle, luChannels);
        AddStage(laMain, luStage, 0, mResampleHandle, luChannels);
        AddStage(laMain, luStage, 0, mGainHandle, luChannels);
        if (luChannels == 1)
        {
            AddStage(laMain, luStage, 0, mPan2DHandle, 6);
            AddStage(laMain, luStage, 0, mSendHandle, 6);
        }
        else
        {
            for (u32 luChannel = 0; luChannel < luChannels; ++luChannel)
                // ARTIST 826C2B24..28: each Route sees every source channel.
                AddStage(laMain, luStage, 0, mRouteHandle, luChannels);
        }

        rw::audio::core::PlugIn** lppMainPlugins = 0;
        lpPlayer->mpVoice = rw::audio::core::Voice::CreateInstance(
            0, static_cast<int>(luStage), laMain, &lppMainPlugins, lpSystem);
        if (!lpPlayer->mpVoice)
        {
            lpPlayer->Release();
            return 0;
        }

        lpPlayer->mpSndPlayer = lppMainPlugins[0];
        lpPlayer->mpResample = lppMainPlugins[2];
        lpPlayer->mpGain = lppMainPlugins[3];
        rw::audio::core::PlugIn::SetAttribute(lpPlayer->mpResample, 0, 1.0f);
        rw::audio::core::PlugIn::SetAttribute(lpPlayer->mpGain, 0, 1.0f);
        rw::audio::core::Voice::SetPriority(
            lpPlayer->mpVoice, static_cast<f32>(aiNumOutputs) * 0.01f);

        rw::audio::core::SubMix* lpInternalSubmix =
            reinterpret_cast<rw::audio::core::SubMix*>(
                lpPlayerVoice->GetInternalSubmix());
        if (luChannels == 1)
        {
            lpPlayer->mNumPannerVoices = 1;
            lpPlayer->mpPan2D[0] = lppMainPlugins[4];
            // ARTIST 826C2D08 leaves mpSendWet null. The dry Send stays
            // local (r30 at 826C2F60), so wet controls cannot mute it.
            rw::audio::core::PlugIn* lpDrySend = lppMainPlugins[5];
            if (apOutputs)
            {
                const f32 lfAzimuth = static_cast<f32>(apOutputs[0]) *
                                      0.0054931641f;
                rw::audio::core::PlugIn::SetAttribute(
                    lpPlayer->mpPan2D[0], 0, lfAzimuth);
                lpPlayer->mafPreviousAzimuths[0] = lfAzimuth;
            }
            void* lapTarget[1] = { lpInternalSubmix };
            lpDrySend->Event(0, lapTarget);
        }
        else
        {
            lpPlayer->mNumPannerVoices = static_cast<u8>(
                luChannels == 6 ? 5 : luChannels);
            for (u32 luChannel = 0;
                 luChannel < lpPlayer->mNumPannerVoices; ++luChannel)
            {
                rw::audio::core::PlugInConfig laPanner[3] = {};
                for (u32 luConfig = 0; luConfig < 3; ++luConfig)
                {
                    laPanner[luConfig].pConstructorParams =
                        maAemsSubMixPlugInConfig[luConfig].mpInitialValue;
                    laPanner[luConfig].plugInHandle = reinterpret_cast<
                        rw::audio::core::PlugInDescRunTime*>(
                            maAemsSubMixPlugInConfig[luConfig].muPlugInHandle);
                    laPanner[luConfig].outputChannels =
                        maAemsSubMixPlugInConfig[luConfig].mu8ChannelCount;
                }
                rw::audio::core::PlugIn** lppPannerPlugins = 0;
                lpPlayer->mpPannerVoice[luChannel] =
                    rw::audio::core::Voice::CreateInstance(
                        1, 3, laPanner, &lppPannerPlugins, lpSystem);
                if (!lpPlayer->mpPannerVoice[luChannel])
                    continue;
                // ARTIST 826C2DE8/2E08 uses the main voice priority.
                rw::audio::core::Voice::SetPriority(
                    lpPlayer->mpPannerVoice[luChannel],
                    static_cast<f32>(aiNumOutputs) * 0.01f);
                lpPlayer->mpPan2D[luChannel] = lppPannerPlugins[1];
                if (apOutputs)
                {
                    const f32 lfAzimuth = static_cast<f32>(apOutputs[luChannel]) *
                                          0.0054931641f;
                    rw::audio::core::PlugIn::SetAttribute(
                        lpPlayer->mpPan2D[luChannel], 0, lfAzimuth);
                    lpPlayer->mafPreviousAzimuths[luChannel] = lfAzimuth;
                }
                void* lapTarget[1] = { lpInternalSubmix };
                // ARTIST 0x826C2E74 calls PlugIn::Event for the send.
                lppPannerPlugins[2]->Event(0, lapTarget);

                rw::audio::core::RouteConnectEvent lRoute = {};
                lRoute.mpSubMix = reinterpret_cast<rw::audio::core::SubMix*>(
                    lppPannerPlugins[0]);
                lRoute.mfGain0 = static_cast<f32>(luChannel);
                lRoute.mfGain1 = 0.0f;
                lRoute.mfGain2 = 1.0f;
                // ARTIST 0x826C2EB0 dispatches through the route's event slot.
                lppMainPlugins[4 + luChannel]->Event(0, &lRoute);
            }
            if (luChannels == 6)
            {
                rw::audio::core::RouteConnectEvent lRoute = {};
                lRoute.mpSubMix = lpInternalSubmix;
                lRoute.mfGain0 = 5.0f;
                lRoute.mfGain1 = 5.0f;
                lRoute.mfGain2 = 1.0f;
                lppMainPlugins[9]->Event(0, &lRoute);
            }
        }

        rw::audio::core::SndPlayer1::PlayLegacyParams lPlay = {};
        lPlay.startTime = 0.0;
        lPlay.streamFileOffset = static_cast<f64>((std::max)(aiValue, 0));
        lPlay.pStreamFilePath = apcName;
        lPlay.pRamData = apParams;
        lPlay.streamPoolGuid = 0;
        lPlay.expelMode = 1.0f;
        lpPlayer->mpSndPlayer->Event(0, &lPlay);
        lpPlayer->mRequestHandle = lPlay.requestHandle;

        return lpPlayer;
    }
    // The console body @0x8284CB38 is a bare `blr` (raw 4E 80 00 20) -- an ICF-shared
    // empty function. This empty body is therefore the FAITHFUL one, not a stub:
    // verified 2026-08-28 by the AEMS control-surface decode, which resolved the
    // AemsRWSampleFactory vtable and read the slot's bytes directly.
    void AemsRWSampleFactory::Release()
    {
    }

    // ------------------------------------------------------------------------
    // FLAG (DEFER) -- the AemsRWSamplePlayer control-surface virtuals ("own
    // TUs" per the header). Mounting this TU emits the player vtable, which
    // demands link homes; no player is ever CONSTRUCTED until the AEMS
    // sample-player creation slice (CreateInstance above returns null), so each
    // is an honest unreachable no-op until its console body is reconstructed.
    //
    // ⭐ ALL SIX ARE NOW LOCATED (2026-08-28 AEMS control-surface decode). The
    // player vtable is off_820AD960 and every slot has a REAL console body:
    //     Release     @0x826A2EC8
    //     Pause       @0x8268A970
    //     Unpause     @0x8268AA18
    //     SetInput    @0x8268A180
    //     SetAzimuth  @0x8268A510
    //     GetOutputs  @0x8268A7E8
    // The load-bearing shape is also resolved: these drive the underlying voice's
    // plug-in graph through PlugIn::SetAttribute -- SetInput writes Resample /
    // Gain / Send attribute 0, SetAzimuth writes Pan2D attribute 0, and
    // GetOutputs reads SndPlayer1 attributes 0/1/2. (Notably there is NO Pan2D1
    // path, so an AEMS player pans through Pan2D, not the newer shape.)
    // They stay unbodied only because nothing constructs a player yet; body them
    // with the AEMS sample-player creation slice, when SndPlayer1 lands.
    // ------------------------------------------------------------------------
    // ARTIST 0x826A2EC8 (and the PS3 body): each released handle is cleared, the panner
    // voices are only walked when there is more than one (signed index, the count re-read
    // after every release), and the memory goes back to the audio-core System singleton
    // (PS3 rw::audio::core::System::spInstance, read through System::GetInstance(); ARTIST 0x83271928), not mpRwacSystem.
    void AemsRWSamplePlayer::Release()
    {
        if (mpPlayerVoice)
        {
            mpPlayerVoice->RemoveSamplePlayer(this);
            mpPlayerVoice = 0;
        }
        if (mpVoice)
        {
            rw::audio::core::Voice::Release(mpVoice);
            mpVoice = 0;
        }
        if (mNumPannerVoices > 1)
        {
            for (s32 liVoice = 0; liVoice < mNumPannerVoices; ++liVoice)
            {
                if (mpPannerVoice[liVoice])
                    rw::audio::core::Voice::Release(mpPannerVoice[liVoice]);
            }
        }
        this->~AemsRWSamplePlayer();
        rw::audio::core::System::GetInstance()->Free(this, 0);
    }

    void AemsRWSamplePlayer::Pause()
    {
        CGS_ASSERT_AT(mPauseState == PAUSESTATE_UNPAUSED,
            "mPauseState == PAUSESTATE_UNPAUSED",
                CGS_ARTIST_FILE,
                355 /* ARTIST 0x8268A99C */);
        rw::audio::core::PlugIn::SetAttribute(mpGain, 0, 0.0f);
        if (mpSendWet)
            rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, 0.0f);
        rw::audio::core::PlugIn::SetAttribute(mpResample, 0, 0.0f);
        mPauseState = PAUSESTATE_PAUSED;
    }

    void AemsRWSamplePlayer::Unpause()
    {
        // ARTIST 0x8268AA30 tests UNPAUSED here too (`cmpwi 0`, message 0x820AD98C): the
        // original asserts the same condition as Pause, kept as the console has it.
        CGS_ASSERT_AT(mPauseState == PAUSESTATE_UNPAUSED,
            "mPauseState == PAUSESTATE_UNPAUSED",
                CGS_ARTIST_FILE,
                371 /* ARTIST 0x8268AA40 */);
        rw::audio::core::PlugIn::SetAttribute(mpGain, 0, mDryLevel * mVol);
        if (mpSendWet)
            rw::audio::core::PlugIn::SetAttribute(mpSendWet, 0, mWetLevel * mVol);
        rw::audio::core::PlugIn::SetAttribute(mpResample, 0, mPitch);
        mPauseState = PAUSESTATE_UNPAUSED;
    }

    void AemsRWSamplePlayer::SetInput(
        Snd9::IAemsSamplePlayer::InputSelector inputSelector, int value)
    {
        CGS_ASSERT_AT(mPauseState == PAUSESTATE_UNPAUSED, "mPauseState == PAUSESTATE_UNPAUSED",
                      CGS_ARTIST_FILE, 148);

        switch (inputSelector)
        {
        case Snd9::IAemsSamplePlayer::PLAYER_INPUT_PITCHMULT:
        {
            float fvalue = static_cast<f32>(value) * 0.000244140625f /* 0x820AA8F4 */;
            if (mfPreviousPitch != fvalue)
            {
                CGS_ASSERT_AT(mpRwacSystem, "mpRwacSystem", CGS_ARTIST_FILE, 158);
                mfPreviousPitch = fvalue;
                mpResample->SetAttribute(mpRwacSystem, 0, fvalue);
            }
            break;
        }

        case Snd9::IAemsSamplePlayer::PLAYER_INPUT_VOL:
            mVol = static_cast<f32>(value) * 3.05185094e-05f /* 0x820AA8F8 */;
            if (mpGain)
            {
                f32 lfDry = mDryLevel * mVol;
                if (mfPreviousDry != lfDry)
                {
                    CGS_ASSERT_AT(mpRwacSystem, "mpRwacSystem", CGS_ARTIST_FILE, 181);
                    mfPreviousDry = lfDry;
                    mpGain->SetAttribute(mpRwacSystem, 0, lfDry);
                }
            }
            if (mpSendWet)
            {
                f32 lfWet = mWetLevel * mVol;
                if (mfPreviousWet != lfWet)
                {
                    CGS_ASSERT_AT(mpRwacSystem, "mpRwacSystem", CGS_ARTIST_FILE, 194);
                    mfPreviousWet = lfWet;
                    mpSendWet->SetAttribute(mpRwacSystem, 0, lfWet);
                }
            }
            break;

        case Snd9::IAemsSamplePlayer::PLAYER_INPUT_AZIMUTH:
            CGS_FAIL_AT("false", CGS_ARTIST_FILE, 205);
            break;

        case Snd9::IAemsSamplePlayer::PLAYER_INPUT_FXWET0:
            mWetLevel = static_cast<f32>(value) * 3.05185094e-05f /* 0x820AA8F8 */;
            if (mpSendWet)
            {
                f32 lfWet = mVol * mWetLevel;
                if (mfPreviousWet != lfWet)
                {
                    mfPreviousWet = lfWet;
                    mpSendWet->SetAttribute(mpRwacSystem, 0, lfWet);
                }
            }
            break;

        case Snd9::IAemsSamplePlayer::PLAYER_INPUT_DRYLEVEL:
            mDryLevel = static_cast<f32>(value) * 3.05185094e-05f /* 0x820AA8F8 */;
            if (mpGain)
            {
                f32 lfDry = mVol * mDryLevel;
                if (mfPreviousDry != lfDry)
                {
                    CGS_ASSERT_AT(mpRwacSystem, "mpRwacSystem", CGS_ARTIST_FILE, 236);
                    mfPreviousDry = lfDry;
                    mpGain->SetAttribute(mpRwacSystem, 0, lfDry);
                }
            }
            break;
        }
    }

    void AemsRWSamplePlayer::SetAzimuth(int azimuth, int* pLegacyAzimuths)
    {
        CGS_ASSERT_AT(mPauseState == PAUSESTATE_UNPAUSED, "mPauseState == PAUSESTATE_UNPAUSED",
                      CGS_ARTIST_FILE, 263);

        // One row of six spacings for each channel count.
        const int* pAzimuthSpacings = &pLegacyAzimuths[6 * (mNumChannels - 1)];
        int numAzimuths = mNumPannerVoices;
        for (int i = 0; i < numAzimuths; ++i)
        {
            int channelAzimuth = (pAzimuthSpacings[i] + azimuth) & 0xFFFF;
            float fazimuth = static_cast<f32>(channelAzimuth) * 0.0054931641f /* 0x820AD9B0 */;
            if (mafPreviousAzimuths[i] != fazimuth)
            {
                mafPreviousAzimuths[i] = fazimuth;
                mpPan2D[i]->SetAttribute(mpRwacSystem, 0, fazimuth);
            }
        }
    }

    void AemsRWSamplePlayer::GetOutputs(int numOutputs, int* pValues)
    {
        CGS_ASSERT_AT(mPauseState == PAUSESTATE_UNPAUSED, "mPauseState == PAUSESTATE_UNPAUSED",
                      CGS_ARTIST_FILE, 286);

        for (int i = 0; i < numOutputs; ++i)
            pValues[i] = 0;

        // An expelled voice reports nothing.
        if (mpVoice->IsExpelled())
            return;
        if (mNumPannerVoices > 1)
        {
            for (int i = 0; i < mNumPannerVoices; ++i)
            {
                if (mpPannerVoice[i]->IsExpelled())
                    return;
            }
        }

        pValues[0] = 1;

        float currentRequest;
        mpSndPlayer->GetAttribute(0, &currentRequest);
        CGS_ASSERT_AT(currentRequest <= mRequestHandle, "currentRequest <= mRequestHandle", CGS_ARTIST_FILE, 322);
        if (currentRequest < mRequestHandle)
        {
            pValues[2] = 0;
            pValues[1] = static_cast<int>(mSampleLength * 1000.0);
        }
        else
        {
            double currentPosition;
            mpSndPlayer->GetAttribute(1, &currentPosition);
            double sampleLength;
            mpSndPlayer->GetAttribute(2, &sampleLength);
            pValues[2] = static_cast<int>(currentPosition * 1000.0);
            pValues[1] = static_cast<int>((mSampleLength - currentPosition) * 1000.0);
        }
    }
}
}

#undef CGS_ARTIST_FILE
