#define CGS_ARTIST_EFFECTS_DEFORMATION_OUTPUT_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"
#define CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/EffectsModule.cpp"
#define CGS_ARTIST_CGSMODULEIOHELPER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Module/CgsModuleIOHelper.h"
#include "GameSource/Effects/EffectsModule.h"
#include "GameSource/World/BrnWorldSurfaceConstants.h"

#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"             // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into PrepareResources)
#include "GameSource/Effects/ParticleEffectHelper.h"                               // ParticleEffectHelper / RaceCarParticleEffectHelper
#include "GameSource/Effects/BrnEffectsUtils.h"
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_InputBuffer.h"            // EffectsIO::InputBuffer
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_OutputBuffer.h"           // EffectsIO::OutputBuffer
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.h"    // EffectsIO::DispatchInputBuffer
#include "GameSource/Effects/Particles/ParticleModuleIO.h"                         // ParticleIO::PrepareOutputBuffer / DispatchInputBuffer
#include "GameSource/Effects/Particles/BrnParticleDescription.h"                   // BrnParticle::ParticleDescription::HashString
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"                        // CgsModule::IOBufferStack
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"                        // CgsModule::IOHelper<T>
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"            // CgsResource::Events::AcquireResource{Request,Response}
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"                 // BrnResource::GameDataIO::AllocatorList
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"           // BrnPhysics::Vehicle::RaceCarState / WheelLite
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // DeformationOutputInterface (the locator table)
#include "GameSource/GameState/BrnGameActions.h"                                   // the game-action records
#include "GameSource/Director/Camera/Camera.h"                                     // BrnDirector::Camera::Camera (+ CameraState)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"           // CgsSystem::TimerStatusInterface / TimerStatus
#include "GameShared/GameClasses/System/Timer/CgsTime.h"                           // CgsSystem::Time
#include "GameSource/Sound/Module/SharedIO/BrnPreUpdateSharedIo.h"                 // BrnSound::Module::Io::PopEffectsMessage
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"   // TriangleCacheInterface
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                       // CgsSceneManager::EntityId
#include "GameSource/AttribSys/Generated/classes/surface.h"                        // Attrib::Gen::surface
#include "GameSource/AttribSys/Generated/classes/visualfxsurface.h"                // Attrib::Gen::visualfxsurface
#include "GameSource/AttribSys/Generated/classes/physicssurface.h"                 // [diag] Attrib::Gen::physicssurface (the [skid-bind] material line)
#include "GameSource/AttribSys/Generated/classes/nativeparticleparams.h"           // Attrib::Gen::nativeparticleparams (LoadNativeParticleParams)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"                  // Attrib::FindCollection
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attriblivelink.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attrib::StringToKey
#include "GameSource/Graphics/PostFx/BrnPostFx.h"                                  // msPostFx (the colour-cube seed)
#include "SharedClasses/Graphics/BrnEffectsData.h"
#include "GameSource/AttribSys/Generated/classes/b4blurasset.h"
#include "GameSource/Graphics/BrnShaderConstantsFrame.h"                           // gBrnWorldShaderConstantsFrameBringUp -- the live world white level
#include "GameSource/Game/BrnDispatchThreadInputBuffer.h"                          // BrnGame::DispatchThreadInputBuffer
#include "GameShared/GameClasses/Numeric/CgsTrig.h"                                // TrigFunctions::SinCos
#include "GameShared/GameClasses/Core/CgsAssert.h"                                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // ARTIST assert lines
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/math/vpu/vector2_operation.h"
#include "rw/math/vpu/vector3_operation.h"                                         // rw::math::vpu::{operator-, Dot}
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"                             // rw::math::vpu::VecFloat (Random::RandomVecFloat)

#include <cmath>    // std::fabs
#include <cstring>  // std::memcpy / memset (the replayed contact, the recorded table)
#include <cstdio>

// ============================================================================
// GameSource/Effects/EffectsModule.cpp
//
// BrnEffects::EffectsModule -- reconstructed from the X360 ARTIST build:
//
//   EffectsModule()                 @0x827E35E0   Construct                 @0x8228FE98
//   Prepare                         @0x8229E690   PrepareResources          @0x8229D8A8
//   GetNextAcquireResourceResponse  @0x8227F098   PostWorldPreparePrepare   @0x822902F0
//   Release                         @0x8227FCA8   Destruct                  @0x8227FD78
//   Update                          @0x8229EC28   ProcessActiveRaceCars     @0x8229EB30
//   UpdateActiveRaceCars            @0x8229DB30   HandleWheels              @0x82296C80
//   HandleJumpAndLandingEffects     @0x82288068   HandlePlayerTriangleCache @0x82296EA0
//   HandleGameActions               @0x82296FD8   HandleConvoySlipStream    @0x822926C8
//   GetPlayerRaceCarState           @0x822803C0   GenerateDispatchLists     @0x82296668
//   RestartEffects                  @0x822793E0   LoadNativeParticleParams  @0x82290510 (partial)
//
// 2026-09-02 (tyre-mark wave). The module used to be an opaque byte body with two bodies;
// it is now the DWARF's member set by name and the lifecycle above. THE PATH THIS WAVE
// LANDS is the tyre mark: Update -> ProcessActiveRaceCars -> UpdateActiveRaceCars ->
// ActiveRaceCarData::Tick -> HandleWheels -> TrailSystem::AddTrailSegment, with the
// prepare ladder (PrepareResources, ParticleModule::Prepare / LoadFXBundle) that makes the
// trail system READY and PostWorldPreparePrepare that gives every surface its skid colours.
//
// ============================================================================

// DWARF EffectsModule.cpp:97, at global scope; ParticleModule.cpp reads it through the unity. CRT slot 0x82CD02CC, initializer 0x82C4A228: three lanes of 0.15
// (0x82004E58) into 0x82FAB950, read by ParticleModule::HandleSpawnSparksAlongLineEvent (0x8229A32C).
const rw::math::vpu::Vector3 kvPositionOffset(0.15f, 0.15f, 0.15f);

namespace BrnEffects
{
// ------------------------------------------------------------------------------------------------
// The spark-shower parameter blocks (FX-CRASHVFX 2026-09-24). DWARF EffectsModule.cpp:119 / :137.
// Every shower the effects module fires -- world grinding, vehicle grinding, crashing, the showtime
// bounce, the jump landing -- is one SparkShowerController: a SMALL and a LARGE argument set that
// DoSparkShower lerps between by the shower's size, plus the three scalars it passes through. The
// five const instances are CRT-initialised .data (the image holds zeros at their addresses); their
// values below were read by RUNNING each init thunk on the emulator
// (scratch/CRASHPARITY_0922/fxcrashvfx_vmxemu/crtinit.py), thunk address cited per instance.
// ------------------------------------------------------------------------------------------------
struct SparkShowerArgs
{
    Vector4 mLateralAngleMinMaxForwardAngleMinMax;        // +0x00  DEGREES (converted in the accessor)
    Vector4 mSpawnVelocityMinMaxInheritedVelocityMinMax;  // +0x10
    Vector4 mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ;    // +0x20
};

struct SparkShowerController
{
    SparkShowerArgs                    mSmallArgs;                     // +0x00  :194
    SparkShowerArgs                    mLargeArgs;                     // +0x30  :195
    f32                                mfReflectionAmount;             // +0x60  :200
    f32                                mfVelocityScaleSpeedThreshold;  // +0x64  :204
    BrnParticle::Native::ESparkArrayID meSparkArrayId;                 // +0x68  :206

    // :143 / :154 / :165 -- each a lane-wise `vsubfp` (large - small) then ONE `vmaddfp` by the
    // splatted size (DoSparkShower 0x82292108..0x82292140); the angles then go to radians
    // (`vmulfp128 v1, v0, v11`, v11 = K_VECFLOAT_DEGREES_TO_RADIANS).
    Vector4 GetLateralAngleMinMaxForwardAngleMinMax(VecFloat lvSize) const;
    Vector4 GetSpawnVelocityMinMaxInheritedVelocityMinMax(VecFloat lvSize) const;
    Vector4 GetSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ(VecFloat lvSize) const;
    f32 GetReflectionAmount() const                            { return mfReflectionAmount; }             // :174
    f32 GetVelocitySpeedScaleThreshold() const                 { return mfVelocityScaleSpeedThreshold; }  // :180
    BrnParticle::Native::ESparkArrayID GetSparkArrayId() const { return meSparkArrayId; }                 // :186
};

namespace
{
    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface RCEntityActiveRaceCarOutputInterface;
    typedef ::EActiveRaceCarIndex                                                EActiveRaceCarIndex;
    typedef BrnPhysics::Vehicle::RaceCarState                                    RaceCarState;
    typedef BrnPhysics::Vehicle::WheelLite                                       WheelLite;


    // ---- the X360 data cells this TU owns -------------------------------------------
    EffectsModule* gpEffectsModule = 0;          // off_82FAB594 (Construct stores `this`)
    bool           sbRestartEffects = false;     // byte_82FAB694 (RestartEffects raises, HandleQADebugTests consumes)
    // HandleQADebugTests @0x82291700: the X360 lazily writes 11 16-byte local spawn points
    // into unk_82FAD1C0 and uses dword_82FAD270 bit 0 as its init latch. Row 8 is copied
    // from an uninitialised stack vector before that vector's fields are stored, so ARTIST
    // does not establish its value. Leave that row unwritten here rather than inventing one;
    // EffectsModule::Construct seeds liEffectInstanceIndex to zero.
    rw::math::vpu::Vector4 gaQADebugEffectPoints[11] = {};
    u32                         guQADebugEffectPointInitFlags = 0;
    s32            siEffectsSuspendState = 0;    // dword_82FAD294 (Update's suspend / resume ladder)
    s32            siEffectsSuspendFrames = 0;   // dword_82FAD290 (the 5-frame wait in state 4)
    f32            sfLastUpdateTime = 0.0f;      // flt_82FAD28C (the last non-stalled update time)

    // flt_82001CC0 -- the 0.0f the timer branch loads when the sim timer is not running.
    // PrepareResources @0x8229D8A8: the five default tint weights (flt_8200DD40 == 0.2f) and
    // the default blend count (`li r9, 5`).
    const int KI_DEFAULT_TINT_BLEND_NUMBER = 5;

    // HandleConvoySlipStream @0x822926F8 loads off_82CDAE44 -> 0x8200D8C8.
    // Its hash 0x95B0EBB3 is in PARTICLES.BUNDLE; the old Instances/... path was not.
    // ARTIST holds the two names as pointer VARIABLES in .data (0x82CDAE44 -> 0x8200D8C8, 0x82CDAE48 -> 0x8200D870, no CRT
    // writer) and HandleConvoySlipStream reloads the first with `lwz r31, -0x51bc(r11)`: non-const pointers, so the XDK
    // reads them from memory instead of folding the literal. No DWARF symbol (X360-only): the names are ours.
    const char* KAC_SLIPSTREAM_EFFECT =
        "gamedb://burnout5/Burnout/Effects/SlipStream.lef.BurnoutFXLionEffectFile?ID=666262";
    const char* KAC_QA_EFFECT = "gamedb://burnout5/Burnout/Effects/QA.lef.BurnoutFXLionEffectFile?ID=361081";

    // The post-fx vault + colour-cube dictionary PrepareResources loads / acquires.
    // off_82CDB414 -- the default colour cube's gamedb path (the same literal
    // BrnEnvironmentManager::Prepare @0x827D4B3C names, "gamedb://burnout5/Playground/PostFx/ColourCubeDictionary/rgb_colourcube.tga.ImageFile?ID=217407").
    // The pool ids the two LoadBundle / AcquireResource pairs carry (`li r6, 7` / `li r6, 0xA`).
    const s32 KI_POSTFX_VAULT_POOL      = 7;
    const s32 KI_COLOUR_CUBE_DICT_POOL  = 10;
    // The receiver-queue event ids the ladders wait on.
    const s32 KI_EVENT_ACQUIRE_RESOURCE_RESPONSE = 4;

    // The visualfxsurface attribute layout HandleWheels / PostWorldPreparePrepare read
    // (the same offsets WheelStateMachine::Update reads its layers at; the two colours lead).
    const u32 KU_VFX_SKID_MARK_START_COLOUR = 0x00;   // Vector4 (lvx128 v1, r0, r11)
    const u32 KU_VFX_SKID_MARK_END_COLOUR   = 0x10;   // Vector4 (lvx128 v2, r11, r28 == +16)
    const u32 KU_VFX_SKID_MARK_TYPE_ID      = 0x58;   // s16   (`*(v31 + 88)`)
    // The visualfxsurface ref of a surface is the generated class's own accessor
    // (Attrib::Gen::surface::VisualFXSurface(), DWARF surface.h:226: an Attrib::RefSpec, the ref to the surface's
    // visualfxsurface collection, which the console hands `surfaceLayout + 16` to Attrib::Gen::visualfxsurface
    // @0x8227FC00); see visualfxsurface.h for the asm.
    const u32 KU_SURFACE_ID_SHIFT           = 4;      // (tag >> 4) & 0x3F
    const u32 KU_SURFACE_ID_MASK            = 0x3F;

    // ---- the contact-spark drains (2026-09-06) -------------------------------------------------
    // DWARF EffectsModule.cpp:99..:115, held at 0x8200DD04..0x8200DD1C.
    const f32 krSparksRaceCarVehicleMinPointVelocity                 = 6.70416689f;    // 15 mph
    const f32 krSparksRaceCarVehicleMaxPointVelocity                 = 44.6944427f;    // 100 mph
    const f32 krSparksRaceCarVehicleMinPointVelocitySpawnCountPerSec = 90.0f;
    const f32 krSparksRaceCarVehicleMaxPointVelocitySpawnCountPerSec = 360.0f;
    const f32 kfDetachedPartStressSparkStartThreshold = 0.004999999888241291f;
    const f32 kfHingedPartStressSparkStartThreshold   = 7.5f;
    const f32 kfImpactSmokeVelocityThreshold          = 5.0f;
    // flt_82004A20 / flt_82001DA0 -- the two |mVelocity| gates the detached-part drain uses to
    // pick its arm: above 10 m/s a spark contact, above 0.5 m/s (and part type 91) a dust burst.
    // ⭐ THE TWO EBodyParts IDS ProcessHingedPartContacts SPARKS ON ARE THE TWO EXHAUSTS
    // (`cmpwi r11, 0x54` / `0x55`). That is not this wave's inference: BrnDeformableObject_
    // Detach.cpp:188 already names 84/85 KI_BODY_PART_STRUCTURAL_A/B == "exhaust A/B", pinned
    // by the counter its own hinge logic guards being miNumAttachedExhausts. So this drain is
    // the EXHAUST-SCRAPE spark path specifically, not a general body-part one -- which is why
    // a wall-crash sweep measured 1,756 hinged contacts and ZERO past this filter: the parts
    // that ground were bumper / bonnet / grille. The general deformable-part grind is
    // ProcessCarDetatchedPartContacts' spark arm below, and that one does fire.
    const s32 KI_HINGED_SPARK_PART_EXHAUST_A = 84;
    const s32 KI_HINGED_SPARK_PART_EXHAUST_B = 85;
    // The one EBodyParts id ProcessCarDetatchedPartContacts routes to DUST instead of sparks
    // (`cmpwi cr6, r11, 0x5B`). Same FLAG as the pair above: the value is the console's.
    const s32 KI_DETACHED_DUST_PART_TYPE    = 91;
    // ---- the detached-part DUST arm (ProcessCarDetatchedPartContacts 0x82293150..0x8229333C) ----
    // flt_820054CC -- particles per second of scraping: the part's accumulator gains mDt * 20.0
    // each frame (`fmadds f0, f0, f26, f13`, f26 loaded at 0x8229304C).
    // flt_8200DD28 / flt_8200DD24 -- every velocity lane's jitter is Random() * 6.0 - 3.0
    // (`fmsubs f13, f13, f30, f29`: f30 at 0x82293000, f29 at 0x82293008), uniform in [-3, 3).
    // flt_82001DA0 / flt_8200DD40 -- the size scale is Random() * 0.5 + 0.2
    // (`fmadds f1, f0, f28, f27`: f28 at 0x82293054 -- the same cell as the 0.5 m/s speed gate --
    // f27 at 0x82293010).
    // flt_82001C98 -- the alpha every dust particle is spawned with (`fmr f3, f31`, f31 at 0x82293028).


    // ---- ProcessRaceCarContacts @0x82297C08 and its callees (FX-CRASHVFX 2026-09-24) ----------
    // K_VECFLOAT_TWOPI / K_VECFLOAT_DEGREES_TO_RADIANS / K_VECFLOAT_EPSILON / K_VECTOR3_1_0_1 (DWARF :308..:311)
    // are defined after the shower controllers below, where DWARF lists them.
    // 0x82181500 / 0x82181510 -- the identity rows (1,0,0,0) / (0,1,0,0) the world-grinding
    // shower crosses the contact normal with (rw::math::vpu::detail::gIVector's first two rows).
    // flt_8201371C -- the grinding-spark rate wobble's angular frequency: cos(time * 0.8 pi).
    // flt_8200DD4C / flt_820054CC -- the wobble's amplitude and centre: rate factor cos*5 + 20.
    // flt_82013720 -- 4.4694443 m/s (10 mph): the slowest car that grinds sparks (world and
    // vehicle), and the zero of the crash shower's size ramp.
    // flt_82013278 -- 6.7041669 m/s (15 mph): the crash shower's tangential-speed floor.
    // flt_820138A4 -- the crash shower's size slope: (|vt| - 4.4694443) * 0.0559353642.
    // flt_820138A0 / flt_82005574 -- the next crash shower comes Random() * 0.13000001 + 0.02 s later.
    // flt_82006530 / flt_8201387C -- the crash shower's spark count: size * 150 + 100.5 (fctidz).
    // flt_82002138 -- a surface's grinding scale (visualfxsurface +0x50) must be above 0.01, and a
    // debris burst's speed-ramped scale too.
    const u32 KU_VFX_GRINDING_SCALE = 0x50;   // f32 (`lfs f27, 0x50(r11)`)
    // flt_8200DD4C -- a crashing car sheds impact dust above 5 m/s ...
    // ... flt_82005548 -- at 2.5 particles per metre it travels while the contact lasts.
    // The dust's two randomisers, built on the stack at 0x82298954..0x822989B8: position in the
    // box [point - (1, 0, 1), point + (1, 1, 1)], velocity lanes in [(-6, 1, -6), (6, 4, 6)] with a
    // w lane in [0.05, 0.15] -- the share of the car's own velocity each particle inherits.
    // (f31 1.0, f29 0.0, f20 -6.0 = flt_820138A8, f21 6.0 = flt_8200DD28, f19 4.0 = flt_82004EF4,
    //  0.05 = flt_820047C8, 0.15 = flt_82004E58.)
    // flt_820138AC / flt_8200DD44 -- dust size Random() * 0.400000036 + 0.8 (the 0.4 is the image's
    // own 0x3ECCCCCE, i.e. 1.2f - 0.8f folded in single precision, NOT 0.4f).
    // flt_82001C98 -- the dust's alpha (`fmr f3, f31`).
    // flt_82001DA0 -- a random draw below 0.5 hands a takedown's debris to the lower-index car.

    // The debrisparams layout words ProcessRaceCarContacts and HandleShowtimeTrafficBounce still read by offset; the attribute names
    // are in debrisparams.h.
    const u32 KU_DEBRIS_EMITTER_HALF_EXTENTS = 0x00;   // Vector4  (`lvx128 v3, r0, r11`)
    const u32 KU_DEBRIS_BURST_INTERVAL       = 0x84;   // f32      (the caller's `lfs f0, 0x84(r11)`)

    // The shower controllers (DWARF :209..:289).
    // gSparkShowerControllerShowtimeBounce (:209) -- unk_82CDB020 <- thunk 0x82C4A260.
    const SparkShowerController gSparkShowerControllerShowtimeBounce =
    {
        { Vector4(-45.0f, 45.0f, -45.0f, 45.0f), Vector4(8.0f, 16.0f, 0.800000012f, 1.20000005f), Vector4(0.5f, 1.25f, 0.100000001f, 0.100000001f) },
        { Vector4(-80.0f, 80.0f, -80.0f, 80.0f), Vector4(8.0f, 32.0f, 0.800000012f, 1.20000005f), Vector4(0.75f, 1.75f, 0.5f, 0.5f) },
        0.0f, 44.6944427f, BrnParticle::Native::eSparkArray_Crashing
    };
    // gSparkShowerControllerWorldGrinding (:229) -- unk_82CDB090 <- thunk 0x82C4A398.
    const SparkShowerController gSparkShowerControllerWorldGrinding =
    {
        { Vector4(2.0f, 15.0f, -10.0f, 5.0f), Vector4(4.0f, 6.0f, 0.800000012f, 1.20000005f), Vector4(0.5f, 1.25f, 0.0f, 0.100000001f) },
        { Vector4(2.0f, 15.0f, -10.0f, 5.0f), Vector4(8.0f, 12.0f, 0.800000012f, 1.20000005f), Vector4(0.75f, 1.75f, 0.0f, 0.600000024f) },
        0.899999976f, 44.6944427f, BrnParticle::Native::eSparkArray_GrindingWorld
    };
    // gSparkShowerControllerVehicleGrinding (:249) -- unk_82CDB100 <- thunk 0x82C4A4E8.
    const SparkShowerController gSparkShowerControllerVehicleGrinding =
    {
        { Vector4(-15.0f, 15.0f, -10.0f, 5.0f), Vector4(4.0f, 6.0f, 0.800000012f, 1.20000005f), Vector4(0.5f, 1.25f, 0.100000001f, 0.100000001f) },
        { Vector4(-15.0f, 15.0f, -10.0f, 5.0f), Vector4(8.0f, 12.0f, 0.800000012f, 1.20000005f), Vector4(0.75f, 1.75f, 0.100000001f, 0.300000012f) },
        0.0f, 44.6944427f, BrnParticle::Native::eSparkArray_GrindingRaceCars
    };
    // gSparkShowerControllerCrashing (:269) -- unk_82CDB170 <- thunk 0x82C4A630.
    const SparkShowerController gSparkShowerControllerCrashing =
    {
        { Vector4(2.0f, 10.0f, -180.0f, 180.0f), Vector4(5.0f, 12.0f, 0.600000024f, 1.0f),         Vector4(0.5f, 1.25f, 0.0f, 0.100000001f) },
        { Vector4(2.0f, 15.0f, -180.0f, 180.0f), Vector4(8.0f, 20.0f, 0.600000024f, 1.20000005f), Vector4(0.75f, 1.75f, 0.0f, 0.200000003f) },
        2.0f, 44.6944427f, BrnParticle::Native::eSparkArray_Crashing
    };
    // gSparkShowerControllerJumpSparks (:289) -- unk_82CDB1E0 <- thunk 0x82C4A790 (FireJumpSparks' `addi r4, r10,
    // -0x4E20` at 0x82296BAC). The thunk leaves the array id at +0x68 zero: the world-grinding sparks.
    const SparkShowerController gSparkShowerControllerJumpSparks =
    {
        { Vector4(2.0f, 10.0f, 150.0f, 210.0f), Vector4(5.0f, 12.0f, 0.800000012f, 1.20000005f), Vector4(0.5f, 1.25f, 0.0f, 0.200000003f) },
        { Vector4(2.0f, 15.0f, 140.0f, 220.0f), Vector4(8.0f, 20.0f, 0.800000012f, 1.20000005f), Vector4(0.75f, 1.75f, 0.0f, 0.300000012f) },
        2.0f, 44.6944427f, BrnParticle::Native::eSparkArray_GrindingWorld
    };
    // DWARF EffectsModule.cpp:308..:311, in DWARF's order after the five controllers. Initializers, in ARTIST's
    // table order (slots 0x82CD02E4..0x82CD02F0):
    //   K_VECFLOAT_TWOPI              unk_82FAB8D0 <- thunk 0x82C4A8F8, splat of the float at 0x8200D970 (0x40C90FDB)
    //   K_VECFLOAT_DEGREES_TO_RADIANS unk_82FAC1F0 <- thunk 0x82C4A918, splat(0x3C8EFA35 @ 0x8200D964)
    //   K_VECFLOAT_EPSILON            unk_82FAC390 <- thunk 0x82C4A940, splat(0x3A83126F = 0.001 @ 0x82013F90)
    //   K_VECTOR3_1_0_1               unk_82FAC200 <- thunk 0x82C4A968, (1, 0, 1, 0): lfs 0x82001C98 / 0x82001CC0
    const VecFloat K_VECFLOAT_TWOPI(rw::math::fpu::TWO_PI);
    const VecFloat K_VECFLOAT_DEGREES_TO_RADIANS(0.0174532924f);
    const VecFloat K_VECFLOAT_EPSILON(0.00100000005f);
    const Vector3  K_VECTOR3_1_0_1(1.0f, 0.0f, 1.0f);

    // DWARF EffectsModule.cpp:66 -- CB4SparkSpawnParams, and its one instance
    // _gSparkSpawnParamsRaceCarVehicle (:104): IMAGE-initialised .data at 0x82CDB3E4 (no CRT
    // store site), read straight out of the image: 6.7041669 / 44.694443 m/s (15 / 100 mph),
    // 90 / 360 sparks per second.
    struct CB4SparkSpawnParams
    {
        f32 mrInputVelocityMin;       // :69
        f32 mrInputVelocityMax;       // :70
        f32 mrSpawnCountPerSecMin;    // :71
        f32 mrSpawnCountPerSecMax;    // :72

        // :77, inlined into HandleRaceCarRaceCarSparks (0x82290AC4..0x82290B18): nothing at or
        // below the minimum (a NaN speed fails `bgt` too) -- and then no dt multiply either; the
        // maximum rate at or above the maximum; a linear ramp (one fmadds) in between.
        f32 VelocityToSpawnCount(f32 lrInputVelocity, f32 lrTimestep) const
        {
            if (lrInputVelocity <= mrInputVelocityMin)
            {
                return 0.0f;
            }
            if (lrInputVelocity >= mrInputVelocityMax)
            {
                return mrSpawnCountPerSecMax * lrTimestep;
            }
            return ((lrInputVelocity - mrInputVelocityMin) / (mrInputVelocityMax - mrInputVelocityMin)
                    * (mrSpawnCountPerSecMax - mrSpawnCountPerSecMin) + mrSpawnCountPerSecMin) * lrTimestep;
        }
    };
    CB4SparkSpawnParams _gSparkSpawnParamsRaceCarVehicle = {
        krSparksRaceCarVehicleMinPointVelocity, krSparksRaceCarVehicleMaxPointVelocity,
        krSparksRaceCarVehicleMinPointVelocitySpawnCountPerSec, krSparksRaceCarVehicleMaxPointVelocitySpawnCountPerSec };


