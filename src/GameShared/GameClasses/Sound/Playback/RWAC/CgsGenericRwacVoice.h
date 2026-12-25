#ifndef CGS_SOUND_PLAYBACK_RWAC_CGSGENERICRWACVOICE_H
#define CGS_SOUND_PLAYBACK_RWAC_CGSGENERICRWACVOICE_H

#include "types.hpp"
#include "rw/audio/core/Voice.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"                   // Send / InputParameter / OutputParameter (Update<T>)
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GetCommandQueue, RwacCommandPluginGetAttribute
#include "rw/audio/core/PlugIn.h"                                             // PlugIn::SetAttribute

// ARTIST's file string for this header's inline asserts (0x820AB8D8).
#define CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE \
    "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacVoice.h"

namespace rw { namespace audio { namespace core {
class System;
class Voice;
class PlugIn;
} } }

namespace CgsSound
{
namespace Playback
{

class GenericRwacFactory;
class Voice;
struct VoiceSpec;
struct SubmixVoice;

// The non-polymorphic RWAC half shared by the player, submix and master wrapper
// classes. The X360 wrappers use multiple inheritance: their ordinary Playback
// Voice base is first and this block follows it at +0x2C/+0x30.
struct GenericRwacVoice
{
    struct ParameterMap
    {
        u8 mu8ParameterIndex;
        u8 mu8PluginOffset;
        u8 mu8Attribute;
        u8 mu8Direction;
    };

    // DWARF CgsGenericRwacVoice.h:408, header-inline: ARTIST's inlined copies store only
    // these four members (+0x00, +0x04, +0x50 word, +0x54 byte: GenericRwacPlayerVoice ctor
    // 0x826C7FEC..0x826C7FF8, FactoryNew<GenericRwacSubmixVoice> 0x826DFDF4..0x826DFE04,
    // AemsPlayerVoice ctor 0x826DA244..0x826DA250); the plug-in table fields are written
    // by CreateVoiceInstance.
    GenericRwacVoice()
        : mpFactory(0), mpVoice(0), mu32ParameterMapCount(0), mu8Flags(0)
    {
    }
    ~GenericRwacVoice();

    bool CreateVoiceInstance(const VoiceSpec& akrSpec, Voice& arBaseVoice,
                             GenericRwacFactory& arFactory,
                             rw::audio::core::PlugIn** appSubmix);

    // CgsGenericRwacVoice.h:357/360/374 (DWARF), bodied inline below.
    rw::audio::core::PlugIn* GetPlugin(uint32_t lu32I);
    rw::audio::core::PlugIn* GetSendPlugin(uint32_t lu32Index);
    GenericRwacFactory& GetRwacFactory();

    f32 GetCpuTicks()
    {
        return mpVoice ? static_cast<f32>(static_cast<u32>(mpVoice->miLastFrameCpuTicks))
                       : 0.0f;
    }
    // DWARF CgsGenericRwacVoice.h:532 (header-inline member template, one instantiation per wrapper voice:
    // ARTIST 0x826C6148 / 0x826D7F70 / 0x826D83E0 / 0x826DA6E8 / 0x826E14D0, 856 B each); defined below.
    template <class T>
    void Update(rw::audio::core::System* lpRwacSystem, T& lVoice);

    bool ConnectSend(u32 au32Index, SubmixVoice* apSubmix);

    static const u32 SKU32_PARAMETER_MAP_COUNT = 16;   // DWARF CgsGenericRwacVoice.h:326
    // DWARF CgsGenericRwacVoice.h:348, header-inline (GenericRwacFactory::SetupConfig expands it at 0x826D9524 and 0x826D96C8).
    void AddParameterMap(ParameterMap lParameterMap)
    {
        CGS_ASSERT_AT(mu32ParameterMapCount < SKU32_PARAMETER_MAP_COUNT,
                      "mu32ParameterMapCount < SKU32_PARAMETER_MAP_COUNT", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 442);
        maParameterMap[mu32ParameterMapCount] = lParameterMap;
        ++mu32ParameterMapCount;
    }

    // DWARF CgsGenericRwacVoice.h:377 / :382: the +0x54 flags byte's accessors (ARTIST's AemsContentSlot::DoPlay
    // 0x826DAFF0 ors bit 1 into it: lbz / ori 2 / stb).
    u8 GetFlags() const { return mu8Flags; }
    void SetFlags(u8 au8Flags) { mu8Flags = au8Flags; }

