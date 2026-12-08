#include "GameSource/Sound/Vehicles/BrnPlayerVehicleStateManager.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/Sound/Vehicles/BrnVehicleContentNames.h"   // K_SURFACES_BANK_NAME, K_IN_AIR_CONTENT_NAME, K_SKIDS_CONTENT_NAME
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"

// =============================================================================
// BrnSound::Vehicles::PlayerVehicleStateManager -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// This canonical home restores the player-car engine/vehicle sound-logic state
// manager constructed by StateManager::CreateStateMan @ 0x826A5B60, including its
// content banks, world-scene placement, state preparation, and per-frame attach path.
//
// Sources:
//   PlayerVehicleStateManager::CreateObject  @ 0x827022D8
//   PlayerVehicleStateManager::Prepare       @ 0x826EF428
//   PlayerVehicleStateManager::UpdateParams  @ 0x826EF7E8
//   PlayerVehicleStateManager::Release       @ 0x826EFBB8
//   PlayerVehicleStateManager::ctor          @ 0x82700BE8
//   PlayerVehicleStateManager::dtor          @ 0x82700D30
// DecFIGS supplies the registration names/ObjectIDs and declaration shape where
// ARTIST stripped the corresponding symbols.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{

// DWARF BrnPlayerVehicleStateManager.cpp:24 (no `extern` in the dump: internal linkage). A pointer variable, not a
// literal: ARTIST's Prepare loads it from .data 0x82F2CB8C (it holds the address of "_Passby", 0x820A9C98).
static const char* KPC_RESOURCE_EXT = "_Passby";

