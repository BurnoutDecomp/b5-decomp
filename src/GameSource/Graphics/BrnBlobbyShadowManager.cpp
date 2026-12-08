#include "GameSource/Graphics/BrnBlobbyShadowManager.h"

// ARTIST Renderer::Construct8240ACD0..ACDC; native two-buffer startup.
void BrnBlobbyShadowManager::Construct()
{
    maBuffers[0].miNumShadows = 0;
    maBuffers[1].miNumShadows = 0;
    mu8Internal = 0;
    mu8External = 1;
}

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/depthstencilstate.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/states/rasterizerstate.h"
#include "GameShared/GameClasses/Graphics/CgsBlendStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsDepthStencilStateFactory.h"
#include "GameShared/GameClasses/Graphics/CgsRasterizerStateFactory.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasicColouredTexturedVertex.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Graphics/BrnBlobbyShadowManager.cpp"

// BrnBlobbyShadowManager::BrnBlobbyShadowBuffer::AddShadow @ 0x823F7638
//
// Appends one projected ground-shadow quad to this frame's shadow buffer. Returns false only
// when the buffer is already full; otherwise returns true -- including on the fade-distance
// reject path, where the X360 sets r3 = 1 BEFORE the early `bnelr` and adds nothing.
//
// X360 control flow (asm @ 0x823F7638, authoritative; the body below is the de-SIMD'd
// equivalent -- the lvx128/stvx128/vaddfp/vmulfp128/vrlimi128/vcmpgtfp ops have no PC
// intrinsic and, per project policy, the VMX math lives in the SDK operation headers).
//
// ARGUMENT -> REGISTER MAPPING (confirmed at BOTH call sites, 2026-08-12):
//   r3 = this
//   r4 = const Matrix44Affine&   -- the caller builds it in four consecutive 16-byte stack
//                                   slots and passes the base; +0x00 xAxis, +0x10 yAxis,
//                                   +0x20 zAxis, +0x30 wAxis.
//                                   BrnTraffic::TrafficEntityModule::RenderTrafficCar fills
//                                   var_4D0/4C0/4B0/4A0 (x/y/z/w) and loads r4 = &var_4D0
//                                   @0x827294D4; BrnWorld::RaceCarEntityModule::
//                                   GenerateDispatchLists fills var_1E0/1D0/1C0/1B0 and loads
//                                   r4 = &var_1E0 @0x822E8024.
//   v1 = const Vector4  lvFwdLength_RearLength_BackAxle_FrontAxle  (`vmr128 v1, vNNN` at both
//                                   call sites: 0x8272954C and 0x822E8020)
//   v2 = VecFloat       lfWidth              (`vspltw v2, v0, 0` @0x82729550)
//   v3 = VecFloat       lfHeightOffGround    (`vspltw v3, v12, 3` @0x827294E8; the same value
//                                   the caller already used to drop the matrix translation
//                                   onto the ground -- wAxis = pos - up * height)
//
//   r11 = this ; r9 = *this                  ; miNumShadows
//   if (r9 >= 0x40)  return 0;               ; cmpwi 0x40 ; bge -> li r3,0 ; blr  (buffer full)
//
//   v0 = load(kfAmbientShadowFadeDistance)   ; splat(1.25f)
//   vcmpgtfp. v0, v3, v0                     ; lane-wise heightOffGround > 1.25
//   li r3, 1                                 ; result preset to TRUE
//   mfocrf/extrwi/cmplwi/bnelr               ; CR6[0] == ALL FOUR LANES TRUE -> return 1 without
//                                            ;   adding.  v3 is a broadcast, so this is simply
//                                            ;   "the car is more than 1.25 m off the ground".
//
//   ; --- accepted: the record base is `this + 0x10 + 64*count` (the count word occupies the
//   ; --- first 16 bytes of the buffer), so the four stores land at record +0x00/+0x10/+0x20/+0x30.
//   record.mvPos                            = matrix.wAxis + kvShadowOffset
//        lvx128 v13, r4, 0x30 / vaddfp v0, v13, kvShadowOffset / stvx128 v0, this+64*count, 0x10
//   record.mvAt                             = matrix.zAxis
//        lvx128 v0, r4, 0x20 / stvx128 v0, this+64*count, 0x20
//   record.mvScaledRight_HeightOffGround    = matrix.xAxis * lfWidth, w lane = lfHeightOffGround
//        lvx128 v0, r0, r4 / vmulfp128 v0, v0, v2 / vrlimi128 v0, v3, 1, 0
//        -> stvx128 at this + 64*count + 0x30
//        (the double read-modify-write at 0x823F76CC-0x823F76F0 is a compiler artifact of
//         SetVector3() followed by SetPlus(); the FIRST vrlimi128 re-inserts the stale w lane
//         that the second immediately overwrites, so it is dead and is collapsed here.)
//   record.mvFront_Rear_BackAxle_FrontAxle  = lvFwdLength_... stored VERBATIM, no arithmetic
//        stvx128 v1, this, (count+1)<<6   ==  this + 64*count + 0x40  ==  record + 0x30
//   ++*this ; return 1
//
// CONSTANTS -- RECOVERED 2026-08-12 (previously flagged as un-exported placeholder zeros).
// The three vector blobs read as 16 zero bytes in the loaded image because they are C++
// DYNAMIC initialisers; the values live in the initialiser code, not the .data blob:
//   * kfAmbientShadowFadeDistance (unk_82FAF0E0), init @0x82C4ED88:
//       lfs f0, flt_820092CC (0x3FA00000 = 1.25f) ; vspltw v0, v0, 0 ; stvx128 -> 82FAF0E0
//   * kvShadowOffset (unk_82FAEFB0), init @0x82C4ED48:
//       x = flt_82001CC0 (0x00000000 = 0.0f), y = flt_82009B8C (0x3CF5C28F = 0.03f),
//       z = flt_82001CC0 (0.0f), w = the integer 0 stored by `stw r9`
//   * kfAmbientShadowScaleFactor (unk_82FAFBF0), init @0x82C4EDB0:
//       lfs f0, flt_8200473C (0x3ECCCCCD = 0.4f) ; vspltw v0, v0, 0 ; stvx128 -> 82FAFBF0
// Names come from the PS3 DecFIGS DWARF for this TU (AddShadow @ PS3 0x3522BC); the values
// were dumped from BURNOUT_X360_ARTIST.XEX.i64.
//
// The DWARF source-level signature (const Matrix44Affine&, const Vector4, VecFloat, VecFloat)
// is what game code calls, and the register mapping above confirms it exactly.