    // ARTIST VMX dot, reciprocal-estimate refinements, and lane operations.
    f32 Dot3(const Vector3& a, const Vector3& b)
    {
        return __vmsum3fp(a.mV, b.mV).x;
    }

    f32 RefinedRsqrt(f32 x)
    {
        const __vector4 value = VecFloat(x).mV;
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        __vector4 estimate = __vrsqrtefp(value);
        __vector4 error = __vnmsubfp(value, __vmulfp(estimate, estimate), one);
        estimate = __vmaddfp(__vmulfp(estimate, half), error, estimate);
        error = __vnmsubfp(value, __vmulfp(estimate, estimate), one);
        return __vmaddfp(__vmulfp(estimate, half), error, estimate).x;
    }

    f32 RefinedRecip(f32 x)
    {
        const __vector4 value = VecFloat(x).mV;
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        __vector4 estimate = __vrefp(value);
        estimate = __vmaddfp(estimate, __vnmsubfp(estimate, value, one), estimate);
        return __vmaddfp(estimate, __vnmsubfp(estimate, value, one), estimate).x;
    }

    f32 GuardedLength3(const Vector3& v)
    {
        const __vector4 squared = __vmsum3fp(v.mV, v.mV);
        const __vector4 zero = __vspltisw(0);
        return __vsel(__vmulfp(squared, VecFloat(RefinedRsqrt(squared.x)).mV), zero, __vcmpeqfp(squared, zero)).x;
    }

    Vector3 Scale4(const Vector3& v, f32 scale)
    {
        return Vector3(__vmulfp(v.mV, VecFloat(scale).mV));
    }

    Vector3 Negate4(const Vector3& v)
    {
        const __vector4 sign = __vslw(__vspltisw(-1), __vspltisw(-1));
        return Vector3(__vxor(v.mV, sign));
    }

    // `fctidz` + `stfiwx`: the LOW WORD of a 64-bit truncation (NaN -> 0x8000000000000000 -> 0).
    u32 FctidzLowWord(f32 value)
    {
        u32 result;
        __stfiwx(__fctidz(value), 0, &result);
        return result;
    }

    // The debrisparams layout block. debrisparams inherits Attrib::Instance PRIVATELY and exposes no
    // accessor; the C-style cast to the private base is the one conversion the language allows
    // for that ([expr.cast]/4), and it is exactly the console's `lwz r11, 4(r10)`.
    const u8* DebrisParamsLayout(const Attrib::Gen::debrisparams& lrParams)
    {
        return static_cast<const u8*>(((const Attrib::Instance&)lrParams).GetLayoutPointer());
    }

    f32 LayoutFloat(const u8* lpLayout, u32 luOffset)
    {
        return *reinterpret_cast<const f32*>(lpLayout + luOffset);
    }
    // The visualfxsurface words the two drains read past the skid block: +0x4F is the bool the
    // detached-part arm gates its HandleSparkContacts call on, +0x54 is the f32 both drains pass
    // as HandleSparkContacts' fifth float. ⚠ FLAG -- the NAMES are the consumers', not the
    // schema's (AttribSys keys by hash and the shipped schema carries no strings); what is
    // recovered is the offset and the role.
    const u32 KU_VFX_SPARKS_ENABLED         = 0x4F;   // bool  (`lbz r10, 0x4F(r11)`)

    inline s16 ReadS16(const void* lpBase, u32 luOffset)
    {
        return *reinterpret_cast<const s16*>(reinterpret_cast<const u8*>(lpBase) + luOffset);
    }
    // [diag] the raw-word view the [skid-bind] record dump prints.
    inline u32 ReadU32(const void* lpBase, u32 luOffset)
    {
        return *reinterpret_cast<const u32*>(reinterpret_cast<const u8*>(lpBase) + luOffset);
    }
    inline Vector4 ReadVector4(const void* lpBase, u32 luOffset)
    {
        return *reinterpret_cast<const Vector4*>(reinterpret_cast<const u8*>(lpBase) + luOffset);
    }

    // The bit of muStuntActionComplete the convoy arm tests (cmplwi r11, 0x400 after the and, 0x822973C4).
    const u32 KU_STUNT_IN_PROGRESS_SLIPSTREAM = 0x80;   // the same test on the in-progress record's first word (cmplwi r11, 0x80, 0x822972F8)
    const u32 KU_STUNT_COMPLETE_SLIPSTREAM    = 0x400;
}

// =============================================================================
// LoadNativeParticleParams  @0x82290510  (DWARF :588) -- 102 instructions.
//   Twelve {array index, collection key} pairs, built on the stack in index order
//   (0x8229051C..0x82290610): for each, StringToKey the literal, resolve it under the
//   nativeparticleparams class (0x43DA904B_E836238A -- lis/ori/insrdi at 0x82290624..38),
//   wrap it in an Attrib::Instance (DefaultDataArea(0x90) when the collection carries none)
//   and hand it to maSimpleParticles[index].UpdateParams (`mulli 160` + 0x23350 ==
//   mParticleModule +0xA80, maSimpleParticles +0x228D0). Array 0 (eParticleArray_None) is
//   never updated -- the table starts at 1.
//   BODIED 2026-09-24 (FX-CRASHVFX): it used to announce itself because UpdateParams had
//   no body; the attrib class it builds is Attrib::Gen::nativeparticleparams (new header).
// =============================================================================
// DecFIGS EffectsModule.cpp:581 and ARTIST's stack table at 0x82290538..0x82290610.
struct KeyToEnum
{
    BrnParticle::Native::ENativeParticleType mID;
    const char* mKey;
};

// =================================================================================================
// ⭐⭐⭐ THE RACE-CAR CONTACT DRAIN AND ITS SHOWERS -- FX-CRASHVFX 2026-09-24.
//
// ProcessRaceCarContacts @0x82297C08 drains the race-car contact queue (or, in replay playback, the
// recorded contacts) and turns each contact into what a player SEES at a hit:
//   not crashing, against the world   -> world-grinding sparks (BurstAccumulator-paced shower);
//   not crashing, against a race car  -> vehicle-grinding sparks + a spark burst off the contact,
//                                        and in the two Road Rage modes the takedown debris burst;
//   not crashing, against traffic     -> vehicle-grinding sparks + the contact spark burst;
//   CRASHING, against world/car/traffic -> the big crash spark shower (100..250 sparks);
//   CRASHING, anything                -> a debris burst (crashing debris params);
//   CRASHING, against the world, > 5 m/s -> CRASH IMPACT DUST, 2.5 simple particles per metre.
// Its callees -- DoSparkShower, HandleRaceCarRaceCarSparks, HandleVehicleVehicleSparks,
// HandleBurstDebris -- and the two particle-module producers behind them (SpawnSparkShowerFromPoint,
// FireDebrisBurst) had no bodies; every one is below / in ParticleModule.cpp, straight from its asm.
// =================================================================================================

namespace
{


    // The effects serialiser's car-contact table, which ProcessRaceCarContacts reads (the count, in
    // playback) and appends to (while recording) INLINE -- the layout class publishes these offsets
    // and has no accessor for either. 0x82297C80 `lwz r10, 0x34(r3)`; 0x82297F4C..0x82297FC4.
    typedef BrnReplays::EffectsSerialiserStaticLayout EffectsStaticLayout;
    CGS_STATIC_ASSERT((sizeof(EffectsStaticLayout) == 0x12B0), "Effects replay layout size");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, mShowtimeBouncePosition) == 0x10), "Bounce position offset");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, mNumGlassEvents) == 0x30), "Glass count offset");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, mNumCarContacts) == 0x34), "Contact count offset");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, maContactEntityA) == 0xD30), "Contact entity A offset");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, maContactNormals) == 0xEB0), "Contact normals offset");
    CGS_STATIC_ASSERT((offsetof(EffectsStaticLayout, maContactPoints) == 0x10B0), "Contact points offset");




    // The two identity rows (0x82181500 / 0x82181510) the world-grinding frame crosses the normal with.
    Vector3 AxisX() { return Vector3(1.0f, 0.0f, 0.0f); }
    Vector3 AxisY() { return Vector3(0.0f, 1.0f, 0.0f); }


}

Vector4 SparkShowerController::GetLateralAngleMinMaxForwardAngleMinMax(VecFloat lvSize) const
{
    return Lerp(mSmallArgs.mLateralAngleMinMaxForwardAngleMinMax,
                mLargeArgs.mLateralAngleMinMaxForwardAngleMinMax, lvSize);
}

Vector4 SparkShowerController::GetSpawnVelocityMinMaxInheritedVelocityMinMax(VecFloat lvSize) const
{
    return Lerp(mSmallArgs.mSpawnVelocityMinMaxInheritedVelocityMinMax,
                mLargeArgs.mSpawnVelocityMinMaxInheritedVelocityMinMax, lvSize);
}

Vector4 SparkShowerController::GetSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ(VecFloat lvSize) const
{
    return Lerp(mSmallArgs.mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ,
                mLargeArgs.mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ, lvSize);
}

// =================================================================================================
// ⭐⭐⭐ THE GLASS SMASH -- FX-CRASHVFX 2026-09-25.
//
// EffectsModule::HandleGlassSmashEventsForAllCars @0x82297420 (DWARF EffectsModule.cpp:2792) drains the
// deformation system's glass queue -- DeformationOutputInterface::mGlassSmashOrCrackQueue (+0x1AF0), or the
// replay's recorded copy while a replay plays. Every pane that went SMASHED (meNewState 2 and
// mbDontPlaySmashEffect clear) gets:
//   1. a GLASS DEBRIS burst over the pane, BurstAreaEmitParticles @0x82292160 (DWARF :2559) into
//      eDebrisArray_Glass: 320 pieces per unit of pane area (flt_820137D4), sizes 1.0..1.75 (flt_82001C98 /
//      flt_82004F68). Only for a TRAFFIC car's pane (entity type 2), or a RACE car's (type 1) while that car
//      is crashing (its ActiveRaceCarData eARDFlagIsCrashing: `lhzx` this+0x2C520 + index*0x180, bit 1);
//   2. up to three 'Glass_shattering' LION effects (mGlassSmashManager.FireGlassEffect), the count
//      floor(min(area * 3, 3) + 0.5) (flt_8200DD24, both), spaced along the pane's longer midline, each
//      turned about the pane normal by a random angle in [-3.14, 3.14) (flt_820137D8 / flt_820137DC through
//      the TrigBaseFunctions5 sin/cos, Utils::SinCosCycles);
// and after the queue mGlassSmashManager.UpdateVehicleEffectPositions re-seats the live shatter effects on
// their cars. While RECORDING, each handled pane is appended to the replay layout (SetGlassEventData
// @0x8227ED88); while PLAYING, the layout's panes replace the queue (GetGlassEventData @0x82287A48).
//
// ⚠ THE REPLAY ACCESSORS ARE CALLED AS DECLARED (the Replays tree is not this lane's). The console passes
// SetGlassEventData the four corners AND the pane normal and velocity (it packs the normal into the corners'
// w lanes, 0x8227EE70..0x8227EEB8, and the velocity into +0x260, 0x8227EECC); the declaration takes four
// opaque corner pointers, so a recorded pane loses both, and GetGlassEventData hands back the first corner's
// record as the normal instead of rebuilding it (vperm unk_82CDB450). Live play never reads the layout; a
// played-back smash has the wrong normal and velocity on PC until those two accessors are fixed
// (scratch/CRASHPARITY_0922/FOLLOWUPS.md).
// =================================================================================================
namespace
{
    // ---- HandleGlassSmashEventsForAllCars' literals ----

    Vector3 Add4(const Vector3& a, const Vector3& b) { return Vector3(__vaddfp(a.mV, b.mV)); }
    Vector3 Sub4(const Vector3& a, const Vector3& b) { return Vector3(__vsubfp(a.mV, b.mV)); }
    Vector3 Mul4(const Vector3& a, const Vector3& b) { return Vector3(__vmulfp(a.mV, b.mV)); }
    Vector3 MaddSplat4(const Vector3& a, f32 b, const Vector3& c)
    {
        return Vector3(__vmaddfp(a.mV, VecFloat(b).mV, c.mV));
    }
    Vector3 MakeVector3(f32 x, f32 y, f32 z, f32 w)
    {
        const __vector4 lanes = { x, y, z, w };
        return Vector3(lanes);
    }

    // The replay layout's glass-event count (+0x30), which the drain reads INLINE while playing back
    // (`lwz r15, 0x30(r3)` at 0x822974B0) -- the layout class publishes the offset and has no accessor.
    s32 NumRecordedGlassEvents(const EffectsStaticLayout* layout)
    {
        return layout->mNumGlassEvents;
    }

    // [DIAG] BRN_GLASS_DIAG=1 -- NOT IN THE X360 BINARY. DELETE-WHEN-STABLE. One capped line per glass event
    // the drain reads (cracked panes included), naming the pane's car, its state and what the drain did with
    // it: the debris burst (emit) and the number of shatter effects.
}

// =================================================================================================
// ⭐⭐⭐ THE SHOWTIME BOUNCE -- FX-CRASHVFX 2026-09-25 (item 5).
//
// EffectsModule::HandleShowtimeTrafficBounce @0x82292808 (DWARF EffectsModule.cpp:2672..:2771). HandleGameActions
// runs it for every E_ACTION_JUST_BOUNCED (144) record -- a Showtime bounce -- and Update runs it with no record in
// replay playback when the recorded frame carries one (the static layout's +0x07 byte). It fires when the bounce
// landed ON A CAR with a good impact (the record's mbOnCar +0x21 and mbGoodImpact +0x23), or always in playback, and
// only if the last one was at least 0.5 s ago (flt_82001DA0; `fcmpu ; blt`, so a NaN gap fires). Then the player's
// wreck bursts where it hit:
//   * THE CONTACT FRAME: y up (unk_82181510), x and z turned about it by a random angle RandomVecFloat() x
//     K_VECFLOAT_TWOPI (unk_82FAB8D0 = 6.2831855, CRT thunk 0x82C4A8F8), through the TrigBaseFunctions5 sin / cos:
//     x = X sin + Z cos (one fused vmaddfp128), z = Z sin - X cos, w = the contact point. Playback reads the point
//     and the angle from the static layout (+0x10 / +0x20); recording writes both there and raises +0x07.
//   * ParticleModule::FireDebrisBurst at the point, scale 1.0 (flt_82001C98): the player's crash debrisparams
//     (mCrashingDebrisParams +0x2D388, its emitter half extents at layout +0x00), the camera position, the car's
//     velocity and its colour.
//   * BurstAreaEmitParticles over the 2 x 2 pane w -+ x -+ z, facing up: GLASS debris (`li r5, 4`), sizes
//     1.25 .. 2.75 (flt_820092CC / flt_82013104), 100 per unit of area (flt_820049E0), the car's velocity inherited.
//   * DoSparkShower gSparkShowerControllerShowtimeBounce (unk_82CDB020) on the contact frame: RandomUInt(150, 300)
//     sparks, drawn FIRST, then a RandomVecFloat() size lerp; ground height -1000 (flt_8200D4F8).
//   * The 'ExploShort' LION effect in the next of three round-robin slots. The slot's old effect is stopped first.
//     The new one is placed on the contact frame with the car's velocity and a RandomFloat() state blend, and only
//     then does the slot advance. The time is stored whether or not the effect resolved.
// =================================================================================================
namespace
{
    // ---- HandleShowtimeTrafficBounce's literals ----
    // luSmallBurstSize / luLargeBurstSize (:2746 / :2747): the reduction is `% 151` (the magic 0x36406C81 and
    // `mulli r11, r11, 0x97` at 0x82292D84 / 0x82292DF4) plus 150 (`addi r8, r11, 0x96` at 0x82292E10).
    const s32 KI_SHOWTIME_BOUNCE_SMALL_BURST    = 150;
    const s32 KI_SHOWTIME_BOUNCE_LARGE_BURST    = 300;
    // :2769 KAC_SHOWTIME_BOUNCE_EFFECT -- the string at 0x820130B0.
    // The static layout's showtime words. Playback reads them at 0x82292AD4 / 0x82292AD8; recording writes them at
    // 0x82292B8C / 0x82292B90 and then the +0x07 byte at 0x82292B94. The layout class publishes only +0x07.
    const u32 KU_SHOWTIME_BOUNCE_LAYOUT_POSITION = 0x10;
    const u32 KU_SHOWTIME_BOUNCE_LAYOUT_ANGLE    = 0x20;

    // [DIAG] BRN_BOUNCE_VFX_DIAG=1 -- NOT IN THE X360 BINARY, capped at KU_EFFECTS_DIAG_MAX_LINES. One line per call:
    // the time and the last one, the record's mbOnCar / mbGoodImpact (-1 without a record), the replay mode, and the
    // verdict -- `too-soon`, `no-vehicle-impact`, or `fired` with the contact point, the angle, the spark count and
    // the LION slot, its handle and whether it resolved.


}
}

namespace BrnEffects
{

// =============================================================================
// Construct  @0x8228FE98  (DWARF EffectsModule.cpp:335)
// =============================================================================
void EffectsModule::Construct()
{
    CgsModule::ModuleSingleBuffered::Construct();

    meReleaseStage  = E_RELEASESTAGE_DONE;       // +0x23C = 2
    mePrepareStage  = E_PREPARESTAGE_START;      // +0x238 = 0
    gpEffectsModule = this;                      // off_82FAB594
    meResourceStage = E_RESOURCESTAGE_START;     // +0x240 = 0

    // The receiver queue: capacity 2048, align 16, buffer = its own storage, then Clear.
    mReceiverQueue.Construct();

    // The embedded particle module's Construct (vtable slot 0 through +0xA80).
    mParticleModule.Construct();

    // The pseudo-random generator: the inlined LCG priming (seed 0x1AD0891B, buffer[0] =
    // 1.0f, seven AddRandomFloatToBuffer steps) that CgsNumeric::Random::Construct spells out.
    mRandom.Construct();

    mDebugComponent.Construct(this);
    mResetAttribs = false;

    for (s32 liIndex = 0; liIndex < static_cast<s32>(KU_NUM_ACTIVE_RACE_CARS); ++liIndex)
    {
        ActiveRaceCarData& lActiveRaceCarData = maActiveRaceCarData[liIndex];
        lActiveRaceCarData.Construct();
        mafTimeUntilNextDebrisBurst[liIndex] = 0.0f;
        mafTimeUntilNextSparksBurst[liIndex] = 0.0f;
        for (s32 liDebrisType = 0; liDebrisType < 6; ++liDebrisType)
            mafCrashingTrailAccumulators[liIndex][liDebrisType] = 0.0f;
    }

    meCurrentGameMode  = BrnGameState::GameStateModuleIO::E_MODE_NONE;   // +0x2D340 = -1
    mbEventIntroActive = false;                                          // +0x2D344 = 0

    mCrashTriangleCache.Construct();
    mGlassSmashManager.Construct(&mParticleModule);   // the inlined 8-slot init (+0x2F280..)

    mEffectInstanceHandle = 0xFFFFFFFFu;              // +0x228
    mQAEffectHandle       = 0xFFFFFFFFu;              // +0x22C
    for (u32 luCount = 0; luCount < KU_MAX_SHOWTIME_BOUNCE_EFFECTS; ++luCount)
        maShowtimeBounceEffectHandles[luCount] = 0xFFFFFFFFu;   // +0x2F510..
    muNextShowtimeBounceEffect     = 0;               // +0x2F51C
    mfLastShowtimeBounceEffectTime = 0.0f;            // +0x2F520
    for (u32 luJunkyardVfx = 0; luJunkyardVfx < KU_MAX_JUNKYARD_VFX; ++luJunkyardVfx)
        maJunkyardEffectHandles[luJunkyardVfx] = 0xFFFFFFFFu;    // +0x2F524..
    muSlipStreamEffectHandle = 0xFFFFFFFFu;           // +0x2F54C

    mEffectsSerialiser.Construct();                   // +0x2F550 (id 8, "Effects", 4816 / 4784)

    mbIsNewModule = true;                             // `this->field_4 = 1`
}

// =============================================================================
// Prepare  @0x8229E690  (DWARF :415)
//   The five-stage prepare ladder. Every "still preparing" exit copies the particle
//   module's staged resource requests into the effects OUTPUT buffer's resource request
//   interface (SetResourceRequestInterface), which the loading spine
//   (LoadingScriptedState::LoadEffectsModule @0x823E7820) forwards into the GameData pump.
// =============================================================================
bool EffectsModule::Prepare(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                            CgsModule::IOBufferStack* lpUpdateOutputBufferStack,
                            EffectsIO::OutputBuffer* lpOutputBuffer)
{
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mePrepareStage = E_PREPARESTAGE_START;
        mReceiverQueue.Clear();
        mDebugComponent.Register();
        // fall through
    case E_PREPARESTAGE_MANAGER:
    {
        mePrepareStage = E_PREPARESTAGE_MANAGER;
        if (!CgsModule::ModuleSingleBuffered::Prepare())
            return false;

        // The "Particles" prepare output (the CgsModuleIOHelper create/destroy pair): the
        // particle module's Prepare gets it beside the allocator list; if it is still
        // preparing, its staged requests ride out through our output buffer.
        CgsModule::IOHelper<BrnParticle::ParticleIO::PrepareOutputBuffer> lpParticleOutputBuffer(
            lpUpdateOutputBufferStack, "Particles");

        // ⚠ TWO arguments (corrected 2026-09-02): the console's own call site is
        // `mr r4,r29; mr r5,r30; lwz r11,0x40(vtbl); bctrl` @0x8229E73C -- r5 IS the
        // "Particles" prepare output buffer, and the FIGS DWARF (:422) declares the pair.
        if (!mParticleModule.Prepare(lpAllocatorList, lpParticleOutputBuffer))
        {
            lpOutputBuffer->LockForWrite();
            lpOutputBuffer->SetResourceRequestInterface(lpParticleOutputBuffer->GetResourceRequestInterface());
            lpOutputBuffer->UnlockForWrite();
            return false;
        }
    }
        // fall through
    case E_PREPARESTAGE_RESOURCES:
    {
        mePrepareStage = E_PREPARESTAGE_RESOURCES;
        if (!PrepareResources(lpOutputBuffer))
            return false;

        Attribute::Key lAssetKey;
        const char* laSparkID[KU_NUM_SPARK_PARAMS] = { "376835", "376836", "376837", "554431" };
        for (s32 lnCount = 0; lnCount < static_cast<s32>(KU_NUM_SPARK_PARAMS); ++lnCount)
        {
            lAssetKey = Attrib::StringToKey(laSparkID[lnCount]);
            mSparkParams[lnCount] = Attrib::Gen::sparkeffect(lAssetKey, 0);
        }
        lAssetKey = Attrib::StringToKey("383338");
        mCrashingDebrisParams = Attrib::Gen::debrisparams(lAssetKey, 0);
        lAssetKey = Attrib::StringToKey("595518");
        mRoadRageDebrisParams = Attrib::Gen::debrisparams(lAssetKey, 0);
        lAssetKey = Attrib::StringToKey("608203");
        mAIRaceCarCrashingTrailDebris = Attrib::Gen::debrisparams(lAssetKey, 0);
        lAssetKey = Attrib::StringToKey("601979");
        mJunkYardLocatorsData = Attrib::Gen::junkyardlocators(lAssetKey, 0);

        LoadNativeParticleParams();

        for (s32 lnCount = 0; static_cast<s32>(KU_NUM_SPARK_PARAMS) > lnCount; ++lnCount)
        {
            mParticleModule.UpdateSparkParams(static_cast<BrnParticle::Native::ESparkArrayID>(lnCount),
                                              mSparkParams[lnCount].GravityStrength(),
                                              mSparkParams[lnCount].BounceStrength(),
                                              mSparkParams[lnCount].MotionBlurTime(),
                                              mSparkParams[lnCount].SparkRadius(),
                                              mSparkParams[lnCount].DragDuration(),
                                              mSparkParams[lnCount].DragInitialVelocityScale(),
                                              mSparkParams[lnCount].DragTerminalVelocityScale(),
                                              mSparkParams[lnCount].Colour(3),   // the last colour first, as ARTIST copies them
                                              mSparkParams[lnCount].Colour(2),
                                              mSparkParams[lnCount].Colour(1),
                                              mSparkParams[lnCount].Colour(0),
                                              mSparkParams[lnCount].Lifetimes(),
                                              mSparkParams[lnCount].SparkTextureName());
        }

        Attrib::SetEditNotifier(&EffectsModule::OnAttribEdit);
    }
        // fall through
    case E_PREPARESTAGE_POST_PREPARE_PREPARE:
    {
        mePrepareStage = E_PREPARESTAGE_POST_PREPARE_PREPARE;

        {
            CgsModule::IOHelper<BrnParticle::ParticleIO::PrepareOutputBuffer> lpParticleOutputBuffer(
                lpUpdateOutputBufferStack, "Particles");
            if (!mParticleModule.PostPreparePrepare(lpParticleOutputBuffer))
            {
                lpOutputBuffer->LockForWrite();
                lpOutputBuffer->SetResourceRequestInterface(lpParticleOutputBuffer->GetResourceRequestInterface());
                lpOutputBuffer->UnlockForWrite();
                return false;
            }
        }
    }
        // fall through
    case E_PREPARESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_START;
        mePrepareStage = E_PREPARESTAGE_DONE;
        return true;
    default:
        CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 556);   // EffectsModule.cpp:556
        return false;
    }
}

