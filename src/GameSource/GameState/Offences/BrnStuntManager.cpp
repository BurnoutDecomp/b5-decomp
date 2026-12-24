#include "GameSource/GameState/Offences/BrnStuntManager.h"

#include <cmath>                                            // std::fabs
#include <cstring>                                          // std::memset (the OnJumpStart record)
#include <stdlib.h>                                         // getenv  ([UI-gate] diag ladder)

#include "GameShared/GameClasses/Core/CgsAssert.h"          // CgsDev::Assert::Begin/Fire/EndAssert (verbatim X360 strings)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"  // CgsDev::Log::gpDebugPrint ([UI-gate] diag ladder)
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"    // EventReceiverQueue<512,16>::Clear/GetCount/GetFirstEvent
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"       // RequestInterface<3072>::LoadBundle / AcquireResource
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h" // CgsResource::Events::AcquireResourceResponse (the handle bind)
#include "GameShared/GameClasses/System/Resource/CgsBinaryFileResource.h" // CgsResource::BinaryFileResource (Prepare)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<N,16>::AddEvent + CgsModule::Event
#include "GameShared/GameClasses/Containers/CgsArray.h"     // Array<u16,256> (active-trigger set; via TriggerQueryManager accessors)

#include "GameSource/Math/BrnMathUtils.h"                   // BrnMath::IsPointInsideBox (additive grow; see header)
#include "rw/math/fpu/scalar_operation.h"                   // fpu::Max (OnPropHit broadphase radius)
#include "rw/math/vpu/vector3_operation.h"                  // vpu::operator- / MagnitudeSquared (OnPropHit broadphase)
#include "GameSource/GameState/BrnGameActions.h"            // GameStateModuleIO::OnStuntElementCompleteAction / WorldStuntAction (action shapes)
#include "GameSource/GameState/BrnGameStateModuleIO.h"      // GameStateModuleIO::OutputBuffer / GameActionQueue
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h" // TriggerQueryManager::GetTriggerData / GetActiveTrigger* (additive grows)
#include "GameSource/GameState/Progression/BrnProgressionManager.h"          // BrnProgression::ProgressionManager::IsStuntElementDone / OnTrophyUnlock / ... (additive grows)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface accessors

#include "SharedClasses/Trigger/BrnGenericRegion.h"         // BrnTrigger::GenericRegion / Type
#include "SharedClasses/Trigger/BrnTriggerBase.h"           // BrnTrigger::TriggerRegion::GetType / GetId / GetGroupId
#include "SharedClasses/Trigger/BrnRegion.h"                // BrnTrigger::BoxRegion::GetPosition2D / GetPosition / GetDimensions / ComputeTransform / ComputeDirection
#include "SharedClasses/Trigger/BrnTriggerData.h"           // BrnTrigger::TriggerData::GetRegion / GetGenericRegion* / GetRegionCount
#include "SharedClasses/World/BrnWorldRegion.h"             // BrnWorld::WorldRegion / ECounty / EDistrict

// ============================================================================
// BrnGameState::StuntManager  -- the Super-Jump / Super-Smash / Billboard
// collectible bookkeeper. Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                @ 0x82365990
//   Prepare                  @ 0x8239C9C0
//   Update                   @ 0x8239F8D0
//   OnPropHit                @ 0x8236EE18
//   UpdateJumps              @ 0x8239D460
//   StuntElementTriggered    @ 0x82358BE0
//   CheckForTrophyUnlocks    @ 0x82399390
//   LoadDistrictMap          @ 0x82399458
//   LatchJumpElement         (de-inlined ProcessPlayerTriggers case 7; 0x8239C1F8)
//   FindTriggersCounty       @ 0x8236B310 (kept; previously bodied)
//
// The X360 build baked this whole class's assert path with the verbatim source path
//   d:\p4\b5_main\burnout\main\code\gamesource\unity\../GameState/Offences/BrnStuntManager.cpp
// reproduced below as KAC_FILE so every Assert::FireAssert matches the binary exactly.
// ============================================================================

namespace BrnGameState
{

namespace
{
    // Verbatim X360-baked source path for this TU's asserts.
    #define KAC_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/Offences/BrnStuntManager.cpp"

    // (invented queue cast retired: GameStateModuleIO::GameActionQueue is DWARF BaseGameActionQueue<13312>)






    // Event-type ids posted onto the action queue (X360 li r5 immediates). These are slots of the
    // GameStateModuleIO action-event enum; only the ones this TU still posts raw are named here
    // (Update's 265 is the typed DWARF HUDMessageJumpFailedAction now).
    // FLAG: enumerator NAMES not recovered (the X360 passes the raw integer); ids are asm-exact.

    // The console's own Districts.dat literals, off LoadDistrictMap @0x82399458:
    //   case 0  LoadBundle(&mReceiverQueue, 1, 5, "Districts.dat", 0)
    //   case 2  AcquireResource(..., HashString("Districts"))
    // Identical spelling to StreetManager::LoadDistrictMap @0x8234FB98 and
    // BrnWorldModule::LoadDistrictMap @0x827D11D8 for the same file/resource.
    #define KPC_DISTRICT_MAP_BUNDLE_NAME "Districts.dat"
    #define KPC_DISTRICT_MAP_RESOURCE_NAME "Districts"
    const s32         KI_DISTRICT_MAP_EVENT_ID       = 1;
    const s32         KI_DISTRICT_MAP_POOL_ID        = 5;

    // ⭐⭐ [gateui] THE DISTRICT-MAP WORLD RECT -- RECOVERED 2026-08-20, and it was a
    // PLACEHOLDER-ZERO of the KF_DEFAULT_ASPECTRATIO class (shadow campaign): with both vectors
    // zero, WorldMap2D::GetValue samples off-map for EVERY position, every region classifies
    // E_COUNTY_INVALID, the whole Prepare tally stays zero, and both ProcessStuntElement's
    // "county complete" / "all complete" legs and the HUD popup's <total> are garbage.
    //
    // The X360 reads them as two rodata-looking .data vectors that are ZERO IN THE STATIC IMAGE --
    // which is why they are absent from the JSON export set and why the earlier pass FLAGged them.
    // They are MSVC dynamic-initialiser thunks (the standard trap): recovered with headless IDA on
    // a private .i64 copy. The thunk at 0x82C4CDC8 writes unk_82FAE140 and the one at 0x82C4CD88
    // writes unk_82FADED0, each building the vector on the stack from two float constants and a
    // zeroed high half:
    //     0x82C4CD88:  -0x10 = flt_8200D4EC (-4208.0)   -0x0C = flt_8200D4E8 (-3846.0)
    //                  -0x08 = 0 (std r9)               -> stvx to unk_82FADED0
    //     0x82C4CDC8:  -0x10 = flt_8200D4F4 ( 8270.0)   -0x0C = flt_8200D4F0 ( 6101.0)
    //                  -0x08 = 0 (std r9)               -> stvx to unk_82FAE140
    //
    // ⛔ AND THE SCOUT MAP'S ASSIGNMENT OF THE TWO IS BACKWARDS -- the ARGUMENT REGISTERS settle
    // it. WorldMap2D::Construct(const void* lpData, Vector2 lWorldOrigin, Vector2 lWorldSize) takes
    // its FIRST vector parameter in v1 and its second in v2 (PPC VMX arg order). Both call sites
    // agree, byte for byte:
    //     Prepare                        @0x8239CA70  lvx128 v1 <- unk_82FADED0   (== ORIGIN)
    //                                    @0x8239CA64  lvx128 v2 <- unk_82FAE140   (== SIZE)
    //     SendSetUpAllEventStartsMessage @0x82375A78  lvx128 v1 <- unk_82FADED0
    //                                    @0x82375A6C  lvx128 v2 <- unk_82FAE140
    // So unk_82FADED0 is the ORIGIN and unk_82FAE140 is the SIZE, giving Paradise City the world
    // rect x in [-4208, +4062], z in [-3846, +2255] -- an 8270 x 6101 m map, which is the right
    // order of magnitude for the track and is what makes the district grid sample on-map at all.
    // They are K_WORLD_ORIGIN / K_WORLD_SIZE (DWARF BrnSharedConstants.h:60/:61).


}

// ----------------------------------------------------------------------------
// Construct @ 0x82365990
//
// One-time wiring: store the five injected sibling managers (asserting each non-NULL with the
// X360-verbatim member-name strings), zero the working state (the "last latched" element set, the
// jump landing timer, the signature-takedown total, every jump-state bool), default the debug
// force-complete type to E_STUNT_ELEMENT_TYPE_COUNT (== "nothing pending"), set mbAlwaysToJumpCameras
// true, Construct the receiver queue (Clear'd twice -- the X360 emits two back-to-back Clears) and
// register the debug component.
// ----------------------------------------------------------------------------
void StuntManager::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                             TriggerQueryManager*                lpTriggerQueryManager,
                             ModeManager*                        lpModeManager,
                             TrainingManager*                    lpTrainingManager,
                             GameStateModule*                    lpGameStateModule)
{
    // PS3 :60 / :61: Clear() (inlined by ARTIST, 0x823659B8..0x823659E8), then the progression manager.
    Clear();
    mpProgressionManager = lpProgressionManager;

    if (!mpProgressionManager)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mpProgressionManager", CGS_ASSERT_LOCATION(KAC_FILE, 62));
        CgsDev::Assert::EndAssert();
    }

    mpTriggerQueryManager = lpTriggerQueryManager;
    if (!mpTriggerQueryManager)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mpTriggerQueryManager", CGS_ASSERT_LOCATION(KAC_FILE, 65));
        CgsDev::Assert::EndAssert();
    }

    mpModeManager = lpModeManager;
    if (!mpModeManager)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mpModeManager", CGS_ASSERT_LOCATION(KAC_FILE, 68));
        CgsDev::Assert::EndAssert();
    }

    // X360 stores a5 (TrainingManager) @ +1528 and a6 (GameStateModule) @ +1524, asserting in
    // declaration order mpTrainingManager (line 71) then mpGameStateModule (line 74).
    mpTrainingManager = lpTrainingManager;
    if (!mpTrainingManager)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mpTrainingManager", CGS_ASSERT_LOCATION(KAC_FILE, 71));
        CgsDev::Assert::EndAssert();
    }

    mpGameStateModule = lpGameStateModule;
    if (!mpGameStateModule)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("mpGameStateModule", CGS_ASSERT_LOCATION(KAC_FILE, 74));
        CgsDev::Assert::EndAssert();
    }

    // The remaining jump-state bools and working scalars, in the PS3 line order (:76..:84).
    mbAlwaysToJumpCameras = true;           // :76 +1561 (X360 stb 1 @ +1561)
    mbHasPlayerLeftGround = false;          // :77 +1557 (X360 stb 0 @ +1557)
    mbShowJumpNameNextFrame = false;        // :78 +1558 (X360 stb 0 @ +1558)
    mbIsAttemptingJumpForFirstTime = false; // :79 +1559 (X360 stb 0 @ +1559)
    mbNeedToSendJumpFailureMessage = false; // :80 +1560 (X360 stb 0 @ +1560)
    mfJumpLandingTime = 0.0f;               // :82 +1548 (X360 stfs 0.0 @ +1548)
    meDistrictMapLoadStage = E_DISTRICT_MAP_LOAD_REQUEST; // :84 X360 stw 0 @ +936 (the district-map cursor)

    // Init + Clear the receiver queue (the X360 sets the embedded base/capacity/alignment fields then
    // Clears twice). Construct() binds the backing buffer + sizing and Clears once; the second Clear
    // mirrors the duplicated X360 emission.
    mReceiverQueue.Construct();
    mReceiverQueue.Clear();

    // Build + register the in-game stunt debug menu (Register is the DebugComponent base member).
    mStuntManagerDebugComponent.Construct(this);
    mStuntManagerDebugComponent.Register();

    // X360 final store: meDebugCompletedUnlockType = E_STUNT_ELEMENT_TYPE_COUNT (3) @ +864.
    meDebugCompletedUnlockType = E_STUNT_ELEMENT_TYPE_COUNT;
}

