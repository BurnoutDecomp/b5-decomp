#include "GameShared/GameClasses/Gui/View/CgsGuiViewModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\view\\CgsGuiViewModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // CGS_ASSERT

#include <cstddef>   // offsetof
#include <cstring>   // memcpy (InputBuffer::SetImRenderers)

// CgsGui::ViewIO::OutputBuffer accessor, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This TU bodies the one X360-emitted OutputBuffer function in this group:
//
//   GetGuiEventQueue() const @ 0x8284F040 -> &mGuiEvents (+4), read-lock (status bit 4)
//
// The X360 body loads the 1-byte IOBuffer status (lbz r11,0(this)), extracts bit 4 of it
// (extrwi r11,r11,1,27 == 1 bit at MSB-position 27 == the read-lock bit, eStatusLockedForRead
// 0x10), asserts on a clear bit ("Not locked for reading\n"), then returns this + 4. The
// original streamed the d:\p4-baked file/line via CgsDev::Assert; CGS_ASSERT carries the
// stringized condition + __FILE__/__LINE__ (the baked path/line are dropped per policy).

namespace CgsGui
{
namespace ViewIO
{
    void OutputBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mGuiEvents) == 0x0004), "mGuiEvents @0x0004");
    }

    // X360 0x82858E40: mark the buffer constructed (the IOBuffer status byte), then
    // construct the embedded GUI event queue at this+4.
    void OutputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mGuiEvents.CgsModule::VariableEventQueue<18432, 16>::Construct();
    }

    // ARTIST82858E58: queue teardown precedes the base status teardown.
    void OutputBuffer::Destruct()
    {
        mGuiEvents.CgsModule::VariableEventQueue<18432, 16>::Destruct();
        CgsModule::IOBuffer::Destruct();
    }

    // ---- CgsGui::ViewIO::InputBuffer (X360 0x824F7A10 / 0x824F7AB8 / 0x82856EC8) ------------

    // ARTIST82858D98. ImRendererSet::Construct is the existing real
    // Camera/slot initializer; slot1 and queue payload bytes remain unwritten.
    void InputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mViewStateQueue.CgsModule::VariableEventQueue<65536, 16>::Construct();
        mRendererSet.Construct();
        mpGuiDispatchBuffer = 0;
    }

    // ARTIST82858E08.
    void InputBuffer::Destruct()
    {
        mViewStateQueue.CgsModule::VariableEventQueue<65536, 16>::Destruct();
        CgsModule::IOBuffer::Destruct();
    }

    void InputBuffer::_AssertInputLayout()
    {
        CGS_STATIC_ASSERT((offsetof(InputBuffer, mViewStateQueue) == 0x0004),
                      "mViewStateQueue @0x0004 -- GetViewStateQueue return-offset");
        CGS_STATIC_ASSERT((offsetof(InputBuffer, mRendererSet) == 0x10020),
                      "mRendererSet @0x10020 (65568) -- GetImRenderers return-offset");
        // Console interior pins (5 dword slots -> camera @ set+0x20 == buffer+0x10040): the
        // x64 pointer widening moves the camera to set+0x30 (5 x 8B slots + 16-align pad);
        // parity is by named member (see the header note), so only the 16-alignment is pinned.
        CGS_STATIC_ASSERT((offsetof(ImRendererSet, mCamera) % 16 == 0),
                      "ImRendererSet.mCamera 16-aligned (console @ set+0x20)");
    }

}
}

#undef CGS_ARTIST_FILE
