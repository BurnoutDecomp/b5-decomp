#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsModelModuleIO.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// CgsGui::ModelIO catch-all member functions, reconstructed from BURNOUT_X360_ARTIST.XEX.
// The InputBuffer / OutputBuffer ctors-destructors-appenders are homed by the per-class split
// TUs (CgsModelModuleIO_InputBuffer.cpp / CgsModelModuleIO_OutputBuffer.cpp); this catch-all TU
// (CgsModelModuleIO.cpp) homes the remaining three X360-emitted functions:
//
//   InputBuffer::GetEventQueue() const          @ 0x8284F7F0 -> read-lock  (bit 4), &mGuiEvents (this+4)
//   InputBuffer::GetEventQueueNonConst()        @ 0x8284F898 -> write-lock (bit 3), &mGuiEvents (this+4)
//   OutputBuffer::SetGuiResourceRequestQueue(src)@ 0x8285B370 -> write-lock (bit 3) + null-assert,
//                                                  then mResourceRequestQueue.Append(*src)
//
// X360 store-for-store notes:
//   - GetEventQueue (const): `lbz 0(this); extrwi r11,r11,1,27` -> PPC MSB0 bit 27 == LSB bit 4 ==
//     eStatusLockedForRead. When clear, fire "Not locked for reading\n". Returns `addi r3,this,4`
//     == this+4 == &mGuiEvents -> IsBufferLockedForReading().
//   - GetEventQueueNonConst: `extrwi r11,r11,1,28` -> PPC MSB0 bit 28 == LSB bit 3 ==
//     eStatusLockedForWrite. When clear, fire "Not locked for writing\n". Returns this+4 ==
//     &mGuiEvents -> IsBufferLockedForWriting().
//   - SetGuiResourceRequestQueue: tests the write-lock bit (3) and fires "Not locked for writing\n"
//     when clear, then null-asserts the source ("lpResourceRequestQueue != NULL"), then calls
//     VariableEventQueue<2048,16>::Append<2048,16>(this+4, src) -- i.e. mResourceRequestQueue (the
//     ResourceRequestQueue<2048> at this+4, an IS-A VariableEventQueue<2048,16>) bulk-appends the
//     source queue's events. The X360 returns the Append result in r3; the declared return is void.
//   - The X360-baked CgsModelModuleIO.cpp file/line cites (122/139/218/219) are discarded per
//     project policy; CGS_ASSERT supplies the condition + __FILE__/__LINE__.

namespace CgsGui
{
namespace ModelIO
{
    // X360 0x8284F7F0: read-lock (bit 4) const handle to the GUI-event queue (this+4).
    const InputBuffer::GuiEventInputQueue* InputBuffer::GetEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_FILE, 122);
        return &mGuiEvents;
    }

    // X360 0x8284F898: write-lock (bit 3) handle to the GUI-event queue (this+4).
    InputBuffer::GuiEventInputQueue* InputBuffer::GetEventQueueNonConst()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_FILE, 139);
        return &mGuiEvents;
    }

    // X360 0x8285B370: write-lock (bit 3) + null-assert, then bulk-append the source queue's
    // events into mResourceRequestQueue (VariableEventQueue<2048,16>::Append<2048,16>).
    void OutputBuffer::SetGuiResourceRequestQueue(const GuiResourceRequestQueue* lpResourceRequestQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_FILE, 218);
        CGS_ASSERT_AT(lpResourceRequestQueue != 0, "lpResourceRequestQueue != NULL", CGS_ARTIST_FILE, 219);
        mResourceRequestQueue.Append(*lpResourceRequestQueue);
    }
    // ARTIST 0x8284E0A0 (an unnamed export; Model.Update's resource bridge calls it at 0x8285F49C): the read-lock
    // check is a streamed assert on the header's line 198 (0x8284E130, file string ...Gui/Model/CgsModelModuleIO.h),
    // not a plain CGS_ASSERT. With the plain form this body is small enough for the XDK to inline into Update, where
    // ARTIST calls it out of line.
    const InputBuffer::GuiEventQueueSmall* InputBuffer::GetLoadRequests() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsModelModuleIO.h", 198);
        return &mLoadRequests;
    }

}
}

#undef CGS_ARTIST_FILE
