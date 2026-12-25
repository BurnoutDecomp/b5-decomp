// =================================================================================================
// GameShared/Jobs/ContactGenerator/ContactGeneratorJob.cpp
//
// ⭐⭐⭐ THE DRAIN. Reconstructed from BURNOUT_X360_ARTIST.XEX (traction-line wave, 2026-08-11).
// The console's own path for this TU is baked into every assert here:
//   D:\P4\B5_MAIN\Burnout\MAIN\Code\GameShared\Jobs\ContactGenerator\ContactGeneratorJob.cpp
//
//   Execute                             @0x829267E0   (77)  :135
//   ExecuteLineWithTriangleListStream   @0x82921968  (589)  :1151 :1152  + ContactGeneratorJob.h:167
//   ExecuteSphereListWithTriangleList   @0x829226A8  (967)  :182 :233 :273 :313 :353   ⭐ walls leg 2
//   ExecuteSphereListWithTriangleListStream @0x829235C8 (100)  :381 :382
//   ExecuteSweptSphereListWithTriangleList  @0x829238E8 (1620) :497 :513 :539 :565 :591  ⭐ swept leg
//   ExecuteSweptSphereListWithTriangleListStream @0x82925238 (100)  :642 :643
//   ExecutePrimitiveListWithTriangleListStream @0x82926650 (100) :1104 :1105  ⭐ PROP stream
//   ExecutePrimitiveListWithTriangleList @0x82925908 (849) :1052 :1059 :1066 :1073 ⭐⭐ PROP
//                                                          NARROW PHASE (wave Q6, cluster pvt)
//   ExecuteBoxListWithTriangleList      @0x829218B8   (44)  :841   ⚠️ the CONSOLE'S OWN
//                                                          "Not implemented" arm (wave Q7, arms)
//   ExecutePrimitivePairList            @0x82925798   (92)  CgsPrimitivePairList.h:107
//                                                          ⭐⭐ the CAR-vs-CAR / body-part PAIR
//                                                          WALK (wave Q7, cluster arms)
//   LoadPrimitives                      @0x829210F0   (61)  :1405 :1406
//   LoadResultList                      @0x829211E8   (46)  :1552
//   AllocateMemory                      @0x829212A0   (54)  :1720
//   RestoreMemory                       @0x82921050   (39)  ContactGeneratorJob.h:167
//
// Declared in the header, bodied in the sibling partfile ContactGeneratorJob_wQ6_01.cpp
// (wave Q6, cluster gpi):  BuildGPInstance @0x829222A0 (258) · CollideGPInstances @0x829253C8
// (244). Both are called by ExecutePrimitiveListWithTriangleList AND by ExecutePrimitivePairList
// below -- the pair walk is the second (and, in the console, the FIRST-written) caller of each.
//
// Until this TU existed, the triangle cache filled with real Paradise City geometry every frame
// and NOTHING READ IT. This is the reader.
//
// ─── EVERY WORKER ARM IS REAL (2026-08-19, wave Q7) ──────────────────────────────────────────
// `Execute` is a 12-ENTRY jump table over the descriptor's type byte (0x8292681C `addi r11,r11,-5`
// then `cmplwi r11,0xB`, so entry i == type i+5, types 5..16). ELEVEN of those entries are worker
// arms; the remaining one, entry 10 == TYPE 15 (the ELEVENTH entry; entry 11 == type 16 is a real
// arm, ExecuteLineWithTriangleListStream), is the table's own default target -- the console has no
// type-15 job and routes it to the same "Unsupported collision job" assert as an out-of-range
// byte. As of this wave all ELEVEN arms have bodies. NINE are in this file (types 5, 6, 9, 10, 11,
// 12, 13, 14, 16); the other TWO -- ExecuteSphereListWithSphereList @0x829215B0 and its Stream
// twin @0x82923758 (types 7 and 8: the car-vs-car sphere narrow phase) -- are DECLARED in this
// TU's header and DEFINED in the sibling partfile ContactGeneratorJob_wQ7_01.cpp (wave Q7,
// cluster ss), split only because this file was owned by a concurrent session in the same wave.
// ⚠️ THAT PARTFILE MUST BE MOUNTED BESIDE THIS TU, exactly as ContactGeneratorJob_wQ6_01.cpp is:
// `cl /c` cannot see an unresolved external, so the compile gate stays green either way and the
// exe takes two LNK2019s instead. If cluster ss parked, the two declarations in the header have
// no definition anywhere and the conductor must restore a gate for that PAIR ONLY.
//
// ⚠️ "REAL" DOES NOT MEAN "DOES WORK" FOR ExecuteBoxListWithTriangleList. Those 44 instructions
// ARE an assert: the console ships `CGS_ASSERT(false, "Not implemented")` at :841 and there is
// no box-vs-triangle-list test anywhere in the X360 image. Landing it is landing the console's
// own refusal -- see its banner below. Nothing posts a type-9 descriptor either: `xrefs_to` on
// 0x829218B8 is ContactGeneratorJob::Execute and nothing else, and no `BaseCollisionGenerator::
// Run*` dispatcher writes 9 into the batch's +0x4CF job-type byte.
//
// ⚠️ THE `default:` ASSERT STAYS, AND IT IS NOW THE ONLY THING THIS SWITCH CAN REFUSE.
// `xrefs_to` on ContactGeneratorJob::Execute @0x829267E0 shows a SINGLE caller
// (ContactGeneratorEntry @0x82920F10) and every `BaseCollisionGenerator::Run*` dispatcher points
// its batches at that same entry, so a descriptor carrying types 0-4, 15, or anything above 16
// lands on "Unsupported collision job" (:135) -- the console's own tripwire for a corrupt or
// mis-typed batch.
//
// ─── THE ALGORITHM, AND WHERE IT CAME FROM ───────────────────────────────────────────────────
// ExecuteLineWithTriangleListStream inlines its whole intersection kernel -- `xrefs_from` on
// 0x82921968 lists only __savegprlr_14, Assert::PrintStringed, SimpleDataStreamConsumer::
// {Construct,AddResult,Destruct}, ContactGeneratorJob::AllocateMemory, DataStreamCommandReader::
// ReadCom and _blkmov. **There is no call into CgsGeometric at all.** In particular it does NOT
// run CgsGeometric::IntersectLinePolygonSoupNearestSingleSided @0x8283BC98: that function is a
// different algorithm (plane-crossing t + three scalar triple products, ONE Newton-Raphson step)
// on a different leg (PolygonSoupTesterJob::LineTestNearestSS / CollideLineAgainstPolySoupList-
// Nearest), and neither calls the other. Do not reuse one kernel for the other.
//
// What is inlined here is **Moller-Trumbore**, single-sided, unnormalised, SoA over four
// triangles per Triangle4 block, with `t` clamped to the segment [0,1].
//
// ─── PC LOWERING, STATED ONCE FOR THE WHOLE FILE ─────────────────────────────────────────────
// The console runs this as VMX128 with the four SIMD lanes holding FOUR DIFFERENT TRIANGLES and
// the line's components `vspltw`-broadcast. This tree's rw::math::vpu::Vector4 is a plain
// 16-byte {x,y,z,w} struct with no SIMD operations, and the established precedent for this exact
// family (CgsTriangle4.cpp, CgsPolygonSoupTests.cpp) is portable scalar float math. Everything
// below follows it, and that is also the safest possible answer to the standing "which lane?"
// hazard: once the console's SoA registers are written as `f32 v[4]`, a lane is an ARRAY INDEX
// and there is no swizzle left to get wrong.
// ⚠️ TWO PLACES WHERE THE ARITHMETIC IS NOT BIT-IDENTICAL TO THE CONSOLE, both flagged at the
// site: `vrsqrtefp` + 2 Newton-Raphson steps is lowered to `1/sqrt()`, and `vrefp` + 2
// Newton-Raphson steps is lowered to a divide. Both are MORE accurate than the console, both are
// the precedent CgsPolygonSoupTests.cpp already set, and neither changes an accept/reject
// decision except in the last couple of ulps.
// =================================================================================================

#include "GameShared/Jobs/ContactGenerator/ContactGeneratorJob.h"

#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/Geometric/Primitives/CgsSphere.h"          // Sphere (16B centre+radius)
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"      // SweptSphere (the swept arm)
#include "SDKs/EATech/rwcollision/volume_debug_access.h"                     // rw::collision::VEC_EPSILON (DWARF volume.h:37): ARTIST runs it first (0x82CD3B7C)
#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"       // Triangle4 (the SoA block)
#include "GameShared/GameClasses/Geometric/Intersection/CgsTriangleSphere.h" // the sphere contact kernel
#include "GameShared/GameClasses/Memory/DataStream/CgsSimpleDataStreamConsumer.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsBoxListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsCollisionJobDescription.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsLineWithTriangleListStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListStreamJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsPrimitivePairListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithSphereListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSphereListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsSweptSphereListWithTriangleListJobDesc.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairList.h"
#include "vendor/renderware/collision/GPInstance.hpp"   // GPInstance + g_aGPVolumeMethods
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"   // CgsGraphics::DefaultValues (0x82CD3B8C..3B98)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"                 // NULLResourcePtr (0x82CD3B9C)
#include "GameShared/GameClasses/Geometric/Primitives/CgsEllipsoid.h"               // CgsGeometric::KVF_MIN_DIST (0x82CD3BA0)
#include "SDKs/EATech/include/cmn/rw/collision/trianglequery.h"                    // rw::collision::RTINTSECEPSILON_VecFloat / RTINTSECEDGEEPS_VecFloat (DWARF trianglequery.h:80/:81): 0x82CD3BA4 / 0x82CD3BA8

#include <cmath>     // std::sqrt (the vrsqrtefp lowering) / std::fabs (the vandc sign clear)
#include <cstring>   // std::memcpy (reading a lane's raw bit pattern)
#include <cfloat>

// includes folded in from the ContactGeneratorJob_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"               // CgsGeometric::Box
#include "GameShared/GameClasses/Geometric/Primitives/CgsCapsule.h"           // CgsGeometric::Capsule
#include "GameShared/GameClasses/Geometric/Primitives/CgsCylinder.h"          // CgsGeometric::Cylinder
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSphereList.h"

// The six per-job-thread contexts. X360 base unk_831BBF80, stride 0x10300, bound 6 --
// all three read out of ContactGeneratorEntry @0x82920F10 (see ContactGenerator.cpp).
ContactGeneratorJob gaContactGeneratorJobs[KI_NUM_CONTACT_GENERATOR_JOBS];

using CgsSceneManager::CgsCollision::BoxListWithTriangleListJobDesc;
using CgsSceneManager::CgsCollision::CollisionJobDescription;
using CgsSceneManager::CgsCollision::CollisionResultList;
using CgsSceneManager::CgsCollision::LineWithTriangleListStreamJobDesc;
using CgsSceneManager::CgsCollision::PrimitiveListWithTriangleListJobDesc;
using CgsSceneManager::CgsCollision::PrimitiveListWithTriangleListStreamJobDesc;
using CgsSceneManager::CgsCollision::PrimitivePairList;
using CgsSceneManager::CgsCollision::PrimitivePairListJobDesc;
using CgsSceneManager::CgsCollision::PrimitiveTestResult;
using CgsSceneManager::CgsCollision::SphereListWithSphereListJobDesc;
using CgsSceneManager::CgsCollision::SphereListWithTriangleListJobDesc;
using CgsSceneManager::CgsCollision::SphereListWithTriangleListStreamJobDesc;
using CgsSceneManager::CgsCollision::SweptSphereListWithTriangleListJobDesc;
using CgsSceneManager::CgsCollision::SweptSphereListWithTriangleListStreamJobDesc;
using CgsSceneManager::CgsCollision::TriangleList;

#define CGS_ARTIST_CONTACT_JOB_FILE "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\ContactGenerator\\ContactGeneratorJob.cpp"   // ARTIST 0x82101940
#define CGS_ARTIST_CONTACT_JOB_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\jobs\\contactgenerator\\ContactGeneratorJob.h"

namespace
{
    // ---------------------------------------------------------------------------------------
    // ⚠️⚠️ THE TWO TOLERANCES ARE IDENTICALLY ZERO, AND THAT IS A MEASUREMENT, NOT A DEFAULT.
    //
    // The console loads two 16-byte constants once per triangle block:
    //   0x82921A08  lvx128 v17, r0, unk_8321D330      -- eps0, the minimum-determinant threshold
    //   0x82921A14  lvx128 v18, r0, unk_8321D310      -- eps1, the relative barycentric tolerance
    // Both are ZERO, discriminated three ways rather than asserted (re-run this wave, not
    // inherited from the decode wave that first found it):
    //   1. `x360rd.read(0x8321D310,16)` and `(0x8321D330,16)` both return 16 zero bytes.
    //   2. The whole surrounding 0x8321C000..0x8321F000 block is a zero-filled module-static
    //      region -- a word scan found 0 non-zero words in 3072.
    //   3. A full-text scan of ALL 30,084 X360 export JSONs for `8321D3[0-3]x` returns EXACTLY
    //      ONE file: 0x82921968.json -- this worker -- and it only ever `lvx128`s them.
    //      No writer exists among the exported functions.
    // ⇒ at runtime the acceptance test degenerates to the exact, tolerance-free form:
    //      det > 0 && u >= 0 && u <= det && v >= 0 && u+v <= det && tnum >= 0 && tnum <= det
    // in particular `det > 0` STRICTLY, with no minimum-determinant guard: an edge-on or
    // degenerate triangle is rejected by `det > 0` alone.
    //
    // ⚠️ RESIDUAL RISK, STATED: the X360 export set has holes, so a writer COULD live in one --
    // neighbours at 0x8321D340/0x8321D358/0x8321D36C are touched by nearby ContactGenerator
    // functions, so a module Construct in a hole is a live possibility. What is proved is that
    // the values are zero at load and that no EXPORTED function writes them. If a future wave
    // ever sees traction acting too permissive at grazing angles, this is the first place to
    // look -- which is why they are named constants with the console's addresses on them rather
    // than folded into the comparisons as literal 0.
    //
    // (The console permutes eps0 through two vperm controls and a vsldoi before comparing --
    // 0x82921A54 `vperm v11, v17, v17, v1`, 0x82921A5C `vperm v12, v17, v17, v7`, 0x82921A60
    // `vsldoi v20, v11, v12, 8` -- i.e. the comparison operand is a LANE MIX of eps0. Every
    // permutation of a vector whose four lanes are all zero is that same zero vector, so the
    // mix is unobservable here and is not reproduced. If eps0 ever turns out to be written with
    // four DIFFERENT lanes, the mix has to come back.)
    // ---------------------------------------------------------------------------------------
    // [aiwave 2026-09-03, lane P2b finding] NOT ZERO. unk_8321D330 / unk_8321D310 are .bss statics with
    // a dyn-init writer in an export hole (@0x82C71D50 / @0x82C71D78), seeded from flt_8200D5F0 == 1e-8
    // and flt_82004884 == 1e-5 (both read from image.bin). The VehicleManager player-stuck kernel
    // (BrnVehicleManager_PlayerStuck.cpp) is seeded @0x82C5B650/@0x82C5B678 from the SAME two floats
    // into its own twins 0x82FB9F10 (1e-8, the determinant floor) / 0x82FB9EF0 (1e-5, the barycentric
    // tolerance); the pairing here follows that read (higher address = determinant). With 0.0 every
    // near-parallel ray passed the determinant test. The lane-mix note above still holds (four equal lanes).
    // unk_8321D330 (0x82CD3BA4, splat of flt_8200D5F0 == 1e-8) is rw::collision::RTINTSECEPSILON_VecFloat and unk_8321D310
    // (0x82CD3BA8, flt_82004884 == 1e-5) is rw::collision::RTINTSECEDGEEPS_VecFloat, DWARF trianglequery.h:80 / :81
    // (the two statics ExecuteLineWithTriangleListStream @0x82921968 takes the addresses of at 0x82921B08 / 0x82921AFC).

    // flt_8210168C == 0x7F7FFFFF. Splatted into the per-line "nearest hit so far" array at
    // 0x82921B98..0x82921BCC before every command.
    const f32 KF_NO_HIT_DISTANCE = FLT_MAX; // ARTIST flt_8210168C: 0x7F7FFFFF

    // A Triangle4 lane's enable bit. Triangle4::mValidMasks (+0x90) is a four-lane bit mask,
    // ANDed into the hit mask at 0x82921F88 (`vand v12, v12, v6`). The producer side writes
    // 0xFFFFFFFF or 0x00000000 per lane (CgsPolygonSoupTests.cpp builds them exactly that way),
    // so a non-zero pattern means "this lane holds a real triangle".
    inline bool IsLaneEnabled(const rw::math::vpu::Mask4& lrMasks, s32 liLane)
    {
        u32 luBits = 0;
        std::memcpy(&luBits, &(&lrMasks.mV.x)[liLane], sizeof(u32));
        return luBits != 0u;
    }

    // Read a lane out of a Vector4 as a raw word. The surface tag travels through
    // Triangle4::mSurfaceTags (+0xA0) as a float register, is `vspltw`-broadcast by the
    // nearest-select, and is written to the result as the FIRST WORD of that broadcast
    // (0x829221E0 -- "all four lanes are equal, so take lane 0"). Reading it as a bit pattern
    // rather than a float is what keeps a tag whose encoding happens to be a NaN or a denormal
    // intact; the console never touches it with an FP operation either, only vsel and vspltw.
    template <typename TVector>
    inline u32 LaneBits(const TVector& lrV, s32 liLane)
    {
        u32 luBits = 0;
        std::memcpy(&luBits, &(&lrV.mV.x)[liLane], sizeof(u32));
        return luBits;
    }

    // ---------------------------------------------------------------------------------------
    // The pair-list header KIND that ExecutePrimitivePairList @0x82925798 requires of every
    // record it walks. The console compares the cached header's mu8HeaderType against the
    // literal 1 (0x82925820 `cmplwi cr6, r11, 1`) and its assert text spells the enumerator:
    //     "mCurrentHeader.mu8HeaderType == E_LIST_TYPE_PRIMATIVE_PAIR"
    //     ..\..\GameClasses\SceneManager\Collision\Primitives\CgsPrimitivePairList.h:107
    // ⚠️ NAMED HERE, NOT WHERE IT BELONGS. E_LIST_TYPE_* is a CgsPrimitivePairList.h enum in the
    // console (the same header the assert's file string names) and that file is NOT this
    // cluster's to edit; the value is a one-line file-local constant here and "add the
    // E_LIST_TYPE_* enum beside PrimitivePairList::EVolumeType, then use it here" is a reported
    // follow-up. The VALUE is measured, not assumed -- it is the `cmplwi` immediate.
    // ---------------------------------------------------------------------------------------
    const u8 KU8_LIST_TYPE_PRIMATIVE_PAIR = 1;
}

