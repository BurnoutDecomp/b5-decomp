
#include "GameShared/GameClasses/Graphics/CgsBufferedDispatchFrame.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT (BeginAssert/FireAssert/EndAssert)

#include <new>      // ::operator new[] / ::operator delete[] (the frame-pointer array backing)
#include "rw/core/memory/memoryfunctions.h"

// =============================================================================
// CgsBufferedDispatchFrame.cpp
//
// Bodies for CgsGraphics::BufferedDispatchFrame, the N-deep ring of
// CgsGraphics::DispatchFrame objects with independent write/read cursors.
// Store-for-store from the BURNOUT_X360_ARTIST.XEX disassembly:
//
//   CgsGraphics::BufferedDispatchFrame::Construct                @ 0x827F97F8
//   CgsGraphics::BufferedDispatchFrame::Destruct                 @ 0x827ECE90
//   CgsGraphics::BufferedDispatchFrame::Swap                     @ 0x827E7768
//   CgsGraphics::BufferedDispatchFrame::GetDispatchListForWrite  @ 0x827E77A8
//   CgsGraphics::BufferedDispatchFrame::GetDispatchBinForWrite   @ 0x827E7828
//   CgsGraphics::BufferedDispatchFrame::GetDispatchFrameForWrite @ 0x827E7898
//   CgsGraphics::BufferedDispatchFrame::GetDispatchFrameForRead  @ 0x827E7900
//
// The X360 maps `sub_82C08C00` to operator new[] (it is the same `new T[n]`
// helper the shader-constant / texture-scope TUs use). The per-slot
// DispatchFrame objects come from the RenderWare aligned allocator
// at 0x82F91A04 and are freed through its free slot at 0x82F91A0C.
// =============================================================================

#define CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\CgsBufferedDispatchFrame.cpp"

namespace CgsGraphics
{

// @ 0x827E7968
BufferedDispatchFrame::BufferedDispatchFrame()
{
    muCurrentFrameForWrite = 0;
    muNumDispatchFrames = 2;
    muCurrentFrameForRead = 1;
    mapDispatchFrame = NULL;
}

// @ 0x827F97F8
// Allocate the per-slot frame-pointer array (one entry per muNumDispatchFrames),
// then allocate + Construct one DispatchFrame per slot through the RenderWare
// aligned allocator. Cursors start at write=0; with more than one frame the read
// cursor leads by one (read=1), otherwise it stays at its constructed value.
// muNumDispatchFrames must already be set (SetNumDispatchFrames) before this runs.
void BufferedDispatchFrame::Construct(u32 luFramesPerList, u32 luBinSizeQwords, rw::IResourceAllocator* lpAllocator)
{
    mapDispatchFrame = new DispatchFrame*[muNumDispatchFrames];

    for (u32 i = 0; i < muNumDispatchFrames; ++i)
    {
        // DWARF CgsBufferedDispatchFrame.cpp:47 scopes only i, and DispatchFrame declares no constructor
        // (CgsDispatcher.h:238): the slot takes the raw aligned block, then Construct (ARTIST 0x827F9864).
        mapDispatchFrame[i] = static_cast<DispatchFrame*>(rwAlignedMemoryFunctions.rwmalloc(sizeof(DispatchFrame), 16u));
        mapDispatchFrame[i]->Construct(luFramesPerList, luBinSizeQwords, lpAllocator);
    }

    muCurrentFrameForWrite = 0;
    if (muNumDispatchFrames > 1)
    {
        muCurrentFrameForRead = 1;
    }
}

// The native vtable, rather than a guessed lifecycle implementation, establishes
// these two ICF-folded bodies.
bool BufferedDispatchFrame::Prepare()
{
    // Native vtable820D5174 slot1 points to ICF body82C296C8.
    return true;
}

bool BufferedDispatchFrame::Release()
{
    // Native vtable820D5174 slot2 shares the same real return-true body.
    return true;
}

// @ 0x827ECE90
// Release + free every per-slot DispatchFrame (aligned free), free the
// frame-pointer array, then reset all members to the empty state.
void BufferedDispatchFrame::Destruct()
{
    for (u32 luFrame = 0; luFrame < muNumDispatchFrames; ++luFrame)
    {
        mapDispatchFrame[luFrame]->Release();
        mapDispatchFrame[luFrame]->~DispatchFrame();
        rwAlignedMemoryFunctions.rwfree(mapDispatchFrame[luFrame]);
    }

    delete[] mapDispatchFrame;

    mapDispatchFrame       = NULL;
    muNumDispatchFrames    = 0;
    muCurrentFrameForRead  = 0;
    muCurrentFrameForWrite = 0;
}

// @ 0x827E7768
// Advance both cursors by one, wrapping each back to 0 when it reaches
// muNumDispatchFrames (the ring length).
void BufferedDispatchFrame::Swap()
{
    ++muCurrentFrameForWrite;
    ++muCurrentFrameForRead;

    if (muCurrentFrameForWrite >= muNumDispatchFrames)
    {
        muCurrentFrameForWrite = 0;
    }
    if (muCurrentFrameForRead >= muNumDispatchFrames)
    {
        muCurrentFrameForRead = 0;
    }
}

// @ 0x827E77A8
// List `luListId` of the frame under the write cursor.
DispatchList& BufferedDispatchFrame::GetDispatchListForWrite(u32 luListId)
{
    CGS_ASSERT_AT(muNumDispatchFrames > muCurrentFrameForWrite,
        "muNumDispatchFrames > muCurrentFrameForWrite",
            CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE, 171 /* ARTIST 0x827E77DC */);


    return *mapDispatchFrame[muCurrentFrameForWrite]->GetList(luListId);
}

// @ 0x827E7828
// Embedded dispatch bin of the frame under the write cursor (X360: frame + 0x80).
DispatchBin& BufferedDispatchFrame::GetDispatchBinForWrite()
{
    CGS_ASSERT_AT(muNumDispatchFrames > muCurrentFrameForWrite,
        "muNumDispatchFrames > muCurrentFrameForWrite",
            CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE, 189 /* ARTIST 0x827E7854 */);


    return mapDispatchFrame[muCurrentFrameForWrite]->GetBin();
}

// @ 0x827E7898
// The frame under the write cursor.
DispatchFrame& BufferedDispatchFrame::GetDispatchFrameForWrite()
{
    CGS_ASSERT_AT(muNumDispatchFrames > muCurrentFrameForWrite,
        "muNumDispatchFrames > muCurrentFrameForWrite",
            CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE, 207 /* ARTIST 0x827E78C4 */);


    return *mapDispatchFrame[muCurrentFrameForWrite];
}

// @ 0x827E7900
// The frame under the read cursor.
DispatchFrame& BufferedDispatchFrame::GetDispatchFrameForRead()
{
    CGS_ASSERT_AT(muNumDispatchFrames > muCurrentFrameForRead,
        "muNumDispatchFrames > muCurrentFrameForRead",
            CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE, 226 /* ARTIST 0x827E792C */);


    return *mapDispatchFrame[muCurrentFrameForRead];
}

} // namespace CgsGraphics

#undef CGS_ARTIST_CGSBUFFEREDDISPATCHFRAME_FILE
