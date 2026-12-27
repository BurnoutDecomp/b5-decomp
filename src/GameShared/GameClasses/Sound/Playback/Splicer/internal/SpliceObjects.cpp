#include "GameShared/GameClasses/Sound/Playback/Splicer/internal/SpliceObjects.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // RwacSystemLock, GetDefaultRwacSystem
#include "rw/audio/core/plugins/SndPlayer1.h"
#include "rw/audio/core/Send.h"   // Send::ConnectByPointerParams

#include "rw/math/fpu/scalar_operation.h"
#include <math.h>   // cos, fabsf
#include <string.h> // memset
#include <new>
#include <stdlib.h> // rand
#define CGS_ARTIST_SPLICEOBJECTS_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Splicer/internal/SpliceObjects.cpp"
// The audio-core System unlock engine entry (X360 rw::audio::core::System::Unlock),
// declared BY NAME here exactly as CgsEnvironment.cpp does (its lock twin lives in
// CgsGenericRwacFactory.h); bodied in the RWAC System TU.
namespace rw { namespace audio { namespace core {
    void RwacSystemUnlock( System* apSystem );
} } }

// ============================================================================
// SpliceObjects.cpp -- runtime splice / splice-sample playback objects.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is authoritative for
// every offset, side-effect and branch. Layout/type shape is DecFIGS DWARF gated on
// the X360 ledger (see SpliceObjects.h). The global SpliceManager instance is
// SpliceManager::spSpliceManager (X360 off_82FFB9F0); the process-wide RWAC System is fetched through
// CgsSound::Playback::GetDefaultRwacSystem (X360 off_83271928).
// ============================================================================

// SpliceObjects.cpp:8. A sample whose SPLICE_SampleRef azimuth equals this sentinel is a
// stereo sample (drawn from the stereo voice pool). X360 flt_820AA7B8.
static const f32 KI_STEREO_SAMPLE_AZIMUTH = -127.0f;

// The RWAC near-zero epsilon (2^-23 == FLT_EPSILON) the X360 uses to test a float against
// zero: |v| <= eps. Grounded in the sign-window compares in Play / GetEnvelopeVolume
// (flt_820AA114 = +eps, flt_82002514 = -eps).
static bool IsApproxZero( f32 afValue )
{
    return afValue <= 0.00000011920929f && afValue >= -0.00000011920929f;
}

// ARTIST expands it in Splice::Splice (0x826DB39C..0x826DB3B8): these seven members are set, the plug-in stages, the pitch /
// volume latches and the previous attributes are left as the block came.
SpliceSample::SpliceSample( SPLICE_SampleRef* lpdata,
                            rw::audio::core::PlugIn* lpSubMix )
    : mtTimeToTrigger( -1.0f )
    , mtTimeIntoPlayback( 0.0f )
    , mpData( lpdata )
{
    mpVoicePluginPair = 0;
    mbUsingDynamicVoice = false;
    mbStartVoice = false;
    mpSubMix = lpSubMix;
}

SpliceSample::~SpliceSample()
{
    FreeVoice();
}

StereoSpliceSample::StereoSpliceSample(
    SPLICE_SampleRef* apData, rw::audio::core::PlugIn* apSubMix )
    : SpliceSample( apData, apSubMix )
{
}

// @ 0x826A3930. Acquire a mono pooled voice or construct a dynamic fallback,
// then cache its send/resample/panner stages.
void SpliceSample::StartVoice()
{
    mtTimeIntoPlayback = 0.0f;
    if ( mpVoicePluginPair )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert =
            SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( "SpliceSample already has a voice!" );
    }

    mpVoicePluginPair = SpliceManager::Get()->AllocateMonoVoicePluginPair( this );
    if ( !mpVoicePluginPair )
    {
        rw::audio::core::System::GetInstance()->Lock();
        mpVoicePluginPair = &mDynamicVoicePluginPair;
        SpliceManager::Get()->CreateMonoVoice( &mDynamicVoicePluginPair );
        if ( !mpVoicePluginPair->mpVoice )
        {
            SpliceManager::AssertCallbackFunc lpfnAssert =
                SpliceManager::Get()->GetAssertCallbackFunction();
            if ( lpfnAssert )
                lpfnAssert( "Failed to dynamically create mono voice" );
        }
        mbUsingDynamicVoice = true;
        rw::audio::core::System::GetInstance()->Unlock();
    }

    if ( !mpVoicePluginPair )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert =
            SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( "No plugin pair" );
    }

    mpSendPlugIn = mpVoicePluginPair->mppPlugIn[3];
    mpResamplePlugIn = mpVoicePluginPair->mppPlugIn[1];
    mpPanningPlugIn = mpVoicePluginPair->mppPlugIn[2];
    mbStartVoice = true;
}

