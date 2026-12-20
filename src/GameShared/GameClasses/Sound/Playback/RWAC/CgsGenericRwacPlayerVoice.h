#ifndef CGS_SOUND_PLAYBACK_RWAC_GENERIC_RWAC_PLAYER_VOICE_H
#define CGS_SOUND_PLAYBACK_RWAC_GENERIC_RWAC_PLAYER_VOICE_H

#include "GameShared/GameClasses/Sound/Playback/CgsVoice.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacVoice.h"
#include "rw/audio/core/plugins/SndPlayer1.h"

namespace CgsSound
{
namespace Playback
{

class GenericRwacFactory;

class GenericRwacPlayerVoice : public PlayerVoice, public GenericRwacVoice
{
public:
    // DWARF CgsGenericRwacPlayerVoice.cpp:43..:55 -- the RWAC player feature names and the pitch parameter name
    // (ARTIST initialisers 0x82C65568..0x82C65628, "~GenericRwacPlayerVoice::SK_..~").
    static const Name SK_PLAYER_FEATURE;
    static const Name SK_MONO_PLAYER_FEATURE;
    static const Name SK_STEREO_PLAYER_FEATURE;
    static const Name SK_AMBISONICS_PLAYER_FEATURE;
    static const Name SK_PLAYER_PARAMETER_PITCH;

    // DWARF CgsGenericRwacPlayerVoice.h:139 takes the base Factory& (ARTIST keeps an
    // out-of-line copy, 0x826C7FB8, called from CreateVoiceInternal 0x826EB560).
    GenericRwacPlayerVoice(Factory& arFactory,
                           const VoiceSpec& akrSpec, u32 au32Ident);
    // No user-declared destructor (DWARF CgsGenericRwacPlayerVoice.h declares none): ARTIST's
    // deleting destructor 0x826E0CE8 is the implicit one (no own vtable store).

    virtual f32 GetCpuTicks();
    virtual void DisplayVoiceCpu(f32* /*lpfX*/, f32* /*lpfY*/, f32 /*lfScale*/, bool /*lbDetail*/) {}
    virtual EProfileVoiceType GetProfileVoiceType();
    virtual void DoUpdate(System* apSystem, f32 af32DeltaTime);
    virtual bool DoConnectSend(u32 au32Index, SubmixVoice* apSubmix);

    rw::audio::core::SndPlayer1::IsRequestDoneParams& GetDoneParams()
    {
        return mIsRequestDoneParams;
    }

private:
    // DecFIGS CgsGenericRwacPlayerVoice.h:121; ARTIST +0x84/+0x88.
    rw::audio::core::SndPlayer1::IsRequestDoneParams mIsRequestDoneParams;
};

} // namespace Playback
} // namespace CgsSound

#endif