// ----------------------------------------------------------------------------
// Clear (DWARF cpp:560; no ARTIST copy: Construct inlines it; OnCrash, PS3 0x23DB74 a tail call here,
// has no ARTIST copy either). The PS3 body (0x23D924, :561..:569) resets the latched element set and
// stores 0 at +0x5E8, the progression manager slot, which Construct overwrites (ARTIST 0x823659B8).
// ----------------------------------------------------------------------------
void StuntManager::Clear()
{
    mpLastStuntOrSmashElement = NULL;                       // :561
    meLastStuntElementType    = E_STUNT_ELEMENT_TYPE_COUNT; // :562
    muLastZoneId              = static_cast<uint16_t>(-1);  // :563
    muLastPropId              = static_cast<uint16_t>(-1);  // :564
    mpLastJumpElement         = NULL;                       // :565
    mbJumpActive              = false;                      // :566
    mbShowJumpNameNextFrame   = false;                      // :567
    mpProgressionManager      = NULL;                       // :569
}

// ----------------------------------------------------------------------------
// Prepare @ 0x8239C9C0
//
// Per-track setup: stream the district map, bind mWorldMap2D over it, then walk the track's generic
// regions to tally the total number of each stunt-element type (and per county).
//
// Returns false while LoadDistrictMap is still streaming (so the caller re-calls next frame); once the
// map is bound it does the one-shot tally and returns true.
//
//   * The compressed-group-id list (laCompressedGroupIds[200]) de-dupes signature-takedown groups
//     (region types 5/7 share a stunt group) -- a stunt may span several trigger regions but counts
//     once. miSignatureTakedownCount tallies the deduped count.
//   * For each generic region: classify its world position to a county (FindTriggersCounty, inlined
//     here as the WorldMap2D::GetValue -> DistrictToCounty sample), then bump the matching counter:
//       region type 5  -> miSignatureTakedownCount (handled by the dedup pass, case 0 below)
//       region type 7  (E_TYPE_JUMP)            -> maiTotalStuntElementCounts[JUMP]      (+ per county)
//       region type 8  (E_TYPE_SMASH)           -> maiTotalStuntElementCounts[SMASH]     (+ per county)
//       region type 12 (E_TYPE_OVERDRIVE_BOOST) -> maiTotalStuntElementCounts[BILLBOARD] (+ per county)
//     FLAG: region type 12 is the billboard-smash kind (its enum spelling is E_TYPE_OVERDRIVE_BOOST,
//     but the Prepare/OnPropHit mapping makes it the BILLBOARD stunt element -- confirmed by the
//     counter index 2 == E_STUNT_ELEMENT_TYPE_BILLBOARD).
// ----------------------------------------------------------------------------
bool StuntManager::Prepare(GameStateModuleIO::OutputBuffer* lpOutput)
{
    // DWARF :106..:115.
    const int32_t KI_MAX_GROUPS = 200;   // 0xC8 @0x8239CC10
    int32_t laCompressedGroupIds[KI_MAX_GROUPS];
    int32_t lnCompressedGroupIdCount = 0;
    int32_t liGenericRegionIndex;
    const BrnTrigger::TriggerData* lpTriggerData;
    const CgsResource::BinaryFileResource* lpBinaryFileResource;
    StuntElementType leStuntElementType;

    if (!LoadDistrictMap(lpOutput))
    {
        return false;   // still streaming the district map
    }

    CGS_ASSERT_AT(mDistrictMapResourceHandle.GetResource() != NULL, "mDistrictMapResourceHandle.GetResource() != NULL", KAC_FILE, 124);
    CGS_ASSERT_AT(mDistrictMapResourceHandle.GetResource()->GetMemoryResource() != NULL,
                  "mDistrictMapResourceHandle.GetResource()->GetMemoryResource() != NULL", KAC_FILE, 125);

    // The district map is a binary file resource; the map's grid is its data (0x8239CA74..0x8239CA80).
    lpBinaryFileResource = static_cast<const CgsResource::BinaryFileResource*>(mDistrictMapResourceHandle.GetResource()->GetMemoryResource());
    mWorldMap2D.Construct(lpBinaryFileResource->GetData(), K_WORLD_ORIGIN, K_WORLD_SIZE);

    lpTriggerData = mpTriggerQueryManager->GetTriggerData();

    for (leStuntElementType = E_STUNT_ELEMENT_TYPE_JUMP; leStuntElementType < E_STUNT_ELEMENT_TYPE_COUNT; leStuntElementType++)
    {
        BrnWorld::ECounty leCounty;   // DWARF :136

        maiTotalStuntElementCounts[leStuntElementType] = 0;
        for (leCounty = static_cast<BrnWorld::ECounty>(0); leCounty < BrnWorld::E_COUNTY_VALID_COUNT; leCounty++)
        {
            maaiTotalStuntElementCountsPerCounty[leStuntElementType][leCounty] = 0;
        }
    }

    miSignatureTakedownCount = 0;

    for (liGenericRegionIndex = 0; liGenericRegionIndex < lpTriggerData->GetGenericRegionCount(); ++liGenericRegionIndex)
    {
        // DWARF :151 / :152.
        const BrnTrigger::GenericRegion* lpGenericRegion = lpTriggerData->GetGenericRegion(liGenericRegionIndex);
        BrnWorld::ECounty leCounty;

        // Several regions can make up one signature takedown or one jump: a group counts once.
        if (lpGenericRegion->GetType() == BrnTrigger::GenericRegion::E_TYPE_SIGNATURE_TAKEDOWN
            || lpGenericRegion->GetType() == BrnTrigger::GenericRegion::E_TYPE_JUMP)
        {
            const CgsID lnGroupId = lpGenericRegion->GetGroupId();   // DWARF :158

            if (lnGroupId != lpGenericRegion->GetId())
            {
                const int32_t lnCompressedGroupId = static_cast<int32_t>(lnGroupId);   // DWARF :163
                int32_t lnGroupIndex;                                                   // DWARF :164

                for (lnGroupIndex = 0; lnGroupIndex < lnCompressedGroupIdCount; ++lnGroupIndex)
                {
                    if (laCompressedGroupIds[lnGroupIndex] == lnCompressedGroupId)
                    {
                        break;
                    }
                }

                if (lnGroupIndex < lnCompressedGroupIdCount)
                {
                    continue;
                }

                CGS_ASSERT_AT(lnCompressedGroupIdCount < KI_MAX_GROUPS, "lnCompressedGroupIdCount < KI_MAX_GROUPS", KAC_FILE, 183);
                laCompressedGroupIds[lnCompressedGroupIdCount++] = lnCompressedGroupId;
            }
        }

        leCounty = FindTriggersCounty(lpGenericRegion);

        switch (lpGenericRegion->GetType())
        {
        case BrnTrigger::GenericRegion::E_TYPE_JUMP:
            if (leCounty != BrnWorld::E_COUNTY_INVALID)
            {
                ++maiTotalStuntElementCounts[E_STUNT_ELEMENT_TYPE_JUMP];
                ++maaiTotalStuntElementCountsPerCounty[E_STUNT_ELEMENT_TYPE_JUMP][leCounty];
            }
            break;

        case BrnTrigger::GenericRegion::E_TYPE_SMASH:
            if (leCounty != BrnWorld::E_COUNTY_INVALID)
            {
                ++maiTotalStuntElementCounts[E_STUNT_ELEMENT_TYPE_SMASH];
                ++maaiTotalStuntElementCountsPerCounty[E_STUNT_ELEMENT_TYPE_SMASH][leCounty];
            }
            break;

        case BrnTrigger::GenericRegion::E_TYPE_OVERDRIVE_BOOST:     // the billboards
            if (leCounty != BrnWorld::E_COUNTY_INVALID)
            {
                ++maiTotalStuntElementCounts[E_STUNT_ELEMENT_TYPE_BILLBOARD];
                ++maaiTotalStuntElementCountsPerCounty[E_STUNT_ELEMENT_TYPE_BILLBOARD][leCounty];
            }
            break;

        case BrnTrigger::GenericRegion::E_TYPE_SIGNATURE_TAKEDOWN:
            ++miSignatureTakedownCount;
            break;
        }
    }

    return true;
}

