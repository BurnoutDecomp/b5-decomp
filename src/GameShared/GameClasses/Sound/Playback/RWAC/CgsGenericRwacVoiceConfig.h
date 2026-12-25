#ifndef CGS_SOUND_PLAYBACK_RWAC_GENERIC_RWAC_VOICE_CONFIG_H
#define CGS_SOUND_PLAYBACK_RWAC_GENERIC_RWAC_VOICE_CONFIG_H

#include "types.hpp"

#include "rw/rwcore_structs.h"  // rw::IResourceAllocator
#include "rw/audio/core/Voice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsEnvironment.h"  // the REAL Environment (GetAllocator)
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"

// ARTIST's __FILE__ for CgsGenericRwacVoice.h (DWARF Rwac/CgsGenericRwacVoice.h declares GetConfig:85 and
// AddParameterMap:177 inline): GenericRwacFactory::SetupConfig 0x826D8C98 loads this string for their asserts
// at :225 and :442.
#ifndef CGS_ARTIST_CGSGENERICRWACVOICE_H_FILE
#define CGS_ARTIST_CGSGENERICRWACVOICE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacVoice.h"
#endif

// ============================================================================
// GameShared/GameClasses/Sound/Playback/Rwac/CgsGenericRwacVoiceConfig.h
//
// MINIMAL home for the one bodied func of the GenericRwacVoiceConfig TU:
//   CgsSound::Playback::GenericRwacVoiceConfig::operator new(size_t, Environment&)
//     @ 0x826AEEE8   (placement new, DWARF CgsGenericRwacVoice.h:156)
//
// The full GenericRwacVoiceConfig (PlugInConfig[32] + scratchpad + counters, DWARF
// CgsGenericRwacVoice.h:96) is its own keystone TU; only the allocation entry point
// is reconstructed in this group. (2026-08-25 wave 4: the former TU-local minimal
// `struct Environment { GetAllocator(); }` rival is RETIRED -- the real
// CgsEnvironment.h home is includable since the wave-3 Object fold, and its
// GetAllocator is header-inline.)
// ============================================================================

namespace CgsSound
{
namespace Playback
{

    struct GenericRwacVoiceScratchpad
    {
        static const u32 SKU32_SCRATCHPAD_SIZE = 64;   // DWARF CgsGenericRwacVoice.h:44

        GenericRwacVoiceScratchpad() : muIndex(0) {}

        // DWARF CgsGenericRwacVoice.h:51.
        void* Allocate(size_t luSize)
        {
            if (muIndex + luSize <= SKU32_SCRATCHPAD_SIZE)
            {
                void* lpvResult = &mau8Buff[muIndex];
                muIndex += luSize;
                return lpvResult;
            }
            CGS_FAIL_AT("Allocate Failed", CGS_ARTIST_CGSGENERICRWACVOICE_H_FILE, 77);
            return 0;
        }
        // DWARF CgsGenericRwacVoice.h:84. ARTIST 0x8268FC58 (SubMix::ConstructorParams).
        template <class T>
        T* Allocate()
        {
            return static_cast<T*>(Allocate(sizeof(T)));
        }

    private:
        size_t muIndex;
        u8 mau8Buff[SKU32_SCRATCHPAD_SIZE];
    };

    struct GenericRwacVoiceConfig
    {
        static const u32 SKU32_CONFIG_COUNT = 32;   // DWARF CgsGenericRwacVoice.h:98

        // CgsGenericRwacVoice.h:156. Allocates the config block through the sound
        // Environment's RenderWare IResourceAllocator; returns the base pointer.
        void* operator new(size_t auSize, Environment& arEnvironment);
        void operator delete(void* apMemory, Environment& arEnvironment);

        // DWARF CgsGenericRwacVoice.h:166, header-inline: ARTIST's inlined copy stores only the scratchpad index and
        // the environment (0x826D8CE8 / 0x826D8CF0).
        GenericRwacVoiceConfig(Environment& arEnvironment, u32 /*lu32Capacity*/)
            : mEnvironment(arEnvironment)
        {
        }
        // DWARF CgsGenericRwacVoice.h:103.
        static GenericRwacVoiceConfig& Acquire(Environment& arEnvironment, u32 lu32Capacity)
        {
            return *new (arEnvironment) GenericRwacVoiceConfig(arEnvironment, lu32Capacity);
        }

        rw::audio::core::PlugInConfig& GetConfig(u32 au32Index)
        {
            return maConfig[au32Index];
        }
        void SetConfig(u32 au32Index, void* apHandle, u8 au8Channels,
                       void* apContext)
        {
            CGS_ASSERT_AT(au32Index < SKU32_CONFIG_COUNT, "lu32I < SKU32_CONFIG_COUNT",
                          CGS_ARTIST_CGSGENERICRWACVOICE_H_FILE, 225);
            maConfig[au32Index].plugInHandle = static_cast<rw::audio::core::PlugInDescRunTime*>(apHandle);
            maConfig[au32Index].outputChannels = au8Channels;
            maConfig[au32Index].pConstructorParams = apContext;
        }

        GenericRwacVoiceScratchpad& GetScratchpad() { return mScratchPad; }
        u32 GetPluginCount() const { return mu32PluginCount; }
        void SetPluginCount(u32 auCount) { mu32PluginCount = auCount; }
        u32 GetFirstSendPlugin() const { return mu32FirstSendPlugin; }
        void SetFirstSendPlugin(u32 auIndex) { mu32FirstSendPlugin = auIndex; }
        int GetProcessingStage() const { return miProcessingStage; }
        void SetProcessingStage(int aiStage) { miProcessingStage = aiStage; }
        EVoiceType GetVoiceType() const { return meVoiceType; }
        void SetVoiceType(EVoiceType aeType) { meVoiceType = aeType; }
        Environment& GetEnvironment() const { return mEnvironment; }
        // Header-inline: GenericRwacFactory::DoUpdate expands it (0x826D8B6C..0x826D8BA0).
        void Release() { mEnvironment.Free(this); }

    private:
        rw::audio::core::PlugInConfig maConfig[SKU32_CONFIG_COUNT];
        GenericRwacVoiceScratchpad mScratchPad;
        u32 mu32PluginCount;
        u32 mu32FirstSendPlugin;
        int miProcessingStage;
        EVoiceType meVoiceType;
        Environment& mEnvironment;
    };

} // namespace Playback
} // namespace CgsSound

#endif // CGS_SOUND_PLAYBACK_RWAC_GENERIC_RWAC_VOICE_CONFIG_H
