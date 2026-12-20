#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x8246E398 uses the absolute ResourcePtr assertion path.
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/Flapt/BrnFlaptFileInstance.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptFileInstance.cpp"
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"   // BrnFlapt::MovieClipInstance (Update/Render forward targets)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // gpDebugPrint / gxMessageFilterFlags (SetData usage print)
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"    // CgsMemory::LinearMalloc (root clip allocation)
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
// BrnFlapt::FlaptFileInstance member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//
//   GetRootMovieClip @ 0x8246B360
//   SetData          @ 0x82471620
//   Update           @ 0x82471820
//   Render           @ 0x82472480
//   Construct / Prepare / Destruct (inlined into FlaptManager::Construct
//     @0x82472530 / Prepare @0x8246D548 / Destruct @0x8246E298)
//
// GetRootMovieClip guards three conditions then constructs a MovieClipRef in the
// caller-provided out buffer:
//   1. IsActive()                 (lbz 0(this))          -- BrnFlaptFileInstance.h:135
//   2. mpRootMovieClipInstance     (lwz 0x24(this))       -- BrnFlaptFileInstance.h:136
//   3. lpMovieClipInst (the same   (re-read 0x24(this))   -- BrnFlaptMovieClipRef.h:217
//      pointer, asserted again by the inlined MovieClipRef constructor)
// then writes the MovieClipRef: *out = mpRootMovieClipInstance; out[1] = 0.
// The X360-baked file/line cites are discarded per project convention.
namespace BrnFlapt
{

namespace
{
    // The file-local invalid-file handle mpFile is (re)bound to (the X360 .data
    // static @dword_82FB3C6C, referenced by the inlined Construct/Destruct in
    // FlaptManager @0x82472530/@0x8246E298). BaseResourcePtr::CreateFromHandle
    // dereferences the handle's owner slot unconditionally to copy its identity,
    // so the handle references a static zero-identity sentinel node: binding to it
    // leaves mpFile with no resource memory and no alias-ring link -- exactly the
    // "invalid handle" result.
    CgsResource::BaseResourcePtr sInvalidFlaptFileOwner;
    const CgsResource::ResourceHandle skInvalidHandle = { &sInvalidFlaptFileOwner, 0 };
}

void FlaptFileInstance::Construct(const RGBA* lpAlternateTextColours,
                                  s32 liNumAlternateColours)
{
    // ARTIST inlines this into FlaptManager::Construct 0x82472530: the assert there (0x82472610) bakes this file's
    // path and line 50 (li r5,0x32).
    CGS_ASSERT_AT(lpAlternateTextColours != 0, "lpAlternateTextColours", CGS_ARTIST_FILE, 50 /* ARTIST 0x82472618 */);

    mbIsActive = false;
    mpFile = skInvalidHandle;
    mpRootMovieClipInstance = 0;
    mpAlternateTextColours = lpAlternateTextColours;
    miNumAlternateColours = liNumAlternateColours;
    mpLinearAlloc = 0;
}

void FlaptFileInstance::Prepare(CgsMemory::LinearMalloc* lpFlaptAllocator)
{
    mpLinearAlloc = lpFlaptAllocator;
}

void FlaptFileInstance::Destruct()
{
    // The X360 tears an instance down only if it is live (lbz/beq guard
    // @0x8246E2AC): deactivate, unbind the file, drop the allocator.
    if (mbIsActive)
    {
        mbIsActive = false;
        mpFile = skInvalidHandle;
        mpLinearAlloc = 0;
    }
}

// ---- SetData @ 0x82471620 --------------------------------------------------
// Bind a loaded FlaptFile resource to this (inactive) instance: rebind mpFile from
// the handle, allocate the root MovieClipInstance from the flapt allocator,
// construct it over the file's first serialised MovieClip as "_root" (no parent),
// rewind it to frame 0, and mark the instance active.
void FlaptFileInstance::SetData(CgsResource::ResourceHandle lHandle,
                                FlaptRenderer* lpRenderer)
{
    CGS_ASSERT_AT(!mbIsActive, "!IsActive()", CGS_ARTIST_FILE, 107);
    CGS_ASSERT_AT(lpRenderer != 0, "lpRenderer", CGS_ARTIST_FILE, 108);

    mpFile = lHandle;

    CGS_ASSERT_STREAM_AT(mpFile->muNumMovieClips > 0,
    "Error - invalid FLApt file with mo movieclips", CGS_ARTIST_FILE, 112);

    mpRootMovieClipInstance =
        static_cast<MovieClipInstance*>(mpLinearAlloc->Malloc(sizeof(MovieClipInstance)));
    CGS_ASSERT_AT(mpRootMovieClipInstance != 0, "mpRootMovieClipInstance", CGS_ARTIST_FILE, 116);

    mpRootMovieClipInstance->Construct(mpFile->mpaMovieClips, "_root", 0,
                                       mpLinearAlloc, lpRenderer,
                                       mpAlternateTextColours,
                                       miNumAlternateColours);
    mpRootMovieClipInstance->GotoFrame(0);

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "FLApt: allocated "
                                   << static_cast<s32>(mpLinearAlloc->GetUsage())
                                   << "b runtime data for file\n";
    }

