#include "GameShared/GameClasses/System/Resource/CgsBundleLoaderModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsBundleLoaderModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"

#include <cstddef>   // offsetof

// CgsResource::BundleLoaderIO::OutputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU bodies:
//
//   GetPool()          @ 0x828E21E0 -> &mPoolSendQueue             (this + 4),       write-lock (bit 3)  (:143)
//   GetLoadBundleResponseQueue()   const @ 0x828E2288 -> (this + 0x1014),  read-lock  (bit 4)  (:145)
//   GetLoadBundleResponseQueue()         @ 0x828E2330 -> (this + 0x1014),  write-lock (bit 3)  (:146)
//   GetUnloadBundleResponseQueue() const @ 0x828E23D8 -> (this + 0xA420),  read-lock  (bit 4)  (:148)
//   GetUnloadBundleResponseQueue()       @ 0x828E2480 -> (this + 0xA420),  write-lock (bit 3)  (:149)
//   GetStreamRequestQueue() const @ 0x828E2528 -> &mStreamRequestQueue  (this + 0x1342C), read-lock  (bit 4)  (:151)
//
// Each loads the 1-byte FlagSet status (lbz 0(this)) and tests its lock bit (read: extrwi ...,27 ==
// (status>>4)&1; write: extrwi ...,28 == (status>>3)&1), asserts when clear (the read/write assert
// strings carry a trailing \n), then returns the payload address.

namespace CgsResource
{
namespace BundleLoaderIO
{
    void OutputBuffer::Construct()
    {
        IOBuffer::Construct();
        mPoolSendQueue.Construct();
        mLoadBundleResponseQueue.Construct();
        mUnloadBundleResponseQueue.Construct();
        mStreamRequestQueue.Construct();
    }

    // ARTIST DestroyIOBuffer<BundleLoaderIO::OutputBuffer> 0x828F3020 inlines this: IOBuffer::Destruct, the stream request
    // queue's VariableEventQueue<256,16>::Destruct (+0x1342C), the two response queues' length stores (+0x101C, +0xA428)
    // and the pool send queue's VariableEventQueue<4096,16>::Destruct at +4.
    void OutputBuffer::Destruct()
    {
        IOBuffer::Destruct();
        mStreamRequestQueue.Destruct();
        mUnloadBundleResponseQueue.Destruct();
        mLoadBundleResponseQueue.Destruct();
        mPoolSendQueue.Destruct();
    }

    OutputBuffer::PoolSendQueue* OutputBuffer::GetPoolSendQueue() { return GetPool(); }

    const OutputBuffer::StreamStorage* OutputBuffer::GetStream() const { return GetStreamRequestQueue(); }

}
}

#undef CGS_ARTIST_FILE
