#include "GameSource/Network/Managers/BrnNetworkLiveRevengeRelationship.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkLiveRevengeRelationship.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (streamed asserts)
#include "rw/core/stdc/util.h"   // rw::core::stdc::Max (Merge)
// GetTotalTakedowns (ARTIST 0x82355540) is a header inline: see BrnNetworkLiveRevengeRelationship.h:389.


namespace BrnNetwork
{
    // ----------------------------------------------------------------------------------
    // Lifecycle. Release, Destruct and the debug clear run the header-inline Clear(); Prepare
    // clears, stamps the change time and adopts the rival's identity.
    // ----------------------------------------------------------------------------------

    bool LiveRevengeRelationship::Prepare(const UniquePlayerID* lpUniquePlayerID)
    {
        CGS_ASSERT_AT(lpUniquePlayerID,
            "lpUniquePlayerID",
            CGS_ARTIST_FILE, 63 /* ARTIST 0x82547A60 */);
        // PlayerName::IsEmpty (inline): the first name character is the terminator.
        CGS_ASSERT_AT(lpUniquePlayerID->GetPlayerName()[0] != '\0',
            "!lpUniquePlayerID->GetPlayerName()->IsEmpty()",
            CGS_ARTIST_FILE, 67 /* ARTIST 0x82547A88 */);

        Clear();
        mLastTimeChanged.SetLocal(false);
        mLastTimeChanged.Update();

        // UniquePlayerID::IsValid (inline): a non-empty name and a non-zero XUID.
        CGS_ASSERT_AT(lpUniquePlayerID->IsValid(),
            "lpUniquePlayerID->IsValid()",
            CGS_ARTIST_FILE, 74 /* ARTIST 0x82547B4C */);

        mUniqueID = *lpUniquePlayerID;
        return true;
    }

    // Reset the relationship in place; always succeeds.
    bool LiveRevengeRelationship::Release()
    {
        Clear();
        return true;
    }

    // Reset the relationship in place.
    void LiveRevengeRelationship::Destruct()
    {
        Clear();
    }

    // ----------------------------------------------------------------------------------
    // Takedowns. A takedown against the side that was ahead settles the score (the running
    // score returns to zero and that side's settled count rises); otherwise it extends the
    // taker's streak. The streak high-water mark and the marked-man count follow, then the
    // change time is stamped.
    // ----------------------------------------------------------------------------------

