#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "BrnBoostBarRenderer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include <cfloat>
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnBoostBarRenderer.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT + the Begin/Fire/EndAssert front-end
#include "GameShared/GameClasses/Development/CgsStrStream.h" // StrStream (runtime-composed assert messages)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // AddMonitor ("BoostBar", page 3)
#include "GameSource/Gui/BrnGuiCache.h"                   // GuiCache (resources, time, loaded textures)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::sResourceTuple (the load table)
#include "rw/math/fpu/matrix44affine_operation.h"
#include "rw/math/fpu/quaternion_operation.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"      // rw::math::fpu::Vector4Template
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsImRenderBufferTemplate.h" // the 2D command buffer (SetState/SetTransform/Render/PushMask)
#include "GameShared/GameClasses/Gui/CgsGuiModuleIO.h"    // CgsGuiModuleIO::ImRendererSet (complete type for the render handler)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // CgsGui::AptIm2dRenderBuffer (the set's slot-0 buffer)
#include "GameSource/Gui/BrnCustomRendererManager.h"      // BrnGui::SetMaskRect (the shared clip-mask helper this TU's render paths push through)

#include <cstring>   // memset (the shatter-lattice clears)
#include <cmath>     // sin/cos (the shatter shards' centroid rotation)

#define CGS_ARTIST_FILE_BRNBOOSTBARRENDERER_H "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnBoostBarRenderer.h"
// BrnGui::BoostBarRenderer -- the in-game boost gauge (see the header banner for the source
// map). This TU replaces the boot-trace minimal slice wholesale: the DWARF class landed in the
// header, and every body below is reconstructed from the X360 ARTIST asm with the PS3 DecFIGS
// export (which carries all the methods the X360 set lacks) as the shape/naming source.
//
// CAMPAIGN COMPLETE (2026-08-25): the whole class is reconstructed -- the lifecycle/state half
// (ctor..Update, InitResources, the shard math helpers) AND the render half (RenderComponent
// @0x82466638, RenderFire @0x82452AD8, RenderBillboardBar @0x82453318, RenderShatteredBar
// @0x82460630, SetBackground @0x8245B040, SetChainedInactiveMask @0x824536A8,
// CalculateShardVertices @0x8244B248, RenderQuad @0x8245AE30, ShowDebugScreen @0x82461250 +
// the four RenderDebugFire bodies). The TU is mounted in the exe build and the manager's
// slot 4 (E_BOOSTBAR) holds the live by-value subobject. The shared collaborators landed with
// it: BrnGui::SetMaskRect (BrnCustomRenderer.cpp, its X360 home), the ImRenderBuffer typed
// SetState bodies + the opcode-17 PushMask retype/dispatch (CgsImRenderBufferTemplate/
// CgsIm2dRenderBuffer), and the CgsGui::BillboardRenderer mount with the GUI state-table
// globals' PC folds (CgsBillboardRenderer.cpp).
//
// CONSTANT VALUES: the class constants are dynamically initialised on both consoles (Vector3/
// Vector4/VecFloat have constructors). The values below were recovered by emulating the X360
// dynamic-initialiser region's straight-line stores into the 0x82FBxxxx constant block (the six
// boost colours cross-validate exactly against the PS3 __static_initialization literals); each
// constant's X360 BSS address is noted where its using body attests it.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnBoostBarRenderer.h".

namespace BrnGui
{

// ---------------------------------------------------------------------------------------------
// File constants (DWARF BrnBoostBarRenderer.cpp:25-140). Console-verified values; the VecFloat
// constants are held as plain f32 (the console splats each across a VMX register -- the PC math
// below is scalar).
// ---------------------------------------------------------------------------------------------

// cpp:25/26 -- the bar's screen rectangle in 0..1 screen proportions {x, y, z=width-ish, w}:
// {0.082, 0.86, 0.5, 0.925} (PS3 static-init literals 0x3DA7EF9E/0x3F5C28F6/0x3F000000/0x3F6CCCCD).
static const Vector4 KV4_BOOSTBAR_RECT( 0.082f, 0.86f, 0.5f, 0.925f );
static const rw::math::fpu::Vector4Template<f32> KV4_FPU_BOOSTBAR_RECT(0.082f, 0.86f, 0.5f, 0.925f);

// cpp:28-33 -- the per-boost-type inner/outer bar colours (HDR RGB; X360 BSS-map verified:
// danger inner 0x82FB3290, danger outer 0x82FB33E0, aggression inner 0x82FB2F90, aggression
// outer 0x82FB34A0, stunt inner 0x82FB3410, stunt outer 0x82FB3430). Defined in the order of ARTIST's
// initialisers 0x82C51380..0x82C514E8 (aggression, danger, stunt).
static const Vector3 KV3_BOOSTTYPE_AGGRESSION_INNER_COLOUR( 2.0f,   0.125f, 0.15f  );
static const Vector3 KV3_BOOSTTYPE_AGGRESSION_OUTER_COLOUR( 2.0f,   0.55f,  0.025f );
static const Vector3 KV3_BOOSTTYPE_DANGER_INNER_COLOUR( 1.125f, 0.25f,  0.0f   );
static const Vector3 KV3_BOOSTTYPE_DANGER_OUTER_COLOUR( 2.0f,   1.625f, 1.2f   );
static const Vector3 KV3_BOOSTTYPE_STUNT_INNER_COLOUR( 0.375f, 0.95f,  0.3f   );
static const Vector3 KV3_BOOSTTYPE_STUNT_OUTER_COLOUR( 0.925f, 0.575f, 0.575f );

// cpp:124/140 -- the GUI-cache resource table Prepare waits on (X360 rodata @0x82F25728, count
// @0x82F25788): the twelve boost-bar textures, sequential cache ids 1..12, all request type 11.
// InitResources fetches each back with GuiCache::GetLoadedResource(<id>).
CgsGui::sResourceTuple BoostBarRenderer::maResourcesToLoad[12] = {
    { 1,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 2,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 3,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 4,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 5,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 6,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 7,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 8,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 9,  static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 10, static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 11, static_cast<CgsGui::ResourceRequestTypes>(11) },
    { 12, static_cast<CgsGui::ResourceRequestTypes>(11) },
};
u32 BoostBarRenderer::muNumResourceToLoad = 12;

// ---------------------------------------------------------------------------------------------
// The render-half class statics (declared in the header; the consoles initialise every one of
// these dynamically -- the values are the PS3 unity static-init literals, and each is checked
// against ARTIST's initialiser body). All sizes/offsets are 0..1 screen proportions.
// ---------------------------------------------------------------------------------------------
// KV4_GLOW_COLOUR 0x82C51528 -> 0x82FB35F0; KV4_FIREBALL_COLOUR 0x82C51560 -> 0x82FB31C0; KV4_OVERLAY_COLOUR 0x82C51590 -> 0x82FB3200.
const Vector4 BoostBarRenderer::KV4_GLOW_COLOUR( 0.2f, 0.2f, 0.2f, 1.0f );
const Vector4 BoostBarRenderer::KV4_FIREBALL_COLOUR( 1.0f, 1.0f, 1.0f, 1.0f );
const Vector4 BoostBarRenderer::KV4_OVERLAY_COLOUR( 1.0f, 1.0f, 1.0f, 1.0f );
// The plain float32_t constants are ARTIST's run 0x82054E8C..0x82054EFC, in DWARF's order (BrnBoostBarRenderer.cpp:39..:122): the values
// are read from the image there. The shard rotation range is in units of pi. The run holds no word for KF_CHUNK_GAIN_SHAKE_FREQ (:64) or
// KF_FIREBALL_FRAME_DIVIDER (:82).
const f32 BoostBarRenderer::KF_CHUNK_TRIGGER_AMOUNT            = 15.0f;         // 0x82054E8C
const f32 BoostBarRenderer::KF_CHUNK_GAIN_TRANSITION_TIME      = 0.5f;          // 0x82054E90
const f32 BoostBarRenderer::KF_CHUNK_LOSS_DELAY                = 0.25f;         // 0x82054E94
const f32 BoostBarRenderer::KF_CHUNK_LOSS_TRANSITION_TIME      = 1.0f;          // 0x82054E98
const f32 BoostBarRenderer::KF_CHUNK_LOSS_TEARING_TIME         = 0.25f;         // 0x82054E9C
const f32 BoostBarRenderer::KF_CHUNK_LOSS_FADEOUT_THRESHOLD    = 0.75f;         // 0x82054EA0
const f32 BoostBarRenderer::KF_CHUNK_LOSS_GRAVITY              = -0.98f;        // 0x82054EA4
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_VEL_X_MIN      = 0.0f;          // 0x82054EA8
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_VEL_X_MAX      = 0.2f;          // 0x82054EAC
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_VEL_Y_MIN      = 0.0f;          // 0x82054EB0
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_VEL_Y_MAX      = -0.6f;         // 0x82054EB4
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_ROT_MIN        = -4.0f;         // 0x82054EB8
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_ROT_MAX        = 8.0f;          // 0x82054EBC
const f32 BoostBarRenderer::KF_CHUNK_LOSS_SHARD_CENTRE_OFFSET  = 1.0f / 3.0f;   // 0x82054EC0
const f32 BoostBarRenderer::KF_SHARED_WIDTH_PROP               = 1.0f / 6.0f;   // 0x82054EC4
const f32 BoostBarRenderer::KF_SHARED_HEIGHT_PROP              = 1.0f / 4.0f;   // 0x82054EC8
const f32 BoostBarRenderer::KF_VISIBILITY_FADEOUT_TIME         = 0.5f;          // 0x82054ECC
const f32 BoostBarRenderer::KF_SHAKE_X                         = 0.003f;        // 0x82054ED0
const f32 BoostBarRenderer::KF_SHAKE_Y                         = 0.005f;        // 0x82054ED4
const f32 BoostBarRenderer::KF_CHUNK_GAIN_SHAKE_TIME           = 0.75f;         // 0x82054ED8
const f32 BoostBarRenderer::KF_CHUNK_GAIN_SHAKE_AMPLITUDE      = 0.012f;        // 0x82054EDC
const f32 BoostBarRenderer::KF_BACKGROUND_TILE_WIDTH           = 0.05f;         // 0x82054EE0
// The VecFloat constants below follow DWARF's header order (BrnBoostBarRenderer.h:288-343); ARTIST's
// initialisers 0x82C515C0..0x82C51A78 run in the same order. A float32_t that DWARF lists between them
// folds to a literal and registers nothing, except KF_GROW_FIREBALL_X_OFFSET (0x82C516D8: the VecFloat
// product of KF_GROW_FIREBALL_X_SIZE and 0.3 = rodata 0x82054F24, stored as a float).
const VecFloat BoostBarRenderer::KF_BOOSTING_FLAME_Y_SCALE       = 3.0f;
const VecFloat BoostBarRenderer::KF_BOOSTING_FLAME_X_SCALE       = 0.1f;
const VecFloat BoostBarRenderer::KF_BOOSTING_FLAME_X_OFFSET      = 0.039999999f;
const VecFloat BoostBarRenderer::KF_BOOSTING_FLAME_Y_OFFSET      = -0.029999999f;
const VecFloat BoostBarRenderer::KF_FIRE_MASK_WIDTH              = 1.0f;
const f32 BoostBarRenderer::KF_BOOSTING_GLOW_INTENSITY         = 0.3f;          // 0x82054EE4
const VecFloat BoostBarRenderer::KF_GROW_FIREBALL_X_SIZE         = 0.12f;
const VecFloat BoostBarRenderer::KF_GROW_FIREBALL_Y_SCALE        = 3.5f;
const f32 BoostBarRenderer::KF_GROW_FIREBALL_X_OFFSET            = KF_GROW_FIREBALL_X_SIZE * 0.3f;
const f32 BoostBarRenderer::KF_FIREBALL_FRAMERATE              = 60.0f;         // 0x82054EE8
const VecFloat BoostBarRenderer::KF_BLACK_SMOKE_X_SIZE           = 0.12f;
const VecFloat BoostBarRenderer::KF_BLACK_SMOKE_Y_SCALE          = 2.8f;
const VecFloat BoostBarRenderer::KF_BLACK_SMOKE_Y_OFFSET         = -0.0099999998f;
const VecFloat BoostBarRenderer::KF_BLACK_SMOKE_X_OFFSET         = KF_BLACK_SMOKE_X_SIZE * 0.5f;
const VecFloat BoostBarRenderer::KF_EARN_FLAME_WIDTH             = 0.2f;
const VecFloat BoostBarRenderer::KF_EARN_FLAME_X_OFFSET          = -0.015f;
const VecFloat BoostBarRenderer::KF_EARN_FLAME_Y_SCALE           = 2.5f;
const VecFloat BoostBarRenderer::KF_EARN_FLAME_FLICKER_PROP      = 0.5f;
const VecFloat BoostBarRenderer::KF_BACKGROUND_ENDCAP_WIDTH      = 0.02f;
const VecFloat BoostBarRenderer::KF_BACKGROUND_ENDCAP_YSCALE     = 1.1f;
const VecFloat BoostBarRenderer::KF_BACKGROUND_ENDCAP_XOFFSET    = -0.013f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_X_SIZE             = 0.12f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_X_OFFSET           = -0.0099999998f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_Y_SCALE            = 3.0999999f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_Y_OFFSET           = -0.0080000004f;
const f32 BoostBarRenderer::KF_FIRE_BODY_SPACING_PROP          = 0.8f;          // 0x82054EEC
const VecFloat BoostBarRenderer::KF_FIRE_BODY_ENDCAP_X_SIZE      = 0.07f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_ENDCAP_OFFSET      = -0.015f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_ENDCAP_FEATHER     = 0.02f;
const VecFloat BoostBarRenderer::KF_FIRE_BODY_MASK_WIDTH         = 1.0f;
const VecFloat BoostBarRenderer::KF_DANGER_END_GLOW_WIDTH        = 0.1f;
const f32 BoostBarRenderer::KF_TRANSISTION_CAM_STOP_TIME       = 0.25f;         // 0x82054EF0
const VecFloat BoostBarRenderer::KF_AGRESSION_BOOST_TRANSPARENCY = 0.75f;
// The four multiplier UV windows, X360-BSS-verified at 0x82FB3210 / 0x82FB3460 / 0x82FB34D0 / 0x82FB2FE0.
const Vector4 BoostBarRenderer::KV4_MULTIPLIER_2X_IMAGE_UV( 0.0f, 0.0f, 0.5f, 0.5f );
const Vector4 BoostBarRenderer::KV4_MULTIPLIER_3X_IMAGE_UV( 0.5f, 0.0f, 1.0f, 0.5f );
const Vector4 BoostBarRenderer::KV4_MULTIPLIER_2X_MASK_UV( 0.0f, 0.5f, 0.5f, 1.0f );
const Vector4 BoostBarRenderer::KV4_MULTIPLIER_3X_MASK_UV( 0.5f, 0.5f, 1.0f, 1.0f );
const f32 BoostBarRenderer::KF_BOOST_2X_THRESHOLD              = 40.0f;         // 0x82054EF4
const f32 BoostBarRenderer::KF_BOOST_3X_THRESHOLD              = 70.0f;         // 0x82054EF8
const f32 BoostBarRenderer::KF_BOOST_ADDITION_HACK             = 1.5f;          // 0x82054EFC

// ---------------------------------------------------------------------------------------------
// BoostBarRenderer -- construction / lifecycle
// ---------------------------------------------------------------------------------------------

// X360 ctor @0x827DF4F0 (EXECUTED in the boot trace). The member constructors do the real work
// on this build: the five Interpolators sentinel their time keys, the DeltaInterpolator opens
// its range, the six BillboardRenderers zero their bookkeeping tails, and the thirteen texture
// Resource slots start empty (the console seeds the first four with the shared empty-resource
// sentinel object and zero-fills the rest -- the PC rw::Resource's zero state is the same
// "nothing carved" condition). The one explicit store the members do not cover is the perfmon
// handle sentinel.
// BoostBarRenderer::BoostBarRenderer is implicit: DWARF BrnBoostBarRenderer.h:175 lists no declaration line.

// Faithful port of X360 Construct @0x8245A9A0 (with the PS3 0x401220 export as the member-name
// map). Base Construct, whole-state reset, the per-type colour arrays seeded from the constants,
// the shard random rolls pre-generated, and the "BoostBar" CPU perfmon monitor registered.
void BoostBarRenderer::Construct()
{
    // Statement order follows the PS3 line table of BrnBoostBarRenderer.cpp:163..:245 (DWARF's call list names
    // Random::Construct, GuiEventBoostInfo::Construct, Interpolator::SetStart / SetEnd / Invalidate and
    // DeltaInterpolator::SetRange; SetCurrentValue / SetDelta / the chunk-gain Invalidate are not in it, and
    // ARTIST 0x8245A9A0 stores nothing for them).
    CgsGui::CustomRenderComponentInterface::Construct();

    mePrepareStage       = E_PREPARESTAGE_START;     // guest +8
    meReleaseStage       = E_RELEASESTAGE_START;     // guest +12
    meBoostBarStatus     = E_STATUS_INVALID;         // guest +16
    meBoostBarMultiplier = E_MULTIPLIER_1X;          // guest +20

    // The six colour slots seed straight from the per-type constants (@0x8245A9F4-.. the six
    // lvx128/stvx128 pairs: outer[danger/aggression/stunt] then inner[...]).
    mav3BoostOuterColours[0] = KV3_BOOSTTYPE_DANGER_OUTER_COLOUR;
    mav3BoostOuterColours[1] = KV3_BOOSTTYPE_AGGRESSION_OUTER_COLOUR;
    mav3BoostOuterColours[2] = KV3_BOOSTTYPE_STUNT_OUTER_COLOUR;
    mav3BoostInnerColours[0] = KV3_BOOSTTYPE_DANGER_INNER_COLOUR;
    mav3BoostInnerColours[1] = KV3_BOOSTTYPE_AGGRESSION_INNER_COLOUR;
    mav3BoostInnerColours[2] = KV3_BOOSTTYPE_STUNT_INNER_COLOUR;

    meCurrentBoostType = BrnWorld::E_BOOST_TYPE_AGGRESSION;   // guest +128 = 1

    mpHeapAllocator = 0;                            // guest +1464
    mfLastTime      = -FLT_MAX;                     // guest +24
    mpImRenderers   = 0;                            // guest +1468

    // The eleven texture-state pointers the console zeroes here (@0x8245AA..: +1500/+1524/+1548/
    // +1596/+1620/+1644/+1692/+1668/+1716/+1740/+1764 -- the BackgroundEndCap and Glow pointers
    // are NOT in the console's store list, faithfully left to InitResources).
    mpWhiteTextureState         = 0;
    mpMaskTextureState          = 0;
    mpBackgroundTextureState    = 0;
    mpFireBodyTextureState      = 0;
    mpFireOverTextureState      = 0;
    mpEndCapTextureState        = 0;
    mpEndGlowTextureState       = 0;
    mpEarnFlameTextureState     = 0;
    mpBoostingFlameTextureState = 0;
    mpGrowFireballTextureState  = 0;
    mpMultiplierTextureState    = 0;

    // The shard random state: the packed {1.0, 0x1AD0891B} seed pair, index 0, and the pre-rolled
    // 8-slot float ring (@0x8245AA80.. the eight inlined LCG iterations of CgsRandom.h).
    mRandom.Construct();

    mpGuiCache = 0;                                 // guest +53520

    // Both boost-info payloads cleared with mbAllowedToBoost = true (header-inline, DWARF
    // BrnGuiEventTypeDefs.h:2142; the field stores @+132..+157 and @+160..+185).
    mGuiEventBoostInfo.Construct();
    mPreviousGuiEventBoostInfo.Construct();

    mfIsEarningBoostStartTime = -FLT_MAX;           // guest +188
    mfIsBoostingProp          = 0.0f;               // guest +192
    mfSlamGainStartTime       = -FLT_MAX;           // guest +196
    mfSlamLossStartTime       = -FLT_MAX;           // guest +200

    mfChunkGainPreviousMaxBoost = 0.0f;             // guest +220
    mfChunkGainShakeStartTime   = -FLT_MAX;         // guest +224

    mfChunkLossStartTime        = 0.0f;             // guest +228
    mfChunkLossEndTime          = 0.0f;             // guest +232
    mfChunkLossPreviousMaxBoost = 0.0f;             // guest +236

    // The shatter lattice + shard motion cleared whole (the console's four memsets
    // @+240/280, +520/280, +800/384, +1184/192).
    std::memset(mv2VertexPos,                 0, sizeof(mv2VertexPos));
    std::memset(mv2VertexTex,                 0, sizeof(mv2VertexTex));
    std::memset(mav2ChunkLossShardVelocities, 0, sizeof(mav2ChunkLossShardVelocities));
    std::memset(mafChunkLossShardRotations,   0, sizeof(mafChunkLossShardRotations));

    mbCameraTransitionInProgress = false;           // guest +1473
    mfCameraTransitionStopTime   = 0.0f;            // guest +1476

    // The amount interpolator holds a flat zero segment over all time (@ +1396..+1408:
    // {start 0 @ t=0, end 0 @ t=+FLT_MAX}); the flame value runs 0..1 (SetRange(0, 1)).
    mBoostAmountInterpolator.SetStart(0.0f, 0.0f);
    mBoostAmountInterpolator.SetEnd(0.0f, FLT_MAX);
    mBoostFlameInterpolator.SetRange(0.0f, 1.0f);

    mVisibilityInterpolator.Invalidate();           // guest +1452/+1456
    meVisibilityFadeState = E_VISIBILITY_FULL;      // guest +1460 = 3
    mbFirstFrame          = true;                   // guest +1472

    mbShowDebugScreen = false;                      // guest +53524

    // The "BoostBar" CPU perfmon monitor (page 3, budget 2.0ms, not libperf-tagged), with the
    // console's own registered-handle assert (:245).
    miBoostBarPM = -1;
    miBoostBarPM = CgsDev::PerfMonCpu::AddMonitor("BoostBar", static_cast<CgsDev::PerfMonCpuPage>(3),
                                                  false, 2.0f, false);
    CGS_ASSERT_AT(miBoostBarPM >= 0, "miBoostBarPM >= 0", CGS_ARTIST_FILE, 245);
}

// Faithful port of X360 Prepare @0x82451B28 -- the staged bring-up:
//   START: latch the heap allocator, -> LOAD.
//   LOAD : wait for the GuiCache to have every entry of maResourcesToLoad resident, -> INIT.
//   INIT : InitResources (build the thirteen texture states), -> DONE.
//   DONE : report prepared.
// An unknown stage fires the console's streamed assert (:302).
bool BoostBarRenderer::Prepare(CgsGui::GuiEventQueueSmall* /*lpEventQueue*/,
                               rw::IResourceAllocator* lpHeapAllocator,
                               rw::IResourceAllocator* /*lpTextureAllocator*/)
{
    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mpHeapAllocator = lpHeapAllocator;   // guest a1[366]
        mePrepareStage  = E_PREPARESTAGE_LOAD;
        return false;

    case E_PREPARESTAGE_LOAD:
        if (mpGuiCache == 0 || !mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad,
                                                                     muNumResourceToLoad))
            return false;
        mePrepareStage = E_PREPARESTAGE_INIT;
        return false;

