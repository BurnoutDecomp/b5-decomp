// ============================================================================
// b5-decomp/src/GameShared/GameClasses/Gui/CgsGuiModuleIO.h
//
// Canonical (DWARF) home for CgsGui::CgsGuiModuleIO::OutputBuffer (CgsGuiModuleIO.h).
// This is a MINIMAL-COMPLETE slice covering ONLY the OutputBuffer's X360-emitted
// accessors owned by the IO-OutputBuffers group:
//   GetGuiResourceRequestQueue() (write handle) @ 0x8284F388
//   GetOutEventQueue()           (read handle)  @ 0x823B4130
//   AddGuiOutEvents()            (bulk append)  @ 0x8250C718
//
// LAYOUT (DWARF CgsGuiModuleIO.h:140 + X360 getter return-offsets, authoritative):
//   base  CgsModule::IOBuffer                 (1-byte FlagSet status; +1..+3 pad)
//   +4    GuiResourceRequestQueue mResourceRequestQueue   (ResourceRequestQueue<2048>)
//   +2068 GuiEventQueue           mOutEvents              (VariableEventQueue<18432,16>)
//   +...  GameActionQueue         mGameActionQueue        (BaseGameActionQueue<13312>)
// The getter return-offsets pin +4 (mResourceRequestQueue, write-lock bit 3) and
// +2068/0x814 (mOutEvents, read-lock bit 4). AddGuiOutEvents bulk-appends a source
// GuiEventQueueSmall (VariableEventQueue<4096,16>) into mOutEvents via the X360
// VariableEventQueue<18432,16>::Append<4096,16> (CgsVariableEventQueue.h).
//
// The resource-request member uses its canonical ResourceIO owner. The
// game-action queue retains the existing typed-storage boundary below.
#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"               // CgsGui::GuiEventQueueBase<N,16>
#include "GameShared/GameClasses/Core/CgsAssert.h"                // CGS_ASSERT (AddGuiOutEvent<T> inline)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"
#include "GameShared/GameClasses/Gui/View/CustomRenderer/CgsCustomRenderer.h"

// The assert path of the inline AddGuiOutEvent<T>. ARTIST's copies of it (0x8250BC48.. in the Gui units, 0x82465D98,
// 0x82859D70) load the lowercased absolute spelling; the two the Language unit publishes (0x82866148 / 0x82866200)
// load the relative one, which CgsSku.cpp #defines ahead of this include.
#ifndef CGS_ARTIST_CGSGUIMODULEIO_H_FILE
#define CGS_ARTIST_CGSGUIMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsGuiModuleIO.h"
#endif

namespace CgsGui
{
namespace CgsGuiModuleIO
{
    // Original CgsGui::ImRendererSet comes from CgsCustomRenderer.h. Keep the
    // historical IO spelling as an alias so every module/view consumer shares
    // the same five native pointer fields and complete graphics-camera value.
    typedef CgsGui::ImRendererSet ImRendererSet;
    typedef CgsGraphics::Camera CgsGraphicsCameraStorage;

    // A class: ARTIST decorated names spell VOutputBuffer@CgsGuiModuleIO (3 exports).
    class OutputBuffer : public CgsModule::IOBuffer
    {
    public:
        // The out-event queue published to consumers. DWARF types mOutEvents (h:207) as the GUI
        // event-queue typedef, a CgsGui::GuiEventQueueBase (CgsGuiEvent.h:186); ARTIST sizes it
        // VariableEventQueue<18432,16> (Construct/AddEvent at this+0x814, e.g. 0x82866148), as
        // GuiResourceModuleIO.h models the same typedef. GuiEventQueueBase adds no storage.
        // GuiEventQueueSmall == VariableEventQueue<4096,16> is the source bulk-appended in.
        typedef CgsGui::GuiEventQueueBase<18432, 16> GuiEventQueue;
        typedef CgsModule::VariableEventQueue<4096, 16>  GuiEventQueueSmall;