// Names and types are the DecFIGS DWARF's for this exact source file, in its declared order
// (BrnBlobbyShadowManager.cpp:25/:26/:27); the values are dumped from the X360 initialisers.
// DWARF prints them in its global namespace (`namespace ::`) without `extern`: internal linkage at global scope,
// not an anonymous namespace.

// DWARF :25 -- X360 unk_82FAEFB0 (init @0x82C4ED48). A 3 cm lift on the Y axis, added to
// the shadow transform's translation row so the quad does not z-fight with the road.
static const Vector3 kvShadowOffset(0.0f, 0.03f, 0.0f);

// DWARF :26 -- X360 unk_82FAF0E0 (init @0x82C4ED88), broadcast 1.25f.
// A car more than 1.25 m off the ground casts no blobby shadow.
static const rw::math::vpu::VecFloat kfAmbientShadowFadeDistance(Vector4(1.25f, 1.25f, 1.25f, 1.25f).mV);

// DWARF :27 -- X360 unk_82FAFBF0 (init @0x82C4EDB0), broadcast 0.4f. Render below
// multiplies this spread factor by the clamped height fade for the outer shadow edges.
static const rw::math::vpu::VecFloat kfAmbientShadowScaleFactor(Vector4(0.4f, 0.4f, 0.4f, 0.4f).mV);

