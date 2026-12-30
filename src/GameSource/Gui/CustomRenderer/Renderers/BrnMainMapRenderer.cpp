// ============================================================================
// BrnMainMapRenderer.cpp -- BrnGui::MainMapRenderer, THE MAP WORLD.
//
// Manager slot 2 (E_MAINMAP): the component that actually draws the Paradise City map
// surface inside the CrashNav / pre-race map chrome. Everything upstream of it was already
// live before this wave -- MainMapComponent::Update publishes GuiEventRenderMainMap (id
// 223) every frame with a one-entry active-texture set (the low-res backdrop built from
// GuiCache resource 199) -- and the event was dropped because this class did not exist
// beyond its compiler-generated constructor.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (Jan-2008). Addresses on each body.
//
// ---------------------------------------------------------------------------
// THE DRAW TARGET
// ---------------------------------------------------------------------------
// The console reaches the buffer as `*lpRendererSet` (the AptIm2dRenderBuffer) and then
// `+ 4` (that object's mCommandBuffer), and it passes BOTH spellings around: r27 to
// Im2dRenderBuffer::SetTransform / PopMask / SetMaskRect, and r27+4 to the
// <Basic2dColouredTexturedVertex> state setters and the vertex submit. On this host both
// collapse to the one named member -- exactly as BrnCrashNavIconRenderer_wK_01.cpp's
// ResolveCrashNavBuffer and BrnBoostBarRenderer.cpp's ResolveBoostBarBuffer already do.
// Nothing here applies an X360 byte offset to a host object.
//
// SEMANTIC-LEVEL SIMD: RenderComponent's corner transform is hand-vectorised VMX128 on the
// console (lvx128 / vperm / vrlimi128 / vmulfp128 / vmaddfp128 / vsldoi -- it transforms
// the tile's world (left,top) and (right,bottom) in one pair of 3x3 applies and packs the
// two results into ONE vector whose lanes the four vertices then read as
// {x0,y0,x1,y1}). That has no portable PC equivalent and is reconstructed at the semantic
// level through the named MapTransform helpers, the policy rw/math/vpu/types.h states and
// BrnMapUtils.cpp / BrnSatNavRenderer.cpp / BrnCrashNavIconRenderer_wK_01.cpp follow.
//
// ASSERTS are lowered to CGS_ASSERT with the recovered expression; the console's own
// BrnMainMapRenderer.cpp line number rides in a trailing comment (CGS_ASSERT stamps
// __FILE__/__LINE__ of THIS file).
// ============================================================================

#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"   // rw::math::vpu::Min<float> / Max<float> (the fsel clamp, UpdateAlphaForFadeState)
#include "GameSource/Gui/CustomRenderer/Renderers/BrnMainMapRenderer.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/texturestate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/texture2d.h"   // renderengine::Texture2D (RecvEvent's lpTexture, DWARF cpp:304 / :322)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/CustomRenderer/Renderers/BrnMainMapRenderer.cpp"
#include "GameSource/Gui/BrnCustomRendererManager.h"        // BrnGui::UnsetMaskRect
#include "GameSource/Gui/BrnGuiCache.h"                     // BrnGui::GuiCache (GetTime)
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"           // BrnGui::MapTransform
#include "GameSource/Gui/SatNav/BrnMapManager.h"            // MapManager::sActiveTextures / SatNavTile::sTexture
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // CgsGui::GuiEventLoadNotification
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptRenderHandler.h"  // CgsGui::AptIm2dRenderBuffer
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h" // the shared GUI states + screen transform
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h" // CgsDev::Log::gpDebugPrint (the [map-world] diags)

namespace BrnGui
{

// ---------------------------------------------------------------------------
// ⚠️ PRE-EXISTING ODR FORK -- why SetMaskRect is DECLARED here instead of included.
// Its declaration's home is GameSource/Gui/BrnCustomRendererManager.h, but that header
// now embeds THIS class by value, so including it from this TU would need the manager's
// complete type while BrnMainMapRenderer.h's own include guard is still open. A FUNCTION
// declaration is not a type fork: the signature below is copied verbatim from
// BrnCustomRendererManager.h:218 and links against the one body in BrnCustomRenderer.cpp
// (X360 @0x82450BE0 -- the POINTER overload, which is the one @0x82460130 calls; the same
// call BrnCrashNavIconRenderer_wK_01.cpp reaches through its own local declaration).
// ---------------------------------------------------------------------------
void SetMaskRect(CgsGraphics::Im2dRenderBuffer* lpIm2dRenderBuffer,
                 const renderengine::TextureState* lpTextureState,
                 const rw::math::vpu::Vector4& lrv4Rect,
                 const rw::math::vpu::Vector4& lrv4MaskUVs);

const u8 MainMapRenderer::KU8_INACTIVE_ALPHA = 128;   // 0x82054E80

// DWARF BrnMainMapRenderer.h:128 (class static; KF_PULSE_EVERY at :127 is a float32_t constant). ARTIST's initialiser
// 0x82C512F8 stores {1.0 (0x82001C98), 0.5 (0x82001DA0), 0.5, 0} into 0x82FB35B0; nothing in the image reads it.
const Vector3 MainMapRenderer::KV_PULSE_COLOUR(1.0f, 0.5f, 0.5f);

namespace
{
    // Event-type ids RecvEvent @0x82449E98 drains (its three switch arms): KI_EVENT_LOAD_NOTIFICATION (14),
    // KI_EVENT_GUI_CACHE (64, latch the GuiCache pointer) and KI_EVENT_RENDER_MAIN_MAP (223), from BrnGuiProvisionalConstants.h.