    case E_PREPARESTAGE_INIT:
        InitResources();
        mePrepareStage = E_PREPARESTAGE_DONE;
        return false;

    case E_PREPARESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_DONE;
        return true;

    default:
        {
            // Conditional streamed form (ARTIST 0x82451B28 calls the stream constructor out of line; the bare block inlines it).
            CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in BoostBarRenderer ", CGS_ARTIST_FILE, 302);
        }
        return false;
    }
}

// Faithful port of X360 Release @0x82446818: START or DONE both land DONE and report released;
// any other value fires the console's streamed assert (:343) and reports not-released.
// ARTIST switches on the stage (cmplwi 1; blt / beq, 0x82446830..0x82446838): the START arm
// stores START (0x82446898) and runs into the DONE arm's store (0x824468A0), as Prepare's DONE
// arm stores its own stage.
bool BoostBarRenderer::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_START;
    case E_RELEASESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_DONE;
        return true;

    default:
        // Conditional streamed form (ARTIST 0x82446818 calls the stream constructor out of line; the bare block inlines it).
        CGS_ASSERT_STREAM_AT(false, " unknown release stage in BoostBarRenderer ", CGS_ARTIST_FILE, 343);
        return false;
    }
}

// PS3 0x3F9F84 (the X360 folds it): the base Destruct only.
void BoostBarRenderer::Destruct()
{
    CgsGui::CustomRenderComponentInterface::Destruct();
}

// Faithful port of X360 RecvEvent @0x8244A218. Three event routes:
//   64  -- the GuiCache pointer publish (asserted valid, :694);
//   206 -- the per-frame GuiEventBoostInfo payload: copied whole, range-checked with the
//          console's three "crazy value from bridge?" asserts (:640/:641/:642), the
//          over-full boost addition hack applied, and the first payload routed through
//          HandleFirstEvent;
//   377 -- the camera-transition gate: sub-modes 0/2 mark a transition in progress, 1/3 clear
//          it and hold the bar for KF_TRANSISTION_CAM_STOP_TIME (0.25s) past the stop.
void BoostBarRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 lEventType)
{
    CGS_ASSERT_STREAM_AT(lpEvent,
        " null event passed ", CGS_ARTIST_FILE, 630);

    switch (lEventType)
    {
    case 64:
        {
            // DWARF cpp:693 `const GuiEventCache* lpCacheEvent` (ARTIST 0x8244A490 reads the cache pointer at +0).
            const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);
            CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0,
                "Invalid GUI cache pointer", CGS_ARTIST_FILE, 694);
            mpGuiCache = lpCacheEvent->mpCachePointer;
        }
        break;

    case 206:
        {
            // DWARF cpp:636 `const GuiEventBoostInfo* lpBoostBarInfo`. GuiEventBoostInfo is a bare 28-byte record in this
            // tree (BrnGuiEventTypeDefs.h:2937: the event base is not part of the record), so the event pointer is
            // reinterpreted; ARTIST passes the event pointer itself to HandleFirstEvent (0x8244A474).
            const GuiEventBoostInfo* lpBoostBarInfo = reinterpret_cast<const GuiEventBoostInfo*>(lpEvent);
            // The 28-byte payload copied whole (the console's 7-dword loop into +132).
            mGuiEventBoostInfo = *lpBoostBarInfo;

            CGS_ASSERT_STREAM_AT(mGuiEventBoostInfo.mfMaxBoost > 0.0f,
                "Max boost is zero. Should never be told car can have zero boost. Crazy value from bridge?", CGS_ARTIST_FILE, 640);
            CGS_ASSERT_STREAM_AT(mGuiEventBoostInfo.mfBoostAmount >= 0.0f,
                "Current boost is less than zero. Should never be told boost is less than zero. Crazy value from bridge?", CGS_ARTIST_FILE, 641);
            CGS_ASSERT_STREAM_AT(mGuiEventBoostInfo.mfBoostAmount <= mGuiEventBoostInfo.mfMaxBoost,
                "Current boost is more than max. Should never be told boost is more than max. Crazy value from bridge?", CGS_ARTIST_FILE, 642);

            // cpp:122 KF_BOOST_ADDITION_HACK: an over-unit boost amount is bumped by 1.5 (the
            // console folds the constant; the "hack" is the original's own name for it).
            if (mGuiEventBoostInfo.mfBoostAmount > 1.0f)
                mGuiEventBoostInfo.mfBoostAmount = mGuiEventBoostInfo.mfBoostAmount + KF_BOOST_ADDITION_HACK;

            if (mbFirstFrame)
            {
                HandleFirstEvent(lpBoostBarInfo);
                mbFirstFrame = false;
            }
        }
        break;

    case 377:
        {
            // DWARF cpp:662 `const GuiPlayerCrashingStateChangeEvent* lpCrashedEvent`; the tree's class is the bare
            // state word (BrnGuiEventTypeDefs.h:1704), so the event pointer is reinterpreted.
            const GuiPlayerCrashingStateChangeEvent* lpCrashedEvent =
                reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);
            switch (lpCrashedEvent->meCurrentState)
            {
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_CRASHED:
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN:
                mbCameraTransitionInProgress = false;
                mfCameraTransitionStopTime = mpGuiCache->GetTime() + KF_TRANSISTION_CAM_STOP_TIME;
                break;
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED:
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN:
                mbCameraTransitionInProgress = true;
                break;
            default:
                break;
            }
        }
        break;

    default:
        break;
    }
}

// Faithful port of X360 HandleFirstEvent @0x824468D8: assert the payload, seed the visibility
// fade state from its allow-flag (allowed -> FULL, else NONE), and latch it as last frame's
// payload.
void BoostBarRenderer::HandleFirstEvent(const GuiEventBoostInfo* lpBoostBarInfo)
{
    CGS_ASSERT_AT(lpBoostBarInfo != 0, "lpBoostBarInfo", CGS_ARTIST_FILE, 2316);

    // ARTIST 0x82446924-0x82446930 keeps this a branch (`li 3 ; bne ; li 0`); the ternary form
    // compiles to the branchless subfic / subfe mask.
    if (lpBoostBarInfo->mbAllowedToBoost)
    {
        meVisibilityFadeState = E_VISIBILITY_FULL;
    }
    else
    {
        meVisibilityFadeState = E_VISIBILITY_NONE;
    }
    mPreviousGuiEventBoostInfo = *lpBoostBarInfo;
}

// X360 @0x8244B450 (an unnamed sub_ in the export set; PS3 0x3FBCE8 names it): select the
// per-type constant pair and set every slot of both colour arrays through the two-vector
// overload's stores. A type outside danger/aggression/stunt is a no-op.
void BoostBarRenderer::ForceSetBoostBarColours(BrnWorld::EBoostType leType)
{
    Vector3 lv3OuterColour;
    Vector3 lv3InnerColour;

    switch (leType)
    {
    case BrnWorld::E_BOOST_TYPE_AGGRESSION:
        lv3OuterColour = KV3_BOOSTTYPE_AGGRESSION_OUTER_COLOUR;
        lv3InnerColour = KV3_BOOSTTYPE_AGGRESSION_INNER_COLOUR;
        break;

    case BrnWorld::E_BOOST_TYPE_DANGER:
        lv3OuterColour = KV3_BOOSTTYPE_DANGER_OUTER_COLOUR;
        lv3InnerColour = KV3_BOOSTTYPE_DANGER_INNER_COLOUR;
        break;

    case BrnWorld::E_BOOST_TYPE_STUNT:
        lv3OuterColour = KV3_BOOSTTYPE_STUNT_OUTER_COLOUR;
        lv3InnerColour = KV3_BOOSTTYPE_STUNT_INNER_COLOUR;
        break;

    default:
        return;
    }

    ForceSetBoostBarColours(lv3InnerColour, lv3OuterColour);
}

// Faithful port of X360 @0x82446970: all three outer slots take the outer colour, all three
// inner slots the inner colour (the asm stores the FIRST vector argument to the inner block
// +80/+96/+112 and the second to the outer block +32/+48/+64).
void BoostBarRenderer::ForceSetBoostBarColours(Vector3 lv3InnerColour, Vector3 lv3OuterColour)
{
    // DWARF cpp:2378 `int liBoostType`: one loop over the three boost types, unrolled by the
    // compiler into ARTIST's interleaved outer/inner stores (0x82446988..0x8244699C).
    for (int liBoostType = 0; liBoostType < BrnWorld::E_BOOST_TYPE_COUNT; ++liBoostType)
    {
        mav3BoostOuterColours[liBoostType] = lv3OuterColour;
        mav3BoostInnerColours[liBoostType] = lv3InnerColour;
    }
}

// X360 @0x824468C0 -- the component's full 64-bit CgsID (lis/ori/sldi/oris builds
// 0x5585573A74081C00; the old 32-bit constant dropped the high word).
CgsID BoostBarRenderer::GetID() const
{
    return 0x5585573A74081C00ull;
}

