#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h"
#include <cstddef>   // offsetof

// BrnWorld::WorldEntityIO::OutputBuffer_Prepare member, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU bodies the single X360-emitted accessor:
//
//   GetResourceRequestInterface() @ 0x822BA180  -> &mResourceRequestInterface (this + 4),
//                                                  asserts write-lock (bit 3)
//
// The asm tests the write-lock bit (`lbz r11,0(this); extrwi r11,r11,1,28` == bit 3 of
// the status byte == IsBufferLockedForWriting()), and on failure fires the assert via the
// streamed message "Not locked for writing\n" against
// ..\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h:73.
// It then returns the member address (this + 4). Modelled as the house CGS_ASSERT +
// member-address return (the streamed "\n" is dropped from the stringized condition, as in
// the sibling PropEntityIO::OutputBuffer_PreScene accessors).

namespace BrnWorld
{
namespace WorldEntityIO
{
    void OutputBuffer_Prepare::_AssertLayout()
    {
        // X360 32-bit byte offsets retired 2026-07-24: the buffer now holds the real
        // typed members (several contain host pointers), so per the x64 gate the
        // layout is semantic-by-NAME; the X360 offsets live as comments in the header.
    }

}
}

// DecFIGS BrnWorldEntityModuleIO.cpp:35: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<OutputBuffer_Prepare> @0x827B7670 calls.
// X360 0x822EDF20 -- IOBuffer status, the request queue Construct + Clear (0x822EDF50, as PostPhysics),
// then the scene input aggregate.
void BrnWorld::WorldEntityIO::OutputBuffer_Prepare::Construct()
{
    CgsModule::IOBuffer::Construct();
    mResourceRequestInterface.mRequestQueue.Construct();
    mResourceRequestInterface.mRequestQueue.Clear();
    mSceneInputInterface.Construct();
}

void BrnWorld::WorldEntityIO::OutputBuffer_Prepare::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
