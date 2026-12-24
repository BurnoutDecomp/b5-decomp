#include "GameShared/GameClasses/Sound/Playback/Splicer/SpliceManager.h"

#include "rw/audio/core/Voice.h"   // rw::audio::core::Voice::CreateInstance / Release + PlugInConfig
#include "rw/audio/core/PlugIn.h"  // System::GetPlugInRegistry / PlugInRegistry::GetPlugInHandle
#include "rw/audio/core/plugins/SndPlayer1.h" // SndPlayer1::ConstructorParams (stage 0's context)
#include "rw/rwcore_structs.h"     // rw::IResourceAllocator / BaseResourceDescriptors (Allocate)
#include "GameShared/GameClasses/Sound/Playback/CgsEnvironment.h"           // Environment::GetAllocator
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GetDefaultRwacSystem + RwacLock
#include "GameShared/GameClasses/Sound/Playback/Splicer/internal/SpliceObjects.h"

#include <cstring>

// The global SpliceManager singleton (X360 off_82FFB9F0). Its home is this TU; the ctor
// installs `this` into it. The bank/statistics code reads it through the extern in
// CgsSpliceBankStatistics.h / SpliceManager.h.
SpliceManager* gpSpliceManager = 0;

namespace
{
    const int KI_SPLICE_DATA_VERSION = 1;   // DWARF SpliceManager.cpp:7
}

// ============================================================================
// SpliceManager::Allocate @ 0x826AD630
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. The X360 forwards
// a splice block allocation through the owned heap's polymorphic allocator:
//
//   r11 = this->mpHeap;                     (lwz r11, 0x6C4(r3))
//   r4  = r11->vtable... no -- r4 = *(r11 + 0x30)  -- the allocator object
//   build descriptor on the stack:
//       HIDWORD(v5) = size;  LODWORD(v5) = 4;      (size, alignment 4)
//       v8=v10=v12=v14 = size;  v9=v11=v13=v15 = 1;  (four (size,1) pool hints)
//       v7 = v5;
//   r3  = &result-buffer (var_50);
//   call (*(*allocator + 0x10))(&result, allocator, &v7, tag);
//   return *(&result);                      (lwz r3, 0(r3))
//
// The heap object the descriptor is handed to is loaded from this->mpHeap and
// then dereferenced one level (the X360 `lwz r4, 0x30(r11)` selects the embedded
// allocator). That embedded-allocator selection is an internal heap detail not
// resolvable from this TU; it is modelled here as the heap forwarding to its own
// polymorphic Allocate slot. Semantic parity (build this descriptor, forward it
// to the heap's allocate vtable entry, return the block) is preserved; the exact
// guest sub-object hop is documented rather than reproduced via a raw +0x30 cast.
// ============================================================================

void* SpliceManager::Allocate( u32 luSize, const char* lpcTag )
{
    // ARTIST 0x826AD63C..0x826AD69C: the environment object at +0x6C4, the allocator at its +0x30 and the descriptor
    // {size, 4} + four {0, 1} pairs built inline -- Environment::Allocate (DWARF CgsEnvironment.h:506, no assert). DWARF
    // declares the environment member through a const-qualified reference while Allocate is a non-const member, hence
    // the const_cast (SpliceManager.h `mEnvironment`; ARTIST allocates through it).
    return const_cast<CgsSound::Playback::Environment*>( mpEnvironment )->Allocate( luSize, 4u, lpcTag );
}

void SpliceManager::Free( void* lpMemory )
{
    // ARTIST 0x826A37A4..0x826A37A8 guards the block in operator delete.
    // DWARF declares the environment as a const reference. Its Free member
    // constructs all five lanes of the resource in ARTIST 0x826A37B8..0x826A37F0.
    const_cast<CgsSound::Playback::Environment*>( mpEnvironment )->Free( lpMemory );
}

// ============================================================================
// SpliceManager ctor @ 0x826C30C8  (AEMS-cascade slice 3; the full store-order
// decode is progress/scratch_dossiers/aems_factory_cascade_codex.md).
// Console order: the eight inlined SpliceContainer zero-ctors (+0x614..+0x6B3;
// the member array's default construction below), the assert sink cleared
// (+0x610), the environment saved (+0x6C4), the global published (off_82FFB9F0),
// then -- with the global system locked -- the four plug-in handle lookups
// ('SnP1' +0x6B4, 'Rsp0' +0x6B8, 'Sen0' +0x6C0 stored BEFORE 'Pn21' +0x6BC,
// exactly the asm's non-monotonic order), voice staging, the two pool count words
// zeroed, and the two pool Prepares.
// ============================================================================

