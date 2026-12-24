#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822C9A48 references 0x8201AE48.
#include "GameSource/GameState/Offences/BrnDriveThruManager.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/Offences/BrnDriveThruManager.cpp"
#include <cstddef>   // offsetof (layout asserts)
#include <cstring>   // memset/memcpy (opaque action payloads)
#include "rw/math/vpu/vector3_operation.h"                          // rw::math::vpu::operator- (discovery delta)

#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CgsDev::Assert::Begin/Fire/EndAssert
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"             // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"     // CgsModule::VariableEventQueue<13312,16> (game-action queue)
#include "GameShared/GameClasses/System/Timer/CgsTimerRequestInterface.h" // CgsSystem::TimerRequestInterface / TimerRequests (SetPlayerCarDriver)

#include "SharedClasses/Trigger/BrnTriggerData.h"        // BrnTrigger::TriggerData (GetGenericRegion*/count)
#include "SharedClasses/Trigger/BrnGenericRegion.h"      // BrnTrigger::GenericRegion (Type, GetType/IsDriveThru/GetId)
#include "SharedClasses/Trigger/BrnRegion.h"             // BrnTrigger::BoxRegion (GetPosition/ComputeTransform)
#include "SharedClasses/DataLists/VehicleList.h"         // BrnResource::VehicleList (GetVehicleIndex/GetVehicleData)
#include "SharedClasses/DataLists/VehicleListEntry.h"    // BrnResource::VehicleListEntry
#include "SharedClasses/Graphics/BrnGlobalColourPalette.h"  // BrnWorld::GlobalColourPalette

#include "SharedClasses/Progression/BrnTrainingTypes.h"           // BrnProgression::ETrainingType
#include "GameSource/GameState/Progression/BrnProfile.h"           // BrnProgression::Profile / ProfileEvent
#include "GameSource/GameState/Progression/BrnProgressionManager.h"// BrnProgression::ProgressionManager
#include "GameSource/GameState/Progression/BrnProgressionCarData.h" // BrnProgression::CarData (GetId/SetColourIndex/SetPaletteIndex)
#include "SharedClasses/Progression/BrnProgressionData.h"          // BrnProgression::ProgressionData / EventJunction
#include "SharedClasses/Progression/BrnRaceEventData.h"            // BrnProgression::RaceEventData (GetUnlockCarId)
#include "GameSource/GameState/CarSelect/BrnCarSelectManager.h"    // BrnGameState::CarSelectManager (EnterJunkyard)
#include "GameSource/GameState/TrainingManager/BrnTrainingManager.h"// BrnGameState::TrainingManager
#include "GameSource/GameState/ModeManager/BrnModeManager.h"       // BrnGameState::ModeManager
#include "GameSource/GameState/BrnGameStateModule.h"               // BrnGameState::GameStateModule (CheckForAllEventsBeingFound)
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // OnFindAllCarParks/OnBodyShop
#include "GameSource/GameState/BrnGameStateModuleIO.h"             // GameStateModuleIO::OutputBuffer
#include "GameSource/GameState/BrnGameActions.h"                   // GameStateModuleIO::JunctionInfoAction (the action-201 record)
                                                                   //   + EGameModeType (E_MODE_BURNING_ROUTE)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface

namespace BrnGameState
{

using BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface;
typedef CgsModule::VariableEventQueue<13312, 16> GameActionQueueImpl;

// ============================================================================
// The file-scope tunables, in DWARF order (BrnDriveThruManager.cpp:34..:51). The dump prints no `extern` for
// any of them, so each has internal linkage. ARTIST's unity .rdata holds one word per REFERENCED const, in this
// order (0x8202AD1C: 3.0, 0.9, 1.0, 0.526316, 75.0, 5.0, a pad word, then the 46-float table at 0x8202AD38); an
// unreferenced const emits nothing.
// ============================================================================
// :34 -- no ARTIST word: Construct (0x8236E314) and Prepare load the shared -1.0 pool word 0x820037C8, so no body
// of the TU references this const; the stores below write the literal.
static const f32 KF_DRIVE_THRU_INACTIVE_TIME             = -1.0f;
static const f32 KF_DRIVE_THRU_PRESENTATION_TIME         =  3.0f;   // :37  0x8202AD1C (HandleDriveThru arms with it)
static const f32 KF_DRIVE_THRU_CLOSED_DEBOUNCE_TIME      =  0.9f;   // :38  0x8202AD20
static const f32 KF_DRIVE_THRU_SLOW_MO_DEACTIVATE_TIME   =  1.0f;   // :39  0x8202AD24
// :40 -- ARTIST .data 0x82CDBD90 = 2.1 (the Update hand-back threshold, loaded at 0x8239F0B8): a const built from
// two other consts is a .data object, its operands stay in .rdata.
static const f32 KF_DRIVE_THRU_CLOSED_MESSAGE_TIME       =  KF_DRIVE_THRU_PRESENTATION_TIME - KF_DRIVE_THRU_CLOSED_DEBOUNCE_TIME;
static const f32 KF_DRIVE_THRU_SLO_MO                    =  0.52631581f;   // :43  0x8202AD28 (10/19; SetPlayerCarDriver 0x823867E4)
static const f32 KF_DRIVE_THRU_DISCOVERY_DISTANCE        =  75.0f;  // :46  0x8202AD2C
// :47 -- ARTIST .data 0x82CDBD94 = 5625.0 (Update compares the squared separation with it, 0x8239F190).
static const f32 KF_DRIVE_THRU_DISCOVERY_DISTANCE_SQ     =  KF_DRIVE_THRU_DISCOVERY_DISTANCE * KF_DRIVE_THRU_DISCOVERY_DISTANCE;
static const f32 KF_DRIVE_THRU_DISCOVERY_MAX_Y_SEPARATION =  5.0f;  // :48  0x8202AD30
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82FADEC8 (.bss, set by the TU's dynamic initialiser at
// 0x82C4D730: `lfs 0x82CDBD90 ; lfs 0x82001C98 (1.0) ; fsubs ; stfs`). Its one reader is HandleDriveThru 0x8239B698.
static const f32 KF_DRIVE_THRU_JUST_ARMED_BOUND          =  KF_DRIVE_THRU_CLOSED_MESSAGE_TIME - KF_DRIVE_THRU_SLOW_MO_DEACTIVATE_TIME;

// X360 rodata `unk_8202AD38`: one exit-speed entry per DriveThruTriggerData slot. Update
// @0x8239F074 initialises r28=this+0x20 (the first mfTimeToActiveation) and r27=unk_8202AD38,
// then @0x8239F250..0x8239F260 advances r28 += 0x30 and r27 += 4 for 0x2E iterations.
static const f32 KAF_MAX_DRIVE_THRU_EXIT_SPEEDS[KI_MAX_DRIVE_THRUS_IN_THE_WORLD] =
{
    100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 100.0f,
    100.0f, 100.0f, 100.0f,  85.0f, 100.0f,  75.0f, 120.0f, 140.0f,
    120.0f, 120.0f, 120.0f,  90.0f, 100.0f,  80.0f, 130.0f,  75.0f,
    140.0f, 140.0f, 100.0f, 130.0f, 100.0f, 130.0f, 140.0f, 100.0f,
    130.0f, 120.0f, 100.0f, 140.0f,  80.0f, 140.0f, 110.0f, 100.0f,
    130.0f, 100.0f, 140.0f, 100.0f, 110.0f, 100.0f
};
CGS_STATIC_ASSERT(((sizeof(KAF_MAX_DRIVE_THRU_EXIT_SPEEDS) / sizeof(KAF_MAX_DRIVE_THRU_EXIT_SPEEDS[0]))
              == KI_MAX_DRIVE_THRUS_IN_THE_WORLD),
              "drive-thru exit speed table must stay aligned to the 46 trigger slots");
// ----------------------------------------------------------------------------
// X360-attested game-action event-type ids + payload sizes (the literal `li r5,<type>` /
// `li r6,<size>` immediates each AddEvent is given). Names mirror the GameStateModuleIO action
// structs the DWARF cpp lists; their field layouts are NOT in the exports, so the payloads are
// posted as sized opaque buffers (see `flagged`).
// ----------------------------------------------------------------------------
enum EGameAction
{
    KI_ACTION_GAS_STATION_DRIVE_THRU  = 100,  // size 144 (0x90)
    KI_ACTION_STOP_DRIVE_THRU_PRES    = 101,  // size 1
    KI_ACTION_STOPPED_DRIVE_THRU      = 102,  // size 1
    KI_ACTION_BODY_SHOP_DRIVE_THRU    = 97,   // size 144
    KI_ACTION_PAINT_SHOP_DRIVE_THRU   = 98,   // size 144
    KI_ACTION_DRIVE_THRU_DISCOVERED   = 104,  // size 12
    KI_ACTION_ALL_DRIVE_THRUS_FOUND   = 105,  // size 1
    KI_ACTION_REQUEST_AUTO_SAVE       = 55,   // size 1
    KI_ACTION_HUD_CANT_PAINT          = 263,  // size 1
    KI_ACTION_HUD_MUST_FIX_CAR        = 264,  // size 1
    KI_ACTION_CLOSE_DRIVE_THRU        = 46,   // size 8
    KI_ACTION_SEND_JUNCTION_PLAYER_AT = 201,  // size 40 (0x28)
    // [drive-thru wave 2026-08-27] SetPlayerCarDriver's post. Already pinned and named in
    // BrnGameActions.h:388 as E_ACTION_SET_PLAYER_CAR_DRIVER (`li r5,7` + `li r6,0x30`
    // @0x8238681C/0x82386824); mirrored here with this TU's other action ids.
    KI_ACTION_SET_PLAYER_CAR_DRIVER   = 7,    // size 48 (0x30)
};

// Reinterpret the forward-declared queue handle the callers hold (an GameStateModuleIO::GameActionQueue*,
// X360 == OutputBuffer this+4) to the real CgsModule::VariableEventQueue<13312,16>. (Established
// precedent: BrnTriggerQueryManager.cpp.)
static inline GameActionQueueImpl* AsActionQueue(GameStateModuleIO::GameActionQueue* lpQueue)
{
    // IDENTITY. GameStateModuleIO::GameActionQueue IS CgsModule::VariableEventQueue<13312,16>
    // (BrnGameStateSharedIO.h). The helper survives only as the call-site vocabulary.
    return lpQueue;
}

// ============================================================================
// ⭐⭐ [drive-thru wave 2026-08-27] THE 144-BYTE SHOP-ACTION PAYLOAD -- RECOVERED.
//
// The FLAG that stood here ("GasStation/BodyShop/PaintShop action struct layouts not recovered")
// is PAID. The layout was never in a declaration to find: it is recovered from the STORES
// ProcessDriveThru @0x8239B6E8 makes into its stack buffer, cross-checked against every reader.
// Frame is `stwu r1,-0x250(r1)` and the pointer handed to AddEvent is `addi r4, r1, 0xA0`, so
// var_1B0 == payload+0, var_130 == payload+128, var_12C == payload+132, var_128 == payload+136.
//
// COMMON HEADER, all three actions:
//   +0x00..0x3F (64B)  the cached region transform, BoxRegion::ComputeTransform(&mBoxRegionCache),
//                      stored as four `stvx128`s into var_1B0/1A0/190/180.
//   +0x40..0x7F (64B)  a 4x4 IDENTITY matrix, built from f0=1.0 / f31=0.0 and stored into
//                      var_170/160/150/140. Rows (1,0,0,0)(0,1,0,0)(0,0,1,0)(0,0,0,**0**) --
//                      note the last element is 0.0, not 1.0; that is what the asm stores.
// READERS confirm both: MainDirector::ProcessInputQueue @0x822372F8 copies payload+0x40 to
// this+210992 (`addi r11, r30, 0x40`) and payload+0x00 to this+211056 (`lvx128 v0, r0, r30`).
//
// PER-ACTION TAIL:
//   action 100 (gas)   +128 u8   (lbIsOnline == false)        `stb r11, var_130`  @0x8239B968
//   action  97 (body)  +128 u32  player physics-state id      `stw r11, var_130`  @0x8239BBAC
//                      +132 u8   (lbIsOnline == false)        `stb r11, var_12C`  @0x8239BB58
//                      +133 u8   constant 1                   `stb r26, var_12C+1`@0x8239BAC8
//   action  98 (paint) +128 u32  colour index                 `stw r7,  var_130`  @0x8239BD8C
//                      +132 u32  palette index (forced 2)     `stw r11, var_12C`  @0x8239BCF8
//                      +136 u8   (lbIsOnline == false)        `stb r11, var_128`  @0x8239BCE8
// The console leaves every byte outside those stores untouched. Preserve that
// behavior when posting the complete 144-byte record.
//
// ⛔ THE OLD BODY WAS WRONG IN THREE WAYS AT ONCE, and each would have been invisible to every
// gate we run: it wrote only ONE matrix (so payload+0x40, the identity block MainDirector copies,
// was zero), it put the offline flag at [143] where NOTHING reads it, and it left +128 zero for
// action 97 -- which is the entity id DeformationManager::ProcessResetDeformationModelEvent looks
// the car up by, i.e. the body-shop repair would have reset deformation model 0 or asserted
// "Failed to find deformation model to deactivate" [[silent-drop-stubs]].
// ============================================================================
static void PostShopAction(GameActionQueueImpl* lpQueue, const BrnTrigger::BoxRegion& lrCache,
                           s32 liActionType, bool lbIsOnline,
                           u32 luEntityId, s32 liColourIndex, s32 liPaletteIndex)
{
    u8 lacPayload[144];

    // +0x00: the cached region transform.
    const Matrix44Affine lTransform = lrCache.ComputeTransform();
    std::memcpy(lacPayload, &lTransform, 64);

    // +0x40: the identity block the console builds inline. Last row is (0,0,0,0) per the asm.
    f32 lafIdentity[16] = { 1.0f, 0.0f, 0.0f, 0.0f,
                            0.0f, 1.0f, 0.0f, 0.0f,
                            0.0f, 0.0f, 1.0f, 0.0f,
                            0.0f, 0.0f, 0.0f, 0.0f };
    std::memcpy(lacPayload + 64, lafIdentity, 64);

    // The offline flag is `(a6 == 0)`, i.e. TRUE when NOT online -- and it lives at a different
    // offset per action because each action's scalars come first.
    const u8 lucNotOnline = lbIsOnline ? 0u : 1u;

    if (liActionType == KI_ACTION_GAS_STATION_DRIVE_THRU)
    {
        lacPayload[128] = lucNotOnline;
    }
    else if (liActionType == KI_ACTION_BODY_SHOP_DRIVE_THRU)
    {
        std::memcpy(lacPayload + 128, &luEntityId, sizeof(luEntityId));
        lacPayload[132] = lucNotOnline;
        lacPayload[133] = 1;   // X360 `li r26,1` @0x8239BAA8; read back to gate SetPlayerCarDriver
    }
    else if (liActionType == KI_ACTION_PAINT_SHOP_DRIVE_THRU)
    {
        std::memcpy(lacPayload + 128, &liColourIndex,  sizeof(liColourIndex));
        std::memcpy(lacPayload + 132, &liPaletteIndex, sizeof(liPaletteIndex));
        lacPayload[136] = lucNotOnline;
    }

    lpQueue->AddEvent(reinterpret_cast<const CgsModule::Event*>(lacPayload), liActionType, 144);
}

// ----------------------------------------------------------------------------
// Native layout pins. Construct 8236E2E8 stores the pointer at +0x950 and
// advances trigger entries by 0x30. CheckClassSizes 823BF4EC reports sizeof 0x960;
// the final pointer is followed by the class's natural alignment padding.
// ----------------------------------------------------------------------------
void DriveThruManager::_AssertLayout()
{
    // mfTimeToActiveation sits one Vector3 (16B) past mPosition within the entry, independent of the
    // leading pointer's width: pin that relative fact rather than the X360 absolute +0x20.
    CGS_STATIC_ASSERT((offsetof(DriveThruTriggerData, mfTimeToActiveation)
                      == offsetof(DriveThruTriggerData, mPosition) + sizeof(Vector3)),
                  "DriveThruTriggerData: timer immediately follows the 16B position");

    // VERIFIER FIX (1) PIN: CgsID is u64 (8 bytes); the two id members are contiguous (no spurious
    // pad between them) -- the X360 does std@+0x938 then std@+0x940.
    CGS_STATIC_ASSERT((offsetof(DriveThruManager, mDriveThruToTurnOffId)
                      == offsetof(DriveThruManager, mRepairedCarID) + sizeof(CgsID)),
                  "mDriveThruToTurnOffId is contiguous with mRepairedCarID (CgsID == 8 bytes)");

    // mpProgressionManager is the final member, laid out after the seven trailing bool flags.
    CGS_STATIC_ASSERT((offsetof(DriveThruManager, mpProgressionManager)
                      > offsetof(DriveThruManager, mbNeedToSendMustFixMessage)),
                  "mpProgressionManager follows the trailing bool flag block");
    CGS_STATIC_ASSERT((sizeof(DriveThruTriggerData) == 0x30),
                  "ARTIST drive-thru trigger stride");
    CGS_STATIC_ASSERT((offsetof(DriveThruTriggerData, mPosition) == 0x10),
                  "ARTIST drive-thru trigger position");
    CGS_STATIC_ASSERT((offsetof(DriveThruTriggerData, mfTimeToActiveation) == 0x20),
                  "ARTIST drive-thru trigger timer");
    CGS_STATIC_ASSERT((offsetof(DriveThruManager, maDriveThroughClosed) == 0x8A0),
                  "ARTIST drive-thru closed flags");
    CGS_STATIC_ASSERT((offsetof(DriveThruManager, mBoxRegionCache) == 0x8F0),
                  "ARTIST drive-thru box cache");
    CGS_STATIC_ASSERT((offsetof(DriveThruManager, mpProgressionManager) == 0x950),
                  "ARTIST drive-thru progression manager");
    CGS_STATIC_ASSERT((sizeof(DriveThruManager) == 0x960),
                  "ARTIST DriveThruManager size");
}

// ============================================================================
// Construct (X360 0x8236E2E8).
// ============================================================================
void DriveThruManager::Construct(CarSelectManager* lpCarSelectManager,
                                 TrainingManager*  lpTrainingManager,
                                 ModeManager*      lpModeManager,
                                 GameStateModule*  lpGameStateModule,
                                 BrnProgression::ProgressionManager* lpProgressionManager)
{
    mpCarSelectManager   = lpCarSelectManager;
    mpTrainingManager    = lpTrainingManager;
    mpModeManager        = lpModeManager;
    mpGameStateModule    = lpGameStateModule;
    mpProgressionManager = lpProgressionManager;

    for (u32 luDriveThruIndex = 0; luDriveThruIndex < KI_MAX_DRIVE_THRUS_IN_THE_WORLD; ++luDriveThruIndex)
    {
        maDriveThruTriggerData[luDriveThruIndex].mfTimeToActiveation = -1.0f;   // 0x8236E314 loads the pooled -1.0
        maDriveThruTriggerData[luDriveThruIndex].mpGenericRegion     = 0;
    }

    miTotalCarParks    = 0;
    miTotalGasStations = 0;
    miTotalBodyShops   = 0;
    miTotalPaintShops  = 0;
    miTotalJunkYards   = 0;
    miTotalDriveThrus  = 0;

    mRepairedCarID        = static_cast<CgsID>(-1);   // *(this+2360)
    mDriveThruToTurnOffId = static_cast<CgsID>(-1);   // *(this+2368)

    mbNeedToSendDriveThruOffMessage = false;          // +2377
    mbCurrentCarJustRepaired        = false;          // +2376
    mbPlayerCanUseDriveThrus        = false;          // +2378
    mbPlayerCanUseJunkyards         = false;          // +2379
    mbDriveThroughsCloseWhenUsed    = false;          // +2380
    mbIsClosed                      = false;          // +2336

    mBoxRegionCache.Construct();

    maDriveThroughClosed.UnSetAll();                  // *(this+2208)

    miNumDriveThrusOfThisTypeFound = 0;               // +2244
    miTotalDriveThrusOfThisType    = 0;               // +2248
    mbCurrentDriveThruJustFound    = false;           // +2252
    mbNeedToSendCantPaintMessage   = false;           // +2381
    meDriveThruCache          = BrnTrigger::GenericRegion::E_TYPE_COUNT;                 // *(this+2324) = 32
    meDiscoveredDriveThruType = static_cast<BrnTrigger::GenericRegion::Type>(32);        // *(this+2240) = 32
    mbNeedToSendMustFixMessage     = false;           // +2382
}

// Inlined into GameStateModule::Release at ARTIST 0x8237589C.
bool DriveThruManager::Release()
{
    maDriveThroughClosed.UnSetAll();
    return true;
}

// ============================================================================
// Prepare (X360 0x8236E3C0).
// ============================================================================
bool DriveThruManager::Prepare(const BrnTrigger::TriggerData* lpTriggerData,
                               CgsResource::ResourcePtr<BrnWorld::GlobalColourPalette> lpPlayerCarColours)
{
    // DWARF :187..:189.
    const BrnTrigger::GenericRegion* lpGenericRegion;
    int32_t liRegionCount;
    int32_t liRegionIndex;

    CGS_ASSERT_AT(lpTriggerData != NULL, "lpTriggerData != NULL", CGS_ARTIST_FILE, 191);

    mpPlayerCarColours = lpPlayerCarColours;

    liRegionCount = lpTriggerData->GetGenericRegionCount();

    miTotalCarParks    = 0;
    miTotalGasStations = 0;
    miTotalBodyShops   = 0;
    miTotalPaintShops  = 0;
    miTotalJunkYards   = 0;
    miTotalDriveThrus  = 0;

    mBoxRegionCache.Construct();

    for (liRegionIndex = 0; liRegionIndex < liRegionCount; ++liRegionIndex)
    {
        lpGenericRegion = lpTriggerData->GetGenericRegion(liRegionIndex);
        CGS_ASSERT_AT(lpGenericRegion != NULL, "lpGenericRegion != NULL", CGS_ARTIST_FILE, 213);

        if (lpGenericRegion->IsDriveThru())
        {
            CGS_ASSERT_AT(static_cast<uint32_t>( miTotalDriveThrus ) < KI_MAX_DRIVE_THRUS_IN_THE_WORLD,
                          "static_cast<uint32_t>( miTotalDriveThrus ) < KI_MAX_DRIVE_THRUS_IN_THE_WORLD",
                          CGS_ARTIST_FILE, 217);

            maDriveThruTriggerData[miTotalDriveThrus].mpGenericRegion     = lpGenericRegion;
            maDriveThruTriggerData[miTotalDriveThrus].mPosition           = lpGenericRegion->GetBoxRegion()->GetPosition();
            maDriveThruTriggerData[miTotalDriveThrus].mfTimeToActiveation = -1.0f;   // 0x820037C8
            miTotalDriveThrus++;

            switch (lpGenericRegion->GetType())
            {
            case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
                miTotalJunkYards++;
                break;

            case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
                miTotalGasStations++;
                break;

            case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
                miTotalBodyShops++;
                break;

            case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
                miTotalPaintShops++;
                break;

            case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
                miTotalCarParks++;
                break;
            }
        }
    }

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "Num drive thrus = " << miTotalDriveThrus << "\n";
    }

    // 0x8236E6D8 / 0x8236E6DC: BitArray::Prepare is PS3 :271's call, then its own clear again.
    maDriveThroughClosed.Prepare();
    maDriveThroughClosed.UnSetAll();
    mbIsClosed = false;

    return true;
}

// ============================================================================
// HandleDriveThru (X360 0x8239B010).
// ============================================================================
void DriveThruManager::HandleDriveThru(
        const BrnTrigger::GenericRegion*                lpGenericRegion,
        const RCEntityActiveRaceCarOutputInterface*     lpRcOutputInterface,
        const BrnResource::VehicleList*                 lpVehicleList,
        GameStateModuleIO::OutputBuffer*                lpOutput)
{
    // DWARF :607 / :608.
    BrnTrigger::GenericRegion::Type leTriggerType;
    int32_t liDriveThruIndex;

    CGS_ASSERT_AT(lpGenericRegion != NULL, "lpGenericRegion != NULL", CGS_ARTIST_FILE, 610);
    CGS_ASSERT_AT(lpGenericRegion->IsDriveThru(), "lpGenericRegion->IsDriveThru()", CGS_ARTIST_FILE, 611);

    mbIsClosed = false;

    if (!mbPlayerCanUseDriveThrus)
    {
        return;
    }

    leTriggerType = lpGenericRegion->GetType();

    // The first visit discovers it.
    if (!mpProgressionManager->GetProfile()->IsDriveThruDiscoverd(lpGenericRegion->GetId(), leTriggerType))
    {
        mpProgressionManager->OnDriveThru(lpGenericRegion->GetId(), leTriggerType, lpOutput->GetGameActionQueue());

        meDiscoveredDriveThruType      = leTriggerType;
        miNumDriveThrusOfThisTypeFound = mpProgressionManager->GetProfile()->GetNumDriveThrusDiscovered(leTriggerType);
        mbCurrentDriveThruJustFound    = true;
        miTotalDriveThrusOfThisType    = GetTotalDriveThrusOfType(leTriggerType);

        if (leTriggerType == BrnTrigger::GenericRegion::E_TYPE_CAR_PARK
            && miTotalCarParks == miNumDriveThrusOfThisTypeFound)
        {
            mpProgressionManager->GetAchievementManager()->OnFindAllCarParks();
        }
    }

    for (liDriveThruIndex = 0; liDriveThruIndex < miTotalDriveThrus; ++liDriveThruIndex)
    {
        if (maDriveThruTriggerData[liDriveThruIndex].mpGenericRegion == lpGenericRegion)
        {
            break;
        }
    }
    CGS_ASSERT_AT(liDriveThruIndex < miTotalDriveThrus, "Failed to find drive thru", CGS_ARTIST_FILE, 652);

    if (!mbPlayerCanUseJunkyards && leTriggerType == BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD)
    {
        return;
    }

    if (leTriggerType == BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP)
    {
        const CgsID lPlayerCarID = lpRcOutputInterface->GetCarModelId(lpRcOutputInterface->GetPlayerActiveRaceCarIndex());   // DWARF :662

        CGS_ASSERT_AT(lpVehicleList->GetVehicleData( lPlayerCarID ) != NULL,
                      "lpVehicleList->GetVehicleData( lPlayerCarID ) != NULL", CGS_ARTIST_FILE, 666);
        CGS_ASSERT_AT(lpVehicleList->GetVehicleData( lPlayerCarID )->GetGamePlayData() != NULL,
                      "lpVehicleList->GetVehicleData( lPlayerCarID )->GetGamePlayData() != NULL", CGS_ARTIST_FILE, 667);

        if (!lpVehicleList->GetVehicleData( lPlayerCarID )->GetGamePlayData()->CanBePainted())
        {
            mbNeedToSendCantPaintMessage = true;
            return;
        }

        if (mpProgressionManager->GetProfile()->GetPlayerBaseDeformAmount(lPlayerCarID) > 0.0f)
        {
            mbNeedToSendMustFixMessage = true;
            return;
        }

        if (mpModeManager->GetCurrentGameMode() != NULL)
        {
            mpModeManager->GetCurrentGameMode()->OnPlayerUsesPaintShop();
        }
    }

    if (maDriveThruTriggerData[liDriveThruIndex].mfTimeToActiveation < 0.0f
        && !maDriveThroughClosed.IsBitSet(liDriveThruIndex))
    {
        if (leTriggerType != BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD)
        {
            maDriveThruTriggerData[liDriveThruIndex].mfTimeToActiveation = KF_DRIVE_THRU_PRESENTATION_TIME;

            if (mbDriveThroughsCloseWhenUsed && leTriggerType == BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP)
            {
                maDriveThroughClosed.SetBit(liDriveThruIndex);
                mbNeedToSendDriveThruOffMessage = true;
                mDriveThruToTurnOffId = maDriveThruTriggerData[liDriveThruIndex].mpGenericRegion->GetId();
            }
        }

        meDriveThruCache = leTriggerType;
        mBoxRegionCache  = *lpGenericRegion->GetBoxRegion();
        mIdCache         = lpGenericRegion->GetId();
    }
    else
    {
        if (maDriveThroughClosed.IsBitSet(liDriveThruIndex))
        {
            mbIsClosed       = true;
            meDriveThruCache = leTriggerType;
            mBoxRegionCache  = *lpGenericRegion->GetBoxRegion();
            mIdCache         = lpGenericRegion->GetId();
        }
        else
        {
            mbIsClosed = false;
        }

        // Coming back while the last second runs restarts that second (0x8239B690..0x8239B6BC).
        if (maDriveThruTriggerData[liDriveThruIndex].mfTimeToActiveation < KF_DRIVE_THRU_JUST_ARMED_BOUND
            && leTriggerType != BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD)
        {
            if (maDriveThruTriggerData[liDriveThruIndex].mfTimeToActiveation < KF_DRIVE_THRU_SLOW_MO_DEACTIVATE_TIME)
            {
                maDriveThruTriggerData[liDriveThruIndex].mfTimeToActiveation = KF_DRIVE_THRU_SLOW_MO_DEACTIVATE_TIME;
            }
        }
    }

    if (leTriggerType == BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP)
    {
        PlayAutoRepairTraining(lpRcOutputInterface, lpVehicleList);
    }
}

// ============================================================================
// ProcessDriveThru (X360 0x8239B6E8).
// ============================================================================
void DriveThruManager::ProcessDriveThru(BrnTrigger::GenericRegion::Type leTriggerType,
                                        GameStateModuleIO::GameActionQueue*   lpActionQueue,
                                        CgsSystem::TimerRequestInterface* lpTimerRequestInterface,
                                        RCEntityActiveRaceCarOutputInterface* lpRcOutputInterface,
                                        bool  lbIsOnline,
                                        bool* lpbIsInJunkyard)
{
    if (mbIsClosed)
    {
        GameStateModuleIO::ClosedDriveThruAction lClosedDriveThroughAction;   // DWARF :772
        mbIsClosed = false;
        lpActionQueue->AddGameAction(lClosedDriveThroughAction);
        return;
    }

    switch (leTriggerType)
    {
    case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        if (!mpCarSelectManager->IsInJunkyard())
        {
            mpCarSelectManager->EnterJunkyard(lpActionQueue, mIdCache);
            mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_ENTERS_JUNKYARD);
        }
        *lpbIsInJunkyard = true;
        break;

    case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        {
            GameStateModuleIO::GasStationDriveThruAction lGasStationAction;   // DWARF :802

            lGasStationAction.mTransform = mBoxRegionCache.ComputeTransform();
            lGasStationAction.mBaseTransform.SetIdentity();
            lGasStationAction.mbDoPresentation = !lbIsOnline;
            lpActionQueue->AddGameAction(lGasStationAction);

            if (!lbIsOnline)
            {
                SetPlayerCarDriver(lpActionQueue, lpTimerRequestInterface, &mBoxRegionCache, false, 0.0f);
            }

            mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_GAS_STATION);
        }
        break;

