#include "GameSource/Replays/BrnReplayModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\BrnReplayModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

#include <cstddef>   // offsetof
#include <cstring>   // memcpy

// BrnReplays::ReplayIO member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The phase buffers are separately allocated by IOBufferStack in ARTIST.

namespace BrnReplays
{
namespace ReplayIO
{
    void OutputBuffer_PostSim::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PostSim, mGameEventQueue) == 0x0004),
                      "mGameEventQueue @0x0004");
        CGS_STATIC_ASSERT((sizeof(OutputBuffer_PostSim) == 0x614),
                      "OutputBuffer_PostSim native allocation size");
    }

    // ARTIST 82653010: set the IOBuffer flag, then construct the queue at +4.
    void OutputBuffer_PostSim::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mGameEventQueue.Construct();
    }

    // ARTIST destroy factory 823AE744 calls the shared IOBuffer-only wrapper.
    void OutputBuffer_PostSim::Destruct()
    {
        CgsModule::IOBuffer::Destruct();
    }

    // ====================================================================================
    // OutputBuffer_PreSim accessors (BrnReplayModuleIO.h:107-115). Each reads the IOBuffer
    // lock byte and asserts the correct lock state, then returns the embedded member.
    // ====================================================================================
    // ARTIST 82652F48..82652FD8, called by CreateIOBuffer at 823AE4DC. StatusInterface::Construct
    // (DWARF BrnReplayStatusInterface.h:52, in-class) is inlined at 0x82652F64..0x82652FAC; its
    // reel loop clears the in-use flags, not the reel names.
    void OutputBuffer_PreSim::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mStatusInterface.Construct();
        mGameDataRequestInterface.Construct(); // Construct then original extra Clear
        mGuiEventQueue.Construct();
    }

    // DestroyIOBuffer at 823AE4F8 calls the ICF-shared 822DC3D0 wrapper,
    // whose only operation is IOBuffer::Destruct; queues are not destroyed.
    void OutputBuffer_PreSim::Destruct()
    {
        CgsModule::IOBuffer::Destruct();
    }

    void OutputBuffer_PreSim::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PreSim, mStatusInterface) == 0x0004),
                      "mStatusInterface @0x0004 (GetStatusInterface -> this+4)");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PreSim, mGameDataRequestInterface) == 0x061C),
                      "mGameDataRequestInterface @0x061C (GetGameDataRequestInterface -> this+0x61C)");
        CGS_STATIC_ASSERT((offsetof(OutputBuffer_PreSim, mGuiEventQueue) == 0x0A2C),
                      "mGuiEventQueue @0x0A2C (GetGuiEventQueue -> this+0xA2C)");
    }

    // ====================================================================================
    // InputBuffer_PreSim accessors (BrnReplayModuleIO.h:71-78).
    // ====================================================================================
    // ARTIST 0x82652F08..0x82652F30. Construct the reused IO-stack allocation
    // without clearing the pad payload that this constructor leaves unpublished.
    void InputBuffer_PreSim::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mGameActionQueue.Construct();
        mTimerStatusInterface.Clear();
    }

    void InputBuffer_PreSim::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreSim, mGameActionQueue) == 0x0004),
                      "mGameActionQueue @0x0004 (AppendGameActionQueue -> this+4)");
        CGS_STATIC_ASSERT((offsetof(InputBuffer_PreSim, mTimerStatusInterface) == 0x3414),
                      "mTimerStatusInterface @0x3414 (Get/SetTimerStatusInterface -> this+0x3414)");
        CGS_STATIC_ASSERT((sizeof(InputBuffer_PreSim) == 0x3444),
                      "sizeof 0x3444 (CreateIOBuffer<InputBuffer_PreSim> 0x823AFC14 li r4,0x3444)");
    }

    // ====================================================================================
    // InputBuffer_PostSim construction and accessors (BrnReplayModuleIO.h:134-150).
    // ====================================================================================
    // ARTIST 0x82652FE0. IOBufferStack::CreateIOBuffer<InputBuffer_PostSim>
    // invokes this body for each reused phase-input allocation.
    void InputBuffer_PostSim::Construct()
    {
        CgsModule::IOBuffer::Construct();
        for (s32 liSerialiser = 0; liSerialiser < KI_MAX_SERIALISERS; ++liSerialiser)
            mRequestInterface.mapSerialisers[liSerialiser] = 0;
        mGuiEventQueue.Construct();
    }

    void InputBuffer_PostSim::_AssertLayout()
    {
        // X360 (32-bit) offsets: mRequestInterface @+0x04 (RequestInterface == BaseSerialiser*[11],
        // 44 bytes), mGuiEventQueue @+0x30. NOT static_asserted: RequestInterface is a pointer array,
        // so on the x64 gate it is 8-byte aligned/sized and these offsets necessarily diverge. Parity
        // is by named member (the accessors return &mRequestInterface / &mGuiEventQueue), per the
        // committed BrnReplayRequestInterface / BrnReplayStatusInterface precedent (no offset asserts
        // on pointer-bearing replay-IO members).
    }

}
}

// DecFIGS BrnReplayModuleIO.cpp:115: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<InputBuffer_PostSim> @0x823AFDF0 calls.
void BrnReplays::ReplayIO::InputBuffer_PostSim::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

// DecFIGS BrnReplayModuleIO.cpp:57: the whole body is the base teardown. ARTIST ICF-folds it into
// BrnWorld::PropEntityIO::OutputBuffer_PreScene::Destruct @0x822DC3D0 (`b CgsModule::IOBuffer::Destruct`),
// the target DestroyIOBuffer<InputBuffer_PreSim> @0x823AFC48 calls.
void BrnReplays::ReplayIO::InputBuffer_PreSim::Destruct()
{
    CgsModule::IOBuffer::Destruct();
}

#undef CGS_ARTIST_FILE