// Faithful ports of X360 0x824EC750 / 0x824EC7D0: assert the current type is real, then return
// the type-indexed colour by value.
Vector3 BoostBarRenderer::GetInnerBoostBarColour()
{
    CGS_ASSERT_AT(meCurrentBoostType != BrnWorld::E_BOOST_TYPE_COUNT &&
               meCurrentBoostType != BrnWorld::E_BOOST_TYPE_NONE,
        "( meCurrentBoostType != BrnWorld::E_BOOST_TYPE_COUNT ) && ( meCurrentBoostType != BrnWorld::E_BOOST_TYPE_NONE )",
            CGS_ARTIST_FILE_BRNBOOSTBARRENDERER_H, 641 /* ARTIST 0x824EC788 */);

    return mav3BoostInnerColours[meCurrentBoostType];
}

Vector3 BoostBarRenderer::GetOuterBoostBarColour()
{
    CGS_ASSERT_AT(meCurrentBoostType != BrnWorld::E_BOOST_TYPE_COUNT &&
               meCurrentBoostType != BrnWorld::E_BOOST_TYPE_NONE,
        "( meCurrentBoostType != BrnWorld::E_BOOST_TYPE_COUNT ) && ( meCurrentBoostType != BrnWorld::E_BOOST_TYPE_NONE )",
            CGS_ARTIST_FILE_BRNBOOSTBARRENDERER_H, 658 /* ARTIST 0x824EC808 */);

    return mav3BoostOuterColours[meCurrentBoostType];
}

void BoostBarRenderer::InitResources()
{
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 722);

    // DWARF BrnBoostBarRenderer.cpp:725..:921: thirteen blocks, each with its own `lpTexture` and `lTextureStateParams`
    // (the first takes the shared white texture, the other twelve the GuiCache's loaded textures); the sampler
    // parameters go through DWARF's setters (ARTIST stores the texture, both filters, then the two address modes,
    // 0x8244A5F0..0x8244A5FC) and the state is built by Allocate + Initialize.
    {
        renderengine::Texture* lpTexture = CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White;
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 726);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mWhiteTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpWhiteTextureState = renderengine::TextureState::Initialize(mWhiteTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(1));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 741);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mMaskTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpMaskTextureState = renderengine::TextureState::Initialize(mMaskTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(3));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 756);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mBackgroundTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpBackgroundTextureState = renderengine::TextureState::Initialize(mBackgroundTextureStateResource, lTextureStateParams);
        mBillboardRenderer[0].Construct(mpHeapAllocator, 32, mpBackgroundTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, 1, 1, 0);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(4));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 773);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mBackgroundEndCapTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpBackgroundEndCapTextureState = renderengine::TextureState::Initialize(mBackgroundEndCapTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(2));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 788);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mFireBodyTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpFireBodyTextureState = renderengine::TextureState::Initialize(mFireBodyTextureStateResource, lTextureStateParams);
        mBillboardRenderer[1].Construct(mpHeapAllocator, 32, mpFireBodyTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, 4, 8, 0);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(5));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 805);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mFireOverTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpFireOverTextureState = renderengine::TextureState::Initialize(mFireOverTextureStateResource, lTextureStateParams);
        mBillboardRenderer[2].Construct(mpHeapAllocator, 32, mpFireOverTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive, 4, 5, 0);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(6));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 822);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mEndCapTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpEndCapTextureState = renderengine::TextureState::Initialize(mEndCapTextureStateResource, lTextureStateParams);
        mBillboardRenderer[3].Construct(mpHeapAllocator, 32, mpEndCapTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, 4, 8, 0);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(7));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 839);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mEndGlowTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpEndGlowTextureState = renderengine::TextureState::Initialize(mEndGlowTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(8));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 854);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mEarnFlameTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpEarnFlameTextureState = renderengine::TextureState::Initialize(mEarnFlameTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(9));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 869);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mBoostingFlameTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpBoostingFlameTextureState = renderengine::TextureState::Initialize(mBoostingFlameTextureStateResource, lTextureStateParams);
        mBillboardRenderer[4].Construct(mpHeapAllocator, 32, mpBoostingFlameTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, 4, 4, 0);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(10));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 886);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mGrowFireballTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpGrowFireballTextureState = renderengine::TextureState::Initialize(mGrowFireballTextureStateResource, lTextureStateParams);
        mBillboardRenderer[5].Construct(mpHeapAllocator, 32, mpGrowFireballTextureState,
                                         CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive, 12, 7, 0);
        mBillboardRenderer[5].SetAnimMode(CgsGui::BillboardRenderer::E_CLAMP);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(11));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 904);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_WRAP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mMultiplierTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpMultiplierTextureState = renderengine::TextureState::Initialize(mMultiplierTextureStateResource, lTextureStateParams);
    }
    {
        renderengine::Texture2D* lpTexture = static_cast<renderengine::Texture2D*>(
            mpGuiCache->GetLoadedResource(12));
        CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 919);

        renderengine::TextureState::Parameters lTextureStateParams;
        lTextureStateParams.SetTexture(lpTexture);
        lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
        lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
        mGlowTextureStateResource = mpHeapAllocator->Allocate(
            renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
        mpGlowTextureState = renderengine::TextureState::Initialize(mGlowTextureStateResource, lTextureStateParams);
    }
}

// ---------------------------------------------------------------------------------------------
// Update -- faithful port of X360 @0x82451C78 (PS3 0x410D10). The per-frame boost-state machine:
//   1. gates: the cache must exist, the gameplay-HUD ready trio (cache+0x4B54/56/58) must be up,
//      and the first event-206 payload must have arrived;
//   2. camera transitions FREEZE the bar: the live payload is reverted to last frame's and
//      nothing advances (also for KF_TRANSISTION_CAM_STOP_TIME past the stop, via RecvEvent);
//   3. the eased bar value re-keys from its current eased value to the live amount each frame
//      (0.1s ease on loss, 0.3s on gain); a positive delta stamps the earning-boost time;
//   4. the bar status derives from the boost type (danger active/inactive splits on whether the
//      chained-boost ramp is keyed), with the console's :456 unknown-type assert;
//   5. |delta| >= 15 stamps the slam gain (and keys the 1.9s gain flash) or slam loss;
//   6. a max-boost gain > 15 keys the 0.5s chunk-gain ramp; a loss < -15 rolls the 48 shatter
//      shards (velocity x in [0,0.2), y in (-0.6,0], rotation in [-4pi, 8pi) -- the console's
//      inlined RandomFloat draws in shard order x,y,rot), latches the chunk-loss window
//      (start = now + 0.25 delay, 1.25s transition) and rebuilds the shard lattice;
//   7. a FULL bar keys the chained-boost ramp (0.8s) + a 0.4s gain flash; dropping half a unit
//      below max while not boosting invalidates it;
//   8. the allowed-to-boost edge drives the visibility fade machine (0.25s in, 0.5s out,
//      partial-fade re-keys, with the console's four asserts :547/:555/:583/:591 and the two
//      streamed wrong-state asserts :565/:601);
//   9. the live payload latches as last frame's.
// ---------------------------------------------------------------------------------------------
void BoostBarRenderer::Update()
{
    if (mpGuiCache != 0 && mpGuiCache->GetGameplayHudReady() && !mbFirstFrame)
    {
        const f32 lfTimeNow = mpGuiCache->GetTime();   // cpp:386

        if (mbCameraTransitionInProgress || lfTimeNow < mfCameraTransitionStopTime)
        {
            mGuiEventBoostInfo = mPreviousGuiEventBoostInfo;
            return;
        }

        meCurrentBoostType = mGuiEventBoostInfo.meBoostType;

        f32 lfBoostAmountDelta = mGuiEventBoostInfo.mfBoostAmount - mPreviousGuiEventBoostInfo.mfBoostAmount;   // cpp:399
        f32 lfMaxBoostDelta    = mGuiEventBoostInfo.mfMaxBoost - mPreviousGuiEventBoostInfo.mfMaxBoost;         // cpp:400

        if (lfBoostAmountDelta > 0.0f)
        {
            mfIsEarningBoostStartTime = lfTimeNow;
        }

        // Re-key the eased amount from its current eased value toward the live amount.
        if (lfBoostAmountDelta >= 0.0f)
        {
            mBoostAmountInterpolator.SetStart(mBoostAmountInterpolator.GetCurrentValue(lfTimeNow), lfTimeNow);
            mBoostAmountInterpolator.SetEnd(mGuiEventBoostInfo.mfBoostAmount, lfTimeNow + 0.30000001f);
        }
        else
        {
            mBoostAmountInterpolator.SetStart(mBoostAmountInterpolator.GetCurrentValue(lfTimeNow), lfTimeNow);
            mBoostAmountInterpolator.SetEnd(mGuiEventBoostInfo.mfBoostAmount, lfTimeNow + 0.1f);
        }

        switch (meCurrentBoostType)
        {
        case BrnWorld::E_BOOST_TYPE_AGGRESSION:
            meBoostBarStatus = E_STATUS_AGGRESSION_BOOST;
            break;

        case BrnWorld::E_BOOST_TYPE_STUNT:
            meBoostBarStatus     = E_STATUS_STUNT_BOOST;
            meBoostBarMultiplier = E_MULTIPLIER_1X;
            break;

        case BrnWorld::E_BOOST_TYPE_DANGER:
            meBoostBarMultiplier = E_MULTIPLIER_1X;
            if (mChainedBoostInterpolator.IsValid())
            {
                meBoostBarStatus = E_STATUS_DANGER_BOOST_ACTIVE;
            }
            else
            {
                meBoostBarStatus = E_STATUS_DANGER_BOOST_INACTIVE;
            }
            break;

        default:
            CGS_FAIL_AT("Unknown boost type - cannot determine boost status", CGS_ARTIST_FILE, 456);
            meBoostBarStatus     = E_STATUS_AGGRESSION_BOOST;
            meBoostBarMultiplier = E_MULTIPLIER_1X;
            break;
        }

        static const f32 KF_SLAM_TRIGGER_AMOUNT = 15.0f;   // cpp:464

        if (lfBoostAmountDelta >= KF_SLAM_TRIGGER_AMOUNT && meBoostBarStatus != E_STATUS_DANGER_BOOST_INACTIVE)
        {
            mfSlamGainStartTime = lfTimeNow;

            static const f32 KF_BOOST_GAIN_TIME = 1.9f;   // cpp:471
            mBoostGainInterpolator.SetStart(0.0f, lfTimeNow);
            mBoostGainInterpolator.SetEnd(1.0f, lfTimeNow + KF_BOOST_GAIN_TIME);
        }
        else if (lfBoostAmountDelta <= -KF_SLAM_TRIGGER_AMOUNT)
        {
            mfSlamLossStartTime = lfTimeNow;
        }

        if (lfMaxBoostDelta > KF_CHUNK_TRIGGER_AMOUNT && mPreviousGuiEventBoostInfo.mfMaxBoost > 0.0f)
        {
            mChunkGainInterpolator.SetStart(0.0f, lfTimeNow);
            mChunkGainInterpolator.SetEnd(1.0f, lfTimeNow + KF_CHUNK_GAIN_TRANSITION_TIME);
            mfChunkGainPreviousMaxBoost = mPreviousGuiEventBoostInfo.mfMaxBoost;
        }
        else if (lfMaxBoostDelta < -KF_CHUNK_TRIGGER_AMOUNT)
        {
            for (s32 liCurrentShard = 0; liCurrentShard < KI_CHUNK_LOSS_MAX_NUM_SHARDS; ++liCurrentShard)
            {
                // ARTIST reads the X range from the literal 0x82004744 (0x82451F0C), not from KF_CHUNK_LOSS_SHARD_VEL_X_MAX's own
                // word 0x82054EAC; the Y range is KF_CHUNK_LOSS_SHARD_VEL_Y_MAX's word 0x82054EB4 (0x82451FA8).
                f32 lfVelocityX          = mRandom.RandomFloat(KF_CHUNK_LOSS_SHARD_VEL_X_MIN, 0.2f /* 0x82004744 */);
                f32 lfVelocityY          = mRandom.RandomFloat(KF_CHUNK_LOSS_SHARD_VEL_Y_MIN, KF_CHUNK_LOSS_SHARD_VEL_Y_MAX);
                f32 lfRotationalVelocity = mRandom.RandomFloat(KF_CHUNK_LOSS_SHARD_ROT_MIN * rw::math::fpu::PI, KF_CHUNK_LOSS_SHARD_ROT_MAX * rw::math::fpu::PI);

                mav2ChunkLossShardVelocities[liCurrentShard].Set(lfVelocityX, lfVelocityY);
                mafChunkLossShardRotations[liCurrentShard] = lfRotationalVelocity;
            }

            mfChunkLossStartTime        = lfTimeNow + KF_CHUNK_LOSS_DELAY;
            mfChunkLossEndTime          = mfChunkLossStartTime + KF_CHUNK_LOSS_TRANSITION_TIME + KF_CHUNK_LOSS_TEARING_TIME;
            mfChunkLossPreviousMaxBoost = mPreviousGuiEventBoostInfo.mfMaxBoost;

            CalculateShardVertices();
        }

        static const f32 KF_CHAINED_BOOST_TRANSITION_TIME = 0.80000001f;   // cpp:512

        if (mGuiEventBoostInfo.mbBoostIsFull)
        {
            if (!mChainedBoostInterpolator.IsValid())
            {
                mChainedBoostInterpolator.SetStart(0.0f, lfTimeNow);
                mChainedBoostInterpolator.SetEnd(1.0f, lfTimeNow + KF_CHAINED_BOOST_TRANSITION_TIME);

                mfSlamGainStartTime = lfTimeNow;

                static const f32 KF_BOOST_GAIN_TIME = 0.40000001f;   // cpp:529
                mBoostGainInterpolator.SetStart(0.0f, lfTimeNow);
                mBoostGainInterpolator.SetEnd(1.0f, lfTimeNow + KF_BOOST_GAIN_TIME);
            }
        }
        else if (!mGuiEventBoostInfo.mbIsBoosting &&
                 mGuiEventBoostInfo.mfBoostAmount < mGuiEventBoostInfo.mfMaxBoost - 0.5f)
        {
            mChainedBoostInterpolator.Invalidate();
        }

        if (mGuiEventBoostInfo.mbAllowedToBoost == false && mPreviousGuiEventBoostInfo.mbAllowedToBoost == true)
        {
            switch (meVisibilityFadeState)
            {
            case E_VISIBILITY_FULL:
                CGS_ASSERT_AT(mVisibilityInterpolator.IsValid() == false,
                    "mVisibilityInterpolator.IsValid() == false", CGS_ARTIST_FILE, 547);
                mVisibilityInterpolator.SetStart(1.0f, lfTimeNow);
                mVisibilityInterpolator.SetEnd(0.0f, lfTimeNow + KF_VISIBILITY_FADEOUT_TIME);
                break;

            case E_VISIBILITY_FADING_IN:
                {
                    CGS_ASSERT_AT(mVisibilityInterpolator.IsValid() == true,
                        "mVisibilityInterpolator.IsValid() == true", CGS_ARTIST_FILE, 555);
                    f32 lfCurrentValue = mVisibilityInterpolator.GetCurrentValue(lfTimeNow);   // cpp:557
                    mVisibilityInterpolator.SetStart(lfCurrentValue, lfTimeNow);
                    mVisibilityInterpolator.SetEnd(0.0f, lfTimeNow + lfCurrentValue * KF_VISIBILITY_FADEOUT_TIME);
                }
                break;

            default:
                CGS_FAIL_STREAM_AT("Should not be able to run out of boost when renderer in visibility state " << static_cast<s32>(meVisibilityFadeState) << "\n", CGS_ARTIST_FILE, 565);
                mVisibilityInterpolator.SetStart(1.0f, lfTimeNow);
                mVisibilityInterpolator.SetEnd(0.0f, lfTimeNow + KF_VISIBILITY_FADEOUT_TIME);
                break;
            }

            meVisibilityFadeState = E_VISIBILITY_FADING_OUT;
        }
        else if (mGuiEventBoostInfo.mbAllowedToBoost == true && mPreviousGuiEventBoostInfo.mbAllowedToBoost == false)
        {
            switch (meVisibilityFadeState)
            {
            case E_VISIBILITY_NONE:
                CGS_ASSERT_AT(mVisibilityInterpolator.IsValid() == false,
                    "mVisibilityInterpolator.IsValid() == false", CGS_ARTIST_FILE, 583);
                mVisibilityInterpolator.SetStart(0.0f, lfTimeNow);
                mVisibilityInterpolator.SetEnd(1.0f, lfTimeNow + 0.25f);
                break;

            case E_VISIBILITY_FADING_OUT:
                {
                    CGS_ASSERT_AT(mVisibilityInterpolator.IsValid() == true,
                        "mVisibilityInterpolator.IsValid() == true", CGS_ARTIST_FILE, 591);
                    f32 lfCurrentValue = mVisibilityInterpolator.GetCurrentValue(lfTimeNow);   // cpp:593
                    mVisibilityInterpolator.SetStart(lfCurrentValue, lfTimeNow);
                    mVisibilityInterpolator.SetEnd(1.0f, lfTimeNow + (1.0f - lfCurrentValue) * 0.25f);
                }
                break;

            default:
                CGS_FAIL_STREAM_AT("Should not be able to first earn boost when renderer in visibility state " << static_cast<s32>(meVisibilityFadeState) << " \n", CGS_ARTIST_FILE, 601);
                mVisibilityInterpolator.SetStart(0.0f, lfTimeNow);
                mVisibilityInterpolator.SetEnd(1.0f, lfTimeNow + 0.25f);
                break;
            }

            meVisibilityFadeState = E_VISIBILITY_FADING_IN;
        }

        mPreviousGuiEventBoostInfo = mGuiEventBoostInfo;
    }
}