    void LiveRevengeRelationship::AddTakedownByLocalPlayer(bool lbMarkedMan)
    {
        ++mOverallStats.mPlayerStats.miTakedowns;

        if (miCurrentScoreForPlayersPointOfView < 0)
        {
            ++mOverallStats.mPlayerStats.miScoresSettled;
            mOverallStats.mPlayerStats.miEventsSinceLastTakedown = 0;
            miCurrentScoreForPlayersPointOfView = 0;
        }
        else
        {
            ++miCurrentScoreForPlayersPointOfView;
        }

        if (miCurrentScoreForPlayersPointOfView > mOverallStats.mPlayerStats.miLongestStreak)
        {
            mOverallStats.mPlayerStats.miLongestStreak = miCurrentScoreForPlayersPointOfView;
        }

        if (lbMarkedMan)
        {
            ++mOverallStats.mPlayerStats.miScalps;
        }

        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddTakedownByRival(bool lbMarkedMan)
    {
        ++mOverallStats.mRivalStats.miTakedowns;

        if (IsPlayerAheadInCurrentRelationship())
        {
            ++mOverallStats.mRivalStats.miScoresSettled;
            mOverallStats.mRivalStats.miEventsSinceLastTakedown = 0;
            miCurrentScoreForPlayersPointOfView = 0;
        }
        else
        {
            --miCurrentScoreForPlayersPointOfView;
        }

        if (-miCurrentScoreForPlayersPointOfView > mOverallStats.mRivalStats.miLongestStreak)
        {
            mOverallStats.mRivalStats.miLongestStreak = -miCurrentScoreForPlayersPointOfView;
        }

        if (lbMarkedMan)
        {
            ++mOverallStats.mRivalStats.miScalps;
        }

        mLastTimeChanged.Update();
    }

    // ----------------------------------------------------------------------------------
    // Single-counter events (no out-of-line console bodies; each is inlined at its one
    // manager call site as the increment followed by the change-time stamp).
    // ----------------------------------------------------------------------------------

    void LiveRevengeRelationship::AddPaybackDealtByLocalPlayer()
    {
        ++mOverallStats.mPlayerStats.miPaybacksDealt;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddPaybackDealtByRival()
    {
        ++mOverallStats.mRivalStats.miPaybacksDealt;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddPaybackScoredByLocalPlayer()
    {
        ++mOverallStats.mPlayerStats.miPaybacksScored;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddPaybackScoredByRival()
    {
        ++mOverallStats.mRivalStats.miPaybacksScored;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddWinByLocalPlayer()
    {
        ++mOverallStats.mPlayerStats.miWins;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddWinByRival()
    {
        ++mOverallStats.mRivalStats.miWins;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddMarkByPlayer()
    {
        ++mOverallStats.mPlayerStats.miMarks;
        mLastTimeChanged.Update();
    }

    void LiveRevengeRelationship::AddMarkByRival()
    {
        ++mOverallStats.mRivalStats.miMarks;
        mLastTimeChanged.Update();
    }

    // One more shared event with this rival.
    void LiveRevengeRelationship::OnRoundFinish()
    {
        ++miTotalEvents;
        mLastTimeChanged.Update();
    }

    // ----------------------------------------------------------------------------------
    // Point of view. A relationship received from the rival is expressed from the rival's
    // side; flipping negates the running score and swaps the two stat blocks.
    // ----------------------------------------------------------------------------------

    void LiveRevengeRelationship::FlipCommonRelationship(CommonRelationship* lpRelationship)
    {
        CommonRelationshipStats lStats = lpRelationship->mRivalStats;
        lpRelationship->mRivalStats  = lpRelationship->mPlayerStats;
        lpRelationship->mPlayerStats = lStats;
    }

    void LiveRevengeRelationship::FlipPointOfView()
    {
        miCurrentScoreForPlayersPointOfView = -miCurrentScoreForPlayersPointOfView;
        FlipCommonRelationship(&mOverallStats);
    }

    // ----------------------------------------------------------------------------------
    // Validation.
    // ----------------------------------------------------------------------------------

    bool LiveRevengeRelationship::Validate() const
    {
        if (!mUniqueID.IsValid())
        {
            CGS_FAIL_STREAM_AT("mUniqueID is not valid: " << mUniqueID.GetPlayerName()
                               << ". If you delete your profile you will stop seeing this.\n",
                               CGS_ARTIST_FILE, 480);
            return false;
        }

        if (mOverallStats.mPlayerStats.miTakedowns + mOverallStats.mRivalStats.miTakedowns < 0)
        {
            CGS_FAIL_STREAM_AT("number of takedowns are invalid player: " << mOverallStats.mPlayerStats.miTakedowns
                               << " rival: " << mOverallStats.mRivalStats.miTakedowns
                               << ". If you delete your profile you will stop seeing this.\n",
                               CGS_ARTIST_FILE, 486);
            return false;
        }

        CGS_ASSERT_AT(!mLastTimeChanged.IsZero(), "!mLastTimeChanged.IsZero()", CGS_ARTIST_FILE, 490);
        return true;
    }

    // A local/remote stat pair is inconsistent when one side claims more for the player while
    // the other claims more for the rival. With lbShouldWeAssert the mismatch asserts; without
    // it the build only writes a warning line to the network log stream.
    void LiveRevengeRelationship::ValidateStat(s32 liLocalPlayerStat, s32 liRemotePlayerStat,
                                               s32 liLocalRivalStat, s32 liRemoteRivalStat,
                                               const char* lpcName, bool lbShouldWeAssert)
    {
        bool lbDetectedWrong = false;
        if (liLocalPlayerStat > liRemotePlayerStat && liLocalRivalStat < liRemoteRivalStat)
        {
            lbDetectedWrong = true;
        }
        if (liLocalRivalStat > liRemoteRivalStat && liLocalPlayerStat < liRemotePlayerStat)
        {
            lbDetectedWrong = true;
        }

        // ARTIST 0x825480D0: the asserting arm, else the warning line on the network log stream
        // (ServerInterfaceDirtySock::mNetStreamLogChannelOutput, 0x82F335C8; strings 0x8207E5C8..).
        if (lbDetectedWrong)
        {
            if (lbShouldWeAssert)
            {
                CGS_FAIL_STREAM_AT("We are detecting " << lpcName << " wrong, pl: " << liLocalPlayerStat
                                   << " pr: " << liRemotePlayerStat << " rl: " << liLocalRivalStat
                                   << " rr: " << liRemoteRivalStat
                                   << ".  Step over, run an external or delete your profile to stop getting this every time you join a game with "
                                   << mUniqueID.GetPlayerName() << ".\n",
                                   CGS_ARTIST_FILE, 533);
            }
            else
            {
                CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                    << "WARNING: We are detecting " << lpcName << " wrong, pl: " << liLocalPlayerStat
                    << " pr: " << liRemotePlayerStat << " rl: " << liLocalRivalStat
                    << " rr: " << liRemoteRivalStat << "\n";
            }
        }
    }

    // Merge the rival's copy (already flipped to this side's point of view) into this one:
    // cross-check five stats, reconcile a disagreeing running score, then keep the larger
    // value of every merged stat. DWARF (cpp:553) lists no locals and ten rw::core::stdc::Max calls, so
    // every stat is read through its member path and merged with the SDK's Max (ARTIST 0x82548280..0x8254848C
    // keeps only this and the remote relationship in registers).
    void LiveRevengeRelationship::Merge(LiveRevengeRelationship* lpRemoteRelationship)
    {
        ValidateStat(mOverallStats.mPlayerStats.miTakedowns, lpRemoteRelationship->mOverallStats.mPlayerStats.miTakedowns,
                     mOverallStats.mRivalStats.miTakedowns, lpRemoteRelationship->mOverallStats.mRivalStats.miTakedowns,
                     "Takedowns", false);
        ValidateStat(mOverallStats.mPlayerStats.miWins, lpRemoteRelationship->mOverallStats.mPlayerStats.miWins,
                     mOverallStats.mRivalStats.miWins, lpRemoteRelationship->mOverallStats.mRivalStats.miWins,
                     "Wins", false);
        ValidateStat(mOverallStats.mPlayerStats.miLongestStreak, lpRemoteRelationship->mOverallStats.mPlayerStats.miLongestStreak,
                     mOverallStats.mRivalStats.miLongestStreak, lpRemoteRelationship->mOverallStats.mRivalStats.miLongestStreak,
                     "Longest Streak", false);
        ValidateStat(mOverallStats.mPlayerStats.miEventsSinceLastTakedown, lpRemoteRelationship->mOverallStats.mPlayerStats.miEventsSinceLastTakedown,
                     mOverallStats.mRivalStats.miEventsSinceLastTakedown, lpRemoteRelationship->mOverallStats.mRivalStats.miEventsSinceLastTakedown,
                     "Events since takedown", false);
        ValidateStat(mOverallStats.mPlayerStats.miScoresSettled, lpRemoteRelationship->mOverallStats.mPlayerStats.miScoresSettled,
                     mOverallStats.mRivalStats.miScoresSettled, lpRemoteRelationship->mOverallStats.mRivalStats.miScoresSettled,
                     "Scores Settled", false);

        if (miCurrentScoreForPlayersPointOfView != lpRemoteRelationship->miCurrentScoreForPlayersPointOfView)
        {
            // The local takedown total is weighed against twice the remote player-side takedown
            // count (the build doubles that one field, not the remote total).
            if (mOverallStats.mPlayerStats.miTakedowns + mOverallStats.mRivalStats.miTakedowns
                < lpRemoteRelationship->mOverallStats.mPlayerStats.miTakedowns * 2)
            {
                miCurrentScoreForPlayersPointOfView = lpRemoteRelationship->miCurrentScoreForPlayersPointOfView;
            }
            else if (mOverallStats.mPlayerStats.miTakedowns + mOverallStats.mRivalStats.miTakedowns
                     == lpRemoteRelationship->mOverallStats.mPlayerStats.miTakedowns * 2)
            {
                miCurrentScoreForPlayersPointOfView = 0;
            }
        }

        mOverallStats.mPlayerStats.miTakedowns               = rw::core::stdc::Max(mOverallStats.mPlayerStats.miTakedowns, lpRemoteRelationship->mOverallStats.mPlayerStats.miTakedowns);
        mOverallStats.mPlayerStats.miWins                    = rw::core::stdc::Max(mOverallStats.mPlayerStats.miWins, lpRemoteRelationship->mOverallStats.mPlayerStats.miWins);
        mOverallStats.mPlayerStats.miLongestStreak           = rw::core::stdc::Max(mOverallStats.mPlayerStats.miLongestStreak, lpRemoteRelationship->mOverallStats.mPlayerStats.miLongestStreak);
        mOverallStats.mPlayerStats.miEventsSinceLastTakedown = rw::core::stdc::Max(mOverallStats.mPlayerStats.miEventsSinceLastTakedown, lpRemoteRelationship->mOverallStats.mPlayerStats.miEventsSinceLastTakedown);
        mOverallStats.mPlayerStats.miScoresSettled           = rw::core::stdc::Max(mOverallStats.mPlayerStats.miScoresSettled, lpRemoteRelationship->mOverallStats.mPlayerStats.miScoresSettled);
        mOverallStats.mRivalStats.miTakedowns                = rw::core::stdc::Max(mOverallStats.mRivalStats.miTakedowns, lpRemoteRelationship->mOverallStats.mRivalStats.miTakedowns);
        mOverallStats.mRivalStats.miWins                     = rw::core::stdc::Max(mOverallStats.mRivalStats.miWins, lpRemoteRelationship->mOverallStats.mRivalStats.miWins);
        mOverallStats.mRivalStats.miLongestStreak            = rw::core::stdc::Max(mOverallStats.mRivalStats.miLongestStreak, lpRemoteRelationship->mOverallStats.mRivalStats.miLongestStreak);
        mOverallStats.mRivalStats.miEventsSinceLastTakedown  = rw::core::stdc::Max(mOverallStats.mRivalStats.miEventsSinceLastTakedown, lpRemoteRelationship->mOverallStats.mRivalStats.miEventsSinceLastTakedown);
        mOverallStats.mRivalStats.miScoresSettled            = rw::core::stdc::Max(mOverallStats.mRivalStats.miScoresSettled, lpRemoteRelationship->mOverallStats.mRivalStats.miScoresSettled);
    }

    // ----------------------------------------------------------------------------------
    // Debug-menu callbacks (the void* is the relationship).
    // ----------------------------------------------------------------------------------

    void LiveRevengeRelationship::DEBUGResetTimeStamp(void* lpParameter)
    {
        LiveRevengeRelationship* lpRelationship = static_cast<LiveRevengeRelationship*>(lpParameter);
        lpRelationship->mLastTimeChanged.Update();
    }

    // A cleared (zero) time makes the relationship the oldest in the table. The local is cleared by an
    // explicit call: DateAndTime has no constructor (the PS3 build calls DateAndTime::Clear through its
    // TOC stub, 0x5DF2A0), and ARTIST's copy-out leaves the local's first word (mbIsLocal) uninitialised
    // while storing zero to the other two (0x82547D58..0x82547D68).
    void LiveRevengeRelationship::DEBUGSetTimeStampOld(void* lpParameter)
    {
        LiveRevengeRelationship* lpRelationship = static_cast<LiveRevengeRelationship*>(lpParameter);
        CgsSystem::DateAndTime lDateAndTime;
        lDateAndTime.Clear();
        lpRelationship->SetLastTimeChanged(lDateAndTime);
    }

    // Clear the relationship, then stamp the change time.
    void LiveRevengeRelationship::DEBUGClearRelationship(void* lpParameter)
    {
        LiveRevengeRelationship* lpRelationship = static_cast<LiveRevengeRelationship*>(lpParameter);
        lpRelationship->Clear();
        lpRelationship->mLastTimeChanged.Update();
    }
}
