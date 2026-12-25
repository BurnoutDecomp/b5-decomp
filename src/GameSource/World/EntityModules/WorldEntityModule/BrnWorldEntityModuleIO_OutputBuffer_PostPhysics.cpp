#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

#include <cstddef>   // offsetof

// BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics accessors, reconstructed from
// BURNOUT_X360_ARTIST.XEX (DWARF BrnWorldEntityModuleIO.h:234 struct). RECONCILED: the
// previously-committed Get()/mOutputPayload accessor is really the write-lock
// GetStatusInterface() (DWARF :249) returning mStatusInterface (:259, this + 822896).
// This TU now bodies all three X360-emitted accessors:
//
//   GetResourceRequestInterface() @ 0x822BA810  write-lock (bit 3) -> &mResourceRequestInterface (this + 4)      [DWARF :246]
//   GetStatusInterface() const    @ 0x827A2E78  read-lock  (bit 4) -> &mStatusInterface (this + 822896)          [DWARF :248]
//   GetStatusInterface()          @ 0x822BA8B8  write-lock (bit 3) -> &mStatusInterface (this + 822896)          [DWARF :249]
//   GetSceneInputInterface()      @ 0x822BA960  write-lock (bit 3) -> &mSceneInputInterface (this + 0x1020 == 4128)
//   GetSceneInputInterface() const@ 0x827A2F20  read-lock  (bit 4) -> &mSceneInputInterface (this + 0x1020 == 4128)  [added 2026-08-19]
//
// The read getter tests bit 4 (`extrwi r11,r11,1,27`), the writers test bit 3
// (`extrwi r11,r11,1,28`). The +822896 (0xC8E70) member address is computed by the asm as
// `addis r3,this,0xD; addi r3,r3,-0x7190`. The streamed "\n" is dropped from the stringized
// condition, as in the sibling OutputBuffer_Prepare accessor.

namespace BrnWorld
{
namespace WorldEntityIO
{
    void OutputBuffer_PostPhysics::_AssertLayout()
    {
        // X360 32-bit byte offsets retired 2026-07-24: the buffer now holds the real
        // typed members (several contain host pointers), so per the x64 gate the
        // layout is semantic-by-NAME; the X360 offsets live as comments in the header.
    }

    // X360 0x822EDFF0 (DecFIGS BrnWorldEntityModuleIO.cpp:136): IOBuffer status, the request
    // queue Construct+Clear, the status flags and the scene input aggregate.
    void OutputBuffer_PostPhysics::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mResourceRequestInterface.mRequestQueue.Construct();
        mResourceRequestInterface.mRequestQueue.Clear();
        mStatusInterface.Construct();
        mSceneInputInterface.Construct();
    }

}
}

// DecFIGS BrnWorldEntityModuleIO.cpp:145: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<OutputBuffer_PostPhysics> @0x827B7820 calls.
void BrnWorld::WorldEntityIO::OutputBuffer_PostPhysics::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
