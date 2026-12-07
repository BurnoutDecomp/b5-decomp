// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO_InputBuffer_PreScene.cpp
//
// Out-of-line bodies for the BrnWorld::WorldEntityIO::InputBuffer_PreScene accessors the X360
// ARTIST build emitted out-of-line. Each guarded accessor asserts the buffer's lock bit then
// touches a member:
//   read-lock  (status>>4 &1) => IsBufferLockedForReading()  (const getter)
//   write-lock (status>>3 &1) => IsBufferLockedForWriting()  (mutators)
// Member offsets are layout-derived (member-by-name / &member), not hardcoded. CGS_ASSERT stamps
// __FILE__/__LINE__, so the X360-baked d:\p4 path/lines (97/99/100) are not reproduced.
#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\worldentitymodule\\BrnWorldEntityModuleIO.h"
#include <cstddef>   // offsetof
#include <cstring>   // memcpy (the X360 XMemCpy block copy)

namespace BrnWorld
{
namespace WorldEntityIO
{
    void InputBuffer_PreScene::_AssertLayout()
    {
        // X360 32-bit byte offsets retired 2026-07-24: typed members (host pointers)
        // -> semantic-by-NAME layout; the X360 offsets live as comments in the header.
    }

    // X360 0x822BA228 (R, :96) -- read-lock; return &mActiveRaceCarInterface (this + 16). DWARF
    // BrnWorldEntityModuleIO.h:96 (const). Called by BrnWorld::WorldEntityModule::PreSceneUpdate.
    const InputBuffer_PreScene::ActiveRaceCarInterface*
    InputBuffer_PreScene::GetActiveRaceCarInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 96);
        return &mActiveRaceCarInterface;
    }

    // X360 0x822BA2D0 (R, :100) -- read-lock; return &mRequestInterface (this + 10496).
    const RequestInterface* InputBuffer_PreScene::GetRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_FILE, 100);
        return &mRequestInterface;
    }

    // X360 0x827A2888 (W, :99) -- write-lock; merge lrOther into mRequestInterface
    // (RequestInterface::Append OR-merges the two collision-world request flags).
    void InputBuffer_PreScene::AppendRequestInterface(const RequestInterface& lrOther)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 99);
        mRequestInterface.Append(lrOther);
    }

    // X360 0x827A27D0 (W, :97) -- write-lock; block-copy the 10480-byte race-car input payload
    // into mActiveRaceCarInterface (this + 16). The X360 XMemCpy(this+16, src, 0x28F0) is a plain
    // 10480-byte block copy.
    void InputBuffer_PreScene::SetActiveRaceCarInterface(const ActiveRaceCarInterface& lrInterface)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 97);
        mActiveRaceCarInterface = lrInterface;   // header-inline operator=: XMemCpy (0x827A2878)
    }
}
}

// DecFIGS BrnWorldEntityModuleIO.cpp:49: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<InputBuffer_PreScene> @0x827B8B48 calls.
// X360 0x822D8B18 -- IOBuffer status, the race-car interface Clear, then the two RequestInterface flag
// bytes (+10496/+10497) cleared.
void BrnWorld::WorldEntityIO::InputBuffer_PreScene::Construct()
{
    CgsModule::IOBuffer::Construct();
    mActiveRaceCarInterface.Clear();
    mRequestInterface.mbInvalidateCollisionWorld = false;
    mRequestInterface.mbValidateCollisionWorld   = false;
}

void BrnWorld::WorldEntityIO::InputBuffer_PreScene::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
