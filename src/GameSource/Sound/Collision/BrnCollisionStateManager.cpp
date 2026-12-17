#include "GameSource/Sound/Collision/BrnCollisionStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId::SetPartIndex (glass / hinge part ids)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // Prepare: the "Collisions" CPU monitor
#include "GameShared/GameClasses/Sound/IO/CgsMessage.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"
#include "GameSource/Director/Camera/Camera.h"
#include "GameSource/Director/Camera/Utils/CameraUtils.h"
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"
#include "GameSource/Physics/ContactSpies/BrnContactSpyInterface.h"
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"   // DeformationState (RaceCarCache::Update)
#include "GameSource/Sound/Collision/BrnCollisionState.h"
#include "GameSource/GameState/BrnGameStateModuleIO.h"   // GameModeOutputInterface (MapGameModesToBinFlags)
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnMessageData.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"   // VehicleState::SetCollisionOccured (PlayCollision)
#include "GameSource/World/BrnEntityTypes.h"   // BrnWorld::E_ENTITYTYPE_* (the car-part contact builder)
#include "GameSource/Sound/Vehicles/Traffic/BrnTrafficStateManager.h"   // Traffic::TrafficStateManager::TrafficClassToSize
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define KAC_BRNCOLLISIONSTATEMANAGER_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Collision/BrnCollisionStateManager.cpp"  // ARTIST 0x820AD1F0
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vectorintrinsics.h>
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"
#define CGS_ARTIST_CGSSTRINGUTILS_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Collision/BrnCollisionStateManager.cpp"
#define CGS_ARTIST_FILE_BRNCOLLISIONFRAMEINFORMATION_H "..\\..\\..\\GameSource\\Sound/Collision/BrnCollisionFrameInformation.h"
// =============================================================================
// BrnSound::Logic::Collision::CollisionStateManager -- out-of-line bodies.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// This canonical home brings up the collision/crash manager's resource binding,
// contact import, material/bin resolution, state allocation, and authored playback.
//
// Sources:
//   CollisionStateManager::CreateObject  @ 0x82701FA8  (real)
//   CollisionStateManager::Prepare       @ 0x826F8B78
//   CollisionStateManager::ctor          @ 0x826FFAC0
//   CollisionStateManager::dtor          @ 0x826FFD48
//   CollisionStateManager::ResourcesAreReady @ 0x826D3788
//   CollisionStateManager::Notify        @ 0x826F8E68
// GetTypeInfo / GetTypeName / GetStaticTypeInfo / GetResourceRegistrar are
// reconstructed from the established in-tree RTTI pattern + the sibling
// BrnEffectObject::GetResourceRegistrar @ 0x82696850. GetTypeName returns the
// "CollisionStateManager" literal (off_82F2F950, the tag CreateObject's operator
// new uses).
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

// DecFIGS BrnCollisionStateManager.cpp:79..122; ARTIST 0x82FFB8F0..B92C.
s32 KI_DEBUG_DETACHING = 0;
s32 KI_DEBUG_SAMPLE_ID_TO_PLAY_LARGE = 0;
s32 KI_DEBUG_SAMPLE_ID_TO_PLAY_SMALL = -1; // 0x82F2CF00
s32 KI_DEBUG_PIPELINE_TOPLAY = 1;         // 0x82F2CF04
s32 KI_DEBUG_FILTER_MATERIAL = 0;
s32 KI_DEBUG_FILTER_ACTION = 0;
s32 KI_DEBUG_PRINT_COLLISION_BINS = 0; // registered, no original exported reader
s32 KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE = 0;
s32 KI_DEBUG_SPAWN_LOTS_OF_SAMPLES = 0;
s32 KI_DEBUG_SPEW_ORIENTATION = 0;
s32 KI_DEBUG_DRAW_ORIENATION_BOX = 0; // original spelling
s32 KI_DEBUG_SPEW_PROP_LOOKUP_FAULTS = 0;
s32 KI_DEBUG_SPEW_ALL_INPUT_COLLISIONS = 0;
s32 KI_DEBUG_CULL_AGAINST_PLAYING = 0;
s32 KI_DEBUG_FILTER_NO_COLLISION = 0;
s32 KI_DEBUG_FILTER_NO_PROPS = 0;
s32 KI_DEBUG_FILTER_NO_BODY_PARTS = 0;
s32 KI_DEBUG_FILTER_NO_GLASS = 0;
f32 KF_FASTEST_COLLISION = 200.0f;   // 0x82F2CEF8
f32 KF_BIGGEST_THING_MASS = 1600.0f; // 0x82F2CEFC
// ARTIST CRT 0x82C63230..48 computes this ONCE; editing either menu operand
// later does not recompute the derived value read by every contact builder.
f32 KF_BIGGEST_COLLISION_IN_SECOND = KF_BIGGEST_THING_MASS * KF_FASTEST_COLLISION; // 0x830083E0

// DWARF BrnCollisionStateManager.cpp:92 `Name[1] K_CollisionSpliceBanks;` (no `extern` in the dump: internal linkage). ARTIST
// 0x83005F24 holds the interned name (a dynamic initializer, .data), read at Prepare 0x826F8CF4.
static CgsSound::Playback::Name K_CollisionSpliceBanks[E_COLLISION_SPLICE_BANK_MAX] =
{
    CgsSound::Playback::Name("CollisionSpliceBank")
};

const char* const KAPC_ORIENTATION_NAMES[5] = {"Front", "Side", "Rear", "Roof", "Bottom"};
// The original action lookup runs into the shared "False" slot for bit six.
const char* const KAPC_ACTION_NAMES[7] = {"Collision", "Detach", "Hinging", "HingeOpen", "HingeClose", "Cracking", "False"};
const char* const KAPC_IMPACT_TIME_NAMES[2] = {"False", "True"};
const char* const KAPC_FATALITY_NAMES[3] = {"Off", "On", "SwitchedOn"};
const char* const KAPC_MATERIAL_NAMES[25] = {
    "Nothing", "PlayerCar", "AiCar", "TrafficCar", "World", "BodyPartSmall", "BodyPartLarge",
    "Mirrors", "GlassSmall", "GlassLarge", "Wheels", "Lights", "Crane", "Mixer", "Tipper",
    "NumberPlate", "Seats", "RoofRacks", "Extinguisher", "Ladder", "Body", "Suspension",
    "Exhaust", "TrafficCarMedium", "TrafficCarLarge"
};

// ARTIST 0x82688798; r3=this, r4=the full u64 mask, r5=pipeline.
const char* CollisionStateManager::Debug_GetMaterialName(
    u64 luMaterialId, InputCollision::EPipeline lePipeline) const
{
    const u32 luMaterialLog2 = DebugFlagIndex(luMaterialId);
    const char* lpName;
    if (lePipeline != InputCollision::E_PROP)
    {
        if (luMaterialLog2 < 25)
            lpName = KAPC_MATERIAL_NAMES[luMaterialLog2];
        else
            lpName = "[Bad]";
    }
    else
        lpName = mPropsCrashBinList.mMaterialNames(luMaterialLog2);
    return lpName;
}

// ARTIST 0x826887F0. DWARF BrnCollisionStateManager.cpp:879 declares only `i`; the console shifts
// the 32-bit `1` by i (a bare slw, no range test), sign-extends it to the u64 mask argument,
// and builds the list through the two inlined CgsCore::StrCat asserts (CgsStringUtils.h:75).
void CollisionStateManager::Debug_GetMaterialBitfieldNames(
    u64 lx64MaterialBitfield, InputCollision::EPipeline lePipeline, char* lpcBuffer, u32 luBufferSize) const
{
    *lpcBuffer = '\0';
    for (u32 i = 0; lx64MaterialBitfield; ++i, lx64MaterialBitfield >>= 1)
    {
        if ((lx64MaterialBitfield & 1) == 0)
            continue;
        CgsCore::StrCat(lpcBuffer, luBufferSize, Debug_GetMaterialName(1 << i, lePipeline));
        CgsCore::StrCat(lpcBuffer, luBufferSize, "|");
    }
}

// ARTIST 0x8269F518 (export hole, decoded with ppcdis) and 0x8269FA08.
void InputCollision::DebugPrint(const CollisionStateManager& lCollisionManager) const
{
    CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
    const char* lpcA = lCollisionManager.Debug_GetMaterialName(maMaterial[0], mePipeline);
    const char* lpcB = lCollisionManager.Debug_GetMaterialName(maMaterial[1], E_REGULAR);
    lrLog << "[" << lCollisionManager.GetCurTime() << "]"
          << " Material A(" << CgsDev::E_PRINTMODE_HEXONCE << maMaterial[0] << "): "
          << (lpcA ? lpcA : "<NULLSTRING>") << "\t"
          << " Material B(" << CgsDev::E_PRINTMODE_HEXONCE << maMaterial[1] << "): "
          << (lpcB ? lpcB : "<NULLSTRING>") << "\t"
          << " EntityA: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(maEntityID[0]) << "\t"
          << " EntityB: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(maEntityID[1]) << "\t"
          << " Impulse: " << maParameter[0].GetVector().x << "\t"
          << " CamDist: " << std::sqrt(maParameter[1].GetVector().x) << "\t"
          << " Orientation: " << KAPC_ORIENTATION_NAMES[DebugFlagIndex(meOrientation)] << "\t"
          << " Action: " << KAPC_ACTION_NAMES[DebugFlagIndex(meAction)] << "\t"
          << " Cull: " << (mbCull ? "true" : "false") << "\n";
}

void OutputCollision::DebugPrint(const CollisionStateManager& lCollisionManager) const
{
    CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
    const char* lpcA = lCollisionManager.Debug_GetMaterialName(maMaterial[0], mePipeline);
    const char* lpcB = lCollisionManager.Debug_GetMaterialName(maMaterial[1], InputCollision::E_REGULAR);
    lrLog << "[" << lCollisionManager.GetCurTime() << "]"
          << " Material A(" << CgsDev::E_PRINTMODE_HEXONCE << maMaterial[0] << "): "
          << (lpcA ? lpcA : "<NULLSTRING>") << "\t"
          << " Material B(" << CgsDev::E_PRINTMODE_HEXONCE << maMaterial[1] << "): "
          << (lpcB ? lpcB : "<NULLSTRING>") << "\t"
          << " EntityA: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(maEntityID[0]) << "\t"
          << " EntityB: " << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(maEntityID[1]) << "\t"
          << " Impulse: " << maParameter[0].GetVector().x << "\t"
          << " BinIndex: " << static_cast<s32>(miBinIndex) << "\t"
          << " Priority: " << mfPriority << "\t"
          << " Orientation: " << KAPC_ORIENTATION_NAMES[DebugFlagIndex(meOrientation)] << "\t"
          << " Action: " << KAPC_ACTION_NAMES[DebugFlagIndex(meAction)] << "\t"
          << " Fatal:" << KAPC_FATALITY_NAMES[meFatality]
          << " ImpT:" << KAPC_IMPACT_TIME_NAMES[DebugFlagIndex(meImpactTime)] << "\t"
          << " CamDist: " << std::sqrt(maParameter[1].GetVector().x) << "\t\n";
}

// ---------------------------------------------------------------------------
// CollisionStateManager::CollisionStateManager()  ctor @ 0x826FFAC0  (HEAVY)
//
//   CgsSound::Logic::StateManager::StateManager();           ; base ctor
//   *(a1+144) = off_820AB608;                                ; (transient) +0x90 vtable
//   *a1       = off_820B844C;                                ; primary vtable @ +0
//   *(a1+144) = off_820B8444;                                ; IResourceRequester vtable @ +0x90
//   short_65536_::SelectionHistory_512(a1 + 0x8B0);          ; a SelectionHistory<512>
//   <zero a 32-entry table @ +0x1300 (stride 28)>
//   <zero a 500-entry table @ +0x1670 (stride 16)>
//   <zero a 16-entry table @ +0x1E69 (stride 48)>
//   <64x: vector-construct BaseCollisionGenerator arrays @ +0x2170 (16+4 each, stride 160)>
//   <64x: vector-construct BaseCollisionGenerator arrays @ +0x4990 (4+16 each, stride 224)>
//   <seed scalar block @ +0x81A0..>
//   <build crash Content sub-objects @ +0x8210.. ({&off_820B3250,0,0})>
//   Attrib::Gen::crashbinlist::crashbinlist(a1 + 0x8234, 0, 0);
//   Attrib::Gen::propscrashbinlist::propscrashbinlist(a1 + 0x8244, 0, 0);
//   Attrib::Gen::proptomaterialmappings::proptomaterialmappings(a1 + 0x8254, 0, 0);
//   <seed tail @ +0x8264..>
//   return a1;
//
// The host object keeps the same named runtime state needed by the recovered paths;
// console absolute offsets are intentionally not imposed on the 64-bit layout.
// ---------------------------------------------------------------------------
CollisionStateManager::CollisionStateManager()
    : BrnSound::Logic::BrnStateManager()
    , maBinLoopupCache()          // 0x826FFB00 / 0x826FFB04: `stw 0` to both muEntryCounts
    , maSelectionHistory()
    , maPropToMaterialMappings()
    , maInputCollision()
    , maOutputCollision()
    , mu32InputCollisionCount(0)
    , mu32OutputCollisionCount(0)
    , mFrameInformation()
    , maScrapeHistory()
    , mScrapesCsisInterface()
    , mScrapesAemsBank()
    , mCollisionSplicerBank()
    , mCrashBinList()
    , mPropsCrashBinList()
    , mPropMaterialMappings()
    , mbResourcesAreLoaded(false)
    , mbBoundToProps(false)
    , miTracerId(-1)
{
    // ARTIST's constructor (0x826FFC54..0x826FFD44) stores nothing for mCameraInfo, mPropDataResourceHandle
    // (+0x8268) or the two bin-flag words (+0x8270 / +0x8274): the camera info is a plain aggregate and
    // SetCameraInfo, ResourcesAreReady and the bin-flag updaters write the rest before they are read.
}

// ---------------------------------------------------------------------------
// CollisionStateManager::~CollisionStateManager()  @ 0x826FFD48  (the X360 `vector deleting destructor`)
//
//   Attrib::Instance::~Instance(a1 + 0x8234);   ; proptomaterialmappings / crash tables
//   Attrib::Instance::~Instance(a1 + 0x8224);
//   Attrib::Instance::~Instance(a1 + 0x8214);
//   a1[8330] = &off_820B3250; <drop a refcounted CgsSound/Playback/CgsObject (refcount @ +4)>
//   a1[8327] = &off_820B3250; if (a1[8328]) CgsSound::Playback::Object::Release(...);
//   a1[8324] = &off_820B3250; if (a1[8325]) CgsSound::Playback::Object::Release(...);
//   *a1 = off_820B66E4;
//   CgsSound::Logic::StateManager::RegisteredContent_4_int_::~ObjectPool(a1 + 12);   ; base pool teardown
//   *a1 = &off_820AA820;                                                             ; MemBase vtable
//
// The generated attributes, Content handles, histories, and base pool are RAII members
// on PC, so their recovered teardown order is synthesized by the host compiler.
// ---------------------------------------------------------------------------
// (implicit destructor: see the header)

// ---------------------------------------------------------------------------
// CollisionStateManager::CreateObject(u32)  @ 0x82701FA8   (the factory hook)
//
//   if ( a1 ) { if ( MemBase::operator new(33408, "CollisionStateManager", 1) ) return new'd ctor; }
//   else      { if ( MemBase::operator new(33408, "CollisionStateManager", 0) ) return new'd ctor; }
//   return 0;
//
// The X360 allocates a 33408-byte (0x8280) block through CgsSound::MemBase::operator
// new(size, tag, flavour) tagged "CollisionStateManager" (off_82F2F950) and placement-
// constructs a CollisionStateManager into it. Both arms call the SAME size+ctor; the
// `a1` argument only selects the operator-new flavour (0/1). The factory CreateStateMan
// @ 0x826A5B60 calls this as createObject(0).
//
// Tagged allocation now dispatches through the shared sound MemBase allocator.
// ---------------------------------------------------------------------------
CgsSound::Logic::StateManager* CollisionStateManager::CreateObject(u32 luType)
{
    if (luType == 0)
        return new (sTypeInfo.typeName, false) CollisionStateManager();
    else
        return new (sTypeInfo.typeName, true) CollisionStateManager();
}

// ARTIST descriptor 0x82F2F94C: { ID 5, "CollisionStateManager",
// &StateManager::sTypeInfo (0x82F2FAA0), &CreateObject (0x82701FA8) }.
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>
    CollisionStateManager::sTypeInfo(
        5, "CollisionStateManager",
        &CgsSound::Logic::StateManager::sTypeInfo,
        &CollisionStateManager::CreateObject);

CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* CollisionStateManager::GetStaticTypeInfo()
{
    return &sTypeInfo;
}

namespace
{
    // ARTIST CRT$XCU slot 0x82CD208C points to its registration thunk 0x82C63370.
    struct CollisionStateManagerTypeRegistration
    {
        CollisionStateManagerTypeRegistration()
        {
            CgsSound::Logic::StateManager::AddToClassTypeInfoArray(
                CollisionStateManager::GetStaticTypeInfo());
        }
    };
    static CollisionStateManagerTypeRegistration gCollisionStateManagerTypeRegistration;
}

// ---------------------------------------------------------------------------
// CollisionStateManager::GetTypeInfo() const  (vtable RTTI hook)
//   Returns this leaf's static descriptor.
// ---------------------------------------------------------------------------
CgsSound::Logic::ClassTypeInfo<CgsSound::Logic::StateManager>* CollisionStateManager::GetTypeInfo() const
{
    return GetStaticTypeInfo();
}

// ---------------------------------------------------------------------------
// CollisionStateManager::GetTypeName() const
//   The X360 leaf GetTypeName loads the tag string (off_82F2F950) used by
//   CreateObject's operator new from the descriptor at 0x82F2F94C + 4.
// ---------------------------------------------------------------------------
const char* CollisionStateManager::GetTypeName() const
{
    return sTypeInfo.typeName;
}