    // The request type the case-14 arm accepts (`lwz r11,8(r22); cmpwi 0xB`) and the two
    // load-request ids it dispatches on (`lwz r11,0xC(r22)`; 0xCA / 0xCB). The same two ids
    // BrnCrashNavIconRenderer.cpp names -- 203 MainMapBackgroundMask, 202 PreRaceBackgroundMask
    // -- which is also what REQUESTS them: CrashNavIconRenderer's Prepare is the only
    // EnsureResourcesAreLoaded call site for the pair, so slot 3 going live is what makes
    // these notifications happen at all.
    const s32 KI_REQUESTTYPE_TEXTURE          = 11;
    const u32 KU_LOADID_BACKGROUND_MASK       = 203u;   // 0xCB
    const u32 KU_LOADID_PRERACE_MASK          = 202u;   // 0xCA
}
}

namespace BrnGui
{

// ---------------------------------------------------------------------------
// @0x827DF3E8 -- the C++ constructor. Compiler-generated on the console: it installs the
// class vtable (off_820CF868), zero-fills the SIX five-dword renderengine Resource
// descriptors at guest +0x48/+0x60/+0x78/+0x90/+0xA8/+0xC0 (each written as five stores
// with the compiler's duplicate-first-write unroll artifact; the "gap" dword after each
// 24-byte stride is the state POINTER that follows it, which Construct() seeds instead),
// then runs the four embedded ParticleSystem2d constructors in a count-down loop
// (r30 = 3..0, base +0xF0, stride 0x21A0).
//
// On the host the vtable and the four particle-system sub-object constructions are emitted
// by the compiler, so the body only has to reproduce the POD zero-seeds.
// ---------------------------------------------------------------------------
// MainMapRenderer::MainMapRenderer is implicit: DWARF BrnMainMapRenderer.h:52 lists no declaration line.

// ---------------------------------------------------------------------------
// @0x82446238 -- Construct. Chains the base, parks the stage machine (release starts DONE
// -- nothing to release yet, the same seed BrnCrashNavIconRenderer.cpp:215 documents),
// then clears the bindings, the fade state and the pulse bookkeeping.
//
// STORE-FOR-STORE, in the console's order:
//   *(a1+12)=1 *(a1+8)=0 *(a1+48)=0 *(a1+68)=0 *(a1+92)=0 *(a1+140)=0 *(a1+164)=0
//   *(a1+188)=0 *(a1+212)=0 *(a1+64)=0 *(a1+34672..34684)=0 *(a1+220)=0.0f
//   *(a1+34688)=0 *(a1+224)=0.0f *(a1+216)=0 *(a1+228)=0
// ⚠️ +0x74 (mpPreRaceMaskTextureState) is DELIBERATELY ABSENT: the guest does not re-store
// it here. Its slot was already cleared by the ctor's descriptor run, so this is a guest
// omission that is harmless, not a transcription gap -- do not "fix" it by adding a store.
// ---------------------------------------------------------------------------
void MainMapRenderer::Construct()
{
    CgsGui::CustomRenderComponentInterface::Construct();

    // Statement order follows the reference line table (cpp:63 / :64 / :68-:74 / :84-:90).
    mePrepareStage = E_PREPARESTAGE_START;   // stw r11(0), 8
    meReleaseStage = E_RELEASESTAGE_DONE;    // stw r9(1), 0xC

    // `stw r11, 0x30` -- the one word of the 48-byte mRenderMainMapEvent the console seeds.
    // guest +0x30 == the record's +0x20 == mpActiveTextures, which is the first thing
    // RenderComponent's four-way guard tests. The rest is overwritten wholesale by the
    // first event 223.
    mRenderMainMapEvent.mpActiveTextures = 0;

    mpHeapAllocator              = 0;   // stw r11, 0x44
    mpBackgroundMaskTextureState = 0;   // stw r11, 0x5C
    mpMapTileBlendState          = 0;   // stw r11, 0x8C
    mpRouteSegmentTextureState   = 0;   // stw r11, 0xA4
    mpRouteSegmentBlendState     = 0;   // stw r11, 0xBC
    mpPulseTextureState          = 0;   // stw r11, 0xD4
    mpGuiCache                   = 0;   // stw r11, 0x40

    // DWARF BrnMainMapRenderer.cpp:78 names the loop index `i`.
    for (s32 i = 0; i < KI_MAX_PULSES; ++i)
        mfLastProp[i] = 0.0f;           // stw r11, 0(r10)..0xC(r10)  (r10 == this+0x8770)

    mbDrawRoute     = false;            // stbx r11, r31, r9(0x8780)
    meFadeState     = E_FADESTATE_NONE; // stw r11, 0xD8
    mfFadeStartTime = 0.0f;             // stfs f0(flt_82001CC0 == 0.0f), 0xDC
    mfFadeDuration  = 0.0f;             // stfs f0, 0xE0
    mu8Alpha        = 0;                // stb r11, 0xE4
}

// ---------------------------------------------------------------------------
// @0x824462D0 -- Prepare. A two-state machine with NO resource-loading stage: the masks
// arrive later, through RecvEvent's load notifications. The START arm latches the heap
// allocator and falls straight through into DONE, so the component reports prepared on its
// very first pump.
//
// The console's START arm stores, in this order: meReleaseStage = 1, mpHeapAllocator = r5,
// mePrepareStage = 0 -- then the shared tail stores mePrepareStage = 1 and returns true.
// The `mePrepareStage = START` immediately before the tail's `= DONE` is the guest's own
// redundant store (the same shape CustomRendererManager::Prepare @0x82444140 has); it is
// transcribed rather than folded away.
// ---------------------------------------------------------------------------
bool MainMapRenderer::Prepare(CgsGui::GuiEventQueueSmall* lpEventQueue,
                              rw::IResourceAllocator* lpHeapAllocator,
                              rw::IResourceAllocator* lpTextureAllocator)
{
    (void)lpEventQueue;        // r4 -- the console never latches the output queue here
    (void)lpTextureAllocator;  // r6 -- nor the texture allocator

    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        meReleaseStage  = E_RELEASESTAGE_DONE;
        mpHeapAllocator = lpHeapAllocator;      // stw r5, 0x44
        mePrepareStage  = E_PREPARESTAGE_START;
        break;

    case E_PREPARESTAGE_DONE:
        break;

    default:
        // The console streams " unknown prepare stage in MainMapRenderer " through
        // StrStream/gpcMessageBuffer (console line 130).
        // Conditional streamed form (ARTIST 0x824462D0 calls the stream constructor out of line; the bare block inlines it).
        CGS_ASSERT_STREAM_AT(false, " unknown prepare stage in MainMapRenderer ", CGS_ARTIST_FILE, 130);
        return false;
    }

