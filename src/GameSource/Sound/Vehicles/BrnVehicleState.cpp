#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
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

// PS3 line table 0x8D5104 (BrnVehicleState.cpp:62..:172) and ARTIST 0x826EEC38; DWARF locals lpInput (:71), lbRaceCarIsActive
// (:73), lActiveVehiclePhysicsData (:74), lpBoostInfo (:87), lRaceCarIsNowActive (:99), lMessage (:105), lBurnoutcarasset (:133),
// lHandling (:136), lEngineAttribs (:137), MaxRPM_A / MaxRPM_B / MaxRPM_Result (:141 / :144 / :148). The vehicle index is read
// before each GetVehicleInterface call (ARTIST 0x826EEC6C), so every chain is one expression.
void VehicleState::UpdateParams(f32 lf32TimeStep)
{
    CgsSound::Logic::State::UpdateParams(lf32TimeStep);

    if (IsAttached() && IsDataLoaded())
    {
        BrnSound::Module::Io::LogicInputBuffer* lpInput = GetBrnLogicModule()->GetBrnInputStructure();
        bool lbRaceCarIsActive = lpInput->GetVehicleInterface().IsRaceCarActive(
            static_cast<EActiveRaceCarIndex>(mAttachInfo.miVehicleIndex));
        const VehicleData* lActiveVehiclePhysicsData = 0;
        if (lbRaceCarIsActive)
        {
            lActiveVehiclePhysicsData = lpInput->GetVehicleInterface().GetRaceCarState(
                static_cast<EActiveRaceCarIndex>(mAttachInfo.miVehicleIndex));
            lbRaceCarIsActive = lActiveVehiclePhysicsData->mCarAssetAttribKey != 0;
        }
        bIsRaceCarActive = lbRaceCarIsActive;

        // DataPoint's `operator bool` (DWARF CgsSoundUtils.h:484): ARTIST tests the DataPoint's current byte after the two
        // stores of the assignment (0x826EECD4 `clrlwi r11,r3,24 ; cmplwi`, the forwarded byte), where a test of the local
        // is scheduled above the stores.
        if (bIsRaceCarActive)
        {
            const BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo* lpBoostInfo =
                lpInput->GetVehicleInterface().GetBoostOutputInfoN(
                    static_cast<EActiveRaceCarIndex>(mAttachInfo.miVehicleIndex));
            CGS_ASSERT_AT(lpBoostInfo != 0, "lpBoostInfo", CGS_ARTIST_BRNVEHICLESTATE_FILE, 88);
            mVehiclePhysicsData = *lActiveVehiclePhysicsData;
            mVehicleBoostInfo = *lpBoostInfo;

            if (bIsRaceCarActive.HasChangedTo(true))
            {
                // ARTIST 0x826EED84..0x826EEE2C: the payload is built on the stack (id, index, key), copied into the
                // message after Construct(18), and the message goes to the controls (type 2) then the objects (type 1)
                // of this state's manager and instance (meMapState / miInstNum, destination id 0xFFFE = all effects).
                BrnSound::RaceCarIsNowActive lRaceCarIsNowActive;
                lRaceCarIsNowActive.Construct(mVehiclePhysicsData.mEntityId, mAttachInfo.miVehicleIndex,
                                              mVehiclePhysicsData.mCarAssetAttribKey);
                CgsSound::Io::Message<BrnSound::RaceCarIsNowActive> lMessage;
                lMessage.Construct(BrnSound::E_SOUNDMESSAGE_RACE_CAR_IS_ACTIVE);
                lMessage.mData = lRaceCarIsNowActive;
                lMessage.SetDestination(static_cast<u16>(meMapState), static_cast<u16>(miInstNum),
                                        CgsSound::Io::MessageHeader::KU16_ALL_DESTINATIONS,
                                        CgsSound::Io::MessageHeader::E_EFFECT_TYPE_CONTROL);
                GetBrnLogicModule()->PostMessage(lMessage);
                lMessage.SetDestination(static_cast<u16>(meMapState), static_cast<u16>(miInstNum),
                                        CgsSound::Io::MessageHeader::KU16_ALL_DESTINATIONS,
                                        CgsSound::Io::MessageHeader::E_EFFECT_TYPE_OBJECT);
                GetBrnLogicModule()->PostMessage(lMessage);

                CGS_ASSERT_AT(mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()->GetHashKey() != 0,
                              "mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()->GetHashKey()",
                              CGS_ARTIST_BRNVEHICLESTATE_FILE, 132);
                Attrib::Gen::burnoutcarasset lBurnoutcarasset(
                    mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()->GetHashKey(), 0);
                // The two const_casts below only bridge this tree's declarations: RefSpec::GetCollection() const returns
                // `const Collection*` (attribinstance.h:206; DWARF attribsys.h:753), and DWARF declares the generated
                // constructors `physicsvehiclehandling(const Attrib::Collection*, uint32_t)` (physicsvehiclehandling.h:106)
                // and `physicsvehicleengineattribs(const Attrib::Collection*, uint32_t)` (physicsvehicleengineattribs.h:166),
                // while the tree's classes (and Attrib::Instance's constructor under them) still take a non-const
                // `Collection*`. The cast goes when those declarations take DWARF's const parameter (CONDUCTOR REQUEST,
                // logs/physnd.md round 27).
                Attrib::Gen::physicsvehiclehandling lHandling(
                    const_cast<Attrib::Collection*>(lBurnoutcarasset.PhysicsVehicleHandlingAsset().GetCollection()), 0);
                Attrib::Gen::physicsvehicleengineattribs lEngineAttribs(
                    const_cast<Attrib::Collection*>(lHandling.PhysicsVehicleEngineAttribs().GetCollection()), 0);
                // DWARF's call list: three Max<VecFloatRefIndex> over the two authored GearUpRPM vec3s (ARTIST compares
                // lane 1 against lane 2 of GearUpRPMs1, then lanes 0, 1, 2 of GearUpRPMs2 through the reference
                // pairs) and one Max<VecFloat> of the two results (`vmaxfp`, ARTIST 0x826EF004).
                mfMaxRpm = -1.0f;
                rw::math::vpu::VecFloat MaxRPM_A = rw::math::vpu::Max(lEngineAttribs.GearUpRPMs1()[1],
                                                                      lEngineAttribs.GearUpRPMs1()[2]);
                rw::math::vpu::VecFloat MaxRPM_B = rw::math::vpu::Max(
                    rw::math::vpu::Max(lEngineAttribs.GearUpRPMs2()[0], lEngineAttribs.GearUpRPMs2()[1]),
                    lEngineAttribs.GearUpRPMs2()[2]);
                rw::math::vpu::VecFloat MaxRPM_Result = rw::math::vpu::Max(MaxRPM_A, MaxRPM_B);
                mfMaxRpm = MaxRPM_Result;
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
