#pragma once

// ===========================================================================
// Contact-generation / spatial-partition IO buffer payloads referenced by
// CgsSceneManager::SceneManagerModule's per-frame passes (UpdateContactGeneration,
// ProcessFrustumTestJobResults).
//
// These buffers are pushed/popped on a CgsModule::IOBufferStack via the
// CreateIOBuffer<T>/DestroyIOBuffer<T> member templates, which placement-construct and
// sizeof() the payload -- and, as of 2026-08-15, CreateIOBuffer<T> runs T::Construct and
// DestroyIOBuffer<T> runs T::Destruct, so the template needs a COMPLETE type. None of the
// stand-ins below declares either, so both resolve to the CgsModule::IOBuffer base -- which
// for QueryAccumulator matches the console's bare-Alloc instantiation @0x828AE7F0 except for
// the base's status byte, a store the console never makes (see the base-only-Construct policy
// in CgsIOBufferStack.h). Each payload's
// full layout has a real home in its own module-IO TU (SpatialPartitionManagerIO /
// OverlapCullingModuleIO / OverlapGenerationModuleIO / ContactGenerator); those TUs
// are not reconstructed yet, and pulling their full event-queue trees in here would
// cascade most of the SceneManager into this TU's compile.
//
// Per the AGENTS.md forward-declaration exception (a complete type is needed but no
// reconstructable reference exists without a whole-program header cascade), each is
// modelled here as a documented, sized POD stand-in: enough to placement-new and
// size on the stack allocator, with the real layout owned by its IO TU. Sizes are
// the DWARF/X360 buffer budgets where known, else a conservative cache-line block.
// This mirrors the existing SceneFineLineTestQueue sized-blob precedent in
// CgsSceneManagerModuleIO.h. FLAG: these sizes are layout stand-ins, not pinned.
// ===========================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"  // CgsModule::IOBuffer (base)
#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/CgsSpatialPartitionManagerIO.h"  // SpatialPartitionIO::OutputBuffer (real home)
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsOverlapGenerationModuleIO.h"  // OverlapGenerationIO::{InputBuffer,OutputBuffer} (real home)
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsOverlapCullingModuleIO.h"     // OverlapCullingIO::{InputBuffer,OutputBuffer} (real home, wave Q5)
#include "GameShared/Jobs/ContactGeneration/ContactGeneration.h"                           // PrimitiveInstanceQuery (DWARF home)
#include "vendor/renderware/collision/GPInstance.hpp"                                      // rw::collision::GPInstance, ::ContactPoints

