// ============================================================================
// b5-decomp/src/GameSource/GameState/GameStateModule_SendSetUpAllDriveThrus.cpp
//
// ⭐⭐ [minimap blips, issue #9, 2026-09-07] THE DRIVE-THRU ICON TABLE PRODUCER.
// BrnGameState::GameStateModule::SendSetUpAllDriveThrusMessage.
//
// The first link of the chain that puts the gas-station / body-shop / paint-shop / junkyard /
// car-park icons on the sat-nav minimap and the big map:
//
//     THIS  (action 45, SetUpAllDriveThrusAction, 1112 bytes, once per dirty raise)
//       -> BrnGameModule::TranslateGameActionsToGuiEvents, the case-45 arm
//          (one GuiEventUpdateSatNav record per drive-thru, icon types 7..12, posted at the tail)
//       -> GuiCache::RecEvent case 199, the drive-thru arm (maDriveThroughInfo, dedupe by CgsID,
//          the 15-entry canned-position override)
//       -> MapIconManager::UpdateWorldIcons (the in-view append + the nearest junkyard /
//          body-shop volunteers) -> the 16 apt SatNavMapIcon components.
//
// Until it landed NOTHING on this build emitted a drive-thru icon record: the world bridge's
// per-frame 199 post carries cars only, so the cache's table stayed empty and the minimap drew
// the map and the player arrow and nothing else -- the screenshot in issue #9.
//
// WHAT THE CONSOLE DOES, leg by leg:
//   * walks the trigger data's generic-region table (count at +0x48, entries at +0x44, 56-byte
//     stride) and keeps sub-types 3 / 2 / 0 / 1 / 4 -- exactly GenericRegion::IsDriveThru(), the
//     same five-way test it inlines into DriveThruManager::Prepare, so it is called by name;
//   * asks the profile (this +0xBCA0 == mProgressionManager.mProfile) IsDriveThruDiscoverd(id,
//     type) with the region's id (the +0x24 word, sign-extended into the CgsID) and its type byte
//     (+0x36), and skips everything the player has not found yet;
//   * builds the 24-byte DriveThruInfo {x = region +0, z = region +8, id, type} and appends it,
//     asserting "Too many drive thrus in Generic Region list" past the 46th;
//   * posts the whole action (id 45, 1112 bytes) onto the output action queue.
//
// ⓘ ONLY DISCOVERED drive-thrus are published -- that is the shipped behaviour, not a gap. A fresh
//   profile starts with the starting body shop only (UnlockToProgressionRank registers it) and
//   gains blips as the player finds shops; the re-publish is driven by the dirty byte OnDriveThru
//   raises on every discovery.
// ⓘ The record's position is (x, z) only -- DriveThruInfo has no y; the bridge's case-45 arm
//   rebuilds the icon lane as {x, 0, z, 0}. The region position is the BoxRegion's own (the first
//   member of the region), i.e. GetBoxRegion()->GetPosition().
//

#include "GameSource/GameState/BrnGameStateModule.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"        // GameActionQueue / E_ACTION_SET_UP_ALL_DRIVE_THRUS
#include "GameSource/GameState/BrnGameActions.h"              // SetUpAllDriveThrusAction
#include "GameSource/GameState/Progression/BrnProfile.h"      // Profile::IsDriveThruDiscoverd
#include "SharedClasses/Trigger/BrnTriggerData.h"             // TriggerData::GetGenericRegion / count
#include "SharedClasses/Trigger/BrnGenericRegion.h"           // GenericRegion::IsDriveThru / GetType
#include "GameShared/GameClasses/Core/CgsAssert.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // CgsDev::PerfMonCpu::StartMonitor / StopMonitor

namespace BrnGameState
{

void GameStateModule::SendSetUpAllDriveThrusMessage(GameStateModuleIO::GameActionQueue* lpOutputActionQueue)
{
    // DWARF BrnGameStateModule.cpp:5519..:5558 names every local below, in this order.
    GameStateModuleIO::SetUpAllDriveThrusAction lSetUpAllDriveThrusAction;

    // The CPU perf-monitor pair the console brackets the body with: StartMonitor(*(this+0x475E8)) @0x82381AB8 and
    // StopMonitor(*(this+0x475E8)) @0x82381CC8 -- miDriveThrusPM, the same member Update brackets.
    CgsDev::PerfMonCpu::StartMonitor(miDriveThrusPM);

    CGS_ASSERT_AT(lpOutputActionQueue != 0, "lpOutputActionQueue", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateModule.cpp", 5797);   // the console's own, non-gating

    lSetUpAllDriveThrusAction.maDriveThrus.Construct();

    // GetTriggerData() is read twice (ResourcePtr::GetMemoryResource @0x82381AFC then @0x82381B0C).
    s32       liGenericRegionCount = mTriggerQueryManager.GetTriggerData()->GetGenericRegionCount();
    s32       liGenericRegionIndex;
    const BrnTrigger::TriggerData* lpTriggerData = mTriggerQueryManager.GetTriggerData();
    s32       liDriveThrusFound = 0;

    for (liGenericRegionIndex = 0; liGenericRegionIndex < liGenericRegionCount; ++liGenericRegionIndex)
    {
        // DWARF :5533 / :5534: the info record and the region pointer are the loop body's own locals.
        GameStateModuleIO::SetUpAllDriveThrusAction::DriveThruInfo lDriveThruInfo;
        // (the "liGenericRegionIndex < miGenericRegionCount" range assert rides GetGenericRegion)
        const BrnTrigger::GenericRegion* lpCurrentRegion = lpTriggerData->GetGenericRegion(liGenericRegionIndex);

        // The five-way sub-type keep test, then the profile's discovered flag (this+0xBCA0 == mProgressionManager.mProfile).
        if (lpCurrentRegion->IsDriveThru() &&
            mProgressionManager.GetProfile()->IsDriveThruDiscoverd(lpCurrentRegion->GetId(), lpCurrentRegion->GetType()))
        {
            // {x, z, id, type} -> DriveThruInfo (DWARF :5539 Vector3 lDriveThruPos, not const).
            Vector3 lDriveThruPos = lpCurrentRegion->GetBoxRegion()->GetPosition();
            lDriveThruInfo.mfXCoord     = lDriveThruPos.X();
            lDriveThruInfo.mfZCoord     = lDriveThruPos.Z();
            lDriveThruInfo.mDriveThruId = lpCurrentRegion->GetId();
            lDriveThruInfo.meType       = lpCurrentRegion->GetType();
            lSetUpAllDriveThrusAction.maDriveThrus.Append(lDriveThruInfo);

            ++liDriveThrusFound;
            // The streamed assert (BrnGameStateModule.cpp:5838, ARTIST 0x82381C44..0x82381C94): `cmplwi r20, 0x2e`
            // is an unsigned compare against the array's capacity.
            CGS_ASSERT_STREAM_AT(liDriveThrusFound <= 46u,
                       "SendSetUpAllDriveThrusMessage: Too many drive thrus in Generic Region list",
                       "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateModule.cpp", 5838);
        }
    }

    // The console posts 1112 bytes (46 * 24 + the count word + pad): action 45, 0x82381CB0..0x82381CC0.
    lpOutputActionQueue->AddGameAction(lSetUpAllDriveThrusAction);

    CgsDev::PerfMonCpu::StopMonitor(miDriveThrusPM);
}

} // namespace BrnGameState
