#pragma once
// GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout1.h
//
// BrnWorld::BoostBurnout1, the "Burnout 1 rules" boost strategy. Shape from DWARF (BrnBoostBurnout1.h), bodies from the
// PS3 build. No code of the X360 image makes one, so the linker dropped every body, but ARTIST's unit held them: its
// later 20.0f, 10.0f and 5.0f literals read BoostStrategy's KF_SLAM_LOSS (0x820149CC), KF_AIR_EARNING (0x820149B0) and
// KF_DRIFT_EARNING (0x820149B4), three constants that only this class names.

#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostStrategy.h"

namespace BrnWorld
{

struct BoostBurnout1 : public BoostStrategy
{
public:
    virtual bool Prepare();                                                          // cpp:45
    virtual void ApplyUpdate(f32 lfTimeStep);                                        // cpp:72
    virtual void OnEnterInfiniteBoost();                                             // cpp:331
    virtual void OnTakedown();                                                       // cpp:241
    virtual void OnCrash();                                                          // cpp:254
    virtual void OnSlammed();                                                        // cpp:273
    virtual void OnPlayerAttacksRival(BrnPhysics::Vehicle::EImpactType leImpactType); // cpp:293
    virtual void OnShortcut();                                                       // cpp:190
    virtual void OnWrecked(bool lbIsInOnlineGameMode);                               // cpp:178
    virtual void OnNearMiss(BrnWorld::ENearMissType leNearMissType);                 // cpp:203
    virtual void OnStuntCompletion(BrnGameState::StuntElementType leElementType);    // cpp:215
    virtual void OnTrafficCheck();                                                   // cpp:227
    virtual void OnStartCrashPlay();                                                 // cpp:345
    virtual void OnTakenDownByAIOrPlayer();                                          // cpp:165
    virtual void OnEndCrashPlay();                                                   // cpp:359
    virtual const char* GetName() const;                                             // cpp:319
    virtual void OnDriveThru();                                                      // cpp:306
    virtual bool AreWeAllowedToBoost();                                              // cpp:386
    virtual void RemoveAllBoostAndChunks();                                          // cpp:373

private:
    f32  mfCrashDecrease;       // h:116
    f32  mfHiddenBoost;         // h:118
    f32  mfTimeBoosting;        // h:119
    bool mbBoostActive;         // h:121
    bool mbBoostInterrupted;    // h:122
};

}
