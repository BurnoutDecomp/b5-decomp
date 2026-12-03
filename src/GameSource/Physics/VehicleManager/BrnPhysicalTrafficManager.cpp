// BrnPhysics::Vehicle::PhysicalTrafficManager - the 12 functions owned by this TU.
//
// Layout/shape authority: references/DecFIGS/dwarfdump/.../BrnPhysicalTrafficManager.h and
// .../BrnPhysicalTrafficVehicle.h. Body authority: the X360 pseudocode/asm at the addresses
// noted per function. Members are accessed BY NAME against the owning header.
//
// POINTER-WIDTH NOTE (flagged in the header): the X360 absolute member offsets are 32-bit
// (4-byte pointers). The bodies below reproduce the SEMANTICS by name; the literal X360
// offsets (this+103600, this+104552, this+104688, the +0x1C/+0x32 sub-offsets, etc.) are
// recorded in comments only and are NOT host-reproducible because host pointers are 8 bytes.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/BrnPhysicalTrafficVehicle.h"
// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PhysicalTrafficManager::GetGlobalTrafficEntityId 0x825C2C38): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#define KAC_BRNPHYSICALTRAFFICVEHICLE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficVehicle.cpp"  // 0x82092028; this unit's own asserts: 0x820945F0
#define BRN_PHYSICALTRAFFICMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehiclePhysics.h"  // VehiclePhysics::AddAirRam / GetTransform / SetCrashing (full-physics body)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"  // CreatePhysicalTrafficEvent (real layout) + ETrafficType
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"  // Deformation::StreamedDeformationSpec::GetBoundingBox + CgsGeometric::AxisAlignedBox
#include "rw/math/vpu/vector3_operation.h"                               // rw::math::vpu::IsValid(Vector3)
#include "rw/math/vpu/matrix44affine_operation.h"                        // rw::math::vpu::IsValid(Matrix44Affine), TransformPoint
// PrepareTriangleCache's collaborators.
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO.h"             // SceneManagerIO::InputBuffer_Update::GetInSceneUpdateInterface (@0x825BD8C0, write-lock twin)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h" // InSceneUpdateInterface::mAddToCacheQueue (X360 +0xC4930)
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"               // VehicleManager::KI_MAX_ACTIVE_RACE_CARS (the +8 slot bias)
#include "GameShared/GameClasses/SceneManager/CacheManager/CgsTriangleCacheManagerIO.h" // InEventUpdateCachedPosition (32B)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"  // GetHalfExtent / GetPosition
#include <cmath>                                                               // std::sqrt (the rsqrt NR chain's answer)
#define CGS_ARTIST_CGSENTITYID_H_FILE "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsEntityId.h"
// includes folded in from the BrnPhysicalTrafficManager_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationModuleIO.h"               // PhysicsSimulationIO::OutputBuffer + OutJointSpyQueue
#include "GameShared/GameClasses/Physics/CgsPhysicsSimulationIO_Events.h"              // OutJointSpy
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                             // the witness below
#include <cstdlib>   // getenv (the BRN_TRAFFIC_DIAG witness below)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h" // VehicleManagerOutputInterface + the fine queue
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"     // PotentialContactInterface::AddEvent + the custom-queue ids (AddArticulatedJointContacts)
#define CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
static const char KAC_ARTIST_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\BrnPhysicalTrafficManager.h";

namespace BrnPhysics
{
namespace Vehicle
{
const VecFloat KVF_RESET_ON_WATER_HEIGHT(0.25f);

// byte_82F2A1A6 -- the "Allow traffic freezing" debug toggle
// (PhysicalTrafficManagerDebugComponent::OnActivate @0x8261C678 registers it by that label).
// A free .data byte, not a class member. THE SHIPPED VALUE IS 1, read out of the ARTIST image
// (headless idat, wave T3): freezing IS allowed by default, so the CoolDown-lane clear in
// PhysicalTrafficVehicle::Update does NOT run in a default game. Its ONLY reader in the image is
// that function.
bool gbAllowTrafficFreezing = true;

// BrnPhysicalTrafficManager.cpp:46 (DWARF): a non-const bool, so ARTIST loads it
// (`lbz r7, 0x7DF1(0x82FB0000)`, 0x8262DAE8 and 0x8261E160) as RemoveTrafficVehicle's last
// argument. 0 in the image, no writer (findinit).
bool KB_DO_NOT_FAIL_IF_RIGID_BODY_NOT_FOUND = false;

// ---------------------------------------------------------------------------------------
// GetTrafficVehicle (non-const)   @ 0x825B4880   (IDA names it GetTrafficInterest_0)
// GetTrafficVehicle (const)       @ 0x825B4800   (IDA truncates it to "PhysicalTrafficManager::")
// Which is which: the const IsTrafficVehicleSimple (DWARF h:281) calls 0x825B4800; the
// non-const RecycleTrafficVehicle calls 0x825B4880 on its non-const lpTrafficVehicle.
// Both return &mpaTrafficVehicles[idx] (stride 0x40, X360 *(this+103604) + (liVehicle << 6)).
// Assert lines: const h:729/730, non-const h:740/741 (ARTIST li r5).
// ---------------------------------------------------------------------------------------
PhysicalTrafficVehicle* PhysicalTrafficManager::GetTrafficVehicle(s32 liVehicle)
{
    CGS_ASSERT_AT(liVehicle >= 0,
        "liVehicle >= 0", KAC_ARTIST_ASSERT_FILE, 740 /* ARTIST 0x825B48AC */);
    CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
        "liVehicle < ku8TotalMaxNumPhysicalTraffic", KAC_ARTIST_ASSERT_FILE, 741 /* ARTIST 0x825B48D0 */);
    return &mpaTrafficVehicles[liVehicle];
}

const PhysicalTrafficVehicle* PhysicalTrafficManager::GetTrafficVehicle(s32 liVehicle) const
{
    CGS_ASSERT_AT(liVehicle >= 0,
        "liVehicle >= 0", KAC_ARTIST_ASSERT_FILE, 729 /* ARTIST 0x825B482C */);
    CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
        "liVehicle < ku8TotalMaxNumPhysicalTraffic", KAC_ARTIST_ASSERT_FILE, 730 /* ARTIST 0x825B4850 */);
    return &mpaTrafficVehicles[liVehicle];
}

// ---------------------------------------------------------------------------------------
// PhysicalTrafficVehicle::GetArticulatedVehicleType (const)   @ 0x825B3358
// X360: range-asserts meArticulatedVehicleType (+0x24 == 36) against the enum bounds
// (cmpwi 0 / cmpwi 3 -> fires when type < E_ARTICULATE_VEHICLE_NONE or >= E_..._COUNT),
// then returns it. One of PhysicalTrafficVehicle's own methods; bodied here against the
// named +36 member.
// ---------------------------------------------------------------------------------------
PhysicalTrafficVehicle::EArticulatedVehicleType PhysicalTrafficVehicle::GetArticulatedVehicleType() const
{
    CGS_ASSERT_AT(meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE
                   && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT,
        "meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT",
            CGS_ARTIST_FILE, 506 /* ARTIST 0x825B3388 */);

    return meArticulatedVehicleType;
}

// ---------------------------------------------------------------------------------------
// GetTrafficDriver   @ 0x825B4900
// X360: result = *(this+103600) + 224 * liVehicle    (mpaTrafficDrivers[liVehicle])
// ---------------------------------------------------------------------------------------
VehicleDriver* PhysicalTrafficManager::GetTrafficDriver(s32 liVehicle)
{
    CGS_ASSERT(liVehicle >= 0, "liVehicle >= 0");
    CGS_ASSERT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC, "liVehicle < ku8TotalMaxNumPhysicalTraffic");
    return &mpaTrafficDrivers[liVehicle];
}

// ---------------------------------------------------------------------------------------
// GetVehiclePhysics   @ 0x825B4A28
// X360: assert lPhysicsVehicleId.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE (HIBYTE == 2),
//       then return GetTrafficVehicle( (id >> 10) & 0x3FFF )->mpVehicleBody  (the +0x1C read).
// The (id >> 10) & 0x3FFF is EntityId::GetEntityIndex() (14-bit field above the 10-bit tag).
// ---------------------------------------------------------------------------------------
SimpleVehiclePhysics* PhysicalTrafficManager::GetVehiclePhysics(CgsSceneManager::EntityId lPhysicsVehicleId)
{
    const u32 luOwner = static_cast<u32>(lPhysicsVehicleId) >> 24;
    CGS_ASSERT(luOwner == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lPhysicsVehicleId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE");

    const s32 liIndex = static_cast<s32>((static_cast<u32>(lPhysicsVehicleId) >> 10) & 0x3FFFu);
    // X360 +0x1C of the PhysicalTrafficVehicle == mpVehicleBody.
    return GetTrafficVehicle(liIndex)->mpVehicleBody;
}

// ---------------------------------------------------------------------------------------
// IsTrafficVehicleSimple   @ 0x825B4A98
// X360: leType = GetTrafficVehicle( (id >> 10) & 0x3FFF )->mu8PhysicalType  (the +0x32 byte);
//       assert leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT; return leType == E_..._SIMPLE.
// (The X360 return is the `cntlzw(leType-1)>>5` idiom == (leType == 1).)
// ---------------------------------------------------------------------------------------
bool PhysicalTrafficManager::IsTrafficVehicleSimple(CgsSceneManager::EntityId lPhysicsVehicleId) const
{
    // ARTIST inlines PhysicalTrafficVehicle::IsSimple here (its h:382 assert at 0x825B4AC4).
    const s32 liIndex = static_cast<s32>((static_cast<u32>(lPhysicsVehicleId) >> 10) & 0x3FFFu);
    return GetTrafficVehicle(liIndex)->IsSimple();
}

// ---------------------------------------------------------------------------------------
// GetPhysicsEntityId   @ 0x825B4980
// X360: *result = 0; assert index in [0,20) and index < (1<<14);
//       *result = (index << 10) | 0x2000000.    (owner byte 2 == TRAFFIC_VEHICLE)
// ---------------------------------------------------------------------------------------
CgsSceneManager::EntityId PhysicalTrafficManager::GetPhysicsEntityId(s32 liTrafficIndex) const
{
    CGS_ASSERT_AT(liTrafficIndex >= 0 && liTrafficIndex < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC),
               "liTrafficIndex >= 0 && liTrafficIndex < static_cast<int32_t>( ku8TotalMaxNumPhysicalTraffic )", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 833);

    CgsSceneManager::EntityId lResult;
    lResult = 0;

    const u32 luEntityIndex = static_cast<u32>(liTrafficIndex);
    CGS_ASSERT_AT(luEntityIndex < (1u << KU_NUM_BITS_FOR_ENTITY_NUM),
               "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_CGSENTITYID_H_FILE, 116);

    // (index << 10) | (E_ENTITYTYPE_TRAFFIC_VEHICLE << 24)  ==  (index << 10) | 0x02000000.
    lResult = (luEntityIndex << 10) | (KU_ENTITYTYPE_TRAFFIC_VEHICLE << 24);
    return lResult;
}

// ---------------------------------------------------------------------------------------
// GetGlobalTrafficEntityId   @ 0x825C2C38
// X360: assert lu16TrafficCarIndex < 20 (the CgsBitArray bounds message);
//       assert mUsedTrafficVehicles.IsBitSet(lu16TrafficCarIndex);
//       *result = maTrafficEntityIDs[lu16TrafficCarIndex].
// The X360 word math (8*((idx>>6)+13069)+this) is mUsedTrafficVehicles.maxBits[idx/64];
// (4*(idx+25840)+this) is &maTrafficEntityIDs[idx]. Both reproduced BY NAME below.
// ---------------------------------------------------------------------------------------
CgsSceneManager::EntityId PhysicalTrafficManager::GetGlobalTrafficEntityId(u16 lu16TrafficCarIndex) const
{
    // CgsBitArray.h:203 bounds assert ("invalid index : <i> < 20"), built by the inlined
    // StrStream in the X360; the house CGS_ASSERT carries the stringized condition.

    // Header-inline in the original: ARTIST asserts on BrnPhysicalTrafficManager.h:796 (0x825C2D48).
    CGS_ASSERT_AT(mUsedTrafficVehicles.IsBitSet(lu16TrafficCarIndex),
                  "mUsedTrafficVehicles.IsBitSet( lu16TrafficCarIndex )", KAC_ARTIST_ASSERT_FILE, 796);

    return maTrafficEntityIDs[lu16TrafficCarIndex];
}

// ---------------------------------------------------------------------------------------
// AllocateInternalBuffers   @ 0x82615958
// X360: assert lpInputBufferStack/lpOutputBufferStack != NULL and mpArticulatedJointCreateBuffer
//       == NULL; then CreateIOBuffer<ArticulatedJointCreateBuffer>(&mpArticulatedJointCreateBuffer)
//       on the INPUT stack (r3 = lpInputBufferStack); assert it came back non-NULL.
// (lpOutputBufferStack is only NULL-checked here; the deallocate path uses it.)
// ---------------------------------------------------------------------------------------
void PhysicalTrafficManager::AllocateInternalBuffers(CgsModule::IOBufferStack* lpInputBufferStack,
                                                      CgsModule::IOBufferStack* lpOutputBufferStack)
{
    // The original body is a header inline: its asserts name BrnPhysicalTrafficManager.h:849..856.
    CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL",
        KAC_ARTIST_ASSERT_FILE, 849 /* ARTIST 0x82615988 */);
    CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL",
        KAC_ARTIST_ASSERT_FILE, 850 /* ARTIST 0x826159AC */);
    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer == 0, "mpArticulatedJointCreateBuffer == NULL",
        KAC_ARTIST_ASSERT_FILE, 851 /* ARTIST 0x826159DC */);

    lpInputBufferStack->CreateIOBuffer<ArticulatedJointCreateBuffer>(
        &mpArticulatedJointCreateBuffer, "ArticulatedJointBuffer");

    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0, "mpArticulatedJointCreateBuffer != NULL",
        KAC_ARTIST_ASSERT_FILE, 856 /* ARTIST 0x82615A18 */);
}

// ---------------------------------------------------------------------------------------
// BridgeArticulatedJointRequestsToSim   @ 0x82615B10
// X360: assert lpOutputRequestInterface != NULL and mpArticulatedJointCreateBuffer != NULL;
//       mArticulatedJointPool.SendCreateRemoveJointEvents(lpOutputRequestInterface,
//                                                          mpArticulatedJointCreateBuffer).
// (X360 r3 = this+103616 == &mArticulatedJointPool, r4 = lpOutputRequestInterface,
//  r5 = mpArticulatedJointCreateBuffer.)
// ---------------------------------------------------------------------------------------
void PhysicalTrafficManager::BridgeArticulatedJointRequestsToSim(
        VehicleOutputRequestInterface* lpOutputRequestInterface)
{
    CGS_ASSERT_AT(lpOutputRequestInterface != 0,
        "lpOutputRequestInterface != NULL", KAC_ARTIST_ASSERT_FILE, 880 /* ARTIST 0x82615B3C */);

    CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0,
        "mpArticulatedJointCreateBuffer != NULL", KAC_ARTIST_ASSERT_FILE, 881 /* ARTIST 0x82615B6C */);


    mArticulatedJointPool.SendCreateRemoveJointEvents(lpOutputRequestInterface,
                                                      mpArticulatedJointCreateBuffer);
}

// ---------------------------------------------------------------------------------------
// PhysicalTrafficManager (constructor)   @ 0x827E42E8  -- MOVED, NOT DELETED.
//
// the body (and its full FLAG commentary) now lives INLINE in
// BrnPhysicalTrafficManager.h, verbatim. It had to move because VehicleManager embeds this class
// by value now, VehicleManager is embedded by value in PhysicsModule, and PhysicsModule's ctor is
// MOUNTED -- so the implicit constructor chain references this symbol from mounted code while THIS
// TU is still unmounted (two live ODR forks). Defining it here as well would be a duplicate symbol
// the day this TU is mounted, so there is exactly one definition and it is the inline one.
// Nothing was dropped: same eight member initialisers, same three FLAG notes.
// ---------------------------------------------------------------------------------------

