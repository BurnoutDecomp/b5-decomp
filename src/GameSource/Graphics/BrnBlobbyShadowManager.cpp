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
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"   // Clamp
#include "rw/math/vpu/vector3_operation.h"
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
//        (0x823F76CC-0x823F76F0 expands SetVector3 followed by SetPlus.)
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
static const rw::math::vpu::VecFloat kfAmbientShadowFadeDistance(1.25f);

// DWARF :27 -- X360 unk_82FAFBF0 (init @0x82C4EDB0), broadcast 0.4f. Render below
// multiplies this spread factor by the clamped height fade for the outer shadow edges.
static const rw::math::vpu::VecFloat kfAmbientShadowScaleFactor(0.4f);

bool BrnBlobbyShadowManager::BrnBlobbyShadowBuffer::AddShadow(
    const Matrix44Affine& lShadowTransform,
    const Vector4 lvFwdLength_RearLength_BackAxle_FrontAxle,
    rw::math::vpu::VecFloat lfWidth,
    rw::math::vpu::VecFloat lfHeightOffGround)
{
    if (miNumShadows < KI_MAX_SHADOWS)
    {
        if (lfHeightOffGround > kfAmbientShadowFadeDistance)
            return true;

        maShadowPos[miNumShadows].mvPos = lShadowTransform.Pos() + kvShadowOffset;
        maShadowPos[miNumShadows].mvAt = lShadowTransform.At();
        maShadowPos[miNumShadows].mvScaledRight_HeightOffGround.SetVector3(lShadowTransform.Right() * lfWidth);
        maShadowPos[miNumShadows].mvScaledRight_HeightOffGround.SetPlus(lfHeightOffGround);
        maShadowPos[miNumShadows].mvFront_Rear_BackAxle_FrontAxle = lvFwdLength_RearLength_BackAxle_FrontAxle;
        ++miNumShadows;
        return true;
    }

    return false;
}