u32 SpliceSample::GetCpuTicks()
{
    return (mpVoicePluginPair && mpVoicePluginPair->mpVoice)
        ? static_cast<u32>(mpVoicePluginPair->mpVoice->miLastFrameCpuTicks) : 0u;
}

// ============================================================================
// SpliceSample::IsPlaying @ 0x8268B128
//
// A sample is playing if it is still waiting to trigger (mtTimeToTrigger > 0) or, once a
// voice exists, that voice's state is not "expelled" (state != 2). Reconstructed store-
// for-store from the X360 branch lattice.
// ============================================================================
bool SpliceSample::IsPlaying()
{
    if (mpVoicePluginPair == 0 && mtTimeToTrigger < 0.0f)
        return false;

    if (mpVoicePluginPair == 0 && mtTimeToTrigger > 0.0f)
        return true;

    if (mpVoicePluginPair != 0 && mtTimeToTrigger > 0.0f)
        return true;

    bool isplaying = false;
    if (mpVoicePluginPair && mpVoicePluginPair->mpVoice)
        isplaying = mpVoicePluginPair->mpVoice->mucState != 2;

    return isplaying;
}

// ============================================================================
// SpliceSample::GetEnvelopeVolume @ 0x8268B000
//
// Apply the sample's raised-cosine attack/decay envelope to arfVol in place. During the
// attack window (0 .. mfEnvAttack) the volume ramps in; past mfEnvDecay it ramps out and
// is clamped at 0. A zero attack/decay time (within FLT_EPSILON) disables that phase.
// ============================================================================
// DWARF (unity dump): parameter volumeenvelope, GetData(), rw::math::fpu::IsZero twice, an lCosine
// local per arm (cpp:595/603) from rw::math::fpu::Cos. ARTIST re-reads mpData for the decay phase
// (0x8268B0BC). Left: the attack/decay multiplies' operand order (fmuls f0,f13,f0 on ARTIST).
void SpliceSample::GetEnvelopeVolume( f32& volumeenvelope )
{
    if ( !rw::math::fpu::IsZero( GetData()->mfEnvAttack ) && mtTimeIntoPlayback < GetData()->mfEnvAttack )
    {
        f32 lCosine = 1.0f - rw::math::fpu::Cos( mtTimeIntoPlayback / GetData()->mfEnvAttack );
        volumeenvelope *= lCosine;
    }
    else if ( !rw::math::fpu::IsZero( GetData()->mfEnvDecay ) && mtTimeIntoPlayback > GetData()->mfEnvDecay )
    {
        f32 lCosine = 1.0f - rw::math::fpu::Cos( 1.0f - ( mtTimeIntoPlayback - GetData()->mfEnvDecay )
                                                 / ( GetData()->mfEnvLength - GetData()->mfEnvDecay ) );
        volumeenvelope *= lCosine;
        if ( volumeenvelope < 0.0f )
            volumeenvelope = 0.0f;
    }
}

