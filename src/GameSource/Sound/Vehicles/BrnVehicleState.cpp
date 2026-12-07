#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehicleengineattribs.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <algorithm>
#include <cstring>
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/BrnVehicleState.h"
s32 KI_PRINT_CAR_LOADING_STATES = 0; // X360 dword_82FFB830; menu bool tag aliases this word
#define CGS_ARTIST_BRNVEHICLESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/BrnVehicleState.cpp"
// =============================================================================
// BrnSound::Vehicles::VehicleState out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnVehicleState.h for the
// DWARF-reconciled layout (2026-08-25 wave 5: VehicleState is a STRUCT per the
// DWARF -- the old namespace modelling and the GameShared CgsState.h rival are
// both folded onto the single header definition; the ctor body relocated here
// from the CgsState.cpp rival home).
//
//   VehicleState::VehicleState        @ 0x826C9E70
//   VehicleState::AttachInfo::Construct @ 0x82681FC8
//   VehicleState::GetEngineComponentKey @ (inlined at its PhysicsControl
//                                          forwarder @0x82682D10)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{

// @ 0x826C9E70. The body is VehicleState::Clear inlined, store for store (0x826982C0): the
// DataPoint bytes, RaceCarState::Clear, AttachInfo::Clear, the names, the keys and mfMaxRpm.
// mbCollisionOccuredFlag and mauVehicleBoostInfo are not touched. The two keys are u64 elements
// (DWARF Attribute::Key[2], an 8-byte stride) stored around the mfMaxRpm store.
VehicleState::VehicleState()
{
    Clear();
}

void VehicleState::Attach(void* apvAttachment)
{
    CgsSound::Logic::State::Attach(apvAttachment);
}

// VehicleState::IsAttachedToThis  @ 0x82683D38  (state vtable +0x20; an export-set
// hole, read with ppcdis):
//     lwz  r10, 0x428(r3)     ; this + 96 + 968  == mVehiclePhysicsData.mEntityId
//     lwz  r11, 0x3C8(r4)     ; apv + 968        == ((RaceCarState*)apv)->mEntityId
//     subf ; cntlzw ; rlwinm  -> (r10 == r11)
// The attachment the managers probe with is the RaceCarState the entity module
// publishes (AIVehicleStateManager::UpdateParams @0x826CA578 passes
// GetRaceCarState(i) to GetStateObj), and the match is on the ENTITY ID copied into
// the state's own physics snapshot -- not on the AttachInfo (whose pointer is a
// caller-stack temporary once Attach returns). The previous body compared the
// AttachInfo token/index, so GetStateObj could never find an attached AI state.
bool VehicleState::IsAttachedToThis(void* apvAttachment)
{
    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState =
        static_cast<const BrnPhysics::Vehicle::RaceCarState*>(apvAttachment);
    return static_cast<u32>(mVehiclePhysicsData.mEntityId) == static_cast<u32>(lpRaceCarState->mEntityId);
}

void VehicleState::Clear()
{
    bIsRaceCarActive.Flush(false);
    mVehiclePhysicsData.Clear();
    mAttachInfo.Clear();
    mcaEngineComponentName[E_ENGINE][0] = '\0';
    mcaEngineComponentName[E_EXHAUST][0] = '\0';
    // ARTIST 0x82698308..0x82698310 stores the first key, mfMaxRpm, then the second (8-byte stores).
    mEngineComponentKey[E_ENGINE] = 0;
    mfMaxRpm = 0.0f;
    mEngineComponentKey[E_EXHAUST] = 0;
}

