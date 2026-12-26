#pragma once

// BrnWorld::BoostManager
//
// Declaration shape is from the DecFIGS DWARF BrnBoostManager.h. The three
// strategies are embedded by value; Breaker SetBoostStrategy @0x822A3288 and
// Prepare @0x822B8D08 independently pin their console offsets as +0x10,
// +0x160 and +0x2A0 and the selected-strategy pointer as +0x450.

#include <cstddef>

#include "types.hpp"
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostType.h"   // EBoostType
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout2.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout3.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostBurnout5.h"

namespace BrnWorld
{

// DWARF BrnBoostManager.h:40, 0x820147FC (the next float after BrnBoostStrategy.h's seven).
const f32 KF_MIN_AIR_TIME_FOR_BOOST = 0.5f;

class BoostManager
{
    friend class BoostDebugComponent;

public:
    enum BoostStrategyId
    {
        E_BOOSTSTRATEGY_BURNOUT1 = 1,
        E_BOOSTSTRATEGY_BURNOUT2 = 2,
        E_BOOSTSTRATEGY_BURNOUT3 = 3,
        E_BOOSTSTRATEGY_BURNOUT4 = 4,
        E_BOOSTSTRATEGY_BURNOUT5 = 5
    };

    bool Prepare();                                      // 0x822B8D08
    void SetBoostStrategy(BoostStrategyId leStrategy);   // 0x822A3288
    // DWARF BrnBoostManager.h:94 / :256 / :259 declare these three and no .cpp dump defines them: header-inline.
    // ARTIST expands them at their callers (HandlePrepareForModeAction 0x8230995C calls BoostStrategy::OnModeStart with
    // the strategy-id == 2 flag; HandleCarStatsUpdate 0x822A4774 stores both levels, then dispatches slot 43) and keeps
    // no out-of-line copy.
    void OnModeStart(BrnGameState::GameStateModuleIO::EGameModeType leGameModeType)
    {
        // Two calls (PS3 h:339 / :342 / :347), which ARTIST folds behind one `li r5` (0x82309964..0x8230997C).
        if (meBoostStrategy == E_BOOSTSTRATEGY_BURNOUT2)
        {
            GetBoostStrategy()->OnModeStart(leGameModeType, true);
        }
        else
        {
            GetBoostStrategy()->OnModeStart(leGameModeType, false);
        }
    }
    void ApplyCarStats(s32 liCurrentCarBoostLevel, s32 liCurrentPlayerBoostLevel)
    {
        miCurrentCarBoostLevel = liCurrentCarBoostLevel;
        miCurrentPlayerBoostLevel = liCurrentPlayerBoostLevel;
        GetBoostStrategy()->SetCarStatBoostLevel(liCurrentCarBoostLevel, liCurrentPlayerBoostLevel);
    }
    void ApplyPreviousCarStats()
    {
        GetBoostStrategy()->SetCarStatBoostLevel(miCurrentCarBoostLevel, miCurrentPlayerBoostLevel);
    }

    BoostStrategyId GetBoostStrategyId() const { return meBoostStrategy; }
    BoostStrategy* GetBoostStrategy() const { return mpBoostStrategy; }

    void UpdateChainExploits(Vector3 lCurrentPosition)
    {
        GetBoostStrategy()->UpdateChainExploits(lCurrentPosition);
    }

    void Update(RaceCarEntityModuleIO::GameEventQueue* lpEventQueue,
                f32 lfTimeStep, f32 lfBoostModifier);

    // DWARF, PS3 h:567, header-inline (HandlePrepareForModeAction 0x823099A4..0x823099B4).
    void OnStartCrashPlay() { GetBoostStrategy()->OnStartCrashPlay(); }

    void SetBoostEarningEnabled(bool lbEnabled);            // 0x822A33B0
    void SetWrecking(bool lbWrecking, bool lbIsInOnlineGameMode);  // 0x822B8E40

    // The near-miss notification (the X360 inlines the manager hop into a dispatch through
    // the selected strategy's vtable slot 6 -- see NearMissManager::NearMissEvent).
    void OnNearMiss(ENearMissType leNearMissType) { GetBoostStrategy()->OnNearMiss(leNearMissType); }

    // ⭐ [boost-ticker wave 2026-09-14] The two notifications RaceCarEntityModule::HandleGameActions
    // @0x8230BE08 raises. Like every other forwarder on this class the console inlines the manager
    // hop and dispatches straight through mpBoostStrategy's vtable, so the slot is the proof:
    //   case 107 @0x8230D198  `(*(**(this+97504) + 48))(strategy)`   slot 12 (+0x30) OnTrafficCheck
    //   case 61  @0x8230CD74  `(*(**(this+97504) + 40))(strategy,x)` slot 10 (+0x28) OnStuntCompletion
    // (module+97504 is mBoostManager+0x450, i.e. mpBoostStrategy.)
    void OnTrafficCheck() { GetBoostStrategy()->OnTrafficCheck(); }
    void OnStuntCompletion(BrnGameState::StuntElementType leElementType)
    {
        GetBoostStrategy()->OnStuntCompletion(leElementType);
    }

