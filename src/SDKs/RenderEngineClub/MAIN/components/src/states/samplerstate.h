#pragma once

#include "types.hpp"
#include <xtl.h>
#include "rw/rwcore_structs.h"

// Shared declarations for the existing ARTIST sampler producer and its callers.
// Legacy member names are retained; the original byte stores define the layout.
namespace renderengine
{
    struct ResourceDescriptorEntry;

    class SamplerState
    {
    public:
        f32 mfMipLodBias;
        f32 mfAnisotropyBias;
        u8  mu8AddressU;
        u8  mu8AddressV;
        u8  mu8AddressW;
        u8  mu8ClampPolicy;
        u8  mu8MipFilter;
        u8  mu8HGradientExpBias;
        u8  mu8VGradientExpBias;
        u8  mu8BorderColor;
        u8  mbForceBCWToMax;
        u8  mu8TrilinearClamp;
        u8  mu8MinFilter;
        u8  mu8MinFilterZ;
        u8  mu8MagFilter;
        u8  mu8MagFilterZ;
        u8  mbSeparateZFilterEnable;
        u8  mu8MaxAnisotropy;
        u8  mu8MaxMipLevel;
        u8  mu8MinMipLevel;
        u8  mbState26;
        u8  mu8Pad27;
        u32 muInitialized;


        // Native sampler values, passed through to the XDK render-state setters.
        enum FilterMode
        {
            FILTERMODE_NEAREST = D3DTEXF_POINT,
            FILTERMODE_LINEAR = D3DTEXF_LINEAR,
            FILTERMODE_NONE = D3DTEXF_NONE,
            FILTERMODE_FORCEENUMSIZEINT = 0x7FFFFFFF
        };

        enum AddressingMode
        {
            ADDRESSINGMODE_WRAP = D3DTADDRESS_WRAP,
            ADDRESSINGMODE_CLAMP = D3DTADDRESS_CLAMP,
            ADDRESSINGMODE_FORCEENUMSIZEINT = 0x7FFFFFFF
        };

        struct Parameters
        {
            Parameters()
            {
                muAddressU = ADDRESSINGMODE_WRAP;
                muAddressV = ADDRESSINGMODE_WRAP;
                muAddressW = ADDRESSINGMODE_WRAP;
                muMagFilter = FILTERMODE_NEAREST;
                muMinFilter = FILTERMODE_NEAREST;
                muMipFilter = FILTERMODE_NONE;
                muMagFilterZ = 0;
                muMinFilterZ = 0;
                muMinMipLevel = 13;
                muMaxMipLevel = 0;
                muMaxAnisotropy = 1;
                mfMipLodBias = 0.0f;
                mfAnisotropyBias = 0.0f;
                miHGradientExpBias = 0;
                miVGradientExpBias = 0;
                muTrilinearThreshold = 0;
                mbWhiteBorder = 0;
                mbSeparateZFilterEnable = 0;
                mbWhiteBorderW = 0;
                mbPointBorderEnable = 1;
                mbUnidentified44 = 1;
            }

            void SetAddressU(AddressingMode leMode) { muAddressU = leMode; }
            void SetAddressV(AddressingMode leMode) { muAddressV = leMode; }
            void SetAddressW(AddressingMode leMode) { muAddressW = leMode; }
            void SetMagFilter(FilterMode leMode) { muMagFilter = leMode; }
            void SetMinFilter(FilterMode leMode) { muMinFilter = leMode; }
            void SetMipFilter(FilterMode leMode) { muMipFilter = leMode; }
            // DWARF stateparams.h:68 / :69 / :70.
            void SetMaxMipLevel(u32 luLevel) { muMaxMipLevel = luLevel; }
            void SetMinMipLevel(u32 luLevel) { muMinMipLevel = luLevel; }
            void SetMaxAnisotropy(u32 luAnisotropy) { muMaxAnisotropy = luAnisotropy; }

            u32 muAddressU, muAddressV, muAddressW;
            u32 muMagFilter, muMinFilter, muMipFilter, muMagFilterZ, muMinFilterZ;
            u32 muMinMipLevel, muMaxMipLevel, muMaxAnisotropy;
            f32 mfMipLodBias, mfAnisotropyBias;
            s32 miHGradientExpBias, miVGradientExpBias;
            u32 muTrilinearThreshold;
            u8 mbWhiteBorder, mbSeparateZFilterEnable, mbWhiteBorderW;
            u8 mbPointBorderEnable, mbUnidentified44;
        };

        static rw::ResourceDescriptor GetResourceDescriptor(const Parameters& lrParameters);
        static SamplerState* Initialize(const rw::Resource& lrResource, const Parameters& lrParams);
    };

    CGS_STATIC_ASSERT((sizeof(SamplerState) == 0x20), "Original sampler runtime block");
    CGS_STATIC_ASSERT((sizeof(SamplerState::Parameters) == 0x48), "Original parameter prefix");
}
