#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/BrnAIVehicleStateManager.h"
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/BrnDebugComponent.h"   // BrnSound::Debug::DebugComponent::mLogCombined
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"   // EngineControl::GenerateEngineBundlePath / GenerateEngineRegistryResourceName
#include "rw/core/stdc/stdc.h"   // rw::core::stdc::ConvertI64ToA
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameSource/AttribSys/Generated/classes/vehicleengine.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"
#include "GameShared/GameClasses/Sound/Logic/CgsEnvironment.h"
#include "GameShared/GameClasses/Sound/Logic/CgsMicrophone.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysCollectionKey.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SharedClasses/Sound/Engines/BrnSoundLoopModelData.h"
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include <cstdio>
#include <cstring>
#define CGS_ARTIST_BRNAIVEHICLESTATEMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/BrnAIVehicleStateManager.cpp"
// =============================================================================
// BrnSound::Vehicles::AIVehicleStateManager -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
//
// Sources:
//   AIVehicleStateManager::CreateObject             @ 0x82702358
//   AIVehicleStateManager::Prepare                  @ 0x826EFC18
//   AIVehicleStateManager::PrepareAIEngineLoading   @ 0x826E2708
//   AIVehicleStateManager::ResourcesAreReady        @ 0x82684038
//   AIVehicleStateManager::UpdateParams             @ 0x826CA578
//   AIVehicleStateManager::UpdateVehicleLoading     @ 0x826B1C70
//   AIVehicleStateManager::GetFreeState             @ 0x826B1B28
//   AIVehicleStateManager::GetLoopModelContent      @ 0x826987A8
//   AIVehicleStateManager::GetDecelGinsuContent     @ 0x82698910
//   AIVehicleStateManager::GetTypeName              @ 0x82684028
//   AIVehicleStateManager::~AIVehicleStateManager   @ 0x82700FE0
//   ctor                                            @ 0x82700EB8 (export-set hole)
//   sTypeInfo registration                          @ 0x82C61D98 (CRT init bank)
// =============================================================================
#define CGS_ARTIST_BRNSOUNDLOGICMODULE_H_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModule.h"
#define KAC_ARTIST_ASSERT_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/BrnAIVehicleStateManager.h"

namespace BrnSound
{
namespace Vehicles
{

// DWARF BrnAIVehicleStateManager.cpp:26..:31 (external linkage in the dump). ARTIST .bss 0x830085D0 holds the VecFloat,
// filled by the CRT thunk 0x82C61D78 from the float 32400.0 at 0x8201C214. The selected attached-state instance
// (KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX, X360 dword_82F2CBD8) is shared with HybridExhaustControl's Closest AI TTY predicate.
VecFloat KF_CULLING_DISTANCE_FOR_AI = VecFloat( 32400.0f );   // :26
bool KI_DEBUG_PRINT_CLOSEST_AI_STATES = false;                // :28, byte_82FFB812
s32 KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX = -1;                // :29, X360 dword_82F2CBD8
bool KI_DEBUG_PRINT_CLOSEST_AI_SKIDS = false;                 // :31, byte_82FFB813

// DWARF BrnAIVehicleStateManager.cpp:33 / :56 (file-scope constants).
const s32 KI_NUMBER_OF_COMMON_AI_EXHAUSTS = 4;
const s32 KI_NUMBER_OF_AI_ENGINES = 5;

// DWARF BrnAIVehicleStateManager.cpp:36 (`extern const char *[5]`: external linkage, an array of NON-const pointers, which ARTIST
// reloads from .data 0x82F2CBDC at each use; read through tools/re/x360rd.py). The five authored AI engines.
const char* KAPC_DEBUG_AI_EXHAUST_NAME[KI_NUMBER_OF_AI_ENGINES] =
{
    "AIROD_EX",
    "AI_CIVIC_EX",
    "AI_GT_ENG",
    "AI_MUST_EX",
    "AI_F1_EX",
};

// DWARF BrnAIVehicleStateManager.cpp:46 (`const int32_t[5]`, no `extern` in the dump: internal to ARTIST's unity unit, where
// AIVehicleState::Attach reads it too; the header declares it extern for the standalone members). ARTIST .rdata 0x820AA4B4:
// the vehicleengine attribute-collection ids, which the console renders in decimal
// (rw::core::stdc::ConvertI64ToA(id, buf, 10)) and hashes with Attrib::StringToKey.
extern const s32 KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[KI_NUMBER_OF_AI_ENGINES] =
{
    563494,
    613976,
    565137,
    576566,
    564456,
};

// ---------------------------------------------------------------------------
// ctor @ 0x82700EB8 (export-set hole). CreateObject @0x82702358 `bl`s it into an
// 880-byte block; the dtor @0x82700FE0 unwinds exactly the base content pool and
// the 60 Content sub-objects (5x10 loop, 5 accel, 5 decel), so the ctor is the
// VehicleStateManager base construction + the 60 Content default constructions +
// the loading state at BEGIN.
// ---------------------------------------------------------------------------
AIVehicleStateManager::AIVehicleStateManager()
    : BrnSound::Vehicles::VehicleStateManager()
{
    // ARTIST 0x82700EB8 stores the state (+0x98) after the content arrays, as a body statement.
    meAIEngineLoadingState = E_AI_ENGINE_LOADING_BEGIN;
}

// ---------------------------------------------------------------------------
// ~AIVehicleStateManager @ 0x82700FE0: releases maGinsuDecelContentSpecs[4..0],
// maGinsuAccelContentSpecs[4..0], maLoopContentSpecs[49..0] (each `&off_820B3250 ;
// Release if refcount hits 0`), then the base RegisteredContent pool. The host
// compiler emits the same reverse member destruction from the Content destructor.
// ---------------------------------------------------------------------------
// (implicit destructor: see the header)

// CreateObject @ 0x82702358: MemBase::operator new(880, "AIVehicleStateManager",
// flavour) + ctor; the int argument only picks the operator-new flavour.
CgsSound::Logic::StateManager* AIVehicleStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) AIVehicleStateManager();
    else
        return new (sTypeInfo.typeName, true) AIVehicleStateManager();
}

