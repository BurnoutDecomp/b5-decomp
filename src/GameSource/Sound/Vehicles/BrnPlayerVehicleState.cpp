#include "GameSource/Sound/Vehicles/BrnPlayerVehicleState.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/Vehicles/BrnPlayerVehicleStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cstring>
#define CGS_ARTIST_BRNPLAYERVEHICLESTATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/BrnPlayerVehicleState.cpp"
// =============================================================================
// BrnSound::Vehicles::PlayerVehicleState -- out-of-line deleting-destructor body.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnPlayerVehicleState.h for the
// inheritance rationale. Mirrors the committed sibling scalar deleting destructors
// StreamingState (CgsState.cpp @ 0x826C9B28) and GlobalState (BrnGlobalState.cpp
// @ 0x826D2250).
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{

// ARTIST descriptor 0x82F2E86C.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State> PlayerVehicleState::sTypeInfo(
    0x10000, "PlayerVehicleState", &BrnState::sTypeInfo, &PlayerVehicleState::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>* PlayerVehicleState::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

CgsSound::Logic::State* PlayerVehicleState::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) PlayerVehicleState();
    else
        return new (sTypeInfo.typeName, true) PlayerVehicleState();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>*
PlayerVehicleState::GetTypeInfo() const
{
    return &sTypeInfo;
}

const char* PlayerVehicleState::GetTypeName() const
{
    return sTypeInfo.typeName;
}

void PlayerVehicleState::Attach(void* apvAttachment)
{
    CGS_ASSERT(apvAttachment != 0, "lpAttachInfo");
    const AttachInfo* lpInfo = static_cast<const AttachInfo*>(apvAttachment);
    mAttachInfo = *lpInfo;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    BrnSound::Module::Io::LogicInputBuffer* lpInput = lpModule->GetBrnInputStructure();
    const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrVehicles =
        lpInput->GetVehicleInterface();
    const EActiveRaceCarIndex leIndex = static_cast<EActiveRaceCarIndex>(mAttachInfo.miVehicleIndex);
    const BrnPhysics::Vehicle::RaceCarState* lpState = lrVehicles.GetRaceCarState(leIndex);
    CGS_ASSERT(lpState != 0, "lpRaceCarState");
    if (lpState)
        mVehiclePhysicsData = *lpState;

    std::memset(mauVehicleBoostInfo, 0, sizeof(mauVehicleBoostInfo));
    const BrnResource::VehicleListEntry* lpVehicle = mAttachInfo.mpVehicleAsset;
    CGS_ASSERT_AT(lpVehicle != 0 && lpVehicle->GetAttribCollectionKeyHash() != 0,
               "mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()", CGS_ARTIST_BRNPLAYERVEHICLESTATE_FILE, 105);
    if (lpVehicle)
    {
        CgsIDConvertToString(lpVehicle->GetEngineName(),
                             mcaEngineComponentName[E_ENGINE]);
        CgsIDConvertToString(lpVehicle->GetExhaustName(),
                             mcaEngineComponentName[E_EXHAUST]);
        const u64 luEngineKey = lpVehicle->GetEngineKey();
        const u64 luExhaustKey = lpVehicle->GetExhaustKey();
        std::memcpy(&mEngineComponentKey[E_ENGINE], &luEngineKey, sizeof(luEngineKey));
        std::memcpy(&mEngineComponentKey[E_EXHAUST], &luExhaustKey, sizeof(luExhaustKey));

        // [DIAG] NOT IN THE X360 BINARY -- BRN_ENGINE_DIAG. Names/keys as copied
        // out of the ported VehicleListEntry, so a uniform or empty port shows up
        // as identical lines for every car.

    }

    CgsSound::Logic::State::Attach(apvAttachment);
}

void PlayerVehicleState::UpdateParams(f32 af32DeltaTime)
{
    VehicleState::UpdateParams(af32DeltaTime);

    if (GetUpdateState().HasChangedTo(E_UPDATE_ATTACHED))
    {
        if (KI_PRINT_CAR_LOADING_STATES)
            BrnSound::Debug::DebugComponent::mLogCombined
                << "PlayerVehicleState::UpdateParams OnAssetLoaded because  HasChangedTo(E_UPDATE_ATTACHED . Car idx"
                << static_cast<s32>(mAttachInfo.miVehicleIndex) << "\n";
        VehicleStateManager* lpManager =
            static_cast<VehicleStateManager*>(GetStateManager());
        lpManager->OnAssetLoaded(mAttachInfo.mAssetID,
                                 mAttachInfo.miVehicleIndex, true);
    }

    if (IsAttached()
        && GetUpdateState().GetCurrent() == E_UPDATE_ATTACHED
        && !VehicleStateManager::mDesiredIsPlayer.IsBitSet(mAttachInfo.miVehicleIndex))
    {
        if (KI_PRINT_CAR_LOADING_STATES)
            BrnSound::Debug::DebugComponent::mLogCombined
                << "PlayerVehicleState::UpdateParams Detach because  !mDesiredIsPlayer.IsBitSet . Car idx"
                << static_cast<s32>(mAttachInfo.miVehicleIndex) << "\n";
        Detach();
    }
}

bool PlayerVehicleState::Detach()
{
    // DWARF locals lAttachInfo (:138) and lpPlayerVehicleStateManager (:151); PS3 0x8D6550: the copy is taken first,
    // the base Detach (:140) gates the log (:145..:147) and OnAssetUnloaded (:152).
    AttachInfo lAttachInfo = mAttachInfo;
    if (!VehicleState::Detach())
        return false;
    if (KI_PRINT_CAR_LOADING_STATES)
        BrnSound::Debug::DebugComponent::mLogCombined
            << "PlayerVehicleState::Detach OnAssetUnloaded because. Car idx"
            << lAttachInfo.miVehicleIndex << "\n";
    PlayerVehicleStateManager* lpPlayerVehicleStateManager =
        static_cast<PlayerVehicleStateManager*>(GetStateManager());
    lpPlayerVehicleStateManager->OnAssetUnloaded(lAttachInfo.mAssetID, lAttachInfo.miVehicleIndex);
    return true;
}

} // namespace Vehicles
} // namespace BrnSound