// ---------------------------------------------------------------------------------------
// PhysicalTrafficManager::Construct   @ 0x82636CA8   (99 instructions)
// DWARF BrnPhysicalTrafficManager.h:475 -- `void Construct()`. Its ONLY caller in the image is
// VehicleManager::Construct @0x8263B7C8.
//
// EVERY offset in the X360 body was decoded and every one lands on a name-matching DWARF member
// (the base for each `addis rN, r31, 2` group is 131072 minus the displacement):
//     20 x TrafficPhysics::Construct(this + i*0x1430)              maFullTrafficPhysics[20]
//     20 x stwx -1 at 4*(i + 0x64F0) == 4*i + 103360               maTrafficEntityIDs[20]
//      4 x stwx 0  at 0x194B0/B4/B8/BC == 103600/604/608/612       the four pool pointers
//          ArticulatedJointPool::Construct(this + 103616)          mArticulatedJointPool
//          stfsx 2.0f @104448, 2.0f @104452, 10.0f @104456         the three joint-break limits
//          stbx  0    @104460                                      mbAllowArticulatedJointBreaking
//      8 x std 0 at 104552/560/568/576/584/600/608/616             8 of the 9 traffic bitsets
//          EventQueue<char,50>::Construct(this + 104624)           mUnusedPotentialTrafficQueue
//          mDebugComponent.Construct(this)  (inlined, this+105616)
//
// The chain closes to the byte, which is what re-seats mArticulatedJointPool to 832 (see the
// header banner, finding (1)): 104624 + 64 == 104688 == mu8GlobalToPhysicalEntityIndexMap, +600
// == 105288, 16-aligned -> 105296, + 20*16 == 105616 == mDebugComponent.
//
// `mTestedTrafficVehicles` IS NOT CLEARED. Nine BitArrays sit at 104552..104624 at stride 8;
// the body writes eight of them and skips exactly the one at 104592. That is transcribed here as
// an omission, not "fixed" -- do not add it without new evidence.
//
// The three joint-break limits are plain scalar-pool constants read out of the image:
// flt_82001D9C == 2.0 (used twice) and flt_82004A20 == 10.0. Neither is a static-init slot.
//
// FLAG (un-homed callees): TrafficPhysics::Construct @0x8262E980 is an .ida-exports HOLE and
// ArticulatedJointPool::Construct @0x82600938 lives with the real pool class in
// BrnArticulatedJointPool.cpp; both are called BY NAME through declare-only declarations on the
// sliced types in this header (see the ODR-fork finding (2) there).
// ---------------------------------------------------------------------------------------
void PhysicalTrafficManager::Construct()
{
    for (s32 liVehicle = 0; liVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC); ++liVehicle)
    {
        maFullTrafficPhysics[liVehicle].Construct();   // bl TrafficPhysics::Construct, stride 0x1430
    }

    for (s32 liVehicle = 0; liVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC); ++liVehicle)
    {
        // stwx r10(-1): the invalid-EntityId sentinel (CgsEntityId.h KU_INVALID_ENTITY_ID).
        maTrafficEntityIDs[liVehicle] = 0xFFFFFFFFu;
    }

    mpaTrafficDrivers              = 0;   // stwx 0, this + 103600
    mpaTrafficVehicles             = 0;   // stwx 0, this + 103604
    mpaSimpleVehiclePhysics        = 0;   // stwx 0, this + 103608
    mpArticulatedJointCreateBuffer = 0;   // stwx 0, this + 103612

    mArticulatedJointPool.Construct();    // bl ArticulatedJointPool::Construct(this + 103616)

    mfJointSwingBreakVelocity       = 2.0f;   // stfsx flt_82001D9C, this + 104448
    mfJointTwistBreakVelocity       = 2.0f;   // stfsx flt_82001D9C, this + 104452
    mfJointLinearBreakMph           = 10.0f;  // stfsx flt_82004A20, this + 104456
    mbAllowArticulatedJointBreaking = false;  // stbx  0,            this + 104460

    mUsedTrafficVehicles.UnSetAll();            // std 0, this + 104552
    mUsedFullTrafficPhysics.UnSetAll();         // std 0, this + 104560
    mUsedSimpleVehiclePhysics.UnSetAll();       // std 0, this + 104568
    mPotentialTrafficVehicles.UnSetAll();       // std 0, this + 104576
    mTrafficDeformationModelsActive.UnSetAll(); // std 0, this + 104584
    // mTestedTrafficVehicles (this + 104592) is deliberately NOT written -- see the banner.
    mAddedTrafficVehicles.UnSetAll();           // std 0, this + 104600
    mRemovedTrafficVehicles.UnSetAll();         // std 0, this + 104608
    mMadeSimpleTrafficVehicles.UnSetAll();      // std 0, this + 104616

    mUnusedPotentialTrafficQueue.Construct();   // bl EventQueue<char,50>::Construct(this + 104624)

    mDebugComponent.Construct(this);            // inlined @0x82636DF8..0x82636E28
}