// Descriptor 0x82F2E88C: {ObjectID 2, "AIVehicleStateManager", base
// StateManager::sTypeInfo (0x82F2FAA0), &CreateObject @0x82702358}.
// The native descriptor and its CRT registration are distinct objects.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> AIVehicleStateManager::sTypeInfo(
    2, "AIVehicleStateManager", &CgsSound::Logic::StateManager::sTypeInfo,
    &AIVehicleStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* AIVehicleStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

namespace
{
    struct AIVehicleStateManagerTypeRegistration
    {
        AIVehicleStateManagerTypeRegistration()
        {
            CgsSound::Logic::StateManager::AddToClassTypeInfoArray(&AIVehicleStateManager::sTypeInfo);
        }
    };
    static AIVehicleStateManagerTypeRegistration gAIVehicleStateManagerTypeRegistration;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* AIVehicleStateManager::GetTypeInfo() const
{
    return GetStaticTypeInfo();
}

// @ 0x82684028: `lwz r3, off_82F2E890` -> the descriptor's name.
const char* AIVehicleStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::Prepare()  @ 0x826EFC18   (vtable +0x0C)
//
//   switch (mePrepareState) {
//     case 0: case 5: mePrepareState = 0;
//             miCpuMonitor = PerfMonCpu::AddMonitor("AI Cars", 14, 0, 1.0, r7, 1);
//     case 1: mePrepareState = 1; if (!PrepareAIEngineLoading()) return 0;
//     case 2: mePrepareState = 2;
//     case 3: mePrepareState = 3; if (!StateManager::PrepareStates(this, 16920, 3, 0)) return 0;
//     case 4: mePrepareState = 4; return 1;
//     default: return 0; }
// ---------------------------------------------------------------------------
bool AIVehicleStateManager::Prepare()
{
    switch ( mePrepareState )
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        miCpuMonitor = CgsDev::PerfMonCpu::AddMonitor( "AI Cars", CgsDev::E_PMP_14, false, 1.0f, true );
        // fall through
    case E_PREPARE_BEGIN:
        mePrepareState = E_PREPARE_BEGIN;
        if ( !PrepareAIEngineLoading() )
            return false;
        // fall through
    case E_PREPARE_UPDATING:
        mePrepareState = E_PREPARE_UPDATING;
        // fall through
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if ( !PrepareStates( KI_AI_STATE_EFFECT_MASK, KI_NUMBER_OF_AUDIO_AI_CAR_STATES, 0 ) )
            return false;
        // fall through
    case E_PREPARE_FINISHED:
        mePrepareState = E_PREPARE_FINISHED;
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::PrepareAIEngineLoading()  @ 0x826E2708  (DWARF cpp:167)
//
// The seven-state loader over meAIEngineLoadingState (this+0x98). Shape from the DWARF scope list
// (_compile/BrnSoundUnity.cpp:31236) and the PS3 line table (0x8960D8, BrnAIVehicleStateManager.cpp:167..:340):
// every stage walks the five engines with a uint16_t counter (lCnt, :178 / :215 / :247 / :306), the engine name and
// the attribute id come from the class's two debug tables (KAPC_DEBUG_AI_EXHAUST_NAME :36, KAI_DEBUG_AI_EXHAUST_ENTITY_KEY
// :46), and the bundle path / registry resource name are EngineControl's header-inline helpers.
//   0 BEGIN: StrnCpy the name (its "String too long" assert), bundle path, LoadAsset(attrib asset), LoadAsset("%sRegistry").
//   1 WAITING_FOR_LOAD_ATTRIB: return false (ResourcesAreReady moves 1 -> 2).
//   2 BEGIN_LOADING_ENGINE_COMPONENTS: the vehicleengine attributes of the decimal id's key; assert LoopModel() is set and
//     not empty ("Bad Engine Data", :231 / :232); LoadAsset(bundle, LoopModel()).
//   3 WAITING_LOADING_ENGINE_COMPONENTS: return false (ResourcesAreReady 3 -> 4).
//   4 CREATING_CONTENT_SPECS: AddRegistry(name, true); GetAsset(bundle, LoopModel()) as a ResourcePtr<LoopModelData>;
//     lVoiceSpecName; assert muNumOfPartials <= KI_MAX_LOOPS (:272); the loop specs, then the accel and decel Ginsu specs.
//   5 WAITING_FOR_CONTENT_SPECS: every created loop spec and both Ginsu specs of every engine must be loaded.
//   6 FINISHED: return true.   default: return false.
// ---------------------------------------------------------------------------
bool AIVehicleStateManager::PrepareAIEngineLoading()
{
    switch ( meAIEngineLoadingState )
    {
    case E_AI_ENGINE_LOADING_BEGIN:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_BEGIN;
        for ( u16 lCnt = 0; lCnt < KI_NUMBER_OF_AI_ENGINES; ++lCnt )                           // :178
        {
            char lacPath[64];                                                                  // :181
            char lEngineComponentName[64];                                                     // :182
            char lacRegistryResourceName[64];                                                  // :183
            CgsCore::StrnCpy( lEngineComponentName, KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], sizeof( lEngineComponentName ) );
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath( KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], lacPath );
            LoadAsset( lacPath, KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], BrnSound::Logic::ResourceRegistrar::E_ATTRIBSYS );
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineRegistryResourceName(
                KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], lacRegistryResourceName );
            LoadAsset( lacPath, lacRegistryResourceName, BrnSound::Logic::ResourceRegistrar::E_DATA );
        }
        // fall through
    case E_AI_ENGINE_LOADING_WAITING_FOR_LOAD_ATTRIB:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_WAITING_FOR_LOAD_ATTRIB;
        return false;

    case E_AI_ENGINE_LOADING_BEGIN_LOADING_ENGINE_COMPONENTS:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_BEGIN_LOADING_ENGINE_COMPONENTS;
        for ( u16 lCnt = 0; lCnt < KI_NUMBER_OF_AI_ENGINES; ++lCnt )                           // :215
        {
            char lacTemp[512];                                                                 // :218
            rw::core::stdc::ConvertI64ToA( KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[lCnt], lacTemp, 10 );
            // DWARF types lKey `Attribute::Key`; ARTIST passes StringToKey's whole doubleword to the Key constructor
            // (0x826E2760: `mr r4,r3`, no zero-extension; the tree's Attribute::Key typedef is the 32-bit PS3 width).
            u64 lKey = Attrib::StringToKey( lacTemp );                                         // :220
            Attrib::Gen::vehicleengine lVehicleEngineAttributes( lKey, 0 );                    // :222
            char lacPath[64];                                                                  // :224
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath( KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], lacPath );
            CGS_ASSERT_STREAM_AT( lVehicleEngineAttributes.LoopModel() != 0, "Bad Engine Data",
                                  CGS_ARTIST_BRNAIVEHICLESTATEMANAGER_FILE, 231 );
            CGS_ASSERT_STREAM_AT( std::strcmp( lVehicleEngineAttributes.LoopModel(), "" ) != 0, "Bad Engine Data",
                                  CGS_ARTIST_BRNAIVEHICLESTATEMANAGER_FILE, 232 );
            LoadAsset( lacPath, lVehicleEngineAttributes.LoopModel(), BrnSound::Logic::ResourceRegistrar::E_DATA );
        }
        // fall through
    case E_AI_ENGINE_LOADING_WAITING_LOADING_ENGINE_COMPONENTS:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_WAITING_LOADING_ENGINE_COMPONENTS;
        return false;

    case E_AI_ENGINE_LOADING_CREATING_CONTENT_SPECS:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_CREATING_CONTENT_SPECS;
        for ( u16 lCnt = 0; lCnt < KI_NUMBER_OF_AI_ENGINES; ++lCnt )                           // :247
        {
            char lacTemp[512];                                                                 // :250
            rw::core::stdc::ConvertI64ToA( KAI_DEBUG_AI_EXHAUST_ENTITY_KEY[lCnt], lacTemp, 10 );
            u64 lKey = Attrib::StringToKey( lacTemp );                                         // :252 (width: see :220)
            Attrib::Gen::vehicleengine lVehicleEngineAttributes( lKey, 0 );                    // :254
            AddRegistry( KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], true );                             // :257
            char lacPath[64];                                                                  // :259
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath( KAPC_DEBUG_AI_EXHAUST_NAME[lCnt], lacPath );
            CgsResource::ResourcePtr<BrnSound::Vehicles::Engines::LoopModelData> lLoopModelData(   // :266
                GetAsset( lacPath, lVehicleEngineAttributes.LoopModel() ) );
            const CgsSound::Playback::Name lVoiceSpecName( "LoopVoiceSpec" );                  // :268
            u32 liNumberOfLoops = lLoopModelData->muNumOfPartials;                             // :270
            CGS_ASSERT_AT( liNumberOfLoops <= static_cast<u32>( KI_MAX_LOOPS ),
                           "liNumberOfLoops <= BrnSound::Vehicles::Engines::DualGinsuEffect::KI_MAX_LOOPS",
                           CGS_ARTIST_BRNAIVEHICLESTATEMANAGER_FILE, 272 );
            for ( u16 lLoopCount = 0; lLoopCount < liNumberOfLoops; ++lLoopCount )             // :275
            {
                maLoopContentSpecs[lCnt][lLoopCount].Construct(                                // :280
                    GetLogicModule(), CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue(),
                    lLoopModelData->mpaPartials[lLoopCount].mWaveName.GetValue() );
            }
            maGinsuAccelContentSpecs[lCnt].Construct(                                          // :288
                GetLogicModule(), CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue(),
                CgsSound::Playback::Name( lVehicleEngineAttributes.GinsuFileAccel() ).GetValue() );
            maGinsuDecelContentSpecs[lCnt].Construct(                                          // :295
                GetLogicModule(), CgsSound::Playback::GenericRwacFactory::SK_NAME.GetValue(),
                CgsSound::Playback::Name( lVehicleEngineAttributes.GinsuFileDecel() ).GetValue() );
        }
        // fall through
    case E_AI_ENGINE_LOADING_WAITING_FOR_CONTENT_SPECS:
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_WAITING_FOR_CONTENT_SPECS;
        for ( u16 lCnt = 0; lCnt < KI_NUMBER_OF_AI_ENGINES; ++lCnt )                           // :306
        {
            for ( u32 liLoop = 0; liLoop < KI_MAX_LOOPS && maLoopContentSpecs[lCnt][liLoop].IsCreated(); ++liLoop )   // :308
            {
                if ( !maLoopContentSpecs[lCnt][liLoop].IsLoaded() )
                    return false;
            }
            if ( !maGinsuAccelContentSpecs[lCnt].IsLoaded() )
                return false;
            if ( !maGinsuDecelContentSpecs[lCnt].IsLoaded() )
                return false;
        }
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_FINISHED;
        return true;

    case E_AI_ENGINE_LOADING_FINISHED:
        return true;

    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::ResourcesAreReady()  @ 0x82684038