    mePrepareStage = E_PREPARESTAGE_DONE;
    return true;
}

// ---------------------------------------------------------------------------
// @0x82446380 -- Release. On the START stage: release the four particle systems, then drop
// each owned render state that is still bound. Both stages fall onto the same tail
// (meReleaseStage = DONE, return true).
//
// ⚠️ mpMapTileBlendState (+0x8C) is NOT in the release list on the console -- five of the
// six state pointers are freed, that one is not. Transcribed as written.
//
// The console frees through the allocator's destroy slot,
// `(*(*mpHeapAllocator + 0x14))(mpHeapAllocator, &resource)`. The allocator type is
// uncommitted in this slice, so the dispatch is OMITTED and the null-out side effects are
// reproduced -- the same call the sibling BrnSatNavRenderer::Release documents rather than
// invents.
// ---------------------------------------------------------------------------
bool MainMapRenderer::Release()
{
    switch (meReleaseStage)
    {
    case E_RELEASESTAGE_START:
        meReleaseStage = E_RELEASESTAGE_START;   // the guest's redundant re-store

        // `v4 = a1 + 240; v5 = 4; do { ParticleSystem2d::Release(v4); v4 += 8608; } while (--v5);`
        // DWARF BrnMainMapRenderer.cpp:160 names the index `i`.
        for (s32 i = 0; i < KI_MAX_PULSES; ++i)
            mParticleSystem[i].Release();

        // Each live state is freed through the heap allocator (vtable +0x14, rw::IResourceAllocator::Free, DWARF's call
        // list; ARTIST 0x82446424 / 0x8244644C ...) and then cleared, as BrnSatNavRenderer::Release does.
        if (mpBackgroundMaskTextureState) { mpHeapAllocator->Free(mBackgroundMaskTextureStateResource); mpBackgroundMaskTextureState = 0; }   // +0x5C / res +0x48
        if (mpPreRaceMaskTextureState)    { mpHeapAllocator->Free(mPreRaceMaskTextureStateResource);    mpPreRaceMaskTextureState    = 0; }   // +0x74 / res +0x60
        if (mpRouteSegmentTextureState)   { mpHeapAllocator->Free(mRouteSegmentTextureStateResource);   mpRouteSegmentTextureState   = 0; }   // +0xA4 / res +0x90
        if (mpRouteSegmentBlendState)     { mpHeapAllocator->Free(mRouteSegmentBlendStateResource);     mpRouteSegmentBlendState     = 0; }   // +0xBC / res +0xA8
        if (mpPulseTextureState)          { mpHeapAllocator->Free(mPulseTextureStateResource);          mpPulseTextureState          = 0; }   // +0xD4 / res +0xC0
        break;

    case E_RELEASESTAGE_DONE:
        break;

    default:
        // Console line 210, streamed through StrStream: the conditional form (ARTIST 0x824463B8 / 0x824463C8 call the
        // stream constructor and operator<< out of line).
        CGS_ASSERT_STREAM_AT(false, " unknown release stage in MainMapRenderer ", CGS_ARTIST_FILE, 210);
        return false;
    }

    meReleaseStage = E_RELEASESTAGE_DONE;
    return true;
}

