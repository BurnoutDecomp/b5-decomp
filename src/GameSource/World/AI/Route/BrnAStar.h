#ifndef BRN_ASTAR_H
#define BRN_ASTAR_H

// BrnAI::AStar -- the World/AI route pathfinder. DWARF home: BrnAStar.h.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Only the three Euclidean distance
// heuristics are bodied in this TU (@0x8276E0D8 / @0x8276E100 / @0x8276E138);
// the remaining members (Construct/Prepare/Compute/BuildRoute/AStarNode &
// AStarNodePool methods) live in BrnAStar.cpp and are declared here only.
//
// Member layout follows the DecFIGS DWARF declarations; every access is by name
// (no raw offset casts). The position fields are rwmath Vector2Template<float>
// (the DWARF "Basic2dColouredVertex::Vector2" prefix is a namespace-merge
// artifact -- the underlying type is the rw fpu 2-component vector).

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include <cmath>
#include "types.hpp"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"
#include "rw/math/fpu/vector2_operation.h"   // rw::math::fpu::operator- / Magnitude (the distance heuristics)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu
#include "SharedClasses/AI/AISectionsResourceType.h"   // BrnAI::AISection / AISectionsData

namespace BrnAI
{
// Separate-TU types referenced by pointer/return only.
struct Route;
struct RaceBalancingGraph;

// The 2D position type used throughout the pathfinder (rw fpu vector).
typedef rw::math::fpu::Vector2Template<float> AStarVector2;

// Route quality presets (number of search iterations / nodes-per-iteration budget).
// The X360 Prepare guards "leQuality >= 0 && leQuality < E_ASTAR_QUALITY_COUNT" with
// cmpwi ..,2, so the quality preset table KAF_QUALITY_WEIGHTS has exactly 2 entries
// (E_ASTAR_QUALITY_COUNT == 2). E_ASTAR_QUALITY_HIGH is retained as a named alias of the
// upper preset; it is not a third selectable index in this build.
enum AStarQuality
{
    E_ASTAR_QUALITY_LOW = 0,
    E_ASTAR_QUALITY_MEDIUM,
    E_ASTAR_QUALITY_COUNT,
    E_ASTAR_QUALITY_HIGH = E_ASTAR_QUALITY_MEDIUM,
};

// Index into AStar::KAP_DISTANCE_FUNCTIONS (5 distance heuristics).
// The X360 Prepare guards "leDistanceFunction >= 0 && leDistanceFunction <
// E_ASTAR_DISTANCE_FUNCTION_COUNT" with cmpwi ..,5, so KAP_DISTANCE_FUNCTIONS has exactly
// 5 entries in this enum order.
enum AStarDistanceFunction
{
    E_ASTAR_DISTANCE_EUCLIDEAN = 0,
    E_ASTAR_DISTANCE_EUCLIDEAN_X_BIASED,
    E_ASTAR_DISTANCE_EUCLIDEAN_Y_BIASED,
    E_ASTAR_DISTANCE_MANHATTAN,
    E_ASTAR_DISTANCE_DIAGONAL,
    E_ASTAR_DISTANCE_FUNCTION_COUNT,
};

// ---- BrnAI::AStarNode  (DWARF BrnAStar.h:55) ----
class AStarNode
{
public:
    void         Construct(const AStarVector2& lPosition, u16 luSectionIndex,
                           u16 luLinkSectionIndex, u8 luPortalIndex);
    AStarVector2 GetPosition() const;
    f32          GetCost() const;
    f32          GetHeuristic() const;
    u16          GetSectionIndex() const;
    u16          GetLinkSectionIndex() const;
    u8           GetPortalIndex() const;
    u16          GetParentIndex() const;
    bool         IsOpen() const;
    void         SetCost(f32 lfCost);
    void         SetHeuristic(f32 lfHeuristic);
    void         SetParentIndex(u16 luParentIndex);
    void         Close();
    bool         UpdateCost(f32 lfCost, u16 luParentIndex);

private:
    AStarVector2 mPosition;          // :109
    f32          mfCost;             // :110
    f32          mfHeuristic;        // :111
    u16          muParentIndex;      // :112
    u16          muSectionIndex;     // :113
    u16          muLinkSectionIndex; // :114
    u8           muPortalIndex;      // :115
    bool         mbOpen;             // :116
};

class AStar;   // befriended by AStarNodePool (Prepare inlines the pool reset).

// ---- BrnAI::AStarNodePool  (DWARF BrnAStar.h:134) ----
class AStarNodePool
{
    // AStarNodePool::Construct (inlined into AStar::Prepare, X360 @0x82774BD8..) clears
    // mauNodeCount[]/muOpenNodeCount and Compute reads the four bucket counts directly; befriend it for by-name access.
    friend class AStar;
    friend class RouteMapDebugComponent;   // DrawAStarInMap reads the bucket / open counts directly
public:
    static const u16 KU_HASH_MASK          = 3;     // :139
    static const u16 KU_PARTITION_COUNT    = 4;     // :140
    static const u16 KU_MAX_PARTITION_NODES = 256;  // :141
    static const u16 KU_MAX_NODES          = 1024;  // :142
    static const u16 KU_MAX_OPEN_NODES     = 128;   // :143
    static const u16 KU_INVALID_NODE_INDEX = 65535; // :144
    static const u8  KU_INVALID_PORTAL_INDEX = 255; // :145