//   assert(state == WAITING_FOR_LOAD_ATTRIB || state == WAITING_LOADING_ENGINE_COMPONENTS)
//   1 -> 2 ; 3 -> 4   (BrnAIVehicleStateManager.cpp:354)
// ---------------------------------------------------------------------------
void AIVehicleStateManager::ResourcesAreReady()
{
    CGS_ASSERT_AT( meAIEngineLoadingState == E_AI_ENGINE_LOADING_WAITING_FOR_LOAD_ATTRIB
                || meAIEngineLoadingState == E_AI_ENGINE_LOADING_WAITING_LOADING_ENGINE_COMPONENTS,
        "E_AI_ENGINE_LOADING_WAITING_FOR_LOAD_ATTRIB == meAIEngineLoadingState || E_AI_ENGINE_LOADING_WAITING_LOADING_ENGINE_COMPONENTS == meAIEngineLoadingState",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../Sound/Vehicles/BrnAIVehicleStateManager.cpp", 354 /* ARTIST 0x82684068 */);


    if ( meAIEngineLoadingState == E_AI_ENGINE_LOADING_WAITING_FOR_LOAD_ATTRIB )
    {
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_BEGIN_LOADING_ENGINE_COMPONENTS;
    }
    else if ( meAIEngineLoadingState == E_AI_ENGINE_LOADING_WAITING_LOADING_ENGINE_COMPONENTS )
    {
        meAIEngineLoadingState = E_AI_ENGINE_LOADING_CREATING_CONTENT_SPECS;
    }

    // [DIAG] NOT IN THE X360 BINARY -- BRN_AI_SOUND_DIAG

}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::UpdateParams(f32)  @ 0x826CA578  (vtable +0x18; DWARF cpp:378)
//
// Locals and statement order from the DWARF scope list (_compile/BrnSoundUnity.cpp:42980) and the PS3 line table
// (0x8D9574, BrnAIVehicleStateManager.cpp:382..:512): the whole body sits in one `if (mePrepareState == FINISHED)`
// block; lMonitor (:385) is the scoped CPU monitor, lpInput (:393) / lVehicleInterface (:394) the input lookup,
// lePlayerActiveRaceCarIndex (:399), the car loop (:420), lpAIRaceCarData (:430) / lpVehicleState (:432), the
// distance test lfDistanceBetweenPlayer (:458) against the extern VecFloat KF_CULLING_DISTANCE_FOR_AI (:26,
// ARTIST .bss 0x830085D0, filled by the CRT thunk 0x82C61D78), the free-state arm (:438 / :443 lAttachInfo) and
// the debug block (:476 lpCurrentState, :477 lpCurrentClosest, :507 lDebugInterface, :508 lDebugRender,
// :510 lPositionToDraw).
// ---------------------------------------------------------------------------
void AIVehicleStateManager::UpdateParams( f32 lfTimeStep )
{
    if ( mePrepareState == E_PREPARE_FINISHED )
    {
        BrnSound::Logic::PerfMonHelper lMonitor( GetCpuMonitor() );                         // :385
        CgsSound::Logic::StateManager::UpdateParams( mfTimeStepSimulation );

        BrnSound::Module::Io::LogicInputBuffer* lpInput =                                   // :393
            static_cast<BrnSound::Module::SoundLogicModule*>( GetLogicModule() )->GetBrnInputStructure();
        const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lVehicleInterface =  // :394
            lpInput->GetVehicleInterface();
        CGS_ASSERT_AT( lpInput != 0, "lpInput", CGS_ARTIST_BRNAIVEHICLESTATEMANAGER_FILE, 397 );

        EActiveRaceCarIndex lePlayerActiveRaceCarIndex =                                    // :399
            lVehicleInterface.IsPlayerCarActive() ? lVehicleInterface.GetPlayerActiveRaceCarIndex()
                                                  : E_ACTIVE_RACE_CAR_INDEX_INVALID;

        UpdateVehicleLoading( lePlayerActiveRaceCarIndex );                                 // :410

        if ( IsDataLoaded() )                                                               // :413
        {
            for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;     // :420
                  leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex )
            {
                if ( leActiveRaceCarIndex != lePlayerActiveRaceCarIndex                     // :423
                     && lVehicleInterface.IsRaceCarActive( leActiveRaceCarIndex )
                     && mDesiredAssetIDs[leActiveRaceCarIndex] != 0 )
                {
                    // DWARF types the local `VehicleData *` (non-const) over the interface's const getter.
                    VehicleData* lpAIRaceCarData =                                          // :430
                        const_cast<VehicleData*>( lVehicleInterface.GetRaceCarState( leActiveRaceCarIndex ) );
                    VehicleState* lpVehicleState =                                          // :432
                        static_cast<VehicleState*>( GetStateObj( lpAIRaceCarData ) );
                    if ( lpVehicleState == 0 )                                              // :435
                    {
                        CgsSound::Logic::State* lpVehicleState = GetFreeState( lpAIRaceCarData );   // :438
                        if ( lpVehicleState )
                        {
                            VehicleState::AttachInfo lAttachInfo;                           // :443
                            lAttachInfo.Construct( mDesiredAssetIDs[leActiveRaceCarIndex],
                                                   mDesiredVehicleEntries[leActiveRaceCarIndex],
                                                   leActiveRaceCarIndex );
                            lpVehicleState->Attach( &lAttachInfo );                         // :447
                            return;
                        }
                    }
                    else
                    {
                        VecFloat lfDistanceBetweenPlayer =                                  // :458
                            rw::math::vpu::MagnitudeSquared(
                                GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                                    CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                                    CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 )->GetCurPosition()
                                - lpAIRaceCarData->mTransform.Pos() );
                        if ( lfDistanceBetweenPlayer > KF_CULLING_DISTANCE_FOR_AI )         // :463
                            lpVehicleState->Detach();                                       // :465
                    }
                }
            }

            KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX = -1;
            if ( KI_DEBUG_PRINT_CLOSEST_AI_STATES || KI_DEBUG_PRINT_CLOSEST_AI_SKIDS )     // :473
            {
                VehicleState* lpCurrentState = static_cast<VehicleState*>( GetHeadState() );   // :476
                VehicleState* lpCurrentClosest = 0;                                         // :477
                while ( lpCurrentState )
                {
                    if ( lpCurrentState->IsAttached() )
                    {
                        if ( lpCurrentClosest == 0
                             || rw::math::vpu::MagnitudeSquared(
                                    lpCurrentState->GetVehicleData()->mTransform.Pos()
                                    - GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                                          CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                                          CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 )->GetCurPosition() )
                                < rw::math::vpu::MagnitudeSquared(
                                    lpCurrentClosest->GetVehicleData()->mTransform.Pos()
                                    - GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                                          CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                                          CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 )->GetCurPosition() ) )
                        {
                            lpCurrentClosest = lpCurrentState;
                        }
                    }
                    lpCurrentState = static_cast<VehicleState*>( lpCurrentState->GetNextState() );
                }

                if ( lpCurrentClosest )
                {
                    KI_DEBUG_PRINT_CLOSEST_AI_STATES_IDX = lpCurrentClosest->GetInstanceID();
                    CgsDev::DebugInterface lDebugInterface;                                 // :507
                    CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();        // :508
                    rw::math::vpu::Vector3 lPositionToDraw =                                // :510
                        lpCurrentClosest->GetVehicleData()->mTransform.Pos()
                        + rw::math::vpu::Vector3( 0.0f, 3.0f, 0.0f );
                    // ARTIST 0x826CA898: the colour word 0xFF00FFA0 (red in the low byte).
                    lDebugRender.DrawSphere( lPositionToDraw, 2.0f, rw::RGBA( 0xA0, 0xFF, 0x00, 0xFF ) );
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::UpdateVehicleLoading(EActiveRaceCarIndex)  @ 0x826B1C70  (DWARF cpp:614)
//
// Walks the eight active-race-car slots of the module-wide VehicleStateManager
// tables (X360 globals: qword_82FFB380 desired ids, qword_82FFB3C8 attached ids,
// qword_82FFB370 added mask, qword_82FFB3C0 desired-player mask, qword_82FFB408
// attached mask, qword_82FFB378 attached-player mask -- the names Nathan V.'s
// AddEntry / OnAssetLoaded / OnAssetUnloaded reconstructions gave them) and, per
// slot, with the console's own TTY strings:
//   a) attached && !attachedPlayer && desiredPlayer
//        -> "OnAssetUnloaded becahse desired is player and loaded is not. Car idx"
//   b) attachedId != desiredId && attached
//        -> "OnAssetUnloaded because desired does not mach loaded. Car idx"
//   c) desiredId != 0 && !desiredPlayer && attachedId == 0 && !attached
//        -> "OnAssetLoaded because desired does mach loaded. Car idx"
//           OnAssetLoaded(desiredId, i, false): the AI engines are preloaded, so an
//           AI entry counts as loaded the moment it is desired, and the game gets
//           its AudioCarDataLoadedEvent straight away.
// The player index argument is not read by the console body (r4 is dead).
// ---------------------------------------------------------------------------
void AIVehicleStateManager::UpdateVehicleLoading( EActiveRaceCarIndex lePlayerActiveRaceCarIndex )
{
    // DWARF cpp:616 leActiveRaceCarIndex; the statics are the class's own tables (BrnVehicleStateManager.cpp:36..:44),
    // read directly (the PS3 line table, 0x8D750C, runs the BitArray asserts of CgsBitArray.h:193 at each test).
    for ( EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
          leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex )
    {
        // :620 .. :628
        if ( mLoadedEntries.IsBitSet( leActiveRaceCarIndex ) && !mLoadedIsPlayer.IsBitSet( leActiveRaceCarIndex )
             && mDesiredIsPlayer.IsBitSet( leActiveRaceCarIndex ) )
        {
            if ( KI_PRINT_CAR_LOADING_STATES )
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "AIVehicleStateManager::UpdateVehicleLoading OnAssetUnloaded becahse desired is player and loaded is not. Car idx"
                    << leActiveRaceCarIndex << "\n";
            }
            OnAssetUnloaded( maLoadedAssets[leActiveRaceCarIndex], leActiveRaceCarIndex );
        }

        // :631 .. :638
        if ( mDesiredAssetIDs[leActiveRaceCarIndex] != maLoadedAssets[leActiveRaceCarIndex]
             && mLoadedEntries.IsBitSet( leActiveRaceCarIndex ) )
        {
            if ( KI_PRINT_CAR_LOADING_STATES )
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "AIVehicleStateManager::UpdateVehicleLoading OnAssetUnloaded because desired does not mach loaded. Car idx"
                    << leActiveRaceCarIndex << "\n";
            }
            OnAssetUnloaded( maLoadedAssets[leActiveRaceCarIndex], leActiveRaceCarIndex );
        }

        // :641 .. :657
        if ( mDesiredAssetIDs[leActiveRaceCarIndex] != 0 && !mDesiredIsPlayer.IsBitSet( leActiveRaceCarIndex )
             && maLoadedAssets[leActiveRaceCarIndex] == 0 && !mLoadedEntries.IsBitSet( leActiveRaceCarIndex ) )
        {
            if ( KI_PRINT_CAR_LOADING_STATES )
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "AIVehicleStateManager::UpdateVehicleLoading OnAssetLoaded because desired does mach loaded. Car idx"
                    << leActiveRaceCarIndex << "\n";
            }
            OnAssetLoaded( mDesiredAssetIDs[leActiveRaceCarIndex], leActiveRaceCarIndex, false );
        }
    }
}