// ---------------------------------------------------------------------------
// Destruct -- vtable slot 3 (+0x0C) -> 0x822A9750, whose four bytes are `48 5A 33 E8`, an
// unconditional branch to 0x8284CB38 == a bare `blr`. An EMPTY body, ICF-folded with the
// same do-nothing leaf half the GUI renderers share. Reproduced as written.
// ---------------------------------------------------------------------------
void MainMapRenderer::Destruct()
{
}

// ---------------------------------------------------------------------------
// Update -- vtable slot 6 (+0x18) -> 0x8284CB38 == `4E 80 00 20`, a bare `blr`. Empty, and
// folded with the same leaf BrnCrashNavIconRenderer.cpp:437 documents. The fade this class
// owns is advanced inside RenderComponent (through UpdateAlphaForFadeState), not from here
// -- so on the console too the fade is frame-driven by DRAWING.
// ---------------------------------------------------------------------------
void MainMapRenderer::Update()
{
}

// ---------------------------------------------------------------------------
// @0x82C290D8 -- SetRenderEnabled. `stb r4, 4(r3); blr`: the base flag and nothing else.
//
// ⚠️ THIS BODY MOVED HERE from GameShared/.../CustomRenderer/CgsCustomRenderer.cpp, where
// it had been parked with a NON-VIRTUAL `MainMapRenderer* SetRenderEnabled(bool)`
// signature because this class had no base to override. That signature did not match the
// DWARF (`virtual void SetRenderEnabled(bool)`, BrnMainMapRenderer.cpp:377) and so would
// have SHADOWED the base slot rather than overridden it -- the exact defect class the
// H3b wave found on SatNavRenderer::Prepare/RecvEvent/GetID. DecFIGS attributed the leaf
// to CgsCustomRenderer.h only because the leaf is ICF-folded; its identity is this class's.
// ---------------------------------------------------------------------------
void MainMapRenderer::SetRenderEnabled(bool lbRenderEnabled)
{
    mbRenderEnabled = lbRenderEnabled;
}

// ---------------------------------------------------------------------------
// GetRenderLayer -- vtable slot 8 (+0x20) -> 0x82C296C8, whose eight bytes are
// `38 60 00 01 / 4E 80 00 20` == `li r3,1 ; blr`. The map world draws in LAYER 1, the same
// layer BrnCrashNavIconRenderer.cpp:451 recovered from the same ICF'd leaf -- which is what
// puts the icons in the same pass as the world they sit on.
//
// FOR THE RECORD: vtable slot 10 (+0x28, GetNumTextures) is the SAME address, i.e. the
// console's MainMapRenderer::GetNumTextures also returns 1. It is left undeclared here, on
// the sibling's precedent (CrashNavIconRenderer's slot 10 is the identical fold and is
// likewise not declared): with two distinct methods ICF'd onto one `return 1` leaf the
// source-level intent is not recoverable from the vtable alone, and nothing in this build
// asks a map component for a render-to-texture output.
// ---------------------------------------------------------------------------
CgsGui::eCustomRenderLayer MainMapRenderer::GetRenderLayer() const
{
    return CgsGui::E_CUSTOMRENDERLAYER_1;
}