    // DWARF BrnAStar.h:148 (header-inline; AStar::Prepare lists AStarNodePool::Construct as inlined at
    // BrnAStar.cpp:257). Resets the partition counts and the open count: the u16-counted loop of four
    // sth stores ARTIST emits at 0x82774BD8 followed by the muOpenNodeCount store (0x82774BFC).
    void       Construct()
    {
        for (u16 luPartitionIndex = 0; luPartitionIndex < KU_PARTITION_COUNT; ++luPartitionIndex)
            mauNodeCount[luPartitionIndex] = 0;
        muOpenNodeCount = 0;
    }
    AStarNode* NewNode(const AStarVector2& lPosition, u16 luLinkSectionIndex,
                       u16 luSectionIndex, u8 luPortalIndex);
    AStarNode* ExtractBestOpenNode(u16* lpuBestNodeIndex, f32 lfCostWeight);
    AStarNode* FindNode(u16 luSectionIndex, u8 luPortalIndex);
    AStarNode* GetNode(u16 luNodeIndex);
    // DWARF BrnAStar.h:172, inlined in AStar::Compute (PS3 lines BrnAStar.h:502 / :504, ARTIST 0x82774D78..0x82774D98).
    s32        GetNodeCount() const
    {
        s32 liNodeCount = 0;
        for (s32 liPartitionIndex = 0; liPartitionIndex < KU_PARTITION_COUNT; ++liPartitionIndex)
            liNodeCount += mauNodeCount[liPartitionIndex];
        return liNodeCount;
    }

private:
    AStarNode maNodes[KU_MAX_NODES];               // :175
    u16       mauOpenNodes[KU_MAX_OPEN_NODES];      // :176
    u16       mauNodeCount[KU_MAX_PARTITION_NODES]; // :178
    u16       muOpenNodeCount;                       // :179
};

// ---- AStarNode trivial member bodies (additive grow) ----
// The by-name field accessors NewNode / ExtractBestOpenNode / Compute / BuildRoute use.
// Each maps one-for-one onto a single store/load the X360 emits inline (e.g. NewNode
// @0x82774A20: stfs position, sth section/link, stb portal, stb open=1, sth parent=-1,
// stfs cost/heuristic=0). Inline so the layout (24-byte stride) is unchanged; no separate
// TU bodies them. Placed after AStarNodePool so KU_INVALID_NODE_INDEX is complete.
inline void AStarNode::Construct(const AStarVector2& lPosition, u16 luSectionIndex,
                                 u16 luLinkSectionIndex, u8 luPortalIndex)
{
    // Store order as ARTIST's inlined copy in NewNode (0x82774A58..0x82774AAC): link before section, the
    // open flag before the parent index (the XDK keeps the source order of these constant stores).
    mPosition          = lPosition;
    mfCost             = 0.0f;
    mfHeuristic        = 0.0f;
    muLinkSectionIndex = luLinkSectionIndex;
    muSectionIndex     = luSectionIndex;
    muPortalIndex      = luPortalIndex;
    mbOpen             = true;
    muParentIndex      = AStarNodePool::KU_INVALID_NODE_INDEX;   // -1 (0xFFFF)
}
inline AStarVector2 AStarNode::GetPosition() const   { return mPosition; }
inline f32          AStarNode::GetCost() const       { return mfCost; }
inline f32          AStarNode::GetHeuristic() const  { return mfHeuristic; }
inline u16          AStarNode::GetSectionIndex() const     { return muSectionIndex; }
inline u16          AStarNode::GetLinkSectionIndex() const { return muLinkSectionIndex; }
inline u8           AStarNode::GetPortalIndex() const      { return muPortalIndex; }
inline u16          AStarNode::GetParentIndex() const      { return muParentIndex; }
inline bool         AStarNode::IsOpen() const              { return mbOpen; }
inline void         AStarNode::SetCost(f32 lfCost)             { mfCost = lfCost; }
inline void         AStarNode::SetHeuristic(f32 lfHeuristic)   { mfHeuristic = lfHeuristic; }
inline void         AStarNode::SetParentIndex(u16 luParentIndex) { muParentIndex = luParentIndex; }
inline void         AStarNode::Close()                        { mbOpen = false; }

// ---- BrnAI::AStar  (DWARF BrnAStar.h:191) ----
// Compile-gate probe (embed check) -- befriended so it can reference the
// private distance heuristics; no effect on layout or release behaviour.
struct AStarEmbedProbe;

class AStar
{
    friend struct AStarEmbedProbe;
    friend class RouteMapDebugComponent;   // DrawAStarInMap reads the search state directly
public:
    static const s32 KI_MAX_BLOCK_SECTION_COUNT = 16; // :195
    static const s32 KI_MAX_ITERATIONS          = 12; // :196

