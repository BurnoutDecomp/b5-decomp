#ifndef CGS_MOVIE_PLAYER_CHUNK_BUFFER_H
#define CGS_MOVIE_PLAYER_CHUNK_BUFFER_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "types.hpp"
#include <cstddef>   // size_t
#include <cstring>   // std::memset (Reset)
#include "coreallocator/icoreallocator_interface.h"   // EA::Allocator::ICoreAllocator

// X360-native CgsGraphics movie-player support types. These are the console movie
// player's on-disk EA-chunk container helpers and its RenderWare-allocator bridge --
// distinct from the PC FFmpeg substitution in CgsMoviePlayer.h (which reuses only the
// CgsGraphics::MoviePlayer NAME for the front-end interface). Layouts recovered from the
// DecFIGS DWARF (CgsMoviePlayer.h:113/149/161) and the X360 method asm.

namespace rw { struct IResourceAllocator; }

namespace CgsGraphics
{
    // EacChunkDef @ CgsMoviePlayer.h:149. An 8-byte EA-chunk record header: a 4CC id
    // (aliased as a u32 type) followed by the little-endian chunk size, including the header.
    struct EacChunkDef
    {
        union
        {
            char id[4];   // +0x00  4-character chunk tag
            u32  type;    // +0x00  same bytes as a u32
        };
        u32 muSize;       // +0x04  chunk payload byte size
    };

    static const s32 KI_MAX_CHUNKS_IN_SET = 16;   // CgsMoviePlayer.h:163

    // ChunkBuffer @ CgsMoviePlayer.h:161. A ring of up to 16 EA-chunk records read into a
    // single byte buffer; mauChunkOffsets[i] is the byte offset of chunk i (including its
    // 8-byte EacChunkDef header) within mpcBuffer.
    struct ChunkBuffer
    {
        s32   miBufferSize;                          // +0x00
        char* mpcBuffer;                             // +0x04 backing byte buffer
        u32   mauChunkOffsets[KI_MAX_CHUNKS_IN_SET]; // +0x08..+0x48 per-chunk byte offset
        u32   muCurrentChunk;                        // +0x48 highest chunk index read
        u32   muCurrentChunkRead;                    // +0x4C bytes read into the current chunk
        u32   muChunkBufferPos;                      // +0x50 write cursor

        void Construct(s32 liBufferSize, char* lpcBuffer)
        {
            miBufferSize = liBufferSize;
            mpcBuffer = lpcBuffer;
        }

        // DecFIGS CgsMoviePlayer.h:169 (called by MoviePlayer::ResetChunkSet, DWARF CgsMoviePlayer.cpp).
        void Reset()
        {
            muCurrentChunk = 0;
            muCurrentChunkRead = 0;
            muChunkBufferPos = 0;
        }

        // GetChunkDef @ 0x827E9F48: pointer to chunk luIndex's EacChunkDef header.
        EacChunkDef* GetChunkDef(u32 luIndex);
        // DecFIGS CgsMoviePlayer.h:175. The EA chunk sizes are little-endian.
        u32 GetChunkSize(u32 luIndex)
        {
            const u32 luValue = GetChunkDef(luIndex)->muSize;
            return (luValue >> 24) | ((luValue >> 8) & 0x0000FF00u)
                 | ((luValue << 8) & 0x00FF0000u) | (luValue << 24);
        }
        // GetChunkData @ 0x827EA0A0: pointer to chunk luIndex's payload (past the 8-byte header).
        void*        GetChunkData(u32 luIndex);
        // CgsMoviePlayer.h -- the 4-character tag of chunk luIndex.
        char*        GetChunkId(u32 luIndex) { return GetChunkDef(luIndex)->id; }
        // CgsMoviePlayer.h -- chunk luIndex as read, header included (no read-state checks).
        void*        GetChunk(u32 luIndex) { return mpcBuffer + mauChunkOffsets[luIndex]; }
    };

    // MoviePlayerCoreAllocator @ CgsMoviePlayer.h:113. An EA::Allocator::ICoreAllocator
    // that forwards onto a RenderWare resource allocator and counts outstanding blocks.
    struct MoviePlayerCoreAllocator : public EA::Allocator::ICoreAllocator
    {
        // DWARF CgsMoviePlayer.h:113 lists the constructor and the destructor with no declaration line of their
        // own (the definition entries carry the class's line): both are implicit.

        void Construct(rw::IResourceAllocator* lpAllocator)
        {
            mpAllocator = lpAllocator;
            miAllocations = 0;
        }
        void Destruct();