// -------------------------------------------------------------------------------------------
// ContactGeneratorJob::AllocateMemory @0x829212A0 (54)
//
// A bump pointer inside the job object -- the name says "Allocate" but nothing is allocated.
//   v5  = ~(align - 1)                                 ; 0x829212BC  not r30, r11
//   v7  = (size   + align - 1) & v5                    ; the aligned SIZE
//   v10 = (cursor + align - 1) & v5                    ; the aligned CURSOR
//   if (v10 + v7 >= 0x10000) assert "Trying to use too much memory"   ; :1720
//   cursor = v7 + v10
//   return this + 32 + v10
// ⚠️ The overflow test is `>=`, and it is evaluated BEFORE the cursor moves -- reproduce both or
// the tripwire fires one allocation late.
// -------------------------------------------------------------------------------------------
void* ContactGeneratorJob::AllocateMemory(s32 liNumBytes, s32 liAlignment)
{
    liNumBytes = (liNumBytes + liAlignment - 1) & ~(liAlignment - 1);
    if (((miAllocCursor + liAlignment - 1) & ~(liAlignment - 1)) + liNumBytes >= KI_ARENA_BYTES)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1720, "Trying to use too much memory");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1720, "Trying to use too much memory");
        CGS_JOB_ASSERT_BREAK();
    }

    miAllocCursor = (miAllocCursor + liAlignment - 1) & ~(liAlignment - 1);
    void* lpMemory = &maArena[miAllocCursor];
    miAllocCursor += liNumBytes;
    return lpMemory;
}

// -------------------------------------------------------------------------------------------
// ContactGeneratorJob::RestoreMemory @0x82921050 (39)
// Pop the bump cursor back to the open scope's restore point. The -1 sentinel means "no scope
// is open", and the console asserts on it (ContactGeneratorJob.h:167) rather than skipping.
// -------------------------------------------------------------------------------------------
void ContactGeneratorJob::RestoreMemory()
{
    if (!(miMemoryRestorePoint != -1))
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_H_FILE, 167, "miMemoryRestorePoint != -1");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_H_FILE, 167, "miMemoryRestorePoint != -1");
        CGS_JOB_ASSERT_BREAK();
    }

    miAllocCursor = miMemoryRestorePoint;
}

// -------------------------------------------------------------------------------------------
// ContactGeneratorJob::Execute @0x829267E0 (77)
//
//   a1[4]     = a2      -> mpJobDescription      ; 0x829267F8  stw r4, 0x10(r3)
//   a1[16544] = 0       -> miAllocCursor         ; 0x10280
//   a1[16545] = -1      -> miMemoryRestorePoint  ; 0x10284
//   switch (*(a2 + 255))                          ; 0x82926818  lbz r11, 0xFF(r4)
//     the console subtracts 5 and does a 12-entry `bctr` (0x8292681C / 0x8292683C), so the arms
//     are types 5..16 with 15 absent -- exactly the table below.
//   default: assert "Unsupported collision job"   ; :135
// -------------------------------------------------------------------------------------------
// The arms stand in ARTIST's order (0x82926870..0x829268C0). The three list arms take the description as their parameter.
void ContactGeneratorJob::Execute(void* lpvJobData)
{
    mpJobDescription = static_cast<const CollisionJobDescription*>(lpvJobData);
    miAllocCursor = 0;
    miMemoryRestorePoint = -1;

    switch (mpJobDescription->GetCollisionType())
    {
    case 5:
        ExecuteSphereListWithTriangleList(static_cast<const SphereListWithTriangleListJobDesc*>(mpJobDescription));
        break;
    case 6:
        ExecuteSphereListWithTriangleListStream();
        break;
    case 13:
        ExecuteSweptSphereListWithTriangleList(static_cast<const SweptSphereListWithTriangleListJobDesc*>(mpJobDescription));
        break;
    case 14:
        ExecuteSweptSphereListWithTriangleListStream();
        break;
    case 7:
        ExecuteSphereListWithSphereList(static_cast<const SphereListWithSphereListJobDesc*>(mpJobDescription));
        break;
    case 8:
        ExecuteSphereListWithSphereListStream();
        break;
    case 9:
        ExecuteBoxListWithTriangleList();
        break;
    case 11:
        ExecutePrimitiveListWithTriangleList(static_cast<const PrimitiveListWithTriangleListJobDesc*>(mpJobDescription));
        break;
    case 12:
        ExecutePrimitiveListWithTriangleListStream();
        break;
    case 10:
        ExecutePrimitivePairList();
        break;
    case CgsSceneManager::CgsCollision::E_COLLISIONJOB_LINE_WITH_TRIANGLE_LIST_STREAM:
        ExecuteLineWithTriangleListStream();
        break;
    default:
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 135, "Unsupported collision job");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 135, "Unsupported collision job");
        CGS_JOB_ASSERT_BREAK();
        break;
    }
}

// =============================================================================================
// ContactGeneratorJob::ExecuteLineWithTriangleListStream @0x82921968 (589)  ⭐⭐⭐ THE TRACTION
// LINE TEST -- the function that finally reads the triangle cache.
//
// SHAPE: drain the descriptor's command stream. Per 176-byte command: for each Triangle4 block
// (4 triangles, SoA) compute the four unit face normals once, then for each of the command's
// miNumLines segments run Moller-Trumbore against all four triangles and keep the nearest
// accepted hit. Then write one 192-byte result -- position, normal, surface tag and a hit flag
// per line -- and post it back at the command's own slot index.
//
//   0x82921988  lwz r28, 0x10(this)          -> mpJobDescription      (:1151 "No job description\n")
//   0x829219A8  lwz ...,  0x00(desc)         -> mpStreamProducer      (:1152 "No stream producer\n")
//   0x82921A38  SimpleDataStreamConsumer::Construct(&consumer, producer, 0, 0)
//   0x82921A64  AllocateMemory(256, 256)     -> the command scratch
//   0x82921A78  AllocateMemory(256, 256)     -> the result scratch
//   0x82921AB4  stw r11, 0(r25)              -> miMemoryRestorePoint = miAllocCursor
//   loop:       DataStreamCommandReader::ReadCom(&consumer.mReader, command, &index)
//   0x82922204  SimpleDataStreamConsumer::AddResult(&consumer, result, index)
//   0x82922274  stw r11, 0(r27)              -> RestoreMemory()
//
// ⚠️ BOTH SCRATCH RECORDS ARE A WHOLE 256-BYTE ARENA SLICE, as the console asks
// (`li r4, 0x100 / li r5, 0x100` twice) -- NOT sizeof(record). That is not slack: the producer's
// aligned result stride is (192 + 127) & ~127 == 256, and SimpleDataStreamConsumer::AddResult
// copies a WHOLE STRIDE out of this buffer. A 192-byte scratch would have AddResult read 64
// bytes past its end, every command.
//
// ⚠️ THE RESULT IS CLEARED FOR EVERY LINE BEFORE THE HIT TEST, MISS INCLUDED (0x82922144..
// 0x82922190). Skipping the clear would leave the previous command's answer in place and hand a
// stale road surface to AddTractionPoint -- a textbook silent-drop. Kept unconditional.
// =============================================================================================
void ContactGeneratorJob::ExecuteLineWithTriangleListStream()
{
    typedef LineWithTriangleListStreamJobDesc Desc;

    const Desc* lpDesc = static_cast<const Desc*>(mpJobDescription);

    if (lpDesc == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1151, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1151, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDesc->GetStreamProducer() == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1152, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1152, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
    }

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDesc->GetStreamProducer(), NULL, 0);

    Desc::StreamCommand* lpCommand =
        static_cast<Desc::StreamCommand*>(AllocateMemory(256, 256));
    Desc::StreamResult* lpResult =
        static_cast<Desc::StreamResult*>(AllocateMemory(256, 256));

    // 0x82921AA8..0x82921AB4: the scope opens AFTER both scratch slices are taken, so the
    // per-command restore returns to here and not to zero.
    miMemoryRestorePoint = miAllocCursor;

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        const s32 liNumBatches  = lpCommand->miNumTriangleBatches;    // command +0xA4 (BLOCKS of 4)
        const CgsGeometric::Triangle4* lpaTriangles = lpCommand->mpTriangles;

        // ⭐ PC SAFETY GATE -- NOT THE CONSOLE'S. The console indexes five-slot STACK arrays with
        // miNumLines and does not bound it; a corrupt command would smash its own frame. The
        // three shipped producers write 4 (AddRaceCarTractionLineTests @0x825E9640,
        // AddPlayerStuckInCollisionLineTests @0x825E9B28) and 5
        // (AddTrafficTractionLineTests @0x8261D580), so this can only fire on corruption -- but
        // an unbounded write into a fixed array on a live path is a memory bug whatever the
        // console does, and this project has retired seven of those.
        s32 liNumLines = lpCommand->miNumLines;                       // command +0xA8
        CGS_ASSERT(liNumLines <= Desc::KI_MAX_LINES_PER_COMMAND,
                   "traction command miNumLines exceeds the record's five slots");
        if (liNumLines > Desc::KI_MAX_LINES_PER_COMMAND)
        {
            liNumLines = Desc::KI_MAX_LINES_PER_COMMAND;
        }

        // ---- per-line running state (the console's four stack arrays, five slots each) ------
        // 0x82921B30 v87   : byte-per-line hit flag, cleared to 0
        // 0x82921B98 v99   : nearest `t` so far, splatted to FLT_MAX
        // 0x82921B48 v102/3: nearest normal, cleared to 0
        // 0x82921B70 v100/1: nearest surface tag, cleared to 0 (a whole vector on the console
        //                    because the cascade selects it with vsel; only lane 0 is ever read)
        u8      lau8Hit[Desc::KI_MAX_LINES_PER_COMMAND];
        f32     lafBestT[Desc::KI_MAX_LINES_PER_COMMAND];
        Vector4 laBestNormal[Desc::KI_MAX_LINES_PER_COMMAND];
        u32     lauBestTag[Desc::KI_MAX_LINES_PER_COMMAND];

        for (s32 liLine = 0; liLine < liNumLines; ++liLine)
        {
            lau8Hit[liLine]    = 0;
            lafBestT[liLine]   = KF_NO_HIT_DISTANCE;
            lauBestTag[liLine] = 0;
            laBestNormal[liLine].SetZero();
        }

        for (s32 liBatch = 0; liBatch < liNumBatches; ++liBatch)
        {
            const CgsGeometric::Triangle4& lrBlock = lpaTriangles[liBatch];

            // ---- the four unit face normals, once per block (0x82921CC4..0x82921DFC) --------
            // The console transposes the SoA rows into four AoS vertices first, then for each
            // triangle:
            //   a = P0 - P1 ; b = P0 - P2
            //   c = perm(a*perm(b,yzxw) - perm(a,yzxw)*b, yzxw)   == cross(a, b)
            //   N = c * rsqrt(dot4(c,c))                          vrsqrtefp + TWO NR steps
            // `perm ..., 0x63` was decoded from the raw instruction word (0x19834AD0 -> imm7
            // 0x63 == lanes (1,2,0,3) == yzxw), NOT from IDA's rendering, because IDA prints
            // VMX128 source registers 32 too high. cross(P0-P1, P0-P2) == cross(P1-P0, P2-P0)
            // == cross(e1, e2), i.e. the front face is the one with det > 0.
            //
            // ⚠️ PC LOWERING, FLAGGED: `vrsqrtefp` + 2 NR is a ~23-bit reciprocal square root;
            // `1/sqrt()` below is exact to the last ulp. Same precedent, same reason, and same
            // wording as CgsPolygonSoupTests.cpp:465.
            // ⚠️ The console's dot is `vmsum4fp128`, a FOUR-component dot. The w lane of `c` is
            // `a.w*b.y - a.y*b.w` with a.w == b.w == 0 (both are differences of vertices whose
            // w lane the transpose set to 1.0f), so it contributes nothing; the three-component
            // dot below is the same number.
            Vector4 laNormal[4];
            for (s32 liLane = 0; liLane < 4; ++liLane)
            {
                const f32 lfAx = (&lrBlock.mVertex0X.mV.x)[liLane] - (&lrBlock.mVertex1X.mV.x)[liLane];
                const f32 lfAy = (&lrBlock.mVertex0Y.mV.x)[liLane] - (&lrBlock.mVertex1Y.mV.x)[liLane];
                const f32 lfAz = (&lrBlock.mVertex0Z.mV.x)[liLane] - (&lrBlock.mVertex1Z.mV.x)[liLane];
                const f32 lfBx = (&lrBlock.mVertex0X.mV.x)[liLane] - (&lrBlock.mVertex2X.mV.x)[liLane];
                const f32 lfBy = (&lrBlock.mVertex0Y.mV.x)[liLane] - (&lrBlock.mVertex2Y.mV.x)[liLane];
                const f32 lfBz = (&lrBlock.mVertex0Z.mV.x)[liLane] - (&lrBlock.mVertex2Z.mV.x)[liLane];

                const f32 lfCx = (lfAy * lfBz) - (lfAz * lfBy);
                const f32 lfCy = (lfAz * lfBx) - (lfAx * lfBz);
                const f32 lfCz = (lfAx * lfBy) - (lfAy * lfBx);

                const f32 lfLenSq = (lfCx * lfCx) + (lfCy * lfCy) + (lfCz * lfCz);
                const f32 lfInvLen = 1.0f / std::sqrt(lfLenSq);   // vrsqrtefp + 2 NR

                laNormal[liLane].mV.x = lfCx * lfInvLen;
                laNormal[liLane].mV.y = lfCy * lfInvLen;
                laNormal[liLane].mV.z = lfCz * lfInvLen;
                laNormal[liLane].mV.w = 0.0f;
            }

            for (s32 liLine = 0; liLine < liNumLines; ++liLine)
            {
                const Vector4& lrStart = lpCommand->maLineStart[liLine];
                const Vector4& lrEnd   = lpCommand->maLineEnd[liLine];

                const f32 lfDx = lrEnd.mV.x - lrStart.mV.x;   // 0x82921E88  vsubfp v13, v13, v12
                const f32 lfDy = lrEnd.mV.y - lrStart.mV.y;
                const f32 lfDz = lrEnd.mV.z - lrStart.mV.z;

                // The console runs all four lanes then folds; here each lane is one iteration.
                // ⭐ The console's scalar early-out at 0x82921F8C (four vspltw + vcmpeqfp. +
                // mfocrf, "is any lane's mask non-zero") is a pure optimisation that changes no
                // result -- per-lane iteration subsumes it exactly.
                for (s32 liLane = 0; liLane < 4; ++liLane)
                {
                    const f32 lfP0x = (&lrBlock.mVertex0X.mV.x)[liLane];
                    const f32 lfP0y = (&lrBlock.mVertex0Y.mV.x)[liLane];
                    const f32 lfP0z = (&lrBlock.mVertex0Z.mV.x)[liLane];

                    // e1 = P1 - P0, e2 = P2 - P0  (0x82921E54..0x82921E90)
                    const f32 lfE1x = (&lrBlock.mVertex1X.mV.x)[liLane] - lfP0x;
                    const f32 lfE1y = (&lrBlock.mVertex1Y.mV.x)[liLane] - lfP0y;
                    const f32 lfE1z = (&lrBlock.mVertex1Z.mV.x)[liLane] - lfP0z;
                    const f32 lfE2x = (&lrBlock.mVertex2X.mV.x)[liLane] - lfP0x;
                    const f32 lfE2y = (&lrBlock.mVertex2Y.mV.x)[liLane] - lfP0y;
                    const f32 lfE2z = (&lrBlock.mVertex2Z.mV.x)[liLane] - lfP0z;

                    // P = cross(dir, e2)   (0x82921EA0..0x82921EC0)
                    const f32 lfPx = (lfE2z * lfDy) - (lfE2y * lfDz);
                    const f32 lfPy = (lfE2x * lfDz) - (lfE2z * lfDx);
                    const f32 lfPz = (lfE2y * lfDx) - (lfE2x * lfDy);

                    // T = lineStart - P0   (0x82921ED0..0x82921ED8)
                    const f32 lfTx = lrStart.mV.x - lfP0x;
                    const f32 lfTy = lrStart.mV.y - lfP0y;
                    const f32 lfTz = lrStart.mV.z - lfP0z;

                    // det = dot(e1, P)     (0x82921EDC / 0x82921EF0 / 0x82921F00)
                    const f32 lfDet = (lfE1x * lfPx) + (lfE1y * lfPy) + (lfE1z * lfPz);
                    // u   = dot(T,  P)     -- UNNORMALISED; the real barycentric is u/det
                    const f32 lfU   = (lfTx * lfPx) + (lfTy * lfPy) + (lfTz * lfPz);

                    // Q = cross(T, e1)     (0x82921EE0..0x82921F18)
                    const f32 lfQx = (lfTy * lfE1z) - (lfTz * lfE1y);
                    const f32 lfQy = (lfTz * lfE1x) - (lfTx * lfE1z);
                    const f32 lfQz = (lfTx * lfE1y) - (lfTy * lfE1x);

                    // v    = dot(Q, dir)   (0x82921F1C / F28 / F38)
                    const f32 lfV    = (lfQx * lfDx) + (lfQy * lfDy) + (lfQz * lfDz);
                    // tnum = dot(e2, Q)    (0x82921F20 / F2C / F58)
                    const f32 lfTNum = (lfE2x * lfQx) + (lfE2y * lfQy) + (lfE2z * lfQz);

                    // The acceptance test, in the console's own shape (0x82921F14..0x82921F88).
                    // `lo` and `hi` are written out rather than folded to 0/det so that the two
                    // tolerances above stay visible and substitutable.
                    //   lo = (-det) * eps1 ; hi = det - lo
                    // ⚠️ Every upper bound is `!(x > hi)`, NOT `x <= hi`. `vcmpgtfp` is false for
                    // a NaN and `vnot` turns that into true, so a NaN operand is ACCEPTED by the
                    // upper bounds and rejected by the lower ones -- writing `<=` would silently
                    // change NaN handling. Reproduced as shipped.
                    const f32 lfLo = (-lfDet) * rw::collision::RTINTSECEDGEEPS_VecFloat.GetFloat();
                    const f32 lfHi = lfDet - lfLo;

                    const bool lbAccept =
                        (lfDet > rw::collision::RTINTSECEPSILON_VecFloat.GetFloat())
                        && (lfU >= lfLo)    && !(lfU > lfHi)
                        && (lfV >= lfLo)    && !((lfU + lfV) > lfHi)
                        && (lfTNum >= lfLo) && !(lfTNum > lfHi)
                        && IsLaneEnabled(lrBlock.mValidMasks, liLane);

                    if (!lbAccept)
                    {
                        continue;
                    }

                    // ⚠️ THE LINE IS FLAGGED AS HIT HERE, BEFORE THE NEAREST-SELECT -- exactly
                    // where the console sets it (`v87[v41] = 1` at 0x82922038, inside the
                    // "any lane's mask is non-zero" block and ABOVE the vsel cascade). An
                    // accepted lane that then loses the distance race still counts as a hit.
                    lau8Hit[liLine] = 1;

                    // t = tnum / det  (0x8292200C vrefp + TWO NR steps + 0x82922054 vmulfp).
                    // ⚠️ PC LOWERING, FLAGGED: a divide, for the same reason and with the same
                    // precedent as the rsqrt above. `det > 0` is already established here, so
                    // the divisor cannot be zero on this path.
                    // ⚠️ `tnum <= det` above clamped t to 1: THE TRACTION LINE IS A SEGMENT,
                    // NOT A RAY. A wheel does not find ground beyond the end of its probe.
                    const f32 lfT = lfTNum / lfDet;

                    // The nearest-select (0x82922060..0x82922110). The console runs a strictly
                    // ordered lane 0 -> lane 3 cascade of `vsel`s whose predicate is
                    // `!(t[k] >= best) && mask[k]`.
                    // ⚠️ THE COMPARISON IS STRICT AND THE ORDER MATTERS: on an exact tie the
                    // LOWER LANE INDEX wins, i.e. the earlier triangle in the block. Iterating
                    // lanes 0..3 with `!(t >= best)` reproduces that exactly; `t < best` would
                    // too, but `!(>=)` also keeps the console's NaN behaviour.
                    if (!(lfT >= lafBestT[liLine]))
                    {
                        lafBestT[liLine]     = lfT;
                        laBestNormal[liLine] = laNormal[liLane];
                        lauBestTag[liLine]   = LaneBits(lrBlock.mSurfaceTags, liLane);
                    }
                }
            }
        }

        // ---- write-out (0x82922144..0x82922204) ---------------------------------------------
        for (s32 liLine = 0; liLine < liNumLines; ++liLine)
        {
            lpResult->maHitPosition[liLine].SetZero();
            lpResult->maHitNormal[liLine].SetZero();
            lpResult->mauSurfaceTag[liLine] = 0;
            lpResult->mabHit[liLine]        = lau8Hit[liLine];

            if (lau8Hit[liLine] != 0)
            {
                // ⭐ The hit POSITION is recomputed from start + dir*t rather than carried
                // through the search, which is why `t` is the only thing the nearest-select has
                // to keep (0x829221C8 vsubfp + 0x829221D4 vmaddfp). All four lanes, w included:
                // the console's vmaddfp is a full 16-byte operation and the command's w lane is
                // whatever the producer wrote.
                const Vector4& lrStart = lpCommand->maLineStart[liLine];
                const Vector4& lrEnd   = lpCommand->maLineEnd[liLine];
                const f32      lfT     = lafBestT[liLine];

                lpResult->maHitPosition[liLine].mV.x = ((lrEnd.mV.x - lrStart.mV.x) * lfT) + lrStart.mV.x;
                lpResult->maHitPosition[liLine].mV.y = ((lrEnd.mV.y - lrStart.mV.y) * lfT) + lrStart.mV.y;
                lpResult->maHitPosition[liLine].mV.z = ((lrEnd.mV.z - lrStart.mV.z) * lfT) + lrStart.mV.z;
                lpResult->maHitPosition[liLine].mV.w = ((lrEnd.mV.w - lrStart.mV.w) * lfT) + lrStart.mV.w;

                lpResult->maHitNormal[liLine]   = laBestNormal[liLine];
                lpResult->mauSurfaceTag[liLine] = lauBestTag[liLine];
            }
        }

        lConsumer.AddResult(lpResult, static_cast<s32>(luCommandIndex));

        RestoreMemory();
    }

    lConsumer.Destruct();
}