// =============================================================================
// PostWorldPreparePrepare  @0x822902F0  (DWARF :556)
//   The loading spine's LoadWorldCollision tail: re-point the surface list at the
//   world's surfacelist collection, sanity-check surface 1's leading vector, then push
//   every surface's skid-mark colour pair into the trail system.
// =============================================================================
void EffectsModule::PostWorldPreparePrepare()
{
    // ⭐⭐ THE COLLECTION KEY IS "340654", AND THE ZERO THAT STOOD HERE EMPTIED THE SURFACE LIST.
    //
    //   BrnEffects::EffectsModule::PostWorldPreparePrepare @0x822902F0
    //       CollectionWithDefault = Attrib::FindCollectionWithDefault(-2051685132, qword_82FAB7A8);
    //       Attrib::Instance::Change(a1 + 185288, CollectionWithDefault);
    //   and qword_82FAB7A8's ONE writer is a dynamic initialiser:
    //       sub_82C4A1F8:  qword_82FAB7A8 = Attrib::StringToKey("340654");
    // -- a literal, not a runtime value. (-2051685132 == 0x85B5C4F4 is the low word of
    // surfacelist::KU_SURFACELIST_CLASS_KEY, which ChangeWithDefault already passes, so the
    // collection key is the only argument that was ever missing.)
    //
    // The FLAG that stood here said the key "is not modelled on the host" and passed 0, which
    // resolves the class's DEFAULT collection. MEASURED CONSEQUENCE (run 15, BRN_SKID_PROBE,
    // the probe extended to print the surface count and whether the lookup resolved):
    //     [skid] ... surf=1/0 ref=0 en=0 skid=0.0440 > thr=0.0000 type=0 ready=1
    //     [skid] ... surf=2/0 ref=0 en=0 skid=0.0452 > thr=0.0000 type=0 ready=1
    //     324 lines, every one of them, across both surfaces the wheels touched
    // -- `/0` is Num_Surfaces() and `ref=0` is Surfaces(id) returning null. The list was EMPTY.
    // HandleWheels then took the console's own `Attrib::DefaultDataArea(24)` fallback, whose
    // area is ZEROED, so SkidMarksEnabled read false, the threshold read 0.0 and the type read
    // 0 -- three adjacent zeros that look exactly like a surface with skid marks switched off.
    // A "count 0 / empty array" defect wearing the costume of a design decision.
    //
    // It also silently disabled the loop below: Num_Surfaces() == 0 means
    // TrailSystem::UpdateTrailType never ran for any surface, so even a segment that HAD been
    // laid would have drawn with the trail types' construct-time colours.
    // No result is kept: ChangeWithDefault is void (DWARF attribsys.h:498 / surfacelist's own member).
    mSurfaceList.ChangeWithDefault(BrnWorld::K_SURFACE_LIST_KEY);

    // ⭐⭐ THE BOOT FAULT OF RUNS 17/18 WAS NOT HERE, AND IT WAS NOT AN ASSET/LOADER GAP.
    // The note that stood here said "FindCollectionWithDefault(surfacelist, StringToKey(
    // \"340654\")) resolved to NOTHING on this build" and guarded on Change()'s return value.
    // Both halves were wrong:
    //   * Attrib::Instance::Change @0x8280D1A8 has no result at all (DWARF attribsys.h:496 is
    //     void, and the body keeps no value), so `Change(...) == 0` was never a test of
    //     whether the resolve succeeded.
    //     That is why the guard "did not fire".
    //   * The record IS in the shipped data: SURFACELIST.BIN carries a CollectionLoadData
    //     with mKey = B96A0FF96535775A (= StringToKey("340654")), mClass = 42C25F4985B5C4F4
    //     (= StringToKey("surfacelist")) and one entry, key 0ADCE56EF3DA7F1F (= "Surfaces"),
    //     type Attrib::RefSpec -- and the bundle loads (BrnGame.log: "LoadBundle
    //     'surfacelist.bin' -> pool 7: 1 resources").
    // The real fault was the visualfxsurface constructor in the loop below taking an
    // Attrib::Collection* where the console passes an Attrib::RefSpec -- see visualfxsurface.h.
    //
    {
        // The class reference of surface 1 must have a layout behind it: its first vector is never zero.
        Attrib::Gen::surface lSampleSurface(const_cast<Attrib::Collection*>(mSurfaceList.Surfaces(1).GetCollection()));
        Vector4 lSampleColour = *static_cast<const Vector4*>(lSampleSurface.GetAttributeData());
        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lSampleColour), "Surface list appears to be corrupt", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 573);
    }

    // [skid-bind] ONE LINE PER SURFACE on the FIRST pass only, printing BOTH SIDES of every
    // pointer this loop follows. The question it answers is the one the per-frame gate line
    // cannot: with Num_Surfaces() == 20, ref=1 and a real threshold of 0.3, `en=0` on every
    // surface could equally be (a) authored -- these surfaces genuinely have skid marks off --
    // or (b) all 20 resolving to ONE shared block (the class's default layout), which would
    // make every surface read identically whatever the data says. DISTINCT vfxLayout pointers
    // settle it in favour of (a); identical ones convict the resolve.


    for (u32 luSurface = 0; luSurface < static_cast<u32>(mSurfaceList.Num_Surfaces()); ++luSurface)
    {
        Attrib::Gen::surface lSurface(const_cast<Attrib::Collection*>(mSurfaceList.Surfaces(luSurface).GetCollection()));
        // The visualfxsurface REF embedded in the surface layout at +0x10 (console:
        // `visualfxsurface(v49, v52 + 16, 0)` with v52 == the surface instance's
        // mpAttributeData, into the ctor whose Instance overload is sub_8280A248).
        const Attrib::RefSpec& lrVfxRef = lSurface.VisualFXSurface();
        Attrib::Gen::visualfxsurface lVfx(lrVfxRef, 0);
        const void* lpVfxData = lVfx.GetAttributeData();



        mParticleModule.TrailSystem().UpdateTrailType(
            ReadS16(lpVfxData, KU_VFX_SKID_MARK_TYPE_ID),
            ReadVector4(lpVfxData, KU_VFX_SKID_MARK_START_COLOUR),
            ReadVector4(lpVfxData, KU_VFX_SKID_MARK_END_COLOUR));
    }

}

void EffectsModule::LoadNativeParticleParams()
{
    using namespace BrnParticle::Native;
    const KeyToEnum laNativeSimple[12] =
    {
        { eParticleArray_ImpactSmoke,      "504146" },
        { eParticleArray_CrashImpactDust,  "504147" },
        { eParticleArray_SkidSmokeNormal,  "554556" },
        { eParticleArray_SkidSmokeGravel,  "554558" },
        { eParticleArray_SkidSmokeDirt,    "554557" },
        { eParticleArray_SkidSmokeSand,    "554559" },
        { eParticleArray_SkidSmokeGrass,   "561481" },
        { eParticleArray_SkidSmokeNormal2, "561868" },
        { eParticleArray_SkidSmokeGravel2, "561870" },
        { eParticleArray_SkidSmokeDirt2,   "561869" },
        { eParticleArray_SkidSmokeSand2,   "561872" },
        { eParticleArray_SkidSmokeGrass2,  "561871" },
    };

    for (s32 lnCount = 0; lnCount < 12; ++lnCount)
    {
        const Attribute::Key lAssetKey = Attrib::StringToKey(laNativeSimple[lnCount].mKey);
        const Attrib::Gen::nativeparticleparams lParams(lAssetKey, 0);
        mParticleModule.maSimpleParticles[laNativeSimple[lnCount].mID].UpdateParams(lParams);
    }
}

// =============================================================================
// PrepareResources  @0x8229D8A8  (DWARF :632)
//   The post-fx vault / default colour-cube acquire ladder, driven under the effects
//   output buffer's write lock. Returns true only at stage DONE.
//
//   stage 0  LoadBundle(pool 7, "PostFx/postfxvault.bin") + LoadBundle(pool 10,
//            "PostFx/colourcubedictionary.bin") into the output's resource request
//            queue (our receiver queue is the reply target) -> stage 1
//   stage 1  wait for BOTH load replies (count > 1); then queue the two
//            AcquireResourceRequests (event id 1 / pool 7 / id = hash|7<<32,
//            event id 2 / pool 10 / id = hash|10<<32), Clear -> stage 2
//   stage 2  wait for both acquire replies; the FIRST reply's handle is the schema /
//            vault handle (mSchemaResourceHandle) -> RegisterVault(vault, event 1,
//            RESIDENT); the SECOND reply's main-memory pointer is the default colour
//            cube -> the post-fx tint seed (5 cubes, weight 0.2 each, blend number 5);
//            Clear -> stage 3
//   stage 3  wait for the RegisterVault reply (count > 0), Clear -> stage 4
//   stage 4  done.
// =============================================================================
bool EffectsModule::PrepareResources(EffectsIO::OutputBuffer* lpOutputBuffer)
{
    typedef CgsResource::Events::AcquireResourceResponse AcquireResponse;

    lpOutputBuffer->LockForWrite();
    bool lbDone = false;

    switch (meResourceStage)
    {
    case E_RESOURCESTAGE_START:
        lpOutputBuffer->GetResourceRequestInterface()->LoadBundle(
            &mReceiverQueue, 1, KI_POSTFX_VAULT_POOL, "PostFx/postfxvault.bin", false);
        lpOutputBuffer->GetResourceRequestInterface()->LoadBundle(
            &mReceiverQueue, 2, KI_COLOUR_CUBE_DICT_POOL, "PostFx/colourcubedictionary.bin", false);
        meResourceStage = E_RESOURCESTAGE_LOADING_VAULT;
        // fall through
    case E_RESOURCESTAGE_LOADING_VAULT:
        if (mReceiverQueue.GetCount() > 1)
        {
            // The two acquire records. The X360 builds each one inline; that inline
            // expansion IS RequestInterface<N>::AcquireResource (mpUser@0, miEventId@4,
            // miPoolId@8, mResourceId@0x10 = ID::HashString(name), AddEvent type 4) --
            // reuse the committed builder rather than re-forking the record here.
            // ⚠️ The id is the PLAIN zero-extended 32-bit CRC. An earlier draft of this TU
            // wrote `hash | (poolId << 32)`; that is the Hex-Rays fusion artifact already
            // diagnosed project-wide (the interleaved `li r10,<poolId>` is the SEPARATE
            // miPoolId store at +0x08, not part of the `std` of the hash). Pool::
            // FindResource compares the whole 64-bit value, so a tagged id matches NOTHING
            // and the request parks on the receiver queue for ever.
            lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(
                &mReceiverQueue, 1, KI_POSTFX_VAULT_POOL, "postfxvault");
            lpOutputBuffer->GetResourceRequestInterface()->AcquireResource(
                &mReceiverQueue, 2, KI_COLOUR_CUBE_DICT_POOL, "gamedb://burnout5/Playground/PostFx/ColourCubeDictionary/rgb_colourcube.tga.ImageFile?ID=217407");

            mReceiverQueue.Clear();
            meResourceStage = E_RESOURCESTAGE_ACQUIRING_VAULT;
        }
        break;
    case E_RESOURCESTAGE_ACQUIRING_VAULT:
        if (mReceiverQueue.GetCount() > 1)
        {
            const AcquireResponse* lpVaultReply = GetNextAcquireResourceResponse(0);
            mSchemaResourceHandle = lpVaultReply->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()

            CgsResource::ResourceHandle lVaultHandle;
            lVaultHandle = lpVaultReply->GetHandle();
            // DWARF CgsResourceIOEvents.h:816 GetHandle()
            lpOutputBuffer->GetVaultRequestInterface()->RegisterVault(
                &mReceiverQueue, lVaultHandle, 1, CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT);

            const AcquireResponse* lpCubeReply = GetNextAcquireResourceResponse(lpVaultReply);
            rw::graphics::postfx::ColourCube* lpDefaultCube =
                *reinterpret_cast<rw::graphics::postfx::ColourCube* const*>(lpCubeReply->GetHandle().mpResourceMemory);
            msPostFx.SetTintBlendNumber(KI_DEFAULT_TINT_BLEND_NUMBER);
            for (int li = 0; li < KI_DEFAULT_TINT_BLEND_NUMBER; ++li)
            {
                msPostFx.SetTintBlendFactor(li, 0.2f);
                msPostFx.SetColourCube(li, lpDefaultCube);
            }
            mReceiverQueue.Clear();
            meResourceStage = E_RESOURCESTAGE_REGISTERING_VAULT;
        }
        break;
    case E_RESOURCESTAGE_REGISTERING_VAULT:
        if (mReceiverQueue.GetCount() > 0)
        {
            mReceiverQueue.Clear();
            meResourceStage = E_RESOURCESTAGE_DONE;
        }
        break;
    case E_RESOURCESTAGE_DONE:
        lbDone = true;
        break;
    default:
        break;
    }

    lpOutputBuffer->UnlockForWrite();
    return lbDone;
}

// =============================================================================
// GetNextAcquireResourceResponse  @0x8227F098
//   Iterate the module's resource-acquire reply queue: with no previous response,
//   return the FIRST queued response's payload (NULL when the queue is empty);
//   otherwise the one that follows lpPrevious (NULL at the end).
// =============================================================================
const CgsResource::Events::AcquireResourceResponse*
EffectsModule::GetNextAcquireResourceResponse(const CgsResource::Events::AcquireResourceResponse* previousResponse)
{
    // DWARF (declared at EffectsModule.h:655 / :656) lists lpEvent and liEventSize only. ARTIST 0x8227F0A4..0x8227F0AC
    // clears liEventSize ahead of the previous-response test and stores previousResponse into lpEvent on the
    // follow-on path (0x8227F0F8); the first-event path reads the queue's first slot without a call.
    // The receiver queue's events ARE the response payloads: ARTIST returns the event pointer unchanged (0x8227F108
    // `lwz r3,0x50(r1)`) and hands previousResponse to GetNextEvent as it is (0x8227F0F8 `stw r4,0x50(r1)`), so each
    // cast below only changes the pointer's type (DWARF EffectsModule.h:655 declares the same two locals).
    const CgsModule::Event* lpEvent;
    s32 liEventSize = 0;
    if (previousResponse == 0)
    {
        mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
        // ARTIST 0x8227F0B4..0x8227F0CC: the first slot's payload (queue base + offset + 8).
        return reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
    }
    // ARTIST 0x8227F0F8: lpEvent starts as previousResponse.
    lpEvent = reinterpret_cast<const CgsModule::Event*>(previousResponse);
    mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    // ARTIST 0x8227F108: the next event's pointer is the result.
    return reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
}

// =============================================================================
// Release  @0x8227FCA8  (DWARF :767)
// =============================================================================
bool EffectsModule::Release()
{
    if (!mParticleModule.Release())      // vtable +8
        return false;

    // The modules' resumable-stage switch (LegacySrc BrnTriggerEntityModule.cpp shape): a failed
    // base Release breaks out to the shared `return false` (ARTIST branches back to the early
    // return's `li r3,0` at 0x8227FCE0), DONE owns the success tail, the default asserts :816.
    switch (meReleaseStage)
    {
        case E_RELEASESTAGE_START:
        {
            mReceiverQueue.Clear();
        }
        // fall through
        case E_RELEASESTAGE_MANAGER:
        {
            meReleaseStage = E_RELEASESTAGE_MANAGER;

            if (!CgsModule::ModuleSingleBuffered::Release())
            {
                break;
            }
        }
        // fall through
        case E_RELEASESTAGE_DONE:
        {
            meReleaseStage = E_RELEASESTAGE_MANAGER;
            mePrepareStage = E_PREPARESTAGE_START;
            return true;
        }
        break;

        default:
        {
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 816);
        }
    }
    return false;
}

// =============================================================================
// Destruct  @0x8227FD78  (DWARF :825)
// =============================================================================
void EffectsModule::Destruct()
{
    mReceiverQueue.Clear();
    mParticleModule.Destruct();          // vtable +12
    mDebugComponent.Destruct();          // asserts mpEffectsModule, clears it, base dtor
    CgsModule::ModuleSingleBuffered::Destruct();
}

// =============================================================================
// Update  @0x8229EC28  (DWARF :852) -- one simulation sub-step.
// =============================================================================
void EffectsModule::Update(CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                           CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                           const EffectsIO::InputBuffer* lpInputBuffer,
                           EffectsIO::OutputBuffer* lpOutputBuffer,
                           BrnUpdateSet /*leUpdateSet*/)
{
    // +0x2C340 -- the debug component's "bypass all VFX processing" byte.
    if (mDebugComponent.BypassAllVFXProcessing())
    {
        return;
    }
    // ARTIST 0x8229EC60..0x8229EC8C computes this+0x2C351 using addis/addi, reads the
    // "Dump running Lion effects" latch, clears it when set, and returns before either IO lock.
    if (mDebugComponent.ConsumeDumpRunningLionEffects())
    {
        return;
    }
    lpOutputBuffer->LockForWrite();
    lpOutputBuffer->GetReplayRequestInterface()->RegisterSerialiser(&mEffectsSerialiser);
    lpInputBuffer->LockForRead();

    if (mResetAttribs)
    {
        LoadNativeParticleParams();
        mResetAttribs = false;
    }

    // ---- the suspend / resume ladder (dword_82FAD294) ------------------------------------
    // 0 normal; on mbSuspendEffects: Lion off, -> 4 (wait 5 frames) -> 3 (suspend the playing
    // effects) -> 1 (wait for the flag to clear) -> 2 (resume, re-push every surface's skid
    // colours, and run THIS step) -> 0.
    bool lbRunStep = false;
    switch (siEffectsSuspendState)
    {
    case 0:
        if (!lpInputBuffer->GetSuspendEffects())
        {
            lbRunStep = true;
            break;
        }
        mParticleModule.mbLionEnabled = false;      // +0x23BB4
        siEffectsSuspendFrames = 0;
        siEffectsSuspendState  = 4;
        break;
    case 1:
        if (!lpInputBuffer->GetSuspendEffects())
            siEffectsSuspendState = 2;
        break;
    case 2:
        mParticleModule.ResumePlayingEffects();
        mParticleModule.mbLionEnabled = true;
        siEffectsSuspendState = 0;
        for (u32 luSurface = 0; luSurface < static_cast<u32>(mSurfaceList.Num_Surfaces()); ++luSurface)
        {
            Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(luSurface), 0);
            Attrib::Gen::visualfxsurface lVfx(lSurface.VisualFXSurface(), 0);
            const void* lpVfxData = lVfx.GetAttributeData();
            mParticleModule.TrailSystem().UpdateTrailType(
                ReadS16(lpVfxData, KU_VFX_SKID_MARK_TYPE_ID),
                ReadVector4(lpVfxData, KU_VFX_SKID_MARK_START_COLOUR),
                ReadVector4(lpVfxData, KU_VFX_SKID_MARK_END_COLOUR));
        }
        lbRunStep = (siEffectsSuspendState == 0);
        break;
    case 3:
        mParticleModule.SuspendPlayingEffects();
        siEffectsSuspendState = 1;
        break;
    case 4:
        if (++siEffectsSuspendFrames == 5)
            siEffectsSuspendState = 3;
        break;
    default:
        lbRunStep = (siEffectsSuspendState == 0);
        break;
    }

    if (!lbRunStep)
    {
        lpInputBuffer->UnlockForRead();
        lpOutputBuffer->UnlockForWrite();
        return;
    }

    // ---- the per-system enables, debug component -> particle module (asm 0x8229EF2C..C0) ----
    // [skid-gate] the POSITIVE witness: no exit fired, the per-system enables are about to be
    // copied. Prints once with the values, because mbTrailsEnabled is what puts
    // eRenderDataFlagRenderTrails (0x20) into the render-data flag word.
    mParticleModule.mbSparksEnabled = mDebugComponent.SparksEnabled();   // +0x2C341 -> +0x23BB0
    mParticleModule.mbTrailsEnabled = mDebugComponent.TrailsEnabled();   // +0x2C342 -> +0x23BB1
    mParticleModule.mbDebrisEnabled = mDebugComponent.DebrisEnabled();   // +0x2C343 -> +0x23BB2
    mParticleModule.mbSimpleEnabled = mDebugComponent.SimpleEnabled();   // +0x2C346 -> +0x23BB3
    mParticleModule.mbLionEnabled   = mDebugComponent.LionEnabled();     // +0x2C347 -> +0x23BB4
    mParticleModule.mbZFadeEnabled  = mDebugComponent.UseZFade();        // +0x2C349 -> +0x23BB5

    for (s32 lnCount = 0; static_cast<s32>(KU_NUM_SPARK_PARAMS) > lnCount; ++lnCount)
    {
        mParticleModule.UpdateSparkParams(static_cast<BrnParticle::Native::ESparkArrayID>(lnCount),
                                          mSparkParams[lnCount].GravityStrength(),
                                          mSparkParams[lnCount].BounceStrength(),
                                          mSparkParams[lnCount].MotionBlurTime(),
                                          mSparkParams[lnCount].SparkRadius(),
                                          mSparkParams[lnCount].DragDuration(),
                                          mSparkParams[lnCount].DragInitialVelocityScale(),
                                          mSparkParams[lnCount].DragTerminalVelocityScale(),
                                          mSparkParams[lnCount].Colour(3),   // the last colour first, as ARTIST copies them
                                          mSparkParams[lnCount].Colour(2),
                                          mSparkParams[lnCount].Colour(1),
                                          mSparkParams[lnCount].Colour(0),
                                          mSparkParams[lnCount].Lifetimes(),
                                          mSparkParams[lnCount].SparkTextureName());
    }

    if (mEffectsSerialiser.GetStaticLayout() == 0)
    {
        lpInputBuffer->UnlockForRead();
        lpOutputBuffer->UnlockForWrite();
        return;
    }

    const BrnDirector::Camera::Camera* lpCamera = lpInputBuffer->GetCameraInput();
    CGS_ASSERT_AT(lpCamera != 0, "lpCamera != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 1035);   // EffectsModule.cpp:1035
    const BrnDirector::Camera::CameraState& lrCameraState = lpCamera->GetState();

    // `(*(camera + 81) & 0x400000)` == CameraState flag index 22 (E_FLAG_IN_JY_CAMERA).
    bool lbInJunkyardCamera = lrCameraState.IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_IN_JY_CAMERA);
    bool lbWasInJunkyard    = mParticleModule.mbIsInJunkyard;   // +0x23BB6

    // The SIM timer status (+0x18 of the interface): dt = running ? base * multiplier : 0.
    const CgsSystem::TimerStatus* lpSimTimer = lpInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus();
    const f32 lfTimeStepMultiplier = lpSimTimer->GetTimeStepMultiplier();
    const f32 lfDt = lpSimTimer->IsRunning()
                   ? (lpSimTimer->GetBaseTimeStep() * lfTimeStepMultiplier)
                   : 0.0f;
    const CgsSystem::Time lTime = lpSimTimer->GetTime();
    const f32 lfTime = static_cast<f32>(lTime.GetSeconds()) + lTime.GetFraction();

    EffectsModuleParams lParams;
    lParams.mDt   = lfDt;
    lParams.mTime = lfTime;
    lParams.mPad08[0] = lParams.mPad08[1] = lParams.mPad08[2] = lParams.mPad08[3] = 0;
    lParams.mPad08[4] = lParams.mPad08[5] = lParams.mPad08[6] = lParams.mPad08[7] = 0;
    lParams.mCameraPosition = lpCamera->GetTransform().wAxis;   // camera +0x30, the transform's position row

    mEffectsSerialiser.SetDataRestored(true);
    mEffectsSerialiser.SetDataReady(true);

    BrnReplays::EffectsSerialiserStaticLayout* lpLayout = mEffectsSerialiser.GetStaticLayout();
    const BrnReplays::EffectsSerialiser::EMode leMode = mEffectsSerialiser.GetMode();
    const bool lbPlaying   = (leMode == BrnReplays::EffectsSerialiser::E_MODE_PLAYING_PREPARING)
                          || (leMode == BrnReplays::EffectsSerialiser::E_MODE_PLAYING)
                          || (leMode == BrnReplays::EffectsSerialiser::E_MODE_PLAYING_STALLED);
    const bool lbStalled   = (leMode == BrnReplays::EffectsSerialiser::E_MODE_RECORDING_STALLED)
                          || (leMode == BrnReplays::EffectsSerialiser::E_MODE_PLAYING_STALLED);
    const bool lbRecording = (leMode == BrnReplays::EffectsSerialiser::E_MODE_RECORDING_PREPARING)
                          || (leMode == BrnReplays::EffectsSerialiser::E_MODE_RECORDING)
                          || (leMode == BrnReplays::EffectsSerialiser::E_MODE_RECORDING_STALLED);

    if (lbPlaying && !lbStalled)
    {
        if (sfLastUpdateTime > lfTime)
            mParticleModule.ResetSparkFrameData(lfTime);   // `fmr f1, f31` -- the frame time
        mEffectsSerialiser.Read();
        meCurrentGameMode  = static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(lpLayout->GetGameMode());
        lbInJunkyardCamera = lpLayout->GetInJunkyardCamera();
        lbWasInJunkyard    = lpLayout->GetWasInJunkyard();
        mbEventIntroActive = lpLayout->GetEventIntroActive();
    }
    if (!lbStalled)
        sfLastUpdateTime = lfTime;
    if (lbRecording)
    {
        lpLayout->Clear();
        lpLayout->SetInJunkyardCamera(lbInJunkyardCamera);
        lpLayout->SetWasInJunkyard(lbWasInJunkyard);
        lpLayout->SetGameMode(static_cast<s32>(meCurrentGameMode));
        lpLayout->SetEventIntroActive(mbEventIntroActive);
    }

    if (lbPlaying)
    {
        if (lpLayout->GetShowtimeBouncePending())
            HandleShowtimeTrafficBounce(0, lpInputBuffer);
    }
    else
    {
        HandleGameActions(lpInputBuffer->GetGameActionQueue(), lpInputBuffer);
    }

    if (lbInJunkyardCamera)
    {
        if (!lbWasInJunkyard)
        {
            mParticleModule.mbIsInJunkyard = true;
            JunkyardVfxStart(lParams.mCameraPosition);
        }
    }
    else if (lbWasInJunkyard)
    {
        JunkyardVfxStop();
        mParticleModule.mbIsInJunkyard = false;
    }

    const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars = lpInputBuffer->GetActiveRaceCarInterface();
    // `(*(camera + 81) & 0x10)` == flag index 4 (E_FLAG_BUMPER_CAM): the player's effects go
    // to world 1 (the in-car world) while the bumper camera is up.
    const bool lbBumperCam = lrCameraState.IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_BUMPER_CAM);
    const AudioEffectsMessageQueue*   lpAudioEffects = lpInputBuffer->GetAudioEffectsMessageQueue();
    const DeformationOutputInterface* lpDeformation  = lpInputBuffer->GetDeformationInterface();

    ProcessActiveRaceCars(lParams, lpActiveRaceCars, lpInputBuffer->GetBoostInfos(),
                          lpDeformation, lpAudioEffects, lbBumperCam);
    ProcessCarContactQueues(lParams, lpActiveRaceCars, lpInputBuffer->GetContactSpyInterface(), lpCamera);
    HandleGlassSmashEventsForAllCars(lpInputBuffer, lpActiveRaceCars, lfDt, lfTime);

    // The prop-strike VFX (0x8229F3D8..0x8229F438; FX-CRASHVFX 2026-09-25, item 6b):
    //   r8  the debug component's material override -- EffectsDebugProps +0x78 mbEnable ? +0x7C mMaterialIndex : -1
    //       (EffectsModule +0x2C3A8 / +0x2C3AC). The ctor @0x827E35E0 stores 0 into both (0x827E3680 / 0x827E3684),
    //       so a retail build passes -1 -- and UpdateLocatorVfx never reads r8 (its first write of r8 is at
    //       0x822994C4), so the override selects nothing either way;
    //   r9  the player's race-car state; r7 the prop VFX locator queue; r10 the camera;
    //   r3  &mParticleModule.mPropCollisions (+0x4CF0 == +0xA80 + 0x4270), r6 the particle module.
    const EffectsDebugProps& lrPropParams = mDebugComponent.PropParams();
    const s32 liMaterialOverride = lrPropParams.mbEnable ? static_cast<s32>(lrPropParams.mMaterialIndex) : -1;
    const RaceCarState* const lpPlayerRaceCarState = GetPlayerRaceCarState(lpActiveRaceCars);
    mParticleModule.mPropCollisions.UpdateLocatorVfx(lfDt, lfTime, mParticleModule,
                                                     *lpInputBuffer->GetPropVFXLocatorQueue(), liMaterialOverride,
                                                     lpPlayerRaceCarState, lpCamera);

    if (lpActiveRaceCars->IsPlayerCarActive())
    {
        const EActiveRaceCarIndex lePlayer = lpActiveRaceCars->GetPlayerActiveRaceCarIndex();
        const RaceCarState* lpPlayerState  = lpActiveRaceCars->GetRaceCarState(lePlayer);
        HandlePlayerTriangleCache(lpInputBuffer, lpPlayerState, maActiveRaceCarData[lePlayer]);
        HandleQADebugTests(lfDt, lfTime, lpPlayerState);
        if (lrCameraState.HasChanged(BrnDirector::Camera::CameraState::E_FLAG_BUMPER_CAM))
        {
            // `ld r11, 8(state); rlwinm r11,r11,0,27,27` == the current BUMPER_CAM bit -> world 1.
            ParticleEffectHelper lHelper(mParticleModule);
            maActiveRaceCarData[lePlayer].mBoostMachine.SetWorldIndex(lHelper, lbBumperCam ? 1u : 0u);
        }
    }

    // The particle module's own step (console vtable +68): f1 = dt, f2 = time, f3 = multiplier.
    mParticleModule.Update(lfDt, lfTime, lfTimeStepMultiplier, lpCamera);

    if (lpActiveRaceCars->IsPlayerCarActive())
    {
        const RaceCarState* lpPlayerState =
            lpActiveRaceCars->GetRaceCarState(lpActiveRaceCars->GetPlayerActiveRaceCarIndex());
        mCarStateCache.SetLinearVelocity(lpPlayerState->mLinearVelocity);     // +816  -> +0x2C300
        mCarStateCache.SetAngularVelocity(lpPlayerState->mAngularVelocity);   // +832  -> +0x2C310
        mCarStateCache.SetSpeedMPH(lpPlayerState->mfSpeedMPH);                // +972  -> +0x2C320
        mCarStateCache.SetSteering(lpPlayerState->mfSteering);                // +1044 -> +0x2C324
        // `(*(camera + 81) & 8)` == flag index 3 (E_FLAG_RACING_GAMEPLAY_CAMERA).
        mCarStateCache.SetIsRacingGameplayCamera(
            lrCameraState.IsFlagSet(BrnDirector::Camera::CameraState::E_FLAG_RACING_GAMEPLAY_CAMERA));
    }

    lpInputBuffer->UnlockForRead();
    lpOutputBuffer->UnlockForWrite();

    if (lbRecording)
        mEffectsSerialiser.Write();
}