        // The same original ResourceRequestQueue<2048> as ModelIO and
        // GuiResourceModuleIO. Preserve the historical spelling as an alias.
        typedef CgsResource::ResourceIO::ResourceRequestQueue<2048> GuiResourceRequestQueueStorage;
        typedef CgsGui::GuiEventQueueBase<256, 16> GuiEventQueueTiny;

        // BaseGameActionQueue<13312> is a thin typed wrapper around this same queue image.
        // Its event-builder API belongs to the foreign owning home, but the OutputBuffer
        // lifecycle calls VariableEventQueue<13312,16>::Construct/Clear at +0x5024, so the
        // storage must retain that real base rather than remain opaque.
        struct GameActionQueueStorage : public CgsModule::VariableEventQueue<13312, 16>
        {
        };

        // X360 0x82857420 / 0x82852BF8. Construct brings up the IOBuffer status and all
        // three embedded queues; Clear empties the same three queues each sub-step.
        void Construct();
        void Clear();
        // ICF-folded on X360 with the base-only IOBuffer::Destruct: the queue images own
        // no external storage, so teardown is only the unlocked-status assertion + clear.
        void Destruct();

        // ---- accessors owned/bodied by this group --------------------------------------
        // X360 0x8284F388: write-lock (bit 3) handle to the resource-request queue.
        GuiResourceRequestQueueStorage* GetGuiResourceRequestQueue();
        // X360 0x8284F2E0: const overload -- read-lock (bit 4) handle to the resource-request
        // queue at this+4. Bodied in CgsGuiModuleIO_OutputBuffer_Getters.cpp.
        const GuiResourceRequestQueueStorage* GetGuiResourceRequestQueue() const;
        // X360 0x8285AFB0: write-lock (bit 3); asserts the source ptr is non-null, then
        // bulk-appends it into mResourceRequestQueue (VariableEventQueue<2048,16>::
        // Append<2048,16>). Returns the Append result (int/bool).
        void SetGuiResourceRequestQueue(const GuiResourceRequestQueueStorage* lpRequestQueue);
        // X360 0x823B4130: read-lock (bit 4) handle to the out-event queue.
        const GuiEventQueue* GetOutEventQueue() const;
        // X360 0x8250C718: write-lock (bit 3); asserts the source queue ptr is non-null,
        // then bulk-appends it into mOutEvents. Returns the Append result (int/bool).
        void AddGuiOutEvents(const GuiEventQueueSmall* lpSourceQueue);
        // X360 0x8285AE20 (ADDITIVE GROW, GuiModule::BridgeFromModelToOutput): the
        // 18432-byte-source overload -- same write-lock + "Invalid event queue pointer
        // sent to OutputBuffer::AddGuiOutEvents" assert (CgsGuiModuleIO.h:251), then
        // Append<18432,16> into mOutEvents. DECLARATION-ONLY (its own ledger function).
        void AddGuiOutEvents(const GuiEventQueue* lpSourceQueue);
        // ARTIST8285DC28; DecFIGS h:182. The View-owned tiny output queue.
        // The original method is void, even though Append leaves r3 residue.
        void AddGuiOutEvents(const GuiEventQueueTiny* lpSourceQueue);

        // X360 0x823B41D8: const overload -- read-lock (bit 4) handle to the trailing game-action
        // queue at this+0x5024 (20516). X360 0x824F7968: non-const overload -- write-lock (bit 3)
        // handle to the same member. Both bodied in CgsGuiModuleIO_OutputBuffer_Getters.cpp.
        const GameActionQueueStorage* GetGameActionQueue() const;
        GameActionQueueStorage*       GetGameActionQueue();

        // Byte-offset pins (compiled in the embed check).
        static void _AssertLayout();

        // ---- single-event publisher template ----------------------------------------------
        // ??$AddGuiOutEvent@V<T>@...@OutputBuffer@CgsGuiModuleIO@CgsGui@@QAAXAAV<T>... ==
        // void AddGuiOutEvent<T>(T&) (18 ARTIST instances, e.g. 0x82866148 GuiEventSetSku).
        // Header-inline body after the class (DecFIGS CgsGuiModuleIO.h:233).
        template <class T>
        void AddGuiOutEvent(T& lEvent);

