#pragma once

#include "BrnCommonTypes.h"   // Vector2, Vector3, Vector4, Matrix44Affine (shared rw::math::vpu types)
#include "rw/math/vpu/vector2_operation.h"   // Vector2 operator* / operator+ (the SetToBlend vector members)
#include "rw/math/vpu/vector4_operation.h"

// rw::graphics::postfx::ColourCube -- BrnEffects::TintData holds one BY POINTER (DWARF
// SharedClasses/Graphics/BrnEffectsData.h:275, and the DWARF's own forward declaration of it
// sits at BrnEffectsData.h:40 in the same dump). Pointer-only here; the complete type lives in
// SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxcolourcube.h, which declares it a
// `class` -- matched here so no translation unit sees a struct/class mismatch (C4099).
namespace rw { namespace graphics { namespace postfx { struct ColourCube; } } }

// Declaration shape for the six data structs and BrnEffectsFrame: the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/SharedClasses/Graphics/BrnEffectsData.h:84..321). Member
// ORDER/offsets stay pinned by the X360 asm, which is unchanged by this file's 2026-08-15 edit --
// see the static_asserts at the bottom.

// The defaults every Construct() reads are the class statics the DWARF declares (h:86/:87, :128/:129, :176..:179,
// :225..:229), defined once in BrnEffectsData.cpp: ARTIST's inlined Construct()s load each from its own slot
// (BrnEffectsFrame::Construct 0x822791E8 reads 0x820A3A14 / 0x820A3A98 / 0x820A3A9C..0x820A3AC4). The header holds no
// TU-local copies of their values. DecFIGS BrnEffectsData.h:49 / :66. One record per text field of the environment
// description files: the field's name, how its value is written and where. ConsumeFieldValue<T> (ARTIST 0x82679160 and its
// four siblings) walks T::kaNamedFields.
enum ENamedFieldType
{
    E_NAMEDFIELDTYPE_FLOAT       = 0,
    E_NAMEDFIELDTYPE_VECTOR2     = 1,
    E_NAMEDFIELDTYPE_VECTOR2_X   = 2,
    E_NAMEDFIELDTYPE_VECTOR2_Y   = 3,
    E_NAMEDFIELDTYPE_VECTOR3     = 4,
    E_NAMEDFIELDTYPE_VECTOR3_SCL = 5,
    E_NAMEDFIELDTYPE_VECTOR3_X   = 6,
    E_NAMEDFIELDTYPE_VECTOR3_Y   = 7,
    E_NAMEDFIELDTYPE_VECTOR3_Z   = 8,
    E_NAMEDFIELDTYPE_COLOUR      = 9
};

struct NamedField
{
    char            macName[256];   // :68
    ENamedFieldType meType;         // :69
    size_t          muOffset;       // :70
};
CGS_STATIC_ASSERT(sizeof(NamedField) == 264, "ARTIST record stride 0x108 (0x82679484)");

namespace BrnEffects
{

// ====================================================================================
// ⭐ SetToBlend IS A NON-STATIC MEMBER TAKING (A, wA, B, wB [, C, wC, D, wD]).
// Corrected 2026-08-15 (postfx step-4 bloom wave, arbitrator group). The previous
// declaration -- `static T* SetToBlend(T* lpResult, const T* lpA, f32 wa, f32 wb, ...,
// const T* lpB, ...)` -- had the weights BUNCHED and the sources after them. Three
// independent witnesses say the real shape interleaves them:
//
//  1. DWARF (rung 2, and it is the DECLARATION authority):
//       BrnEffectsData.h:113  void BloomData::SetToBlend(const BloomData&, float32_t,
//                                                        const BloomData&, float32_t);
//       BrnEffectsData.h:120  ...(const BloomData&, f32, const BloomData&, f32,
//                                 const BloomData&, f32, const BloomData&, f32);
//     -- non-static (no explicit result parameter), `void`, and alternating.
//  2. X360 asm register usage. A float argument consumes (skips) its GPR slot, so an
//     interleaved list lands the pointers in r4/r6/r8/r10 and the weights in f1..f4,
//     whereas the bunched form would use r4 then r9/r10/r11. Every body uses the former:
//       BloomData::SetToBlend @0x823F34B0    lfs 0(r4)/0(r6)/0(r8)/0(r10), f1..f4
//       VignetteData::SetToBlend @0x823F35B8 lvx r4/r6 at 0x10,0x20,0x30,0x40, f1,f2
//       BlurData::SetToBlend @0x823F3A50     lvx r4/r6 at 0x20,0x30,0x40,0x50, f1,f2
//       sub_823F3758 (VignetteData 4-way)    r4/r6/r8/r10, f1..f4
//       sub_823F3C30 (BlurData 4-way)        r4/r6/r8/r10, f1..f4
//     and the call sites match: EvalEffectData<BloomData> @0x823F9BE0-0x823F9C04 sets
//     r3=out, r4=slot0, r6=slot1, r8=slot2, r10=slot3 with f1..f4 = the four weights;
//     EvalEffectData<VignetteData> @0x823FA020 does `mr r3,r17 / mr r4,r17 / fsubs f1 /
//     addi r6,&lAlt / fmr f2` -- `lRes.SetToBlend(lRes, 1-w, lAlt, w)` with r3 == r4,
//     i.e. the result IS `this`.
//  3. The tree already spells the sibling family this way: BrnEnvCloudsData.h:23/:25
//     `void SetToBlend(const CloudsData& lValueA, float lfWeightA, ...)`.
// The 2-way/4-way pairs for DepthOfFieldData and TintData2d (DWARF :210/:217 and
// :314/:321) exist in the source but were INLINED by the X360 compiler into
// EvalEffectData<DepthOfFieldData> @0x823FA060 and <TintData2d> @0x823FA630; their bodies
// below are the de-optimised form of those inline expansions, member for member.
// ====================================================================================

struct BloomData
{
    static const f32 kfDefLuminance;      // flt_820A3A14 == 0.98f
    static const f32 kfDefThreshold;      // flt_820A3A98 == 0.77f
    static const Vector4 kv4DefScale;     // unk_82FFAED0  (defined in BrnEffectsData.cpp from the CRT static-init dump)

