#include "GameSource/GameState/Offences/BrnStuntManagerDebugComponent.h"

#include "GameSource/GameState/Offences/BrnStuntManager.h"   // BrnGameState::StuntManager (mpStuntManager target)
#include "GameShared/GameClasses/World/CgsWorldMap2D.h"      // CgsWorld::WorldMap2D::GetValue, KU_INVALID_WORLD_MAP_VALUE

// BrnGameState::StuntManagerDebugComponent::GetTriggerWorldRegion (ARTIST 0x8236F070, DWARF BrnStuntManagerDebugComponent.cpp:286):
// the district map's value under the trigger, or the invalid district outside the map.
namespace BrnGameState
{

BrnWorld::WorldRegion
StuntManagerDebugComponent::GetTriggerWorldRegion(const BrnTrigger::GenericRegion* lpGenericRegion)
{
    BrnWorld::WorldRegion lWorldRegion;                                                                                  // :288
    u8 lValue;                                                                                                          // :289

    lValue = mpStuntManager->GetDistrictMap().GetValue(lpGenericRegion->GetBoxRegion()->GetPosition());                // :291

    lWorldRegion.Construct(BrnWorld::E_DISTRICT_INVALID);

    if (lValue != CgsWorld::KU_INVALID_WORLD_MAP_VALUE)
    {
        lWorldRegion.Construct(static_cast<BrnWorld::EDistrict>(lValue));
    }

    return lWorldRegion;
}

}