// Faithful port of PS3 0x3FA100 (the X360 inlines it into SetBackground @0x8245B040, which
// arbitrates the member: `lfs f, +140` == mfMaxBoost): the chained-boost multiplier flame. Only
// the aggression-status bar carries it; the thresholds are KF_BOOST_2X_THRESHOLD (40) and
// KF_BOOST_3X_THRESHOLD (70) against the bar's MAX boost (the chained bars grow the capacity).
void BoostBarRenderer::DetermineBoostBarMultiplier()
{
    if (meBoostBarStatus != E_STATUS_AGGRESSION_BOOST)
    {
        meBoostBarMultiplier = E_MULTIPLIER_1X;
        return;
    }

    f32 lfMaxBoost = mGuiEventBoostInfo.mfMaxBoost;   // cpp:2285

    if (lfMaxBoost <= KF_BOOST_2X_THRESHOLD)
    {
        meBoostBarMultiplier = E_MULTIPLIER_1X;
    }
    else if (lfMaxBoost < KF_BOOST_3X_THRESHOLD)
    {
        meBoostBarMultiplier = E_MULTIPLIER_2X;
    }
    else
    {
        meBoostBarMultiplier = E_MULTIPLIER_3X;
    }
}

// ---------------------------------------------------------------------------------------------
// RenderQuad -- faithful port of X360 @0x8245AE30 (PS3 export: RenderQuad(Vector4 const& rect,
// Vector4 const& colour, TextureState const*, BlendState const*, Vector4 uvRect)). One textured
// quad into the set's 2D command buffer: clamp the colour to [0,1], scale to bytes (the
// 255-splat at &unk_8305A950) and pack it, build the four tristrip corners from the rect
// {x0,y0,x1,y1} and the by-value UV window {u0,v0,u1,v1}, bind the texture + blend states,
// publish the shared aspect-corrected transform (83011090), and submit as a
// 4-vertex strip (primitive 6). The corners stay in 0..1 screen proportions.
// ---------------------------------------------------------------------------------------------
namespace
{
    // Clamp a colour lane to [0,1] and scale to a byte (the console's vmaxfp/vminfp + the
    // 255-splat multiply at &unk_8305A950).
    u8 BoostColourLaneToByte(f32 lfLane)
    {
        if (lfLane < 0.0f) lfLane = 0.0f;
        if (lfLane > 1.0f) lfLane = 1.0f;
        return static_cast<u8>(lfLane * 255.0f);
    }

    // The packed RGBA vertex-colour word from the clamped 0..1 lanes (shared by the quad and
    // billboard writers below).
    u32 PackBoostColour(const rw::math::vpu::Vector4& lrv4Colour)
    {
        return (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetW().GetFloat())) << 24) |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetZ().GetFloat())) << 16) |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetY().GetFloat())) << 8)  |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetX().GetFloat())));
    }

    // Resolve the set's slot-0 2D command buffer (the console's **(this+1468); the same double
    // deref RenderQuad below spells inline).
    CgsGraphics::Im2dRenderBuffer*
    ResolveBoostBarBuffer(CgsGui::ImRendererSet* lpImRenderers)
    {
        if (lpImRenderers == 0)
            return 0;
        CgsGui::AptIm2dRenderBuffer* lpAptBuffer =
            *reinterpret_cast<CgsGui::AptIm2dRenderBuffer* const*>(lpImRenderers);
        return (lpAptBuffer != 0) ? lpAptBuffer : 0;
    }

    // Pack a 0..1 colour into BillboardInfo::mcDiffuse: an rw::RGBA word (alpha on top, red in the low byte).
    // CgsGui::BillboardRenderer::Render (0x828577E0) converts it to the vertex's RGBA8.
    u32 PackBillboardDiffuse(const rw::math::vpu::Vector4& lrv4Colour)
    {
        return (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetW().GetFloat())) << 24) |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetZ().GetFloat())) << 16) |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetY().GetFloat())) << 8)  |
               (static_cast<u32>(BoostColourLaneToByte(lrv4Colour.GetX().GetFloat())));
    }
}

// DWARF BrnBoostBarRenderer.cpp:1611 locals: `Im2dVertex[4] lVertexList`. The call list opens with ParticleSystem2d::GetRGBA
// (a header member, inlined: clamp, x255, truncate) and RGBA8::RGBA8 over the packed word, then eight Vector2Template::Set
// calls (a position and a UV pair per corner) and the 2D buffer's SetState x2 / SetTransform / Render. ARTIST 0x8245AE30 reads
// the rect through `Vector4::operator[]` (each lane copied to the red zone: VecFloatRefIndex::operator float) and the by-value
// UV rect through the named axes (in place), and reloads mpImRenderers->mpIm2dRenderBuffer before each of the four calls
// with no null test.
void BoostBarRenderer::RenderQuad(const Vector4& lv4Rect, const Vector4& lv4Colour,
                                  const renderengine::TextureState* lpTextureState,
                                  const renderengine::BlendState* lpBlendState,
                                  Vector4 lvUvRect)
{
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];   // :1611

    // The four tristrip corners: (x0,y0) (x0,y1) (x1,y0) (x1,y1) with the matching UV corners.
    lVertexList[0].mv2Pos.Set(lv4Rect[0], lv4Rect[1]);
    lVertexList[0].mv2Tex0UV.Set(lvUvRect.GetX(), lvUvRect.GetY());
    lVertexList[1].mv2Pos.Set(lv4Rect[0], lv4Rect[3]);
    lVertexList[1].mv2Tex0UV.Set(lvUvRect.GetX(), lvUvRect.GetW());
    lVertexList[2].mv2Pos.Set(lv4Rect[2], lv4Rect[1]);
    lVertexList[2].mv2Tex0UV.Set(lvUvRect.GetZ(), lvUvRect.GetY());
    lVertexList[3].mv2Pos.Set(lv4Rect[2], lv4Rect[3]);
    lVertexList[3].mv2Tex0UV.Set(lvUvRect.GetZ(), lvUvRect.GetW());

    // The call list names GetRGBA, rw::RGBA::RGBA and RGBA8::RGBA8 once each: the four vertex colours are one chained
    // assignment of that one conversion (ARTIST 0x8245AFD0..0x8245AFDC packs the colour once and stores it four times).
    lVertexList[3].mv4Colour = lVertexList[2].mv4Colour = lVertexList[1].mv4Colour = lVertexList[0].mv4Colour =
        renderengine::RGBA8(CgsGui::ParticleSystem2d::GetRGBA(lv4Colour));

    mpImRenderers->mpIm2dRenderBuffer->SetState(lpTextureState);
    mpImRenderers->mpIm2dRenderBuffer->SetState(lpBlendState);
    mpImRenderers->mpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());   // console &unk_83011090
    mpImRenderers->mpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);
}

// =============================================================================================
// The DEBUG SCREEN (GuiCustRendererDebugComponent's menu toggle): a 4x5 grid of the four fire
// building blocks, each column a different inner/outer gradient-colour pairing, so a developer
// can eyeball every combination against the live boost type's colours.
// =============================================================================================

// Faithful port of X360 RenderDebugFireBody @0x82453758 (PS3 0x41FB40): one debug tile of the
// tiled fire BODY -- the same billboard build the real fire pass uses (cell width
// KF_FIRE_BODY_X_SIZE at 0.8 packing, height x KF_FIRE_BODY_Y_SCALE, frame seed time*30
// advancing +7 per cell), clipped by the MASK texture over the full-height strip ending at
// rect.z + sfEndCapOffset + KF_FIRE_BODY_ENDCAP_FEATHER, drawn by renderer [1].
void BoostBarRenderer::RenderDebugFireBody(const Vector4& lv4FireRect,
                                           const Vector4& lv4FireColour, f32 lfTimeNow)
{
    using namespace rw::math::vpu;   // DWARF cpp:2689

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = mpImRenderers->mpIm2dRenderBuffer;   // cpp:2694

    CgsGui::BillboardInfo lBillboard;   // cpp:2696

    static const f32 sfBodyXsize   = 0.12f;      // cpp:2698, ARTIST 0x8205744C
    static const f32 sfBodyXoffset = -0.01f;     // cpp:2699, 0x82002138 (subtracted)
    static const f32 sfBodyYscale  = 3.1f;       // cpp:2700, 0x82057444
    static const f32 sfBodyYoffset = -0.008f;    // cpp:2701, 0x82057448 (subtracted)
    ::Vector2 smv2BodySize(sfBodyXsize, static_cast<f32>(lv4FireRect[3] - lv4FireRect[1]) * sfBodyYscale);   // cpp:2702

    static const f32 sfBodySpacingProp = 0.8f;   // cpp:2704, 0x820573F0

    ::Vector2 lv2BodyPos(static_cast<f32>(lv4FireRect[0]) + static_cast<f32>(smv2BodySize[0]) * 0.5f + sfBodyXoffset,            // cpp:2706
                         (static_cast<f32>(lv4FireRect[3]) + static_cast<f32>(lv4FireRect[1])) * 0.5f + sfBodyYoffset);

    f32 lfBarWidth    = lv4FireRect[2] - lv4FireRect[0];                                                 // cpp:2709
    s32 liRepeatCount = static_cast<s32>(lfBarWidth / (static_cast<f32>(smv2BodySize.GetX()) * sfBodySpacingProp)) + 2;        // cpp:2710

    maBillboards.Clear();
    for (s32 i = 0; i < liRepeatCount; ++i)
    {
        lBillboard.Construct();
        lBillboard.mv2Pos         = lv2BodyPos + ::Vector2(i * static_cast<f32>(smv2BodySize.GetX()) * sfBodySpacingProp, 0.0f);
        lBillboard.mv2Size        = smv2BodySize;
        lBillboard.mfRotation     = 0.0f;
        lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f) + i * 7;   // 0x82004F5C
        lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(lv4FireColour);
        maBillboards.Append(lBillboard);
    }

    static f32 sfEndCapOffset = -0.015f;   // cpp:2727, ARTIST 0x82F25C3C

    ::Vector4 lv4FireMaskRect;   // cpp:2729
    static const f32 KF_FIRE_BODY_ENDCAP_FEATHER = 0.02f;                                    // cpp:2730, 0x82057440
    f32 lfFireMaskX = static_cast<f32>(lv4FireRect[2]) + sfEndCapOffset + KF_FIRE_BODY_ENDCAP_FEATHER;         // cpp:2731
    static const f32 KF_FIRE_MASK_WIDTH = 1.0f;                                              // cpp:2733
    lv4FireMaskRect.Set(lfFireMaskX - KF_FIRE_MASK_WIDTH, 0.0f, lfFireMaskX, 1.0f);

    if (maBillboards.GetLength() > 0)
    {
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, lv4FireMaskRect,
                            ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        mBillboardRenderer[1].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
        lpIm2dRenderBuffer->PopMask();
    }
}

// Faithful port of X360 RenderDebugFireOverlay @0x82453B60 (PS3 0x41F05C): the additive fire
// OVERLAY tile. Differences from the body tile, kept exactly: cell step 0.1 with NO 0.8
// packing (the COUNT still uses the body's 0.12*0.8 formula), height x0.7, centre y biased
// +0.005, one shared animation frame (no +7 stagger), renderer [2].
void BoostBarRenderer::RenderDebugFireOverlay(const Vector4& lv4FireRect,
                                              const Vector4& lv4FireColour, f32 lfTimeNow)
{
    using namespace rw::math::vpu;   // DWARF cpp:2758

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = mpImRenderers->mpIm2dRenderBuffer;   // cpp:2763

    CgsGui::BillboardInfo lBillboard;   // cpp:2765

    static const f32 sfBodyXsize   = 0.12f;      // cpp:2767..:2770, as in RenderDebugFireBody
    static const f32 sfBodyXoffset = -0.01f;
    static const f32 sfBodyYscale  = 3.1f;
    static const f32 sfBodyYoffset = -0.008f;
    ::Vector2 smv2BodySize(sfBodyXsize, static_cast<f32>(lv4FireRect[3] - lv4FireRect[1]) * sfBodyYscale);   // cpp:2771

    static const f32 sfBodySpacingProp = 0.8f;   // cpp:2773

    ::Vector2 lv2BodyPos(static_cast<f32>(lv4FireRect[0]) + static_cast<f32>(smv2BodySize[0]) * 0.5f + sfBodyXoffset,            // cpp:2775
                         (static_cast<f32>(lv4FireRect[3]) + static_cast<f32>(lv4FireRect[1])) * 0.5f + sfBodyYoffset);

    f32 lfBarWidth    = lv4FireRect[2] - lv4FireRect[0];                                                 // cpp:2778
    s32 liRepeatCount = static_cast<s32>(lfBarWidth / (static_cast<f32>(smv2BodySize[0]) * sfBodySpacingProp)) + 2;        // cpp:2779

    static f32 sfEndCapOffset = -0.015f;   // cpp:2783, ARTIST 0x82F25C40

    ::Vector4 lv4FireMaskRect;   // cpp:2785
    static const f32 sfFireMaskFeather = 0.02f;                                    // cpp:2786, 0x82057440
    f32 lfFireMaskX = static_cast<f32>(lv4FireRect[2]) + sfEndCapOffset + sfFireMaskFeather;         // cpp:2787
    static const f32 KF_FIRE_MASK_WIDTH = 1.0f;                                    // cpp:2789
    lv4FireMaskRect.Set(lfFireMaskX - KF_FIRE_MASK_WIDTH, 0.0f, lfFireMaskX, 1.0f);

    ::Vector4 v4OverlayColour = lv4FireColour;   // cpp:2795

    static const f32 sfOverlayYscale  = 0.7f;      // cpp:2797, 0x8205743C
    static const f32 sfOverlayXsize   = 0.1f;      // cpp:2798, 0x82004014
    static const f32 sfOverlayFps     = 30.0f;     // cpp:2799, 0x82004F5C
    static const f32 sfOverlayYoffset = 0.005f;    // cpp:2800, 0x82057438
    static const f32 sfOverlaySpacing = 1.0f;      // cpp:2801
    ::Vector2 smv2OverlaySize(sfOverlayXsize, static_cast<f32>(lv4FireRect[3] - lv4FireRect[1]) * sfOverlayYscale);                      // cpp:2803
    ::Vector2 lv2OverlayPos(lv4FireRect[0] + smv2OverlaySize[0] * 0.5f, lv2BodyPos.GetY() + sfOverlayYoffset);           // cpp:2804

    maBillboards.Clear();
    for (s32 i = 0; i < liRepeatCount; ++i)
    {
        lBillboard.Construct();
        lBillboard.mv2Pos         = lv2OverlayPos + ::Vector2(i * static_cast<f32>(smv2OverlaySize.GetX()) * sfOverlaySpacing, 0.0f);
        lBillboard.mv2Size        = smv2OverlaySize;
        lBillboard.mfRotation     = 0.0f;
        lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * sfOverlayFps);
        lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(v4OverlayColour);
        maBillboards.Append(lBillboard);
    }

    if (maBillboards.GetLength() > 0)
    {
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, lv4FireMaskRect,
                            ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        mBillboardRenderer[2].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
        lpIm2dRenderBuffer->PopMask();
    }
}