    static const NamedField kaNamedFields[3];   // 0x820A3AC8 (DWARF :96)

    f32 mfLuminance;
    f32 mfThreshold;
    Vector4 mv4Scale;

    void Construct()
    {
        mfLuminance = kfDefLuminance;
        mfThreshold = kfDefThreshold;
        mv4Scale = kv4DefScale;
    }

    // @0x82678070 -- the ASSET-KEYED Construct (the bloomasset collection named by a PFX group). Body in BrnEffectsData.cpp.
    void Construct(const u64& lruAssetKey);
    // 2-way per-member weighted blend (DWARF BrnEffectsData.h:113, parameter names from
    // _compile/BrnGuiUnity.cpp), header-inline: ARTIST holds no copy and inlines it in two unity
    // TUs, EvalEffectData<BloomData> 0x823F9C0C (BrnGraphicsUnity) and
    // PfxContainer<BloomData>::Add 0x824F68BC (BrnGuiUnity), the vector through the rwmath
    // operator* / operator+ that DWARF lists inlined there (the XDK fuses them into vmaddfp).
    void SetToBlend(const BloomData& lValue0, f32 lfWeight0,
                    const BloomData& lValue1, f32 lfWeight1)
    {
        mfLuminance = (lValue0.mfLuminance * lfWeight0) + (lValue1.mfLuminance * lfWeight1);
        mfThreshold = (lValue0.mfThreshold * lfWeight0) + (lValue1.mfThreshold * lfWeight1);
        mv4Scale    = (lValue0.mv4Scale * lfWeight0) + (lValue1.mv4Scale * lfWeight1);
    }

    // 4-way per-member weighted blend (DWARF :120, X360 @0x823F34B0). Each scalar and each
    // lane of mv4Scale is the linear combination of the four sources.
    void SetToBlend(const BloomData& lA, f32 lfWa,
                    const BloomData& lB, f32 lfWb,
                    const BloomData& lC, f32 lfWc,
                    const BloomData& lD, f32 lfWd)
    {
        mfLuminance = lA.mfLuminance * lfWa + lB.mfLuminance * lfWb
                    + lC.mfLuminance * lfWc + lD.mfLuminance * lfWd;
        mfThreshold = lA.mfThreshold * lfWa + lB.mfThreshold * lfWb
                    + lC.mfThreshold * lfWc + lD.mfThreshold * lfWd;
        mv4Scale = lA.mv4Scale * lfWa + lB.mv4Scale * lfWb + lC.mv4Scale * lfWc + lD.mv4Scale * lfWd;
    }
};

struct VignetteData
{
    static const f32 kfDefAngle;              // flt_820A3A9C
    static const f32 kfDefSharpness;          // flt_820A3AA0
    static const Vector2 kv2DefAmount;        // unk_82FFAE20  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector2 kv2DefCentre;        // unk_82FFAEC0  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector4 kv4DefInnerColour;   // unk_82FFB220  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector4 kv4DefOuterColour;   // unk_82FFB1A0  (defined in BrnEffectsData.cpp from the CRT static-init dump)

    static const NamedField kaNamedFields[8];   // 0x820A3DE0 (DWARF :144)

    f32 mfAngle;
    f32 mfSharpness;
    Vector2 mv2Amount;
    Vector2 mv2Centre;
    Vector4 mv4InnerColour;
    Vector4 mv4OuterColour;

    void Construct()
    {
        mfAngle = kfDefAngle;
        mfSharpness = kfDefSharpness;
        mv2Amount = kv2DefAmount;
        mv2Centre = kv2DefCentre;
        mv4InnerColour = kv4DefInnerColour;
        mv4OuterColour = kv4DefOuterColour;
    }