bool BrnBlobbyShadowManager::BrnBlobbyShadowBuffer::AddShadow(
    const Matrix44Affine& lShadowTransform,
    const Vector4 lvFwdLength_RearLength_BackAxle_FrontAxle,
    rw::math::vpu::VecFloat lfWidth,
    rw::math::vpu::VecFloat lfHeightOffGround)
{
    if (miNumShadows >= KI_MAX_SHADOWS)
        return false;
    unsigned int luCompare;
    __vcmpgtfpR(lfHeightOffGround.mV, kfAmbientShadowFadeDistance.mV, &luCompare);
    if ((luCompare & 0x80u) != 0)
        return true;

    ShadowStruct& lSlot = maShadowPos[miNumShadows];
    lSlot.mvPos.mV = __vaddfp(lShadowTransform.wAxis.mV, kvShadowOffset.mV);
    lSlot.mvAt.mV = lShadowTransform.zAxis.mV;
    lSlot.mvScaledRight_HeightOffGround.mV = __vrlimi(
        __vmulfp(lShadowTransform.xAxis.mV, lfWidth.mV), lfHeightOffGround.mV, 1, 0);
    lSlot.mvFront_Rear_BackAxle_FrontAxle.mV = lvFwdLength_RearLength_BackAxle_FrontAxle.mV;
    ++miNumShadows;
    return true;
}

