#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficStateManager.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameShared/GameClasses/Sound/Logic/CgsState.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector3_operation.h"

#include <algorithm>
#include <cmath>
#define CGS_ARTIST_BRNTRAFFICSTATEMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/Traffic/BrnTrafficStateManager.cpp"
#define CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficSoundInterfaces.h"   // ARTIST 0x820AB468
// =============================================================================
// BrnSound::Logic::Traffic::TrafficStateManager -- out-of-line bodies.
//
// FLAG (replay serialiser not in this tree): while the sound serialiser records, the
// console's UpdateParams mirrors the six nearest entities into it, and while it plays
// back it matches and attaches the recorded entities instead of the live list. This
// tree's SoundLogicModule holds no SoundSerialiser and nothing drives its mode, so only
// the live traffic interface is read -- the console's own path whenever no replay runs.
//
// Traffic cull success/failure retains the original Sound debug log.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Traffic
{

s32 KI_SPEW_TRAFFIC_MANAGEMENT = 0; // ARTIST dword_82FFB84C

// DWARF BrnTrafficStateManager.cpp:34. An entity more than this far above or below the camera microphone is not
// attached. ARTIST .bss 0x83006090, filled by the CRT thunk 0x82C61E18 from the float 99.0 at 0x820AFF04.
static VecFloat K_TRAFFIC_IGNORE_HEIGHT = VecFloat( 99.0f );   // DWARF :34 has no DW_AT_external (dossier: static)

namespace
{

VecFloat SplatDistance(f32 lfValue)
{
    const VecFloat lvValue( lfValue );
    return lvValue;
}

u32 guAttachWitnesses  = 0;
u32 guCullWitnesses    = 0;
u32 guPrepareWitnesses = 0;
u32 guDetachWitnesses  = 0;
} // namespace

// The console constructor runs the StateManager base, installs both vtables, clears
// mbActive / mpAttachedState of the 32 slots and default-constructs the four banks.
TrafficStateManager::TrafficStateManager()
    : BrnStateManager()
{
}

// The four bank Content destructors release their objects in reverse order, then the
// base StateManager tears its content pool down.
// (implicit destructor: see the header)

// ARTIST descriptor 0x82F2E900 supplies ID 3, the TrafficStateManager name, base
// descriptor 0x82F2FAA0 and factory 0x82701208. The factory's name tag is read from
// the descriptor before MemBase::operator new(0xCD0, name, flavour).
CgsSound::Logic::StateManager* TrafficStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) TrafficStateManager();
    else
        return new (sTypeInfo.typeName, true) TrafficStateManager();
}

// The direct class-static descriptor and typed registrar reproduce ARTIST's data
// object and CRT thunk 0x82C61E08.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> TrafficStateManager::sTypeInfo(
    3,
    "TrafficStateManager",
    &CgsSound::Logic::StateManager::sTypeInfo,
    &TrafficStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* TrafficStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

namespace
{
    struct TrafficStateManagerTypeRegistration
    {
        TrafficStateManagerTypeRegistration()
        {
            CgsSound::Logic::StateManager::AddToClassTypeInfoArray(
                TrafficStateManager::GetStaticTypeInfo());
        }
    };
    static TrafficStateManagerTypeRegistration gTrafficStateManagerTypeRegistration;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* TrafficStateManager::GetTypeInfo() const
{
    return GetStaticTypeInfo();
}

const char* TrafficStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// Prepare (vtable +0x0C): a switch on mePrepareState.
//   0/5 -> 0
//   1   construct the two CSIS interfaces through the AEMS factory, then request the
//       traffic and horn AEMS bundles (ResourcesAreReady constructs their banks);
//   2   wait until both CSIS interfaces exist and all four contents report loaded,
//       then register the "Traffic Cars" CPU monitor;
//   3   PrepareStates(15, 6, 0);
//   4   finished.
// ---------------------------------------------------------------------------
bool TrafficStateManager::Prepare()
{
    switch ( mePrepareState )
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
    {
        mePrepareState = E_PREPARE_BEGIN;
        // ARTIST 0x826F0ED8..0x826F0F1C: no locals (DWARF lists none): each Construct hashes its literal first, then reads the
        // logic module (+0x2C) and the factory name again.
        mEngineCsisInterface.Construct(
            GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name( "TrafficCsis" ).GetValue() );
        mHornCsisInterface.Construct(
            GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name( "HornsCsis" ).GetValue() );
        LoadAsset( "sound\\aems\\Traffic_Bank.bundle", 0, ResourceRegistrar::E_DATA );
        LoadAsset( "sound\\aems\\patch_bank_horns.bundle", 0, ResourceRegistrar::E_DATA );
    }
        // fall through
    case E_PREPARE_UPDATING:
        mePrepareState = E_PREPARE_UPDATING;
        if ( !mEngineCsisInterface.IsCreated() || !mHornCsisInterface.IsCreated() )
            return false;
        if ( !mEngineCsisInterface.IsLoaded() || !mHornCsisInterface.IsLoaded()
             || !mEngineAemsBank.IsLoaded() || !mHornAemsBank.IsLoaded() )
            return false;
        miCpuMonitor = CgsDev::PerfMonCpu::AddMonitor( "Traffic Cars", CgsDev::E_PMP_14, false, 1.0f, true );
        // fall through
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if ( !PrepareStates( KI_TRAFFIC_STATE_EFFECT_MASK, KU_NUMBER_OF_TRAFFIC_CARS, 0 ) )
            return false;
        // fall through
    case E_PREPARE_FINISHED:
        mePrepareState = E_PREPARE_FINISHED;

        return true;
    default:
        return false;
    }
}