    // [boost-wave2 2026-09-14] The three remaining notifications the module raises. Like every
    // other forwarder on this class the console inlines the manager hop and dispatches straight
    // through mpBoostStrategy's vtable, so the slot IS the proof (module+97504 == mBoostManager
    // +0x450 == mpBoostStrategy):
    //   HandleGameActions case 53 @0x8230C5F8   `(*(**(this+97504) + 20))(strategy, type)`
    //                                           slot 5  (+0x14) OnPlayerAttacksRival
    //   UpdateBoost           @0x82304CD8       `(*(*strategy + 36))(strategy)`
    //                                           slot 9  (+0x24) OnSlammed
    //   ProcessPropContactQueue @0x822D278C     `(*(**(this+97504) + 64))(strategy)`
    //                                           slot 16 (+0x40) OnPropHit
    void OnPlayerAttacksRival(BrnPhysics::Vehicle::EImpactType leImpactType)
    {
        GetBoostStrategy()->OnPlayerAttacksRival(leImpactType);
    }
    // DWARF BrnBoostManager.h:115, inlined at ARTIST 0x82304BDC.
    void OnTakedown() { GetBoostStrategy()->OnTakedown(); }
    void OnSlammed()  { GetBoostStrategy()->OnSlammed(); }
    void OnPropHit()  { GetBoostStrategy()->OnPropHit(); }

    void SetCrashing(bool lbCrashing) { GetBoostStrategy()->SetCrashing(lbCrashing); }
    void SetForceBoost(bool lbForceBoost) { GetBoostStrategy()->SetForceBoost(lbForceBoost); }
    void SetInfiniteBoost(bool lbInfiniteBoost) { GetBoostStrategy()->SetInfiniteBoost(lbInfiniteBoost); }
    void SetSpeed(f32 lfSpeed) { GetBoostStrategy()->SetSpeed(lfSpeed); }
    void SetBoostRequested(bool lbRequested) { GetBoostStrategy()->SetBoostRequested(lbRequested); }
    void SetTailgating(bool lbTailgating, EActiveRaceCarIndex leCar)
    {
        GetBoostStrategy()->SetTailgating(lbTailgating, leCar);
    }
    // DecFIGS manager signature is the raw air time; the manager reduces it to the strategy's
    // boolean state exactly as the Breaker inline witness does.
    void SetInAir(f32 lfAirTime) { GetBoostStrategy()->SetInAir(lfAirTime > KF_MIN_AIR_TIME_FOR_BOOST); }
    void SetDrifting(bool lbDrifting) { GetBoostStrategy()->SetDrifting(lbDrifting); }
    void SetSpinAngle(f32 lfAngle) { GetBoostStrategy()->SetSpinAngle(lfAngle); }
    void SetOncomingState(OncomingState leState) { GetBoostStrategy()->SetOncomingState(leState); }
    // DWARF BrnBoostManager.h:237. Its ONE console call site is the showtime arm of
    // RaceCarEntityModule::UpdateBoost @0x823046FC..0x8230471C, which the console emits as a
    // direct `bctrl` through mpBoostStrategy's slot 39 (vtable byte 0x9C) -- the manager hop
    // is inlined away exactly as it is for every other forwarder on this class.
    void SetBoostAmount(f32 lfBoostFraction) { GetBoostStrategy()->SetBoostAmount(lfBoostFraction); }
    void SetBoostSegments(s32 liBoostSegments) { GetBoostStrategy()->SetBoostSegments(liBoostSegments); }   // PS3 h:738
    void TurnOffBoosting() { GetBoostStrategy()->TurnOffBoosting(); }
    void UpdateStuntBoost(
        const BrnGameState::GameStateModuleIO::CompletedStuntAction* lpCompletedStuntAction)
    {
        GetBoostStrategy()->UpdateStuntBoost(lpCompletedStuntAction);
    }

    // DWARF BrnBoostManager.h, header-inline forwarders and the strategy id's boost type: UpdateOutputBoostInfo expands
    // them all (0x822D1C94..0x822D1E68; the type's compare order 2, 3, 5 is 0x822D1E0C..0x822D1E34).
    BrnWorld::EBoostType GetBoostType() const
    {
        switch (meBoostStrategy)
        {
        case E_BOOSTSTRATEGY_BURNOUT2: return BrnWorld::E_BOOST_TYPE_DANGER;
        case E_BOOSTSTRATEGY_BURNOUT3: return BrnWorld::E_BOOST_TYPE_AGGRESSION;
        case E_BOOSTSTRATEGY_BURNOUT5: return BrnWorld::E_BOOST_TYPE_STUNT;
        default:                       return BrnWorld::E_BOOST_TYPE_DANGER;
        }
    }
    OncomingState GetPreviousOncomingState() const { return GetBoostStrategy()->GetPreviousOncomingState(); }
    bool IsBlueMode() { return GetBoostStrategy()->IsBlueMode(); }
    bool IsOncoming() const { return GetBoostStrategy()->IsOncoming(); }
    bool IsInAir() const { return GetBoostStrategy()->IsInAir(); }
    bool IsDrifting() const { return GetBoostStrategy()->IsDrifting(); }
    bool IsATrafficCheckPending() { return GetBoostStrategy()->IsATrafficCheckPending(); }
    bool HasJustLostBoostChunk() { return GetBoostStrategy()->HasJustLostBoostChunk(); }
    bool IsBoostFull() const { return GetBoostStrategy()->IsBoostFull(); }
    bool IsTailgating() const { return GetBoostStrategy()->IsTailgating(); }
    bool GetIsChainNotifyPending(u32* lpuNumChained) { return GetBoostStrategy()->GetIsChainNotifyPending(lpuNumChained); }
    f32 GetCurrentBoostingTime() { return GetBoostStrategy()->GetCurrentBoostingTime(); }
    bool AreWeAllowedToBoost() { return GetBoostStrategy()->AreWeAllowedToBoost(); }

