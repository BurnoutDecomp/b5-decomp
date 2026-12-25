#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoice.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoiceConfig.h"
#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h"
#include "GameShared/GameClasses/Sound/Playback/CgsMasterVoice.h"
#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Voice.h"
#include "rw/audio/core/Send.h"

#include "rw/math/fpu/scalar_operation.h"  // rw::math::fpu::Min / Max / Clamp
#include <cstdlib>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

namespace CgsSound
{
namespace Playback
{


// ARTIST's file string for this file's asserts (0x820B2E60).
#define CGS_GENERIC_RWAC_VOICE_CPP_ASSERT_FILE \
    "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/RWAC/CgsGenericRwacVoice.cpp"

// @0x826C1DC0 (DWARF cpp:53, local lCommand cpp:59). Release of the vendor voice is
// marshalled through the owning GenericRwacFactory's command queue, unconditionally:
// ARTIST asserts the master voice still exists (cpp:57), builds the release record
// (whose constructor asserts the voice) and posts it.
GenericRwacVoice::~GenericRwacVoice()
{
    CGS_ASSERT_AT(MasterVoice::IsAvailable(),
        "MasterVoice::IsAvailable()", CGS_GENERIC_RWAC_VOICE_CPP_ASSERT_FILE, 57);
    RwacCommandVoiceRelease lCommand(mpVoice);
    GetRwacFactory().GetCommandQueue() << lCommand;

    mpVoice = 0;
    mppPlugin = 0;
    mpFactory = 0;
    mu16PluginCount = 0;
}

// @0x826D9B40 (DWARF cpp:74, locals lpVoiceConfig cpp:80 and lCommand cpp:94). ARTIST
// uses the config unchecked, sets the flags to 1 before the player-slot lookup and
// clears them when the voice has no player slot (0x826D9BBC..0x826D9BE8).
bool GenericRwacVoice::CreateVoiceInstance(
    const VoiceSpec& lVoiceSpec, Voice& lVoiceBase,
    GenericRwacFactory& lFactory, rw::audio::core::PlugIn** mppSubmix)
{
    mpFactory = &lFactory;
    GenericRwacVoiceConfig* lpVoiceConfig = lFactory.SetupConfig(lVoiceSpec, lVoiceBase, *this);

    mu16PluginCount = static_cast<uint16_t>(lpVoiceConfig->GetPluginCount());
    mu16FirstSendPlugin = static_cast<uint16_t>(lpVoiceConfig->GetFirstSendPlugin());
    CGS_ASSERT_AT((E_MASTER_VOICE == lVoiceSpec.mu8VoiceType) || (mu16FirstSendPlugin > 0),
        "(E_MASTER_VOICE == lVoiceSpec.GetVoiceType()) || (mu16FirstSendPlugin > 0)",
            CGS_GENERIC_RWAC_VOICE_CPP_ASSERT_FILE, 84);


    mu8Flags = 1;
    if (!lVoiceBase.FindNamedSlot(PlayerVoice::SK_PLAYER_SLOT_NAME))
    {
        mu8Flags = 0;
    }

    RwacCommandVoiceCreateInstance lCommand(&lVoiceBase, &mpVoice, &mppPlugin, lpVoiceConfig,
                                            mppSubmix);
    GetRwacFactory().GetCommandQueue() << lCommand;
    return true;
}

void GenericRwacVoice::AddParameterMap(u8 au8ParameterIndex, u8 au8PluginOffset,
                                       u8 au8Attribute, u8 au8Direction)
{
    CGS_ASSERT_AT(mu32ParameterMapCount < 16u,
                  "mu32ParameterMapCount < SKU32_PARAMETER_MAP_COUNT", CGS_ARTIST_CGSGENERICRWACVOICE_H_FILE, 442);
    if (mu32ParameterMapCount >= 16u)
        return;
    ParameterMap& lrMap = maParameterMap[mu32ParameterMapCount++];
    lrMap.mu8ParameterIndex = au8ParameterIndex;
    lrMap.mu8PluginOffset = au8PluginOffset;
    lrMap.mu8Attribute = au8Attribute;
    lrMap.mu8Direction = au8Direction;
}

// @0x826C8070 (DWARF CgsGenericRwacVoice.h:493; locals lpSubmix :498, lParams :512, lCommand :516, lParameters :520). The connection is
// posted to the factory's command queue, the event first and its parameter record behind it.
bool GenericRwacVoice::ConnectSend(u32 lu32Index, SubmixVoice* lpSubmixVoice)
{
    CGS_ASSERT_AT(lpSubmixVoice, "lpSubmixVoice", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 496);
    rw::audio::core::PlugIn* lpSubmix = 0;
    if (lpSubmixVoice)
    {
        lpSubmix = lpSubmixVoice->GetSubmix();
        if (!lpSubmix)
        {
            CGS_FAIL_AT("lpSubmix", CGS_GENERIC_RWAC_VOICE_H_ASSERT_FILE, 504);
            return false;
        }
    }
    rw::audio::core::Send::ConnectByPointerParams lParams;
    lParams.pSubMix = lpSubmix;
    RwacCommandPluginEvent lCommand(GetSendPlugin(lu32Index), 0, RwacCommandPluginEvent::E_HAS_PARAMETERS);
    RwacCommandSendConnectParameters lParameters(lParams);
    GetRwacFactory().GetCommandQueue() << lCommand << lParameters;
    return true;
}

} // namespace Playback
} // namespace CgsSound