// ---------------------------------------------------------------------------
// @0x82449E98 -- RecvEvent. The renderer's whole input surface: the GuiCache bind, the two
// mask textures as they finish loading, and the per-frame map view record.
//
// ⭐ THE id-223 LATCH. `memcpy(this + 16, event, 48)` on the console; on this host the
// record carries a native-width mpActiveTextures pointer, so a literal 48-byte copy would
// TRUNCATE it (the SatNav-212 / PlayAptMovie width precedent) -- typed assignment instead.
// ---------------------------------------------------------------------------
void MainMapRenderer::RecvEvent(const CgsModule::Event* lpEvent, s32 liEventType)
{
    // ARTIST 0x82449EDC: the streamed form (message " null event passed "), line 270; it does not return.
    CGS_ASSERT_STREAM_AT(lpEvent != 0, " null event passed ", CGS_ARTIST_FILE, 270);

    switch (liEventType)
    {
    case KI_EVENT_GUI_CACHE:
    {
        GuiCache* const* lppCache = reinterpret_cast<GuiCache* const*>(lpEvent);
        CGS_ASSERT_AT(*lppCache != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 284);   // ARTIST 0x82449F70
        mpGuiCache = *lppCache;   // stw r11, 0x40
        break;
    }

    case KI_EVENT_LOAD_NOTIFICATION:
    {
        const CgsGui::GuiEventLoadNotification* lpcNotification =
            reinterpret_cast<const CgsGui::GuiEventLoadNotification*>(lpEvent);

        // `lwz r11,0(r22); lwz r11,0(r11)` -- the resource memory's first word IS the loaded object pointer.
        CGS_ASSERT_STREAM_AT(lpcNotification->mResourceHandle.GetResource()->GetMemoryResource() != 0,
    "Invalid resource data sent MainMapRenderer::RecvEvent", CGS_ARTIST_FILE, 294);   // ARTIST 0x82449FAC

        if (static_cast<s32>(lpcNotification->meRequestType) != KI_REQUESTTYPE_TEXTURE)
            break;   // `lwz r11,8(r22); cmpwi 0xB; bne default`

        switch (lpcNotification->muLoadRequestId)
        {
        // DWARF cpp:304..:325: each mask arm carries its own lpTexture and lTextureStateParams; ARTIST reloads the texture from the
        // event in each arm (0x8244A018 / 0x8244A118) and builds the state with Allocate + Initialize (0x8244A0BC..0x8244A10C). The
        // sampler words are the console's own (stack descriptor @0x8244A048..0x8244A110: address U/V clamp, mag/min linear).
        case KU_LOADID_BACKGROUND_MASK:
        {
            renderengine::Texture2D* lpTexture =
                static_cast<renderengine::Texture2D*>(lpcNotification->mResourceHandle.GetResource()->GetMemoryResource());   // :304
            CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 305);   // ARTIST 0x8244A028
            renderengine::TextureState::Parameters lTextureStateParams;                                      // :307
            lTextureStateParams.SetTexture(lpTexture);
            lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            mBackgroundMaskTextureStateResource = mpHeapAllocator->Allocate(
                renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
            mpBackgroundMaskTextureState = renderengine::TextureState::Initialize(mBackgroundMaskTextureStateResource, lTextureStateParams);
            break;
        }
        case KU_LOADID_PRERACE_MASK:
        {
            renderengine::Texture2D* lpTexture =
                static_cast<renderengine::Texture2D*>(lpcNotification->mResourceHandle.GetResource()->GetMemoryResource());   // :322
            CGS_ASSERT_AT(lpTexture != 0, "lpTexture!=NULL", CGS_ARTIST_FILE, 323);   // ARTIST 0x8244A128
            renderengine::TextureState::Parameters lTextureStateParams;                                      // :325
            lTextureStateParams.SetTexture(lpTexture);
            lTextureStateParams.SetMagFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetAddressU(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            lTextureStateParams.SetMinFilter(renderengine::SamplerState::FILTERMODE_LINEAR);
            lTextureStateParams.SetAddressV(renderengine::SamplerState::ADDRESSINGMODE_CLAMP);
            mPreRaceMaskTextureStateResource = mpHeapAllocator->Allocate(
                renderengine::TextureState::GetResourceDescriptor(lTextureStateParams), 0);
            mpPreRaceMaskTextureState = renderengine::TextureState::Initialize(mPreRaceMaskTextureStateResource, lTextureStateParams);
            break;
        }
        default:
            break;
        }
        break;
    }

    case KI_EVENT_RENDER_MAIN_MAP:
        memcpy(&mRenderMainMapEvent, lpEvent, 0x30);   // ARTIST 0x82449F58: memcpy(this + 16, event, 48)
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// ARTIST 0x82460130, DWARF cpp:397. Draws the map: a mask over the view chosen by the map's type, the background, then one quad for each active
// texture. The two matrices are built and handed to ClearBackgroundFadeToMapEdges, which does not read them.
// ---------------------------------------------------------------------------
void MainMapRenderer::RenderComponent(CgsGui::ImRendererSet* lpImRenderers)
{
    u8 lu8Alpha;                                                                              // cpp:400
    CgsGraphics::Im2dRenderBuffer* lpImRenderBuffer = lpImRenderers->mpIm2dRenderBuffer;      // cpp:405

    if (mRenderMainMapEvent.mpActiveTextures == 0 || mpGuiCache == 0 || mpBackgroundMaskTextureState == 0 || mpPreRaceMaskTextureState == 0)
    {
        return;
    }

    UpdateAlphaForFadeState();   // cpp:417

    if (!mRenderMainMapEvent.mbIsActive && meFadeState == E_FADESTATE_NONE)   // cpp:419
    {
        lu8Alpha = KU8_INACTIVE_ALPHA;
    }
    else
    {
        lu8Alpha = mu8Alpha;
    }

    Matrix44 lm44WorldTransform = CgsGui::GetNormalisedToRendererTransform();      // cpp:429
    CgsGraphics::Camera lCamera = CgsGui::GetGuiCamera();                          // cpp:431
    Matrix44 lm44ViewProjectionMatrix = lCamera.GetViewProjectionMatrix();         // cpp:433

    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];                     // cpp:435

    const Vector4& lv4ViewRect = mRenderMainMapEvent.mv4ViewRect;                                         // cpp:437
    Matrix33 lm33ViewSpace = MapTransform::MakeCoordSpaceFromRect(lv4ViewRect);                           // cpp:438
    Matrix33 lm33MapSpace = MapTransform::MakeCoordSpaceFromRect(mRenderMainMapEvent.mv4MapRect);         // cpp:440
    Matrix33 lm33MapToView = MapTransform::MakeTransform(lm33MapSpace, lm33ViewSpace);                    // cpp:441

    u32 luTextureCount = mRenderMainMapEvent.mpActiveTextures->muTextureCount;     // cpp:447

    lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
    lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
    lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
    lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);
    lVertexList[3].mv4Colour =   // cpp:455
    lVertexList[2].mv4Colour =
    lVertexList[1].mv4Colour =
    lVertexList[0].mv4Colour = rw::RGBA(255, 255, 255, lu8Alpha);

    lpImRenderBuffer->BeginRendering();   // cpp:460

    switch (mRenderMainMapEvent.meMapType)
    {
    case GuiEventRenderMainMap::E_MAPTYPE_MAINMAP:
        SetMaskRect(lpImRenderBuffer, mpBackgroundMaskTextureState, lv4ViewRect,
                    Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One()));
        break;

    case GuiEventRenderMainMap::E_MAPTYPE_PRERACE:
        SetMaskRect(lpImRenderBuffer, mpPreRaceMaskTextureState, lv4ViewRect,
                    Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One()));
        break;

    case GuiEventRenderMainMap::E_MAPTYPE_LOADING_MAP:
    {
        static const renderengine::RGBA32 KC_BACKGROUNDCOLOUR(0.0f, 0.0f, 0.0f, 1.0f);   // cpp:481; ARTIST guard 0x82FB37A0, value 0x82FB3790
        renderengine::ClearColorParameters lClearColor;                                  // cpp:482
        lClearColor.SetColor(KC_BACKGROUNDCOLOUR);
        lpImRenderBuffer->SetClear(lClearColor);
        SetMaskRect(lpImRenderBuffer, mpBackgroundMaskTextureState, lv4ViewRect,
                    Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One()));
        break;
    }

    default:
        CGS_FAIL_STREAM_AT("Unhandled map type " << mRenderMainMapEvent.meMapType << " in MainMapRenderer::RenderComponent()\n", CGS_ARTIST_FILE, 492);
        SetMaskRect(lpImRenderBuffer, mpBackgroundMaskTextureState, lv4ViewRect,
                    Vector4(rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One(), rw::math::vpu::GetVecFloat_One()));
        break;
    }

    ClearBackgroundFadeToMapEdges(lpImRenderBuffer, lv4ViewRect, luTextureCount, lm33MapToView, lm44WorldTransform, lm44ViewProjectionMatrix);   // cpp:499

    lpImRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Additive);
    lpImRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetAspectCorrected());

    for (u32 luTile = 0; luTile < luTextureCount; ++luTile)   // cpp:511
    {
        const SatNavTile::sTexture& lTexture = mRenderMainMapEvent.mpActiveTextures->maTextures[luTile];   // cpp:513
        renderengine::TextureState* lpTileTextureState = lTexture.mpTextureState;                          // cpp:514
        if (lpTileTextureState != 0)
        {
            const SatNavTile::sRect& lv4BBox = lTexture.mBBWorld;   // cpp:518

            Vector2 lv2MapTopLeft(lv4BBox.mfLeft, lv4BBox.mfTop);              // cpp:520
            Vector2 lv2MapBottomRight(lv4BBox.mfRight, lv4BBox.mfBottom);      // cpp:521

            Vector2 lv2ViewTopLeft = MapTransform::Transform(lv2MapTopLeft, lm33MapToView);           // cpp:523
            Vector2 lv2ViewBottomRight = MapTransform::Transform(lv2MapBottomRight, lm33MapToView);   // cpp:524

            Vector4 lv4TileRect(lv2ViewTopLeft.X(), lv2ViewTopLeft.Y(), lv2ViewBottomRight.X(), lv2ViewBottomRight.Y());   // cpp:526

            lVertexList[0].mv2Pos.Set(lv4TileRect[0], lv4TileRect[1]);
            lVertexList[1].mv2Pos.Set(lv4TileRect[0], lv4TileRect[3]);
            lVertexList[2].mv2Pos.Set(lv4TileRect[2], lv4TileRect[1]);
            lVertexList[3].mv2Pos.Set(lv4TileRect[2], lv4TileRect[3]);

            lpImRenderBuffer->SetState(lpTileTextureState);
            lpImRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);   // cpp:540
        }
    }

    UnsetMaskRect(lpImRenderBuffer);        // cpp:546
    lpImRenderBuffer->EndRendering();   // cpp:548
}