// IResourceRequester callback: both traffic bundles resolved -- construct the engine
// and horn AEMS banks through the AEMS factory.
void TrafficStateManager::ResourcesAreReady()
{
    // DWARF lists no locals: per statement Name::GetValue, Name::Name, GetLogicModule (the Name temporary is the
    // bank name, its value passed on).
    mEngineAemsBank.Construct(
        GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
        CgsSound::Playback::Name( "Traffic_Bank.abi" ).GetValue() );
    mHornAemsBank.Construct(
        GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
        CgsSound::Playback::Name( "patch_bank_horns.abi" ).GetValue() );
}

void TrafficStateManager::ExitGamePlay()
{
    mEngineAemsBank.Destruct();
    mHornAemsBank.Destruct();
    mEngineCsisInterface.Destruct();
    mHornCsisInterface.Destruct();
}

// ---------------------------------------------------------------------------
// UpdateParams (vtable +0x18). Not gated on the prepare state: the base update runs
// the states, then every active slot takes the fresh copy of its entity from the
// traffic list (matched by entity index) or is detached when the entity is gone, and
// finally the unmatched entities, nearest the camera microphone first, are attached --
// culling the farthest attached entity for the first one that finds no free state and
// stopping after that attach.
// ---------------------------------------------------------------------------
void TrafficStateManager::UpdateParams( f32 lfTimeStep )
{
    PerfMonHelper lMonitor( GetCpuMonitor() );   // :201, ARTIST 0x82702EF0..0x82702EF8 StartMonitor, 0x827037C4 StopMonitor
    CgsSound::Logic::StateManager::UpdateParams( mfTimeStepSimulation );

    BrnSound::Module::Io::LogicInputBuffer* lpInput =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetBrnInputStructure();
    CGS_ASSERT_AT( lpInput != 0, "lpInput", CGS_ARTIST_BRNTRAFFICSTATEMANAGER_FILE, 207);
    // X360 only (the PS3 DWARF has no sound serialiser): ARTIST 0x82702F68..0x82702F74 forms the serialiser
    // address (module + 0x13600) once and keeps it in r17 for every replay test below.
    BrnReplays::SoundSerialiser& lrSerialiser =
        static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetSoundSerialiser();
    const BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface& lTraffic = lpInput->GetTrafficOutputInterface();
    // ARTIST 0x82702F80/0x82702F94: `li r10,0x29E0 ; lvx128 v1,module,r10`, the camera microphone's position read
    // straight off the module (GetMicrophone and GetCurPosition inlined).
    const CgsSound::Logic::MicrophoneSystem::Microphone& lMicrophone =
        *static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
            CgsSound::Logic::MicrophoneSystem::E_MIC_CAMERA, CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 );
    Vector3 lCamPosition = lMicrophone.GetCurPosition();

    SortResult laResults[BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface::KU_MAX_ENTITIES];
    SortEntitiesDistanceFromPosition( lCamPosition, lTraffic, laResults );

    // ARTIST 0x82702FA4..0x82703084: while the serialiser records (modes 1..3) the six nearest entities are
    // mirrored into its current frame, the count cleared first (stw 0xC58).
    if ( lrSerialiser.IsRecording() )
    {
        lrSerialiser.GetStaticLayout()->mCurrentFrame.miNumTrafficEntities = 0;
        for ( s32 liEntity = 0;
              liEntity < BrnReplays::SoundSerialiserFrame::KI_MAX_TRAFFIC_ENTITIES
                  && liEntity < lTraffic.GetTrafficEntityCount();
              ++liEntity )
        {
            const u16 lu16Index = laResults[liEntity].muIndex;
            CGS_ASSERT_AT( lu16Index < lTraffic.mu16EntityCount, "lu16Index < mu16EntityCount", CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE, 217);
            lrSerialiser.AddTrafficEntity( lTraffic.maActiveEntityList[lu16Index] );
        }
    }

    u16 laInputMatchCount[BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface::KU_MAX_ENTITIES] = { 0 };
    // ARTIST 0x827030A0..0x82703108: modes 4..6 take the recorded count, otherwise the live list's.
    const u16 lu16InputCount = lrSerialiser.IsPlaying() ? lrSerialiser.GetNumTrafficEntities()
                                                        : lTraffic.GetTrafficEntityCount();

    for ( u16 luActiveIndex = 0; luActiveIndex < KU_NUM_SLOTS; ++luActiveIndex )
    {
        if ( !maSlots[luActiveIndex].mbActive )
            continue;

        CGS_ASSERT_AT( maSlots[luActiveIndex].mpAttachedState != 0 && maSlots[luActiveIndex].mpAttachedState->IsAttached(),
                    "( maSlots[ luActiveIndex ].mpAttachedState ) && ( maSlots[ luActiveIndex ].mpAttachedState->IsAttached() )", CGS_ARTIST_BRNTRAFFICSTATEMANAGER_FILE, 251);

        u16 luMatchCount = 0;
        if ( lrSerialiser.IsPlaying() )
        {
            for ( u16 luInputListIndex = 0; luInputListIndex < lu16InputCount; ++luInputListIndex )
            {
                const Slot::TrafficSoundEntity& lTrafficEntity =
                    lrSerialiser.GetStaticLayout()->mCurrentFrame.maTrafficEntities[luInputListIndex];
                if ( lTrafficEntity.mu16EntityIndex == maSlots[luActiveIndex].mEntity.mu16EntityIndex )
                {
                    maSlots[luActiveIndex].mEntity = lTrafficEntity;
                    ++laInputMatchCount[luInputListIndex];
                    ++luMatchCount;
                }
            }
        }
        else
        {
            for ( u16 luInputListIndex = 0; luInputListIndex < lu16InputCount; ++luInputListIndex )
            {
                // TrafficSoundOutputInterface::GetTrafficEntity, inlined.
                const u16 lu16Index = laResults[luInputListIndex].muIndex;
                CGS_ASSERT_AT( lu16Index < lTraffic.mu16EntityCount, "lu16Index < mu16EntityCount", CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE, 217);
                const Slot::TrafficSoundEntity& lTrafficEntity = lTraffic.maActiveEntityList[lu16Index];
                if ( lTrafficEntity.mu16EntityIndex == maSlots[luActiveIndex].mEntity.mu16EntityIndex )
                {
                    maSlots[luActiveIndex].mEntity = lTrafficEntity;
                    ++laInputMatchCount[luInputListIndex];
                    ++luMatchCount;
                }
            }
        }

        CGS_ASSERT_AT( luMatchCount <= 1, "More than one item in list with same ID!", CGS_ARTIST_BRNTRAFFICSTATEMANAGER_FILE, 305);
        if ( luMatchCount == 0 )
        {
            DetachEntity( maSlots[luActiveIndex] );
        }
    }

    for ( u16 i = 0; i < lu16InputCount; ++i )
    {
        const Slot::TrafficSoundEntity* lpTrafficEntity;
        if ( lrSerialiser.IsPlaying() )
        {
            lpTrafficEntity = &lrSerialiser.GetStaticLayout()->mCurrentFrame.maTrafficEntities[i];
        }
        else
        {
            // TrafficSoundOutputInterface::GetTrafficEntity, inlined.
            const u16 lu16Index = laResults[i].muIndex;
            CGS_ASSERT_AT( lu16Index < lTraffic.mu16EntityCount, "lu16Index < mu16EntityCount", CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE, 217);
            lpTrafficEntity = &lTraffic.maActiveEntityList[lu16Index];
        }
        const Slot::TrafficSoundEntity& lTrafficEntity = *lpTrafficEntity;

        if ( laInputMatchCount[i] == 0 )
        {
            const VecFloat lHeightDiff = rw::math::vpu::Abs( lCamPosition.GetY() - lTrafficEntity.mLocalTransform.Pos().GetY() );
            if ( lHeightDiff < K_TRAFFIC_IGNORE_HEIGHT )
            {
                if ( !AttachEntity( lTrafficEntity ) )
                {
                    if ( CullIfFurtherThan( laResults[i].mfDistance, lCamPosition ) )
                    {
                        if ( AttachEntity( lTrafficEntity ) )
                        {
                            i = lTraffic.GetTrafficEntityCount();
                        }
                        if ( KI_SPEW_TRAFFIC_MANAGEMENT )
                            BrnSound::Debug::DebugComponent::mLogCombined << "[Traffic] Successfully Culled. \n";
                    }
                    else
                    {
                        if ( KI_SPEW_TRAFFIC_MANAGEMENT )
                        {
                            BrnSound::Debug::DebugComponent::mLogCombined
                                << "[Traffic] Failed to Cull for item @ distance of "
                                << rw::math::vpu::Sqrt( laResults[i].mfDistance ).GetFloat() << "\n";
                        }
                        break;
                    }
                }
            }
        }
    }
}