// DWARF BrnPlayerVehicleStateManager.cpp:27/:34/:35: the AEMS content names ResourcesAreReady registers (the strings are the
// ones Prepare's updating state looks up); K_SURFACES_BANK_NAME / K_IN_AIR_CONTENT_NAME / K_SKIDS_CONTENT_NAME come from
// BrnVehicleContentNames.h, which the effects that read them (SkidEffect) share.

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::PlayerVehicleStateManager()  ctor @ 0x82700BE8
//
//   result = CgsSound::Logic::StateManager::StateManager();   ; base ctor
//   *(result+144) = off_820AB608;                             ; (transient) +0x90 vtable
//   *result       = off_820B87A0;                             ; primary vtable @ +0
//   *(result+144) = off_820B8798;                             ; IResourceRequester vtable @ +0x90
//   *(result+152) = off_820B1738;                             ; VehicleStateManager base leg
//   <build seven content sub-objects at +0x42C..+0x47C, each {&off_820B3250,0,0}>
//   <seed scalar tail at +0x41C..+0x428>
//   <THREE global-static table init loops: dword_82FFB350[8]=0; qword_82FFB3C8[8]=self;
//    qword_82FFB380[8]=self; + qword_82FFB370/408/378 = &unk_83000000 sentinel>
//   return result;
//
// The host declaration expresses the secondary base through VehicleStateManager and
// names the seven Content members explicitly. Their constructors reproduce the seven
// refcounted sub-object initialisations; normal C++ member teardown supplies the
// reverse release order in the destructor.
// ---------------------------------------------------------------------------
PlayerVehicleStateManager::PlayerVehicleStateManager()
    : BrnSound::Vehicles::VehicleStateManager()
    , mSoundScene()
    , mCsisDeformationInterface()
    , mCsisBoostInterface()
    , mCsisSkidInterface()
    , mCsisInAirInteface()
    , mCsisSurfaces()
    , mCsisTurbo()
    , mCsisGearWhine()
{
    // DWARF cpp:52 (local liCount, :63); the PS3 line table (0x84F878..0x84F8EC) gives the order: the scene's
    // Construct (:61), one loop over the eight cars clearing the three per-car tables (:65 / :66 / :67), then
    // the four entry masks (:70 / :71 / :73 / :74). The tables are VehicleStateManager's static members.
    mSoundScene.Construct();                                          // :61
    for (u32 liCount = 0; liCount < KI_ACTIVE_RACE_CAR_COUNT; ++liCount)   // :63
    {
        mDesiredAssetIDs[liCount] = 0;                                // :65
        maLoadedAssets[liCount] = 0;                                  // :66
        mDesiredVehicleEntries[liCount] = 0;                          // :67
    }
    mAddedEntries.UnSetAll();                                         // :70
    mLoadedEntries.UnSetAll();                                        // :71
    mLoadedIsPlayer.UnSetAll();                                       // :73
    mDesiredIsPlayer.UnSetAll();                                      // :74
}

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::~PlayerVehicleStateManager()  @ 0x82700D30  (the X360 `vector deleting destructor`)
//
//   for each of the SEVEN content sub-objects (a1[285],a1[282],...,a1[267]):
//       a1[n] = &off_820B3250; if (a1[n+1]) CgsSound::Playback::Object::Release(...);  ; drop each bank
//   *a1 = off_820B66E4;
//   CgsSound::Logic::StateManager::RegisteredContent_4_int_::~ObjectPool(a1 + 12);     ; base pool teardown
//   *a1 = &off_820AA820;                                                               ; MemBase vtable
//
// The empty body is intentional: the host compiler emits reverse member destruction
// for the seven Content objects and then the VehicleStateManager/base teardown, which
// is the semantic equivalent of the explicit console deleting-destructor sequence.
// ---------------------------------------------------------------------------
// (implicit destructor: see the header)

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::CreateObject(u32)  @ 0x827022D8   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(1152, "PlayerVehicleStateManager", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(1152, "PlayerVehicleStateManager", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 1152-byte (0x480) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "PlayerVehicleStateManager" (off_82F2E880) and
// placement-constructs a PlayerVehicleStateManager into it. Both arms call the SAME
// size+ctor; the `a1` argument only selects the operator-new flavour (0/1). The
// factory CreateStateMan @ 0x826A5B60 calls this as createObject(0).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::StateManager* PlayerVehicleStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) PlayerVehicleStateManager();
    else
        return new (sTypeInfo.typeName, true) PlayerVehicleStateManager();
}

// ARTIST 0x82F2E87C: {1, name, &StateManager::sTypeInfo, &CreateObject}.
// The native descriptor and its CRT registration are distinct objects.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager> PlayerVehicleStateManager::sTypeInfo(
    1, "PlayerVehicleStateManager", &CgsSound::Logic::StateManager::sTypeInfo,
    &PlayerVehicleStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* PlayerVehicleStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

namespace
{
    struct PlayerVehicleStateManagerTypeRegistration
    {
        PlayerVehicleStateManagerTypeRegistration()
        {
            CgsSound::Logic::StateManager::AddToClassTypeInfoArray(&PlayerVehicleStateManager::sTypeInfo);
        }
    };
    static PlayerVehicleStateManagerTypeRegistration gPlayerVehicleStateManagerTypeRegistration;
}

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* PlayerVehicleStateManager::GetTypeInfo() const
{
    return GetStaticTypeInfo();
}

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::GetTypeName() const
//   The X360 leaf GetTypeName loads the tag string (off_82F2E880) used by
//   CreateObject's operator new -> returns the literal "PlayerVehicleStateManager".
// ---------------------------------------------------------------------------
const char* PlayerVehicleStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::Prepare()  @ 0x826EF428   (vtable +0x0C)
//
// X360 body: a switch on the +0x24 prepare-state (cases 0/5 -> 0, 1, 2, 3, 4):
//   state 1: Content::Construct + LoadAsset the player engine/component banks
//            (StateManager::GetContent feeds the per-component content);
//            SoundWorldScene::Prepare (the player 3D voice scene);
//   state 2: if (!Content::IsLoaded(...)) return 0;
//            mCpuMonitor = PerfMonCpu::AddMonitor("Player Car", 14, 0, 1.0, ...)
//   state 3: if (!StateManager::PrepareStates(...)) return 0;
//   state 4: return 1;
//
// The host body preserves that state machine: construct/load the component banks,
// wait for both direct and broker-registered content, create the CPU monitor, prepare
// the selected player-vehicle states, and only then report completion.
// ---------------------------------------------------------------------------
bool PlayerVehicleStateManager::Prepare()
{
    // The statement shape is ARTIST's (0x826EF428) and the DWARF call list (_compile/BrnSoundUnity.cpp:30227): each
    // Content is constructed from GetLogicModule(), the factory's name and a Name built from the literal, with no
    // locals in between; the readiness checks run in the order the interface members sit in memory.
    switch (GetPrepareState())
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
        mePrepareState = E_PREPARE_BEGIN;
        mCsisDeformationInterface.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("CrumpleCsis").GetValue());
        mCsisBoostInterface.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("BoostCsis").GetValue());
        mCsisSkidInterface.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("SkidsCsis").GetValue());
        mCsisInAirInteface.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("InAirCsis").GetValue());
        mCsisSurfaces.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("SurfaceCsis").GetValue());
        mCsisTurbo.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("TurboCsis").GetValue());
        mCsisGearWhine.Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
            CgsSound::Playback::Name("GearWhineCsis").GetValue());
        LoadAsset("sound\\aems\\surface_patch_bank.bundle", 0,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
        LoadAsset("sound\\aems\\InAir.bundle", 0,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
        LoadAsset("sound\\aems\\Skids.bundle", 0,
                  BrnSound::Logic::ResourceRegistrar::E_DATA);
        mSoundScene.Prepare(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule()), KPC_RESOURCE_EXT);
        // fall through
    case E_PREPARE_UPDATING:
    {
        mePrepareState = E_PREPARE_UPDATING;
        if (!mCsisBoostInterface.IsCreated() || !mCsisBoostInterface.IsLoaded())
            return false;
        if (!mCsisSkidInterface.IsCreated() || !mCsisSkidInterface.IsLoaded())
            return false;
        if (!mCsisInAirInteface.IsCreated() || !mCsisInAirInteface.IsLoaded())
            return false;
        if (!mCsisSurfaces.IsCreated() || !mCsisSurfaces.IsLoaded())
            return false;
        if (!mCsisTurbo.IsCreated() || !mCsisTurbo.IsLoaded())
            return false;
        if (!mCsisGearWhine.IsCreated() || !mCsisGearWhine.IsLoaded())
            return false;
        if (!mCsisDeformationInterface.IsCreated() || !mCsisDeformationInterface.IsLoaded())
            return false;

        const CgsSound::Logic::Content* lpSurfacesContent = GetContent(K_SURFACES_BANK_NAME);   // :199
        if (!lpSurfacesContent || !lpSurfacesContent->IsCreated() || !lpSurfacesContent->IsLoaded())
            return false;
        const CgsSound::Logic::Content* lpInAirContent = GetContent(K_IN_AIR_CONTENT_NAME);     // :207
        if (!lpInAirContent || !lpInAirContent->IsCreated() || !lpInAirContent->IsLoaded())
            return false;
        const CgsSound::Logic::Content* lpSkidsContent = GetContent(K_SKIDS_CONTENT_NAME);      // :215
        if (!lpSkidsContent || !lpSkidsContent->IsCreated() || !lpSkidsContent->IsLoaded())
            return false;
        miCpuMonitor = CgsDev::PerfMonCpu::AddMonitor("Player Car", CgsDev::E_PMP_14, false, 1.0f, true);
        // fall through
    }
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if (!PrepareStates(0x1BFF9, 1, 0x4481))
            return false;
        // fall through
    case E_PREPARE_FINISHED:
        mePrepareState = E_PREPARE_FINISHED;
        return true;
    default:
        return false;
    }
}