    // X360 @0x826780D0 -- the ASSET-KEYED Construct, the one the base-frame producer
    // BrnEffects::EffectsModule::GenerateRenderRequests @0x8227FF10 calls with
    // hash64("198102"). It builds an Attrib::Gen::vignetteasset over that key and copies the
    // six fields out of the resolved layout block; it does NOT touch the kv*Def* statics
    // above (those are only BrnEffectsFrame::Construct's seed). Body in BrnEffectsData.cpp,
    // where the AttribSys headers can be included without pulling them into every consumer.
    void Construct(const u64& lruAssetKey);

    // DWARF :161, X360 @0x823F35B8.
    void SetToBlend(const VignetteData& lA, f32 lfWa,
                    const VignetteData& lB, f32 lfWb)
    {
        mfAngle     = lA.mfAngle * lfWa + lB.mfAngle * lfWb;
        mfSharpness = lA.mfSharpness * lfWa + lB.mfSharpness * lfWb;
        mv2Amount = lA.mv2Amount * lfWa + lB.mv2Amount * lfWb;
        mv2Centre = lA.mv2Centre * lfWa + lB.mv2Centre * lfWb;
        mv4InnerColour = lA.mv4InnerColour * lfWa + lB.mv4InnerColour * lfWb;
        mv4OuterColour = lA.mv4OuterColour * lfWa + lB.mv4OuterColour * lfWb;
    }
    // DWARF :168, X360 sub_823F3758 (called by EvalEffectData<VignetteData> @0x823F9F6C).
    void SetToBlend(const VignetteData& lA, f32 lfWa,
                    const VignetteData& lB, f32 lfWb,
                    const VignetteData& lC, f32 lfWc,
                    const VignetteData& lD, f32 lfWd)
    {
        mfAngle     = lA.mfAngle * lfWa + lB.mfAngle * lfWb
                    + lC.mfAngle * lfWc + lD.mfAngle * lfWd;
        mfSharpness = lA.mfSharpness * lfWa + lB.mfSharpness * lfWb
                    + lC.mfSharpness * lfWc + lD.mfSharpness * lfWd;
        mv2Amount = lA.mv2Amount * lfWa + lB.mv2Amount * lfWb
            + lC.mv2Amount * lfWc + lD.mv2Amount * lfWd;
        mv2Centre = lA.mv2Centre * lfWa + lB.mv2Centre * lfWb
            + lC.mv2Centre * lfWc + lD.mv2Centre * lfWd;
        mv4InnerColour = lA.mv4InnerColour * lfWa + lB.mv4InnerColour * lfWb
            + lC.mv4InnerColour * lfWc + lD.mv4InnerColour * lfWd;
        mv4OuterColour = lA.mv4OuterColour * lfWa + lB.mv4OuterColour * lfWb
            + lC.mv4OuterColour * lfWc + lD.mv4OuterColour * lfWd;
    }
};

struct DepthOfFieldData
{
    static const f32 kfDefNearPlane;     // flt_820A3AA4
    static const f32 kfDefFocalPlane;    // flt_820A3AA8
    static const f32 kfDefFocalPlane2;   // flt_820A3AAC
    static const f32 kfDefFarPlane;      // flt_820A3AB0

    f32 mfNearPlane;
    f32 mfFocalPlane;
    f32 mfFocalPlane2;
    f32 mfFarPlane;
    // The five floats DWARF declares (h:181..185), 20 bytes: ARTIST copies the struct as five
    // words (PfxContainer<DepthOfFieldData>::Add 0x824F6CC8 `li r10,5; mtctr`) and the GUI
    // container's weight follows it at +0x14 (0x824F6CB8). The frame's following BlurData is
    // 16-byte aligned by its Vector2 members, so BrnEffectsFrame keeps its layout.
    f32 mfDofAmount;

    void Construct()
    {
        mfNearPlane = kfDefNearPlane;
        mfFocalPlane = kfDefFocalPlane;
        mfFocalPlane2 = kfDefFocalPlane2;
        mfFarPlane = kfDefFarPlane;
        // A literal: the DWARF declares no default for the amount and ARTIST stores the 1.0 of the
        // global pool (0x82001C98 at 0x82279310).
        mfDofAmount = 1.0f;
    }