// ---------------------------------------------------------------------------
// CollisionStateManager::Prepare()  @ 0x826F8B78   (vtable +0x0C)
//
// X360 body: a switch on the +0x24 prepare-state (cases 0/5 -> 0, 1, 2, 3, 4):
//   state 1: SetCollisionBinList(global-data keys) (0x826F8BF8), then LoadAsset the
//            collision splice bundle and the scrape patch bundle (0x826F8C18 / 0x826F8C30);
//   state 2: wait for ResourcesAreReady (mbResourcesAreLoaded, 0x826F8C44); THEN construct
//            each of the three Contents that has no object yet (0x826F8C64 / 0x826F8CA0 /
//            0x826F8CDC) -- ScrapesCsis and ScrapePatchBank.abi on dword_83008664 ==
//            MakeHash("~AemsFactory::SK_NAME~") (CRT thunk 0x82C65790), the collision splice
//            bank on dword_83008404 / dword_83005F24 (the splicer factory / "CollisionSpliceBank");
//            wait until all three are loaded; miCpuMonitor (+0x94) =
//            PerfMonCpu::AddMonitor("Collisions", E_PMP_14, false, 1.0f, true);
//   state 3: if (!StateManager::PrepareStates(3, 7, 0)) return 0;
//   state 4: return 1;
//
// The Content construction lives HERE on the console, not in ResourcesAreReady (which only
// builds the bin lookup caches and raises mbResourcesAreLoaded).
// ---------------------------------------------------------------------------
bool CollisionStateManager::Prepare()
{
    switch (GetPrepareState())
    {
    case E_PREPARE_NONE:
    case E_PREPARE_RELEASED:
        mePrepareState = E_PREPARE_NONE;
        // fall through
    case E_PREPARE_BEGIN:
        mePrepareState = E_PREPARE_BEGIN;
        // PS3 BrnCollisionStateManager.cpp:418: one statement through BrnStateManager::GetBrnLogicModule (no named
        // locals: DWARF lists only i, lbBanksLoaded and liId for this function); ARTIST 0x826F8BD4 reads the module (+0x2C)
        // and the global-data slot (+0x1350C) without an assert.
        SetCollisionBinList(GetBrnLogicModule()->GetGlobalData().CollisionCrashBinListKey(),
                            GetBrnLogicModule()->GetGlobalData().PropsCrashBinListKey(),
                            GetBrnLogicModule()->GetGlobalData().PropToMaterialMappingsKey());
        LoadAsset("Sound\\Splicer\\CollisionSpliceBank.bundle",
                  "CollisionSpliceBank", ResourceRegistrar::E_DATA);
        LoadAsset("SOUND\\AEMS\\SCRAPEPATCHBANK.BUNDLE", 0,
                  ResourceRegistrar::E_DATA);
        // fall through
    case E_PREPARE_UPDATING:
    {
        mePrepareState = E_PREPARE_UPDATING;
        if (!mbResourcesAreLoaded)                                                  // 0x826F8C44
            return false;

        // PS3 BrnCollisionStateManager.cpp:437..:476 (the locals are DWARF's: two loop counters `i` :447 / :456,
        // lbBanksLoaded :455, liId :476): the module is read per Construct (GetLogicModule), the bank name comes from
        // K_CollisionSpliceBanks[i] (ARTIST 0x826F8CF4) and the banks are walked twice, constructing then testing.
        if (!mScrapesCsisInterface.IsCreated())                                     // :437
            mScrapesCsisInterface.Construct(
                GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),    // dword_83008664
                CgsSound::Playback::Name("ScrapesCsis").GetValue());
        if (!mScrapesAemsBank.IsCreated())                                          // :442
            mScrapesAemsBank.Construct(
                GetLogicModule(), CgsSound::Playback::AemsFactory::SK_NAME.GetValue(),
                CgsSound::Playback::Name("ScrapePatchBank.abi").GetValue());
        for (u32 i = 0; i < E_COLLISION_SPLICE_BANK_MAX; ++i)                       // :447
        {
            if (!mCollisionSplicerBank[i].IsCreated())                              // :449
                mCollisionSplicerBank[i].Construct(
                    GetLogicModule(), CgsSound::Playback::SplicerFactory::SK_NAME.GetValue(),  // dword_83008404
                    K_CollisionSpliceBanks[i].GetValue());                          // :451
        }

        bool lbBanksLoaded = true;                                                  // :455
        for (u32 i = 0; i < E_COLLISION_SPLICE_BANK_MAX; ++i)                       // :456
        {
            if (!mCollisionSplicerBank[i].IsLoaded())                               // :461
                lbBanksLoaded = false;
        }
        if (!mScrapesCsisInterface.IsLoaded() ||
            !mScrapesAemsBank.IsLoaded() ||
            !lbBanksLoaded)
            return false;

        int32_t liId = CgsDev::PerfMonCpu::AddMonitor("Collisions", CgsDev::E_PMP_14, false, 1.0f, true);   // :476
        SetCpuMonitor(liId);
    }
        // fall through
    case E_PREPARE_STATES:
        mePrepareState = E_PREPARE_STATES;
        if (!PrepareStates(3, 7, 0))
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
// CollisionStateManager::ResourcesAreReady() @ 0x826D3788
// (IResourceRequester completion callback; entered on the IResourceRequester sub-object,
// which is why the console reaches the primary with `addi r3, r31, -0x90` for
// BuildPropToMaterialTable at 0x826D3828)
//
//   0x826D37A8  lbz mbResourcesAreLoaded ; bne -> skip
//   0x826D37C0  maBinLoopupCache[0].Build<crashbinlist, crashbin>(mCrashBinList)
//   0x826D37D0  maBinLoopupCache[1].Build<propscrashbinlist, propscrashbin>(mPropsCrashBinList)
//   0x826D37E0  stb 1, mbResourcesAreLoaded           ; on EVERY call, outside the if
//   0x826D37E4  if (mbBoundToProps) { GetAsset(0, CgsIDUnCompress(0xA773D7113DF454BF))
//                                     -> mPropDataResourceHandle; BuildPropToMaterialTable(); }
// No Content is constructed here -- Prepare state 2 does that once this flag is up.
// ---------------------------------------------------------------------------
void CollisionStateManager::ResourcesAreReady()
{
    if (!mbResourcesAreLoaded)
    {
        maBinLoopupCache[InputCollision::E_REGULAR]
            .Build<Attrib::Gen::crashbinlist, Attrib::Gen::crashbin>(mCrashBinList);
        maBinLoopupCache[InputCollision::E_PROP]
            .Build<Attrib::Gen::propscrashbinlist, Attrib::Gen::propscrashbin>(mPropsCrashBinList);

        // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): the two caches the bin
        // selection reads, as built.
    }
    mbResourcesAreLoaded = true;

    // ARTIST 0x826D37E4..0x826D3834: no handle-null guards. The asset is fetched on every call once bound to props (the name buffer is
    // not cleared, 0x826D3808 CgsIDUnCompress straight into the stack buffer), the result is stored as one doubleword
    // (`ld r10,0x50(r1)` / `stdx`, 0x826D3824..0x826D3830) and BuildPropToMaterialTable follows unconditionally.
    if (mbBoundToProps)
    {
        char lacResourceName[KI_CGSID_STRING_LEN];   // not a DWARF local (the list is empty): the 0x58(r1) buffer of ARTIST's inlined id-to-name helper
        CgsIDUnCompress(0xA773D7113DF454BFull, lacResourceName);
        mPropDataResourceHandle = GetAsset(0, lacResourceName);
        BuildPropToMaterialTable();
    }
}

// PS3 BrnCollisionStateManager.cpp:508..:518; ARTIST 0x826E8AB0: the one collision bank (manager + 0x8228), the loaded
// latch (+0x8264) and the registrar requests (UnloadData, inlined as the registrar's virtual hook and RemoveRequests).
void CollisionStateManager::ExitGamePlay()
{
    mCollisionSplicerBank[E_COLLISION_SPLICE_BANK_COLLISION].Destruct();    // :513
    mbResourcesAreLoaded = false;                                           // :516
    UnloadData();                                                           // :517
}

void CollisionStateManager::Notify(const CgsSound::Io::MessageHeader* lpMessageHeader)
{
    // DWARF (_compile/BrnSoundUnity.cpp:17612) names the parameter lpMessageHeader; ARTIST 0x826F8E68's assert message is
    // that name.
    CGS_ASSERT_AT(lpMessageHeader != 0, "lpMessageHeader", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 840);

    if (lpMessageHeader->GetEventId() ==
            BrnSound::E_SOUNDMESSAGE_COLLISION_BIND_TO_PROPS &&
        !mbBoundToProps)
    {
        char lacResourceName[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(0xA773D7113DF454BFull, lacResourceName);
        LoadAsset(lacResourceName, E_PHYSICS_DATA_POOL,
                  ResourceRegistrar::E_DATA);
        mbBoundToProps = true;
    }
}

// ---------------------------------------------------------------------------
// CollisionStateManager::GetResourceRegistrar()  (IResourceRequester slot 1)
//
// Recovered semantically from the sibling BrnEffectObject::GetResourceRegistrar
// @ 0x82696850: load this->mpLogicModule (+0x2C), tail-call the IResourceRequester
// slot-1 of the module's embedded ResourceRegistrar. The state-manager leaves share
// the +0x2C module back-pointer (stamped by CreateStateMan).
//
// ---------------------------------------------------------------------------
BrnSound::Logic::ResourceRegistrar& CollisionStateManager::GetResourceRegistrar()
{
    return BrnSound::Logic::BrnStateManager::GetResourceRegistrar();
}

// ---------------------------------------------------------------------------
// CollisionStateManager::FindInScrapeHistory(const ScrapeInfo&)  @ 0x826889E0
//   DWARF (BrnCollisionStateManager.h:880): non-const member returning ScrapeInfo*.
//
// Linear scan of the 16-slot scrape history (maScrapeHistory, DWARF h:639): for each
// slot, the per-element ScrapeInfo::mbValid flag byte (+0x29) gates the comparison --
// if the flag is clear, the slot is skipped WITHOUT calling operator== (mirrors the asm
// short-circuit `!*(v5+41) || !operator==(...)`). The comparison is ScrapeInfo::
// operator== (committed BrnCollisionDataStructures.cpp). First slot where mbValid is set
// AND operator== returns true is returned; 16 misses returns nullptr.
//
// FLAG: maScrapeHistory is modelled with the COMMITTED ScrapeInfo (which carries mbValid
// + operator==); the DWARF's full 48-byte ScrapeInfo shape (EntityId pair, CollisionTag,
// eOrientation, etc.) is a deferred richer form -- this is a semantic-parity match on the
// scan gate + equality, not a byte-exact element layout.
// ---------------------------------------------------------------------------
BrnSound::Logic::Collision::ScrapeInfo*
CollisionStateManager::FindInScrapeHistory( const BrnSound::Logic::Collision::ScrapeInfo& lScrape )
{
    for ( u32 i = 0; i < 16u; ++i )   // DWARF cpp:2858: the one local; the slot is subscripted twice, not held in a reference
    {
        // asm: `!*(v5+41)` (lbz r11,0x29(r30)) short-circuits operator== when the slot's
        // mbValid flag byte (+0x29) is clear.
        if ( maScrapeHistory[i].mbValid && ( maScrapeHistory[i] == lScrape ) )
        {
            return &maScrapeHistory[i];
        }
    }

    return 0;
}

// ---------------------------------------------------------------------------
// CollisionStateManager::PlayCollision(OutputCollision*)  @ 0x82704028
//
// Allocates a collision state, chooses a sample through the correct authored bin type,
// then attaches the resolved output. A bin with no eligible sample is a successful
// no-op, matching ARTIST.
// ---------------------------------------------------------------------------
int CollisionStateManager::PlayCollision(OutputCollision* lpCollision)
{
    // ARTIST 0x82704028: no null test of the collision, no test of the sampled id after the pick; a collision
    // already without a sample (-1) takes the shared success return (0x82704044 beq -> 0x82704140).
    if (lpCollision->miSampleID != -1)
    {
        CollisionState* lpState = static_cast<CollisionState*>(GetFreeState(lpCollision));
        if (lpState)
        {
            switch (lpCollision->mePipeline)
            {
            case InputCollision::E_REGULAR:
                GetRandomSampleID<Attrib::Gen::crashbin>(*lpCollision);
                break;
            case InputCollision::E_PROP:
                GetRandomSampleID<Attrib::Gen::propscrashbin>(*lpCollision);
                break;
            default:
                CGS_FAIL_AT("Bad pipeline", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 714);   // 0x82704074..0x82704090
                break;
            }

            if (KI_DEBUG_CULL_AGAINST_PLAYING)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "Playing This : ";
                lpCollision->DebugPrint(*this);
            }
            lpState->Attach(lpCollision);
            lpState->SetLifetime(CollisionState::E_COLLISION);

            // 0x8270410C..0x8270413C: the player manager's state of instance 0 latches the collision for
            // PhysicsControl::UpdateParams (VehicleState byte +0x524, read and cleared there); no null test.
            static_cast<BrnSound::Vehicles::VehicleState*>(
                static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetEnvironment()
                    .GetStateManager(1)->GetStateObj(0))->SetCollisionOccured(true);
        }
        else
        {
            if (KI_DEBUG_CULL_AGAINST_PLAYING >= 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "Not High enough priority!";
                lpCollision->DebugPrint(*this);
            }
            return 0;
        }
    }
    return 1;
}

void CollisionStateManager::SetCollisionBinList(
    u64 lCollisionBinListKey,
    u64 lPropsCollisionBinListKey,
    u64 lPropsMappingKey)
{
    // DWARF cpp:3403 / _compile: the two bin lists are walked with `int32_t i` (:3410 / :3430); each bin's content spec
    // must name a splice bank (ARTIST 0x826A0790..0x826A0880 builds the streamed assert message in a StrStream).
    mCrashBinList.ChangeWithDefault(lCollisionBinListKey);
    CGS_ASSERT_AT(mCrashBinList.mNumCrashBins() != 0, "mCrashBinList.mNumCrashBins() != 0", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3511);
    for (s32 i = 0; i < mCrashBinList.mNumCrashBins(); ++i)
    {
        Attribute::Key lBinKey = mCrashBinList.GetCrashBinCollectionKey(i);   // 64-bit since x360 002dcc796 (ARTIST `ld r4, 8(r3)`)
        Attrib::Gen::crashbin lBin(lBinKey, 0);
        ECollisionSpliceBankType leType = FindCollisionContentSpec(lBin.mSpliceBankAsset());
        CGS_ASSERT_STREAM_AT(leType < E_COLLISION_SPLICE_BANK_MAX,
                             "CollisionBin: " << i << " is talking about a splice bank called [" << lBin.mSpliceBankAsset() << "]",
                             KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3524);
    }

    mPropsCrashBinList.ChangeWithDefault(lPropsCollisionBinListKey);
    CGS_ASSERT_AT(mPropsCrashBinList.mNumCrashBins() != 0,
               "mPropsCrashBinList.mNumCrashBins() != 0", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3529);
    mPropMaterialMappings.ChangeWithDefault(lPropsMappingKey);
    for (s32 i = 0; i < mPropsCrashBinList.mNumCrashBins(); ++i)
    {
        Attribute::Key lBinKey = mPropsCrashBinList.GetCrashBinCollectionKey(i);
        Attrib::Gen::propscrashbin lBin(lBinKey, 0);
        ECollisionSpliceBankType leType = FindCollisionContentSpec(lBin.mSpliceBankAsset());
        CGS_ASSERT_STREAM_AT(leType < E_COLLISION_SPLICE_BANK_MAX,
                             "PropCollisionBin: " << i << " is talking about a splice bank called [" << lBin.mSpliceBankAsset() << "]",
                             KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3544);
    }
}

void CollisionStateManager::BuildPropToMaterialTable()
{
    const u32 luMappingCount = mPropMaterialMappings.MappingCount();
    CGS_ASSERT(luMappingCount < 500u, "mPropMaterialMappings.MappingCount() < KU_MAX_PROP_TYPES");

    for (u32 luIndex = 0; luIndex < 500u; ++luIndex)
        maPropToMaterialMappings[luIndex] = PropToMaterialMapping();

    const BrnPhysics::Props::PropPhysicsDataHeader* lpPropPhysics = 0;
    if (mPropDataResourceHandle.mpResourceMemory)
    {
        lpPropPhysics = *reinterpret_cast<
            BrnPhysics::Props::PropPhysicsDataHeader* const*>(
                mPropDataResourceHandle.mpResourceMemory);
    }
    if (!lpPropPhysics)
        return;

    for (u32 luMapping = 0; luMapping < luMappingCount; ++luMapping)
    {
        const u64 luCgsId = mPropMaterialMappings.CgsIds(luMapping);
        for (u32 luType = 0;
             luType < lpPropPhysics->GetNumberOfPropTypes(); ++luType)
        {
            const BrnPhysics::Props::PropTypeData* lpType =
                lpPropPhysics->GetType(luType);
            if (lpType && lpType->GetResourceId().GetHash() == luCgsId)
            {
                CGS_ASSERT(!maPropToMaterialMappings[luType].mbValid,
                           "!maPropToMaterialMappings[luType].mbValid");
                maPropToMaterialMappings[luType].muMaterialIndex =
                    mPropMaterialMappings.MaterialIndices(luMapping);
                maPropToMaterialMappings[luType].mbValid = true;
                break;
            }
        }
    }
}

bool CollisionStateManager::MapPropTypeToMaterial(
    u16 luPropTypeFromSpy, u64& luMaterial) const
{
    if (luPropTypeFromSpy >= 500u)
        return false;

    // ARTIST 0x826BEE2C..0x826BEEFC: the ResourcePtr (DWARF lpPhysics :3283, built from the prop data handle at
    // this+0x8268, 0x826BEE48) lives only inside the spew test; the assert is :3389, GetType's result is DWARF
    // lpPropType :3288 and the spew flag (0x82FFB914) is read again before the print.
    if (KI_DEBUG_SPEW_PROP_LOOKUP_FAULTS)
    {
        CgsResource::ResourcePtr<BrnPhysics::Props::PropPhysicsDataHeader> lpPhysics(mPropDataResourceHandle);
        CGS_ASSERT_AT(luPropTypeFromSpy < lpPhysics->GetNumberOfPropTypes(),
                   "luPropTypeFromSpy < lpPhysics->GetNumberOfPropTypes()", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3389);
        const BrnPhysics::Props::PropTypeData* lpPropType = lpPhysics->GetType(luPropTypeFromSpy);
        if (lpPropType && KI_DEBUG_SPEW_PROP_LOOKUP_FAULTS)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "[PropSpew] PropID: " << lpPropType->GetResourceId() << "\n";
        }
    }

    // ARTIST 0x826BEF00..0x826BEF20: the material word is stored whether or not the mapping is valid (sld of 1 by
    // the u16 at +0x1670, std to the out-parameter), and the result is the valid byte at +0x1672.
    luMaterial = 1ull << maPropToMaterialMappings[luPropTypeFromSpy].muMaterialIndex;
    return maPropToMaterialMappings[luPropTypeFromSpy].mbValid;
}

// ---------------------------------------------------------------------------
// KAE_TRAFFIC_CAR_SIZE_TO_MATERIAL_TABLE (DWARF cpp:124) -- dword_820AA79C = { 0x8, 0x800000,
// 0x1000000 }: a small, medium or large traffic car.
// ---------------------------------------------------------------------------
namespace
{
const EeMaterialType KAE_TRAFFIC_CAR_SIZE_TO_MATERIAL_TABLE[Traffic::E_MAX_SIZES] =
{
    AttribSys::Enums::eMaterialType::TrafficCar,
    AttribSys::Enums::eMaterialType::TrafficCarMedium,
    AttribSys::Enums::eMaterialType::TrafficCarLarge,
};

// An EntityId's owner byte and 14-bit entity index (`srwi 24` / `extrwi 14,8` throughout).
u32 GetEntityOwner(CgsSceneManager::EntityId lEntityId) { return static_cast<u32>(lEntityId) >> 24; }
u32 GetEntityIndex(CgsSceneManager::EntityId lEntityId) { return (static_cast<u32>(lEntityId) >> 10) & 0x3FFFu; }

const u32 KU_ENTITY_OWNER_WORLD    = 0;
const u32 KU_ENTITY_OWNER_RACE_CAR = 1;
const u32 KU_ENTITY_OWNER_TRAFFIC  = 2;
const u32 KU_ENTITY_OWNER_PROP     = 3;
}

// ---------------------------------------------------------------------------
// MapEntityIdToMaterial(EntityId, s32, const LogicInputBuffer&)  @ 0x826A0CF8  (DWARF cpp:3593)
//
//   srwi r11, id, 24 ; cmplwi 1
//   owner 0  -> World (0x10)                                        0x826A0DB0
//   owner 1  -> index == player ? PlayerCar (2) : AiCar (4)          0x826A0D94..0x826A0DA8
//   owner 2  -> GetTrafficOutputInterface() @0x82694DD8, GetTrafficEntityIndex(index) @0x82681EC8;
//               a found entity's muVehicleClass (+0x4A) -> TrafficStateManager::TrafficClassToSize
//               @0x82683290 (assert < E_MAX_SIZES, cpp:3735); not found -> size 0; return
//               KAE_TRAFFIC_CAR_SIZE_TO_MATERIAL_TABLE[size]                0x826A0D30..0x826A0D8C
//   owner 3+ -> Nothing (1)                                            0x826A0D28
//
// The PC used to classify traffic by the PhysicalTrafficState crash flags (fatally crashing ->
// large, deforming -> medium): the console never reads them here -- the material is the car's
// SIZE, from the traffic sound output interface.
// ---------------------------------------------------------------------------
EeMaterialType MapEntityIdToMaterial(CgsSceneManager::EntityId lEntityId, s32 liPlayerIndex,
                                     const LogicInputBuffer& lInput)
{
    // DWARF BrnCollisionStateManager.cpp:3597 local leId (BrnWorld::EEntityTypeID): the owner byte selects the arm. KEPT despite the
    // D20 lint (evidence): references/DecFIGS/dwarfdump/_compile/BrnSoundUnity.cpp:22198-22214 lists leId (:3597), leSize (:3620),
    // lInterface (:3622) and lpTrafficEntity (:3623); the per-file dump holds only an empty `extern` stub for this function, which
    // is all the lint reads. The 54.7 -> 96.2 measure was taken with this form.
    const BrnWorld::EEntityTypeID leId = static_cast<BrnWorld::EEntityTypeID>(GetEntityOwner(lEntityId));
    switch (leId)
    {
    case BrnWorld::E_ENTITYTYPE_WORLD:
        return AttribSys::Enums::eMaterialType::World;
    case BrnWorld::E_ENTITYTYPE_RACECAR:
        if (static_cast<s32>(GetEntityIndex(lEntityId)) == liPlayerIndex)
            return AttribSys::Enums::eMaterialType::PlayerCar;
        return AttribSys::Enums::eMaterialType::AiCar;
    case BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE:
    {
        Traffic::ETrafficSize leSize = Traffic::E_SMALL;
        // DWARF :3622 lInterface / :3623 lpTrafficEntity: the interface is fetched before the entity index is formed.
        const BrnSound::Module::Io::RootInputBuffer::TrafficSoundOutputInterface& lInterface = lInput.GetTrafficOutputInterface();
        const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTrafficEntity =
            lInterface.GetTrafficEntityIndex(static_cast<u16>(GetEntityIndex(lEntityId)));
        if (lpTrafficEntity)
        {
            leSize = Traffic::TrafficStateManager::TrafficClassToSize(lpTrafficEntity->muVehicleClass);
            CGS_ASSERT_AT(leSize < Traffic::E_MAX_SIZES,
                       "leSize < BrnSound::Logic::Traffic::E_MAX_SIZES", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3735);
        }
        return KAE_TRAFFIC_CAR_SIZE_TO_MATERIAL_TABLE[leSize];
    }
    default:
        return AttribSys::Enums::eMaterialType::Nothing;
    }
}

// ---------------------------------------------------------------------------
// KV_DIRECTION_BIAS (DWARF cpp:88) -- unk_83008160 = (1, 1, 1, 0), written by the CRT thunk
// 0x82C63308..0x82C63338 from flt_82001C98 (1.0f). The per-axis weight of the box-face distances.
// ---------------------------------------------------------------------------
Vector3 KV_DIRECTION_BIAS(XMVectorSet( 1.0f, 1.0f, 1.0f, 0.0f ));

namespace
{
    // ARTIST8269EF10: use the original VMX minimum, including NaN,
    // signed-zero and denormal behavior.
    f32 VminfpLane(f32 lfA, f32 lfB)
    {
        const Vector3 lA(XMVectorSet(lfA, lfA, lfA, lfA));
        const Vector3 lB(XMVectorSet(lfB, lfB, lfB, lfB));
        return __vminfp(__lvx(&lA, 0), __lvx(&lB, 0)).x;
    }

    f32 NormalLane(const Vector3& lrRow, const Vector3& lrNormal)
    {
        const __vector4 lvRow = __lvx(&lrRow, 0);
        const __vector4 lvNormal = __lvx(&lrNormal, 0);
        __vector4 lvValue = __vmulfp(__vspltw(lvRow, 0), __vspltw(lvNormal, 0));
        lvValue = __vmaddfp(__vspltw(lvRow, 1), __vspltw(lvNormal, 1), lvValue);
        lvValue = __vmaddfp(__vspltw(lvRow, 2), __vspltw(lvNormal, 2), lvValue);
        return lvValue.x;
    }
}