// Faithful port of X360 RenderDebugFireEndCap @0x82454060 (PS3 0x41E7C8): ONE end-cap
// billboard at the fire end (rect.z + sfEndCapOffset), width KF_FIRE_BODY_ENDCAP_X_SIZE,
// height x KF_FIRE_BODY_Y_SCALE, clipped by the WHITE texture over {rect.x, 0, 1, 1} and
// drawn by renderer [3]. (Unlike the body/overlay tiles, no count guard: the single-billboard
// path always masks/renders/pops.)
void BoostBarRenderer::RenderDebugFireEndCap(const Vector4& lv4FireRect,
                                             const Vector4& lv4FireColour, f32 lfTimeNow)
{
    using namespace rw::math::vpu;   // DWARF cpp:2841

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = mpImRenderers->mpIm2dRenderBuffer;   // cpp:2846

    CgsGui::BillboardInfo lBillboard;   // cpp:2848

    static const f32 sfBodyXsize   = 0.12f;      // cpp:2850..:2853, as in RenderDebugFireBody
    static const f32 sfBodyXoffset = -0.01f;
    static const f32 sfBodyYscale  = 3.1f;
    static const f32 sfBodyYoffset = -0.008f;
    ::Vector2 smv2BodySize(sfBodyXsize, static_cast<f32>(lv4FireRect[3] - lv4FireRect[1]) * sfBodyYscale);   // cpp:2854

    ::Vector2 lv2BodyPos(static_cast<f32>(lv4FireRect[0]) + static_cast<f32>(smv2BodySize[0]) * 0.5f + sfBodyXoffset,            // cpp:2856
                         (static_cast<f32>(lv4FireRect[3]) + static_cast<f32>(lv4FireRect[1])) * 0.5f + sfBodyYoffset);

    static const f32 sfEndCapXsize = 0.07f;                          // cpp:2859, 0x82057450
    ::Vector2 smv2EndCapSize(sfEndCapXsize, static_cast<f32>(smv2BodySize.GetY()));    // cpp:2860
    static f32 sfEndCapOffset = -0.015f;                             // cpp:2861, ARTIST 0x82F25C44

    maBillboards.Clear();
    lBillboard.Construct();
    lBillboard.mv2Pos         = ::Vector2(static_cast<f32>(lv4FireRect[2]) + sfEndCapOffset, static_cast<f32>(lv2BodyPos.GetY()));
    lBillboard.mv2Size        = smv2EndCapSize;
    lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f);   // 0x82004F5C
    lBillboard.mfRotation     = 0.0f;
    lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(lv4FireColour);
    maBillboards.Append(lBillboard);

    static const f32 sfEndCapMaskXoffset = 0.0f;                                         // cpp:2884
    ::Vector4 lv4EndCapRect(static_cast<f32>(lv4FireRect[0]) + sfEndCapMaskXoffset, 0.0f, 1.0f, 1.0f);     // cpp:2885
    BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpWhiteTextureState, lv4EndCapRect,
                        ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
    mBillboardRenderer[3].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
    lpIm2dRenderBuffer->PopMask();
}