// =============================================================================================
// ⭐⭐⭐ THE SPHERE CONTACT ARMS (walls leg 2, 2026-08-14) -- the first code in this tree that
// PRODUCES world contacts. Chain: DoRaceCarWorldContactGeneration posts one 32-byte (host 48)
// command per live car per frame -> RunCollideSphereListWithTriangleListStream wires a batch at
// ContactGeneratorEntry with desc type 6 -> Execute case 6 -> the stream arm below -> per
// command the non-stream worker -> IntersectTriangle4Sphere_HackyBurnoutVersion per
// (Triangle4 batch x sensor sphere) -> one 80-byte PrimitiveTestResult per hit lane into the
// command's CollisionResultList. The list is harvested by EndVehicleContactGeneration ->
// AddContactResultsToQueue (REAL as of walls leg 3, 2026-08-14).
// =============================================================================================

// ---------------------------------------------------------------------------------------------
// ContactGeneratorJob::LoadPrimitives @0x829210F0 (61)
// The SPU build's "DMA the triangle list down" -- on X360 (and here) a plain header copy.
// Both asserts kept verbatim (:1405/:1406).
// ---------------------------------------------------------------------------------------------
void ContactGeneratorJob::LoadPrimitives(const TriangleList* lpSourceTriangleList,
                                         TriangleList*       lpDestinationTriangleList)
{
    if (lpSourceTriangleList == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1405, "lpSourceTriangleList != NULL");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1405, "lpSourceTriangleList != NULL");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDestinationTriangleList == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1406, "lpDestinationTriangleList != NULL");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1406, "lpDestinationTriangleList != NULL");
        CGS_JOB_ASSERT_BREAK();
    }

    *lpDestinationTriangleList = *lpSourceTriangleList;   // {base, count}, 2 dwords on console
}

// ---------------------------------------------------------------------------------------------
// ContactGeneratorJob::LoadResultList @0x829211E8 (46)
// Copy the 16-byte CollisionResultList header; assert the copied results pointer (:1552 --
// the console checks the DESTINATION after the first word lands, hence the message).
// ---------------------------------------------------------------------------------------------
void ContactGeneratorJob::LoadResultList(const CollisionResultList* lpSourceResultList,
                                         CollisionResultList*       lpDestinationResultList)
{
    *lpDestinationResultList = *lpSourceResultList;

    if (!(lpDestinationResultList->GetResultsMemory() != NULL))
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1552, "lpDestinationResultList->GetResultsMemory() != NULL");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1552, "lpDestinationResultList->GetResultsMemory() != NULL");
        CGS_JOB_ASSERT_BREAK();
    }
}

// ARTIST 0x829226A8.
void ContactGeneratorJob::ExecuteSphereListWithTriangleList(const SphereListWithTriangleListJobDesc* lpDesc)
{
    using CgsGeometric::Sphere;
    using CgsGeometric::Triangle4;

    CgsSceneManager::CgsCollision::SphereList lSphereList = lpDesc->GetSphereList();
    TriangleList lTriangleList;
    LoadPrimitives(&lpDesc->GetTriangleList(), &lTriangleList);
    CollisionResultList lResultsList;
    LoadResultList(lpDesc->mpResultsList, &lResultsList);
    VecFloat lPadding;
    lPadding = lpDesc->GetPadding();

    for (s32 liTriangle = 0; liTriangle < lTriangleList.miNumTriangles; ++liTriangle)
    {
        const Triangle4& lTriangles = lTriangleList.mpTriangles[liTriangle];
        for (s32 liSphere = 0; liSphere < lSphereList.miNumSpheres; ++liSphere)
        {
            if (lResultsList.GetNumResults() >= lResultsList.GetMaxNumResults())
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 182, "lResultsList.GetNumResults() < lResultsList.GetMaxNumResults()");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 182, "lResultsList.GetNumResults() < lResultsList.GetMaxNumResults()");
                CGS_JOB_ASSERT_BREAK();
            }

            PrimitiveTestResult lResult0;
            PrimitiveTestResult lResult1;
            PrimitiveTestResult lResult2;
            PrimitiveTestResult lResult3;
            const Sphere& lSphere = lSphereList.mpSpheres[liSphere];
            Triangle4::Mask4 lMask = CgsGeometric::IntersectTriangle4Sphere_HackyBurnoutVersion(
                lSphere, lTriangles, lPadding,
                lResult0.mPrimitive1Normal, lResult0.mPrimitive0Normal, lResult0.mPrimitive1Contact, lResult0.mPrimitive0Contact,
                lResult1.mPrimitive1Normal, lResult1.mPrimitive0Normal, lResult1.mPrimitive1Contact, lResult1.mPrimitive0Contact,
                lResult2.mPrimitive1Normal, lResult2.mPrimitive0Normal, lResult2.mPrimitive1Contact, lResult2.mPrimitive0Contact,
                lResult3.mPrimitive1Normal, lResult3.mPrimitive0Normal, lResult3.mPrimitive1Contact, lResult3.mPrimitive0Contact);

            // One word per lane, read back as integers.
            rw::math::vpu::detail::VectorIntrinsicUnion lSurfaceTags;
            lSurfaceTags.vector = lTriangles.mSurfaceTags.mV;

            if (lMask.GetX().GetBool())
            {
                lResult0.muPrimitive0Index = static_cast<u16>(liTriangle * 4);
                lResult0.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult0.muPrimitive0Tag = lSurfaceTags.scalarUInt[0];
                lResult0.muPrimitive1Tag = 0;
                lResultsList.AddResult(&lResult0);
                if (!lResult0.IsValid())
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangles.GetAOSTriangle(0, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpSpheres[liSphere].GetPosition() << lSphereList.mpSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 233, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 233, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetY().GetBool())
            {
                lResult1.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 1);
                lResult1.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult1.muPrimitive0Tag = lSurfaceTags.scalarUInt[1];
                lResult1.muPrimitive1Tag = 0;
                lResultsList.AddResult(&lResult1);
                if (!lResult1.IsValid())
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangles.GetAOSTriangle(1, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpSpheres[liSphere].GetPosition() << lSphereList.mpSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 273, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 273, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetZ().GetBool())
            {
                lResult2.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 2);
                lResult2.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult2.muPrimitive0Tag = lSurfaceTags.scalarUInt[2];
                lResult2.muPrimitive1Tag = 0;
                lResultsList.AddResult(&lResult2);
                if (!lResult2.IsValid())
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangles.GetAOSTriangle(2, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpSpheres[liSphere].GetPosition() << lSphereList.mpSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 313, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 313, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetW().GetBool())
            {
                lResult3.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 3);
                lResult3.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult3.muPrimitive0Tag = lSurfaceTags.scalarUInt[3];
                lResult3.muPrimitive1Tag = 0;
                lResultsList.AddResult(&lResult3);
                if (!lResult3.IsValid())
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangles.GetAOSTriangle(3, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpSpheres[liSphere].GetPosition() << lSphereList.mpSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 353, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 353, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }
        }
    }

    *lpDesc->GetResultsList() = lResultsList;
}

// =============================================================================================
// ContactGeneratorJob::ExecuteSphereListWithTriangleListStream @0x829235C8 (100)
// Drain the command stream; per command, run the non-stream worker on a stack-local
// descriptor. NO AddResult: the results travel through the command's own CollisionResultList
// (the poster carved it via PrepareNewPrimitiveTestResultsList).
//
//   0x829235E?  asserts :381 "No job description\n" / :382 "No stream producer\n"
//   Construct(consumer, producer, 0, 0); AllocateMemory(128, 128)   -- the command scratch;
//     128 is the producer's stride round (32+127)&~127 on the console AND (48+127)&~127
//     here -- the whole stride is read per command, same doctrine as the line worker's 256.
//   restore point opens AFTER the alloc; per ReadCom command:
//     SphereListWithTriangleListJobDesc::Prepare(local, &cmd->mSphereList, &cmd->mTriList,
//                                                cmd->mpResultList, cmd->mfPadding);
//     ExecuteSphereListWithTriangleList(&local); RestoreMemory();
//   Destruct.
// =============================================================================================
void ContactGeneratorJob::ExecuteSphereListWithTriangleListStream()
{
    typedef SphereListWithTriangleListStreamJobDesc Desc;

    const Desc* lpDesc = static_cast<const Desc*>(mpJobDescription);

    if (lpDesc == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 381, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 381, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDesc->GetStreamProducer() == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 382, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 382, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
    }

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDesc->GetStreamProducer(), NULL, 0);

    Desc::StreamCommand* lpCommand =
        static_cast<Desc::StreamCommand*>(AllocateMemory(128, 128));

    miMemoryRestorePoint = miAllocCursor;

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        SphereListWithTriangleListJobDesc lLocalDesc;
        lLocalDesc.Prepare(&lpCommand->mSphereList, &lpCommand->mTriList,
                           lpCommand->mpResultList, lpCommand->mfPadding);

        ExecuteSphereListWithTriangleList(&lLocalDesc);

        RestoreMemory();
    }

    lConsumer.Destruct();
}

// ARTIST 0x829238E8. It checks each result before it is stored and again after.
void ContactGeneratorJob::ExecuteSweptSphereListWithTriangleList(const SweptSphereListWithTriangleListJobDesc* lpDesc)
{
    using CgsGeometric::SweptSphere;
    using CgsGeometric::Triangle4;

    CgsSceneManager::CgsCollision::SweptSphereList lSphereList = lpDesc->GetSweptSphereList();
    TriangleList lTriangleList;
    LoadPrimitives(&lpDesc->GetTriangleList(), &lTriangleList);
    CollisionResultList lResultsList;
    LoadResultList(lpDesc->mpResultsList, &lResultsList);

    for (s32 liTriangle = 0; liTriangle < lTriangleList.miNumTriangles; ++liTriangle)
    {
        for (s32 liSphere = 0; liSphere < lSphereList.miNumSpheres; ++liSphere)
        {
            if (lResultsList.GetNumResults() >= lResultsList.GetMaxNumResults())
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 497, "lResultsList.GetNumResults() < lResultsList.GetMaxNumResults()");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 497, "lResultsList.GetNumResults() < lResultsList.GetMaxNumResults()");
                CGS_JOB_ASSERT_BREAK();
            }

            PrimitiveTestResult lResult0;
            PrimitiveTestResult lResult1;
            PrimitiveTestResult lResult2;
            PrimitiveTestResult lResult3;
            const SweptSphere& lSphere = lSphereList.mpaSweptSpheres[liSphere];
            Triangle4::Mask4 lMask = CgsGeometric::IntersectTriangle4SweptSphere(
                lSphere, lTriangleList.mpTriangles[liTriangle],
                lResult0.mPrimitive1Normal, lResult0.mPrimitive0Normal, lResult0.mPrimitive1Contact, lResult0.mPrimitive0Contact,
                lResult1.mPrimitive1Normal, lResult1.mPrimitive0Normal, lResult1.mPrimitive1Contact, lResult1.mPrimitive0Contact,
                lResult2.mPrimitive1Normal, lResult2.mPrimitive0Normal, lResult2.mPrimitive1Contact, lResult2.mPrimitive0Contact,
                lResult3.mPrimitive1Normal, lResult3.mPrimitive0Normal, lResult3.mPrimitive1Contact, lResult3.mPrimitive0Contact);

            // One word per lane, read back as integers.
            rw::math::vpu::detail::VectorIntrinsicUnion lSurfaceTags;
            lSurfaceTags.vector = lTriangleList.mpTriangles[liTriangle].mSurfaceTags.mV;

            if (lMask.GetX().GetBool())
            {
                if (!lResult0.IsValid())
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 513, "lResult0.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 513, "lResult0.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                }
                lResult0.muPrimitive0Index = static_cast<u16>(liTriangle * 4);
                lResult0.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult0.muPrimitive1Tag = 0;
                lResult0.muPrimitive0Tag = lSurfaceTags.scalarUInt[0];
                lResultsList.AddResult(&lResult0);
                if (!(IsValid(lResult0.mPrimitive0Normal) && IsValid(lResult0.mPrimitive1Normal) && !IsZero(lResult0.mPrimitive0Normal) && !IsZero(lResult0.mPrimitive1Normal)))
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangleList.mpTriangles[liTriangle].GetAOSTriangle(0, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpaSweptSpheres[liSphere].GetPosition() << lSphereList.mpaSweptSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Sphere direction and length" << lSphereList.mpaSweptSpheres[liSphere].GetDirection() << lSphereList.mpaSweptSpheres[liSphere].GetLength().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 533, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 533, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetY().GetBool())
            {
                if (!lResult1.IsValid())
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 539, "lResult1.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 539, "lResult1.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                }
                lResult1.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 1);
                lResult1.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult1.muPrimitive0Tag = lSurfaceTags.scalarUInt[1];
                lResult1.muPrimitive1Tag = 0;
                lResultsList.AddResult(&lResult1);
                // ARTIST tests lResult0 for zero in all four lanes (0x82924280, 0x8292483C and 0x82924DF8 read its two normals).
                if (!(IsValid(lResult1.mPrimitive0Normal) && IsValid(lResult1.mPrimitive1Normal) && !IsZero(lResult0.mPrimitive0Normal) && !IsZero(lResult0.mPrimitive1Normal)))
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangleList.mpTriangles[liTriangle].GetAOSTriangle(1, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpaSweptSpheres[liSphere].GetPosition() << lSphereList.mpaSweptSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Sphere direction and length" << lSphereList.mpaSweptSpheres[liSphere].GetDirection() << lSphereList.mpaSweptSpheres[liSphere].GetLength().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 559, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 559, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetZ().GetBool())
            {
                if (!lResult2.IsValid())
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 565, "lResult2.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 565, "lResult2.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                }
                lResult2.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 2);
                lResult2.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult2.muPrimitive1Tag = 0;
                lResult2.muPrimitive0Tag = lSurfaceTags.scalarUInt[2];
                lResultsList.AddResult(&lResult2);
                if (!(IsValid(lResult2.mPrimitive0Normal) && IsValid(lResult2.mPrimitive1Normal) && !IsZero(lResult0.mPrimitive0Normal) && !IsZero(lResult0.mPrimitive1Normal)))
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangleList.mpTriangles[liTriangle].GetAOSTriangle(2, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpaSweptSpheres[liSphere].GetPosition() << lSphereList.mpaSweptSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Sphere direction and length" << lSphereList.mpaSweptSpheres[liSphere].GetDirection() << lSphereList.mpaSweptSpheres[liSphere].GetLength().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 585, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 585, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }

            if (lMask.GetW().GetBool())
            {
                if (!lResult3.IsValid())
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 592, "lResult3.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 592, "lResult3.IsValid()");
                    CGS_JOB_ASSERT_BREAK();
                }
                lResult3.muPrimitive0Index = static_cast<u16>(liTriangle * 4 + 3);
                lResult3.muPrimitive1Index = static_cast<u16>(liSphere);
                lResult3.muPrimitive1Tag = 0;
                lResult3.muPrimitive0Tag = lSurfaceTags.scalarUInt[3];
                lResultsList.AddResult(&lResult3);
                if (!(IsValid(lResult3.mPrimitive0Normal) && IsValid(lResult3.mPrimitive1Normal) && !IsZero(lResult0.mPrimitive0Normal) && !IsZero(lResult0.mPrimitive1Normal)))
                {
                    Triangle4::AOSTriangle lTriangle;
                    lTriangleList.mpTriangles[liTriangle].GetAOSTriangle(3, &lTriangle);
                    CgsDev::StrStream lStrStream(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
                    lStrStream << "Invalid normal generated: \n"
                               << "Sphere size and normal: " << lSphereList.mpaSweptSpheres[liSphere].GetPosition() << lSphereList.mpaSweptSpheres[liSphere].GetRadius().GetFloat() << "\n"
                               << "Sphere direction and length" << lSphereList.mpaSweptSpheres[liSphere].GetDirection() << lSphereList.mpaSweptSpheres[liSphere].GetLength().GetFloat() << "\n"
                               << "Triangle points: " << lTriangle.mVertex0 << "\n" << lTriangle.mVertex1 << "\n" << lTriangle.mVertex2 << "\n";
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 612, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 612, lStrStream.GetBuffer());
                    CGS_JOB_ASSERT_BREAK();
                }
            }
        }
    }

    *lpDesc->GetResultsList() = lResultsList;
}