// ---------------------------------------------------------------------------
// MapPositionToOrientationUsingBox  @ 0x8269ED18  (DWARF cpp:190)
//
// Bring the contact point into the car's frame: the three row vectors of the cached transform
// are merged into columns (0x8269ED74..0x8269ED90 vmrglw/vmrghw), the translation term is built
// first (-T.z, -T.y, -T.x) and the point added after (x, y, z) -- 0x8269EDB8..0x8269EE10 -- and
// the COM offset is subtracted (0x8269EE14). Then the distance to each face of the deformed box,
// |local - face| (vandc of the sign bit) scaled by KV_DIRECTION_BIAS (0x8269EE2C..0x8269EEC0):
//   front |z - max.z|  back |z - min.z|  left |x - min.x|  right |x - max.x|
//   top   |y - max.y|  bottom |y - min.y|
// and the nearest face wins through a fixed chain of all-lanes `vcmpgtfp.` tests (a NaN compares
// false): Front, then Rear if nearer, then Side if nearer than EITHER side (the side distance is
// the smaller of the two, vminfp 0x8269EF10), then Roof, then Bottom (0x8269EE90..0x8269EF4C).
// The normal is read only by the debug print ("Normal:"), and the fourth vector not at all.
// ---------------------------------------------------------------------------
AttribSys::Enums::eOrientation::eOrientation MapPositionToOrientationUsingBox(
    Vector3 lPosition, Vector3 lNormal, Matrix44Affine lTransform, Vector3 /*lUnused*/,
    Vector3 lComOffset, Vector3 lMin, Vector3 lMax)
{
    using namespace AttribSys::Enums::eOrientation;

    const Vector3* lapRows[3] = { &lTransform.Right(), &lTransform.Up(), &lTransform.At() };
    const Vector3& lrTranslation = lTransform.Pos();
    f32 lafLocal[3];
    for (u32 luAxis = 0; luAxis < 3u; ++luAxis)
    {
        const Vector3& lrRow = *lapRows[luAxis];
        f32 lfLocal = -lrTranslation.GetVector().z * lrRow.GetVector().z;
        lfLocal = -lrTranslation.GetVector().y * lrRow.GetVector().y + lfLocal;
        lfLocal = -lrTranslation.GetVector().x * lrRow.GetVector().x + lfLocal;
        lfLocal = lrRow.GetVector().x * lPosition.GetVector().x + lfLocal;
        lfLocal = lrRow.GetVector().y * lPosition.GetVector().y + lfLocal;
        lfLocal = lrRow.GetVector().z * lPosition.GetVector().z + lfLocal;
        lafLocal[luAxis] = lfLocal;
    }
    const f32 lfLocalX = lafLocal[0] - lComOffset.GetVector().x;
    const f32 lfLocalY = lafLocal[1] - lComOffset.GetVector().y;
    const f32 lfLocalZ = lafLocal[2] - lComOffset.GetVector().z;

    const f32 lfFrontDist  = std::fabs(lfLocalZ - lMax.GetVector().z) * KV_DIRECTION_BIAS.GetVector().z;
    const f32 lfBackDist   = std::fabs(lfLocalZ - lMin.GetVector().z) * KV_DIRECTION_BIAS.GetVector().z;
    const f32 lfLeftDist   = std::fabs(lfLocalX - lMin.GetVector().x) * KV_DIRECTION_BIAS.GetVector().x;
    const f32 lfRightDist  = std::fabs(lfLocalX - lMax.GetVector().x) * KV_DIRECTION_BIAS.GetVector().x;
    const f32 lfTopDist    = std::fabs(lfLocalY - lMax.GetVector().y) * KV_DIRECTION_BIAS.GetVector().y;
    const f32 lfBottomDist = std::fabs(lfLocalY - lMin.GetVector().y) * KV_DIRECTION_BIAS.GetVector().y;

    eOrientation leOrientation = Front;
    f32 lfNearest = lfFrontDist;
    if (lfNearest > lfBackDist)
    {
        lfNearest = lfBackDist;
        leOrientation = Rear;
    }
    if (lfNearest > lfLeftDist || lfNearest > lfRightDist)
    {
        // 0x8269EF0C li r25, 2 ; 0x8269EF10 vminfp v10, v7, v8: a NaN side distance makes the nearest
        // distance NaN, so the Roof (0x8269EF18) and Bottom (0x8269EF38) vcmpgtfp. tests fail after it.
        leOrientation = Side;
        lfNearest = VminfpLane(lfLeftDist, lfRightDist);
    }
    if (lfNearest > lfTopDist)
    {
        lfNearest = lfTopDist;
        leOrientation = Roof;
    }
    if (lfNearest > lfBottomDist)
        leOrientation = Bottom;

    if (KI_DEBUG_DRAW_ORIENATION_BOX)
    {
        CgsDev::DebugInterface lDebug;
        const Vector3 lBoxMin(XMVectorSet(lMin.GetVector().x+lComOffset.GetVector().x, lMin.GetVector().y+lComOffset.GetVector().y,
                                lMin.GetVector().z+lComOffset.GetVector().z, lMin.GetVector().w+lComOffset.GetVector().w));
        const Vector3 lBoxMax(XMVectorSet(lMax.GetVector().x+lComOffset.GetVector().x, lMax.GetVector().y+lComOffset.GetVector().y,
                                lMax.GetVector().z+lComOffset.GetVector().z, lMax.GetVector().w+lComOffset.GetVector().w));
        lDebug.GetRender().DrawBox(lBoxMin, lBoxMax, lTransform, rw::RGBA(160, 255, 0, 255));
        const Vector3 lLocal(XMVectorSet(lfLocalX, lfLocalY, lfLocalZ, 0.0f));
        const __vector4 lvLocal = __lvx(&lLocal, 0);
        __vector4 lvDrawPosition = __vmaddfp(__lvx(&lTransform.Right(), 0),
            __vspltw(lvLocal, 0), __lvx(&lTransform.Pos(), 0));
        lvDrawPosition = __vmaddfp(__lvx(&lTransform.Up(), 0), __vspltw(lvLocal, 1), lvDrawPosition);
        lvDrawPosition = __vmaddfp(__lvx(&lTransform.At(), 0), __vspltw(lvLocal, 2), lvDrawPosition);
        Vector3 lDrawPosition;
        __stvx(lvDrawPosition, &lDrawPosition, 0);
        const Vector3 lArrowEnd(XMVectorSet(lDrawPosition.GetVector().x+lNormal.GetVector().x, lDrawPosition.GetVector().y+lNormal.GetVector().y,
                                  lDrawPosition.GetVector().z+lNormal.GetVector().z, lDrawPosition.GetVector().w+lNormal.GetVector().w));
        lDebug.GetRender().DrawSphere(lDrawPosition, 0.33f, rw::RGBA(255, 255, 255, 255));
        lDebug.GetRender().DrawArrow(lDrawPosition, lArrowEnd, rw::RGBA(255, 255, 255, 255));
    }
    if (KI_DEBUG_SPEW_ORIENTATION)
    {
        CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
        lrLog << "Orienation: " << "Orientation: " << KAPC_ORIENTATION_NAMES[DebugFlagIndex(leOrientation)] << "\tPosition: ";
        lrLog.AppendFormat("(%f, %f, %f)", lfLocalX, lfLocalY, lfLocalZ);
        lrLog << "\tNormal: ";
        lrLog.AppendFormat("(%f, %f, %f)", NormalLane(lTransform.Right(), lNormal),
                           NormalLane(lTransform.Up(), lNormal), NormalLane(lTransform.At(), lNormal));
        lrLog << "\tFrontDist: " << lfFrontDist << "\tBackDist: " << lfBackDist
              << "\tLeftDist: " << lfLeftDist << "\tRightDist: " << lfRightDist
              << "\tTopDist: " << lfTopDist << "\tBottomDist: " << lfBottomDist << "\tAt: ";
        lrLog.AppendFormat("(%f, %f, %f)", lTransform.At().GetVector().x, lTransform.At().GetVector().y, lTransform.At().GetVector().z);
        lrLog << "\tUp: ";
        lrLog.AppendFormat("(%f, %f, %f)", lTransform.Up().GetVector().x, lTransform.Up().GetVector().y, lTransform.Up().GetVector().z);
        lrLog << "\tRight: ";
        lrLog.AppendFormat("(%f, %f, %f)", lTransform.Right().GetVector().x, lTransform.Right().GetVector().y, lTransform.Right().GetVector().z);
        lrLog << "\tPos: ";
        lrLog.AppendFormat("(%f, %f, %f)", lTransform.Pos().GetVector().x, lTransform.Pos().GetVector().y, lTransform.Pos().GetVector().z);
        lrLog << "\t\n";
    }
    return leOrientation;
}

// ---------------------------------------------------------------------------
// MapPositionToOrientation  @ 0x8269F418  (DWARF cpp:318)
//
//   A not a race car (`srwi 24 ; cmplwi 1 ; bne`)             -> Front, false   0x8269F4F4
//   assert index < 8 (cpp:327)
//   node = lMgr.GetRaceCarCache().GetRaceCar(index)  (mgr+0xCF0, bl 0x82683068)
//   !node || !node->mbActive PREVIOUS (`lbz 0x11`)           -> Front, false
//   *out = UsingBox(position, normal, node->mTransform PREVIOUS (+0x60), 0, com (+0x00),
//                   min (+0xA0), max (+0xB0))                 0x8269F4A8..0x8269F4D4
//   Side against another race car (B's owner byte 1)          -> Front (`stw r11 = 1`)
//   return true
// The cache's DataPoints keep {current, previous}; RaceCarCache::Update runs at the head of
// UpdateResolver, so "previous" is the car as it stood before this frame's contacts. The leading
// matrix (the manager's mFrameInformation.mPlayerTransform) is never read -- r3 is overwritten
// by `addi r3, r30, 0xCF0`.
// ---------------------------------------------------------------------------
bool MapPositionToOrientation(Matrix44Affine /*lTransform*/, Vector3 lPosition, Vector3 lNormal,
                              CgsSceneManager::EntityId lVehicleIdA, CgsSceneManager::EntityId lVehicleIdB,
                              const CollisionStateManager& lMgr,
                              AttribSys::Enums::eOrientation::eOrientation& leOrientation)
{
    if (GetEntityOwner(lVehicleIdA) == KU_ENTITY_OWNER_RACE_CAR)
    {
        const u32 luIndex = GetEntityIndex(lVehicleIdA);
        CGS_ASSERT_AT(luIndex < RaceCarCache::KU_MAX_NUM_RACE_CARS,
                   "lVehicleIdA.GetEntityIndex() < BrnPhysics::Vehicle::ku8MaxNumRaceCars", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 327);
        const RaceCarCache::RaceCarCacheNode* lpCar = lMgr.GetRaceCarCache().GetRaceCar(luIndex);
        if (lpCar && lpCar->mbActive.GetPrevious())
        {
            const Vector3 lZero(XMVectorSet( 0.0f, 0.0f, 0.0f, 0.0f ));   // vspltisw v3, 0
            leOrientation = MapPositionToOrientationUsingBox(
                lPosition, lNormal, lpCar->mTransform.GetPrevious(), lZero,
                lpCar->mComOffset, lpCar->mMin, lpCar->mMax);
            if (leOrientation == AttribSys::Enums::eOrientation::Side &&
                GetEntityOwner(lVehicleIdB) == KU_ENTITY_OWNER_RACE_CAR)
            {
                leOrientation = AttribSys::Enums::eOrientation::Front;
            }
            return true;
        }
    }
    leOrientation = AttribSys::Enums::eOrientation::Front;
    return false;
}

// ---------------------------------------------------------------------------
// ScrapeInfo::ScrapeInfo(InputContactSpy, eOrientation, f32, f32)  (DWARF h:299; inlined -- the
// regular InputCollision builds it at sp+0x70 and block-copies it in, 0x826D3A60..0x826D3AD0):
// no relative velocity, the spy's two entities and B's collision tag, the stamp, the orientation,
// the intensity, not crashing, valid.
// ---------------------------------------------------------------------------
ScrapeInfo::ScrapeInfo(InputContactSpy lSpy,
                       AttribSys::Enums::eOrientation::eOrientation leOrientation,
                       f32 lfTimeStamp, f32 lfIntensity)
    : mEntityIdA(lSpy.mEntityIdA)
    , mEntityIdB(lSpy.mEntityIdB)
    , mfTimeStamp(lfTimeStamp)
    , mCollisionTagB(lSpy.mCollisionTagB)
    , meOrientation(leOrientation)
    , mfIntensity(lfIntensity)
    , mbCrashing(false)
    , mbValid(true)
{
    mRelativeVelocity.SetZero();
}

// ---------------------------------------------------------------------------
// InputCollision::SwapEntityIds  (DWARF h:474; inlined at 0x826D391C..0x826D3944): the two
// entities and the two contact points trade places; the normal and the stresses do not.
// ---------------------------------------------------------------------------
void InputCollision::SwapEntityIds(InputContactSpy& lSpy)
{
    std::swap(lSpy.mEntityIdA, lSpy.mEntityIdB);
    std::swap(lSpy.mPointOnA, lSpy.mPointOnB);
}

namespace
{
// ARTIST flt_830083E0 = KF_BIGGEST_THING_MASS (1600, 0x82F2CEFC) * KF_FASTEST_COLLISION (200,
// 0x82F2CEF8), computed by the CRT thunk 0x82C63230..0x82C63248: KF_BIGGEST_COLLISION_IN_SECOND
// (DWARF cpp:74), the stress-to-per-second normalisation of every contact builder.

f32 Dot3(const Vector3& lrA, const Vector3& lrB)
{
    return lrA.GetVector().x * lrB.GetVector().x + lrA.GetVector().y * lrB.GetVector().y + lrA.GetVector().z * lrB.GetVector().z;
}

VecFloat Splat(f32 lfValue)
{
    const VecFloat lSplat(XMVectorSet( lfValue, lfValue, lfValue, lfValue ));
    return lSplat;
}

// The impulse lane both contact builders store in maParameter[0]: 1 / (K * dt) FIRST (fmuls,
// fdivs), then |stress| (vmsum3fp + the two-step rsqrte refinement, a zero length selected to
// zero by vsel), multiplied in the vector unit. There is no guard on dt.
f32 NormalisedImpulse(const Vector3& lrNormalStress, f32 lfTimeStep)
{
    const f32 lfInverseSecond = 1.0f / (KF_BIGGEST_COLLISION_IN_SECOND * lfTimeStep);
    return lfInverseSecond * std::sqrt(Dot3(lrNormalStress, lrNormalStress));
}
}

// ---------------------------------------------------------------------------
// InputCollision::InputCollision(const CameraInfo&, CollisionStateManager&, const InputContactSpy&,
//                                const LogicInputBuffer&, f32, f32)   sub_826D3850 (DWARF h:405)
//
// The race-car and traffic contacts (ImportContactSpies 0x826DD090 / 0x826DD128):
//   0x826D3898..0x826D38D0  mScrapeInfo.mbValid = 0, mfPriorityAddition = 0.0, meAction =
//                           Collision, meOrientation = Front, mePipeline = E_REGULAR, mbCull = 0,
//                           mPosition = the ORIGINAL spy's point on A
//   0x826D38D8..0x826D3944  lSpyModified = the spy; two race cars are ordered by index (the
//                           higher index goes second -- SwapEntityIds)
//   0x826D3948..0x826D3A20  maParameter[0] = the normalised impulse (NormalisedImpulse)
//   0x826D3A24..0x826D3B48  MapPositionToOrientation from A's side; if A is not an active race
//                           car, the pair is reversed (maEntityID and the scrape entry take (B, A))
//                           and the orientation is taken from B's side at B's contact point
//   0x826D3B4C..0x826D3C00  the two materials, each `extsw` of MapEntityIdToMaterial (NO
//                           0x2000000000 bit -- Hex-Rays prints one, the instructions have none)
//                           with the player index read through GetVehicleInterface() (h:980)
//   0x826D3C04..0x826D3C50  maParameter[1] = |position - camera|^2, maParameter[2] =
//                           normalize(position - camera) . the camera's At row (camera info +0x20)
//   0x826D3C54..0x826D3C90  SloMoCrash culling: outside impact time False, a scrape already in the
//                           history less than 5 s old (flt_820ABCD8) culls this collision
// ---------------------------------------------------------------------------
InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const InputContactSpy& lSpy, const LogicInputBuffer& lInput,
                               f32 lfTimeStamp, f32 lfTimeStep)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Collision)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lSpy.mPointOnA;

    InputContactSpy lSpyModified = lSpy;
    if (GetEntityOwner(lSpyModified.mEntityIdA) == KU_ENTITY_OWNER_RACE_CAR &&
        GetEntityOwner(lSpyModified.mEntityIdB) == KU_ENTITY_OWNER_RACE_CAR &&
        GetEntityIndex(lSpyModified.mEntityIdA) > GetEntityIndex(lSpyModified.mEntityIdB))
    {
        SwapEntityIds(lSpyModified);
    }
    maEntityID[0] = lSpyModified.mEntityIdA;
    maEntityID[1] = lSpyModified.mEntityIdB;

    maParameter[0] = Splat(NormalisedImpulse(lSpyModified.mNormalStress, lfTimeStep));

    const BrnSound::Logic::FrameInformation& lrFrame = lMgr.GetFrameInformation();
    if (MapPositionToOrientation(lrFrame.mPlayerTransform, lSpyModified.mPointOnA,
                                 lSpyModified.mNormal, lSpyModified.mEntityIdA,
                                 lSpyModified.mEntityIdB, lMgr, meOrientation))
    {
        mScrapeInfo = ScrapeInfo(lSpyModified, meOrientation, lfTimeStamp, maParameter[0].GetVector().x);
    }
    else
    {
        InputContactSpy lNewSpy = lSpyModified;
        SwapEntityIds(lNewSpy);
        maEntityID[0] = lNewSpy.mEntityIdA;
        maEntityID[1] = lNewSpy.mEntityIdB;
        MapPositionToOrientation(lrFrame.mPlayerTransform, lNewSpy.mPointOnA, lNewSpy.mNormal,
                                 lNewSpy.mEntityIdA, lNewSpy.mEntityIdB, lMgr, meOrientation);
        mScrapeInfo = ScrapeInfo(lNewSpy, meOrientation, lfTimeStamp, maParameter[0].GetVector().x);
    }

    // The EeMaterialType is a 32-bit enum; `extsw` widens it (0x826D3BA4 / 0x826D3BE8).
    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        maEntityID[0], lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        maEntityID[1], lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));

    const Vector3 lSpyToCamera(XMVectorSet( mPosition.GetVector().x - lCamera.mTransform.Pos().GetVector().x,
                                   mPosition.GetVector().y - lCamera.mTransform.Pos().GetVector().y,
                                   mPosition.GetVector().z - lCamera.mTransform.Pos().GetVector().z, 0.0f ));
    const f32 lfDistanceSquared = Dot3(lSpyToCamera, lSpyToCamera);
    maParameter[1] = Splat(lfDistanceSquared);
    const f32 lfInverseDistance = 1.0f / std::sqrt(lfDistanceSquared);
    const Vector3 lDirection(XMVectorSet( lSpyToCamera.GetVector().x * lfInverseDistance,
                                 lSpyToCamera.GetVector().y * lfInverseDistance,
                                 lSpyToCamera.GetVector().z * lfInverseDistance, 0.0f ));
    maParameter[2] = Splat(Dot3(lDirection, lCamera.mTransform.At()));

    if (lrFrame.meImpactTime.GetCurrent() != AttribSys::Enums::eImpactTime::False)
    {
        const ScrapeInfo* lpScrape = lMgr.FindInScrapeHistory(mScrapeInfo);   // bl 0x826889E0
        if (lpScrape)
        {
            const f32 lfAge = lfTimeStamp - lpScrape->mfTimeStamp;
            if (lfAge < 5.0f)
            {
                mbCull = true;
                if (KI_DEBUG_CULL_AGAINST_PLAYING)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined << "SloMoCrash Culling";
                    DebugPrint(lMgr);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// InputCollision::InputCollision(const CameraInfo&, CollisionStateManager&, const InputPropSpy&,
//                                const LogicInputBuffer&, f32, f32)   sub_826E8B20 (DWARF h:414)
//
// The prop contacts (ImportContactSpies 0x826EB490):
//   0x826E8B64..0x826E8BAC  mScrapeInfo.mbValid = 0, mbCull = 0, mfPriorityAddition = 0.0,
//                           meAction = Collision, mePipeline = E_PROP, mPosition = the point on A,
//                           maEntityID = (A, B)
//   0x826E8BB0..0x826E8BC0  MapPositionToOrientation from B's side at B's contact point (the result
//                           is not tested)
//   0x826E8BC4..0x826E8C2C  maMaterial[1] = `extsw` MapEntityIdToMaterial(B)
//   0x826E8C10..0x826E8D04  impulse, distance and facing exactly as the regular builder
//   0x826E8D08..0x826E8D70  the prop's own material from MapPropTypeToMaterial into a zeroed
//                           local; mbCull = it has none; a prop that began moving this frame adds
//                           priority 1.0; maMaterial[0] = that local (0 when unmapped)
//   0x826E8D74..0x826E8DFC  B a prop too (owner byte 3): this collision becomes A against the
//                           world (maEntityID[1] = 0, maMaterial[1] = World) and B gets its own
//                           collision against the world -- a copy of the spy with A := B, B := 0 and
//                           the two points exchanged -- added straight to the manager's inputs
// ---------------------------------------------------------------------------
InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const InputPropSpy& lSpy, const LogicInputBuffer& lInput,
                               f32 lfTimeStamp, f32 lfTimeStep)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Collision)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_PROP)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lSpy.mPointOnA;
    maEntityID[0] = lSpy.mEntityIdA;
    maEntityID[1] = lSpy.mEntityIdB;

    MapPositionToOrientation(lMgr.GetFrameInformation().mPlayerTransform, lSpy.mPointOnB,
                             lSpy.mNormal, lSpy.mEntityIdB, lSpy.mEntityIdA, lMgr, meOrientation);

    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lSpy.mEntityIdB, lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));

    maParameter[0] = Splat(NormalisedImpulse(lSpy.mNormalStress, lfTimeStep));
    const Vector3 lSpyToCamera(XMVectorSet( mPosition.GetVector().x - lCamera.mTransform.Pos().GetVector().x,
                                   mPosition.GetVector().y - lCamera.mTransform.Pos().GetVector().y,
                                   mPosition.GetVector().z - lCamera.mTransform.Pos().GetVector().z, 0.0f ));
    const f32 lfDistanceSquared = Dot3(lSpyToCamera, lSpyToCamera);
    maParameter[1] = Splat(lfDistanceSquared);
    const f32 lfInverseDistance = 1.0f / std::sqrt(lfDistanceSquared);
    const Vector3 lDirection(XMVectorSet( lSpyToCamera.GetVector().x * lfInverseDistance,
                                 lSpyToCamera.GetVector().y * lfInverseDistance,
                                 lSpyToCamera.GetVector().z * lfInverseDistance, 0.0f ));
    maParameter[2] = Splat(Dot3(lDirection, lCamera.mTransform.At()));

    u64 luMaterial = 0;
    mbCull = !lMgr.MapPropTypeToMaterial(lSpy.muType, luMaterial);
    if (lSpy.muBeganMoving == 1u)
        mfPriorityAddition = 1.0f;
    // The target prints before copying the mapped material into this record.
    if (mbCull && KI_DEBUG_CULL_AGAINST_PLAYING >= 2)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "Prop Material invalid.";
        DebugPrint(lMgr);
    }
    maMaterial[0] = luMaterial;

    if (GetEntityOwner(lSpy.mEntityIdB) == KU_ENTITY_OWNER_PROP)
    {
        maEntityID[1] = 0;
        maMaterial[1] = AttribSys::Enums::eMaterialType::World;

        InputPropSpy lNewSpy = lSpy;
        lNewSpy.mEntityIdA = lSpy.mEntityIdB;
        lNewSpy.mEntityIdB = 0;
        lNewSpy.mPointOnA = lSpy.mPointOnB;
        lNewSpy.mPointOnB = lSpy.mPointOnA;
        InputCollision lNewInputCollision(lCamera, lMgr, lNewSpy, lInput, lfTimeStamp, lfTimeStep);
        lMgr.AddInputCollision(lNewInputCollision);
    }
}