    // DWARF :210 / :217. Both were inlined on X360 -- recovered from
    // EvalEffectData<DepthOfFieldData> @0x823FA230 (2-way) and @0x823FA150 (4-way).
    // ⭐ They blend the FOUR PLANES ONLY: neither expansion touches mfDofAmount (the 2-way
    // reads/writes 0x90,0x94,0x98,0x9C of the frame and nothing at 0xA0), and the fold-in
    // at 0x823FA31C likewise writes only lRes+0,+4,+8,+0xC.
    // @0x82678158 -- the ASSET-KEYED Construct (the depthoffieldasset collection named by a PFX group). Body in BrnEffectsData.cpp.
    void Construct(const u64& lruAssetKey);
    // Header-inline (DWARF :210 / :217): ARTIST holds no copy of either and inlines them in
    // two unity TUs, EvalEffectData<DepthOfFieldData> (BrnGraphicsUnity) and
    // PfxContainer<DepthOfFieldData>::Add 0x824F6CEC (BrnGuiUnity). DWARF parameter names
    // (_compile/BrnGuiUnity.cpp).
    void SetToBlend(const DepthOfFieldData& lValue0, f32 lfWeight0,
                    const DepthOfFieldData& lValue1, f32 lfWeight1)
    {
        mfNearPlane   = lValue0.mfNearPlane * lfWeight0 + lValue1.mfNearPlane * lfWeight1;
        mfFocalPlane  = lValue0.mfFocalPlane * lfWeight0 + lValue1.mfFocalPlane * lfWeight1;
        mfFocalPlane2 = lValue0.mfFocalPlane2 * lfWeight0 + lValue1.mfFocalPlane2 * lfWeight1;
        mfFarPlane    = lValue0.mfFarPlane * lfWeight0 + lValue1.mfFarPlane * lfWeight1;
    }
    void SetToBlend(const DepthOfFieldData& lValue0, f32 lfWeight0,
                    const DepthOfFieldData& lValue1, f32 lfWeight1,
                    const DepthOfFieldData& lValue2, f32 lfWeight2,
                    const DepthOfFieldData& lValue3, f32 lfWeight3)
    {
        mfNearPlane   = lValue0.mfNearPlane * lfWeight0 + lValue1.mfNearPlane * lfWeight1
                      + lValue2.mfNearPlane * lfWeight2 + lValue3.mfNearPlane * lfWeight3;
        mfFocalPlane  = lValue0.mfFocalPlane * lfWeight0 + lValue1.mfFocalPlane * lfWeight1
                      + lValue2.mfFocalPlane * lfWeight2 + lValue3.mfFocalPlane * lfWeight3;
        mfFocalPlane2 = lValue0.mfFocalPlane2 * lfWeight0 + lValue1.mfFocalPlane2 * lfWeight1
                      + lValue2.mfFocalPlane2 * lfWeight2 + lValue3.mfFocalPlane2 * lfWeight3;
        mfFarPlane    = lValue0.mfFarPlane * lfWeight0 + lValue1.mfFarPlane * lfWeight1
                      + lValue2.mfFarPlane * lfWeight2 + lValue3.mfFarPlane * lfWeight3;
    }
};

struct BlurData
{
    static const f32 kfDefOpacity;             // flt_820A3AB4
    static const f32 kfDefVelocity;            // flt_820A3AB8
    static const f32 kfDefSharpness;           // flt_820A3ABC
    static const f32 kfDefNoise;               // flt_820A3AC0
    static const f32 kfDefAngle;               // flt_820A3AC4
    static const Vector2 kv2DefBlendAmount;    // unk_82FFAFC0  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector2 kv2DefBlurAmount;     // unk_82FFAE90  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector2 kv2DefBlendCentre;    // unk_82FFB030  (defined in BrnEffectsData.cpp from the CRT static-init dump)
    static const Vector2 kv2DefBlurCentre;     // unk_82FFB180  (defined in BrnEffectsData.cpp from the CRT static-init dump)

    f32 mfOpacity;
    f32 mfVelocity;
    f32 mfSharpness;
    f32 mfNoise;
    f32 mfAngle;
    u8  mPad14[12];
    Vector2 mv2BlendAmount;
    Vector2 mv2BlurAmount;
    Vector2 mv2BlendCentre;
    Vector2 mv2BlurCentre;

    void Construct()
    {
        mfOpacity = kfDefOpacity;
        mfVelocity = kfDefVelocity;
        mfSharpness = kfDefSharpness;
        mfNoise = kfDefNoise;
        mfAngle = kfDefAngle;
        mv2BlendAmount = kv2DefBlendAmount;
        mv2BlurAmount = kv2DefBlurAmount;
        mv2BlendCentre = kv2DefBlendCentre;
        mv2BlurCentre = kv2DefBlurCentre;
    }