    // CPU perf-monitor handles, DWARF BrnAStar.h:227/228/229 (public statics, defined
    // BrnAStar.cpp:27/28/29; PS3 _ZN5BrnAI5AStar9miAStarPME and its two siblings). miAStarPM is
    // -1 until Construct registers all three; the other two start at 0. ARTIST 0x82F3023C / 0x8300D530 / 0x8300D534 (IDA dword_*).
    static s32 miAStarPM;                      // "A*" (the whole Compute pass)
    static s32 miAStarExtractBestOpenNodePM;   // "A* Extract best open node"
    static s32 miAStarFindNodePM;              // "A* Find node"

    void Construct(const AISectionsData* lpAISectionsData);
    bool Prepare(const AStarVector2& lStartPosition, const AStarVector2& lEndPosition,
                 u16 luStartSectionIndex, u16 luEndSectionIndex,
                 AStarQuality leQuality, AStarDistanceFunction leDistanceFunction,
                 bool lbUseAIShortcuts);
    void AddBlockSectionId(u32 lSectionId);   // AISection::AISectionId == u32
    void Compute();
    void BuildRoute(Route* lpOutRoute);
    bool IsInProgress() const;

private:
    void BuildRoute(AStarNode* lpBestNode, Route* lpOutRoute);
    bool IsBlockSection(u32 lSectionId);   // AISection::AISectionId == u32