// ---------------------------------------------------------------------------
// AIVehicleStateManager::GetFreeState(void*)  @ 0x826B1B28  (vtable +0x14; DWARF cpp:540)
//
// DWARF locals (_compile/BrnSoundUnity.cpp:35717): lpNewAIRaceCarData VehicleData* (:543), lfDistanceBetweenAIAndPlayer
// VecFloat (:545), lpState State* (:558), lAIVechicleIterator VehicleState* (:568) and the scalar
// lfDistanceBetweenAttachedAIAndPlayer f32 (:574: the VecFloat converts through operator float, ARTIST stores
// the lane through the stack and splats it again for the compare).
//   - no state of this manager farther than KF_CULLING_DISTANCE_FOR_AI of the listener is handed out;
//   - the first detached state is returned;
//   - else an attached state whose car is farther from the listener than the candidate is detached and returned.
// ---------------------------------------------------------------------------
CgsSound::Logic::State* AIVehicleStateManager::GetFreeState( void* lpvObjectPtr )
{
    VehicleData* lpNewAIRaceCarData = static_cast<VehicleData*>( lpvObjectPtr );             // :543
    VecFloat lfDistanceBetweenAIAndPlayer =                                                   // :545
        rw::math::vpu::MagnitudeSquared(
            GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 )->GetCurPosition()
            - lpNewAIRaceCarData->mTransform.Pos() );
    if ( lfDistanceBetweenAIAndPlayer > KF_CULLING_DISTANCE_FOR_AI )
        return 0;

    CgsSound::Logic::State* lpState = GetHeadState();                                         // :558
    while ( lpState )
    {
        if ( !lpState->IsAttached() )
            return lpState;
        lpState = lpState->GetNextState();
    }

    VehicleState* lAIVechicleIterator = static_cast<VehicleState*>( GetHeadState() );         // :568
    while ( lAIVechicleIterator )
    {
        if ( lAIVechicleIterator->IsAttached() )
        {
            f32 lfDistanceBetweenAttachedAIAndPlayer =                                  // :574
                rw::math::vpu::MagnitudeSquared(
                    GetLogicModule()->GetEnvironment().GetMicrophoneSystem().GetMicrophone(
                        CgsSound::Logic::MicrophoneSystem::E_MIC_PLAYER,
                        CgsSound::Logic::MicrophoneSystem::E_PLAYER_1 )->GetCurPosition()
                    - lAIVechicleIterator->GetVehicleData()->mTransform.Pos() );
            if ( lfDistanceBetweenAttachedAIAndPlayer > lfDistanceBetweenAIAndPlayer )
            {
                if ( lAIVechicleIterator->Detach() )
                    return lAIVechicleIterator;
            }
        }
        lAIVechicleIterator = static_cast<VehicleState*>( lAIVechicleIterator->GetNextState() );
    }
    return 0;
}