// ---------------------------------------------------------------------------------------------
// ContactGeneratorJob::ExecuteSweptSphereListWithTriangleListStream @0x82925238 (100)
//
// Instruction-for-instruction the sphere stream arm @0x829235C8 with three symbols changed:
// the assert line numbers (:642/:643 for :381/:382), the Prepare, and the worker. Same
// AllocateMemory(128,128) for the command scratch, same restore point AFTER the alloc, same
// absence of AddResult — the results travel in the command's own CollisionResultList.
//
//   0x82925338  AllocateMemory(128, 128)
//   0x82925358  stwx  -> miMemoryRestorePoint = miAllocCursor
//   0x82925370  addi r29, r31, 8         -> &cmd->mTriList
//   0x82925378  lfs  f1, 0x10(r31)       -> cmd->mfPadding
//   0x82925380  lwz  r6, 0x14(r31)       -> cmd->mpResultList
//   0x82925388  SweptSphereListWithTriangleListJobDesc::Prepare(local, &cmd->mSphereList, ...)
//   0x82925394  ExecuteSweptSphereListWithTriangleList(&local)
//   0x8292539C  RestoreMemory()
// ---------------------------------------------------------------------------------------------
void ContactGeneratorJob::ExecuteSweptSphereListWithTriangleListStream()
{
    typedef SweptSphereListWithTriangleListStreamJobDesc Desc;

    const Desc* lpDesc = static_cast<const Desc*>(mpJobDescription);

    if (lpDesc == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 642, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 642, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDesc->GetStreamProducer() == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 643, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 643, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
    }

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDesc->GetStreamProducer(), NULL, 0);

    Desc::StreamCommand* lpCommand =
        static_cast<Desc::StreamCommand*>(AllocateMemory(128, 128));

    miMemoryRestorePoint = miAllocCursor;

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        SweptSphereListWithTriangleListJobDesc lLocalDesc;
        lLocalDesc.Prepare(&lpCommand->mSphereList, &lpCommand->mTriList,
                           lpCommand->mpResultList, lpCommand->mfPadding);

        ExecuteSweptSphereListWithTriangleList(&lLocalDesc);

        RestoreMemory();
    }

    lConsumer.Destruct();
}

// =============================================================================================
// ⭐⭐⭐ THE PROP ARM — ContactGeneratorJob::ExecutePrimitiveListWithTriangleListStream
// @0x82926650 (100), landed 2026-08-19 (wave Q6, cluster pstream). This is the type-12 worker:
// the drain end of the stream BrnPhysics::Props::PropManager::BeginPropWorldContactGeneration
// creates and DoPart/DoPropInstanceWorldContactGeneration post into, i.e. the reason a smashed
// prop's parts can collide with the world at all instead of free-falling.
//
// Grounding: the RAW `assembly` array of
// .ida-exports/BURNOUT_X360_ARTIST.XEX/0x82926650.json (100 lines, matching
// (0x829267E0-0x82926650)/4). Hex-Rays pseudocode not consulted.
//
// SHAPE — instruction-for-instruction the sphere/swept stream arms with four symbols changed
// (the two assert line numbers, the Prepare, the worker):
//   0x82926668  lwz r28, 0x10(this)      -> mpJobDescription   assert :1104 "No job description\n"
//   0x829266CC  lwz r11, 0(r28)          -> mpStreamProducer   assert :1105 "No stream producer\n"
//               (0x450 == 1104, 0x451 == 1105 -- the `li r5` immediates)
//   0x82926740  SimpleDataStreamConsumer::Construct(&consumer, producer, 0, 0)
//   0x82926750  AllocateMemory(0x80, 0x80)                  -> the command scratch
//   0x82926778  stwx  -> miMemoryRestorePoint = miAllocCursor  (AFTER the alloc, as the twins do)
//   loop:       DataStreamCommandReader::ReadCom(&consumer.mReader, command, &index)
//   0x82926788  addi r29, r31, 0xC       -> &cmd->mTriangleList      (command +0x0C)
//   0x82926790  lbz  r7,  0x18(r31)      -> cmd->mbUseOptimisedBoxTests
//   0x82926794  mr   r4,  r31            -> &cmd->mPairList          (command +0x00)
//   0x82926798  lwz  r6,  0x14(r31)      -> cmd->mpResultsList       (command +0x14)
//   0x829267A0  PrimitiveListWithTriangleListJobDesc::Prepare(local, pairList, triList,
//                                                             resultList, flag)
//   0x829267AC  ExecutePrimitiveListWithTriangleList(&local)   (r4 == the local descriptor)
//   0x829267B4  RestoreMemory()
//   0x829267D4  SimpleDataStreamConsumer::Destruct()
//
// ⚠️ THOSE FOUR COMMAND OFFSETS ARE THE CONSUMER-SIDE PROOF of the StreamCommand layout that
// CgsPrimitiveListWithTriangleListStreamJobDesc.h models from the poster side. Both directions
// agree, which is why that header's member order is a measurement and not a reading of the DWARF
// alone.
//
// ⚠️ 128 IS THE PRODUCER'S ALIGNED STRIDE, NOT sizeof(StreamCommand). The console asks for a
// whole 128-byte arena slice (`li r4, 0x80 / li r5, 0x80`) because the poster's stride round is
// (32 + 127) & ~127 == 128 on the console AND (48 + 127) & ~127 == 128 here, and ReadCom copies a
// WHOLE STRIDE into this buffer. A sizeof-sized scratch would be read past its end every command
// -- the same doctrine the sphere arm's banner states for its own 128 and the line arm's for 256.
//
// ⭐ THE RESIDUAL THIS BANNER USED TO CARRY IS CLOSED (2026-08-19, wave Q6 cluster pvt): what
// this arm delegates to -- ExecutePrimitiveListWithTriangleList @0x82925908 (849) -- is a REAL
// BODY immediately below, no longer a named gate. Its measured closure (xrefs_from on
// 0x82925908): ContactGeneratorJob::{LoadPrimitives, LoadResultList, BuildGPInstance
// @0x829222A0, CollideGPInstances @0x829253C8}, PrimitivePairList::Itterator::{Prepare
// @0x82812128, GetPrimativeA @0x828121D8, MoveToNextHeader @0x82812210} and
// CgsGeometric::Triangle4::GetAOSTriangle. Everything there is real except the two workers
// BuildGPInstance / CollideGPInstances, which are DECLARED in this TU's header and DEFINED in
// the sibling partfile ContactGeneratorJob_wQ6_01.cpp (wave Q6, cluster gpi) -- that partfile
// must be mounted beside this one or the exe takes two LNK2019s.
// =============================================================================================
void ContactGeneratorJob::ExecutePrimitiveListWithTriangleListStream()
{
    typedef PrimitiveListWithTriangleListStreamJobDesc Desc;

    const Desc* lpDesc = static_cast<const Desc*>(mpJobDescription);

    if (lpDesc == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1104, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1104, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDesc->GetDataStreamProducer() == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1105, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1105, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
    }

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDesc->GetDataStreamProducer(), NULL, 0);

    Desc::StreamCommand* lpCommand =
        static_cast<Desc::StreamCommand*>(AllocateMemory(128, 128));

    miMemoryRestorePoint = miAllocCursor;

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        PrimitiveListWithTriangleListJobDesc lLocalDesc;
        lLocalDesc.Prepare(&lpCommand->mPairList, &lpCommand->mTriangleList,
                           lpCommand->mpResultsList, lpCommand->mbUseOptimisedBoxTests);

        ExecutePrimitiveListWithTriangleList(&lLocalDesc);

        RestoreMemory();
    }

    lConsumer.Destruct();
}

// ARTIST 0x82925908.
void ContactGeneratorJob::ExecutePrimitiveListWithTriangleList(const PrimitiveListWithTriangleListJobDesc* lpDesc)
{
    using CgsGeometric::Triangle4;
    using rw::collision::GPInstance;
    using rw::collision::GPTriangle;

    PrimitivePairList lPrimitiveList = lpDesc->GetPrimativePairList();
    TriangleList lTriangleList;
    LoadPrimitives(&lpDesc->GetTriangleList(), &lTriangleList);
    CollisionResultList lResultsList;
    LoadResultList(lpDesc->mpResultsList, &lResultsList);

    // Counts the collisions over the whole job: it goes into every result as its test index.
    u16 lu16TestIndex = 0;
    u16 lu16NumTriangles = static_cast<u16>(lTriangleList.miNumTriangles);
    for (u16 lu16Triangle = 0; lu16Triangle < lu16NumTriangles; ++lu16Triangle)
    {
        const Triangle4& lTriangles = lTriangleList.mpTriangles[lu16Triangle];
        Triangle4::AOSTriangle lTriangle0;
        Triangle4::AOSTriangle lTriangle1;
        Triangle4::AOSTriangle lTriangle2;
        Triangle4::AOSTriangle lTriangle3;
        lTriangles.GetAOSTriangle(0, &lTriangle0);
        lTriangles.GetAOSTriangle(1, &lTriangle1);
        lTriangles.GetAOSTriangle(2, &lTriangle2);
        lTriangles.GetAOSTriangle(3, &lTriangle3);

        GPTriangle lGPTriangle0;
        GPTriangle lGPTriangle1;
        GPTriangle lGPTriangle2;
        GPTriangle lGPTriangle3;
        lGPTriangle0.Initialize(lTriangle0.mVertex0, lTriangle0.mVertex1, lTriangle0.mVertex2, 0.0f, 0,
                                lTriangle0.mfEdgeCosine0, lTriangle0.mfEdgeCosine1, lTriangle0.mfEdgeCosine2, 0,
                                GPInstance::FLAG_TRIANGLEDEFAULT | GPInstance::FLAG_TRIANGLEONESIDED, lTriangle0.mNormal);
        lGPTriangle1.Initialize(lTriangle1.mVertex0, lTriangle1.mVertex1, lTriangle1.mVertex2, 0.0f, 0,
                                lTriangle1.mfEdgeCosine0, lTriangle1.mfEdgeCosine1, lTriangle1.mfEdgeCosine2, 0,
                                GPInstance::FLAG_TRIANGLEDEFAULT | GPInstance::FLAG_TRIANGLEONESIDED, lTriangle1.mNormal);
        lGPTriangle2.Initialize(lTriangle2.mVertex0, lTriangle2.mVertex1, lTriangle2.mVertex2, 0.0f, 0,
                                lTriangle2.mfEdgeCosine0, lTriangle2.mfEdgeCosine1, lTriangle2.mfEdgeCosine2, 0,
                                GPInstance::FLAG_TRIANGLEDEFAULT | GPInstance::FLAG_TRIANGLEONESIDED, lTriangle2.mNormal);
        lGPTriangle3.Initialize(lTriangle3.mVertex0, lTriangle3.mVertex1, lTriangle3.mVertex2, 0.0f, 0,
                                lTriangle3.mfEdgeCosine0, lTriangle3.mfEdgeCosine1, lTriangle3.mfEdgeCosine2, 0,
                                GPInstance::FLAG_TRIANGLEDEFAULT | GPInstance::FLAG_TRIANGLEONESIDED, lTriangle3.mNormal);

        PrimitivePairList::Itterator lIterator;
        lIterator.Prepare(&lPrimitiveList);
        do
        {
            PrimitivePairList::EVolumeType leType = lIterator.GetTypeA();
            u16 lu16Tag = lIterator.GetPrimitiveTagA();
            GPInstance lGPInstance;
            BuildGPInstance(leType, lIterator.GetPrimativeA(), &lGPInstance, lu16Tag);

            if (lTriangles.mValidMasks.GetX().GetBool())
            {
                if (!(Abs(MagnitudeSquared(lGPTriangle0.Normal()) - rw::math::vpu::GetVecFloat_One()) < 0.1f))
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1052, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle0.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1052, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle0.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                }
                CollideGPInstances(&lGPInstance, &lGPTriangle0, lIterator.GetPadding(), lIterator.GetCurrentTestIndex(), lu16Triangle * 4,
                                   lu16TestIndex, &lResultsList);
                ++lu16TestIndex;
            }

            if (lTriangles.mValidMasks.GetY().GetBool())
            {
                if (!(Abs(MagnitudeSquared(lGPTriangle1.Normal()) - rw::math::vpu::GetVecFloat_One()) < 0.1f))
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1059, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle1.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1059, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle1.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                }
                CollideGPInstances(&lGPInstance, &lGPTriangle1, lIterator.GetPadding(), lIterator.GetCurrentTestIndex(), lu16Triangle * 4 + 1,
                                   lu16TestIndex, &lResultsList);
                ++lu16TestIndex;
            }

            if (lTriangles.mValidMasks.GetZ().GetBool())
            {
                if (!(Abs(MagnitudeSquared(lGPTriangle2.Normal()) - rw::math::vpu::GetVecFloat_One()) < 0.1f))
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1066, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle2.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1066, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle2.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                }
                CollideGPInstances(&lGPInstance, &lGPTriangle2, lIterator.GetPadding(), lIterator.GetCurrentTestIndex(), lu16Triangle * 4 + 2,
                                   lu16TestIndex, &lResultsList);
                ++lu16TestIndex;
            }

            if (lTriangles.mValidMasks.GetW().GetBool())
            {
                if (!(Abs(MagnitudeSquared(lGPTriangle3.Normal()) - rw::math::vpu::GetVecFloat_One()) < 0.1f))
                {
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1073, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle3.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1073, "RwMathVPU::Abs(RwMathVPU::MagnitudeSquared(lGPTriangle3.Normal()) - RwMathVPU::GetVecFloat_One()) < 0.1f");
                    CGS_JOB_ASSERT_BREAK();
                }
                CollideGPInstances(&lGPInstance, &lGPTriangle3, lIterator.GetPadding(), lIterator.GetCurrentTestIndex(), lu16Triangle * 4 + 3,
                                   lu16TestIndex, &lResultsList);
                ++lu16TestIndex;
            }
        }
        while (lIterator.MoveToNextHeader());
    }

    *lpDesc->GetResultsList() = lResultsList;
}

// =============================================================================================
// ContactGeneratorJob::ExecuteBoxListWithTriangleList @0x829218B8 (44)   ⚠️ THE CONSOLE'S OWN
// "NOT IMPLEMENTED" ARM. Wave Q7, cluster arms (2026-08-19).
//
// GROUNDING: the RAW `assembly` array of .ida-exports/BURNOUT_X360_ARTIST.XEX/0x829218B8.json
// (44 lines == (0x82921964-0x829218B8)/4 + 1). All three of its `xrefs_from` are accounted for
// below: LoadPrimitives @0x829210F0, LoadResultList @0x829211E8, Assert::PrintStringed.
//
// THIS ARM DOES NO COLLISION WORK ON THE CONSOLE EITHER, and that is the finding, not a park:
//   0x829218D4  lwz  r30, 0x10(r31)          -> mpJobDescription
//   0x829218D8  addi r4,  r30, 8             -> &desc->mTriangleList   (the derived payload's
//                                               second member; see the type note below)
//   0x829218DC  bl   LoadPrimitives          (r5 = a stack local, never read again)
//   0x829218E8  lwz  r4,  0xF0(r30)          -> desc->mpResultsList    (the SHARED base seat)
//   0x829218EC  bl   LoadResultList          (r5 = the SAME stack local -- the compiler
//                                             coalesced two dead locals onto one slot)
//   0x829218F0..0x8292194C  CGS_ASSERT(false, "Not implemented")       ContactGeneratorJob.cpp:841
//   0x82921964  blr
// and nothing else -- no triangle loop, no kernel, no result written. There is no box-vs-
// triangle-list narrow phase anywhere in the X360 image to reconstruct.
//
// ⚠️ ONE SOURCE-LEVEL CGS_ASSERT, TWO PrintStringed CALLS. The X360 build emits the assert body
// twice at the same line number (0x82921910 and 0x82921938, both `li r5, 0x349` == 841). That is
// this compiler's fixed expansion of one assert and NOT two asserts: the same doubling appears
// in LoadPrimitives @0x829210F0, whose two DISTINCT asserts (:1405 and :1406) each emit the pair.
// So this is one `CGS_ASSERT(false, "Not implemented")`, matching the tree's existing precedent
// for console "not implemented" defaults (CgsDevice.cpp:58 and its siblings).
//
// ⭐ THE ARM IS NOW STORE FOR STORE (wave Q7, fixer round 1). It shipped one wave with the
// `LoadPrimitives(&desc->mTriangleList, &local)` call at 0x829218DC dropped, because that call
// needs the DERIVED descriptor type and that type had no home in this tree. The home now exists:
// JobDescription/CgsBoxListWithTriangleListJobDesc.h, transcribed from the DecFIGS DWARF
// (h:58 `struct BoxListWithTriangleListJobDesc : public CollisionJobDescription`, h:95-98
// `Data { BoxList mBoxList; TriangleList mTriangleList; }`, h:37-40 `struct BoxList {
// CgsGeometric::Box* mpaBoxes; int32_t miNumBoxes; }`), which puts mTriangleList at the payload's
// +0x08 and INDEPENDENTLY confirms the `addi r4, r30, 8` above. It is a pure-declaration header:
// no new TU, no mount line, and its two accessors are inline, so this TU gains no new external.
// WHAT THE RESTORED CALL DOES: nothing observable, which is why dropping it was inert rather than
// wrong. LoadPrimitives' whole body is two asserts plus `*dst = *src`; here the source is an
// interior address of a live object (never NULL) and the destination is a stack local (never
// NULL), so neither assert can fire and the copy's destination is dead -- the compiler in fact
// coalesced it onto the SAME stack slot the result-list copy uses. It is landed anyway because
// the arm is a 44-instruction refusal and a refusal is worth having exactly, not approximately.
// =============================================================================================
void ContactGeneratorJob::ExecuteBoxListWithTriangleList()
{
    // 0x829218D4 `lwz r30, 0x10(r31)` -- the descriptor, then its DERIVED type for the payload.
    const BoxListWithTriangleListJobDesc* lpDesc =
        static_cast<const BoxListWithTriangleListJobDesc*>(mpJobDescription);

    // 0x829218D8/0x829218DC `addi r4, r30, 8 ; bl LoadPrimitives` -- the triangle list copied
    // into a stack local the console never reads again (the compiler coalesced it with the
    // result-list local below onto one slot).
    TriangleList lTriangleList;
    LoadPrimitives(&lpDesc->GetTriangleList(), &lTriangleList);

    // 0x829218E8 `lwz r4, 0xF0(r30)` -- the results list, reached through the SHARED base seat
    // (CollisionJobDescription::mpResultsList). The copy's destination is dead too;
    // LoadResultList's :1552 assert is its whole effect.
    CollisionResultList lResultsList;
    LoadResultList(lpDesc->GetResultsList(), &lResultsList);

    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 841, "Not implemented");
    CGS_JOB_ASSERT_BREAK();
    CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 841, "Not implemented");
    CGS_JOB_ASSERT_BREAK();
}