// Faithful port of X360 RenderDebugFireGlow @0x8245B2C0 (PS3 0x425FC0; the mangling confirms
// the two-parameter form, and the colour parameter is DEAD on both consoles -- the tile's
// colour is derived locally). One additive glow quad: intensity = the KF_BOOSTING_GLOW_-
// INTENSITY lerp deliberately over-driven by 100 (RenderQuad's clamp saturates it to full),
// alpha 1, the glow texture over the whole tile, the additive blend slot (dword_83010F24).
void BoostBarRenderer::RenderDebugFireGlow(const Vector4& lv4FireRect,
                                           const Vector4& /*lv4FireColour: unread in both builds*/)
{
    using namespace rw::math::vpu;   // DWARF cpp:2904

    f32 lfGlowIntensity = Lerp(0.0f, KF_BOOSTING_GLOW_INTENSITY, 100.0f /* 0x820049E0 */);   // cpp:2906
    ::Vector4 lv4GlowColour(lfGlowIntensity, lfGlowIntensity, lfGlowIntensity, 1.0f);        // cpp:2907
    RenderQuad(lv4FireRect, lv4GlowColour, mpGlowTextureState,
               CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive,          // ARTIST 0x83010F24
               ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
}

// BrnGui::BoostBarRenderer::ShowDebugScreen, ARTIST 0x82461250 (PS3 0x4260A8): the four parts of the boost fire, one row each
// (body, overlay, end cap, glow), in five columns of colour pairs, under the boost bar program. Every cell is written out, as the
// PS3 line table shows (cpp:2420 .. :2668).
void BoostBarRenderer::ShowDebugScreen()
{
    const f32 lfBoostbarWidth = (KV4_BOOSTBAR_RECT.GetZ() - KV4_BOOSTBAR_RECT.GetX()) / 3.0f;
    const f32 lfBoostbarHeight = KV4_BOOSTBAR_RECT.GetW() - KV4_BOOSTBAR_RECT.GetY();
    const f32 lfXOffset = 0.015f;   // ARTIST 0x82004C74
    const f32 lfYOffset = 0.1f;     // ARTIST 0x82004014

    f32 lfCurrentCol = 0.0f;
    f32 lfCurrentRow = 1.0f;

    Vector4 lv4BoostBarRect = KV4_BOOSTBAR_RECT;

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = mpImRenderers->mpIm2dRenderBuffer;
    lpIm2dRenderBuffer->SetProgram(3);

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireBody(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireBody(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireBody(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireBody(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireBody(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());

    lfCurrentCol = 0.0f;
    lfCurrentRow += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireOverlay(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireOverlay(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireOverlay(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireOverlay(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireOverlay(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());

    lfCurrentCol = 0.0f;
    lfCurrentRow += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireEndCap(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireEndCap(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireEndCap(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireEndCap(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireEndCap(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f), mpGuiCache->GetTime());

    lfCurrentCol = 0.0f;
    lfCurrentRow += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), Vector3(1.0f, 1.0f, 1.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireGlow(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireGlow(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(Vector3(0.0f, 0.0f, 0.0f), mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireGlow(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], Vector3(0.0f, 0.0f, 0.0f));
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireGlow(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f));
    lfCurrentCol += 1.0f;

    lpIm2dRenderBuffer->PushBoostBarColours(mav3BoostOuterColours[meCurrentBoostType], mav3BoostInnerColours[meCurrentBoostType]);
    lv4BoostBarRect.SetX(lfXOffset + lfCurrentCol * (lfBoostbarWidth + lfXOffset));
    lv4BoostBarRect.SetZ(lv4BoostBarRect.GetX() + lfBoostbarWidth);
    lv4BoostBarRect.SetY(lfCurrentRow * lfYOffset);
    lv4BoostBarRect.SetW(lv4BoostBarRect.GetY() + lfBoostbarHeight);
    RenderDebugFireGlow(lv4BoostBarRect, Vector4(1.0f, 1.0f, 1.0f, 1.0f));

    lpIm2dRenderBuffer->SetProgram(0);
}

// Faithful port of PS3 0x3FA070 (the X360 inlines it): each shard's tear-off is staggered by
// its reverse index at 1/192s per shard from the chunk-loss start; the lifetime is the time
// past that shard's own start (zero before it).
f32 BoostBarRenderer::CalculateBoostShardLifetime(s32 liShardIndex, f32 lfTimeNow)
{
    // cpp:2104; ARTIST keeps it in a guarded static (flag 0x82FB3734, value 0x82FB3730 stored from 0x82055970).
    static const f32 KF_TIMESTEP_BETWEEN_SHARDS = KF_CHUNK_LOSS_TEARING_TIME / KI_CHUNK_LOSS_MAX_NUM_SHARDS;

    f32 lfBirthtime = mfChunkLossStartTime + (KI_CHUNK_LOSS_MAX_NUM_SHARDS - liShardIndex) * KF_TIMESTEP_BETWEEN_SHARDS;   // cpp:2107

    if (lfBirthtime > lfTimeNow)
    {
        return 0.0f;
    }

    return lfTimeNow - lfBirthtime;
}

// Faithful port of X360 CalculateBoostShardAlpha @0x8244B3B0 (PS3 0x3FC404): full alpha for the
// first three quarters of the shard's life, a linear fade over the last quarter, zero past one;
// scaled to a clamped 0..255 byte (the console's fsel clamp pair).
u8 BoostBarRenderer::CalculateBoostShardAlpha(f32 lfShardLifetime, f32 lfBaseAlpha)
{
    f32 lfShardAlpha = lfBaseAlpha;
    if (lfShardLifetime > 1.0f)
    {
        lfShardAlpha = 0.0f;
    }
    else if (lfShardLifetime > KF_CHUNK_LOSS_FADEOUT_THRESHOLD)
    {
        // The reciprocal of the fade span is a function-local static: ARTIST guards it (flag 0x82FB373C tested at
        // 0x8244B3E8..0x8244B3F8, value 0x82FB3738 stored from the literal 4.0f at 0x82004EF4 = 1 / (1 - 0.75) and
        // reloaded at 0x8244B414). The guard exists because the initialiser names the class constant.
        // ARTIST takes the threshold off the lifetime before that guard (fsubs 0x8244B3E4).
        lfShardLifetime -= KF_CHUNK_LOSS_FADEOUT_THRESHOLD;
        static const f32 lfFadeScale = 1.0f / (1.0f - KF_CHUNK_LOSS_FADEOUT_THRESHOLD);
        lfShardAlpha = lfBaseAlpha - lfBaseAlpha * (lfShardLifetime * lfFadeScale);
    }
    // The byte scale 255.0f is the literal at 0x82010C20 (lfs at 0x8244B424).
    return static_cast<u8>(rw::math::fpu::Clamp<float>(lfShardAlpha * 255.0f, 0.0f, 255.0f));
}

// =============================================================================================
// The RENDER half.
// =============================================================================================

// Faithful port of X360 SetChainedInactiveMask @0x824536A8 (PS3 0x40FA3C): push the
// chained-inactive clip mask -- the BACKGROUND texture over the given rect, its U window
// tiling 20 repeats per unit of bar width (the same 20.0 the shatter lattice's U scale uses),
// V spanning once.
void BoostBarRenderer::SetChainedInactiveMask(Im2dCommandBuffer* lpIm2dRenderBuffer, Vector4 lv4BackgroundRect)
{
    // DWARF cpp:2187 `Vector4 lv4BoostUvRect`; its call list is the four-VecFloat constructor with GetVecFloat_Zero / GetVecFloat_One,
    // the z - x axis subtraction and operator/(VecFloat, float) (ARTIST folds the reciprocal of the tile width to 20.0f, 0x820054CC).
    Vector4 lv4BoostUvRect(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(),
                           (lv4BackgroundRect.GetZ() - lv4BackgroundRect.GetX()) / KF_BACKGROUND_TILE_WIDTH,
                           rw::math::vpu::GetVecFloat_One());
    BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpBackgroundTextureState, lv4BackgroundRect, lv4BoostUvRect);
}

// Faithful port of X360 CalculateShardVertices @0x8244B248 (PS3 0x3F9FA8): rebuild the 5x7
// shatter lattice over the chunk being lost. The lattice spans the bar rect's X range between
// the CURRENT max boost and the max boost before the loss (both as 0..100 percentages of the
// bar width), split into 6 columns; Y spans the bar rect in 4 rows. The texture U runs at 20
// repeats per unit width across the lost extent (matching the background tiling), V spans the
// bar once in quarters. (The X360 reads the rect from its rodata copy of KV4_BOOSTBAR_RECT
// @0x82F25B40 -- byte-identical to the class constant.)
void BoostBarRenderer::CalculateShardVertices()
{
    rw::math::fpu::Vector4Template<f32> lv4BackgroundRect = KV4_FPU_BOOSTBAR_RECT;   // cpp:1982

    // cpp:1985..1987 -- the strip of the bar the lost capacity covered.
    f32 lfCurrentlyFilledWidth = (lv4BackgroundRect[2] - lv4BackgroundRect[0]) * mGuiEventBoostInfo.mfMaxBoost / 100.0f;
    f32 lfChunkWidth           = (lv4BackgroundRect[2] - lv4BackgroundRect[0]) * (mfChunkLossPreviousMaxBoost - mGuiEventBoostInfo.mfMaxBoost) / 100.0f;
    rw::math::fpu::Vector4Template<f32> lv4OriginalChunkRect(lv4BackgroundRect[0] + lfCurrentlyFilledWidth,
                                                             lv4BackgroundRect[1],
                                                             lv4BackgroundRect[0] + lfCurrentlyFilledWidth + lfChunkWidth,
                                                             lv4BackgroundRect[3]);

    f32 lfShardWidth  = (lv4OriginalChunkRect[2] - lv4OriginalChunkRect[0]) * KF_SHARED_WIDTH_PROP;   // cpp:1994
    f32 lfShardHeight = (lv4OriginalChunkRect[3] - lv4OriginalChunkRect[1]) * KF_SHARED_HEIGHT_PROP;      // cpp:1995

    for (s32 liCurrentCol = 0; liCurrentCol < KI_CHUNK_LOSS_NUM_OF_SHARD_COLUMNS + 1; ++liCurrentCol)
    {
        f32 lfCurrentX = lv4OriginalChunkRect[0] + liCurrentCol * lfShardWidth;
        f32 lfCurrentU = liCurrentCol * KF_SHARED_WIDTH_PROP * ((lv4OriginalChunkRect[2] - lv4OriginalChunkRect[0]) / KF_BACKGROUND_TILE_WIDTH);

        for (s32 liCurrentRow = 0; liCurrentRow < KI_CHUNK_LOSS_NUM_OF_SHARD_ROWS + 1; ++liCurrentRow)
        {
            f32 lfCurrentY = lv4OriginalChunkRect[1] + liCurrentRow * lfShardHeight;
            f32 lfCurrentV = liCurrentRow * KF_SHARED_HEIGHT_PROP;

            mv2VertexPos[liCurrentRow][liCurrentCol].Set(lfCurrentX, lfCurrentY);
            mv2VertexTex[liCurrentRow][liCurrentCol].Set(lfCurrentU, lfCurrentV);
        }
    }
}

// Faithful port of X360 RenderBillboardBar @0x82453318 (PS3 export: RenderBillboardBar(Vector4
// const& rect, float proportion, Vector4 const& colour, BillboardRenderer*, float time)): tile
// the bar rect with one billboard per lfProportion-wide cell -- each cell-centred, full bar
// height, animation frame time*30 -- clip the run to the rect with the WHITE texture ({0,0,1,1}
// mask UVs == an opaque rectangular clip), submit through the given billboard renderer, pop.
void BoostBarRenderer::RenderBillboardBar(const Vector4& lv4Rect, f32 lfXSize,
                                          const Vector4& lv4Colour,
                                          CgsGui::BillboardRenderer* lpBillboardRenderer,
                                          f32 lfTimeNow)
{
    using namespace rw::math::vpu;   // DWARF cpp:1656

    ::Vector2 lv2Size(lfXSize, static_cast<f32>(lv4Rect.GetW() - lv4Rect.GetY()));   // cpp:1658

    maBillboards.Clear();

    CgsGui::BillboardInfo lBillboard;   // cpp:1662
    lBillboard.Construct();

    lBillboard.mv2Pos         = ::Vector2(lv4Rect.GetX() + lv2Size.GetX() * 0.5f, lv4Rect.GetY() + lv2Size.GetY() * 0.5f);
    lBillboard.mv2Size        = lv2Size;
    lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f);   // 0x82004F5C
    lBillboard.mfRotation     = 0.0f;
    lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(lv4Colour);
    maBillboards.Append(lBillboard);

    // Each further billboard is the previous one moved right by one width.
    f32 lfBarWidth    = lv4Rect.GetZ() - lv4Rect.GetX();                 // cpp:1672
    s32 liRepeatCount = static_cast<s32>(lfBarWidth / lfXSize) + 1;      // cpp:1673
    for (s32 i = 1; i < liRepeatCount; ++i)
    {
        lBillboard.Construct();
        lBillboard.mv2Pos         = maBillboards[i - 1].mv2Pos + ::Vector2(lv2Size.GetX(), 0.0f);
        lBillboard.mv2Size        = maBillboards[i - 1].mv2Size;
        lBillboard.miTextureFrame = maBillboards[i - 1].miTextureFrame;
        lBillboard.mfRotation     = maBillboards[i - 1].mfRotation;
        lBillboard.mcDiffuse      = maBillboards[i - 1].mcDiffuse;
        maBillboards.Append(lBillboard);
    }

    BrnGui::SetMaskRect(mpImRenderers->mpIm2dRenderBuffer, mpWhiteTextureState, lv4Rect,
                        ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
    lpBillboardRenderer->Render(mpImRenderers->mpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
    mpImRenderers->mpIm2dRenderBuffer->PopMask();
}

// ---------------------------------------------------------------------------------------------
// RenderFire -- faithful port of X360 @0x82452AD8 (PS3 export: RenderFire(Vector4 const& rect,
// Vector4 const& colour, float timeNow)). The fire itself, three billboard passes over the fire
// rect, in this exact order:
//   1. FIRE BODY (renderer [1]): one billboard per KF_FIRE_BODY_X_SIZE*0.8 pitch across the
//      bar (count = width/pitch + 2), size {X_SIZE, height*Y_SCALE}, centred at
//      {rect.x + X_SIZE/2 + X_OFFSET, (rect.y+rect.w)/2 + Y_OFFSET}, animation frame
//      int(t*30) + 7 per cell, the caller's colour. Masked by the MASK texture over the
//      full-height strip {maskX - MASK_WIDTH, 0, maskX, 1} where maskX = rect.z +
//      ENDCAP_OFFSET + ENDCAP_FEATHER (the soft cut at the boost amount's end).
//   2. END CAP (renderer [3]): ONE billboard at {rect.z + ENDCAP_OFFSET, bodyCentreY}, size
//      {ENDCAP_X_SIZE, height*Y_SCALE}, frame int(t*30); masked by the WHITE texture over
//      {rect.x, 0, 1, 1} (everything right of the fire's start). Unconditional on both
//      consoles (the single-billboard path has no count guard).
//   3. FIRE OVERLAY (renderer [2], the additive pass): same count as pass 1 but pitch 0.1
//      (== its own billboard width, no 0.8 packing), size {0.1, height*0.7} (the function-
//      local static smv2OverlaySize, one-time-initialised from the first call's rect), origin
//      {rect.x + 0.05, bodyCentreY + 0.005}, ONE shared frame of int(t*45) while
//      mGuiEventBoostInfo.mbIsBoosting else int(t*30), colour = KV4_OVERLAY_COLOUR with the
//      caller colour's ALPHA spliced in (the gSwizzleStoreConstants[15] vperm == "copy b.w
//      into a.w": {1,1,1,fireColour.w}). Same mask strip as pass 1.
// ---------------------------------------------------------------------------------------------
void BoostBarRenderer::RenderFire(const Vector4& lv4FireRect, const Vector4& lv4FireColour,
                                  f32 lfTimeNow)
{
    using namespace rw::math::vpu;   // DWARF cpp:1478

    CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer = mpImRenderers->mpIm2dRenderBuffer;   // cpp:1480

    CgsGui::BillboardInfo lBillboard;   // cpp:1482

    ::Vector2 lv2BodySize(KF_FIRE_BODY_X_SIZE, (lv4FireRect.GetW() - lv4FireRect.GetY()) * KF_FIRE_BODY_Y_SCALE);   // cpp:1484
    ::Vector2 lv2BodyPos(lv4FireRect.GetX() + lv2BodySize.GetX() * GetVecFloat_Half() + KF_FIRE_BODY_X_OFFSET,      // cpp:1485
                         (lv4FireRect.GetW() + lv4FireRect.GetY()) * GetVecFloat_Half() + KF_FIRE_BODY_Y_OFFSET);

    f32 lfBarWidth    = lv4FireRect.GetZ() - lv4FireRect.GetX();                                                                   // cpp:1488
    s32 liRepeatCount = static_cast<s32>(lfBarWidth / (static_cast<f32>(lv2BodySize.GetX()) * KF_FIRE_BODY_SPACING_PROP)) + 2;     // cpp:1489

    // The fire body.
    maBillboards.Clear();
    for (s32 i = 0; i < liRepeatCount; ++i)
    {
        lBillboard.Construct();
        lBillboard.mv2Pos         = lv2BodyPos + ::Vector2(i * static_cast<f32>(lv2BodySize.GetX()) * KF_FIRE_BODY_SPACING_PROP, 0.0f);
        lBillboard.mv2Size        = lv2BodySize;
        lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f) + i * 7;   // 0x82004F5C
        lBillboard.mfRotation     = 0.0f;
        lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(lv4FireColour);
        maBillboards.Append(lBillboard);
    }

    ::Vector4 lv4FireMaskRect;                                                          // cpp:1507
    ::Vector2 smv2EndCapSize(KF_FIRE_BODY_ENDCAP_X_SIZE, lv2BodySize.GetY());             // cpp:1508

    ::VecFloat lfFireMaskX = lv4FireRect.GetZ() + KF_FIRE_BODY_ENDCAP_OFFSET + KF_FIRE_BODY_ENDCAP_FEATHER;   // cpp:1510
    lv4FireMaskRect.Set(lfFireMaskX - KF_FIRE_BODY_MASK_WIDTH, GetVecFloat_Zero(), lfFireMaskX, GetVecFloat_One());

    if (maBillboards.GetLength() > 0)
    {
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, lv4FireMaskRect,
                            ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        mBillboardRenderer[1].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
        lpIm2dRenderBuffer->PopMask();
    }

    // The end cap.
    maBillboards.Clear();
    lBillboard.Construct();
    lBillboard.mv2Pos         = ::Vector2(lv4FireRect.GetZ() + KF_FIRE_BODY_ENDCAP_OFFSET, lv2BodyPos.GetY());
    lBillboard.mv2Size        = smv2EndCapSize;
    lBillboard.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f);
    lBillboard.mfRotation     = 0.0f;
    lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(lv4FireColour);
    maBillboards.Append(lBillboard);

    ::Vector4 lv4EndCapRect(lv4FireRect.GetX(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One());   // cpp:1537
    BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpWhiteTextureState, lv4EndCapRect,
                        ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
    mBillboardRenderer[3].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
    lpIm2dRenderBuffer->PopMask();

    // The overlay, in the overlay colour with the fire's alpha.
    ::Vector4 v4OverlayColour = KV4_OVERLAY_COLOUR;   // cpp:1548
    v4OverlayColour[3] = lv4FireColour[3];

    static const f32 sfOverlayYscale  = 0.7f;      // cpp:1550, 0x8205743C
    static const f32 sfOverlayXsize   = 0.1f;      // cpp:1551, 0x82004014
    f32 sfOverlayFps                  = 30.0f;     // cpp:1553
    static const f32 sfOverlayYoffset = 0.005f;    // cpp:1555, 0x82057438
    static const f32 sfOverlaySpacing = 1.0f;      // cpp:1556
    if (mGuiEventBoostInfo.mbIsBoosting)
    {
        sfOverlayFps = 45.0f;   // 0x82009B80
    }

    // ARTIST keeps the size in a guarded static (value 0x82FB3750, flag 0x82FB3760): the first call's rect fixes it.
    static ::Vector2 smv2OverlaySize(sfOverlayXsize, static_cast<f32>(lv4FireRect[3] - lv4FireRect[1]) * sfOverlayYscale);   // cpp:1563
    ::Vector2 lv2OverlayPos(lv4FireRect[0] + smv2OverlaySize[0] * 0.5f, lv2BodyPos.GetY() + sfOverlayYoffset);              // cpp:1564

    maBillboards.Clear();
    for (s32 i = 0; i < liRepeatCount; ++i)
    {
        lBillboard.Construct();
        lBillboard.mv2Pos         = lv2OverlayPos + ::Vector2(i * static_cast<f32>(smv2OverlaySize.GetX()) * sfOverlaySpacing, 0.0f);
        lBillboard.mv2Size        = smv2OverlaySize;
        lBillboard.miTextureFrame = static_cast<s32>(sfOverlayFps * lfTimeNow);
        lBillboard.mfRotation     = 0.0f;
        lBillboard.mcDiffuse      = CgsGui::ParticleSystem2d::GetRGBA(v4OverlayColour);
        maBillboards.Append(lBillboard);
    }

    if (maBillboards.GetLength() > 0)
    {
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, lv4FireMaskRect,
                            ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
        mBillboardRenderer[2].Render(lpIm2dRenderBuffer, &maBillboards[0], maBillboards.GetLength());
        lpIm2dRenderBuffer->PopMask();
    }
}

// BrnGui::BoostBarRenderer::RenderShatteredBar, ARTIST 0x82460630 (PS3 cpp:1707): the bar in its last moments, 48 triangles that
// fall, turn about their centres and fade. Two of them make one square of the vertex lattice.
void BoostBarRenderer::RenderShatteredBar(const rw::math::fpu::Vector4Template<f32>& lv4Rect,
                                          f32 lfTimeNow, const Vector4& lv4BaseColour)
{
    f32 lfChunkPerturbationX = lv4Rect.X() - mv2VertexPos[0][0].GetX();
    f32 lfChunkPerturbationY = lv4Rect.Y() - mv2VertexPos[0][0].GetY();

    f32 lfShardWidth = (lv4Rect.Z() - lv4Rect.X()) * KF_SHARED_WIDTH_PROP;
    f32 lfShardHeight = (lv4Rect.W() - lv4Rect.Y()) * KF_SHARED_HEIGHT_PROP;

    const s32 KI_CHUNK_LOSS_NUM_VERTS = KI_CHUNK_LOSS_MAX_NUM_SHARDS * 3;
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[KI_CHUNK_LOSS_NUM_VERTS];

    rw::math::fpu::Matrix44Affine lm44ShardTransform;
    rw::math::fpu::Vector4Template<f32> lv4VertexPosition;

    f32 lfShardLifetime;
    f32 lfOffsetX;
    f32 lfOffsetY;
    u8 luShardAlpha;

    s32 liCurrentRow;
    s32 liCurrentCol;
    s32 liCurrentVertex = 0;
    s32 liCurrentShard;

    for (liCurrentShard = 0; liCurrentShard < KI_CHUNK_LOSS_MAX_NUM_SHARDS; ++liCurrentShard)
    {
        CGS_ASSERT_AT(liCurrentVertex + 5 < KI_CHUNK_LOSS_NUM_VERTS, "liCurrentVertex + 5 < KI_CHUNK_LOSS_NUM_VERTS", CGS_ARTIST_FILE, 1749);

        s32 liCurrentSquare = liCurrentShard >> 1;
        liCurrentRow = liCurrentSquare % KI_CHUNK_LOSS_NUM_OF_SHARD_ROWS;
        liCurrentCol = (liCurrentSquare - liCurrentRow) / KI_CHUNK_LOSS_NUM_OF_SHARD_ROWS;

        lfShardLifetime = CalculateBoostShardLifetime(liCurrentShard, lfTimeNow);
        if (lfShardLifetime >= 0.0f && lfShardLifetime <= 1.0f)
        {
            lfOffsetX = mav2ChunkLossShardVelocities[liCurrentShard].GetX() * lfShardLifetime;
            lfOffsetY = (mav2ChunkLossShardVelocities[liCurrentShard].GetY() - lfShardLifetime * KF_CHUNK_LOSS_GRAVITY) * lfShardLifetime;
        }
        else
        {
            lfOffsetX = 0.0f;
            lfOffsetY = 0.0f;
        }
        luShardAlpha = CalculateBoostShardAlpha(lfShardLifetime, lv4BaseColour.GetW());

        {
            rw::math::fpu::Vector3Template<f32> lv3ShardCentre(mv2VertexPos[liCurrentRow][liCurrentCol].GetX() + lfShardWidth * KF_CHUNK_LOSS_SHARD_CENTRE_OFFSET,
                                                               mv2VertexPos[liCurrentRow][liCurrentCol].GetY() + lfShardHeight * KF_CHUNK_LOSS_SHARD_CENTRE_OFFSET, 0.0f);
            lm44ShardTransform = rw::math::fpu::Matrix44AffineFromTranslation(-1.0f * lv3ShardCentre);
            rw::math::fpu::Quaternion lqShardRotation = rw::math::fpu::QuaternionFromAxisRotationAngle(
                rw::math::fpu::Vector3Template<f32>(0.0f, 0.0f, 1.0f), mafChunkLossShardRotations[liCurrentShard] * lfShardLifetime);
            rw::math::fpu::Vector3Template<f32> lv3ShardReposition(lv3ShardCentre.GetX() + lfOffsetX, lv3ShardCentre.GetY() + lfOffsetY, 0.0f);
            rw::math::fpu::Matrix44Affine lm44ShardRotRepos =
                rw::math::fpu::Matrix44AffineFromQuaternionTranslation(lqShardRotation, lv3ShardReposition);
            lm44ShardTransform = lm44ShardTransform * lm44ShardRotRepos;
        }

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow][liCurrentCol].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow][liCurrentCol].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow][liCurrentCol].GetX(), mv2VertexTex[liCurrentRow][liCurrentCol].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(lv4BaseColour);
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow][liCurrentCol + 1].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow][liCurrentCol + 1].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow][liCurrentCol + 1].GetX(), mv2VertexTex[liCurrentRow][liCurrentCol + 1].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(Vector4(rw::math::vpu::GetVecFloat_One()));
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow + 1][liCurrentCol].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow + 1][liCurrentCol].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow + 1][liCurrentCol].GetX(), mv2VertexTex[liCurrentRow + 1][liCurrentCol].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(Vector4(rw::math::vpu::GetVecFloat_One()));
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;

        ++liCurrentShard;

        lfShardLifetime = CalculateBoostShardLifetime(liCurrentShard, lfTimeNow);
        if (lfShardLifetime >= 0.0f && lfShardLifetime <= 1.0f)
        {
            lfOffsetX = mav2ChunkLossShardVelocities[liCurrentShard].GetX() * lfShardLifetime;
            lfOffsetY = (mav2ChunkLossShardVelocities[liCurrentShard].GetY() - lfShardLifetime * KF_CHUNK_LOSS_GRAVITY) * lfShardLifetime;
        }
        else
        {
            lfOffsetX = 0.0f;
            lfOffsetY = 0.0f;
        }
        luShardAlpha = CalculateBoostShardAlpha(lfShardLifetime, lv4BaseColour.GetW());

        {
            rw::math::fpu::Vector3Template<f32> lv3ShardCentre(mv2VertexPos[liCurrentRow][liCurrentCol].GetX() + (lfShardWidth + lfShardWidth) * KF_CHUNK_LOSS_SHARD_CENTRE_OFFSET,
                                                               mv2VertexPos[liCurrentRow][liCurrentCol].GetY() + (lfShardHeight + lfShardHeight) * KF_CHUNK_LOSS_SHARD_CENTRE_OFFSET, 0.0f);
            lm44ShardTransform = rw::math::fpu::Matrix44AffineFromTranslation(-1.0f * lv3ShardCentre);
            rw::math::fpu::Quaternion lqShardRotation = rw::math::fpu::QuaternionFromAxisRotationAngle(
                rw::math::fpu::Vector3Template<f32>(0.0f, 0.0f, 1.0f), mafChunkLossShardRotations[liCurrentShard] * lfShardLifetime);
            rw::math::fpu::Vector3Template<f32> lv3ShardReposition(lv3ShardCentre.GetX() + lfOffsetX, lv3ShardCentre.GetY() + lfOffsetY, 0.0f);
            rw::math::fpu::Matrix44Affine lm44ShardRotRepos =
                rw::math::fpu::Matrix44AffineFromQuaternionTranslation(lqShardRotation, lv3ShardReposition);
            lm44ShardTransform = lm44ShardTransform * lm44ShardRotRepos;
        }

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow + 1][liCurrentCol].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow + 1][liCurrentCol].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow + 1][liCurrentCol].GetX(), mv2VertexTex[liCurrentRow + 1][liCurrentCol].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(lv4BaseColour);
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow + 1][liCurrentCol + 1].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow + 1][liCurrentCol + 1].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow + 1][liCurrentCol + 1].GetX(), mv2VertexTex[liCurrentRow + 1][liCurrentCol + 1].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(Vector4(rw::math::vpu::GetVecFloat_One()));
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;

        lv4VertexPosition.Set(mv2VertexPos[liCurrentRow][liCurrentCol + 1].GetX() + lfChunkPerturbationX,
                              mv2VertexPos[liCurrentRow][liCurrentCol + 1].GetY() + lfChunkPerturbationY, 0.0f, 1.0f);
        lv4VertexPosition = lv4VertexPosition * lm44ShardTransform;
        lVertexList[liCurrentVertex].mv2Pos.Set(lv4VertexPosition.X(), lv4VertexPosition.Y());
        lVertexList[liCurrentVertex].mv2Tex0UV.Set(mv2VertexTex[liCurrentRow][liCurrentCol + 1].GetX(), mv2VertexTex[liCurrentRow][liCurrentCol + 1].GetY());
        lVertexList[liCurrentVertex].mv4Colour = CgsGui::ParticleSystem2d::GetRGBA(Vector4(rw::math::vpu::GetVecFloat_One()));
        lVertexList[liCurrentVertex].mv4Colour.SetAlpha(luShardAlpha);
        ++liCurrentVertex;
    }

    mpImRenderers->mpIm2dRenderBuffer->SetState(mpBackgroundTextureState);
    mpImRenderers->mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);   // ARTIST 0x83010F20
    mpImRenderers->mpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());                 // ARTIST 0x83011090
    mpImRenderers->mpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(4), lVertexList, KI_CHUNK_LOSS_NUM_VERTS);
}