// ---------------------------------------------------------------------------
// ARTIST 0x8245A5F0, DWARF cpp:626. The map's background under the tiles: the left and right edges of the drawn tiles in view space, then
// three quads over the height of the view: transparent to black, black, black to transparent. Neither matrix parameter is read.
// ---------------------------------------------------------------------------
void MainMapRenderer::ClearBackgroundFadeToMapEdges(CgsGraphics::Im2dRenderBuffer* lpImRenderBuffer, Vector4 lv4ViewRect, u32 luTextureCount,
                                                    const Matrix33& lm33MapToView, const Matrix44& lm44WorldTransform,
                                                    const Matrix44& lm44ViewProjectionMatrix)
{
    CgsGraphics::Basic2dColouredTexturedVertex lVertexList[4];   // cpp:628
    rw::RGBA lTransparentBlack(0, 0, 0, 0);                      // cpp:629
    rw::RGBA lOpaqueBlack(0, 0, 0, mu8Alpha);                    // cpp:630

    if (!mRenderMainMapEvent.mbIsActive && meFadeState == E_FADESTATE_NONE)
    {
        lOpaqueBlack.SetAlpha(KU8_INACTIVE_ALPHA);
    }

    u32 luTile;                    // cpp:639
    f32 lfLeftMapEdge = 0.0f;      // cpp:640
    f32 lfRightMapEdge = 1.0f;     // cpp:641
    for (luTile = 0; luTile < luTextureCount; ++luTile)
    {
        const SatNavTile::sTexture& lTexture = mRenderMainMapEvent.mpActiveTextures->maTextures[luTile];   // cpp:644
        renderengine::TextureState* lpTileTextureState = lTexture.mpTextureState;                          // cpp:645
        if (lpTileTextureState != 0)
        {
            const SatNavTile::sRect& lv4BBox = lTexture.mBBWorld;   // cpp:649

            Vector2 lv2MapTopLeft(lv4BBox.mfLeft, lv4BBox.mfTop);              // cpp:651
            Vector2 lv2MapBottomRight(lv4BBox.mfRight, lv4BBox.mfBottom);      // cpp:652

            Vector2 lv2ViewTopLeft = MapTransform::Transform(lv2MapTopLeft, lm33MapToView);           // cpp:654
            Vector2 lv2ViewBottomRight = MapTransform::Transform(lv2MapBottomRight, lm33MapToView);   // cpp:655

            lfLeftMapEdge = rw::math::fpu::Max<float>(lfLeftMapEdge, lv2ViewTopLeft.X().GetFloat());
            lfRightMapEdge = rw::math::fpu::Min<float>(lfRightMapEdge, lv2ViewBottomRight.X().GetFloat());
        }
    }

    lVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
    lVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
    lVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
    lVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);

    lpImRenderBuffer->SetTexture(CgsGraphics::ImRendererBase::GetStateLibrary().mpTexture_White);
    lpImRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
    lpImRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetDefault());

    // From the edge of the view to the edge of the map.
    lVertexList[0].mv2Pos.Set(lv4ViewRect[0], lv4ViewRect[1]);
    lVertexList[1].mv2Pos.Set(lv4ViewRect[0], lv4ViewRect[3]);
    lVertexList[2].mv2Pos.Set(lfLeftMapEdge, lv4ViewRect[1]);
    lVertexList[3].mv2Pos.Set(lfLeftMapEdge, lv4ViewRect[3]);
    lVertexList[0].mv4Colour = lTransparentBlack;   // cpp:687
    lVertexList[1].mv4Colour = lTransparentBlack;
    lVertexList[2].mv4Colour = lOpaqueBlack;
    lVertexList[3].mv4Colour = lOpaqueBlack;
    lpImRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);   // cpp:696

    // Behind the map.
    lVertexList[0].mv2Pos.Set(lfLeftMapEdge, lv4ViewRect[1]);
    lVertexList[1].mv2Pos.Set(lfLeftMapEdge, lv4ViewRect[3]);
    lVertexList[2].mv2Pos.Set(lfRightMapEdge, lv4ViewRect[1]);
    lVertexList[3].mv2Pos.Set(lfRightMapEdge, lv4ViewRect[3]);
    lVertexList[0].mv4Colour = lOpaqueBlack;        // cpp:706
    lVertexList[1].mv4Colour = lOpaqueBlack;
    lVertexList[2].mv4Colour = lOpaqueBlack;
    lVertexList[3].mv4Colour = lOpaqueBlack;
    lpImRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);   // cpp:715

    // From the edge of the map to the edge of the view.
    lVertexList[0].mv2Pos.Set(lfRightMapEdge, lv4ViewRect[1]);
    lVertexList[1].mv2Pos.Set(lfRightMapEdge, lv4ViewRect[3]);
    lVertexList[2].mv2Pos.Set(lv4ViewRect[2], lv4ViewRect[1]);
    lVertexList[3].mv2Pos.Set(lv4ViewRect[2], lv4ViewRect[3]);
    lVertexList[0].mv4Colour = lOpaqueBlack;        // cpp:725
    lVertexList[1].mv4Colour = lOpaqueBlack;
    lVertexList[2].mv4Colour = lTransparentBlack;
    lVertexList[3].mv4Colour = lTransparentBlack;
    lpImRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lVertexList, 4);   // cpp:734
}

