#pragma once

#include "types.hpp"
#include "vendor/renderware/collision/AABBox.hpp"

namespace rw
{
struct ResourceDescriptor;
namespace core { namespace arena { struct ArenaIterator; } }

namespace collision
{

// DecFIGS kdtree.h:174-177. ARTIST reads the two counts and the in-place bounds.
struct KDTree
{
    struct NodeRef
    {
        u32 muContent;    // +0x00  m_content
        u32 muIndex;      // +0x04  m_index
    };

    struct BranchNode
    {
        u32     muParent;        // +0x00  m_parent
        u32     muAxis;          // +0x04  m_axis (0 x, 1 y, 2 z)
        NodeRef maChildRefs[2];  // +0x08  m_childRefs
        f32     mafExtents[2];   // +0x18  m_extents
    };

    BranchNode* mpBranchNodes;
    u32 muNumBranchNodes;
    u32 muNumEntries;
    AABBox mBBox;

    // DWARF kdtree.h:192 (a static member returning the descriptor by value). Header-inline in ARTIST; the
    // definition sits in TriangleKDTreeProcedural.hpp, beside the only function that sizes a tree.
    static ResourceDescriptor GetResourceDescriptor(u32 luNumBranchNodes, u32 luNumEntries, const AABBox& lrBBox);

    // DWARF kdtree.h:263 (RwBool Fixup(void *, rw::core::arena::ArenaIterator *), static in LegacySrc rwccore.h:445); body in KDTree.cpp.
    static u32 Fixup(void* lpPtr, core::arena::ArenaIterator* lpIterator);
};

CGS_STATIC_ASSERT((offsetof(KDTree,mpBranchNodes)==0x00), "KDTree branches");
CGS_STATIC_ASSERT((offsetof(KDTree,muNumBranchNodes)==0x04), "KDTree branch count");
CGS_STATIC_ASSERT((offsetof(KDTree,muNumEntries)==0x08), "KDTree entries");
CGS_STATIC_ASSERT((offsetof(KDTree,mBBox)==0x10), "KDTree box");
CGS_STATIC_ASSERT((sizeof(KDTree)==0x30), "KDTree size");

// Keep the old spelling for the resource and scene-query callers during migration.
typedef KDTree KdTree;

// DecFIGS kdtreebboxquerybase.h:29-44 and kdtreebboxquery.h:47-55.
const u32 rwcKDTREE_BRANCH_NODE = 0xFFFFFFFFu;   // a child reference whose content is another branch node

struct KdTreeBBoxQueryBase
{
    KdTreeBBoxQueryBase(const KDTree* lpKdTree, const AABBox& lrBox);

    // DWARF kdtreebboxquerybase.h:34, header-inline and forced: ARTIST has no copy and expands it in both BBoxOverlapQueryThis (0x82BB0DF8, 0x82BB2F20).
    __forceinline void ProcessBranchNode()
    {
        --m_top;
        const KDTree::BranchNode& node = m_kdtree->mpBranchNodes[m_stack[m_top]];
        m_resultCount = 0;
        if (!(m_bbox.Max().GetComponent(node.muAxis).GetFloat() < node.mafExtents[1]))
        {
            if (node.maChildRefs[1].muContent == rwcKDTREE_BRANCH_NODE)
            {
                m_stack[m_top] = node.maChildRefs[1].muIndex;
                ++m_top;
            }
            else
            {
                m_resultCount = node.maChildRefs[1].muContent;
                m_nextEntry = node.maChildRefs[1].muIndex;
            }
        }
        if (!(m_bbox.Min().GetComponent(node.muAxis).GetFloat() > node.mafExtents[0]))
        {
            if (node.maChildRefs[0].muContent == rwcKDTREE_BRANCH_NODE)
            {
                m_stack[m_top] = node.maChildRefs[0].muIndex;
                ++m_top;
            }
            else
            {
                m_resultCount += node.maChildRefs[0].muContent;
                m_nextEntry = node.maChildRefs[0].muIndex;
            }
        }
    }

    const KDTree* m_kdtree;
    AABBox m_bbox;
    u32 m_stack[32];
    u32 m_top;
    u32 m_resultCount;
    u32 m_nextEntry;
};

struct KdTreeBBoxQuery : public KdTreeBBoxQueryBase
{
    KdTreeBBoxQuery(const KDTree* lpKdTree, const AABBox& lrBox);

    // DWARF kdtreebboxquery.h:55 / :54, header-inline and forced: ARTIST has no copy and expands each call.
    __forceinline u32 GetNext(u32& entry)
    {
        while (m_resultCount == 0)
        {
            if (m_top == 0)
            {
                return 0;
            }
            ProcessBranchNode();
        }
        entry = m_nextEntry++;
        --m_resultCount;
        return 1;
    }

    __forceinline u32 GetNext(u32& entry, u32& count)
    {
        while (m_resultCount == 0)
        {
            if (m_top == 0)
            {
                return 0;
            }
            ProcessBranchNode();
        }
        entry = m_nextEntry++;
        count = m_resultCount;
        m_resultCount = 0;
        return 1;
    }
};

CGS_STATIC_ASSERT((sizeof(KdTreeBBoxQuery) == 0xC0), "KDTree box query size");
CGS_STATIC_ASSERT((offsetof(KdTreeBBoxQueryBase, m_bbox) == 0x10), "KDTree query box");
CGS_STATIC_ASSERT((offsetof(KdTreeBBoxQueryBase, m_stack) == 0x30), "KDTree box query stack");
CGS_STATIC_ASSERT((offsetof(KdTreeBBoxQueryBase, m_top) == 0xB0), "KDTree box query top");
CGS_STATIC_ASSERT((offsetof(KdTreeBBoxQueryBase, m_resultCount) == 0xB4), "KDTree box query result count");
CGS_STATIC_ASSERT((offsetof(KdTreeBBoxQueryBase, m_nextEntry) == 0xB8), "KDTree box query next entry");

// Header-inline: ARTIST emits the derived constructor with the scene manager unit (0x828A9C08), the base expanded in it and no
// copy of the base alone.
__forceinline KdTreeBBoxQueryBase::KdTreeBBoxQueryBase(const KDTree* lpKdTree, const AABBox& lrBox)
    : m_kdtree(lpKdTree), m_bbox(lrBox)
{
    m_resultCount = 0;
    m_nextEntry = 0;
    if (lpKdTree->muNumBranchNodes > 0)
    {
        m_stack[0] = 0;
        m_top = 1;
    }
    else
    {
        m_resultCount = lpKdTree->muNumEntries;
        m_nextEntry = 0;
        m_top = 0;
    }
}

inline KdTreeBBoxQuery::KdTreeBBoxQuery(const KDTree* lpKdTree, const AABBox& lrBox)
    : KdTreeBBoxQueryBase(lpKdTree, lrBox)
{
}

} // namespace collision
} // namespace rw
