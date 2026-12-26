#pragma once

#include "types.hpp"
#include <vectorintrinsics.h>
#include "rw/math/vpu/types.h"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"   // rw::math::fpu::Vector2Template
#include "SDKs/EATech/include/cmn/renderengine/types.h"  // RGBA8   // rw::math::vpu::Vector3 / Vector2

// The X360 half of renderengine's vertex iterators. DWARF's driver header (ps3 drvvertexiterator.h, the same
// declarations on every platform) gives VertexIteratorBaseClass (:57) one protected `void * m_dest` (:67) and
// SetBuffer (:59); VertexIterator<DT> (:76) with `Write<ST>` (:80) and `GetStride` (:103); and the vpu overloads
// Write<Vector3> (:272, locals v / permFlags / vbData on PS3) and Write<Vector2> (:218). The Xenon bodies below
// are what ARTIST's PfxHelper::PfxHelper 0x82408348 shows for them (0x82408498..0x824085AC): the lane is splatted
// (vspltw) and stored with stvewx at `m_dest + 4n`, so a vertex writes the three position words at +4 / +8 / +12
// of a cursor that BeginBatch seeded one word behind the buffer (lwz 0xC0(r1) ; addi r11,r11,-4).
namespace renderengine
{
    // DWARF drvvertexiterator.h:57.
    class VertexIteratorBaseClass
    {
    public:
        // :59. ARTIST 0x82408498: the cursor starts at the locked buffer minus one word.
        void SetBuffer(void* const lpBuffer)
        {
            m_dest = reinterpret_cast<u8*>(lpBuffer) - 4;
        }

    protected:
        void* m_dest;   // :67
    };

    // The element types (DWARF names; sizes from the FLOAT3 / FLOAT2 stream formats).
    class VertexTypeFloat2
    {
        u8 pad[8];
    };

    class VertexTypeFloat3
    {
        u8 pad[12];
    };

    class VertexTypeFloat4
    {
        u8 pad[16];
    };

    // The packed colour element. DWARF is the PS3 build's and calls it VertexTypePS3Color; ARTIST's own symbol is cut before
    // this name (0x8227C2E8).
    class VertexTypePS3Color
    {
        u8 pad[4];
    };

    // DWARF drvvertexiterator.h:76.
    template<class DT>
    class VertexIterator : public VertexIteratorBaseClass
    {
    public:
        template<typename ST>
        void Write(const ST& val);   // :80

        static u32 GetStride() { return sizeof(DT); }   // :103
    };

    // DWARF drvvertexiterator.h:272. Position: x at +4, y at +8, z at the advanced cursor (ARTIST
    // 0x824084EC / 0x824084F0 / 0x824084F4: stvewx v12, r11, r28 ; v13, r11, r9 ; v0, 0, r8 with r8 = r11 + 12).
    template<> template<>
    inline void VertexIterator<VertexTypeFloat3>::Write<rw::math::vpu::Vector3>(const rw::math::vpu::Vector3& val)
    {
        const __vector4 v = val.mV;   // DWARF :276 `v`: ARTIST loads the vector once (lvx128 @0x824084B8)
        __stvewx(__vspltw(v, 0), static_cast<u8*>(m_dest) + 4, 0);
        __stvewx(__vspltw(v, 1), static_cast<u8*>(m_dest) + 8, 0);
        __stvewx(__vspltw(v, 2), static_cast<u8*>(m_dest) + 12, 0);
        m_dest = static_cast<u8*>(m_dest) + 12;
    }

    // DWARF drvvertexiterator.h:218. UV: u at +4, v at the advanced cursor (ARTIST 0x8240850C / 0x82408514).
    template<> template<>
    inline void VertexIterator<VertexTypeFloat2>::Write<rw::math::vpu::Vector2>(const rw::math::vpu::Vector2& val)
    {
        // The Xenon body reads the parameter for each lane: ARTIST forms the caller's sum before the position's first
        // store (0x82402170 against 0x82402174). DWARF's v, permFlags and vbData (:222) belong to the PS3 permute.
        __stvewx(__vspltw(val.mV, 0), static_cast<u8*>(m_dest) + 4, 0);
        __stvewx(__vspltw(val.mV, 1), static_cast<u8*>(m_dest) + 8, 0);
        m_dest = static_cast<u8*>(m_dest) + 8;
    }

    // ARTIST 0x8227C2F0..0x8227C34C: the cursor is read again for every lane, then advanced.
    template<> template<>
    inline void VertexIterator<VertexTypeFloat4>::Write<rw::math::vpu::Vector4>(const rw::math::vpu::Vector4& val)
    {
        const __vector4 v = val.mV;
        __stvewx(__vspltw(v, 0), m_dest, 4);
        __stvewx(__vspltw(v, 1), m_dest, 8);
        __stvewx(__vspltw(v, 2), m_dest, 12);
        __stvewx(__vspltw(v, 3), m_dest, 16);
        m_dest = static_cast<u8*>(m_dest) + 16;
    }

    // ARTIST 0x8227C348..0x8227C358; DWARF drvvertexiterator.h:580.
    template<> template<>
    inline void VertexIterator<VertexTypePS3Color>::Write<RGBA8>(const RGBA8& rgba)
    {
        const RGBA8 v = rgba;
        m_dest = static_cast<u8*>(m_dest) + 4;
        *static_cast<RGBA8*>(m_dest) = v;
    }

    // DWARF drvvertexiterator.h:80, Write<rw::math::fpu::Vector2U_32>. ARTIST 0x8291E5C8..0x8291E5EC.
    template<> template<>
    inline void VertexIterator<VertexTypeFloat2>::Write<rw::math::fpu::Vector2Template<f32> >(const rw::math::fpu::Vector2Template<f32>& val)
    {
        const f32 lfX = val.x;
        m_dest = static_cast<u8*>(m_dest) + 4;
        *static_cast<f32*>(m_dest) = lfX;
        const f32 lfY = val.y;
        m_dest = static_cast<u8*>(m_dest) + 4;
        *static_cast<f32*>(m_dest) = lfY;
    }
}