    case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        {
            const BrnProgression::CarData* lpCurrentCarData = mpProgressionManager->GetCurrentCarData();   // DWARF :828
            CgsID lPlayerCarID;                                                                             // DWARF :829

            if (lpCurrentCarData != NULL)
            {
                GameStateModuleIO::BodyShopDriveThruAction lBodyShopAction;   // DWARF :837

                lBodyShopAction.mTransform = mBoxRegionCache.ComputeTransform();
                lBodyShopAction.mBaseTransform.SetIdentity();
                lBodyShopAction.mbDoPresentation = !lbIsOnline;
                lBodyShopAction.mbEffective      = true;
                lBodyShopAction.mCarEntityID     = lpRcOutputInterface->GetPlayerRaceCarState()->mEntityId;
                lpActionQueue->AddGameAction(lBodyShopAction);

                mpProgressionManager->GetAchievementManager()->OnBodyShop(mpModeManager->GetCurrentGameModeType());
                mpModeManager->GetScoringSystem()->ResetRoadRageCrashesForPlayer();

                if (!lbIsOnline && lBodyShopAction.mbEffective)
                {
                    SetPlayerCarDriver(lpActionQueue, lpTimerRequestInterface, &mBoxRegionCache, false, 0.0f);
                }

                lPlayerCarID             = lpCurrentCarData->GetId();
                mbCurrentCarJustRepaired = mpProgressionManager->GetProfile()->GetPlayerBaseDeformAmount(lPlayerCarID) > 0.0f;
                mRepairedCarID           = lPlayerCarID;
                mpProgressionManager->RepairUnlockedVehicle(lPlayerCarID);

                lpActionQueue->AddGameAction(GameStateModuleIO::RequestAutoSaveAction());
            }
        }
        break;

