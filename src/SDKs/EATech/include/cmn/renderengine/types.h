#pragma once

#include "types.hpp"
#include "rw/core/base/detail/hosttype.h"   // rw::RGBA, for RGBA8(const RGBA &)
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"   // RGBA32 is a Vector4

namespace renderengine
{
    // DWARF cmn/renderengine/types.h:76. ARTIST82282414..8228245C packs the
    // four channels into this word before passing its address to the writer.
    // A class: ARTIST mangles it VRGBA8 (0x8227C2E8).
    class RGBA8
    {
    public:
        // DWARF types.h:79..:82.
        static const u32 RedShift   = 24;
        static const u32 GreenShift = 16;
        static const u32 BlueShift  = 8;
        static const u32 AlphaShift = 0;

        // DWARF types.h:92 (it had no body here; no store, like rw::RGBA's default constructor).
        RGBA8() {}

        RGBA8(u8 r, u8 g, u8 b, u8 a)
            : m_rgba((static_cast<u32>(r) << 24) |
                     (static_cast<u32>(g) << 16) |
                     (static_cast<u32>(b) << 8) | static_cast<u32>(a))
        {
        }

        // DWARF types.h:107. Repacks rw::RGBA's native word (red in the low byte, alpha on top) into the vertex
        // word (red on top, alpha in the low byte): ARTIST 0x82800380..0x828003A8 swizzles each channel through
        // the shifts above.
        RGBA8(const rw::RGBA& lrColour)
            : m_rgba((static_cast<u32>(lrColour.GetRed()) << RedShift) |
                     (static_cast<u32>(lrColour.GetGreen()) << GreenShift) |
                     (static_cast<u32>(lrColour.GetBlue()) << BlueShift) |
                     (static_cast<u32>(lrColour.GetAlpha()) << AlphaShift))
        {
        }

        // DWARF types.h:136 / :155 / :168 / :175 / :181 (header-inline: ARTIST expands them at every use).
        u8   GetRed() const   { return static_cast<u8>(m_rgba >> RedShift); }
        u8   GetGreen() const { return static_cast<u8>(m_rgba >> GreenShift); }
        u8   GetBlue() const  { return static_cast<u8>(m_rgba >> BlueShift); }
        u8   GetAlpha() const { return static_cast<u8>(m_rgba >> AlphaShift); }
        void SetAlpha(u8 lu8Alpha)
        {
            m_rgba &= ~(0xFFu << AlphaShift);
            m_rgba |= (static_cast<u32>(lu8Alpha) << AlphaShift);
        }

    private:
        u32 m_rgba;
    };

    CGS_STATIC_ASSERT((sizeof(RGBA8) == 4), "ARTIST packed color word");
    CGS_STATIC_ASSERT((__alignof(RGBA8) == 4), "ARTIST packed color alignment");

    // DWARF cmn/renderengine/types.h:207: a floating-point colour, a Vector4 with named channels. Only the
    // four-float constructor (:209) and the channel accessors (:215..:257) are declared; BrnRendererModule's
    // clear colours build one before ClearColorParameters::SetColor (DWARF's call list for
    // BeginQuarterResBuffer: RGBA32::RGBA32, then SetColor).
    struct RGBA32 : public rw::math::vpu::Vector4
    {
        RGBA32(f32 lfRed, f32 lfGreen, f32 lfBlue, f32 lfAlpha)
            : rw::math::vpu::Vector4(lfRed, lfGreen, lfBlue, lfAlpha)
        {
        }

        rw::math::vpu::VecFloatRefX       Red()         { return X(); }
        rw::math::vpu::VecFloatRefY       Green()       { return Y(); }
        rw::math::vpu::VecFloatRefZ       Blue()        { return Z(); }
        rw::math::vpu::VecFloatRefW       Alpha()       { return W(); }
        const rw::math::vpu::VecFloatRefX Red() const   { return X(); }
        const rw::math::vpu::VecFloatRefY Green() const { return Y(); }
        const rw::math::vpu::VecFloatRefZ Blue() const  { return Z(); }
        const rw::math::vpu::VecFloatRefW Alpha() const { return W(); }
    };
}