// Faithful port of X360 SetBackground @0x8245B040 (PS3 export: SetBackground(Im2dRenderBuffer*,
// Vector4 rect, float alpha, float timeNow)): re-derive the chained-boost multiplier (the X360
// inlines DetermineBoostBarMultiplier here -- the member it keys on is mfMaxBoost, `lfs +140`),
// then draw the tiled background. With a multiplier flame active the background rect gives up
// its rightmost 0.05 to the flame strip (and the tiling clip is the strip's own multiplier-mask
// push); without one the whole rect draws under the MASK texture stretched once. Ends with the
// balancing PopMask either way.
void BoostBarRenderer::SetBackground(Im2dCommandBuffer* lpIm2dRenderBuffer, Vector4 lv4BackgroundRect,
                                     f32 lfBaseAlpha, f32 lfTimeNow)
{
    using namespace rw::math::vpu;

    DetermineBoostBarMultiplier();

    ::Vector4 lv4NormalBackgroundRect = lv4BackgroundRect;   // cpp:2207
    if (meBoostBarStatus == E_STATUS_AGGRESSION_BOOST && meBoostBarMultiplier != E_MULTIPLIER_1X)
    {
        // The multiplier strip takes the last tile.
        lv4NormalBackgroundRect.SetZ(lv4BackgroundRect.GetZ() - KF_BACKGROUND_TILE_WIDTH);
    }
    else
    {
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMaskTextureState, lv4NormalBackgroundRect,
                            ::Vector4(GetVecFloat_Zero(), GetVecFloat_Zero(), GetVecFloat_One(), GetVecFloat_One()));
    }

    ::Vector4 lv4BarColour(GetVecFloat_One());   // cpp:2221
    lv4BarColour.SetW(lfBaseAlpha);
    RenderBillboardBar(lv4NormalBackgroundRect, KF_BACKGROUND_TILE_WIDTH, lv4BarColour, &mBillboardRenderer[0], lfTimeNow);

    if (meBoostBarStatus == E_STATUS_AGGRESSION_BOOST && meBoostBarMultiplier != E_MULTIPLIER_1X)
    {
        // cpp:2230 (DWARF Vector4<VectorAxisZ, VectorAxisY, VectorAxisZ, VectorAxisW>).
        ::Vector4 lv4MultiplierRect(lv4NormalBackgroundRect.GetZ(), lv4BackgroundRect.GetY(), lv4BackgroundRect.GetZ(), lv4BackgroundRect.GetW());

        ::Vector4 lv4UvPosition;   // cpp:2232
        if (meBoostBarMultiplier == E_MULTIPLIER_2X)
        {
            lv4UvPosition = KV4_MULTIPLIER_2X_MASK_UV;
        }
        else
        {
            lv4UvPosition = KV4_MULTIPLIER_3X_MASK_UV;
        }
        BrnGui::SetMaskRect(lpIm2dRenderBuffer, mpMultiplierTextureState, lv4MultiplierRect, lv4UvPosition);

        RenderBillboardBar(lv4MultiplierRect, KF_BACKGROUND_TILE_WIDTH, lv4BarColour, &mBillboardRenderer[0], lfTimeNow);

        ::Vector4 lv4Colour(GetVecFloat_Zero());   // cpp:2250
        lv4Colour.SetW(lv4BarColour.GetW());

        if (meBoostBarMultiplier == E_MULTIPLIER_2X)
        {
            lv4UvPosition = KV4_MULTIPLIER_2X_IMAGE_UV;
        }
        else
        {
            lv4UvPosition = KV4_MULTIPLIER_3X_IMAGE_UV;
        }
        RenderQuad(lv4MultiplierRect, lv4Colour, mpMultiplierTextureState,
                   CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, lv4UvPosition);   // ARTIST 0x83010F20
    }

    lpIm2dRenderBuffer->PopMask();
}