    private:
        u8                             maStatusPad[3];        // +1..+3 (force +4 placement)
        GuiResourceRequestQueueStorage mResourceRequestQueue; // +4    (DWARF :205)
        GuiEventQueue                  mOutEvents;            // +2068 (DWARF :207)
        GameActionQueueStorage         mGameActionQueue;      //       (DWARF :209)
    };

    // DecFIGS CgsGuiModuleIO.h:233 (streamed assert h:235, ARTIST li r5,0xEB): write-locked
    // (status bit 3), then the queue's inline GuiEventQueueBase::AddGuiEvent<T> (PS3 inlining:
    // CgsGuiEvent.h:380 at CgsGuiModuleIO.h:236), which gives ARTIST's
    // `li r6,size / li r5,id / mr r4,ev / addi r3,this,0x814` AddEvent call.
    template <class T>
    void OutputBuffer::AddGuiOutEvent(T& lEvent)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n",
            CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 235);
        mOutEvents.AddGuiEvent(lEvent);
    }

    // ============================================================================
    // CgsGui::CgsGuiModuleIO::InputBuffer (DWARF CgsGuiModuleIO.h:61)
    //
    // The GUI module's per-frame INPUT buffer. A producer write-locks it and fills the inbound
    // GUI event queue + the immediate-mode renderer set (+ camera); the GUI module read-locks it
    // and consumes them. Derives from CgsModule::IOBuffer (1-byte status base) and follows the
    // recurring *ModuleIO pattern (byte-pad to +4, then the inline VariableEventQueue member).
    //
    // LAYOUT (X360 getter return-offsets authoritative):
    //   base  CgsModule::IOBuffer                 (1-byte FlagSet status; +1..+3 pad)
    //   +4       GuiEventInputQueue mInputQueue   (GuiEventQueueBase<32768,16>; DWARF :118)
    //   +0x8020  ImRendererSet      mRendererSet  (DWARF :120; 16-aligned -- embeds alignas(16)
    //                                              CgsGraphics::Camera, forcing the 12-byte pad
    //                                              after mInputQueue's 32784-byte image so it
    //                                              lands on the next 16-byte boundary == 0x8020)
    //   (DWARF :123 also lists void* mpSnapShotBuffer after the set; ARTIST does not have it:
    //    CreateIOBuffer<InputBuffer> @0x823AC898 allocates and DestroyIOBuffer @0x823AD028 frees
    //    0x81B0 == 0x8020 + sizeof(ImRendererSet), with no room for a trailing pointer.)
    // The X360 accessors pin: GetImRenderers @0x8284E3D8 returns this+0x8020 (== &mRendererSet);
    // SetCamera @0x823C5318 assigns into this+0x8040 (== &mRendererSet.mCamera, +0x20 into the set);
    // SetImRenderers @0x823C86C0 copies the 5-dword head into this+0x8020 then the camera into
    // this+0x8040 on the console; host pointer widening moves that interior camera.
    // mInputQueue is GuiEventQueueBase<32768,16> per the X360 InputBuffer::Construct
    // (CgsGuiModuleIO.cpp) which Construct()s a VariableEventQueue<32768,16>.
    // A class: ARTIST decorates it VInputBuffer@CgsGuiModuleIO (e.g. every AddGuiEvent<T> instance).
    class InputBuffer : public CgsModule::IOBuffer
    {
    public:
        typedef CgsGui::GuiEventQueueBase<32768, 16> GuiEventInputQueue;

        void Construct();   // CgsGuiModuleIO.cpp:49
        void Destruct();    // CgsGuiModuleIO.cpp:75

        const GuiEventInputQueue* GetGuiEvents() const;   // CgsGuiModuleIO.cpp:92
        GuiEventInputQueue*       GetGuiEvents();          // CgsGuiModuleIO.cpp:108

        // X360 0x8284E3D8: const accessor -- read-lock (bit 4); returns &mRendererSet (this+0x8020).
        // Bodied in CgsGuiModuleIO_InputBuffer.cpp.
        const ImRendererSet& GetImRenderers() const;
        // X360 0x823C86C0: write-lock (bit 3); copies the source set's 5-dword head into
        // mRendererSet, then assigns the source camera (src+0x20) into mRendererSet.mCamera,
        // preserving the destination's existing camera through a temp (the X360 saves the old
        // camera to a stack temp, overwrites the head + camera from the source, then re-assigns
        // the saved camera). Bodied in CgsGuiModuleIO_InputBuffer.cpp.
        void SetImRenderers(const ImRendererSet& lrRenderers);
        // X360 0x823C5318: write-lock (bit 3); assigns lrCamera into mRendererSet.mCamera
        // (this+0x8040). This is the single function owned by the CgsGuiModuleIO.h header TU.
        // Bodied in CgsGuiModuleIO_InputBuffer.cpp.
        void SetCamera(CgsGraphics::Camera& lrCamera);

        // Byte-offset pins (compiled in CgsGuiModuleIO_InputBuffer.cpp).
        static void _AssertInputLayout();

    private:
        u8                 maStatusPad[3]; // +1..+3 (force +4 placement)
        GuiEventInputQueue mInputQueue;    // +0x0004 (DWARF :118)
        ImRendererSet      mRendererSet;   // +0x8020 (DWARF :120; 16-aligned)
    };
}
}


