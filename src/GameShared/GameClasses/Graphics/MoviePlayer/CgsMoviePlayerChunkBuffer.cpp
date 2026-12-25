// X360-native movie-player chunk-buffer accessors + the core-allocator teardown thunk.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//
//   CgsGraphics::ChunkBuffer::GetChunkDef                          @ 0x827E9F48
//   CgsGraphics::ChunkBuffer::GetChunkData                         @ 0x827EA0A0
//   CgsGraphics::MoviePlayerCoreAllocator::'vector deleting destructor' @ 0x827DBAC0
//   CgsGraphics::MoviePlayerCoreAllocator::Alloc (both overloads) and ::Free -- the three
//   virtuals of its vtable after the destructor. As everywhere in this build, the vtable
//   holds the aligned Alloc ahead of the plain one (overloads in reverse order).
//
#include "GameShared/GameClasses/Graphics/MoviePlayer/CgsMoviePlayerChunkBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gxMessageFilterFlags / gpDebugPrint
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStreamBase
#include "rw/rwcore_structs.h"                         // rw::IResourceAllocator / Resource / ResourceDescriptor

#define CGS_ARTIST_MOVIE_PLAYER_FILE "..\\..\\..\\GameShared\\GameClasses\\Graphics/MoviePlayer/CgsMoviePlayer.h"
#define CGS_ARTIST_MOVIE_CHUNK_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\movieplayer\\CgsMoviePlayer.h"

namespace CgsGraphics
{

    // Return a block to the RenderWare allocator as a main-memory-lane resource (the other lanes
    // null). Logged under message filter bit 0. The outstanding count is not touched here.
    void MoviePlayerCoreAllocator::Free(void* pBlock, size_t /*nSize*/)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Free " << pBlock << "\n";

        mpAllocator->FreeMemoryResource(pBlock);
    }
}

#undef CGS_ARTIST_MOVIE_CHUNK_FILE
#undef CGS_ARTIST_MOVIE_PLAYER_FILE