// ---------------------------------------------------------------------------------------
// ResetAboveGroundTestResults   @ 0x825E8808
// X360: for each set bit (vehicle index) of mUsedTrafficVehicles (the GetFirstNonZeroBit /
// GetNextNonZeroBit walk with the CgsBitArray.h:203 bounds asserts), take
// GetTrafficVehicle(idx)->mpVehicleBody and reset its above-ground / down-ray test sub-objects
// (three AboveGroundTestResult-shaped blocks at the +0x130/+0x210/+0x3D0 sub-offsets and a
// fourth result region at +0x570 that is zeroed then stamped with the "invalid surface" tag
// 0xFFFF/0x8000 + a const float).
//
// LANDED 2026-09-07 (issue #14, "traffic cars disappear when touched, consistently in the
// highway tunnel"). The per-body reset is SimpleVehiclePhysics::ResetAboveGroundTestResult
// (BrnSimpleVehiclePhysics.cpp), bodied off the identical inline the race-car loop in
// VehicleManager::UpdateVehiclePhysics runs one call earlier -- so this is the same call the
// race cars already get, per used traffic vehicle, exactly as the console has it.
//
// WHAT THE PARK COST. The loop body here was `(void)liVehicle;` from the day the TU was
// written ("delegate the per-body reset to SimpleVehiclePhysics once that TU lands"); that TU
// landed and nobody came back. Without it a traffic wheel's RoadContact latch (mbIsOnGround +
// the contact position/normal), mi8NumContacts, mbHasTraction and the down-ray latch were
// NEVER cleared between frames, so:
//   * a body created into a pooled slot inherited the PREVIOUS occupant's road contact, and
//     VehiclePhysics::UpdateSuspensionPostSimulation seated the brand-new car on that stale
//     plane in its very first frame (measured: a car promoted at y = -10.8 inside the I-88
//     tunnel rose 11.3 m in one step, with no vertical velocity, onto the surface street
//     above -- where the slot's previous occupant had lived -- and then sat there, every frame
//     re-lifted to the same plane; a crashed car did the same 10.02 m jump one frame after
//     its crash). That is the "car ceases to exist" of the report: it is still alive, it is
//     on the road above the tunnel.
//   * any frame whose line tests missed kept the last hit as if it were this frame's.
// The reset is what makes a traffic wheel's ground contact a per-frame fact instead of a
// sticky one, and it is the only thing this function does.
// ---------------------------------------------------------------------------------------
void PhysicalTrafficManager::ResetAboveGroundTestResults()
{
    // X360 GetFirstNonZeroBit / GetNextNonZeroBit walk over mUsedTrafficVehicles.
    for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liVehicle != CgsContainers::BitArray<20u>::KI_INVALID_BITINDEX;
         liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
    {
        CGS_ASSERT_AT(liVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                   "liVehicle < ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 741);

        // The console dereferences the body unconditionally (every used slot has one from
        // Create onwards); the null test is a host tripwire on the pool seat, not a branch the
        // console takes.
        SimpleVehiclePhysics* const lpBody = GetTrafficVehicle(liVehicle)->mpVehicleBody;
        CGS_ASSERT(lpBody != 0, "mpVehicleBody != NULL");
        if (lpBody != 0)
        {
            lpBody->ResetAboveGroundTestResult();
        }
    }
}

// ---------------------------------------------------------------------------------------
// ValidateAndFixUpTrafficTrafficContact   @ 0x8259BD10
// X360: lpContact is a PotentialContact*; its two volume-instance EntityIds live at +0x30 and
// +0x38 (as the high dword of a 64-bit field, i.e. the EntityId is in the upper 32 bits).
//   - assert each id's owner byte == E_ENTITYTYPE_TRAFFIC_VEHICLE (HIBYTE == 2)
//   - for each, GetEntityIndex() = (idHigh >> 10) & 0x3FFF, assert < 0x258 (sizeof the map 601);
//     look up mu8GlobalToPhysicalEntityIndexMap[index]; if == KU8_INVALID_MAP(127) the physics
//     id is "invalid" (0) and validation fails; otherwise the physics id is (phys<<10)|0x2000000.
//   - if BOTH map to a physical vehicle, overwrite both EntityId high-dwords in the contact with
//     the physics ids and return true; otherwise leave them and return false.
//
// FLAG (un-homed): the contact record is the un-homed PotentialContact type; its +0x30/+0x38
// 64-bit volume-instance-id fields are addressed by raw byte offset here (a void* + offset),
// matching the X360 `ld 0x30(r26)` / `std 0x30(r26)`. This is the only honest way to touch an
// un-homed record's known field offsets without fabricating its full layout.
// ---------------------------------------------------------------------------------------
bool PhysicalTrafficManager::ValidateAndFixUpTrafficTrafficContact(void* lpContact) const
{
    u8* lpcContact = static_cast<u8*>(lpContact);

    // The two volume-instance-id fields are 64-bit; the EntityId occupies the HIGH 32 bits
    // (X360 `ld 0x30; srdi 32`). FLAG: +0x30 / +0x38 are PotentialContact field offsets.
    u64& lru64IdA = *reinterpret_cast<u64*>(lpcContact + 0x30);
    u64& lru64IdB = *reinterpret_cast<u64*>(lpcContact + 0x38);

    const u32 luIdAHigh = static_cast<u32>(lru64IdA >> 32);
    const u32 luIdBHigh = static_cast<u32>(lru64IdB >> 32);

    CGS_ASSERT_AT((luIdAHigh >> 24) == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lpContact->muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 1053);
    CGS_ASSERT_AT((luIdBHigh >> 24) == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lpContact->muVolumeInstanceIdB.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 1054);

    // ---- resolve A's GLOBAL id -> physics id via the map ----
    const u32 luGlobalIndexA = (luIdAHigh >> 10) & 0x3FFFu;
    CGS_ASSERT_AT(luGlobalIndexA < sizeof(mu8GlobalToPhysicalEntityIndexMap),
               "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);

    const u8 lu8PhysA = mu8GlobalToPhysicalEntityIndexMap[luGlobalIndexA];
    bool lbValidA;
    u32  luPhysIdA = 0;
    if (lu8PhysA == KU8_INVALID_MAP)
    {
        lbValidA = false;
    }
    else
    {
        CGS_ASSERT_AT(lu8PhysA < (1u << KU_NUM_BITS_FOR_ENTITY_NUM),
                   "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_CGSENTITYID_H_FILE, 116);
        luPhysIdA = (static_cast<u32>(lu8PhysA) << 10) | (KU_ENTITYTYPE_TRAFFIC_VEHICLE << 24);
        lbValidA = true;
    }

    if (!lbValidA)
    {
        return false;
    }

    // ---- resolve B's GLOBAL id -> physics id via the map ----
    const u32 luGlobalIndexB = (luIdBHigh >> 10) & 0x3FFFu;
    CGS_ASSERT_AT(luGlobalIndexB < sizeof(mu8GlobalToPhysicalEntityIndexMap),
               "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);

    const u8 lu8PhysB = mu8GlobalToPhysicalEntityIndexMap[luGlobalIndexB];
    u32 luPhysIdB = 0;
    if (lu8PhysB == KU8_INVALID_MAP)
    {
        return false;
    }
    CGS_ASSERT_AT(lu8PhysB < (1u << KU_NUM_BITS_FOR_ENTITY_NUM),
               "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_CGSENTITYID_H_FILE, 116);
    luPhysIdB = (static_cast<u32>(lu8PhysB) << 10) | (KU_ENTITYTYPE_TRAFFIC_VEHICLE << 24);

    // ---- both valid: stamp the physics ids back into the contact (preserve the low 32 bits) ----
    // X360: stw 0 @0x30; ld 0x30; or (physIdA<<32); std 0x30  (clears the high dword first then
    // ORs the physics id into the upper 32 bits, leaving the low 32 bits untouched).
    lru64IdA = (lru64IdA & 0x00000000FFFFFFFFull) | (static_cast<u64>(luPhysIdA) << 32);
    lru64IdB = (lru64IdB & 0x00000000FFFFFFFFull) | (static_cast<u64>(luPhysIdB) << 32);
    return true;
}

// =========================================================================================
// PhysicalTrafficVehicle wave-7 methods (their own ledger funcs; homed here alongside the
// already-committed GetArticulatedVehicleType). Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// FLAG (type coherence): mpVehicleBody is stored as SimpleVehiclePhysics* in this TU's opaque
// slice; on console TrafficPhysics : VehiclePhysics : SimpleVehiclePhysics so it is the same
// object, but the committed slices do not model that inheritance. GetFullTrafficPhysics /
// AddAirRam / GetArticulationPointWorldSpace therefore reinterpret_cast the raw +0x1C pointer to
// the concrete body type, mirroring the X360 raw pointer load. (The manager header's opaque
// `struct TrafficPhysics` and the real class in TrafficPhysics.h stay distinct; this TU only casts.)
// =========================================================================================

// PhysicalTrafficVehicle::GetFullTrafficPhysics   @0x825C0148  (dossier symbol 'GetFullTraffic')
//   Assert mu8PhysicalType (+0x32) < COUNT; assert the vehicle is fully-physical -> IsFullyPhysical();
//   return mpVehicleBody (+0x1C) as the concrete full-physics body.
TrafficPhysics* PhysicalTrafficVehicle::GetFullTrafficPhysics()
{
    // Header-inline on the original (BrnPhysicalTrafficVehicle.h:191, assert h:391).

    CGS_ASSERT_AT(IsFullyPhysical(), "IsFullyPhysical()", CGS_ARTIST_FILE, 391);
    return reinterpret_cast<TrafficPhysics*>(mpVehicleBody);
}

// PhysicalTrafficVehicle::AddAirRam   @0x826152E0
//   Assert mu8PhysicalType < COUNT; only when the vehicle is FULLY physical (leType == 0) forward
//   the two Vector3 args into the full-physics body's VehiclePhysics::AddAirRam.
void PhysicalTrafficVehicle::AddAirRam(u32 luFlags, f32 lfFactor, f32 lfDecay,
                                       Vector3 lvCustomImpulse, Vector3 lvCustomPosition,
                                       f32 lfTimerTillFire)
{


    if (IsFullyPhysical())
    {
        // X360: GetFullTraffic() returns *(this+0x1C)=mpVehicleBody; VehiclePhysics::AddAirRam(body,...).
        reinterpret_cast<VehiclePhysics*>(GetFullTrafficPhysics())->AddAirRam(
            luFlags, lfFactor, lfDecay, lvCustomImpulse, lvCustomPosition, lfTimerTillFire);
    }
}

// PhysicalTrafficManager::ProcessAddAirRamEvent   @0x8261DC08   (121 instructions)
//   VehicleManager::UpdateVehicleEffects @0x82629E18 forwards every owner==TRAFFIC air-ram
//   event here. The X360, branch for branch:
//     * assert the event volume id's owner byte is TRAFFIC_VEHICLE (2) -- the streamed
//       "Tried to use physical traffic manager to add air ram to non-traffic thing: <id>"
//       (BrnPhysicalTrafficManager.cpp:3529) lowered to CGS_ASSERT per the standing rule;
//       fire-and-continue.
//     * inlined global->physical map lookup (the same shape GetTrafficPhysicsEntityID* uses):
//       bounds tripwire index < 600 ("lGlobalEntityId.GetEntityIndex() <
//       sizeof(mu8GlobalToPhysicalEntityIndexMap)", BrnPhysicalTrafficManager.h:944), then
//       mu8GlobalToPhysicalEntityIndexMap[idx]; KU8_INVALID_MAP (127) == no physical vehicle
//       -> the event is dropped. A hit repacks (physIdx << 10) | (TRAFFIC << 24) -- the seed
//       value before the repack is the K_INVALID_ENTITY_ID global (dword_82F2A3A4), never
//       read on the drop path, so it is not reproduced.
//     * GetTrafficVehicle(physIdx) [the asm's GetTrafficInterest_0 alias -- both bodies are
//       &mpaTrafficVehicles[idx]] -> PhysicalTrafficVehicle::AddAirRam with the same
//       field->argument map UpdateVehicleEffects uses for race cars: (muEffectFlags,
//       mDirectionAndMagnitude.w, mfDecay, mDirectionAndMagnitude, mPosition, mfStartTime)
//       == asm r4 / f1(+0x1C) / f2(+0x0C) / v1(+0x10) / v2(+0x20) / f3(+0x30).
// HOST DIVERGENCE, flagged: for a map index >= 600 the console runs the map read anyway
//   (an OOB read feeding the sentinel test); the host guards it -- the same accepted
//   divergence as BrnVehicleManager_ValidateSimulationContacts.cpp's bounds tripwire.
void PhysicalTrafficManager::ProcessAddAirRamEvent(const CreateAirRamEvent* lpEvent)
{
    const u32 luEntityWord = static_cast<u32>(lpEvent->mVolumeId.muId >> 32);

    CGS_ASSERT((luEntityWord >> 24) == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
               "Tried to use physical traffic manager to add air ram to non-traffic thing: ");   // :3529

    const u32 luGlobalIndex = (luEntityWord >> 10) & 0x3FFFu;
    CGS_ASSERT_AT(luGlobalIndex < sizeof(mu8GlobalToPhysicalEntityIndexMap),
               "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);  // h:944

    if (luGlobalIndex < sizeof(mu8GlobalToPhysicalEntityIndexMap))   // host bounds guard (see banner)
    {
        const u8 lu8PhysicalIndex = mu8GlobalToPhysicalEntityIndexMap[luGlobalIndex];
        if (lu8PhysicalIndex != KU8_INVALID_MAP)
        {
            // The console passes all 16 bytes of mDirectionAndMagnitude as v1.
            const Vector3 lvDirection(lpEvent->mDirectionAndMagnitude.mV);
            GetTrafficVehicle(static_cast<s32>(lu8PhysicalIndex))->AddAirRam(
                lpEvent->muEffectFlags,
                lpEvent->mDirectionAndMagnitude.mV.w,   // lfFactor == the packed magnitude lane (asm f1 <- +0x1C)
                lpEvent->mfDecay,
                lvDirection,
                lpEvent->mPosition,
                lpEvent->mfStartTime);
        }
    }
}

// PhysicalTrafficVehicle::IsSimple (const)   @0x825B33B8
//   Assert mu8PhysicalType < COUNT; return leType == SIMPLE (the `cntlzw(leType-1)>>5` idiom).
// The original body sits in BrnPhysicalTrafficVehicle.h (its assert names h:382); the u8 is read
// once into the enum local leType (the assert text), so the range test is signed (cmpwi at
// 0x825B33CC).
bool PhysicalTrafficVehicle::IsSimple() const
{
    const EPhysicalTrafficType leType = static_cast<EPhysicalTrafficType>(mu8PhysicalType);
    CGS_ASSERT_AT(leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT,
        "leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT",
            CGS_ARTIST_FILE, 382 /* ARTIST 0x825B33DC */);
    return leType == E_PHYSICAL_TRAFFIC_TYPE_SIMPLE;
}

// PhysicalTrafficVehicle::HasNonBrokenJoint (const)   @0x825B3418
//   Range-assert meArticulatedJointState (+0x28); then validate the joint invariants per state:
//   NONE -> miJointIndex (+0x2C) must be the -1 sentinel; ATTACHED -> miJointIndex >= 0 and the
//   articulated vehicle type is CAB or TRAILER; any other state fires the "Invalid joint state"
//   assert. Returns true only for the ATTACHED state. Pure member reads -- no body type needed.
bool PhysicalTrafficVehicle::HasNonBrokenJoint() const
{
    // Asserts at BrnPhysicalTrafficVehicle.h lines 515 / 615 / 621 / 622 / 628 (ARTIST li r5 0x203, 0x267,
    // 0x26D, 0x26E, 0x274): a switch on the state (`cmplwi 1; blt; beq`), the invalid state streamed.
    CGS_ASSERT_AT(meArticulatedJointState >= E_ARTICULATE_JOINT_NONE
                      && meArticulatedJointState < E_ARTICULATE_JOINT_COUNT,
                  "meArticulatedJointState >= E_ARTICULATE_JOINT_NONE && meArticulatedJointState < E_ARTICULATE_JOINT_COUNT",
                  CGS_ARTIST_FILE, 515);

    switch (meArticulatedJointState)
    {
        case E_ARTICULATE_JOINT_NONE:
            CGS_ASSERT_AT(miJointIndex == -1, "miJointIndex == -1", CGS_ARTIST_FILE, 615);
            break;
        case E_ARTICULATE_JOINT_ATTACHED:
            CGS_ASSERT_AT(miJointIndex >= 0, "miJointIndex >= 0", CGS_ARTIST_FILE, 621);
            CGS_ASSERT_AT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                              || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
                          "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER",
                          CGS_ARTIST_FILE, 622);
            break;
        default:
            CGS_FAIL_STREAM_AT("Invalid joint state: " << meArticulatedJointState, CGS_ARTIST_FILE, 628);
            break;
    }

    return meArticulatedJointState == E_ARTICULATE_JOINT_ATTACHED;
}

// PhysicalTrafficVehicle::SetCheckOwner   @0x825C01B8
//   Assert the car has not already been checked (miCheckOwner at +0x33 == 0xFF sentinel) ->
//   '!HasBeenChecked()'; store the owner byte.
void PhysicalTrafficVehicle::SetCheckOwner(EActiveRaceCarIndex leCheckOwner)
{
    CGS_ASSERT_AT(!HasBeenChecked(),
        "!HasBeenChecked()",
            CGS_ARTIST_FILE, 458 /* ARTIST 0x825C01E8 */);

    miCheckOwner = static_cast<s8>(leCheckOwner);
}

// PhysicalTrafficVehicle::GetArticulationPointLocalSpace (const)   @0x825C0538
//   Range-assert meArticulatedVehicleType; assert it is CAB or TRAILER; assert the stored local
//   point is finite; return mArticulationPointLocal (+0). Pure member read -- no body type needed.
Vector3 PhysicalTrafficVehicle::GetArticulationPointLocalSpace() const
{
    CGS_ASSERT(meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE
                   && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT,
               "meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT");
    CGS_ASSERT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                   || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
               "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER");
    CGS_ASSERT(rw::math::vpu::IsValid(mArticulationPointLocal),
               "RwMathVPU::IsValid( mArticulationPointLocal )");
    return mArticulationPointLocal;
}

// PhysicalTrafficVehicle::GetArticulationPointWorldSpace (const)   @0x825C0220
//   Same type + local-point finiteness asserts as the local-space accessor, plus a finiteness
//   assert over the vehicle body's transform (GetPhysics()->GetTransform()). Then transforms
//   mArticulationPointLocal by that transform (vmaddfp cascade == TransformPoint) and returns the
//   world-space point. GetPhysics() returns *(this+0x1C)=mpVehicleBody.
Vector3 PhysicalTrafficVehicle::GetArticulationPointWorldSpace() const
{
    CGS_ASSERT(meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE
                   && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT,
               "meArticulatedVehicleType >= E_ARTICULATE_VEHICLE_NONE && meArticulatedVehicleType < E_ARTICULATE_VEHICLE_COUNT");
    CGS_ASSERT(GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB
                   || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER,
               "GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_CAB || GetArticulatedVehicleType() == E_ARTICULATE_VEHICLE_TRAILER");
    CGS_ASSERT(rw::math::vpu::IsValid(mArticulationPointLocal),
               "RwMathVPU::IsValid( mArticulationPointLocal )");

    const rw::math::vpu::Matrix44Affine& lrTransform =
        reinterpret_cast<const VehiclePhysics*>(mpVehicleBody)->GetTransform();
    CGS_ASSERT(rw::math::vpu::IsValid(lrTransform),
               "RwMathVPU::IsValid( GetPhysics()->GetTransform() )");

    return rw::math::vpu::TransformPoint(lrTransform, mArticulationPointLocal);
}

// =========================================================================================
// PhysicalTrafficVehicle wave-8 methods (their own ledger funcs, homed here alongside the
// wave-7 set). Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// THE OPAQUE-TrafficPhysics CONTRACT IS RETIRED AND THE TWO INERT
// DELEGATIONS BELOW ARE WIRED. The FLAG that stood here claimed "the real
// `class TrafficPhysics : VehiclePhysics` CANNOT be included here -- its name collides with the
// opaque slice". That has been false since the 2026-08-03 de-fork: BrnPhysicalTrafficManager.h:207
// includes TrafficPhysics.h and :748 embeds `TrafficPhysics maFullTrafficPhysics[20]` as the real
// class. GetFullTrafficPhysics() already returns TrafficPhysics*, so PreparePhysical and Update
// now call TrafficPhysics::PreparePhysical / VehiclePhysics::UpdateFreezing + TrafficPhysics::Update
// directly. The reinterpret_casts from the raw mpVehicleBody (SimpleVehiclePhysics*) to
// VehiclePhysics* remain -- that base-to-derived narrowing is what the console's single body
// pointer is, and the wave-7 sites already spell it that way.
// =========================================================================================

// PhysicalTrafficVehicle::PreparePhysical   @0x82641058
//   Assert mpVehicleBody != NULL and mu8PhysicalType < COUNT. When fully physical, fetch the deform
//   model's bounding box and (delegated) run the full-physics prepare. Then unconditionally seed the
//   vehicle's id/state fields from the spawn event: mCgsID (+0x10), zero the check-notify timer, clear
//   mbRammed/mbUsingBoxWithWorld, reset miCheckOwner (+0x33) to the not-checked sentinel, inline
//   ClearArticulatedState() (+0x24/+0x28/+0x2C), promote to CAB when the event's mbIsCab is set, copy
//   the event's ETrafficType into mePhysicalTrafficState (+0x20) and, for the CRASHING type, arm the
//   body's crashing virtual. Returns true.
bool PhysicalTrafficVehicle::PreparePhysical(const CreatePhysicalTrafficEvent* lpEvent,
                                             VehicleAttribs* lpAttribs,
                                             const Deformation::StreamedDeformationSpec* lpModelData,
                                             const Vector3* lpWheelPositions, const f32* lpafWheelRadii)
{
    CGS_ASSERT_AT(mpVehicleBody != 0, "mpVehicleBody != NULL", KAC_BRNPHYSICALTRAFFICVEHICLE_CPP, 150);


    if (IsFullyPhysical())   // DWARF: IsFullyPhysical, then the cpp:155 block local lAABB
    {
        // The AABB enclosing every deformation-sensor sphere (X360 builds it on the stack).
        CgsGeometric::AxisAlignedBox lAABB;
        lpModelData->GetBoundingBox(lAABB);

        // X360 0x826410F0..0x82641104:
        //   bl PhysicalTrafficVehicle::GetFullTraffic ; bl TrafficPhysics::PreparePhysical
        // with (event, attribs, &lAABB, model, wheelPositions, wheelRadii) in r4..r9. The body
        // lives in TrafficPhysics.cpp @0x82639380 -- MOUNT THAT TU (build_game_exe.bat:1510-1515
        // still carries a stale blocker rem). The console drops the bool return.
        GetFullTrafficPhysics()->PreparePhysical(lpEvent, lpAttribs, lAABB, lpModelData,
                                                 lpWheelPositions, lpafWheelRadii);
    }

    // ---- this vehicle's own id/state fields (unconditional, in X360 store order) ----
    mCgsID                   = lpEvent->mCgsID;                  // +0x10 (event +0x88)
    mfTimeSinceCheckNotify   = 0.0f;                             // +0x18
    mbRammed                 = false;                            // +0x30
    miCheckOwner             = -1;                               // +0x33 (not-yet-checked sentinel)
    mbUsingBoxWithWorld      = false;                            // +0x34
    // inlined ClearArticulatedState():
    meArticulatedVehicleType = E_ARTICULATE_VEHICLE_NONE;        // +0x24
    meArticulatedJointState  = E_ARTICULATE_JOINT_NONE;          // +0x28
    miJointIndex             = -1;                               // +0x2C
    if (lpEvent->mbIsCab)                                        // event +0x84
        meArticulatedVehicleType = E_ARTICULATE_VEHICLE_CAB;

    mePhysicalTrafficState = lpEvent->meTrafficType;   // +0x20 (event +0x80)
    switch (mePhysicalTrafficState)                     // one event load (ARTIST 0x8264115C)
    {
    case E_TRAFFIC_TYPE_POTENTIAL:   // 0 -- no body activation
    case E_TRAFFIC_TYPE_PHYSICAL:    // 2 -- no body activation
        break;
    case E_TRAFFIC_TYPE_CRASHING:    // 1 -- arm the body's crashing state
        // X360: (*(*mpVehicleBody + 8))(mpVehicleBody) -- vtbl slot 2 == the crashing-activation
        // virtual. Modeled BY NAME as VehiclePhysics::SetCrashing (the crash arm OnChecked calls
        // directly); reinterpret the raw body pointer as the wave-7 accessors do.
        reinterpret_cast<VehiclePhysics*>(mpVehicleBody)->SetCrashing();
        break;
    default:                         // 3+ (SLAMMED, ...) -- not a valid PHYSICAL prepare state
        CGS_FAIL_AT("Invalid physical traffic type", KAC_BRNPHYSICALTRAFFICVEHICLE_CPP, 212);
        break;
    }
    return true;
}

// PhysicalTrafficVehicle::OnChecked   @0x8261E360
//   Assert leOwner is a valid race-car index and lpRaceCarPhysics != NULL. Latch the checker
//   (miCheckOwner, +0x33) and reset the check-notify timer (mfTimeSinceCheckNotify, +0x18). When the
//   checker is "hard" (an un-homed RaceCarPhysics strength byte > 8) and this car is fully physical,
//   arm the full body's crashing state; the ensuing crash-impulse fold is delegated.
void PhysicalTrafficVehicle::OnChecked(EActiveRaceCarIndex leOwner,
                                       const RaceCarPhysics* lpRaceCarPhysics,
                                       Vector3 lContactPointOnTraffic)
{
    CGS_ASSERT_AT(leOwner >= E_ACTIVE_RACE_CAR_INDEX_0 && leOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "(leOwner >= E_ACTIVE_RACE_CAR_INDEX_0) && (leOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT)", KAC_BRNPHYSICALTRAFFICVEHICLE_CPP, 498);
    CGS_ASSERT_AT(lpRaceCarPhysics != 0, "lpRaceCarPhysics", KAC_BRNPHYSICALTRAFFICVEHICLE_CPP, 499);

    miCheckOwner           = static_cast<s8>(leOwner);   // +0x33
    mfTimeSinceCheckNotify = 0.0f;                        // +0x18

    // Breaker @0x8261E3F0 inlines RaceCarPhysics::GetStrengthStat as `lbz +0x140E`.
    const u8 lu8CheckerStrength = lpRaceCarPhysics->GetStrengthStat();
    if (lu8CheckerStrength > 8u)
    {


        if (IsFullyPhysical())
        {
            // 0x8261E430..0x8261E47C -- the inlined TrafficPhysics::SetCrashingFromCheck (DWARF
            // TrafficPhysics.h:66). LANDED 2026-09-02 (traffic crash wave); the FLAG that stood here
            // called the fold "delegated" and dropped it, so a strong-car check armed the crash and
            // left the traffic body's velocity untouched.
            //   0x8261E430  addi r11, r28, 0x1340 ; lvx128 v0     ; the CHECKER's mNormLinearVelocityMag
            //   0x8261E43C  vspltw128 v126, v0, 3                 ; splat(w) == |checker velocity|
            //   0x8261E440  vmr128 v127, v0                       ; xyz == its unit direction
            //   0x8261E444  bl GetFullTraffic
            //   0x8261E448  bl VehiclePhysics::SetCrashing        ; }
            //   0x8261E44C  vspltisw v0,1 ; vcfsx v0,v0,1 (0.5)   ; } SetCrashingFromCheck(dir,
            //   0x8261E45C  vmulfp128 v13, v126, v0               ; }   splat(w) * 0.5)
            //   ...        the dot / max / fold into +0x50       ; }   (TrafficPhysics_Construct.cpp)
            // lContactPointOnTraffic (v3 on entry) is NOT read by the body -- the fold is along the
            // checker's heading, not through the contact point.
            const Vector3Plus lCheckerVelocity = lpRaceCarPhysics->GetNormLinearVelocityMag();
            const __vector4 lvHalf = __vcfsx(__vspltisw(1), 1);
            const VecFloat lvHalfCheckerSpeed(__vmulfp(__vspltw(lCheckerVelocity.mV, 3), lvHalf));
            GetFullTrafficPhysics()->SetCrashingFromCheck(lCheckerVelocity.GetVector3(), lvHalfCheckerSpeed);
            (void)lContactPointOnTraffic;
        }
    }
}

// PhysicalTrafficVehicle::Update   @0x826411C0
//   Assert mu8PhysicalType < COUNT. When fully physical, delegate the full-physics per-frame tick
//   (UpdateFreezing + freeze-state insert + TrafficPhysics::Update). Unconditionally accumulate the
//   check-notify timer by the sim time-step.
void PhysicalTrafficVehicle::Update(f32 lfSimTimerTimeStep, f32 lfGameTimerTimeStep,
                                    const Matrix44Affine* lpCameraMatrix,
                                    const BrnPlayerDriverControls* lpControls, bool lbImpactTime,
                                    bool lbDoForceAdditiveAftertouch, bool lbUseSixaxis)
{


    if (IsFullyPhysical())
    {
        // X360 0x82641230..0x8264129C, in order:
        //   bl GetFullTraffic
        //   `lvlx v0,[stack sim dt] ; vspltw v1,v0,0 ; mr r4,controls` -> UpdateFreezing(controls, splat(dt))
        //   `lbz byte_82F2A1A6 ; bne` -> when traffic freezing is NOT allowed, zero lane .y of the
        //     Vector4 at TrafficPhysics +0x1060 (`vspltisw v0,0 ; vrlimi128 v13,v0,4,0`; mask 4 ==
        //     lane 1). That lane is mvTimeStandingStill_CoolDown_...'s CoolDown, i.e. the
        //     time-still-and-not-spinning accumulator UpdateFreezing just advanced -- clearing it
        //     every frame is what stops a traffic car ever latching frozen.
        //   `lbz r11,0x70(full) ; bne` -> skip the tick when the body is already frozen
        //   bl TrafficPhysics::Update(sim, game, camera, controls, impact, forceAdditive, sixaxis)
        TrafficPhysics* lpPhysics = GetFullTrafficPhysics();   // DWARF cpp:323

        const VecFloat lvSimTimerTimeStep(lfSimTimerTimeStep);
        lpPhysics->UpdateFreezing(lpControls, lvSimTimerTimeStep);

        if (!gbAllowTrafficFreezing)
        {
            lpPhysics->ResetCoolDown();   // DWARF VehiclePhysics::ResetCoolDown
        }

        if (!lpPhysics->IsFrozen())
        {   // ARTIST 0x8264129C and PS3 0x72C61C call TrafficPhysics::Update directly (no vtable).
            lpPhysics->TrafficPhysics::Update(lfSimTimerTimeStep, lfGameTimerTimeStep, lpCameraMatrix,
                                              lpControls, lbImpactTime, lbDoForceAdditiveAftertouch,
                                              lbUseSixaxis);
        }
    }

    // The one member write this vehicle owns each frame: accumulate the check-notify timer (+0x18).
    mfTimeSinceCheckNotify += lfSimTimerTimeStep;
}

// DWARF BrnPhysicalTrafficVehicle.cpp:29 `const float32_t KF_ARTICULATED_SOLVE_PENETRATION_WEIGHT_FACTOR`
// (namespace BrnPhysics::Vehicle). X360 unk_8208FACC = 0x3F000000 (x360rd); findinit: one reference,
// SetArticulated's `lis/addi` at 0x825F3EB4. PS3 0x712298 loads it by this name.
const f32 KF_ARTICULATED_SOLVE_PENETRATION_WEIGHT_FACTOR = 0.5f;

// PhysicalTrafficVehicle::SetArticulated   @0x825F3B68
//   Assert the type is CAB or TRAILER and this vehicle has no joint yet (miJointIndex == -1). Set
//   meArticulatedVehicleType (+0x24) and mark the joint ATTACHED (+0x28), then compute
//   mArticulationPointLocal from the deformation model's hitch locator (G39-D2), and when fully
//   physical halve the full body's solve-penetration weight (G39-D3).
void PhysicalTrafficVehicle::SetArticulated(const CreatePhysicalTrafficEvent& lrCreateTrafficEvent,
                                            EArticulatedVehicleType leVehicleType)
{
    CGS_ASSERT(leVehicleType == E_ARTICULATE_VEHICLE_CAB || leVehicleType == E_ARTICULATE_VEHICLE_TRAILER,
               "leVehicleType == E_ARTICULATE_VEHICLE_CAB || leVehicleType == E_ARTICULATE_VEHICLE_TRAILER");
    CGS_ASSERT(miJointIndex == -1, "miJointIndex == -1");

    meArticulatedVehicleType = leVehicleType;                  // +0x24
    meArticulatedJointState  = E_ARTICULATE_JOINT_ATTACHED;    // +0x28

    // THE HITCH POINT (G39-D2, 2026-09-24), 0x825F3BEC..0x825F3E3C. Locals named per the DWARF
    // (BrnPhysicalTrafficVehicle.cpp:441..:450): lpDeformationSpec, lTagPointSpaceToModelSpace,
    // lTagPoints, luTagPointIndex.
    //   0x825F3BEC..0x825F3C34  a stack ResourcePtr<StreamedDeformationSpec> bound by
    //       CgsResource::BaseResourcePtr::CreateFromHandle(event +0x78 == mModelHandle) and read
    //       through BrnPhysics::Def (0x822C7708, "Can not instance resource pointer - it has no main
    //       memory resource\n"). CreateFromHandle copies *(handle.mpResourceMemory) into the
    //       pointer's +0 and Def returns that word, so this is the direct read
    //       PreparePhysicsForNewTrafficVehicle already spells (BrnPhysicalTrafficManager_Create.cpp).
    //       The ResourcePtr's ring unlink at 0x825F3E40..0x825F3E64 is its destructor.
    //   0x825F3C38..0x825F3C94  spec +0x610 (mCarModelSpaceToHandlingBodySpaceTransform): the
    //       vmrghw/vmrglw transpose of the 3x3, `vsubfp 0 - row3`, then vmulfp128 / vmaddfp128 /
    //       vmaddcfp128 t' = -(t.x T0 + t.y T1 + t.z T2) == InverseOfMatrixWithOrthonormal3x3.
    //   0x825F3C9C..0x825F3D10  spec +0x24 (mGenericTags: count +0, array +4, stride 0x50, type
    //       +0x40): the FIRST locator of type 0x1D (E_TAGPOINT_ARTICULATIONPOINT_REAR) when +0x24 is
    //       1 (CAB), else of type 0x1C (E_TAGPOINT_ARTICULATIONPOINT_FRONT); the count if none.
    //   0x825F3D14..0x825F3D88  index >= count -> streamed "Failed to find articulation tag point"
    //       (BrnPhysicalTrafficVehicle.cpp:463); non-gating, the index is used regardless.
    //   0x825F3D8C..0x825F3DC4  GetLocatorXf(index) (0x825B31E0) row 3 (+0x30) broadcast and
    //       accumulated t' + x T0 + y T1 + z T2 == TransformPoint; `stvx128 v0, r0, r25` -> +0.
    //   0x825F3DC8..0x825F3E3C  vcmpeqfp. self-compares of x, y, z ->
    //       "RwMathVPU::IsValid( mArticulationPointLocal )" (:469).
    const Deformation::StreamedDeformationSpec* lpDeformationSpec =
        lrCreateTrafficEvent.mModelHandle.mpResourceMemory != 0
            ? *reinterpret_cast<Deformation::StreamedDeformationSpec* const*>(
                   lrCreateTrafficEvent.mModelHandle.mpResourceMemory)
            : 0;
    CGS_ASSERT(lpDeformationSpec != 0,
               "Can not instance resource pointer - it has no main memory resource\n");   // BrnPhysics::Def

    const Matrix44Affine lTagPointSpaceToModelSpace =
        rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(
            lpDeformationSpec->mCarModelSpaceToHandlingBodySpaceTransform);

    const Deformation::LocatorPointSpecList& lTagPoints = lpDeformationSpec->mGenericTags;
    const Deformation::ETagPointType leHitchTagPoint =
        (meArticulatedVehicleType == E_ARTICULATE_VEHICLE_CAB)
            ? Deformation::E_TAGPOINT_ARTICULATIONPOINT_REAR    // 0x1D: a cab hitches at its back
            : Deformation::E_TAGPOINT_ARTICULATIONPOINT_FRONT;  // 0x1C: a trailer at its front
    u32 luTagPointIndex = 0;
    while (luTagPointIndex < lTagPoints.muNumLocators
           && lTagPoints.GetLocatorSpec(luTagPointIndex)->meTagPointType != leHitchTagPoint)
    {
        ++luTagPointIndex;
    }
    CGS_ASSERT(luTagPointIndex < lTagPoints.muNumLocators,
               "Failed to find articulation tag point");                                 // :463

    mArticulationPointLocal = rw::math::vpu::TransformPoint(
        lTagPointSpaceToModelSpace, lTagPoints.GetLocatorXf(luTagPointIndex)->wAxis);  // +0
    CGS_ASSERT(rw::math::vpu::IsValid(mArticulationPointLocal),
               "RwMathVPU::IsValid( mArticulationPointLocal )");                          // :469

    // THE ARTICULATED SOLVE-PENETRATION WEIGHT (G39-D3, 2026-09-24), 0x825F3E6C..0x825F3ED0, after
    // the ResourcePtr's destructor (the console order). `lbz r31, 0x32` (mu8PhysicalType) with the
    // inlined IsFullyPhysical()'s "leType < E_PHYSICAL_TRAFFIC_TYPE_COUNT" (BrnPhysicalTrafficVehicle.h
    // :382); FULL (0) only: `lvlx` unk_8208FACC ; vspltw128 v127 ; GetFullTraffic (0x825C0148) ;
    // `addi r11, r3, 0x1050` ; lvx128 ; `vrlimi128 v0, v127, 1, 0` (lane w ONLY) ; stvx128 -- the
    // DWARF's VehiclePhysics::SetSolvePenetrationWeightFactor(VecFloat) inlined. The other three
    // lanes (Prepare's -0.1 / 1.0 / 100.0) are untouched. SolvePenetration reads the lane back through
    // DeformableObject::GetWeightFactor, so an articulated full-physics truck pushes out of
    // penetration at half weight.
    // (IsFullyPhysical() carries the h:382 range assert.)

    if (IsFullyPhysical())
    {
        GetFullTrafficPhysics()
            ->mvPropSpeedMaintainAlongZ_PropSpeedMaintainAlongVel_TimeSinceLastRaceCarContact_SolvePenetrationWeightFactor.mV.w =
            KF_ARTICULATED_SOLVE_PENETRATION_WEIGHT_FACTOR;
    }
}

// =================================================================================================
// PhysicalTrafficManager::ValidateTrafficContact  @0x825CACB8  (PS3 DecFIGS 0x6E5DF8)
// the TRAP that stood here is gone. It is NOT dead code any
// more: PhysicsModule::BridgeContactsToSimulation is real and mounted, and its queue-[9] arm calls
// this for every traffic-vs-world potential contact (BrnPhysicsModuleBridgeFunctions.cpp:844). The
// first physical traffic car would have fired the trap.
//
// WHAT IT IS: a REJECTION filter for road contacts that a wheel is already handling. A traffic car
// rests on traction lines, not contacts; letting the road's own polygon contacts through as well
// would fight the suspension. So an upright car sitting on the surface its down-ray found has its
// ground contacts dropped, and everything else (kerbs, walls, a car on its roof, a car with a wheel
// torn off) is kept.
//
// Read off the asm, in order:
//   0x825CAD28  assert idA's owner is TRAFFIC_VEHICLE (.cpp:3594)
//   0x825CAD98  GetTrafficPhysicsEntityIDFromGlobalEntityID_Safe INLINED (its own h:944 bound
//               assert + the CgsEntityId.h:116 index assert): global index -> the physical slot
//               through mu8GlobalToPhysicalEntityIndexMap. KU8_INVALID_MAP -> reject.
//   0x825CAE28  `srwi r11, idBHigh, 24 ; bne -> return 1` -- when B is NOT the world, accept
//               unconditionally.
//   0x825CAE34  the lazily-seeded splat of flt_8200473C == 0.4f (the console's function-local
//               static, guarded by bit 0 of dword_82FBA090). Two roles: the wheel-plane threshold
//               and the ground-plane distance below.
//   0x825CAE98  lbValid = !mpVehicleBody->IsContactBelowWheelPlane(mPointOnB, 0.4f)
//   0x825CAEAC  `lbz r11, 0x715(body)` == mbAnyWheelsDetatched -> accept unconditionally
//   0x825CAEC8  dot3(mTransform.yAxis, mAboveGroundTestResult.mIntersectionNormal) > 0.8f (upright on
//               the surface its down-ray hit) AND
//   0x825CAF04  0.4f > dot3(mPointOnB - mAboveGroundTestResult.mIntersectionPosition, same normal)
//               (the contact point is within 0.4 m of that ground plane)  ->  reject.
//
// THE TWO vcmpgtfp. TESTS READ THE "ALL LANES" CR BIT (`mfocrf r11,2 ; extrwi r11,r11,1,24`),
// but both operands are vmsum3fp128 broadcasts of one dot product against a splat, so every lane
// carries the same comparison -- a scalar `>` is the same predicate, not a narrowing.
// THE PARAMETER lfTimeStep IS UNREAD (f1 is never touched in the 170 instructions). Declared
// because the caller passes it and the DWARF types it.
// =================================================================================================
bool PhysicalTrafficManager::ValidateTrafficContact(
    CgsSceneManager::SceneManagerIO::PotentialContact* lpContact,
    const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpTriCacheInterface,
    f32 /*lfTimeStep*/)
{
    CGS_ASSERT_AT(lpContact != 0, "lpContact != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3590);                             // .cpp:3590
    CGS_ASSERT_AT(lpTriCacheInterface != 0, "lpTriCacheInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3591);         // .cpp:3591
    CGS_ASSERT_AT(lpContact->muVolumeInstanceIdA.GetEntityIDOwner() == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
               "lpContact->muVolumeInstanceIdA.GetEntityIDOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3594); // .cpp:3594

    // The traffic manager's header-inline Safe lookup (DWARF h:239) as ARTIST inlines it here
    // (0x825CAD58..0x825CADF4); the locals are DWARF's (cpp:3597 / :3598 / :3605).
    const CgsSceneManager::EntityId lTrafficGlobalEntityId = lpContact->muVolumeInstanceIdA.GetEntityId();   // cpp:3597
    CgsSceneManager::EntityId lTrafficPhysicsEntityId = CgsSceneManager::K_INVALID_ENTITY_ID;                // cpp:3598
    bool lbTrafficIsAlive;                                                                                    // cpp:3605
    CGS_ASSERT_AT(lTrafficGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap),
                  "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);
    const u8 lu8PhysicalIndex = mu8GlobalToPhysicalEntityIndexMap[lTrafficGlobalEntityId.GetEntityIndex()];
    if (lu8PhysicalIndex != KU8_INVALID_MAP)
    {
        lTrafficPhysicsEntityId.Set(KU_ENTITYTYPE_TRAFFIC_VEHICLE, lu8PhysicalIndex, 0);
        lbTrafficIsAlive = true;
    }
    else
    {
        lbTrafficIsAlive = false;
    }
    if (!lbTrafficIsAlive)
    {
        return false;
    }

    const PhysicalTrafficVehicle* const lpTrafficVehicle =
        GetTrafficVehicle(static_cast<s32>(lTrafficPhysicsEntityId.GetEntityIndex()));                       // cpp:3619

    // B is not the world -> nothing to filter against; accept.
    if (lpContact->muVolumeInstanceIdB.GetEntityIDOwner() != 0u)
    {
        return true;
    }

    const SimpleVehiclePhysics* const lpBody = lpTrafficVehicle->mpVehicleBody;

    // flt_8200473C, the console's lazily-splatted function-local static.
    const f32 KF_GROUND_CONTACT_THRESHOLD = 0.40000001f;
    const f32 KF_UPRIGHT_ON_GROUND_DOT    = 0.80000001f;

    const VecFloat lvGroundThreshold(KF_GROUND_CONTACT_THRESHOLD);
    bool lbValid = !lpBody->IsContactBelowWheelPlane(lpContact->mPointOnB, lvGroundThreshold);

    // 0x825CAEAC `lbz r11, 0x715(body)` ; 0x825CAEB4 `bne -> 0x825CAF4C li r3, 1` -- a car with a
    // detached wheel keeps EVERY world contact (it rests on its body, not its wheels). After the
    // wheel-plane test, as on the console (G32-D1). Reachable: DeformableObject::UpdateWheels
    // detaches traffic wheels on the Showtime bounce arm (mbForceWheelsToDetach), and
    // CalculateNewWheelPlane then sets the flag.
    if (lpBody->AreAnyWheelsDetatched())
    {
        // [DIAG] BRN_TRAFFIC_DIAG -- NOT IN THE X360 BINARY. Capped dispatch witness for the
        // G32-D1 arm (tests/FxTraffic2WheelsDetachedLive.ps1). DELETE-WHEN-STABLE.
        static s32 siDiagLinesLeft = 8;
        return true;
    }

    const AboveGroundTestResult* const lpGround = lpBody->GetAboveGroundTestResult();  // body +0x570
    const Matrix44Affine lBodyTransform = lpBody->GetTransform();
    const Vector3 lvUp           = lBodyTransform.yAxis;                        // body +0x20
    const Vector3 lvGroundNormal = lpGround->mIntersectionNormal;               // body +0x580

    const __vector4 lvUprightness = __vmsum3fp(lvUp.mV, lvGroundNormal.mV);
    const Vector4 lvUprightThreshold(KF_UPRIGHT_ON_GROUND_DOT, KF_UPRIGHT_ON_GROUND_DOT,
                                     KF_UPRIGHT_ON_GROUND_DOT, KF_UPRIGHT_ON_GROUND_DOT);
    if (__vcmpgtfp(lvUprightness, lvUprightThreshold.mV).u[0] != 0)
    {
        const __vector4 lvToContact = __vsubfp(lpContact->mPointOnB.mV,
                                               lpGround->mIntersectionPosition.mV);
        const __vector4 lvHeightAboveGround = __vmsum3fp(lvToContact, lvGroundNormal.mV);
        if (__vcmpgtfp(lvGroundThreshold.mV, lvHeightAboveGround).u[0] != 0)
        {
            lbValid = false;
        }
    }

    return lbValid;
}

// =================================================================================================
// PhysicalTrafficManager::PrepareTriangleCache  @0x825EE5A0  (39 insns)
//
// Claims this manager's 20 triangle-cache slots. Decoded off
// the ASM (the Hex-Rays view is faithful here, but the two stack slots are what carry the record):
//
//   0x825EE5B8  cmplwi r31, 0  -> assert "lpSceneInputBuffer_Update != NULL"
//                                 BrnPhysicalTrafficManager.cpp:244  (li r5, 0xF4)
//   0x825EE5E4  bl  CgsSceneManager::SceneManagerIO::InputBuffer_Update::
//                   GetInSceneUpdateInterface      <- @0x825BD8C0, the NON-CONST (write-lock,
//                                                     bit 3) twin. Correct: the whole Prepare
//                                                     stage runs under lpSceneInput->LockForWrite().
//   0x825EE5EC  addis r30, r3, 0xC ; addi r30, r30, 0x4930   -> +0xC4930 == mAddToCacheQueue
//   0x825EE5F8  lfs   f0, flt_8200426C ; stfs f0, var_1C(r1) -> the radius, hoisted OUT of the loop
//   0x825EE600  addi  r11, r31, 8      ; stw r11, var_20(r1) -> miCacheSlot = i + 8
//   0x825EE610  bl    BaseEventQueue<InEventAddToCache>::AddEvent
//   0x825EE618  cmpwi r31, 0x14        -> 20 iterations == KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC
//   return true
//
// THE RADIUS IS READ FROM THE IMAGE, NOT FROM HEX-RAYS: `flt_8200426C` == 0x40A00000 == 5.0f
// (x360rd.py, whose 10-point calibration passed on the same read).
// THE +8 BIAS IS THE RACE-CAR BLOCK: VehicleManager::PrepareTriangleCache claims 0..7 first and
// then calls this, so traffic owns 8..27. Spelled as KI_MAX_ACTIVE_RACE_CARS rather than the
// literal 8 -- that is what the bias IS, and the two counts are the same two array bounds.
//
// AS-SHIPPED: `this` is never read (r3 is dead after the prologue) and the return value is the
// constant 1. Both are reproduced rather than "cleaned up": the caller tests the return.
// =================================================================================================
bool PhysicalTrafficManager::PrepareTriangleCache(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update)
{
    CGS_ASSERT_AT(lpSceneInputBuffer_Update != NULL,
        "lpSceneInputBuffer_Update != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp", 244 /* ARTIST 0x825EE5C8 */);   // :244


    CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneUpdate =
        lpSceneInputBuffer_Update->GetInSceneUpdateInterface();

    for (s32 liTrafficVehicle = 0;
         liTrafficVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC);
         ++liTrafficVehicle)
    {
        CgsSceneManager::TriangleCacheManagerIO::InEventAddToCache lEvent;
        lEvent.miCacheSlot         = liTrafficVehicle + VehicleManager::KI_MAX_ACTIVE_RACE_CARS;
        lEvent.mfCacheSphereRadius = KF_TRIANGLE_CACHE_SPHERE_RADIUS;
        lpSceneUpdate->mAddToCacheQueue.AddEvent(lEvent);
    }

    return true;
}

// =================================================================================================
// PhysicalTrafficManager::UpdateTriangleCache  @0x825EE640  (261 insns)
// The traffic sibling of the function above and the second
// half of VehicleManager::UpdateTriangleCache @0x82615C38: Prepare CLAIMS slots 8..27 once, this
// MOVES them every frame. Both are arm 1 of PhysicsModule::UpdateCachedPositions @0x8259C370.
//
// The body is instruction-for-instruction the vehicle one with three substitutions, which is why
// it is written to look identical here: the bitset is mUsedTrafficVehicles (bound 20, assert
// "liVehicle < ku8TotalMaxNumPhysicalTraffic" at BrnPhysicalTrafficManager.cpp:741), the body is
// reached through mpaTrafficVehicles[i].mpVehicleBody (`slwi r11, r31, 6 ; lwz r11, 0x1C(r11)` --
// the 64-byte PhysicalTrafficVehicle stride and mpVehicleBody at +28), and the cache slot is
// i + KI_MAX_ACTIVE_RACE_CARS (`addi r10, r31, 8` at 0x825EE7D4).
//
// The two vector reads are at the SAME offsets inside the body as the race car's, because both
// are SimpleVehiclePhysics: `lvx128 v11, body+0x6A0` == mHalfExtent (r16 = 0x6A0) and
// `lvx128 v11, body+0x40` == mTransform.wAxis (r17 = 0x40). Radius = |mHalfExtent| through the
// same vmsum3fp128 + vrsqrtefp + 2 Newton-Raphson chain with the same `lensq == 0 -> 0` vsel, and
// the same `vaddfp halfExtent, *unk_82FB91D0` (0x825EE7B0/0x825EE7E8): kvfVehicleTriangleCachePadding,
// splat(1.0f) written by CRT thunk 0x82C5A470 -- see KVF_VEHICLE_TRIANGLE_CACHE_PADDING.
// =================================================================================================
void PhysicalTrafficManager::UpdateTriangleCache(
    CgsSceneManager::SceneManagerIO::InputBuffer_Update* lpSceneInputBuffer_Update)
{
    CGS_ASSERT_AT(lpSceneInputBuffer_Update != NULL, "lpSceneInputBuffer_Update != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 281);   // :281

    CgsSceneManager::SceneManagerIO::InSceneUpdateInterface* lpSceneUpdate =
        lpSceneInputBuffer_Update->GetInSceneUpdateInterface();

    for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
         liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
    {
        CGS_ASSERT_AT(liVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC),
                   "liVehicle < ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 741);                          // :741

        const SimpleVehiclePhysics* const lpBody = mpaTrafficVehicles[liVehicle].mpVehicleBody;

        const Vector3 lvHalfExtent = lpBody->GetHalfExtent();
        const Vector4 lvPadding(KVF_VEHICLE_TRIANGLE_CACHE_PADDING, KVF_VEHICLE_TRIANGLE_CACHE_PADDING,
                                KVF_VEHICLE_TRIANGLE_CACHE_PADDING, KVF_VEHICLE_TRIANGLE_CACHE_PADDING);
        const Vector3 lvPadded(__vaddfp(lvHalfExtent.mV, lvPadding.mV));
        const __vector4 lvRadiusSq = __vmsum3fp(lvPadded.mV, lvPadded.mV);
        const __vector4 lvZero = __vspltisw(0);
        const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lvHalf = __vcfsx(__vspltisw(1), 1);
        __vector4 lvEstimate = __vrsqrtefp(lvRadiusSq);
        __vector4 lvError = __vnmsubfp(lvRadiusSq, __vmulfp(lvEstimate, lvEstimate), lvOne);
        lvEstimate = __vmaddfp(__vmulfp(lvEstimate, lvHalf), lvError, lvEstimate);
        lvError = __vnmsubfp(lvRadiusSq, __vmulfp(lvEstimate, lvEstimate), lvOne);
        lvEstimate = __vmaddfp(__vmulfp(lvEstimate, lvHalf), lvError, lvEstimate);
        const __vector4 lvRadius = __vsel(__vmulfp(lvRadiusSq, lvEstimate), lvZero,
                                         __vcmpeqfp(lvZero, lvRadiusSq));

        const Vector3& lrPosition = lpBody->GetPosition();

        CgsSceneManager::TriangleCacheManagerIO::InEventUpdateCachedPosition lEvent;
        lEvent.miCacheSlot             = liVehicle + VehicleManager::KI_MAX_ACTIVE_RACE_CARS;
        lEvent.mNewPositionAndRadius.mV = lrPosition.mV;
        lEvent.mNewPositionAndRadius.mV.w = lvRadius.x;
        lpSceneUpdate->mUpdateCachedPositionQueue.AddEvent(lEvent);
    }
}

// =================================================================================================
// PhysicalTrafficManager::UpdateTrafficPhysicsPostSimulation  @0x826371D0
//
// Breaker passes the scalar timestep in f1, splats it only at the full-physics body call, clears
// every used traffic driver's snapped-this-frame byte, then performs the articulated-joint passes.
// The SimpleVehiclePhysics arm has no post-simulation work. DecFIGS supplies the declaration shape.
// =================================================================================================
void PhysicalTrafficManager::UpdateTrafficPhysicsPostSimulation(
    const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer,
    f32 lfTimeStep)
{
    const VecFloat lvfTimeStep(lfTimeStep);

    for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
         liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
    {
        CGS_ASSERT_AT(liVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC),
                   "liVehicle < ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 741);

        PhysicalTrafficVehicle& lrVehicle = mpaTrafficVehicles[liVehicle];


        if (lrVehicle.IsFullyPhysical())
            lrVehicle.GetFullTrafficPhysics()->UpdatePostSimulation(lvfTimeStep);

        CGS_ASSERT_AT(liVehicle < static_cast<s32>(KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC),
                   "liVehicle < ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 752);
        mpaTrafficDrivers[liVehicle].ClearSnappedThisFrame();
    }

    ResolveArticulatedJoints();
    ProcessJointSpys(lpSimModuleOutputBuffer);
}

}   // namespace Vehicle
}   // namespace BrnPhysics

// ============================================================================
// FOLDED FROM BrnPhysicalTrafficManager_wG12_ArticulatedJoints.cpp (wave G12) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_wG12_ArticulatedJoints.cpp
//
// The articulated (cab + trailer) tail of UpdateTrafficPhysicsPostSimulation, which runs these two
// back to back as the last thing it does.
//
// ResolveArticulatedJoints -- the per-frame positional fix-up of the hitch. For each live traffic
// slot that is a CAB with a non-broken joint, find the trailer and move each half of the pair half
// the separation between the two articulation points toward the other. It writes only the
// two bodies' transform translation rows.
//
// ProcessJointSpys -- walks the OutJointSpy queue on the READ-locked simulation output buffer.
// THE LOOP BODY IS EMPTY ON PURPOSE: the console's only instruction in it is the checked
// GetEvent(i) call with its result discarded. The walk still runs the queue's three tripwires.
// =================================================================================================

namespace BrnPhysics
{
namespace Vehicle
{

void PhysicalTrafficManager::ResolveArticulatedJoints()
{
    for (s32 liTraffic = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liTraffic >= 0;
         liTraffic = mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
    {
        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liTraffic);

        // Raw field read, no range assert: this one test does not go through
        // GetArticulatedVehicleType(), while every later read of the field below does.
        if (lpTrafficVehicle->meArticulatedVehicleType
                != PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB)
        {
            continue;
        }
        if (!lpTrafficVehicle->HasNonBrokenJoint())
        {
            continue;
        }

        CGS_ASSERT(rw::math::vpu::IsValid(lpTrafficVehicle->mpVehicleBody->GetTransform()),
                   "Cab has invalid transform, ID ");                                   // :2570

        const s32 liJointIndex = lpTrafficVehicle->miJointIndex;
        const s32 liTrailerIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            liJointIndex,
            static_cast<s32>(lpTrafficVehicle->GetArticulatedVehicleType()));

        if (!mUsedTrafficVehicles.IsBitSet(static_cast<u32>(liTrailerIndex)))
        {
            continue;
        }

        PhysicalTrafficVehicle* lpCab     = lpTrafficVehicle;
        PhysicalTrafficVehicle* lpTrailer = GetTrafficVehicle(liTrailerIndex);

        CGS_ASSERT(rw::math::vpu::IsValid(lpTrailer->mpVehicleBody->GetTransform()),
                   "Trailer has invalid transform, ID ");                                // :2596
        CGS_ASSERT_AT(lpCab->GetArticulatedVehicleType()
                       == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB,
                   "lpCab->GetArticulatedVehicleType() == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2598);      // :2598
        CGS_ASSERT_AT(lpTrailer->GetArticulatedVehicleType()
                       == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_TRAILER,
                   "lpTrailer->GetArticulatedVehicleType() == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_TRAILER", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2599); // :2599
        CGS_ASSERT_AT(mArticulatedJointPool.GetIndexOfOtherHalf(
                       liJointIndex,
                       static_cast<s32>(lpTrailer->GetArticulatedVehicleType())) == liTraffic,
                   "mArticulatedJointPool.GetIndexOfOtherHalf( liJointIndex, lpTrailer->GetArticulatedVehicleType() ) == liTraffic", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2600); // :2600

        const Vector3 lCabArticulationPoint     = lpCab->GetArticulationPointWorldSpace();
        const Vector3 lTrailerArticulationPoint = lpTrailer->GetArticulationPointWorldSpace();

        const __vector4 lvSeparation = __vsubfp(lCabArticulationPoint.mV, lTrailerArticulationPoint.mV);
        const __vector4 lvHalf = {0.5f, 0.5f, 0.5f, 0.5f};
        const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));

        // ARTIST 0x825F13DC..0x825F144C adjusts only the translation rows.
        Vector3& lrCabPosition = lpCab->mpVehicleBody->mTransform.wAxis;
        const __vector4 lvCabAdjustment = __vxor(__vmulfp(lvHalf, lvSeparation), lvSign);
        lrCabPosition.mV = __vaddfp(lrCabPosition.mV, lvCabAdjustment);

        Vector3& lrTrailerPosition = lpTrailer->mpVehicleBody->mTransform.wAxis;
        lrTrailerPosition.mV = __vmaddfp(lvHalf, lvSeparation, lrTrailerPosition.mV);
    }
}

// =================================================================================================
// AddArticulatedJointContacts -- the CONTACT half of the hitch, and the tail call of
// VehicleManager::EndPartContactGeneration. ResolveArticulatedJoints above is its near-twin: the
// same walk (live slot -> CAB -> unbroken joint -> resolve the other half through the pool -> the
// other half must be live too) and the same four tripwires, but where Resolve MOVES the two bodies
// this one posts ONE PotentialContact per surviving pair and touches nothing.
//
// The record it builds, field by field (the record is the scene-manager PotentialContact, 80 bytes
// on this host -- the same sizeof the queue's own element stride is built from):
//   mPointOnA -- the anchor in the CAB's OWN LOCAL space, straight out of the cab's accessor.
//   mPointOnB -- the SAME anchor in the TRAILER's local space. NOT the trailer's own articulation
//                point: the console takes the CAB's WORLD-space point (GetArticulationPointWorldSpace
//                is passed the cab, not the trailer) and pushes it through the trailer transform's
//                inverse. So the pair's two points are one physical anchor expressed in each half's
//                frame, and the vector between them once both are re-expanded to world space is the
//                hitch separation the penetration solver is being asked to close.
//   mNormal   -- the NEGATED "at" row of the CAB's body transform, i.e. the cab pointing backwards,
//                down the train towards the trailer. All four lanes are flipped (the console
//                materialises the sign mask and xors the whole row), the unused w with them.
//   the two volume-instance ids -- each half's PHYSICS entity id in the high dword, low dword zero
//                (no volume index is spliced in: the joint is not a volume contact).
//
// Then it routes the record by whether EITHER half is a SIMPLE (box) traffic vehicle, and the two
// arms differ in MORE than the queue they post to -- they also swap which field pair carries the
// two traffic slot indices. That is not a transcription slip, it is what the stores say:
//   neither simple -> the ARTICULATED-JOINT queue, indices in mu16PrimitiveIndexA/B, poly tags 0.
//                     Its consumer, DeformationManager::AddArticulatedJointContacts, reads only the
//                     two ids and the three vectors, so the indices are carried for the record.
//   either simple  -> the SIMPLE-TRAFFIC-WITH-CAR queue, indices in muPolyTagA/B (32-bit), both
//                     16-bit primitive indices 0.
// The console INLINES the queue append in the simple arm and CALLS it in the other; both are the
// same PotentialContactInterface::AddEvent(queueId, record) -- the inlined copy is that body
// instruction for instruction (the full-queue warning with its message-filter gate, then the
// bounds-gated AddEventSafe), minus only the queue-id assert, which constant-folded away. Written
// here as the one call both arms make, per the standing inlining-reversal rule.
// =================================================================================================
void PhysicalTrafficManager::AddArticulatedJointContacts(
    BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactsInterface)
{
    CGS_ASSERT_AT(lpPotentialContactsInterface != 0,
               "lpPotentialContactsInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3986);                                     // :3986

    for (s32 liTraffic = mUsedTrafficVehicles.GetFirstNonZeroBit();
         liTraffic >= 0;
         liTraffic = mUsedTrafficVehicles.GetNextNonZeroBit(liTraffic))
    {
        PhysicalTrafficVehicle* lpCab = GetTrafficVehicle(liTraffic);

        // Raw field read, no range assert -- the same one test ResolveArticulatedJoints leaves
        // outside GetArticulatedVehicleType(); every later read of the field goes through the
        // accessor, which is where the repeated :506 range assert below comes from.
        if (lpCab->meArticulatedVehicleType != PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB)
        {
            continue;
        }
        if (!lpCab->HasNonBrokenJoint())
        {
            continue;
        }

        const s32 liJointIndex = lpCab->miJointIndex;
        const s32 liTrailerIndex = mArticulatedJointPool.GetIndexOfOtherHalf(
            liJointIndex,
            static_cast<s32>(lpCab->GetArticulatedVehicleType()));

        if (!mUsedTrafficVehicles.IsBitSet(static_cast<u32>(liTrailerIndex)))
        {
            continue;
        }

        PhysicalTrafficVehicle* lpTrailer = GetTrafficVehicle(liTrailerIndex);

        CGS_ASSERT_AT(lpCab->GetArticulatedVehicleType()
                       == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB,
                   "lpCab->GetArticulatedVehicleType() == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 4017);      // :4017
        CGS_ASSERT_AT(lpTrailer->GetArticulatedVehicleType()
                       == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_TRAILER,
                   "lpTrailer->GetArticulatedVehicleType() == PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_TRAILER", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 4018); // :4018
        CGS_ASSERT_AT(mArticulatedJointPool.GetIndexOfOtherHalf(
                       liJointIndex,
                       static_cast<s32>(lpTrailer->GetArticulatedVehicleType())) == liTraffic,
                   "mArticulatedJointPool.GetIndexOfOtherHalf( liJointIndex, lpTrailer->GetArticulatedVehicleType() ) == liTraffic", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 4019); // :4019

        const Matrix44Affine lCabTransform     = lpCab->mpVehicleBody->GetTransform();
        const Matrix44Affine lTrailerTransform = lpTrailer->mpVehicleBody->GetTransform();

        CgsSceneManager::SceneManagerIO::PotentialContact lContact;

        // The cab's backward axis: the "at" row, sign-flipped in all four lanes.
        const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));
        lContact.mNormal.mV = __vxor(lCabTransform.zAxis.mV, lvSign);

        lContact.mPointOnA = lpCab->GetArticulationPointLocalSpace();

        // The cab's anchor re-expressed in the trailer's frame. The console emits the orthonormal
        // affine inverse and the point transform fused into one lane-merge + multiply-add cascade
        // (the 3x3 transpose assembled with the vmrgh/vmrgl pairs, the negated translation row
        // accumulated against it first, then the three broadcasts of the incoming point); these
        // two named helpers are exactly those two steps, in that order.
        lContact.mPointOnB = rw::math::vpu::TransformPoint(
            rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lTrailerTransform),
            lpCab->GetArticulationPointWorldSpace());

        lContact.muVolumeInstanceIdA.muId =
            static_cast<u64>(static_cast<u32>(GetPhysicsEntityId(liTraffic)))
                << CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX;
        lContact.muVolumeInstanceIdB.muId =
            static_cast<u64>(static_cast<u32>(GetPhysicsEntityId(liTrailerIndex)))
                << CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX;

        // The cab's IsSimple() is inlined at the call site (its :382 range assert and the
        // == SIMPLE compare are emitted here); the trailer's is the out-of-line call, reached only
        // when the cab is not simple -- i.e. the ordinary short-circuit of the two accessors.
        if (lpCab->IsSimple() || lpTrailer->IsSimple())
        {
            lContact.muPolyTagA          = static_cast<u32>(liTraffic);
            lContact.muPolyTagB          = static_cast<u32>(liTrailerIndex);
            lContact.mu16PrimitiveIndexA = 0;
            lContact.mu16PrimitiveIndexB = 0;

            lpPotentialContactsInterface->AddEvent(
                BrnPhysics::PhysicsModuleIO::E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_CAR, lContact);
        }
        else
        {
            lContact.muPolyTagA          = 0;
            lContact.muPolyTagB          = 0;
            lContact.mu16PrimitiveIndexA = static_cast<u16>(liTraffic);
            lContact.mu16PrimitiveIndexB = static_cast<u16>(liTrailerIndex);

            lpPotentialContactsInterface->AddEvent(
                BrnPhysics::PhysicsModuleIO::E_QUEUE_TYPE_TRAFFIC_ARTICULATED_JOINTS, lContact);
        }
    }
}

void PhysicalTrafficManager::ProcessJointSpys(
        const CgsPhysics::PhysicsSimulationIO::OutputBuffer* lpSimModuleOutputBuffer)
{
    const CgsPhysics::PhysicsSimulationIO::OutputBuffer::OutJointSpyQueue* lpJointSpies =
        lpSimModuleOutputBuffer->GetJointSpyQueue();

    const s32 liNumJointSpies = lpJointSpies->GetLength();
    for (s32 liJointSpy = 0; liJointSpy < liNumJointSpies; ++liJointSpy)
    {
        // The checked accessor is the whole loop body -- see the banner.
        (void)lpJointSpies->GetEvent(liJointSpy);
    }
}

}
}

// ============================================================================
// FOLDED FROM BrnPhysicalTrafficManager_wG_CrashingIds.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_wG_CrashingIds.cpp
//
// PhysicalTrafficManager::PassNearbyCrashingTrafficIdsToRaceCarModule -- the per-frame traffic
// pass-by stage of VehicleManager::UpdateVehiclePhysics. Every live traffic slot that is CRASHING
// and within the pass-by radius of the player car posts its GLOBAL traffic entity id into the
// manager-output interface's 10-slot mFineTrafficCrashedEventQueue (distinct from the 20-slot
// mCrashedTrafficEventQueue the crash-response arms fill). Its reader,
// RaceCarEntityModule::UpdateNearMisses, is not reconstructed yet.
// =================================================================================================

namespace BrnPhysics
{
namespace Vehicle
{
    namespace
    {
        // The squared pass-by radius (a plain float literal in the console's constant pool,
        // shared with several other bodies that also splat it into a vector lane).
        const f32 KF_NEARBY_CRASHING_TRAFFIC_RANGE_SQUARED = 60.0f;

    }

    // lPlayerPosition is the player race car's transform translation row, passed by value by the
    // sole caller. As shipped there is no "is there a player?" guard on the caller side.
    void PhysicalTrafficManager::PassNearbyCrashingTrafficIdsToRaceCarModule(
        VehicleManagerOutputInterface* lpVehicleManagerOutputInterface, Vector3 lPlayerPosition)
    {
        // DIAG only. Counts what this frame actually forwarded.
        s32 liDiagPosted = 0;

        for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
             liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
             liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
        {
            // Unconditional, and BEFORE the crashing test -- see the faithfulness notes.
            const Vector3 lvTrafficPosition =
                GetTrafficVehicle(liVehicle)->mpVehicleBody->GetPosition();

            // The console narrows the slot index here before the second accessor call.
            const u16 lu16Vehicle = static_cast<u16>(liVehicle);
            if (GetTrafficVehicle(static_cast<s32>(lu16Vehicle))->mePhysicalTrafficState
                    != E_TRAFFIC_TYPE_CRASHING)
            {
                continue;
            }

            const Vector3 lvDelta =
                rw::math::vpu::Subtract(lPlayerPosition, lvTrafficPosition);
            const f32 lfSquareDist = rw::math::vpu::Dot(lvDelta, lvDelta);

            // Written as a negated `<` so a NaN distance is skipped, as the console's compare
            // does; do not rewrite this as `>=`.
            if (!(lfSquareDist < KF_NEARBY_CRASHING_TRAFFIC_RANGE_SQUARED))
            {
                continue;
            }

            // Zeroed volume-instance slot + the GLOBAL traffic entity id in the second field,
            // read straight out of the id table (no accessor -- see the notes).
            TrafficCrashedEvent lEvent;
            lEvent.mTrafficVolumeInstanceID.muId = 0;
            lEvent.mCrasherEntityID              = maTrafficEntityIDs[liVehicle];

            VehicleManagerOutputInterface::FineTrafficCrashedEventQueue& lrQueue =
                lpVehicleManagerOutputInterface->GetFineTrafficCrashedEventQueue();

            // Caller-side capacity gate: a full queue drops the id, it does not assert.
            if (lrQueue.GetMaxLength() > lrQueue.GetLength())
            {
                lrQueue.AddEvent(lEvent);
                ++liDiagPosted;
            }
        }

        // [T-pass] DIAG, not in the shipped binary. DELETE-WHEN-STABLE.
    }
}   // namespace Vehicle
}   // namespace BrnPhysics

// FOLDED FROM BrnPhysicalTrafficManager_Create.cpp
// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_Create.cpp
//
// The PHYSICS-SIDE CREATE DRAIN: everything between
// PhysicalTrafficManager::ProcessTrafficMaintenanceEvents' create arm and a seated physics body.
//
//   ProcessCreateEvents                 @0x826495E8 ( 95)  .ida-exports HOLE, dumped headless
//   ProcessCreateNonArticulatedTraffic  @0x82647E20 (617)
//   CreateTrafficVehicle                @0x82646E70 (656)
//   GetFreeTrafficVehicleWithPhysics    @0x82637608 (266)
//   GetLeastInterestingFullyPhysicalVehicle @0x825F1990 (446)
//   GetTrafficInterest                  @0x825F1658 (206)
//   PreparePhysicsForNewTrafficVehicle  @0x826440D0 (210)
//   ProcessCreateArticulatedTrafficEvents @0x826487C8 (614)
//
// Slice TU: the console home BrnPhysicalTrafficManager.cpp is a different, already-mounted file,
// so these bodies land in their own translation unit.
//
// -------------------------------------------------------------------------------------------------
// ONE INDEX, TWO NAMES (GetFreeTrafficVehicleWithPhysics). The console computes
// mUsedTrafficVehicles.GetFirstZeroBit() ONCE (r31 @0x82637790) and then fires BOTH of the source's
// bound asserts against it -- ":3002 liFreeFullTrafficPhysics < ku8MaxNumFullyPhysicalTraffic"
// (0x826377F0 `li r5,0xBBA`) and ":3003 liFreeTrafficVehicle < ku8TotalMaxNumPhysicalTraffic"
// (0x8263781C `li r5,0xBBB`) -- and sets the matching bit in BOTH bitsets. Both console constants
// are 20 here (`cmpwi r31,0x14` twice; maFullTrafficPhysics[20] and BitArray<20u> for both
// bitsets), so the one host constant KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC serves both bounds. The
// traffic-vehicle slot index and the FULL-physics pool index are the same number by construction.
// Reproduced as one value with both assert texts, not as two independently derived indices.
//
// No LegacySrc source exists for any of this (the reference holds no PhysicalTrafficManager).
// Everything below is ARTIST pseudocode + asm, with the DecFIGS DWARF for declaration shape.
//
// HEX-RAYS MERGES THE SWITCH/BIT-WALK ARMS in ProcessCreateNonArticulatedTraffic and
// GetLeastInterestingFullyPhysicalVehicle. Both are written from the ASM; the pseudocode's
// interleaved `GetFirstNonZeroBit`/`GetNextNonZeroBit` cursor expansions are re-rolled into the
// container's own accessors, which is what the source had.
// =================================================================================================

#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"   // the two create queues
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"           // CreatePhysicalTrafficEvent
#include "GameSource/Physics/VehicleManager/VehiclePhysics/RaceCarPhysics.h"       // the interest walk's stride
#include "GameShared/GameClasses/Physics/CgsRigidBody.h"                            // CgsPhysics::RigidBodyId
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"                // the +0x158 handling RefSpec
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"
#include "rw/math/vpu/matrix44affine_operation.h"                                  // IsValid(Matrix44Affine)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                 // CGS_ASSERT

namespace
{
    // The articulated create arm uses the same half-separation correction on both bodies.
    const f32 KF_ARTICULATION_SEPARATION_SHARE = 0.5f; // flt_82001DA0
}

namespace BrnPhysics
{
namespace Vehicle
{
    // =============================================================================================
    // ProcessCreateEvents @0x826495E8 (95)
    //   asserts BrnPhysicalTrafficManager.cpp:791..:796 (a2..a6 and a8 -- lpaRaceCarDrivers, a7,
    //   is deliberately NOT asserted; reproduced as shipped).
    //   DWARF BrnPhysicalTrafficManager.h:318.
    //
    // The two queue arguments are the console's `lpInputInterface + 132976` and `+ 136592`, reached
    // BY NAME through the DWARF-attested readers in BrnVehicleInputInterface.h.
    // =============================================================================================
    void PhysicalTrafficManager::ProcessCreateEvents(
            const VehicleInputInterface* lpInputInterface,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars)
    {
        CGS_ASSERT_AT(lpInputInterface != 0, "lpInputInterface != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 791);
        CGS_ASSERT_AT(lpManagerOutputInterface != 0, "lpManagerOutputInterface != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 792);
        CGS_ASSERT_AT(lpOutputRequestInterface != 0, "lpOutputRequestInterface != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 793);
        CGS_ASSERT_AT(lpDeformationInterface != 0, "lpDeformationInterface != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 794);
        CGS_ASSERT_AT(lpaRaceCarVehicles != 0, "lpaRaceCarVehicles != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 795);
        CGS_ASSERT_AT(lpUsedRaceCars != 0, "lpUsedRaceCars != NULL",
                      BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 796);

        // The original create drain removes any broken joint slots before processing new pairs.
        mArticulatedJointPool.RemoveBrokenJointsFromSimulation(mpArticulatedJointCreateBuffer);

        ProcessCreateNonArticulatedTraffic(lpInputInterface->GetCreateTrafficBodyEvents(),
                                           lpManagerOutputInterface, lpOutputRequestInterface,
                                           lpDeformationInterface, lpaRaceCarVehicles,
                                           lpaRaceCarDrivers, lpUsedRaceCars);

        ProcessCreateArticulatedTrafficEvents(lpInputInterface->GetCreateArticulatedTrafficQueue(),
                                              lpManagerOutputInterface, lpOutputRequestInterface,
                                              lpDeformationInterface, lpaRaceCarVehicles,
                                              lpaRaceCarDrivers, lpUsedRaceCars);
    }

    // =============================================================================================
    // ProcessCreateArticulatedTrafficEvents @0x826487C8 (614)
    // =============================================================================================
    void PhysicalTrafficManager::ProcessCreateArticulatedTrafficEvents(
            const CgsModule::EventQueue<CreateArticulatedTrafficEvent, 10>* lpCreateArticulatedTrafficEvents,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars)
    {
        CGS_ASSERT_AT(lpCreateArticulatedTrafficEvents != 0,
                   "lpCreateArticulatedTrafficQueue != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 935); // :935
        CGS_ASSERT_AT(lpManagerOutputInterface != 0,
                   "lpManagerOutputInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 936); // :936
        CGS_ASSERT_AT(lpDeformationInterface != 0,
                   "lpDeformationInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 937); // :937
        CGS_ASSERT_AT(lpaRaceCarVehicles != 0,
                   "lpaRaceCarVehicles != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 938); // :938
        CGS_ASSERT_AT(lpUsedRaceCars != 0,
                   "lpUsedRaceCars != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 939); // :939

        TotalPhysicalTrafficBitArray lDoNotRecycle;

        for (s32 liEvent = 0; liEvent < lpCreateArticulatedTrafficEvents->GetLength(); ++liEvent)
        {
            const CreateArticulatedTrafficEvent* const lpArticulatedEvent =
                &lpCreateArticulatedTrafficEvents->GetEvent(liEvent);

            CreatePhysicalTrafficEvent lCabEvent;
            lpArticulatedEvent->GetCreateCabEvent(&lCabEvent);
            CreatePhysicalTrafficEvent lTrailerEvent;
            lpArticulatedEvent->GetCreateTrailerEvent(&lTrailerEvent);

            // ARTIST 0x82648A80 clears the mask for EACH request; the cab is
            // protected only while creating its own trailer below.
            lDoNotRecycle.UnSetAll();
            const s32 liCab = CreateTrafficVehicle(lCabEvent, lpManagerOutputInterface,
                lpOutputRequestInterface, lpDeformationInterface, lpaRaceCarVehicles,
                lpaRaceCarDrivers, lpUsedRaceCars, &lDoNotRecycle);
            CGS_ASSERT(liCab < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                       "liVehicle < ku8TotalMaxNumPhysicalTraffic");
            lDoNotRecycle.SetBit(static_cast<u32>(liCab));

            const s32 liTrailer = CreateTrafficVehicle(lTrailerEvent, lpManagerOutputInterface,
                lpOutputRequestInterface, lpDeformationInterface, lpaRaceCarVehicles,
                lpaRaceCarDrivers, lpUsedRaceCars, &lDoNotRecycle);
            CGS_ASSERT(liCab < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                       "liVehicle < ku8TotalMaxNumPhysicalTraffic");

            CGS_ASSERT_AT(mUsedTrafficVehicles.IsBitSet(static_cast<u32>(liCab)),
                       "mUsedTrafficVehicles.IsBitSet( liCab )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1002); // :1002
            CGS_ASSERT_AT(mUsedTrafficVehicles.IsBitSet(static_cast<u32>(liTrailer)),
                       "mUsedTrafficVehicles.IsBitSet( liTrailer )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1003); // :1003
            CGS_ASSERT(liCab >= 0, "liVehicle >= 0"); // :740
            CGS_ASSERT(liCab < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                       "liVehicle < ku8TotalMaxNumPhysicalTraffic"); // :741
            CGS_ASSERT(liTrailer >= 0, "liVehicle >= 0"); // :740
            CGS_ASSERT(liTrailer < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                       "liVehicle < ku8TotalMaxNumPhysicalTraffic"); // :741

            PhysicalTrafficVehicle* const lpCab = GetTrafficVehicle(liCab);
            PhysicalTrafficVehicle* const lpTrailer = GetTrafficVehicle(liTrailer);
            lpCab->SetArticulated(lCabEvent, PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_CAB);
            lpTrailer->SetArticulated(lTrailerEvent,
                PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_TRAILER);

            const Vector3 lCabHitch = lpCab->GetArticulationPointWorldSpace();
            const Vector3 lTrailerHitch = lpTrailer->GetArticulationPointWorldSpace();
            const __vector4 lvSeparation = __vsubfp(lCabHitch.mV, lTrailerHitch.mV);
            const __vector4 lvHalf = {
                KF_ARTICULATION_SEPARATION_SHARE, KF_ARTICULATION_SEPARATION_SHARE,
                KF_ARTICULATION_SEPARATION_SHARE, KF_ARTICULATION_SEPARATION_SHARE
            };
            const __vector4 lvSign = __vslw(__vspltisw(-1), __vspltisw(-1));

            // ARTIST 0x82648F90..0x82648FD8 updates only the two translation rows.
            Vector3& lrCabPosition = lpCab->mpVehicleBody->mTransform.wAxis;
            const __vector4 lvCabAdjustment = __vxor(__vmulfp(lvHalf, lvSeparation), lvSign);
            lrCabPosition.mV = __vaddfp(lrCabPosition.mV, lvCabAdjustment);

            Vector3& lrTrailerPosition = lpTrailer->mpVehicleBody->mTransform.wAxis;
            lrTrailerPosition.mV = __vmaddfp(lvHalf, lvSeparation, lrTrailerPosition.mV);

            CGS_ASSERT_AT(mpArticulatedJointCreateBuffer != 0,
                       "mpArticulatedJointCreateBuffer != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1045); // :1045
            const CgsSceneManager::EntityId lCabEntityId = GetPhysicsEntityId(liCab);
            const CgsSceneManager::EntityId lTrailerEntityId = GetPhysicsEntityId(liTrailer);
            const CgsPhysics::RigidBodyId lCabRigidBodyId(
                static_cast<u64>(static_cast<u32>(lCabEntityId)) << 32);
            const CgsPhysics::RigidBodyId lTrailerRigidBodyId(
                static_cast<u64>(static_cast<u32>(lTrailerEntityId)) << 32);
            const s32 liJoint = mArticulatedJointPool.CreateJoint(
                mpArticulatedJointCreateBuffer,
                lCabRigidBodyId, lTrailerRigidBodyId,
                lpCab->mpVehicleBody->GetTransform(), lpTrailer->mpVehicleBody->GetTransform(),
                lpCab->GetArticulationPointWorldSpace());
            CGS_ASSERT(liJoint >= -1 && liJoint < ArticulatedJointPool::KI_NUM_JOINTS,
                       "liJointIndex >= -1 && liJointIndex < kiMaxArticulatedTrafficVehicles"); // :565
            lpCab->miJointIndex = liJoint;
            CGS_ASSERT(liJoint >= -1 && liJoint < ArticulatedJointPool::KI_NUM_JOINTS,
                       "liJointIndex >= -1 && liJointIndex < kiMaxArticulatedTrafficVehicles"); // :565
            lpTrailer->miJointIndex = liJoint;
        }
    }

    // =============================================================================================
    // ProcessCreateNonArticulatedTraffic @0x82647E20 (617)
    //   asserts BrnPhysicalTrafficManager.cpp:845..:849 (again no lpaRaceCarDrivers check),
    //   :870 :878 :890 :891 :892 :893 :894 :898.  DWARF :324.
    //
    // TWO passes over the SAME queue, in this order (both are real: each copies the event by value,
    // 0x82647FBC.. and 0x82648394..):
    //   1. a validation sweep -- no duplicate mVolumeInstanceID left in the queue, and no live
    //      traffic slot already carrying this global entity id;
    //   2. the work sweep -- five more asserts, then CreateTrafficVehicle.
    //
    // lDoNotRecycleBitArray is declared and zeroed BEFORE pass 1 (`std r21,0(r11)` twice at
    // 0x82647F44/48 -- the console writes the one 8-byte BitArray<20> word twice; idempotent, done
    // once here) and is asserted EMPTY at the top of every pass-2 iteration (:898). Nothing in this
    // build ever sets a bit in it: it exists so a create batch cannot recycle a slot it just
    // created, and CreateTrafficVehicle only ever READS it.
    // =============================================================================================
    void PhysicalTrafficManager::ProcessCreateNonArticulatedTraffic(
            const CgsModule::EventQueue<CreatePhysicalTrafficEvent, 25>* lpCreateTrafficEvents,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars)
    {
        CGS_ASSERT_AT(lpCreateTrafficEvents     != 0, "lpCreateTrafficEvents != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 845);     // :845
        CGS_ASSERT_AT(lpManagerOutputInterface  != 0, "lpManagerOutputInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 846);  // :846
        CGS_ASSERT_AT(lpDeformationInterface    != 0, "lpDeformationInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 847);    // :847
        CGS_ASSERT_AT(lpaRaceCarVehicles        != 0, "lpaRaceCarVehicles != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 848);        // :848
        CGS_ASSERT_AT(lpUsedRaceCars            != 0, "lpUsedRaceCars != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 849);            // :849

        TotalPhysicalTrafficBitArray lDoNotRecycleBitArray;
        lDoNotRecycleBitArray.UnSetAll();

        // ---- pass 1: the validation sweep --------------------------------------------------------
        for (s32 liEvent = 0; liEvent < lpCreateTrafficEvents->GetLength(); ++liEvent)
        {
            const CreatePhysicalTrafficEvent lCreateTrafficEvent = lpCreateTrafficEvents->GetEvent(liEvent);

            for (s32 liOther = liEvent + 1; liOther < lpCreateTrafficEvents->GetLength(); ++liOther)
            {
                // `ld r11,0(r3) ; cmpld r30,r11` -- the WHOLE 64-bit VolumeInstanceId, not its
                // entity word. (The console's own typo is preserved in the message.)
                CGS_ASSERT_AT(lpCreateTrafficEvents->GetEvent(liOther).mVolumeInstanceID.muId
                               != lCreateTrafficEvent.mVolumeInstanceID.muId,
                           "Duplicate crash body messgae in input buffer", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 870);              // :870
            }

            // `srdi r11,r30,32` -- the embedded entity word is the HIGH dword (DWARF
            // CgsVolumeInstanceId.h:85 `EntityId GetEntityId() const`, folded in place here).
            const u32 luGlobalEntityId =
                static_cast<u32>(lCreateTrafficEvent.mVolumeInstanceID.muId
                                 >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX);

            for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
                 liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
                 liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
            {
                CGS_ASSERT_AT(static_cast<u32>(maTrafficEntityIDs[liVehicle]) != luGlobalEntityId,
                           "Traffic already has body", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 878);                                  // :878
            }
        }

        // ---- pass 2: the work sweep --------------------------------------------------------------
        for (s32 liEvent = 0; liEvent < lpCreateTrafficEvents->GetLength(); ++liEvent)
        {
            const CreatePhysicalTrafficEvent lCreateTrafficEvent = lpCreateTrafficEvents->GetEvent(liEvent);

            CGS_ASSERT_AT(lCreateTrafficEvent.mVolumeInstanceID.GetEntityIDOwner()
                           == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
                       "lCreateTrafficEvent.mVolumeInstanceID.GetEntityId().GetOwner() == "
                       "BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 890);                        // :890
            CGS_ASSERT_AT(lCreateTrafficEvent.meTrafficType < E_TRAFFIC_TYPE_COUNT,
                       "lCreateTrafficEvent.meTrafficType < BrnPhysics::Vehicle::E_TRAFFIC_TYPE_COUNT", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 891); // :891
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lCreateTrafficEvent.mInitialTransform),
                       "RwMath::IsValid( lCreateTrafficEvent.mInitialTransform )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 892);      // :892
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lCreateTrafficEvent.mInitialVelocity),
                       "RwMath::IsValid( lCreateTrafficEvent.mInitialVelocity )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 893);       // :893
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lCreateTrafficEvent.mAngularVelocity),
                       "RwMath::IsValid( lCreateTrafficEvent.mAngularVelocity )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 894);       // :894
            CGS_ASSERT_AT(lDoNotRecycleBitArray.GetFirstNonZeroBit()
                           == TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX,
                       "lDoNotRecycleBitArray.GetFirstNonZeroBit() == -1", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 898);              // :898

            CreateTrafficVehicle(lCreateTrafficEvent, lpManagerOutputInterface,
                                 lpOutputRequestInterface, lpDeformationInterface,
                                 lpaRaceCarVehicles, lpaRaceCarDrivers, lpUsedRaceCars,
                                 &lDoNotRecycleBitArray);
        }
    }

    // =============================================================================================
    // CreateTrafficVehicle @0x82646E70 (656)
    //   asserts BrnPhysicalTrafficManager.cpp:1095..:1100, :1110 (streamed), :1139, :1140.
    //   DWARF :330. Returns the physical slot index.
    // =============================================================================================
    s32 PhysicalTrafficManager::CreateTrafficVehicle(
            const CreatePhysicalTrafficEvent& lrCreateTrafficEvent,
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars,
            const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray)
    {
        CGS_ASSERT_AT(lrCreateTrafficEvent.mVolumeInstanceID.GetEntityIDOwner()
                       == KU_ENTITYTYPE_TRAFFIC_VEHICLE,
                   "lCreateTrafficEvent.mVolumeInstanceID.GetEntityId().GetOwner() == "
                   "BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1095);                            // :1095
        CGS_ASSERT_AT(lrCreateTrafficEvent.meTrafficType < E_TRAFFIC_TYPE_COUNT,
                   "lCreateTrafficEvent.meTrafficType < BrnPhysics::Vehicle::E_TRAFFIC_TYPE_COUNT", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1096); // :1096
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lrCreateTrafficEvent.mInitialTransform),
                   "RwMath::IsValid( lCreateTrafficEvent.mInitialTransform )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1097);          // :1097
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lrCreateTrafficEvent.mInitialVelocity),
                   "RwMath::IsValid( lCreateTrafficEvent.mInitialVelocity )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1098);           // :1098
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lrCreateTrafficEvent.mAngularVelocity),
                   "RwMath::IsValid( lCreateTrafficEvent.mAngularVelocity )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1099);           // :1099
        CGS_ASSERT_AT(lpDoNotRecycleBitArray != 0, "lpDoNotRecycleBitArray != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1100);       // :1100

        // `srdi r10,r10,32 ; clrlwi r10,r10,0` -- the global entity word.
        const u32 luGlobalEntityId =
            static_cast<u32>(lrCreateTrafficEvent.mVolumeInstanceID.muId
                             >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX);

        for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
             liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
             liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
        {
            // The console streams the message ("Tried to add traffic <index> to physics module
            // twice\n"); collapsed to the static text, which is the committed precedent for
            // streamed asserts whose only variable part is the index the caller already has.
            CGS_ASSERT(static_cast<u32>(maTrafficEntityIDs[liVehicle]) != luGlobalEntityId,
                       "Tried to add traffic vehicle to physics module twice");          // :1110
        }

        const s32 liFreeVehicleIndex = GetFreeTrafficVehicleWithPhysics(
                lpManagerOutputInterface, lpOutputRequestInterface, lpDeformationInterface,
                lpaRaceCarVehicles, lpaRaceCarDrivers, lpUsedRaceCars, lpDoNotRecycleBitArray);

        // `lwz r11,0x80(event) ; cmpwi 0 ; bne` -- only a POTENTIAL spawn joins that set.
        if (lrCreateTrafficEvent.meTrafficType == E_TRAFFIC_TYPE_POTENTIAL)
        {
            mPotentialTrafficVehicles.SetBit(static_cast<u32>(liFreeVehicleIndex));
        }

        PreparePhysicsForNewTrafficVehicle(lrCreateTrafficEvent, liFreeVehicleIndex);

        // `extrwi r11,r11,14,8` -- the 14-bit entity index inside the entity word.
        const u32 luEntityIndex =
            lrCreateTrafficEvent.mVolumeInstanceID.GetEntityIDEntityIndex();

        CGS_ASSERT(mu8GlobalToPhysicalEntityIndexMap[luEntityIndex] == KU8_INVALID_MAP,
                   "mu8GlobalToPhysicalEntityIndexMap[lCreateTrafficEvent.mVolumeInstanceID."
                   "GetEntityId().GetEntityIndex()] == KU8_INVALID_MAP");                // :1139
        CGS_ASSERT(liFreeVehicleIndex >= 0 && liFreeVehicleIndex < KU8_INVALID_MAP,
                   "liFreeVehicleIndex >= 0 && liFreeVehicleIndex < KU8_INVALID_MAP");   // :1140

        mu8GlobalToPhysicalEntityIndexMap[luEntityIndex] = static_cast<u8>(liFreeVehicleIndex);
        mAddedTrafficVehicles.SetBit(static_cast<u32>(liFreeVehicleIndex));

        return liFreeVehicleIndex;
    }

    // =============================================================================================
    // GetFreeTrafficVehicleWithPhysics @0x82637608 (266)
    //   asserts BrnPhysicalTrafficManager.cpp:2920..:2926, :3002, :3003. DWARF :306.
    // =============================================================================================
    s32 PhysicalTrafficManager::GetFreeTrafficVehicleWithPhysics(
            VehicleManagerOutputInterface* lpManagerOutputInterface,
            VehicleOutputRequestInterface* lpOutputRequestInterface,
            Deformation::DeformationInputInterface* lpDeformationInterface,
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars,
            const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray)
    {
        CGS_ASSERT_AT(lpManagerOutputInterface  != 0, "lpManagerOutputInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2920);  // :2920
        CGS_ASSERT_AT(lpOutputRequestInterface  != 0, "lpOutputRequestInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2921);  // :2921
        CGS_ASSERT_AT(lpDeformationInterface    != 0, "lpDeformationInterface != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2922);    // :2922
        CGS_ASSERT_AT(lpaRaceCarVehicles        != 0, "lpaRaceCarVehicles != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2923);        // :2923
        CGS_ASSERT_AT(lpaRaceCarDrivers         != 0, "lpaRaceCarDrivers != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2924);         // :2924
        CGS_ASSERT_AT(lpUsedRaceCars            != 0, "lpUsedRaceCars != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2925);            // :2925
        CGS_ASSERT_AT(lpDoNotRecycleBitArray    != 0, "lpDoNotRecycleBitArray != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2926);    // :2926

        s32 liFreeTrafficVehicle = mUsedTrafficVehicles.GetFirstClearBit();
        if (liFreeTrafficVehicle == TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX)
        {
            liFreeTrafficVehicle = GetLeastInterestingFullyPhysicalVehicle(
                    lpaRaceCarVehicles, lpaRaceCarDrivers, lpUsedRaceCars, lpDoNotRecycleBitArray);
            RecycleTrafficVehicle(liFreeTrafficVehicle, lpManagerOutputInterface,
                                  lpOutputRequestInterface, lpDeformationInterface);
        }

        // ONE INDEX, TWO NAMES -- see the banner. r31 feeds both asserts and both SetBits.
        const s32 liFreeFullTrafficPhysics = liFreeTrafficVehicle;

        // Verbatim console texts: the FIRST names ku8MaxNumFullyPhysicalTraffic, the second
        // ku8TotalMaxNumPhysicalTraffic. Both are 20 (`cmpwi r31,0x14` at 0x826377E0/0x8263780C).
        CGS_ASSERT_AT(liFreeFullTrafficPhysics >= 0
                       && liFreeFullTrafficPhysics < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                   "liFreeFullTrafficPhysics >= 0 && liFreeFullTrafficPhysics < "
                   "static_cast<int32_t>( ku8MaxNumFullyPhysicalTraffic )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3002);             // :3002
        CGS_ASSERT_AT(liFreeTrafficVehicle >= 0
                       && liFreeTrafficVehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                   "liFreeTrafficVehicle >= 0 && liFreeTrafficVehicle < "
                   "static_cast<int32_t>( ku8TotalMaxNumPhysicalTraffic )", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3003);             // :3003

        mUsedTrafficVehicles.SetBit(static_cast<u32>(liFreeTrafficVehicle));
        mUsedFullTrafficPhysics.SetBit(static_cast<u32>(liFreeFullTrafficPhysics));

        PhysicalTrafficVehicle* lpTrafficVehicle = GetTrafficVehicle(liFreeTrafficVehicle);
        TrafficPhysics* lpFullTrafficPhysics = &maFullTrafficPhysics[liFreeFullTrafficPhysics];
        CGS_ASSERT(lpFullTrafficPhysics != 0, "lpFullTrafficPhysics != NULL");

        // `stw r30,0x1C ; stb r18(0),0x32 ; stb r31,0x31` -- ROUND 1 IS THE FULL BODY. There are
        // twenty FULL slots and exactly one SIMPLE one, and UpdateTrafficPhysics asserts
        // IsFullyPhysical(); every slot this function hands out is E_PHYSICAL_TRAFFIC_TYPE_FULL.
        lpTrafficVehicle->mpVehicleBody       = lpFullTrafficPhysics;
        lpTrafficVehicle->mu8PhysicalType     =
            static_cast<u8>(PhysicalTrafficVehicle::E_PHYSICAL_TRAFFIC_TYPE_FULL);
        lpTrafficVehicle->mu8PhysicsPoolIndex = static_cast<u8>(liFreeFullTrafficPhysics);

        return liFreeTrafficVehicle;
    }

    // =============================================================================================
    // GetLeastInterestingFullyPhysicalVehicle @0x825F1990 (446)
    //   asserts BrnPhysicalTrafficManager.cpp:3345..:3348, :3356, :3400. DWARF :309.
    //
    // ONLY FULLY-PHYSICAL SLOTS ARE CANDIDATES (`lbz +0x32 ; cmpwi 0 ; bne skip`) and only ones
    // whose bit is clear in lpDoNotRecycleBitArray. liNumRecyclable is bumped for every candidate,
    // and the FIRST candidate always wins the compare (`cntlzw`/`extrwi` == "is the count zero").
    // =============================================================================================
    s32 PhysicalTrafficManager::GetLeastInterestingFullyPhysicalVehicle(
            RaceCarPhysics* lpaRaceCarVehicles,
            VehicleDriver* lpaRaceCarDrivers,
            CgsContainers::BitArray<8u>* lpUsedRaceCars,
            const TotalPhysicalTrafficBitArray* lpDoNotRecycleBitArray)
    {
        CGS_ASSERT_AT(lpaRaceCarVehicles     != 0, "lpaRaceCarVehicles != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3345);           // :3345
        CGS_ASSERT_AT(lpaRaceCarDrivers      != 0, "lpaRaceCarDrivers != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3346);            // :3346
        CGS_ASSERT_AT(lpUsedRaceCars         != 0, "lpUsedRaceCars != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3347);               // :3347
        CGS_ASSERT_AT(lpDoNotRecycleBitArray != 0, "lpDoNotRecycleBitArray != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3348);       // :3348

        f32 lfLeastInterest              = 0.0f;                              // flt_82001CC0
        s32 liLeastInterestingVehicle    = -1;
        s32 liNumRecyclable              = 0;

        CGS_ASSERT_AT(mUsedFullTrafficPhysics.GetFirstClearBit()
                       == FullyPhysicalTrafficBitArray::KI_INVALID_BITINDEX,
                   "mUsedFullTrafficPhysics.GetFirstZeroBit() == -1", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 3356);                   // :3356

        for (s32 liVehicle = mUsedTrafficVehicles.GetFirstNonZeroBit();
             liVehicle != TotalPhysicalTrafficBitArray::KI_INVALID_BITINDEX;
             liVehicle = mUsedTrafficVehicles.GetNextNonZeroBit(liVehicle))
        {
            const PhysicalTrafficVehicle* lpVehicle = GetTrafficVehicle(liVehicle);



            if (!lpVehicle->IsFullyPhysical())
            {
                continue;
            }

            const f32 lfInterest = GetTrafficInterest(lpVehicle, lpaRaceCarVehicles,
                                                      lpaRaceCarDrivers, lpUsedRaceCars);
            if (lpDoNotRecycleBitArray->IsBitSet(static_cast<u32>(liVehicle)))
            {
                continue;
            }

            if (liNumRecyclable == 0 || lfInterest < lfLeastInterest)
            {
                lfLeastInterest           = lfInterest;
                liLeastInterestingVehicle = liVehicle;
            }
            ++liNumRecyclable;
        }

        // Streamed on the console ("Failed to recycle fully-physical traffic ... <n> recyclable
        // vehicles"); collapsed to the static text.
        CGS_ASSERT(liLeastInterestingVehicle >= 0,
                   "Failed to recycle fully-physical traffic vehicle");                  // :3400

        return liLeastInterestingVehicle;
    }

    // =============================================================================================
    // GetTrafficInterest @0x825F1658 (206)
    //   assert BrnPhysicalTrafficManager.cpp:2886. DWARF :303.
    //
    // "Interest" == 1 / (1 + squared distance to the nearest PLAYER-driven race car). Only
    // E_DRIVER_TYPE_PLAYER cars count (`mulli r11,r10,0xE0 ; lwz 0xD0(r11) ; cmpwi 0 ; bne skip`),
    // so a lobby of AI rivals leaves every traffic car equally (un)interesting -- which is what
    // makes the car nearest the PLAYER the last one recycled.
    // =============================================================================================
    f32 PhysicalTrafficManager::GetTrafficInterest(const PhysicalTrafficVehicle* lpTrafficVehicle,
                                                   RaceCarPhysics* lpaRaceCarVehicles,
                                                   VehicleDriver* lpaRaceCarDrivers,
                                                   CgsContainers::BitArray<8u>* lpUsedRaceCars)
    {
        // flt_8208F5EC == 0x7F7FFFFF == FLT_MAX.
        f32 lfMinSquareDistToRaceCar = 3.402823466e+38F;

        // `lwz r9,0x1C(r4) ; lvx128 v127,r9,0x40` -- the body's transform translation row.
        const Vector3 lvTrafficPosition = lpTrafficVehicle->mpVehicleBody->GetPosition();

        for (s32 liCar = lpUsedRaceCars->GetFirstNonZeroBit();
             liCar != CgsContainers::BitArray<8u>::KI_INVALID_BITINDEX;
             liCar = lpUsedRaceCars->GetNextNonZeroBit(liCar))
        {
            if (lpaRaceCarDrivers[liCar].GetDriverType() != E_DRIVER_TYPE_PLAYER)
            {
                continue;
            }

            const Vector3 lvDelta =
                rw::math::vpu::Subtract(lpaRaceCarVehicles[liCar].GetPosition(), lvTrafficPosition);
            const f32 lfSquareDist = rw::math::vpu::Dot(lvDelta, lvDelta);

            // `fsubs f13,f31,f0 ; fsel f31,f13,f0,f31` == min(min, sq).
            if (lfSquareDist < lfMinSquareDistToRaceCar)
            {
                lfMinSquareDistToRaceCar = lfSquareDist;
            }
        }

        CGS_ASSERT_AT(lfMinSquareDistToRaceCar >= 0.0f, "lfMinSquareDistToRaceCar >= 0.0f", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 2886); // :2886

        return 1.0f / (lfMinSquareDistToRaceCar + 1.0f);
    }

    // =============================================================================================
    // PreparePhysicsForNewTrafficVehicle @0x826440D0 (210)
    //   asserts BrnPhysicalTrafficManager.cpp:1174, :1192, :1195; BrnPhysicalTrafficManager.h:740/:741.
    //   DWARF :300 `void (const CreatePhysicalTrafficEvent&, int32_t)`.
    //
    // The AttribSys chase is the SAME inlined sequence VehicleManager::ProcessCreateEvents already
    // carries for a race car (BrnVehicleManager_ProcessCreateEvents.cpp:205-218), one for one:
    //   sub_82204998                    == Attrib::Gen::burnoutcarasset(key, NULL)
    //   +0x158 RefSpec -> GetCollection == GetPhysicsVehicleHandlingRefSpec()->GetCollection()
    //   Attrib::Gen::physicsvehiclehandling(collection, NULL)
    //   VehicleAttribs::Construct
    //   sub_825BDB88                    == the checked physicsvehiclehandling COPY (by-value arg)
    //   VehicleAttribs::SetupAttribs(copy)
    // THE TRAFFIC ARM DOES NOT RE-CENTRE THE COM ON THE WHEEL MEAN. The race-car drain adds the
    // four-wheel mean into mBaseAttribs.mCOMOffset before building the box; this one does not (no
    // vaddfp/vmulfp on v125 anywhere in 0x82644290..0x826442F4). Do not copy the sibling here.
    // =============================================================================================
    void PhysicalTrafficManager::PreparePhysicsForNewTrafficVehicle(
            const CreatePhysicalTrafficEvent& lrCreateTrafficEvent, s32 liTrafficVehicleIndex)
    {
        CGS_ASSERT_AT(liTrafficVehicleIndex < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                   "liTrafficVehicleIndex < ku8TotalMaxNumPhysicalTraffic", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1174);             // :1174

        maTrafficEntityIDs[liTrafficVehicleIndex] =
            static_cast<u32>(lrCreateTrafficEvent.mVolumeInstanceID.muId
                             >> CgsSceneManager::VolumeInstanceId::KU_ENTITY_ID_START_INDEX);
        maTrafficCarModelHandles[liTrafficVehicleIndex] = lrCreateTrafficEvent.mModelHandle;

        VehicleAttribs lVehicleAttribs;
        {
            Attrib::Gen::burnoutcarasset lCarAsset(lrCreateTrafficEvent.mCarAssetAttribKey, NULL);
            Attrib::Gen::physicsvehiclehandling lHandling(
                const_cast<Attrib::Collection*>(
                    lCarAsset.GetPhysicsVehicleHandlingRefSpec()->GetCollection()), NULL);

            lVehicleAttribs.Construct();
            Attrib::Gen::physicsvehiclehandling lHandlingCopy(lHandling);
            lVehicleAttribs.SetupAttribs(lHandlingCopy);
        }
        // `ld r11,0x70(r27) ; std r11,var_78` -- VehicleAttribs + 0x358.
        lVehicleAttribs.mAttribsKey = lrCreateTrafficEvent.mCarAssetAttribKey;

        CGS_ASSERT_AT(lrCreateTrafficEvent.mModelHandle.mpResourceMemory != 0,
                   "lpModelResource != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1192);                                           // :1192
        Deformation::StreamedDeformationSpec* lpModelData =
            *reinterpret_cast<Deformation::StreamedDeformationSpec* const*>(
                 lrCreateTrafficEvent.mModelHandle.mpResourceMemory);
        CGS_ASSERT_AT(lpModelData != 0, "lpModelData != NULL", BRN_PHYSICALTRAFFICMANAGER_CPP_FILE, 1195);                             // :1195

        lpModelData->TransformToNewCOMSpace(lVehicleAttribs.mBaseAttribs.mCOMOffset);

        Vector3 lavWheelPositions[4];
        f32     lafWheelRadii[4];
        for (s32 liWheel = 0; liWheel < 4; ++liWheel)
        {
            // GetWheelSpec's own bound tripwire, emitted once per member read.
            CGS_ASSERT_AT(liWheel < 4, "liWheel < eNumWheels", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 257);
            lavWheelPositions[liWheel] = lpModelData->maWheelSpecs[liWheel].mPosition;
            CGS_ASSERT_AT(liWheel < 4, "liWheel < eNumWheels", CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_H_FILE, 257);
            lafWheelRadii[liWheel] = 0.5f * lpModelData->maWheelSpecs[liWheel].mScale.mV.y;
        }

        CGS_ASSERT_AT(liTrafficVehicleIndex >= 0, "liVehicle >= 0", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 740);                        // h:740
        CGS_ASSERT_AT(liTrafficVehicleIndex < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC,
                   "liVehicle < ku8TotalMaxNumPhysicalTraffic", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 741);                         // h:741

        // The delegation C3 wires: PhysicalTrafficVehicle::PreparePhysical @0x82641058 ->
        // TrafficPhysics::PreparePhysical @0x82639380.
        mpaTrafficVehicles[liTrafficVehicleIndex].PreparePhysical(
                &lrCreateTrafficEvent, &lVehicleAttribs, lpModelData,
                lavWheelPositions, lafWheelRadii);

        // The inlined VehicleDriver::ClearControls over mpaTrafficDrivers[index] -- the same
        // out-of-line body the race-car create/remove drains already call by name.
        mpaTrafficDrivers[liTrafficVehicleIndex].ClearControls();
    }
}
}

// FOLDED FROM BrnPhysicalTrafficManager_UpdateTrafficDriver.cpp
// =================================================================================================
// GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager_UpdateTrafficDriver.cpp
//
// PhysicalTrafficManager::UpdateTrafficDriver @0x825CA8A0 (169 insns) -- the TRAFFIC arm of
// VehicleManager::UpdateDrivers' four-way driver-control dispatch (case 3 of the jumptable,
// reached with `add r3, r31, r28` where r28 == 0xAEE0 == the embedded mPhysicalTrafficManager, so
// the `this` really is this class). DWARF BrnPhysicalTrafficManager.h:158.
//
// Slice TU: the home BrnPhysicalTrafficManager.cpp is mounted and owns twelve other bodies; this is
// kept separate so the driver-arms wave lands as one reviewable unit alongside
// BrnVehicleManager_DriverArms.cpp (the other four arms). Fold back at will.
//
// The conductor gate that stood for this function was deleted by the same wave.
//
// WHAT IT DOES:
//   1. assert the record names a STANDARD traffic vehicle (species 0). Static street furniture and
//      the trailer slot have no driver;
//   2. build the vehicle's GLOBAL entity id -- owner E_ENTITYTYPE_TRAFFIC_VEHICLE(2), entity index
//      == the record's miVehicleID;
//   3. map global -> LOCAL PHYSICS index through mu8GlobalToPhysicalEntityIndexMap. Traffic is
//      streamed, so most global vehicles have NO physics body: the KU8_INVALID_MAP(127) slot is the
//      normal "this car is not physical right now" answer and the record is dropped SILENTLY;
//   4. install the record into mpaTrafficDrivers[physicsIndex].
//
// IT NEVER TOUCHES THE BitArray<8>. The parameter is declared (DWARF) and passed by the caller,
// and the console's r5 is dead from the prologue to the epilogue -- confirmed by reading the asm,
// not by trusting Hex-Rays (which drops the parameter from its 2-arg prototype entirely). That is
// correct and not an omission: the bitset tracks RACE CARS, and a traffic index is not one.
//
// COST NOTE: only ONE absent callee across the whole body -- BrnTraffic::GetVehicleSpecies
// @0x821F4648 (32 insns, a pure range ladder, xrefs_from == the assert triple). It is LANDED this
// wave as a header-inline in its own console home
// (GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h), not parked. The other
// two non-assert callees, memcpy and VolumeInstanceId::SetEntityIDEntityIndex @0x822B0E70, are
// already real in this tree.
//
// CONSOLE OFFSETS NOT REPRODUCED (this class's standing rule): the map at `this+104688`, the
// driver array behind `this+103600` and the 224-byte driver stride are ALL reached by name. The
// host pointer width alone moves two of the three.
// =================================================================================================

#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                    // CGS_ASSERT
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"                  // VolumeInstanceId + its two setters
#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicle.h"     // BrnTraffic::GetVehicleSpecies

namespace BrnPhysics
{
namespace Vehicle
{
    // ==============================================================================================
    // @0x825CA8A0  PhysicalTrafficManager::UpdateTrafficDriver  (169 insns)
    // ==============================================================================================
    void PhysicalTrafficManager::UpdateTrafficDriver(const BrnTrafficDriverControls* lpControls,
                                                     CgsContainers::BitArray<8u>& lrUpdatedCars)
    {
        // The console never reads r5. Named in the signature (DWARF) and deliberately unused, so
        // the divergence is explicit rather than a warning.
        (void)lrUpdatedCars;

        const s32 liVehicleID = lpControls->miVehicleID;

        // ---- 0x825CA8B4..0x825CA944: BrnPhysicalTrafficManager.cpp:1782 (0x6F6). Streamed with the
        //      index ("Driver controls specified for non-standard traffic vehicle " << id).
        CGS_ASSERT(BrnTraffic::GetVehicleSpecies(static_cast<u32>(liVehicleID)) ==
                       BrnTraffic::Vehicle::E_SPECIES_STANDARD,
                   "Driver controls specified for non-standard traffic vehicle ");

        // ---- 0x825CA948..0x825CA95C: the global id. The console materialises the whole 64-bit
        //      word as one `std` of (2 << 56) -- i.e. a zero-initialised VolumeInstanceId whose
        //      owner splice the compiler constant-folded -- then splices the index in through the
        //      out-of-line setter. Reproduced as the two field writes it folded, so no raw packing
        //      constant appears here.
        CgsSceneManager::VolumeInstanceId lGlobalEntityId;
        lGlobalEntityId.muId = 0;
        lGlobalEntityId.SetEntityIDOwner(static_cast<u8>(KU_ENTITYTYPE_TRAFFIC_VEHICLE));
        lGlobalEntityId.SetEntityIDEntityIndex(static_cast<u32>(liVehicleID));

        const u32 luGlobalEntityIndex = lGlobalEntityId.GetEntityIDEntityIndex();

        // ---- 0x825CA96C..0x825CAA08: the "is this vehicle physical at all?" probe. The console
        //      inlines the SAME map lookup TWICE -- once as the bool gate here, once below to
        //      produce the id -- with the BrnPhysicalTrafficManager.h:944 (0x3B0) bound assert
        //      baked into each. Both copies are kept, in order.
        CGS_ASSERT_AT(luGlobalEntityIndex < sizeof(mu8GlobalToPhysicalEntityIndexMap),
                   "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);

        if (mu8GlobalToPhysicalEntityIndexMap[luGlobalEntityIndex] == KU8_INVALID_MAP)
        {
            // The ordinary streamed-out case -- no assert, no log, nothing. A traffic car that is
            // not currently a physics body simply has no driver record to update.
            return;
        }

        // ---- 0x825CAA0C..0x825CAAF8: the same probe again, this time building the physics id.
        //      The `!lbFound` arm cannot be taken (the gate above already proved the slot occupied),
        //      but the console emits it, so the tripwire it carries is emitted too.
        CGS_ASSERT_AT(luGlobalEntityIndex < sizeof(mu8GlobalToPhysicalEntityIndexMap),
                   "lGlobalEntityId.GetEntityIndex() < sizeof(mu8GlobalToPhysicalEntityIndexMap)", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_H_FILE, 944);

        const u8 lu8PhysicalIndex = mu8GlobalToPhysicalEntityIndexMap[luGlobalEntityIndex];
        const bool lbFound = (lu8PhysicalIndex != KU8_INVALID_MAP);

        if (lbFound)
        {
            // CgsEntityId.h:116 (0x74) -- the EntityId ctor bound check; dead for a u8, emitted.
            CGS_ASSERT(static_cast<u32>(lu8PhysicalIndex) < (1u << KU_NUM_BITS_FOR_ENTITY_NUM),
                       "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)");
        }

        // BrnPhysicalTrafficManager.h:1030 (0x406) -- streamed with the global id.
        CGS_ASSERT(lbFound,
                   "Failed to find local physics ID of traffic vehicle with global entity ID: ");

        CgsSceneManager::EntityId lPhysicsEntityId;
        lPhysicsEntityId = (static_cast<u32>(lu8PhysicalIndex) << 10)
                                 | (KU_ENTITYTYPE_TRAFFIC_VEHICLE << 24);

        // ---- 0x825CAAFC..0x825CAB38: install. `extrwi r11, r26, 14, 8` is GetEntityIndex(); the
        //      `mulli 0xE0` + the deref of the array pointer is GetTrafficDriver's own arithmetic.
        //      Same four stores as the network arm in BrnVehicleManager_DriverArms.cpp: the driver
        //      type, the 0x48-byte control BASE copy, then the two AI-tail fields the console clears
        //      because a traffic record never carries them (BrnTrafficDriverControls adds NO members
        //      -- sizeof == sizeof(BrnPlayerDriverControls) == 0x48, which is why the copy is 0x48).
        const u32 luPhysicalIndex = (static_cast<u32>(lPhysicsEntityId) >> 10) & 0x3FFFu;
        VehicleDriver& lrDriver = mpaTrafficDrivers[luPhysicalIndex];

        lrDriver.meDriverType = E_DRIVER_TYPE_TRAFFIC;                             // stw 3, +0xD0
        static_cast<BrnPlayerDriverControls&>(lrDriver.mControls) = *lpControls;    // memcpy 0x48
        lrDriver.mControls.mbForceComeOutOfDrift = false;                          // stb 0, +0x4D
        lrDriver.mControls.mfSpeedMatchSpeed     = 0.0f;                           // stfs 0.0f, +0x48
    }
}
}

#undef CGS_ARTIST_FILE