// ARTIST 0x8227FE10: copy the crash cache, then publish the particle inputs.
void EffectsModule::PreRenderUpdate(BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
{
    lpDispatchThreadInputBuffer->LockForWrite();
    // DWARF cpp:1158 lpCrashTriangleCache: the getter runs before &mCrashTriangleCache is formed (0x8227FE38).
    BrnCrashTriangleCache* lpCrashTriangleCache = lpDispatchThreadInputBuffer->GetBufferCrashTriangleCache();
    *lpCrashTriangleCache = mCrashTriangleCache;
    lpDispatchThreadInputBuffer->UnlockForWrite();
    mParticleModule.PreRenderUpdate(lpDispatchThreadInputBuffer);
}

// ARTIST 0x8227FE88: only the dispatch owner consumes particle events/jobs.
void EffectsModule::DispatchThreadUpdate(const BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
{
    CGS_ASSERT_AT(lpDispatchThreadInputBuffer != 0, "lpDispatchThreadInputBuffer != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 1286);
    lpDispatchThreadInputBuffer->LockForRead();
    mParticleModule.DispatchThreadUpdate(lpDispatchThreadInputBuffer);
    lpDispatchThreadInputBuffer->UnlockForRead();
}

// =============================================================================
// GenerateRenderRequests @0x8227FF10 (DWARF :1197). DoDispatch holds the
// input read lock. This is the original base-effects producer; the renderer
// lends its external effects frame through BridgeRendererToEffects.
// =============================================================================
void EffectsModule::GenerateRenderRequests(const EffectsIO::DispatchInputBuffer* lpInput)
{
    BrnEffectsFrame* lpEffectsFrame = lpInput->GetBaseEffectsFrame();
    const BrnDirector::Camera::Camera* lpCamera = lpInput->GetCameraInput();

    bool lbCameraWantsBlur = lpCamera->GetEffects().mMotionBlurData.IsActive();
    bool lUseDepthOfField = lpCamera->GetDepthOfField().IsActive();
    // Joined without a branch (0x8227FFB8 `or`).
    lbCameraWantsBlur |= mDebugComponent.mbMotionBlurEnableUserSettings && mDebugComponent.mbMotionBlur;
    bool lUseVignette = mDebugComponent.mbVignette;
    bool lUseBloom = mDebugComponent.mbBloom;
    bool lUseTint = mDebugComponent.mbTint;
    bool lUseTint2D = mDebugComponent.mbTint2d;
    lUseDepthOfField = lUseDepthOfField && mDebugComponent.mbDepthOfField;

    lpEffectsFrame->SetUseTint(lUseTint);
    lpEffectsFrame->SetUseTint2d(lUseTint2D);
    lpEffectsFrame->SetUseVignette(lUseVignette);
    lpEffectsFrame->SetUseBloom(lUseBloom);
    lpEffectsFrame->SetUseBlur(lbCameraWantsBlur);
    lpEffectsFrame->SetUseDepthOfField(lUseDepthOfField);

    static const u64 KU_VIGNETTE_ASSET = Attrib::StringToKey("198102");
    if (lUseVignette)
    {
        VignetteData lVignetteData;
        lVignetteData.Construct(KU_VIGNETTE_ASSET);
        lpEffectsFrame->SetVignetteData(lVignetteData, 1.0f);
    }

    static const u64 KU_BLOOM_ASSET = Attrib::StringToKey("191270");
    if (lUseBloom)
    {
        BloomData lBloomData;
        lBloomData.Construct(KU_BLOOM_ASSET);
        lBloomData.mfLuminance += lpCamera->GetEffects().GetBloomLuminanceModifier();
        lBloomData.mfThreshold += lpCamera->GetEffects().GetBloomThresholdModifier();
        lpEffectsFrame->SetBloomData(lBloomData, 1.0f);
    }

    static const u64 KU_TINT2D_ASSET = Attrib::StringToKey("374388");
    if (lUseTint2D)
    {
        TintData2d lTint2dData;
        lTint2dData.Construct(KU_TINT2D_ASSET);
        lpEffectsFrame->SetTintData2d(lTint2dData, 1.0f);
    }

    if (lUseDepthOfField)
    {
        const BrnDirector::Camera::DepthOfField& lCameraDof = lpCamera->GetDepthOfField();
        DepthOfFieldData lDepthOfFieldData;
        lDepthOfFieldData.mfNearPlane = lCameraDof.GetFocusStartDistanceMeters();
        lDepthOfFieldData.mfFocalPlane = lCameraDof.GetPerfectFocusStartDistanceMeters();
        lDepthOfFieldData.mfFocalPlane2 = lCameraDof.GetPerfectFocusEndDistanceMeters();
        lDepthOfFieldData.mfFarPlane = lCameraDof.GetFocusEndDistanceMeters();
        lDepthOfFieldData.mfDofAmount = lCameraDof.GetBlurriness();
        lpEffectsFrame->SetDepthOfFieldData(lDepthOfFieldData, 1.0f);
    }

    static const u64 KU_BLUR_ASSET = Attrib::StringToKey("218901");
    // ARTIST82280218 constructs this attrib instance even when blur is off;
    // its destructor is the function's final side effect (822803AC).
    Attrib::Gen::b4blurasset lB4BlurAsset(KU_BLUR_ASSET, 0);
    if (lbCameraWantsBlur)
    {
        BlurData lBlurData;
        lBlurData.Construct(KU_BLUR_ASSET);
        lpEffectsFrame->SetBlurData(lBlurData, 1.0f);
    }

    const BrnDirector::Camera::MotionBlurData& lOriginalMotionBlurData = lpCamera->GetEffects().mMotionBlurData;
    BrnDirector::Camera::MotionBlurData lMotionBlurData;
    if (mDebugComponent.mbMotionBlurEnableUserSettings)
        lMotionBlurData.Set(mDebugComponent.mbMotionBlur, mDebugComponent.mbMotionBlurUserHighQuality,
                       mDebugComponent.mfMotionBlurUserAmountCars, mDebugComponent.mfMotionBlurUserAmountWorld);
    else
        lMotionBlurData.Set(mDebugComponent.mbMotionBlur && lOriginalMotionBlurData.IsActive(),
                       lOriginalMotionBlurData.IsExpensiveMotionBlur(),
                       lOriginalMotionBlurData.GetCarsBlendAmount(), lOriginalMotionBlurData.GetWorldBlendAmount());
    lpEffectsFrame->SetMotionBlurData(lMotionBlurData);

    lpEffectsFrame->SetLinearVelocity(mCarStateCache.GetLinearVelocity());
    lpEffectsFrame->SetAngularVelocity(mCarStateCache.GetAngularVelocity());
    lpEffectsFrame->SetSpeedMPH(mCarStateCache.GetSpeedMPH());
    lpEffectsFrame->SetSteering(mCarStateCache.GetSteering());
    lpEffectsFrame->SetCarTransform(mCarStateCache.GetCarTransform());
    lpEffectsFrame->SetIsRacingGameplayCamera(mCarStateCache.GetIsRacingGameplayCamera());
    lpEffectsFrame->SetCameraTransform(mCarStateCache.GetCameraTransform());
}

// =============================================================================
// GenerateDispatchLists  @0x82296668  (DWARF :1345, local lpParticleInputBuffer :1408) -- once per frame from
// DoDispatch.
//   GenerateRenderRequests (the post-fx frames), then the particle dispatch input
//   ("Particles" on the input stack) is filled from the EFFECTS dispatch input -- the
//   dispatch frame, the key light direction / colour, the average irradiance, the
//   environment map, the white level -- and the particle module publishes its render
//   data into the dispatch-thread input buffer under that buffer's write lock.
//   The "Particles" buffer is a CgsModule::IOHelper local (DWARF; the helper's constructor and destructor
//   carry CgsModuleIOHelper.h:52 / :57).
// =============================================================================
void EffectsModule::GenerateDispatchLists(CgsModule::IOBufferStack* lpBufferStack,
                                          const EffectsIO::DispatchInputBuffer* lpInput,
                                          BrnGame::DispatchThreadInputBuffer* lpDispatchThreadInputBuffer)
{
    GenerateRenderRequests(lpInput);

    CgsModule::IOHelper<BrnParticle::ParticleIO::DispatchInputBuffer> lpParticleInputBuffer(lpBufferStack, "Particles");
    lpParticleInputBuffer->SetDispatchFrame(lpInput->GetDispatchFrame());                          // +0x10 -> +0x04
    lpParticleInputBuffer->SetKeyLightColour(lpInput->GetKeyLightColour());                        // +0x30 -> +0x20
    lpParticleInputBuffer->SetKeyLightDirection(lpInput->GetKeyLightDirection());                  // +0x20 -> +0x10
    lpParticleInputBuffer->SetAverageIrradianceColour(lpInput->GetAverageIrradianceColour());      // +0x40 -> +0x30
    lpParticleInputBuffer->SetEnvironmentMap(lpInput->GetEnvironmentMap());                        // -> +0x40
    lpParticleInputBuffer->SetWhiteLevel(lpInput->GetWhiteLevel());                                // -> +0x44
    lpParticleInputBuffer->LockForRead();
    lpDispatchThreadInputBuffer->LockForWrite();
    mParticleModule.GenerateRenderRequests(lpParticleInputBuffer, lpDispatchThreadInputBuffer);
    lpDispatchThreadInputBuffer->UnlockForWrite();
    lpParticleInputBuffer->UnlockForRead();
}

// HandleCrashingTrail @0x82290D30 lives in THE CRASHING TRAIL region below (after HandleQADebugTests): it uses the
// glass region's four-lane helpers.

// =================================================================================================
// ⭐⭐⭐ THE CONTACT SPARK DRAINS -- @0x8229B7F8 / @0x82293470 / @0x822906A8.
//
// ⛔ 2026-09-24 (FX-CRASHVFX): HandleSparkContacts is CONSOLE-DEAD -- its lbDisableThisEffect byte
// (byte_82CDB40C) is initialised TRUE and never written, so the along-line route below is the
// console's code but never its behaviour. See the switch's own note in HandleSparkContacts.
//
// This is the producer half of the grinding-spark chain. The consumer half (the particle module's
// inter-thread queue, ProcessEventQueue and HandleSpawnSparksAlongLineEvent) landed in the same
// change; before it, HandleSparkContacts had nowhere to post and these three had no reason to run.
//
// The route, per contact:
//     contact spy queue -> Process*Contacts -> HandleSparkContacts
//         -> mParticleModule.mInterThreadEventQueue.AddEventSafe(&rec, 3, 80)
//         -> (next frame, dispatch thread) ParticleModule::HandleSpawnSparksAlongLineEvent
//         -> SparkArray::SpawnSpark
//
// ⚠️ THE ONE THING TO NOT MISREAD HERE is which vector each drain passes as the spark VELOCITY.
// ProcessHingedPartContacts passes the contact's mFrictionStress (`addi r11, r1, var_B0` with the
// 112-byte copy based at var_C0, i.e. copy + 0x10); ProcessCarDetatchedPartContacts passes the
// PhysicalCarPartContact's own mVelocity (copy + 0x60). They are different members and the
// pseudocode shows neither.
// =================================================================================================

// HandleSparkContacts @0x822906A8 (DWARF EffectsModule.cpp:1452). lbDisableThisEffect (0x82CDB40C, initialised .data byte 1, no
// writer in the image) makes the function post nothing. f1 and f5 are passed by both callers and never read here.
void EffectsModule::HandleSparkContacts(const BrnPhysics::ContactSpy::BaseContact& lContact,
                                        const Vector3 lLinearVelocity,
                                        BrnParticle::Native::ESparkArrayID leSparkType,
                                        f32 lfCurrentTimeStep,
                                        f32 lfCurrentTime,
                                        f32 lfGroundHeight,
                                        f32 lfStressSparkStartThreshold,
                                        f32 lfNumSparksFactor,
                                        bool lbCrashingSparks)
{
    static bool lbDisableThisEffect = true;
    if (lbDisableThisEffect)
        return;

    // DWARF :1464..:1469. Neither console keeps code for the four that nothing reads.
    Vector3 lvSpawnVector;
    Vector3 lvVelocity;
    Vector3 lvNormalisedFrictionStress;
    Vector3 lvNormalisedNormalStress;
    Vector3 lvPerpendicularVector;
    Vector3 lvNormalisedVelocity;

    if (Magnitude(lContact.mFrictionStress) < lfStressSparkStartThreshold)
        return;

    const Attrib::Gen::sparkeffect* lpSparkData = &mSparkParams[leSparkType];

    CGS_ASSERT_AT(IsZero(lContact.mFrictionStress) == false, "RwMathVPU::IsZero( lContact.mFrictionStress ) == false",
                  CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 1578);
    CGS_ASSERT_AT(IsZero(lContact.mNormalStress) == false, "RwMathVPU::IsZero( lContact.mNormalStress ) == false",
                  CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 1579);

    lvNormalisedFrictionStress = Normalize(lContact.mFrictionStress);
    lvSpawnVector = lvNormalisedFrictionStress * VecFloat(mRandom.RandomFloat(lpSparkData->SparkLineLengthMin(), lpSparkData->SparkLineLengthMax()));

    const f32 lfNumberOfSparks = mRandom.RandomFloat(lpSparkData->NumSparksMin(), lpSparkData->NumSparksMax());

    mParticleModule.SpawnSparksAlongLine(lfCurrentTime,
                                         lContact.mPointOnA,
                                         lContact.mPointOnA + lvSpawnVector,
                                         lLinearVelocity,
                                         leSparkType,
                                         lfNumberOfSparks,
                                         lContact.mPointOnA.GetY() - lfGroundHeight,
                                         lbCrashingSparks,
                                         mSparkParams[leSparkType].VelocityInheritanceMin(),
                                         mSparkParams[leSparkType].VelocityInheritanceMax());
}

// HandleRaceCarRaceCarSparks @0x82290A48 (DWARF EffectsModule.cpp:1577). lbDisableThisEffect (0x82CDB40D, initialised .data byte 1,
// no writer in the image) makes the function post nothing.
void EffectsModule::HandleRaceCarRaceCarSparks(f32 lfCurrentTimeStep,
                                               f32 lfCurrentTime,
                                               const Vector3 lWSContactPoint,
                                               const Vector3 lWSContactNormal,
                                               const RaceCarState* lpRaceCarState,
                                               const f32 lfGroundHeight)
{
    static bool lbDisableThisEffect = true;
    if (lbDisableThisEffect)
        return;

    const f32 lrNumSparks = _gSparkSpawnParamsRaceCarVehicle.VelocityToSpawnCount(Magnitude(lpRaceCarState->mLinearVelocity), lfCurrentTimeStep);
    const Vector3 lVelocity = lpRaceCarState->mLinearVelocity;
    const f32 lrHeightAboveGround = lWSContactPoint.GetY() - lfGroundHeight;
    const bool lbIsCrashRelated = false;

    mParticleModule.SpawnSparksFromPoint(lfCurrentTime,
                                         lWSContactPoint,
                                         lVelocity,
                                         lWSContactNormal,
                                         BrnParticle::Native::eSparkArray_GrindingRaceCars,
                                         lrNumSparks,
                                         lrHeightAboveGround,
                                         mSparkParams[BrnParticle::Native::eSparkArray_GrindingRaceCars].VelocityInheritanceMin(),
                                         mSparkParams[BrnParticle::Native::eSparkArray_GrindingRaceCars].VelocityInheritanceMax(),
                                         lbIsCrashRelated);
}

// HandleVehicleVehicleSparks @0x82296790 (DWARF EffectsModule.cpp:1512): the shower of two vehicles grinding, framed on the
// horizontal part of their mean velocity. The emitter's x axis is (z, 0, x) of that direction, as ARTIST builds it (0x82296994..0x822969B4).
void EffectsModule::HandleVehicleVehicleSparks(const Vector3 lContactPoint,
                                               const Vector3 lSecondVehicleVelocity,
                                               ActiveRaceCarData& lActiveRaceCar,
                                               const RaceCarState* const lpRaceCarState,
                                               const f32 lfTimeStep,
                                               const f32 lfCurrentTime)
{
    const f32 lfVelocityThreshold = 4.46944427f;                   // 0x82013720, ten miles an hour
    const f32 lfSparksPerMetreBase = 20.0f;                        // 0x820054CC
    const f32 lfSparksPerMetreVariance = 5.0f;                     // 0x8200DD4C
    const f32 lfSparksPerMetreVarianceFrequency = 2.51327419f;     // 0x8201371C

    const Vector3 lRaceCarVelocity = lpRaceCarState->mLinearVelocity;
    const f32 lfRaceCarSpeed = Magnitude(lRaceCarVelocity);
    if (lfRaceCarSpeed < lfVelocityThreshold)
        return;

    const f32 lfSparksPerMetre = rw::math::fpu::Cos(lfCurrentTime * lfSparksPerMetreVarianceFrequency) * lfSparksPerMetreVariance + lfSparksPerMetreBase;
    const f32 lfNumToSpawn = lfSparksPerMetre * lfRaceCarSpeed * lfTimeStep;

    BurstAccumulator& lBurstAccumulatorGrindingCars = lActiveRaceCar.GetBurstAccumulatorWorldGrinding();
    const u32 luNumToSpawn = lBurstAccumulatorGrindingCars.Update(lfNumToSpawn, lfCurrentTime, mRandom);
    if (luNumToSpawn > 0)
    {
        const Vector3 lAverageVelocity = (lRaceCarVelocity + lSecondVehicleVelocity) * rw::math::vpu::GetVecFloat_Half();
        const f32 lfBurstScale = lBurstAccumulatorGrindingCars.GetBurstSizeAsInterpolatorBetweenMinAndMax(luNumToSpawn);
        const VecFloat lfSparkShowerControllerLerp(lfBurstScale * lfBurstScale * lfBurstScale);

        const Vector3 lYAxis = rw::math::vpu::GetVector3_YAxis();
        const Vector3 lZAxis = Normalize(lAverageVelocity * K_VECTOR3_1_0_1);
        const Vector3 lXAxis(VecFloat(lZAxis.GetZ()), rw::math::vpu::GetVecFloat_Zero(), VecFloat(lZAxis.GetX()));
        const Matrix44Affine lEmitterTransform(lXAxis, lYAxis, lZAxis, lContactPoint);

        DoSparkShower(gSparkShowerControllerVehicleGrinding, lfSparkShowerControllerLerp, lEmitterTransform, lAverageVelocity,
                      lfCurrentTime, lActiveRaceCar.GetGroundPositionY(), luNumToSpawn);
    }
}

// FireJumpSparks @0x822969E0 (DWARF EffectsModule.cpp:1616): the landing shower, framed on the contact normal and the car's velocity
// along the surface.
void EffectsModule::FireJumpSparks(const f32 lfCurrentTimeStep,
                                   const f32 lfCurrentTime,
                                   const Vector3 lWSContactPoint,
                                   const Vector3 lWSContactNormal,
                                   const RaceCarState* lpRaceCarState,
                                   const f32 lfGroundPositionY,
                                   const BrnWorld::CollisionTag& lCollisionTag)
{
    const u8 lSurfaceID = lCollisionTag.GetSurfaceId();
    const Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
    const Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);
    const f32 lfGrindingRate = lVFXSurface.GrindingCrashGrindingRateFactor();
    if (lfGrindingRate < 0.00999999978f)
    {
        return;
    }

    const Vector3 lXAxis = lWSContactNormal;
    const Vector3 lRaceCarVelocity = lpRaceCarState->mLinearVelocity;
    const Vector3 lVelocityProjectedOntoPlane = lRaceCarVelocity - lXAxis * Dot(lXAxis, lRaceCarVelocity);
    const VecFloat lVelocityMagnitude = Magnitude(lVelocityProjectedOntoPlane);
    const Vector3 lYAxis = lVelocityProjectedOntoPlane / lVelocityMagnitude;
    const Vector3 lZAxis = Cross(lXAxis, lYAxis);
    const Matrix44Affine lEmitterTransform(lXAxis, lYAxis, lZAxis, lWSContactPoint);

    const f32 lfSpeedAlongGround = lVelocityMagnitude.GetFloat();   // stored once, at 0x82296B04, and read back at 0x82296B18

    const f32 lfVelocityThreshold = 4.46944427f;   // 0x82013720, ten miles an hour
    if (lfSpeedAlongGround > lfVelocityThreshold)
    {
        const f32 lfMinSparksPerMetre = 50.5f;     // 0x82013724
        const f32 lfMaxSparksPerMetre = 90.5f;     // the range is 40.0, 0x82004D0C
        const f32 lfRandom = mRandom.RandomFloat();
        const f32 lfNumPerMetre = lfRandom * (lfMaxSparksPerMetre - lfMinSparksPerMetre) + lfMinSparksPerMetre;
        const f32 lfNumToSpawn = lfNumPerMetre * lfSpeedAlongGround * lfCurrentTimeStep;

        const u32 luNumToSpawn = static_cast<u32>(lfNumToSpawn);

        const VecFloat lSparkShowerControllerLerp(lfRandom * lfRandom);
        DoSparkShower(gSparkShowerControllerJumpSparks, lSparkShowerControllerLerp, lEmitterTransform, lVelocityProjectedOntoPlane,
                      lfCurrentTime, lfGroundPositionY, luNumToSpawn);
    }
}

// HandleBurstDebris @0x82290BC8 (DWARF EffectsModule.cpp:1680): a debris burst sized by the car's speed through the
// debrisparams' two-piece speed ramp. The interface, the index and the time step are not read.
void EffectsModule::HandleBurstDebris(const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                      EActiveRaceCarIndex leActiveRaceCarIndex,
                                      f32 lfCurrentTimeStep,
                                      f32 lfCurrentTime,
                                      const Vector3 lvContactPoint,
                                      const Vector3 lvContactNormal,
                                      const RaceCarState* lpRaceCarState,
                                      const BrnDirector::Camera::Camera* lpCamera,
                                      const Attrib::Gen::debrisparams& lDebrisParams,
                                      const RwRGBAReal& lCarColour)
{
    f32 lfBurstDebrisScaleFactor;

    f32 lfRaceCarVelocity = Magnitude(lpRaceCarState->mLinearVelocity).GetFloat();

    if (lfRaceCarVelocity < lDebrisParams.Burst_MinimumEmissionSpeed())
        return;

    const Vector3 lvSpawnPosition = lvContactPoint + lvContactNormal * VecFloat(0.2f);   // 0x8200DD40
    const Vector4 lCarColourAsVector4(lCarColour.red, lCarColour.green, lCarColour.blue, lCarColour.alpha);

    if (lfRaceCarVelocity < lDebrisParams.Burst_MidPointEmissionSpeed())
    {
        f32 lfSpeedLerpValue = (lfRaceCarVelocity - lDebrisParams.Burst_MinimumEmissionSpeed())
                                   / (lDebrisParams.Burst_MidPointEmissionSpeed() - lDebrisParams.Burst_MinimumEmissionSpeed());
        lfBurstDebrisScaleFactor = lfSpeedLerpValue * (lDebrisParams.Burst_MidPointPercentage() - lDebrisParams.Burst_MinimumPercentage())
                                 + lDebrisParams.Burst_MinimumPercentage();
    }
    else
    {
        lfRaceCarVelocity = rw::math::fpu::Min(lfRaceCarVelocity, lDebrisParams.Burst_MaximumEmissionSpeed());
        f32 lfSpeedLerpValue = (lfRaceCarVelocity - lDebrisParams.Burst_MidPointEmissionSpeed())
                                   / (lDebrisParams.Burst_MaximumEmissionSpeed() - lDebrisParams.Burst_MidPointEmissionSpeed());
        lfBurstDebrisScaleFactor = lfSpeedLerpValue * (lDebrisParams.Burst_MaximumPercentage() - lDebrisParams.Burst_MidPointPercentage())
                                 + lDebrisParams.Burst_MidPointPercentage();
    }

    if (lfBurstDebrisScaleFactor > 0.00999999978f)
    {
        mParticleModule.FireDebrisBurst(lvSpawnPosition,
                                        lpCamera->GetTransform().wAxis,
                                        lDebrisParams.EmitterHalfExtents(),
                                        lpRaceCarState->mLinearVelocity,
                                        lfCurrentTime,
                                        lfBurstDebrisScaleFactor,
                                        lDebrisParams,
                                        lCarColourAsVector4);
    }
}

// HandleWheels @0x82296C80 (DWARF EffectsModule.cpp:1743): the four wheel machines, then the skid trail of each wheel. A wheel off its
// previous contact plane (|dot| above 0.02, 0x82005574), off the ground, slipping less than the surface's threshold or on a surface
// without skid marks ends its trail.
void EffectsModule::HandleWheels(CarState& lCarState, RaceCarParticleEffectHelper& lEffectHelper)
{
    ActiveRaceCarData& lActiveRaceCar = *lEffectHelper.ActiveRaceCar();
    const RaceCarState* lpRaceCarState = lEffectHelper.RaceCarState();

    for (int liWheel = 0; liWheel < static_cast<int>(ActiveRaceCarData::KU_NUM_WHEELS); ++liWheel)
    {
        lActiveRaceCar.mWheelStateMachine[liWheel].Update(lCarState, lEffectHelper);
    }

    Matrix44Affine lPlayerCarTransform;   // DWARF :1754; neither console reads it

    for (int liWheel = 0; liWheel < static_cast<int>(ActiveRaceCarData::KU_NUM_WHEELS); ++liWheel)
    {
        const WheelLite& lWheel = lpRaceCarState->maWheels[liWheel];

        if (lpRaceCarState->mbResetCarTransform)
        {
            lActiveRaceCar.mTrailEmitters[liWheel].Detatch();
        }

        if (lWheel.mRoadContact.mbIsOnGround && lWheel.mbHasTraction && lWheel.mbAttached)
        {
            const VecFloat lvfDotProduct = Dot(lWheel.mRoadContact.mPosition - lActiveRaceCar.mWheelStateMachine[liWheel].GetPreviousPosition(),
                                               lWheel.mRoadContact.mNormal);
            if (Abs(lvfDotProduct) > 0.02f)
            {
                lActiveRaceCar.mTrailEmitters[liWheel].Detatch();
            }
            else
            {
                const u8 lSurfaceID = lWheel.mRoadContact.mCollisionTag.GetSurfaceId();
                Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
                Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);

                if (lVFXSurface.IsSkidMarkEffectEnabled() && lWheel.mfSkidFactor > lVFXSurface.SkidMarkSkidStartThreshold())
                {
                    mParticleModule.AddTrails(
                        &lActiveRaceCar.mTrailEmitters[liWheel],
                        static_cast<s8>(lVFXSurface.SkidMarkTypeID()),
                        lWheel.mRoadContact.mPosition,
                        lWheel.mRoadContact.mNormal,
                        lWheel.mfSkidFactor);
                }
                else
                {
                    lActiveRaceCar.mTrailEmitters[liWheel].Detatch();
                }
            }
        }
        else
        {
            lActiveRaceCar.mTrailEmitters[liWheel].Detatch();
        }

        lActiveRaceCar.mWheelStateMachine[liWheel].SetPreviousPosition(lWheel.mRoadContact.mPosition);
    }
}

// =================================================================================================
// ⭐⭐⭐ THE CRASHING TRAIL -- FX-CRASHVFX 2026-09-25 (item 4).
//
// EffectsModule::HandleCrashingTrail @0x82290D30 (DWARF EffectsModule.cpp:1831), run by UpdateActiveRaceCars for
// every CRASHING race car on every sim step: the wreck sheds debris all along the path it slid this step. Per
// piece type -- the five debris arrays Coloured (the car's paint), Shiny, Dark, HighDetail, Glass, then impact
// SMOKE -- the car's accumulator (mafCrashingTrailAccumulators[car][type], +0x2D078) gains
//     distance travelled x the type's Trail_MasterEmissionRate x the speed factor          (one fused fmadds)
// and once it reaches the type's Trail_EmissionThreshold (0.0 for the smoke) its whole part is emitted
// (`fctidz`, the int64 truncation's low word) and the fraction carried. The pieces are spread evenly from LAST
// step's position to this one: the centre steps by (displacement / n) and the time by (dt / n). Each piece:
//   * a random spot of the car's box -- RandomSignedVector3 x RaceCarState::mHalfExtent -- turned by LAST step's
//     transform around the stepped centre (three fused vmaddfp, x then y then z);
//   * velocity (spot - centre) x RandomFloat(Trail_VelocityMin, Trail_VelocityMax) + the car's linear velocity x
//     RandomFloat(0.1, 0.4) (flt_82004014 / flt_82004740), ONE fused vmaddfp;
//   * a RandomUnitVector spin axis and a RandomFloat(size min, size max) size;
//   * ParticleModule::SpawnDebris into the type's array -- or, for the smoke, SpawnSimple eParticleArray_ImpactSmoke
//     with alpha 1.0 (the smoke's axis is drawn and dropped, as on the console: its draws stay, its math is gone).
// The speed factor is clamp((|v| - Trail_EmissionStartSpeed) / (Trail_EmissionMaxSpeed - StartSpeed), 0, 1) --
// two fsel, so a NaN ratio becomes 1.0. The caller picks the debrisparams: mCrashingDebrisParams for the player's
// car, mAIRaceCarCrashingTrailDebris for the others (0x8229E2E4..0x8229E300).
// =================================================================================================
// DWARF EffectsModule.cpp:1831, ARTIST 0x82290D30: a crashing car leaves pieces along the way it slid since the last step. Each debris
// type, then the impact smoke, emits its rate times the distance, scaled by how far the car's speed is between the two emission
// speeds; the fraction left over is carried in mafCrashingTrailAccumulators.
void EffectsModule::HandleCrashingTrail(ActiveRaceCarData& /*lActiveRaceCar*/, f32 lfCurrentTimeStep, f32 lfCurrentTime,
                                        const RaceCarState* lpRaceCarState, EActiveRaceCarIndex leActiveRaceCarIndex,
                                        const RwRGBAReal& lCarColour,
                                        const Attrib::Gen::debrisparams& lrDebrisParameters)
{
    s32 lnDebrisTypeLoop;

    f32 lfParticleSizeMin;
    f32 lfParticleSizeMax;
    f32 lfEmissionRate;
    f32 lfEmissionThreshold;

    Vector3        lvInheritedVelocity        = lpRaceCarState->mLinearVelocity;
    Vector3        lvVolumeHalfExtent         = lpRaceCarState->mHalfExtent;
    Matrix44Affine lRaceCarTransform          = lpRaceCarState->mTransform;
    f32            lfParticleVelocityScaleMin = lrDebrisParameters.Trail_VelocityMin();
    f32            lfParticleVelocityScaleMax = lrDebrisParameters.Trail_VelocityMax();

    Matrix44Affine lRaceCarsPreviousTransform = maRaceCarPreviousTransforms[leActiveRaceCarIndex];

    f32 lfDistanceTravelled = Magnitude(lRaceCarTransform.GetW() - lRaceCarsPreviousTransform.GetW());

    CGS_ASSERT_AT(lrDebrisParameters.Trail_EmissionStartSpeed() <= lrDebrisParameters.Trail_EmissionMaxSpeed(),
               "lDebrisParameters.Trail_EmissionStartSpeed() <= lDebrisParameters.Trail_EmissionMaxSpeed()", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 1959);

    f32 lfSpeedRange = lrDebrisParameters.Trail_EmissionMaxSpeed() - lrDebrisParameters.Trail_EmissionStartSpeed();
    f32 lfEmissionRateFactor = rw::math::fpu::Clamp(
        (static_cast<f32>(Magnitude(lpRaceCarState->mLinearVelocity)) - lrDebrisParameters.Trail_EmissionStartSpeed()) / lfSpeedRange, 0.0f, 1.0f);

    for (lnDebrisTypeLoop = 0; lnDebrisTypeLoop <= BrnParticle::Native::eDebrisArray_Glass; ++lnDebrisTypeLoop)
    {
        Vector4 lParticleColour = rw::math::vpu::GetVector4_One();
        f32     lfLastEmissionTime = lfCurrentTime;

        switch (lnDebrisTypeLoop)
        {
        case BrnParticle::Native::eDebrisArray_Coloured:
            lParticleColour.Set(lCarColour.red, lCarColour.green, lCarColour.blue, lCarColour.alpha);
            lfParticleSizeMin   = lrDebrisParameters.Trail_ParticleSizeMin_Coloured();
            lfParticleSizeMax   = lrDebrisParameters.Trail_ParticleSizeMax_Coloured();
            lfEmissionRate      = lrDebrisParameters.Trail_MasterEmissionRate_Coloured() * lfEmissionRateFactor;
            lfEmissionThreshold = lrDebrisParameters.Trail_EmissionThreshold_Coloured();
            break;

        case BrnParticle::Native::eDebrisArray_Shiny:
            lfParticleSizeMin   = lrDebrisParameters.Trail_ParticleSizeMin_Shiny();
            lfParticleSizeMax   = lrDebrisParameters.Trail_ParticleSizeMax_Shiny();
            lfEmissionRate      = lrDebrisParameters.Trail_MasterEmissionRate_Shiny() * lfEmissionRateFactor;
            lfEmissionThreshold = lrDebrisParameters.Trail_EmissionThreshold_Shiny();
            break;

        case BrnParticle::Native::eDebrisArray_Dark:
            lfParticleSizeMin   = lrDebrisParameters.Trail_ParticleSizeMin_Dark();
            lfParticleSizeMax   = lrDebrisParameters.Trail_ParticleSizeMax_Dark();
            lfEmissionRate      = lrDebrisParameters.Trail_MasterEmissionRate_Dark() * lfEmissionRateFactor;
            lfEmissionThreshold = lrDebrisParameters.Trail_EmissionThreshold_Dark();
            break;

        case BrnParticle::Native::eDebrisArray_HighDetail:
            lfParticleSizeMin   = lrDebrisParameters.Trail_ParticleSizeMin_HighDetail();
            lfParticleSizeMax   = lrDebrisParameters.Trail_ParticleSizeMax_HighDetail();
            lfEmissionRate      = lrDebrisParameters.Trail_MasterEmissionRate_HighDetail() * lfEmissionRateFactor;
            lfEmissionThreshold = lrDebrisParameters.Trail_EmissionThreshold_HighDetail();
            break;

        case BrnParticle::Native::eDebrisArray_Glass:
            lfParticleSizeMin   = lrDebrisParameters.Trail_ParticleSizeMin_GlassChunk();
            lfParticleSizeMax   = lrDebrisParameters.Trail_ParticleSizeMax_GlassChunk();
            lfEmissionRate      = lrDebrisParameters.Trail_MasterEmissionRate_GlassChunk() * lfEmissionRateFactor;
            lfEmissionThreshold = lrDebrisParameters.Trail_EmissionThreshold_GlassChunk();
            break;

        default:
            lfParticleSizeMin   = 0.0f;
            lfParticleSizeMax   = 0.0f;
            lfEmissionRate      = 0.0f;
            lfEmissionThreshold = 0.0f;
            CGS_FAIL_AT("Unknown Debris Type in HandleCrashingTrail !", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2046);
            break;
        }

        f32 lfNumParticlesToEmit = lfDistanceTravelled * lfEmissionRate
                                 + mafCrashingTrailAccumulators[leActiveRaceCarIndex][lnDebrisTypeLoop];

        Matrix44Affine lLastTransform = lRaceCarsPreviousTransform;
        const Vector3  lPosStep = (lRaceCarTransform.GetW() - lRaceCarsPreviousTransform.GetW()) * VecFloat(1.0f / lfNumParticlesToEmit);

        u32 luNumberOfParticlesToEmit = 0;
        if (lfNumParticlesToEmit >= lfEmissionThreshold)
        {
            luNumberOfParticlesToEmit = static_cast<u32>(lfNumParticlesToEmit);
        }
        mafCrashingTrailAccumulators[leActiveRaceCarIndex][lnDebrisTypeLoop] = lfNumParticlesToEmit - static_cast<f32>(luNumberOfParticlesToEmit);

        f32 lfTimeDelta = lfCurrentTimeStep * (1.0f / lfNumParticlesToEmit);

        for (u32 luDebrisParticle = 0; luDebrisParticle < luNumberOfParticlesToEmit; ++luDebrisParticle)
        {
            Vector3 lvPosition = mRandom.RandomSignedVector3() * lvVolumeHalfExtent;
            lvPosition = TransformPoint(lvPosition, lLastTransform);

            Vector3 lvVelocity = lvPosition - lLastTransform.GetW();
            lvVelocity *= VecFloat(mRandom.RandomFloat(lfParticleVelocityScaleMin, lfParticleVelocityScaleMax));
            lvVelocity += lvInheritedVelocity * VecFloat(mRandom.RandomFloat(0.1f, 0.4f));   // 0x82004014, span 0.3f 0x82004740

            Vector3 lvRotationAxis = mRandom.RandomUnitVector();
            f32 lfRandomSize = mRandom.RandomFloat(lfParticleSizeMin, lfParticleSizeMax);

            mParticleModule.SpawnDebris(lvPosition, lvVelocity, static_cast<BrnParticle::Native::EDebrisArrayID>(lnDebrisTypeLoop),
                                        lvRotationAxis, lfRandomSize, lfLastEmissionTime, lParticleColour);

            lfLastEmissionTime += lfTimeDelta;
            lLastTransform.SetW(lLastTransform.GetW() + lPosStep);
        }
    }

    // The impact smoke.
    lfParticleSizeMin = lrDebrisParameters.Trail_ParticleSizeMin_Smoke();
    lfParticleSizeMax = lrDebrisParameters.Trail_ParticleSizeMax_Smoke();
    lfEmissionRate    = lrDebrisParameters.Trail_MasterEmissionRate_Smoke() * lfEmissionRateFactor;

    f32 lfNumParticlesToEmit = lfEmissionRate * lfDistanceTravelled + mafCrashingTrailAccumulators[leActiveRaceCarIndex][5];

    Matrix44Affine lLastTransform = lRaceCarsPreviousTransform;
    const Vector3  lPosStep = (lRaceCarTransform.GetW() - lRaceCarsPreviousTransform.GetW()) * VecFloat(1.0f / lfNumParticlesToEmit);

    u32 luNumberOfParticlesToEmit = 0;
    if (lfNumParticlesToEmit >= 0.0f)
    {
        luNumberOfParticlesToEmit = static_cast<u32>(lfNumParticlesToEmit);
    }
    mafCrashingTrailAccumulators[leActiveRaceCarIndex][5] = lfNumParticlesToEmit - static_cast<f32>(luNumberOfParticlesToEmit);

    f32 lfLastEmissionTime = lfCurrentTime;
    f32 lfTimeDelta = lfCurrentTimeStep * (1.0f / lfNumParticlesToEmit);

    for (u32 luDebrisParticle = 0; luDebrisParticle < luNumberOfParticlesToEmit; ++luDebrisParticle)
    {
        Vector3 lvPosition = mRandom.RandomSignedVector3() * lvVolumeHalfExtent;
        lvPosition = TransformPoint(lvPosition, lLastTransform);

        Vector3 lvVelocity = lvPosition - lLastTransform.GetW();
        lvVelocity *= VecFloat(mRandom.RandomFloat(lfParticleVelocityScaleMin, lfParticleVelocityScaleMax));
        lvVelocity += lvInheritedVelocity * VecFloat(mRandom.RandomFloat(0.1f, 0.4f));   // 0x82004014, span 0.3f 0x82004740

        Vector3 lvRotationAxis = mRandom.RandomUnitVector();
        f32 lfRandomSize = mRandom.RandomFloat(lfParticleSizeMin, lfParticleSizeMax);

        mParticleModule.SpawnSimple(lvPosition, lvVelocity, BrnParticle::Native::eParticleArray_ImpactSmoke,
                                    lfRandomSize, lfLastEmissionTime, 1.0f);

        lfLastEmissionTime += lfTimeDelta;
        lLastTransform.SetW(lLastTransform.GetW() + lPosStep);
    }
}

// =============================================================================
// RestartEffects  @0x822793E0  (DWARF :2110) -- the QA "restart" latch.
// =============================================================================
void EffectsModule::RestartEffects()
{
    sbRestartEffects = true;
}

// HandleQADebugTests @0x82291700. The restart latch resets the particle simulation rate
// when Effects debugging is disabled. It also updates the selected local point on the
// existing test LION effect and starts, positions, or stops the QA test effect from the
// page's mbQAEnabled gate. ARTIST's reused stack vector for row8 is fully written
// before lvx/stvx at82291910/24; its later stack stores prepare row10.
void EffectsModule::HandleQADebugTests(f32 /*lfDt*/, f32 /*lfTime*/, const RaceCarState* lpRaceCarState)
{
    if (sbRestartEffects)
    {
        sbRestartEffects = false;
        if (!mDebugComponent.IsEnabled())                 // +0x2C34D
            mParticleModule.mfSimulationRate = 1.0f;      // +0x23B70
    }

    // The X360 dword at 0x82FAD270 is a low-bit lazy-init latch for the eleven vectors at
    // 0x82FAD1C0. Set the bit before writing the rows, matching the original instruction order.
    if ((guQADebugEffectPointInitFlags & 1u) == 0)
    {
        guQADebugEffectPointInitFlags |= 1u;
        {
            const rw::math::vpu::Vector4 lAggregateValue(-1.0f, -0.5f,  1.4f, 0.0f );
            gaQADebugEffectPoints[0] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(1.0f, -0.5f,  1.4f, 0.0f );
            gaQADebugEffectPoints[1] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(-1.0f, -0.5f, -1.25f, 0.0f );
            gaQADebugEffectPoints[2] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(1.0f, -0.5f, -1.25f, 0.0f );
            gaQADebugEffectPoints[3] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f, -0.5f,  2.0f, 0.0f );
            gaQADebugEffectPoints[4] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f,  0.0f,  0.0f, 0.0f );
            gaQADebugEffectPoints[5] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f,  0.0f,  0.0f, 0.0f );
            gaQADebugEffectPoints[6] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f,  0.0f,  0.0f, 0.0f );
            gaQADebugEffectPoints[7] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f, -0.4f,  1.4f, 0.0f );
            gaQADebugEffectPoints[8] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f, -0.4f, -1.75f, 0.0f );
            gaQADebugEffectPoints[9] = lAggregateValue;
        }
        {
            const rw::math::vpu::Vector4 lAggregateValue(0.0f, -0.5f,  0.0f, 0.0f );
            gaQADebugEffectPoints[10] = lAggregateValue;
        }
    }

    BrnParticle::LionEffect* const lpInstanceEffect = mParticleModule.GetLionEffect(mEffectInstanceHandle);
    if (lpInstanceEffect != 0)
    {
        const rw::math::vpu::Vector4& lrPoint = gaQADebugEffectPoints[liEffectInstanceIndex];
        const Matrix44Affine& lrCarTransform = lpRaceCarState->mTransform;
        Matrix44Affine& lrEffectTransform = lpInstanceEffect->mTransform;
        lrEffectTransform.xAxis = lrCarTransform.xAxis;
        lrEffectTransform.yAxis = lrCarTransform.yAxis;
        lrEffectTransform.zAxis = lrCarTransform.zAxis;

        Vector3 lvPosition = lrCarTransform.wAxis;
        lrEffectTransform.wAxis = lvPosition;
        lpInstanceEffect->muFlags |= BrnParticle::LionEffect::EPPE_FLAG_CHANGED;
    }

    if (mDebugComponent.QAEnabled())
    {
        BrnParticle::LionEffect* const lpQAEffect = mParticleModule.GetLionEffect(mQAEffectHandle);
        if (lpQAEffect == 0)
        {
            mQAEffectHandle = mParticleModule.StartLionEffect(
                BrnParticle::ParticleDescription::HashString(KAC_QA_EFFECT), KAC_QA_EFFECT, 0u);
        }
        else
        {
            lpQAEffect->mTransform.xAxis = lpRaceCarState->mTransform.xAxis;
            lpQAEffect->mTransform.yAxis = lpRaceCarState->mTransform.yAxis;
            lpQAEffect->mTransform.zAxis = lpRaceCarState->mTransform.zAxis;
            lpQAEffect->mTransform.wAxis = lpRaceCarState->mTransform.wAxis;
            lpQAEffect->muFlags |= BrnParticle::LionEffect::EPPE_FLAG_CHANGED;
        }
    }
    else
    {
        ParticleEffectHelper lHelper(mParticleModule);
        lHelper.StopEffect(mQAEffectHandle);
    }
}