// The first inactive slot takes a copy of the entity and a free state; a slot whose
// state request comes back empty stays inactive and the next slot is tried.
bool TrafficStateManager::AttachEntity( Slot::TrafficSoundEntity lEntity )
{
    for ( u16 luSlot = 0; luSlot < KU_NUM_SLOTS; ++luSlot )
    {
        Slot& lrSlot = maSlots[luSlot];
        if ( lrSlot.mbActive )
            continue;

        lrSlot.mEntity = lEntity;
        lrSlot.mpAttachedState = GetFreeState( &lrSlot.mEntity );
        if ( lrSlot.mpAttachedState )
        {
            lrSlot.mpAttachedState->Attach( &lrSlot.mEntity );
            lrSlot.mbActive = true;

            return true;
        }
    }
    return false;
}

bool TrafficStateManager::DetachEntity( Slot& lrActiveSlot )
{
    CGS_ASSERT_AT( lrActiveSlot.mbActive, "lActiveSlot.mbActive", CGS_ARTIST_BRNTRAFFICSTATEMANAGER_FILE, 408);
    if ( lrActiveSlot.mpAttachedState )
    {
        const bool lbDetached = lrActiveSlot.mpAttachedState->Detach();

        if ( !lbDetached )
            return false;
        lrActiveSlot.mpAttachedState = 0;
    }
    lrActiveSlot.mbActive = false;
    return true;
}