namespace CgsGui { namespace CgsGuiModuleIO {
    // X360 0x8284E3D8: read-lock (bit 4) handle to the immediate-mode renderer set. The
    // pseudocode tests ((*a1 >> 4) & 1) == read-lock bit, then returns this+0x8020 (32800).
    inline const ImRendererSet& InputBuffer::GetImRenderers() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 360);
        return mRendererSet;
    }

    // X360 0x823C86C0: write-lock (bit 3); assigns the source renderer set into mRendererSet but
    // preserves the destination's existing camera. The X360 body:
    //   1. saves the current mRendererSet.mCamera into a stack temp (Camera copy-ctor),
    //   2. copies the source set's 5-dword head (20 bytes) into mRendererSet,
    //   3. assigns the source camera (lrRenderers.mCamera) into mRendererSet.mCamera,
    //   4. re-assigns the saved temp back into mRendererSet.mCamera.
    // Net: the head is taken from the source; the camera is left unchanged (the original source
    // does `Camera c = mRendererSet.mCamera; mRendererSet = lRenderers; mRendererSet.mCamera = c;`).
    inline void InputBuffer::SetImRenderers(const ImRendererSet& lRenderers)
    {
        // Streamed assert on CgsGuiModuleIO.h:378 (ARTIST 0x823C8754, the same header path as GetImRenderers / SetCamera).
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 378);

        // DWARF h:380 `Camera lCamera` (references/DecFIGS/dwarfdump/_compile/BrnGameUnity.cpp:7713, the compile-unit entry of this
        // function, which also names the parameter lRenderers; the per-file dump lists lRendererSet): the destination's camera is
        // saved (Camera::Camera, ARTIST 0x823C876C), the whole set is
        // assigned through ImRendererSet's own operator= (five pointers, then Camera::operator=, 0x823C8784..0x823C87A8),
        // and the saved camera is put back (0x823C87B4): the destination keeps its camera.
        CgsGraphics::Camera lCamera = mRendererSet.mCamera;
        mRendererSet = lRenderers;
        mRendererSet.mCamera = lCamera;
    }

    // X360 0x823C5318: write-lock (bit 3); assigns lrCamera into mRendererSet.mCamera (this+0x8040)
    // via CgsGraphics::Camera::operator=. This is the function owned by the CgsGuiModuleIO.h TU.
    inline void InputBuffer::SetCamera(CgsGraphics::Camera& lrCamera)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 389);
        mRendererSet.mCamera = lrCamera;
    }
}}


