#include "GameSource/Sound/Vehicles/BrnAIVehicleState.h"
#include "GameSource/Sound/Vehicles/BrnAIVehicleStateManager.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Sound/Logic/CgsStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy
#include "GameShared/GameClasses/Numeric/CgsBranchlessOperations.h"   // CgsSound::Utils::IntClamp
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"   // Attrib::StringToKey
#include "rw/core/stdc/stdc.h"   // rw::core::stdc::ConvertI64ToA
#include <cstring>
#define CGS_ARTIST_BRNSOUNDLOGICMODULE_H_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModule.h"
// =============================================================================
// BrnSound::Vehicles::AIVehicleState -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
//   AIVehicleState::Attach        @ 0x826CA998
//   AIVehicleState::UpdateParams  @ 0x826EFD18
//   AIVehicleState::Detach        @ 0x826CACB8
//   AIVehicleState::GetTypeName   @ 0x826840C8
//   AIVehicleState::CreateObject  @ 0x826E2E90 (export-set hole; ppcdis)
//   ~AIVehicleState               @ 0x826CA8F8
//   sTypeInfo registration        @ 0x82C61DA8 (CRT init bank; desc 0x82F2E89C)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{

#ifndef BRN_AI_EXHAUST_KEYS_IN_UNIT
extern const s32 KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[AIVehicleStateManager::KI_NUMBER_OF_AUDIO_AI_ENGINES];   // BrnAIVehicleStateManager.cpp, one unit in ARTIST
#endif

// Descriptor 0x82F2E89C: {0x20000, "AIVehicleState", base BrnState (0x82F2E7DC),
// &CreateObject}. The base descriptor is passed as null here like the committed
// sibling PlayerVehicleState (BrnState has no in-tree descriptor); the base chain
// only breaks ties between two descriptors with the same low 16 bits AND the same
// state byte, which never happens for state 2.
// ARTIST descriptor 0x82F2E89C.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State> AIVehicleState::sTypeInfo(
    0x20000, "AIVehicleState", &BrnState::sTypeInfo, &AIVehicleState::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>* AIVehicleState::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

// @ 0x826E2E90: MemBase::operator new(0x530, "AIVehicleState", flavour) ;
// VehicleState::VehicleState ; vtable 0x820B3A3C.
CgsSound::Logic::State* AIVehicleState::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) AIVehicleState();
    else
        return new (sTypeInfo.typeName, true) AIVehicleState();
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::State>* AIVehicleState::GetTypeInfo() const
{
    return &sTypeInfo;
}

// @ 0x826840C8: returns off_82F2E8A0 == the descriptor's name.
const char* AIVehicleState::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// AIVehicleState::Attach(void*)  @ 0x826CA998  (DWARF cpp:47)
//
//   mAttachInfo = *(AttachInfo*)apv;                              ; two std @+1216/+1224
//   rc = module->mpBrnLogicInputBuffer (assert) ->GetVehicleInterface()
//            ->GetRaceCarState(mAttachInfo.miVehicleIndex);
//   XMemCpy(&mVehiclePhysicsData, rc, 1120);
//   mVehicleBoostInfo = 0 (+1232..+1259: three floats + the flag bytes);
//   k = IntClamp(GetAIEngineAssignment(index) - 1, 0, 4);          ; byte_82FFB838[index]
//   name = off_82F2CBDC[k]; assert strlen < 13 ("String too long", CgsStringUtils.h:55)
//   strncpy(mcaEngineComponentName[E_ENGINE],  name, 13);
//   strncpy(mcaEngineComponentName[E_EXHAUST], name, 13);          ; the SAME engine
//   mEngineComponentKey[E_ENGINE] = mEngineComponentKey[E_EXHAUST]
//       = StringToKey(ConvertI64ToA(dword_820AA4B4[k], buf, 10));
//   State::Attach(this, apv);
// ---------------------------------------------------------------------------
void AIVehicleState::Attach( void* apvAttachment )
{
    const AttachInfo* lpInfo = static_cast<const AttachInfo*>( apvAttachment );
    mAttachInfo = *lpInfo;

    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() );
    BrnSound::Module::Io::LogicInputBuffer* lpInput = lpModule->GetBrnInputStructure();
    // ARTIST 0x826CA9F4: the index is read ahead of the GetVehicleInterface call (the object expression of the chain).
    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState = lpInput->GetVehicleInterface().GetRaceCarState(
        static_cast<EActiveRaceCarIndex>( mAttachInfo.miVehicleIndex ) );
    mVehiclePhysicsData = *lpRaceCarState;

    mVehicleBoostInfo.Construct();

    // DWARF locals liEngineIndex (:65, uint8_t) and the two lacTemp buffers (:77 / :83); the tables are the AI manager's
    // KAPC_DEBUG_AI_EXHAUST_NAME / KAI_DEBUG_AI_EXHAUST_ENTITY_KEY, read at each use (ARTIST 0x826CA998 scales the clamped
    // index once and loads from both). The exhaust key is built from its own decimal print.
    // PS3 0x8DA104..0x8DA10C (:68): the assignment minus one is narrowed to the byte before the clamp (`addi -1 ; clrldi 56`).
    u8 liEngineIndex = VehicleStateManager::GetAIEngineAssignment( mAttachInfo.miVehicleIndex ) - 1;   // :65
    liEngineIndex = static_cast<u8>( CgsSound::Utils::IntClamp( liEngineIndex, 0, 4 ) );               // :68

    CgsCore::StrnCpy( mcaEngineComponentName[E_ENGINE], KAPC_DEBUG_AI_EXHAUST_NAME[liEngineIndex], 13 );
    CgsCore::StrnCpy( mcaEngineComponentName[E_EXHAUST], KAPC_DEBUG_AI_EXHAUST_NAME[liEngineIndex], 13 );

    {
        char lacTemp[512];                                                                         // :77
        rw::core::stdc::ConvertI64ToA( KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[liEngineIndex], lacTemp, 10 );
        mEngineComponentKey[E_ENGINE] = Attrib::StringToKey( lacTemp );
    }
    {
        char lacTemp[512];                                                                         // :83
        rw::core::stdc::ConvertI64ToA( KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[liEngineIndex], lacTemp, 10 );
        mEngineComponentKey[E_EXHAUST] = Attrib::StringToKey( lacTemp );
    }

    // [DIAG] NOT IN THE X360 BINARY -- BRN_AI_SOUND_DIAG

    CgsSound::Logic::State::Attach( apvAttachment );
}