// ----------------------------------------------------------------------------
// Update @ 0x8239F8D0
//
// Per-frame spine. Drives the "first attempt" / jump-failure HUD message, then -- when the player car
// is active and NOT crashing -- runs the latched-element dispatch:
//   * if a stunt/smash element was latched this frame (StuntElementTriggered), ProcessStuntElement it;
//   * if a jump is in progress (mpLastJumpElement set), advance UpdateJumps;
//   * if the debug menu force-completed a type (meDebugCompletedUnlockType != COUNT), flush it.
// When the player car is inactive or crashing, the latched element + active jump are cleared.
// ----------------------------------------------------------------------------
void StuntManager::Update(GameStateModuleIO::GameActionQueue* lpActionQueue,
                          const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                          f32 lfTimeStep, bool lbIsAGameModeActive)
{
    if (!lpActionQueue)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpActionQueue != NULL", CGS_ASSERT_LOCATION(KAC_FILE, 273));
        CgsDev::Assert::EndAssert();
    }
    if (!lpActiveRaceCarInterface)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpActiveRaceCarInterface != NULL", CGS_ASSERT_LOCATION(KAC_FILE, 274));
        CgsDev::Assert::EndAssert();
    }



    // First-attempt -> failed transition: the X360 tests the player car's "crashing" flag
    // (*(1120*idx + base + 1914), the RaceCarState crash bit). When crashing while a first-time jump
    // attempt was armed, latch the "need to send failure" flag; when no longer crashing, fire the
    // jump-failed HUD message once.
    // No local: DWARF lists only lJumpFailedAction in Update (BrnStuntManager.cpp:291).
    if (lpActiveRaceCarInterface->IsPlayerCarCrashing())
    {
        if (mbIsAttemptingJumpForFirstTime)
        {
            mbIsAttemptingJumpForFirstTime = false;
            mbNeedToSendJumpFailureMessage = true;
        }
    }
    else if (mbNeedToSendJumpFailureMessage)
    {
        // DWARF HUDMessageJumpFailedAction (BrnGameActions.h:4758), empty: X360 id 265, size 1,
        // the record byte never written (ARTIST 0x8239F99C..0x8239F9AC).
        GameStateModuleIO::HUDMessageJumpFailedAction lJumpFailedAction;
        lpActionQueue->AddGameAction(lJumpFailedAction);
        mbNeedToSendJumpFailureMessage = false;
    }

    // No locals: ARTIST tests IsPlayerCarActive before it reads the crash state (0x8239F9FC);
    // DWARF's call order is IsPlayerCarCrashing, IsPlayerCarActive, IsPlayerCarCrashing.
    if (!lpActiveRaceCarInterface->IsPlayerCarActive() || lpActiveRaceCarInterface->IsPlayerCarCrashing())
    {
        // Player inactive / crashing -> drop the latched element + any active jump.
        mpLastStuntOrSmashElement = 0;   // v8[383]
        mpLastJumpElement = 0;           // v8[386]
        mbJumpActive = false;            // +1556
        return;
    }

    // Player active + driving: run the dispatch.
    if (StuntElementTriggered())
    {
        // X360 0x8239FA3C `mr r6, r27` / 0x8239FA40 `li r5, 0` -- four arguments.
        ProcessStuntElement(lpActionQueue, /*lbIsJump*/false, lbIsAGameModeActive);
        mpLastStuntOrSmashElement = 0;   // consume the latched element
    }

    if (mpLastJumpElement)
    {
        UpdateJumps(lpActiveRaceCarInterface, lpActionQueue, lfTimeStep, lbIsAGameModeActive);
    }

    if (meDebugCompletedUnlockType != E_STUNT_ELEMENT_TYPE_COUNT)
    {
        CompleteAllStuntType(meDebugCompletedUnlockType, lpActionQueue);
        meDebugCompletedUnlockType = E_STUNT_ELEMENT_TYPE_COUNT;
    }
}

