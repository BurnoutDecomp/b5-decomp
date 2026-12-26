#pragma once

#include "types.hpp"
#include "GameSource/GameState/ModeManager/GameModes/BrnGameMode.h"

namespace BrnGameState
{
// DWARF BrnOnlineRaceMode.cpp:4 defines this file-scope constant (`const int32_t KI_MAX_LIGHTS_IN_ONE_JUNCTION = 8`);
// OnlineStuntRunMode::GetBestStartGridID asserts the same name with the same bound (ARTIST 0x82331740: `cmpwi 8`), and
// both members sit in one unity TU, so the constant lives in the modes' common header.
const s32 KI_MAX_LIGHTS_IN_ONE_JUNCTION = 8;

// Owning header for the OnlineGameMode base of the online game-mode hierarchy.
// Reconstructed from the DecFIGS DWARF (BrnOnlineGameMode.h: struct OnlineGameMode :
// public GameMode) and the X360 ledger. It derives directly from GameMode (NOT
// OfflineGameMode) and overrides the two GameMode virtuals the X360 build attests for it:
//   - Construct(ModeManager*)  (identity.json 0x8232FE98)
//   - SendEvent(EGameModeEvent) (identity.json 0x8232FED0)
// Virtual/return-type/param shapes are taken from the GameMode base declaration, not the
// Hex-Rays pseudocode (which renders these as int-returning functions).
//
// [!] GetFrameRateType RESTORED 2026-08-26 (wave-B fix round). This header previously gated it
// out as "present in the PS3 DWARF but absent from the X360 ledger, so PS3-only drift". The image
// refutes that: vtable slot 7 (vtbl+28) is the folded leaf 0x827DF718 (`li r3,2; blr`) in ALL
// SEVEN online mode vtables (0x820D07F0/0860/08E0/0960/09E8/0A68/0AE8) and 0x82C296C8
// (`li r3,1; blr`) in all eight offline ones -- a split only possible if BOTH intermediate bases
// override the slot. It is missing from the ledger because COMDAT identical-code folding gives a
// two-instruction leaf no unique address to attest. ModeManager::StartGameMode @0x8234FCE8 calls
// it directly: `v17 = (*(**(a1+3480)+28))(*(a1+3480))`.
//
// KF_ONLINE_TRAFFIC_DENSITY (DWARF BrnOnlineGameMode.h:49) has no load of its own in ARTIST: the modes that use 0.5 read the pool's
// 0x82001DA0. Its word is 0x820211E8, between OfflineGameMode's constant and RaceMode's outro time.
//
// OnlineGameMode adds no data members of its own that the X360 build attests: the state it
// touches (meCurrentState, mpModeManager, mbIsOnline @+172, mbShowResultsRequested @+175) is all
// GameMode base state (see the +160..+179 table in BrnGameMode.h).
class OnlineGameMode : public GameMode
{
public:
    virtual void Construct(ModeManager* lpModeManager);                // slot 0,  X360 0x8232FE98

    // Vtable slot 7 (vtbl+28). Folded leaf 0x827DF718 == `li r3,2; blr` in all seven online
    // vtables -> CgsSystem::E_FRAMERATEMANAGER_MULTIPLE_UNCAPPED.
    virtual CgsSystem::EFrameRateManagerType GetFrameRateType() const;

    virtual void SendEvent(EGameModeEvent leEvent);                    // slot 12, X360 0x8232FED0

    // Slot 26 (vtbl+104), the one virtual this class adds. THE NAME IS NOT RECOVERED: the PS3 class (DWARF
    // BrnOnlineGameMode.h:46) has no such member and no string or debug print shows what it means. ARTIST's seven online
    // vtables have 27 slots (the offline ones 26), and slot 26 holds:
    //   0x820D07F0 OnlineRaceMode           0x827E2F38 `li r3,0`     0x820D09E8 OnlineFreeBurnMode       0x827E2F38 `li r3,0`
    //   0x820D0860 OnlineRoadRageMode       0x82C296C8 `li r3,1`     0x820D0A68 OnlineFreeBurnLobbyMode  0x827E2F38 `li r3,0`
    //   0x820D08E0 OnlineStuntRunMode       0x82C296C8 `li r3,1`     0x820D0AE8 OnlineShowtimeMode       0x827E2F38 `li r3,0`
    //   0x820D0960 OnlineBurningHomeRunMode 0x82C296C8 `li r3,1`
    // The one call site found is OnlineStuntRunMode::Start (0x82339F1C `lwz r11, 0x68(r11)`).
    virtual bool VirtualSlot26() const;

protected:
    static const f32 KF_ONLINE_TRAFFIC_DENSITY;   // DWARF :49, 0x820211E8
};

// ---- VTABLE-BINDING TRIPWIRE (see the explanation in BrnOfflineGameMode.h) ----------------------
CGS_STATIC_ASSERT((sizeof(static_cast<void (OnlineGameMode::*)(ModeManager*)>(&OnlineGameMode::Construct)) != 0),
              "OnlineGameMode::Construct must bind GameMode vtable slot 0");
CGS_STATIC_ASSERT((sizeof(static_cast<CgsSystem::EFrameRateManagerType (OnlineGameMode::*)() const>(&OnlineGameMode::GetFrameRateType)) != 0),
              "OnlineGameMode::GetFrameRateType must bind GameMode vtable slot 7");
CGS_STATIC_ASSERT((sizeof(static_cast<void (OnlineGameMode::*)(EGameModeEvent)>(&OnlineGameMode::SendEvent)) != 0),
              "OnlineGameMode::SendEvent must bind GameMode vtable slot 12");
}
