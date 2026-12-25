#include "GameSource/Game/BrnDispatchThreadInputBuffer.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Game/BrnDispatchThreadInputBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"  // CgsModule::IOBufferStack (the manager's buffer home)

#include <cstring>   // std::memset (the opaque-payload clears in Construct)

// BrnGame::DispatchThreadInputBuffer -- out-of-line accessors/mutators the X360 build emitted for
// the particle/effects dispatch-thread input buffer. Each body tests the inherited IOBuffer status
// flag then acts on the named member:
//   - const getters assert the read-lock  ("Not locked for reading\n")  and return &member / value;
//   - mutable getters / Append / Set mutators assert the write-lock ("Not locked for writing\n").
// (The X360 rodata carries the trailing \n on both lock strings -- matched verbatim.)
//
// FLAG (benign parity gap): the X360 inlined a StrStream (BeginAssert/BasePriorityQueue::Clear/the
// stream operator/FireAssert/EndAssert) to compose each assert message; we deliberately use the
// committed CGS_ASSERT macro instead and do NOT reproduce that StrStream machinery. Parity YELLOW
// for the missing assert-stream calls is the expected/committed convention.
namespace BrnGame
{
    // ---- particle data ---------------------------------------------------------------





    // ---- crash-triangle cache --------------------------------------------------------



    // ---- particle inter-thread event queue -------------------------------------------




    // ---- renderer flags / brightness / contrast --------------------------------------






    // ---- calibration texture / post-fx / stall / disk-error --------------------------








    // ---- snapshot request ------------------------------------------------------------


    // SetOcclusionViewProjectionMatrix and SetEnvMapFaceRender are header-inline (DWARF h:188 / h:141);
    // ARTIST has no standalone copy of either.

    // ---- lifecycle -------------------------------------------------------------------

    // Construct @ 0x823C5BB8. The X360 body, store-for-store by named member: the IOBuffer
    // base construct (status word), the renderer flags / particle-frame words, the
    // inter-thread queue construct (+0x5980), then the frame defaults -- full-frame-rate
    // TRUE, thread-over-budget flags clear, the snapshot take flag clear, post-fx TRUE,
    // the calibration handle cleared, disk-error clear, and the one-shot loading-screen
    // command back to NONE (this is the per-frame refill the manager's Swap drives, so a
    // posted command fires exactly once at the dispatch side).
    void DispatchThreadInputBuffer::Construct()
    {
        mxRendererFlags = 0;                              // +4
        CgsModule::IOBuffer::Construct();                 // *(+0) status = constructed
        mParticleData.muChangedEffects = 0;                // ARTIST only clears +24.
        mParticleInterThreadEventQueue.Construct();       // +0x5980
        mbIsRenderingAtFullFrameRate = true;              // +0x99B0 = 1
        mabThreeThreadsOverBudget[0] = false;             // +0x99B1..B3 = 0
        mabThreeThreadsOverBudget[1] = false;
        mabThreeThreadsOverBudget[2] = false;
        mSnapShotRequest.mbTakeSnapShot = false;           // ARTIST preserves all four coordinates.
        mbCalibrationUnfriendlyEnablePostFx = true;       // +0x99BB = 1
        mhCalibrationTextureHandle.Clear();               // +0x9994/+0x9998 = 0 (ResourceHandle::Clear)
        mbIsDiskError = false;                            // +0x99BD = 0
        meLoadingScreenCommand = E_LSC_NONE;              // +0x9990 = 0
    }

    // ---- the double-buffered manager -------------------------------------------------

    // DispatchThreadInputBufferManager::Construct @ 0x823CBCE0. Create the two buffers on
    // the supplied IO-buffer stack ("DispatchThreadIOBuffer0"/"1"), seed write = [0] /
    // read = [1] / index 0, Construct both, and stamp the write/read flags.
    void DispatchThreadInputBufferManager::Construct(CgsModule::IOBufferStack* lpIOBufferStack)
    {
        lpIOBufferStack->CreateIOBuffer<DispatchThreadInputBuffer>(&mapBuffers[0], "DispatchThreadIOBuffer0");
        lpIOBufferStack->CreateIOBuffer<DispatchThreadInputBuffer>(&mapBuffers[1], "DispatchThreadIOBuffer1");
        mpReadBuffer      = mapBuffers[1];
        mpWriteBuffer     = mapBuffers[0];
        muWriteBufferIndex = 0;
        mpReadBuffer->Construct();
        mpWriteBuffer->Construct();
        mpReadBuffer->SetIsWriteBuffer(false);            // *([1] + 39354) = 0
        mpWriteBuffer->SetIsWriteBuffer(true);            // *([0] + 39354) = 1
    }

    // Swap (DWARF h:354; the X360 inlines it in BrnGameModule::OnEndOfUpdateFrame
    // @0x823DBBA0): the buffer just written becomes the read buffer, the other becomes the
    // write buffer and is Destructed + re-Constructed (the base destruct then the derived
    // construct, exactly as the inline), then the write/read flags are restamped.
    void DispatchThreadInputBufferManager::Swap()
    {
        const u32 luWritten = muWriteBufferIndex;
        muWriteBufferIndex  = 1u - luWritten;
        mpReadBuffer  = mapBuffers[luWritten];
        mpWriteBuffer = mapBuffers[muWriteBufferIndex];
        mpWriteBuffer->CgsModule::IOBuffer::Destruct();
        mpWriteBuffer->Construct();
        mpWriteBuffer->SetIsWriteBuffer(true);            // *(write + 39354) = 1
        mpReadBuffer->SetIsWriteBuffer(false);            // *(read  + 39354) = 0
    }
}

#undef CGS_ARTIST_FILE
