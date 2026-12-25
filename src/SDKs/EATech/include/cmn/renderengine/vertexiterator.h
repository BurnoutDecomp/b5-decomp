#pragma once

#include "SDKs/RenderEngineClub/MAIN/components/src/drvvertexiterator.h"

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
}