// ARTIST's unit holds the constants of these headers in this order: the message time
// range (0x820E8A80), the resource pool names (0x820E8A8C), the Unicode tables (0x820E8A98), the online time tolerance (0x820E8BB8).
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"
#include "GameShared/GameClasses/Fonts/CgsUnicode.h"
#include "GameShared/GameClasses/Network/CgsNetworkManager.h"
#include "GameShared/GameClasses/Network/CgsNetworkVersionDisplay.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsTypes.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug2DImmediateRender.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // ARTIST: NULLResourcePtr right after the debug renderer's defaults (0x82CD2E48)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::VersionDisplay::GetName   @ 0x8286FA60
//   CgsNetwork::VersionDisplay::Prepare   @ 0x8286F9F0
//   CgsNetwork::VersionDisplay::RenderHUD @ 0x8286FA70
//
// The debug-HUD overlay that prints the network build banner. See the header for the
// layout/DWARF notes.

namespace CgsNetwork
{
    // The debug-render / debug-UI value types the RenderHUD body reaches unqualified (the
    // sibling debug components live in namespace CgsDev so reach these directly; here the
    // component lives in CgsNetwork, so alias them by name).
    using CgsDev::Debug2DImmediateRender;
    using CgsDev::RGBA;
    namespace DebugUI = CgsDev::DebugUI;

    // ------------------------------------------------------------------------------------
    // The seven server-type display names RenderHUD indexes by the server type, in the
    // console's table order. The shipped table has "Auto detect Server" second and a single
    // demo entry, so it does not line up one-to-one with the EServerType enumerator names.
    const char* KAPC_SERVER_TYPES[E_SERVER_TYPE_COUNT] =
    {
        "Local Server",
        "Auto detect Server",
        "Dev Server",
        "Test Server",
        "Juice Server",
        "Artist Server",
        "Demo Server 1",
    };

    // The banner's text, in DWARF's order (CgsNetworkVersionDisplay.cpp:44..:47, const char[N] arrays), the
    // text size (12, :49) and the banner text colour (an initialised data word, 0xE0FFFFFF, :52).
    // DWARF also lists KF_TEXT_X_POS (:50) and KF_TEXT_Y_OFFSET (:51): ARTIST's code reads neither, so
    // they are not defined here.
    const char KAC_SERVER_HEADING[]    = "Server:";
    const char KAC_VERSION_HEADING[]   = "    Version:";
    const char KAC_NO_VERSION[]        = "Not Available";
    const char KAC_GAME_SERVER_GAME[]  = "    Rebroadcast server available";
    // The "/%d" format of the count sits in the same .rdata run (ARTIST 0x820E8C08, between the arrays and the 12.0f at
    // 0x820E8C0C) and is reached through the arrays' anchor (0x8286FA94: addi r5,r31,0x24), so it is an array of this
    // run, not a pooled literal. DWARF lists no such variable; the name is provisional.
    // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x820E8C08
    const char KAC_COUNT_FORMAT[]      = "/%d";
    const f32  KF_TEXT_SIZE            = 12.0f;
    static const RGBA KU_TEXT_COLOUR(255, 255, 255, 224);

    // Two-phase init, inlined into NetworkManager::Construct: the base first, then no version
    // string, no count, an out-of-range server type and no rebroadcast note.
    void VersionDisplay::Construct()
    {
        CgsDev::DebugComponent::Construct();   // ARTIST 0x8289B3F8 (folded 0x8284CB38)
        mpcVersion       = 0;
        muField_04       = 0;
        meServerType     = E_SERVER_TYPE_COUNT;
        mbGameServerGame = false;
    }

    // Teardown, inlined into NetworkManager::Destruct: clear the banner state, then the base.
    void VersionDisplay::Destruct()
    {
        mpcVersion       = 0;
        muField_04       = 0;
        meServerType     = E_SERVER_TYPE_COUNT;
        mbGameServerGame = false;

        DebugComponent::Destruct();
    }

    // X360 0x8286FA60. The component's debug-menu display name (rodata "Network Version Display").
    const char* VersionDisplay::GetName() const
    {
        return "Network Version Display";
    }

    // The debug-menu folder the component sits in (identical code to the other network
    // components' GetPath).
    const char* VersionDisplay::GetPath() const
    {
        return "Network";
    }

    // No menu entries of its own (an empty body on the console).
    void VersionDisplay::OnActivate()
    {
    }

    // Registered as a full component, not a simple one.
    bool VersionDisplay::IsSimple() const
    {
        return false;
    }

    // X360 0x8286F9F0. Seed the version-display component from the network prepare params: the server
    // version string, an associated count (muField_04, shown as "/%d" in the HUD), and the server type
    // (range-checked against [E_SERVER_TYPE_LOCAL, E_SERVER_TYPE_COUNT)). The game-server-game flag
    // starts cleared (SetGameServerGame drives it later). Returns true (asm li r3,1).
    bool VersionDisplay::Prepare(const char* lpcVersion, u32 luField_04, EServerType leServerType)
    {
        CGS_ASSERT_AT(
            (leServerType >= E_SERVER_TYPE_LOCAL) && (leServerType < E_SERVER_TYPE_COUNT),
            "(leServerType>=E_SERVER_TYPE_LOCAL) && (leServerType<E_SERVER_TYPE_COUNT)",
                "..\\..\\..\\GameShared\\GameClasses\\Network\\CgsNetworkVersionDisplay.cpp", 104 /* ARTIST 0x8286FA24 */);


        mpcVersion       = lpcVersion;
        muField_04       = luField_04;
        meServerType     = leServerType;
        mbGameServerGame = false;

        return true;
    }