// ---------------------------------------------------------------------------
// @0x824464F8 -- GetID. Constant-folded in the asm:
//   lis r3,-0x6C83 / ori r3,0x607E / sldi r3,32 / oris r3,0x4882 / ori r3,0x4000
// ---------------------------------------------------------------------------
CgsID MainMapRenderer::GetID() const
{
    return 0x937D607E48824000ull;
}

// ---------------------------------------------------------------------------
// @0x82446510 -- StartFade. The manager's event-213 map toggle (sub-mode 0, animated arm)
// calls this through component vtable +0x2C.
// ---------------------------------------------------------------------------
void MainMapRenderer::StartFade(bool lbFadeIn, f32 lfDuration)
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1160);   // console line 1160

    // PS3 line table (BrnMainMapRenderer.cpp:1162..:1168): one if / else on lbFadeIn.
    if (lbFadeIn)
    {
        meFadeState = E_FADESTATE_IN;
    }
    else
    {
        meFadeState = E_FADESTATE_OUT;
    }

    // GuiCache::GetTime is header-inline: its clock assert (CgsGuiEventTypeDefs.h:250) is part of the
    // inlined body.
    mfFadeStartTime = mpGuiCache->GetTime();
    mfFadeDuration  = lfDuration;
}

// ---------------------------------------------------------------------------
// @0x824465D8 -- ClearFadeState. One store (component vtable +0x30).
// ---------------------------------------------------------------------------
void MainMapRenderer::ClearFadeState()
{
    meFadeState = E_FADESTATE_NONE;
}

