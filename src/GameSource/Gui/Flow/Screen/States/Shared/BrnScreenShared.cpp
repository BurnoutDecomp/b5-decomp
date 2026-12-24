// ===================================================================================
// BrnGui screen-flow shared helpers -- implementation
//   class:BrnGui (free functions)
//
//   GetSplashScreenIDForGameMode @ 0x824845E8
// Reconstructed store-for-store from the X360 asm; DWARF-attested shape.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/Shared/BrnScreenShared.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_STREAM_AT
// The assert carries this header's path (0x82060638).
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\screen\\states\\Shared/BrnScreenShared.h"

namespace BrnGui
{
    // -------------------------------------------------------------------------------
    // KAC_SPLASH_SCREEN_IDS -- game mode -> splash-screen overlay id (null == the mode
    // has no splash). Values read from the image: the table has EIGHTEEN slots (one per
    // console game mode); the offline modes 0..9 are null, the online modes carry the
    // splash overlay ids, and the next rodata table starts right after slot 17.
    // -------------------------------------------------------------------------------
    const char* KAC_SPLASH_SCREEN_IDS[18] =
    {
        0, 0, 0, 0, 0,            // [0]..[4]  offline modes
        0, 0, 0, 0, 0,            // [5]..[9]  offline modes
        "OnSplshRace",                                          // [10]
        "OnSplshRoadR",                                         // [11]
        "OnSplshFug",                                           // [12]
        "OnSplshBHR",                                           // [13]
        "OnSplshFug",                                           // [14]
        "OnSplshFreeB",                                         // [15]
        "OnSplshFreeB",                                         // [16]
        "OnSplshFug",                                           // [17]
    };

    // @ 0x824845E8 -- map a game-mode value to its splash-screen resource-id STRING via the
    // static KAC_SPLASH_SCREEN_IDS table. A null entry means the game mode has no splash
    // screen registered; ARTIST streams the assert (0x82484610..0x824846A8) and then returns the
    // (null) entry anyway.
    const char* GetSplashScreenIDForGameMode(BrnGameState::GameStateModuleIO::EGameModeType leGameMode)
    {
        CGS_ASSERT_STREAM_AT(KAC_SPLASH_SCREEN_IDS[leGameMode] != 0,
                             "Can't find splash screen Id from game mode (" << leGameMode << ")\n",
                             CGS_ARTIST_FILE, 79);
        return KAC_SPLASH_SCREEN_IDS[leGameMode];
    }
}