    // X360 0x8286FA70. Draw the one-line network build banner along the bottom-right of the debug HUD:
    //   "Server:  <server-type>    Version:<version-or-Not-Available>/<N>"
    // right-aligned to (mfScreenWidth - total-run-width), baseline at mfScreenHeight - mfScreenBorderBottom.
    // Below it, if this is a game-server game, a second right-aligned line
    // "    Rebroadcast server available". Layout is measured with CalcTextWidth first (to right-align),
    // then each segment is drawn left-to-right, advancing x by its measured width. The locals are
    // DWARF's (lfXPos / lfYOffset, CgsNetworkVersionDisplay.cpp:172 / :173); ARTIST asks for the debug
    // UI at every use (CgsDev::Internal::DebugInternal::GetUI called 13 times, 0x8286FAA8..0x8286FCE0).
    void VersionDisplay::RenderHUD(Debug2DImmediateRender* lpDisplay)
    {
        // The trailing "/N" count printed after the version (X360: SnPrintf(buf, 5, "/%d", muField_04)).
        char acNumber[16];
        CgsCore::SnPrintf(acNumber, 5, KAC_COUNT_FORMAT, muField_04);

        f32 lfYOffset = GetUI().GetMetrics().mfScreenBorderBottom;
        f32 lfXPos    = GetUI().GetMetrics().mfScreenBorderRight;

        // Total width of the run (seeded with the right-border inset), used to right-align the start.
        lfXPos += lpDisplay->CalcTextWidth(KAC_SERVER_HEADING, KF_TEXT_SIZE);
        lfXPos += lpDisplay->CalcTextWidth(KAPC_SERVER_TYPES[meServerType], KF_TEXT_SIZE);
        lfXPos += lpDisplay->CalcTextWidth(KAC_VERSION_HEADING, KF_TEXT_SIZE);
        // The version is measured by an if / else of two calls, as DWARF's source lines show (PS3 :181 tests it,
        // :183 / :187 add each width); ARTIST 0x8286FB0C loads it straight into r4 and one merged call follows.
        if (mpcVersion)
        {
            lfXPos += lpDisplay->CalcTextWidth(mpcVersion, KF_TEXT_SIZE);
        }
        else
        {
            lfXPos += lpDisplay->CalcTextWidth(KAC_NO_VERSION, KF_TEXT_SIZE);
        }
        lfXPos += lpDisplay->CalcTextWidth(acNumber, KF_TEXT_SIZE);

        lfXPos = GetUI().GetMetrics().mfScreenWidth - lfXPos;

        lpDisplay->DrawText(KAC_SERVER_HEADING, lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                            KF_TEXT_SIZE, KU_TEXT_COLOUR);
        lfXPos += lpDisplay->CalcTextWidth(KAC_SERVER_HEADING, KF_TEXT_SIZE);

        lpDisplay->DrawText(KAPC_SERVER_TYPES[meServerType], lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                            KF_TEXT_SIZE, KU_TEXT_COLOUR);
        lfXPos += lpDisplay->CalcTextWidth(KAPC_SERVER_TYPES[meServerType], KF_TEXT_SIZE);

        lpDisplay->DrawText(KAC_VERSION_HEADING, lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                            KF_TEXT_SIZE, KU_TEXT_COLOUR);
        lfXPos += lpDisplay->CalcTextWidth(KAC_VERSION_HEADING, KF_TEXT_SIZE);

        if (mpcVersion)
        {
            lpDisplay->DrawText(mpcVersion, lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                                KF_TEXT_SIZE, KU_TEXT_COLOUR);
            lfXPos += lpDisplay->CalcTextWidth(mpcVersion, KF_TEXT_SIZE);
        }
        else
        {
            lpDisplay->DrawText(KAC_NO_VERSION, lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                                KF_TEXT_SIZE, KU_TEXT_COLOUR);
            lfXPos += lpDisplay->CalcTextWidth(KAC_NO_VERSION, KF_TEXT_SIZE);
        }

        lpDisplay->DrawText(acNumber, lfXPos, GetUI().GetMetrics().mfScreenHeight - lfYOffset,
                            KF_TEXT_SIZE, KU_TEXT_COLOUR);

        // Second line: the rebroadcast note, only when this is a game-server game.
        lfXPos = GetUI().GetMetrics().mfScreenWidth - GetUI().GetMetrics().mfScreenBorderRight;
        lfYOffset = GetUI().GetMetrics().mfScreenBorderBottom + KF_TEXT_SIZE;
        lfYOffset = GetUI().GetMetrics().mfScreenHeight - lfYOffset;
        if (mbGameServerGame)
        {
            lfXPos -= lpDisplay->CalcTextWidth(KAC_GAME_SERVER_GAME, KF_TEXT_SIZE);
            lpDisplay->DrawText(KAC_GAME_SERVER_GAME, lfXPos, lfYOffset, KF_TEXT_SIZE, KU_TEXT_COLOUR);
        }
    }
}