// ---------------------------------------------------------------------------
// AIVehicleState::UpdateParams(f32)  @ 0x826EFD18  (DWARF cpp:106)
//
//   VehicleState::UpdateParams();
//   if (mbIsAttached && meUpdateState == E_UPDATE_ATTACHED
//       && !module->GetBrnInputStructure()->GetVehicleInterface()
//              ->IsRaceCarActive(mAttachInfo.miVehicleIndex))
//       Detach();                                                     ; vtable +0x18
// ---------------------------------------------------------------------------
void AIVehicleState::UpdateParams( f32 af32DeltaTime )
{
    VehicleState::UpdateParams( af32DeltaTime );

    if ( IsAttached() && GetUpdateState().GetCurrent() == E_UPDATE_ATTACHED )
    {
        // DWARF locals lpInput (cpp:114) and lbRaceCarIsActive (cpp:116); ARTIST 0x826EFD54 loads
        // the vehicle index before the GetVehicleInterface call.
        BrnSound::Module::SoundLogicModule* lpModule =
            static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() );
        BrnSound::Module::Io::LogicInputBuffer* lpInput = lpModule->GetBrnInputStructure();
        const bool lbRaceCarIsActive = lpInput->GetVehicleInterface().IsRaceCarActive(
            static_cast<EActiveRaceCarIndex>( mAttachInfo.miVehicleIndex ) );
        if ( !lbRaceCarIsActive )
        {
            // [DIAG] NOT IN THE X360 BINARY -- BRN_AI_SOUND_DIAG

            Detach();
        }
    }
}

// ---------------------------------------------------------------------------
// AIVehicleState::Detach()  @ 0x826CACB8  (DWARF cpp:137)
//
//   for (i = 0; i < mpStateManager->miNumStates; ++i)
//     if (i != miInstNum) {
//       other = the manager's state with miInstNum == i;              ; +4 / +24 walk
//       if (other->meUpdateState == E_UPDATE_DETATCHING) return 0;   ; one detach at a time
//     }
//   if (meUpdateState != E_UPDATE_ATTACHED) return 0;
//   mpvAttachment = 0; mbIsAttached = 0; meUpdateState 5 -> 6 (previous kept);  ; State::Detach
//   bIsRaceCarActive = {0,0}; RaceCarState::Clear(&mVehiclePhysicsData); mAttachInfo = 0;
//   mcaEngineComponentName[0][0] = mcaEngineComponentName[1][0] = 0; mfMaxRpm = 0;
//   mEngineComponentKey[0] = mEngineComponentKey[1] = 0;                        ; VehicleState::Clear
//   return 1;
// ---------------------------------------------------------------------------
bool AIVehicleState::Detach()
{
    // DWARF locals lCnt (:140) and lpState (:149); PS3 0x830558 (BrnAIVehicleState.cpp:140..:156): the manager is
    // reached through GetStateManager() at each use, the state by instance number, and a state of another instance
    // that is already detaching refuses this detach.
    for ( int lCnt = 0; lCnt < GetStateManager()->GetStateObjCount(); ++lCnt )
    {
        if ( GetInstanceID() != lCnt )
        {
            CgsSound::Logic::State* lpState = GetStateManager()->GetStateObj( lCnt );
            if ( lpState->GetUpdateState().GetCurrent() == E_UPDATE_DETATCHING )
                return false;
        }
    }

    return VehicleState::Detach();
}

} // namespace Vehicles
} // namespace BrnSound