// ============================================================================
// SpliceSample::Play @ 0x8268AE78
//
// Latch the randomised per-play volume and pitch, then either start the voice immediately
// or arm a trigger delay. Two rand() draws feed: a volume curve (biased by mfVolRandom)
// and a pitch offset (mfBasePitch + rand*mfPitchRandom). Only the incoming pitch (afPitch)
// scales mLastPitch; the other passed values are applied later in Update.
// ============================================================================
void SpliceSample::Play(f32, f32 lPitch, f32, f32)
{
    const f32 RandomResult = static_cast<f32>(rand()) * (2.0f / RAND_MAX) - 1.0f;
    const SPLICE_SampleRef* lpData = GetData();
    const f32 MaxRandomFactor = 1.0f - lpData->mfVolRandom;
    mLocVol = 1.0f;

    if (RandomResult > 0.0f)
    {
        // ARTIST derives the boost from the rounded complement used by the attenuation branch.
        const f32 RandomFactor = 1.0f - MaxRandomFactor;
        if (rw::math::fpu::IsZero(lpData->mfVolRandom))
        {
            mLocVol = 4.0f;
        }
        else
        {
            const f32 BoostFActor = 1.0f / RandomFactor - 1.0f;
            mLocVol += BoostFActor * RandomResult;
        }
    }
    else
    {
        mLocVol -= (RandomResult * -1.0f) * MaxRandomFactor;
    }

    mLocPitch = (static_cast<f32>(rand()) / RAND_MAX) * lpData->mfPitchRandom + lpData->mfBasePitch;
    mLastPitch = mLocPitch * lPitch;

    const f32 triggerDelay = GetData()->mfTriggerDelay;
    if (rw::math::fpu::IsZero(triggerDelay))
    {
        StartVoice();
        mtTimeToTrigger = -1.0f;
    }
    else
    {
        mtTimeToTrigger = triggerDelay;
    }
}

// ============================================================================
// SpliceSample::FreeVoice @ 0x826A3870
//
// Release the sample's voice pair (if any) under the audio-core System lock. A
// dynamically-created voice is destroyed outright; a pooled voice is returned to its
// stereo or mono pool depending on whether the sample's azimuth is the stereo sentinel.
// ============================================================================
void SpliceSample::FreeVoice()
{
    if ( mpVoicePluginPair )
    {
        // System::Lock / Unlock on the System singleton, read at each call (ARTIST 0x826A3890 /
        // 0x826A391C; System::spInstance, read through System::GetInstance()).
        rw::audio::core::System::GetInstance()->Lock();
        if ( mbUsingDynamicVoice )
        {
            SpliceManager::Get()->DestroyVoice( mpVoicePluginPair );
        }
        else if ( !rw::math::fpu::IsSimilar( mpData->mfAzimuth, KI_STEREO_SAMPLE_AZIMUTH ) )   // DWARF
        {
            SpliceManager::Get()->FreeMonoVoicePlugInPair( mpVoicePluginPair );
        }
        else
        {
            SpliceManager::Get()->FreeStereoVoicePlugInPair( mpVoicePluginPair );
        }

        mpVoicePluginPair = 0;
        mbStartVoice      = false;
        mpSubMix          = 0;

        rw::audio::core::System::GetInstance()->Unlock();
    }
}

// ============================================================================
// StereoSpliceSample::StartVoice @ 0x826A3F98
//
// Acquire a stereo voice pair for this sample: try the stereo pool first, and on
// exhaustion fall back to a dynamically-created stereo voice (under the System lock).
// Then cache the send / resample plug-in stages from the acquired chain (a stereo sample
// has no panning stage). Asserts, via the SpliceManager sink, on already-having-a-voice,
// dynamic-create failure, and a missing pair.
// ============================================================================
void StereoSpliceSample::StartVoice()
{
    mtTimeIntoPlayback = 0.0f;

    if ( mpVoicePluginPair )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( "StereoSpliceSample already has a voice" );
    }

    mpVoicePluginPair = SpliceManager::Get()->AllocateStereoVoicePluginPair( this );

    if ( !mpVoicePluginPair )
    {
        // PS3 0x82A998: System::Lock / Unlock on rw::audio::core::System::spInstance, read at
        // each call (ARTIST 0x826A4004 / 0x826A4054); read through System::GetInstance().
        rw::audio::core::System::GetInstance()->Lock();
        mpVoicePluginPair = &mDynamicVoicePluginPair;
        SpliceManager::Get()->CreateStereoVoice( &mDynamicVoicePluginPair );

        if ( !mpVoicePluginPair->mpVoice )
        {
            SpliceManager::AssertCallbackFunc lpfnAssert = SpliceManager::Get()->GetAssertCallbackFunction();
            if ( lpfnAssert )
                lpfnAssert( "Failed to dynamically create stereo voice" );
        }

        mbUsingDynamicVoice = true;
        rw::audio::core::System::GetInstance()->Unlock();
    }

    if ( !mpVoicePluginPair )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( "No plugin pair" );
    }

    // Cache the plug-in stages from the acquired chain (send = [2], resample = [1]); a
    // stereo sample uses no panning stage. Statement order from ARTIST 0x826A4088..0x826A40AC.
    // (DWARF lists no local for the pair: each stage is read through mpVoicePluginPair.)
    mpSendPlugIn     = mpVoicePluginPair->mppPlugIn[2];
    mpResamplePlugIn = mpVoicePluginPair->mppPlugIn[1];
    mpPanningPlugIn  = 0;
    mbStartVoice     = true;
}