// =============================================================================================
// ⭐⭐ ContactGeneratorJob::ExecutePrimitivePairList @0x82925798 (92)
// THE PRIMITIVE-PAIR WALK -- job type 10. Wave Q7, cluster arms (2026-08-19).
//
// GROUNDING: the RAW `assembly` array of .ida-exports/BURNOUT_X360_ARTIST.XEX/0x82925798.json
// (92 lines == (0x82925904-0x82925798)/4 + 1). Every one of its `xrefs_from` is accounted for
// below: LoadResultList, PrimitivePairList::Itterator::{Prepare @0x82812128, GetPrimativeA
// @0x828121D8, GetPrimativeB @0x828121E8, MoveToNextHeader @0x82812210}, BuildGPInstance
// @0x829222A0, CollideGPInstances @0x829253C8, Assert::PrintStringed.
//
// ─── WHAT THE PAIR-LIST FAMILY ACTUALLY IS -- MEASURED, BECAUSE AN EARLIER NOTE GOT IT WRONG ──
// A stale note in this campaign called this arm "prop-vs-prop". IT IS NOT. Measured from
// `xrefs_to`, this wave, on the two builder entry points that CREATE primitive pairs:
//   PrimitivePairListBuilder::AddPrimitivePair @0x82814708 <- exactly three callers:
//       DeformationManager::AddRaceCarBodyPartPair  @0x82605928
//       DeformationManager::AddHingedBodyPartPairs  @0x82605A98
//       VehicleManager::DoCarCarContactGeneration   @0x8261BB38
//   sub_828149F8 (the second AddPrimitivePair* overload, same AllocateMemory/sub_82814480
//       closure) <- exactly one caller: DeformationManager::AddRaceCarWheelPair @0x82605BE8
// and all four of THOSE are called from one place: VehicleManager::StartVehicleContactGeneration
// @0x8262AEE8. On the consumer side, `xrefs_to` on the synchronous dispatcher
// BaseCollisionGenerator::CollidePrimitivePairList @0x82814138 (the only thing that prepares a
// type-10 descriptor, via PrimitivePairListJobDesc::Prepare @0x82810478) is likewise exactly
// two: VehicleManager::StartVehicleContactGeneration @0x8262AEE8 and StartPartContactGeneration
// @0x8262C220.
// ⇒ THE PAIR-LIST FAMILY IS THE CAR SIDE: car-vs-car, plus the deformable body-part and
//   detached-wheel pairs of the SAME cars. NO PROP FUNCTION APPEARS ANYWHERE IN IT -- not a
//   producer, not a consumer, not a caller of a caller. A prop or a broken-off prop part
//   collides with the WORLD through the type-11/12 primitive-list-vs-TRIANGLE-list arms above
//   (PropManager::Do{Part,PropInstance}WorldContactGeneration -> PrimitivePairListBuilder::
//   AddPrimitive -- the SINGLE-primitive entry, not AddPrimitivePair -- ->
//   AddPrimitiveListWithTriangleListToStream), and with cars through the car side's own
//   contact generation. No prop-vs-prop producer exists in the image; if one is ever found,
//   this paragraph is the thing to correct.
//
// SHAPE (every citation is an address in that listing):
//   0x829257B0..0x829257C4  the descriptor's PrimitivePairList copied word for word (3 console
//                           dwords) into a local -- BEFORE the result list is loaded
//   0x829257C8/CC           LoadResultList(desc->mpResultsList, &lResultsList)   (r4 = desc+0xF0)
//   0x829257D8              PrimitivePairList::Itterator::Prepare(&lIterator, &lPairList)
//   per pair record (a DO-WHILE: the body runs before MoveToNextHeader decides):
//     0x829257F0  the cached header's A type byte (+0x00) -> Itterator::GetTypeA()
//     0x829257F4  the cached header's A tag halfword (+0x0C) -> Itterator::GetPrimitiveTagA()
//     0x829257FC  Itterator::GetPrimativeA()
//     0x82925814  BuildGPInstance(typeA, primA, &lGPInstanceA, tagA)      (dest r1+var_100)
//     0x8292581C  the cached header's B tag halfword (+0x0E) -> GetPrimitiveTagB()
//     0x82925818/20  assert mCurrentHeader.mu8HeaderType == 1        (CgsPrimitivePairList.h:107)
//     0x8292587C  the cached header's B type byte (+0x01) -> Itterator::GetTypeB()
//     0x82925884  Itterator::GetPrimativeB()
//     0x8292589C  BuildGPInstance(typeB, primB, &lGPInstanceB, tagB)      (dest r1+var_1C0)
//     0x829258A8  lfs f1, iterator+0x08                 -> Itterator::GetPadding()
//     0x829258A0  lhz r9,  iterator+0x14                -> Itterator::GetCurrentTestIndex()
//     0x829258C0  CollideGPInstances(&A, &B, padding, idx, idx+1, idx, &lResultsList)
//   0x829258C8  } while (Itterator::MoveToNextHeader())
//   0x829258D8..0x829258FC  the 16-byte CollisionResultList header written back through
//                           desc->mpResultsList -- this is what publishes mu16NumResults.
//
// ⚠️ ONE HALFWORD FEEDS ALL THREE INDEX ARGUMENTS. `lhz r9` is copied to r7, `addi r8, r7, 1`
// makes the second, and r9 itself is still live as the third at the call: the result record gets
// muPrimitive0Index = testIndex, muPrimitive1Index = testIndex + 1, mu16TestIndex = testIndex.
// That is NOT the type-11 worker's convention (there, primitive1 is the triangle lane) and it is
// not a transcription slip -- the pair walk has no lanes to number, so the console numbers the
// two sides of the pair off the record's own index. Reproduced exactly.
//
// ⚠️ r6 IS SKIPPED AT THE CollideGPInstances CALL. f1 carries the third argument (the pair
// record's mfPadding): a PPC float parameter consumes its GPR slot without using it (AGENTS
// gotcha 3). Same trap, same call, same answer as the type-11 worker's four call sites.
//
// ⚠️ A DO-WHILE, NOT A WHILE, AND THAT IS THE CONSOLE'S SHAPE. The loop top loc_829257EC is
// reached by FALLTHROUGH from Prepare (0x829257D8), and Itterator::Prepare @0x82812128 has NO
// empty-list guard -- it caches the blob's first 16 bytes and asserts their checksum whatever
// mu16NumTests says. An EMPTY pair list therefore still runs this body once with a zeroed
// header, and BuildGPInstance then takes its default "false" assert arm (:1699). Do not invent a
// `GetNumTests() != 0` guard to quiet it: the tripwire is the console's own, and silencing it
// would hide an empty pair list, which is the exact failure mode this leg has.
//
// ⚠️ THE RESULT RECORDS ARE NOT WRITTEN HERE. CollideGPInstances appends each 80-byte
// PrimitiveTestResult into the list itself, which is why this arm keeps no local result count --
// same as the type-11 worker, and deliberately unlike the sphere/swept workers.
//
// ⚠️ THE ASSERT AT CgsPrimitivePairList.h:107 IS LANDED AT THE CALL SITE, NOT IN ITS HOME. The
// console fires it from an INLINED accessor of that header (its file string is that header, and
// it sits between the A-side BuildGPInstance and the B-side type read) -- so it is either
// GetTypeB() or GetPrimitiveTagB(); the asm does not discriminate between them, because the
// compiler hoisted the tag load above the branch. It is written out here, in the console's
// firing position, rather than guessed into one of the two accessors in a header this cluster
// does not own. FOLLOW-UP: move it into whichever accessor a future DWARF/source witness names.
// =============================================================================================
void ContactGeneratorJob::ExecutePrimitivePairList()
{
    using rw::collision::GPInstance;

    const PrimitivePairListJobDesc* lpDesc =
        static_cast<const PrimitivePairListJobDesc*>(mpJobDescription);

    // 0x829257B0..0x829257C4 -- the three console dwords of the descriptor's pair list, copied
    // to a local. The Itterator is prepared against THIS copy, exactly as the type-11 worker
    // does with its own.
    const PrimitivePairList lPairList = lpDesc->GetPrimativePairList();

    CollisionResultList lResultsList;
    LoadResultList(lpDesc->mpResultsList, &lResultsList);

    PrimitivePairList::Itterator lIterator;
    lIterator.Prepare(&lPairList);

    do
    {
        // The A side, in the console's read order: both cached-header fields first, then the
        // packed-data pointer (0x829257F0 / 0x829257F4 / 0x829257FC).
        const PrimitivePairList::EVolumeType leTypeA  = lIterator.GetTypeA();
        const u16                            lu16TagA = lIterator.GetPrimitiveTagA();

        GPInstance lGPInstanceA;
        BuildGPInstance(leTypeA, lIterator.GetPrimativeA(), &lGPInstanceA, lu16TagA);

        // 0x8292581C -- B's tag is read BEFORE the header-kind check (the compiler hoisted it
        // out of the branch); kept in the console's order.
        const u16 lu16TagB = lIterator.GetPrimitiveTagB();

        if (lIterator.mCurrentHeader.mu8HeaderType != KU8_LIST_TYPE_PRIMATIVE_PAIR)
        {
            CGS_JOB_ASSERT_LOG("..\\..\\GameClasses\\SceneManager\\Collision\\Primitives\\CgsPrimitivePairList.h", 107, "mCurrentHeader.mu8HeaderType == E_LIST_TYPE_PRIMATIVE_PAIR");
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG("..\\..\\GameClasses\\SceneManager\\Collision\\Primitives\\CgsPrimitivePairList.h", 107, "mCurrentHeader.mu8HeaderType == E_LIST_TYPE_PRIMATIVE_PAIR");
            CGS_JOB_ASSERT_BREAK();
        }
                                                              // CgsPrimitivePairList.h:107

        const PrimitivePairList::EVolumeType leTypeB = lIterator.GetTypeB();

        GPInstance lGPInstanceB;
        BuildGPInstance(leTypeB, lIterator.GetPrimativeB(), &lGPInstanceB, lu16TagB);

        // 0x829258A0 / 0x829258AC / 0x829258BC -- one halfword, three index arguments.
        const u16 lu16TestIndex = lIterator.GetCurrentTestIndex();

        CollideGPInstances(&lGPInstanceA,
                           &lGPInstanceB,
                           lIterator.GetPadding(),
                           lu16TestIndex,
                           lu16TestIndex + 1,
                           lu16TestIndex,
                           &lResultsList);
    }
    while (lIterator.MoveToNextHeader());

    // 0x829258D8..0x829258FC -- the unconditional 16-byte header write-back.
    *lpDesc->GetResultsList() = lResultsList;
}

// =============================================================================================
// ⭐⭐⭐ THIS FILE NO LONGER HAS A SINGLE GATE, AND THE MACHINERY IS GONE WITH THEM.
// Retired 2026-08-19 (wave Q7, cluster arms): the four remaining BRN_CONTACT_JOB_GATE bodies
// (ExecuteSphereListWithSphereList, ...Stream, ExecuteBoxListWithTriangleList,
// ExecutePrimitivePairList) and the BRN_CONTACT_JOB_GATE macro + its #undef. Two of those four
// are real bodies above; the OTHER TWO -- the sphere-sphere pair, job types 7 and 8 -- are
// declared in this TU's header and defined in ContactGeneratorJob_wQ7_01.cpp (wave Q7, cluster
// ss), exactly as BuildGPInstance / CollideGPInstances are defined in ContactGeneratorJob_wQ6_01
// .cpp. BOTH PARTFILES MUST BE MOUNTED WITH THIS TU -- four LNK2019s otherwise, and `cl /c`
// cannot see any of them, so a green compile gate proves nothing about the link.
// The earlier prop narrow-phase gate went the same way one wave before this
// (2026-08-19, wave Q6 cluster pvt: ExecutePrimitiveListWithTriangleList @0x82925908).
// =============================================================================================