// ----------------------------------------------------------------------------
// OnPropHit @ 0x8236EE18
//
// A breakable prop (luZoneId/luPropId) was destroyed at lPosition. Scan the currently-armed trigger
// regions; if the prop sits inside a smashable generic region (type 8 == Super Smash, type 12 ==
// Billboard), latch that region as the pending stunt/smash element for this frame.
//
//   For each active trigger index -> resolve its TriggerRegion. Skip non-generic regions
//   (TriggerRegion type != E_TYPE_GENERIC_REGION == 2). For a generic region of type 8 or 12, build a
//   broadphase test: only if the prop is within (half the region's smaller XZ extent) of the region
//   centre do we run the exact BrnMath::IsPointInsideBox test against the region's box transform.
//   On a hit: store muLastZoneId/muLastPropId and latch mpLastStuntOrSmashElement + meLastStuntElementType
//   (SMASH==1 for type 8, BILLBOARD==2 for type 12), then stop.
// ----------------------------------------------------------------------------
void StuntManager::OnPropHit(uint16_t luZoneId, uint16_t luPropId, Vector3 lPosition)
{
    for (s32 liTriggerIndex = 0; ; ++liTriggerIndex)
    {
        // GetLength() reproduces the X360 "Array used before Construct/Clear was called" assert
        // (CgsArray.h) on the active-trigger count word. DWARF :499 liTriggerIndex is an int32_t: ARTIST compares
        // it signed (cmpw @0x8236EEAC).
        if (liTriggerIndex >= static_cast<s32>(mpTriggerQueryManager->GetActiveTriggerCount()))
            break;

        const u16 luTriggerIndex = mpTriggerQueryManager->GetActiveTrigger(liTriggerIndex);
        // DWARF :505. GetRegion is header-inline (BrnTriggerData.h:195 / assert :624): ARTIST inlines it with its single
        // assert at 0x8236EEE4..0x8236EF08 (GetTriggerData then GetRegion, no TriggerData local in DWARF).
        const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerQueryManager->GetTriggerData()->GetRegion(luTriggerIndex);

        // Only generic regions are smashable.
        if (lpTriggerRegion->GetType() != BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
            continue;

        const BrnTrigger::GenericRegion* lpGenericRegion =
            static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion);

        // DWARF :506. Uninitialised: ARTIST reads the stack slot it never wrote (lwz r26, 0x50(r1) @0x8236EE3C) and only the
        // smash and billboard arms assign it (0x8236EF3C / 0x8236EF34).
        StuntElementType leStuntElementType;
        bool lbIsSmashable;
        switch (lpGenericRegion->GetType())
        {
        case BrnTrigger::GenericRegion::E_TYPE_SMASH:            // 8 -> SMASH
            leStuntElementType = E_STUNT_ELEMENT_TYPE_SMASH;
            lbIsSmashable = true;
            break;
        case BrnTrigger::GenericRegion::E_TYPE_OVERDRIVE_BOOST:  // 12 -> BILLBOARD
            leStuntElementType = E_STUNT_ELEMENT_TYPE_BILLBOARD;
            lbIsSmashable = true;
            break;
        default:
            lbIsSmashable = false;
            break;
        }

        if (!lbIsSmashable)
            continue;

        // DWARF :512 names the BoxRegion `lpTriggerRegion` too: it shadows the TriggerRegion above in its own block.
        {
            const BrnTrigger::BoxRegion* lpTriggerRegion = lpGenericRegion->GetBoxRegion();

            // Broadphase: 3D squared distance from the prop to the region box CENTRE vs a squared radius of
            // (0.5 * the LARGEST box dimension). The X360 builds the centre (x,y,z), subtracts the prop pos,
            // sums the squares over all three lanes (vmsum3fp128), and compares against (0.5*maxDim)^2.
            // ARTIST 0x8236EF60..0x8236EFD8: vsubfp(position, prop), vmsum3fp, fsel Max(dimX, Max(dimY, dimZ)) * 0.5f,
            // squared, then vcmpgtfp(radiusSq, distSq) (DWARF :517 lfRadius; call list operator-, MagnitudeSquared, Max, Max, operator<).
            const f32 lfRadius = rw::math::fpu::Max(lpTriggerRegion->GetDimensionX(),
                                                    rw::math::fpu::Max(lpTriggerRegion->GetDimensionY(), lpTriggerRegion->GetDimensionZ())) * 0.5f;   // 0.5f @0x82001DA0 (ARTIST 0x8236EE5C)
            if (!(rw::math::vpu::MagnitudeSquared(lpTriggerRegion->GetPosition() - lPosition) < lfRadius * lfRadius))
                continue;

            // Narrowphase: exact point-in-box test against the region's full box transform.
            // FLAG: BrnMath::IsPointInsideBox + BoxRegion::ComputeTransform are foreign TUs; the X360
            // passes the prop position + the region half-extents (dimensions) as the two SIMD args.
            if (BrnMath::IsPointInsideBox(lPosition, lpTriggerRegion->ComputeTransform(), lpTriggerRegion->GetDimensions()))
            {
                muLastZoneId = luZoneId;   // +1540
                muLastPropId = luPropId;   // +1542

                // ARTIST 0x8236F024..0x8236F04C: a jump element is latched only while no jump is active (+0x614); every
                // other type latches the stunt/smash element. The smash and billboard arms above are the only ones that
                // assign leStuntElementType, so only the else arm is reachable for a smashable region.
                if (leStuntElementType == E_STUNT_ELEMENT_TYPE_JUMP)
                {
                    if (!mbJumpActive)
                    {
                        mpLastJumpElement = lpGenericRegion;           // +1544
                    }
                }
                else
                {
                    // ARTIST stores the type only in this arm (stw r26,0x600 @0x8236F04C); the jump arm leaves it.
                    mpLastStuntOrSmashElement = lpGenericRegion;       // +1532
                    meLastStuntElementType = leStuntElementType;       // +1536
                }
                break;
            }
        }
    }


}

// ----------------------------------------------------------------------------
// UpdateJumps @ 0x8239D460
//
// Advance the active-jump state machine for the pending jump element (mpLastJumpElement). The phases:
//   * Player car gone inactive -> abandon the jump (clear mpLastJumpElement + mbJumpActive).
//   * NOT yet "in the jump" (mbJumpActive == 0):
//       - Look up whether this jump was already completed (ProgressionManager::IsStuntElementDone) and
//         whether the player is fast enough / entered the right way; if too slow (|speed| < 40 mph) or
//         already-done-and-not-always-cameras, drop the jump.
//       - Otherwise post an OnJumpStart action (type 56), arm mbJumpActive, reset the landing timer.
//   * Already in the jump (mbJumpActive):
//       - If the player is back on the ground (the active-race-car index byte) -> the jump completed:
//         clear mbJumpActive, clear mpLastJumpElement.
//       - If "show jump name" is pending -> post a ShowJumpName action (type 57) once.
//   * Landing settle: once all wheels are grounded, accumulate the landing timer; after 0.5s past the
//     "left ground" mark, ProcessStuntElement the jump as completed and clear the active jump.
//
// FLAG: this body walks several FOREIGN structures by raw field (the player RaceCarState's per-wheel
// ground-contact bytes + speed, the ProgressionManager done-set, the region's group/id key, and the
// BoxRegion direction). Those callees/fields are reconstructed by name where a committed accessor
// exists and otherwise FLAGGED; the exact RaceCarState field offsets (per-wheel +0x28 stride 28,
// speed @+0x3CC) are X360-asm-proven but their named accessors are not all committed.
// ----------------------------------------------------------------------------
void StuntManager::UpdateJumps(const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                               GameStateModuleIO::GameActionQueue* lpActionQueue,
                               f32 lfTimeStep, bool lbIsAGameModeActive)
{
    // DWARF :802 / :803.
    s32 liWheelIndex;
    bool lbPlayerInAir;

    CGS_ASSERT_AT(mpLastJumpElement != NULL, "mpLastJumpElement != NULL", KAC_FILE, 820);
    CGS_ASSERT_AT(lpActiveRaceCarInterface->IsPlayerCarActive(), "How the hell did the player do a jump whilst inactive?", KAC_FILE, 822);

    // A crash abandons the jump.
    if (lpActiveRaceCarInterface->IsPlayerCarCrashing())
    {
        ClearActiveJump();
        return;
    }

    if (!mbJumpActive)
    {
        const bool lbHasBeenDoneBefore =   // DWARF :819
            mpProgressionManager->IsStuntElementDone(E_STUNT_ELEMENT_TYPE_JUMP, mpLastJumpElement->GetGroupId());

        // Too slow, or done before without the jump cameras asked for: no jump.
        if (rw::math::vpu::Abs<f32>(lpActiveRaceCarInterface->GetPlayerRaceCarState()->mfSpeedMPH) < 40.0f /* 0x82004D0C */
            || (lbHasBeenDoneBefore && !mbAlwaysToJumpCameras))
        {
            mpLastJumpElement = NULL;
            return;
        }

        // DWARF :832..:836. The player's direction is the way the car moves (+0x330, 0x8239D618), not the way it faces.
        Vector3 lPlayerDir;
        Vector3 lTriggerDir;
        f32 lfDot;
        bool lbEnteredJumpForwards;

        lPlayerDir  = lpActiveRaceCarInterface->GetPlayerRaceCarState()->mLinearVelocity;
        lTriggerDir = mpLastJumpElement->GetBoxRegion()->ComputeDirection();
        lfDot       = rw::math::vpu::Dot(lPlayerDir, lTriggerDir);
        lbEnteredJumpForwards = (lfDot >= 0.0f);

        if (mpLastJumpElement->IsOneWay() && !lbEnteredJumpForwards)
        {
            mpLastJumpElement = NULL;
            return;
        }

        if (!lbIsAGameModeActive)
        {
            GameStateModuleIO::OnJumpStartAction lJumpStartAction;   // DWARF :852

            lJumpStartAction.mID               = mpLastJumpElement->GetGroupId();
            lJumpStartAction.mbFirstTimeJumped = !lbHasBeenDoneBefore;
            if (lbEnteredJumpForwards)
            {
                lJumpStartAction.meStuntCameraType = mpLastJumpElement->GetCameraType1();
                lJumpStartAction.miCameraShot      = mpLastJumpElement->GetCameraCut1();
            }
            else
            {
                lJumpStartAction.meStuntCameraType = mpLastJumpElement->GetCameraType2();
                lJumpStartAction.miCameraShot      = mpLastJumpElement->GetCameraCut2();
            }
            lpActionQueue->AddGameAction(lJumpStartAction);

            mbShowJumpNameNextFrame        = true;
            mbIsAttemptingJumpForFirstTime = !lbHasBeenDoneBefore;
        }

        mfJumpLandingTime     = 0.0f;
        mbJumpActive          = true;
        mbHasPlayerLeftGround = false;
    }
    else if (mbShowJumpNameNextFrame)
    {
        GameStateModuleIO::ShowJumpNameAction lShowJumpNameAction;   // DWARF :889

        lShowJumpNameAction.mJumpID = mpLastJumpElement->GetGroupId();
        lpActionQueue->AddGameAction(lShowJumpNameAction);

        mbShowJumpNameNextFrame = false;
    }

    // In the air means no wheel on the ground.
    lbPlayerInAir = true;
    for (liWheelIndex = 0; liWheelIndex < 4; ++liWheelIndex)
    {
        if (lpActiveRaceCarInterface->GetPlayerRaceCarState()->maWheels[liWheelIndex].mRoadContact.mbIsOnGround)
        {
            lbPlayerInAir = false;
        }
    }

    if (!lbPlayerInAir)
    {
        mfJumpLandingTime = lfTimeStep + mfJumpLandingTime;

        if (mbHasPlayerLeftGround && mfJumpLandingTime > 0.5f)
        {
            ProcessStuntElement(lpActionQueue, true, lbIsAGameModeActive);
            ClearActiveJump();
            mbIsAttemptingJumpForFirstTime = false;
        }
    }
    else
    {
        mfJumpLandingTime     = 0.0f;
        mbHasPlayerLeftGround = true;
    }
}