    // DWARF :260, X360 @0x823F3A50.
    // @0x826781C8 -- the ASSET-KEYED Construct (the b4blurasset collection named by a PFX group). Body in BrnEffectsData.cpp.
    void Construct(const u64& lruAssetKey);
    void SetToBlend(const BlurData& lA, f32 lfWa,
                    const BlurData& lB, f32 lfWb)
    {
        mfOpacity   = lA.mfOpacity * lfWa + lB.mfOpacity * lfWb;
        mfVelocity  = lA.mfVelocity * lfWa + lB.mfVelocity * lfWb;
        mfSharpness = lA.mfSharpness * lfWa + lB.mfSharpness * lfWb;
        mfNoise     = lA.mfNoise * lfWa + lB.mfNoise * lfWb;
        mfAngle     = lA.mfAngle * lfWa + lB.mfAngle * lfWb;
        mv2BlendAmount = lA.mv2BlendAmount * lfWa + lB.mv2BlendAmount * lfWb;
        mv2BlurAmount = lA.mv2BlurAmount * lfWa + lB.mv2BlurAmount * lfWb;
        mv2BlendCentre = lA.mv2BlendCentre * lfWa + lB.mv2BlendCentre * lfWb;
        mv2BlurCentre = lA.mv2BlurCentre * lfWa + lB.mv2BlurCentre * lfWb;
    }
    // DWARF :267, X360 sub_823F3C30 (called by EvalEffectData<BlurData> @0x823FA540).
    void SetToBlend(const BlurData& lA, f32 lfWa,
                    const BlurData& lB, f32 lfWb,
                    const BlurData& lC, f32 lfWc,
                    const BlurData& lD, f32 lfWd)
    {
        mfOpacity   = lA.mfOpacity * lfWa + lB.mfOpacity * lfWb
                    + lC.mfOpacity * lfWc + lD.mfOpacity * lfWd;
        mfVelocity  = lA.mfVelocity * lfWa + lB.mfVelocity * lfWb
                    + lC.mfVelocity * lfWc + lD.mfVelocity * lfWd;
        mfSharpness = lA.mfSharpness * lfWa + lB.mfSharpness * lfWb
                    + lC.mfSharpness * lfWc + lD.mfSharpness * lfWd;
        mfNoise     = lA.mfNoise * lfWa + lB.mfNoise * lfWb
                    + lC.mfNoise * lfWc + lD.mfNoise * lfWd;
        mfAngle     = lA.mfAngle * lfWa + lB.mfAngle * lfWb
                    + lC.mfAngle * lfWc + lD.mfAngle * lfWd;
        mv2BlendAmount = lA.mv2BlendAmount * lfWa + lB.mv2BlendAmount * lfWb
            + lC.mv2BlendAmount * lfWc + lD.mv2BlendAmount * lfWd;
        mv2BlurAmount = lA.mv2BlurAmount * lfWa + lB.mv2BlurAmount * lfWb
            + lC.mv2BlurAmount * lfWc + lD.mv2BlurAmount * lfWd;
        mv2BlendCentre = lA.mv2BlendCentre * lfWa + lB.mv2BlendCentre * lfWb
            + lC.mv2BlendCentre * lfWc + lD.mv2BlendCentre * lfWd;
        mv2BlurCentre = lA.mv2BlurCentre * lfWa + lB.mv2BlurCentre * lfWb
            + lC.mv2BlurCentre * lfWc + lD.mv2BlurCentre * lfWd;
    }
};

struct TintData
{
    // ⭐ THE SUSPECT RAISED 2026-08-15 IS PAID OFF (post-fx step 10, group tintdata).
    // DWARF BrnEffectsData.h:275 types this member
    //     rw::graphics::postfx::ColourCube * mpColourCube;
    // -- a REAL POINTER, 4 bytes on the console and 8 on the host. Modelling it as the raw
    // guest word forced BrnGraphics::EffectsArbitrator::EvalTint to cast a 32-bit guest int to
    // a host ColourCube* and hand it to the blend kernels, which is PREAMBLE rule 1 exactly.
    // It is now the pointer the DWARF declares, and that cast is gone.
    //
    // THE WIDENING IS LAYOUT-NEUTRAL AND THE static_asserts BELOW PROVE IT. TintData sits at
    // BrnEffectsFrame +0x110 (EvalTint @0x823FD62C `lwz r9, 0x110(r10)`) and TintData2d at
    // +0x120 (EvalEffectData<TintData2d> @0x823FA668 `addi r11, r11, 0x120`), i.e. the console
    // leaves 12 bytes of tail padding after the 4-byte guest pointer. On the host the pointer
    // takes 8 and the tail padding takes 8 -- same 16 bytes, same +0x120, same 496-byte frame.
    //
    // ⚠ THIS TYPE IS *NOT* WHAT THE SERIALISED KEYFRAME EMBEDS ON THE HOST. DWARF
    // BrnEnvironmentKeyframe.h:62 types the keyframe's +0x80 slot `Keyframe::TintData mTintData`
    // (the typedef at BrnEnvironmentData.h:42 is this struct), but the Keyframe is an IN-PLACE
    // 0x240-byte serialised resource whose slot must stay FOUR bytes on disk -- see the note on
    // BrnEnvironmentKeyframe.h's mpColourCube for why it keeps the console width behind a
    // CgsGraphics::Ptr32 instead of embedding this struct.
    rw::graphics::postfx::ColourCube* mpColourCube;

    void Construct()
    {
        // `stw r0, 0x110(frame)` inside BrnEffectsFrame::Construct @0x822791E8 -- a null cube,
        // which is also what BrnEnvironmentManager::GenerateEffects' default arm publishes on a
        // build whose default colour cube has not been acquired.
        mpColourCube = 0;
    }
};

struct TintData2d
{
    static const Vector4 kv4DefaultColour;   // unk_82FFB230  (defined in BrnEffectsData.cpp from the CRT static-init dump)