// ARTIST 0x826EFBB8.
bool PlayerVehicleStateManager::Release()
{
    mSoundScene.Release();
    return true;
}

// ---------------------------------------------------------------------------
// PlayerVehicleStateManager::ResourcesAreReady()  (IResourceRequester completion callback)
//
// The resource broker invokes this after the three AEMS bundles resolve. Each asset is
// registered under its ABI content name and constructed through the original AEMS
// factory, making the readiness checks in Prepare's updating state meaningful.
// ---------------------------------------------------------------------------
void PlayerVehicleStateManager::ResourcesAreReady()
{
    // Three unrolled registrations (ARTIST 0x826CA4E0; PS3 0x891378): the content names are the file-scope
    // Name constants the DWARF lists (BrnPlayerVehicleStateManager.cpp:27/:34/:35), each read from its
    // global for both the RegisterContent key and the Content::Construct name.
    CgsSound::Logic::Content* lpSurfaces = RegisterContent(K_SURFACES_BANK_NAME);
    lpSurfaces->Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
                          K_SURFACES_BANK_NAME.GetValue());
    CgsSound::Logic::Content* lpInAir = RegisterContent(K_IN_AIR_CONTENT_NAME);
    lpInAir->Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
                       K_IN_AIR_CONTENT_NAME.GetValue());
    CgsSound::Logic::Content* lpSkids = RegisterContent(K_SKIDS_CONTENT_NAME);
    lpSkids->Construct(GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
                       K_SKIDS_CONTENT_NAME.GetValue());
}

// DWARF cpp:286 (_compile/BrnSoundUnity.cpp:42921): lMonitor (:289) is the scoped CPU monitor and lPlayerIndex (:301)
// an int32_t; the interface is looked up again for each query (ARTIST 0x826EF7E8 repeats the GetBrnInputStructure
// chain before IsPlayerCarActive and before GetPlayerActiveRaceCarIndex), the per-car tables are read through their
// static members, and the free state's AttachInfo (:317) is built in place.
void PlayerVehicleStateManager::UpdateParams(f32 lfTimeStep)
{
    BrnSound::Logic::PerfMonHelper lMonitor(GetCpuMonitor());                         // :289
    mSoundScene.Update();
    CgsSound::Logic::StateManager::UpdateParams(mfTimeStepSimulation);

    if (static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetBrnInputStructure()
            ->GetVehicleInterface().IsPlayerCarActive())
    {
        s32 lPlayerIndex = static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())   // :301
            ->GetBrnInputStructure()->GetVehicleInterface().GetPlayerActiveRaceCarIndex();
        if (mDesiredAssetIDs[lPlayerIndex] != 0 && mDesiredIsPlayer.IsBitSet(lPlayerIndex)
            && maLoadedAssets[lPlayerIndex] == 0 && !mLoadedEntries.IsBitSet(lPlayerIndex))
        {
            CgsSound::Logic::State* lpFreeState = GetFreeState(0);                   // :309
            if (lpFreeState)
            {
                VehicleState::AttachInfo lAttachInfo;                                // :317
                lAttachInfo.Construct(mDesiredAssetIDs[lPlayerIndex], mDesiredVehicleEntries[lPlayerIndex],
                                      lPlayerIndex);
                lpFreeState->Attach(&lAttachInfo);
                if (KI_PRINT_CAR_LOADING_STATES)
                    BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                        << "] AUDIO LOAD: Attaching Player Car idx: " << lPlayerIndex << "\n";
            }
        }
    }
}

} // namespace Vehicles
} // namespace BrnSound
