#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacPlayerVoice.h"

#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"

namespace CgsSound
{
namespace Playback
{

// DWARF cpp:43 / :46 / :49 / :52 / :55 (.bss 0x830086EC, 0x82FFBD94, 0x83008674, 0x83008284, 0x82FFBD84).
const Name GenericRwacPlayerVoice::SK_PLAYER_FEATURE("~GenericRwacPlayerVoice::SK_PLAYER_FEATURE~");
const Name GenericRwacPlayerVoice::SK_MONO_PLAYER_FEATURE("~GenericRwacPlayerVoice::SK_MONO_PLAYER_FEATURE~");
const Name GenericRwacPlayerVoice::SK_STEREO_PLAYER_FEATURE("~GenericRwacPlayerVoice::SK_STEREO_PLAYER_FEATURE~");
const Name GenericRwacPlayerVoice::SK_AMBISONICS_PLAYER_FEATURE("~GenericRwacPlayerVoice::SK_AMBISONICS_PLAYER_FEATURE~");
const Name GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH("~GenericRwacPlayerVoice::SK_PLAYER_PARAMETER_PITCH~");

// ARTIST 0x826C7FB8 (PS3 inlined into CreateVoiceInternal<GenericRwacPlayerVoice> 0x90C738):
// the bases, then the playback state reset to E_PLAYBACK_STATE_INVALID (SetPlaybackState's
// clear / compare / CHANGED store, 0x826C7FFC..0x826C8018) and the change acknowledged
// (0x826C801C..0x826C8028). mIsRequestDoneParams is left as allocated (no store to +0x84/+0x88).
GenericRwacPlayerVoice::GenericRwacPlayerVoice(
    Factory& arFactory, const VoiceSpec& akrSpec, u32 au32Ident)
    : PlayerVoice(sizeof(GenericRwacPlayerVoice), arFactory, akrSpec, au32Ident),
      GenericRwacVoice()
{
    SetPlaybackState(E_PLAYBACK_STATE_INVALID);
    AcknowledgePlaybackStateChange();
}

f32 GenericRwacPlayerVoice::GetCpuTicks()
{
    return GenericRwacVoice::GetCpuTicks();
}

Voice::EProfileVoiceType GenericRwacPlayerVoice::GetProfileVoiceType()
{
    return E_VOICETYPE_GENERICRWACPLAYER;
}

// ARTIST 0x826D9A78 (DWARF cpp:64; locals lCommand cpp:76, lParameters cpp:81). While the voice plays with its RWAC
// player slot attached (flags bit 0), a finished request stops it, and event 2 asks the player plug-in to refresh the
// two-float IsRequestDoneParams record: the same pair of commands GenericRwacContentSlot::DoUpdatePlaying posts. ARTIST
// calls GetPlugin, the event constructor and GetRwacFactory out of line here (no loop) and then the voice update
// (0x826C6148, the Update<GenericRwacPlayerVoice> instance).
void GenericRwacPlayerVoice::DoUpdate(System* lpRwacSystem, f32 lf32TimeStep)
{
    if (E_PLAYBACK_STATE_PLAYING == GetPlaybackState())
    {
        if (GetFlags() & 1)
        {
            if (mIsRequestDoneParams.isRequestDone == 1.0f)
            {
                SetPlaybackState(E_PLAYBACK_STATE_STOPPED);
            }
            RwacCommandPluginEvent lCommand(GetPlugin(0), 2u, RwacCommandPluginEvent::E_HAS_PARAMETERS);
            RwacCommandPlayerIsRequestDoneParameters lParameters(&mIsRequestDoneParams);
            GetRwacFactory().GetCommandQueue() << lCommand << lParameters;
        }
    }
    GenericRwacVoice::Update(lpRwacSystem, *this);
}

bool GenericRwacPlayerVoice::DoConnectSend(u32 au32Index,
                                           SubmixVoice* apSubmix)
{
    return GenericRwacVoice::ConnectSend(au32Index, apSubmix);
}

} // namespace Playback
} // namespace CgsSound