Splice::Splice( SPLICE_TYPE aeType, int aiIndex,
                rw::audio::core::PlugIn* apSubMix )
    : mpData( SpliceManager::Get()->FindSplice( aeType, aiIndex ) )
{
    SPLICE_Data* const lpData = mpData;
    // C++03 spelling of the data-pointer constructor path: keep FindSplice in the
    // initializer, then preserve its slot initialization, assert callback and allocation order.
    for ( u32 lu = 0; lu < 15; ++lu )
        mSampleRefs[lu] = 0;

    if ( !apSubMix || !lpData )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert =
            SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( !apSubMix ? "There's no sub mix plugin" : "There's no data" );
    }
    if ( !lpData )
        return;

    for ( u32 lu = 0; lu < lpData->Num_SampleRefs && lu < 15; ++lu )
    {
        SPLICE_SampleRef* lpRef = lpData->pSampleRefList + lu;
        if ( fabsf( lpRef->mfAzimuth - KI_STEREO_SAMPLE_AZIMUTH ) < 0.000015258789f )
        {
            void* lpMemory = SpliceManager::Get()->Allocate(
                static_cast<u32>(sizeof(StereoSpliceSample)), "StereoSpliceSample" );
            if ( lpMemory )
                mSampleRefs[lu] = ::new (lpMemory)
                    StereoSpliceSample( lpRef, apSubMix );
        }
        else
        {
            void* lpMemory = SpliceManager::Get()->Allocate(
                static_cast<u32>(sizeof(SpliceSample)), "SpliceSample" );
            if ( lpMemory )
                mSampleRefs[lu] = ::new (lpMemory) SpliceSample( lpRef, apSubMix );
        }
    }
}

// @ 0x826DB208 (DWARF SpliceObjects.cpp:47: locals n :54 / :61, lpvMem :63, lSampleData :65; calls IsSimilar, SpliceManager::Allocate,
// Splice::GetData, GetAssertCallbackFunction x2). Materialize one SpliceSample per serialized sample reference, choosing the stereo
// subclass for the -127 degree sentinel. ARTIST order: the sub mix assert (0x826DB228, string 0x820B56C0) then the data assert
// (0x826DB254, 0x820B56DC), each through the manager's callback and neither returning; the 15 slots are cleared (0x826DB288 bdnz
// loop), mpData stored (0x826DB29C), then the walk re-reads GetData() every pass (0x826DB2FC / 0x826DB444, the count is the byte
// at +7, compared signed) with the stereo test an IsSimilar (SMALL_FLOAT, 0x8207ACF0).
Splice::Splice( SPLICE_Data* lpData, rw::audio::core::PlugIn* lpSubMix )
{
    if ( !lpSubMix )
    {
        if ( SpliceManager::Get()->GetAssertCallbackFunction() )
            SpliceManager::Get()->GetAssertCallbackFunction()( "There's no sub mix plugin" );
    }
    if ( !lpData )
    {
        if ( SpliceManager::Get()->GetAssertCallbackFunction() )
            SpliceManager::Get()->GetAssertCallbackFunction()( "There's no data" );
    }

    for ( int n = 0; n < 15; ++n )
        mSampleRefs[n] = 0;
    mpData = lpData;

    for ( int n = 0; n < GetData()->Num_SampleRefs; ++n )
    {
        void* lpvMem;
        SPLICE_SampleRef* lSampleData = GetData()->pSampleRefList + n;
        if ( !rw::math::fpu::IsSimilar( lSampleData->mfAzimuth, KI_STEREO_SAMPLE_AZIMUTH ) )
        {
            lpvMem = SpliceManager::Get()->Allocate(
                static_cast<u32>(sizeof(SpliceSample)), "SpliceSample" );
            mSampleRefs[n] = ::new (lpvMem) SpliceSample( lSampleData, lpSubMix );
        }
        else
        {
            lpvMem = SpliceManager::Get()->Allocate(
                static_cast<u32>(sizeof(StereoSpliceSample)), "StereoSpliceSample" );
            mSampleRefs[n] = ::new (lpvMem) StereoSpliceSample( lSampleData, lpSubMix );
        }
    }
}

