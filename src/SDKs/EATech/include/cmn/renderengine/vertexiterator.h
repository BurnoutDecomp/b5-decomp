#pragma once

#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/vertexbuffer.h"             // VertexBuffer::BatchIterator
#include "SDKs/RenderEngineClub/MAIN/components/src/states/vertexdescriptor.h"  // VertexDescriptorData

// DWARF cmn/renderengine/vertexiterator.h:59. Only the two-element iterator is declared here: it is the one
// PfxHelper::PfxHelper (rwgpfxhelper.cpp:138 `typedef VertexIterator2<VertexTypeFloat3, VertexTypeFloat2>
// QuadVertexIterator`) and Vignette::Vignette (rwgpfxvignette.cpp) write their quad vertices through. The wider
// iterators (VertexIterator3 .. 5) come with their users.
namespace renderengine
{
    template<class DT1, class DT2>
    class VertexIterator2 : public VertexIteratorBaseClass
    {
    public:
        // :61 -- each element writes through its own single-element iterator over the shared cursor.
        template<class ST1, class ST2>
        void Write(const ST1& val1, const ST2& val2)
        {
            reinterpret_cast<VertexIterator<DT1>*>(this)->Write<ST1>(val1);
            reinterpret_cast<VertexIterator<DT2>*>(this)->Write<ST2>(val2);
        }

        // :71
        static u32 GetStride() { return sizeof(DT1) + sizeof(DT2); }
    };

    // DWARF vertexiterator.h:80, Write :83, GetStride :96.
    template<class DT1, class DT2, class DT3>
    class VertexIterator3 : public VertexIteratorBaseClass
    {
    public:
        template<class ST1, class ST2, class ST3>
        void Write(const ST1& val1, const ST2& val2, const ST3& val3)
        {
            reinterpret_cast<VertexIterator<DT1>*>(this)->Write<ST1>(val1);
            reinterpret_cast<VertexIterator<DT2>*>(this)->Write<ST2>(val2);
            reinterpret_cast<VertexIterator<DT3>*>(this)->Write<ST3>(val3);
        }

        static u32 GetStride() { return sizeof(DT1) + sizeof(DT2) + sizeof(DT3); }
    };

    // The four-element form of the same header (DWARF VertexIterator4). ARTIST 0x823FAA00 is the corona renderer's
    // Write<Vector4, Vector3, Vector4, RGBA8>.
    template<class DT1, class DT2, class DT3, class DT4>
    class VertexIterator4 : public VertexIteratorBaseClass
    {
    public:
        template<class ST1, class ST2, class ST3, class ST4>
        void Write(const ST1& val1, const ST2& val2, const ST3& val3, const ST4& val4)
        {
            reinterpret_cast<VertexIterator<DT1>*>(this)->Write<ST1>(val1);
            reinterpret_cast<VertexIterator<DT2>*>(this)->Write<ST2>(val2);
            reinterpret_cast<VertexIterator<DT3>*>(this)->Write<ST3>(val3);
            reinterpret_cast<VertexIterator<DT4>*>(this)->Write<ST4>(val4);
        }

        static u32 GetStride() { return sizeof(DT1) + sizeof(DT2) + sizeof(DT3) + sizeof(DT4); }
    };

    // DWARF cmn/renderengine/vertexiterator.h:687: walks one element of a locked vertex buffer by the stream stride its
    // descriptor stores. ARTIST has no copy of its own: CgsGraphics::OcclusionCullManager::Construct expands it at
    // 0x827F2274..0x827F22B0, the only use.
    struct StrideVertexIterator : public VertexIteratorBaseClass
    {
    public:
        StrideVertexIterator(const VertexDescriptor& vbDesc) : m_vbDesc(vbDesc) {}   // :689

        void* GetBuffer() { return m_dest; }   // :694

        // :700. The stride bytes follow the element table (0x827F2294..0x827F22AC).
        u32 GetStride() const { return reinterpret_cast<const VertexDescriptorData&>(m_vbDesc).GetElementStrides()[0]; }

        // :706. The locked memory plus the element's offset in its vertex (0x827F227C, 0x827F2280).
        void RestartAtElementOffset(const VertexBuffer::BatchIterator& batchIt, u32 elementIndex)
        {
            m_dest = static_cast<u8*>(batchIt.GetLockedBuffer())
                + reinterpret_cast<const VertexDescriptorData&>(m_vbDesc).maElements[elementIndex].muOffset;
        }

        void Increment() { m_dest = static_cast<u8*>(m_dest) + GetStride(); }   // :713

    protected:
        const VertexDescriptor& m_vbDesc;   // :728
    };
}