// ShadedRotatingRenderMethod::BuildQuad, ARTIST 0x8291E150. Xenon-only: the PS3 build renders these particles on the SPU
// and its DWARF has no shape for the class, so its member, parameter and local names are ours.
#include "GameSource/Effects/Particles/Native/ShadedRotatingRenderMethod.h"
#include "GameSource/Effects/Particles/Native/BrnSimpleParticleArray.h"   // CB4Particle
#include "GameShared/GameClasses/Numeric/CgsTrig.h"
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"

namespace BrnParticle
{
namespace Native
{
    namespace
    {
        // Clamp to [0, 1], scale to a byte and pack: ARTIST expands it once per corner (0x8291E334..0x8291E3F8). The 255.0f
        // (0x82010C20) goes through the stack each time.
        inline renderengine::RGBA8 ConvertColour(rw::math::vpu::Vector4::InParam lColour)
        {
            union
            {
                u32                             mauChannels[4];
                rw::math::vpl::VectorIntrinsic  mVector;
            } lConversionUnion;
            const rw::math::vpu::Vector4 lClamped = rw::math::vpu::Min(rw::math::vpu::Max(lColour, rw::math::vpu::Vector4(__vspltisw(0))),
                                                                      rw::math::vpu::GetVector4_One());
            lConversionUnion.mVector = rw::math::vpl::VecConvertFloatToUnsignedFixedPoint<0>((lClamped * rw::math::vpu::VecFloat(255.0f)).mV);
            return renderengine::RGBA8(static_cast<u8>(lConversionUnion.mauChannels[0]), static_cast<u8>(lConversionUnion.mauChannels[1]),
                                       static_cast<u8>(lConversionUnion.mauChannels[2]), static_cast<u8>(lConversionUnion.mauChannels[3]));
        }
    }

    void ShadedRotatingRenderMethod::BuildQuad(rw::math::vpu::Vector4*              lpaPositions,
                                               renderengine::RGBA8*                 lpaColours,
                                               const CB4Particle&                   lrParticle,
                                               const rw::math::vpu::Matrix44Affine& /*lrViewMatrix*/,
                                               rw::math::vpu::Vector4::InParam      lPosition,
                                               rw::math::vpu::Vector4::InParam      lSize,
                                               rw::math::vpu::Vector4               lColour,
                                               rw::math::vpu::VecFloat::InParam     lAge,
                                               rw::math::vpu::VecFloat::InParam     lAlpha) const
    {
        lColour.SetW(lAlpha);

        const rw::math::vpu::Vector4 lSinCos = CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos(
            lrParticle.mVelocityRotation.GetPlus() * lAge);
        const rw::math::vpu::Vector4 lScaledSinCos = lSinCos * mCornerScale;
        const rw::math::vpu::VecFloat lScaledSin = lScaledSinCos.GetX();
        const rw::math::vpu::VecFloat lScaledCos = lScaledSinCos.GetY();
        lpaPositions[0] = rw::math::vpu::Vector4(rw::math::vpu::Vector3(-lScaledSin, lScaledCos, rw::math::vpu::GetVecFloat_Zero()).mV);
        lpaPositions[1] = rw::math::vpu::Vector4(rw::math::vpu::Vector3(lScaledCos, lScaledSin, rw::math::vpu::GetVecFloat_Zero()).mV);
        lpaPositions[2] = -lpaPositions[0];
        lpaPositions[3] = -lpaPositions[1];

        lpaPositions[0] *= lSize;
        lpaPositions[1] *= lSize;
        lpaPositions[2] *= lSize;
        lpaPositions[3] *= lSize;
        lpaPositions[0] += lPosition;
        lpaPositions[1] += lPosition;
        lpaPositions[2] += lPosition;
        lpaPositions[3] += lPosition;

        const rw::math::vpu::Vector4 lSinRange = mvLightingRange * lSinCos.GetX();
        const rw::math::vpu::Vector4 lCosRange = mvLightingRange * lSinCos.GetY();
        // The four products come before the first conversion (0x8291E314..0x8291E330). Same instructions as ARTIST's from here back
        // to the start; still different: their order around the three sign masks (0x8291E1A4..0x8291E1D0) and the last pack.
        rw::math::vpu::Vector4 laShades[4];
        laShades[1] = lColour * (mvLightingBase + lSinRange);
        laShades[0] = lColour * (mvLightingBase + lCosRange);
        laShades[2] = lColour * (mvLightingBase - lCosRange);
        laShades[3] = lColour * (mvLightingBase - lSinRange);
        lpaColours[1] = ConvertColour(laShades[1]);
        lpaColours[0] = ConvertColour(laShades[0]);
        lpaColours[2] = ConvertColour(laShades[2]);
        lpaColours[3] = ConvertColour(laShades[3]);
    }
}
}
