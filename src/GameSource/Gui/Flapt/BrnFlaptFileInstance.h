#ifndef BRN_FLAPT_FILE_INSTANCE_H
#define BRN_FLAPT_FILE_INSTANCE_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"   // BrnFlapt::MovieClipRef
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "SharedClasses/Gui/Flapt/BrnFlaptFile.h"

// ============================================================================
// GameSource/Gui/Flapt/BrnFlaptFileInstance.h
//
// BrnFlapt::FlaptFileInstance — a live, instanced FlaptFile (one entry in
// FlaptManager::maFlaptFileInstances). Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Attested offsets (this group):
//   +0x00  mbIsActive            (lbz 0(this); IsActive() flag, GetRootMovieClip)
//   +0x24  mpRootMovieClipInstance (lwz 0x24(this); the root MovieClipInstance)
//
// The element stride is 52 bytes (0x34) — proven by FlaptManager::GetFile, which
// indexes maFlaptFileInstances with `mulli r5,0x34`. Interior bytes between the
// attested members are honestly opaque padding; grow this header additively as
// more FlaptFileInstance member TUs (SetData / Update / Render / FindComponent)
// land.
// ============================================================================

namespace BrnFlapt
{
    struct FlaptRenderer;   // FlaptFileInstance::Render draws through it
    struct MovieClipInstance;
}
struct RGBA;
namespace CgsMemory { class LinearMalloc; }

namespace BrnFlapt
{
    struct FlaptFileInstance
    {
        void Construct(const RGBA* lpAlternateTextColours, s32 liNumAlternateColours);
        void Prepare(CgsMemory::LinearMalloc* lpFlaptAllocator);
        void Destruct();

        // SetData @ 0x82471620 : bind a loaded FlaptFile resource to this instance --
        // rebind mpFile from the handle, allocate + construct the root
        // MovieClipInstance from the flapt allocator, rewind it to frame 0 and mark
        // the instance active. DWARF: SetData(ResourceHandle, FlaptRenderer*).
        void SetData(CgsResource::ResourceHandle lHandle, FlaptRenderer* lpRenderer);

        // GetRootMovieClip @ 0x8246B360 : assert IsActive() and a live root clip,
        // then return a MovieClipRef {mpRootMovieClipInstance, 0} by value (written
        // into the caller-provided out buffer).
        MovieClipRef GetRootMovieClip() const;

        // FindComponent @ 0x8246EBxx : look up a named timeline component by its
        // pre-hashed name and write a MovieClipRef onto it into lpOutRef. Declared
        // here (asm-attested arg order this/hash/out/name from the BrnFlaptFileRef.cpp
        // call site, r3..r6) so callers compile; the body lands with this class's TU.
        void FindComponent(u32 luHashedName, MovieClipRef* lpOutRef, const char* lpcDEBUGName);

        // Update / Render : the per-frame drive (called by FlaptManager::Update/Render
        // on the active instance). Declared here so the manager's drive compiles; the
        // bodies land with this class's own TUs.
        void Update(f32 lfTimeStep);
        void Render(FlaptRenderer* lpRenderer) const;

        // DWARF BrnFlaptFileInstance.h:104, in-class; no ARTIST copy (FlaptManager::GetFile
        // 0x8247309C reads the flag in line for its h:185 assert).
        bool IsActive() const { return mbIsActive; }

        bool mbIsActive;
        CgsResource::ResourcePtr<FlaptFile> mpFile;
        MovieClipInstance* mpRootMovieClipInstance;
        const RGBA* mpAlternateTextColours;
        s32 miNumAlternateColours;
        CgsMemory::LinearMalloc* mpLinearAlloc;
    };
}


namespace BrnFlapt {
// ---- GetRootMovieClip @ 0x8246B360 ---------------------------------------
inline MovieClipRef FlaptFileInstance::GetRootMovieClip() const
{
    CGS_ASSERT_AT(mbIsActive, "IsActive()", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptFileInstance.h", 135);
    CGS_ASSERT_AT(mpRootMovieClipInstance != 0, "mpRootMovieClipInstance", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptFileInstance.h", 136);
    MovieClipInstance* lpMovieClipInst = static_cast<MovieClipInstance*>(mpRootMovieClipInstance);
    CGS_ASSERT_AT(lpMovieClipInst != 0, "lpMovieClipInst", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flapt\\BrnFlaptMovieClipRef.h", 217);
    MovieClipRef lClip;
    lClip.mpMovieClipInst = lpMovieClipInst;
    lClip.mpTransform = 0;
    return lClip;
}
}

#endif // BRN_FLAPT_FILE_INSTANCE_H