void EffectsModule::OnAttribEdit(const Attrib::Collection*, u64)
{
    gpEffectsModule->mResetAttribs = true;
}

// =============================================================================
// HandlePlayerTriangleCache  @0x82296EA0  (DWARF :2083)
// =============================================================================
void EffectsModule::HandlePlayerTriangleCache(const EffectsIO::InputBuffer* lpInput,
                                              const RaceCarState* lpRaceCarState,
                                              ActiveRaceCarData& lActiveRaceCar)
{
    // DWARF EffectsModule.cpp:2083: no locals beyond the parameters. ARTIST re-calls
    // GetTriangleCacheInterface for every use and re-reads miRaceCarID (+1088, lwz 0x440) per call
    // (0x82296EF0..0x82296F18, 0x82296F50..0x82296F7C).
    if (lActiveRaceCar.JustStartedCrashing())
    {
        mCrashTriangleCache.ResetAndPrimeCache(
            lpInput->GetTriangleCacheInterface()->GetCache(lpRaceCarState->miRaceCarID),
            lpInput->GetTriangleCacheInterface()->GetNumCachedTriangleBatches(lpRaceCarState->miRaceCarID));
    }
    else if (lActiveRaceCar.IsCrashing())
    {
        mCrashTriangleCache.AddTriangles(
            lpInput->GetTriangleCacheInterface()->GetCache(lpRaceCarState->miRaceCarID),
            lpInput->GetTriangleCacheInterface()->GetNumCachedTriangleBatches(lpRaceCarState->miRaceCarID));
    }
    else if (lActiveRaceCar.JustFinishedCrashing())
    {
        mCrashTriangleCache.Reset();
        // The "crash triangle cache cleared" post to the dispatch thread. MEASURED at
        // 0x82296FB0..0x82296FC8:
        //     li r5, 0 ; li r4, 0 ; addi r3, r3, -0x7DFC
        //     bl CgsModule::VariableEventQueue<16384,16>::AllocateEventSafe
        // i.e. AllocateEventSafe(liType = 0, liSize = 0) -- a payload-less type-0 record. The
        // result is NOT tested: the bl is followed straight by `addi r1,r1,0x80 ; b
        // __restgprlr_27`, so there is no null check here to reproduce and none is added.
        //
        // ⭐ WHICH queue is pinned by ARITHMETIC, not by trusting the symbol name: r3 is
        // r28 + (3 << 16) - 0x7DFC == this + 0x28204, and mParticleModule sits at +0xA80
        // (EffectsModule.h:406) with mInterThreadEventQueue at +0x27784 inside it --
        // 0xA80 + 0x27784 == 0x28204 exactly.
        //
        // ⚠️ CORRECTED 2026-09-06. This was announced as "NOT RECONSTRUCTED: the inter-thread
        // queue is a placeholder". That was true when it was written and became FALSE in this
        // same wave, when the queue was promoted from a u8[0x4018] span to the real
        // VariableEventQueue<16384,16>. A stale "it is a placeholder" is the reason to re-read
        // these notes rather than trust them: nothing would have failed, the post would simply
        // have gone on not happening while the comment explained why it could not.
        //
        // Type 0 is eParticleEvent_ClearAllDebrisBuckets. Its CONSUMER is still announced --
        // but for an unrelated reason (BrnDebrisArray.cpp is deliberately unmounted), and that
        // announcement lives at the consumer, in ParticleModule_SparkEvents.cpp.
        mParticleModule.mInterThreadEventQueue.AllocateEventSafe(
            BrnParticle::eParticleEvent_ClearAllDebrisBuckets, 0);
    }
}