// @ 0x826E9E48. The retail destructor explicitly runs the base sample
// destructor for both sample classes, returns each block, and clears the slot.
Splice::~Splice()
{
    for ( s32 n = 0; n < mpData->Num_SampleRefs; ++n )
    {
        if ( mSampleRefs[n] )
        {
            mSampleRefs[n]->SpliceSample::~SpliceSample();
            SpliceManager::Get()->Free( mSampleRefs[n] );
            mSampleRefs[n] = 0;
        }
    }
}

// ============================================================================
// Splice::operator new @ 0x826C33A0
//
// Carve a Splice out of the SpliceManager's splice heap, tagged "Splice". Asserts through
// the manager's sink on allocation failure and returns the (possibly null) block.
// ============================================================================
void* Splice::operator new( usize auSize )
{
    void* lpMemory = SpliceManager::Get()->Allocate( (u32)auSize, "Splice" );
    if ( !lpMemory )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = SpliceManager::Get()->GetAssertCallbackFunction();
        if ( lpfnAssert )
            lpfnAssert( "Failed to dynamically new splice" );
    }
    return lpMemory;
}

// ============================================================================
// Splice::operator delete @ 0x826A3798
//
// Return a Splice block to the SpliceManager heap (X360 inlines SpliceManager::Free -- the
// heap's polymorphic free slot). No-op on a null pointer.
// ============================================================================
void Splice::operator delete( void* apMemory )
{
    if ( apMemory )
        SpliceManager::Get()->Free( apMemory );
}

// ============================================================================
// Splice::Play @ 0x826A3698
//
// Kick every live sample: the master volume scale is applied to the incoming volume and
// forwarded (with pitch/azimuth/spread) to each SpliceSample::Play. The live count is
// re-read from the SPLICE_Data record each iteration, exactly as the X360 loops.
// ============================================================================
void Splice::Play( f32 afVol, f32 afPitch, f32 afAzimuth, f32 afSpread )
{
    f32 lfVol = GetData()->Volume * afVol;

    // GetData() is read again for every test (ARTIST 0x826A36F4: `lwz r11,0x3c(r29)` after each Play).
    for ( int li = 0; li < GetData()->Num_SampleRefs; ++li )
        mSampleRefs[li]->Play( lfVol, afPitch, afAzimuth, afSpread );
}

// ============================================================================
// Splice::Update @ 0x826DB470
//
// Advance every live sample; the master volume scale is applied to the incoming volume.
// A sample that has stopped playing is destructed (its base ~SpliceSample releases the
// voice) and its block returned to the SpliceManager heap, and its slot cleared.
// ============================================================================
void Splice::Update( rw::audio::core::System* lpRwacSystem, f32 lVol, f32 lPitch,
                     f32 lAz, f32 tDelta, f32 lSpread )
{
    lVol *= GetData()->Volume;                          // PS3 :136

    for ( int n = 0; n < GetData()->Num_SampleRefs; ++n )   // :138
    {
        if ( mSampleRefs[n] )                           // :140
        {
            mSampleRefs[n]->Update( lpRwacSystem, lVol, lPitch, lAz, tDelta, lSpread );   // :148
            if ( !mSampleRefs[n]->IsPlaying() )         // :150
            {
                // The base destructor explicitly for both sample classes (:152), then the manager's heap.
                mSampleRefs[n]->SpliceSample::~SpliceSample();
                SpliceManager::Get()->Free( mSampleRefs[n] );
                mSampleRefs[n] = 0;
            }
        }
    }
}

// ============================================================================
// Splice::IsPlaying @ 0x826A3720
//
// The splice is playing while any live sample is playing.
// ============================================================================
bool Splice::IsPlaying()
{
    const int liCount = mpData->Num_SampleRefs;
    for ( int li = 0; li < liCount; ++li )
    {
        if ( mSampleRefs[li] && mSampleRefs[li]->IsPlaying() )
            return true;
    }
    return false;
}