    case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        {
            GameStateModuleIO::PaintShopDriveThruAction lPaintShopAction;                      // DWARF :885
            BrnProgression::CarData* lpCarData = mpProgressionManager->GetCurrentCarData();    // DWARF :886

            if (lpCarData != NULL)
            {
                lPaintShopAction.mTransform       = mBoxRegionCache.ComputeTransform();
                lPaintShopAction.mbDoPresentation = !lbIsOnline;
                mpProgressionManager->GetCarColourAndPalette(lpCarData->GetId(), lPaintShopAction.muColourIndex, lPaintShopAction.muPaletteIndex);

                // Always the paint shop's palette, and the car's next colour in it (an unsigned modulo, 0x8239BD1C).
                lPaintShopAction.muPaletteIndex = 2;
                lPaintShopAction.muColourIndex  = (lPaintShopAction.muColourIndex + 1) % mpPlayerCarColours->maPalettes[2].miNumColours;
                lPaintShopAction.mBaseTransform.SetIdentity();
                lpActionQueue->AddGameAction(lPaintShopAction);

                lpCarData->SetColourIndex(lPaintShopAction.muColourIndex);
                lpCarData->SetPaletteIndex(lPaintShopAction.muPaletteIndex);

                lpActionQueue->AddGameAction(GameStateModuleIO::RequestAutoSaveAction());

                if (!lbIsOnline)
                {
                    SetPlayerCarDriver(lpActionQueue, lpTimerRequestInterface, &mBoxRegionCache, false, 0.0f);
                }

                mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_PAINT_SHOP);
            }
        }
        break;

    case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
        mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_FINDS_CAR_PARK);
        break;
    }
}