namespace CgsGui { namespace CgsGuiModuleIO {
    // X360 0x823B4130: read-lock handle to the out-event queue. Tests ((*a1 >> 4) & 1) ==
    // read-lock bit; returns this + 2068.
    inline const OutputBuffer::GuiEventQueue* OutputBuffer::GetOutEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(),
            "Not locked for reading\n",
            CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 303);
        return &mOutEvents;
    }

    // X360 0x8250C718: write-lock; asserts the source queue ptr is non-null, then bulk-appends
    // it into mOutEvents (VariableEventQueue<18432,16>::Append<4096,16>). The X360 emits both
    // asserts before the Append call, then returns the Append result.
    inline void OutputBuffer::AddGuiOutEvents(const GuiEventQueueSmall* lpSourceQueue)
    {
        // DWARF h:36: void. Both asserts are streamed on the header's lines 268 / 269 (ARTIST 0x8250C7B0 / 0x8250C810).
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 268);
        CGS_ASSERT_STREAM_AT(lpSourceQueue != 0,
                             "Invalid event queue pointer sent to OutputBuffer::AddGuiOutEvents", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 269);
        mOutEvents.Append(*lpSourceQueue);
    }

    // ARTIST8285DC28..DD38, absent from exports. Both assertions precede
    // Append<256,16>; no null guard or derived success contract is added.
    inline void OutputBuffer::AddGuiOutEvents(const GuiEventQueueTiny* lpSourceQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 285);
        CGS_ASSERT_STREAM_AT(lpSourceQueue != 0,
                             "Invalid event queue pointer sent to OutputBuffer::AddGuiOutEvents", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 286);
        mOutEvents.Append<256, 16>(*lpSourceQueue);
    }

    // X360 0x8285AE20: the GuiModule publication path uses the full-size source
    // queue. Its body is otherwise identical to the small-queue overload above.
    inline void OutputBuffer::AddGuiOutEvents(const GuiEventQueue* lpSourceQueue)
    {
        // DWARF h:33: void. Streamed asserts on the header's lines 251 / 252 (ARTIST 0x8285AEB8 / 0x8285AF18).
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 251);
        CGS_ASSERT_STREAM_AT(lpSourceQueue != 0,
                             "Invalid event queue pointer sent to OutputBuffer::AddGuiOutEvents", CGS_ARTIST_CGSGUIMODULEIO_H_FILE, 252);
        mOutEvents.Append(*lpSourceQueue);
    }
}}


namespace CgsGui { namespace CgsGuiModuleIO {
    // X360 0x823B41D8: const overload -- read-lock handle to the trailing game-action queue at
    // this+0x5024.
    inline const OutputBuffer::GameActionQueueStorage* OutputBuffer::GetGameActionQueue() const
    {
        // Pin the +0x5024 getter return-offset (mGameActionQueue follows mResourceRequestQueue
        // @+4/sizeof 2064 and mOutEvents/sizeof 18448: 4 + 2064 + 18448 == 20516 == 0x5024).
        CGS_STATIC_ASSERT((offsetof(OutputBuffer, mGameActionQueue) == 0x5024), "mGameActionQueue @0x5024 (20516)");
        // Streamed assert on the header's line 319 (ARTIST 0x823B4268: the file string at 0x82036FD0 names CgsGuiModuleIO.h).
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsGuiModuleIO.h", 319);
        return &mGameActionQueue;
    }

    // X360 0x824F7968: non-const overload -- write-lock handle to the trailing game-action queue
    // at this+0x5024.
    inline OutputBuffer::GameActionQueueStorage* OutputBuffer::GetGameActionQueue()
    {
        // Streamed assert on the header's line 335 (ARTIST 0x824F79F8, the same file string).
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\gui\\CgsGuiModuleIO.h", 335);
        return &mGameActionQueue;
    }
}}