void VehicleState::UpdateParams(f32 af32DeltaTime)
{
    CgsSound::Logic::State::UpdateParams(af32DeltaTime);
    if (!IsAttached() || GetUpdateState().GetCurrent() != E_UPDATE_ATTACHED)
        return;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    BrnSound::Module::Io::LogicInputBuffer* lpInput = lpModule->GetBrnInputStructure();
    const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrVehicles =
        lpInput->GetVehicleInterface();
    const EActiveRaceCarIndex leIndex = static_cast<EActiveRaceCarIndex>(mAttachInfo.miVehicleIndex);
    const BrnPhysics::Vehicle::RaceCarState* lpState = lrVehicles.GetRaceCarState(leIndex);
    const bool lbActive = lrVehicles.IsRaceCarActive(leIndex)
        && lpState != 0 && lpState->mCarAssetAttribKey != 0;
    bIsRaceCarActive.Update(lbActive);

    if (lbActive)
    {
        const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoost =
            lrVehicles.GetBoostOutputInfoN(leIndex);
        CGS_ASSERT_AT(lpBoost != 0, "lpBoostInfo", CGS_ARTIST_BRNVEHICLESTATE_FILE, 88);
        mVehiclePhysicsData = *lpState;
        if (lpBoost)
            std::memcpy(mauVehicleBoostInfo, lpBoost, sizeof(mauVehicleBoostInfo));

        if (!bIsRaceCarActive.GetPrevious())
        {
            const BrnResource::VehicleListEntry* lpVehicle = mAttachInfo.mpVehicleAsset;
            CGS_ASSERT_AT(lpVehicle != 0 && lpVehicle->GetAttribCollectionKeyHash() != 0,
                       "mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()->GetHashKey()", CGS_ARTIST_BRNVEHICLESTATE_FILE, 132);
            if (lpVehicle)
            {
                Attrib::Gen::burnoutcarasset lCarAsset(lpVehicle->GetAttribCollectionKeyHash(), 0);
                Attrib::RefSpec* lpHandlingSpec = lCarAsset.GetPhysicsVehicleHandlingRefSpec();
                Attrib::Gen::physicsvehiclehandling lHandling(
                    lpHandlingSpec ? const_cast<Attrib::Collection*>(lpHandlingSpec->GetCollection()) : 0, 0);
                Attrib::Gen::physicsvehicleengineattribs lEngine(
                    const_cast<Attrib::Collection*>(
                        lHandling.PhysicsVehicleEngineAttribs().GetCollection()), 0);
                mfMaxRpm = -1.0f;
                // ARTIST reduces the two authored GearUpRPM vec3s' six lanes.
                for (u32 luGear = 0; luGear < 6; ++luGear)
                    mfMaxRpm = (std::max)(mfMaxRpm, lEngine.GetGearUpRPM(luGear));
            }
        }
    }

    if (IsAttached()
        && VehicleStateManager::mDesiredAssetIDs[mAttachInfo.miVehicleIndex] != mAttachInfo.mAssetID)
    {
        if (KI_PRINT_CAR_LOADING_STATES)
            BrnSound::Debug::DebugComponent::mLogCombined
                << "VehicleState::UpdateParams Detach because  mDesiredAssetIDs[mAttachInfo.miVehicleIndex]  != mAttachInfo.mAssetID . Car idx"
                << static_cast<s32>(mAttachInfo.miVehicleIndex) << "\n";

        Detach();
    }
}

// PS3 line table 0x82F07C (BrnVehicleState.cpp:254..:262): the base Detach's result gates Clear (:256 / :260), no state
// test of its own; ARTIST 0x826C9FF8 expands the base's 5 -> 6 transition inline.
bool VehicleState::Detach()
{
    if (!CgsSound::Logic::State::Detach())
        return false;
    Clear();
    return true;
}

// =============================================================================
// VehicleState::AttachInfo::Construct  @ 0x82681FC8
//
// Validates the active-race-car index (signed bounds check: liVehicleIndex >= 0
// && < KI_MAX_ACTIVE_RACE_CARS) and the asset pointer, then writes the three
// fields in the X360 store order.
//   cmpwi r30,0 ; blt -> assert       (index < 0 fires the range assert)
//   cmpwi r30,8 ; blt skip-assert     (index >= 8 fires the range assert)
//   cmplwi r28,0 ; bne skip-assert    (asset == 0 fires the non-null assert)
//   stw r28,0 ; std r27,8 ; stw r30,4 ; return this(r31)
// =============================================================================
// The original body is a header inline (its asserts name BrnVehicleState.h:275/276); ARTIST
// stores the index, the token, then the asset (0x8268203C..0x82682044).
void VehicleState::AttachInfo::Construct(
    CgsID lVehicleID, const BrnResource::VehicleListEntry* lpVehicleAsset, s32 liVehicleIndex )
{
    // Signed bounds check -- the X360 compares as a signed int (blt/cmpwi).
    CGS_ASSERT_AT(
        liVehicleIndex >= 0 && liVehicleIndex < static_cast<s32>(KI_MAX_ACTIVE_RACE_CARS),
        "liVehicleIndex >= 0 && liVehicleIndex < static_cast<int32_t>(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)",
            CGS_ARTIST_FILE, 275);


    CGS_ASSERT_AT(lpVehicleAsset != 0, "lpVehicleAsset", CGS_ARTIST_FILE, 276);

    miVehicleIndex = liVehicleIndex; // stw r30, 0x04
    mAssetID       = lVehicleID;     // std r27, 0x08
    mpVehicleAsset = lpVehicleAsset; // stw r28, 0x00
}

} // namespace Vehicles
} // namespace BrnSound

#undef CGS_ARTIST_FILE