// ---------------------------------------------------------------------------
// @0x824465E8 -- UpdateAlphaForFadeState. Roll mu8Alpha from the fade state and the GuiCache
// clock. The FADE-OUT arm is the one that switches the component off when it finishes
// (`(*(*v1 + 28))(v1, 0)` == SetRenderEnabled(false) through vtable +0x1C).
//
// The console's assert text names the function GetAlphaForFadeState (a rename that did not
// reach the message); reproduced verbatim, console line 1258.
// ---------------------------------------------------------------------------
void MainMapRenderer::UpdateAlphaForFadeState()
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 1206);   // console line 1206

    const f32 lfTimeNow = mpGuiCache->GetTime();

    switch (meFadeState)
    {
    case E_FADESTATE_NONE:
        mu8Alpha = KU8_MAX_ALPHA;   // li r11,0xFF ; stb r11,0xE4
        break;

    case E_FADESTATE_IN:
        // PS3 line table: the finished test is `cror gt|eq` (>=) with the finishing arm first (:1220 / :1238).
        if (lfTimeNow >= mfFadeStartTime + mfFadeDuration)
        {
            meFadeState = E_FADESTATE_NONE;
            mu8Alpha    = KU8_MAX_ALPHA;
        }
        else
        {
            // :1229 the ratio, :1231 Min / Max (scalar_operation_platform_inline.h:22 / :31).
            f32 lfProp = (lfTimeNow - mfFadeStartTime) / mfFadeDuration;
            lfProp = rw::math::vpu::Min(1.0f, rw::math::vpu::Max(0.0f, lfProp));
            mu8Alpha = static_cast<u8>(lfProp * 255.0f);
        }
        break;

    case E_FADESTATE_OUT:
        if (lfTimeNow >= mfFadeStartTime + mfFadeDuration)
        {
            SetRenderEnabled(false);
            meFadeState = E_FADESTATE_NONE;
            mu8Alpha    = 0;
        }
        else
        {
            f32 lfProp = 1.0f - (lfTimeNow - mfFadeStartTime) / mfFadeDuration;
            lfProp = rw::math::vpu::Min(1.0f, rw::math::vpu::Max(0.0f, lfProp));
            mu8Alpha = static_cast<u8>(lfProp * 255.0f);
        }
        break;

    default:
        CGS_FAIL_STREAM_AT("Unhandled fade state " << meFadeState << " in MainMapRenderer::GetAlphaForFadeState\n", CGS_ARTIST_FILE, 1258);
        mu8Alpha = KU8_MAX_ALPHA;   // the assert arm falls into the FADESTATE_NONE store
        break;
    }
}
}
