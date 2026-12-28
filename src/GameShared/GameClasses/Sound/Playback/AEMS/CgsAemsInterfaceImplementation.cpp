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
            mGainHandle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Gain::GetPlugInDescRunTime());       // @0x82B97350 -> +0x3C
            mPan2DHandle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Pan2D::GetPlugInDescRunTime());      // @0x82B984E8 -> +0x40
            mRouteHandle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Route::GetPlugInDescRunTime());     // @0x82B9B258 -> +0x44
            mSndPlayer1Handle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::SndPlayer1::GetPlugInDescRunTime()); // @0x82B9BE60 -> +0x4C
            mRechannelHandle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Rechannel::GetPlugInDescRunTime());  // @0x82B9A718 -> +0x50
            mResampleHandle = mpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::Resample::GetPlugInDescRunTime());   // @0x82B9A850 -> +0x54

            // Orders 15-16: the two handle lookups ('Sen0' 0x53656E30 -> +0x48,
            // 'Sub0' 0x53756230 -> +0x58). Read-only walks; null on the
            // still-empty registry.
            mSendHandle = mpPlugInRegistry->GetPlugInHandle(0x53656E30);
            mSubMixHandle = mpPlugInRegistry->GetPlugInHandle(0x53756230);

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
        mAemsSubMixPlugInConfig[0].pConstructorParams = 0;
        mAemsSubMixPlugInConfig[0].plugInHandle  = mSubMixHandle;
        mAemsSubMixPlugInConfig[0].outputChannels = 1;
        mAemsSubMixPlugInConfig[1].pConstructorParams = 0;
        mAemsSubMixPlugInConfig[1].plugInHandle  = mPan2DHandle;
        mAemsSubMixPlugInConfig[1].outputChannels = 6;
        // ARTIST 0x826C2834 stores the Send handle before its initial value.
        mAemsSubMixPlugInConfig[2].plugInHandle  = mSendHandle;
        mAemsSubMixPlugInConfig[2].pConstructorParams = 0;
        mAemsSubMixPlugInConfig[2].outputChannels = 6;
    }

    // ------------------------------------------------------------------------
    // FLAG (DEFER) -- the two IAems-surface virtuals (own console bodies:
    // CreateInstance @0x826C28A0, Release with it). Emitting the class vtable
    // (the ctor above) demands link homes; each is an honest null/no-op until
    // the sample-player creation slice lands (its consumer is the Snd9 AEMS
    // layer's per-sample voice bring-up -- content-gated, nothing reaches it
    // before the content campaign).
    // ------------------------------------------------------------------------
    // DWARF CgsAemsInterfaceImplementation.cpp:460; statements in the order of the PS3 line table.
    Snd9::IAemsSamplePlayer* AemsRWSampleFactory::CreateInstance(
        void* lpRamSample, int lnSamplePriority, const int* lpSampleAzimuths,
        const char* pStreamFilePath, int streamFileOffset,
        const Snd9::AemsPlayerInputAccessor* lpInputs)
    {
        CGS_ASSERT_AT(lpRamSample, "lpRamSample", CGS_ARTIST_FILE, 464);

        Handle<AemsPlayerVoice> lAemsPlayerVoice = GetEnvironment().GetVoice(
            lpInputs->GetValueByType(Snd9::IAemsSamplePlayer::PLAYER_INPUT_USER_FIRST));
        if (!lAemsPlayerVoice)
            return 0;

        void* pMem = rw::audio::core::System::GetInstance()->Alloc(
            sizeof(AemsRWSamplePlayer), "AemsRWSamplePlayer", 16, 0);
        AemsRWSamplePlayer* lpThis = new (pMem) AemsRWSamplePlayer(GetEnvironment(), &*lAemsPlayerVoice);

        rw::audio::core::SndPlayer1::FileInfo fileInfo;
        rw::audio::core::SndPlayer1::GetFileInfo(lpRamSample, &fileInfo);
        lpThis->mNumChannels = fileInfo.numChannels;
        lpThis->mSampleLength = static_cast<double>(fileInfo.numSamples) / static_cast<double>(fileInfo.sampleRate);
        CGS_ASSERT_STREAM_AT(lpThis->mNumChannels >= 1 && lpThis->mNumChannels <= AemsRWSamplePlayer::MAX_SAMPLE_CHANNELS,
            "AEMS - Sample data must be no more than 6 channels.", CGS_ARTIST_FILE, 496);

        // The main voice's stages: the player, the channel remap, the pitch and the gain, then one Pan2D and
        // the dry Send (mono) or one Route per channel. ARTIST has no wet Send here (the PS3 has).
        const unsigned char MAINVOICE_MAX_INDEX = 14;
        rw::audio::core::PlugInConfig mainPlugInConfig[MAINVOICE_MAX_INDEX];
        int plugInIndex = 0;
        int mainSndPlayerIndex = plugInIndex;
        mainPlugInConfig[mainSndPlayerIndex].plugInHandle = mSndPlayer1Handle;
        mainPlugInConfig[mainSndPlayerIndex].pConstructorParams = 0;
        mainPlugInConfig[mainSndPlayerIndex].outputChannels = lpThis->mNumChannels;
        plugInIndex++;
        int mainRechannelIndex = plugInIndex;
        mainPlugInConfig[mainRechannelIndex].plugInHandle = mRechannelHandle;
        mainPlugInConfig[mainRechannelIndex].pConstructorParams = 0;
        mainPlugInConfig[mainRechannelIndex].outputChannels = lpThis->mNumChannels;
        plugInIndex++;
        int mainResampleIndex = plugInIndex;
        mainPlugInConfig[mainResampleIndex].plugInHandle = mResampleHandle;
        mainPlugInConfig[mainResampleIndex].pConstructorParams = 0;
        mainPlugInConfig[mainResampleIndex].outputChannels = lpThis->mNumChannels;
        plugInIndex++;
        int mainGainIndex = plugInIndex;
        mainPlugInConfig[mainGainIndex].plugInHandle = mGainHandle;
        mainPlugInConfig[mainGainIndex].pConstructorParams = 0;
        mainPlugInConfig[mainGainIndex].outputChannels = lpThis->mNumChannels;
        plugInIndex++;

        int mainRouteIndex[6];
        int mainPan2dIndex = -1;
        int mainSendDryIndex = -1;
        if (lpThis->mNumChannels > 1)
        {
            for (int i = 0; i < lpThis->mNumChannels; i++)
            {
                mainRouteIndex[i] = plugInIndex++;
                mainPlugInConfig[mainRouteIndex[i]].plugInHandle = mRouteHandle;
                mainPlugInConfig[mainRouteIndex[i]].pConstructorParams = 0;
                mainPlugInConfig[mainRouteIndex[i]].outputChannels = lpThis->mNumChannels;
                CGS_ASSERT_AT(plugInIndex <= MAINVOICE_MAX_INDEX, "plugInIndex <= MAINVOICE_MAX_INDEX", CGS_ARTIST_FILE, 562);
            }
        }
        else
        {
            mainPan2dIndex = plugInIndex;
            mainPlugInConfig[mainPan2dIndex].plugInHandle = mPan2DHandle;
            mainPlugInConfig[mainPan2dIndex].pConstructorParams = 0;
            mainPlugInConfig[mainPan2dIndex].outputChannels = 6;
            plugInIndex++;
            mainSendDryIndex = plugInIndex;
            mainPlugInConfig[mainSendDryIndex].plugInHandle = mSendHandle;
            mainPlugInConfig[mainSendDryIndex].pConstructorParams = 0;
            mainPlugInConfig[mainSendDryIndex].outputChannels = 6;
            plugInIndex++;
            CGS_ASSERT_AT(plugInIndex <= MAINVOICE_MAX_INDEX, "plugInIndex <= MAINVOICE_MAX_INDEX", CGS_ARTIST_FILE, 579);
        }

        rw::audio::core::PlugIn** mainPlugInPtrs;
        lpThis->mpVoice = rw::audio::core::Voice::CreateInstance(
            0, plugInIndex, mainPlugInConfig, &mainPlugInPtrs, rw::audio::core::System::GetInstance());
        if (!lpThis->mpVoice)
        {
            CGS_FAIL_AT("Failed to allocate Aems Voice", CGS_ARTIST_FILE, 589);
            rw::audio::core::Voice::Release(lpThis->mpVoice);
            return 0;
        }

        lpThis->mpSndPlayer = mainPlugInPtrs[mainSndPlayerIndex];
        lpThis->mpResample = mainPlugInPtrs[mainResampleIndex];
        lpThis->mpGain = mainPlugInPtrs[mainGainIndex];

        rw::audio::core::PlugIn::SetAttribute(lpThis->mpResample, 0, 1.0f);
        lpThis->mfPreviousPitch = 1.0f;
        rw::audio::core::PlugIn::SetAttribute(lpThis->mpGain, 0, 1.0f);
        lpThis->mfPreviousDry = 1.0f;

        rw::audio::core::PlugIn* pRoute[6];
        if (lpThis->mNumChannels > 1)
        {
            for (int i = 0; i < lpThis->mNumChannels; i++)
                pRoute[i] = mainPlugInPtrs[mainRouteIndex[i]];
        }

        // The sample priority is in hundredths (ARTIST 0x82002138).
        float fpriority = static_cast<float>(lnSamplePriority) * 0.01f;
        rw::audio::core::Voice::SetPriority(lpThis->mpVoice, fpriority);

        rw::audio::core::SndPlayer1::PlayParams playParams;
        playParams.startTime = 0.0;
        playParams.expelMode = 1.0f;
        playParams.pRamData = lpRamSample;
        playParams.pStreamFilePath = pStreamFilePath;
        playParams.streamFileOffset = static_cast<double>(streamFileOffset);
        if (playParams.streamFileOffset < 0.0)
            playParams.streamFileOffset = 0.0;
        lpThis->mpSndPlayer->Event(0, &playParams);
        lpThis->mRequestHandle = playParams.requestHandle;

        // ARTIST has no wet bus either (0x826C2D08).
        lpThis->mpSendWet = 0;

        lpThis->mNumPannerVoices = lpThis->mNumChannels;
        if (lpThis->mNumChannels == 6)
        {
            lpThis->mNumPannerVoices = 5;

            rw::audio::core::Route::ConnectByPointerParams connectByPointerParams;
            CGS_ASSERT_AT(lAemsPlayerVoice->GetInternalSubmix(), "lAemsPlayerVoice->GetInternalSubmix()", CGS_ARTIST_FILE, 688);
            connectByPointerParams.pSubMix = lAemsPlayerVoice->GetInternalSubmix();
            connectByPointerParams.sourceChannel = 5.0f; // ARTIST 0x820ABCD8
            connectByPointerParams.targetChannel = 5.0f;
            connectByPointerParams.numChannels = 1.0f;
            pRoute[5]->Event(0, &connectByPointerParams);
        }

        rw::audio::core::PlugIn* pSubMix[5];
        rw::audio::core::PlugIn* pSendDry[5];
        if (lpThis->mNumChannels > 1)
        {
            for (int i = 0; i < lpThis->mNumPannerVoices; i++)
            {
                rw::audio::core::PlugIn** subMixVoicePtrs;
                lpThis->mpPannerVoice[i] = rw::audio::core::Voice::CreateInstance(
                    1, 3, mAemsSubMixPlugInConfig, &subMixVoicePtrs, rw::audio::core::System::GetInstance());
                if (!lpThis->mpPannerVoice[i])
                {
                    rw::audio::core::Voice::Release(lpThis->mpVoice);
                    return 0;
                }

                pSubMix[i] = subMixVoicePtrs[0];
                lpThis->mpPan2D[i] = subMixVoicePtrs[1];
                pSendDry[i] = subMixVoicePtrs[2];
                rw::audio::core::Voice::SetPriority(lpThis->mpPannerVoice[i], fpriority);

                // 360 degrees over 65536 (ARTIST 0x820AD9B0).
                f32 lfAzimuth = static_cast<f32>(lpSampleAzimuths[i]) * 0.0054931641f;
                rw::audio::core::PlugIn::SetAttribute(lpThis->mpPan2D[i], 0, lfAzimuth);
                lpThis->mafPreviousAzimuths[i] = lfAzimuth;

                rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
                CGS_ASSERT_AT(lAemsPlayerVoice->GetInternalSubmix(), "lAemsPlayerVoice->GetInternalSubmix()", CGS_ARTIST_FILE, 764);
                connectByPointerParams.pSubMix = lAemsPlayerVoice->GetInternalSubmix();
                pSendDry[i]->Event(0, &connectByPointerParams);

                rw::audio::core::Route::ConnectByPointerParams routeConnectByPointerParams;
                routeConnectByPointerParams.pSubMix = pSubMix[i];
                routeConnectByPointerParams.sourceChannel = static_cast<float>(i);
                routeConnectByPointerParams.targetChannel = 0.0f;
                routeConnectByPointerParams.numChannels = 1.0f;
                pRoute[i]->Event(0, &routeConnectByPointerParams);
            }
        }
        else
        {
            lpThis->mpPan2D[0] = mainPlugInPtrs[mainPan2dIndex];
            pSendDry[0] = mainPlugInPtrs[mainSendDryIndex];

            f32 lfAzimuth = static_cast<f32>(lpSampleAzimuths[0]) * 0.0054931641f; // ARTIST 0x820AD9B0
            rw::audio::core::PlugIn::SetAttribute(lpThis->mpPan2D[0], 0, lfAzimuth);
            lpThis->mafPreviousAzimuths[0] = lfAzimuth;

            if (lAemsPlayerVoice->GetInternalSubmix())
            {
                rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
                CGS_ASSERT_AT(lAemsPlayerVoice->GetInternalSubmix(), "lAemsPlayerVoice->GetInternalSubmix()", CGS_ARTIST_FILE, 793);
                connectByPointerParams.pSubMix = lAemsPlayerVoice->GetInternalSubmix();
                pSendDry[0]->Event(0, &connectByPointerParams);
            }
        }

        lpThis->mpRwacSystem = rw::audio::core::System::GetInstance();
        return lpThis;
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