    // The distance heuristics are CONTEXT-FREE: the X360 calls each through the
    // mpDistanceFunction member pointer with exactly two args and no `this` (the bodies
    // touch only their arguments). They are therefore static, and the dispatch table
    // KAP_DISTANCE_FUNCTIONS holds plain function pointers (off_820C47C8).
    // DWARF BrnAStar.h:253, header-inline (PS3 line BrnAStar.h:581): the call through mpDistanceFunction.
    f32         Distance(const AStarVector2& lA, const AStarVector2& lB) { return mpDistanceFunction(lA, lB); }

    // ---- bodied here (leaf heuristics) ----
    static f32  EuclideanDistance(const AStarVector2& lA, const AStarVector2& lB);
    static f32  EuclideanDistanceXBiased(const AStarVector2& lA, const AStarVector2& lB);
    static f32  EuclideanDistanceYBiased(const AStarVector2& lA, const AStarVector2& lB);

    static f32  ManhattanDistance(const AStarVector2& lA, const AStarVector2& lB);
    static f32  DiagonalDistance(const AStarVector2& lA, const AStarVector2& lB);

    // One-axis-amplified Euclidean bias factor (rodata flt_820C478C == 500.0f).
    static const f32 KF_EUCLIDEAN_BIAS;

    // ---- search tuning tables / constants ----------------------------------------
    // Distance-function pointer type stored in mpDistanceFunction / the dispatch table.
    typedef f32 (*DistanceFunctionPtr)(const AStarVector2&, const AStarVector2&);

    // Resolved by Prepare from leDistanceFunction (off_820C47C8), in enum order.
    static const DistanceFunctionPtr KAP_DISTANCE_FUNCTIONS[E_ASTAR_DISTANCE_FUNCTION_COUNT];

    // Per-quality cost weight (flt_820C47C0). RECOVERED 2026-09-03 (aiwave A5) from the
    // image bytes at file offset 0xC47C0: {0.25f, 0.5f} -- see BrnAStar.cpp.
    static const f32 KAF_QUALITY_WEIGHTS[E_ASTAR_QUALITY_COUNT];

    // Per-iteration live-node budget Compute compares the bucket-count sum against
    // (dword_820C4790). RECOVERED 2026-09-03 from the image bytes -- see BrnAStar.cpp.
    static const s32 KAI_MAX_NODES_PER_ITERATION[KI_MAX_ITERATIONS];

    AStarNodePool        mAStarNodePool;       // :280
    AStarVector2         mStartPosition;       // :281
    AStarVector2         mEndPosition;         // :282
    DistanceFunctionPtr  mpDistanceFunction;   // :283
    const AISectionsData* mpAISectionsData;    // :284
    AStarNode*           mpBestNode;           // :285
    s32                  meRouteStatus;        // :286 (BrnAI::Route::Status; opaque here)
    s32                  miIterationCount;     // :287
    f32                  mfCostWeight;         // :288
    u32                  maBlockSectionIds[KI_MAX_BLOCK_SECTION_COUNT]; // :289 (AISection::AISectionId == u32)
    s32                  miBlockSectionCount;  // :290
    u16                  muStartSectionIndex;  // :291
    u16                  muEndSectionIndex;    // :292
    bool                 mbUseAIShortcuts;     // :293
    bool                 mbInProgress;         // :294
};


// @0x8276E0D8  straight Euclidean distance: Magnitude(a - b) (DecFIGS PS3 0xA260C0 builds the
// difference in a temporary and calls rw::math::fpu::Magnitude<float>; ARTIST inlines both).
inline f32 AStar::EuclideanDistance(const AStarVector2& lA, const AStarVector2& lB)
{
    return rw::math::fpu::Magnitude(lA - lB);
}

// @0x8276E100  X-amplified Euclidean: the x delta is scaled by 500 before the
// magnitude, so paths that diverge along x cost far more (lane-bias heuristic).
inline f32 AStar::EuclideanDistanceXBiased(const AStarVector2& lA, const AStarVector2& lB)
{
    return rw::math::fpu::Magnitude((lA - lB) * AStarVector2(KF_EUCLIDEAN_BIAS, 1.0f));
}

// @0x8276E138  Y-amplified Euclidean: mirror of the X-biased form on the y axis.
inline f32 AStar::EuclideanDistanceYBiased(const AStarVector2& lA, const AStarVector2& lB)
{
    return rw::math::fpu::Magnitude((lA - lB) * AStarVector2(1.0f, KF_EUCLIDEAN_BIAS));
}
}