// ============================================================================
// Update (X360 0x8239EEF0).
// ============================================================================
void DriveThruManager::Update(GameStateModuleIO::GameActionQueue*  lpActionQueue,
                              CgsSystem::TimerRequestInterface* lpTimerRequestInterface,
                              f32  lfTimeStep,
                              RCEntityActiveRaceCarOutputInterface* lpRcOutputInterface,
                              bool lbIsOnline,
                              bool lbIsFreeburn,
                              bool lbIsShowtiming,
                              bool lbIsAnythingPaused,
                              bool lbIsInJunkyard,
                              bool lbInviteInProgress,
                              const BrnResource::VehicleList* lpVehicleList)
{
    // DWARF :334 / :335.
    uint32_t luDriveThruIndex;
    const BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();

    CGS_ASSERT_AT(lpProfile, "lpProfile", CGS_ARTIST_FILE, 338);

    mbPlayerCanUseDriveThrus = !lpRcOutputInterface->IsPlayerCarCrashing() &&
                               !lpRcOutputInterface->IsPlayerInReverseGear() &&
                               !lbIsShowtiming;
    mbPlayerCanUseJunkyards =
        mbPlayerCanUseDriveThrus && lbIsFreeburn && (!lbIsShowtiming) && (!lbInviteInProgress) &&
        ((!lbIsAnythingPaused) || (!lbIsOnline));

    if (meDriveThruCache != BrnTrigger::GenericRegion::E_TYPE_COUNT)
    {
        ProcessDriveThru(meDriveThruCache, lpActionQueue, lpTimerRequestInterface,
                         lpRcOutputInterface, lbIsOnline, &lbIsInJunkyard);
        meDriveThruCache = BrnTrigger::GenericRegion::E_TYPE_COUNT;
    }

    for (luDriveThruIndex = 0; luDriveThruIndex < KI_MAX_DRIVE_THRUS_IN_THE_WORLD; ++luDriveThruIndex)
    {
        // DWARF :364 / :365.
        DriveThruTriggerData* lpDriveThruTriggerData = &maDriveThruTriggerData[luDriveThruIndex];
        const BrnTrigger::GenericRegion::Type leTriggerType = lpDriveThruTriggerData->mpGenericRegion->GetType();

        if (lpDriveThruTriggerData->mfTimeToActiveation >= 0.0f
            && leTriggerType != BrnTrigger::GenericRegion::E_TYPE_CAR_PARK)
        {
            const f32 lfTimeBefore = lpDriveThruTriggerData->mfTimeToActiveation;   // DWARF :373
            lpDriveThruTriggerData->mfTimeToActiveation -= lfTimeStep;

            if (lfTimeBefore > KF_DRIVE_THRU_CLOSED_MESSAGE_TIME
                && lpDriveThruTriggerData->mfTimeToActiveation <= KF_DRIVE_THRU_CLOSED_MESSAGE_TIME)
            {
                // DWARF :381..:383.
                GameStateModuleIO::StopDriveThruPresentationAction lStopPresentationAction;
                const BrnTrigger::GenericRegion* lpGenericRegion = lpDriveThruTriggerData->mpGenericRegion;
                const BrnTrigger::BoxRegion* lpBoxRegion = lpGenericRegion->GetBoxRegion();

                lpActionQueue->AddGameAction(lStopPresentationAction);

                if (!lbIsOnline)
                {
                    SetPlayerCarDriver(lpActionQueue, lpTimerRequestInterface, lpBoxRegion, true,
                                       KAF_MAX_DRIVE_THRU_EXIT_SPEEDS[luDriveThruIndex] * CgsCore::KF_MPH_TO_MPS);

                    if (mbCurrentCarJustRepaired)
                    {
                        UnlockCarChallengeForCar(mRepairedCarID, lpActionQueue);
                        mbCurrentCarJustRepaired = false;
                    }
                }
            }
        }

        // Driving past a drive-thru discovers it; a car park has to be entered.
        if (!lbIsInJunkyard && lbIsFreeburn && leTriggerType != BrnTrigger::GenericRegion::E_TYPE_CAR_PARK
            && lpRcOutputInterface->IsPlayerCarActive())
        {
            // DWARF :409..:413.
            CgsID lDriveThruID;
            f32 lfSeparationFromPlayerSq;
            f32 lfSeparationFromPlayerY;
            const Vector3 lPlayerPos = lpRcOutputInterface->GetPlayerPosition();

            lfSeparationFromPlayerSq = rw::math::vpu::MagnitudeSquared(lPlayerPos - lpDriveThruTriggerData->mPosition);
            lfSeparationFromPlayerY  = rw::math::vpu::Abs(lPlayerPos.GetY() - lpDriveThruTriggerData->mPosition.GetY());

            if (lfSeparationFromPlayerSq < KF_DRIVE_THRU_DISCOVERY_DISTANCE_SQ
                && lfSeparationFromPlayerY < KF_DRIVE_THRU_DISCOVERY_MAX_Y_SEPARATION)
            {
                lDriveThruID = lpDriveThruTriggerData->mpGenericRegion->GetId();
                if (!lpProfile->IsDriveThruDiscoverd(lDriveThruID, leTriggerType))
                {
                    mpProgressionManager->OnDriveThru(lDriveThruID, leTriggerType, lpActionQueue);
                    mbCurrentDriveThruJustFound    = true;
                    miNumDriveThrusOfThisTypeFound = lpProfile->GetNumDriveThrusDiscovered(leTriggerType);
                    miTotalDriveThrusOfThisType    = GetTotalDriveThrusOfType(leTriggerType);
                    meDiscoveredDriveThruType      = leTriggerType;
                }
            }
        }
    }

    if (mbCurrentDriveThruJustFound && !lbIsInJunkyard && lpRcOutputInterface->IsPlayerEngineOn())
    {
        GameStateModuleIO::DriveThruDiscoveredAction lDriveThruDiscoveredAction;   // DWARF :446

        lDriveThruDiscoveredAction.meDriveThruType                 = meDiscoveredDriveThruType;
        lDriveThruDiscoveredAction.miNumDiscoveredDriveThrusOfType = miNumDriveThrusOfThisTypeFound;
        lDriveThruDiscoveredAction.miTotalDriveThrusOfType         = miTotalDriveThrusOfThisType;
        lpActionQueue->AddGameAction(lDriveThruDiscoveredAction);

        switch (meDiscoveredDriveThruType)
        {
        case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
            mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_GAS_STATION);
            break;

        case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
            PlayAutoRepairTraining(lpRcOutputInterface, lpVehicleList);
            break;

        case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
            mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_PAINT_SHOP);
            break;
        }

        // Car parks are counted apart (HandleDriveThru).
        if (meDiscoveredDriveThruType != BrnTrigger::GenericRegion::E_TYPE_CAR_PARK)
        {
            // DWARF :486 / :487.
            int32_t liTriggerTypeIndex;
            bool lbAreAllDriveThrusFound = true;

            for (liTriggerTypeIndex = 0; liTriggerTypeIndex <= BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP; ++liTriggerTypeIndex)
            {
                // DWARF :492 / :493.
                const BrnTrigger::GenericRegion::Type leTriggerType = static_cast<BrnTrigger::GenericRegion::Type>(liTriggerTypeIndex);
                const int32_t liNumDriveThrusOfThisTypeFound = lpProfile->GetNumDriveThrusDiscovered(leTriggerType);

                switch (leTriggerType)
                {
                case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
                    if (liNumDriveThrusOfThisTypeFound < miTotalJunkYards)
                    {
                        lbAreAllDriveThrusFound = false;
                    }
                    break;

                case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
                    if (liNumDriveThrusOfThisTypeFound < miTotalGasStations)
                    {
                        lbAreAllDriveThrusFound = false;
                    }
                    break;

                case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
                    if (liNumDriveThrusOfThisTypeFound < miTotalBodyShops)
                    {
                        lbAreAllDriveThrusFound = false;
                    }
                    break;

                case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
                    if (liNumDriveThrusOfThisTypeFound < miTotalPaintShops)
                    {
                        lbAreAllDriveThrusFound = false;
                    }
                    break;

                default:
                    CGS_FAIL_AT("Unknown trigger type \n", CGS_ARTIST_FILE, 535);
                    break;
                }

                if (!lbAreAllDriveThrusFound)
                {
                    break;
                }
            }

            if (lbAreAllDriveThrusFound)
            {
                GameStateModuleIO::AllDriveThrusDiscoveredAction lAllDriveThrusDiscoveredAction;   // DWARF :550
                lpActionQueue->AddGameAction(lAllDriveThrusDiscoveredAction);
            }
        }

        mbCurrentDriveThruJustFound = false;
    }

    if (mbNeedToSendCantPaintMessage)
    {
        GameStateModuleIO::HUDMessageCantPaintAction lCantPaintAction;   // DWARF :563
        lpActionQueue->AddGameAction(lCantPaintAction);
        mbNeedToSendCantPaintMessage = false;
    }

    if (mbNeedToSendMustFixMessage)
    {
        GameStateModuleIO::HUDMessageMustFixCarAction lMustFixAction;   // DWARF :572
        lpActionQueue->AddGameAction(lMustFixAction);
        mbNeedToSendMustFixMessage = false;
    }

    if (mbNeedToSendDriveThruOffMessage)
    {
        GameStateModuleIO::CloseDriveThruAction lCloseAction;   // DWARF :582
        lCloseAction.mDriveThruId = mDriveThruToTurnOffId;
        lpActionQueue->AddGameAction(lCloseAction);
        mbNeedToSendDriveThruOffMessage = false;
    }
}