        void* Alloc(size_t nSize, const char* pName, unsigned int nFlags) ;
        void* Alloc(size_t nSize, const char* pName, unsigned int nFlags,
                    unsigned int nAlignment, unsigned int nAlignmentOffset = 0) ;
        void  Free(void* pBlock, size_t nSize = 0) ;

    private:
        int                      miAllocations;  // +0x04 (after vtable) outstanding block count
        rw::IResourceAllocator*  mpAllocator;    // +0x08 backing RenderWare allocator
    };
}

#ifndef CGS_ARTIST_CGSMOVIEPLAYER_H_FILE
#define CGS_ARTIST_CGSMOVIEPLAYER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\graphics\\movieplayer\\CgsMoviePlayer.h"   // the path these bodies' asserts carry in ARTIST
#endif
#ifndef CGS_ARTIST_CGSMOVIEPLAYER_H_FILE2
#define CGS_ARTIST_CGSMOVIEPLAYER_H_FILE2 "..\\..\\..\\GameShared\\GameClasses\\Graphics/MoviePlayer/CgsMoviePlayer.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGraphics {
    // GetChunkDef @ 0x827E9F48. Bounds-checks luIndex against muCurrentChunk (a1[18],
    // offset 0x48) and -- when reading the in-progress current chunk -- that its header
    // has been fully read (muCurrentChunkRead, a1[19] @0x4C, >= 8 bytes). Returns the
    // chunk header at mpcBuffer + mauChunkOffsets[luIndex]:
    //   result = a1[luIndex + 2] + a1[1]  ==  mauChunkOffsets[luIndex] + mpcBuffer.
    inline EacChunkDef* ChunkBuffer::GetChunkDef(u32 luIndex)
    {
        CGS_ASSERT_STREAM_AT(luIndex <= muCurrentChunk,
            "Chunk index " << luIndex << " has not been read\n", CGS_ARTIST_CGSMOVIEPLAYER_H_FILE, 467);
        CGS_ASSERT_STREAM_AT(!(luIndex == muCurrentChunk && muCurrentChunkRead < sizeof(EacChunkDef)),
            "Chunk " << luIndex << " is being read, but header has not been completed\n",
            CGS_ARTIST_CGSMOVIEPLAYER_H_FILE, 471);

        return reinterpret_cast<EacChunkDef*>(mpcBuffer + mauChunkOffsets[luIndex]);
    }

    // ARTIST 827EA0A0 validates the decoded size before returning the payload.
    inline void* ChunkBuffer::GetChunkData(u32 luIndex)
    {
        CGS_ASSERT_STREAM_AT(GetChunkSize(luIndex) != 0,
            "NULL Chunk", CGS_ARTIST_CGSMOVIEPLAYER_H_FILE, 493);
        return mpcBuffer + mauChunkOffsets[luIndex] + sizeof(EacChunkDef);
    }

    // The plain allocation: every movie-player block comes out of the RenderWare allocator as a
    // single main-memory lane at 16-byte alignment (the other lanes keep the identity {0, 1}).
    // Logged under message filter bit 0; counts the outstanding blocks.
    inline void* MoviePlayerCoreAllocator::Alloc(size_t nSize, const char* /*pName*/, unsigned int /*nFlags*/)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Allocate " << static_cast<u32>(nSize) << " bytes\n";

        CGS_ASSERT_AT(mpAllocator != 0, "mpAllocator", CGS_ARTIST_CGSMOVIEPLAYER_H_FILE2, 127);

        void* lpAlloc = mpAllocator->AllocateMemoryResource(nSize, 16, 0);
        CGS_ASSERT_AT(lpAlloc != 0, "lpAlloc", CGS_ARTIST_CGSMOVIEPLAYER_H_FILE2, 129);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "    " << lpAlloc << "\n";

        ++miAllocations;
        return lpAlloc;
    }

    // The aligned allocation is not supported by the movie player: it fires the (non-gating)
    // assert and hands back null.
    inline void* MoviePlayerCoreAllocator::Alloc(size_t /*nSize*/, const char* /*pName*/, unsigned int /*nFlags*/,
                                          unsigned int /*nAlignment*/, unsigned int /*nAlignmentOffset*/)
    {
        CGS_FAIL_STREAM_AT("Invalid allocation\n", CGS_ARTIST_CGSMOVIEPLAYER_H_FILE2, 137);
        return 0;
    }
}

#endif // CGS_MOVIE_PLAYER_CHUNK_BUFFER_H
