#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/rwcore_structs.h"   // rw::Resource (m_baseResources[])

#include <cstddef>

// =============================================================================
// BrnPhysics::Props::PropGraphicsList -- out-of-line bodies.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   PropGraphicsList::FixUp           @ 0x8267DB38
//   PropGraphicsList::FixDown         @ 0x8267DCD0
//   PropGraphicsList::GetPartGraphics @ 0x826756C0
//   PropGraphicsList::GetPropGraphics @ 0x82675648
//
// Both fix-ups walk the native serialised records at their declared strides.
// =============================================================================

static const char KAC_ARTIST_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
    "../../SharedClasses/Physics/Props/BrnPropGraphicsList.cpp";

namespace BrnPhysics
{
namespace Props
{
    // FixUp @ 0x8267DB38. Load fix-up: rebase the two table pointers, then each
    // PropGraphics element's mpParts, by the resource's base data address (v3 = *a2,
    // the first base-resource word). NO null guards -- the X360 adds the base
    // unconditionally (a null-tabled empty list ends up pointing at the blob base,
    // and consumers gate on the counts, never on the pointers). The Model slots are
    // bundle IMPORT slots (resolved by the pool import pass), not touched here.
    // Tail: a non-gating size-sanity tripwire assert (the X360 builds a StrStream
    // diagnostic with the size and address; the message content is debug-only).
    void PropGraphicsList::FixUp(const rw::Resource& lrBaseResource)
    {
        const ptrdiff_t liBase =
            reinterpret_cast<ptrdiff_t>(lrBaseResource.m_baseResources[0]);

        mpaPropGraphics = reinterpret_cast<PropGraphics*>(
            reinterpret_cast<ptrdiff_t>(mpaPropGraphics) + liBase);
        mpaPropPartGraphics = reinterpret_cast<PropPartGraphics*>(
            reinterpret_cast<ptrdiff_t>(mpaPropPartGraphics) + liBase);

        if ( muNumberOfPropModels != 0 )
        {
            u32 luIndex = 0;
            do
            {
                PropGraphics& lrElement = mpaPropGraphics[luIndex];
                lrElement.mpParts = reinterpret_cast<PropPartGraphics*>(
                    reinterpret_cast<ptrdiff_t>(lrElement.mpParts) + liBase);
                ++luIndex;
            }
            while ( luIndex < muNumberOfPropModels );
        }

        // ARTIST 0x8267DBA8 compares the native serialised size against 0x2800.
        CGS_ASSERT(muSizeInBytes < 0x2800u, "muSizeInBytes < KU_MAX_SERIALISED_SIZE");
    }

    // FixDown @ 0x8267DCD0 (store-for-store). Serialise-out fix-up: rebase every embedded
    // pointer from an absolute address to a base-relative offset by subtracting the resource's
    // base data address. The base word is the first field of the passed rw::Resource
    // (lwz r8,0(r4) => resource offset 0; on the X360 GetMemoryResource was inlined to this word).
    // Every subtract is null-preserving exactly as the asm (beq guards). The X360 walks each
    // PropGraphics element rebasing its two embedded pointers (mpPropModel, mpParts), then
    // rebases the two top-level table pointers.
    void PropGraphicsList::FixDown(const rw::Resource& lrBaseResource)
    {
        void* lpBaseData = lrBaseResource.GetMemoryResource();
        // DecFIGS BrnPropGraphicsList.cpp:155/:158 lists the base and index. ARTIST
        // 0x8267DCE8 and 0x8267DD04 reload the table around the first pointer write.
        for (u32 luIndex = 0; luIndex < muNumberOfPropModels; ++luIndex)
        {
            if (mpaPropGraphics[luIndex].mpPropModel != 0)
                mpaPropGraphics[luIndex].mpPropModel = reinterpret_cast<Model*>(
                    reinterpret_cast<uintptr_t>(mpaPropGraphics[luIndex].mpPropModel) - reinterpret_cast<uintptr_t>(lpBaseData));
            if (mpaPropGraphics[luIndex].mpParts != 0)
                mpaPropGraphics[luIndex].mpParts = reinterpret_cast<PropPartGraphics*>(
                    reinterpret_cast<uintptr_t>(mpaPropGraphics[luIndex].mpParts) - reinterpret_cast<uintptr_t>(lpBaseData));
        }

        if (mpaPropGraphics != 0)
            mpaPropGraphics = reinterpret_cast<PropGraphics*>(
                reinterpret_cast<uintptr_t>(mpaPropGraphics) - reinterpret_cast<uintptr_t>(lpBaseData));
        if (mpaPropPartGraphics != 0)
            mpaPropPartGraphics = reinterpret_cast<PropPartGraphics*>(
                reinterpret_cast<uintptr_t>(mpaPropPartGraphics) - reinterpret_cast<uintptr_t>(lpBaseData));
    }

    // GetPartGraphics @ 0x826756C0 (store-for-store). Non-const overload: bounds-assert then
    // return &mpaPropPartGraphics[luIndex] (X360 stride 12). The assert is a non-gating tripwire --
    // execution continues past a failure exactly as the X360 (BeginAssert/FireAssert/EndAssert,
    // no early-out).
    PropPartGraphics* PropGraphicsList::GetPartGraphics(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < muNumberOfPropPartModels,
            "luIndex < muNumberOfPropPartModels", KAC_ARTIST_ASSERT_FILE, 314 /* ARTIST 0x826756F0 */);

        return &mpaPropPartGraphics[luIndex];
    }

    // GetPropGraphics @ 0x82675648 (store-for-store). Non-const overload: bounds-assert then
    // return &mpaPropGraphics[luIndex] (X360 stride 12). Non-gating tripwire assert (no early-out).
    PropGraphics* PropGraphicsList::GetPropGraphics(u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < muNumberOfPropModels,
            "luIndex < muNumberOfPropModels", KAC_ARTIST_ASSERT_FILE, 303 /* ARTIST 0x82675678 */);

        return &mpaPropGraphics[luIndex];
    }

} // namespace Props
} // namespace BrnPhysics