    mbIsActive = true;
}

// ---- Update @ 0x82471820 ---------------------------------------------------
// Per-frame tick: guard the instance is live with a bound movie, then advance the
// root clip tree by the time step.
void FlaptFileInstance::Update(f32 lfTimeStep)
{
    CGS_ASSERT_AT(mbIsActive, "IsActive()", CGS_ARTIST_FILE, 144 /* ARTIST 0x82471868 */);
    CGS_ASSERT_AT(mpFile->muNumMovieClips > 0, "mpFile->muNumMovieClips > 0", CGS_ARTIST_FILE, 145 /* ARTIST 0x82471898 */);
    CGS_ASSERT_AT(mpRootMovieClipInstance != 0, "mpRootMovieClipInstance", CGS_ARTIST_FILE, 146 /* ARTIST 0x824718C0 */);

    mpRootMovieClipInstance->Update(lfTimeStep);
}

// ---- Render @ 0x82472480 ---------------------------------------------------
// Per-frame draw: same three guards, then draw the root clip tree through the
// manager's renderer.
void FlaptFileInstance::Render(FlaptRenderer* lpRenderer)
{
    CGS_ASSERT_AT(mbIsActive, "IsActive()", CGS_ARTIST_FILE, 162 /* ARTIST 0x824724BC */);
    CGS_ASSERT_AT(mpFile->muNumMovieClips > 0, "mpFile->muNumMovieClips > 0", CGS_ARTIST_FILE, 163 /* ARTIST 0x824724EC */);
    CGS_ASSERT_AT(mpRootMovieClipInstance != 0, "mpRootMovieClipInstance", CGS_ARTIST_FILE, 164 /* ARTIST 0x82472514 */);

    mpRootMovieClipInstance->Render(lpRenderer);
}

// ---- GetRootMovieClip @ 0x8246B360 ---------------------------------------
MovieClipRef FlaptFileInstance::GetRootMovieClip() const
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

// ---- FindComponent @ 0x8246E958 -----------------------------------------
// Resolve the component hash through FlaptFile's authored IndexPath table,
// walking the already-constructed live clip tree from the root.
MovieClipRef* FlaptFileInstance::FindComponent(u32 luHash, MovieClipRef* lpOutRef,
                                                const char* lpcName) const
{
    CGS_ASSERT_AT(mbIsActive, "IsActive()", CGS_ARTIST_FILE, 182);
    CGS_ASSERT_AT(mpFile->muNumMovieClips > 0, "mpFile->muNumMovieClips > 0", CGS_ARTIST_FILE, 183);
    CGS_ASSERT_AT(mpFile->muNumComponents > 0, "mpFile->muNumComponents > 0", CGS_ARTIST_FILE, 184);
    CGS_ASSERT_AT(mpRootMovieClipInstance != 0, "mpRootMovieClipInstance", CGS_ARTIST_FILE, 185);
    CGS_ASSERT_AT(lpOutRef != 0, "lpOutRef", CGS_ARTIST_FILE, 186);
    CGS_ASSERT_AT(mpFile->mpaComponentNames != 0, "lpName", CGS_ARTIST_FILE, 191);
    CGS_ASSERT_AT(mpFile->mpaComponentPaths != 0, "mpFile->mpaComponentPaths", CGS_ARTIST_FILE, 192);

    for (u32 luComponent = 0; luComponent < mpFile->muNumComponents; ++luComponent)
    {
        if (mpFile->mpaComponentNames[luComponent].muHash != luHash)
            continue;

        const IndexPath& lrPath = mpFile->mpaComponentPaths[luComponent];
        CGS_ASSERT_AT(lrPath.muDepth > 0, "lpPath->muDepth > 0", CGS_ARTIST_FILE, 202);

        MovieClipInstance* lpInstance = mpRootMovieClipInstance;
        for (u32 luDepth = 0; luDepth + 1u < lrPath.muDepth; ++luDepth)
            lpInstance = lpInstance->GetNthChild(lrPath.mauPath[luDepth]);

        lpInstance->GetNthChild(lrPath.mauPath[lrPath.muDepth - 1u], lpOutRef);
        return lpOutRef;
    }

    (void)lpcName; // only decorates ARTIST's streamed assertion text
    CGS_FAIL_AT("Unable to find FLApt component", CGS_ARTIST_FILE, 214);
    return lpOutRef;
}

}

#undef CGS_ARTIST_FILE