// DWARF locals: pPlugInRegistry (:27), luVoicePluginPairIndex (:35), and the two 64-pair stack arrays the voices are built
// into (:38 / :46, ARTIST 0x90(r1) / 0x290(r1)) and each pool's Prepare copies from.
SpliceManager::SpliceManager( const CgsSound::Playback::Environment& lEnvironment,
                              u32 luMonoVoiceCount, u32 luStereoVoiceCount )
{
    // (m_Splices[8] default-construct == the eight inlined zero-ctors.)
    mAssertCallbackFunc = 0;                 // +0x610
    mpEnvironment       = &lEnvironment;     // +0x6C4 (the saved r4)
    gpSpliceManager     = this;              // off_82FFB9F0

    rw::audio::core::System::GetInstance()->Lock();

    rw::audio::core::PlugInRegistry* pPlugInRegistry =
        rw::audio::core::System::GetPlugInRegistry( rw::audio::core::System::GetInstance() );
    sndplayerHandle = pPlugInRegistry->GetPlugInHandle( 0x536E5031 ); // 'SnP1' +0x6B4
    resampleHandle  = pPlugInRegistry->GetPlugInHandle( 0x52737030 ); // 'Rsp0' +0x6B8
    sendHandle      = pPlugInRegistry->GetPlugInHandle( 0x53656E30 ); // 'Sen0' +0x6C0
    pannerHandle    = pPlugInRegistry->GetPlugInHandle( 0x506E3231 ); // 'Pn21' +0x6BC

    u32 luVoicePluginPairIndex;

    VoicePluginPair laMonoVoicePluginPairs[KU_MAX_POOLED_VOICES];
    for ( luVoicePluginPairIndex = 0; luVoicePluginPairIndex < luMonoVoiceCount; ++luVoicePluginPairIndex )
        CreateMonoVoice( &laMonoVoicePluginPairs[luVoicePluginPairIndex] );

    VoicePluginPair laStereoVoicePluginPairs[KU_MAX_POOLED_VOICES];
    for ( luVoicePluginPairIndex = 0; luVoicePluginPairIndex < luStereoVoiceCount; ++luVoicePluginPairIndex )
        CreateStereoVoice( &laStereoVoicePluginPairs[luVoicePluginPairIndex] );

    mMonoVoicePool.Construct();
    mMonoVoicePool.Prepare( laMonoVoicePluginPairs, luMonoVoiceCount );
    mStereoVoicePool.Construct();
    mStereoVoicePool.Prepare( laStereoVoicePluginPairs, luStereoVoiceCount );

    rw::audio::core::System::GetInstance()->Unlock();
}

// DWARF SpliceManager.cpp:356 (inlined at both pools: `stw 0, 0x300 / 0x608`, 0x826C32E4 / 0x826C32FC).
void SpliceManager::VoicePool::Construct()
{
    muPooledVoiceCount = 0;
}

// ============================================================================
// The two splice VOICE BUILDERS.
//
// Decode + verification: progress/scratch_dossiers/splice_staging_decoderfactory_codex.md
// (every claim there is keyed to an instruction address).
//
// Each builds one fixed plug-in chain and hands it to Voice::CreateInstance, which does
// all the allocation and writes the pair's plug-in array back through the out-pointer.
// Neither helper allocates anything itself: the stage configs and the SndPlayer1
// constructor parameter are stack locals, exactly as on console.
//
// ⚠️ THE FIRST CONFIG FIELD IS NOT `const f32*`. An earlier revision of the banner below
// described these chains as `{&1.0f, 'SnP1', 1}`, which reads as a float-pointer field.
// It is the GENERIC create-context pointer (PlugInConfig::pConstructorParams, the console
// PlugInConfig's void* constructor-parameter slot). What stage zero points it at happens
// to be a one-float SndPlayer1::ConstructorParams -- the depth of that voice's request
// ring. Mono passes 1.0f (flt_82001C98) and stereo 2.0f (flt_82001D9C); both constants
// were re-read from rodata at file 0x4C98 / 0x4D9C and are exactly 1.0f / 2.0f.
//
// ⚠️ The per-stage trailing number is the stage's OUTPUT channel count, and
// Voice::CreateInstance threads it: it starts the input count at 0 and feeds each stage's
// output byte in as the next stage's input. Mono therefore walks 0->1, 1->1, 1->6, 6->6
// and stereo 0->2, 2->2, 2->2. The stereo chain has NO panner stage.
//
// ⚠️ NO NULL GUARD ON THE HANDLES, deliberately. Voice::CreateInstance dereferences the
// descriptor a handle resolves to on its very first sizing pass (`lwz` config+0x04
// @0x82B6EC98, then the GetSize hook at descriptor+0x04 @0x82B6ECA0), so an unregistered
// plug-in FAULTS here rather than returning null. The console has no check and none is
// added; what keeps it safe is that the constructor's staging only runs once all four
// tags are registered. See the constructor.
// ============================================================================

void SpliceManager::CreateMonoVoice( VoicePluginPair* lpVoicePluginPair )
{
    rw::audio::core::PlugInConfig plugInChain[4];
    rw::audio::core::SndPlayer1::ConstructorParams constructorParams = { 1.0f };  // flt_82001C98

    plugInChain[0].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->sndplayerHandle );  // 'SnP1'
    plugInChain[0].pConstructorParams = &constructorParams;
    plugInChain[0].outputChannels     = 1u;

    plugInChain[1].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->resampleHandle );  // 'Rsp0'
    plugInChain[1].pConstructorParams = 0;
    plugInChain[1].outputChannels     = 1u;

    plugInChain[2].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->pannerHandle );  // 'Pn21'
    plugInChain[2].pConstructorParams = 0;
    plugInChain[2].outputChannels     = 6u;

    plugInChain[3].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->sendHandle );  // 'Sen0'
    plugInChain[3].pConstructorParams = 0;
    plugInChain[3].outputChannels     = 6u;

    lpVoicePluginPair->mpVoice = rw::audio::core::Voice::CreateInstance(
        0,                                   // r3 = priority 0
        4,                                   // r4 = stage count (@0x826A3318)
        plugInChain,
        &lpVoicePluginPair->mppPlugIn,
        rw::audio::core::System::GetInstance() );

    if ( lpVoicePluginPair->mpVoice == 0 )           // @0x826A3378
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "failed to create mono voice" );   // @0x826A3394
    }
}

void SpliceManager::CreateStereoVoice( VoicePluginPair* lpVoicePluginPair )
{
    rw::audio::core::PlugInConfig plugInChain[4];
    rw::audio::core::SndPlayer1::ConstructorParams constructorParams = { 2.0f };  // flt_82001D9C

    plugInChain[0].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->sndplayerHandle );  // 'SnP1'
    plugInChain[0].pConstructorParams = &constructorParams;
    plugInChain[0].outputChannels     = 2u;

    plugInChain[1].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->resampleHandle );  // 'Rsp0'
    plugInChain[1].pConstructorParams = 0;
    plugInChain[1].outputChannels     = 2u;

    plugInChain[2].plugInHandle       =
        static_cast<rw::audio::core::PlugInDescRunTime*>( gpSpliceManager->sendHandle );  // 'Sen0'
    plugInChain[2].pConstructorParams = 0;
    plugInChain[2].outputChannels     = 2u;

    lpVoicePluginPair->mpVoice = rw::audio::core::Voice::CreateInstance(
        0,                                   // r3 = priority 0
        3,                                   // r4 = stage count (@0x826A33EC)
        plugInChain,
        &lpVoicePluginPair->mppPlugIn,
        rw::audio::core::System::GetInstance() );

    if ( lpVoicePluginPair->mpVoice == 0 )           // @0x826A3444
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Failed to create stereo voice" ); // @0x826A3450 -- capital F, as shipped
    }
}

// The eight-splice-bank zero ctor (SpliceManager.h:22; the manager ctor inlines
// it eight times on console -- all five members zeroed).
SpliceManager::SpliceContainer::SpliceContainer()
{
    // Statement order from the stores of the last banks (0x826C3130..0x826C3144).
    mNumSplices = 0;
    mNumSamples = 0;
    mpHeadSplice = 0;
    mpSampleData = 0;
    mpTableOfContents = 0;
}

void SpliceManager::SpliceContainer::Init( SPLICE_Data* apHeadData,
                                           int aiNumSplices )
{
    mNumSplices = aiNumSplices;
    mpHeadSplice = apHeadData;
}

// ARTIST inlines the clear into SplicerContent::DoOnPreUnload (0x826D5A38..0x826D5A3C): only the splice count and the
// head pointer drop; the blob is owned by the content's resource (LoadSpliceData patches it in place), so nothing is freed.
void SpliceManager::SpliceContainer::Clear()
{
    mNumSplices = 0;
    mpHeadSplice = 0;
}

int SpliceManager::SpliceContainer::Size()
{
    return mNumSplices;
}

SPLICE_Data* SpliceManager::SpliceContainer::GetSplice( int aiIndex )
{
    return mpHeadSplice + aiIndex;
}

// @ 0x826C3320. DWARF locals: pdata (:66), versionOfData (:69), sizeofdata (:84), numsplices (:87); the version check goes
// through the audio core's own assert (System::Assert, PS3 :71 with line 77).
bool SpliceManager::LoadSplice( void* tmpdata, SPLICE_TYPE splicetype )
{
    char* pdata = static_cast<char*>( tmpdata );

    int versionOfData = *reinterpret_cast<int*>( pdata );
    if ( versionOfData != KI_SPLICE_DATA_VERSION )
        rw::audio::core::System::GetInstance()->Assert( "versionOfData != KI_SPLICE_DATA_VERSION",
            "Splicer Data does not match runtime code version number.",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Splicer/internal/SpliceManager.cpp", 77 );   // 0x820B30C8
    pdata += sizeof( int );

    int sizeofdata = *reinterpret_cast<int*>( pdata );
    pdata += sizeof( int );

    int numsplices = *reinterpret_cast<int*>( pdata );
    pdata += sizeof( int );

    return LoadSpliceData( pdata, splicetype, sizeofdata, numsplices );
}

// ARTIST 0x826A3130: the bank is patched IN PLACE inside the loaded blob (no allocation, no bounds test, always
// returns true): the container takes the blob as its splice array (0x826A316C / 0x826A3170), each record's
// pSampleRefList and the sample refs' bank byte are written over the blob, and the footer after sizedata
// gives the sample count, the table of contents (footer + 4) and the sample data (footer + 4 + 4 * count).
// DWARF locals: pSampleData (:113), psplice (:115), n (:122), j (:128); PS3 statements :117..:138.
bool SpliceManager::LoadSpliceData( char* pdata, SPLICE_TYPE type, int sizedata, int numsplices )
{
    char* pSampleData = pdata + sizedata;
    SPLICE_Data* psplice = reinterpret_cast<SPLICE_Data*>( pdata );
    pdata += numsplices * sizeof( SPLICE_Data );

    m_Splices[type].Init( psplice, numsplices );

    for ( int n = 0; n < numsplices; ++n )
    {
        m_Splices[type].GetSplice( n )->pSampleRefList = reinterpret_cast<SPLICE_SampleRef*>( pdata );
        pdata += m_Splices[type].GetSplice( n )->Num_SampleRefs * sizeof( SPLICE_SampleRef );
        m_Splices[type].GetSplice( n )->eSpliceType = type;
        for ( int j = 0; j < m_Splices[type].GetSplice( n )->Num_SampleRefs; ++j )
            m_Splices[type].GetSplice( n )->pSampleRefList[j].mcSpliceType = type;
    }

    m_Splices[type].mNumSamples = *reinterpret_cast<int*>( pSampleData );
    pSampleData += sizeof( int );
    m_Splices[type].mpTableOfContents = reinterpret_cast<int*>( pSampleData );
    m_Splices[type].mpSampleData = pSampleData + m_Splices[type].mNumSamples * sizeof( int );
    return true;
}

// ============================================================================
// SpliceManager::VoicePool::Prepare @ 0x8268AC40  (dossier re-exported for this
// slice; register-level). Bounds callbacks through the GLOBAL manager's sink
// (+0x610), then the pair copy + free-stack build:
//   if (count > 0x40)  callback("Too many voices for pool");
//   if (count == 0)    callback("Must have at least 1 voice");
//   if (pairs == 0)    callback("No voices passed in");
//   for each pair: null-voice callback("Null voice pointer"); copy {voice,
//     plugins} into maVoicePluginPairs[i]; free stack slot i = &pairs[i];
//   muPooledVoiceCount = count; miPooledVoiceStackFreeIndex = count - 1;
//   return true.
// (The console walks the source through a dest-relative delta and always
// returns 1; the copy is reproduced by name.)
// ============================================================================
bool SpliceManager::VoicePool::Prepare( VoicePluginPair* lpaVoicePairs, u32 luVoiceCount )
{
    // DWARF SpliceManager.cpp:371: one local (luPooledVoiceIndex) and four GetAssertCallbackFunction() calls:
    // ARTIST re-reads the global manager's sink inside each failing branch (0x8268AC64, 0x8268AC8C, 0x8268ACB4,
    // 0x8268AD04) and never tests the manager itself.
    if ( luVoiceCount > SpliceManager::KU_MAX_POOLED_VOICES )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Too many voices for pool" );
    }
    if ( luVoiceCount == 0 )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Must have at least 1 voice" );
    }
    if ( lpaVoicePairs == 0 )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "No voices passed in" );
    }

    for ( u32 luPooledVoiceIndex = 0; luPooledVoiceIndex < luVoiceCount; ++luPooledVoiceIndex )
    {
        if ( lpaVoicePairs[luPooledVoiceIndex].mpVoice == 0 )
        {
            AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
            if ( lpfnAssert )
                lpfnAssert( "Null voice pointer" );
        }
        maVoicePluginPairs[luPooledVoiceIndex] = lpaVoicePairs[luPooledVoiceIndex];
        mapVoicePluginPairsStack[luPooledVoiceIndex]     = &maVoicePluginPairs[luPooledVoiceIndex];
    }

    muPooledVoiceCount          = luVoiceCount;                          // +0x300
    miPooledVoiceStackFreeIndex = static_cast<s32>( luVoiceCount ) - 1;  // +0x304
    return true;
}

// ============================================================================
// SpliceManager::FindSplice @ 0x826A3238
//
// Look a splice record up in the `aeType` bank. Reconstructed from the X360:
//   container = m_Splices[aeType];               (r30 = 20*type + this)
//   if (container.mNumSplices <= 0) assert("No splices to Find, Empty Splice!");
//   clamp aiIndex into [0, mNumSplices-1];
//   return container.mpHeadSplice + aiIndex;      (mpHeadSplice + 24*index)
// The assert sink is read from the GLOBAL instance (off_82FFB9F0->mAssertCallbackFunc),
// exactly as the asm does, not from `this`.
// ============================================================================

SPLICE_Data* SpliceManager::FindSplice( SPLICE_TYPE type, int index )
{
    // DWARF SpliceManager.cpp:150 names the parameters type / index. ARTIST addresses the bank through
    // `this + 20 * type` with the member offsets folded into each load (0x61C / 0x624): no reference local.
    if ( m_Splices[type].mNumSplices <= 0 )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "No splices to Find, Empty Splice!" );
    }

    if ( index >= m_Splices[type].mNumSplices )
        index = m_Splices[type].mNumSplices - 1;
    if ( index < 0 )
        index = 0;

    return m_Splices[type].mpHeadSplice + index;
}

// ============================================================================
// SpliceManager::VoicePool::IsVoiceInPool  (DWARF SpliceManager.cpp:452)
//
// True when the voice is one of this pool's pre-created voices; the DWARF local is the pair index.
// ============================================================================
bool SpliceManager::VoicePool::IsVoiceInPool( rw::audio::core::Voice* lpVoice )
{
    for ( u32 luVoicePluginPairIndex = 0; luVoicePluginPairIndex < muPooledVoiceCount; ++luVoicePluginPairIndex )
    {
        if ( maVoicePluginPairs[luVoicePluginPairIndex].mpVoice == lpVoice )
        {
            return true;
        }
    }
    return false;
}

// ============================================================================
// SpliceManager::DestroyVoice @ 0x826A3488
//
// Release a voice pair created for a splice sample. Reconstructed from the X360:
//   * assert the pair is non-null ("NULL voice plugin pair");
//   * assert its voice is non-null ("Trying to destroy NULL voice");
//   * assert the voice is NOT one of the pooled mono voices ("... mono pooled voice")
//     nor one of the pooled stereo voices ("... stereo pooled voice") -- a pooled voice
//     must be recycled, not destroyed;
//   * release the voice through the RWAC engine and null the pair.
// The pooled-voice scans compare each pool pair's voice against the pair's voice, over
// the first muPooledVoiceCount entries. The assert sink is the global instance's.
// ============================================================================

void SpliceManager::DestroyVoice( VoicePluginPair* apVoicePluginPair )
{
    if ( !apVoicePluginPair )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "NULL voice plugin pair" );
    }

    if ( !apVoicePluginPair->mpVoice )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Trying to destroy NULL voice" );
    }

    // DWARF SpliceManager.cpp:452 VoicePool::IsVoiceInPool: ARTIST inlines it at both tests (no out-of-line copy).
    if ( mMonoVoicePool.IsVoiceInPool( apVoicePluginPair->mpVoice ) )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Trying to destroy a mono pooled voice" );
    }

    if ( mStereoVoicePool.IsVoiceInPool( apVoicePluginPair->mpVoice ) )
    {
        AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Trying to destroy a stereo pooled voice" );
    }

    rw::audio::core::Voice::Release( apVoicePluginPair->mpVoice );
    apVoicePluginPair->mpVoice   = 0;
    apVoicePluginPair->mppPlugIn = 0;
}

// ============================================================================
// SpliceManager::FreeMonoVoicePlugInPair  @ 0x826A35E8
// SpliceManager::FreeStereoVoicePlugInPair @ 0x826A3640
//
// Return a voice pair to its pool. Reconstructed from the X360: fire the plug-in chain's
// stop event (RWAC chainHead->Event(1, 0), where the chain head is *mppPlugIn)
// and push the pair back onto the corresponding pool's free stack.
// ============================================================================

void SpliceManager::FreeMonoVoicePlugInPair( VoicePluginPair* apVoicePluginPair )
{
    (*apVoicePluginPair->mppPlugIn)->Event(1, 0 );
    mMonoVoicePool.FreeVoicePluginPair( apVoicePluginPair );
}

void SpliceManager::FreeStereoVoicePlugInPair( VoicePluginPair* apVoicePluginPair )
{
    (*apVoicePluginPair->mppPlugIn)->Event(1, 0 );
    mStereoVoicePool.FreeVoicePluginPair( apVoicePluginPair );
}

// ============================================================================
// SpliceManager::VoicePool::AllocateVoicePluginPairToSpliceSample @ 0x8268AD60
//
// Pop the next free pooled pair off the stack. Reconstructed from the X360:
//   idx = miPooledVoiceStackFreeIndex;
//   if (idx < 0) return 0;                              // stack exhausted
//   if (idx >= muPooledVoiceCount) assert("Pooled voice stack index too big");
//   result = mapVoicePluginPairsStack[idx];
//   miPooledVoiceStackFreeIndex = idx - 1;
//   return result;
// The SpliceSample argument is part of the DWARF signature but the body does not use it.
// ============================================================================

SpliceManager::VoicePluginPair*
SpliceManager::VoicePool::AllocateVoicePluginPairToSpliceSample( SpliceSample* /*apSpliceSample*/ )
{
    // No local: ARTIST 0x8268AD60 re-reads miPooledVoiceStackFreeIndex after the assert and post-decrements
    // it in the pop (`addi r11,r11,-1 ; stw r11,0x304(r31)`); the exhausted-stack `return 0` follows the pop.
    if ( miPooledVoiceStackFreeIndex >= 0 )
    {
        if ( miPooledVoiceStackFreeIndex >= static_cast<s32>( muPooledVoiceCount ) )
        {
            SpliceManager::AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
            if ( lpfnAssert )
                lpfnAssert( "Pooled voice stack index too big" );
        }

        return mapVoicePluginPairsStack[miPooledVoiceStackFreeIndex--];
    }
    return 0;
}

// ============================================================================
// SpliceManager::VoicePool::FreeVoicePluginPair @ 0x8268ADF8
//
// Push a pair back onto the free stack. Reconstructed from the X360:
//   miPooledVoiceStackFreeIndex += 1;
//   if (miPooledVoiceStackFreeIndex >= muPooledVoiceCount)
//       assert("Pooled voice stack was already full");
//   mapVoicePluginPairsStack[miPooledVoiceStackFreeIndex] = apVoicePluginPair;
// ============================================================================

void SpliceManager::VoicePool::FreeVoicePluginPair( VoicePluginPair* apVoicePluginPair )
{
    miPooledVoiceStackFreeIndex = miPooledVoiceStackFreeIndex + 1;

    if ( miPooledVoiceStackFreeIndex >= static_cast<s32>( muPooledVoiceCount ) )
    {
        SpliceManager::AssertCallbackFunc lpfnAssert = gpSpliceManager->mAssertCallbackFunc;
        if ( lpfnAssert )
            lpfnAssert( "Pooled voice stack was already full" );
    }

    mapVoicePluginPairsStack[miPooledVoiceStackFreeIndex] = apVoicePluginPair;
}