// ----------------------------------------------------------------------------
// StuntElementTriggered @ 0x82358BE0
//
// Predicate: has a stunt/smash element been latched this frame? Returns false when none is latched
// (mpLastStuntOrSmashElement == NULL); otherwise asserts the latched type is a real stunt type (not
// COUNT, not JUMP -- jumps go through the jump state machine, not this path) and returns true.
// ----------------------------------------------------------------------------
bool StuntManager::StuntElementTriggered()
{
    if (!mpLastStuntOrSmashElement)
        return false;

    if (meLastStuntElementType == E_STUNT_ELEMENT_TYPE_COUNT)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("meLastStuntElementType != E_STUNT_ELEMENT_TYPE_COUNT", CGS_ASSERT_LOCATION(KAC_FILE, 591));
        CgsDev::Assert::EndAssert();
    }
    if (meLastStuntElementType == E_STUNT_ELEMENT_TYPE_JUMP)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("meLastStuntElementType != E_STUNT_ELEMENT_TYPE_JUMP", CGS_ASSERT_LOCATION(KAC_FILE, 592));
        CgsDev::Assert::EndAssert();
    }

    return true;
}

// ----------------------------------------------------------------------------
// CheckForTrophyUnlocks @ 0x82399390
//
// Called when a stunt-element-complete action is posted. When the action's current count has reached
// its total (all of that type collected), fire the matching trophy unlock + the special-car unlock
// check on the ProgressionManager. The trophy id is selected from the element type:
//   JUMP (0)      -> trophy 2
//   SMASH (1)     -> trophy 3
//   BILLBOARD (2) -> trophy 1
//   >= 3          -> assert "I dont know what this stunt type is!..." (a new type was added)
// ----------------------------------------------------------------------------
void StuntManager::CheckForTrophyUnlocks(GameStateModuleIO::OnStuntElementCompleteAction* lpOnStuntElementAction)
{
    GameStateModuleIO::OnStuntElementCompleteAction* lpAction = lpOnStuntElementAction;

    if (lpAction->miCurrentCount > lpAction->miTotalCount)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "lpOnStuntElementAction->miCurrentCount <= lpOnStuntElementAction->miTotalCount", CGS_ASSERT_LOCATION(KAC_FILE, 769));
        CgsDev::Assert::EndAssert();
    }

    if (lpAction->miCurrentCount == lpAction->miTotalCount)
    {
        // FLAG: the trophy ids (2/3/1) are the X360 li-immediates; the trophy-id enumerator names are
        // not recovered.
        s32 liTrophyId;
        switch (static_cast<u32>(lpAction->meStuntElementType))
        {
        case E_STUNT_ELEMENT_TYPE_JUMP:
            liTrophyId = 2;
            break;
        case E_STUNT_ELEMENT_TYPE_SMASH:
            liTrophyId = 3;
            break;
        case E_STUNT_ELEMENT_TYPE_BILLBOARD:
            liTrophyId = 1;
            break;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "I dont know what this stunt type is! Someone has added a new one without thinking about the trophies! What scum!\n",
                CGS_ASSERT_LOCATION(KAC_FILE, 795));
            CgsDev::Assert::EndAssert();
            mpProgressionManager->CheckForSpecialCarUnlocks();
            return;
        }

        // The console's two calls, in the console's order. X360 0x82399440..0x8239944C:
        //     lwz r3, 0x5E8(r29) ; bl OnTrophyUnlock            (r3 = mpProgressionManager,
        //                                                        r4 = the trophy id above)
        //     lwz r3, 0x5E8(r29) ; bl CheckForSpecialCarUnlocks (this only -- no argument)
        // mpProgressionManager is the +0x5E8 member the asm reloads before each branch.
        //
        // ⭐ UN-PARKED 2026-09-07. The 2026-08-20 park here claimed neither symbol had a body
        // anywhere in b5-decomp/src (a hard LNK2019). Both do now, and so does everything they
        // reach: ProgressionManager::OnTrophyUnlock (BrnProgressionManager_Unlocks.cpp:206) and
        // its UnlockCarFromTrophy (:77), ProgressionManager::CheckForSpecialCarUnlocks
        // (BrnProgressionManager_Completion.cpp:405) and its ComputeCompletionPercentage (:254)
        // + UnlockSpecialCars (BrnProgressionManager_Unlocks.cpp:123). Both partfiles are
        // mounted in tools/build/build_game_exe.bat.
        mpProgressionManager->OnTrophyUnlock(liTrophyId);        // X360 0x82389740
        mpProgressionManager->CheckForSpecialCarUnlocks();       // X360 0x82396058

    }
}