// ---------------------------------------------------------------------------
// InputCollision::InputCollision(const CameraInfo&, CollisionStateManager&, const DiscardedContact&,
//                                const LogicInputBuffer&, f32, f32)   sub_826BDAE8 (DWARF h:424)
//
// The discarded contacts (ImportContactSpies<EventQueue<DiscardedContact,20>> 0x826DD1C0):
//   0x826BDAF4..0x826BDB58  mScrapeInfo.mbValid = 0 (+0x29), mePipeline = E_REGULAR (+0x94),
//                           mfPriorityAddition = 0.0 (flt_82001CC0, +0x88), meAction = Collision
//                           (+0x8C), mbCull = 0 (+0x98), mPosition = the point on A (+0x60),
//                           maEntityID = (A, B) (+0x80 / +0x84)
//   0x826BDB5C..0x826BDB6C  meOrientation from MapPositionToOrientation (A's side, at A's point, with
//                           the contact normal; the result is not tested)
//   0x826BDB70..0x826BDC28  maMaterial[0] / [1] = `extsw` MapEntityIdToMaterial(A) / (B) with the
//                           vehicle interface's player index (the h:980 assert before each); NO
//                           0x2000000000 bit on [1] -- Hex-Rays prints one, the instructions are
//                           `extsw r9,r3 ; std r9,0x78(r31)` (0x826BDC0C / 0x826BDC28)
//   0x826BDC2C..0x826BDC64  maParameter[0] = splat(the record's closing velocity, +8) -- as it comes,
//                           no normal stress and no 1 / (K * dt) scale
//   0x826BDC10..0x826BDCA8  maParameter[1] = |position - camera|^2, maParameter[2] =
//                           normalize(position - camera) . the camera's At row, as the regular builder
// Unlike the regular builder: no scrape entry, no race-car ordering, no pair reversal, no SloMoCrash
// culling -- and the stamp and the step (f1 / f2) are never read.
// ---------------------------------------------------------------------------
InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const BrnPhysics::ContactSpy::DiscardedContact& lSpy,
                               const LogicInputBuffer& lInput, f32 /*lfTimeStamp*/, f32 /*lfTimeStep*/)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Collision)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lSpy.mPointOnA;
    maEntityID[0] = lSpy.mEntityIdA;
    maEntityID[1] = lSpy.mEntityIdB;

    MapPositionToOrientation(lMgr.GetFrameInformation().mPlayerTransform, lSpy.mPointOnA,
                             lSpy.mNormal, lSpy.mEntityIdA, lSpy.mEntityIdB, lMgr, meOrientation);

    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lSpy.mEntityIdA, lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lSpy.mEntityIdB, lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));

    maParameter[0] = Splat(lSpy.mfClosingVelocity);
    const Vector3 lSpyToCamera(XMVectorSet( mPosition.GetVector().x - lCamera.mTransform.Pos().GetVector().x,
                                   mPosition.GetVector().y - lCamera.mTransform.Pos().GetVector().y,
                                   mPosition.GetVector().z - lCamera.mTransform.Pos().GetVector().z, 0.0f ));
    const f32 lfDistanceSquared = Dot3(lSpyToCamera, lSpyToCamera);
    maParameter[1] = Splat(lfDistanceSquared);
    const f32 lfInverseDistance = 1.0f / std::sqrt(lfDistanceSquared);
    const Vector3 lDirection(XMVectorSet( lSpyToCamera.GetVector().x * lfInverseDistance,
                                 lSpyToCamera.GetVector().y * lfInverseDistance,
                                 lSpyToCamera.GetVector().z * lfInverseDistance, 0.0f ));
    maParameter[2] = Splat(Dot3(lDirection, lCamera.mTransform.At()));
}

// =================================================================================================
// THE SCRAPE LEGS (FX-CRASHSND2 item 2). A contact that goes on touching the same thing on the same
// face -- the same entity pair and orientation (ScrapeInfo::operator== @0x826821F0) -- is a scrape:
// UpdateScrapes eats its repeated impacts, hands it to a collision state with the SCRAPE lifetime
// (whose ScrapeEffect runs the AEMS scrape granulator) and keeps it in the 16-entry history while it
// stays fresh. Before this the history was never written, so no scrape ever sounded and every frame
// of a grind was a fresh impact.
// =================================================================================================

// KF_SCRAPE_IDLE_TIME (DWARF cpp:77) -- unk_82FFBF40 = splat(0.2f), written by the CRT thunk
// 0x82C63250 from 0x82004744 (0x3E4CCCCD): a history scrape not refreshed for this long is dropped.
VecFloat KF_SCRAPE_IDLE_TIME(XMVectorSet( 0.2f, 0.2f, 0.2f, 0.2f ));

// KF_EARLY_CULL_DISTANCE_SQUARED (DWARF cpp:85) -- unk_830085A0 = splat(4900.0f) (70 m squared), written by the CRT thunk
// 0x82C632B8 immediately before KF_CULLING_DISTANCE_SQUARED's: AddInputCollision (0x826D3D9C..0x826D3DB0) drops an input
// farther than this from the camera.
const VecFloat KF_EARLY_CULL_DISTANCE_SQUARED(XMVectorSet( 4900.0f, 4900.0f, 4900.0f, 4900.0f ));

// KF_CULLING_DISTANCE_SQUARED (DWARF cpp:86) -- unk_82FFBF50 = splat(2500.0f), CRT 0x82C632E0 from
// 0x8200D510 (0x451C4000): only scrapes within 50 m of the player are tracked. Named by the CRT
// order: cpp:85 KF_EARLY_CULL_DISTANCE_SQUARED is the thunk before it (0x82C632B8, 4900, the one
// AddInputCollision reads at 0x830085A0).
const VecFloat KF_CULLING_DISTANCE_SQUARED(XMVectorSet( 2500.0f, 2500.0f, 2500.0f, 2500.0f ));

// ---------------------------------------------------------------------------
// CollisionStateManager::FindOldestScrapeInHistory()  sub_82688A58  (DWARF cpp:2881)
//
// The first free history slot (`lbz 0x29 ; beq`), else the one with the smallest time stamp
// (`fcmpu ; bge` -- a strict less-than from 1e10, flt_82011E3C). Asserts it found one (cpp:2992).
// ---------------------------------------------------------------------------
BrnSound::Logic::Collision::ScrapeInfo* CollisionStateManager::FindOldestScrapeInHistory()
{
    s32 liOldestIndex = -1;
    f32 lfOldestTimeStamp = 1.0e10f;
    for (s32 liIndex = 0; liIndex < E_MAX_SCRAPE_HISTORY; ++liIndex)
    {
        if (!maScrapeHistory[liIndex].mbValid)
            return &maScrapeHistory[liIndex];
        if (maScrapeHistory[liIndex].mfTimeStamp < lfOldestTimeStamp)
        {
            lfOldestTimeStamp = maScrapeHistory[liIndex].mfTimeStamp;
            liOldestIndex = liIndex;
        }
    }
    CGS_ASSERT(liOldestIndex >= 0 && liOldestIndex < E_MAX_SCRAPE_HISTORY,
               "liOldestIndex >= 0 && liOldestIndex < E_MAX_SCRAPE_HISTORY");
    return &maScrapeHistory[liOldestIndex];
}

// ---------------------------------------------------------------------------
// CollisionStateManager::UniqueScrape(const ScrapeInfo&, const InputCollision* const*, u32) const
//   @ 0x82688B20  (DWARF cpp:2975)
//
// False as soon as one listed collision's scrape is the same scrape (`bl operator==` with the
// listed collision as `this`), else true.
// ---------------------------------------------------------------------------
bool CollisionStateManager::UniqueScrape(const BrnSound::Logic::Collision::ScrapeInfo& lScrapeInfo,
                                         const InputCollision* const* lapCollisions,
                                         u32 lu32Count) const
{
    for (u32 lu32Index = 0; lu32Index < lu32Count; ++lu32Index)
    {
        if (lapCollisions[lu32Index]->mScrapeInfo == lScrapeInfo)
            return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// CollisionStateManager::FindEntity(const EntityId&, GenericEntity&) const  @ 0x826A0398
//   (DWARF cpp:3000)
//
// Reads one side of a scrape from the sound input (asserts mpBrnLogicInputBuffer, h:432, and
// lpInputBuffer, cpp:3100). Only the fields of the entity's own kind are written -- the caller's
// entity keeps whatever an earlier call left in the others:
//   owner 0 (world)     mbWorld = true                                            0x826A0580
//   owner 1 (race car)  false unless IsRaceCarActive and GetRaceCarState; else mbCrashing
//                       (+0x44A), mPosition = the transform's position (+0x220), mVelocity =
//                       mLinearVelocity (+0x330), mbPlayer = IsRaceCarPlayer      0x826A04EC..0x826A0568
//   owner 2 (traffic)   the traffic sound entity (GetTrafficOutputInterface @0x82694DD8,
//                       GetTrafficEntityIndex @0x82681EC8); none -> false; else mbCrashing =
//                       mbIsCrashed (+0x4D), mPosition = its position (+0x30), mVelocity = its At
//                       row (+0x20) scaled by mfSpeed (+0x44, vmulfp128 by the splat)  0x826A0494..0x826A04E0
//   owner 3+            false                                                     0x826A0424
// [NOT IN THIS TREE] while the replay serialiser plays back (sound logic module +0x13600, modes
// 4..6) the console reads traffic from the recording instead (SoundSerialiser::
// GetTrafficEntityByTrafficIndex @0x826823E0). This tree's SoundLogicModule holds no
// SoundSerialiser and nothing drives a serialiser's mode (BrnSoundLogicModule.cpp case 218), so
// only the live traffic interface is read.
// ---------------------------------------------------------------------------
bool CollisionStateManager::FindEntity(const CgsSceneManager::EntityId& lEntityId, GenericEntity& lEntity) const
{
    const LogicInputBuffer* lpInputBuffer =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())->GetBrnInputStructure();
    CGS_ASSERT_AT(lpInputBuffer != 0, "lpInputBuffer", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3100);

    const u32 luOwner = GetEntityOwner(lEntityId);
    if (luOwner == KU_ENTITY_OWNER_WORLD)
    {
        lEntity.mbWorld = true;
        return true;
    }
    if (luOwner == KU_ENTITY_OWNER_RACE_CAR)
    {
        const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lInterface = lpInputBuffer->GetVehicleInterface();
        const EActiveRaceCarIndex leIndex = static_cast<EActiveRaceCarIndex>(GetEntityIndex(lEntityId));
        if (!lInterface.IsRaceCarActive(leIndex))
            return false;
        const BrnPhysics::Vehicle::RaceCarState* lpState = lInterface.GetRaceCarState(leIndex);
        if (!lpState)
            return false;
        lEntity.mbCrashing = lpState->mbCrashing;
        lEntity.mPosition = lpState->mTransform.Pos();
        lEntity.mVelocity = lpState->mLinearVelocity;
        // 0x826A0554..0x826A0568: `rlwinm r4, id, 22, 18, 31 ; bl IsRaceCarPlayer` (0x826A055C ->
        // 0x82681DF0: the two index asserts, then bit 1 -- E_RACE_CAR_OUTPUT_FLAG_PLAYER, raised for the
        // PLAYER-type car -- of maxRaceCarFlags[idx]) ; `stb r3, 0x21(entity)`. [FX-AIBUZZ 2026-09-24:
        // the accessor is bodied now; this was the stand-in `GetPlayerActiveRaceCarIndex() == leIndex`,
        // which reads a different member and asserts/logs while the player index is unset]
        lEntity.mbPlayer = lInterface.IsRaceCarPlayer(leIndex);
        return true;
    }
    if (luOwner >= KU_ENTITY_OWNER_PROP)
        return false;

    const BrnTraffic::BrnTrafficIO::TrafficSoundEntity* lpTraffic =
        lpInputBuffer->GetTrafficOutputInterface().GetTrafficEntityIndex(
            static_cast<u16>(GetEntityIndex(lEntityId)));
    if (!lpTraffic)
        return false;
    lEntity.mbCrashing = lpTraffic->mbIsCrashed;
    lEntity.mPosition = lpTraffic->mLocalTransform.Pos();
    const Vector3& lrAt = lpTraffic->mLocalTransform.At();
    const f32 lfSpeed = lpTraffic->mfSpeed;
    lEntity.mVelocity.GetVector().x = lrAt.GetVector().x * lfSpeed;
    lEntity.mVelocity.GetVector().y = lrAt.GetVector().y * lfSpeed;
    lEntity.mVelocity.GetVector().z = lrAt.GetVector().z * lfSpeed;
    lEntity.mVelocity.GetVector().w = lrAt.GetVector().w * lfSpeed;
    return true;
}

// ---------------------------------------------------------------------------
// CollisionStateManager::UpdateScrapeHistory(const FrameInformation&)  @ 0x826BEB98
//   (DWARF cpp:2916; the frame is not read)
//
// Two GenericEntity locals, built ONCE before the loop, and the last pair looked up (both -1): a
// slot whose side is the same entity as the previous slot's reuses what the previous lookup left.
// For each valid slot:
//   not (KF_SCRAPE_IDLE_TIME > now - stamp)  -> dropped (all-lanes vcmpgtfp.; a NaN age drops)
//   A differs from the last A and FindEntity(A) fails, or the same for B  -> dropped
//   else the pair is remembered, mRelativeVelocity = B's velocity - A's (vsubfp, 0x826BED54;
//   asserted not NaN, cpp:3040) and mbCrashing = a player's car in the pair is crashing
//   (0x826BED98..0x826BEDD8).
// ---------------------------------------------------------------------------
void CollisionStateManager::UpdateScrapeHistory(const BrnSound::Logic::FrameInformation& /*lrFrame*/)
{
    GenericEntity lEntityA;
    GenericEntity lEntityB;
    u32 lu32LastEntityA = 0xFFFFFFFFu;
    u32 lu32LastEntityB = 0xFFFFFFFFu;
    const f32 lfTime = mfCurrentTime;

    for (u32 lu32Index = 0; lu32Index < E_MAX_SCRAPE_HISTORY; ++lu32Index)
    {
        BrnSound::Logic::Collision::ScrapeInfo& lrScrape = maScrapeHistory[lu32Index];
        if (!lrScrape.mbValid)
            continue;

        const f32 lfAge = lfTime - lrScrape.mfTimeStamp;
        if (!(KF_SCRAPE_IDLE_TIME.GetFloat() > lfAge) ||
            (lu32LastEntityA != static_cast<u32>(lrScrape.mEntityIdA) && !FindEntity(lrScrape.mEntityIdA, lEntityA)) ||
            (lu32LastEntityB != static_cast<u32>(lrScrape.mEntityIdB) && !FindEntity(lrScrape.mEntityIdB, lEntityB)))
        {
            lrScrape.mbValid = false;
            continue;
        }
        lu32LastEntityA = static_cast<u32>(lrScrape.mEntityIdA);
        lu32LastEntityB = static_cast<u32>(lrScrape.mEntityIdB);

        lrScrape.mRelativeVelocity.GetVector().x = lEntityB.mVelocity.GetVector().x - lEntityA.mVelocity.GetVector().x;
        lrScrape.mRelativeVelocity.GetVector().y = lEntityB.mVelocity.GetVector().y - lEntityA.mVelocity.GetVector().y;
        lrScrape.mRelativeVelocity.GetVector().z = lEntityB.mVelocity.GetVector().z - lEntityA.mVelocity.GetVector().z;
        lrScrape.mRelativeVelocity.GetVector().w = lEntityB.mVelocity.GetVector().w - lEntityA.mVelocity.GetVector().w;
        CGS_ASSERT_AT(lrScrape.mRelativeVelocity.GetVector().x == lrScrape.mRelativeVelocity.GetVector().x &&
                   lrScrape.mRelativeVelocity.GetVector().y == lrScrape.mRelativeVelocity.GetVector().y &&
                   lrScrape.mRelativeVelocity.GetVector().z == lrScrape.mRelativeVelocity.GetVector().z,
                   "maScrapeHistory[ i ].mRelativeVelocity == maScrapeHistory[ i ].mRelativeVelocity", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3040);

        lrScrape.mbCrashing = (lEntityA.mbPlayer && lEntityA.mbCrashing) ||
                              (lEntityB.mbPlayer && lEntityB.mbCrashing);
    }
}

// ---------------------------------------------------------------------------
// CollisionStateManager::UpdateScrapes(const FrameInformation&)  @ 0x826D3F50  (DWARF cpp:2678)
//
// Called by UpdateResolver after every contact is imported, before CullInputCollisions
// (0x826F9720). After UpdateScrapeHistory, each input collision that carries a scrape and lies
// within KF_CULLING_DISTANCE_SQUARED of the player (the frame's player position, +0x30; a NaN
// distance counts as near) is looked up in the history:
//   found      -> if it is younger than 0.1 s (flt_820ABB14) and not listed yet, list it as a
//                 CONTINUING scrape and give it the history's relative velocity; the history takes
//                 its stamp and intensity (ScrapeInfo::UpdateHistory) and it takes the history's
//                 mbCrashing; outside a fatality (meFatality == E_FATAL_OFF) the collision is eaten
//                 (mbCull -- "Scraping culling. Collision is eaten.", 0x826D40F0..0x826D4100)
//   not found  -> list it as a NEW scrape (once per scrape)
// Then:
//   continuing  -> every attached collision state whose own scrape is this scrape takes the
//                  SCRAPE lifetime and the new scrape (0x826D41B8..0x826D42B0: each state and each
//                  listed scrape pairs off at most once); a scrape no state took gets a free state
//                  (the BASE StateManager::GetFreeState @0x8268D7D0, a direct call -- no priority
//                  steal) attached to an OutputCollision holding just its position and scrape,
//                  with the SCRAPE lifetime (0x826D42C8..0x826D4340); no free state ends this leg
//   new         -> recorded over the oldest history slot when FindEntity knows both sides
//                  (0x826D4380..0x826D44B0; asserts the slot, cpp:2930)
// [NOT IN THIS TREE] the replay recorder: the console keeps a BrnReplays::SoundSerialiser in the
// sound logic module (+0x13600) and, while it records (modes 1..3), zeroes the frame's scrape count
// (0x826D3F90..0x826D3FC8) and mirrors every tracked scrape into it while it holds fewer than 4
// (AddScrape @0x826959B8, 0x826D4160..0x826D4194). This tree's SoundLogicModule holds no
// SoundSerialiser and nothing drives a serialiser's mode (BrnSoundLogicModule.cpp case 218).
// The eaten-collision spew uses the live menu level (>=3) and original DebugPrint.
// ---------------------------------------------------------------------------
void CollisionStateManager::UpdateScrapes(const BrnSound::Logic::FrameInformation& lrFrame)
{
    UpdateScrapeHistory(lrFrame);

    const f32 lfTime = mfCurrentTime;
    const InputCollision* lapContinuing[64];
    const InputCollision* lapNew[64];
    u32 lu32Continuing = 0;
    u32 lu32New = 0;

    for (u32 lu32Index = 0; lu32Index < mu32InputCollisionCount; ++lu32Index)
    {
        InputCollision& lrInput = maInputCollision[lu32Index];
        if (!lrInput.mScrapeInfo.mbValid)
            continue;

        const Vector3& lrPlayer = lrFrame.mPlayerTransform.Pos();
        const f32 lfX = lrPlayer.GetVector().x - lrInput.mPosition.GetVector().x;
        const f32 lfY = lrPlayer.GetVector().y - lrInput.mPosition.GetVector().y;
        const f32 lfZ = lrPlayer.GetVector().z - lrInput.mPosition.GetVector().z;
        if (lfX * lfX + lfY * lfY + lfZ * lfZ >= KF_CULLING_DISTANCE_SQUARED.GetFloat())
            continue;

        BrnSound::Logic::Collision::ScrapeInfo* lpScrape = FindInScrapeHistory(lrInput.mScrapeInfo);
        if (lpScrape)
        {
            if (lfTime - lpScrape->mfTimeStamp < 0.1f &&
                UniqueScrape(lrInput.mScrapeInfo, lapContinuing, lu32Continuing))
            {
                lapContinuing[lu32Continuing++] = &lrInput;
                lrInput.mScrapeInfo.mRelativeVelocity = lpScrape->mRelativeVelocity;
            }
            lpScrape->UpdateHistory(lrInput.mScrapeInfo);
            lrInput.mScrapeInfo.mbCrashing = lpScrape->mbCrashing;
            if (mFrameInformation.meFatality.GetCurrent() == E_FATAL_OFF)
            {
                lrInput.mbCull = true;
                if (KI_DEBUG_CULL_AGAINST_PLAYING >= 3)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined << "Scraping culling. Collision is eaten.";
                    lrInput.DebugPrint(*this);
                }
                // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): a repeated impact eaten.
            }
        }
        else if (UniqueScrape(lrInput.mScrapeInfo, lapNew, lu32New))
        {
            lapNew[lu32New++] = &lrInput;
        }
    }

    if (lu32Continuing != 0u)
    {
        CollisionState* lapStates[32];
        u32 lu32States = 0;
        for (CgsSound::Logic::State* lpState = GetHeadState(); lpState; lpState = lpState->GetNextState())
        {
            if (lpState->IsAttached())
                lapStates[lu32States++] = static_cast<CollisionState*>(lpState);
        }

        for (u32 lu32State = 0; lu32State < lu32States; ++lu32State)
        {
            CollisionState* lpState = lapStates[lu32State];
            for (u32 lu32Scrape = 0; lu32Scrape < lu32Continuing; ++lu32Scrape)
            {
                if (!lpState || !lapContinuing[lu32Scrape])
                    continue;
                BrnSound::Logic::Collision::ScrapeInfo& lrStateScrape =
                    lpState->GetOutputCollision().mScrapeInfo;
                if (!lrStateScrape.mbValid || !(lrStateScrape == lapContinuing[lu32Scrape]->mScrapeInfo))
                    continue;
                lpState->SetLifetime(CollisionState::E_SCRAPE);
                lrStateScrape = lapContinuing[lu32Scrape]->mScrapeInfo;
                // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): a state keeps a scrape.
                lpState = 0;
                lapContinuing[lu32Scrape] = 0;
            }
            lapStates[lu32State] = lpState;
        }
    }

    for (u32 lu32Scrape = 0; lu32Scrape < lu32Continuing; ++lu32Scrape)
    {
        const InputCollision* lpInput = lapContinuing[lu32Scrape];
        if (!lpInput)
            continue;
        OutputCollision lOutput;
        lOutput.mPosition = lpInput->mPosition;
        lOutput.mScrapeInfo = lpInput->mScrapeInfo;
        CollisionState* lpState =
            static_cast<CollisionState*>(CgsSound::Logic::StateManager::GetFreeState(0));
        if (!lpState)
            break;
        lpState->Attach(&lOutput);
        lpState->SetLifetime(CollisionState::E_SCRAPE);
        // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): a scrape takes a free state.
    }

    for (u32 lu32Scrape = 0; lu32Scrape < lu32New; ++lu32Scrape)
    {
        GenericEntity lEntityA;
        GenericEntity lEntityB;
        const InputCollision* lpInput = lapNew[lu32Scrape];
        if (FindEntity(lpInput->mScrapeInfo.mEntityIdA, lEntityA) &&
            FindEntity(lpInput->mScrapeInfo.mEntityIdB, lEntityB))
        {
            BrnSound::Logic::Collision::ScrapeInfo* lpScrape = FindOldestScrapeInHistory();
            CGS_ASSERT_AT(lpScrape != 0, "lpScrape", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 2930);
            *lpScrape = lpInput->mScrapeInfo;
            // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): a scrape enters the history.
        }
    }
}