    Vector4 mv4Colour;

    void Construct()
    {
        mv4Colour = kv4DefaultColour;
    }

    // DWARF :314 / :321. Both inlined on X360 -- recovered from
    // EvalEffectData<TintData2d> @0x823FA7F8 (2-way) and @0x823FA700 (4-way).
    // @0x82678268 -- the ASSET-KEYED Construct (the tint2dasset collection named by a PFX group). Body in BrnEffectsData.cpp.
    void Construct(const u64& lruAssetKey);
    // 2-way (DWARF :314), header-inline as BloomData's: no ARTIST copy, inlined in
    // EvalEffectData<TintData2d> and PfxContainer<TintData2d>::Add 0x824F6DFC.
    void SetToBlend(const TintData2d& lValue0, f32 lfWeight0,
                    const TintData2d& lValue1, f32 lfWeight1)
    {
        mv4Colour = lValue0.mv4Colour * lfWeight0 + lValue1.mv4Colour * lfWeight1;
    }
    void SetToBlend(const TintData2d& lA, f32 lfWa,
                    const TintData2d& lB, f32 lfWb,
                    const TintData2d& lC, f32 lfWc,
                    const TintData2d& lD, f32 lfWd)
    {
        mv4Colour = lA.mv4Colour * lfWa + lB.mv4Colour * lfWb
            + lC.mv4Colour * lfWc + lD.mv4Colour * lfWd;
    }
};
}

namespace BrnDirector
{
namespace Camera
{
struct MotionBlurData
{
    // DWARF BrnCameraEffects.h:76 / :77; defined in BrnCameraEffects.cpp.
    static const f32 KF_DEFAULT_CAR_BLEND_AMOUNT;
    static const f32 KF_DEFAULT_WORLD_BLEND_AMOUNT;

    f32  mfCarsBlurAmount;
    f32  mfWorldBlurAmount;
    bool mbIsActive;
    bool mbIsExpensiveMotionBlur;
    u8   mPadA[2];

    void Construct();
    static MotionBlurData Interpolate(const MotionBlurData& lLhs, const MotionBlurData& lRhs, f32 lfT);

    // BrnDirector::Camera::MotionBlurData::Set @0x8220AED8 -- DWARF BrnCameraEffects.h:56,
    // `void Set(bool, bool, float32_t, float32_t)`: the two flags FIRST, then the two amounts
    // (a float argument SKIPS its GPR slot on PPC, so the asm's r4/r5 + f1/f2 IS that list).
    // It has exactly ONE caller in the whole image -- the effects module's base-frame producer,
    // BrnEffects::EffectsModule::GenerateRenderRequests @0x8227FF10 -- which is why it lands now:
    //   $ grep -rl '"name": "BrnDirector::Camera::MotionBlurData::Set"' \
    //         .ida-exports/BURNOUT_X360_ARTIST.XEX/
    //   .ida-exports/BURNOUT_X360_ARTIST.XEX/0x8227FF10.json   (the call site)
    //   .ida-exports/BURNOUT_X360_ARTIST.XEX/0x8220AED8.json   (the body)
    // Body: GameSource/Director/Camera/BrnCameraEffects.cpp (this type's compilation home).
    void Set(bool lbIsActive, bool lbIsExpensiveMotionBlur,
             f32 lfCarsBlurAmount, f32 lfWorldBlurAmount);

    // The four DWARF read accessors (BrnCameraEffects.h:59/:62/:65/:68). NONE of them exists as a
    // standalone X360 function -- the compiler inlined every use:
    //   $ grep -rlo "MotionBlurData::GetCarsBlendAmount\|MotionBlurData::GetWorldBlendAmount\|\
    //         MotionBlurData::IsActive\|MotionBlurData::IsExpensiveMotionBlur" \
    //         .ida-exports/BURNOUT_X360_ARTIST.XEX/
    //   (no hits)
    // -- so they are header inlines over the members Construct/Set already pin store-for-store,
    // exactly like the CameraEffects::GetShakeAmplitude family. They exist so the base-frame
    // producer reads the camera record BY NAME instead of by displacement.
    f32  GetCarsBlendAmount() const    { return mfCarsBlurAmount; }
    f32  GetWorldBlendAmount() const   { return mfWorldBlurAmount; }
    bool IsActive() const              { return mbIsActive; }
    bool IsExpensiveMotionBlur() const { return mbIsExpensiveMotionBlur; }
};
}
}

// BrnEffectsFrame -- one producer's post-FX contribution for one layer/slot for one frame.
// Accessor surface and bodies: every Set*/Get* below is `inline` in the class. The layout is the
// X360 one and is untouched; the offsets each accessor compiles to are pinned by
// BrnRendererModule::Render @0x8240BFA8 and the five EvalEffectData bodies -- see the
// per-specialisation asm citations in GameSource/Graphics/BrnEffectsArbitrator.cpp.
class BrnEffectsFrame
{
public:
    void Construct();