// ----------------------------------------------------------------------------
// LoadDistrictMap @ 0x82399458
//
// District-map streaming state machine. Drives meDistrictMapLoadStage through:
//   E_DISTRICT_MAP_LOAD_REQUEST(0)     -> queue a LoadBundle("Districts.dat") request, advance to (1)
//   E_DISTRICT_MAP_LOAD_RESPONSE(1)    -> wait until the receiver queue has the response, advance to (2)
//   E_DISTRICT_MAP_ACQUIRE_REQUEST(2)  -> queue an AcquireResource(hash("Districts")) request, -> (3)
//   E_DISTRICT_MAP_ACQUIRE_RESPONSE(3) -> on response, bind mDistrictMapResourceHandle from the event
//                                         payload, advance to (4)
//   E_DISTRICT_MAP_DONE(4)             -> return true (map ready)
// Returns false until E_DISTRICT_MAP_DONE so Prepare re-polls each frame.
// ----------------------------------------------------------------------------
bool StuntManager::LoadDistrictMap(GameStateModuleIO::OutputBuffer* lpOutput)
{
    if (!lpOutput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutput", CGS_ASSERT_LOCATION(KAC_FILE, 960));
        CgsDev::Assert::EndAssert();
    }

    switch (meDistrictMapLoadStage)
    {
        case E_DISTRICT_MAP_LOAD_REQUEST:
        {
            // ⭐ [gateui] REAL (2026-08-20; was an inert deferral). Console order @0x82399458 case 0,
            // store for store: Clear the receiver queue FIRST, then LoadBundle. The four literals are
            // the console's own (`aDistrictsDat`, event id 1, pool 5 == the GameData pool, hdCache 0);
            // the request goes through the SAME committed builder GameStateModule::Prepare stage 4 has
            // been driving since 2026-08-11 (BrnGameStateModule.cpp, E_PREPARESTAGE_STUNT_MANAGER),
            // which is what this machine now REPLACES -- see the stage body there.
            //
            mReceiverQueue.Clear();
            lpOutput->GetResourceRequestInterface()->LoadBundle(
                &mReceiverQueue, KI_DISTRICT_MAP_EVENT_ID, KI_DISTRICT_MAP_POOL_ID,
                KPC_DISTRICT_MAP_BUNDLE_NAME, /*lbUseHDCache*/ false);
            meDistrictMapLoadStage = E_DISTRICT_MAP_LOAD_RESPONSE;
            return false;   // the console returns 0 here too
        }

        case E_DISTRICT_MAP_LOAD_RESPONSE:
        {
            if (mReceiverQueue.GetCount() <= 0)
                break;
            meDistrictMapLoadStage = E_DISTRICT_MAP_ACQUIRE_REQUEST;
            break;
        }

        case E_DISTRICT_MAP_ACQUIRE_REQUEST:
        {
            // ⭐ [gateui] REAL (2026-08-20). The X360 INLINES the acquire builder here -- it writes the
            // 24-byte record { mpUser = &mReceiverQueue, miEventId = 1, miPoolId = 5,
            // mResourceId = HashString("Districts") } and AddEvents it as type 4 onto the request
            // interface's <3072,16> queue. Issued here through the de-inlined committed builder
            // (RequestInterface<3072>::AcquireResource), which is the identical request.
            //
            // ⚠️ THE `| 0x500000000LL` IN THE PSEUDOCODE IS A HEX-RAYS STORE-FUSION ARTIFACT, not a
            // tag: the decompiler folded the separate `li r10,5 / stw miPoolId` store into the `std`
            // of the hash. HashString @0x828D84A8 ends `clrldi r3,r3,32`, so the id's high dword is
            // ZERO; a tagged id matches nothing in Pool::FindResource and the pool replies with a
            // both-null handle. This is the SAME defect that printed
            // `[StreetManager] district map: handle=0` until 2026-08-11 -- see the long note at
            // StreetManager::LoadDistrictMap (BrnGameStateStreetManager_wB_01.cpp), which is the
            // working template this leg is copied from. Do not re-introduce the tag.
            mReceiverQueue.Clear();
            lpOutput->GetResourceRequestInterface()->AcquireResource(
                &mReceiverQueue, KI_DISTRICT_MAP_EVENT_ID, KI_DISTRICT_MAP_POOL_ID,
                KPC_DISTRICT_MAP_RESOURCE_NAME);
            meDistrictMapLoadStage = E_DISTRICT_MAP_ACQUIRE_RESPONSE;
            return false;
        }

        case E_DISTRICT_MAP_ACQUIRE_RESPONSE:
        {
            if (mReceiverQueue.GetCount() <= 0)
                break;

            // ⭐ [gateui] REAL (2026-08-20). The console inlines GetFirstEvent -- its
            // `v7 = (a1[237] <= 0) ? 0 : a1[238] + a1[235] + 8` is exactly the receiver queue's
            // buffer base + first-event offset + the 8-byte event header, i.e. the payload pointer --
            // and then reads the pair at payload +24:
            //     a1[232] = *(v7+24);   a1[233] = *(v7+28);
            // 232*4 == 0x3A0 == mDistrictMapResourceHandle.mpResourceMemory, 233*4 == 0x3A4 ==
            // .mpSourceEntry. That record at payload +0x18 IS the AcquireResourceResponse's
            // {mpResourceMemory, mpSourceEntry} pair (PoolModule::DoAcquireResourceRequest
            // @0x828FCD48 builds it), so it is read BY MEMBER and NEVER at the console's literal
            // +0x18/+0x1C -- the host handle is 16 bytes where the console's is 8, and every literal
            // past it shifts. Same idiom as StreetManager::LoadDistrictMap and
            // TriggerQueryManager::Prepare's acquire leg.
            // ARTIST advances the stage at 0x823995B4 before getting the first event.
            meDistrictMapLoadStage = E_DISTRICT_MAP_DONE;
            const CgsModule::Event* lpEvent = 0;
            s32                     liSize  = 0;
            mReceiverQueue.GetFirstEvent(&lpEvent, &liSize);

            const CgsResource::Events::AcquireResourceResponse* lpResponse =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            mDistrictMapResourceHandle = lpResponse->GetHandle();
            return false;
        }

        case E_DISTRICT_MAP_DONE:
            return true;

        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Unknown meDistrictMapLoadStage", CGS_ASSERT_LOCATION(KAC_FILE, 1030));
            CgsDev::Assert::EndAssert();
            return false;
    }
    return false;
}

// ----------------------------------------------------------------------------
// LatchJumpElement  (de-inlined TriggerQueryManager::ProcessPlayerTriggers case 7 @ 0x8239C1F8)
//
// The player entered a jump trigger region. Latch it as the pending jump element -- but only if no jump
// is already active (so a second jump region entered mid-jump does not clobber the in-progress one).
// ----------------------------------------------------------------------------
void StuntManager::LatchJumpElement(const BrnTrigger::GenericRegion* lpRegion)
{
    if (!mbJumpActive)
    {
        mpLastJumpElement = lpRegion;

    }
}

// ----------------------------------------------------------------------------
// FindTriggersCounty @ 0x8236B310  (kept; previously bodied)
//
// Map a trigger's box centre to its owning county via the 2D district map: sample mWorldMap2D at the
// region's XZ position, convert the resulting district id to its county. An off-map sample (255) yields
// E_COUNTY_INVALID (== 5).
// ----------------------------------------------------------------------------
BrnWorld::ECounty StuntManager::FindTriggersCounty(const BrnTrigger::GenericRegion* lpRegion)
{
    // DWARF BrnStuntManager.h:307 / :308 locals `WorldRegion lWorldRegion`, `uint8_t lValue`; the lookup
    // goes through WorldMap2D::GetValue(Vector3) (CgsWorldMap2D.h:43), which projects X, Z itself
    // (ARTIST's vperm with the 0x82CDA450 mask over the three floats loaded from the region). STILL 89.2:
    // ARTIST's frame is 0x70, the XDK homes the by-value Vector3 in a second slot (0x60) where ARTIST
    // stores it back over the temporary's own (0x50).
    BrnWorld::WorldRegion lWorldRegion;
    const uint8_t lValue = mWorldMap2D.GetValue(lpRegion->GetBoxRegion()->GetPosition());
    if (lValue != CgsWorld::KU_INVALID_WORLD_MAP_VALUE)   // 255 -> off-map
    {
        lWorldRegion.Construct(static_cast<BrnWorld::EDistrict>(lValue));
        return lWorldRegion.GetCounty();
    }

    return BrnWorld::E_COUNTY_INVALID;   // == E_COUNTY_VALID_COUNT == 5
}

// f32 KF_MIN_JUMP_SPEED_MPH (DWARF :156). The X360 take-off speed gate is |speed| < 40 mph (see
// UpdateJumps), so the published constant is 40.0 mph.
// FLAG: value 40.0f inferred from the UpdateJumps comparison immediate (flt_82004D0C); the rodata
// symbol's exact stored value is not in the exports.
const f32 StuntManager::KF_MIN_JUMP_SPEED_MPH = 40.0f;

}

// FOLDED FROM StuntManager_gUI_00.cpp
// b5-decomp/src/GameSource/GameState/Offences/StuntManager_gUI_00.cpp
//
// Partfile of the BrnGameState::StuntManager TU (owning header
// GameSource/GameState/Offences/BrnStuntManager.h; the spine lives in BrnStuntManager.cpp).
//
// ONE FUNCTION: StuntManager::ProcessStuntElement @ X360 0x8239CDB0 (449 instructions).
//
// WHY IT IS THE KEYSTONE OF THE gateui WAVE. This is the ONLY producer in the image of game
// action 58 (E_ACTION_ON_STUNT_ELEMENT_COMPLETE), and action 58 is what
// BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0 case 58 turns into Gui event 217
// (GuiEventStuntInfo) / 218 (GuiEventBoostBarStuntInfo), which HudMessageAnalyzer::HandleStuntInfo
// @0x8251F650 renders as the "Billboard Smashed 12/45" HUD popup. Nothing else on the smash /
// billboard path reaches the HUD.
//
// Its two callers are both in BrnStuntManager.cpp:
//   StuntManager::Update      @0x8239F8D0 -- ProcessStuntElement(queue, /*lbIsJump*/false, active)
//                                            after StuntElementTriggered() reports a latch
//   StuntManager::UpdateJumps @0x8239D460 -- ProcessStuntElement(queue, /*lbIsJump*/true,  active)
//                                            0.5 s after the player lands
//
// SIGNATURE: FOUR parameters -- the committed declaration's, and the DWARF's
// (`void ProcessStuntElement(OutputBuffer::GameActionQueue*, bool, bool)`, dwarfdump
// GameSource/GameState/Offences/BrnStuntManager.h:355). A round-1 banner here claimed three, off
// the CALLEE prologue; that reasoning was wrong (see the long correction at the declaration in
// BrnStuntManager.h -- both console call sites materialise r6 immediately before the branch).
// The callee genuinely ignores the trailing bool; this body does too, explicitly.
#include "GameSource/GameState/Offences/BrnStuntManager.h"

#include <cstring>                                          // std::memset (the action-58 record)

#include "GameShared/GameClasses/Core/CgsAssert.h"          // CgsDev::Assert::Begin/Fire/EndAssert (verbatim X360 strings)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<13312,16>::AddEvent

#include "GameSource/GameState/BrnGameActions.h"            // WorldStuntAction / OnStuntElementCompleteAction / the three siblings
#include "GameSource/GameState/BrnGameStateModule.h"        // GameStateModule::GetDeveloperChallengeManager
#include "GameSource/GameState/DeveloperChallengeManager/BrnDeveloperChallengeManager.h" // OnCollectStunt
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                 // ModeManager::GetScoringSystem / GetCurrentGameMode(Type)
#include "GameSource/GameState/ModeManager/GameModes/BrnGameMode.h"          // GameMode::IsOnline
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"       // ScoringSystem::DealWithStunt
#include "GameSource/GameState/Progression/BrnProgressionManager.h"          // ProgressionManager (profile / counts / unlocks)
#include "GameSource/GameState/Progression/BrnProfile.h"                     // Profile::AddStuntElement / RecordPropHit / ...
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"         // the stunt-element tutorial tips
#include "SharedClasses/Progression/BrnTrainingTypes.h"                      // BrnProgression::ETrainingType
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // OnCollectStunt / OnCollectAllStunts

