#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_BRNNETWORKMODULEINGAMEPLAYERSTATUSINTERFACE_H_FILE "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData::Clear      @ 0x823555A8
//   BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData::operator=  @ 0x823628C8
//
// The InGamePlayerStatusData full layout is now defined in the promoted header
// BrnNetworkModuleInGamePlayerStatusInterface.h (included above), which uses the real committed
// NetworkPlayerStats (BrnNetworkPlayerStats.h) and LiveRevengeRelationship
// (BrnNetworkLiveRevengeRelationship.h, grown to 120B) types -- NOT local trap stubs. Member
// layout recovered from the DecFIGS DWARF (BrnNetworkModuleInGamePlayerStatusInterface.h:63).

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h".

namespace BrnNetwork
{
    namespace BrnNetworkModuleIO
    {
        // Resets one player's in-game status record to its empty defaults: the player
        // stats sub-object is cleared, the live-revenge relationship is zeroed, the name
        // buffer is emptied (only macName[0] is null-terminated -- the X360 asm stores a
        // single zero byte at +256, NOT a full 16-byte clear of PlayerName), and every
        // id / active-race-car index is set to "none" (-1) with the status enums returned
        // to their defaults. meDistrict/mbIsHost/mbIsLocalPlayer/mbIsInLocalGameWorld are
        // NOT touched here -- the X360 asm (0x823555A8) never stores to +296/+301/+302/+303
        // in this function, so those fields retain their prior value.
        void InGamePlayerStatusData::Clear()
        {
            // DWARF CgsPlayerName.h:49 PlayerName::Clear (header-inline: one zero byte at +256, not a
            // full memset).
            mPlayerName.Clear();
            mNetworkPlayerID              = -1;                                  // +272
            meActiveRaceCarIndex          = E_ACTIVE_RACE_CAR_INDEX_INVALID;              // +276
            meVOIPStatus                  = 0;                                   // +280
            meCameraStatus                = static_cast<ECameraStatus>(KI_CAMERA_STATUS_DEFAULT); // +284
            // ARTIST 0x823555E0..0x823555E8 stores +0x124, then +0x12C, then +0x120: the marked-man
            // player id is the last of the three, so it is assigned after the bool.
            meMarkedManActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;              // +292
            mbMarkedMan                   = false;                               // +300
            mMarkedManPlayerID            = -1;                                  // +288

            mPlayerStats.Clear();
            mLiveRevengeRelationship.Construct();
        }

        // X360 0x823628C8 (ledger stub "InGamePl").
        // Member-wise copy assignment for one player's in-game status record. The X360 body
        // is the compiler's lowering of a default member-wise operator=: it forwards the stats
        // sub-object to NetworkPlayerStats::operator= (0x82355C50), block-copies the
        // LiveRevengeRelationship (+136..+256, 120B) and PlayerName (+256, 16B), then copies the
        // scalar id/enum/bool tail (+272..+303). Reversed back into named-member assignments;
        // behaviour is identical to the inlined memcpy/word-store sequence. The copy ends with
        // the byte at +304 (mbIsEliminated); the bytes past it are not copied.
        InGamePlayerStatusData& InGamePlayerStatusData::operator=(const InGamePlayerStatusData& lOther)
        {
            mPlayerStats                  = lOther.mPlayerStats;                  // +0   (NetworkPlayerStats::operator= @0x82355C50)
            mLiveRevengeRelationship      = lOther.mLiveRevengeRelationship;      // +136 (120B block copy, lands PlayerName at +256)
            mPlayerName                   = lOther.mPlayerName;                   // +256 (16B)
            mNetworkPlayerID              = lOther.mNetworkPlayerID;              // +272
            meActiveRaceCarIndex          = lOther.meActiveRaceCarIndex;          // +276
            meVOIPStatus                  = lOther.meVOIPStatus;                  // +280
            meCameraStatus                = lOther.meCameraStatus;               // +284
            mMarkedManPlayerID            = lOther.mMarkedManPlayerID;            // +288
            meMarkedManActiveRaceCarIndex = lOther.meMarkedManActiveRaceCarIndex; // +292
            meDistrict                    = lOther.meDistrict;                   // +296
            mbMarkedMan                   = lOther.mbMarkedMan;                   // +300
            mbIsHost                      = lOther.mbIsHost;                      // +301
            mbIsLocalPlayer               = lOther.mbIsLocalPlayer;              // +302
            mbIsInLocalGameWorld          = lOther.mbIsInLocalGameWorld;         // +303
            mbIsEliminated                = lOther.mbIsEliminated;               // +304
            return *this;
        }

    } // namespace BrnNetworkModuleIO
} // namespace BrnNetwork
