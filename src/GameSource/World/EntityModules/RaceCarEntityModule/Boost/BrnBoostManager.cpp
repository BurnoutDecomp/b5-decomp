#include "GameSource/World/EntityModules/RaceCarEntityModule/Boost/BrnBoostManager.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/CgsDebugUI.h"   // GetUI
#include "GameShared/GameClasses/Development/Log/CgsLog.h"

namespace BrnWorld
{

// Breaker @0x822B8D08.  Notice that B5::Prepare is deliberately called twice:
// once with the other embedded strategies, then again after it becomes the
// selected strategy.  That is the retail call order, not a decompiler artifact.
bool BoostManager::Prepare()
{
    mfJustBounceBoostedTimer = 0.0f;
    miCurrentCarBoostLevel = 0;
    miCurrentPlayerBoostLevel = 0;

    mBoostBurnout2.Prepare();
    mBoostBurnout3.Prepare();
    mBoostBurnout5.Prepare();

    // Breaker 0x822B8D70..0x822B8DF8 performs two independently gated
    // writes.  Keep the separate filter reads and the retail text/order.
    if (CgsDev::Message::gxMessageFilterFlags & 1)
    {
        *CgsDev::Log::gpDebugPrint << "leVersion: " << E_BOOSTSTRATEGY_BURNOUT5 << "\n";
    }
    if (CgsDev::Message::gxMessageFilterFlags & 1)
    {
        *CgsDev::Log::gpDebugPrint << "******************************\n";
    }

    mpBoostStrategy = &mBoostBurnout5;
    meBoostStrategy = E_BOOSTSTRATEGY_BURNOUT5;
    mpBoostStrategy->Prepare();
    mpBoostStrategy->SetBoostEarningEnabled(mbBoostEarningEnabled);
    mbBoostEarningEnabled = false;
    return true;
}

// DWARF .cpp:45, PS3 :47..:54. No out-of-line copy in ARTIST: RaceCarEntityModule::UpdateBoost expands it twice
// (0x823047DC..0x82304810 and 0x82304E70..0x82304F54).
void BoostManager::Update(RaceCarEntityModuleIO::GameEventQueue* lpEventQueue, f32 lfTimeStep, f32 lfBoostModifier)
{
    if (mfJustBounceBoostedTimer > 0.0f)
    {
        mfJustBounceBoostedTimer -= lfTimeStep;
    }

    mpBoostStrategy->Update(lpEventQueue, lfTimeStep, lfBoostModifier);

    DebugRender();
}

// Breaker @0x822A5BD0, PS3 :95..:111: the text calls are gone from the image, the two reads they printed are not.
void BoostManager::DebugRender()
{
    CgsDev::DebugInterface lDebugInterface;
    lDebugInterface.GetUI();

    GetBoostAmount();
    GetMaxBoost();
}

// Breaker @0x822A3288.  The selector only carries the three strategies that
// exist in the ARTIST image; ids 1 and 4 are DecFIGS-lineage declarations but
// are rejected by the retail assert.
void BoostManager::SetBoostStrategy(BoostStrategyId leStrategy)
{
    // Breaker 0x822A3294..0x822A3324, before the id store and selector.
    if (CgsDev::Message::gxMessageFilterFlags & 1)
    {
        *CgsDev::Log::gpDebugPrint << "leVersion: " << leStrategy << "\n";
    }
    if (CgsDev::Message::gxMessageFilterFlags & 1)
    {
        *CgsDev::Log::gpDebugPrint << "******************************\n";
    }

    meBoostStrategy = leStrategy;

    switch (leStrategy)
    {
    case E_BOOSTSTRATEGY_BURNOUT2:
        mpBoostStrategy = &mBoostBurnout2;
        break;
    case E_BOOSTSTRATEGY_BURNOUT3:
        mpBoostStrategy = &mBoostBurnout3;
        break;
    case E_BOOSTSTRATEGY_BURNOUT5:
        mpBoostStrategy = &mBoostBurnout5;
        break;
    default:
        CGS_FAIL_AT(
            "Unknown boost strategy",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\racecarentitymodule\\Boost/BrnBoostManager.h", 431 /* ARTIST 0x822A3348 */);

        break;
    }

    mpBoostStrategy->Prepare();
    mpBoostStrategy->SetBoostEarningEnabled(mbBoostEarningEnabled);
}

// Breaker @0x822A33B0: the selected virtual call precedes the manager store.
void BoostManager::SetBoostEarningEnabled(bool lbEnabled)
{
    mpBoostStrategy->SetBoostEarningEnabled(lbEnabled);
    mbBoostEarningEnabled = lbEnabled;
}

// Breaker @0x822B8E40; BoostStrategy::SetWrecking is the DecFIGS-named inline
// body corresponding exactly to the slot-8 edge callback and +0xBD store.
void BoostManager::SetWrecking(bool lbWrecking, bool lbIsInOnlineGameMode)
{
    mpBoostStrategy->SetWrecking(lbWrecking, lbIsInOnlineGameMode);
}

} // namespace BrnWorld