// =================================================================================================
// THE DEFORMATION LEGS (FX-CRASHSND2 item 3). What the deformation system and the car-part contact
// spies report -- a glass pane smashing, a hinged door or bonnet opening / closing / swinging, a joint
// breaking, a part coming off, a detached part or wheel hitting something -- becomes an InputCollision
// of the regular pipeline (UpdateResolver 0x826F940C..0x826F94B0). Before this none of it reached the
// collision sound: the sound input carried only an opaque 4-byte copy of the deformation output.
// =================================================================================================

// KF_MAX_IMPULSE (DWARF cpp:62) -- unk_82FFBF60 = splat(3.0f), written by the CRT thunk 0x82C631E0 from
// 0x82004270 (0x40400000): the impulse lane of a glass, broken-joint and detached-part collision.
// Named by the CRT order of the four VecFloats cpp:60..63 (0x82C63190 2.0, 0x82C631B8 10.0,
// 0x82C631E0 3.0, 0x82C63208 0.1).
const VecFloat KF_MAX_IMPULSE(XMVectorSet( 3.0f, 3.0f, 3.0f, 3.0f ));

// KF_HINGING_VELOCITY_MIN_TOLERANCE (DWARF cpp:66) -- flt_82F2CEF0 = 6.0f; KF_HINGING_VELOCITY_DELTA_
// TOLERANCE (cpp:67) -- flt_82F2CEF4 = 0.1f (.data, in declaration order ahead of KF_FASTEST_COLLISION
// 0x82F2CEF8 and KF_BIGGEST_THING_MASS 0x82F2CEFC): a swinging part sounds when its hinge velocity
// changed by more than the delta while one of the two velocities exceeds the minimum.
f32 KF_HINGING_VELOCITY_MIN_TOLERANCE = 6.0f;
f32 KF_HINGING_VELOCITY_DELTA_TOLERANCE = 0.1f;

namespace
{
// The regular builders' camera lanes (maParameter[1] = the distance squared to the camera, [2] = how
// much the camera faces the point). The glass and hinge builders dot the RAW offset with the camera's
// At row (0x826BE52C..0x826BE540 / 0x826BDF60's tail -- no normalisation); the contact-spy builders
// normalise it first (the rsqrte refinement, 0x826BE204..0x826BE240).
VecFloat CameraDistanceSquared(const Vector3& lrPosition, const CameraInfo& lrCamera)
{
    const Vector3 lOffset(XMVectorSet( lrPosition.GetVector().x - lrCamera.mTransform.Pos().GetVector().x,
                              lrPosition.GetVector().y - lrCamera.mTransform.Pos().GetVector().y,
                              lrPosition.GetVector().z - lrCamera.mTransform.Pos().GetVector().z, 0.0f ));
    return Splat(Dot3(lOffset, lOffset));
}

VecFloat CameraFacingRaw(const Vector3& lrPosition, const CameraInfo& lrCamera)
{
    const Vector3 lOffset(XMVectorSet( lrPosition.GetVector().x - lrCamera.mTransform.Pos().GetVector().x,
                              lrPosition.GetVector().y - lrCamera.mTransform.Pos().GetVector().y,
                              lrPosition.GetVector().z - lrCamera.mTransform.Pos().GetVector().z, 0.0f ));
    return Splat(Dot3(lOffset, lrCamera.mTransform.At()));
}

VecFloat CameraFacingNormalised(const Vector3& lrPosition, const CameraInfo& lrCamera)
{
    const Vector3 lOffset(XMVectorSet( lrPosition.GetVector().x - lrCamera.mTransform.Pos().GetVector().x,
                              lrPosition.GetVector().y - lrCamera.mTransform.Pos().GetVector().y,
                              lrPosition.GetVector().z - lrCamera.mTransform.Pos().GetVector().z, 0.0f ));
    const f32 lfInverseDistance = 1.0f / std::sqrt(Dot3(lOffset, lOffset));
    const Vector3 lDirection(XMVectorSet( lOffset.GetVector().x * lfInverseDistance, lOffset.GetVector().y * lfInverseDistance,
                                 lOffset.GetVector().z * lfInverseDistance, 0.0f ));
    return Splat(Dot3(lDirection, lrCamera.mTransform.At()));
}

// The sound input the builders read the player index from: the collision manager's module's
// (`lwz 0x2C(mgr) ; lwz 0x4C94` -- SoundLogicModule::GetBrnInputStructure, asserted h:432).
const LogicInputBuffer& ModuleInput(const CollisionStateManager& lrMgr)
{
    return *static_cast<BrnSound::Module::SoundLogicModule*>(lrMgr.GetLogicModule())->GetBrnInputStructure();
}
}

// ---------------------------------------------------------------------------
// MapBodyPartEnumToMateral(EBodyParts)  @ 0x82688CF8  (DWARF cpp:3677, the console's spelling)
//
// The switch table of the image, by EBodyParts value (names: DWARF SharedClasses/Physics/
// BrnPhysicsPartTypes.h; this tree's EBodyParts carries no enumerators):
// ---------------------------------------------------------------------------
EeMaterialType MapBodyPartEnumToMateral(BrnPhysics::Deformation::EBodyParts leBodyPart)
{
    using namespace AttribSys::Enums::eMaterialType;
    switch (static_cast<s32>(leBodyPart))
    {
    case 0:     // eBody_Roof_PLAYERONLY
    case 3:     // eBody_Bonnet
    case 4:     // eBody_Boot
    case 8:     // eBody_DoorLeft
    case 10:    // eBody_DoorRight
    case 12:    // eBody_DoorRearLeft
    case 13:    // eBody_DoorRearRight
    case 14:    // eBody_DoorBackLeft
    case 15:    // eBody_DoorBackRight
        return BodyPartLarge;
    case 1:     // eBody_BumperFront
    case 2:     // eBody_BumperRear
    case 5:     // eBody_Spoiler
    case 6:     // eBody_GrillFront
    case 7:     // eBody_GrillRear
    case 24:    // eBody_SkirtLeft
    case 25:    // eBody_SkirtRight
    case 26:    // eBody_WingFrontLeft
    case 27:    // eBody_WingFrontRight
    case 28:    // eBody_WingRearRight
    case 29:    // eBody_WingRearLeft
        return BodyPartSmall;
    case 9:     // eBody_DoorLeftMirror
    case 11:    // eBody_DoorRightMirror
    case 103:   // eInterior_InteriorMirror
        return Mirrors;
    case 16:    // eBody_GlassDoorFrontLeft
    case 17:    // eBody_GlassDoorFrontRight
    case 18:    // eBody_GlassDoorRearLeft
    case 19:    // eBody_GlassDoorRearRight
        return GlassSmall;
    case 20:    // eBody_GlassWindscreenFront
    case 21:    // eBody_GlassWindscreenRear
    case 22:    // eBody_GlassPanelLeft_bus
    case 23:    // eBody_GlassPanelRight_bus
        return GlassLarge;
    case 38:    // eBody_NumberPlateRear
    case 39:    // eBody_NumberPlateFront
        return NumberPlate;
    case 40:    // eLights_FrontLeft
    case 41:    // eLights_FrontRight
    case 42:    // eLights_RearLeft
    case 43:    // eLights_RearRight
    case 44:    // eLights_SpecialSiren
    case 121:   // eVariation_Spotlights1
    case 122:   // eVariation_SpotLights2
        return Lights;
    case 45:    // eChassis_FrontEnd
    case 46:    // eChassis_PassengerCell
    case 47:    // eChassis_RearEnd
        return Body;
    case 48:    // eChassis_ArmFrontRight
    case 49:    // eChassis_ArmFrontLeft
    case 50:    // eChassis_ArmRearRight
    case 51:    // eChassis_ArmRearLeft
    case 52:    // eChassis_ArmAdditionalR_Truck
    case 53:    // eChassis_ArmAdditionalL_Truck
        return Suspension;
    case 84:    // eAncillaries_ExhaustSystem1
    case 85:    // eAncillaries_ExhaustSystem2
        return Exhaust;
    case 87:    // eWheels_FrontLeft
    case 88:    // eWheels_FrontRight
    case 89:    // eWheels_RearLeft
    case 90:    // eWheels_RearRight
    case 91:    // eWHEEL
    case 94:    // eWheels_AdditionalRight_Truck
    case 95:    // eWheels_AdditionalLeft_Truck
    case 118:   // eVariation_SpareWheel
    case 132:   // eWHEEL_BLURRED
        return Wheels;
    case 96:    // eInterior_SeatFrontLeft
    case 97:    // eInterior_SeatFrontRight
    case 98:    // eInterior_SeatRearLeft
    case 99:    // eInterior_SeatRearRight
    case 100:   // eInterior_SeatRearBench
    case 101:   // eInterior_SeatAdditional_bus
        return Seats;
    case 106:   // eInterior_Extinguisher
        return Extinguisher;
    case 107:   // eVariation_RoofRacks
    case 116:   // eVariation_Luggage1
    case 117:   // eVariation_Luggage2
        return RoofRacks;
    case 120:   // eVariation_Ladder
        return Ladder;
    case 127:   // eVariation_Crane
        return Crane;
    case 128:   // eVariation_Mixer
        return Mixer;
    case 129:   // eVariation_Tipper
        return Tipper;
    default:
        return Nothing;
    }
}

// ---------------------------------------------------------------------------
// InputCollision(const CameraInfo&, CollisionStateManager&, const PhysicalCarPartContact&,
//                const LogicInputBuffer&, f32, f32)   sub_826BDCB8 (DWARF h:433)
//
//   0x826BDCE8..0x826BDD30  scrape invalid, regular pipeline, not culled, no priority, action
//                           Collision; mPosition = the point on A; maEntityID = (A, B)
//   0x826BDD34..0x826BDD44  meOrientation from MapPositionToOrientation (A's side, the result not
//                           tested)
//   0x826BDD48..0x826BDD64  a HINGED part's contact is culled and nothing else is set
//   0x826BDD68..0x826BDDCC  one side must be a deformable part or detached wheel (entity types
//                           6 / 7 / 9 / 10, asserted cpp:1320)
//   0x826BDDD0..0x826BDE80  maMaterial[0] = `extsw` the part type's material; maMaterial[1] =
//                           `extsw` the OTHER side's MapEntityIdToMaterial (B when A is the part,
//                           else A), with the vehicle interface's player index
//   0x826BDE84..            the impulse lane from the normal stress and dt, the camera lanes
//                           normalised, exactly as the regular builder
// ---------------------------------------------------------------------------
InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const BrnPhysics::ContactSpy::PhysicalCarPartContact& lContact,
                               const LogicInputBuffer& lInput, f32 /*lfTimeStamp*/, f32 lfTimeStep)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Collision)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lContact.mPointOnA;
    maEntityID[0] = lContact.mEntityIdA;
    maEntityID[1] = lContact.mEntityIdB;
    MapPositionToOrientation(lMgr.GetFrameInformation().mPlayerTransform, lContact.mPointOnA,
                             lContact.mNormal, lContact.mEntityIdA, lContact.mEntityIdB, lMgr,
                             meOrientation);
    if (lContact.mbIsHinged)
    {
        mbCull = true;
        return;
    }

    const u32 luTypeA = GetEntityOwner(lContact.mEntityIdA);
    const u32 luTypeB = GetEntityOwner(lContact.mEntityIdB);
    CGS_ASSERT((luTypeA == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART ||
                luTypeB == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART) ||
               (luTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART ||
                luTypeB == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART) ||
               (luTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL ||
                luTypeB == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL) ||
               (luTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL ||
                luTypeB == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL),
               "(leIdA == E_ENTITYTYPE_RACECAR_DEFORMABLE_PART || leIdB == E_ENTITYTYPE_RACECAR_DEFORMABLE_PART) || "
               "(leIdA == E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART || leIdB == E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART) || "
               "(leIdA == E_ENTITYTYPE_DETACHED_RACECAR_WHEEL || leIdB == E_ENTITYTYPE_DETACHED_RACECAR_WHEEL) || "
               "(leIdA == E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL || leIdB == E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL)");

    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapBodyPartEnumToMateral(
        static_cast<BrnPhysics::Deformation::EBodyParts>(lContact.meType))));
    const bool lbPartIsA = luTypeA == BrnWorld::E_ENTITYTYPE_RACECAR_DEFORMABLE_PART ||
                           luTypeA == BrnWorld::E_ENTITYTYPE_TRAFFIC_DEFORMABLE_PART ||
                           luTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_RACECAR_WHEEL ||
                           luTypeA == BrnWorld::E_ENTITYTYPE_DETACHED_TRAFFIC_WHEEL;
    const CgsSceneManager::EntityId lOther = lbPartIsA ? lContact.mEntityIdB : lContact.mEntityIdA;
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lOther, lInput.GetVehicleInterface().GetPlayerActiveRaceCarIndex(), lInput)));

    maParameter[0] = Splat(NormalisedImpulse(lContact.mNormalStress, lfTimeStep));
    maParameter[1] = CameraDistanceSquared(mPosition, lCamera);
    maParameter[2] = CameraFacingNormalised(mPosition, lCamera);
}

// ---------------------------------------------------------------------------
// InputCollision(const CameraInfo&, CollisionStateManager&, const BrokenJointNotificationEvent&,
//                const LogicInputBuffer&, f32, f32)   sub_826BE108 (DWARF h:442)
// InputCollision(... const DetachedPartNotificationEvent& ...)   sub_826BE250 (DWARF h:451)
//
// The two are instruction-for-instruction the same (0x826BE108 / 0x826BE250): scrape invalid,
// action Detach, Front, the regular pipeline, not culled, no priority; mPosition = the event's point;
// maEntityID = (the vehicle, 0); maMaterial[0] = `extsw` MapEntityIdToMaterial(the vehicle, the
// module input's player index -- RootInputBuffer::GetPlayerActiveRaceCarIndex @0x82694F28, input);
// maMaterial[1] = `extsw` the part's material (NO 0x3000000000 bit -- Hex-Rays prints one, the
// instructions are `extsw ; std` at 0x826BE1C0 / 0x826BE1DC); maParameter[0] = KF_MAX_IMPULSE; the
// camera lanes normalised. The stamp and step are not read.
// ---------------------------------------------------------------------------
InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const BrnPhysics::Deformation::BrokenJointNotificationEvent& lEvent,
                               const LogicInputBuffer& lInput, f32 /*lfTimeStamp*/, f32 /*lfTimeStep*/)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Detach)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lEvent.mPointOnA;
    maEntityID[1] = 0;
    maEntityID[0] = lEvent.mVehicleId;
    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lEvent.mVehicleId, ModuleInput(lMgr).GetPlayerActiveRaceCarIndex(), lInput)));
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapBodyPartEnumToMateral(lEvent.meType)));
    maParameter[0] = KF_MAX_IMPULSE;
    maParameter[1] = CameraDistanceSquared(mPosition, lCamera);
    maParameter[2] = CameraFacingNormalised(mPosition, lCamera);
}

InputCollision::InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                               const BrnPhysics::Deformation::DetachedPartNotificationEvent& lEvent,
                               const LogicInputBuffer& lInput, f32 /*lfTimeStamp*/, f32 /*lfTimeStep*/)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Detach)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lEvent.mPointOnA;
    maEntityID[1] = 0;
    maEntityID[0] = lEvent.mVehicleId;
    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lEvent.mVehicleId, ModuleInput(lMgr).GetPlayerActiveRaceCarIndex(), lInput)));
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapBodyPartEnumToMateral(lEvent.meType)));
    maParameter[0] = KF_MAX_IMPULSE;
    maParameter[1] = CameraDistanceSquared(mPosition, lCamera);
    maParameter[2] = CameraFacingNormalised(mPosition, lCamera);
}

// ---------------------------------------------------------------------------
// InputCollision(CollisionStateManager&, EBodyParts, EntityId, const GenericEntity&, EeAction, f32)
//   sub_826BDF60 (DWARF h:460)
//
// A hinged part: scrape invalid, no priority, the given action (HingeOpen / HingeClose / Hinging),
// Front, the regular pipeline, not culled; mPosition = the vehicle's position; maMaterial[0] =
// `extsw` the part's material, maMaterial[1] = `extsw` MapEntityIdToMaterial(the vehicle, the module
// input's player index, the module input); maEntityID[0] = the vehicle with the part as its part
// index (CgsSceneManager::EntityId::SetPartIndex, asserted < 1 << 10), maEntityID[1] = the vehicle;
// maParameter[0] = splat |velocity|; the camera lanes from the manager's camera, NOT normalised.
// ---------------------------------------------------------------------------
InputCollision::InputCollision(CollisionStateManager& lMgr, BrnPhysics::Deformation::EBodyParts leBodyPart,
                               CgsSceneManager::EntityId lEntityId, const GenericEntity& lEntity,
                               AttribSys::Enums::eAction::eAction leAction, f32 lfVelocity)
    : mfPriorityAddition(0.0f)
    , meAction(leAction)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lEntity.mPosition;
    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapBodyPartEnumToMateral(leBodyPart)));
    const LogicInputBuffer& lrInput = ModuleInput(lMgr);
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lEntityId, lrInput.GetPlayerActiveRaceCarIndex(), lrInput)));
    CgsSceneManager::EntityId lPartId(static_cast<u32>(lEntityId));
    lPartId.SetPartIndex(static_cast<u32>(leBodyPart));
    maEntityID[0] = lPartId;
    maEntityID[1] = lEntityId;
    maParameter[0] = Splat(std::fabs(lfVelocity));
    maParameter[1] = CameraDistanceSquared(mPosition, lMgr.mCameraInfo);
    maParameter[2] = CameraFacingRaw(mPosition, lMgr.mCameraInfo);
}

