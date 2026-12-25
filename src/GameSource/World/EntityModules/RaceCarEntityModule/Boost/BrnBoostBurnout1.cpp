// GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout1.cpp
//
// BrnWorld::BoostBurnout1: a full bar starts the boost, which runs until the bar is empty; letting go or crashing ends the
// chain. See the header for why this file is in the unit although the X360 image keeps none of it. PS3 addresses beside
// each body; the line numbers are DWARF's.

#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout1.h"

namespace BrnWorld
{

// PS3 0x129C80 (:45)
bool BoostBurnout1::Prepare()
{
    if (!BoostStrategy::Prepare())
    {
        return false;
    }

    mbBoostActive      = false;
    mbBoostInterrupted = false;
    mbIsBoostFull      = false;
    mfTimeBoosting     = 0.0f;

    return true;
}

// PS3 0x124D40 (:72)
void BoostBurnout1::ApplyUpdate(f32 lfTimeStep)
{
    f32  lfBoostIncrease   = 0.0f;     // :74
    bool lbNeedToHoldBoost = false;    // :75

    if (IsInAir())
    {
        lfBoostIncrease += KF_AIR_EARNING * lfTimeStep;
    }

    if (IsDrifting())
    {
        lfBoostIncrease += KF_DRIFT_EARNING * lfTimeStep;
    }

    if (IsOncoming())
    {
        lfBoostIncrease += mfBoostOnComing * lfTimeStep;
    }

    // What is earned while boosting is kept aside until the bar runs out.
    if (mbBoostActive)
    {
        mfHiddenBoost += lfBoostIncrease;
    }
    else
    {
        AddBoost(lfBoostIncrease);
    }

    if (mbBoosting && mfTimeBoosting < KF_MIN_BOOST_TIME)
    {
        lbNeedToHoldBoost = true;
    }

    if (mbBoostRequested || lbNeedToHoldBoost)
    {
        if (mbBoostActive || mfBoostAmount == mfMaxBoost)
        {
            mbBoosting = true;

            if (mfBoostAmount == mfMaxBoost)
            {
                mbBoostActive      = true;
                mbBoostInterrupted = false;
                mfHiddenBoost      = 0.0f;
                mfTimeBoosting     = 0.0f;
            }

            mfTimeBoosting += lfTimeStep;
            RemoveBoost(KF_USAGE_DECREASE * lfTimeStep);

            if (mfBoostAmount <= 0.0f)
            {
                mbBoosting    = false;
                mbBoostActive = false;

                // An uninterrupted boost refills half of the bar and adds what was earned meanwhile.
                if (!mbBoostInterrupted)
                {
                    AddBoost(mfMaxBoost * 0.5f + mfHiddenBoost);
                }
            }
        }
        else
        {
            mbBoosting = false;
        }
    }
    else
    {
        if (mbBoostActive)
        {
            mbBoostInterrupted = true;
        }

        mbBoosting = false;
    }
}

// PS3 0x124FD4 (:165)
void BoostBurnout1::OnTakenDownByAIOrPlayer()
{
}

// PS3 0x124FD8 (:178)
void BoostBurnout1::OnWrecked(bool /*lbIsInOnlineGameMode*/)
{
}

// PS3 0x124FDC (:190)
void BoostBurnout1::OnShortcut()
{
}

// PS3 0x124FE0 (:203)
void BoostBurnout1::OnNearMiss(BrnWorld::ENearMissType /*leNearMissType*/)
{
}

// PS3 0x124FE4 (:215)
void BoostBurnout1::OnStuntCompletion(BrnGameState::StuntElementType /*leElementType*/)
{
}

// PS3 0x124FE8 (:227)
void BoostBurnout1::OnTrafficCheck()
{
}

// PS3 0x124FEC (:241)
void BoostBurnout1::OnTakedown()
{
}

// PS3 0x124FF0 (:254)
void BoostBurnout1::OnCrash()
{
    if (mbBoostActive)
    {
        mbBoostInterrupted = true;
        mbBoostActive      = false;
    }

    RemoveBoost(mfCrashDecrease);
}

// PS3 0x125018 (:273)
void BoostBurnout1::OnSlammed()
{
    if (mbBoostActive)
    {
        mbBoostInterrupted = true;
        mbBoostActive      = false;
    }

    RemoveBoost(KF_SLAM_LOSS);
}

// PS3 0x12503C (:293)
void BoostBurnout1::OnPlayerAttacksRival(BrnPhysics::Vehicle::EImpactType /*leImpactType*/)
{
}

// PS3 0x12B14C (:306)
void BoostBurnout1::OnDriveThru()
{
    UpdateMaxBoost(true);
}

// PS3 0x125040 (:319)
const char* BoostBurnout1::GetName() const
{
    return "Burnout 1 rules";
}

// PS3 0x12B13C (:331)
void BoostBurnout1::OnEnterInfiniteBoost()
{
    mfBoostAmount = 100.0f;    // 0x82014808, the word BoostBurnout2::OnEnterInfiniteBoost reads for the same statement
    UpdateMaxBoost(false);
}

// PS3 0x12B1E4 (:345)
void BoostBurnout1::OnStartCrashPlay()
{
    miBoostLevel = miCombinedBoostLevel - 1;
    BoostStrategy::OnStartCrashPlay();
}

// PS3 0x12B19C (:359)
void BoostBurnout1::OnEndCrashPlay()
{
    miBoostLevel = 0;
    BoostStrategy::OnEndCrashPlay();
}

// PS3 0x125048 (:373)
void BoostBurnout1::RemoveAllBoostAndChunks()
{
    mfHiddenBoost = 0.0f;
    mfBoostAmount = 0.0f;
}

// PS3 0x125058 (:386)
bool BoostBurnout1::AreWeAllowedToBoost()
{
    if (mbBoosting == true)
    {
        return mfBoostAmount > 0.0f;
    }

    return mfBoostAmount > mfMinBoostAllowedAmount;
}

}