// Releases the farthest attached entity that is farther from lPosition than the
// squared distance lfDistance; true when one was released.
bool TrafficStateManager::CullIfFurtherThan( VecFloat lfDistance, Vector3 lPosition )
{
    SortResult laCandidates[KU_NUM_SLOTS];
    s16 li16CandidateCount = 0;

    for ( u16 luSlot = 0; luSlot < KU_NUM_SLOTS; ++luSlot )
    {
        const Slot& lrSlot = maSlots[luSlot];
        if ( !lrSlot.mbActive )
            continue;

        const VecFloat lvSlotDistance =
            SplatDistance( rw::math::vpu::MagnitudeSquared( lPosition - lrSlot.mEntity.mLocalTransform.Pos() ) );
        if ( lvSlotDistance.mV.x > lfDistance.mV.x && lvSlotDistance.mV.y > lfDistance.mV.y
             && lvSlotDistance.mV.z > lfDistance.mV.z && lvSlotDistance.mV.w > lfDistance.mV.w )
        {
            laCandidates[li16CandidateCount].mfDistance = lvSlotDistance;
            laCandidates[li16CandidateCount].muIndex = luSlot;
            ++li16CandidateCount;
        }
    }

    std::sort( laCandidates, laCandidates + li16CandidateCount, SortResult::LessThanDistance );

    for ( s16 li16Candidate = static_cast<s16>( li16CandidateCount - 1 ); li16Candidate >= 0; --li16Candidate )
    {
        if ( DetachEntity( maSlots[laCandidates[li16Candidate].muIndex] ) )
            return true;
    }
    return false;
}

void TrafficStateManager::SortEntitiesDistanceFromPosition(
    Vector3 lPosition,
    const BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface& lrTrafficInterface,
    SortResult* lpResults ) const
{
    for ( u16 luIndex = 0; luIndex < lrTrafficInterface.GetTrafficEntityCount(); ++luIndex )
    {
        lpResults[luIndex].muIndex = luIndex;
        lpResults[luIndex].mfDistance = SplatDistance( rw::math::vpu::MagnitudeSquared(
            lPosition - lrTrafficInterface.maActiveEntityList[luIndex].mLocalTransform.Pos() ) );
    }

    std::sort( lpResults, lpResults + lrTrafficInterface.GetTrafficEntityCount(),
               SortResult::LessThanDistance );
}

bool TrafficStateManager::SortResult::LessThanDistance( const SortResult& lA, const SortResult& lB )
{
    // DWARF (BrnSoundUnity CU): the body is one rw::math::vpu::operator<; ARTIST 0x82683270 is its VMX record
    // compare (vcmpgtfp. B > A, cr6 all-true).
    return lA.mfDistance < lB.mfDistance;
}

} // namespace Traffic
} // namespace Logic
} // namespace BrnSound