// ============================================================================
// Splice::GetCpuTicks @ 0x826A3808
//
// Sum the CPU-tick cost of every live sample's voice (X360 inlines SpliceSample::
// GetCpuTicks -- the voice's per-frame tick counter, 0 when there is no voice).
// ============================================================================
u32 Splice::GetCpuTicks()
{
    // DWARF SpliceObjects.cpp:207/208: uint32_t luSampleRefIndex, uint32_t luCpuTicks (the
    // unsigned index gives ARTIST's cmplwi/beqlr at 0x826A3818).
    u32 luCpuTicks = 0;
    const u32 luCount = mpData->Num_SampleRefs;
    for ( u32 luSampleRefIndex = 0; luSampleRefIndex < luCount; ++luSampleRefIndex )
    {
        if ( mSampleRefs[luSampleRefIndex] )
            luCpuTicks += mSampleRefs[luSampleRefIndex]->GetCpuTicks();
    }
    return luCpuTicks;
}

// ============================================================================
// SpliceSample::Update @ 0x826A3A50
//
// Advance a pending trigger or a live sample, stop completed voices, and enqueue only
// changed panner/send/resample attributes. The voice-start payload is the exact
// rw::audio::core::SndPlayer1::PlayLegacyParams record: the ARTIST stack image zeroes
// it, writes only pRamData, and passes it to source-stage event 0. Mono chains route
// through plug-in 3 after initializing panner 2; stereo chains route through plug-in 2.
// ============================================================================
void SpliceSample::Update( rw::audio::core::System* lpRwacSystem,
                           f32 lVol, f32 lPitch, f32 lAz, f32 tDelta, f32 lSpread )
{
    // DWARF locals: lastPitchMult (cpp:407), lDuration (:434), lppPlugin (:499), and in each arm of the start block playParams,
    // DataOffset and connectByPointerParams (:504..:526, :541..:561). The changed attributes are queued through the inline
    // SetAttribute on lpRwacSystem's command ring (0x826A3BE0..0x826A3C08), the start block's through the out-of-line one.
    CGS_ASSERT_AT( lpRwacSystem != 0, "lpRwacSystem", CGS_ARTIST_SPLICEOBJECTS_FILE, 396);

    if ( !mpVoicePluginPair && mtTimeToTrigger < 0.0f )                     // :398
        return;

    lVol = GetData()->mfField04 * mLocVol * lVol;                           // :403
    float lastPitchMult = mLastPitch;                                       // :407
    mLastPitch = lPitch;
    lPitch = mLocPitch * lPitch;                                            // :409
    lAz = GetData()->mfAzimuth * lSpread + lAz;                             // :413

    if ( mtTimeToTrigger > 0.0f )                                           // :416
    {
        mtTimeToTrigger -= tDelta;
        if ( mtTimeToTrigger <= 0.0f )                                      // :419
            StartVoice();
    }
    else
    {
        if ( !mpVoicePluginPair )                                           // :424
        {
            if ( SpliceManager::Get()->GetAssertCallbackFunction() )
                SpliceManager::Get()->GetAssertCallbackFunction()( "No Voice Plug-in pair" );
        }

        mtTimeIntoPlayback = mtTimeIntoPlayback + (lastPitchMult * tDelta);                       // :426
        GetEnvelopeVolume( lVol );                                          // :428

        float lDuration = GetData()->mfBasePitch / mLocPitch * GetData()->mfEnvLength;   // :434
        if ( lDuration < mtTimeIntoPlayback || mpVoicePluginPair->mpVoice->mucState == 2 )   // :437
        {
            mpVoicePluginPair->mppPlugIn[0]->Event( 1, 0 );                 // :439
            FreeVoice();                                                    // :440
        }
        else
        {
            if ( mpPanningPlugIn )                                          // :451
            {
                if ( mfPreviousAzimuth != lAz )                             // :453
                {
                    mfPreviousAzimuth = lAz;
                    mpPanningPlugIn->SetAttribute( lpRwacSystem, 0, lAz );
                }
            }

            CGS_ASSERT_AT( mpSendPlugIn != 0, "mpSendPlugIn", CGS_ARTIST_SPLICEOBJECTS_FILE, 462);
            CGS_ASSERT_AT( mpResamplePlugIn != 0, "mpResamplePlugIn", CGS_ARTIST_SPLICEOBJECTS_FILE, 463);
            if ( mfPreviousVol != lVol )                                    // :466
            {
                mfPreviousVol = lVol;
                mpSendPlugIn->SetAttribute( lpRwacSystem, 0, lVol );
            }
            if ( mfPreviousPitch != lPitch )                                // :476
            {
                mfPreviousPitch = lPitch;
                mpResamplePlugIn->SetAttribute( lpRwacSystem, 0, lPitch );
            }
        }
    }

    if ( mbStartVoice )                                                     // :491
    {
        if ( !mpVoicePluginPair )                                           // :497
        {
            if ( SpliceManager::Get()->GetAssertCallbackFunction() )
                SpliceManager::Get()->GetAssertCallbackFunction()( "No Voice Plug-in pair" );
        }

        rw::audio::core::PlugIn** lppPlugin = mpVoicePluginPair->mppPlugIn; // :499
        if ( mpPanningPlugIn )                                              // :501
        {
            rw::audio::core::SndPlayer1::PlayParams playParams;
            memset( &playParams, 0, sizeof( playParams ) );                 // :505
            playParams.startTime = 0.0;
            playParams.expelMode = 0.0f;
            int DataOffset = SpliceManager::Get()->GetSpliceContainer( GetData()->mcSpliceType )->mpTableOfContents[GetData()->muSampleId];
            playParams.pRamData = SpliceManager::Get()->GetSpliceContainer( GetData()->mcSpliceType )->mpSampleData + DataOffset;
            lppPlugin[0]->Event( 0, &playParams );                          // :514

            rw::audio::core::PlugIn::SetAttribute( lppPlugin[1], 0, 0.0f ); // :518
            rw::audio::core::PlugIn::SetAttribute( lppPlugin[2], 0, 0.0f ); // :522

            rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
            connectByPointerParams.pSubMix = mpSubMix;
            lppPlugin[3]->Event( 0, &connectByPointerParams );              // :530
            rw::audio::core::PlugIn::SetAttribute( lppPlugin[3], 0, 0.0f ); // :532

            mfPreviousAzimuth = lAz;
            mpPanningPlugIn->SetAttribute( lpRwacSystem, 0, lAz );
        }
        else
        {
            rw::audio::core::SndPlayer1::PlayParams playParams;
            memset( &playParams, 0, sizeof( playParams ) );                 // :542
            playParams.startTime = 0.0;
            playParams.expelMode = 0.0f;
            int DataOffset = SpliceManager::Get()->GetSpliceContainer( GetData()->mcSpliceType )->mpTableOfContents[GetData()->muSampleId];
            playParams.pRamData = SpliceManager::Get()->GetSpliceContainer( GetData()->mcSpliceType )->mpSampleData + DataOffset;
            lppPlugin[0]->Event( 0, &playParams );                          // :551

            rw::audio::core::PlugIn::SetAttribute( lppPlugin[1], 0, 0.0f ); // :555

            rw::audio::core::Send::ConnectByPointerParams connectByPointerParams;
            connectByPointerParams.pSubMix = mpSubMix;
            lppPlugin[2]->Event( 0, &connectByPointerParams );              // :565
            rw::audio::core::PlugIn::SetAttribute( lppPlugin[2], 0, 0.0f ); // :567
        }

        CGS_ASSERT_AT( mpSendPlugIn != 0, "mpSendPlugIn", CGS_ARTIST_SPLICEOBJECTS_FILE, 570);
        CGS_ASSERT_AT( mpResamplePlugIn != 0, "mpResamplePlugIn", CGS_ARTIST_SPLICEOBJECTS_FILE, 571);
        mpResamplePlugIn->SetAttribute( lpRwacSystem, 0, lPitch );
        mfPreviousPitch = lPitch;
        mpSendPlugIn->SetAttribute( lpRwacSystem, 0, lVol );                // :576
        mfPreviousVol = lVol;

        mbStartVoice = false;
    }
}