    rw::audio::core::Voice* GetRwacVoice() const { return mpVoice; }
    u32 GetPluginCount() const { return mu16PluginCount; }

private:
    GenericRwacFactory*       mpFactory;            // X360 +0x00
    rw::audio::core::Voice*   mpVoice;              // +0x04
    rw::audio::core::PlugIn** mppPlugin;            // +0x08
    u16                       mu16PluginCount;       // +0x0C
    u16                       mu16FirstSendPlugin;   // +0x0E
    ParameterMap              maParameterMap[SKU32_PARAMETER_MAP_COUNT];   // +0x10
    u32                       mu32ParameterMapCount; // +0x50
    u8                        mu8Flags;              // +0x54
};

// CgsGenericRwacVoice.h:467 (DWARF h:357). ARTIST copy 0x82682700, asserts 469/470.
inline rw::audio::core::PlugIn* GenericRwacVoice::GetPlugin(uint32_t lu32I)
{
    CGS_ASSERT_AT(lu32I < mu16PluginCount,
        "lu32I < mu16PluginCount", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 469);
    CGS_ASSERT_AT(mppPlugin[lu32I],
        "mppPlugin[lu32I]", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 470);
    return mppPlugin[lu32I];
}

// CgsGenericRwacVoice.h:477 (DWARF h:360). ARTIST copy 0x82682788: its own index
// asserts (479, then 483/484 -- not a GetPlugin call; PS3 inlines the same lines).
inline rw::audio::core::PlugIn* GenericRwacVoice::GetSendPlugin(uint32_t lu32Index)
{
    CGS_ASSERT_AT(mu16FirstSendPlugin > 0,
        "mu16FirstSendPlugin > 0", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 479);
    uint32_t lu32I = mu16FirstSendPlugin + lu32Index;
    CGS_ASSERT_AT(lu32I < mu16PluginCount,
        "lu32I < mu16PluginCount", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 483);
    CGS_ASSERT_AT(mppPlugin[lu32I],
        "mppPlugin[lu32I]", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 484);
    return mppPlugin[lu32I];
}

// CgsGenericRwacVoice.h:596 (DWARF h:374). ARTIST copy 0x82682840, assert 598.
inline GenericRwacFactory& GenericRwacVoice::GetRwacFactory()
{
    CGS_ASSERT_AT(mpFactory,
        "mpFactory", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 598);
    return *mpFactory;
}

// DWARF CgsGenericRwacVoice.h:532 (locals :540 lu32SendCount, :542 lu32InputParameterCount, :544 lu32I,
// :545 lbSendParameters, :547 lu8NewFlags, :552 lSend, :563 lParameterMap, :569 / :579 lParameter,
// :584 lCommand). ARTIST keeps one out-of-line copy per wrapper voice (the DoUpdate overrides branch to it)
// and calls Voice::GetSend / GetInputParameter / GetOutputParameter out of line (0x82693840 / 0x82693930 /
// 0x82693A20) while inlining GetPlugin, PlugIn::SetAttribute and the command post.
template <class T>
void GenericRwacVoice::Update(rw::audio::core::System* lpRwacSystem, T& lVoice)
{
    CGS_ASSERT_AT(lpRwacSystem,
        "lpRwacSystem", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 536);
    if (mpVoice)
    {
        const uint32_t lu32SendCount = lVoice.GetSendCount();
        const uint32_t lu32InputParameterCount = lVoice.GetInputParameterCount();
        uint32_t lu32I;
        const bool lbSendParameters = (GetFlags() & 2) != 0;
        const uint8_t lu8NewFlags = static_cast<uint8_t>(GetFlags() & ~2);
        SetFlags(lu8NewFlags);

        for (lu32I = 0; lu32I < lu32SendCount; ++lu32I)
        {
            const Send& lSend = lVoice.GetSend(lu32I);
            if (lSend.HasChanged() || lbSendParameters)
            {
                GetSendPlugin(lu32I)->SetAttribute(lpRwacSystem, 0, lSend.Get());
            }
        }

        for (lu32I = 0; lu32I < mu32ParameterMapCount; ++lu32I)
        {
            ParameterMap lParameterMap = maParameterMap[lu32I];
            if (lParameterMap.mu8Direction == 0)
            {
                CGS_ASSERT_AT(lParameterMap.mu8ParameterIndex < lu32InputParameterCount,
                    "lParameterMap.mu8ParameterIndex < lu32InputParameterCount",
                    CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 567);
                const InputParameter& lParameter = lVoice.GetInputParameter(lParameterMap.mu8ParameterIndex);
                if (lParameter.HasChanged() || lbSendParameters)
                {
                    GetPlugin(lParameterMap.mu8PluginOffset)->SetAttribute(lpRwacSystem, lParameterMap.mu8Attribute,
                                                                   lParameter.Get());
                }
            }
            else
            {
                OutputParameter& lParameter = lVoice.GetOutputParameter(lParameterMap.mu8ParameterIndex);
                RwacCommandPluginGetAttribute lCommand(GetPlugin(lParameterMap.mu8PluginOffset),
                                                       lParameterMap.mu8Attribute, lParameter.GetAddress());
                GetRwacFactory().GetCommandQueue() << lCommand;
            }
        }
    }
}

} // namespace Playback
} // namespace CgsSound

#endif
