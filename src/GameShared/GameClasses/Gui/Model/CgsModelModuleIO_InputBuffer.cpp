#include "GameShared/GameClasses/Gui/Model/CgsModelModuleIO.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsModelModuleIO.cpp"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"

#include <cstddef>   // offsetof

// CgsGui::ModelIO::InputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This TU (class:CgsGui::ModelIO::InputBuffer) bodies the two
// X360-emitted InputBuffer functions:
//
//   AddResourceRequests(const GuiEventLoadRequest&) @ 0x8250C658
//       -> write-lock guard, then mLoadRequests.AddEvent(&request, 39, widened payload size)
//   GetLoadRequests() (non-const)                   @ 0x824F7490
//       -> write-lock guard, then return &mLoadRequests (this + 32788)
//
// X360 store-for-store notes:
//   - Both test IOBuffer status bit 3 (lbz 0(this); extrwi r11,r11,1,28 -> PPC MSB0 bit 28
//     == LSB bit 3, the locked-for-write bit) and, when clear, fire the "Not locked for
//     writing\n" assert. This maps to CgsModule::IOBuffer::IsBufferLockedForWriting().
//   - AddResourceRequests: `addis r3,this,1; addi r3,r3,-0x7FEC` == this + 0x8014 (32788) ==
//     &mLoadRequests; `li r5,0x27`(39, the event type) `li r6,0x18`(24, the X360 record size);
//     r4 is the request. The PC/x64 gate copies sizeof(GuiEventLoadRequest) because the
//     file-name pointer in the payload widens from 4 to 8 bytes.
//   - GetLoadRequests: returns `this + 0x8014` == &mLoadRequests.
//   - The X360-baked CgsModelModuleIO.h file/line (182/214) are discarded per project
//     convention; the assert string is X360 rodata, reproduced verbatim.

namespace CgsGui
{
namespace ModelIO
{
    // ARTIST 0x82857CD0: base status, both queue constructors, then both clears.
    void InputBuffer::Construct()
    {
        CgsModule::IOBuffer::Construct();
        mGuiEvents.CgsModule::VariableEventQueue<32768, 16>::Construct();
        mLoadRequests.CgsModule::VariableEventQueue<4096, 16>::Construct();
        mGuiEvents.CgsModule::VariableEventQueue<32768, 16>::Clear();
        mLoadRequests.CgsModule::VariableEventQueue<4096, 16>::Clear();
    }

    // ARTIST 0x82857D38: destroy both queues before the IOBuffer status.
    void InputBuffer::Destruct()
    {
        mGuiEvents.CgsModule::VariableEventQueue<32768, 16>::Destruct();
        mLoadRequests.CgsModule::VariableEventQueue<4096, 16>::Destruct();
        CgsModule::IOBuffer::Destruct();
    }

    void InputBuffer::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(InputBuffer, mGuiEvents)    == 0x0004), "mGuiEvents @ +0x0004");
        CGS_STATIC_ASSERT((offsetof(InputBuffer, mLoadRequests) == 0x8014), "mLoadRequests @ +0x8014 (32788)");
    }

    // ARTIST8285B210..B2BC. Both typed source overloads use the same
    // destination, with their original distinct Append capacities.
    void InputBuffer::AddGuiEvents(const GuiEventQueue* lpEvents)
    {
        if (!IsBufferLockedForWriting())
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Not locked for writing\n";
            CgsDev::Assert::FireAssert(lMessage.GetBuffer(),
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 88));
            CgsDev::Assert::EndAssert();
        }
        mGuiEvents.Append<18432, 16>(*lpEvents);
    }

    // ARTIST8285B2C0, CgsModelModuleIO.cpp:105. Preserve the formatted
    // assertion and continuation, then append the real source queue.
    void InputBuffer::AddGuiEvents(const GuiEventInputQueue* lpEvents)
    {
        if (!IsBufferLockedForWriting())
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                       CgsDev::Assert::giMessageBufferSize);
            lMessage << "Not locked for writing\n";
            CgsDev::Assert::FireAssert(lMessage.GetBuffer(),
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 105));
            CgsDev::Assert::EndAssert();
        }
        mGuiEvents.Append<32768, 16>(*lpEvents);
    }

    // X360 0x8250C658. Event-type id 39 is the X360 AddEvent literal; payload size widens on PC.
    bool InputBuffer::AddResourceRequests(const GuiEventLoadRequest& lrRequest)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsModelModuleIO.h", 182);
        return mLoadRequests.AddEvent(static_cast<const CgsModule::Event*>(&lrRequest),
                                      39,
                                      static_cast<s32>(sizeof(GuiEventLoadRequest)));
    }

    // X360 0x824F7490 (non-const overload -- write-lock guarded).
    InputBuffer::GuiEventQueueSmall* InputBuffer::GetLoadRequests()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/CgsModelModuleIO.h", 214);
        return &mLoadRequests;
    }
}
}

#undef CGS_ARTIST_FILE
