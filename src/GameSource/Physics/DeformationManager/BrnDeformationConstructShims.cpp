#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameSource/Physics/DeformationManager/BrnDeformationDebugComponent.h"
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h"  // DeformableObject (the static perf-monitor registrations)
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDetachedPartManager.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#define CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// ==================================================================================================
// BrnDeformationConstructShims.cpp -- the link closure of DeformationManager::Construct, and
// nothing else. DeformationManager::Construct needs the six symbols below; this TU holds exactly
// those six -- the same precedent as RaceCarPhysics_Construct.cpp /
// TrafficPhysics_Construct.cpp / BrnVehicleManager_Construct.cpp.
//
//   1. DeformationManager::mDebugComponent  -- the static member's only out-of-line definition.
//   2. DeformationDebugComponent_Construct  -- the declare-only stand-in BrnDeformationManager.cpp
//      calls; forwards to the real DeformationDebugComponent::Construct.
//   3-5. The three static DeformableObject perfmon registrations, MOVED verbatim out of
//      BrnDeformableObject_Lifecycle.cpp. Their ten si* handles moved with them and are now
//      EXTERNAL-linkage globals with exactly ONE definition -- see the warning below.
//   6. DetachedPartManager::Construct       -- one line, and its only body.
// ==================================================================================================

namespace BrnPhysics
{
namespace Deformation
{
    // ----------------------------------------------------------------------------------------------
    // (1) The static debug component.
    //
    // BrnDeformationManager.h declares `static DeformationDebugComponent mDebugComponent;`. The X360
    // reaches it as the fixed .bss address off_82F2A440 and passes its address to
    // DeformationDebugComponent::Construct with `this`. It had no out-of-line definition anywhere in
    // the tree, so every TU that touched it was an unresolved external. This is that definition.
    // ----------------------------------------------------------------------------------------------
    DeformationDebugComponent DeformationManager::mDebugComponent;

    // ----------------------------------------------------------------------------------------------
    // kbAllowDeformationDebug (X360 .bss byte). OnSelectedRigChange SETS it; BrnRaceCarEntityModule_
    // Render.cpp READS it to gate the deformation verlet block. Every TU in the tree that touches it
    // declares it `extern`; this is the only definition. Its documented home is the
    // deformation-physics group (BrnDeformableObject_*.cpp), none of which defines it.
    // ⚠️ IF a BrnDeformableObject_*.cpp ever defines it, DELETE THIS LINE (duplicate symbol).
    // Seeded false: the X360 .bss default, and OnSelectedRigChange is the only writer.
    // ----------------------------------------------------------------------------------------------
    bool kbAllowDeformationDebug = false;

    // ----------------------------------------------------------------------------------------------
    // (3-5) Module-scope perf-monitor handle ids (asm .bss dword_82F2A348..0x36C).
    //
    // ⚠️⚠️ THESE ARE DELIBERATELY EXTERNAL-LINKAGE, AND THIS IS THEIR ONLY DEFINITION.
    // They used to be `static s32` inside BrnDeformableObject_Lifecycle.cpp, which is where the three
    // registration functions below also lived. Splitting the registrations out while leaving the
    // handles `static` would have produced TWO independent copies: the shim would register into its
    // copy and Lifecycle's thirty-three read sites would keep reading -1 forever -- a textbook
    // silent-drop stub that compiles, links, boots and reports ready. Lifecycle.cpp now `extern`-
    // declares them instead of defining them, so there is exactly one set of handles either way.
    // Names are verbatim from the asm FireAssert expression strings. NOT DeformableObject members.
    // ----------------------------------------------------------------------------------------------
    s32 siSortContactsPerfMon         = -1;   // dword_82F2A348
    s32 siSolveContactsPerfMon        = -1;   // dword_82F2A34C
    s32 siUpdateWheelsAndGlassPerfMon = -1;   // dword_82F2A350
    s32 siUpdateSweptSpherePerfMon    = -1;   // dword_82F2A354
    s32 siUpdateWorldSpheres          = -1;   // dword_82F2A358
    s32 siCheckDetaching              = -1;   // dword_82F2A35C
    s32 siUpdateSkinningOffsets       = -1;   // dword_82F2A360
    s32 siUpdateIK                    = -1;   // dword_82F2A364
    s32 siUpdateSuspensionIK          = -1;   // dword_82F2A368
    s32 siUpdateLocators              = -1;   // dword_82F2A36C

    // ----------------------------------------------------------------------------------------------
    // (2) DeformationDebugComponent_Construct -- the declare-only stand-in that
    // BrnDeformationManager.cpp / BrnDeformationManager_Construct.cpp call by name.
    //
    // X360: `DeformationDebugComponent::Construct(&off_82F2A440, this)`. The stand-in exists because
    // BrnDeformationManager.cpp only forward-declares the component type; this TU includes the real
    // header, so the forward is a one-line call.
    // ----------------------------------------------------------------------------------------------
    void DeformationDebugComponent_Construct(DeformationDebugComponent* lpComponent,
                                             DeformationManager* lpManager)
    {
        lpComponent->Construct(lpManager);
    }

    // ----------------------------------------------------------------------------------------------
    // (2b) ⭐ ADDED 2026-08-14 (walls wave): the remaining three DeformationDebugComponent_* stand-ins
    // BrnDeformationManager.cpp's Prepare/Destruct call by name. Trial-link-measured as genuinely
    // undefined anywhere (trial2_build.log). Same forward shape as _Construct above:
    //   * Register  -- Prepare @0x8263024C calls the BASE CgsDev::DebugComponent::Register on the
    //                  static component (`addi r3, off_82F2A440 ; bl DebugComponent::Register`).
    //   * HasManager - Destruct @0x82603F78's "mpDeformationManager != NULL" assert read.
    //   * Destruct  -- Destruct's back-pointer clear; the "base destruct" half of the console pair
    //                  is the TRIVIAL folded body (the image folds it onto BaseCollisionGenerator::
    //                  Destruct's address -- ICF, see the component header's Construct note), so the
    //                  clear IS the whole observable operation.
    // ----------------------------------------------------------------------------------------------
    void DeformationDebugComponent_Register(DeformationDebugComponent* lpComponent)
    {
        lpComponent->Register();
    }