// ---------------------------------------------------------------------------
// InputCollision(CollisionStateManager&, const GlassSmashOrCrackEvent&, const GenericEntity&)
//   sub_826BE398 (DWARF h:466)
//
// A glass pane: scrape invalid, mPosition = the vehicle's position, the regular pipeline, no priority,
// action Collision, Front, not culled; meNewState asserted < NUM_GLASS_STATES (cpp:1525);
// maMaterial[0] = `extsw` MapEntityIdToMaterial(the vehicle, the module input's player index),
// maMaterial[1] = `extsw` the pane's material; maEntityID[0] = the vehicle with meNewState (the
// event's +0xA8, `lwz r28, 0xA8(r30)` -- the new state, not the pane) as its part index,
// maEntityID[1] = the vehicle; maParameter[0] = KF_MAX_IMPULSE; the camera lanes from the manager's
// camera, not normalised. Only a SMASH that asked for its effect sounds -- anything else is culled
// ("Glass: Don't play anything but smash.") -- and never an AI car's ("Glass: AI cars don't
// play.", `cmpldi 4`).
// ---------------------------------------------------------------------------
InputCollision::InputCollision(CollisionStateManager& lMgr,
                               const BrnPhysics::Deformation::GlassSmashOrCrackEvent& lEvent,
                               const GenericEntity& lEntity)
    : mfPriorityAddition(0.0f)
    , meAction(AttribSys::Enums::eAction::Collision)
    , meOrientation(AttribSys::Enums::eOrientation::Front)
    , mePipeline(E_REGULAR)
    , mbCull(false)
{
    maMaterial[0] = maMaterial[1] = 0;
    maEntityID[0] = maEntityID[1] = 0;
    mScrapeInfo.mbValid = false;
    mPosition = lEntity.mPosition;
    CGS_ASSERT(lEvent.meNewState < BrnPhysics::Deformation::NUM_GLASS_STATES,
               "lEvent.meNewState < BrnPhysics::Deformation::NUM_GLASS_STATES");
    const LogicInputBuffer& lrInput = ModuleInput(lMgr);
    maMaterial[0] = static_cast<u64>(static_cast<s64>(MapEntityIdToMaterial(
        lEvent.mVehicleEntityId, lrInput.GetPlayerActiveRaceCarIndex(), lrInput)));
    maMaterial[1] = static_cast<u64>(static_cast<s64>(MapBodyPartEnumToMateral(lEvent.meGlassPart)));
    CgsSceneManager::EntityId lPartId(static_cast<u32>(lEvent.mVehicleEntityId));
    lPartId.SetPartIndex(static_cast<u32>(lEvent.meNewState));
    maEntityID[0] = lPartId;
    maEntityID[1] = lEvent.mVehicleEntityId;
    maParameter[0] = KF_MAX_IMPULSE;
    maParameter[1] = CameraDistanceSquared(lEntity.mPosition, lMgr.mCameraInfo);
    maParameter[2] = CameraFacingRaw(lEntity.mPosition, lMgr.mCameraInfo);
    if (lEvent.meNewState != BrnPhysics::Deformation::E_GLASS_STATE_SMASHED || lEvent.mbDontPlaySmashEffect)
    {
        mbCull = true;
        if (KI_DEBUG_CULL_AGAINST_PLAYING >= 4)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "Glass: Don't play anything but smash.";
            DebugPrint(lMgr);
        }
    }
    if (maMaterial[0] == static_cast<u64>(AttribSys::Enums::eMaterialType::AiCar))
    {
        if (KI_DEBUG_CULL_AGAINST_PLAYING >= 4)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "Glass: AI cars don't play.";
            DebugPrint(lMgr);
        }
        mbCull = true;
    }
}

// ---------------------------------------------------------------------------
// CollisionStateManager::UpdateGlass(const DeformationOutputInterface&)  @ 0x826D4850  (DWARF cpp:3458)
//
// Every glass event of the deformation output (+0x1AF0, asserted cpp:3569) whose vehicle FindEntity
// knows -- looked up only when it differs from the last vehicle seen (`cmpw` with the cached id,
// -1 at first; one GenericEntity local for the whole walk) -- becomes a glass InputCollision.
// ---------------------------------------------------------------------------
void CollisionStateManager::UpdateGlass(const BrnPhysics::Deformation::DeformationOutputInterface& lDeformationInterface)
{
    const BrnPhysics::Deformation::DeformationOutputInterface::GlassSmashOrCrackQueue* lpQueue =
        &lDeformationInterface.mGlassSmashOrCrackQueue;
    CGS_ASSERT_AT(lpQueue != 0, "lpQueue", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3569);
    CgsSceneManager::EntityId lCachedID = CgsSceneManager::K_INVALID_ENTITY_ID;
    GenericEntity lCachedEntity;
    const u32 luLength = static_cast<u32>(lpQueue->GetLength());
    for (u32 i = 0; i < luLength; ++i)
    {
        const BrnPhysics::Deformation::GlassSmashOrCrackEvent& lEvent = lpQueue->GetEvent(static_cast<s32>(i));
        if (lCachedID == lEvent.mVehicleEntityId ||
            FindEntity(lEvent.mVehicleEntityId, lCachedEntity))
        {
            lCachedID = lEvent.mVehicleEntityId;
            InputCollision lInput(*this, lEvent, lCachedEntity);
            AddInputCollision(lInput);
        }
    }
}

// ---------------------------------------------------------------------------
// CollisionStateManager::UpdateHingingBodyParts(const JointedPartStateQueue*)  @ 0x826D44D0
//   (DWARF cpp:3078)
//
// The deformation output's hinged parts (+0x74, asserted cpp:3187), against mHingeCache (aged first
// with the manager's clock). Per event: the orientation clamped to [0, 1] (two fsel -- a NaN gives 1)
// is OPEN within KF_HINGE_ORIENTATION_TOLERANCE of 1 and CLOSED within it of 0. A part the cache does
// not hold is inserted; one it holds, whose vehicle FindEntity knows (looked up only on a new vehicle;
// one GenericEntity local), sounds:
//   it just opened (was not open)   -> HingeOpen  with the new velocity
//   else it just closed             -> HingeClose with the new velocity
//   else |new - old velocity| > KF_HINGING_VELOCITY_DELTA_TOLERANCE and |new| or |old| >
//        KF_HINGING_VELOCITY_MIN_TOLERANCE   -> Hinging with the larger magnitude (fsel)
// and in every case (FindEntity failing included) the node takes the event, the two flags and the
// clock (asserted valid, cpp:3290).
// ---------------------------------------------------------------------------
void CollisionStateManager::UpdateHingingBodyParts(
    const BrnPhysics::Deformation::DeformationOutputInterface::JointedPartStateQueue* lpQueue)
{
    // The open / closed test: an orientation within 0.08 of 1 is open, of 0 closed. DWARF lists it as
    // the function's own float32_t KF_HINGE_ORIENTATION_TOLERANCE (cpp:3087); ARTIST holds it in
    // writable .data (flt_82F2FD30 = 0x3DA3D70A), i.e. a function-scope static.
    static f32 KF_HINGE_ORIENTATION_TOLERANCE = 0.08f;

    CGS_ASSERT_AT(lpQueue != 0, "lpQueue", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3187);
    mHingeCache.Update(mfCurrentTime);

    const u32 lu32Count = static_cast<u32>(lpQueue->GetLength());
    u32 lu32LastVehicle = 0xFFFFFFFFu;
    GenericEntity lEntity;
    for (u32 lu32Index = 0; lu32Index < lu32Count; ++lu32Index)
    {
        const BrnPhysics::Deformation::JointedPartStateEvent& lrEvent =
            lpQueue->GetEvent(static_cast<s32>(lu32Index));

        f32 lfOrientation = lrEvent.mfCurrentOrientation;
        lfOrientation = (-lfOrientation >= 0.0f) ? 0.0f : lfOrientation;
        lfOrientation = (1.0f - lfOrientation >= 0.0f) ? lfOrientation : 1.0f;
        const bool lbClosed = std::fabs(lfOrientation) < KF_HINGE_ORIENTATION_TOLERANCE;
        const bool lbOpen = std::fabs(lfOrientation - 1.0f) < KF_HINGE_ORIENTATION_TOLERANCE;

        HingeStateCache::CacheNode* lpCached = mHingeCache.FindInCache(lrEvent);
        if (!lpCached)
        {
            lpCached = mHingeCache.Insert(lrEvent);
        }
        else
        {
            const f32 lfNewVelocity = lrEvent.mfHingeVelocity;
            const f32 lfOldVelocity = lpCached->mEvent.mfHingeVelocity;
            const bool lbWasOpen = lpCached->mbHingeOpen;
            const bool lbWasClosed = lpCached->mbHingeClose;
            const f32 lfVelocityChange = lfNewVelocity - lfOldVelocity;
            if (lu32LastVehicle == static_cast<u32>(lpCached->mEvent.mVehicleId) ||
                FindEntity(lpCached->mEvent.mVehicleId, lEntity))
            {
                lu32LastVehicle = static_cast<u32>(lpCached->mEvent.mVehicleId);
                if (lbWasOpen != lbOpen && !lbWasOpen)
                {
                    InputCollision lCollision(*this, lpCached->mEvent.meType, lpCached->mEvent.mVehicleId,
                                              lEntity, AttribSys::Enums::eAction::HingeOpen, lfNewVelocity);
                    AddInputCollision(lCollision);
                }
                else if (lbWasClosed != lbClosed && !lbWasClosed)
                {
                    InputCollision lCollision(*this, lpCached->mEvent.meType, lpCached->mEvent.mVehicleId,
                                              lEntity, AttribSys::Enums::eAction::HingeClose, lfNewVelocity);
                    AddInputCollision(lCollision);
                }
                else if (std::fabs(lfVelocityChange) > KF_HINGING_VELOCITY_DELTA_TOLERANCE &&
                         (std::fabs(lfNewVelocity) > KF_HINGING_VELOCITY_MIN_TOLERANCE ||
                          std::fabs(lfOldVelocity) > KF_HINGING_VELOCITY_MIN_TOLERANCE))
                {
                    const f32 lfLarger = (std::fabs(lfNewVelocity) - std::fabs(lfOldVelocity) >= 0.0f)
                                             ? std::fabs(lfNewVelocity) : std::fabs(lfOldVelocity);
                    InputCollision lCollision(*this, lpCached->mEvent.meType, lpCached->mEvent.mVehicleId,
                                              lEntity, AttribSys::Enums::eAction::Hinging, lfLarger);
                    AddInputCollision(lCollision);
                }
            }
        }

        if (lpCached)
        {
            CGS_ASSERT_AT(lpCached->mbValid, "lpCached->mbValid", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3290);
            lpCached->mEvent = lrEvent;
            lpCached->mbHingeOpen = lbOpen;
            lpCached->mbHingeClose = lbClosed;
            lpCached->mfTimeLastSeen = mfCurrentTime;
        }
    }
}

void CollisionStateManager::AddInputCollision(const InputCollision& lrCollision)
{
    // ARTIST 0x826D3CF0: prop inputs filter only material B; regular inputs
    // accept either material (the pipeline word at +0x94 is tested first, 0x826D3D20..0x826D3D58).
    // The action selection is exact equality.
    if (KI_DEBUG_FILTER_MATERIAL)
    {
        const u64 lxMaterial = u64(1) << KI_DEBUG_FILTER_MATERIAL;
        if (lrCollision.mePipeline != InputCollision::E_REGULAR)
        {
            if ((lrCollision.maMaterial[1] & lxMaterial) == 0)
                return;
        }
        else if ((lrCollision.maMaterial[0] & lxMaterial) == 0 &&
                 (lrCollision.maMaterial[1] & lxMaterial) == 0)
            return;
    }
    if (KI_DEBUG_FILTER_ACTION > 0 &&
        lrCollision.meAction != (1 << (KI_DEBUG_FILTER_ACTION - 1)))
        return;

    // DWARF lPosition :1859, lDistanceSquared :1860, mvbTooFarAway :1862; the splat is KF_EARLY_CULL_DISTANCE_SQUARED.
    const Vector3 lPosition = lrCollision.mPosition - mCameraInfo.mTransform.Pos();
    const VecFloat lDistanceSquared = MagnitudeSquared(lPosition);
    const rw::math::vpu::MaskScalar mvbTooFarAway = CompGreaterThan(lDistanceSquared, KF_EARLY_CULL_DISTANCE_SQUARED);
    if (mvbTooFarAway.GetBool())
    {
        if (KI_DEBUG_CULL_AGAINST_PLAYING >= 4)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "Distance Culling.";
            lrCollision.DebugPrint(*this);
        }
        return;
    }

    // The console makes room by culling, then drops the new collision if still
    // full. It does not assert on a busy collision frame.
    if (mu32InputCollisionCount >= 64u)
    {
        if (KI_DEBUG_CULL_AGAINST_PLAYING)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "Culling: Warning, input collision buffer full. Performing emergency culling... \n";
            lrCollision.DebugPrint(*this);
        }
        CullInputCollisions();
    }
    if (mu32InputCollisionCount < 64u)
        maInputCollision[mu32InputCollisionCount++] = lrCollision;
    else if (KI_DEBUG_CULL_AGAINST_PLAYING)
    {
        BrnSound::Debug::DebugComponent::mLogCombined
            << "Culling: Warning!!! Collision input buffer full even after culling!\n";
        lrCollision.DebugPrint(*this);
    }
}

// ARTIST 0x826A00C8. Keep the strongest contact for an entity pair and orientation.
// Only regular contacts permit reversing the pair. Match the console's pointer
// worklist and swap-removal order, including retaining the earlier entry on ties.
void CollisionStateManager::CullInputCollisions_RemoveDuplicates()
{
    if (mu32InputCollisionCount <= 1u)
        return;
    InputCollision* lapCollisions[64];
    u32 luCount = 0;
    for (u32 luIndex = 0; luIndex < mu32InputCollisionCount; ++luIndex)
        if (!maInputCollision[luIndex].mbCull)
            lapCollisions[luCount++] = &maInputCollision[luIndex];

    for (u32 luI = 0; luI < luCount; ++luI)
    {
        InputCollision* lpWinner = lapCollisions[luI];
        u32 luJ = luI + 1;
        while (luJ < luCount)
        {
            InputCollision* lpOther = lapCollisions[luJ];
            const bool lbSame = static_cast<u32>(lpWinner->maEntityID[0]) == static_cast<u32>(lpOther->maEntityID[0])
                             && static_cast<u32>(lpWinner->maEntityID[1]) == static_cast<u32>(lpOther->maEntityID[1]);
            const bool lbReverse = static_cast<u32>(lpWinner->maEntityID[0]) == static_cast<u32>(lpOther->maEntityID[1])
                                && static_cast<u32>(lpWinner->maEntityID[1]) == static_cast<u32>(lpOther->maEntityID[0]);
            if ((lbSame || (lbReverse && lpOther->mePipeline == InputCollision::E_REGULAR))
                && lpWinner->meOrientation == lpOther->meOrientation)
            {
                const VecFloat& a = lpWinner->maParameter[0];
                const VecFloat& b = lpOther->maParameter[0];
                if (b.GetVector().x > a.GetVector().x || b.GetVector().y > a.GetVector().y || b.GetVector().z > a.GetVector().z || b.GetVector().w > a.GetVector().w)
                {
                    lpWinner->mbCull = true;
                    if (KI_DEBUG_CULL_AGAINST_PLAYING >= 2)
                    {
                        BrnSound::Debug::DebugComponent::mLogCombined << "Found Something Bigger";
                        lpWinner->DebugPrint(*this);
                    }
                    lpWinner = lpOther;
                }
                else
                {
                    lpOther->mbCull = true;
                    if (KI_DEBUG_CULL_AGAINST_PLAYING >= 2)
                    {
                        BrnSound::Debug::DebugComponent::mLogCombined << "Found Something Bigger Ver 2";
                        lpOther->DebugPrint(*this);
                    }
                }
                lapCollisions[luJ] = lapCollisions[--luCount];
            }
            else
                ++luJ;
        }
    }
}

// ARTIST 0x826BE5E0. Suppress repeated sounds during their 0.3-second window,
// unless a regular collision is over ten times stronger than the playing one.
void CollisionStateManager::CullAgainstPlaying()
{
    for (u32 luIndex = 0; luIndex < mu32InputCollisionCount; ++luIndex)
    {
        InputCollision& lrInput = maInputCollision[luIndex];
        for (CgsSound::Logic::State* lpBase = GetHeadState(); lpBase; lpBase = lpBase->GetNextState())
        {
            if (!lpBase->IsAttached())
                continue;
            const CollisionState* lpState = static_cast<const CollisionState*>(lpBase);
            const OutputCollision& lrPlaying = lpState->GetOutputCollision();
            const bool lbRecent = lpState->GetTimeWeAttached() + 0.3f > mfCurrentTime;
            if (lrPlaying.meFatality == E_FATAL_START && lbRecent)
            {
                lrInput.mbCull = true;
                if (KI_DEBUG_CULL_AGAINST_PLAYING >= 1)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined
                        << "Fatal Start exclisivity. No other collisions play ";
                    lrInput.DebugPrint(*this);
                }
                break;
            }
            const bool lbRegular = lrInput.mePipeline == InputCollision::E_REGULAR;
            const bool lbMaterials =
                (lrInput.maMaterial[0] == lrPlaying.maMaterial[0] && lrInput.maMaterial[1] == lrPlaying.maMaterial[1])
                || (lbRegular && lrInput.maMaterial[0] == lrPlaying.maMaterial[1] && lrInput.maMaterial[1] == lrPlaying.maMaterial[0]);
            const bool lbEntities =
                (static_cast<u32>(lrInput.maEntityID[0]) == static_cast<u32>(lrPlaying.maEntityID[0]) && static_cast<u32>(lrInput.maEntityID[1]) == static_cast<u32>(lrPlaying.maEntityID[1]))
                || (lbRegular && static_cast<u32>(lrInput.maEntityID[0]) == static_cast<u32>(lrPlaying.maEntityID[1]) && static_cast<u32>(lrInput.maEntityID[1]) == static_cast<u32>(lrPlaying.maEntityID[0]));
            if (!lbMaterials || !lbEntities
                || mFrameInformation.meFatality.GetCurrent() != lrPlaying.meFatality
                || mFrameInformation.meImpactTime.GetCurrent() != lrPlaying.meImpactTime)
                continue;
            if (lrInput.meAction == AttribSys::Enums::eAction::Collision && lrInput.mePipeline != InputCollision::E_PROP)
            {
                // 0x82C63208 initializes 0x830082E0 from 0x820ABB14 == 0.1.
                const VecFloat& a = lrInput.maParameter[0];
                const VecFloat& b = lrPlaying.maParameter[0];
                if (a.GetVector().x * 0.1f > b.GetVector().x && a.GetVector().y * 0.1f > b.GetVector().y && a.GetVector().z * 0.1f > b.GetVector().z && a.GetVector().w * 0.1f > b.GetVector().w)
                    continue;
            }
            if (lrInput.meOrientation == lrPlaying.meOrientation && lbRecent)
            {
                lrInput.mbCull = true;
                if (KI_DEBUG_CULL_AGAINST_PLAYING >= 2)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined << "Cull: Already Playing ";
                    lrInput.DebugPrint(*this);
                }
                break;
            }
        }
    }
}

// ARTIST 0x826BE910: compact in reverse index order by replacing with the tail.
void CollisionStateManager::CullInputCollisions()
{
    u8 lau8Cullable[64];          // DWARF cpp:2047
    u32 lu32CullableCount = 0;    // cpp:2048
    u32 lu32I;                    // cpp:2049
    CullInputCollisions_RemoveDuplicates();
    CullAgainstPlaying();
    for (lu32I = 0; lu32I < mu32InputCollisionCount; ++lu32I)
    {
        if (IsInputCollisionCullable(lu32I))
            lau8Cullable[lu32CullableCount++] = static_cast<u8>(lu32I);
    }
    while (lu32CullableCount)
    {
        --lu32CullableCount;
        --mu32InputCollisionCount;
        if (mu32InputCollisionCount != lau8Cullable[lu32CullableCount])
            maInputCollision[lau8Cullable[lu32CullableCount]] = maInputCollision[mu32InputCollisionCount];
    }
}

// DWARF cpp:2304 (X360 assert line 2384, string 0x820AD1F0): the per-slot cull test ARTIST
// inlines into CullInputCollisions (0x826BE960..0x826BE988).
bool CollisionStateManager::IsInputCollisionCullable(u32 lu32I) const
{
    CGS_ASSERT_AT(lu32I < 64u, "lu32I < E_MAX_COLLISION", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 2384);
    return maInputCollision[lu32I].mbCull;
}

// SKF32_CAMERA_ASPECT_RATIO_NORMAL (DWARF cpp:82) -- unk_830085F0 = splat(4/3), written by the CRT
// thunk 0x82C63278..0x82C63290 (lvlx 0x820AA254 = 0x3FAAAAAB ; vspltw 0 ; stvx128).
// SKF32_CAMERA_ASPECT_RATIO_WIDESCREEN (DWARF cpp:83) -- unk_83005F30 = splat(16/9), CRT
// 0x82C63298..0x82C632B0 (lvlx 0x820AA250 = 0x3FE38E39). The CRT order follows the declaration order.
VecFloat CollisionStateManager::SKF32_CAMERA_ASPECT_RATIO_NORMAL(XMVectorSet( 4.0f / 3.0f, 4.0f / 3.0f, 4.0f / 3.0f, 4.0f / 3.0f ));
VecFloat CollisionStateManager::SKF32_CAMERA_ASPECT_RATIO_WIDESCREEN(XMVectorSet( 16.0f / 9.0f, 16.0f / 9.0f, 16.0f / 9.0f, 16.0f / 9.0f ));

