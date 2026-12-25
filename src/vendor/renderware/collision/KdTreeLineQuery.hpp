#pragma once

#include "vendor/renderware/collision/AALineClipper.hpp"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_platform_inline.h"   // Max<float> / Min<float>
#include "vendor/renderware/collision/KdTreeBBoxQuery.hpp"

namespace rw
{
namespace collision
{

// DecFIGS kdtreelinequerybase.h:46-76 and kdtreelinequery.h:87-100.
struct KdTreeLineQueryBase
{
    // ARTIST 82BB0430-82BB0444 copies each element as two aligned words.
    struct CGS_ALIGN(8) StackElement
    {
        KDTree::NodeRef m_nodeRef;
        f32 m_pa;
        f32 m_pb;
    };

    KdTreeLineQueryBase(const KDTree* lpKdTree, math::vpu::Vector3 lStart,
                       math::vpu::Vector3 lEnd, f32 lfFatness);

    // DWARF kdtreelinequerybase.h:53 (locals :216..:237), header-inline and forced: ARTIST has no copy and expands it in both LineIntersectionQueryThis (0x82BB086C, 0x82BB2578).
    __forceinline void ProcessBranchNode()
    {
        --m_top;
        const StackElement cur = m_stack[m_top];
        const KDTree::BranchNode& node = m_kdtree->mpBranchNodes[cur.m_nodeRef.muIndex];
        const f32 pad = m_lineClipper.m_padding.GetComponent(node.muAxis);
        const f32 origin = m_lineClipper.m_origin.GetComponent(node.muAxis);
        const f32 recip = m_lineClipper.m_recip.GetComponent(node.muAxis);
        f32 p[2];
        p[0] = ((node.mafExtents[0] + pad) - origin) * recip;
        p[1] = ((node.mafExtents[1] - pad) - origin) * recip;
        const u32 farBranch = recip > 0.0f ? 1 : 0;
        if (cur.m_pb > p[farBranch])
        {
            m_stack[m_top].m_nodeRef = node.maChildRefs[farBranch];
            m_stack[m_top].m_pa = math::vpu::Max<f32>(cur.m_pa, p[farBranch]);
            m_stack[m_top].m_pb = cur.m_pb;
            ++m_top;
        }
        const u32 nearBranch = !farBranch;
        if (cur.m_pa < p[nearBranch])
        {
            m_stack[m_top].m_nodeRef = node.maChildRefs[nearBranch];
            m_stack[m_top].m_pa = cur.m_pa;
            m_stack[m_top].m_pb = math::vpu::Min<f32>(cur.m_pb, p[nearBranch]);
            ++m_top;
        }
    }

    const KDTree* m_kdtree;
    AALineClipper m_lineClipper;
    StackElement m_stack[32];
    u32 m_top;
    u32 m_leafCount;
    u32 m_nextEntry;
};

struct KdTreeLineQuery : public KdTreeLineQueryBase
{
    KdTreeLineQuery(const KDTree* lpKdTree, math::vpu::Vector3 lStart,
                   math::vpu::Vector3 lEnd, f32 lfFatness);
    void ClipEnd(f32 lfFarParam);

    // DWARF kdtreelinequery.h:98 / :99, header-inline and forced: ARTIST has no copy and expands each call.
    __forceinline u32 GetNext(u32& entry)
    {
        while (m_leafCount == 0)
        {
            for (;;)
            {
                if (m_top == 0)
                {
                    return 0;
                }
                if (m_stack[m_top - 1].m_nodeRef.muContent != rwcKDTREE_BRANCH_NODE)
                {
                    break;
                }
                ProcessBranchNode();
            }
            --m_top;
            m_leafCount = m_stack[m_top].m_nodeRef.muContent;
            m_nextEntry = m_stack[m_top].m_nodeRef.muIndex;
        }
        entry = m_nextEntry++;
        --m_leafCount;
        return 1;
    }

    __forceinline u32 GetNext(u32& entry, u32& count)
    {
        while (m_leafCount == 0)
        {
            for (;;)
            {
                if (m_top == 0)
                {
                    return 0;
                }
                if (m_stack[m_top - 1].m_nodeRef.muContent != rwcKDTREE_BRANCH_NODE)
                {
                    break;
                }
                ProcessBranchNode();
            }
            --m_top;
            m_leafCount = m_stack[m_top].m_nodeRef.muContent;
            m_nextEntry = m_stack[m_top].m_nodeRef.muIndex;
        }
        entry = m_nextEntry++;
        count = m_leafCount;
        m_leafCount = 0;
        return 1;
    }
};

CGS_STATIC_ASSERT((sizeof(KdTreeLineQuery) == 0x260), "KDTree line query size");
CGS_STATIC_ASSERT((sizeof(KdTreeLineQueryBase::StackElement) == 0x10), "KDTree line stack element");
CGS_STATIC_ASSERT((offsetof(KdTreeLineQueryBase, m_lineClipper) == 0x10), "KDTree line clipper");
CGS_STATIC_ASSERT((offsetof(KdTreeLineQueryBase, m_stack) == 0x50), "KDTree line query stack");
CGS_STATIC_ASSERT((offsetof(KdTreeLineQueryBase, m_top) == 0x250), "KDTree line query top");
CGS_STATIC_ASSERT((offsetof(KdTreeLineQueryBase, m_leafCount) == 0x254), "KDTree line query leaf count");
CGS_STATIC_ASSERT((offsetof(KdTreeLineQueryBase, m_nextEntry) == 0x258), "KDTree line query next entry");

// Header-inline: ARTIST emits it with TriangleKDTreeProcedural's unit (0x82BB0408).
inline void KdTreeLineQuery::ClipEnd(f32 lfFarParam)
{
    // ARTIST skips only keys strictly greater than the new endpoint.
    u32 luIndex = 0;
    u32 luSurvivors = 0;
    for (; luIndex < m_top; ++luIndex)
    {
        if (!(m_stack[luIndex].m_pa > lfFarParam))
        {
            m_stack[luSurvivors] = m_stack[luIndex];
            f32& lrfEnd = m_stack[luSurvivors].m_pb;
            lrfEnd = static_cast<f32>(__fsel(lrfEnd - lfFarParam, lfFarParam, lrfEnd));
            ++luSurvivors;
        }
    }
    m_top = luSurvivors;
}

} // namespace collision
} // namespace rw