// ============================================================================
// FOLDED FROM ContactGeneratorJob_wQ6_01.cpp (wave Q6) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameShared/Jobs/ContactGenerator/ContactGeneratorJob_wQ6_01.cpp
//
// ⭐⭐⭐ THE TWO GP KERNELS OF THE PROP NARROW PHASE. A partfile of ContactGeneratorJob.cpp
// (wave Q6, cluster `gpi`, 2026-08-19) holding the two members that
// ContactGeneratorJob::ExecutePrimitiveListWithTriangleList @0x82925908 calls and that had NO
// body anywhere in the tree:
//
//   ContactGeneratorJob::BuildGPInstance    @0x829222A0  (258)  :1660 :1699
//   ContactGeneratorJob::CollideGPInstances @0x829253C8  (244)  :1279 :1286 :1287 :1288
//
// ⚠️ 258 vs 254: `(0x829226A4 - 0x829222A0)/4 + 1` counts 258 WORDS in the .text run, but the
// export's `assembly` array has 254 ROWS, because the five-entry jump table at
// 0x829222D0..0x829222E0 is one `.long` row. Both numbers are right about different things; the
// sibling header quotes 258. No instruction is missing from the decode.
//
// The console's own path for both is the SAME TU as the rest of the family -- every assert here
// passes the string
//   D:\P4\B5_MAIN\Burnout\MAIN\Code\GameShared\Jobs\ContactGenerator\ContactGeneratorJob.cpp
// so this is a partfile of that TU, split only because ContactGeneratorJob.cpp is owned by a
// concurrent session in this wave. FOLLOW-UP: fold it back into ContactGeneratorJob.cpp when
// nobody is editing that file; there is no reason for two TUs beyond the ownership split.
//
// ─── WHERE THIS SITS IN THE BREAKABLE-PROPS CHAIN ────────────────────────────────────────────
//   PropManager::DoPart/DoPropInstanceWorldContactGeneration
//     -> PrimitivePairListBuilder::AddPrimitive(...)             (packs a primitive into the blob)
//     -> AddPrimitiveListWithTriangleListToStream                (posts one command)
//     -> RunCollidePrimitiveListWithTriangleListStream           (desc type 12)
//        -> ContactGeneratorJob::Execute case 12
//           -> ExecutePrimitiveListWithTriangleListStream        (wave Q6 / pstream)
//              -> ExecutePrimitiveListWithTriangleList @0x82925908   (wave Q6 / pvt)
//                 -> BuildGPInstance     <-- THIS FILE: one packed primitive -> one GPInstance
//                 -> CollideGPInstances  <-- THIS FILE: GPInstance pair -> PrimitiveTestResults
// Nothing below this line runs the SAT/feature machinery itself: `CollideGPInstances` is a thin
// adaptor onto the already-real vendor kernel rw::collision::ComputeContactPoints @0x82BABDA8
// (src/vendor/renderware/collision/PrimitiveIntersect.cpp, mounted bat:2111), whose own banner
// already names this function as its caller.
//
// =================================================================================================
// ─── 1. BuildGPInstance @0x829222A0 -- REGISTER MAP AND DISPATCH ─────────────────────────────
//
// Read off the call site in ExecutePrimitiveListWithTriangleList (0x829261C8..0x829261EC), which
// is the only caller in the image:
//     0x829261C8  lbz  r30, iterator.mCurrentHeader.mu8PrimTypeA   -> r4  the TYPE BYTE
//     0x829261CC  lhz  r15, iterator.mCurrentHeader.mu16PrimitiveATag -> r7  the TAG
//     0x829261D0  addi r14, r1, var_1A0                            -> r6  the DESTINATION
//     0x829261D4  bl   PrimitivePairList::Itterator::GetPrimativeA -> r5  the PACKED DATA
//     0x829261EC  bl   BuildGPInstance
// so: r3 = this (NEVER READ -- case 4 overwrites r3 with `addi r3, r5, 0x40` as its first
// instruction), r4 = EVolumeType, r5 = the packed primitive, r6 = the GPInstance to fill,
// r7 = the caller tag (zero-extended from 16 bits at every arm: `clrlwi r7, r7, 16`).
//
// The body is a 5-case jump table on `r4 - 1` (`addi r11, r4, -1 ; cmplwi cr6, r11, 4 ; bgt
// default`), i.e. exactly PrimitivePairList::EVolumeType 1..5, with the INVALID (0) and any
// out-of-range value falling into the `false` assert. Jump-table targets, from the listing's own
// case labels: case 0 -> 0x829223B0 (SPHERE), 1 -> 0x8292242C (CAPSULE), 2 -> 0x829224F4
// (4TRIANGLES -> assert), 3 -> 0x829222E4 (BOX), 4 -> 0x82922534 (CYLINDER).
//
// ⚠️ NO RETURN VALUE. IDA types it `int` because r3 is live at the `b __restgprlr_26`, but every
// arm leaves r3 holding a dead scratch (case 1 leaves 1, case 5 leaves 0, case 4 leaves a stack
// address) and the call site never reads it. void.
//
// ─── THE FIVE ARMS, STORE FOR STORE ──────────────────────────────────────────────────────────
// Common to every non-asserting arm (offsets are the console's; the host reaches them by name):
//     stw r7,   0x84  mVolumeTag  = tag      <-- BOTH tag words get the SAME caller tag; this is
//     stw r7,   0x88  mUserTag    = tag          NOT the `mVolumeTag = this, mUserTag = 0` shape
//                                                the rw Volume::CreateGPInstance siblings use.
//     stw ...,  0x94  mFlags      = 0        (li r26/r10/r3, 0 -- never the volume's flag word)
//     4 x lwz/stw -> +0xA4  mMethods = g_aGPVolumeMethods[type]
//
//  SPHERE (type 1, 16-byte CgsGeometric::Sphere -- KAU16_VOLUME_SIZES[1] == 16):
//     stvx128 v0, r0, r6         mPos = src[+0x00]  ALL FOUR LANES (the radius rides in w)
//     stb 0, 0x8C / stb 0, 0x8D  mNumFaceNormals = mNumEdgeDirections = 0
//     stw 1, 0x90                mVolumeType = GPInstance::SPHERE
//     vspltw v13,v0,3 -> stfs    mFatness = src[+0x00].w  (the radius)
//     mMethods <- off_82F91900 == unk_82F918F0 + 1*0x10, i.e. ROW 1
//
//  CAPSULE (type 2, 32-byte CgsGeometric::Capsule -- KAU16_VOLUME_SIZES[2] == 32):
//     stvx128 v0, r0, r6         mPos = src[+0x00]  (position.xyz, radius in w)
//     stvx128 v13, r6, 0x40      mEdgeDirections[0] = src[+0x10] (direction.xyz, length in w)
//     stb 0, 0x8C / stb 1, 0x8D  mNumFaceNormals = 0, mNumEdgeDirections = 1
//     stw 2, 0x90                mVolumeType = GPInstance::CAPSULE
//     vspltw v11,v0,3  -> stfs   mFatness      = src[+0x00].w  (the radius)
//     the +0x70 READ-MODIFY-WRITE round trip (lvx128 +0x70 ; stvx128 stack ; stfs lane 0 ;
//     lvx128 stack ; stvx128 +0x70)  ->  mDimensions.x = src[+0x10].w  (the length)
//        ⚠️ LANES y/z/w OF mDimensions ARE LEFT EXACTLY AS THE CALLER'S BUFFER HAD THEM -- not
//        zeroed. Identical treatment to the committed CapsuleVolume::CreateGPInstance.
//     mMethods <- unk_82F918F0[type], the type RE-READ from +0x90 (`lwz r9, 0x90(r6)`)
//
//  4TRIANGLES (type 3): assert only, ContactGeneratorJob.cpp:1660,
//     "Are you mad? Triangle-Triangle collision" -- and NOTHING is written to the instance.
//     (The triangle side of this worker never comes through here: the caller builds its four
//     triangle GPInstances from Triangle4::GetAOSTriangle, not from the pair blob.)
//
//  BOX (type 4, 80-byte CgsGeometric::Box -- KAU16_VOLUME_SIZES[4] == 80):
//     stvx128 v11, r0, r6        mPos = src[+0x30]  (the transform's CENTRE row)
//     stvx128 v0,  r6, 0x10      mFaceNormals[0]    = src[+0x00]  (Right)
//     stvx128 v0,  r6, 0x40      mEdgeDirections[0] = src[+0x00]     the SAME row twice
//     stvx128 v13, r6, 0x20      mFaceNormals[1]    = src[+0x10]  (Up)
//     stvx128 v13, r6, 0x50      mEdgeDirections[1] = src[+0x10]
//     stvx128 v12, r6, 0x30      mFaceNormals[2]    = src[+0x20]  (At)
//     stvx128 v12, r6, 0x60      mEdgeDirections[2] = src[+0x20]
//     stvx128 v10, r6, 0x70      mDimensions        = src[+0x40]  ALL FOUR LANES
//     stb 3, 0x8C / stb 3, 0x8D  mNumFaceNormals = mNumEdgeDirections = 3
//     stw 4, 0x90                mVolumeType = GPInstance::BOX
//     vspltw v9,v9,3 -> stfs     mFatness = src[+0x40].w
//     mMethods <- off_82F91930 == unk_82F918F0 + 4*0x10, i.e. ROW 4
//
//  CYLINDER (type 5, 80-byte CgsGeometric::Cylinder -- KAU16_VOLUME_SIZES[5] == 80):
//     stvx128 v12, r0, r6        mPos = src[+0x30]  (the CENTRE row)
//     stvx128 v0,  r6, 0x10      mFaceNormals[0]    = src[+0x20]   <-- THE AXIS
//     stvx128 v0,  r6, 0x40      mEdgeDirections[0] = src[+0x20]   <-- the same row
//     stvx128 v11, r6, 0x20      mFaceNormals[1]    = src[+0x10]
//     stvx128 v13, r6, 0x30      mFaceNormals[2]    = src[+0x00]
//     stb 1, 0x8C / stb 1, 0x8D  mNumFaceNormals = mNumEdgeDirections = 1
//     stw 5, 0x90                mVolumeType = GPInstance::CYLINDER
//     lvlx v10, r5, 0x44 ; vspltw 0 ; two round trips through +0x70:
//                                mDimensions.x = the f32 at src[+0x44]   (Cylinder::mfLength)
//     lvlx v9,  r5, 0x40 ; vspltw 0:
//                                mDimensions.y = the f32 at src[+0x40]   (Cylinder::mfRadius)
//     lfs f0, flt_82001CC0 -> stfs 0x80   mFatness = 0.0f   (see the constant below)
//     mMethods <- unk_82F918F0[type], the type RE-READ from +0x90
//
// ⭐ THREE INDEPENDENT CROSS-CHECKS OF THAT TABLE, none of them this cluster's own reasoning.
//  1. The committed rw::collision Volume producers fill the SAME GPInstance slots from the SAME
//     kind of source and agree lane for lane:
//       BoxVolume::CreateGPInstance      @0x82BA92E8 (BoxVolume.cpp:663)   -- rows 0/1/2 into
//         mFaceNormals[0..2] AND mEdgeDirections[0..2], row 3 into mPos, 3/3 counts;
//       CapsuleVolume::CreateGPInstance  @0x82BAF5F8 (CapsuleVolume.cpp:161) -- axis into
//         mEdgeDirections[0], centre into mPos, 0/1 counts, mDimensions.x = half height and the
//         SAME "+0x70 lane-x-only round trip, y/z/w survive" note;
//       CylinderVolume::CreateGPInstance @0x82BAC7F8 (CylinderVolume.cpp:276) -- frame[1] into
//         mFaceNormals[1], frame[0] into mFaceNormals[2], frame[2] into BOTH mFaceNormals[0] and
//         mEdgeDirections[0], frame[3] into mPos, 1/1 counts, mDimensions.x then .y.
//     The cylinder permutation in particular (rows landing 2/1/0 in slots 0/1/2) is a strange
//     enough shape that two producers agreeing on it is real evidence.
//  2. PrimitivePairList::KAU16_VOLUME_SIZES (rodata word_820DA934, dumped from the image in
//     CgsPrimitivePairList.cpp:164) is { 0, 16, 32, 224, 80, 80 }. Every arm above reads exactly
//     up to its type's size and no further: 16 / 32 / 80 / 0x48-of-80.
//  3. The CgsGeometric primitive layouts landed by round 2's `addprim` cluster from the OTHER
//     end of the pipe (PrimitivePairListBuilder::AddPrimitive's per-type packers) match slot for
//     slot: Sphere{Vector3Plus mData}, Capsule{Vector3Plus mPositionAndRadius,
//     mDirectionAndLength}, Box{Matrix44Affine mTransform, Vector3Plus mDimensionsAndFatness},
//     Cylinder{Matrix44Affine mTransform, f32 mfRadius @+0x40, f32 mfLength @+0x44}.
//
// ⭐ A MEASUREMENT THIS BODY CLOSES FOR A HEADER IT DOES NOT OWN.
// CgsCylinder.h documents CgsGeometric::Cylinder::GetDirection as "DECLARED ONLY ... the
// cylinder's axis is one of the three basis rows of mTransform and NOTHING MEASURED SAYS WHICH".
// This body says which: the CYLINDER arm puts src[+0x20] -- mTransform.At() / zAxis -- into
// GPInstance::mEdgeDirections[0] and mFaceNormals[0], which are the two slots GPCylinder's SAT
// callbacks read as THE AXIS, and CylinderVolume::CreateGPInstance independently puts ITS axis
// row (maFrame[2]) in the same two slots. Reported, NOT edited (CgsCylinder.h is not this
// cluster's file) -- see the owner record.
// Same shape, same caveat: the lane that CylinderVolume fills from `mfHalfHeight` is the lane
// this body fills from `CgsGeometric::Cylinder::mfLength`, so that field is a HALF-length in GP
// terms. Reported, not renamed.
//
// =================================================================================================
// ─── 2. CollideGPInstances @0x829253C8 -- THE ABI TRAP AND THE RECORD ────────────────────────
//
// ⚠️⚠️ GOTCHA 3 IS LIVE HERE, AND IT IS THE ONLY REASON THIS SIGNATURE IS NOT OBVIOUS. The
// prologue never reads r6 (`addi r6, r1, var_280` at 0x829253E4 overwrites it before any use)
// while it does use r7/r8/r9/r10 AND f1. On this ABI a float argument consumes BOTH an FPR and
// its positional GPR slot, so r6 is the SKIPPED slot of the third parameter:
//     r3 = this
//     r4 = const GPInstance*  gp1        (-> ComputeContactPoints' first operand)
//     r5 = const GPInstance*  gp2        (-> its second)
//     f1 = f32 padding                   (r6 slot BURNED; stored to the stack at 0x829253D8 and
//                                         passed by address, because the vendor kernel takes it
//                                         as `const f32&`)
//     r7 = u16   -> record +0x48   muPrimitive0Index
//     r8 = u16   -> record +0x4A   muPrimitive1Index
//     r9 = u16   -> record +0x4C   mu16TestIndex
//     r10 = CollisionResultList*
// Confirmed at all four call sites in ExecutePrimitiveListWithTriangleList (0x829262B8,
// 0x829263AC, 0x829264A4, 0x8292659C): every one sets r4/r5/r7/r8/r9/r10 and f1 and NEVER r6,
// and r8 is `r27*4 + lane` for lane 0..3 -- the triangle index of the Triangle4 block's lane,
// exactly the muPrimitive0Index/muPrimitive1Index vocabulary the sphere worker already uses.
//
// ⚠️ NO RETURN VALUE (IDA's `unsigned int` is the trailing PrintStringed's r3; the call sites
// read r28, never r3). void.
//
// THE 80-BYTE RECORD, built once on the stack and copied per contact pair with a 10 x ld/std
// loop at `results + 80*index` (`rotlwi r7, idx, 2 ; add ; slwi 4` == idx*80):
//     +0x00  mPrimitive0Normal  = lStackResult.normal      <-- the SAME vector in both normal
//     +0x10  mPrimitive1Normal  = lStackResult.normal          slots (one v0, two stvx128)
//     +0x20  mPrimitive0Contact = pointPairs[i].p1   (the gp1 side)
//     +0x30  mPrimitive1Contact = pointPairs[i].p2   (the gp2 side)
//     +0x40  muPrimitive0Tag    = lStackResult.volumeTag1
//     +0x44  muPrimitive1Tag    = lStackResult.volumeTag2
//     +0x48/+0x4A/+0x4C        = the three u16 arguments, stored ONCE before the kernel call
//     +0x4E  muPad              NEVER WRITTEN -- console stack garbage travels into the queued
//                               copy. Zero-initialised here instead (deterministic; garbage is
//                               not reproducible), exactly as ExecuteSphereListWithTriangleList
//                               already does for the same field.
// `lStackResult` is the console's own local name, recovered from the assert strings.
//
// THE COUNT BUMP, verbatim (0x82925754..0x82925784) -- TWO halfword stores, not one:
//     lhz num, +0xC ; lhz max, +0xA ; addi num+1 ; sth num+1, +0xC     <-- unconditional
//     if (num+1 >= max) r9 = max-1                                     <-- clamp
//     sth r9, +0xC                                                    <-- second store
// i.e. the live count is published, then clamped so an overflowing list keeps overwriting its
// LAST slot. Reproduced as the two stores it is. (The sphere/swept workers do the same clamp
// against a local header copy; this worker has no local header -- it reads and writes the
// caller's CollisionResultList in place, `lwz/lhz/sth 0(r29)/0xA(r29)/0xC(r29)`.)
//
// ⚠️ THE RESULTS BUFFER IS THE 80-BYTE CARVE, NOT CollisionResult'S 112. The list was allocated
// by BaseCollisionGenerator::PrepareNewPrimitiveTestResultsList (80 * max, meResultType == 0),
// so mpResults is reinterpreted as PrimitiveTestResult[] -- the same reinterpretation, for the
// same reason, that ContactGeneratorJob.cpp:626 already makes.
//
// ⚠️ NaN POLARITY (gotcha 4). The three validity asserts are `vcmpeqfp. vX, vX, vX` self-
// compares on lanes 0/1/2 only, one splat at a time: a lane equals itself iff it is not NaN, and
// the w lane is NEVER tested. Written as `x == x && y == y && z == z`, the idiom this tree
// already uses at CgsLine.cpp:26 and CgsTriangle4.cpp:39. Both compile under /fp:precise.
//
// PC LOWERING, stated once: the console's VMX whole-register moves (lvx128/stvx128) are written
// here as four-lane copies through the two vector vocabularies this TU straddles --
// rw::collision::Vec4 on the GPInstance/ContactPoints side and rw::math::vpu::Vector3(Plus) on
// the CgsGeometric/PrimitiveTestResult side. Both are {f32 x,y,z,w} at 16 bytes, so the copy is
// exact; the helpers below exist so that no lane is ever dropped by an accessor that zeroes w.
// =================================================================================================

// (preprocessor / using lines carried from the partfile's include region)
using CgsSceneManager::CgsCollision::CollisionResultList;
using CgsSceneManager::CgsCollision::PrimitivePairList;
using CgsSceneManager::CgsCollision::PrimitiveTestResult;
using rw::collision::GPInstance;

namespace
{

    // X360 flt_82001CC0 -- the fatness the CYLINDER arm stores (`lfs f0, flt_82001CC0@l(r10)`).
    // The four bytes at that address are 00 00 00 00, measured twice and independently: this
    // wave's headless-idat dump (scratchpad/waveQ6/ida_pstream/out.json, recorded in
    // pstream.owner.md 2.3) and the committed FeatureEdge::KF_START_THRESHOLD, which the linker
    // folded onto the SAME rodata slot (FeatureEdge.cpp:31). It is spelled as its own constant
    // here rather than reused from FeatureEdge because the two are unrelated quantities that
    // merely share a zero.
    // WHY A CYLINDER GETS ZERO FATNESS AND A BOX DOES NOT: CgsGeometric::Cylinder simply has no
    // fatness member (Matrix44Affine + mfRadius + mfLength and 8 bytes of tail padding), while
    // CgsGeometric::Box packs one into mDimensionsAndFatness.w. The console is not discarding a
    // value here; there is none to read.
    const f32 KF_GP_CYLINDER_FATNESS = 0.0f;

}

// =================================================================================================
// ContactGeneratorJob::BuildGPInstance @0x829222A0 (258 words / 254 listed rows -- see the file
// banner for why both numbers are right)
//
// Turn one packed primitive from a PrimitivePairList blob into an rw::collision::GPInstance.
// `this` is never read (see the banner); the member spelling is the console's.
// =================================================================================================
void ContactGeneratorJob::BuildGPInstance(PrimitivePairList::EVolumeType leVolumeType,
                                          const void*                    lpcPrimitiveData,
                                          GPInstance*                    lpInstance,
                                          u16                            lu16Tag)
{
    // The console's r4 is a 32-bit register holding the pair header's zero-extended
    // mu8PrimTypeA byte; the VALUES are PrimitivePairList::EVolumeType, which is how the
    // declaration spells it, and the five arms below are the jump table's five cases.
    switch (leVolumeType)
    {
        // -------------------------------------------------------------------------------------
        case PrimitivePairList::E_VOLUME_TYPE_SPHERE:            // jumptable case 0 -> 0x829223B0
        {
            const CgsGeometric::Sphere* lpSphere =
                static_cast<const CgsGeometric::Sphere*>(lpcPrimitiveData);

            std::memcpy(&lpInstance->mPos, &lpSphere->mData, sizeof(lpInstance->mPos));
            lpInstance->mVolumeTag         = lu16Tag;
            lpInstance->mUserTag           = lu16Tag;
            lpInstance->mNumFaceNormals    = 0;
            lpInstance->mNumEdgeDirections = 0;
            lpInstance->mFlags             = 0;
            lpInstance->mVolumeType        = GPInstance::SPHERE;
            lpInstance->mFatness           = lpSphere->mData.mV.w;   // vspltw lane 3
            lpInstance->mMethods           = rw::collision::g_aGPVolumeMethods[GPInstance::SPHERE];
            break;
        }

        // -------------------------------------------------------------------------------------
        case PrimitivePairList::E_VOLUME_TYPE_CAPSULE:           // jumptable case 1 -> 0x8292242C
        {
            const CgsGeometric::Capsule* lpCapsule =
                static_cast<const CgsGeometric::Capsule*>(lpcPrimitiveData);

            // The two packed rows, rebuilt with their w lanes intact (the accessors split them).
            const Vector3 lvPosition  = lpCapsule->GetPosition();
            const Vector3 lvDirection = lpCapsule->GetDirection();
            const f32     lfRadius    = lpCapsule->GetRadius().mV.w;
            const f32     lfLength    = lpCapsule->GetLength().mV.w;

            lpInstance->mPos               = Vector3(rw::math::vpu::Vector4(lvPosition.mV.x, lvPosition.mV.y,
                                                      lvPosition.mV.z, lfRadius).mV);
            lpInstance->mEdgeDirections[0] = Vector3(rw::math::vpu::Vector4(lvDirection.mV.x, lvDirection.mV.y,
                                                      lvDirection.mV.z, lfLength).mV);
            lpInstance->mVolumeTag         = lu16Tag;
            lpInstance->mUserTag           = lu16Tag;
            lpInstance->mNumFaceNormals    = 0;
            lpInstance->mNumEdgeDirections = 1;
            lpInstance->mFlags             = 0;
            lpInstance->mVolumeType        = GPInstance::CAPSULE;
            lpInstance->mFatness           = lfRadius;

            // The +0x70 round trip: lane x only; y/z/w survive untouched.
            lpInstance->mDimensions.mV.x      = lfLength;

            // The console re-reads the type word it just stored; keep that read.
            lpInstance->mMethods = rw::collision::g_aGPVolumeMethods[lpInstance->mVolumeType];
            break;
        }

        // -------------------------------------------------------------------------------------
        case PrimitivePairList::E_VOLUME_TYPE_4TRIANGLES:        // jumptable case 2 -> 0x829224F4
        {
            // Assert and return; the instance is left exactly as the caller had it.
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1660, "Are you mad? Triangle-Triangle collision");
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1660, "Are you mad? Triangle-Triangle collision");
            CGS_JOB_ASSERT_BREAK();
            break;
        }

        // -------------------------------------------------------------------------------------
        case PrimitivePairList::E_VOLUME_TYPE_BOX:               // jumptable case 3 -> 0x829222E4
        {
            const CgsGeometric::Box* lpBox =
                static_cast<const CgsGeometric::Box*>(lpcPrimitiveData);

            const Matrix44Affine lTransform  = lpBox->GetTransform();
            const Vector3        lvDimensions = lpBox->GetDimensions();
            const f32            lfFatness    = lpBox->GetFatness().mV.w;

            lpInstance->mPos               = lTransform.Pos();
            lpInstance->mFaceNormals[0]    = lTransform.Right();
            lpInstance->mEdgeDirections[0] = lTransform.Right();
            lpInstance->mFaceNormals[1]    = lTransform.Up();
            lpInstance->mEdgeDirections[1] = lTransform.Up();
            lpInstance->mFaceNormals[2]    = lTransform.At();
            lpInstance->mEdgeDirections[2] = lTransform.At();

            // mDimensions takes the WHOLE packed row -- half-extents in xyz, fatness in w.
            lpInstance->mDimensions        = Vector3(rw::math::vpu::Vector4(lvDimensions.mV.x, lvDimensions.mV.y,
                                                      lvDimensions.mV.z, lfFatness).mV);

            lpInstance->mVolumeTag         = lu16Tag;
            lpInstance->mUserTag           = lu16Tag;
            lpInstance->mNumFaceNormals    = 3;
            lpInstance->mNumEdgeDirections = 3;
            lpInstance->mFlags             = 0;
            lpInstance->mVolumeType        = GPInstance::BOX;
            lpInstance->mFatness           = lfFatness;
            lpInstance->mMethods           = rw::collision::g_aGPVolumeMethods[GPInstance::BOX];
            break;
        }

        // -------------------------------------------------------------------------------------
        case PrimitivePairList::E_VOLUME_TYPE_CYLINDER:          // jumptable case 4 -> 0x82922534
        {
            const CgsGeometric::Cylinder* lpCylinder =
                static_cast<const CgsGeometric::Cylinder*>(lpcPrimitiveData);

            const Matrix44Affine lTransform = lpCylinder->GetTransform();

            lpInstance->mPos               = lTransform.Pos();
            lpInstance->mFaceNormals[0]    = lTransform.At();     // THE AXIS
            lpInstance->mEdgeDirections[0] = lTransform.At();     // the same row
            lpInstance->mFaceNormals[1]    = lTransform.Up();
            lpInstance->mFaceNormals[2]    = lTransform.Right();

            lpInstance->mVolumeTag         = lu16Tag;
            lpInstance->mUserTag           = lu16Tag;
            lpInstance->mNumFaceNormals    = 1;   // 1, while THREE face-normal rows are written
            lpInstance->mNumEdgeDirections = 1;
            lpInstance->mFlags             = 0;
            lpInstance->mVolumeType        = GPInstance::CYLINDER;

            // The two +0x70 round trips: lanes x then y; z/w survive untouched.
            lpInstance->mDimensions.mV.x      = lpCylinder->GetLength().mV.w;   // f32 @ src+0x44
            lpInstance->mDimensions.mV.y      = lpCylinder->GetRadius().mV.w;   // f32 @ src+0x40

            lpInstance->mFatness           = KF_GP_CYLINDER_FATNESS;      // flt_82001CC0 == 0.0f

            // The console re-reads the type word it just stored; keep that read.
            lpInstance->mMethods = rw::collision::g_aGPVolumeMethods[lpInstance->mVolumeType];
            break;
        }

        // -------------------------------------------------------------------------------------
        default:                                     // jumptable default case -> 0x82922640
        {
            // E_VOLUME_TYPE_INVALID and anything past CYLINDER. The console's expression text is
            // literally "false" -- an unconditional CGS_ASSERT( false ) in the source.
            if (!(false))
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1699, "false");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1699, "false");
                CGS_JOB_ASSERT_BREAK();
            }
            break;
        }
    }
}

// ARTIST 0x829253C8.
void ContactGeneratorJob::CollideGPInstances(const GPInstance* lpGPInstance0, const GPInstance* lpGPInstance1, f32 lfPadding,
                                             s32 liPrimitive0Index, s32 liPrimitive1Index, u16 lu16TestIndex,
                                             CollisionResultList* lpResultsList)
{
    PrimitiveTestResult lResult;
    lResult.muPrimitive0Index = static_cast<u16>(liPrimitive0Index);
    lResult.muPrimitive1Index = static_cast<u16>(liPrimitive1Index);
    lResult.mu16TestIndex = lu16TestIndex;

    GPInstance::ContactPoints lStackResult;
    u32 luNumContacts = rw::collision::ComputeContactPoints(*lpGPInstance0, *lpGPInstance1, lfPadding, lStackResult);
    if (luNumContacts > sizeof(lStackResult.pointPairs) / sizeof(GPInstance::ContactPoints::PointPair))
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1279, "luNumContacts >= 0 && luNumContacts <= sizeof( lStackResult.pointPairs ) / sizeof(rw::collision::GPInstance::ContactPoints::PointPair)");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1279, "luNumContacts >= 0 && luNumContacts <= sizeof( lStackResult.pointPairs ) / sizeof(rw::collision::GPInstance::ContactPoints::PointPair)");
        CGS_JOB_ASSERT_BREAK();
    }

    if (luNumContacts != 0)
    {
        for (u32 luCurrentContactPoint = 0; luCurrentContactPoint < lStackResult.numPoints; ++luCurrentContactPoint)
        {
            if (!IsValid(lStackResult.pointPairs[luCurrentContactPoint].p1))
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1286, "rw::math::IsValid( lStackResult.pointPairs[liCurrentContactPoint].p1 )");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1286, "rw::math::IsValid( lStackResult.pointPairs[liCurrentContactPoint].p1 )");
                CGS_JOB_ASSERT_BREAK();
            }
            if (!IsValid(lStackResult.pointPairs[luCurrentContactPoint].p2))
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1287, "rw::math::IsValid( lStackResult.pointPairs[liCurrentContactPoint].p2 )");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1287, "rw::math::IsValid( lStackResult.pointPairs[liCurrentContactPoint].p2 )");
                CGS_JOB_ASSERT_BREAK();
            }
            if (!IsValid(lStackResult.normal))
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1288, "rw::math::IsValid( lStackResult.normal )");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 1288, "rw::math::IsValid( lStackResult.normal )");
                CGS_JOB_ASSERT_BREAK();
            }

            lResult.mPrimitive0Contact = Vector3Plus(lStackResult.pointPairs[luCurrentContactPoint].p1.mV);
            lResult.mPrimitive1Contact = Vector3Plus(lStackResult.pointPairs[luCurrentContactPoint].p2.mV);
            lResult.muPrimitive0Tag = lStackResult.volumeTag1;
            lResult.muPrimitive1Tag = lStackResult.volumeTag2;
            lResult.mPrimitive0Normal = lStackResult.normal;
            lResult.mPrimitive1Normal = lStackResult.normal;
            lpResultsList->AddResult(&lResult);
        }
    }
}

// ============================================================================
// FOLDED FROM ContactGeneratorJob_wQ7_01.cpp (wave Q7) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// =================================================================================================
// GameShared/Jobs/ContactGenerator/ContactGeneratorJob_wQ7_01.cpp
//
// ⭐⭐⭐ THE SPHERE-LIST vs SPHERE-LIST NARROW PHASE — collision job types 7 and 8, i.e. the
// CAR-vs-CAR contact leg. A partfile of ContactGeneratorJob.cpp (wave Q7, cluster `ss`,
// 2026-08-19) holding the two arms of `Execute`'s 12-way switch that were still NAMED ONE-SHOT
// BOOT GATES at the foot of that file:
//
//   ContactGeneratorJob::ExecuteSphereListWithSphereList       @0x829215B0  (193)  :721
//   ContactGeneratorJob::ExecuteSphereListWithSphereListStream @0x82923758  (100)  :429 :430
//
// The console's own path for both is the SAME TU as the rest of the family — every assert here
// passes the string
//   D:\P4\B5_MAIN\Burnout\MAIN\Code\GameShared\Jobs\ContactGenerator\ContactGeneratorJob.cpp
// (rodata 0x82101940) — so this is a partfile of that TU, split only because
// ContactGeneratorJob.{h,cpp} is owned by a concurrent session in this wave. FOLLOW-UP: fold it
// back into ContactGeneratorJob.cpp when nobody is editing that file, exactly as
// ContactGeneratorJob_wQ6_01.cpp's banner already asks for itself. There is no reason for three
// TUs beyond the ownership split.
//
// ─── WHERE THIS SITS IN THE CAR-vs-CAR CHAIN ─────────────────────────────────────────────────
//   VehicleManager::DoCarCarContactGeneration @0x8261BB38
//     -> BaseCollisionGenerator::AddSphereListWithSphereListToStream @0x828119F0   (one command)
//     -> BaseCollisionGenerator::RunCollideSphereListWithSphereListStream @0x82811C00
//        (`li r23, 8` -> descriptor +0xFF, i.e. job type 8)
//        -> ContactGeneratorJob::Execute @0x829267E0 case 8
//           -> ExecuteSphereListWithSphereListStream   <-- THIS FILE (drains the command stream)
//              -> ExecuteSphereListWithSphereList      <-- THIS FILE (the worker, per command)
//                 -> one 80-byte PrimitiveTestResult per touching sphere pair into the
//                    command's own CollisionResultList
// While both were gates, every car-vs-car sphere pair the vehicle manager posted was silently
// dropped: the stream drained nothing and the result list stayed at zero.
//
// ─── GROUNDING ───────────────────────────────────────────────────────────────────────────────
// * @0x829215B0: the RAW `assembly` array of .ida-exports/BURNOUT_X360_ARTIST.XEX/0x829215B0.json
//   (193 rows == (0x829218B0-0x829215B0)/4 + 1), dumped to scratchpad/waveQ7/ss/asm_829215B0.txt.
//   Hex-Rays pseudocode NOT consulted.
// * @0x82923758: **AN EXPORT HOLE — there is no per-address JSON for it.** Disassembled this wave
//   with headless IDA 9.3 on a PRIVATE COPY of the .i64 (scratchpad/waveQ7/ss/ida/, script
//   dump_ss.py, output out.json key `asm_82923758`); IDA reports start 0x82923758 / end
//   0x829238E8 / 100 instructions, which is exactly the gap between
//   ExecuteSphereListWithTriangleListStream @0x829235C8 and
//   ExecuteSweptSphereListWithTriangleList @0x829238E8. Nothing is missing from the decode.
// * The same run re-read every string operand both bodies reference (out.json `refs_*`): the file
//   path 0x82101940, "lResult.IsValid()" @0x821019D0 (17 chars, NOT truncated), "No job
//   description\n" @0x821019F8 and "No stream producer\n" @0x821019E4.
// * NO RODATA CONSTANT IS READ BY EITHER BODY. Every vector constant the worker needs is
//   MATERIALISED, not loaded: `vspltisw v0,1` + `vcsxwfp128 v126,v0,0` == 1.0f,
//   `vcsxwfp128 v125,v0,1` == 0.5f (a shift-by-one convert), `vspltisw128 v127,0` == 0.0f, and
//   `vspltisw v0,-1` + `vcfsx v0,v0,0` == -1.0f. So there is no unk_/flt_ table to guess at and
//   none is guessed at (gotcha 5 has nothing to bite on here).
//
// ─── ⚠️⚠️ THE SIGNATURE, AND HOW IT WAS MEASURED ─────────────────────────────────────────────
// `ExecuteSphereListWithSphereList` TAKES THE DESCRIPTOR AS A PARAMETER. It is not the no-arg
// form the header carried while it was a gate; owner `arms` corrected the declaration in the
// same wave, from the same two witnesses, independently. Both are in the asm:
//   1. 0x829215C4  `mr r18, r4` is the FIRST thing the body does after its prologue, and every
//      later descriptor read goes through r18 (`ld 0(r18)` / `ld 8(r18)` / `lwz 0xF0(r18)` /
//      `lfs 0xF4(r18)`). A no-arg member would have to reach them through
//      this->mpJobDescription (`lwz 0x10(r3)`), and that load does not exist in the 193 rows.
//   2. Execute's jump table calls it at 0x82926890 with r4 == lpvJobData untouched — exactly as
//      cases 5 (sphere/triangle), 6 (prop) and 8 (swept) do for the three workers that already
//      take a descriptor — and the Stream arm below calls it at 0x829238B4 with
//      `addi r4, r1, var_130`, i.e. ITS OWN STACK-LOCAL descriptor.
// ⚠️ Witness 2 is the load-bearing one: on the stream path this->mpJobDescription is the STREAM
// descriptor (type 8) while r4 is the per-command NON-stream descriptor (type 7). A no-arg body
// reading mpJobDescription would therefore read the WRONG OBJECT on every streamed command —
// a silent, compile-clean, lint-clean corruption of exactly the kind this wave keeps finding.
//
// ─── PC LOWERING, STATED ONCE ────────────────────────────────────────────────────────────────
// The console runs the worker's inner test on VMX with every operand BROADCAST (the separation
// is a `vmsum3fp128`, the two radii and the padding are `vspltw`s), so all four lanes always
// carry the same number and the SoA "which lane?" hazard the sibling triangle workers face does
// not exist here: the lowering is plain scalar f32, which is this family's standing precedent
// (CgsTriangle4.cpp, CgsPolygonSoupTests.cpp, ContactGeneratorJob.cpp). Whole-vector moves
// (lvx128/stvx128) stay four-lane copies so no `w` is dropped.
// ⚠️ ONE PLACE WHERE THE ARITHMETIC IS NOT BIT-IDENTICAL TO THE CONSOLE, flagged at the site:
// `vrsqrtefp` + TWO Newton-Raphson rounds is lowered to `1.0f / std::sqrt()`. Same lowering, same
// wording and same reason as ContactGeneratorJob.cpp:553 — more accurate than the console, and it
// cannot flip an accept/reject decision except in the last couple of ulps.
// =================================================================================================

// (preprocessor / using lines carried from the partfile's include region)
using CgsSceneManager::CgsCollision::CollisionResultList;
using CgsSceneManager::CgsCollision::PrimitiveTestResult;
using CgsSceneManager::CgsCollision::SphereList;
using CgsSceneManager::CgsCollision::SphereListWithSphereListJobDesc;
using CgsSceneManager::CgsCollision::SphereListWithSphereListStreamJobDesc;