// ============================================================================
// SetPlayerCarDriver (X360 0x823867A0).
//
// ⭐ [drive-thru wave 2026-08-27] BODIED. It was declared-only, and it is ON THE GAS-STATION PATH
// (ProcessDriveThru's offline arm and Update's timer-expiry arm both call it), so mounting the TU
// without it is an LNK2019 and trap-stubbing it would __debugbreak() the moment the player drives
// through a pump. Its assert strings name ../GameState/Offences/BrnDriveThruManager.cpp, so this
// TU is its home; the DecFIGS `primary_file` (CgsTimerRequestInterface.h) is the usual inlined-
// header misattribution [[tu-path-misattribution]].
//
// SIGNATURE FROM THE ASM, not the pseudocode: Hex-Rays renders it
// `(double a1, int a2, int a3, int a4, _DWORD *a5, char a6)` because the float parameter takes f1
// and displaces its integer numbering. r3 = this, r4 = lpActionQueue, r5 = lpTimerRequestInterface,
// r6 = lpBoxRegion, r7 = lbPlayerDriving, f1 = lfMaxSpeed -- exactly the committed declaration.
//
// BODY: pick the sim timestep multiplier by who is driving, apply it, then post action 7 (48 bytes).
//   lbPlayerDriving -> selector 1, multiplier 1.0        (hand control back, real time)
//   otherwise       -> selector 2, multiplier 0.52631581 (the drive-thru slow-motion presentation;
//                      the literal is 10/19, the console's own baked constant)
// ============================================================================
void DriveThruManager::SetPlayerCarDriver(GameStateModuleIO::GameActionQueue* lpActionQueue,
                                          CgsSystem::TimerRequestInterface* lpTimerRequestInterface,
                                          const BrnTrigger::BoxRegion* lpBoxRegion,
                                          bool lbPlayerDriving, f32 lfMaxSpeed)
{
    // The post is the typed SetPlayerCarDriverAction through the inlined AddGameAction (ARTIST 0x82386820..0x82386830:
    // li r6,0x30 / li r5,7 / addi r4,&action; DWARF BrnGameActions.h:1645 SetPlayerCarDriverAction). The driver
    // selector (+0x00) is stored in each arm with the multiplier (0x823867D4 / 0x823867EC), the drive-thru flag
    // (+0x2C, ARTIST stb r31,0x7c(r1) @0x823867F4, the same register as selector 1) after the SetTimestepMultiplier
    // call, and the region box is the 9-dword struct-copy loop @0x823867F8..0x82386818. BrnGameActions.h keeps that
    // span as maDriveThruBoxRegion[36] (it does not include BrnRegion.h), so the copy goes through the box's real
    // type, the way ProgressionManager::OnEventFinishUpdateProfile reaches its DerivedCarArray member.
    GameStateModuleIO::SetPlayerCarDriverAction lDrivePlayerAction;
    // Each arm stores its selector and calls SetTimestepMultiplier(1.0 / KF_DRIVE_THRU_SLO_MO) itself (no multiplier
    // temporary); the XDK tail-merges the two calls into ARTIST's single bl @0x823867F0.
    if (lbPlayerDriving)
    {
        lDrivePlayerAction.meCarControl = BrnWorld::E_CAR_CONTROL_ENTITY_MODULE;
        lpTimerRequestInterface->GetSimTimerRequests()->SetTimestepMultiplier(1.0f);
    }
    else
    {
        lDrivePlayerAction.meCarControl = BrnWorld::E_CAR_CONTROL_AI_MODULE;
        lpTimerRequestInterface->GetSimTimerRequests()->SetTimestepMultiplier(KF_DRIVE_THRU_SLO_MO);
    }

    lDrivePlayerAction.mbIsDriveThru = true;
    // ARTIST 0x823867F8..0x82386818: the BoxRegion struct copy into the action's mDriveThruBoxRegion span.
    *reinterpret_cast<BrnTrigger::BoxRegion*>(lDrivePlayerAction.maDriveThruBoxRegion) = *lpBoxRegion;
    lDrivePlayerAction.mfMaxResetSpeed = lfMaxSpeed;
    lpActionQueue->AddGameAction(lDrivePlayerAction);
}