    bool IsBoosting() const { return GetBoostStrategy()->IsBoosting(); }
    f32 GetBoostAmount() const { return GetBoostStrategy()->GetBoostAmount(); }
    f32 GetMaxBoost() const { return GetBoostStrategy()->GetMaxBoost(); }

    // DWARF BrnBoostManager.h:274. Neither build calls it. Every ARTIST unit that includes this header holds the word of
    // KF_MIN_BOOST_BEFORE_BOUNCE (0x820147EC here), so a body in the header reads it, and no other declaration concerns it.
    // The comparison is inferred from the two names.
    bool AreWeAllowedToBounceBoost() const { return GetBoostAmount() > KF_MIN_BOOST_BEFORE_BOUNCE; }

    f32 GetJustBounceBoostedTimer() const { return mfJustBounceBoostedTimer; }

    // DWARF BrnBoostManager.h:280 `void OnBounceBoost()`. No out-of-line X360 symbol: its one
    // console call site, RaceCarEntityModule::HandleGameActions case 144 (JUST_BOUNCED, a boosted
    // bounce), inlines it as `lfs f0, flt_820147F4 ; stfsx f0, module, 0x17CEC` @0x8230D76C..
    // 0x8230D774 -- module +0x17CEC == mBoostManager (+0x17890) + 0x45C == this timer.
    // flt_820147F4 reads 0x3F19999A == 0.6f out of the image.
    void OnBounceBoost() { mfJustBounceBoostedTimer = KF_BOUNCE_BOOST_FLASH_BAR_TIME; }

    // DWARF names both in HandleGameActions' call list; ARTIST expands them there (0x8230CD84, slot 46, and 0x8230D87C, slot 41).
    void OnDriveThru() { GetBoostStrategy()->OnDriveThru(); }
    void RemoveAllBoostAndChunks() { GetBoostStrategy()->RemoveAllBoostAndChunks(); }

private:
    void DebugRender();                                     // DWARF h:246, 0x822A5BD0

    bool            mbBoostEarningEnabled;       // X360 +0x000
    BoostStrategyId meBoostStrategy;             // X360 +0x004
    BoostBurnout2   mBoostBurnout2;              // X360 +0x010
    BoostBurnout3   mBoostBurnout3;              // X360 +0x160
    BoostBurnout5   mBoostBurnout5;              // X360 +0x2A0
    BoostStrategy*  mpBoostStrategy;             // X360 +0x450
    s32             miCurrentCarBoostLevel;      // X360 +0x454
    s32             miCurrentPlayerBoostLevel;   // X360 +0x458
    f32             mfJustBounceBoostedTimer;    // X360 +0x45C

    static void _AssertConsoleInvariantPrefix()
    {
        CGS_STATIC_ASSERT((offsetof(BoostManager, meBoostStrategy) == 0x4),
                      "Breaker SetBoostStrategy stores the id at +0x4");
        CGS_STATIC_ASSERT((offsetof(BoostManager, mBoostBurnout2) == 0x10),
                      "Breaker manager B2 embed is +0x10");
        CGS_STATIC_ASSERT((offsetof(BoostManager, mBoostBurnout3) == 0x160),
                      "Breaker manager B3 embed is +0x160");
        CGS_STATIC_ASSERT((offsetof(BoostManager, mBoostBurnout5) == 0x2A0),
                      "Breaker manager B5 embed is +0x2A0");
        CGS_STATIC_ASSERT((offsetof(BoostManager, mpBoostStrategy) == 0x450),
                      "Breaker selected strategy pointer is +0x450");
    }
};

// Breaker @0x822A33B0: the selected virtual call precedes the manager store.
inline void BoostManager::SetBoostEarningEnabled(bool lbEnabled)
{
    mpBoostStrategy->SetBoostEarningEnabled(lbEnabled);
    mbBoostEarningEnabled = lbEnabled;
}

// Breaker @0x822B8E40; BoostStrategy::SetWrecking is the DecFIGS-named inline
// body corresponding exactly to the slot-8 edge callback and +0xBD store.
inline void BoostManager::SetWrecking(bool lbWrecking, bool lbIsInOnlineGameMode)
{
    mpBoostStrategy->SetWrecking(lbWrecking, lbIsInOnlineGameMode);
}
} // namespace BrnWorld
