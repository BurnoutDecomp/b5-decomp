#include "vendor/renderware/collision/KdTreeLineQuery.hpp"

namespace rw
{
namespace collision
{

// The original outer constructor inlines the SDK traversal base.
__forceinline KdTreeLineQueryBase::KdTreeLineQueryBase(const KDTree* lpKdTree, math::vpu::Vector3 lStart,
                                               math::vpu::Vector3 lEnd, f32 lfFatness)
    : m_kdtree(lpKdTree)
    , m_lineClipper(lStart, lEnd, math::vpu::Vector3(lfFatness, lfFatness, lfFatness), lpKdTree->mBBox)
    , m_leafCount(0)
    , m_nextEntry(0)
{
    m_stack[0].m_pa = 0.0f;
    m_stack[0].m_pb = 1.0f;
    if (!m_lineClipper.ClipToAABBox(m_stack[0].m_pa, m_stack[0].m_pb, m_kdtree->mBBox))
    {
        m_top = 0;
    }
    else if (lpKdTree->muNumBranchNodes > 0)
    {
        m_stack[0].m_nodeRef.muContent = 0xFFFFFFFFu;
        m_stack[0].m_nodeRef.muIndex = 0;
        m_top = 1;
    }
    else
    {
        m_leafCount = lpKdTree->muNumEntries;
        m_nextEntry = 0;
        m_top = 0;
    }
}

KdTreeLineQuery::KdTreeLineQuery(const KDTree* lpKdTree, math::vpu::Vector3 lStart,
                               math::vpu::Vector3 lEnd, f32 lfFatness)
    : KdTreeLineQueryBase(lpKdTree, lStart, lEnd, lfFatness)
{
}

} // namespace collision
} // namespace rw
