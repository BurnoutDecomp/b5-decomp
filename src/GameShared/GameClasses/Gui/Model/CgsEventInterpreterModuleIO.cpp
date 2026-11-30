#include "GameShared/GameClasses/Gui/Model/CgsEventInterpreterModuleIO.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_EVENT_INTERPRETER_IO "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsEventInterpreterModuleIO.cpp"

namespace CgsGui
{
namespace EventInterpreterModuleIO
{
    // Inlined in ARTIST CreateIOBuffer<InputBuffer> 0x8285A190..0x8285A1A8.
    void InputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mGuiEvents.Construct();
        mGuiEvents.Clear();
    }

    // ARTIST DestroyIOBuffer<InputBuffer> 0x82856840..0x82856844 calls only
    // the base destructor. The input queue is not cleared or destroyed here.
    void InputBuffer::Destruct()
    {
        CgsModule::IOBuffer::Destruct();
    }

    // ARTIST 0x8284FB48: read-locked mutable handle, used by interpreter Update.
    InputBuffer::GuiEventInputQueue* InputBuffer::GetEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EVENT_INTERPRETER_IO, 118);
        return &mGuiEvents;
    }

    void InputBuffer::AddGuiEvents(const GuiEventInputQueue& lrEventQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EVENT_INTERPRETER_IO, 83);
        mGuiEvents.Append(lrEventQueue);
    }
}
}

#undef CGS_ARTIST_EVENT_INTERPRETER_IO
