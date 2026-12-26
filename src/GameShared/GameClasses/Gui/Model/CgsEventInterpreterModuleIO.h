#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue

// CgsGui::EventInterpreterModuleIO - the IO payload buffers the event-interpreter module
// exchanges. The InputBuffer carries the inbound GUI event queue a producer fills under a
// write lock; the OutputBuffer carries the three outbound channels (events / resource /
// view). Both derive from CgsModule::IOBuffer and follow the recurring *ModuleIO pattern
// (1-byte status base, then byte-span-padded VariableEventQueue members at +4).
//
// Member types + sizes from the DecFIGS DWARF (CgsEventInterpreterModuleIO.h) corroborated
// by the X360 Construct/Destruct queue-template instantiations:
//   InputBuffer.mGuiEvents      == GuiEventInputQueue  == VariableEventQueue<32768,16>
//   OutputBuffer.mGuiOutEvents  == GuiEventQueue       == VariableEventQueue<18432,16>
//   OutputBuffer.mGuiOutResource== GuiEventQueueSmall  == VariableEventQueue<4096,16>
//   OutputBuffer.mGuiOutView    == GuiEventQueueLarge  == VariableEventQueue<65536,16>
namespace CgsGui
{
namespace EventInterpreterModuleIO
{
    struct InputBuffer : public CgsModule::IOBuffer
    {
        typedef CgsModule::VariableEventQueue<32768, 16> GuiEventInputQueue;

        void Construct();
        void Destruct();

        // X360 0x8285B720: write-lock (bit 3); bulk-appends a source GUI event queue into
        // mGuiEvents (VariableEventQueue<32768,16>::Append<32768,16>). Returns the Append
        // result (int/bool). Bodied in CgsEventInterpreterModuleIO.cpp.
        void AddGuiEvents(const GuiEventInputQueue& lrEventQueue);

        void AddGuiEvent(const CgsModule::Event* lpEvent, s32 liEventId, s32 liEventSize);

        // ARTIST 0x8284FB48: a read lock is required even though the returned
        // queue is mutable. Update appends its internal events through this handle.
        GuiEventInputQueue*       GetEventQueue();

    private:
        u8                 maStatusPad[3]; // +0x01..+0x03 (force +4 placement)
        GuiEventInputQueue mGuiEvents;     // +0x04 (DWARF :74)
    };

    struct OutputBuffer : public CgsModule::IOBuffer
    {
        // DWARF mGuiOutEvents (h:123): the GuiEventQueueBase typedef (CgsGuiEvent.h:186), 18432 on X360.
        typedef CgsGui::GuiEventQueueBase<18432, 16> GuiEventQueue;
        typedef CgsGui::GuiEventQueueBase<4096, 16> GuiEventQueueSmall;
        typedef CgsGui::GuiEventQueueBase<65536, 16> GuiEventQueueLarge;

        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            mGuiOutEvents.Construct();
            mGuiOutResource.CgsModule::VariableEventQueue<4096, 16>::Construct();
            mGuiOutView.CgsModule::VariableEventQueue<65536, 16>::Construct();
            mGuiOutEvents.Clear();
            mGuiOutResource.CgsModule::VariableEventQueue<4096, 16>::Clear();
            mGuiOutView.CgsModule::VariableEventQueue<65536, 16>::Clear();
        }
        void Destruct()
        {
            mGuiOutEvents.Destruct();
            mGuiOutResource.CgsModule::VariableEventQueue<4096, 16>::Destruct();
            mGuiOutView.CgsModule::VariableEventQueue<65536, 16>::Destruct();
            CgsModule::IOBuffer::Destruct();
        }

        const GuiEventQueue* GetOutEventQueue() const;
        GuiEventQueue*       GetOutEventQueue();
        const GuiEventQueueSmall* GetResourceEventQueue() const;
        GuiEventQueueSmall*       GetResourceEventQueue();
        const GuiEventQueueLarge* GetViewEventQueue() const;
        GuiEventQueueLarge*       GetViewEventQueue();

        // Byte-offset pin (mGuiOutEvents @+4). Bodied in CgsEventInterpreterModuleIO_OutputBuffer.cpp.
        static void _AssertLayout();

    private:
        u8                 maStatusPad[3];  // +0x01..+0x03
        // ARTIST getters and CreateIOBuffer<OutputBuffer> both attest these
        // capacities. DecFIGS has the older 16384-byte first queue.
        GuiEventQueue      mGuiOutEvents;   // +0x0004 (DWARF :123)
        GuiEventQueueSmall mGuiOutResource; // (DWARF :124)
        GuiEventQueueLarge mGuiOutView;     // (DWARF :125)
    };
}
}

#ifndef CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE
#define CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\model\\CgsEventInterpreterModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGui { namespace EventInterpreterModuleIO {
    // X360 0x8284E480: read-lock (bit 4) const handle to the out-event queue (this+4).
    inline const OutputBuffer::GuiEventQueue* OutputBuffer::GetOutEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 146);
        return &mGuiOutEvents;
    }

    // X360 0x8284E528: write-lock (bit 3) non-const handle to the out-event queue (this+4).
    inline OutputBuffer::GuiEventQueue* OutputBuffer::GetOutEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 162);
        return &mGuiOutEvents;
    }

    // X360 0x8284E5D0: read-lock (bit 4) const handle to the resource-event queue
    // (this+0x4814 == 18452).
    inline const OutputBuffer::GuiEventQueueSmall* OutputBuffer::GetResourceEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 178);
        return &mGuiOutResource;
    }

    // ARTIST raw bytes 0x8284E678: write-lock handle to the resource queue.
    inline OutputBuffer::GuiEventQueueSmall* OutputBuffer::GetResourceEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 194);
        return &mGuiOutResource;
    }

    // X360 0x8284E720: read-lock (bit 4) const handle to the view-event queue
    // (this+0x5824 == 22564).
    inline const OutputBuffer::GuiEventQueueLarge* OutputBuffer::GetViewEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 210);
        return &mGuiOutView;
    }

    // X360 0x8284E7C8: write-lock (bit 3) non-const handle to the view-event queue
    // (this+0x5824 == 22564).
    inline OutputBuffer::GuiEventQueueLarge* OutputBuffer::GetViewEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
            "Not locked for writing\n",
            CGS_ARTIST_CGSEVENTINTERPRETERMODULEIO_H_FILE, 226);
        return &mGuiOutView;
    }
}}