// ---------------------------------------------------------------------------
// GetLoopModelContent @ 0x826987A8 / GetDecelGinsuContent @ 0x82698910 /
// GetAccelGinsuContent (DWARF h:168, the "12*(i+63)" row of the same pattern).
// ---------------------------------------------------------------------------
const CgsSound::Logic::Content* AIVehicleStateManager::GetLoopModelContent( s32 liAIEngineIndex, u32 lLoopIndex )
{
    CGS_ASSERT_AT( liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES,
        "liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES",
            KAC_ARTIST_ASSERT_FILE, 150 /* ARTIST 0x826987E0 */);

    CGS_ASSERT_AT( lLoopIndex < static_cast<u32>( KI_MAX_LOOPS ),
        "lLoopIndex < BrnSound::Vehicles::Engines::DualGinsuEffect::KI_MAX_LOOPS",
            KAC_ARTIST_ASSERT_FILE, 151 /* ARTIST 0x82698804 */);

    const CgsSound::Logic::Content* lpContent = &maLoopContentSpecs[liAIEngineIndex][lLoopIndex];
    CGS_ASSERT_AT( lpContent->IsLoaded(),
        "maLoopContentSpecs[liAIEngineIndex][lLoopIndex].IsLoaded()",
            KAC_ARTIST_ASSERT_FILE, 152 /* ARTIST 0x82698858 */);

    return lpContent;
}

