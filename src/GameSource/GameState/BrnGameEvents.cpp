#include "GameSource/GameState/BrnGameEvents.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameEvents.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"   // CgsNetwork::K_INVALID_PLAYER_ID

namespace BrnGameState
{
namespace GameStateModuleIO
{
// X360 0x82542068. Reset the start-network-game event to empty defaults. The console does not reset
// mabPlayerHasFever, the network player ids or mbIsStartingGameAfterPlayerJoin: only the members below.
void StartNetworkGameEvent::Clear()
{
    // ARTIST 0x82542068..0x825420BC: the counted loop clears CarIds, the team, both u16 indices and the f32 player data (not the
    // network player ids), and the tail clears +0xF9 / +0xFA / +0x10 / +0xE4 in that order (mbIsStartingGameAfterPlayerJoin at +0xF8 is untouched).
    for (s32 li = 0; li < KI_MAX_RACE_CARS; ++li)
    {
        maCarIds[li]                 = 0;
        maePlayerTeam[li]            = E_PLAYER_TEAM_NONE;
        mau16CarColourIndex[li]      = 0;
        mau16CarPaintFinishIndex[li] = 0;
        mafPlayerData[li]            = 0.0f;
    }

    mbIsStartingFreeburnLobbyAfterOnlineEvent = false;
    mbForceStartFreeburnLobby                 = false;
    mbRefreshOnly                             = false;
    miHostGridPosition                        = 0;
}

}
}

#undef CGS_ARTIST_FILE
