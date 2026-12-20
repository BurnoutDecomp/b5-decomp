#include "GameSource/Network/Managers/BrnNetworkSuspensionManager.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkSuspensionManager.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Network/BrnNetworkManager.h"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkSuspensionManager.cpp".

namespace BrnNetwork
{
    void SuspensionManager::Construct(BrnNetworkManager* lpNetworkManager)
    {
        mCallback = 0;
        mpUserData = 0;
        mpNetworkManager = lpNetworkManager;
        meSuspensionType = E_SUSPENSION_TYPE_COUNT;
        meSubState = E_SUBSTATE_COUNT;
    }

    bool SuspensionManager::Prepare()
    {
        mCallback = 0;
        mpUserData = 0;
        meSuspensionType = E_SUSPENSION_TYPE_COUNT;
        meSubState = E_SUBSTATE_COUNT;
        return true;
    }

    bool SuspensionManager::Release()
    {
        mCallback = 0;
        mpUserData = 0;
        meSuspensionType = E_SUSPENSION_TYPE_COUNT;
        meSubState = E_SUBSTATE_COUNT;
        return true;
    }

    void SuspensionManager::Destruct()
    {
        mCallback = 0;
        mpUserData = 0;
        mpNetworkManager = 0;
        meSuspensionType = E_SUSPENSION_TYPE_COUNT;
        meSubState = E_SUBSTATE_COUNT;
    }

    // ARTIST 0x825506D8: the sub-state switch (meSubState 0 / 1 / 2) holds one status switch per arm, each
    // calling GetStatus(COUNT) itself (0x82550704 / 0x82550798 / 0x82550820); the failing default arm asserts
    // at line 144 in the SUSPENDING arm (FireAssert 0x90, 0x82550844) and at line 212 in the RESUMING arm
    // (0xD4, 0x82550728). No status local exists (DWARF's dump of Update lists none).
    void SuspensionManager::Update()
    {
        switch (meSubState)
        {
        case E_SUBSTATE_SUSPENDING:
            switch (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_COUNT))
            {
            case BrnServerInterface::E_STATUS_BUSY:
                break;

            case BrnServerInterface::E_STATUS_ERROR:
                Finished(false);
                break;

            case BrnServerInterface::E_STATUS_IDLE:
                Finished(true);
                break;

            default:
                CGS_FAIL_AT("Invalid state returned by mpNetworkManager->GetServerInterface()->GetStatus() in SuspensionManager::Update",
                    CGS_ARTIST_FILE, 144);
                break;
            }
            break;

        case E_SUBSTATE_WAIT_TO_RESUME:
            if (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_COUNT) == BrnServerInterface::E_STATUS_IDLE)
            {
                if (mpNetworkManager->GetServerInterface()->IsSuspended())
                {
                    mpNetworkManager->GetServerInterface()->Resume();
                    meSubState = E_SUBSTATE_RESUMING;
                }
                else
                {
                    Finished(true);
                }
            }
            break;

        case E_SUBSTATE_RESUMING:
            switch (mpNetworkManager->GetServerInterface()->GetStatus(CgsNetwork::E_COMPONENTS_COUNT))
            {
            case BrnServerInterface::E_STATUS_BUSY:
                break;

            case BrnServerInterface::E_STATUS_ERROR:
                Finished(false);
                break;

            case BrnServerInterface::E_STATUS_IDLE:
                // PS3 0x5E8B04: an if on IsLoggedIn (:191) with a Finished call per arm (:193).
                if (mpNetworkManager->GetServerInterface()->GetConnectionComponent()->IsLoggedIn())
                {
                    Finished(true);
                }
                else
                {
                    Finished(false);
                }
                break;

            default:
                CGS_FAIL_AT("Invalid state returned by mpNetworkManager->GetServerInterface()->GetStatus() in SuspensionManager::Update",
                    CGS_ARTIST_FILE, 212);
                break;
            }
            break;

