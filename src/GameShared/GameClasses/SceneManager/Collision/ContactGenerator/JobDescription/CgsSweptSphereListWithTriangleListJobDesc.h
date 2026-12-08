#pragma once

#include <new>

// CgsSceneManager::CgsCollision::SweptSphereListWithTriangleListStreamJobDesc — the descriptor
// for the streamed swept-sphere-vs-triangle-list collision pass (job-type id 14), the
// CONTINUOUS-collision leg of race-car world contact generation (a fast car sweeps its
// deformation spheres through the frame instead of testing them in place).
//
// ⭐ ADDED 2026-08-14 (walls leg 1). DWARF home: CgsSweptSphereListWithTriangleListJobDesc.h
// (the stream class at :104-146, its StreamCommand at :108-113). Written by
// BaseCollisionGenerator::RunCollideSweptSphereListWithTriangleListStream @0x828118A8
// (inlined Prepare stores: +0x00 producer / +0xF4 0.0f / +0xF8 the debug reader / +0xFF
// type 14 == `li r23, 0xE`) and consumed by ContactGeneratorJob::
// ExecuteSweptSphereListWithTriangleListStream @0x82925238 (a loud named gate until its
// kernel IntersectTriangle4SweptSphere @0x829238E8-family lands).
//
// The command record is what AddSweptSphereListWithTriangleListToStream @0x82811698 posts —
// byte-for-byte the same poster body as the sphere sibling @0x82811340, over a SweptSphereList
// instead of a SphereList. Same widening contract as the sibling (console command size 32,
// host sizeof(StreamCommand); runtime-carved ⇒ widen).
//
// ⭐ 2026-08-16 (swept leg): the non-stream sibling (DWARF :51, job-type 13) IS declared now —
// ContactGeneratorJob::ExecuteSweptSphereListWithTriangleListStream @0x82925238 builds one on
// its stack per command and hands it to the worker, exactly as the sphere stream arm does.

#include "types.hpp"
#include "GameShared/GameClasses/SceneManager/Collision/ContactGenerator/JobDescription/CgsCollisionJobDescription.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsSweptSphereList.h"
#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"

// Stream producer (pointer-only use here).
namespace CgsMemory { struct SimpleDataStreamProducer; }

namespace CgsSceneManager
{
namespace CgsCollision
{
    // =============================================================================================
    // The NON-stream descriptor (job-type 13) — DWARF :51, `Data { SweptSphereList
    // mSweptSphereList; TriangleList mTriangleList; }` at :90/:91, `Prepare(const
    // SweptSphereList*, const TriangleList*, CollisionResultList*, float32_t)` at :65.
    //
    // ⚠️ Prepare @0x828103E0 is MISSING FROM THE X360 EXPORT SET (a hole, not a nonexistent
    // function). Its 37 instructions were read straight out of the image and are
    // instruction-for-instruction the sphere sibling @0x82810100 with one word changed
    // (`li r11, 13` for `li r11, 5`), right down to the same 16-byte alignment tripwire and
    // the same "Spheres not aligned to 16 bytes" text — only the __FILE__ pointer differs,
    // and it resolves to this class's own header. The members sit at the same +0x00/+0x08
    // seats the copy loop uses (`stw ... 0(r3)`/`4(r3)` and `addi r9, r3, 8`).
    // =============================================================================================
    struct SweptSphereListWithTriangleListJobDesc : public CollisionJobDescription
    {

        bool Prepare(const SweptSphereList* lpSweptSphereList,
                     const TriangleList*    lpTriangleList,
                     CollisionResultList*   lpResultsList,
                     f32                    lfPadding);

        const SweptSphereList& GetSweptSphereList() const { return GetData()->mSweptSphereList; }
        const TriangleList& GetTriangleList() const { return GetData()->mTriangleList; }
    private:
        struct Data
        {
            SweptSphereList mSweptSphereList;
            TriangleList mTriangleList;
        };

        Data* GetData() { return reinterpret_cast<Data*>(maData); }
        const Data* GetData() const { return reinterpret_cast<const Data*>(maData); }
        CGS_STATIC_ASSERT(sizeof(Data) <= KU_MAX_DESC_DATA_SIZE, "SweptSphereListWithTriangleListJobDesc payload size");
    };

    struct SweptSphereListWithTriangleListStreamJobDesc : public CollisionJobDescription
    {
        // ARTIST stream factories pass a 32-byte, 16-aligned command.
        struct CGS_ALIGN(16) StreamCommand
        {
            SweptSphereList      mSphereList;   // DWARF h:110 (console 8B pair; host 16) — DWARF's own name, list of SWEPT spheres
            TriangleList         mTriList;      // DWARF h:111 (console 8B pair; host 16)
            f32                  mfPadding;     // DWARF h:112 (0.5f on the race-car world path)
            CollisionResultList* mpResultList;  // DWARF h:113 (the poster's fresh result list)
        };

        // X360 +0x00, the only member of the derived part (DWARF Data h:137-139).

        CgsMemory::SimpleDataStreamProducer* GetStreamProducer() const { return GetData()->mpStreamProducer; }

        // DWARF `bool Prepare(SimpleDataStreamProducer*, DebugRenderStreamReader*)`; the X360
        // inlines it into the Run dispatcher (stores quoted in the banner).
        bool Prepare(CgsMemory::SimpleDataStreamProducer* lpStreamProducer,
                     CgsDev::DebugRenderStreamReader*     lpDebugReader)
        {
            new (maData) Data;
            // Base stores first, then the producer (PS3 CgsSweptSphereListWithTriangleListJobDesc.cpp:135 / :137).
            CollisionJobDescription::Prepare(E_COLLISIONJOB_SWEPT_SPHERE_LIST_WITH_TRIANGLE_LIST_STREAM, 0, 0.0f,
                                             lpDebugReader);
            GetData()->mpStreamProducer = lpStreamProducer;   // 0x82811948  stw r22, 0x3D0(batch)
            return true;
        }

    private:
        struct Data
        {
            CgsMemory::SimpleDataStreamProducer* mpStreamProducer;
        };

        Data* GetData() { return reinterpret_cast<Data*>(maData); }
        const Data* GetData() const { return reinterpret_cast<const Data*>(maData); }
        CGS_STATIC_ASSERT(sizeof(Data) <= KU_MAX_DESC_DATA_SIZE, "SweptSphereListWithTriangleListStreamJobDesc payload size");
    };

    CGS_STATIC_ASSERT((sizeof(SweptSphereListWithTriangleListStreamJobDesc::StreamCommand) % 16 == 0),
                  "collide-stream command size must stay a multiple of 16 "
                  "(DataStreamCommandPoster::Construct tripwire :52)");
}
}