// BrnBlobbyShadowManager::Render @ 0x824071B0
//
// ARTIST behavior: select the internal bank; return for an empty bank; begin the textured Im3d
// renderer, upload the supplied view-projection transform, assert/bind the blobby texture, and bind
// the three named factory states. For each record, fade alpha by height/1.25, spread the front and
// rear extents by 1 + 0.4*fade, emit the eight front/axle/rear strip vertices, then EndRendering.
// The static opacity is intentional: the X360 guard initializes lfMaxOpacity from the first alpha
// argument only, so later debug edits do not replace it.
void BrnBlobbyShadowManager::Render(Matrix44 lViewProjection,
                                   CgsGraphics::Im3d* lpIm3d,
                                   renderengine::Texture* lpBlobbyShadowTexture,
                                   f32 lfAlpha,
                                   f32 lfWhiteLevel)
{
    // ARTIST's guard-protected function-local static is initialized before it reads the buffer count.
    static const f32 lfMaxOpacity = lfAlpha * 255.0f;

    BrnBlobbyShadowBuffer& lInternalBuffer = maBuffers[mu8Internal];
    if (lInternalBuffer.miNumShadows <= 0)
        return;

    const s32 liWhite = static_cast<s32>(lfWhiteLevel * 255.0f); // fctiwz truncates; the low byte is used
    const u8 luWhite = static_cast<u8>(liWhite);
    CgsGraphics::BasicColouredTexturedVertex laVertices[8];
    const f32 laTexCoords[8][2] = {
        {0.0f, 0.0f}, {1.0f, 0.0f},
        {0.0f, 0.1875f}, {1.0f, 0.1875f},
        {0.0f, 0.8125f}, {1.0f, 0.8125f},
        {0.0f, 1.0f}, {1.0f, 1.0f},
    };

    lpIm3d->BeginRendering();
    lpIm3d->SetTransform(lViewProjection);
    CGS_ASSERT_AT(lpBlobbyShadowTexture != 0, "lpBlobbyShadowTexture", CGS_ARTIST_FILE, 177);
    lpIm3d->SetTexture(lpBlobbyShadowTexture);
    lpIm3d->SetState(reinterpret_cast<const CgsGraphics::DepthStencilState*>(
        CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZLEQ_ZWRITEOFF)));
    lpIm3d->SetState(reinterpret_cast<const CgsGraphics::RasterizerState*>(
        CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE)));
    lpIm3d->SetState(reinterpret_cast<const CgsGraphics::BlendState*>(
        CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA)));

    for (s32 liShadow = 0; liShadow < lInternalBuffer.miNumShadows; ++liShadow)
    {
        const BrnBlobbyShadowBuffer::ShadowStruct& lShadow = lInternalBuffer.maShadowPos[liShadow];
        f32 lfFade = lShadow.mvScaledRight_HeightOffGround.mV.w
                   * (1.0f / kfAmbientShadowFadeDistance.mV.x);
        if (lfFade < 0.0f) lfFade = 0.0f;
        if (lfFade > 1.0f) lfFade = 1.0f;

        // ARTIST vmadd order: scaled direction * spread + position for outer anchors;
        // axle anchors use the unscaled extents. All four CPU lanes are retained; the existing
        // ImRenderer GPU stream consumes xyz.
        const Vector4 lvFade(lfFade, lfFade, lfFade, lfFade);
        const __vector4 lvOne = __vcfsx(__vspltisw(1), 0);
        const __vector4 lvSpread = __vmaddfp(kfAmbientShadowScaleFactor.mV, lvFade.mV, lvOne);
        const __vector4 lvExtents = lShadow.mvFront_Rear_BackAxle_FrontAxle.mV;
        const __vector4 lvAt = lShadow.mvAt.mV;
        const __vector4 lvPosition = lShadow.mvPos.mV;
        const __vector4 lvFrontDirection = __vmulfp(lvAt, __vspltw(lvExtents, 0));
        const __vector4 lvRearDirection = __vmulfp(lvAt, __vspltw(lvExtents, 1));
        const Vector3 lFrontOuter(__vmaddfp(lvFrontDirection, lvSpread, lvPosition));
        const Vector3 lRearOuter(__vmaddfp(lvRearDirection, lvSpread, lvPosition));
        const Vector3 lFrontAxle(__vmaddfp(lvAt, __vspltw(lvExtents, 3), lvPosition));
        const Vector3 lBackAxle(__vmaddfp(lvAt, __vspltw(lvExtents, 2), lvPosition));
        const __vector4 lvScaledRight = __vmulfp(lShadow.mvScaledRight_HeightOffGround.mV, lvSpread);
        const Vector3 laCentres[8] = {
            lFrontOuter, lFrontOuter, lFrontAxle, lFrontAxle,
            lBackAxle, lBackAxle, lRearOuter, lRearOuter,
        };
        const s32 liAlpha = static_cast<s32>(lfMaxOpacity - lfMaxOpacity * lfFade); // fctiwz truncation
        const u8 luAlpha = static_cast<u8>(liAlpha);

        for (u32 luVertex = 0; luVertex < 8u; ++luVertex)
        {
            CgsGraphics::BasicColouredTexturedVertex& lVertex = laVertices[luVertex];
            const Vector3& lCentre = laCentres[luVertex];
            lVertex.mv3Pos.mV = (luVertex & 1)
                ? __vaddfp(lCentre.mV, lvScaledRight)
                : __vsubfp(lCentre.mV, lvScaledRight);
            const CgsGraphics::RGBA8 colour = CgsGraphics::RGBA8(luWhite, luWhite, luWhite, luAlpha);
            lVertex.mv4Colour = colour;
            lVertex.mv2Tex0UV.x = laTexCoords[luVertex][0];
            lVertex.mv2Tex0UV.y = laTexCoords[luVertex][1];
        }

        lpIm3d->Render(static_cast<renderengine::PrimitiveType>(6), laVertices, 8u);
    }

    lpIm3d->EndRendering();
}

// The external (published) half of the double-buffered pair. Bodied 2026-08-17 with
// BrnRendererModule::Update (boot audit F-P2-4), which is its only caller: the console forms
// `manager + mu8External * 0x1010` @0x824060C0-EC, i.e. exactly maBuffers[mu8External] --
// the byte it reads at manager+0x2021 is this member, and the 0x1010 stride is
// sizeof(BrnBlobbyShadowBuffer). Declared-only until now because nothing published it.
BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* BrnBlobbyShadowManager::GetExternalBuffer()
{
    return &maBuffers[mu8External];
}

#undef CGS_ARTIST_FILE