// ---------------------------------------------------------------------------
// CollisionStateManager::SetCameraInfo  @0x8269FFD0 (UpdateResolver 0x826F9340)
//   0x8269FFEC..0x826A0024  the camera's four transform rows -> mCameraInfo (+0x8140)
//   0x826A002C..0x826A0030  mfFieldOfView (+0x8180) = the camera's FOV (+0x58)
//   0x826A0034..0x826A004C  mfCosineHalfFov (+0x8184) = the cosine of FOV * flt_82002518 (0x3C0EFA35,
//                           pi/360): the product is single (`fmuls`), the cosine the DOUBLE `cos`
//                           @0x82C096A0, rounded once (`frsp`)
//   0x826A0050..0x826A0094  mfAspectRatio (+0x8188) = E_FLAG_WIDESCREEN of the camera's CURRENT flag
//                           set (`ld 0x140 ; clrldi 63`) ? SKF32_CAMERA_ASPECT_RATIO_WIDESCREEN :
//                           _NORMAL, lane x (`lfs 0(r11)`) -- the camera's own mfAspectRatio (+0x5C)
//                           is not read
//   0x826A0098..0x826A00A8  mfZoom (+0x818C) = GetZoomFromFOVDegs(the camera's FOV)
// Nothing on the console reads the four scalars back: every instruction on +0x8180..+0x818C is here,
// and the builders read the transform's rows 2 and 3 only.
// ---------------------------------------------------------------------------
void CollisionStateManager::SetCameraInfo(
    const BrnDirector::Camera::Camera& lrCamera)
{
    mCameraInfo.mTransform = lrCamera.GetTransform();
    mCameraInfo.mf32FieldOfView = lrCamera.GetFOV();
    mCameraInfo.mf32CosineHalfFov = static_cast<f32>(std::cos(
        static_cast<f64>(mCameraInfo.mf32FieldOfView * 0.0087266462f)));
    mCameraInfo.mf32AspectRatio =
        (lrCamera.GetState().IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_WIDESCREEN)
            ? SKF32_CAMERA_ASPECT_RATIO_WIDESCREEN
            : SKF32_CAMERA_ASPECT_RATIO_NORMAL).GetFloat();
    mCameraInfo.mf32Zoom = BrnDirector::Camera::Utils::GetZoomFromFOVDegs(
        lrCamera.GetFOV());
}

// DWARF BrnCollisionStateManager.cpp:3506..:3527 (a namespace-scope function, not a member; PS3 0x8828F4, ARTIST 0x826A0B18):
// the asserted camera state's bits, one statement per flag (:3515..:3524), each a conditional bin bit.
u32 MapCameraStateToBinFlags(const BrnDirector::Camera::CameraState* lpCameraState)
{
    typedef BrnDirector::Camera::CameraState CameraState;
    CGS_ASSERT_AT(lpCameraState != 0, "lpCameraState", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3615);
    u32 lx32Flags = 0;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_WIDESCREEN) ? 0x001u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA) ? 0x002u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_BUMPER_CAM) ? 0x004u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_SUPER_WIDE) ? 0x008u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_JUMP_CAMERA) ? 0x010u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_HARD_STOP_CAMERA) ? 0x020u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_TUMBLING_PLAYER_FOCUSED) ? 0x040u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_CRASH_CAMERA) ? 0x080u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_TAKEDOWN_CAMERA) ? 0x100u : 0u;
    lx32Flags |= lpCameraState->IsFlagSet(CameraState::E_FLAG_INTERNAL_CAR_CAMERA) ? 0x200u : 0u;
    return lx32Flags;
}

// DWARF BrnCollisionStateManager.cpp:3542..:3576 (a namespace-scope function; PS3 0x82AF6C, ARTIST 0x82688B88): the two
// asserts name the interface and its current-state pointer (:3547 / :3548, ARTIST lines 3651 / 3652), the switch is over the
// current mode type (:3550).
u32 MapGameModesToBinFlags(const BrnGameState::GameStateModuleIO::GameModeOutputInterface* lpGmi)
{
    namespace GameStateModuleIO = BrnGameState::GameStateModuleIO;
    CGS_ASSERT_AT(lpGmi != 0, "lpGmi", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3651);
    CGS_ASSERT_AT(lpGmi->GetCurrentState() != 0, "lpGmi->GetCurrentState()", KAC_BRNCOLLISIONSTATEMANAGER_CPP, 3652);
    switch (lpGmi->GetCurrentState()->GetGameModeType())
    {
    case GameStateModuleIO::E_MODE_OFFLINE_RACE:            return 0x0002u;
    case GameStateModuleIO::E_MODE_OFFLINE_SHOWTIME:
    case GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:         return 0x0004u;
    case GameStateModuleIO::E_MODE_ROAD_RAGE:               return 0x0008u;
    case GameStateModuleIO::E_MODE_PURSUIT:                 return 0x0010u;
    case GameStateModuleIO::E_MODE_BURNING_ROUTE:           return 0x0020u;
    case GameStateModuleIO::E_MODE_ELIMINATOR:              return 0x0040u;
    case GameStateModuleIO::E_MODE_STUNT_ATTACK:            return 0x1000u;
    case GameStateModuleIO::E_MODE_MARKED_MAN:              return 0x0080u;
    case GameStateModuleIO::E_MODE_TRAFFIC_ATTACK:          return 0x0100u;
    case GameStateModuleIO::E_MODE_ONLINE_RACE:             return 0x0200u;
    case GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:        return 0x0400u;
    case GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
    case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
    case GameStateModuleIO::E_MODE_ONLINE_MODE_END:         return 0x0800u;
    case GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN: return 0x2000u;
    case GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:  return 0x8000u;
    // ARTIST's jump table starts at -1 (`addi 1 ; cmplwi 0x12`, 0x82688BF4), so the no-mode value and the face-off mode are
    // case labels of their own that return the default's bin.
    case GameStateModuleIO::E_MODE_NONE:                    return 0x0001u;
    case GameStateModuleIO::E_MODE_FACE_OFF:                return 0x0001u;
    default:                                                return 0x0001u;
    }
}

// ---------------------------------------------------------------------------
// CollisionStateManager::ImportContactSpies<SpyQueue>  (DWARF cpp:1509; ARTIST 0x826DD090
// RaceCarContact [export hole, ppcdis], 0x826DD128 TrafficContact, 0x826DD1C0 DiscardedContact,
// 0x826EB490 PropContact):
//   lCameraInfo = mCameraInfo (`addis r26, this, 1 ; addi -0x7EC0`); lu32SpyCount = length
//   (`lwz r28, 8(queue)`); for each record: InputCollision lCollision(lCameraInfo, *this, lSpy,
//   lInputBuffer, lfTimeStamp, lfTimeStep) -> AddInputCollision(lCollision).
// The overload the record type picks is the console's builder: a PropContact the prop one, a
// DiscardedContact the discarded one (sub_826BDAE8), every other contact the regular one.
// ---------------------------------------------------------------------------
// EXPERIMENT (physnd r25): the element type of a spy queue, for DWARF's `lSpy` local.
template <typename Q> struct SpyEventOf;
template <typename T, s32 N> struct SpyEventOf< BrnPhysics::ContactSpy::ContactSpyQueue<T, N> > { typedef T Type; };
template <typename T, s32 N> struct SpyEventOf< CgsModule::EventQueue<T, N> > { typedef T Type; };

template <typename SpyQueue>
void CollisionStateManager::ImportContactSpies(const SpyQueue& lSpyQueue,
                                               const LogicInputBuffer& lInputBuffer,
                                               f32 lfTimeStamp, f32 lfTimeStep)
{
    const CameraInfo& lCameraInfo = mCameraInfo;
    const u32 lu32SpyCount = static_cast<u32>(lSpyQueue.GetLength());
    for (u32 lu32I = 0; lu32I < lu32SpyCount; ++lu32I)
    {
        const typename SpyEventOf<SpyQueue>::Type& lSpy = lSpyQueue.GetEvent(static_cast<s32>(lu32I));
        InputCollision lCollision(lCameraInfo, *this, lSpy, lInputBuffer, lfTimeStamp, lfTimeStep);
        AddInputCollision(lCollision);
    }
}

void CollisionStateManager::UpdateResolver(
    const BrnSound::Module::Io::RootInputBuffer& lrInput,
    const BrnSound::Logic::FrameInformation& lrFrame,
    f32 afDeltaTime)
{
    // 0x826F8F64..0x826F8F84 -- right after the three input getters, on EVERY call (no branch
    // around them): both bin lookup caches are rebuilt from their lists, exactly as
    // ResourcesAreReady first built them (+0x98 <- +0x8234, +0x4A0 <- +0x8244).
    maBinLoopupCache[InputCollision::E_REGULAR]
        .Build<Attrib::Gen::crashbinlist, Attrib::Gen::crashbin>(mCrashBinList);
    maBinLoopupCache[InputCollision::E_PROP]
        .Build<Attrib::Gen::propscrashbinlist, Attrib::Gen::propscrashbin>(mPropsCrashBinList);

    // 0x826F9238..0x826F92CC: the frame copy (mgr+0x81A0 <- the frame). The console makes it just
    // after the race-car cache update below; the two touch disjoint state, so it stays here at the
    // head. The director camera is a member of the input (GetDirectorCamera @0x82694B38 returns its
    // address) -- there is no null test on the console.
    if (KI_SPEW_COLLISION_INFO || KI_DEBUG_CULL_AGAINST_PLAYING)
    {
        CgsDev::StrStreamBase& lrLog = BrnSound::Debug::DebugComponent::mLogCombined;
        if (mFrameInformation.meImpactTime.GetCurrent() != lrFrame.meImpactTime.GetCurrent())
            lrLog << "[" << mfCurrentTime << "]>>>> IMPACT TIME STATE CHANGE, NOW: "
                  << KAPC_IMPACT_TIME_NAMES[DebugFlagIndex(lrFrame.meImpactTime.GetCurrent())] << "\n";
        if (mFrameInformation.meFatality.GetCurrent() != lrFrame.meFatality.GetCurrent())
        {
            const char* const lapFatalNames[3] = {"OFF", "ON", "START"};
            lrLog << "[" << mfCurrentTime << "]>>>> FATALITY STATE CHANGE, NOW "
                  << lapFatalNames[lrFrame.meFatality.GetCurrent()] << "\n";
        }
    }
    mFrameInformation = lrFrame;
    const BrnDirector::Camera::Camera& lrCamera = *lrInput.GetDirectorCamera();

    mx32CameraBinFlags = MapCameraStateToBinFlags(&lrCamera.GetState());              // 0x826F9180
    // The sound input holds the game state's 16-byte mode record as its own same-layout struct (BrnRootSoundModuleIo.h:305,
    // sizeof 0x10 both); ARTIST 0x826F919C hands that record straight to the function that takes the game state's type.
    mx32GameModeBinFlags = MapGameModesToBinFlags(reinterpret_cast<
        const BrnGameState::GameStateModuleIO::GameModeOutputInterface*>(lrInput.GetGameModeInterface()));   // 0x826F919C

    // 0x826F91E4..0x826F9234: the race-car cache is refreshed from the vehicle interface only while
    // the deformation output carries a state (`lwz r30, 0x70(deform) ; cmplwi ; beq`). It is what
    // MapPositionToOrientation reads for every contact's orientation.
    const BrnPhysics::Deformation::DeformationState* lpDeformationState =
        lrInput.GetDeformationInterface().mpDeformationState;
    if (lpDeformationState)
        mRaceCarCache.Update(lrInput.GetVehicleInterface(), *lpDeformationState);

    // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): a race car entering the cache, with
    // the transform and deformed box every contact's orientation will be read from.

    // 0x826F92D0..0x826F9328, on the frame just copied: any change of the impact time (either way,
    // `lwz 4 / lwz 0 ; cmpw ; bne` at +0x81E8) or the fatality turning to E_FATAL_START (+0x81E0,
    // `cmpw ; beq` then `cmpwi 2`) forgets every scrape in the history (`stb 0` to each slot's
    // mbValid, +0x1E69 stride 0x30).
    if (mFrameInformation.meImpactTime.HasChanged() ||
        mFrameInformation.meFatality.HasChangedTo(E_FATAL_START))
    {
        for (u32 lu32Index = 0; lu32Index < E_MAX_SCRAPE_HISTORY; ++lu32Index)
            maScrapeHistory[lu32Index].mbValid = false;
    }

    mu32InputCollisionCount = 0;                                                      // 0x826F933C
    SetCameraInfo(lrCamera);                                                          // 0x826F9340

    // 0x826F9344..0x826F9504: with contact data bound, each queue goes through ImportContactSpies
    // stamped with the manager's current time (`lfs f1, 4(r31)`) and the frame step. Console order:
    // race cars (data+0), traffic (+0x70A0), the discarded contacts (+0x193C0) -- then the glass,
    // hinging body-part, broken-joint, detached-part and car-part legs -- then the props (+0x167E0).
    // Each group retains its original live menu filter (0x82FFB920/B92C/B928/B924).
    const BrnPhysics::ContactSpy::ContactSpyInterface& lrContacts =
        lrInput.GetContactSpyQueueInterface();
    s32 liPropCount = 0;
    if (lrContacts.IsValid())
    {
        if (!KI_DEBUG_FILTER_NO_COLLISION)
        {
            ImportContactSpies(*lrContacts.GetRaceCarContacts(), lrInput, mfCurrentTime, afDeltaTime);
            ImportContactSpies(*lrContacts.GetTrafficContacts(), lrInput, mfCurrentTime, afDeltaTime);

            // 0x826F93C4..0x826F9408: the discarded contacts, through the inlined
            // ContactSpyInterface::GetDiscardedContacts ("mpData != NULL", h:219, then mpData + 0x193C0),
            // one builder each (sub_826BDAE8). CONSOLE FACT: the queue is empty on every frame. Its only
            // producer is PhysicsModule::BridgeSimulationToOutput draining VehicleManager::mDiscardedContacts
            // (0x825B055C..0x825B05EC), and nothing in the image appends to that one -- every instruction on
            // its seats is Construct's bind (0x8263BFA0..0x8263C060), a Clear (PrepareData 0x82633710,
            // DoCrashPrediction 0x82646198) or that drain. The leg runs as the console runs it, over nothing.
            const u32 lu32DiscardedFrom = mu32InputCollisionCount;
            ImportContactSpies(*lrContacts.GetDiscardedContacts(), lrInput, mfCurrentTime, afDeltaTime);
            // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): proves the leg is dispatched and
            // counts what it carried -- the first three frames, every 1800th after that (8 lines), and any
            // frame whose queue is not empty (16 lines).

        }
        // The deformation legs (item 3), on the deformation output the sound input carries (the
        // third input getter, r16): glass 0x826F9420, hinged parts (+0x74) 0x826F9438, broken joints
        // (+0x9F0) 0x826F9450, detached parts (+0x3A0) 0x826F9468, then ContactSpyData's physical
        // car-part contacts (+0x106C0, the inlined GetPhysicalCarPartContacts "mpData != NULL"
        // tripwire, h:195) 0x826F94B0.
        const BrnPhysics::Deformation::DeformationOutputInterface& lrDeformation =
            lrInput.GetDeformationInterface();
        // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): the inputs each deformation leg adds
        // (a budget PER LEG, so a burst on one leg cannot hide the others), the raw queue census on any
        // frame one of them is non-empty, and each glass event's state and suppression flag -- the
        // glass builder culls everything but an unsuppressed smash (0x826BE544..0x826BE564).
        // Per leg: up to 8 culled inputs and, separately, up to 24 live ones.
        if (!KI_DEBUG_FILTER_NO_GLASS)
            UpdateGlass(lrDeformation);

        if (!KI_DEBUG_FILTER_NO_BODY_PARTS)
        {
            UpdateHingingBodyParts(&lrDeformation.mJointedPartStateQueue);

            ImportContactSpies(lrDeformation.mBrokenJointNotificationQueue, lrInput, mfCurrentTime, afDeltaTime);

            ImportContactSpies(lrDeformation.mDetachedPartNotificationQueue, lrInput, mfCurrentTime, afDeltaTime);

            ImportContactSpies(*lrContacts.GetPhysicalCarPartContacts(), lrInput, mfCurrentTime, afDeltaTime);

        }

        if (!KI_DEBUG_FILTER_NO_PROPS)
        {
            liPropCount = lrContacts.GetPropContacts()->GetLength();
            ImportContactSpies(*lrContacts.GetPropContacts(), lrInput, mfCurrentTime, afDeltaTime);
        }
    }

    if (KI_DEBUG_SPEW_ALL_INPUT_COLLISIONS)
    {
        for (u32 luIndex = 0; luIndex < mu32InputCollisionCount; ++luIndex)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "Input Collision";
            maInputCollision[luIndex].DebugPrint(*this);
        }
    }

    // ARTIST 0x826F9590..9650. The original Force-ID audition really leaves
    // position, entity IDs and priority uninitialized. Preserve that broken
    // leftover rather than supply a newly invented camera/player position.
    static s32 siForcedSampleFrames = 0; // dword_8300C7A8
    if (KI_DEBUG_SAMPLE_ID_TO_PLAY_SMALL != -1 && siForcedSampleFrames++ == 120)
    {
        siForcedSampleFrames = 0;
        InputCollision lCollision;
        lCollision.maMaterial[0] = 2;
        lCollision.maMaterial[1] = 0x10;
        lCollision.meAction = AttribSys::Enums::eAction::Collision;
        lCollision.meOrientation = AttribSys::Enums::eOrientation::Front;
        lCollision.mePipeline = static_cast<InputCollision::EPipeline>(KI_DEBUG_PIPELINE_TOPLAY);
        lCollision.mbCull = false;
        lCollision.maParameter[0] = Splat(3.0f);
        lCollision.maParameter[1] = Splat(1.0f);
        lCollision.maParameter[2] = Splat(1.0f);
        AddInputCollision(lCollision);
    }
    // 0x826F9654..9714: Play Tons does set a position, but retains the same
    // indeterminate entity IDs/priority. Its sample override is in GetRandomSampleID.
    if (KI_DEBUG_SPAWN_LOTS_OF_SAMPLES)
    {
        InputCollision lCollision;
        lCollision.mPosition = mCameraInfo.mTransform.Pos();
        lCollision.maMaterial[0] = 2;
        lCollision.maMaterial[1] = 0x10;
        lCollision.meAction = AttribSys::Enums::eAction::Collision;
        lCollision.meOrientation = AttribSys::Enums::eOrientation::Front;
        lCollision.mePipeline = static_cast<InputCollision::EPipeline>(KI_DEBUG_PIPELINE_TOPLAY);
        lCollision.mbCull = false;
        lCollision.maParameter[0] = Splat(3.0f);
        lCollision.maParameter[1] = Splat(1.0f);
        lCollision.maParameter[2] = Splat(1.0f);
        AddInputCollision(lCollision);
    }

    UpdateScrapes(lrFrame);                                                           // 0x826F9720
    CullInputCollisions();                                                            // 0x826F9728
    ProcessCollisions();                                                              // 0x826F9730
}

bool CollisionStateManager::ProcessCollision(
    OutputCollision& lrOutput, const InputCollision& lrInput)
{
    // ARTIST826BEA20 writes the input fields directly, retaining unmodified state.
    lrOutput.mePipeline = lrInput.mePipeline;
    lrOutput.maMaterial[0] = lrInput.maMaterial[0];
    lrOutput.maMaterial[1] = lrInput.maMaterial[1];
    lrOutput.maEntityID[0] = lrInput.maEntityID[0];
    lrOutput.maEntityID[1] = lrInput.maEntityID[1];
    lrOutput.mPosition = lrInput.mPosition;
    lrOutput.meAction = lrInput.meAction;
    lrOutput.meOrientation = lrInput.meOrientation;
    lrOutput.maParameter[0] = lrInput.maParameter[0];
    lrOutput.maParameter[1] = lrInput.maParameter[1];
    lrOutput.maParameter[2] = lrInput.maParameter[2];
    lrOutput.mScrapeInfo = lrInput.mScrapeInfo;
    lrOutput.mfPriority = lrInput.mfPriorityAddition;
    lrOutput.meFatality = mFrameInformation.meFatality.GetCurrent();
    lrOutput.meImpactTime = mFrameInformation.meImpactTime.GetCurrent();

    switch (lrInput.mePipeline)
    {
    case InputCollision::E_REGULAR:
        SelectBin<Attrib::Gen::crashbinlist, Attrib::Gen::crashbin>(
            mCrashBinList, lrOutput);
        break;
    case InputCollision::E_PROP:
        SelectBin<Attrib::Gen::propscrashbinlist, Attrib::Gen::propscrashbin>(
            mPropsCrashBinList, lrOutput);
        break;
    default:
        CGS_FAIL_AT("lrInput.mePipeline < InputCollision::E_MAX_PIPELINES", CGS_ARTIST_FILE_BRNCOLLISIONFRAMEINFORMATION_H, 164);
        return false;
    }
    return true;
}

void CollisionStateManager::ProcessCollisions()
{
    // DWARF locals lbContinueProcessing and lu32I. ARTIST 0x826D3EA8: assert mu32InputCollisionCount <= 64 (cmplwi 0x40, line 2402,
    // 0x826D3EC4..0x826D3EE8); output i pairs with input i (0x826D3F14..0x826D3F20, strides 0xE0 / 0xA0). Each pass tests the previous
    // result first (0x826D3F08..0x826D3F10, r3 = 1 on entry) and the index is incremented after the call, so a rejected collision still
    // counts and the next pass stops; the final index is stored at +0x8194 (0x826D3F44).
    CGS_ASSERT_AT(mu32InputCollisionCount <= 64, "mu32InputCollisionCount <= E_MAX_COLLISION", CGS_ARTIST_FILE, 2402);
    bool lbContinueProcessing = true;
    u32 lu32I;
    for (lu32I = 0; lu32I < mu32InputCollisionCount; ++lu32I)
    {
        if (!lbContinueProcessing)
            break;
        lbContinueProcessing = ProcessCollision(maOutputCollision[lu32I], maInputCollision[lu32I]);
    }
    mu32OutputCollisionCount = lu32I;
}