#include "SharedClasses/Trigger/BrnGenericRegion.h"         // BrnTrigger::GenericRegion::GetGroupId / GetId
#include "SharedClasses/World/BrnWorldRegion.h"             // BrnWorld::ECounty

namespace BrnGameState
{

namespace
{
    // Verbatim X360-baked source path for this TU's asserts (identical to BrnStuntManager.cpp's).



    // (invented queue cast retired: GameStateModuleIO::GameActionQueue is DWARF BaseGameActionQueue<13312>)



    // Source path baked into the inlined TrainingManager::GetProfile assert (the tip arm).
    #define KAC_TRAINING_MANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TrainingManager/BrnTrainingManager.cpp"

    // The 5.0 s gap a new training tip waits after the last one finished (the value
    // BrnDriveThruManager.cpp and GameStateModule_gRR_00.cpp name the same way).
    // KF_TRAINING_TIP_SETTLE_TIME retired: ARTIST loads the shared literal-pool 5.0 (0x8200426C, read by 112 functions), a literal at the use.

}

// ----------------------------------------------------------------------------
// ProcessStuntElement @ 0x8239CDB0
//
// One collectible stunt element (Super Jump / Super Smash / Billboard) has just been COMPLETED.
// Post the five game actions the rest of the game listens for, and run the progression fan-out.
//
// Body order, statement for statement off the X360:
//   1. Pick the element + type from the right latch: lbIsJump -> mpLastJumpElement (+0x608) with
//      the type FORCED to JUMP(0); otherwise mpLastStuntOrSmashElement (+0x5FC) with
//      meLastStuntElementType (+0x600). The jump arm asserts the latch is non-null (line 618).
//   2. The element KEY is `region->GetGroupId()`, or `region->GetId()` when the group id is zero
//      -- sign-extended to 64 bits (`extsw r11`). Every one of this body's SEVEN key reads
//      recomputes it the same way; recomputed once here.
//   3. POST ACTION 127 (E_ACTION_WORLD_STUNT_PERFORMED, 16 bytes) { key@+0, type@+8 }.
//   4. ScoringSystem::DealWithStunt(type, key, isOnline) -- asserting mpModeManager (636) and
//      its scoring system (637). `isOnline` is the CURRENT GameMode's mbIsOnline, or false when
//      no mode is running (`v10 = mpCurrentGameMode; v11 = v10 ? v10->mbIsOnline : 0`).
//   5. The training-tip arm, keyed on the type (SUPER_JUMP / SMASH / BILLBOARD tutorial tips).
//   6. ModeManager::HandleWorldStunt(type, key) -> the freeburn-challenge billboard skill.
//   7. When this was NOT a jump: Profile::RecordPropHit(muLastZoneId, muLastPropId).
//   8. lbAlreadyDone = the key is already in the player's completed-set FOR THIS TYPE
//      (Set<s64,512>::Find over mpProgressionManager + 4104*type + 30568).
//   9. POST ACTION 61 (E_ACTION_STUNT_ELEMENT_BOOST, 4 bytes) { type } when
//      `!lbAlreadyDone || type == BILLBOARD` -- billboards re-award boost every time.
//  10. County-classify the element (FindTriggersCounty) and tell the DeveloperChallengeManager
//      (asserting mpGameStateModule (694) + its challenge manager (695)).
//  11. Everything below is inside `if (!lbAlreadyDone)` -- the FIRST-completion block:
//        Profile::AddStuntElement(type, key, county)   (asserts mpProgressionManager, 706)
//        AchievementManagerBase::OnCollectStunt(type)  (asserts the achievement manager, 710)
//        ProgressionManager::CheckForSpecialCarUnlocks() + SendGameCompletionResults(queue)
//        build the 24-byte OnStuntElementCompleteAction { key, type, current, total, gameMode },
//        CheckForTrophyUnlocks(&it), then POST ACTION 58.
//        if (per-county count >= per-county total) POST ACTION 59 { type, county } (8 bytes).
//        if (total count >= type total)            POST ACTION 60 { type } (4 bytes)
//                                                  + AchievementManagerBase::OnCollectAllStunts.
// ----------------------------------------------------------------------------
void StuntManager::ProcessStuntElement(GameStateModuleIO::GameActionQueue* lpActionQueue,
                                       bool lbIsJump,
                                       bool lbIsAGameModeActive)
{
    // DWARF :607..:611, :627. Neither PS3 nor ARTIST reads lbIsAGameModeActive.
    GameStateModuleIO::OnStuntElementCompleteAction lOnStuntElementAction;
    const BrnTrigger::GenericRegion* lpStuntElement;
    StuntElementType leElementType;
    BrnWorld::ECounty leCounty;
    bool lbHasBeenDoneBefore;

    if (lbIsJump)
    {
        CGS_ASSERT_AT(mpLastJumpElement != NULL, "mpLastJumpElement != NULL", KAC_FILE, 618);
        lpStuntElement = mpLastJumpElement;
        leElementType  = E_STUNT_ELEMENT_TYPE_JUMP;
    }
    else
    {
        lpStuntElement = mpLastStuntOrSmashElement;
        leElementType  = meLastStuntElementType;
    }

    GameStateModuleIO::WorldStuntAction lStuntAction;
    lStuntAction.meStuntElementType = leElementType;
    lStuntAction.mId                = lpStuntElement->GetGroupId();
    lpActionQueue->AddGameAction(lStuntAction);

    // X360 only: the stunt scorer (0x8239CE44..0x8239CEC0).
    CGS_ASSERT_AT(mpModeManager, "mpModeManager", KAC_FILE, 636);
    CGS_ASSERT_AT(mpModeManager->GetScoringSystem(), "mpModeManager->GetScoringSystem()", KAC_FILE, 637);
    mpModeManager->GetScoringSystem()->DealWithStunt(lStuntAction.meStuntElementType, lStuntAction.mId, mpModeManager->IsOnlineGameMode());

    switch (leElementType)
    {
    case E_STUNT_ELEMENT_TYPE_BILLBOARD:
        mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_BILLBOARD);
        break;

    case E_STUNT_ELEMENT_TYPE_SMASH:
        mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_SMASH);
        break;

    case E_STUNT_ELEMENT_TYPE_JUMP:
        mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_SUPER_JUMP);
        break;

    default:
        CGS_ASSERT_AT(leElementType != E_STUNT_ELEMENT_TYPE_COUNT, "leElementType != E_STUNT_ELEMENT_TYPE_COUNT", KAC_FILE, 665);
        break;
    }

    CGS_ASSERT_AT(mpModeManager, "mpModeManager", KAC_FILE, 671);
    mpModeManager->HandleWorldStunt(leElementType, lpStuntElement->GetGroupId());

    if (!lbIsJump)
    {
        mpProgressionManager->OnPropHit(muLastZoneId, muLastPropId);
    }

    lbHasBeenDoneBefore = mpProgressionManager->IsStuntElementDone(leElementType, lpStuntElement->GetGroupId());

    // Billboards give their boost every time; jumps and smashes only the first time.
    if (!lbHasBeenDoneBefore || leElementType == E_STUNT_ELEMENT_TYPE_BILLBOARD)
    {
        GameStateModuleIO::StuntElementBoostAction lStuntBoostAction;   // DWARF :675

        lStuntBoostAction.meStuntElementType = leElementType;
        lpActionQueue->AddGameAction(lStuntBoostAction);
    }

    leCounty = FindTriggersCounty(lpStuntElement);

    // X360 only: the developer challenges count every stunt element, new or not (0x8239D1C4..0x8239D240).
    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", KAC_FILE, 694);
    CGS_ASSERT_AT(mpGameStateModule->GetDeveloperChallengeManager(), "mpGameStateModule->GetDeveloperChallengeManager()", KAC_FILE, 695);
    mpGameStateModule->GetDeveloperChallengeManager()->OnCollectStunt(leElementType, lpStuntElement->GetGroupId());

    if (!lbHasBeenDoneBefore)
    {
        CGS_ASSERT_AT(mpProgressionManager, "mpProgressionManager", KAC_FILE, 706);
        mpProgressionManager->AddStuntElement(leElementType, lpStuntElement->GetGroupId(), leCounty);

        CGS_ASSERT_AT(mpProgressionManager->GetAchievementManager(), "mpProgressionManager->GetAchievementManager()", KAC_FILE, 710);
        mpProgressionManager->GetAchievementManager()->OnCollectStunt(leElementType);

        mpProgressionManager->CheckForSpecialCarUnlocks();
        mpProgressionManager->SendGameCompletionResults(lpActionQueue);

        lOnStuntElementAction.mID                = lpStuntElement->GetGroupId();
        lOnStuntElementAction.meStuntElementType = leElementType;
        lOnStuntElementAction.miCurrentCount     = mpProgressionManager->GetCollectedStuntElementCount(leElementType);
        lOnStuntElementAction.miTotalCount       = maiTotalStuntElementCounts[leElementType];
        lOnStuntElementAction.meCurrentGameMode  = mpModeManager->GetCurrentGameModeType();
        CheckForTrophyUnlocks(&lOnStuntElementAction);
        lpActionQueue->AddGameAction(lOnStuntElementAction);

        if (mpProgressionManager->GetStuntElementCountByCounty(leElementType, leCounty)
            >= maaiTotalStuntElementCountsPerCounty[leElementType][leCounty])
        {
            GameStateModuleIO::OnStuntElementCompleteForCountyAction lAllStuntsForCountyAction;   // DWARF :719

            lAllStuntsForCountyAction.meCounty           = leCounty;
            lAllStuntsForCountyAction.meStuntElementType = leElementType;
            lpActionQueue->AddGameAction(lAllStuntsForCountyAction);
        }

        if (mpProgressionManager->GetCollectedStuntElementCount(leElementType) >= maiTotalStuntElementCounts[leElementType])
        {
            GameStateModuleIO::OnStuntElementCompleteByTypeAction lAllStuntsOfTypeAction;   // DWARF :731

            lAllStuntsOfTypeAction.meStuntElementType = leElementType;
            lpActionQueue->AddGameAction(lAllStuntsOfTypeAction);

            mpProgressionManager->GetAchievementManager()->OnCollectAllStunts(leElementType);
        }
    }
}

}