        case E_SUBSTATE_COUNT:
        default:
            break;
        }
    }
    void SuspensionManager::Suspend(ESuspensionType leSuspensionType,
                                    Callback lpfCallback,
                                    void* lpUserData)
    {
        // Inlined into its callers (no out-of-line ARTIST copy), e.g. StateManager::SuspendToLeaveGame.
        CGS_ASSERT_AT(lpfCallback, "lCallback", CGS_ARTIST_FILE, 242 /* ARTIST 0x8256B350 */);
        CGS_ASSERT_AT(meSubState == E_SUBSTATE_COUNT, "meSubState == E_SUBSTATE_COUNT",
                      CGS_ARTIST_FILE, 243 /* ARTIST 0x8256B378 */);
        // The range check on leSuspensionType is folded away in every inlined ARTIST copy (the callers pass constants:
        // StateManager::SuspendToLeaveGame 0x8256B2C0 fires only 'lCallback' 242 and 'meSubState' 243), so no ARTIST
        // site loads its line; the statement after line 243 is INFERRED (244). Measured net r48: dropping the assert
        // takes five exact callers out of BrnNetworkManagerUnity (UpdateLaunching, SuspendToLeaveGame,
        // CreateGameFinishedCallback, QuickJoinFinishedCallback, UpdateLogin), because the XDK sizes the inline
        // candidate before it folds the condition.
        CGS_ASSERT_AT(leSuspensionType >= E_SUSPENSION_TYPE_OFFLINE
                          && leSuspensionType < E_SUSPENSION_TYPE_COUNT,
                      "(leSuspensionType >= E_SUSPENSION_TYPE_OFFLINE) && "
                      "(leSuspensionType < E_SUSPENSION_TYPE_COUNT)", CGS_ARTIST_FILE, 244);

        mCallback = lpfCallback;
        mpUserData = lpUserData;

        s32 liSuspensionFlags = 0;
        if (leSuspensionType == E_SUSPENSION_TYPE_OFFLINE
            || leSuspensionType == E_SUSPENSION_TYPE_IN_GAME)
        {
            liSuspensionFlags = 16;
        }

        mpNetworkManager->GetServerInterface()->Suspend(liSuspensionFlags);
        meSubState = E_SUBSTATE_SUSPENDING;
    }

    void SuspensionManager::Resume(Callback lpfCallback, void* lpUserData)
    {
        CGS_ASSERT_AT(lpfCallback,
            "lCallback", CGS_ARTIST_FILE, 279 /* ARTIST 0x82544CB8 */);
        CGS_ASSERT_AT(meSubState == E_SUBSTATE_COUNT,
            "meSubState == E_SUBSTATE_COUNT", CGS_ARTIST_FILE, 280 /* ARTIST 0x82544CE0 */);

        mCallback = lpfCallback;
        mpUserData = lpUserData;
        meSubState = E_SUBSTATE_WAIT_TO_RESUME;
    }

    // DWARF BrnNetworkSuspensionManager.cpp:301 (locals lCallback :303, lpUserData :304): a private member the
    // class defines in its .cpp, after Update; ARTIST has no out-of-line copy (the unity inlines it at every
    // Update site, 0x82550768 / 0x825507FC / 0x82550878, and in Disconnected's callers).
    void SuspensionManager::Finished(bool lbSuccess)
    {
        Callback lCallback = mCallback;
        void* lpUserData = mpUserData;

        mCallback = 0;
        mpUserData = 0;
        meSubState = E_SUBSTATE_COUNT;

        lCallback(lbSuccess, lpUserData);
    }

    void SuspensionManager::Disconnected()
    {
        // ARTIST 0x82544D18..0x82544D20 stores +0x00, +0x10, then +0x04.
        mCallback = 0;
        meSubState = E_SUBSTATE_COUNT;
        mpUserData = 0;
    }

    bool SuspensionManager::IsSuspending() const
    {
        return meSubState != E_SUBSTATE_COUNT;
    }
}
