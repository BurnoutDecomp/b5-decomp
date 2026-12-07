#include "GameShared/GameClasses/Network/Debug Components/CgsNetworkHostMigrationDebugComponent.h"
#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"
#include "GameShared/GameClasses/Network/Players/CgsPlayerManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::HostMigrationDebugComponent::ForceHostMigration  @ 0x8287F398
//   CgsNetwork::HostMigrationDebugComponent::OnActivate          @ 0x8288BCD8
//   CgsNetwork::HostMigrationDebugComponent::UpdateLocalPlayerID @ 0x8287F408
//
// The migration-debug component's action + activation bodies. It reaches into the owning
// HostMigrationManager's private keep-alive / host-id / player-manager state (befriended in
// CgsHostMigrationManager.h). See the header for the layout notes.

namespace CgsNetwork
{
    // @ 0x8287F398. "Force host migration" menu action: rewind the last-keep-alive-received
    // time by twice the keep-alive timeout so the host-alive watchdog (IsHostAlive) trips and
    // a migration election is forced. The u16 field wraps -- this is a deliberate underflow.
    // ARTIST 0x82883418..0x82883430 (inlined into HostMigrationManager::Construct): the base
    // first, then the owner and no local player, then registration.
    void HostMigrationDebugComponent::Construct(HostMigrationManager* lpHostMigrationManager)
    {
        CgsDev::DebugComponent::Construct();
        mpHostMigrationManager = lpHostMigrationManager;
        mLocalPlayerID         = K_INVALID_PLAYER_ID;
        Register();
    }

    // ARTIST 0x8288348C..0x82883498 (inlined into HostMigrationManager::Destruct).
    void HostMigrationDebugComponent::Destruct()
    {
        mpHostMigrationManager = 0;
        mLocalPlayerID         = K_INVALID_PLAYER_ID;
        CgsDev::DebugComponent::Destruct();
    }

    void HostMigrationDebugComponent::ForceHostMigration(void* lpData)
    {
        HostMigrationDebugComponent* lpHostMigrationDebugComponent =
            static_cast<HostMigrationDebugComponent*>(lpData);
        CGS_ASSERT_AT(lpHostMigrationDebugComponent != 0,
            "lpHostMigrationDebugComponent",
                "..\\..\\..\\GameShared\\GameClasses\\Network/Debug Components/CgsNetworkHostMigrationDebugComponent.cpp", 107 /* ARTIST 0x8287F3BC */);


        HostMigrationManager* lpHostMigrationManager =
            lpHostMigrationDebugComponent->mpHostMigrationManager;
        lpHostMigrationManager->mu16LastHostKeepAliveReceivedTime +=
            static_cast<u16>(-2 * lpHostMigrationManager->mu16HostKeepAliveTimeout);
    }

    // @ 0x8288BCD8. Register the debug-menu surface when the component is activated: the two
    // read-only ID watches (local player, host player) and the two migration actions.
    void HostMigrationDebugComponent::OnActivate()
    {
        RegisterVariable(&mLocalPlayerID, "Local Player ID");
        SetReadOnly(&mLocalPlayerID, true);

        RegisterVariable(&mpHostMigrationManager->mHostPlayerID, "Host Player ID");
        SetReadOnly(&mpHostMigrationManager->mHostPlayerID, true);

        RegisterFunction(&HostMigrationDebugComponent::ForceHostMigration, this, "Force host migration");
        RegisterFunction(&HostMigrationDebugComponent::UpdateLocalPlayerID, this, "Update Local Player ID");
    }

    // @ 0x8287F408. "Update Local Player ID" menu action: reset the displayed local-player-ID
    // watch, then re-read it from the PlayerManager with the header-inline one-step walk
    // GetNextLocalPlayerID (DWARF's call list for this function names it; the walk tests the
    // watch, which was just cleared to -1, then the manager's mLocalPlayerID: ARTIST's inlined
    // arms, 0x8287F4A0..0x8287F4D4).
    void HostMigrationDebugComponent::UpdateLocalPlayerID(void* lpData)
    {
        HostMigrationDebugComponent* lpDebugComponent =
            static_cast<HostMigrationDebugComponent*>(lpData);
        CGS_ASSERT_AT(lpDebugComponent != 0,
            "lpDebugComponent",
            "..\\..\\..\\GameShared\\GameClasses\\Network/Debug Components/CgsNetworkHostMigrationDebugComponent.cpp", 129 /* ARTIST 0x8287F43C */);

        lpDebugComponent->mLocalPlayerID = -1;
        CGS_ASSERT_AT(lpDebugComponent->mpHostMigrationManager != 0,
            "lpDebugComponent->mpHostMigrationManager",
            "..\\..\\..\\GameShared\\GameClasses\\Network/Debug Components/CgsNetworkHostMigrationDebugComponent.cpp", 134 /* ARTIST 0x8287F46C */);
        CGS_ASSERT_AT(lpDebugComponent->mpHostMigrationManager->mpPlayerManager != 0,
            "lpDebugComponent->mpHostMigrationManager->mpPlayerManager",
            "..\\..\\..\\GameShared\\GameClasses\\Network/Debug Components/CgsNetworkHostMigrationDebugComponent.cpp", 135 /* ARTIST 0x8287F498 */);

        lpDebugComponent->mpHostMigrationManager->mpPlayerManager->GetNextLocalPlayerID(
            &lpDebugComponent->mLocalPlayerID);
    }
}