    inline void SetUseBloom(bool lbUseBloom)                 { mbUseBloom = lbUseBloom; }
    inline void SetUseVignette(bool lbUseVignette)           { mbUseVignette = lbUseVignette; }
    inline void SetUseDepthOfField(bool lbUseDepthOfField)   { mbUseDepthOfField = lbUseDepthOfField; }
    inline void SetUseBlur(bool lbUseBlur)                   { mbUseBlur = lbUseBlur; }
    inline void SetUseTint(bool lbUseTint)                   { mbUseTint = lbUseTint; }
    inline void SetUseTint2d(bool lbUseTint2d)               { mbUseTint2d = lbUseTint2d; }

    inline void SetBloomData(const BrnEffects::BloomData& lData, f32 lfWeight = 1.0f)
    { mBloomData = lData; mfBloomWeight = lfWeight; }
    inline void SetVignetteData(const BrnEffects::VignetteData& lData, f32 lfWeight = 1.0f)
    { mVignetteData = lData; mfVignetteWeight = lfWeight; }
    inline void SetDepthOfFieldData(const BrnEffects::DepthOfFieldData& lData, f32 lfWeight = 1.0f)
    { mDepthOfFieldData = lData; mfDepthOfFieldWeight = lfWeight; }
    inline void SetBlurData(const BrnEffects::BlurData& lData, f32 lfWeight = 1.0f)
    { mBlurData = lData; mfBlurWeight = lfWeight; }
    inline void SetTintData(const BrnEffects::TintData& lData, f32 lfWeight = 1.0f)
    { mTintData = lData; mfTintWeight = lfWeight; }
    inline void SetTintData2d(const BrnEffects::TintData2d& lData, f32 lfWeight = 1.0f)
    { mTintData2d = lData; mf2dTintWeight = lfWeight; }

    inline void SetLinearVelocity(Vector3::InParam lvLinear)     { mLinearVelocity = lvLinear; }
    inline void SetAngularVelocity(Vector3::InParam lvAngular)   { mAngularVelocity = lvAngular; }
    inline void SetSpeedMPH(f32 lSpeed)                          { mfSpeedMPH = lSpeed; }
    inline void SetSteering(f32 lSteering)                       { mfSteering = lSteering; }
    inline void SetCarTransform(Matrix44Affine lTransform)       { mCarTransform = lTransform; }
    inline void SetIsRacingGameplayCamera(bool lGameCamera)      { mbIsGameCamera = lGameCamera; }
    inline void SetCameraTransform(Matrix44Affine lTransform)    { mCameraTransform = lTransform; }

    inline bool GetUseBloom() const          { return mbUseBloom; }
    inline bool GetUseVignette() const       { return mbUseVignette; }
    inline bool GetUseDepthOfField() const   { return mbUseDepthOfField; }
    inline bool GetUseBlur() const           { return mbUseBlur; }
    inline bool GetUseTint() const           { return mbUseTint; }
    inline bool GetUseTint2d() const         { return mbUseTint2d; }

    inline f32 GetBloomWeight() const        { return mfBloomWeight; }
    inline f32 GetVignetteWeight() const     { return mfVignetteWeight; }
    inline f32 GetDepthOfFieldWeight() const { return mfDepthOfFieldWeight; }
    inline f32 GetBlurWeight() const         { return mfBlurWeight; }
    inline f32 GetTintWeight() const         { return mfTintWeight; }
    inline f32 Get2dTintWeight() const       { return mf2dTintWeight; }

    inline const BrnEffects::BloomData&        GetBloomData() const        { return mBloomData; }
    inline const BrnEffects::VignetteData&     GetVignetteData() const     { return mVignetteData; }
    inline const BrnEffects::DepthOfFieldData& GetDepthOfFieldData() const { return mDepthOfFieldData; }
    inline const BrnEffects::BlurData&         GetBlurData() const         { return mBlurData; }
    inline const BrnEffects::TintData&         GetTintData() const         { return mTintData; }
    inline const BrnEffects::TintData2d&       GetTintData2d() const       { return mTintData2d; }

    inline Vector3        GetLinearVelocity() const        { return mLinearVelocity; }
    inline Vector3        GetAngularVelocity() const       { return mAngularVelocity; }
    inline f32            GetSpeedMPH() const              { return mfSpeedMPH; }
    inline f32            GetSteering() const              { return mfSteering; }
    inline Matrix44Affine GetCarTransform() const          { return mCarTransform; }
    inline bool           GetIsRacingGameplayCamera() const{ return mbIsGameCamera; }
    inline Matrix44Affine GetCameraTransform() const       { return mCameraTransform; }

