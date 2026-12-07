#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId (RaceCarIsNowActive::mID)

// BrnSound sound-message payload types + the ESoundMessages discriminant enum.
// DecFIGS DWARF home: GameSource/Sound/Module/LogicModule/BrnMessageData.h
// (namespace note "BrnSoundCommonSharedIO.h:26 namespace BrnSound"). These are the
// small POD payloads the sound logic module queues as CgsSound::Io::Message<T>; each
// size is X360-attested by the matching VariableEventQueue<*,16>::AddEvent<Message<T>>
// record-size arg (payload == arg - 16-byte MessageHeader).
namespace BrnSound
{

// BrnMessageData.h:23 (DWARF). The top-level sound-message discriminant, written into
// the MessageHeader id field. 4-byte enum -> Message<ESoundMessages> == 20 (arg 0x14).
enum ESoundMessages
{
    E_SOUNDMESSAGE_DEBUG_DRAW_SPHERE          = 1,
    E_SOUNDMESSAGE_COLLISION_BIND_TO_PROPS    = 2,
    E_SOUNDMESSAGE_GAMEACTION                 = 3,
    E_SOUNDMESSAGE_FXMESSAGE                  = 4,
    E_SOUNDMESSAGE_GUIAUDIO_EVENT             = 5,
    E_SOUNDMESSAGE_GUI_AUDIO_TRIGGER          = 6,
    E_SOUNDMESSAGE_EATRAX                     = 7,
    E_SOUNDMESSAGE_EATRAX_LAST_PLAYED_INDEXES = 8,
    E_SOUNDMESSAGE_EATRAX_PREVIEW             = 9,
    E_SOUNDMESSAGE_EATRAX_ADVANCE_TRACK       = 10,
    E_SOUNDMESSAGE_EATRAX_PLAY_ORDER          = 11,
    E_SOUNDMESSAGE_SETTINGS                   = 12,
    E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM  = 13,
    E_SOUNDMESSAGE_MUSIC_JUMP_FILTER          = 14,
    E_SOUNDMESSAGE_HOLD_VOLUMES               = 15,
    E_SOUNDMESSAGE_QUEUE_ELEMENT              = 16,
    E_SOUNDMESSAGE_CAR_LOAD_DATA              = 17,
    E_SOUNDMESSAGE_RACE_CAR_IS_ACTIVE         = 18,
    E_SOUNDMESSAGE_RACE_CAR_IMPACT            = 19,
    E_SOUNDMESSAGE_PLAYER_CAR_DAMAGE          = 20,
    E_SOUNDMESSAGE_PLAYER_CAR_REPAIRED        = 21,
    E_SOUND_MESSAGE_PLAY_BANG                 = 22,
    E_SOUND_MESSAGE_EVENT_RESULTS             = 23,
    E_SOUND_MESSAGE_SHOWTIME_INTRO            = 24,
    E_SOUND_MESSAGE_NEW_RIVAL_SEQUENCE        = 25,
    E_SOUND_MESSAGE_NEW_CAR_UNLOCKED          = 26,
    E_SOUND_MESSAGE_RANK_UP_SEQUENCE          = 27,
    E_SOUND_MESSAGE_PLAY_SEQUENCE             = 28,
    E_SOUNDMESSAGE_GAME_MODE_STARTED          = 29,
    E_SOUNDMESSAGE_TROPHY_UNLOCK              = 30,
    E_SOUNDMESSAGE_SPEECH_INTRO               = 31,
    E_SOUNDMESSAGE_SPEECH_GAMEMODE_LOST       = 32,
    E_SOUNDMESSAGE_SPEECH_SET_LANGUAGE        = 33,
    E_SOUNDMESSAGE_SPEECH_FIRST_TIME_TIP      = 34,
    E_SOUNDMESSAGE_SPEECH_CAR_WON             = 35,
    E_SOUNDMESSAGE_SPEECH_TRIGGER_VO          = 36,
    E_SOUNDMESSAGE_SPEECH_TRIGGER_ONLINE_VO   = 37,
    E_SOUNDMESSAGE_SPEECH_FADE_STOP           = 38,
    E_SOUNDMESSAGE_ENABLE_OCCLUSION           = 39,
    E_SOUNDMESSAGE_IN_JUNKYARD                = 40,
    E_SOUNDMESSAGE_RESET_CAR_IN_JUNKYARD      = 41,
    E_SOUNDMESSAGE_FX_VOLUMES                 = 42,
    E_SOUNDMESSAGE_RESTART_MIXER              = 43,
    E_SOUNDMESSAGE_100PERCENT                 = 44,
};

// The payload of sound message 13 (E_SOUNDMESSAGE_PLAY_MUSIC_ON_MENU_STREAM).
// X360-attested by its ONE consumer, MusicEffect::Notify @0x826BBAF8 case id 13
// (0x826BBEF4..0x826BBFC0), which reads exactly three fields off the message:
//     lwz r9,  0x10(msg)   -> the stream ContentSpec / Name  (payload +0x00)
//     lbz r11, 0x14(msg)   -> "this stream came from a video" (payload +0x04)
//     lbz r11, 0x15(msg)   -> "play over a custom soundtrack" (payload +0x05)
// ⚠️ This is NOT CgsGui::GuiEventPlayMusicOnMenuStream: that type is the GUI WIRE
// record and carries a 12-byte GuiEvent<23> header in front of the same three fields.
// Posting the wire record as the payload (what this tree did) puts the name 12 bytes
// too deep, so every message-13 producer that is not a GUI-23 forward -- ProcessGuiEvents
// case 469 and ProcessGameActionQueue case 99, the one that CLEARS the menu stream --
// delivered garbage: a run read `name=0x654D3542 isVideo=1` from a clear whose name was 0.
struct MusicOnMenuStreamData
{
    u32 muStreamNameHash;              // +0x00
    u8  mbFromVideo;                   // +0x04
    u8  mbPlayOverCustomSoundtrack;    // +0x05
    u8  maReserved[2];
};

// BrnMessageData.h:104 (DWARF). Two floats -> 8 bytes -> Message<FxVolumes> == 24
// (arg 0x18).
// ARTIST decorates it as a class (V): ??$AddEvent@V?$Message@VFxVolumes@BrnSound@@... 0x826DFA80.
class FxVolumes
{
public:
    f32 mfWhineVolume;
    f32 mfTurboVolume;
};

// BrnMessageData.h:112 (DWARF). meGameMode is BrnGameState::GameStateModuleIO::
// EGameModeType (a 4-byte enum) -- modelled here as a 4-byte s32 to keep this payload
// header dependency-free (the enum value width/semantics are identical; the enum's
// own home is GameSource/GameState/BrnGameStateSharedIO.h). 8 bytes ->
// Message<GameModeLostResults> == 24 (arg 0x18).
// ARTIST decorates it as a class (V): ...Message@VGameModeLostResults@BrnSound@@... 0x826DE7C0.
class GameModeLostResults
{
public:
    s32 meGameMode;              // DWARF: EGameModeType meGameMode
    s32 miNumLossesForGameMode;
};

// BrnMessageData.h:89 (DWARF): { EntityId mID; int32 mRaceCarIndex; Attribute::Key mAttribKey; } with Construct(EntityId,
// int32_t, Attribute::Key) at :95. ARTIST's payload is 16 bytes (every VariableEventQueue<*,16>::AddEvent<Message<
// RaceCarIsNowActive>> bakes sizeof(Message<...>) == 0x20) and VehicleState::UpdateParams builds it with `stw` id at +0,
// `stw` index at +4 and ONE `std` key at +8 (0x826EEDA4..0x826EEDB8): Attribute::Key is the 64-bit key on this build, as the
// 8-byte elements of VehicleState::mEngineComponentKey show, so the three DWARF fields are {u32, s32, u64} = 16 bytes with no
// drift to place (the old opaque 16-byte block assumed a 4-byte key).
// ARTIST decorates it as a class (V): ...Message@VRaceCarIsNowActive@BrnSound@@... 0x826DF8F0.
class RaceCarIsNowActive
{
public:
    CgsSceneManager::EntityId mID;   // DWARF :98
    s32 mRaceCarIndex;               // DWARF :99
    u64 mAttribKey;                  // DWARF :100 (Attribute::Key)

    // DWARF :95, header-inline (ARTIST has no out-of-line copy).
    void Construct(CgsSceneManager::EntityId lID, s32 liRaceCarIndex, u64 lAttribKey)
    {
        mID = lID;
        mRaceCarIndex = liRaceCarIndex;
        mAttribKey = lAttribKey;
    }
};

}