// =============================================================================
// HandleGameActions  @0x82296FD8  (DWARF :2206)
// =============================================================================
void EffectsModule::HandleGameActions(const CgsModule::VariableEventQueue<13312, 16>* lpGameActionQueue,
                                      const EffectsIO::InputBuffer* lpEffectsInputBuffer)
{
    using namespace BrnGameState::GameStateModuleIO;

    CGS_ASSERT_AT(lpGameActionQueue != 0, "lpGameActionQueue != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2312);   // EffectsModule.cpp:2312

    // DWARF's locals in declaration order (EffectsModule.cpp:2210 / :2211 / :2213), none initialised:
    // ARTIST stores nothing before GetFirstEvent (0x82297020..0x82297028).
    s32 liActionSize;
    const CgsModule::Event* lpAction;
    s32 liType = lpGameActionQueue->GetFirstEvent(&lpAction, &liActionSize);
    while (lpAction != 0)
    {
        // The arms follow ARTIST's own layout (0x822972AC..0x822973F4: intro start / stop, prepare, stop mode,
        // just bounced, then the two slip-stream stunt records), which is the source order, not the id order.
        switch (liType)
        {
        case E_ACTION_START_MODE_INTRO:  // 29
            mbEventIntroActive = true;
            break;
        case E_ACTION_STOP_MODE_INTRO:   // 30
            mbEventIntroActive = false;
            break;
        case E_ACTION_PREPARE_FOR_MODE:  // 23: the mode type word at record +376
        {
            const PrepareForModeAction* lpPfmAction = static_cast<const PrepareForModeAction*>(lpAction);   // :2238
            const BrnGameState::GameModeParams* lpGameModeParams = lpPfmAction->GetGameModeParams();   // :2239
            meCurrentGameMode = lpGameModeParams->GetGameModeType();
            break;
        }
        case E_ACTION_STOP_MODE:         // 39
            meCurrentGameMode = E_MODE_NONE;
            mCrashTriangleCache.Reset();
            break;
        case E_ACTION_JUST_BOUNCED:      // 144 (`mr r4, r28` -- the record itself, 0x822972E4)
        {
            const JustBouncedAction* const lpJustBouncedAction = static_cast<const JustBouncedAction*>(lpAction);
            HandleShowtimeTrafficBounce(lpJustBouncedAction, lpEffectsInputBuffer);
            break;
        }
        case E_ACTION_INPROGRESS_STUNT:  // 16
        {
            // The record is the tree's InProgressStuntAction (BrnGameActions.h:3091): +0x18 mfConvoyLegDistance is the
            // slip-stream blend ARTIST loads with lfs (0x822973AC) and +0x1C miCarInFrontIndex the car in front, -1 for none
            // (0x82297304); both members are console-only (DWARF's struct ends at +0x14).
            if ((static_cast<const InProgressStuntAction*>(lpAction)->muStuntActionInProgress & KU_STUNT_IN_PROGRESS_SLIPSTREAM) == KU_STUNT_IN_PROGRESS_SLIPSTREAM
                && static_cast<const InProgressStuntAction*>(lpAction)->miCarInFrontIndex != -1)
            {
                const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars = lpEffectsInputBuffer->GetActiveRaceCarInterface();
                CGS_ASSERT_AT(lpActiveRaceCars != 0, "Cannot find the RaceCarInterface", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2381);
                CGS_ASSERT_AT(static_cast<const InProgressStuntAction*>(lpAction)->miCarInFrontIndex < static_cast<s32>(KU_NUM_ACTIVE_RACE_CARS), "Invalid RaceCarIndex",
                              CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2383);
                if (lpActiveRaceCars->IsRaceCarActive(static_cast<EActiveRaceCarIndex>(static_cast<const InProgressStuntAction*>(lpAction)->miCarInFrontIndex)))
                {
                    const RaceCarState* lpState = lpActiveRaceCars->GetRaceCarState(static_cast<EActiveRaceCarIndex>(static_cast<const InProgressStuntAction*>(lpAction)->miCarInFrontIndex));
                    CGS_ASSERT_AT(lpState != 0, "Cannot find the RaceCarState for the Car in front of the player in the convoy",
                                  CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2388);
                    HandleConvoySlipStream(static_cast<const InProgressStuntAction*>(lpAction)->mfConvoyLegDistance, lpState->mTransform);
                }
                else if (muSlipStreamEffectHandle != BrnParticle::LionEffect::KU_HANDLE_INVALID)
                {
                    BrnParticle::LionEffect* lpEffect = mParticleModule.GetLionEffect(muSlipStreamEffectHandle);
                    mParticleModule.StopLionEffect(lpEffect);
                    muSlipStreamEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
                }
            }
            break;
        }
        case E_ACTION_COMPLETED_STUNT:   // 15
        {
            if ((static_cast<const CompletedStuntAction*>(lpAction)->muStuntActionComplete & KU_STUNT_COMPLETE_SLIPSTREAM) == KU_STUNT_COMPLETE_SLIPSTREAM)
            {
                if (muSlipStreamEffectHandle != BrnParticle::LionEffect::KU_HANDLE_INVALID)
                {
                    BrnParticle::LionEffect* lpEffect = mParticleModule.GetLionEffect(muSlipStreamEffectHandle);
                    mParticleModule.StopLionEffect(lpEffect);
                    muSlipStreamEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
                }
            }
            break;
        }
        default:
            break;
        }
        liType = lpGameActionQueue->GetNextEvent(lpAction, &lpAction, &liActionSize);
    }
}

bool EffectsModule::JunkyardVfxReadLine(const char* label, char* output, s32 capacity, const char** cursor)
{
    CGS_ASSERT_AT(label != NULL && label[0] != '\0', "( lpacLabel != NULL ) && ( lpacLabel[0] != '\\0' )", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2455);
    const s32 labelLength = static_cast<s32>(strlen(label));
    for (;;)
    {
        while (**cursor == '\n' || **cursor == '\r' || **cursor == ' ')
            ++*cursor;
        if (**cursor == '\0')
            return false;
        if (_strnicmp(*cursor, label, labelLength) == 0)
            break;
        if ((*cursor)[0] != '/' || (*cursor)[1] != '/')
            return false;
        // ARTIST skips a // comment through the first newline, or returns at EOF.
        while (**cursor != '\n' && **cursor != '\r')
        {
            ++*cursor;
            if (**cursor == '\0')
                return false;
        }
    }
    *cursor += labelLength;
    while (**cursor == ' ')
        ++*cursor;
    if (**cursor != '=')
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream stream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        stream << "Found label \"" << label << "\" but no '='";
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2484));
        CgsDev::Assert::EndAssert();
        return false;
    }
    do { ++*cursor; } while (**cursor == ' ');
    char* lpcCopyChar = output;
    while (**cursor != ' ')
    {
        if (**cursor == '\0' || **cursor == '\n' || **cursor == '\r')
            break;
        if (static_cast<u32>(lpcCopyChar - output) >= static_cast<u32>(capacity - 1))
        {
            output[capacity - 1] = '\0';
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream stream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            stream << "Parameter is too long\n" << output;
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2501));
            CgsDev::Assert::EndAssert();
            return false;
        }
        *lpcCopyChar = **cursor;
        ++lpcCopyChar;
        ++*cursor;
    }
    if (lpcCopyChar == output)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream stream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        stream << "Missing parameter \"" << label << "\"";
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2508));
        CgsDev::Assert::EndAssert();
        return false;
    }
    *lpcCopyChar = '\0';
    return true;
}

f32 EffectsModule::JunkyardVfxStringToFloat(const char* lpacString)
{
    const char* lpcChar = lpacString;
    f32 lfSign = 1.0f;
    if (*lpcChar == '-')
    {
        ++lpcChar;
        lfSign = -1.0f;
    }
    f32 lfValue = 0.0f;
    while (*lpcChar >= '0' && *lpcChar <= '9')
        lfValue = lfValue * 10.0f + static_cast<f32>(*lpcChar++ - '0'); // 0x82004A20
    if (*lpcChar == '.')
    {
        ++lpcChar;
        f32 lfDecimal = 0.1f; // 0x82004014
        while (*lpcChar >= '0' && *lpcChar <= '9')
        {
            lfValue = static_cast<f32>(*lpcChar++ - '0') * lfDecimal + lfValue;
            lfDecimal *= 0.1f; // 0x82004014
        }
    }
    CGS_ASSERT_AT(*lpcChar == '\0', "*lpcChar == '\\0'", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2567);
    return lfValue * lfSign;
}

void EffectsModule::JunkyardVfxStart(Vector3 cameraPosition)
{
    for (u32 i = 0; i < KU_MAX_JUNKYARD_VFX; ++i)
        CGS_ASSERT_AT(maJunkyardEffectHandles[i] == BrnParticle::LionEffect::KU_HANDLE_INVALID,
                   "maJunkyardEffectHandles[luCount] == BrnParticle::LionEffect::KU_HANDLE_INVALID", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2580);

    const void* layout = ((const Attrib::Instance&)mJunkYardLocatorsData).GetLayoutPointer();
    const char* cursor = *static_cast<const char* const*>(layout);
    char value[200];
    u32 count = 0;
    while (JunkyardVfxReadLine("x", value, sizeof(value), &cursor))
    {
        const f32 x = JunkyardVfxStringToFloat(value);
        if (!JunkyardVfxReadLine("y", value, sizeof(value), &cursor))
        {
            CGS_FAIL_AT("Missing parameter 'y'.", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2607);
            return;
        }
        const f32 y = JunkyardVfxStringToFloat(value);
        if (!JunkyardVfxReadLine("z", value, sizeof(value), &cursor))
        {
            CGS_FAIL_AT("Missing parameter 'z'.", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2613);
            return;
        }
        const f32 z = JunkyardVfxStringToFloat(value);
        __vector4 angle;
        if (JunkyardVfxReadLine("angle", value, sizeof(value), &cursor))
            angle = VecFloat(JunkyardVfxStringToFloat(value) * 0.017453292f).mV;
        else
            angle = __vmulfp(mRandom.RandomVecFloat().mV, K_VECFLOAT_TWOPI.mV);
        if (!JunkyardVfxReadLine("name", value, sizeof(value), &cursor))
        {
            CGS_FAIL_AT("Missing parameter 'name'.", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2631);
            return;
        }
        const Vector3 position(x, y, z);
        const __vector4 delta = __vsubfp(position.mV, cameraPosition.mV);
        unsigned int withinCR;
        __vcmpgtfpR(VecFloat(10000.0f).mV, __vmsum3fp(delta, delta), &withinCR);
        if ((withinCR & 0x80u) == 0)
            continue;
        if (count == KU_MAX_JUNKYARD_VFX)
        {
            CGS_FAIL_AT("Too many effects in junkyard. Ask Tom or Tad to increase KU_MAX_JUNKYARD_VFX.", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2643);
            return;
        }
        const u32 handle = mParticleModule.StartLionEffect(BrnParticle::ParticleDescription::HashString(value), value, 0);
        BrnParticle::LionEffect* effect = mParticleModule.GetLionEffect(handle);
        if (effect != NULL)
        {
            f32 sine, cosine;
            Utils::SinCosCycles(angle.x, sine, cosine);
            const Vector3 axisX(1.0f, 0.0f, 0.0f);
            const Vector3 axisZ(0.0f, 0.0f, 1.0f);
            Matrix44Affine transform;
            transform.xAxis.mV = __vmaddfp(axisX.mV, VecFloat(sine).mV, __vmulfp(axisZ.mV, VecFloat(cosine).mV));
            transform.yAxis = AxisY();
            transform.zAxis.mV = __vsubfp(__vmulfp(axisZ.mV, VecFloat(sine).mV), __vmulfp(axisX.mV, VecFloat(cosine).mV));
            transform.wAxis = position;
            effect->SetTransform(transform);
            effect->SetStateBlendFactor(mRandom.RandomFloat());
            maJunkyardEffectHandles[count++] = handle;
        }
    }
}

void EffectsModule::JunkyardVfxStop()
{
    for (u32 i = 0; i < KU_MAX_JUNKYARD_VFX; ++i)
    {
        BrnParticle::LionEffect* effect = mParticleModule.GetLionEffect(maJunkyardEffectHandles[i]);
        if (effect != NULL)
            mParticleModule.StopLionEffect(effect);
        maJunkyardEffectHandles[i] = BrnParticle::LionEffect::KU_HANDLE_INVALID;
    }
}

// DoSparkShower @0x822920C0 (DWARF EffectsModule.cpp:2521).
void EffectsModule::DoSparkShower(const SparkShowerController& lSparkShowerController,
                                  const VecFloat lSparkShowerControllerLerp,
                                  const Matrix44Affine& lEmitterTransform,
                                  const Vector3 lEmitterVelocity,
                                  const f32 lfCurrentTime,
                                  const f32 lfGroundPlaneY,
                                  const u32 luNumToSpawn)
{
    if (luNumToSpawn > 0)
    {
        const Vector4 lLateralAngleMinMaxForwardAngleMinMax = lSparkShowerController.GetLateralAngleMinMaxForwardAngleMinMax(lSparkShowerControllerLerp);
        const Vector4 lVelocityMinMaxInheritedVelocityMinMax = lSparkShowerController.GetSpawnVelocityMinMaxInheritedVelocityMinMax(lSparkShowerControllerLerp);
        const Vector4 lSpawnSizeMinMaxSpawnRadiusXSpawnRadiusYZ = lSparkShowerController.GetSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ(lSparkShowerControllerLerp);
        const f32 lfVelocityScaleSpeedThreshold = lSparkShowerController.GetVelocitySpeedScaleThreshold();
        const f32 lfReflectionAmount = lSparkShowerController.GetReflectionAmount();
        const BrnParticle::Native::ESparkArrayID leSparkArrayId = lSparkShowerController.GetSparkArrayId();

        const Vector4 lLateralAngleMinMaxForwardAngleMinMaxRadians = lLateralAngleMinMaxForwardAngleMinMax * K_VECFLOAT_DEGREES_TO_RADIANS;

        mParticleModule.SpawnSparkShowerFromPoint(lEmitterTransform,
                                                  lLateralAngleMinMaxForwardAngleMinMaxRadians,
                                                  lVelocityMinMaxInheritedVelocityMinMax,
                                                  lEmitterVelocity,
                                                  lSpawnSizeMinMaxSpawnRadiusXSpawnRadiusYZ,
                                                  lfCurrentTime,
                                                  lfGroundPlaneY,
                                                  lfVelocityScaleSpeedThreshold,
                                                  lfReflectionAmount,
                                                  luNumToSpawn,
                                                  leSparkArrayId);
    }
}

// -------------------------------------------------------------------------------------------------
// BurstAreaEmitParticles @0x82292160 (346 instr). The pane is the bilinear patch over its four corners,
// P(u, v) = A + u (B - A) + v (D - A) + u v (A - B + C - D). lfArea * lfParticleDensity pieces (the loop runs
// while its VecFloat count is below that, so a fractional count rounds up), each:
//   lParamsA = RandomiseXYZ over (2 + 0.01 c, 0.4, 3) .. (10 + 0.15 c, 0.6, 8), c = |inherited velocity|
//              clamped to 40 -- the outward speed, the share of the inherited velocity, the radial speed;
//   lParamsB = RandomiseXYZ over (0, 0, sqrt(min size)) .. (1, 1, sqrt(max size)) -- the spot (u, v) and the
//              root of the size (so the size is its square);
//   position   P(u, v);
//   velocity   normal * (4u(1-u) * 4v(1-v) * outward speed) + inherited * share + (P - centre) * radial speed
//              -- fastest from the middle of the pane, as glass bows out;
//   spin axis  CgsNumeric::Random::RandomUnitVector; colour white (the array's own colour wins for every
//              type but eDebrisArray_Coloured).
// Every multiply-add the console fuses is fused here (vmaddfp / vmaddcfp128 / fmadds: std::fma), every
// other operation rounds where it does; the vector idioms are the ones ProcessRaceCarContacts uses (Dot3,
// CrossPermuted, GuardedLength3 -- see their banner).
// -------------------------------------------------------------------------------------------------
void EffectsModule::BurstAreaEmitParticles(Vector3* lpCorners,
                                           const Vector3 lvNormal,
                                           const Vector3 lvInheritedVelocity,
                                           BrnParticle::Native::EDebrisArrayID leDebrisType,
                                           f32 lfCurrentTime,
                                           f32 lfSizeMin,
                                           f32 lfSizeMax,
                                           f32 lfParticleDensity)
{
    CGS_ASSERT_AT(lfSizeMax >= lfSizeMin, "lfSizeMax >= lfSizeMin", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2732);
    CGS_ASSERT_AT(lfSizeMin > 0.0f, "lfSizeMin > 0.0f", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2733);
    CGS_ASSERT_AT(lfSizeMax > 0.0f, "lfSizeMax > 0.0f", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2734);
    CGS_ASSERT_AT(lfParticleDensity > 0.0f, "lfParticleDensity > 0.0f", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2735);

    const VecFloat lfZero = rw::math::vpu::GetVecFloat_Zero();
    const VecFloat lfHalf = rw::math::vpu::GetVecFloat_Half();
    const VecFloat lfOne = rw::math::vpu::GetVecFloat_One();
    const VecFloat lfFour = rw::math::vpu::GetVecFloat_Two() + rw::math::vpu::GetVecFloat_Two();

    const Vector3 lCornerA = lpCorners[0];
    const Vector3 lCornerB = lpCorners[1];
    const Vector3 lCornerC = lpCorners[2];
    const Vector3 lCornerD = lpCorners[3];

    const Vector3 lBminusA = lCornerB - lCornerA;
    const Vector3 lCminusA = lCornerC - lCornerA;
    const Vector3 lDminusA = lCornerD - lCornerA;
    const Vector3 lDminusB = lCornerC - lCornerB;   // DWARF's name; ARTIST subtracts corner B from corner C (0x82292284)
    const Vector3 lAminusBplusCminusB = lDminusB - lDminusA;
    const Vector3 lCentrePos = (lCornerA + lCornerB + lCornerC + lCornerD) * (lfHalf * lfHalf);

    const Vector3 lCrossABC = Cross(lBminusA, lCminusA);
    const Vector3 lCrossACD = Cross(lCminusA, lDminusA);
    // DWARF :2592 also lists lfWidthOverHeight, whose value nothing reads: neither console keeps code for it.
    const VecFloat lfArea = (Magnitude(lCrossABC) + Magnitude(lCrossACD)) * lfHalf;

    const VecFloat lfSpawnCount = lfArea * VecFloat(lfParticleDensity);

    const f32 lfInheritedVelocityMagnitude = Magnitude(lvInheritedVelocity);
    const f32 lfInheritedVelocityMagnitudeClamped = rw::math::fpu::Min(lfInheritedVelocityMagnitude, 40.0f);   // 0x82004D0C

    // x: the speed away from the area, y: the share of the inherited velocity, z: the speed away from the centre.
    Utils::Vector3Randomiser lRandomiserA;
    lRandomiserA.Prepare(Vector3(lfInheritedVelocityMagnitudeClamped * 0.01f + 2.0f,
                                 0.4f /* 0x82011C18 */,
                                 3.0f /* 0x8200DD24 */),
                         Vector3(lfInheritedVelocityMagnitudeClamped * 0.15f + 10.0f,
                                 0.6f,
                                 8.0f));

    // x, y: the place on the area, z: the square root of the size.
    Utils::Vector3Randomiser lRandomiserB;
    lRandomiserB.Prepare(Vector3(lfZero, lfZero, VecFloat(rw::math::fpu::Sqrt(lfSizeMin))),
                         Vector3(lfOne, lfOne, VecFloat(rw::math::fpu::Sqrt(lfSizeMax))));

    for (VecFloat lfCount = lfZero; lfCount < lfSpawnCount; lfCount += lfOne)
    {
        const Vector3 lParamsA = lRandomiserA.RandomiseXYZ(mRandom);
        const Vector3 lParamsB = lRandomiserB.RandomiseXYZ(mRandom);

        rw::math::vpu::Vector2 lUV(lParamsB.GetVector());
        const Vector3 lSpawnPos = lCornerA + lDminusA * lUV.Y() + (lBminusA + lAminusBplusCminusB * lUV.Y()) * lUV.X();

        const rw::math::vpu::Vector2 lOutVelScale = (lUV - lUV * lUV) * lfFour;

        const Vector3 lOutwardsVelocity = lvNormal * (lOutVelScale.X() * lOutVelScale.Y() * lParamsA.X());
        const Vector3 lInheritedVelocity = lvInheritedVelocity * lParamsA.Y();
        const Vector3 lRadialVelocity = (lSpawnPos - lCentrePos) * lParamsA.Z();
        const Vector3 lSpawnVelocity = lOutwardsVelocity + lInheritedVelocity + lRadialVelocity;

        const f32 lfSizeScale = lParamsB.Z() * lParamsB.Z();

        mParticleModule.SpawnDebris(lSpawnPos, lSpawnVelocity, leDebrisType, mRandom.RandomUnitVector(), lfSizeScale, lfCurrentTime, Vector4(lfOne));
    }
}

// =============================================================================
// HandleConvoySlipStream  @0x822926C8   (called by HandleGameActions)
//   Drive the convoy slip-stream LION effect: lazily start it the first time (keying
//   KAC_SLIPSTREAM_EFFECT through ParticleDescription::HashString), then each call
//   re-point its world transform, clamp the passed blend to <= 1.0, flag the slot
//   changed and store the blend. (r4 is the f32 argument's GPR slot, not a parameter.)
// =============================================================================
void EffectsModule::HandleConvoySlipStream(f32 lfBlend, const rw::math::vpu::Matrix44Affine& lrTransform)
{
    if (muSlipStreamEffectHandle == BrnParticle::LionEffect::KU_HANDLE_INVALID)
    {
        // ARTIST loads the name pointer once and hands the same register to HashString and StartLionEffect
        // (0x822926FC lwz r31 ; 0x82292700 mr r3, r31 ; 0x82292710 mr r5, r31). DWARF has no entry for this
        // X360-only function, so the local is not contradicted; the global is a non-const pointer (.data).
        const char* lpcEffectName = KAC_SLIPSTREAM_EFFECT;
        const u32 luNameHash = BrnParticle::ParticleDescription::HashString(lpcEffectName);
        muSlipStreamEffectHandle = mParticleModule.StartLionEffect(luNameHash, lpcEffectName, 0);
    }

    const u32 luHandle = muSlipStreamEffectHandle;
    BrnParticle::LionEffect* lpEffect = mParticleModule.GetLionEffect(luHandle);
    CGS_ASSERT_AT(lpEffect != 0, "Lion Effect is NULL when it shouldn't be (SlipStream Effect)", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2845);

    lpEffect->mTransform = lrTransform;
    // ARTIST clamps as a scalar, then broadcasts it into a VecFloat at 0x822927C8..0x822927E8.
    const rw::math::vpu::VecFloat lfClampedBlend(rw::math::fpu::Min(lfBlend, 1.0f));
    lpEffect->muFlags |= BrnParticle::LionEffect::EPPE_FLAG_CHANGED;
    lpEffect->mfStateBlendFactor = lfClampedBlend;
}