    // Added pair (the frame gained a MotionBlurData; EffectsArbitrator gained
    // GetMotionBlurData, DWARF BrnEffectsArbitrator.h:125). The three fields are read at
    // frame +0x1D8 / +0x1DC / +0x1E0 by BrnRendererModule::Render @0x8240BFA8 lines 398-401:
    //   v293 = *(496*internal + mapaEffectsFrames[0] + 472) * 255.0   -> mfCarsBlurAmount
    //   v294 = *(496*internal + mapaEffectsFrames[0] + 476) * 255.0   -> mfWorldBlurAmount
    //   v292 = *(496*internal + mapaEffectsFrames[0] + 480)           -> mbIsActive
    // The getter is attested by that read; the setter mirrors the Set* family and is
    // INFERRED (no console producer for it is live on PC).
    inline const BrnDirector::Camera::MotionBlurData& GetMotionBlurData() const
    { return mMotionBlurData; }
    inline void SetMotionBlurData(const BrnDirector::Camera::MotionBlurData& lData)
    { mMotionBlurData = lData; }

private:
    bool mbUseBloom;
    bool mbUseVignette;
    bool mbUseDepthOfField;
    bool mbUseBlur;
    bool mbUseTint;
    bool mbUseTint2d;
    u8   mPad6[2];

    f32 mfBloomWeight;
    f32 mfVignetteWeight;
    f32 mfDepthOfFieldWeight;
    f32 mfBlurWeight;
    f32 mfTintWeight;
    f32 mf2dTintWeight;

    BrnEffects::BloomData        mBloomData;
    BrnEffects::VignetteData     mVignetteData;
    BrnEffects::DepthOfFieldData mDepthOfFieldData;
    BrnEffects::BlurData         mBlurData;
    BrnEffects::TintData         mTintData;
    // TintData's tail padding up to TintData2d @ +0x120. The console's 4-byte cube pointer
    // leaves 12; the host's 8-byte pointer leaves 8. Sized from the host struct rather than
    // written as a literal so the two can never disagree (and the frame-stride static_assert
    // below is the backstop).
    u8                           mPad114[16 - sizeof(BrnEffects::TintData)];
    BrnEffects::TintData2d       mTintData2d;
    Matrix44Affine               mCarTransform;
    Matrix44Affine               mCameraTransform;
    // DWARF types these two `rw::math::Vector3`; the tree had them as Vector4. Same 16-byte
    // alignas(16) storage, so the layout is unchanged -- the change is so the arbitrator's `Vector3
    // GetLinearVelocity() const` (DWARF BrnEffectsArbitrator.h:110) has the type it is declared
    // with.
    Vector3            mLinearVelocity;
    Vector3            mAngularVelocity;
    f32                          mfSpeedMPH;
    f32                          mfSteering;
    BrnDirector::Camera::MotionBlurData mMotionBlurData;
    bool                         mbIsGameCamera;
};

CGS_STATIC_ASSERT((sizeof(Vector2) == 16), "Vector2 layout drift");
CGS_STATIC_ASSERT((sizeof(Vector3) == 16), "Vector3 layout drift");
CGS_STATIC_ASSERT((sizeof(Vector4) == 16), "Vector4 layout drift");
CGS_STATIC_ASSERT((sizeof(Matrix44Affine) == 64), "Matrix44Affine layout drift");
CGS_STATIC_ASSERT((sizeof(BrnEffects::BloomData) == 32), "BloomData layout drift");
CGS_STATIC_ASSERT((sizeof(BrnEffects::VignetteData) == 80), "VignetteData layout drift");
CGS_STATIC_ASSERT((sizeof(BrnEffects::DepthOfFieldData) == 20), "DepthOfFieldData layout drift");
CGS_STATIC_ASSERT((sizeof(BrnEffects::BlurData) == 96), "BlurData layout drift");
// ONE POINTER, whatever the target's pointer is (guest 4, host 8) -- DWARF BrnEffectsData.h:275.
// The 496-byte frame stride below is what actually pins the layout; this pins the member set.
CGS_STATIC_ASSERT((sizeof(BrnEffects::TintData) == sizeof(rw::graphics::postfx::ColourCube*)),
              "TintData layout drift");
CGS_STATIC_ASSERT((sizeof(BrnEffects::TintData2d) == 16), "TintData2d layout drift");
CGS_STATIC_ASSERT((sizeof(BrnDirector::Camera::MotionBlurData) == 12), "MotionBlurData layout drift");
// The frame stride the whole subsystem is addressed with: every X360 frame address is
// `496 * (2*slot + internal) + mapaEffectsFrames[layer]` (e.g. EvalTint @0x823FD614
// `mulli r10, r10, 0x1F0`). Pin it so a member edit that changes the stride fails here
// instead of silently mis-indexing.
CGS_STATIC_ASSERT((sizeof(BrnEffectsFrame) == 496), "BrnEffectsFrame stride drift (X360 0x1F0)");

// BrnEffectsFrame::Construct is defined at its DWARF home, GameSource/Effects/BrnEffectsFrame.cpp:36 (an ARTIST
// BrnEffectsUnity member), not in this header.