// DWARF: a namespace-scope function (PS3 0x8E991C, ARTIST 0x82688778), the sort predicate of UpdateParams.
bool LessThanPriority(const OutputCollision* lpLeft, const OutputCollision* lpRight)
{
    return lpLeft->mfPriority < lpRight->mfPriority;
}

CgsSound::Logic::State* CollisionStateManager::GetFreeState(void* lpvObjectPtr)
{
    // DWARF locals lpState (BrnCollisionStateManager.cpp:683), lpOutputCollision (:688), lfAttachingPriority (:690),
    // lfLowestLivePriorty (:691), lpLowestLiveState (:692), lpIter (:694) and lbSuccess (:715). ARTIST 0x826BD928: no null
    // guard after the assert; the first free state wins; otherwise the live state of lowest priority below 999999.875
    // (0x820B2710) is detached when the incoming priority (+0xD0) beats it.
    CGS_ASSERT_AT(lpvObjectPtr != 0, "lpvObjectPtr", CGS_ARTIST_FILE, 757);
    CgsSound::Logic::State* lpState = GetHeadState();
    while (lpState != 0)
    {
        if (!lpState->IsAttached())
            return lpState;
        lpState = lpState->GetNextState();
    }

    const OutputCollision* lpOutputCollision = static_cast<const OutputCollision*>(lpvObjectPtr);
    f32 lfAttachingPriority = lpOutputCollision->mfPriority;
    // 999999.875 at 0x820B2710.
    f32 lfLowestLivePriorty = 999999.9f;
    CollisionState* lpLowestLiveState = 0;
    for (CollisionState* lpIter = static_cast<CollisionState*>(GetHeadState()); lpIter != 0;
         lpIter = static_cast<CollisionState*>(lpIter->GetNextState()))
    {
        if (lpIter->IsAttached() && lpIter->GetOutputCollision().mfPriority < lfLowestLivePriorty)
        {
            lfLowestLivePriorty = lpIter->GetOutputCollision().mfPriority;
            lpLowestLiveState = lpIter;
        }
    }

    if (lpLowestLiveState != 0 && lfAttachingPriority > lfLowestLivePriorty)
    {
        bool lbSuccess = lpLowestLiveState->Detach();
        if (lbSuccess)
        {
            if (KI_DEBUG_DETACHING)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "[" << mfCurrentTime << "]" << "Detaching playing Collision:";
                if (lpLowestLiveState->GetOutputCollision().mBinKey == 0)
                    BrnSound::Debug::DebugComponent::mLogCombined << " type scrape\n";
                else
                    lpLowestLiveState->GetOutputCollision().DebugPrint(*this);
                BrnSound::Debug::DebugComponent::mLogCombined << "[" << mfCurrentTime << "]" << "to attach this:";
                lpOutputCollision->DebugPrint(*this);
            }
            return lpLowestLiveState;
        }
    }
    return 0;
}

void CollisionStateManager::UpdateParams(f32 afDeltaTime)
{
    BrnSound::Module::SoundLogicModule* lpModule =
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule());
    CGS_ASSERT(lpModule != 0, "lpSoundLogicModule");
    if (lpModule)
    {
        BrnSound::Module::Io::LogicInputBuffer* lpInput =
            lpModule->GetBrnInputStructure();
        if (lpInput &&
            lpInput->GetPlayerActiveRaceCarIndex() !=
                E_ACTIVE_RACE_CAR_INDEX_INVALID)
        {
            UpdateResolver(*lpInput, lpModule->GetFrameInformation(), afDeltaTime);

            OutputCollision* lapCollisions[64] = {};
            for (u32 luIndex = 0; luIndex < mu32OutputCollisionCount; ++luIndex)
                lapCollisions[luIndex] = &maOutputCollision[luIndex];
            std::sort(lapCollisions,
                      lapCollisions + mu32OutputCollisionCount,
                      &LessThanPriority);
            for (u32 luIndex = 0; luIndex < mu32OutputCollisionCount; ++luIndex)
            {
                if (!PlayCollision(lapCollisions[luIndex]))
                {
                    // [DIAG] NOT IN THE X360 BINARY (BRN_COLLISION_AUDIO_DIAG): the pool had no
                    // free state and no attached one of lower priority, so this output and every
                    // one after it goes unvoiced this frame.
                    break;
                }
            }
        }
    }
    CgsSound::Logic::StateManager::UpdateParams(afDeltaTime);
}

// ---------------------------------------------------------------------------
// CollisionStateManager::FindCollisionContentSpec  (DWARF BrnCollisionStateManager.cpp:3376, const; ARTIST 0x826A0598,
// 100 B, export name cut at "CollisionStateMan")
//
// Interns the requested content-spec name and looks it up in K_CollisionSpliceBanks (the one-entry table at 0x83005F24
// that Prepare also reads, 0x826F8CF4): the bank's index on a hit, E_COLLISION_SPLICE_BANK_MAX on a miss. DWARF's locals
// are `Name lName` (:3378) and `uint32_t i` (:3379); the PS3 line table reads CgsCommon.h:127 (the Name constructor)
// then the table at :3381. SelectBin<> calls it with the bin's mSpliceBankAsset (0x826AA770).
// ---------------------------------------------------------------------------
ECollisionSpliceBankType CollisionStateManager::FindCollisionContentSpec(const char* lpcSpecName) const
{
    CgsSound::Playback::Name lName(lpcSpecName);
    for (u32 i = 0; i < E_COLLISION_SPLICE_BANK_MAX; ++i)
    {
        if (K_CollisionSpliceBanks[i] == lName)
            return static_cast<ECollisionSpliceBankType>(i);
    }
    return E_COLLISION_SPLICE_BANK_MAX;
}

// CrashBinUtils<CrashBin>::GetSampleIds (ARTIST 0x8268DC18 crashbin, 0x8268FE90 propscrashbin; DWARF
// BrnCollisionStateManager.h:538) is defined in BrnCollisionStateManager.h, where ARTIST's asserts place it;
// the two explicit instantiations at the end of this file emit the out-of-line copies.

// ---------------------------------------------------------------------------
// CollisionStateManager::SelectBin<List, Bin>  (DWARF BrnCollisionStateManager.h:733, cpp:2418..2660; ARTIST
// 0x826A97E8 <crashbinlist, crashbin> and 0x826A8828 <propscrashbinlist, propscrashbin>, 4,032 B each, export names
// cut at "...CollisionStateManager@Collision@Logic@BrnSound@@IAAXABVcrashbinlis")
//
// Picks the crash bin of an output collision. DWARF's locals: lCache / luBinCount / lbAllowInverseLookup (:2437..:2439),
// luBinIndex (:2441), lBinsMaterialA / lBinsMaterialB / lbMaterialMatch (:2443..:2445), the search index i with lEntry /
// lbMatch / lbInverseMatch (:2448..:2452), lBinKey (:2475), lCrashBin (:2476), lIntensityNormalized (:2566) and the two
// 256-byte name buffers (:2637 / :2638). The search runs from luBinIndex to the first cache entry whose materials
// match (ARTIST 0x826A9A50..0x826A9B38), then the bin of that index is tested; every mismatch moves to the next bin
// (0x826AA5C0). Each debug line is `"BinLogic: " "Bin# " <index> ": " <text>` (ARTIST r23 / r19 / r24 strings).
// ---------------------------------------------------------------------------
template <typename ListType, typename BinType>
void CollisionStateManager::SelectBin(const ListType& lBinlist, OutputCollision& lOutputCollision)
{
    // 0x826A9808..0x826A9820 (propscrash 0x826A8848..0x826A8860): the sample id is cleared first, then a collision
    // whose SECOND material is exactly 1 -- the value MapEntityIdToMaterial gives an unhandled owner -- selects no
    // bin at all (`ld 0x10 ; cmpldi 1 ; beq` straight to the epilogue).
    lOutputCollision.miSampleID = -1;
    if (lOutputCollision.maMaterial[1] == 1)
        return;
    if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 1)
        lOutputCollision.DebugPrint(*this);
    // 0x826A984C..0x826A9870: the pipeline index assert, ARTIST's own line 2513 of this file (the PS3 line is 2435).
    CGS_ASSERT_AT(lOutputCollision.mePipeline < InputCollision::E_MAX_PIPELINES,
                  "lOutputCollision.mePipeline < InputCollision::E_MAX_PIPELINES", CGS_ARTIST_FILE, 2513);

    // The material pair of every bin comes from THIS PIPELINE'S LOOKUP CACHE, built by ResourcesAreReady --
    //   0x826A987C  mulli r10, mePipeline, 0x408 ; addi 0x98   == &maBinLoopupCache[mePipeline]
    //   0x826A9894  lwz muEntryCount                            == the walk's bound
    //   0x826A9A6C  GetEntry(i) (its "lu32Index < muEntryCount" assert, h:252)
    //   0x826A9A94..0x826A9AE8  forward  (mat[0] & A) && (B & mat[1])
    //                           reverse  (mat[1] & A) && (B & mat[0]), taken only on the REGULAR
    //                           pipeline (0x826A9884 cntlzw -> the `pipeline == 0` byte)
    const BinLookupCache& lCache = maBinLoopupCache[lOutputCollision.mePipeline];
    u32 luBinCount = lCache.GetEntryCount();
    bool lbAllowInverseLookup = lOutputCollision.mePipeline == InputCollision::E_REGULAR;

    for (u32 luBinIndex = 0; luBinIndex < luBinCount; ++luBinIndex)
    {
        s64 lBinsMaterialA = 0;
        s64 lBinsMaterialB = 0;
        bool lbMaterialMatch = false;
        for (u32 i = luBinIndex; i < luBinCount; ++i)
        {
            const BinLookupCache::CacheEntry& lEntry = lCache.GetEntry(i);
            bool lbMatch =
                (lOutputCollision.maMaterial[0] & lEntry.mx64MaterialA) != 0 &&
                (lEntry.mx64MaterialB & lOutputCollision.maMaterial[1]) != 0;
            bool lbInverseMatch =
                (lOutputCollision.maMaterial[1] & lEntry.mx64MaterialA) != 0 &&
                (lEntry.mx64MaterialB & lOutputCollision.maMaterial[0]) != 0;
            if (lbMatch || (lbInverseMatch && lbAllowInverseLookup))
            {
                lBinsMaterialA = lEntry.mx64MaterialA;
                lBinsMaterialB = lEntry.mx64MaterialB;
                luBinIndex = i;
                lbMaterialMatch = true;
                break;
            }
        }
        if (!lbMaterialMatch)
            break;

        // lBinKey is DWARF's Attribute::Key: ARTIST carries it as a 64-bit value (`ld r25, 8(r3)` at 0x826A9B80, no
        // clrldi); the typedef is 64-bit since x360 002dcc796 (AttributeKey.h).
        Attribute::Key lBinKey = lBinlist.GetCrashBinCollectionKey(luBinIndex);
        BinType lCrashBin(lBinKey, 0);

        if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 3)
        {
            // The hex fields go through operator<<(void*) (CgsStrStream.h:625, saved print mode / hex / restore: ARTIST
            // 0x826A9CD8..0x826A9D9C, PS3 lines CgsStrStream.h:627 / :637 at every site).
            BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Trying Bin " << luBinIndex << "\t";
        }
        // A second `if` of its own: ARTIST re-reads KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE and tests it again (0x826A9C70).
        if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 3)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin is like..."
                << " MAt A: " << reinterpret_cast<void*>(lCrashBin.mMaterialA())      // 0x826A9CDC ld r5, 0x40
                << " MAt B: " << reinterpret_cast<void*>(lCrashBin.mMaterialB())      // 0x826A9D14 ld r5, 0x38
                << " Orient: " << reinterpret_cast<void*>(lCrashBin.mOrientation())    // 0x826A9D4C lwz r5, 0x15C
                << " Action: " << reinterpret_cast<void*>(lCrashBin.mAction())         // 0x826A9D84 lwz r5, 0x180
                << "\t";
        }
        if ((lCrashBin.mCameras() & mx32CameraBinFlags) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Camera Mismatch, bin flags [" << reinterpret_cast<void*>(lCrashBin.mCameras())   // 0x826A9EAC lwz r5, 0x17C
                    << "], game-flags [" << reinterpret_cast<void*>(mx32CameraBinFlags)   // 0x826A9EE8 lwz r5, 0(r29)
                    << "], next...\n";
            }
            continue;
        }

        if ((lCrashBin.mGameModes() & mx32GameModeBinFlags) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Game mode mismatch, bin flags [" << reinterpret_cast<void*>(lCrashBin.mGameModes())   // 0x826A9FF8 lwz r5, 0x174
                    << "], game flags [" << reinterpret_cast<void*>(mx32GameModeBinFlags)   // 0x826AA034 lwz r5, 0(r29)
                    << "], next...\n";
            }
            continue;
        }

        // 0x826AA068..0x826AA0FC / 0x826AA0FC..0x826AA198: the impact time and the fatality come from the manager's own
        // frame information (this + 0x81E8 / + 0x81E0), not from the output collision.
        if ((lCrashBin.mImpactTime() & mFrameInformation.meImpactTime.GetCurrent()) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Impact time Mismatch, next\n";
            continue;
        }

        if ((lCrashBin.mFatalityFlag() & (1u << mFrameInformation.meFatality.GetCurrent())) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Fatality Mismatch, next\n";
            continue;
        }

        if ((lCrashBin.mOrientation() & static_cast<u32>(lOutputCollision.meOrientation)) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Orientaion Mismatch, next\n";
            continue;
        }

        if ((lCrashBin.mAction() & static_cast<u32>(lOutputCollision.meAction)) == 0)
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Detach Mismatch, next\n";
            continue;
        }

        // 0x826AA22C..0x826AA2B0: the squared bounds are splatted and compared against the distance (a VecFloat).
        if (lOutputCollision.maParameter[1] > lCrashBin.DistanceFactor_Max() * lCrashBin.DistanceFactor_Max() ||
            lOutputCollision.maParameter[1] < lCrashBin.DistanceFactor_Min() * lCrashBin.DistanceFactor_Min())
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Distance mismatch..." << "BinMin: " << lCrashBin.DistanceFactor_Min()
                    << "BinMax: " << lCrashBin.DistanceFactor_Max()
                    << "Distance: " << static_cast<f32>(rw::math::vpu::Sqrt(lOutputCollision.maParameter[1])) << "\n";
            }
            continue;
        }

        // 0x826AA2B4 `stb r22, 0xD4(r29)`: the bin index is stored as soon as the distance test passes -- before
        // the impulse test can still reject this bin.
        lOutputCollision.miBinIndex = static_cast<s8>(luBinIndex);
        // The impulse is the lane read in place (`lfs f31, 0x50(r29)` at 0x826AA2B8, then the same register at every use):
        // VecFloat::GetFloat (the D16 note in vec_float_type_inline.h), not operator float's stvx128 / lfs copy.
        if (lOutputCollision.maParameter[0].GetFloat() < lCrashBin.PhysicsImpulseNormalization_MIN())
        {
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                    << "Impulse too small..." << "BinMin = " << lCrashBin.PhysicsImpulseNormalization_MIN()
                    << "Impulse = " << lOutputCollision.maParameter[0].GetFloat() << "\n";
            }
            continue;
        }

        // 0x826AA320 `std r25, 0x90(r29)`: the bin's collection key, stored before the size test.
        lOutputCollision.mBinKey = lBinKey;

        // 0x826AA324..0x826AA34C: normalise over [MIN, MAX], then clamp with two fsel's (DWARF: rw::math::fpu::Clamp<float>).
        // There is no guard for MAX == MIN: such a bin normalises to 1.0.
        f32 lIntensityNormalized = rw::math::fpu::Clamp(
            (lOutputCollision.maParameter[0].GetFloat() - lCrashBin.PhysicsImpulseNormalization_MIN()) /
            (lCrashBin.PhysicsImpulseNormalization_MAX() - lCrashBin.PhysicsImpulseNormalization_MIN()),
            0.0f, 1.0f);
        if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 3)
        {
            BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Impulse "
                << lOutputCollision.maParameter[0].GetFloat() << "normalized to " << lIntensityNormalized << "\n";
        }

        // 0x826AA38C..0x826AA4F0: the normalised impulse picks ONE size against the bin's IntensityThreshold (Y for
        // large, X for medium). A bin with no sample of that size is abandoned for the NEXT bin (each of the three arms:
        // `li r11, -1 ; stw r11, 0xD8(r29)`, then the loop's continue) -- there is no fallback to a smaller size.
        if (lIntensityNormalized > lCrashBin.IntensityThreshold().GetY())
        {
            if (lCrashBin.mNumCollisionsLarge() > 0)
            {
                lOutputCollision.meSize = E_SIZE_LARGE;                                       // 0x826AA654
            }
            else
            {
                lOutputCollision.miSampleID = -1;
                if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                    BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                        << "No large samples in this bin, next\n";
                continue;
            }
        }
        else if (lIntensityNormalized > lCrashBin.IntensityThreshold().GetX())
        {
            if (lCrashBin.mNumCollisionsMedium() > 0)
            {
                lOutputCollision.meSize = E_SIZE_MEDIUM;                                      // 0x826AA65C
            }
            else
            {
                lOutputCollision.miSampleID = -1;
                if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                    BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                        << "No medium samples in this bin, next\n";
                continue;
            }
        }
        else
        {
            if (lCrashBin.mNumCollisionsSmall() > 0)
            {
                lOutputCollision.meSize = E_SIZE_SMALL;                                       // 0x826AA664
            }
            else
            {
                lOutputCollision.miSampleID = -1;
                if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 2)
                    BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Bin# " << luBinIndex << ": "
                        << "No small samples in this bin, next\n";
                continue;
            }
        }

        if (KI_SPEW_COLLISION_BIN_LOGIC)
        {
            char lacBufferA[256];
            char lacBufferB[256];
            Debug_GetMaterialBitfieldNames(lBinsMaterialA, lOutputCollision.mePipeline, lacBufferA, 256);
            Debug_GetMaterialBitfieldNames(lBinsMaterialB, InputCollision::E_REGULAR, lacBufferB, 256);
            if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 1)
            {
                BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "I'm happy with bin " << luBinIndex
                    << "\t" << "A = [" << lacBufferA << "], B = [" << lacBufferB << "]\n";
            }
        }

        // The accepted bin (0x826AA73C..0x826AA790): the splatted normalised impulse, sample id 0, the bin's
        // content-spec bank, its priority added.
        lOutputCollision.mNormalizedImpulse = lIntensityNormalized;
        lOutputCollision.miSampleID = 0;
        lOutputCollision.meBankType = FindCollisionContentSpec(lCrashBin.mSpliceBankAsset());
        lOutputCollision.mfPriority += lCrashBin.Priority();
        return;
    }

    if (KI_SPEW_COLLISION_BIN_LOGIC_VERBOSE >= 1)
        BrnSound::Debug::DebugComponent::mLogCombined << "BinLogic: " << "Totally failed... \n";
    if (KI_DEBUG_CULL_AGAINST_PLAYING >= 2)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "Failed Bin Logic: ";
        lOutputCollision.DebugPrint(*this);
    }
}

template <typename BinType>
void CollisionStateManager::GetRandomSampleID(OutputCollision& lrOutput)
{
    BinType lBin(lrOutput.mBinKey, 0);
    CGS_ASSERT_AT(lBin.IsValid(), "lCrashBin.IsValid()", CGS_ARTIST_FILE, 2297);

    const int& (BinType::*lpGetCount)() const =
        lrOutput.meSize == E_SIZE_LARGE
            ? &BinType::mNumCollisionsLarge
            : (lrOutput.meSize == E_SIZE_MEDIUM
                ? &BinType::mNumCollisionsMedium
                : &BinType::mNumCollisionsSmall);
    const int& (BinType::*lpGetItem)(u32) const =
        lrOutput.meSize == E_SIZE_LARGE
            ? &BinType::mCollisionsLarge
            : (lrOutput.meSize == E_SIZE_MEDIUM
                ? &BinType::mCollisionsMedium
                : &BinType::mCollisionsSmall);

    u16 lauSampleIds[32] = {};
    const u16 luNumSamples = static_cast<u16>(CrashBinUtils<BinType>::GetSampleIds(
        &lBin, lpGetCount, lpGetItem, lauSampleIds, 32u));
    if (luNumSamples == 0)
    {
        lrOutput.miSampleID = -1;
        return;
    }

    CGS_ASSERT(lrOutput.meBankType >= E_COLLISION_SPLICE_BANK_COLLISION &&
               lrOutput.meBankType < E_COLLISION_SPLICE_BANK_MAX,
               "leSpliceBankType < E_COLLISION_SPLICE_BANK_MAX");
    CgsSound::Utils::SelectionHistory<512, u16, u16, 65536>& lrHistory =
        maSelectionHistory[lrOutput.meBankType];
    const u16 luSampleId =
        lrHistory.FindRandomOldest<u16, 32>(lauSampleIds, luNumSamples);
    lrHistory.Update(luSampleId);
    lrOutput.miSampleID = static_cast<s32>(luSampleId);
    if (KI_DEBUG_SAMPLE_ID_TO_PLAY_SMALL != -1)
        lrOutput.miSampleID = KI_DEBUG_SAMPLE_ID_TO_PLAY_LARGE + KI_DEBUG_SAMPLE_ID_TO_PLAY_SMALL;
    if (KI_DEBUG_SPAWN_LOTS_OF_SAMPLES)
    {
        lrOutput.miSampleID = static_cast<s32>(
            static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
                ->GetRandomGenerator().RandomUInt(0, 100));
    }
}

// Explicit instantiations (the two crash-bin specialisations the X360 build emits).
template struct CrashBinUtils< Attrib::Gen::crashbin >;
template struct CrashBinUtils< Attrib::Gen::propscrashbin >;

} // namespace Collision
} // namespace Logic
} // namespace BrnSound

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNCOLLISIONFRAMEINFORMATION_H