const CgsSound::Logic::Content* AIVehicleStateManager::GetAccelGinsuContent( s32 liAIEngineIndex )
{
    CGS_ASSERT_AT( liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES,
                   "liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES",
                   KAC_ARTIST_ASSERT_FILE, 170 );   // ARTIST 0x826988AC
    const CgsSound::Logic::Content* lpContent = &maGinsuAccelContentSpecs[liAIEngineIndex];
    CGS_ASSERT_AT( lpContent->IsLoaded(), "maGinsuAccelContentSpecs[liAIEngineIndex].IsLoaded()",
                   KAC_ARTIST_ASSERT_FILE, 171 );   // ARTIST 0x826988F0
    return lpContent;
}

const CgsSound::Logic::Content* AIVehicleStateManager::GetDecelGinsuContent( s32 liAIEngineIndex )
{
    CGS_ASSERT_AT( liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES,
        "liAIEngineIndex >= 0 && liAIEngineIndex < KI_NUMBER_OF_AUDIO_AI_ENGINES",
            KAC_ARTIST_ASSERT_FILE, 188 /* ARTIST 0x82698944 */);

    const CgsSound::Logic::Content* lpContent = &maGinsuDecelContentSpecs[liAIEngineIndex];
    CGS_ASSERT_AT( lpContent->IsLoaded(),
        "maGinsuDecelContentSpecs[liAIEngineIndex].IsLoaded()",
            KAC_ARTIST_ASSERT_FILE, 189 /* ARTIST 0x82698988 */);

    return lpContent;
}

} // namespace Vehicles
} // namespace BrnSound

#undef KAC_ARTIST_ASSERT_FILE
