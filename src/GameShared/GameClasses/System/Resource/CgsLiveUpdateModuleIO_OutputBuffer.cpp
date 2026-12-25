#include "GameShared/GameClasses/System/Resource/CgsLiveUpdateModuleIO.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\System/Resource/CgsLiveUpdateModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

#include <cstddef>   // offsetof

// CgsResource::LiveUpdateIO::OutputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU bodies the buffer's lifecycle + the four lock-guarded
// accessors that view the +4 request queue and the +0x214 in-flight status byte:
//
//   Construct()             @ 0x828EEF98  status=constructed + queue Construct + status byte = 0
//   GetOutputQueue() const  @ 0x826642D8  read-lock  (bit 4) -> &mOutputQueue (this + 4)
//   Get()                   @ 0x828E64A0  write-lock (bit 3) -> &mOutputQueue (this + 4)
//   GetSt()  const          @ 0x82664230  read-lock  (bit 4) -> &mStatus     (this + 0x214)
//   SetStatus(const u8*)    @ 0x828E63F0  write-lock (bit 3) -> mStatus = *lpStatus
//
// Each accessor loads the 1-byte FlagSet status (lbz 0(this)) and tests its lock bit (read:
// extrwi ...,27 == (status>>4)&1; write: extrwi ...,28 == (status>>3)&1), asserts when clear,
// then returns/writes the named member. Assert strings are verbatim X360 rodata (the "reading"/
// "writing" strings carry a trailing \n).

namespace CgsResource
{
namespace LiveUpdateIO
{
    void OutputBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mOutputQueue) == 0x0004), "mOutputQueue @0x0004");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mStatus) == 0x214), "ARTIST live-update status");
        CGS_STATIC_ASSERT((sizeof(OutputBuffer) == 0x218), "ARTIST live-update IO buffer extent");
    }

    // X360 0x828EEF98: set the IOBuffer constructed bit (this+0), Construct the +4 request
    // queue (VariableEventQueue<512,16>, 528 bytes), then zero the +0x214 status byte.
    void OutputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();   // stb 1,0(this): status = eStatusConstructed
        mOutputQueue.Construct();           // bl VariableEventQueue<512,16>::Construct(this+4)
        mStatus = 0;                        // stb 0,0x214(this)
    }

}
}

#undef CGS_ARTIST_FILE
