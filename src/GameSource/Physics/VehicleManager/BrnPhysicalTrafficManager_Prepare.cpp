// ============================================================================
// BrnPhysicalTrafficManager_Prepare.cpp
//
//   BrnPhysics::Vehicle::PhysicalTrafficManager::Prepare @0x8262CA48 (290)
//
// THE ONLY SEATER of mpaTrafficDrivers / mpaTrafficVehicles / mpaSimpleVehiclePhysics
// (Construct leaves all three NULL, BrnPhysicalTrafficManager.h's inline ctor). Until this
// body ran, the first SetBit on mUsedTrafficVehicles' owner arrays was a null deref.
//
// The address was an .ida-exports HOLE (absent from progress/identity.json); the body was
// dumped headless from a COPY of the ARTIST .i64. Its own asserts name the console file/lines BrnPhysicalTrafficManager.cpp:133/157/168/180.
// DWARF: BrnPhysicalTrafficManager.h:131 `bool Prepare(rw::LinearResourceAllocator*)`.
// ============================================================================

#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/rwcore_structs.h"      // rw::ResourceDescriptor / rw::Resource / IResourceAllocator

#include <cstring>   // memset (the console's 600-byte map fill)
#include <new>       // placement new (the array constructor the allocator call runs)
#define CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_PREPARE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnPhysicalTrafficManager.cpp"
namespace BrnPhysics
{
namespace Vehicle
{
namespace
{
    // The console allocation sizes are (size << 32 | alignment) doublewords in the asm at
    // 0x8262CB44 / 0x8262CC2C / 0x8262CCF4: drivers 0x1180 (20*224), vehicles 0x500 (20*64),
    // simple 0x720 (1*1824). The requests below are sized from HOST sizeof -- the two agree for
    // VehicleDriver (224) and diverge for the other two, which is why the host must not
    // transcribe the console number.
    const u32 KU_POOL_ALIGNMENT = 16;

    // The SIMPLE pool is ONE element: SimpleTrafficBitArray is BitArray<1u>
    // (BrnPhysicalTrafficManager.h:519) and the console's 0x720 is one whole object.
    const u32 KU_NUM_SIMPLE_TRAFFIC_PHYSICS = 1;
}

// @0x8262CA48. DWARF :131. Returns the constant 1 -- there is no failure path; each of the
// three allocations only fires an assert and carries the null pointer forward.
bool PhysicalTrafficManager::Prepare(rw::IResourceAllocator* lpPhysicsAllocator)
{
    CGS_ASSERT_AT(lpPhysicsAllocator != 0, "lpPhysicsAllocator != NULL", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_PREPARE_FILE, 133);   // .cpp:133

    // The nine 8-byte zero stores at 0x8262CAAC..0x8262CB08, in asm order. EIGHT of the nine
    // BitArrays; mTestedTrafficVehicles (X360 +104592) IS NOT ONE OF THEM. That omission is the
    // console's -- Construct skips it too -- and it stays an omission.
    mPotentialTrafficVehicles.Prepare();        // +104576
    mTrafficDeformationModelsActive.Prepare();  // +104584
    mUnusedPotentialTrafficQueue.Clear();       // +104632 == the queue's miLength (stwx)
    mUsedSimpleVehiclePhysics.Prepare();        // +104568
    mUsedFullTrafficPhysics.Prepare();          // +104560
    mUsedTrafficVehicles.Prepare();             // +104552
    mUsedTrafficVehicles.Prepare();             // ARTIST clears it twice (0x8262CAE0 and 0x8262CAE8)
    mAddedTrafficVehicles.Prepare();            // +104600
    mRemovedTrafficVehicles.Prepare();          // +104608
    mMadeSimpleTrafficVehicles.Prepare();       // +104616

    // 0x8262CB0C `memset(this + 104688, 0x7F, 0x258)` -- 600 bytes of KU8_INVALID_MAP.
    memset(mu8GlobalToPhysicalEntityIndexMap, KU8_INVALID_MAP,
           sizeof(mu8GlobalToPhysicalEntityIndexMap));

    // ---- the three pool allocations -----------------------------------------------------
    // DWARF (_compile/BrnPhysicsUnity2.cpp, BrnPhysicalTrafficManager.cpp:131): one block per pool, each with a size
    // local, a ResourceDescriptor and the Resource the allocator hands back (liDriversSize / lDriversResDesc /
    // lDriversRes :151..:153, the vehicles pair :162..:164, the simple pair :173..:175). ARTIST builds the descriptor
    // with the (size, alignment) constructor (the five-entry loop plus the `std` of the {size, 16} pair, 0x8262CB10..
    // 0x8262CB60), calls the allocator's DoAllocate slot (+0x10) through IResourceAllocator::Allocate with the pool's
    // name in r6, and the failure asserts are streamed (0x8262CBA0, 0x8262CC68, 0x8262CD9C).
    {
        s32 liDriversSize = static_cast<s32>(sizeof(VehicleDriver) * KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC);   // 0x1180
        rw::ResourceDescriptor lDriversResDesc(liDriversSize, KU_POOL_ALIGNMENT);
        rw::Resource lDriversRes = lpPhysicsAllocator->Allocate(lDriversResDesc, "Physics traffic drivers");
        mpaTrafficDrivers = static_cast<VehicleDriver*>(lDriversRes.GetMemoryResource());
        CGS_ASSERT_STREAM_AT(mpaTrafficDrivers != 0,
                   "Failed to allocate array of traffic drivers from physics allocator", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_PREPARE_FILE, 157);   // .cpp:157
    }

    {
        s32 liVehiclesSize = static_cast<s32>(sizeof(PhysicalTrafficVehicle) * KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC);   // 0x500
        rw::ResourceDescriptor lVehiclesResDesc(liVehiclesSize, KU_POOL_ALIGNMENT);
        rw::Resource lVehiclesRes = lpPhysicsAllocator->Allocate(lVehiclesResDesc, "Physical traffic vehicles");
        mpaTrafficVehicles = static_cast<PhysicalTrafficVehicle*>(lVehiclesRes.GetMemoryResource());
        CGS_ASSERT_STREAM_AT(mpaTrafficVehicles != 0,
                   "Failed to allocate array of traffic vehicles from physics allocator", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_PREPARE_FILE, 168);  // .cpp:168
    }

    {
        s32 liSimpleTrafficSize = static_cast<s32>(sizeof(SimpleVehiclePhysics) * KU_NUM_SIMPLE_TRAFFIC_PHYSICS);   // 0x720
        rw::ResourceDescriptor lSimpleTrafficResDesc(liSimpleTrafficSize, KU_POOL_ALIGNMENT);
        rw::Resource lSimpleTrafficRes = lpPhysicsAllocator->Allocate(lSimpleTrafficResDesc, "Simple traffic physics");
        // DWARF lists SimpleVehiclePhysics::SimpleVehiclePhysics among the calls: the placement construction of the
        // pool's one element (0x8262CD28..0x8262CD78, behind the allocator's null result). It is an array of one: only
        // then does the compiler keep the three `vector constructor iterator` calls of its members.
        mpaSimpleVehiclePhysics =
            new (lSimpleTrafficRes.GetMemoryResource()) SimpleVehiclePhysics[KU_NUM_SIMPLE_TRAFFIC_PHYSICS];
        CGS_ASSERT_STREAM_AT(mpaSimpleVehiclePhysics != 0,
                   "Failed to allocate array of simple traffic physics from physics allocator", CGS_ARTIST_BRNPHYSICALTRAFFICMANAGER_PREPARE_FILE, 180); // .cpp:180
    }

    // ---- the three seat loops ------------------------------------------------------------
    // DWARF's three u8 locals (:185 lu8FullyPhysicalTraffic, :186 lu8SimpleTraffic, :187 lu8GlobalTraffic). ARTIST
    // 0x8262CDF4..0x8262CEB4: the trailing `VehicleDriver::Prepare` of the second and third loops addresses
    // mpaTrafficDrivers[lu8FullyPhysicalTraffic] with the first loop's FINAL value (r28 = 20 * 0xE0, `mulli r28, r11,
    // 0xe0` at 0x8262CE30, never re-derived), element 20 of the 20-element pool. The console's own behaviour, kept
    // as ARTIST has it.
    u8 lu8FullyPhysicalTraffic;
    u8 lu8SimpleTraffic;
    u8 lu8GlobalTraffic;
    for (lu8FullyPhysicalTraffic = 0; lu8FullyPhysicalTraffic < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC; ++lu8FullyPhysicalTraffic)
    {
        mpaTrafficDrivers[lu8FullyPhysicalTraffic].Construct();
        mpaTrafficDrivers[lu8FullyPhysicalTraffic].Prepare();
    }

    // 0x8262CE34..0x8262CE5C.
    for (lu8SimpleTraffic = 0; lu8SimpleTraffic < KU_NUM_SIMPLE_TRAFFIC_PHYSICS; ++lu8SimpleTraffic)
    {
        mpaSimpleVehiclePhysics[lu8SimpleTraffic].Construct();
        mpaTrafficDrivers[lu8FullyPhysicalTraffic].Prepare();
    }

    // 0x8262CE6C..0x8262CEB4 -- the per-slot field seeds, in asm order.
    for (lu8GlobalTraffic = 0; lu8GlobalTraffic < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC; ++lu8GlobalTraffic)
    {
        PhysicalTrafficVehicle& lrVehicle = mpaTrafficVehicles[lu8GlobalTraffic];
        lrVehicle.mpVehicleBody            = 0;                              // +28  stw 0
        lrVehicle.mu8PhysicsPoolIndex      = 0;                              // +49  stb 0
        // +50 stb 2 -- neither FULL (0) nor SIMPLE (1); the "no physical type yet" seat.
        lrVehicle.mu8PhysicalType          = PhysicalTrafficVehicle::E_PHYSICAL_TRAFFIC_TYPE_COUNT;
        lrVehicle.mePhysicalTrafficState   = E_TRAFFIC_TYPE_PHYSICAL;        // +32  stw 2
        lrVehicle.meArticulatedVehicleType =
            PhysicalTrafficVehicle::E_ARTICULATE_VEHICLE_NONE;               // +36  stw 0
        lrVehicle.meArticulatedJointState  =
            PhysicalTrafficVehicle::E_ARTICULATE_JOINT_NONE;                 // +40  stw 0
        lrVehicle.miJointIndex             = -1;                             // +44  stw -1
        lrVehicle.mCgsID                   = 0;                              // +16  std 0
        lrVehicle.mbUsingBoxWithWorld      = false;                          // +52  stb 0
        // NOT seeded by the console: mbRammed (+48) and miCheckOwner (+51).

        mpaTrafficDrivers[lu8FullyPhysicalTraffic].Prepare();
    }

    mDebugComponent.Register();   // 0x8262CEC0 (this + 105616)

    return true;   // 0x8262CEC4 `li r3, 1`
}

// ARTIST 0x825EEA58. Release the frame state and each allocated traffic slot.
bool PhysicalTrafficManager::Release()
{
    mPotentialTrafficVehicles.Destruct();
    mTrafficDeformationModelsActive.Destruct();
    mUnusedPotentialTrafficQueue.Clear();
    mUsedSimpleVehiclePhysics.Destruct();
    mUsedFullTrafficPhysics.Destruct();
    mUsedTrafficVehicles.Destruct();
    mAddedTrafficVehicles.Destruct();
    mRemovedTrafficVehicles.Destruct();
    mMadeSimpleTrafficVehicles.Destruct();

    for (u8 lu8Driver = 0; lu8Driver < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC; ++lu8Driver)
    {
        mpaTrafficDrivers[lu8Driver].Release();
    }
    for (u8 lu8Simple = 0; lu8Simple < KU_NUM_SIMPLE_TRAFFIC_PHYSICS; ++lu8Simple)
    {
        mpaSimpleVehiclePhysics[lu8Simple].ExternalPhysicsBody::Release();
    }
    for (u8 lu8Vehicle = 0; lu8Vehicle < KU8_TOTAL_MAX_NUM_PHYSICAL_TRAFFIC; ++lu8Vehicle)
    {
        mpaTrafficVehicles[lu8Vehicle].mbRammed = false;
    }
    return true;
}


}
}
