#pragma once

// Attrib::Gen::aftertouchcam -- generated AttribSys class (aftertouch-camera behaviour
// parameters). Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::aftertouchcam::aftertouchcam @ 0x82206680
//
// class-sourced (no recovered source or type information for this TU) -- same generated-ctor
// pattern as the sibling generated classes debrisparams / surfacelist. The X360 build
// inlines the generated accessor / `using` API away, so the constructor is the only
// aftertouchcam function in the ledger (minimal X360-faithful recon). Derives from
// Attrib::Instance. Instantiated by
// AbstractPool<...>::AllocateVoid<BehaviourAftertouchCam>() (Camera::BehaviourAftertouchCam's
// pool allocator), per the dossier's "called by".
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"

namespace Attrib
{
namespace Gen
{
    class aftertouchcam : private Instance
    {
    public:
        // The FULL 64-bit class key, as the AttribSys class registry hashes it (the whole
        // doubleword). Recorded here 2026-08-01 because DirectorResourceManager::Prepare
        // @0x8225E3FC builds a bare Attrib::RefSpec over it -- `lis 0x6323 / ori 0x88D6 /
        // lis 0x75E6 / ori 0x2FC1 / insrdi` -- to seed its mAfterTouchCam member; the
        // low word alone would MISS, exactly like the shotgroup/cameradefaults keys.
        static const u64 KU_AFTERTOUCHCAM_CLASS_KEY = 0x75E62FC1632388D6ULL;

        explicit aftertouchcam(Collection* lpCollection = 0, void* lpOwner = 0);

        // ⭐ THE REAL CONSTRUCTOR THE ONE CONSOLE CALL SITE USES. The single aftertouchcam
        // ctor symbol in the image chains Attrib::Instance(const RefSpec&, void*), not the
        // Collection* overload above -- i.e. it is built over a shot's REFERENCE SPEC, the
        // same shape Attrib::Gen::iceanim carries. Both call sites
        // (BehaviourManager::NewBehaviour and ArbStateTestbed::Update) hand it the shot
        // attribute block, which is a RefSpec. Same guard order and the same class constant
        // as the sibling above, so the two agree.
        aftertouchcam(const Attrib::RefSpec& lrRefSpec, void* lpOwner);

        // The collection this instance resolved (mpCollection != 0); the aftertouch camera
        // asserts it before every Update.
        using Instance::IsValid;

        // DWARF aftertouchcam.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute (largest first, then in
        // reverse-alphabetical order).
        struct _LayoutStruct
        {
            f32          Pitch;                           // +0x00
            f32          MinHeight;                       // +0x04
            f32          MinDistance;                     // +0x08
            f32          MaxHeight;                       // +0x0C
            f32          MaxDistance;                     // +0x10
            f32          FOV;                             // +0x14
        };

        // The generated per-attribute reads over the resolved 24-byte layout block (the
        // debug-info accessor names). The offsets are the ones BehaviourAftertouchCam::Update
        // reads: the pitch in degrees at +0x00, the slow/fast height pair at +0x04 / +0x0C,
        // the slow/fast distance pair at +0x08 / +0x10 (each eased by speed from the first of
        // its pair to the second), and the FOV it publishes at +0x14.
        const f32& Pitch() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Pitch; }
        const f32& MinHeight() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MinHeight; }
        const f32& MinDistance() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MinDistance; }
        const f32& MaxHeight() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxHeight; }
        const f32& MaxDistance() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxDistance; }
        const f32& FOV() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FOV; }
    };

    // Chain the Instance ctor, assert the collection's class is ClassName::aftertouchcam,
    // then give the instance a default data area (0x18 bytes) if it has none.
    inline aftertouchcam::aftertouchcam(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        // Compare the full class key constructed by ARTIST at 0x822066AC.
        if (GetClass() != KU_AFTERTOUCHCAM_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_AFTERTOUCHCAM_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x18u);
    }

    inline aftertouchcam::aftertouchcam(const Attrib::RefSpec& lrRefSpec, void* lpOwner)
        : Instance(lrRefSpec, lpOwner)
    {

        if (GetClass() != KU_AFTERTOUCHCAM_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_AFTERTOUCHCAM_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x18u);
    }
}
}