void EffectsModule::HandleShowtimeTrafficBounce(
         const BrnGameState::GameStateModuleIO::JustBouncedAction* lpJustBouncedAction,
         const EffectsIO::InputBuffer* lpEffectsInputBuffer)
{
    // :2859 -- tested only without a record (`cmplwi r24, 0 ; bne` 0x8229283C), through the inlined IsPlaying.
    CGS_ASSERT_AT((lpJustBouncedAction != 0)
               || (lpJustBouncedAction == 0 && mEffectsSerialiser.IsPlaying()),
               "( NULL != lpJustBouncedAction ) || ( NULL == lpJustBouncedAction && mReplayEffectsSerialiser.IsPlaying() )", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2859);
    CGS_ASSERT_AT(lpEffectsInputBuffer != 0, "NULL != lpEffectsInputBuffer", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2860);                   // :2860

    const CgsSystem::TimerStatus* const lpTimerStatus =
        lpEffectsInputBuffer->GetTimerStatusInterface()->GetSimTimerStatus();                  // `addi r31, r11, 0x18`
    const BrnDirector::Camera::Camera* const lpCamera = lpEffectsInputBuffer->GetCameraInput();
    const RCEntityActiveRaceCarOutputInterface* const lpActiveRaceCarInterface =
        lpEffectsInputBuffer->GetActiveRaceCarInterface();
    CGS_ASSERT_AT(lpTimerStatus != 0, "NULL != lpTimerStatus", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2867);                                    // :2867
    CGS_ASSERT_AT(lpCamera != 0, "NULL != lpCamera", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2868);                                              // :2868
    CGS_ASSERT_AT(lpActiveRaceCarInterface != 0, "NULL != lpActiveRaceCarInterface", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2869);              // :2869

    // (f32)seconds + fraction (`fcfid ; frsp ; fadds` 0x8229296C..0x8229297C).
    const f32 lfCurrentTime = lpTimerStatus->GetTime().GetFloatVal();

    // `fabs ; fcmpu ; blt` to the exit (0x82292984..0x82292990): only a gap BELOW 0.5 s skips, so a NaN gap goes on.
    if (std::fabs(lfCurrentTime - mfLastShowtimeBounceEffectTime) < 0.5f /* 0x82001DA0 */)
    {
        return;
    }

    // :2690. The PS3 build, which has no effects replay, initialises a const bool here; ARTIST's replay arm sets it apart from the
    // live test (0x822929C8, 0x822929D0..0x822929F0), so it is assigned in two places.
    bool lbVehicleImpact;
    if (mEffectsSerialiser.IsPlaying())
        lbVehicleImpact = true;
    else
        lbVehicleImpact = lpJustBouncedAction->mbOnCar && lpJustBouncedAction->mbGoodImpact;
    if (!lbVehicleImpact)
    {
        return;
    }

    CGS_ASSERT_AT(lpActiveRaceCarInterface->IsPlayerCarActive() && lpActiveRaceCarInterface->IsPlayerCarCrashing(),
               "lpActiveRaceCarInterface->IsPlayerCarActive() && lpActiveRaceCarInterface->IsPlayerCarCrashing()", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 2896);   // :2896
    const EActiveRaceCarIndex lePlayerCarIndex = lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex();       // :2696
    const RaceCarState* const lpRaceCarState   = lpActiveRaceCarInterface->GetRaceCarState(lePlayerCarIndex);   // :2697

    // A replay supplies the bounce's place and angle; a live bounce draws the angle and, when recording, hands both over.
    EffectsStaticLayout* const lpLayout = mEffectsSerialiser.GetStaticLayout();
    Vector3 lContactPosition;
    VecFloat lAngle;
    if (mEffectsSerialiser.IsPlaying())
    {
        lContactPosition = lpLayout->mShowtimeBouncePosition;
        lAngle = VecFloat(lpLayout->mShowtimeBounceAngle.mV);
    }
    else
    {
        lContactPosition = lpJustBouncedAction->mContactPoint;
        lAngle = mRandom.RandomVecFloat() * K_VECFLOAT_TWOPI;
        if (mEffectsSerialiser.IsRecording())
        {
            lpLayout->mShowtimeBouncePosition = lContactPosition;
            lpLayout->mShowtimeBounceAngle = Vector3(lAngle.mV);
            lpLayout->mbShowtimeBouncePending = true;
        }
    }

    const Vector4 lSinCos = CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos(lAngle);     // :2702
    const Matrix44Affine lContactTransform(rw::math::vpu::GetVector3_XAxis() * lSinCos.X() + rw::math::vpu::GetVector3_ZAxis() * lSinCos.Y(),
                                           rw::math::vpu::GetVector3_YAxis(),
                                           rw::math::vpu::GetVector3_ZAxis() * lSinCos.X() - rw::math::vpu::GetVector3_XAxis() * lSinCos.Y(),
                                           lContactPosition);

    // :2711 / :2712 -- the burst of the car's debris, in the player's paint.
    const RwRGBAReal& lCarColourRGBA = lpActiveRaceCarInterface->GetRaceCarColour(lePlayerCarIndex);
    const Vector4 lCarColour(lCarColourRGBA.red, lCarColourRGBA.green, lCarColourRGBA.blue, lCarColourRGBA.alpha);
    mParticleModule.FireDebrisBurst(lContactPosition, lpCamera->GetTransform().wAxis, mCrashingDebrisParams.EmitterHalfExtents(), lpRaceCarState->mLinearVelocity,
                                    lfCurrentTime, 1.0f /* 0x82001C98 */, mCrashingDebrisParams, lCarColour);

    // :2727 laGlassPaneVerts (0x82292D00..0x82292D60): (w - x) - z, (w + x) - z, (w + x) + z, (w - x) + z.
    Vector3 laGlassPaneVerts[4];
    laGlassPaneVerts[0] = lContactTransform.GetW() - lContactTransform.GetX() - lContactTransform.GetZ();
    laGlassPaneVerts[1] = lContactTransform.GetW() + lContactTransform.GetX() - lContactTransform.GetZ();
    laGlassPaneVerts[2] = lContactTransform.GetW() + lContactTransform.GetX() + lContactTransform.GetZ();
    laGlassPaneVerts[3] = lContactTransform.GetW() - lContactTransform.GetX() + lContactTransform.GetZ();
    BurstAreaEmitParticles(laGlassPaneVerts, lContactTransform.yAxis, lpRaceCarState->mLinearVelocity, BrnParticle::Native::eDebrisArray_Glass,
                           lfCurrentTime, 1.25f /* 0x820092CC */, 2.75f /* 0x82013104 */,
                           100.0f /* 0x820049E0 */);

    // :2746..:2750 -- the spark shower. The count takes the OLD seed's high word (0x82292D94..0x82292DAC) and the size
    // lerp the NEXT one (its ring refill, 0x82292DF0), so the count is drawn first. The DWARF names
    // RandomUInt(luMin, luMax) (CgsRandom.h:302 luMod = max - min + 1); on this tree that reduction is RandomInt's --
    // CgsRandom.cpp's RandomUInt(min, max) reduces by max - min, one short (a FLAG there, not this lane's file).
    const u32 luSmallBurstSize = KI_SHOWTIME_BOUNCE_SMALL_BURST;
    const u32 luLargeBurstSize = KI_SHOWTIME_BOUNCE_LARGE_BURST;
    const u32 luNumToSpawn = static_cast<u32>(mRandom.RandomInt(luSmallBurstSize, luLargeBurstSize));
    const VecFloat lfSparkShowerControllerLerp = mRandom.RandomVecFloat();
    DoSparkShower(gSparkShowerControllerShowtimeBounce, lfSparkShowerControllerLerp, lContactTransform, lpRaceCarState->mLinearVelocity,
                  lfCurrentTime, (-1000.0f) /* 0x8200D4F8 */, luNumToSpawn);

    // :2763..:2771 -- the ExploShort LION effect in the next slot, the slot's old effect stopped first.
    BrnParticle::LionEffect* const lpOldLionEffect = mParticleModule.GetLionEffect(maShowtimeBounceEffectHandles[muNextShowtimeBounceEffect]);
    if (lpOldLionEffect != 0)
        mParticleModule.StopLionEffect(lpOldLionEffect);
    const char* const KAC_SHOWTIME_BOUNCE_EFFECT = "gamedb://burnout5/Burnout/Effects/ExploShort.lef.BurnoutFXLionEffectFile?ID=592011";   // :2769
    maShowtimeBounceEffectHandles[muNextShowtimeBounceEffect] = mParticleModule.StartLionEffect(KAC_SHOWTIME_BOUNCE_EFFECT, 0u);
    BrnParticle::LionEffect* const lpNewLionEffect = mParticleModule.GetLionEffect(maShowtimeBounceEffectHandles[muNextShowtimeBounceEffect]);
    if (lpNewLionEffect != 0)
    {
        lpNewLionEffect->SetTransform(lContactTransform);             // +0x10..+0x4F, then muFlags |= 4
        lpNewLionEffect->SetVelocity(lpRaceCarState->mLinearVelocity);                     // +0x50 / +0x54 / +0x58, then muFlags |= 0x24
        lpNewLionEffect->SetStateBlendFactor(mRandom.RandomFloat());  // +0x0C, then muFlags |= 4
        muNextShowtimeBounceEffect = (muNextShowtimeBounceEffect + 1u) % KU_MAX_SHOWTIME_BOUNCE_EFFECTS;   // `% 3`
    }

    mfLastShowtimeBounceEffectTime = lfCurrentTime;                   // `stfs f31, 0(r20)` 0x82292F80
}

// -------------------------------------------------------------------------------------------------
// HandleGlassSmashEventsForAllCars @0x82297420 (491 instr) -- see the region banner above.
// -------------------------------------------------------------------------------------------------
void EffectsModule::HandleGlassSmashEventsForAllCars(const EffectsIO::InputBuffer* lpEffectInputBuffer,
                                                     const RCEntityActiveRaceCarOutputInterface* /*lpActiveRaceCarInterface*/,
                                                     f32 /*lfCurrentTimeStep*/, f32 lfCurrentTime)
{
    const DeformationOutputInterface::GlassSmashOrCrackQueue* lpCrashOrCrackQueue =
        &lpEffectInputBuffer->GetDeformationInterface()->mGlassSmashOrCrackQueue;

    // PROVISIONAL NAME, X360-only (the PS3 build has no effects replay): the recorded panes stand in for the queue (0x82297468).
    s32 liNumEvents = lpCrashOrCrackQueue->GetLength();
    if (mEffectsSerialiser.IsPlaying())
    {
        liNumEvents = NumRecordedGlassEvents(mEffectsSerialiser.GetStaticLayout());
    }

    for (s32 lnEventLoop = 0; lnEventLoop < liNumEvents; ++lnEventLoop)
    {
        bool lbIsRaceCar;
        bool lbIsTrafficCar;
        bool lbRaceCarIsCrashing = false;
        BrnPhysics::Deformation::GlassSmashOrCrackEvent lGlassEvent;

        if (!mEffectsSerialiser.IsPlaying())
        {
            lGlassEvent = lpCrashOrCrackQueue->GetEvent(lnEventLoop);
            if (lGlassEvent.meNewState != BrnPhysics::Deformation::E_GLASS_STATE_SMASHED || lGlassEvent.mbDontPlaySmashEffect)
            {
                continue;
            }
            if (mEffectsSerialiser.IsRecording())
            {
                mEffectsSerialiser.SetGlassEventData(
                    static_cast<u32>(lGlassEvent.mVehicleEntityId), lGlassEvent.mTransform,
                    lGlassEvent.maCorners[0], lGlassEvent.maCorners[1], lGlassEvent.maCorners[2], lGlassEvent.maCorners[3],
                    lGlassEvent.mNormal, lGlassEvent.mLinearVelocity);
            }
        }
        else
        {
            // The id out-parameter is the layout's raw word: EntityId's single member is uint32_t mId (DWARF CgsEntityId.h:103).
            mEffectsSerialiser.GetGlassEventData(
                static_cast<u8>(lnEventLoop), reinterpret_cast<u32*>(&lGlassEvent.mVehicleEntityId), &lGlassEvent.mTransform,
                &lGlassEvent.maCorners[0], &lGlassEvent.maCorners[1], &lGlassEvent.maCorners[2], &lGlassEvent.maCorners[3],
                &lGlassEvent.mNormal, &lGlassEvent.mLinearVelocity);
        }

        lbIsRaceCar    = lGlassEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR;
        lbIsTrafficCar = lGlassEvent.mVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE;
        if (lbIsRaceCar)
        {
            ActiveRaceCarData* lpActiveRaceCar = &maActiveRaceCarData[lGlassEvent.mVehicleEntityId.GetEntityIndex()];
            lbRaceCarIsCrashing = lpActiveRaceCar->IsCrashing();
        }

        // Glass debris over the pane of a traffic car or a crashing race car.
        if (lbIsTrafficCar || (lbIsRaceCar && lbRaceCarIsCrashing))
        {
            BurstAreaEmitParticles(lGlassEvent.maCorners, lGlassEvent.mNormal, lGlassEvent.mLinearVelocity,
                                   BrnParticle::Native::eDebrisArray_Glass, lfCurrentTime,
                                   1.0f, 1.75f, 320.0f);   // 0x82001C98, 0x82004F68, 0x820137D4
        }

        // Up to three shatter effects, three for each square metre.
        const Vector3 lBminusA = lGlassEvent.maCorners[1] - lGlassEvent.maCorners[0];
        const Vector3 lCminusA = lGlassEvent.maCorners[2] - lGlassEvent.maCorners[0];
        const Vector3 lDminusA = lGlassEvent.maCorners[3] - lGlassEvent.maCorners[0];
        const Vector3 lDminusB = lGlassEvent.maCorners[3] - lGlassEvent.maCorners[1];
        const Vector3 lCrossABC = Cross(lBminusA, lCminusA);
        const Vector3 lCrossACD = Cross(lCminusA, lDminusA);
        const VecFloat lfArea = (Magnitude(lCrossABC) + Magnitude(lCrossACD)) * rw::math::vpu::GetVecFloat_Half();

        const VecFloat lfEffectsPerMetreSq(3.0f);   // 0x8200DD24
        VecFloat lfNumLionEffects = rw::math::vpu::Round(rw::math::vpu::Min(lfArea * lfEffectsPerMetreSq, VecFloat(3.0f)));

        if (lfNumLionEffects >= rw::math::vpu::GetVecFloat_One())
        {
            // The effects walk the longer midline of the pane, half a step in from the edge it starts on.
            const Vector3 lWidth  = (lCminusA - lDminusB) * rw::math::vpu::GetVecFloat_Half();
            const Vector3 lHeight = (lCminusA + lDminusB) * rw::math::vpu::GetVecFloat_Half();
            const rw::math::vpu::MaskScalar lMask = rw::math::vpu::CompGreaterThan(MagnitudeSquared(lWidth), MagnitudeSquared(lHeight));

            const Vector3 lStep   = rw::math::vpu::Select(lMask, lWidth, lHeight) / lfNumLionEffects;
            const Vector3 lOffset = rw::math::vpu::Select(lMask, lDminusA, lBminusA);
            Vector3 lSpawnPos = lGlassEvent.maCorners[0] + (lOffset + lStep) * rw::math::vpu::GetVecFloat_Half();

            const Vector3 lZAxis = lGlassEvent.mNormal;
            const Vector3 lXAxis = Normalize(Cross(rw::math::vpu::GetVector3_YAxis(), lZAxis));
            const Vector3 lYAxis = Cross(lZAxis, lXAxis);

            while (lfNumLionEffects >= rw::math::vpu::GetVecFloat_One())
            {
                const VecFloat lfRotationAngle(mRandom.RandomFloat(-3.14f, 3.14f));   // 0x820137DC, span 6.28f 0x820137D8
                const Vector4 lSinCos = CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos(lfRotationAngle);
                const Matrix44Affine lGlassEffectTransform(lXAxis * lSinCos.Y() + lYAxis * lSinCos.X(),
                                                           lYAxis * lSinCos.Y() - lXAxis * lSinCos.X(),
                                                           lZAxis,
                                                           lSpawnPos);
                mGlassSmashManager.FireGlassEffect(lGlassEffectTransform, lGlassEvent.mTransform, lGlassEvent.mVehicleEntityId, lfCurrentTime);

                lfNumLionEffects -= rw::math::vpu::GetVecFloat_One();
                lSpawnPos += lStep;
            }
        }
    }

    mGlassSmashManager.UpdateVehicleEffectPositions(lpEffectInputBuffer, lfCurrentTime);
}

// =============================================================================
// HandleJumpAndLandingEffects  @0x82288068  (DWARF :2921)
//   Tick the car's jump machine; if its jump effect is still the live slot, follow the
//   car (LionEffect::SetTransform == the four-row copy + the CHANGED flag).
// =============================================================================
void EffectsModule::HandleJumpAndLandingEffects(CarState& lrCarState, RaceCarParticleEffectHelper& lrHelper,
                                                f32 /*lfDt*/, f32 /*lfTime*/, f32 /*lfGroundPositionY*/)
{
    ActiveRaceCarData& lrData = *lrHelper.ActiveRaceCar();
    lrData.mJumpMachine.Tick(lrCarState, lrHelper);

    const u32 luHandle = lrData.mJumpEffectHandle;                  // +0x114
    BrnParticle::LionEffect* lpEffect = mParticleModule.GetLionEffect(luHandle);
    if (lpEffect != 0)
        lpEffect->SetTransform(lrHelper.RaceCarState()->mTransform);   // +496
}

// =============================================================================
// GetPlayerRaceCarState  @0x822803C0  (DWARF :2946)
// =============================================================================
const RaceCarState*
EffectsModule::GetPlayerRaceCarState(const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    // DWARF locals lpRaceCarState (:2948) and lePlayerActiveRaceCarIndex (:2952); ARTIST keeps
    // the null result in r29 from the prologue (0x822803D0).
    const RaceCarState* lpRaceCarState = 0;
    if (lpActiveRaceCarInterface->IsPlayerCarActive())
    {
        const EActiveRaceCarIndex lePlayerActiveRaceCarIndex =
            lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex();
        lpRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(lePlayerActiveRaceCarIndex);
    }
    return lpRaceCarState;
}

