#include "GameSource/Resource/BrnGameDataModuleIO.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Resource/BrnGameDataModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_BRNGAMEDATAMODULEIO_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\resource\\BrnGameDataModuleIO.h"
// BrnResource::GameDataIO::InputBuffer / OutputBuffer -- the lock-guarded IO-buffer accessors:
//   InputBuffer::GetRequestInterface() const/non-const     @ 0x82663F90 / 0x823B1788  -> &mRequestInterface
//   InputBuffer::GetAttribSysRequestInterface() non/const  @ 0x823B1830 / 0x82664038  -> &mAttribSysRequestInterface
//   OutputBuffer::GetAllocatorList() const                 @ 0x823B18D8               -> *(mpAllocatorList)
//   OutputBuffer::SetAllocatorList()                       @ 0x826640E0               ->  mpAllocatorList
//   OutputBuffer::GetLiveUpdateStatus()                    @ 0x823B1638               -> &mbLiveUpdateStatus
//   OutputBuffer::SetLiveUpdateStatus()                    @ 0x82663E30               ->  mbLiveUpdateStatus
// Each tests the inherited CgsModule::IOBuffer read/write-lock bit (bit 4 read / bit 3 write) via
// IsBufferLockedFor{Reading,Writing}() and then reads/writes the named member. See the AttribSys/
// OutputBuffer FLAGs in the header (opaque AttribSys storage; the +4 pointer layout fix).
//
// The GetRequestInterface overloads are thin lock-guarded accessors that hand back the embedded
// RequestInterface<32768>
// (which lands at this+4, right after the 4-byte CgsModule::IOBuffer status base -- matching the asm's
// `return a1 + 4`):
//
//   const overload  @ 0x82663F90: tests IOBuffer status bit 4 ((*a1 >> 4) & 1 == read-lock); on
//                    failure inlines a StrStream to build "Not locked for reading\n" and fires the
//                    assert at BrnGameDataModuleIO.h:211. The READER takes a (non-exclusive) read lock.
//
//   non-const ovl   @ 0x823B1788: tests IOBuffer status bit 3 ((*a1 >> 3) & 1 == write-lock); on
//                    failure inlines a StrStream to build "Not locked for writing\n" and fires the
//                    assert at BrnGameDataModuleIO.h:218. The WRITER (the module building requests into
//                    the interface) takes the exclusive write lock.
//
// Mirrors the committed BrnGame::DispatchThreadInputBuffer::GetParticleData() precedent
// (b5-decomp/src/GameSource/Game/BrnDispatchThreadInputBuffer.cpp) and CgsMemoryModuleIO: the simple
// CGS_ASSERT(IsBufferLockedFor{Reading,Writing}(), "...") (those queries are the inherited
// CgsModule::IOBuffer read/write-lock bit tests -- bit 4 / bit 3 respectively) then return
// &mRequestInterface.
//
// FLAG (benign parity gap): the X360 inlined a StrStream (BeginAssert / BasePriorityQueue::Clear / the
// stream operator / FireAssert / EndAssert) to compose the assert message; we deliberately use the
// committed CGS_ASSERT macro instead and do NOT reproduce that StrStream machinery. Parity YELLOW for
// the missing assert-stream calls is the expected/committed convention.
namespace BrnResource
{
namespace GameDataIO
{
    // ARTIST8266AE68: each original queue is constructed/cleared, then the payload is reset.
    void InputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mRequestInterface.mRequestQueue.Construct();
        mRequestInterface.mRequestQueue.Clear();
        mAttribSysRequestInterface.mRequestQueue.Construct();
        mAttribSysRequestInterface.mRequestQueue.Clear();
        Clear();
    }

    // ARTIST82666908 does not initialize the separate live-update byte at +8.
    void OutputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        Clear();
    }

    // @ 0x823B1638 -- read-locked accessor. Tests IOBuffer status bit 4 (read-lock); on failure fires
    // the assert. Returns &mbLiveUpdateStatus (this+8; asm `addi r3,r28,8`; IDA return type
    // unsigned __int8*). X360 symbol GetLive[UpdateStatus]; the PS3 DWARF drifts this slot into
    // FileSystemStatusInterface (h:189) -- we follow the X360 asm/symbol.
    bool* OutputBuffer::GetLiveUpdateStatus()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_FILE, 174);
        return &mbLiveUpdateStatus;
    }

    const bool* OutputBuffer::GetLiveUpdateStatus() const
    {
        CGS_ASSERT(IsBufferLockedForReading(), "Not locked for reading\n");
        return &mbLiveUpdateStatus;
    }

    // -------- explicit instantiations: InputBuffer::AppendRequestInterface<N> --------
    // Force the out-of-line emission the X360 ARTIST build produced for each source-interface
    // capacity (generic body in BrnGameDataModuleIO.h). Each asserts write-locked then bulk-appends
    // the source queue into mRequestInterface's VariableEventQueue<32768,16>.
    //   <256>  @ 0x823EDED8   <512>  @ 0x823CEAC0   <1024> @ 0x823EE038
    //   <3072> @ 0x823EDF88   <4096> @ 0x823C76B8
    template void InputBuffer::AppendRequestInterface<256>(const RequestInterface<256>*);
    template void InputBuffer::AppendRequestInterface<512>(const RequestInterface<512>*);
    template void InputBuffer::AppendRequestInterface<1024>(const RequestInterface<1024>*);
    template void InputBuffer::AppendRequestInterface<3072>(const RequestInterface<3072>*);
    template void InputBuffer::AppendRequestInterface<4096>(const RequestInterface<4096>*);
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNGAMEDATAMODULEIO_FILE
