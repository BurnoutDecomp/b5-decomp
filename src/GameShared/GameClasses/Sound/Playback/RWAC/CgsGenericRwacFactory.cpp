// ============================================================================
// CgsGenericRwacFactory.cpp
//
// CgsSound::Playback::RwacLock::RwacLock(System*) -- the RWAC scoped lock guard's
// constructor. Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x826810F8.
//
// RwacLock is a stack RAII guard holding the RenderWare audio-core System locked for
// the lifetime of the guard. The constructor:
//   mpSystem = apSystem;                     // stw r4,0(r31)
//   if (!apSystem)                           // fall back to the default System
//   {
//       mpSystem = off_83271928;
//       CGS_ASSERT(mpSystem != 0, "mpSystem"); // CgsGenericRwacFactory.h:59
//   }
//   mpSystem->Lock();
//
// Called by GenericRwacFactory::GenericRwacFactory and ::AddRegistry.
// ============================================================================

#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // DoUpdate monitor
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacContent.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoiceConfig.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacPlayerVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacSubmixVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacMasterVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "rw/audio/core/PlugIn.h"   // the complete System (Lock/Unlock members; phase B5)

// The registration pass (AEMS-cascade wave): the vendor plug-in descriptor getters
// + the decoder registry, each header the authoritative vendor home.
#include "rw/rwcore_structs.h"                       // rw::IResourceAllocator / BaseResourceDescriptors (the carve)
#include "rw/audio/core/AiffWriter.h"
#include "rw/audio/core/Iir2Filters.h"               // BandPass/HighPass/HighShelf/LowPass/LowShelf/Peaking Iir2
#include "rw/audio/core/Gain.h"
#include "rw/audio/core/Rechannel.h"
#include "rw/audio/core/Resample.h"
#include "rw/audio/core/Send.h"
#include "rw/audio/core/SubMix.h"
#include "rw/audio/core/plugins/GainFader.h"
#include "rw/audio/core/plugins/HighPassButterworth.h"
#include "rw/audio/core/plugins/Limiter1.h"
#include "rw/audio/core/plugins/LowPassButterworth.h"
#include "rw/audio/core/plugins/Pan2D.h"
#include "rw/audio/core/plugins/Pan2D1.h"
#include "rw/audio/core/plugins/Pause.h"
#include "rw/audio/core/plugins/ReverbModel1.h"
#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/Pcm16BigDec.h"
#include "rw/audio/core/plugins/Dac.h"               // the output plug-in (phase D)
#include "rw/audio/core/plugins/SndPlayer1.h"
#include "rw/audio/core/Voice.h"
#include "rw/audio/core/SubMix.h"
#include "GameShared/GameClasses/Sound/Playback/Plugins/GainArray/CgsGainArrayPlugin.h" // the game-side 'JGA0'
#include "GameShared/GameClasses/Sound/Playback/Plugins/Ginsu/GinsuPlayer.h"            // the game-side 'Gns0'
#include "GameShared/GameClasses/Sound/Playback/Plugins/Streaming/internal/sndplayer1shared.h"

#include "rw/audio/core/plugins/ReverbIR1.h"   // ReverbIR1::ReverbParams
#include "SDKs/EATech/include/snd/snd9_system.h"   // Snd9::System::Init
#include "types.hpp" // intptr_t (the RwacPlugInEvent r5 ride-through)
#include <new>   // placement new (the in-carve construct)
#define CGS_ARTIST_CGSGENERICRWACFACTORY_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/RWAC/CgsGenericRwacFactory.cpp"
#define CGS_ARTIST_FILE_CGSGENERICRWACFACTORY_H "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h"
namespace rw
{
namespace audio
{
namespace core
{
    // The two host-side engine-entry shims the sound Playback callers dispatch
    // through BY NAME (bodied 2026-08-25, faithful-audio-engine phase B5): each
    // is the corresponding System method, exactly what the console `bl
    // rw::audio::core::System::Lock/Unlock` sites do.
    void RwacSystemLock(System* apSystem)
    {
        apSystem->Lock();
    }
    void RwacSystemUnlock(System* apSystem)
    {
        apSystem->Unlock();
    }
    // The 3-arg engine event entry: the console callers (Environment::StartDac /
    // StopDac) `bl rw::audio::core::PlugIn::Event` -- the pass-through tail-vcall into the
    // plug-in's vt[1] (the Dac's EventEvent). The int arg rides as the console r5
    // (a param-block pointer for events 0..2; 0 for start/stop).
    void RwacPlugInEvent(PlugIn* apPlugIn, int aiEvent, int aiArg)
    {
        apPlugIn->Event(aiEvent,
                      reinterpret_cast<void*>(static_cast<intptr_t>(aiArg)));
    }
} // namespace core
} // namespace audio
} // namespace rw

// CgsGenericRwacFactory.cpp:86. The submix plug-in slot the Snd9 system initialises onto.
static rw::audio::core::PlugIn** sppSnd9InitSubmix = 0;

namespace CgsSound
{
namespace Playback
{

const Name GenericRwacFeatureImplementation::SK_TYPE_NAME(
    "~GenericRwacFeatureImplementation~");

namespace
{
    const EntityFixer<GenericRwacFeatureImplementation>
        sGenericRwacFeatureImplementationFixer;
}

// CgsGenericRwacDataStructures.h. Unresolving a feature implementation drops
// every resolved plug-in handle (they are runtime registry handles, meaningless
// once the entity moves); AddRegistry resolves them again by GUID.
template <>
void EntityFixer<GenericRwacFeatureImplementation>::DoUnresolve(Entity& arEntity) const
{
    CGS_ASSERT_AT(GenericRwacFeatureImplementation::SK_TYPE_NAME == arEntity.mTypeName,
               "GenericRwacFeatureImplementation::SK_TYPE_NAME == lEntity.GetTypeName()",
               CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 418);

    GenericRwacFeatureImplementation& lrFeature =
        static_cast<GenericRwacFeatureImplementation&>(arEntity);
    for (u32 luI = 0; luI < lrFeature.GetPluginInfoCount(); ++luI)
        lrFeature.GetPluginInfoAddress(luI)->mHandle = 0;
}

// DWARF CgsGenericRwacDataStructures.h:433 (loops :441, :446, :451), ARTIST 0x82693D00: every record of the three tables is swapped
// (nothing to do here), then the type name is checked.
template <>
void EntityFixer<GenericRwacFeatureImplementation>::DoFixUp(Entity& arEntity) const
{
    GenericRwacFeatureImplementation& lImplementation = static_cast<GenericRwacFeatureImplementation&>(arEntity);
    for (u32 lu32I = 0; lu32I < lImplementation.GetPluginInfoCount(); ++lu32I)
        lImplementation.GetPluginInfoAddress(lu32I)->EndianSwap();
    for (u32 lu32I = 0; lu32I < lImplementation.GetParameterMapCount(); ++lu32I)
        lImplementation.GetParameterMapAddress(lu32I)->EndianSwap();
    for (u32 lu32I = 0; lu32I < lImplementation.GetSlotMapCount(); ++lu32I)
        lImplementation.GetSlotMapAddress(lu32I)->EndianSwap();

    CGS_ASSERT_AT(GenericRwacFeatureImplementation::SK_TYPE_NAME == arEntity.mTypeName,
               "GenericRwacFeatureImplementation::SK_TYPE_NAME == lEntity.GetTypeName()",
               CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 456);
}

// DWARF CgsGenericRwacDataStructures.h:466 (loops :468, :473, :478), ARTIST 0x82693E28: the check comes first.
template <>
void EntityFixer<GenericRwacFeatureImplementation>::DoFixDown(Entity& arEntity) const
{
    CGS_ASSERT_AT(GenericRwacFeatureImplementation::SK_TYPE_NAME == arEntity.mTypeName,
               "GenericRwacFeatureImplementation::SK_TYPE_NAME == lEntity.GetTypeName()",
               CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 465);

    GenericRwacFeatureImplementation& lImplementation = static_cast<GenericRwacFeatureImplementation&>(arEntity);
    for (u32 lu32I = 0; lu32I < lImplementation.GetPluginInfoCount(); ++lu32I)
        lImplementation.GetPluginInfoAddress(lu32I)->EndianSwap();
    for (u32 lu32I = 0; lu32I < lImplementation.GetParameterMapCount(); ++lu32I)
        lImplementation.GetParameterMapAddress(lu32I)->EndianSwap();
    for (u32 lu32I = 0; lu32I < lImplementation.GetSlotMapCount(); ++lu32I)
        lImplementation.GetSlotMapAddress(lu32I)->EndianSwap();
}

void GenericRwacFeatureImplementation::ResolvePluginInfoHandle(
    u32 au32Index, rw::audio::core::PlugInRegistry* apRegistry) const
{
    CGS_ASSERT_AT(au32Index < mu32PluginInfoCount, "lu32I < mu32PluginInfoCount", CGS_ARTIST_CGSGENERICRWACDATASTRUCTURES_H_FILE, 196);

    PluginInfo* lpInfo = GetPluginInfoAddress(au32Index);
    lpInfo->mHandle = apRegistry->GetPlugInHandle(lpInfo->mGuid);

    if (lpInfo->mHandle == 0)
    {
        char lGuidString[5] = { 0 };
        lGuidString[0] = static_cast<char>(lpInfo->mGuid >> 24);
        lGuidString[1] = static_cast<char>(lpInfo->mGuid >> 16);
        lGuidString[2] = static_cast<char>(lpInfo->mGuid >> 8);
        lGuidString[3] = static_cast<char>(lpInfo->mGuid);

        using namespace CgsDev::Message;
        if ((gxMessageFilterFlags & KX_FILTER_GLOBAL) != 0)
            *CgsDev::Log::gpDebugPrint << "*** AUDIO WARNING: could not resolve plugin with GUID of '" << lGuidString
                                       << "' This could lead to instability!\n";
    }
}
    // The process-wide default RWAC System accessor (bodied phase B5): the console
    // inlines the System::GetInstance() read (0x83271928) + the "mpSystem" assert (CgsGenericRwacFactory.h:59)
    // at every consumer.
    rw::audio::core::System* GetDefaultRwacSystem()
    {
        CGS_ASSERT_AT(rw::audio::core::System::GetInstance() != 0, "mpSystem", CGS_ARTIST_FILE_CGSGENERICRWACFACTORY_H, 59);
        return rw::audio::core::System::GetInstance();
    }
} // namespace Playback
} // namespace CgsSound

namespace CgsSound
{
namespace Playback
{

// ===========================================================================
// GenericRwacFactory  (AEMS-cascade wave 2026-08-28; register-level decode:
// progress/scratch_dossiers/aems_factory_cascade_codex.md, RWAC section)
// ===========================================================================

// ARTIST 0x82C654A8 (.bss 0x83008650) follows the feature-implementation fixer and precedes the internal feature names.
const Name GenericRwacFactory::SK_NAME("~GenericRwacFactory::SK_NAME~");

namespace
{
    const Name skInternalSubmixFeature("~InternalSubmixFeature~");
    const Name skInternalSendFeature("~InternalSendFeature~");
    const Name skInternalDacFeature("~InternalDacFeature~");

}

// @ 0x826C17A0. Store order per the decode: base Factory (name = the intern
// above), the final vtable (host: implicit), mpSystem, the two command-queue
// control words, the registry pointer, the in-place Registry -- then, under the
// RwacLock guard, the complete plug-in/decoder registration pass.
GenericRwacFactory::GenericRwacFactory(Environment& arEnvironment,
                                       const GenericRwacFactorySpec& akrSpec)
    : Factory(SK_NAME, arEnvironment),
      mpSystem(akrSpec.mpSystem),
      mpRegistry(reinterpret_cast<Registry*>(this + 1))
{
    ::new (mpRegistry) Registry(akrSpec.mRegistrySpec);

    // ---- the registration pass, under the console's RwacLock stack guard --------
    {
        RwacLock lLock(mpSystem);

        typedef rw::audio::core::PlugInRegistry     PlugInRegistry;
        typedef rw::audio::core::PlugInDescRunTime  PlugInDescRunTime;
        typedef rw::audio::core::DecoderRegistry    DecoderRegistry;

        PlugInRegistry* lpPlugInRegistry =
            rw::audio::core::System::GetPlugInRegistry(mpSystem);

        // The 25 RegisterPlugInRunTime calls in exact console order. Every descriptor
        // and every callback it publishes is now live on the host.
        #define CGS_RWAC_REGISTER(GETTER) \
            lpPlugInRegistry->RegisterPlugInRunTime( \
                reinterpret_cast<PlugInDescRunTime*>(GETTER))
        CGS_RWAC_REGISTER(rw::audio::core::AiffWriter::GetPlugInDescRunTime());          // 1  @0x82B968B0
        CGS_RWAC_REGISTER(rw::audio::core::BandPassIir2::GetPlugInDescRunTime());        // 2  @0x82B96A40
        CGS_RWAC_REGISTER(rw::audio::core::Dac::GetPlugInDescRunTime());                // 3  @0x82B96DB8 (phase D)
        CGS_RWAC_REGISTER(rw::audio::core::Gain::GetPlugInDescRunTime());                // 4  @0x82B97350
        CGS_RWAC_REGISTER(rw::audio::core::GainFader::GetPlugInDescRunTime());           // 5  @0x82B97368 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::HighPassIir2::GetPlugInDescRunTime());        // 6  @0x82B978B0 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::HighPassButterworth::GetPlugInDescRunTime()); // 7  @0x82B976D0
        CGS_RWAC_REGISTER(rw::audio::core::HighShelfIir2::GetPlugInDescRunTime());       // 8  @0x82B97978
        CGS_RWAC_REGISTER(rw::audio::core::Limiter1::GetPlugInDescRunTime());            // 9  @0x82B97AA0 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::LowPassIir2::GetPlugInDescRunTime());         // 10 @0x82B97DB0
        CGS_RWAC_REGISTER(rw::audio::core::LowPassButterworth::GetPlugInDescRunTime());  // 11 @0x82B97BF0 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::LowShelfIir2::GetPlugInDescRunTime());        // 12 @0x82B97E70
        CGS_RWAC_REGISTER(rw::audio::core::Pan2D::GetPlugInDescRunTime());               // 13 @0x82B984E8
        CGS_RWAC_REGISTER(rw::audio::core::Pan2D1::GetPlugInDescRunTime());              // 14 @0x82B98748 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::Pause::GetPlugInDescRunTime());               // 15 @0x82B9A130 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::PeakingIir2::GetPlugInDescRunTime());         // 16 @0x82B9A460
        CGS_RWAC_REGISTER(rw::audio::core::Rechannel::GetPlugInDescRunTime());           // 17 @0x82B9A718
        CGS_RWAC_REGISTER(rw::audio::core::Resample::GetPlugInDescRunTime());            // 18 @0x82B9A850 (phase E)
        CGS_RWAC_REGISTER(rw::audio::core::ReverbModel1::GetPlugInDescRunTime());        // 19 @0x82B9AD98
        CGS_RWAC_REGISTER(rw::audio::core::Send::GetPlugInDescRunTime());                // 20 @0x82B9B798
        CGS_RWAC_REGISTER(rw::audio::core::SndPlayer1::GetPlugInDescRunTime());          // 21 @0x82B9BE60
        CGS_RWAC_REGISTER(rw::audio::core::SubMix::GetPlugInDescRunTime());              // 22 @0x82B9C370 (phase E)
        #undef CGS_RWAC_REGISTER

        lpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::GinsuPlayer::GetPlugInDescRunTime());
        lpPlugInRegistry->RegisterPlugInRunTime(rw::audio::core::SndPlayer1_CgsStreamMod::GetPlugInDescRunTime());
        lpPlugInRegistry->RegisterPlugInRunTime(CgsSound::Playback::Plugins::GainArray::GetPlugInDescRunTime());

        // The decoder pass: the standard runtime set (Xas1 -> Xas -> EaXma, inside
        // RegisterStandardRunTimeDecoders @0x82B6B538) + Pcm16Big registered
        // directly (@0x82B91E38), through the lazily-created decoder registry
        // (@0x82B6DD78).
        DecoderRegistry* lpDecoderRegistry =
            rw::audio::core::System::GetDecoderRegistry(mpSystem);
        lpDecoderRegistry->RegisterStandardRunTimeDecoders();
        lpDecoderRegistry->RegisterDecoder(rw::audio::core::Pcm16BigDec::GetDecoderDesc());
    }   // ~RwacLock == System::Unlock (the console tail)
}

GenericRwacFactory::~GenericRwacFactory()
{
    using namespace CgsDev::Message;
    if ((gxMessageFilterFlags & KX_FILTER_GLOBAL) != 0)
        *CgsDev::Log::gpDebugPrint << "GenericRwacFactory::~GenericRwacFactory()\n";
}

void GenericRwacFactory::AddRegistry(Registry& arRegistry)
{
    RwacLock lLock(mpSystem);
    rw::audio::core::PlugInRegistry* lpPluginRegistry =
        rw::audio::core::System::GetPlugInRegistry(mpSystem);

    Registry::iterator lpEntity;
    for (lpEntity = arRegistry.begin(); lpEntity != arRegistry.end(); ++lpEntity)
    {
        if (GenericRwacFeatureImplementation::SK_TYPE_NAME == lpEntity->mTypeName)
        {
            const GenericRwacFeatureImplementation& lImplementation =
                static_cast<const GenericRwacFeatureImplementation&>(*lpEntity);
            const u32 lu32Count = lImplementation.GetPluginInfoCount();
            for (u32 lu32J = 0; lu32J < lu32Count; ++lu32J)
                lImplementation.ResolvePluginInfoHandle(lu32J, lpPluginRegistry);
        }
    }

    *mpRegistry += arRegistry;
}

// ARTIST 0x826D8C98 (DWARF CgsGenericRwacFactory.cpp:576). Turns a voice specification into the plug-in chain the
// audio core instantiates: the submix (submix and master voices), each feature's plug-ins with its slot and parameter
// maps, then the DAC for the master voice or one send chain per send.
GenericRwacVoiceConfig* GenericRwacFactory::SetupConfig(
    const VoiceSpec& lVoiceSpec, Voice& lBaseVoice, GenericRwacVoice& lVoiceOut)
{
    EVoiceType leVoiceType = lVoiceSpec.GetVoiceType();
    uint32_t lu32Channels = lVoiceSpec.GetChannelCount();
    uint32_t lu32ConfigCapacity = 32;
    uint32_t lu32CurrentConfig = 0;

    GenericRwacVoiceConfig& lVoiceConfigOut = GenericRwacVoiceConfig::Acquire(GetEnvironment(), lu32ConfigCapacity);
    GenericRwacVoiceScratchpad& lScratchpad = lVoiceConfigOut.GetScratchpad();

    lVoiceConfigOut.SetVoiceType(leVoiceType);
    switch (leVoiceType)
    {
    case E_PLAYER_VOICE:
        lVoiceConfigOut.SetProcessingStage(0);
        break;
    case E_SUBMIX_VOICE:
        lVoiceConfigOut.SetProcessingStage(lVoiceSpec.GetProcessingStage());
        break;
    case E_MASTER_VOICE:
        lVoiceConfigOut.SetProcessingStage(255);
        break;
    case E_VOICE_TYPE_COUNT:
        CGS_FAIL_AT("Invalid Voice Type", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 595);
        break;
    }

    uint32_t lu32CurrentPlugin = 0;

    if (leVoiceType != E_PLAYER_VOICE)
    {
        rw::audio::core::SubMix::ConstructorParams* lpParams = 0;
        if (leVoiceType == E_MASTER_VOICE)
        {
            lpParams = lScratchpad.Allocate<rw::audio::core::SubMix::ConstructorParams>();
            lpParams->pName = "Master";
        }

        const GenericRwacFeatureImplementation& lImplementation = GetFeatureImplementation(skInternalSubmixFeature);
        uint32_t lu32PluginInfoCount = lImplementation.GetPluginInfoCount();
        for (uint32_t lu32I = 0; lu32I < lu32PluginInfoCount; ++lu32I)
        {
            lVoiceConfigOut.SetConfig(lu32CurrentConfig++, lImplementation.GetPluginInfoHandle(lu32I),
                                      static_cast<uint8_t>(lu32Channels), lpParams);
        }
        lu32CurrentPlugin = 1;
    }

    uint32_t lu32FeatureCount = lVoiceSpec.GetVoiceSchema().GetFeatureSchemaCount();
    uint32_t lu32I;
    uint8_t lu8SendChannels = static_cast<uint8_t>(lu32Channels);

    for (lu32I = 0; lu32I < lu32FeatureCount; ++lu32I)
    {
        const GenericRwacFeatureImplementation& lImplementation =
            GetFeatureImplementation(lVoiceSpec.GetVoiceSchema().GetFeatureSchema(lu32I).GetName());
        uint32_t lu32PluginInfoCount = lImplementation.GetPluginInfoCount();
        uint32_t lu32J;

        for (lu32J = 0; lu32J < lu32PluginInfoCount; ++lu32J)
        {
            uint8_t lu8Channels = static_cast<uint8_t>(lImplementation.GetPluginInfoOutputChannels(lu32J));
            if (lu8Channels == 0)
            {
                lu8Channels = static_cast<uint8_t>(lu32Channels);
                CGS_ASSERT_AT(lu8Channels > 0, "lu8Channels > 0", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 645);
            }
            lVoiceConfigOut.SetConfig(lu32CurrentConfig++, lImplementation.GetPluginInfoHandle(lu32J), lu8Channels, 0);
            if (lu32PluginInfoCount - 1 == lu32J)
            {
                lu8SendChannels = lu8Channels;
            }
        }

        uint32_t lu32SlotMapCount = lImplementation.GetSlotMapCount();
        for (lu32J = 0; lu32J < lu32SlotMapCount; ++lu32J)
        {
            uint32_t lu32SlotIndex = lBaseVoice.GetIndexOfSlot(lImplementation.GetSlotMapName(lu32J));
            if (lu32SlotIndex != static_cast<uint32_t>(-1))
            {
                Slot& lSlot = lBaseVoice.GetSlot(lu32SlotIndex);
                lSlot.SetPluginOffset(lImplementation.GetSlotMapOffset(lu32J) + lu32CurrentPlugin);
                const ISlotFactory* lpSlotFactory =
                    ISlotFactory::GetFactory(lImplementation.GetSlotMapRuntimeClass(lu32J));
                CGS_ASSERT_STREAM_AT(lpSlotFactory != 0,
                                     "Could not find Slot Factory with name of "
                                         << lImplementation.GetSlotMapRuntimeClass(lu32J) << "\n",
                                     CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 672);
                ISlotImplementation* mpSlot = lpSlotFactory->DoCreateSlot(lBaseVoice);
                lSlot.SetImplementation(mpSlot);
            }
        }

        uint32_t lu32ParamterMapCount = lImplementation.GetParameterMapCount();
        for (lu32J = 0; lu32J < lu32ParamterMapCount; ++lu32J)
        {
            uint32_t lu32ParamIndex = lBaseVoice.GetIndexOfInputParameter(lImplementation.GetParameterMapName(lu32J));
            if (lu32ParamIndex != static_cast<uint32_t>(-1))
            {
                GenericRwacVoice::ParameterMap lParameterMap;
                lParameterMap.mu8ParameterIndex = static_cast<uint8_t>(lu32ParamIndex);
                lParameterMap.mu8PluginOffset =
                    static_cast<uint8_t>(lImplementation.GetParameterMapOffset(lu32J) + lu32CurrentPlugin);
                lParameterMap.mu8Attribute = static_cast<uint8_t>(lImplementation.GetParameterMapAttribute(lu32J));
                lParameterMap.mu8Direction = E_PARAMETER_INPUT;
                lVoiceOut.AddParameterMap(lParameterMap);
            }
            else
            {
                lu32ParamIndex = lBaseVoice.GetIndexOfOutputParameter(lImplementation.GetParameterMapName(lu32J));
                if (lu32ParamIndex != static_cast<uint32_t>(-1))
                {
                    GenericRwacVoice::ParameterMap lParameterMap;
                    lParameterMap.mu8ParameterIndex = static_cast<uint8_t>(lu32ParamIndex);
                    lParameterMap.mu8PluginOffset =
                        static_cast<uint8_t>(lImplementation.GetParameterMapOffset(lu32J) + lu32CurrentPlugin);
                    lParameterMap.mu8Attribute = static_cast<uint8_t>(lImplementation.GetParameterMapAttribute(lu32J));
                    lParameterMap.mu8Direction = E_PARAMETER_OUTPUT;
                    lVoiceOut.AddParameterMap(lParameterMap);
                }
                else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "GenericRwacFactory: Voice has no parameter "
                                               << lImplementation.GetParameterMapName(lu32J) << " for feature "
                                               << lImplementation.GetName() << "\n";
                }
            }
        }

        lu32CurrentPlugin += lu32PluginInfoCount;
    }

    uint32_t lu32SendCount = lVoiceSpec.GetSendCount();
    if (leVoiceType == E_MASTER_VOICE)
    {
        CGS_ASSERT_AT(0 == lu32SendCount, "0 == lu32SendCount", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 730);
        lVoiceConfigOut.SetFirstSendPlugin(0);
        const GenericRwacFeatureImplementation& lImplementation = GetFeatureImplementation(skInternalDacFeature);
        uint32_t lu32PluginInfoCount = lImplementation.GetPluginInfoCount();
        for (uint32_t lu32I = 0; lu32I < lu32PluginInfoCount; ++lu32I)
        {
            lVoiceConfigOut.SetConfig(lu32CurrentConfig++, lImplementation.GetPluginInfoHandle(lu32I), 0, 0);
        }
    }
    else
    {
        lVoiceConfigOut.SetFirstSendPlugin(lu32CurrentConfig);
        const GenericRwacFeatureImplementation& lImplementation = GetFeatureImplementation(skInternalSendFeature);
        uint32_t lu32PluginInfoCount = lImplementation.GetPluginInfoCount();
        for (uint32_t lu32I = 0; lu32I < lu32SendCount; ++lu32I)
        {
            for (uint32_t lu32J = 0; lu32J < lu32PluginInfoCount; ++lu32J)
            {
                lVoiceConfigOut.SetConfig(lu32CurrentConfig++, lImplementation.GetPluginInfoHandle(lu32J),
                                          lu8SendChannels, 0);
            }
        }
    }

    lVoiceConfigOut.SetPluginCount(lu32CurrentConfig);
    return &lVoiceConfigOut;
}

// ARTIST 0x826FA468 (unnamed export; called through the vtable slot, DWARF BrnSoundUnity
// parameters lVoiceSpec / lhVoiceOut / luiIdent; PS3 0x8A9BD0): drop the out-handle's voice,
// create the voice class GetVoiceType names through CreateVoiceInternal<T> (each result
// assigned through the view and Handle<Voice>::operator=, 0x826A7640), assert "BAD VOICE"
// otherwise (CgsGenericRwacFactory.cpp:280, 0x118 at 0x826FA4BC), `return lhVoiceOut;`.
bool GenericRwacFactory::DoCreateVoice(const VoiceSpec& lVoiceSpec,
                                       Handle<Voice>& lhVoiceOut,
                                       u32 luiIdent)
{
    lhVoiceOut = Handle<Voice>();
    switch (lVoiceSpec.GetVoiceType())
    {
    case E_PLAYER_VOICE:
        lhVoiceOut = CreateVoiceInternal<GenericRwacPlayerVoice>(lVoiceSpec, luiIdent);
        break;
    case E_SUBMIX_VOICE:
        lhVoiceOut = CreateVoiceInternal<GenericRwacSubmixVoice>(lVoiceSpec, luiIdent);
        break;
    case E_MASTER_VOICE:
        lhVoiceOut = CreateVoiceInternal<GenericRwacMasterVoice>(lVoiceSpec, luiIdent);
        break;
    default:
        CGS_FAIL_AT("BAD VOICE",
                    "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/RWAC/CgsGenericRwacFactory.cpp", 280);
        break;
    }
    return lhVoiceOut;
}

// ARTIST @0x826D8748. A plug-in event command optionally consumes the next
// queued parameter command and translates the compact cross-thread payload into
// the concrete RWAC event record. Player-play is the only multi-field record;
// the send/reverb/ginsu parameter records each contain one pointer.
void GenericRwacFactory::HandlePluginEvent(uintptr_t luCommandSize, uintptr_t* lauCommandBuffer)
{
    RwacCommandPluginEvent lCommand(luCommandSize, lauCommandBuffer);              // :317
    rw::audio::core::SndPlayer1::PlayParams lPlayParams;                           // :318
    rw::audio::core::Send::ConnectByPointerParams lConnectParams;                  // :319
    rw::audio::core::ReverbIR1::ReverbParams lReverbParams;                        // :320
    rw::audio::core::GinsuPlayer::PlayParams lAttachParams;                        // :322
    void* lpvParams = 0;                                                           // :324
    f32* lpf32PostPlayEventRequestHandleAddress = 0;                               // :325

    if (lCommand.HasParameters())                                                  // :327
    {
        luCommandSize = SKU_COMMAND_SIZE;
        if (!mCommandQueue.IsEmpty())                                              // :331
        {
            mCommandQueue.GetCommand(luCommandSize, lauCommandBuffer);
            switch (lauCommandBuffer[0])                                           // :334
            {
            default:
                CGS_FAIL_AT("Invalid Command", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 338);
                break;
            case E_RWAC_COMMAND_PLAYER_PLAY_PARAMETERS:
            {
                RwacCommandPlayerPlayParameters lParameters(luCommandSize, lauCommandBuffer);   // :345
                CGS_ASSERT_AT(lParameters.GetRequestHandleAddress(),
                              "lParameters.GetRequestHandleAddress()", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 346);
                char laStreamPath[128];                                            // :348
                const char* lpStreamPath = 0;                                      // :349
                if (lParameters.GetWaveContent()->GetStreamPath(laStreamPath, sizeof(laStreamPath)))
                {
                    lpStreamPath = laStreamPath;
                    if (CgsDev::Message::gxMessageFilterFlags & 1)
                    {
                        *CgsDev::Log::gpDebugPrint << "Stream path: " << laStreamPath << "\n";
                    }
                }
                lPlayParams.pStreamFilePath = lpStreamPath;
                lPlayParams.startTime = 0.0;
                lPlayParams.streamFileOffset = 0.0;
                lPlayParams.pRamData = lParameters.GetWaveContent()->GetData(E_CONTENT_STATE_LOADED);
                lPlayParams.streamPoolGuid = 0;
                lPlayParams.expelMode = 0.0f;
                lPlayParams.requestHandle = 0.0f;
                lpvParams = &lPlayParams;
                lpf32PostPlayEventRequestHandleAddress = lParameters.GetRequestHandleAddress();
                break;
            }
            case E_RWAC_COMMAND_PLAYER_IS_REQUEST_DONE_PARAMETERS:
            {
                RwacCommandPlayerIsRequestDoneParameters lParameters(luCommandSize, lauCommandBuffer);   // :374
                lpvParams = lParameters.mpParams;
                break;
            }
            case E_RWAC_COMMAND_SEND_CONNECT_PARAMETERS:
            {
                RwacCommandSendConnectParameters lParameters(luCommandSize, lauCommandBuffer);           // :383
                lConnectParams.pSubMix = lParameters.mpSubmix;
                lpvParams = &lConnectParams;
                break;
            }
            case E_RWAC_COMMAND_REVERBIR_APPLY_IR_DATA:
            {
                RwacCommandApplyReverbIRFile lParameters(luCommandSize, lauCommandBuffer);               // :393
                lReverbParams.pReverbIRFile = lParameters.mpvReverbIRFile;
                lpvParams = &lReverbParams;
                break;
            }
            case E_RWAC_COMMAND_GINSU_ATTACH_DATA_PARAMETERS:
            {
                RwacCommandGinsuAttachDataParameters lParameters(luCommandSize, lauCommandBuffer);       // :407
                lAttachParams.pGinFile = lParameters.GetRamData();
                lpvParams = &lAttachParams;
                break;
            }
            }
        }
    }

    lCommand.GetPlugin()->Event(static_cast<int>(lCommand.GetEvent()), lpvParams); // :419

    if (&lPlayParams == lpvParams)                                                 // :423
    {
        CGS_ASSERT_AT(lpf32PostPlayEventRequestHandleAddress,
                      "lpf32PostPlayEventRequestHandleAddress", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 425);
        *lpf32PostPlayEventRequestHandleAddress = lPlayParams.requestHandle;       // :427
    }
}

void GenericRwacFactory::DoUpdate(f32 /*lf32TimeStep*/)
{
    CgsDev::PerfMonCpu::StartMonitor(GetEnvironment().GetCpuMonitors().miRwacFactoryUpdate);   // :440
    bool lbInitSnd9 = false;                                                       // :443
    uintptr_t lauCommandBuffer[SKU_COMMAND_SIZE];                                  // :452
    uintptr_t luCommandSize;                                                       // :453

    while (luCommandSize = SKU_COMMAND_SIZE, !mCommandQueue.IsEmpty())             // :455
    {
        mCommandQueue.GetCommand(luCommandSize, lauCommandBuffer);
        switch (lauCommandBuffer[0])                                               // :459
        {
        default:
            CGS_FAIL_AT("Invalid Command", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 463);
            break;
        case E_RWAC_COMMAND_VOICE_CREATE_INSTANCE:
        {
            RwacCommandVoiceCreateInstance lCommand(luCommandSize, lauCommandBuffer);   // :469
            GenericRwacVoiceConfig* lpVoiceConfig = lCommand.mpConfig;             // :470
            CGS_ASSERT_AT(lpVoiceConfig, "lpVoiceConfig", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 472);
            *lCommand.mppVoice = rw::audio::core::Voice::CreateInstance(           // :477
                lpVoiceConfig->GetProcessingStage(), lpVoiceConfig->GetPluginCount(),
                &lpVoiceConfig->GetConfig(0), lCommand.mpppPlugin, mpSystem);
            lCommand.mpPlaybackVoice->SetPlaybackState(E_PLAYBACK_STATE_STOPPED);
            lCommand.mpPlaybackVoice->AcknowledgePlaybackStateChange();
            rw::audio::core::PlugIn** lppSubmix = lCommand.mppSubmix;              // :482
            if (lppSubmix)                                                         // :484
            {
                *lppSubmix = (*lCommand.mpppPlugin)[0];
            }
            if (lpVoiceConfig->GetVoiceType() == E_MASTER_VOICE && *lCommand.mppVoice)   // :491
            {
                rw::audio::core::PlugIn* lpSubmixPlugin = (*lCommand.mpppPlugin)[0];     // :493
                rw::audio::core::PlugIn* lpDacPlugin =                             // :494
                    (*lCommand.mpppPlugin)[lpVoiceConfig->GetPluginCount() - 1];
                mpSystem->SetMasteringSubMix(lpSubmixPlugin);                      // :496
                lpDacPlugin->Event(3, 0);                                          // :497
                GetEnvironment().SetDacPlugin(lpDacPlugin);
                lbInitSnd9 = true;
            }
            lpVoiceConfig->Release();
            break;
        }
        case E_RWAC_COMMAND_VOICE_RELEASE:
        {
            RwacCommandVoiceRelease lCommand(luCommandSize, lauCommandBuffer);     // :514
            rw::audio::core::Voice::Release(lCommand.mpVoice);                     // :516
            break;
        }
        case E_RWAC_COMMAND_PLUGIN_SET_ATTRIBUTE:
            CGS_FAIL_AT("I deprecated this", CGS_ARTIST_CGSGENERICRWACFACTORY_FILE, 522);
            break;
        case E_RWAC_COMMAND_PLUGIN_GET_ATTRIBUTE:
        {
            RwacCommandPluginGetAttribute lCommand(luCommandSize, lauCommandBuffer);   // :529
            lCommand.mpPlugin->GetAttribute(static_cast<int>(lCommand.muAttribute), lCommand.mpfAddress);   // :531
            break;
        }
        case E_RWAC_COMMAND_PLUGIN_EVENT:
            HandlePluginEvent(luCommandSize, lauCommandBuffer);                    // :538
            break;
        }
    }

    if (lbInitSnd9)                                                                // :548
    {
        rw::audio::core::System::GetInstance()->Unlock();                          // :553
        rw::audio::core::PlugIn* lpSubmix = sppSnd9InitSubmix ? *sppSnd9InitSubmix : 0;   // :556
        SNDSYS_linkealayer3();                                                     // :558
        Snd9::System::Init(lpSubmix);                                              // :560
        rw::audio::core::System::GetInstance()->Lock();                            // :563
    }
    CgsDev::PerfMonCpu::StopMonitor(GetEnvironment().GetCpuMonitors().miRwacFactoryUpdate);   // :568
}

// @0x826E9990. Select the concrete content class from the authored ContentType,
// construct it in a factory-owned carve, and return one owned handle reference.
// DWARF (BrnSoundUnity) parameters lContentSpec / lhContentOut / luiIdent; GetContentType
// is read once per test (two calls, ARTIST 0x826E99B0 / 0x826E9A00); each branch assigns
// the FactoryNew<T> handle through the CgsHandle.h:239 view and Handle<Content>::operator=
// (0x826A7070), the temporary released after it; the fail is CgsGenericRwacFactory.cpp:303
// (0x12F at 0x826E9A54, PS3 the same line); `return lhContentOut;` is operator bool.
bool GenericRwacFactory::DoCreateContent(const ContentSpec& lContentSpec,
                                         Handle<Content>& lhContentOut,
                                         u32 luiIdent)
{
    if (lContentSpec.GetContentType().GetName() == GenericRwacWaveContent::SK_WAVE_DATA_CONTENT_TYPE)
    {
        lhContentOut = FactoryNew<GenericRwacWaveContent>(lContentSpec, luiIdent);
    }
    else if (lContentSpec.GetContentType().GetName() == GenericRwacReverbIRContent::SK_REVERB_IR_DATA_CONTENT_TYPE)
    {
        lhContentOut = FactoryNew<GenericRwacReverbIRContent>(lContentSpec, luiIdent);
    }
    else
    {
        CGS_FAIL_AT("Unknown content type",
                    "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/RWAC/CgsGenericRwacFactory.cpp", 303);
    }
    return lhContentOut;
}

} // namespace Playback
} // namespace CgsSound


void HACK_SetSnd9InitSubmix(CgsSound::Playback::Handle<CgsSound::Playback::SubmixVoice> ahSubmix)
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "HACK_SetSnd9InitSubmix() called using voice"
                                   << ahSubmix->GetIdent()
                                   << "\n";
    }
    sppSnd9InitSubmix = ahSubmix->GetSubmixAddress();
    // The by-value handle releases its reference as it is destroyed.
}

#undef CGS_ARTIST_FILE_CGSGENERICRWACFACTORY_H