// =============================================================================
// ProcessActiveRaceCars  @0x8229EB30  (DWARF :2976)
// =============================================================================
void EffectsModule::ProcessActiveRaceCars(const EffectsModuleParams& lrParams,
                                          const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                          const BoostOutputInfo* lpBoostInfos,
                                          const DeformationOutputInterface* lpDeformation,
                                          const AudioEffectsMessageQueue* lpAudioEffects,
                                          bool lbBumperCam)
{
    // ARTIST bakes EffectsModule.cpp:3252 (li r5,0xCB4 at 0x8229EB68).
    CGS_ASSERT_AT(lpActiveRaceCars != 0, "lpActiveRaceCarInterface != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3252);
    EActiveRaceCarIndex lePlayer = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    if (lpActiveRaceCars->IsPlayerCarActive())
        lePlayer = lpActiveRaceCars->GetPlayerActiveRaceCarIndex();
    UpdateActiveRaceCars(lePlayer, lrParams, lpActiveRaceCars, lpBoostInfos, lpDeformation,
                         lpAudioEffects, lbBumperCam);
}

// ------------------------------------------------------------------------------------------------
// ProcessCarContactQueues @0x8229B7F8 (74 instr, DWARF EffectsModule.cpp:3012) -- the fan-out.
//
// ⭐⭐ THE GATE IS THE REPLAY SERIALISER'S MODE, AND IT IS AN OVERRIDE, NOT AN EARLY-OUT.
// `addis r11, r26, 3 ; addi r11, r11, -0xAB0 ; lwz r11, 0(r11)` reads this + 0x2F550, which is
// mEffectsSerialiser's leading word == BaseSerialiser::meMode; the three values it tests -- 4, 5,
// 6 -- are E_MODE_PLAYING_PREPARING, E_MODE_PLAYING and E_MODE_PLAYING_STALLED, i.e. exactly the
// three PLAYBACK states. So: while a replay is playing back, the live contact queues are ignored
// and ProcessRaceCarContacts runs with a NULL queue (it replays the recorded contacts out of
// EffectsSerialiserStaticLayout::GetCarContact instead), and the detached-part and hinged-part
// drains do not run at all. Otherwise the spy is asserted bound and all three are drained.
// ⚠ Read by NAME (mEffectsSerialiser.GetMode()), never by the console byte offset -- every member
// ahead of it on this host carries widened pointers, so +0x2F550 is not that word here.
// ------------------------------------------------------------------------------------------------
void EffectsModule::ProcessCarContactQueues(const EffectsModuleParams& lrParams,
                                            const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCars,
                                            const BrnPhysics::ContactSpy::ContactSpyInterface* lpContactSpy,
                                            const BrnDirector::Camera::Camera* lpCamera)
{

    // ARTIST evaluates the mode once at 0x8229B820..0x8229B844 and preserves the
    // result across the queue lookups (0x8229B860 and 0x8229B8C4).
    const bool lbForceRaceCarPass =
        mEffectsSerialiser.IsPlaying();

    if (!lpContactSpy->IsValid() && !lbForceRaceCarPass)
        return;

    const BrnPhysics::ContactSpy::ContactSpyData::RaceCarContactQueue*         lpRaceCar  = 0;
    const BrnPhysics::ContactSpy::ContactSpyData::PhysicalCarPartContactQueue* lpCarPart  = 0;
    const BrnPhysics::ContactSpy::ContactSpyData::HingedCarPartContactQueue*   lpHinged   = 0;

    if (!lbForceRaceCarPass)
    {
        // The console re-reads mpData here and asserts it -- BrnContactSpyInterface.h:179, which is
        // the assert GetRaceCarContacts() itself carries; the three accessors are inlined/called in
        // this order (`lwz r31, 0(r29)` then `bl _` then `bl sub_822779B8`).
        lpRaceCar = lpContactSpy->GetRaceCarContacts();
        lpCarPart = lpContactSpy->GetPhysicalCarPartContacts();
        lpHinged  = lpContactSpy->GetHingedPartContacts();
    }

    if (lpRaceCar != 0 || lbForceRaceCarPass)
        ProcessRaceCarContacts(lpRaceCar, lpActiveRaceCars, lrParams, lpCamera);

    if (lpCarPart != 0)
        ProcessCarDetatchedPartContacts(lpCarPart, lpActiveRaceCars, lrParams);

    if (lpHinged != 0)
        ProcessHingedPartContacts(lpHinged, lrParams);
}

// =============================================================================
// UpdateActiveRaceCars  @0x8229DB30  (DWARF :3069) -- the per-car pipeline.
// =============================================================================
void EffectsModule::UpdateActiveRaceCars(EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                        const EffectsModuleParams& lEffectsModuleParams,
                                        const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                        const BoostOutputInfo* lpBoostInfos,
                                        const DeformationOutputInterface* lpDeformationInterface,
                                        const AudioEffectsMessageQueue* lpAudioEffectsMessageQueue,
                                        bool lbPlayerCarHidden)
{
    f32 lafExhaustPopIntensity[KU_NUM_ACTIVE_RACE_CARS];
    bool labExhaustPop[KU_NUM_ACTIVE_RACE_CARS];
    for (u32 luRaceCarId = 0; luRaceCarId < KU_NUM_ACTIVE_RACE_CARS; ++luRaceCarId)
    {
        lafExhaustPopIntensity[luRaceCarId] = 0.0f;
        labExhaustPop[luRaceCarId] = false;
    }

    const CgsModule::Event* lpAudioEffectsEvent;
    s32 lnActionSize;
    s32 lnEventType = lpAudioEffectsMessageQueue->GetFirstEvent(&lpAudioEffectsEvent, &lnActionSize);
    while (lpAudioEffectsEvent)
    {
        if (lnEventType == BrnSound::Module::Io::E_EFFECTS_MESSAGE_TYPES_POP)
        {
            const BrnSound::Module::Io::PopEffectsMessage* const lpPopEffectsMessage =
                static_cast<const BrnSound::Module::Io::PopEffectsMessage*>(lpAudioEffectsEvent);
            const u8 luRaceCarId = lpPopEffectsMessage->muRaceCarID;
            CGS_ASSERT_AT(luRaceCarId < KU_NUM_ACTIVE_RACE_CARS, "luRaceCarId < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3378);
            lafExhaustPopIntensity[luRaceCarId] = lpPopEffectsMessage->mfIntensity;
            labExhaustPop[luRaceCarId] = true;
        }
        lnEventType = lpAudioEffectsMessageQueue->GetNextEvent(lpAudioEffectsEvent, &lpAudioEffectsEvent, &lnActionSize);
    }

    for (EActiveRaceCarIndex leCurrentActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leCurrentActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCurrentActiveRaceCarIndex++)
    {
        ActiveRaceCarData& lRaceCar = maActiveRaceCarData[leCurrentActiveRaceCarIndex];
        CgsID lCurrentRaceCarID = lpActiveRaceCarInterface->GetCarModelId(leCurrentActiveRaceCarIndex);
        bool lbRaceCarHasChanged = lRaceCar.GetID() != lCurrentRaceCarID;
        bool lbRaceCarIsLoaded = lpActiveRaceCarInterface->IsRaceCarLoaded(leCurrentActiveRaceCarIndex);

        mafTimeUntilNextDebrisBurst[leCurrentActiveRaceCarIndex] -= lEffectsModuleParams.mDt;
        mafTimeUntilNextDebrisBurst[leCurrentActiveRaceCarIndex] = rw::math::fpu::Max(mafTimeUntilNextDebrisBurst[leCurrentActiveRaceCarIndex], 0.0f);
        mafTimeUntilNextSparksBurst[leCurrentActiveRaceCarIndex] -= lEffectsModuleParams.mDt;
        mafTimeUntilNextSparksBurst[leCurrentActiveRaceCarIndex] = rw::math::fpu::Max(mafTimeUntilNextSparksBurst[leCurrentActiveRaceCarIndex], 0.0f);

        if (lbRaceCarHasChanged)
        {
            ParticleEffectHelper lResetEffectHelper(mParticleModule);
            lRaceCar.Reset(lResetEffectHelper);
            if (!lbRaceCarIsLoaded)
                continue;
        }
        if (!lpActiveRaceCarInterface->IsRaceCarActive(leCurrentActiveRaceCarIndex) || !lpActiveRaceCarInterface->IsRaceCarLoaded(leCurrentActiveRaceCarIndex))
            continue;

        const RaceCarState* lpActiveRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(leCurrentActiveRaceCarIndex);
        CGS_ASSERT_AT(lpActiveRaceCarState != 0, "lpActiveRaceCarState != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3434);
        RwRGBAReal lCarColour = lpActiveRaceCarInterface->GetRaceCarColour(leCurrentActiveRaceCarIndex);
        u32 luWorldIndex = (lePlayerActiveRaceCarIndex == leCurrentActiveRaceCarIndex && lbPlayerCarHidden) ? 1u : 0u;

        EffectsDebugComponent* lpDebugComponent;
        lpDebugComponent = &mDebugComponent;

        const BrnPhysics::Deformation::VehicleLocatorOutput* lpLocatorData = 0;
        CgsSceneManager::EntityId lTempRaceCarEntityID;
        lTempRaceCarEntityID.Set(1u, leCurrentActiveRaceCarIndex, 0u);
        for (s32 lnLoop = 0; lnLoop < lpDeformationInterface->GetNumLocatorOutputs(); ++lnLoop)
        {
            if (lpDeformationInterface->GetLocatorData(lnLoop)->mEntityId == lTempRaceCarEntityID)
            {
                lpLocatorData = lpDeformationInterface->GetLocatorData(lnLoop);
                break;
            }
        }

        RaceCarParticleEffectHelper lEffectHelper(*this, lRaceCar, lpActiveRaceCarState, mParticleModule, lpDebugComponent,
                                            luWorldIndex, lCarColour, meCurrentGameMode, lpLocatorData);
        if (lbRaceCarHasChanged)
        {
            lRaceCar.Initialise(lCurrentRaceCarID, lpActiveRaceCarInterface->GetDeformationModelResourcePtr(leCurrentActiveRaceCarIndex), lEffectHelper);
        }

        CarState lCarState;
        lCarState.muRaceCarIndex = leCurrentActiveRaceCarIndex;
        lCarState.mEffectsModuleParams = lEffectsModuleParams;
        lCarState.mpEffectsSerialiser = &mEffectsSerialiser;
        lCarState.mbCrashing = lpActiveRaceCarState->mbCrashing;
        lCarState.mfSpeedMPH = lpActiveRaceCarState->mfSpeedMPH;
        lCarState.mpCarState = lpActiveRaceCarState;
        lCarState.mbJumping = !lCarState.mbCrashing && lpActiveRaceCarState->mfTimeInAir > 0.0f;
        lCarState.mbEngineRunning = lpActiveRaceCarInterface->IsRaceCarEngineOn(leCurrentActiveRaceCarIndex);
        lCarState.mbExhaustPopThisFrame = labExhaustPop[leCurrentActiveRaceCarIndex];
        lCarState.mfExhaustPopIntensity = lafExhaustPopIntensity[leCurrentActiveRaceCarIndex];
        lCarState.mbIsBoosting = lpBoostInfos[leCurrentActiveRaceCarIndex].mbIsBoosting;
        lCarState.meBoostType = static_cast<s32>(lpBoostInfos[leCurrentActiveRaceCarIndex].meBoostType);
        lCarState.mfBoostAmount = lpBoostInfos[leCurrentActiveRaceCarIndex].mfBoostAmount;

        if (mEffectsSerialiser.IsPlaying())
        {
            mEffectsSerialiser.GetBoostData(leCurrentActiveRaceCarIndex, lCarState.mbIsBoosting, lCarState.mfBoostAmount, lCarState.meBoostType);
        }
        if (mEffectsSerialiser.IsRecording())
        {
            mEffectsSerialiser.WriteBoostData(leCurrentActiveRaceCarIndex, lCarState.mbIsBoosting, lCarState.mfBoostAmount, lCarState.meBoostType);
        }

        lRaceCar.Tick(lCarState, *lpActiveRaceCarState, lEffectHelper, mbEventIntroActive, lePlayerActiveRaceCarIndex == leCurrentActiveRaceCarIndex);
        if (lRaceCar.JustStartedCrashing())
        {
            mafAccumulatedParticleCountCrash[leCurrentActiveRaceCarIndex] = 0.0f;
            mafAccumulatedParticleCountTyres[leCurrentActiveRaceCarIndex] = 0.0f;
            mafTimeUntilNextDebrisBurst[leCurrentActiveRaceCarIndex] = 0.0f;
            maRaceCarPreviousTransforms[leCurrentActiveRaceCarIndex] = lpActiveRaceCarState->mTransform;
        }

        HandleWheels(lCarState, lEffectHelper);
        if (!mbEventIntroActive || lePlayerActiveRaceCarIndex == leCurrentActiveRaceCarIndex)
            HandleJumpAndLandingEffects(lCarState, lEffectHelper, lEffectsModuleParams.mDt, lEffectsModuleParams.mTime,
                                        lRaceCar.GetGroundPositionY());

        const RaceCarState* lpRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(leCurrentActiveRaceCarIndex);
        if (lCarState.mbCrashing)
        {
            if (lePlayerActiveRaceCarIndex == leCurrentActiveRaceCarIndex)
            {
                HandleCrashingTrail(lRaceCar, lEffectsModuleParams.mDt, lEffectsModuleParams.mTime, lpRaceCarState, leCurrentActiveRaceCarIndex,
                                    lpActiveRaceCarInterface->GetRaceCarColour(leCurrentActiveRaceCarIndex),
                                    mCrashingDebrisParams);
            }
            else
            {
                HandleCrashingTrail(lRaceCar, lEffectsModuleParams.mDt, lEffectsModuleParams.mTime, lpRaceCarState, leCurrentActiveRaceCarIndex,
                                    lpActiveRaceCarInterface->GetRaceCarColour(leCurrentActiveRaceCarIndex),
                                    mAIRaceCarCrashingTrailDebris);
            }
        }
        maRaceCarPreviousTransforms[leCurrentActiveRaceCarIndex] = lpRaceCarState->mTransform;
    }
}

// ------------------------------------------------------------------------------------------------
// ProcessRaceCarContacts @0x82297C08 (DWARF EffectsModule.cpp:3292). Per contact: a hidden car contributes nothing; a car that is not
// crashing grinds sparks against the world, a car (each pair once, from the lower index) or traffic, and sheds the takedown debris in the
// two Road Rage modes; a crashing car throws the crash shower and the crash debris, and dust while it slides on the world.
// The replay arms are ARTIST's own: the PS3 build has no effects replay. PROVISIONAL NAMES (no DWARF): lbReplayContactIsCarB,
// lEntityIdA, lEntityIdB, lWSContactPoint, lWSContactNormal.
// ------------------------------------------------------------------------------------------------
void EffectsModule::ProcessRaceCarContacts(
         const BrnPhysics::ContactSpy::ContactSpyData::RaceCarContactQueue* lpRaceCarContactQueue,
         const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
         const EffectsModuleParams& lEffectsModuleParams,
         const BrnDirector::Camera::Camera* lpCamera)
{
    s32 lRaceCarContactQueueLenth = mEffectsSerialiser.IsPlaying()
                                        ? mEffectsSerialiser.GetStaticLayout()->mNumCarContacts
                                        : lpRaceCarContactQueue->GetLength();

    bool lbGameIsCurrentlyInRoadRageMode = (meCurrentGameMode == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE)
                                              || (meCurrentGameMode == BrnGameState::GameStateModuleIO::E_MODE_ROAD_RAGE);

    for (s32 iRaceCarContact = 0; iRaceCarContact < lRaceCarContactQueueLenth; ++iRaceCarContact)
    {
        BrnPhysics::ContactSpy::RaceCarContact lRaceCarContact;
        bool lbReplayContactIsCarB = false;

        if (mEffectsSerialiser.IsPlaying())
        {
            // The record holds one point, which stands for both cars' (0x82297E54..0x82297E5C).
            mEffectsSerialiser.GetCarContact(iRaceCarContact, &lbReplayContactIsCarB,
                                             reinterpret_cast<u32*>(&lRaceCarContact.mEntityIdA),
                                             reinterpret_cast<u32*>(&lRaceCarContact.mEntityIdB),
                                             reinterpret_cast<u16*>(&lRaceCarContact.mCollisionTagB),
                                             reinterpret_cast<Vector4*>(&lRaceCarContact.mNormal),
                                             reinterpret_cast<Vector4*>(&lRaceCarContact.mPointOnA));
            lRaceCarContact.mPointOnB = lRaceCarContact.mPointOnA;
        }
        else
        {
            lRaceCarContact = lpRaceCarContactQueue->GetEvent(iRaceCarContact);
        }

        Vector3 lWSContactPoint = lRaceCarContact.mPointOnA;
        const CgsSceneManager::EntityId lEntityIdA = lRaceCarContact.mEntityIdA;

        EActiveRaceCarIndex leActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(lEntityIdA.GetEntityIndex());
        CGS_ASSERT_AT((leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3655);

        const RaceCarState* lpActiveRaceCarState = lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex);
        CGS_ASSERT_AT(lpActiveRaceCarState != 0, "lpActiveRaceCarState != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3659);

        if (lpActiveRaceCarState->mbIsHidden)
        {
            continue;
        }

        const CgsSceneManager::EntityId lEntityIdB = lRaceCarContact.mEntityIdB;
        Vector3 lWSContactNormal = lRaceCarContact.mNormal;

        if (mEffectsSerialiser.IsRecording())
        {
            mEffectsSerialiser.GetStaticLayout()->AddCarContact(lEntityIdA, lEntityIdB,
                                                                reinterpret_cast<const u32&>(lRaceCarContact.mCollisionTagB),
                                                                lWSContactNormal, lWSContactPoint);
        }

        ActiveRaceCarData& lRaceCar = maActiveRaceCarData[leActiveRaceCarIndex];
        RwRGBAReal lCarColour = lpActiveRaceCarInterface->GetRaceCarColour(leActiveRaceCarIndex);
        BrnWorld::EEntityTypeID leEntityBOwner = static_cast<BrnWorld::EEntityTypeID>(lEntityIdB.GetOwner());

        if (!lpActiveRaceCarState->mbCrashing)
        {
            switch (leEntityBOwner)
            {
            case BrnWorld::E_ENTITYTYPE_WORLD:
            {
                static const f32 lfVelocityThreshold = 4.46944427f;                   // 0x82013720, ten miles an hour
                static const f32 lfSparksPerMetreBase = 20.0f;                        // 0x820054CC
                static const f32 lfSparksPerMetreVariance = 5.0f;                     // 0x8200DD4C
                const f32 lfSparksPerMetreVarianceFrequency = 2.51327419f;     // 0x8201371C

                const u8 lSurfaceID = lRaceCarContact.mCollisionTagB.GetSurfaceId();
                const Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
                const Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);
                const f32 lfSurfaceGrindingRateFactor = lVFXSurface.GrindingRaceGrindingRateFactor();

                const Vector3 lRaceCarVelocity = lpActiveRaceCarState->mLinearVelocity;
                const f32 lfRaceCarSpeed = Magnitude(lRaceCarVelocity);

                if (lfSurfaceGrindingRateFactor > 0.00999999978f && lfRaceCarSpeed >= lfVelocityThreshold)
                {
                    const f32 lfTime = lEffectsModuleParams.mTime;
                    const f32 lfSparksPerMetre = rw::math::fpu::Cos(lfTime * lfSparksPerMetreVarianceFrequency) * lfSparksPerMetreVariance + lfSparksPerMetreBase;
                    const f32 lfNumToSpawn = lfRaceCarSpeed * lEffectsModuleParams.mDt * lfSparksPerMetre * lfSurfaceGrindingRateFactor;

                    BurstAccumulator& lBurstAccumulatorGrindingWorld = lRaceCar.GetBurstAccumulatorWorldGrinding();
                    const u32 luNumToSpawn = lBurstAccumulatorGrindingWorld.Update(lfNumToSpawn, lfTime, mRandom);
                    if (luNumToSpawn > 0)
                    {
                        const f32 lfBurstScale = lBurstAccumulatorGrindingWorld.GetBurstSizeAsInterpolatorBetweenMinAndMax(luNumToSpawn);
                        const VecFloat lfSparkShowerControllerLerp(lfBurstScale * lfBurstScale * lfBurstScale);

                        // Across the normal: against the Y axis, or the X axis where the normal is too close to Y; turned to face along
                        // the car's velocity.
                        const Vector3 lContactNormal = lWSContactNormal;
                        const Vector3 lNormalCrossYAxis = Cross(lContactNormal, rw::math::vpu::GetVector3_YAxis());
                        const Vector3 lNormalCrossXAxis = Cross(lContactNormal, rw::math::vpu::GetVector3_XAxis());
                        const VecFloat lDot = Dot(lNormalCrossYAxis, lNormalCrossYAxis);
                        const rw::math::vpu::MaskScalar lMask = CompGreaterEqual(lDot, K_VECFLOAT_EPSILON);
                        const Vector3 lCrossToUse = Select(lMask, lNormalCrossYAxis, lNormalCrossXAxis);
                        const Vector3 lZAxis = Normalize(lCrossToUse);
                        const Vector3 lYAxis = Cross(lZAxis, lContactNormal);
                        const rw::math::vpu::MaskScalar lDirectionMask = CompLessThan(Dot(lZAxis, lRaceCarVelocity), rw::math::vpu::GetVecFloat_Zero());
                        const Vector3 lZAxisInDirectionOfMotion = Select(lDirectionMask, -lZAxis, lZAxis);
                        const Matrix44Affine lEmitterTransform(lContactNormal, lYAxis, lZAxisInDirectionOfMotion, lWSContactPoint);

                        DoSparkShower(gSparkShowerControllerWorldGrinding, lfSparkShowerControllerLerp, lEmitterTransform, lRaceCarVelocity,
                                      lfTime, lRaceCar.GetGroundPositionY(), luNumToSpawn);
                    }
                }
                break;
            }

            case BrnWorld::E_ENTITYTYPE_RACECAR:
            {
                if (lEntityIdA.GetEntityIndex() < lEntityIdB.GetEntityIndex())
                {
                    EActiveRaceCarIndex leActiveRaceCarIndexB = static_cast<EActiveRaceCarIndex>(lEntityIdB.GetEntityIndex());
                    const RaceCarState* lpActiveRaceCarStateB = lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndexB);
                    CGS_ASSERT_AT(lpActiveRaceCarStateB != 0, "lpActiveRaceCarStateB != NULL", CGS_ARTIST_UNITY_EFFECTSMODULE_CPP_FILE, 3771);

                    HandleVehicleVehicleSparks(lWSContactPoint, lpActiveRaceCarStateB->mLinearVelocity, lRaceCar, lpActiveRaceCarState,
                                               lEffectsModuleParams.mDt, lEffectsModuleParams.mTime);
                    HandleRaceCarRaceCarSparks(lEffectsModuleParams.mDt, lEffectsModuleParams.mTime, lWSContactPoint, lWSContactNormal,
                                               lpActiveRaceCarState, lRaceCar.GetGroundPositionY());

                    if (lbGameIsCurrentlyInRoadRageMode)
                    {
                        CgsID lCurrentRaceCarID;
                        EActiveRaceCarIndex leChosenCarIndex;
                        const RaceCarState* lpChosenActiveRaceCarState;
                        RwRGBAReal lChosenCarColour;
                        Vector3 lvContactPoint = lWSContactPoint;
                        Vector3 lvContactNormal = lWSContactNormal;

                        // One of the two cars sheds the debris: the recorded one in a replay, else a coin decides.
                        if ((mEffectsSerialiser.IsPlaying() && !lbReplayContactIsCarB)
                            || (!mEffectsSerialiser.IsPlaying() && mRandom.RandomFloat() < 0.5f))
                        {
                            lCurrentRaceCarID = lpActiveRaceCarInterface->GetCarModelId(leActiveRaceCarIndex);
                            leChosenCarIndex = leActiveRaceCarIndex;
                            lpChosenActiveRaceCarState = lpActiveRaceCarState;
                            lChosenCarColour = lCarColour;
                        }
                        else
                        {
                            lCurrentRaceCarID = lpActiveRaceCarInterface->GetCarModelId(leActiveRaceCarIndexB);
                            leChosenCarIndex = leActiveRaceCarIndexB;
                            lpChosenActiveRaceCarState = lpActiveRaceCarStateB;
                            lChosenCarColour = lpActiveRaceCarInterface->GetRaceCarColour(leActiveRaceCarIndexB);
                            lvContactNormal = -lvContactNormal;
                            if (!mEffectsSerialiser.IsPlaying())
                            {
                                lvContactPoint = lRaceCarContact.mPointOnB;
                            }
                            if (mEffectsSerialiser.IsRecording())
                            {
                                mEffectsSerialiser.GetStaticLayout()->UpdateCarContact(lvContactPoint);
                            }
                        }

                        if (mafTimeUntilNextDebrisBurst[leChosenCarIndex] <= 0.0f)
                        {
                            HandleBurstDebris(lpActiveRaceCarInterface, leChosenCarIndex, lEffectsModuleParams.mDt, lEffectsModuleParams.mTime,
                                              lvContactPoint, lvContactNormal, lpChosenActiveRaceCarState, lpCamera, mRoadRageDebrisParams,
                                              lChosenCarColour);
                            mafTimeUntilNextDebrisBurst[leChosenCarIndex] = mRoadRageDebrisParams.Burst_TimeBetweenBursts();
                        }
                    }
                }
                break;
            }

            case BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE:
            {
                const Vector3 lTrafficCarVelocity = lpActiveRaceCarState->mLinearVelocity * rw::math::vpu::GetVecFloat_Half();

                HandleVehicleVehicleSparks(lWSContactPoint, lTrafficCarVelocity, lRaceCar, lpActiveRaceCarState,
                                           lEffectsModuleParams.mDt, lEffectsModuleParams.mTime);
                HandleRaceCarRaceCarSparks(lEffectsModuleParams.mDt, lEffectsModuleParams.mTime, lWSContactPoint, lWSContactNormal,
                                           lpActiveRaceCarState, lRaceCar.GetGroundPositionY());
                break;
            }

            default:
                break;
            }
        }
        else
        {
            if (leEntityBOwner == BrnWorld::E_ENTITYTYPE_WORLD
                || leEntityBOwner == BrnWorld::E_ENTITYTYPE_RACECAR
                || leEntityBOwner == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE)
            {
                const Vector3 lXAxis = lWSContactNormal;
                const Vector3 lRaceCarVelocity = lpActiveRaceCarState->mLinearVelocity;
                const Vector3 lVelocityProjectedOntoPlane = lRaceCarVelocity - lXAxis * Dot(lXAxis, lRaceCarVelocity);
                const VecFloat lVelocityMagnitude = Magnitude(lVelocityProjectedOntoPlane);
                const Vector3 lYAxis = lVelocityProjectedOntoPlane / lVelocityMagnitude;
                const Vector3 lZAxis = Cross(lXAxis, lYAxis);
                const Matrix44Affine lEmitterTransform(lXAxis, lYAxis, lZAxis, lWSContactPoint);

                const f32 lfSpeedAlongGround = lVelocityMagnitude.GetFloat();

                static const f32 lfVelocityThreshold = 6.70416689f;                   // 0x82013278, fifteen miles an hour

                u8 lSurfaceID = lRaceCarContact.mCollisionTagB.GetSurfaceId();
                Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
                Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);

                if (lVFXSurface.IsGrindingEffectEnabled() && lfSpeedAlongGround > lfVelocityThreshold)
                {
                    const f32 lfSurfaceGrindingRateFactor = lVFXSurface.GrindingRaceGrindingRateFactor();
                    if (lfSurfaceGrindingRateFactor >= 0.00999999978f && mafTimeUntilNextSparksBurst[leActiveRaceCarIndex] <= 0.0f)
                    {
                        mafTimeUntilNextSparksBurst[leActiveRaceCarIndex] = mRandom.RandomFloat(0.0199999996f, 0.150000006f);   // 0x82005574, span 0x820138A0

                        static const f32 lfMaxToSpawnAt10mph = 100.5f;                // 0x8201387C
                        static const f32 lfMaxToSpawnAt50mph = 250.5f;                // the span is 150.0, 0x82006530
                        const f32 lfSpeedLerp = (lfSpeedAlongGround - 4.46944427f) * 0.0559353642f;   // 0x82013720, 0x820138A4
                        const f32 lfSpeedLerpClamped = rw::math::fpu::Clamp(lfSpeedLerp, 0.0f, 1.0f);
                        const f32 lfSpeedLerpRandomised = lfSpeedLerpClamped * (mRandom.RandomFloat() + 1.0f) * 0.5f;
                        const f32 lfNumToSpawn = lfSpeedLerpRandomised * (lfMaxToSpawnAt50mph - lfMaxToSpawnAt10mph) + lfMaxToSpawnAt10mph;

                        const u32 luNumToSpawn = static_cast<u32>(lfNumToSpawn);

                        const VecFloat lSparkShowerControllerLerp(lfSpeedLerpRandomised * lfSpeedLerpRandomised);
                        DoSparkShower(gSparkShowerControllerCrashing, lSparkShowerControllerLerp, lEmitterTransform, lVelocityProjectedOntoPlane,
                                      lEffectsModuleParams.mTime, lRaceCar.GetGroundPositionY(), luNumToSpawn);
                    }
                }
            }

            if (mafTimeUntilNextDebrisBurst[leActiveRaceCarIndex] <= 0.0f)
            {
                HandleBurstDebris(lpActiveRaceCarInterface, leActiveRaceCarIndex, lEffectsModuleParams.mDt, lEffectsModuleParams.mTime,
                                  lWSContactPoint, lWSContactNormal, lpActiveRaceCarState, lpCamera, mCrashingDebrisParams, lCarColour);
                mafTimeUntilNextDebrisBurst[leActiveRaceCarIndex] = mCrashingDebrisParams.Burst_TimeBetweenBursts();
            }

            const Vector3 lRaceCarVelocity = lpActiveRaceCarState->mLinearVelocity;
            const f32 lfRaceCarSpeed = Magnitude(lRaceCarVelocity);

            if (lfRaceCarSpeed > kfImpactSmokeVelocityThreshold && lEntityIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD)
            {
                static const f32 KF_CRASH_DUST_PARTICLES_PER_METRE = 2.5f;                    // 0x82005548
                static const f32 KF_CRASH_DUST_MIN_VELOCITY_INHERITANCE = 0.0500000007f;      // 0x820047C8
                static const f32 KF_CRASH_DUST_MAX_VELOCITY_INHERITANCE = 0.150000006f;       // 0x82004E58

                const f32 lfNumParticlesToSpawnThisFrame = lfRaceCarSpeed * lEffectsModuleParams.mDt * KF_CRASH_DUST_PARTICLES_PER_METRE
                                                         + mafAccumulatedParticleCountCrash[leActiveRaceCarIndex];
                const u32 luParticleCount = static_cast<u32>(lfNumParticlesToSpawnThisFrame);
                mafAccumulatedParticleCountCrash[leActiveRaceCarIndex] = lfNumParticlesToSpawnThisFrame - static_cast<f32>(luParticleCount);

                Utils::Vector3Randomiser lSpawnPosRandomiser;
                lSpawnPosRandomiser.Prepare(lWSContactPoint - Vector3(1.0f, 0.0f, 1.0f),
                                            lWSContactPoint + Vector3(1.0f, 1.0f, 1.0f));

                Utils::Vector4Randomiser lVelocityRandomiser;
                lVelocityRandomiser.Prepare(Vector4(-6.0f, 1.0f, -6.0f, KF_CRASH_DUST_MIN_VELOCITY_INHERITANCE),
                                            Vector4(6.0f, 4.0f, 6.0f, KF_CRASH_DUST_MAX_VELOCITY_INHERITANCE));

                for (u32 luCount = 0; luCount < luParticleCount; ++luCount)
                {
                    const f32 lfParticleSize = mRandom.RandomFloat(0.800000012f, 1.20000005f);   // 0x8200DD44, span 0x820138AC
                    const Vector3 lSpawnPosition = lSpawnPosRandomiser.RandomiseXYZ(mRandom);
                    const Vector4 lVelocity4 = lVelocityRandomiser.RandomiseXYZW(mRandom);
                    const Vector3 lSpawnVelocity = Vector3(lVelocity4.GetVector()) + lRaceCarVelocity * lVelocity4.GetW();
                    mParticleModule.SpawnSimple(lSpawnPosition, lSpawnVelocity, BrnParticle::Native::eParticleArray_CrashImpactDust,
                                                lfParticleSize, lEffectsModuleParams.mTime, 1.0f);
                }
            }
        }
    }
}

// ProcessCarDetatchedPartContacts @0x82292FA0 (DWARF EffectsModule.cpp:3654): parts that came off a car. A tyre (type 91) moving faster
// than 0.5 leaves 20 dust particles a second, counted per race car (slot 8 for any other owner); every other part faster than 10
// sparks where the surface allows it.
void EffectsModule::ProcessCarDetatchedPartContacts(
         const BrnPhysics::ContactSpy::ContactSpyData::PhysicalCarPartContactQueue* lpPhysicalCarPartContactQueue,
         const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
         const EffectsModuleParams& lEffectsModuleParams)
{
    const s32 lPhysicalCarPartContactQueueLenth = lpPhysicalCarPartContactQueue->GetLength();

    for (s32 lnDetachedPartContact = 0; lnDetachedPartContact < lPhysicalCarPartContactQueueLenth; ++lnDetachedPartContact)
    {
        u16 lu16ActiveRaceCarIndex;
        const BrnPhysics::ContactSpy::PhysicalCarPartContact lDetachedPartContact = lpPhysicalCarPartContactQueue->GetEvent(lnDetachedPartContact);

        if (lDetachedPartContact.mEntityIdA.GetOwner() == BrnWorld::E_ENTITYTYPE_RACECAR)
        {
            lu16ActiveRaceCarIndex = static_cast<u16>(lDetachedPartContact.mEntityIdA.GetEntityIndex());
            if (lpActiveRaceCarInterface->GetRaceCarState(static_cast<EActiveRaceCarIndex>(lu16ActiveRaceCarIndex))->mbIsHidden)
            {
                continue;
            }
        }
        else
        {
            lu16ActiveRaceCarIndex = KU_NUM_ACTIVE_RACE_CARS;
        }

        if (lDetachedPartContact.meType == KI_DETACHED_DUST_PART_TYPE)
        {
            if (Magnitude(lDetachedPartContact.mVelocity) > 0.5f)
            {
                const f32 lfNumTypeParticlesToSpawnThisFrame = lEffectsModuleParams.mDt * 20.0f;
                mafAccumulatedParticleCountTyres[lu16ActiveRaceCarIndex] += lfNumTypeParticlesToSpawnThisFrame;

                const s32 lnTyreParticleCount = static_cast<s32>(rw::math::fpu::Floor(mafAccumulatedParticleCountTyres[lu16ActiveRaceCarIndex]));
                if (lnTyreParticleCount > 0)
                {
                    mafAccumulatedParticleCountTyres[lu16ActiveRaceCarIndex] -= static_cast<f32>(lnTyreParticleCount);

                    for (s32 lnTyreEffectLoop = 0; lnTyreEffectLoop < lnTyreParticleCount; ++lnTyreEffectLoop)
                    {
                        const f32 lfParticleSize = mRandom.RandomFloat() * 0.5f + 0.2f;
                        mParticleModule.SpawnSimple(
                            lDetachedPartContact.mPointOnA,
                            lDetachedPartContact.mNormal
                                + Vector3(mRandom.RandomFloat() * 6.0f - 3.0f,
                                          mRandom.RandomFloat() * 6.0f - 3.0f,
                                          mRandom.RandomFloat() * 6.0f - 3.0f),
                            BrnParticle::Native::eParticleArray_CrashImpactDust,
                            lfParticleSize,
                            lEffectsModuleParams.mTime,
                            1.0f);
                    }
                }
            }
        }
        else
        {
            if (Magnitude(lDetachedPartContact.mVelocity) > 10.0f)
            {
                const u8 lSurfaceID = lDetachedPartContact.mCollisionTagB.GetSurfaceId();
                Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
                Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);

                if (lVFXSurface.IsGrindingEffectEnabled())
                {
                    HandleSparkContacts(lDetachedPartContact,
                                        lDetachedPartContact.mVelocity,
                                        BrnParticle::Native::eSparkArray_BodyPart_Contact,
                                        lEffectsModuleParams.mDt,
                                        lEffectsModuleParams.mTime,
                                        lDetachedPartContact.mPointOnA.GetY(),
                                        kfDetachedPartStressSparkStartThreshold,
                                        lVFXSurface.GrindingCrashGrindingRateFactor(),
                                        false);
                }
            }
        }
    }
}

// ProcessHingedPartContacts @0x82293470 (DWARF EffectsModule.cpp:3767): the two exhaust parts (types 84 and 85) grinding on the
// world. The whole 112-byte contact is copied to the stack and HandleSparkContacts gets that copy.
void EffectsModule::ProcessHingedPartContacts(
         const BrnPhysics::ContactSpy::ContactSpyData::HingedCarPartContactQueue* lpHingedPartContactsQueue,
         const EffectsModuleParams& lEffectsModuleParams)
{
    const s32 lnNumberHingedParts = lpHingedPartContactsQueue->GetLength();

    for (s32 lnHingedPartLoop = 0; lnHingedPartLoop < lnNumberHingedParts; ++lnHingedPartLoop)
    {
        BrnPhysics::ContactSpy::HingedPartContact lHingedContact = lpHingedPartContactsQueue->GetEvent(lnHingedPartLoop);

        if (lHingedContact.meType == KI_HINGED_SPARK_PART_EXHAUST_A || lHingedContact.meType == KI_HINGED_SPARK_PART_EXHAUST_B)
        {
            if (Magnitude(lHingedContact.mFrictionStress) > VecFloat(kfHingedPartStressSparkStartThreshold))
            {
                const u8 lSurfaceID = lHingedContact.mCollisionTagB.GetSurfaceId();
                Attrib::Gen::surface lSurface(mSurfaceList.Surfaces(lSurfaceID), 0);
                Attrib::Gen::visualfxsurface lVFXSurface(lSurface.VisualFXSurface(), 0);

                HandleSparkContacts(lHingedContact,
                                    lHingedContact.mFrictionStress,
                                    BrnParticle::Native::eSparkArray_BodyPart_Contact,
                                    lEffectsModuleParams.mDt,
                                    lEffectsModuleParams.mTime,
                                    lHingedContact.mPointOnA.GetY(),
                                    kfHingedPartStressSparkStartThreshold,
                                    lVFXSurface.GrindingCrashGrindingRateFactor(),
                                    false);
            }
        }
    }
}

}