// ============================================================================
// PlayAutoRepairTraining (X360 0x82378848).
//
// ⭐ [drive-thru wave 2026-08-27] BODIED, for the same reason as SetPlayerCarDriver: it was
// declared-only and HandleDriveThru calls it on every body-shop entry, so the TU could not link
// and a trap stub would break on contact. Its asserts likewise name this file (cpp:1073).
//
// It requests at most two training tips and has no other effect:
//   * tip 55, only when the player's car currently carries damage AND the car's livery type is 0;
//   * tip 11, unconditionally.
// Both go through TrainingManager::RequestTraining, which the console's unity inlines here with the
// constant tip type folded (0x82378950 IsTipAllowedInGameMode, 0x82378990 HasPlayerSeenTrainingType, 0x823789AC 5.0f).
// ============================================================================
void DriveThruManager::PlayAutoRepairTraining(
        const RCEntityActiveRaceCarOutputInterface* lpRcOutputInterface,
        const BrnResource::VehicleList* lpVehicleList)
{
    // The interface's OWN assert fires first on the console (its :980 "Player car index hasn't
    // been set"); reaching it through the accessor reproduces that.
    const ::EActiveRaceCarIndex leCarIndex = lpRcOutputInterface->GetPlayerActiveRaceCarIndex();
    const CgsID lPlayerCarID = lpRcOutputInterface->GetCarModelId(leCarIndex);

    // The CgsID overload (VehicleList.h:109, header-inline: GetVehicleIndex 0x822188C8, then GetVehicleData
    // 0x822187E0 for a non-negative index, else NULL: 0x823788AC..0x823788B8, 0x82378A64).
    const BrnResource::VehicleListEntry* lpVehicleData = lpVehicleList->GetVehicleData(lPlayerCarID);
    if (lpVehicleData == 0)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert(
            "lpVehicleData != NULL",
            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE,
            1073));
        CgsDev::Assert::EndAssert();
    }

    BrnProgression::Profile* lpProfile = mpProgressionManager->GetProfile();

    // X360 `lbz r11, 0xE9(r30)` @0x82378920 -- the SAME byte VehicleListEntry::GetLiveryType()
    // already names (+0xE9, VehicleListEntry.h:98-101). Reached by name rather than by offset.
    if (lpProfile->GetPlayerBaseDeformAmount(lPlayerCarID) > 0.0f &&
        lpVehicleData->GetLiveryType() == 0)
    {
        mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_2ND_WRECK_THROUGH_AUTOREPAIR);
    }

    mpTrainingManager->RequestTraining(BrnProgression::E_TRAINING_TYPE_USES_BODY_SHOP);
}