namespace CgsSceneManager
{

// (SpatialPartitionIO::OutputBuffer's 65536-byte stand-in RETIRED 2026-07-28, culling
//  wave: the REAL definition -- the query-result VEQ plus the named
//  CoarseQueryResultBuffer<16384> at +0x5014 -- now lives in its own home,
//  SpatialPartitionModule/CgsSpatialPartitionManagerIO.h, included at the top of
//  this header so every consumer keeps seeing the type by name.)

// (OverlapCullingIO's two 4096-byte stand-ins RETIRED 2026-08-18, wave Q5: the real
//  InputBuffer / OutputBuffer live in ContactGen/CgsOverlapCullingModuleIO.h, included at the top.)

// (OverlapGenerationIO's 4096-byte OutputBuffer stand-in RETIRED 2026-08-18, wave Q5
//  cluster D1: the REAL OutputBuffer -- CgsModule::IOBuffer plus the single
//  EventQueue<OverlappingPair,16384> the console allocates 262,160 bytes for -- now lives
//  in its own console-named home, ContactGen/CgsOverlapGenerationModuleIO.h, included at
//  the top of this header so every consumer keeps seeing the type by name. That header is
//  also the real home of OverlapGenerationIO::InputBuffer and its four event types, which
//  used to be a partial stand-in inside CgsOverlapGenerationModule.h.)

// DWARF CgsContactGenerator.h:157: the narrow-phase query owner. One pointer (h:250); the query-building methods (h:180..:243) are
// not declared: ARTIST has no body of them and no caller.
class ContactGenerator
{
public:
    // DWARF CgsContactGenerator.h:161. The 4096-byte stand-in is retired: the members are the DWARF's,
    // with the counts it gives (2048 / 6000 / 4000) and the 128-byte alignment of each array.
    //
    // Layout evidence. CreateIOBuffer<QueryAccumulator> 0x828AE7F0 allocates 0x37C380 bytes and the
    // PS3 build allocates 0x364C80 (CreateIOBuffer in UpdateContactGeneration 0xCA3D7C); both follow
    // from one layout, element sizes X360 / PS3 (PrimitiveInstanceQuery 128 on both, GPInstance
    // 0xC0 / 0xB0, ContactPoints 0x230 on both):
    //   maQueryBuffer     +0x00080   2048 x 128 = 0x40000
    //   muNumQueries      +0x40080   (PS3 InstancePrimAggPair 0xC87978: `lwz r11,0x80(accumulator+0x40000)`)
    //   maInstanceBuffer  +0x40100   6000 x 0xC0 = 0x119400   (PS3: `addi r10,r10,0x100` after `addis r10,r10,4`)
    //   muNumInstances    +0x159500  (PS3 +0x141E00 = 0x40100 + 6000 x 0xB0, the address that function loads)
    //   maContactPoints   +0x159580  4000 x 0x230 = 0x222E00, ends at 0x37C380
    // (PS3: maContactPoints +0x141E80, ends at 0x364C80.) The three arrays are 128-byte aligned
    // members (the PS3 offsets 0x80 / 0x40100 / 0x141E80 are the next multiples of 128).
    //
    // DWARF declares Construct (h:165) and Destruct (h:169) on this type. ARTIST's instantiations make
    // no call into either (CreateIOBuffer 0x828AE7F0 is a bare Alloc; DestroyIOBuffer 0x828AE8B8 does
    // not call IOBuffer::Destruct), so both are empty: they replace the base-only ones the old
    // stand-in inherited.
    class QueryAccumulator : public CgsModule::IOBuffer   // a class: ARTIST's CreateIOBuffer<> symbol 0x828AE7F0 decorates it with V
    {
    public:
        CGS_ALIGN(128) PrimitiveInstanceQuery                  maQueryBuffer[2048];     // h:171
        u32                                                    muNumQueries;            // h:172
        CGS_ALIGN(128) rw::collision::GPInstance               maInstanceBuffer[6000];  // h:173
        u32                                                    muNumInstances;          // h:174
        CGS_ALIGN(128) rw::collision::GPInstance::ContactPoints maContactPoints[4000];  // h:176

        void Construct() {}   // h:165
        void Destruct() {}    // h:169
    };

    // h:245 (PS3 line table: body at :247, inlined by UpdateContactGeneration).
    void SetQueryAccumulator(QueryAccumulator* lpQueryAccumulator) { mpQueryAccumulator = lpQueryAccumulator; }

private:
    QueryAccumulator* mpQueryAccumulator;   // h:250
};

CGS_STATIC_ASSERT(offsetof(ContactGenerator::QueryAccumulator, maQueryBuffer)    == 0x00080, "maQueryBuffer +0x80 (PS3 0xC87978)");
CGS_STATIC_ASSERT(offsetof(ContactGenerator::QueryAccumulator, muNumQueries)     == 0x40080, "muNumQueries +0x40080 (PS3 0xC87978)");
CGS_STATIC_ASSERT(offsetof(ContactGenerator::QueryAccumulator, maInstanceBuffer) == 0x40100, "maInstanceBuffer +0x40100 (PS3 0xC87978)");
CGS_STATIC_ASSERT(offsetof(ContactGenerator::QueryAccumulator, muNumInstances)   == 0x159500, "muNumInstances after 6000 x 0xC0");
CGS_STATIC_ASSERT(offsetof(ContactGenerator::QueryAccumulator, maContactPoints)  == 0x159580, "maContactPoints, next multiple of 128");
CGS_STATIC_ASSERT(sizeof(ContactGenerator::QueryAccumulator) == 0x37C380, "ARTIST CreateIOBuffer<QueryAccumulator> 0x828AE7F0 allocates 0x37C380");

}