// FOLDED FROM StuntManager_gUI_01.cpp
// b5-decomp/src/GameSource/GameState/Offences/StuntManager_gUI_01.cpp
//
// Partfile of the BrnGameState::StuntManager TU (owning header
// GameSource/GameState/Offences/BrnStuntManager.h).
//
// ONE FUNCTION: StuntManager::CompleteAllStuntType @ X360 0x82399210.
//
// WHY IT IS HERE (it is not a gameplay path): StuntManager::Update calls it whenever the debug
// menu latched meDebugCompletedUnlockType (BrnStuntManager.cpp :: Update), so mounting
// BrnStuntManager.cpp WITHOUT this body is an LNK2019 on an already-mounted call site. It was
// the first of the measured UNDEF externals in the round-1 verify pass.
//
// WHAT IT DOES: the debug "collect every jump / smash / billboard" cheat. It walks the track's
// whole generic-region table, adds every region of the matching kind to the player's profile
// (county-classified), then posts game action 60 (E_ACTION_ON_STUNT_ELEMENT_COMPLETE_BY_TYPE) and
// runs the same achievement / trophy / special-car / completion-results fan-out one real
// completion would. It deliberately does NOT post actions 127 / 61 / 58 / 59 -- so it is not a
// second producer of the HUD popup this wave proves.
#include "GameSource/GameState/Offences/BrnStuntManager.h"


#include "GameShared/GameClasses/Core/CgsAssert.h"          // CgsDev::Assert::Begin/Fire/EndAssert (verbatim X360 strings)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"   // CgsModule::VariableEventQueue<13312,16>::AddEvent

#include "GameSource/GameState/BrnGameActions.h"            // OnStuntElementCompleteByTypeAction / E_ACTION_..._BY_TYPE
#include "GameSource/GameState/Progression/BrnProgressionManager.h" // GetProfile / GetAchievementManager / OnTrophyUnlock / ...
#include "GameSource/GameState/Progression/BrnProfile.h"             // Profile::AddStuntElement
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // OnCollectAllStunts
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"            // GetTriggerData

#include "SharedClasses/Trigger/BrnGenericRegion.h"         // BrnTrigger::GenericRegion / Type
#include "SharedClasses/Trigger/BrnTriggerData.h"           // TriggerData::GetGenericRegion / GetGenericRegionCount
#include "SharedClasses/World/BrnWorldRegion.h"             // BrnWorld::ECounty

namespace BrnGameState
{

namespace
{
    // Verbatim X360-baked source path for this TU's asserts (identical to BrnStuntManager.cpp's).



    // (invented queue cast retired: GameStateModuleIO::GameActionQueue is DWARF BaseGameActionQueue<13312>)


}

// ----------------------------------------------------------------------------
// CompleteAllStuntType @ 0x82399210
//
// Console body, statement for statement:
//   1. Map the StuntElementType to (a) the GENERIC-REGION kind that carries it and (b) the trophy
//      id its completion unlocks. The X360 immediates:
//        JUMP(0)      -> region kind 7  (E_TYPE_JUMP),            trophy 2
//        SMASH(1)     -> region kind 8  (E_TYPE_SMASH),           trophy 3
//        BILLBOARD(2) -> region kind 12 (E_TYPE_OVERDRIVE_BOOST), trophy 1
//      type >= COUNT asserts "Unknown stunt type." (line 427) and RETURNS -- the console's
//      `goto LABEL_5` jumps over the whole rest of the body.
//      (The 2/3/1 trophy mapping is the same one CheckForTrophyUnlocks uses; the enumerator NAMES
//       are still unrecovered -- the X360 passes raw li immediates. Same FLAG as there.)
//   2. Walk every generic region of the track (`Memor+68` == TriggerData::mpGenericRegions,
//      `Memor+72` == miGenericRegionCount, stride 56 == sizeof(GenericRegion) -- reached here by
//      the named accessors, which are the same pair Prepare's census uses). County-classify EVERY
//      region (FindTriggersCounty runs before the kind test on the console -- kept), and for the
//      matching kind add its element key (group id, or its own id when the group id is 0) to the
//      profile.
//   3. Post action 60 { type } (4 bytes), then OnCollectAllStunts / OnTrophyUnlock /
//      CheckForSpecialCarUnlocks / SendGameCompletionResults.
// ----------------------------------------------------------------------------
void StuntManager::CompleteAllStuntType(StuntElementType                    leStuntElementType,
                                        GameStateModuleIO::GameActionQueue* lpActionQueue)
{
    // DWARF :399 / :400.
    BrnTrigger::GenericRegion::Type leType;
    BrnProgression::TrophyUnlockData::UnlockType leUnlockType;

    switch (leStuntElementType)
    {
    case E_STUNT_ELEMENT_TYPE_BILLBOARD:
        leType       = BrnTrigger::GenericRegion::E_TYPE_OVERDRIVE_BOOST;
        leUnlockType = BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_STUNTS;
        break;

    case E_STUNT_ELEMENT_TYPE_SMASH:
        leType       = BrnTrigger::GenericRegion::E_TYPE_SMASH;
        leUnlockType = BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_SMASHES;
        break;

    case E_STUNT_ELEMENT_TYPE_JUMP:
        leType       = BrnTrigger::GenericRegion::E_TYPE_JUMP;
        leUnlockType = BrnProgression::TrophyUnlockData::E_UNLOCKTYPE_COMPLETE_ALL_JUMPS;
        break;

    default:
        CGS_FAIL_AT("Unknown stunt type.", KAC_FILE, 427);
        return;
    }

    const BrnTrigger::TriggerData* lpTriggerData = mpTriggerQueryManager->GetTriggerData();   // DWARF :430
    for (int32_t liGenericRegionIndex = 0; liGenericRegionIndex < lpTriggerData->GetGenericRegionCount(); ++liGenericRegionIndex)
    {
        const BrnTrigger::GenericRegion* lpGenericRegion = lpTriggerData->GetGenericRegion(liGenericRegionIndex);
        const BrnWorld::ECounty leCounty = FindTriggersCounty(lpGenericRegion);

        if (lpGenericRegion->GetType() == leType)
        {
            mpProgressionManager->AddStuntElement(leStuntElementType, lpGenericRegion->GetGroupId(), leCounty);
        }
    }

    GameStateModuleIO::OnStuntElementCompleteByTypeAction lAllStuntsOfTypeAction;   // DWARF :442
    lAllStuntsOfTypeAction.meStuntElementType = leStuntElementType;
    lpActionQueue->AddGameAction(lAllStuntsOfTypeAction);

    mpProgressionManager->GetAchievementManager()->OnCollectAllStunts(leStuntElementType);
    mpProgressionManager->OnTrophyUnlock(leUnlockType);
    mpProgressionManager->CheckForSpecialCarUnlocks();
    mpProgressionManager->SendGameCompletionResults(lpActionQueue);
}

}