// ---------------------------------------------------------------------------------------------
// RenderComponent -- faithful port of X360 @0x82466638 (PS3 0x433C34, the shape/naming source;
// both builds inline nearly every callee, so the body below re-expresses the SAME sequence
// through the named methods). The per-frame draw orchestrator:
//   resource assert -> perfmon start -> buffer begin + cull-none rasterizer + the shared screen
//   transform -> the shaken bar rect -> the visibility fade gate -> background (SetBackground)
//   -> the chunk-gain flying bar -> the chunk-loss shatter -> program 3 + the gradient colour
//   pair -> the eased boost fill's fire (with the chained-boost transition / danger-inactive
//   dimming) -> the boosting flame billboard -> the grow fireball (slam gain) -> the earn-flame
//   flicker quad -> the multiplier flame window -> program 0 -> the danger end glow -> the
//   background end cap -> (debug screen) -> standard blend + end.
// ---------------------------------------------------------------------------------------------
void BoostBarRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    // :961 -- every texture state must exist before the first draw.
    CGS_ASSERT_STREAM_AT(mpWhiteTextureState != 0 && mpMaskTextureState != 0 &&
               mpBackgroundTextureState != 0 && mpBackgroundEndCapTextureState != 0 &&
               mpFireBodyTextureState != 0 && mpFireOverTextureState != 0 &&
               mpEndCapTextureState != 0 && mpEndGlowTextureState != 0 &&
               mpEarnFlameTextureState != 0 && mpBoostingFlameTextureState != 0 &&
               mpGrowFireballTextureState != 0 && mpMultiplierTextureState != 0 &&
               mpGlowTextureState != 0,
               "BoostBarRenderer: RenderComponent() called when resources not loaded", CGS_ARTIST_FILE, 961);

    if (miBoostBarPM >= 0)
        CgsDev::PerfMonCpu::StartMonitor(miBoostBarPM);

    CGS_ASSERT_AT(lpImRenderers != 0, "lpImRenderers", CGS_ARTIST_FILE, 972);                          // :967
    mpImRenderers = lpImRenderers;
    Im2dCommandBuffer* lpRenderBuffer = ResolveBoostBarBuffer(mpImRenderers);
    CGS_ASSERT_AT(lpRenderBuffer != 0, "NULL != lpIm2dRenderBuffer", CGS_ARTIST_FILE, 972);            // :972
    CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 975);                                // :975
    if (lpRenderBuffer == 0 || mpGuiCache == 0)
    {
        if (miBoostBarPM >= 0)
            CgsDev::PerfMonCpu::StopMonitor(miBoostBarPM);
        return;
    }

    const f32 lfTimeNow = mpGuiCache->GetTime();   // carries the :250 -FLT_MAX assert

    // The X360-only first-frame seed (absent from the PS3 build): an unset last-time backfills
    // one frame behind before the latch.
    if (mfLastTime == -FLT_MAX)
        mfLastTime = lfTimeNow - mpGuiCache->GetTimeStep();
    mfLastTime = lfTimeNow;

    lpRenderBuffer->BeginRendering();
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
    // The shared 2D screen transform the console stamps once for the whole bar stream
    // (Im2dTransform::mgAspectCorrected == the &unk_83011090 block; the PC fold is the
    // proportion -> logical-pixel scale).
    lpRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());

    // ---- the shaken bar rect ------------------------------------------------------------
    Vector4 lv4Rect = KV4_BOOSTBAR_RECT;

    // (a) boosting jitter: +-half the shake extents on both corners.
    if (mGuiEventBoostInfo.mbIsBoosting)
    {
        const f32 lfShakeX = mRandom.RandomFloat(KF_SHAKE_X * -0.5f, KF_SHAKE_X * 0.5f);
        const f32 lfShakeY = mRandom.RandomFloat(KF_SHAKE_Y * -0.5f, KF_SHAKE_Y * 0.5f);
        lv4Rect.GetX() += lfShakeX;  lv4Rect.GetZ() += lfShakeX;
        lv4Rect.GetY() += lfShakeY;  lv4Rect.GetW() += lfShakeY;
    }

    // (b) the chunk-gain impact: a damped 7 Hz X sine for 0.75s after the gain bar lands.
    const f32 lfChunkGainShakeElapsed = lfTimeNow - mfChunkGainShakeStartTime;
    if (lfChunkGainShakeElapsed < 0.75f)
    {
        const f32 lfSine = static_cast<f32>(std::sin(
            static_cast<double>(lfChunkGainShakeElapsed * 43.9823f)));   // 2*pi*7
        const f32 lfShift = (1.0f - lfChunkGainShakeElapsed / 0.75f) * -0.012f * lfSine;
        lv4Rect.GetX() += lfShift;  lv4Rect.GetZ() += lfShift;
    }

    // (c) the chunk-loss pre-shake: ramps in over the 0.25s before the shards tear off.
    if (lfTimeNow < mfChunkLossStartTime)
    {
        f32 lfRamp = (mfChunkLossStartTime - lfTimeNow) * 4.0f;
        if (lfRamp > 1.0f) lfRamp = 1.0f;
        lfRamp = 1.0f - lfRamp;
        const f32 lfShakeX = mRandom.RandomFloat(lfRamp * -KF_SHAKE_X, lfRamp * KF_SHAKE_X);
        const f32 lfShakeY = mRandom.RandomFloat(lfRamp * -KF_SHAKE_Y, lfRamp * KF_SHAKE_Y);
        lv4Rect.GetX() += lfShakeX;  lv4Rect.GetZ() += lfShakeX;
        lv4Rect.GetY() += lfShakeY;  lv4Rect.GetW() += lfShakeY;
    }

    // ---- the visibility fade gate -------------------------------------------------------
    if (mVisibilityInterpolator.IsFinished(lfTimeNow))
    {
        if (meVisibilityFadeState == E_VISIBILITY_FADING_IN)
            meVisibilityFadeState = E_VISIBILITY_FULL;
        else if (meVisibilityFadeState == E_VISIBILITY_FADING_OUT)
            meVisibilityFadeState = E_VISIBILITY_NONE;
        mVisibilityInterpolator.Invalidate();
    }

    f32  lfBaseAlpha  = 1.0f;
    bool lbRenderBody = true;
    switch (meVisibilityFadeState)
    {
    case E_VISIBILITY_NONE:
        CGS_ASSERT_STREAM_AT(!mGuiEventBoostInfo.mbAllowedToBoost,
    "Visibility is none but we are allowed to boost", CGS_ARTIST_FILE, 1073);
        lbRenderBody = false;
        break;

    case E_VISIBILITY_FADING_OUT:
    case E_VISIBILITY_FADING_IN:
        CGS_ASSERT_STREAM_AT((meVisibilityFadeState == E_VISIBILITY_FADING_IN && mGuiEventBoostInfo.mbAllowedToBoost) || (meVisibilityFadeState == E_VISIBILITY_FADING_OUT && !mGuiEventBoostInfo.mbAllowedToBoost),
    "Visibility is fading in the wrong direction for what we expect", CGS_ARTIST_FILE, 1065);
        lfBaseAlpha = mVisibilityInterpolator.GetCurrentValue(lfTimeNow);
        if (!(lfBaseAlpha > 0.0f))
            lbRenderBody = false;
        break;

    case E_VISIBILITY_FULL:
        CGS_ASSERT_AT(mGuiEventBoostInfo.mbAllowedToBoost,
            "Visibility is full but we are not allowed to boost", CGS_ARTIST_FILE, 1080);
        break;

    default:
        {
            CGS_FAIL_STREAM_AT("Unexpected visibility state in boost bar render cpt ( " << static_cast<s32>(meVisibilityFadeState) << " ) \n", CGS_ARTIST_FILE, 1087);
        }
        break;
    }

    if (lbRenderBody)
    {
        // ---- base colour (the aggression bar runs at 0.75 alpha) ------------------------
        Vector4 lv4Colour( 1.0f, 1.0f, 1.0f, lfBaseAlpha );
        if (meBoostBarStatus == E_STATUS_AGGRESSION_BOOST)
            lv4Colour.GetW() *= KF_AGRESSION_BOOST_TRANSPARENCY;

        // ---- background ------------------------------------------------------------------
        // While a chunk gain is flying in, the background holds the PRE-GAIN max.
        const f32 lfMaxBoost = mChunkGainInterpolator.IsActive(lfTimeNow)
                             ? mfChunkGainPreviousMaxBoost
                             : mGuiEventBoostInfo.mfMaxBoost;
        const f32 lfBarWidth = lv4Rect.GetZ().GetFloat() - lv4Rect.GetX().GetFloat();

        Vector4 lv4BackgroundRect = lv4Rect;
        lv4BackgroundRect.SetZ(lv4Rect.GetX().GetFloat() + 0.0099999998f * lfBarWidth * lfMaxBoost);
        SetBackground(lpRenderBuffer, lv4BackgroundRect, lfBaseAlpha, lfTimeNow);

        const f32 lfBarHeight  = lv4Rect.GetW().GetFloat() - lv4Rect.GetY().GetFloat();
        const f32 lfBarCentreY = (lv4Rect.GetW().GetFloat() + lv4Rect.GetY().GetFloat()) * 0.5f;

        // ---- the chunk-gain flying bar ---------------------------------------------------
        if (mChunkGainInterpolator.IsActive(lfTimeNow))
        {
            const f32 lfChunkWidth = 0.0099999998f * lfBarWidth * mfChunkGainPreviousMaxBoost;
            const f32 lfChunkX     = 1.0f + (lv4BackgroundRect.GetZ().GetFloat() - 1.0f) *
                                     mChunkGainInterpolator.GetCurrentValue(lfTimeNow);
            const Vector4 lv4ChunkRect(
                lfChunkX, lv4Rect.GetY().GetFloat(),
                lfChunkX + lfChunkWidth, lv4Rect.GetW().GetFloat());
            RenderBillboardBar(lv4ChunkRect, KF_BACKGROUND_TILE_WIDTH, lv4Colour,
                               &mBillboardRenderer[0], lfTimeNow);
        }
        if (mChunkGainInterpolator.IsFinished(lfTimeNow))
        {
            mfChunkGainShakeStartTime = lfTimeNow;
            mChunkGainInterpolator.Invalidate();
        }

        // ---- the chunk-loss shatter ------------------------------------------------------
        if (lfTimeNow < mfChunkLossEndTime)
        {
            const rw::math::fpu::Vector4Template<f32> lv4ShatterRect(
                lv4BackgroundRect.GetZ().GetFloat(),
                lv4Rect.GetY().GetFloat(),
                lv4BackgroundRect.GetZ().GetFloat() + 0.0099999998f * lfBarWidth *
                    (mfChunkLossPreviousMaxBoost - mGuiEventBoostInfo.mfMaxBoost),
                lv4Rect.GetW().GetFloat());
            RenderShatteredBar(lv4ShatterRect, lfTimeNow, lv4Colour);
        }

        // ---- program 3 + the gradient colour pair ----------------------------------------
        lpRenderBuffer->SetProgram(3);
        {
            const s32 liType = static_cast<s32>(meCurrentBoostType);
            const rw::math::vpu::Vector4 lv4Outer(
                mav3BoostOuterColours[liType].GetX().GetFloat(), mav3BoostOuterColours[liType].GetY().GetFloat(),
                mav3BoostOuterColours[liType].GetZ().GetFloat(), 0.0f);
            const rw::math::vpu::Vector4 lv4Inner(
                mav3BoostInnerColours[liType].GetX().GetFloat(), mav3BoostInnerColours[liType].GetY().GetFloat(),
                mav3BoostInnerColours[liType].GetZ().GetFloat(), 0.0f);
            lpRenderBuffer->PushBoostBarColours(lv4Outer, lv4Inner);
        }

        // ---- the eased boost fill --------------------------------------------------------
        const f32 lfBoostProp = mBoostAmountInterpolator.GetCurrentValue(lfTimeNow);
        Vector4 lv4BoostRect = lv4Rect;
        lv4BoostRect.SetZ(lv4Rect.GetX().GetFloat() + 0.0099999998f * lfBarWidth * lfBoostProp);

        // The boost-flame ramp: +6/s while boosting, -1/s otherwise, clamped 0..1
        // (the console's Update / set-rate / Update triplet == SetDelta + read).
        mBoostFlameInterpolator.SetDelta(mGuiEventBoostInfo.mbIsBoosting ? 6.0f : -1.0f,
                                         lfTimeNow);
        mfIsBoostingProp = mBoostFlameInterpolator.GetCurrentValue(lfTimeNow);

        const f32 lfFlameSizeX = KF_BOOSTING_FLAME_X_SCALE;
        const f32 lfFlameSizeY = KF_BOOSTING_FLAME_Y_SCALE * lfBarHeight +
                                 KF_BOOSTING_FLAME_Y_OFFSET;

        // ---- the boosting flame billboard ------------------------------------------------
        if (mfIsBoostingProp > 0.0f)
        {
            maBillboards.Clear();

            f32 lfFlameAlpha = mfIsBoostingProp * 2.0f - 0.5f;
            if (lfFlameAlpha < 0.0f) lfFlameAlpha = 0.0f;
            if (lfFlameAlpha > 1.0f) lfFlameAlpha = 1.0f;

            CgsGui::BillboardInfo lInfo;
            lInfo.mv2Pos.mV.v[2] = lInfo.mv2Pos.mV.v[3] = 0.0f;
            lInfo.mv2Size.mV.v[2] = lInfo.mv2Size.mV.v[3] = 0.0f;
            lInfo.mv2Pos.mV.v[0]     = lv4BoostRect.GetZ().GetFloat() - KF_BOOSTING_FLAME_X_SCALE +
                               0.5f * mfIsBoostingProp * KF_BOOSTING_FLAME_X_SCALE +
                               KF_BOOSTING_FLAME_X_OFFSET;
            lInfo.mv2Pos.mV.v[1]     = lfBarCentreY + KF_BOOSTING_FLAME_Y_OFFSET;
            lInfo.mfRotation = 0.0f;
            lInfo.mv2Size.mV.v[0]    = mfIsBoostingProp * lfFlameSizeX;
            lInfo.mv2Size.mV.v[1]    = mfIsBoostingProp * lfFlameSizeY;
            Vector4 lv4FlameColour = lv4Colour;
            lv4FlameColour.GetW() *= lfFlameAlpha;
            lInfo.mcDiffuse.m_rgba      = PackBillboardDiffuse(lv4FlameColour);
            lInfo.miTextureFrame = static_cast<s32>(lfTimeNow * 30.0f);
            maBillboards.Append(lInfo);

            CGS_ASSERT_AT(mpWhiteTextureState != 0, "mpWhiteTextureState", CGS_ARTIST_FILE, 1220);   // :1220
            const Vector4 lv4FlameMaskRect( lv4BoostRect.GetX().GetFloat(), 0.0f, 1.0f, 1.0f );
            const Vector4 lv4FullUVs( 0.0f, 0.0f, 1.0f, 1.0f );
            BrnGui::SetMaskRect(lpRenderBuffer, mpWhiteTextureState,
                                lv4FlameMaskRect, lv4FullUVs);
            mBillboardRenderer[4].Render(lpRenderBuffer, &maBillboards.GetItem(0u),
                                         static_cast<s32>(maBillboards.GetLength()));
            lpRenderBuffer->PopMask();
        }

        // ---- the fire (chained-boost transition / danger-inactive dimming) ---------------
        const Vector4 lv4FullUVs( 0.0f, 0.0f, 1.0f, 1.0f );
        if (mChainedBoostInterpolator.IsValid())
        {
            if (mChainedBoostInterpolator.IsActive(lfTimeNow))
            {
                // The chained-boost earn transition: dimmed red fire + glow under the
                // chained-inactive tiling mask, then the real fire sweeping in behind the
                // travelling mask edge.
                const f32 lfChained = mChainedBoostInterpolator.GetCurrentValue(lfTimeNow);
                const f32 lfChainX  = lv4BoostRect.GetX().GetFloat() +
                                      (lv4BoostRect.GetZ().GetFloat() - lv4BoostRect.GetX().GetFloat()) * lfChained;

                SetChainedInactiveMask(lpRenderBuffer, lv4BackgroundRect);
                Vector4 lv4FireColour( 1.0f, lv4Colour.GetY().GetFloat() * 0.4f, lv4Colour.GetZ().GetFloat() * 0.4f, 1.0f );
                RenderFire(lv4BoostRect, lv4FireColour, lfTimeNow);
                Vector4 lv4GlowColour = KV4_GLOW_COLOUR;
                lv4GlowColour.SetW(lfBaseAlpha);
                RenderQuad(lv4BoostRect, lv4GlowColour, mpGlowTextureState,
                           CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive, lv4FullUVs);
                lpRenderBuffer->PopMask();

                // The function-local static the console keeps at RenderComponent::
                // sfTransitionMaskXoffset -- a plain zero-initialised POD nothing writes.
                static const f32 sfTransitionMaskXoffset = 0.0f;
                const f32 lfMaskX = lfChainX + sfTransitionMaskXoffset;
                const Vector4 lv4TransitionMaskRect(
                    (lfMaskX - KF_FIRE_MASK_WIDTH).GetFloat(), 0.0f, lfMaskX, 1.0f);
                BrnGui::SetMaskRect(lpRenderBuffer, mpMaskTextureState,
                                    lv4TransitionMaskRect, lv4FullUVs);
                RenderFire(lv4BoostRect, lv4Colour, lfTimeNow);
                lpRenderBuffer->PopMask();
            }
            else
            {
                RenderFire(lv4BoostRect, lv4Colour, lfTimeNow);
            }
        }
        else
        {
            const bool lbDangerInactive = (meBoostBarStatus == E_STATUS_DANGER_BOOST_INACTIVE);
            if (lbDangerInactive)
            {
                SetChainedInactiveMask(lpRenderBuffer, lv4BackgroundRect);
                // Dim IN PLACE -- the later fireball/multiplier draws see the dimmed colour,
                // exactly as the console's register reuse does.
                lv4Colour.GetY() *= 0.4f;
                lv4Colour.GetZ() *= 0.4f;
                lv4Colour.SetX(1.0f);
                lv4Colour.SetW(1.0f);
            }
            RenderFire(lv4BoostRect, lv4Colour, lfTimeNow);
            if (lbDangerInactive)
                lpRenderBuffer->PopMask();

            if (mfIsBoostingProp > 0.0f)
            {
                const f32 lfGlow = KF_BOOSTING_GLOW_INTENSITY * mfIsBoostingProp;
                const Vector4 lv4GlowColour( lfGlow, lfGlow, lfGlow, lfBaseAlpha );
                RenderQuad(lv4BoostRect, lv4GlowColour, mpGlowTextureState,
                           CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive, lv4FullUVs);
            }
        }

        // ---- the grow fireball (slam gain) -----------------------------------------------
        const f32 lfSlamGainElapsed = lfTimeNow - mfSlamGainStartTime;
        if (lfSlamGainElapsed <
            static_cast<f32>(mBillboardRenderer[5].GetNumFrames()) * (1.0f / 60.0f))
        {
            maBillboards.Clear();

            const f32 lfTargetX = lv4BoostRect.GetZ().GetFloat() - 0.5f * KF_GROW_FIREBALL_X_SIZE +
                                  KF_GROW_FIREBALL_X_OFFSET;
            const f32 lfX = lv4BoostRect.GetX().GetFloat() + (lfTargetX - lv4BoostRect.GetX().GetFloat()) *
                            mBoostGainInterpolator.GetCurrentValue(lfTimeNow);

            CgsGui::BillboardInfo lInfo;
            lInfo.mv2Pos.mV.v[2] = lInfo.mv2Pos.mV.v[3] = 0.0f;
            lInfo.mv2Size.mV.v[2] = lInfo.mv2Size.mV.v[3] = 0.0f;
            lInfo.mv2Pos.mV.v[0]         = lfX;
            lInfo.mv2Pos.mV.v[1]         = lfBarCentreY;
            lInfo.mfRotation     = 0.0f;
            lInfo.mv2Size.mV.v[0]        = KF_GROW_FIREBALL_X_SIZE;
            lInfo.mv2Size.mV.v[1]        = KF_GROW_FIREBALL_Y_SCALE * lfBarHeight;
            lInfo.mcDiffuse.m_rgba      = PackBillboardDiffuse(lv4Colour);
            lInfo.miTextureFrame = static_cast<s32>(lfSlamGainElapsed * 60.0f);
            maBillboards.Append(lInfo);

            const Vector4 lv4FireballMaskRect( lv4Rect.GetX().GetFloat(), 0.0f, 1.0f, 1.0f );
            BrnGui::SetMaskRect(lpRenderBuffer, mpWhiteTextureState,
                                lv4FireballMaskRect, lv4FullUVs);
            mBillboardRenderer[5].Render(lpRenderBuffer, &maBillboards.GetItem(0u),
                                         static_cast<s32>(maBillboards.GetLength()));
            lpRenderBuffer->PopMask();
        }

        // ---- the earn-flame flicker quad -------------------------------------------------
        {
            f32 lfElapsed = lfTimeNow - mfIsEarningBoostStartTime;
            if (lfElapsed > 0.5f)
                lfElapsed = 1.0f - lfElapsed;
            f32 lfEarnFlameProp = lfElapsed * 4.0f;
            if (lfEarnFlameProp < 0.0f) lfEarnFlameProp = 0.0f;
            if (lfEarnFlameProp > 1.0f) lfEarnFlameProp = 1.0f;

            if (lfEarnFlameProp > 0.0f &&
                meBoostBarStatus != E_STATUS_DANGER_BOOST_INACTIVE &&
                meBoostBarStatus != E_STATUS_DANGER_BOOST_ACTIVE)
            {
                const f32 lfHalfHeight = 0.5f * lfBarHeight * KF_EARN_FLAME_Y_SCALE;
                const f32 lfX0 = lv4Rect.GetX().GetFloat() + KF_EARN_FLAME_X_OFFSET;
                const f32 lfX1 = lfX0 + KF_EARN_FLAME_WIDTH;
                const f32 lfY0 = lfBarCentreY - lfHalfHeight;
                const f32 lfY1 = lfBarCentreY + lfHalfHeight;

                Vector4 lv4EarnColour( 1.0f, 1.0f, 1.0f, lfBaseAlpha * lfEarnFlameProp );
                if (mRandom.RandomFloat() > 0.80000001f)
                    lv4EarnColour.GetW() *= KF_EARN_FLAME_FLICKER_PROP;
                const u32 luColour = PackBoostColour(lv4EarnColour);

                CgsGraphics::Basic2dColouredTexturedVertex laVerts[4];
                const f32 lafX[4] = { lfX0, lfX0, lfX1, lfX1 };
                const f32 lafY[4] = { lfY0, lfY1, lfY0, lfY1 };
                const f32 lafU[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
                const f32 lafV[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
                for (s32 liVert = 0; liVert < 4; ++liVert)
                {
                    laVerts[liVert].mv2Pos.x    = lafX[liVert];
                    laVerts[liVert].mv2Pos.y    = lafY[liVert];
                    laVerts[liVert].mv2Tex0UV.x = lafU[liVert];
                    laVerts[liVert].mv2Tex0UV.y = lafV[liVert];
                    *reinterpret_cast<u32*>(&laVerts[liVert].mv4Colour) = luColour;
                }
                lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive);
                lpRenderBuffer->SetState(mpEarnFlameTextureState);
                lpRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6),
                                       laVerts, 4);
            }
        }

        // ---- the multiplier flame window -------------------------------------------------
        if (meBoostBarStatus == E_STATUS_AGGRESSION_BOOST &&
            meBoostBarMultiplier != E_MULTIPLIER_1X)
        {
            const Vector4& lrv4UV = (meBoostBarMultiplier == E_MULTIPLIER_2X)
                                  ? KV4_MULTIPLIER_2X_IMAGE_UV
                                  : KV4_MULTIPLIER_3X_IMAGE_UV;
            const Vector4 lv4MultiplierRect( lv4BackgroundRect.GetZ().GetFloat() - KF_BACKGROUND_TILE_WIDTH, lv4BackgroundRect.GetY().GetFloat(),
                  lv4BackgroundRect.GetZ().GetFloat(), lv4BackgroundRect.GetW().GetFloat() );
            BrnGui::SetMaskRect(lpRenderBuffer, mpMultiplierTextureState,
                                lv4MultiplierRect, lrv4UV);
            const Vector4 lv4MultiplierFireColour( lv4Colour.GetX().GetFloat() * 0.4f, lv4Colour.GetY().GetFloat() * 0.4f,
                  lv4Colour.GetZ().GetFloat() * 0.4f, lv4Colour.GetW().GetFloat() * 0.4f );
            RenderFire(lv4MultiplierRect, lv4MultiplierFireColour, lfTimeNow);
            lpRenderBuffer->PopMask();
        }

        lpRenderBuffer->SetProgram(0);

        // ---- the danger end glow ---------------------------------------------------------
        if (meBoostBarStatus == E_STATUS_DANGER_BOOST_INACTIVE)
        {
            SetChainedInactiveMask(lpRenderBuffer, lv4BackgroundRect);
            // The X-mirrored glow rect (x0 > x1 flips the sample) is the console's own build.
            const Vector4 lv4EndGlowRect( lv4BoostRect.GetZ().GetFloat(), lv4BoostRect.GetY().GetFloat(),
                  (lv4BoostRect.GetZ().GetFloat() - KF_DANGER_END_GLOW_WIDTH).GetFloat(), lv4BoostRect.GetW().GetFloat() );
            const Vector4 lv4EndGlowColour( 1.0f, 1.0f, 1.0f, mGuiEventBoostInfo.mfBoostAmount / lfMaxBoost );
            RenderQuad(lv4EndGlowRect, lv4EndGlowColour, mpEndGlowTextureState,
                       CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive, lv4FullUVs);
            lpRenderBuffer->PopMask();
        }

        // ---- the background end cap ------------------------------------------------------
        {
            const f32 lfHalfHeight = 0.5f * KF_BACKGROUND_ENDCAP_YSCALE * lfBarHeight;
            const Vector4 lv4CapRect( (lv4Rect.GetX().GetFloat() + KF_BACKGROUND_ENDCAP_XOFFSET).GetFloat(),
                  lfBarCentreY - lfHalfHeight,
                  (lv4Rect.GetX().GetFloat() + KF_BACKGROUND_ENDCAP_XOFFSET + KF_BACKGROUND_ENDCAP_WIDTH).GetFloat(),
                  lfBarCentreY + lfHalfHeight );
            const Vector4 lv4CapColour( 1.0f, 1.0f, 1.0f, lfBaseAlpha );
            RenderQuad(lv4CapRect, lv4CapColour, mpBackgroundEndCapTextureState,
                       CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard, lv4FullUVs);
        }
    }

    // ---- epilogue -----------------------------------------------------------------------
    if (mbShowDebugScreen)
        ShowDebugScreen();
    lpRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpRenderBuffer->EndRendering();

    if (miBoostBarPM >= 0)
        CgsDev::PerfMonCpu::StopMonitor(miBoostBarPM);
}
}

#undef CGS_ARTIST_FILE_BRNBOOSTBARRENDERER_H