// BrnBlobbyShadowManager::Render @ 0x824071B0
//
// ARTIST behavior: select the internal bank; return for an empty bank; begin the textured Im3d
// renderer, upload the supplied view-projection transform, assert/bind the blobby texture, and bind
// the three named factory states. For each record, fade alpha by height/1.25, spread the front and
// rear extents by 1 + 0.4*fade, emit the eight front/axle/rear strip vertices, then EndRendering.
// The static opacity is intentional: the X360 guard initializes lfMaxOpacity from the first alpha
// argument only, so later debug edits do not replace it.
void BrnBlobbyShadowManager::Render(Matrix44 lViewProjectionMatrix,
                                   CgsGraphics::Im3d* lpIm3d,
                                   renderengine::Texture* lpBlobbyShadowTexture,
                                   f32 lfBlobbyShadowAlpha,
                                   f32 lfWhiteLevel)
{
    VecFloat lInvFadeDistance = rw::math::vpu::GetVecFloat_One() / kfAmbientShadowFadeDistance;     // DWARF :140
    static const VecFloat lfMaxOpacity(lfBlobbyShadowAlpha * 255.0f);                               // DWARF :141
    CgsGraphics::BasicColouredTexturedVertex laVertexList[8];                                       // DWARF :142
    BrnBlobbyShadowBuffer* lpBuffer = &maBuffers[mu8Internal];                                      // DWARF :143
    if (lpBuffer->miNumShadows != 0)
    {
        laVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
        laVertexList[1].mv2Tex0UV.Set(1.0f, 0.0f);
        laVertexList[2].mv2Tex0UV.Set(0.0f, 0.1875f);
        laVertexList[3].mv2Tex0UV.Set(1.0f, 0.1875f);
        laVertexList[4].mv2Tex0UV.Set(0.0f, 0.8125f);
        laVertexList[5].mv2Tex0UV.Set(1.0f, 0.8125f);
        laVertexList[6].mv2Tex0UV.Set(0.0f, 1.0f);
        laVertexList[7].mv2Tex0UV.Set(1.0f, 1.0f);

        s32 liWhiteLevel = static_cast<s32>(lfWhiteLevel * 255.0f);                                 // DWARF :160
        laVertexList[0].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[1].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[2].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[3].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[4].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[5].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[6].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);
        laVertexList[7].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), 255);

        lpIm3d->BeginRendering();
        lpIm3d->SetTransform(lViewProjectionMatrix);
        CGS_ASSERT_AT(lpBlobbyShadowTexture != 0, "lpBlobbyShadowTexture", CGS_ARTIST_FILE, 177);
        lpIm3d->SetTexture(lpBlobbyShadowTexture);
        lpIm3d->SetState(reinterpret_cast<const CgsGraphics::DepthStencilState*>(
            CgsDepthStencilStateFactory::GetState(E_FACTORY_DEPTH_STENCIL_STATE_ZON_ZLEQ_ZWRITEOFF)));
        lpIm3d->SetState(reinterpret_cast<const CgsGraphics::RasterizerState*>(
            CgsRasterizerStateFactory::GetState(E_FACTORY_RASTERIZER_STATE_SCISSOR_CULL_MODE_NONE)));
        lpIm3d->SetState(reinterpret_cast<const CgsGraphics::BlendState*>(
            CgsBlendStateFactory::GetState(E_FACTORY_BLEND_STATE_TRANSPARENT_MODULATE_NO_ALPHA_TEST_DEST_RGBA)));

        for (s32 liCount = 0; liCount < lpBuffer->miNumShadows; ++liCount)                          // DWARF :185
        {
            const BrnBlobbyShadowBuffer::ShadowStruct& lShadowData = lpBuffer->maShadowPos[liCount];   // DWARF :190
            Vector3 lRightOffset = lShadowData.mvScaledRight_HeightOffGround.GetVector3();          // DWARF :193
            VecFloat lfHeightOffGround(lShadowData.mvScaledRight_HeightOffGround.GetPlus());        // DWARF :194
            VecFloat lfFadeAmount = rw::math::vpu::Clamp(lfHeightOffGround * lInvFadeDistance,
                rw::math::vpu::GetVecFloat_Zero(), rw::math::vpu::GetVecFloat_One());               // DWARF :197
            VecFloat lfShadowScale = rw::math::vpu::GetVecFloat_One() + lfFadeAmount * kfAmbientShadowScaleFactor;   // DWARF :201
            s32 liOpacity = static_cast<s32>(static_cast<f32>(lfMaxOpacity - lfMaxOpacity * lfFadeAmount));   // DWARF :206
            laVertexList[0].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[1].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[2].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[3].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[4].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[5].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[6].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));
            laVertexList[7].mv4Colour = CgsGraphics::RGBA8(static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liWhiteLevel), static_cast<u8>(liOpacity));

            lRightOffset *= lfShadowScale;
            Vector3 lFront = lShadowData.mvPos
                + lShadowData.mvAt * lShadowData.mvFront_Rear_BackAxle_FrontAxle.GetX() * lfShadowScale;   // DWARF :219..:222
            Vector3 lFrontAxel = lShadowData.mvPos + lShadowData.mvAt * lShadowData.mvFront_Rear_BackAxle_FrontAxle.GetW();
            Vector3 lRearAxel = lShadowData.mvPos + lShadowData.mvAt * lShadowData.mvFront_Rear_BackAxle_FrontAxle.GetZ();
            Vector3 lRear = lShadowData.mvPos
                + lShadowData.mvAt * lShadowData.mvFront_Rear_BackAxle_FrontAxle.GetY() * lfShadowScale;
            laVertexList[0].mv3Pos = lFront - lRightOffset;
            laVertexList[1].mv3Pos = lFront + lRightOffset;
            laVertexList[2].mv3Pos = lFrontAxel - lRightOffset;
            laVertexList[3].mv3Pos = lFrontAxel + lRightOffset;
            laVertexList[4].mv3Pos = lRearAxel - lRightOffset;
            laVertexList[5].mv3Pos = lRearAxel + lRightOffset;
            laVertexList[6].mv3Pos = lRear - lRightOffset;
            laVertexList[7].mv3Pos = lRear + lRightOffset;
            lpIm3d->Render(static_cast<renderengine::PrimitiveType>(D3DPT_TRIANGLESTRIP), laVertexList, 8);
        }

        lpIm3d->EndRendering();
    }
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
