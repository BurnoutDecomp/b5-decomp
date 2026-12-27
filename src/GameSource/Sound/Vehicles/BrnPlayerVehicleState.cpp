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

// PS3 line table 0x8D8740 (BrnPlayerVehicleState.cpp:91..:120) and ARTIST 0x826CA2F0; DWARF locals lpVehicleAttachInfo (:94),
// lEngineID (:107), lExhaustID (:108). The vehicle index of the state lookup is read from the attachment itself (ARTIST
// 0x826CA348 `lwz r29,4(r30)`), the two asserts the PC body carried on the attachment and the race-car state do not
// exist, and the two keys are by-value AttribSysCollectionKey copies hashed through GetHashKey.
void PlayerVehicleState::Attach(void* lpvAttachment)
{
    AttachInfo* lpVehicleAttachInfo = static_cast<AttachInfo*>(lpvAttachment);
    mAttachInfo = *lpVehicleAttachInfo;
    mVehiclePhysicsData = *GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().GetRaceCarState(
        static_cast<EActiveRaceCarIndex>(lpVehicleAttachInfo->miVehicleIndex));
    mVehicleBoostInfo.Construct();

    CGS_ASSERT_AT(mAttachInfo.mpVehicleAsset->GetAttribCollectionKey() != 0,
                  "mAttachInfo.mpVehicleAsset->GetAttribCollectionKey()", CGS_ARTIST_BRNPLAYERVEHICLESTATE_FILE, 105);
    CgsID lEngineID = mAttachInfo.mpVehicleAsset->GetAudioData()->GetEngineName();
    CgsID lExhaustID = mAttachInfo.mpVehicleAsset->GetAudioData()->GetExhaustName();
    CgsIDConvertToString(lEngineID, mcaEngineComponentName[E_ENGINE]);
    CgsIDConvertToString(lExhaustID, mcaEngineComponentName[E_EXHAUST]);
    mEngineComponentKey[E_ENGINE] = mAttachInfo.mpVehicleAsset->GetAudioData()->GetEngineKey().GetHashKey();
    mEngineComponentKey[E_EXHAUST] = mAttachInfo.mpVehicleAsset->GetAudioData()->GetExhaustKey().GetHashKey();

    CgsSound::Logic::State::Attach(lpvAttachment);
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
        PlayerVehicleStateManager* lpPlayerVehicleStateManager =
            static_cast<PlayerVehicleStateManager*>(GetStateManager());                     // :53
        // ARTIST 0x826EF15C..0x826EF21C: the slot is marked as loaded for the player.
        VehicleStateManager::mLoadedIsPlayer.SetBit(mAttachInfo.miVehicleIndex);            // :55
        lpPlayerVehicleStateManager->OnAssetLoaded(mAttachInfo.mAssetID, mAttachInfo.miVehicleIndex, true);   // :56
    }

    if (IsAttached()
        && GetUpdateState().GetCurrent() == E_UPDATE_ATTACHED
        && !VehicleStateManager::mDesiredIsPlayer.IsBitSet(mAttachInfo.miVehicleIndex))
    {
        if (KI_PRINT_CAR_LOADING_STATES && !VehicleStateManager::mDesiredIsPlayer.IsBitSet(mAttachInfo.miVehicleIndex))   // :64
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
