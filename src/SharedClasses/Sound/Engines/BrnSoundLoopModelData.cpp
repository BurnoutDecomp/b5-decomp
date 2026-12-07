#include "SharedClasses/Sound/Engines/BrnSoundLoopModelData.h"
#include "GameSource/Sound/BrnDebugComponent.h"   // BrnSound::Debug::DebugComponent::mLogCombined (DebugDumpContentsToTty)
#include "rw/rwcore_structs.h"

// =============================================================================
// BrnSound::Vehicles::Engines loop-model relocation walkers — out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX. See BrnSoundLoopModelData.h for the
// serialized-offset / load-base relocation rationale.
//
// Each embedded pointer is stored on disk as a byte OFFSET from the load base.
// FixUp turns offsets into live pointers (offset + base); FixDown turns live
// pointers back into offsets (pointer - base). The add/subtract is expressed BY
// NAME against each owning member (mpaPartials / mpaGraphs / mpaPoints) — it is the
// documented relocation, not a cast to reach a member offset.
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
namespace Engines
{

// Rebase helpers: add / subtract the load base to a serialized offset-pointer.
// The stored value is a byte offset (FixUp input) or a live address (FixDown
// input). ARTIST adds and subtracts the byte addresses directly
// (0x8267F4C8, 0x826801B4).
namespace
{
    template <typename T>
    inline T* RebaseUp(T* lpOffset, const void* lpBaseData)
    {
        return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lpBaseData) +
                                    reinterpret_cast<uintptr_t>(lpOffset));
    }

    template <typename T>
    inline T* RebaseDown(T* lpPointer, const void* lpBaseData)
    {
        return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(lpPointer) -
                                    reinterpret_cast<uintptr_t>(lpBaseData));
    }
}

// ---------------------------------------------------------------------------
// Partial::FixUp  @ 0x8267F4B0
//
// If this Partial owns a graph array, rebase mpaGraphs, then rebase each owned
// Graph's (non-null) mpaPoints. X360: read mpaGraphs (+4), add base, store; loop
// mu8NumOfGraphs (+8) graphs (stride 8) adding base to each graph's mpaPoints (+0)
// when non-null.
// ---------------------------------------------------------------------------
void Partial::FixUp(const rw::Resource& lBaseResource)
{
    void* lpBaseData = lBaseResource.GetMemoryResource();
    if (mpaGraphs)
    {
        mpaGraphs = RebaseUp(mpaGraphs, lpBaseData);
        for (u32 i = 0; i < mu8NumOfGraphs; ++i)
        {
            if (mpaGraphs[i].mpaPoints)
            {
                // ARTIST 0x8267F4EC reads the resource lane again for the graph's pointer.
                mpaGraphs[i].mpaPoints = RebaseUp(mpaGraphs[i].mpaPoints,
                                                lBaseResource.GetMemoryResource());
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Partial::FixDown  @ 0x8267F510
//
// Mirror of FixUp in the opposite order: while mpaGraphs is still live, subtract
// the base from each owned Graph's (non-null) mpaPoints, then subtract the base
// from mpaGraphs itself.
// ---------------------------------------------------------------------------
void Partial::FixDown(void* lpBaseData)
{
    if (mpaGraphs)
    {
        for (u32 i = 0; i < mu8NumOfGraphs; ++i)
        {
            if (mpaGraphs[i].mpaPoints)
            {
                mpaGraphs[i].mpaPoints = RebaseDown(mpaGraphs[i].mpaPoints, lpBaseData);
            }
        }
        mpaGraphs = RebaseDown(mpaGraphs, lpBaseData);
    }
}

// ---------------------------------------------------------------------------
// LoopModelData::FixUp  @ 0x826800E8
//
// If the header owns a Partial array, rebase mpaPartials, then FixUp every owned
// Partial. X360: read mpaPartials (+8); if non-null, add base, store, then loop
// muNumOfPartials (+12) partials (stride 12) calling Partial::FixUp.
// ---------------------------------------------------------------------------
void LoopModelData::FixUp(const rw::Resource& lBaseResource)
{
    void* lpBaseData = lBaseResource.GetMemoryResource();
    if (mpaPartials)
    {
        mpaPartials = RebaseUp(mpaPartials, lpBaseData);
        for (u32 i = 0; i < muNumOfPartials; ++i)
        {
            mpaPartials[i].FixUp(lBaseResource);
        }
    }
}

// ---------------------------------------------------------------------------
// LoopModelData::FixDown  @ 0x82680160
//
// Mirror of FixUp: while mpaPartials is still live, FixDown every owned Partial,
// then subtract the base from mpaPartials. X360 guards the partial loop on
// muNumOfPartials (+12) and only un-rebases mpaPartials (+8) when it is non-null.
// ---------------------------------------------------------------------------
void LoopModelData::FixDown(void* lpBaseData)
{
    if (mpaPartials)
    {
        for (u32 i = 0; i < muNumOfPartials; ++i)
        {
            mpaPartials[i].FixDown(lpBaseData);
        }
        mpaPartials = RebaseDown(mpaPartials, lpBaseData);
    }
}

// One line per graph point, partial by partial, graph by graph, on the sound code's shared
// log stream (unfiltered -- the stream's installed children decide where it goes).
void LoopModelData::DebugDumpContentsToTty() const
{
    CgsDev::StrStreamBase& lrTty = BrnSound::Debug::DebugComponent::mLogCombined;

    for (u32 i = 0; i < muNumOfPartials; ++i)
    {
        const Partial& lrPartial = mpaPartials[i];
        for (u32 j = 0; j < lrPartial.mu8NumOfGraphs; ++j)
        {
            const Graph& lrGraph = lrPartial.mpaGraphs[j];
            for (u32 k = 0; k < lrGraph.mu8NumOfPoints; ++k)
            {
                const Point& lrPoint = lrGraph.mpaPoints[k];
                lrTty << "[" << i << "][" << j << "][" << k << "] \t(" << lrPoint.mfXpos << ", \t"
                      << lrPoint.mfYpos << " )\n";
            }
        }
    }
}

} // namespace Engines
} // namespace Vehicles
} // namespace BrnSound