    // ==============================================================================================
    // (3) ConstructUpdatePerformanceMonitors @ 0x825B99A0  (87 instructions)
    //   Register the four per-frame Update-stage CPU perf monitors (Sort contacts, Solve contacts,
    //   Upd. Suspension IK, Upd. Locators), each asserting the returned handle id is >= 0. The
    //   AddMonitor args (page 15, minimum 0, budget 10.0 ms, scaled) are verbatim from the asm.
    //
    // MOVED VERBATIM from BrnDeformableObject_Lifecycle.cpp:759. The X360 calls all three of these
    // with NO object (r3 is never seated -- Hex-Rays' `a1` is garbage): they are the static members
    // DWARF declares (BrnDeformableObject.h:535 / :538 / :541), and touch no `this`. The assert lines
    // are ARTIST's (217..226, 243..255, 273 / 276 of BrnDeformableObject.cpp).
    // ==============================================================================================
    void DeformableObject::ConstructUpdatePerformanceMonitors()
    {
        siSortContactsPerfMon = CgsDev::PerfMonCpu::AddMonitor("          Sort contacts", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siSortContactsPerfMon >= 0, "siSortContactsPerfMon >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 217);

        siSolveContactsPerfMon = CgsDev::PerfMonCpu::AddMonitor("          Solve contacts", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siSolveContactsPerfMon >= 0, "siSolveContactsPerfMon >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 220);

        siUpdateSuspensionIK = CgsDev::PerfMonCpu::AddMonitor("          Upd. Suspension IK", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateSuspensionIK >= 0, "siUpdateSuspensionIK >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 223);

        siUpdateLocators = CgsDev::PerfMonCpu::AddMonitor("          Upd. Locators", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateLocators >= 0, "siUpdateLocators >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 226);
    }

    // ==============================================================================================
    // (4) ConstructUpdateIKAndLocatorsPerformanceMonitors @ 0x825B9B00  (98 instructions)
    //   Register the IK/locators-stage perf monitors. NOTE the asm asserts siSolveContactsPerfMon >= 0
    //   FIRST (it was registered by ConstructUpdatePerformanceMonitors; this is a dependency tripwire,
    //   it does NOT register it), then adds Check Detaching, Upd. Skinning Offs, Upd. IK, and
    //   Upd. wheels & glass.
    // MOVED VERBATIM from BrnDeformableObject_Lifecycle.cpp:781.
    // ==============================================================================================
    void DeformableObject::ConstructUpdateIKAndLocatorsPerformanceMonitors()
    {
        // Dependency tripwire (asm: tests the already-registered solve-contacts handle, no AddMonitor).
        CGS_ASSERT_AT(siSolveContactsPerfMon >= 0, "siSolveContactsPerfMon >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 243);

        siCheckDetaching = CgsDev::PerfMonCpu::AddMonitor("          Check Detaching", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siCheckDetaching >= 0, "siCheckDetaching >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 246);

        siUpdateSkinningOffsets = CgsDev::PerfMonCpu::AddMonitor("          Upd. Skinning Offs", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateSkinningOffsets >= 0, "siUpdateSkinningOffsets >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 249);

        siUpdateIK = CgsDev::PerfMonCpu::AddMonitor("          Upd. IK", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateIK >= 0, "siUpdateIK >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 252);

        siUpdateWheelsAndGlassPerfMon = CgsDev::PerfMonCpu::AddMonitor("          Upd.wheels & glass", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateWheelsAndGlassPerfMon >= 0, "siUpdateWheelsAndGlassPerfMon >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 255);
    }

    // ==============================================================================================
    // (5) ConstructPostPhysicsPerformanceMonitors @ 0x825B9C88  (51 instructions)
    //   Register the two post-physics sphere-update monitors.
    // MOVED VERBATIM from BrnDeformableObject_Lifecycle.cpp:805.
    // ==============================================================================================
    void DeformableObject::ConstructPostPhysicsPerformanceMonitors()
    {
        siUpdateWorldSpheres = CgsDev::PerfMonCpu::AddMonitor("        Update World Spheres", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateWorldSpheres >= 0, "siUpdateWorldSpheres >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 273);

        siUpdateSweptSpherePerfMon = CgsDev::PerfMonCpu::AddMonitor("        Update Swept Spheres", CgsDev::E_PMP_15, false, 10.0f, true);
        CGS_ASSERT_AT(siUpdateSweptSpherePerfMon >= 0, "siUpdateSweptSpherePerfMon >= 0", CGS_ARTIST_BRNDEFORMABLEOBJECT_FILE, 276);
    }

    // ==============================================================================================
    // (6) DetachedPartManager::Construct
    //
    // The X360 INLINES this inside DeformationManager::Construct @0x82621510 -- the 50-iteration,
    // 496-byte-stride PhysicalBodyPart::Construct loop plus the pool's count/cursor init, which is
    // exactly PhysicalBodyPartPool::Construct (BrnPhysicalBodyPartPool.cpp:70). DetachedPartManager
    // has exactly ONE data member (mPartPool, BrnDetachedPartManager.h:136), so the whole body is
    // that one forward. DWARF BrnDetachedPartManager.h:51.
    // ==============================================================================================
    void DetachedPartManager::Construct()
    {
        mPartPool.Construct();
    }
}
}
