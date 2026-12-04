#pragma once

// The two query records the scene manager's ContactGenerator::QueryAccumulator holds, at their
// DWARF home (GameShared/Jobs/ContactGeneration/ContactGeneration.h:34 and :42). Only these two
// are declared: the header's ContactGenerationJobData (:58) is PS3 job data with no X360 attestation.
//
// Layout evidence (QueryAccumulator, DWARF CgsContactGenerator.h:161):
//   * PS3 ContactGenerator::InstancePrimAggPair 0xC87978 reads the query count at accumulator +0x40080
//     (`lwz r11,0x80(r7)` with r7 = accumulator + 0x40000) and the instance array at +0x40100, so
//     2048 queries span 0x40000 from +0x80: each PrimitiveInstanceQuery occupies 128 bytes although
//     its four members total 24. The record is 128-byte aligned.
//   * X360 CreateIOBuffer<QueryAccumulator> 0x828AE7F0 allocates 0x37C380 bytes; that size needs the
//     same 128-byte stride (see CgsContactGenerationIO.h, which pins every offset).

#include "types.hpp"

namespace rw { namespace collision { struct GPInstance; } }

// DWARF ContactGeneration.h:34
struct PrimitiveInstanceBatch
{
    rw::collision::GPInstance* instances;   // h:35
    u32                        numInstances; // h:36
};

// DWARF ContactGeneration.h:42
struct CGS_ALIGN(128) PrimitiveInstanceQuery
{
    enum QueryType                           // h:43
    {
        HETROGENEOUS_PAIR      = 1,
        HETROGENEOUS_BATCH_1XN = 2
    };

    QueryType              type;     // h:49
    f32                    padding;  // h:50
    PrimitiveInstanceBatch batch1;   // h:51
    PrimitiveInstanceBatch batch2;   // h:52
};

CGS_STATIC_ASSERT(sizeof(PrimitiveInstanceQuery) == 128, "PrimitiveInstanceQuery stride 128 (PS3 +0x40080 / X360 0x37C380)");