// ============================================================================
// UnlockCarChallengeForCar (X360 0x82386840).
// ============================================================================
void DriveThruManager::UnlockCarChallengeForCar(CgsID lRepairedCarID, GameStateModuleIO::GameActionQueue* lpActionQueue)
{
    // DWARF :996 / :997.
    const BrnProgression::ProgressionData* lpProgressionData = mpProgressionManager->GetProgressionData();
    u32 luEventJunctionIndex;

    CGS_ASSERT_AT(lpProgressionData, "lpProgressionData", CGS_ARTIST_FILE, 999);

    for (luEventJunctionIndex = 0; luEventJunctionIndex < lpProgressionData->GetEventJunctionCount(); ++luEventJunctionIndex)
    {
        const BrnProgression::EventJunction* lpEventJunction = lpProgressionData->GetEventJunction(luEventJunctionIndex);   // DWARF :1004
        const BrnProgression::RaceEventData* lpRaceEventData;                                                               // DWARF :1005

        CGS_ASSERT_AT(lpEventJunction, "lpEventJunction", CGS_ARTIST_FILE, 1008);
        lpRaceEventData = lpEventJunction->GetOfflineEvent();
        CGS_ASSERT_AT(lpRaceEventData, "lpRaceEventData", CGS_ARTIST_FILE, 1011);

        // The burning route of this car (the whole CgsID at +0x10, 0x82386958).
        if (lpRaceEventData->GetUnlockCarId() == lRepairedCarID)
        {
            BrnProgression::ProfileEvent* lpProfileEvent =   // DWARF :1016
                mpProgressionManager->GetProfile()->FindProfileEventByRaceEventId(lpEventJunction->GetID());

            CGS_ASSERT_AT(lpProfileEvent, "lpProfileEvent", CGS_ARTIST_FILE, 1021);

            if (!lpProfileEvent->IsFound())
            {
                GameStateModuleIO::JunctionInfoAction lJunctionAction;   // DWARF :1026

                lpProfileEvent->SetFound(true);
                mpProgressionManager->GetProfile()->AddGameModeTypeToDiscovered(GameStateModuleIO::E_MODE_BURNING_ROUTE);

                // ARTIST leaves the record's other bytes unwritten (0x82386A08..0x82386A58).
                lJunctionAction.muEventJunctionID         = lpEventJunction->GetID();
                lJunctionAction.mbCanEnterEvent           = false;
                lJunctionAction.mbOnEntry                 = false;
                lJunctionAction.mbIsNewlyDiscovered       = true;
                lJunctionAction.mbEventUnlocked           = true;
                lJunctionAction.mbSpecificCarEventValid   = true;
                lJunctionAction.mbIsAutoUnlockedChallenge = true;
                lJunctionAction.meGameModeType            = GameStateModuleIO::E_MODE_BURNING_ROUTE;
                lpActionQueue->AddGameAction(lJunctionAction);

                lpActionQueue->AddGameAction(GameStateModuleIO::RequestAutoSaveAction());

                mpGameStateModule->CheckForAllEventsBeingFound(mpProgressionManager->GetProfile(), lpActionQueue);
            }
            return;
        }
    }
}

// ============================================================================
// GetTotalDriveThrusOfType (X360 0x82356468).
// ============================================================================
s32 DriveThruManager::GetTotalDriveThrusOfType(BrnTrigger::GenericRegion::Type leTriggerType)
{
    s32 liResult;
    switch (leTriggerType)
    {
        case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:   liResult = miTotalJunkYards;    break;
        case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION: liResult = miTotalGasStations;  break;
        case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:   liResult = miTotalBodyShops;    break;
        case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:  liResult = miTotalPaintShops;   break;
        case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:    liResult = miTotalCarParks;     break;
        default:                                            liResult = 0;                   break;
    }
    return liResult;
}
}

#undef CGS_ARTIST_FILE
