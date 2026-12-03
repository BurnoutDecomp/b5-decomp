#ifndef CGS_UNIQUE_PLAYER_ID_X360_H
#define CGS_UNIQUE_PLAYER_ID_X360_H

#include "types.hpp"

#include "GameSource/GameState/BrnCgsPlayerName.h"   // CgsNetwork::PlayerName (16B macName home)

// ===========================================================================
// CgsNetwork::UniquePlayerIDX360
//   Home: GameShared/GameClasses/Network/Players/X360/CgsUniquePlayerIDX360.{h,cpp}
//
// The X360 unique-player identifier: a CgsNetwork::PlayerName (the 16-byte macName home)
// extended by the player's 64-bit XUID. Constructed from a name string + an XUID by
// ScoreboardManager when it resolves a player.
//
// LAYOUT (X360 asm @ 0x82541A10 Construct):
//     +0x00  (PlayerName base)  char macName[16]   -- copied via PlayerName::Construct
//     +0x10  mqXuid             (u64)              -- `std r28, 0x10(this)` (64-bit store)
//
// Construct validates the name (non-null + strlen < KI_USERNAME_LENGTH == 16, both vacuous
// CGS_ASSERT guards), delegates the name copy to PlayerName::Construct(this, lpcPlayerName),
// then stores the XUID at +0x10. The XUID arg is a single 64-bit register (r5 -> std r28);
// the Hex-Rays `LODWORD(v3) = a3` is the usual 64-bit-register-as-int misread of that store.
// ===========================================================================

namespace CgsNetwork
{
    struct ServerInterfacePlayerParamsBase;   // Construct-from-lobby-player input (pointer only)

    struct UniquePlayerIDX360 : public PlayerName
    {
        // CgsUniquePlayerIDX360.h -- KI_USERNAME_LENGTH bound used by Construct's strlen guard
        // (shared with the PlayerName base; mirrored here so the X360 spelling resolves).
        static const s32 KI_USERNAME_LENGTH = CgsNetwork::KI_USERNAME_LENGTH;

        // @ 0x82541A10 -- validate lpcPlayerName, copy it into the PlayerName base, then store
        // the 64-bit XUID at +0x10. void: ARTIST leaves PlayerName::Construct's r3 (DWARF
        // CgsPlayerName.h: `void Construct(const char*)`) untouched.
        void Construct(const char* lpcPlayerName, u64 lqXuid);

        // Build the identity from a lobby player's parameters: the XUID decoded from the
        // player's machine address, and the player's name.
        void Construct(ServerInterfacePlayerParamsBase* lpPlayerParams);

        // DWARF (PS3 sibling CgsUniquePlayerIDPS3.h:66) declares `void Clear()`; the X360 form empties the
        // name then zeroes the XUID (ScoreboardManager::HandleEvScoreTargetEvent 0x82568B8C:
        // `stb 0,0(id); std 0,0x10(id)` through the member pointer).
        void Clear()
        {
            PlayerName::Clear();
            mqXuid = 0;
        }

        // DWARF (PS3 sibling CgsUniquePlayerIDPS3.h:69) declares IsValid() const; ARTIST inlines the
        // X360 form as a materialised bool: a name, then a non-zero XUID (LiveRevengeManager::
        // AddPlayer 0x8256DBD8..0x8256DBFC, assert "lUniquePlayerID.IsValid()").
        bool IsValid() const { return !IsEmpty() && mqXuid != 0; }

        u64 mqXuid;   // +0x10
    };
}

#endif // CGS_UNIQUE_PLAYER_ID_X360_H