// Bodies whose asserts name this header: the original keeps them here, so every caller sees them.
#define CGS_BRNASTAR_H_BODY "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\route\\BrnAStar.h"

namespace BrnAI
{
// BrnAI::AStar::AddBlockSectionId (inlined on the console; its one expansion is
// RouteMapModule::ProcessRaceRoute @0x8278C418..0x8278C45C):
//   lwz r11, 0x636C(mAStar)  miBlockSectionCount ; cmpwi 0x10 ; blt -> skip the assert
//   FireAssert("miBlockSectionCount < KI_MAX_BLOCK_SECTION_COUNT", BrnAStar.h, 522)
//   stwx id, (count + 0x18CB) * 4, mAStar    == maBlockSectionIds[count]  (0x18CB*4 == 0x632C)
//   miBlockSectionCount++
// NON-GATING on the console (the store runs after the assert).
inline void AStar::AddBlockSectionId(u32 lSectionId)
{
    CGS_ASSERT_AT(miBlockSectionCount < KI_MAX_BLOCK_SECTION_COUNT,
               "miBlockSectionCount < KI_MAX_BLOCK_SECTION_COUNT", CGS_BRNASTAR_H_BODY, 522);   // BrnAStar.h:522
    maBlockSectionIds[miBlockSectionCount] = lSectionId;
    ++miBlockSectionCount;
}
}

#undef CGS_BRNASTAR_H_BODY

#ifndef CGS_ARTIST_BRNASTAR_H_FILE
#define CGS_ARTIST_BRNASTAR_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\ai\\route\\BrnAStar.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnAI {
// BrnAI::AStarNodePool::GetNode @0x82765530.
//
// Returns a pointer to the luNodeIndex'th node in the flat maNodes[] array. The pool
// partitions its 1024-node capacity into KU_PARTITION_COUNT buckets of
// KU_MAX_PARTITION_NODES (256) nodes each; mauNodeCount[partition] tracks how many
// nodes are live in each bucket. The X360 build asserts:
//   - luNodeIndex < KU_MAX_NODES                                    (BrnAStar.h:483)
//   - luNodeIndex % KU_MAX_PARTITION_NODES
//        < mauNodeCount[luNodeIndex / KU_MAX_PARTITION_NODES]       (BrnAStar.h:484)
// then returns &maNodes[luNodeIndex] (asm: r3 = 24 * luNodeIndex + this, i.e. the
// 24-byte AStarNode stride). The baked d:\p4 file/line are dropped in favour of
// __FILE__/__LINE__ by CGS_ASSERT. Called by ExtractBestOpenNode and FindNode.
inline AStarNode* AStarNodePool::GetNode(u16 luNodeIndex)
{
    CGS_ASSERT_AT(luNodeIndex < KU_MAX_NODES,
        "luIndex < KU_MAX_NODES", CGS_ARTIST_BRNASTAR_H_FILE, 483 /* ARTIST 0x8276555C */);
    CGS_ASSERT_AT(luNodeIndex % KU_MAX_PARTITION_NODES
                   < mauNodeCount[luNodeIndex / KU_MAX_PARTITION_NODES],
        "luIndex % KU_MAX_PARTITION_NODES < mauNodeCount[luIndex / KU_MAX_PARTITION_NODES]",
            CGS_ARTIST_BRNASTAR_H_FILE, 484 /* ARTIST 0x827655A0 */);

    return &maNodes[luNodeIndex];
}
}

#endif