// =================================================================================================
// ContactGeneratorJob::ExecuteSphereListWithSphereList @0x829215B0 (193)   :721
//
// Every sphere of list A against every sphere of list B; one 80-byte PrimitiveTestResult per
// touching pair into the descriptor's CollisionResultList.
//
// SHAPE (every citation is an address in scratchpad/waveQ7/ss/asm_829215B0.txt):
//   0x829215CC  ld  r11, 0(desc)  -> the {base,count} pair of sphere list A, copied to a local
//   0x829215D8  ld  r11, 8(desc)  -> ... and of sphere list B
//   0x829215E0  LoadResultList(desc->mpResultsList, &lResultsList)      (r4 = `lwz 0xF0(desc)`)
//   0x829215E8  lfs f0, 0xF4(desc) -> the padding, splatted into v122
//   0x82921600  clrlwi r17, r10, 16  ⚠️ BOTH COUNTS AND BOTH LOOP INDICES ARE u16 (the indices are
//               re-masked on every increment at 0x82921858 / 0x8292186C) — reproduced, not widened
//   0x82921624  a ZERO A-count branches STRAIGHT to the header write-back, so that write-back is
//               unconditional — reproduced
//   0x82921664  outer: sphere A = the 16 bytes at listA.mpSpheres + 16*a, copied to a stack local
//   0x82921688  a zero B-count skips the inner loop
//   0x829216A8  inner:
//     0x829216C4  d   = B - A                      (ALL FOUR LANES, so d.w == rB - rA)
//     0x829216CC  v13 = rA + rB                    (two vspltw of lane 3 + vaddfp)
//     0x829216D0  v0  = dot3(d, d)                 (vmsum3fp128, broadcast)
//     0x829216D4  v6  = rA + rB + padding
//     0x829216D8..0x82921708  invLen = vrsqrtefp(dot3) refined by TWO Newton-Raphson rounds
//     0x8292170C  dir      = d * invLen            (the unit A->B direction, all four lanes)
//     0x82921710  distance = dot3 * invLen         (== sqrt(dot3))
//     0x82921718  stvx128 -> record +0x10  mPrimitive1Normal  = dir
//     0x8292171C  vmaddfp v9 = dir*rA + A          -> the contact point ON A
//     0x82921724  vsubfp  v12 = B - dir*rB         -> the contact point ON B
//     0x82921738  stvx128 -> record +0x20  mPrimitive0Contact = {A-side point, w = 0}
//     0x8292174C  stvx128 -> record +0x30  mPrimitive1Contact = {B-side point, w = 0}
//     0x82921750  vsel: a ZERO dot3 forces distance to 0 (see the NaN note below)
//     0x82921754..0x8292176C  accept  <=>  !(distance > rA + rB + padding)
//     0x82921780  record +0x00  mPrimitive0Normal = dir * -1.0f
//     0x82921788  PrimitiveTestResult::IsValid  -> assert "lResult.IsValid()"          (:721)
//     0x829217EC  record +0x48/+0x4A = the two u16 sphere indices; +0x40/+0x44 = 0
//     0x82921818  the ten ld/std that copy the 80-byte record to results[numResults]
//     0x8292182C  numResults+1, clamped to max-1, published into the LOCAL header
//   0x8292187C  the unconditional 16-byte header write-back through desc->mpResultsList
//
// ⚠️ PRIMITIVE0 IS SPHERE A AND PRIMITIVE1 IS SPHERE B, and the two normals are OPPOSITE, not
// equal. `sth r27 -> +0x48` is the A index and `sth r31 -> +0x4A` is the B index (both registers
// are the compiler's induction copies of the loop counters r25/r28 and hold the CURRENT index at
// the store — checked iteration by iteration). +0x10 gets `dir` (A->B) and +0x00 gets `-dir`, i.e.
// each side's normal points AWAY from the other. That is a real difference from the two triangle
// workers, where CollideGPInstances/IntersectTriangle4Sphere write the SAME vector into both
// normal slots; do not "harmonise" them.
//
// ⚠️ NO `numResults < maxNumResults` ASSERT. The sphere/triangle worker checks that once per
// (batch x sphere) at :182 and the swept one at :497; this worker has NO such check — the only
// assert in its 193 instructions is the IsValid one. Reproduced as read.
//
// ⚠️ NO LoadPrimitives CALL. The two sphere lists are copied with plain 8-byte loads/stores
// (0x829215CC / 0x829215D8); only the RESULT list goes through a Load* helper. `xrefs_from`
// on 0x829215B0 lists exactly LoadResultList, PrimitiveTestResult::IsValid, Assert::PrintStringed
// and the three save/restore thunks (__savegprlr_17 / __savevmx_122 / __restvmx_122;
// __restgprlr_17 arrives via the tail `b`) — nothing else.
//
// ⚠️ mu16TestIndex (+0x4C) and muPad (+0x4E) ARE NEVER WRITTEN by this worker either, so on the
// console they carry stack garbage into every queued copy. Zero-initialised once here instead
// (deterministic; garbage is not reproducible) — the same call, for the same reason, that
// ExecuteSphereListWithTriangleList and CollideGPInstances already make.
//
// ⚠️ THE THREE VECTOR FIELDS AT +0x10/+0x20/+0x30 ARE STORED **BEFORE** THE ACCEPTANCE TEST
// (0x82921718 / 0x82921738 / 0x8292174C all sit above the `bne` at 0x8292176C) while +0x00 is
// stored after it. Kept in that order. It is not observable — an accepted pair rewrites all four
// before the copy — but it is what the console does and the next reader should not have to
// re-derive it.
//
// ⚠️ ONE STORE IS DELIBERATELY NOT REPRODUCED, and this note is why the next reader diffing the
// listing does not have to re-derive it: 0x829216B4 `stw r30, var_180(r1)` writes zero into the
// stack slot that held sphere list A's {base,count} pair, once per INNER iteration. Both halves
// of that slot were already latched into registers before the loops (`lwz r19, var_180` at
// 0x8292162C for the base, `lwz r10, var_180+4` at 0x829215F4 for the count) and nothing reads
// the slot again in the remaining 190 instructions. It is a dead compiler artifact — a spilled
// zero for a value the optimiser folded away — not a field of anything.
//
// ⚠️ TWO COINCIDENT SPHERE CENTRES ARE WHY THE IsValid ASSERT EXISTS. With dot3 == 0 the
// reciprocal square root is infinite, so `dir` is 0*inf == NaN, and the `vsel` at 0x82921750
// forces the distance to 0 — which is `<= rA+rB+padding`, so the pair is ACCEPTED with NaN
// normals and IsValid then fails. That is the console's own behaviour, tripwire included; no
// degenerate guard is invented here (the same call BuildGPTriangleInstance makes for its zero
// edge length).
// =================================================================================================
void ContactGeneratorJob::ExecuteSphereListWithSphereList(
    const SphereListWithSphereListJobDesc* lpDesc)
{
    using CgsGeometric::Sphere;

    // 0x829215CC / 0x829215D8 — one 8-byte load each on the console (a {base,count} pair is two
    // dwords there); reached by name here, so the host's wider pointer costs nothing.
    const SphereList lSphereListA = lpDesc->GetSphereListA();
    const SphereList lSphereListB = lpDesc->GetSphereListB();

    CollisionResultList lResultsList;
    LoadResultList(lpDesc->mpResultsList, &lResultsList);

    // 0x829215E8 `lfs f0, 0xF4(desc)` + 0x82921620 `vspltw128 v122, v0, 0` — the reach the pair
    // test adds to the two radii. Scalar here: every lane of v122 carries this same float.
    const f32 lfPadding = lpDesc->mfRadius;

    // 0x82921600 / 0x82921604 / 0x82921634 — `clrlwi ..., 16` on both counts.
    const u16 lu16NumSpheresA = static_cast<u16>(lSphereListA.miNumSpheres);
    const u16 lu16NumSpheresB = static_cast<u16>(lSphereListB.miNumSpheres);

    // 0x8292162C / 0x82921630 — both bases are hoisted out of both loops on the console.
    const Sphere* const lpaSpheresA = reinterpret_cast<const Sphere*>(lSphereListA.mpSpheres);
    const Sphere* const lpaSpheresB = reinterpret_cast<const Sphere*>(lSphereListB.mpSpheres);

    // 0x82921644 — the results buffer is the meResultType == 0 / 80-byte carve
    // (PrepareNewPrimitiveTestResultsList Mallocs 80*max), so the base is reinterpreted as
    // PrimitiveTestResult[]; CollisionResult's 112-byte stride belongs to the OTHER record type.
    PrimitiveTestResult* const lpaResults =
        reinterpret_cast<PrimitiveTestResult*>(lResultsList.mpResults);

    // 0x82921648 / 0x8292163C — the live count and the capacity, read ONCE from the local header.
    u16       lu16NumResults = lResultsList.mu16NumResults;
    const u16 lu16MaxResults = lResultsList.mu16MaxNumResults;

    // ONE stack record for the whole call (the console's var_130), refilled per accepted pair.
    // The `= {}` is what zeroes mu16TestIndex/muPad — see the banner.
    PrimitiveTestResult lRecord = {};

    for (u16 lu16SphereA = 0; lu16SphereA < lu16NumSpheresA; ++lu16SphereA)
    {
        // 0x82921678..0x82921684 — sphere A is COPIED to a stack local once per outer iteration
        // (two ld/std), then loaded as a vector; sphere B is read straight out of its array.
        const Sphere lSphereA = lpaSpheresA[lu16SphereA];

        const f32 lfRadiusA = lSphereA.mData.mV.w;      // vspltw v9, v10, 3

        for (u16 lu16SphereB = 0; lu16SphereB < lu16NumSpheresB; ++lu16SphereB)
        {
            const Sphere& lrSphereB = lpaSpheresB[lu16SphereB];

            const f32 lfRadiusB = lrSphereB.mData.mV.w; // vspltw v8, v12, 3

            // 0x829216C4 `vsubfp v11, v12, v10` — a WHOLE-VECTOR subtract, so the w lane carries
            // (rB - rA) and rides through every multiply below exactly as it does on the console.
            const f32 lfDeltaX = lrSphereB.mData.mV.x - lSphereA.mData.mV.x;
            const f32 lfDeltaY = lrSphereB.mData.mV.y - lSphereA.mData.mV.y;
            const f32 lfDeltaZ = lrSphereB.mData.mV.z - lSphereA.mData.mV.z;
            const f32 lfDeltaW = lrSphereB.mData.mV.w - lSphereA.mData.mV.w;

            // 0x829216CC / 0x829216D4 — the reach this pair is tested against.
            const f32 lfReach = (lfRadiusA + lfRadiusB) + lfPadding;

            // 0x829216D0 `vmsum3fp128` — three lanes only, broadcast to all four.
            const f32 lfSeparationSquared =
                (lfDeltaX * lfDeltaX) + (lfDeltaY * lfDeltaY) + (lfDeltaZ * lfDeltaZ);

            // ⚠️ PC LOWERING, FLAGGED: `vrsqrtefp` + 2 Newton-Raphson rounds (0x829216D8..
            // 0x82921708) is a ~23-bit reciprocal square root; `1/std::sqrt()` is exact to the
            // last ulp. Same precedent and same wording as ContactGeneratorJob.cpp:553.
            // NO GUARD: a zero separation gives +inf here exactly as the console's estimate does,
            // and the NaN that follows is caught by the IsValid assert below, not by an invented
            // early-out (see the banner).
            const f32 lfInverseLength = 1.0f / std::sqrt(lfSeparationSquared);

            // 0x8292170C — the unit A->B direction. All four lanes, w included.
            const f32 lfDirectionX = lfDeltaX * lfInverseLength;
            const f32 lfDirectionY = lfDeltaY * lfInverseLength;
            const f32 lfDirectionZ = lfDeltaZ * lfInverseLength;
            const f32 lfDirectionW = lfDeltaW * lfInverseLength;

            // 0x82921718 — record +0x10. Sphere B's separation direction is A->B.
            lRecord.mPrimitive1Normal.mV.x = lfDirectionX;
            lRecord.mPrimitive1Normal.mV.y = lfDirectionY;
            lRecord.mPrimitive1Normal.mV.z = lfDirectionZ;
            lRecord.mPrimitive1Normal.mV.w = lfDirectionW;

            // 0x8292171C `vmaddfp v9, v13, v10, v9` — A + dir*rA, the point on A's surface facing
            // B. 0x82921724 `vsubfp v12, v12, v11` — B - dir*rB, the point on B's facing A.
            // ⚠️ BOTH CONTACT POINTS LAND WITH w == 0 and that is measured, not assumed: the
            // console runs `vrlimi128 <v>, v127, 1, 0` on each (0x8292172C / 0x82921740) with
            // v127 == 0 and the immediate mask selecting the w lane, right before the store. The
            // vrlimi that PRECEDES each of those (0x82921728 / 0x82921734) inserts the PREVIOUS
            // iteration's w and is immediately overwritten by the zero — dead, and not reproduced.
            lRecord.mPrimitive0Contact.mV.x = lSphereA.mData.mV.x + (lfDirectionX * lfRadiusA);
            lRecord.mPrimitive0Contact.mV.y = lSphereA.mData.mV.y + (lfDirectionY * lfRadiusA);
            lRecord.mPrimitive0Contact.mV.z = lSphereA.mData.mV.z + (lfDirectionZ * lfRadiusA);
            lRecord.mPrimitive0Contact.mV.w = 0.0f;

            lRecord.mPrimitive1Contact.mV.x = lrSphereB.mData.mV.x - (lfDirectionX * lfRadiusB);
            lRecord.mPrimitive1Contact.mV.y = lrSphereB.mData.mV.y - (lfDirectionY * lfRadiusB);
            lRecord.mPrimitive1Contact.mV.z = lrSphereB.mData.mV.z - (lfDirectionZ * lfRadiusB);
            lRecord.mPrimitive1Contact.mV.w = 0.0f;

            // 0x82921710 + the vsel at 0x82921750: the separation is `dot3 * invLen` (== sqrt of
            // dot3), with a HARD ZERO substituted when dot3 compared equal to 0. Written as the
            // select it is, not as a plain sqrt, because the two differ exactly at dot3 == 0.
            f32 lfSeparation = lfSeparationSquared * lfInverseLength;
            if (lfSeparationSquared == 0.0f)
            {
                lfSeparation = 0.0f;
            }

            // 0x82921754 `vcmpgtfp` + 0x82921758 `vnot` — the accept test is the NEGATION of a
            // GREATER-THAN, and that is not the same as `<=` (gotcha 4): `vcmpgtfp` is FALSE for a
            // NaN operand, so `vnot` makes a NaN separation ACCEPTED. Reproduced as shipped.
            const bool lbTouching = !(lfSeparation > lfReach);
            if (!lbTouching)
            {
                continue;
            }

            // 0x8292177C `vspltisw v0,-1 ; vcfsx v0,v0,0` == -1.0f, 0x82921780 `vmulfp128` —
            // record +0x00. Sphere A's separation direction is B->A, the opposite of B's.
            lRecord.mPrimitive0Normal.mV.x = lfDirectionX * -1.0f;
            lRecord.mPrimitive0Normal.mV.y = lfDirectionY * -1.0f;
            lRecord.mPrimitive0Normal.mV.z = lfDirectionZ * -1.0f;
            lRecord.mPrimitive0Normal.mV.w = lfDirectionW * -1.0f;

            // 0x82921788 — the console's only assert in this worker. Its message is the source
            // expression, read whole out of the image at 0x821019D0.
            if (!(lRecord.IsValid()))
            {
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 721, "lResult.IsValid()");
                CGS_JOB_ASSERT_BREAK();
                CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 721, "lResult.IsValid()");
                CGS_JOB_ASSERT_BREAK();
            }

            // 0x829217EC / 0x829217F0 / 0x829217FC / 0x82921800 — the four tail fields.
            lRecord.muPrimitive0Index = lu16SphereA;   // sth r27
            lRecord.muPrimitive1Index = lu16SphereB;   // sth r31
            lRecord.muPrimitive0Tag   = 0;             // stw r30
            lRecord.muPrimitive1Tag   = 0;             // stw r30

            // 0x82921804..0x82921828 — ten ld/std at `base + 80*index` (`n + 4n` then `<< 4`).
            lpaResults[lu16NumResults] = lRecord;

            // 0x8292182C..0x82921850 — idx+1, clamped to max-1, then published into the LOCAL
            // header. An overflowing list keeps overwriting its last slot; there is no assert on
            // this path (see the banner).
            u16 lu16Next = static_cast<u16>(lu16NumResults + 1);
            if (lu16Next >= lu16MaxResults)
            {
                lu16Next = static_cast<u16>(lu16MaxResults - 1);
            }
            lu16NumResults = lu16Next;
            lResultsList.mu16NumResults = lu16NumResults;
        }
    }

    // 0x8292187C..0x829218A0 — the unconditional 16-byte header write-back. This is what publishes
    // mu16NumResults to whoever harvests the command's result list.
    *lpDesc->GetResultsList() = lResultsList;
}

// =================================================================================================
// ContactGeneratorJob::ExecuteSphereListWithSphereListStream @0x82923758 (100)   :429 :430
//
// Instruction-for-instruction the sphere/swept/prop stream arms with four symbols changed (the two
// assert line numbers, the Prepare and the worker). ⚠️ NO AddResult: the results travel through
// the command's own CollisionResultList, which the poster
// (BaseCollisionGenerator::AddSphereListWithSphereListToStream @0x828119F0) carved with
// PrepareNewPrimitiveTestResultsList.
//
//   0x82923770  lwz r28, 0x10(this)   -> mpJobDescription   assert :429 "No job description\n"
//   0x829237D4  lwz r11, 0(r28)       -> mpStreamProducer   assert :430 "No stream producer\n"
//               (0x1AD == 429, 0x1AE == 430 — the `li r5` immediates at 0x82923780 / 0x829237E4)
//   0x82923848  SimpleDataStreamConsumer::Construct(&consumer, producer, 0, 0)
//   0x82923858  AllocateMemory(0x80, 0x80)                    -> the command scratch
//   0x82923880  stwx  -> miMemoryRestorePoint = miAllocCursor   (AFTER the alloc, as the twins do)
//   loop:       DataStreamCommandReader::ReadCom(&consumer.mReader, command, &index)
//   0x82923890  addi r29, r31, 8       -> &cmd->mSphereListB      (command +0x08)
//               (hoisted out of the drain loop; the loop head is 0x82923894 `mr r5, r29`, which is
//                also the branch target of the `beq` — the &B computation is done once, not per
//                command. The swept sibling spells the same hoist at 0x82925338.)
//   0x8292389C  mr   r4, r31           -> &cmd->mSphereListA      (command +0x00)
//   0x82923898  lfs  f1, 0x10(r31)     -> cmd->mfPadding          (command +0x10)
//   0x829238A0  lwz  r6, 0x14(r31)     -> cmd->mpResultList       (command +0x14)
//   0x829238A8  SphereListWithSphereListJobDesc::Prepare(local, &A, &B, resultList, padding)
//   0x829238B4  ExecuteSphereListWithSphereList(&local)      (r4 == the stack-local descriptor)
//   0x829238BC  RestoreMemory()
//   0x829238DC  SimpleDataStreamConsumer::Destruct()
//
// ⚠️ THOSE FOUR COMMAND OFFSETS ARE THE CONSUMER-SIDE PROOF of the StreamCommand layout that
// CgsSphereListWithSphereListJobDesc.h models from the DWARF (h:108-113) and from the poster side.
// Both directions agree — A @+0x00, B @+0x08, padding @+0x10, result list @+0x14 on the console.
//
// ⚠️ GOTCHA 3 AT THE Prepare CALL: the padding is `f1`, so its positional GPR slot (r7) is BURNED
// and the result list travels in r6 as the THIRD integer argument. The committed
// `Prepare(const SphereList*, const SphereList*, CollisionResultList*, f32)` is exactly that
// order, so nothing needs re-ordering here — but read it before "fixing" the argument list.
//
// ⚠️ 128 IS A WHOLE ARENA SLICE, NOT A STRIDE THE RUNTIME ROUNDS TO — MEASURED, and the opposite
// of what the sibling stream arms' banners claim. The console asks for 128 bytes outright
// (`li r4, 0x80 / li r5, 0x80`) and that literal is kept here verbatim. The per-command COPY
// LENGTH is the producer's miCommandSize, which is sizeof(StreamCommand) passed through VERBATIM:
// SimpleDataStreamProducer::Construct rounds the command BUFFER TOTAL to 128 and rounds the RESULT
// stride (miAlignedResultSize) to 128, but not the per-command size; DataStreamCommandPoster::
// Construct then stores `miCommandSize = liCommandSize` and ReadCom copies exactly that many bytes
// — 24 on the console, 48 on this host. So the 128 is comfortable HEADROOM, not a round-up, and
// the static_assert in the body enforces the headroom instead of asserting it in prose.
// (⚠️ The identical false "aligned stride" doctrine is PRE-EXISTING in the three sibling stream
// arms' banners; it is wrong there too, for the same measured reason.)
// =================================================================================================
void ContactGeneratorJob::ExecuteSphereListWithSphereListStream()
{
    typedef SphereListWithSphereListStreamJobDesc Desc;

    // The console's AllocateMemory(0x80, 0x80) is kept verbatim below. ReadCom copies
    // miCommandSize == sizeof(StreamCommand) bytes into it (24 console / 48 host), so 128 is
    // headroom — enforce that rather than trusting the banner.
    CGS_STATIC_ASSERT((sizeof(Desc::StreamCommand) <= 128),
                  "the console's 128-byte command scratch must hold a whole StreamCommand");

    const Desc* lpDesc = static_cast<const Desc*>(mpJobDescription);

    if (lpDesc == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 429, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 429, "No job description\n");
        CGS_JOB_ASSERT_BREAK();
    }
    if (lpDesc->GetStreamProducer() == NULL)
    {
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 430, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG(CGS_ARTIST_CONTACT_JOB_FILE, 430, "No stream producer\n");
        CGS_JOB_ASSERT_BREAK();
    }

    CgsMemory::SimpleDataStreamConsumer lConsumer;
    lConsumer.Construct(lpDesc->GetStreamProducer(), NULL, 0);

    Desc::StreamCommand* lpCommand =
        static_cast<Desc::StreamCommand*>(AllocateMemory(128, 128));

    miMemoryRestorePoint = miAllocCursor;

    u32 luCommandIndex;
    while (lConsumer.ReadCo(lpCommand, &luCommandIndex) == 0)
    {
        SphereListWithSphereListJobDesc lLocalDesc;
        lLocalDesc.Prepare(&lpCommand->mSphereListA, &lpCommand->mSphereListB,
                           lpCommand->mpResultList, lpCommand->mfPadding);

        ExecuteSphereListWithSphereList(&lLocalDesc);

        RestoreMemory();
    }

    lConsumer.Destruct();
}
