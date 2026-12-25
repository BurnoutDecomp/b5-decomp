#pragma once

// Replay phase IO buffers and their native accessors. ARTIST allocates the phase
// buffers separately; OutputBuffer_PostSim is 0x614 bytes (823AE66C).

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"               // CgsGui::GuiEventQueueSmall (GuiEventQueueBase<4096,16>)
#include "GameShared/GameClasses/System/Timer/CgsTimerStatusInterface.h"  // CgsSystem::TimerStatusInterface
#include "GameShared/GameClasses/System/Input/CgsInputModuleIO.h" // CgsInput::InputIO::PadOutputInformation (InputPadInformation)
#include "GameSource/Replays/BrnReplayStatusInterface.h"          // BrnReplays::ReplayIO::StatusInterface
#include "GameSource/Replays/BrnReplayRequestInterface.h"         // BrnReplays::ReplayIO::RequestInterface
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h" // BrnResource::GameDataIO::RequestInterface<1024>

namespace BrnReplays
{
namespace ReplayIO
{
    // ---- post-sim output buffer ---------------------------------------------------
    // ARTIST 823AE66C allocates 0x614 bytes: IOBuffer followed by the queue.
    class OutputBuffer_PostSim : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::VariableEventQueue<1536, 16> GameEventQueue;

        // ARTIST 82653010 initializes IOBuffer then the queue.
        void Construct();
        // Destroy factory 823AE744 calls the IOBuffer-only destructor.
        void Destruct();

        // X360 0x823BB478, callsite 0x823E93D0 (ICF-shared +4 read accessor):
        // asserts the buffer is locked for reading, then returns &mGameEventQueue.
        const GameEventQueue* GetGameEventQueue() const;

        // X360 0x8265A798: write-lock (bit 3); asserts the buffer is locked for writing
        // ("Not locked for writing", BrnReplayModuleIO.h:176), then bulk-appends the
        // source game-event queue into mGameEventQueue (Append<1536,16>). Returns the
        // Append result.
        void AppendGameEventQueue(const GameEventQueue* lpSourceQueue);     // DWARF h:180 (void)

        static void _AssertLayout();

    private:
        u8             maStatusPad[3];     // +0x001..+0x003 (force the queue to +4)
        GameEventQueue mGameEventQueue;    // +0x004 (queue.miBufferWritePos @ +1540)
    };

    // ---- pre-sim output buffer ----------------------------------------------------
    // DWARF home: BrnReplayModuleIO.h:96 (struct OutputBuffer_PreSim : public IOBuffer).
    // The pre-sim output buffer the replay module fills each frame and publishes to the
    // world/sound/effects/gui consumers. Layout authoritative from the X360 getter return
    // offsets (each accessor reads the IOBuffer lock byte @+0 then returns &member):
    //   +0x000  CgsModule::IOBuffer base                                  (status byte @+0)
    //   +0x004  StatusInterface                       mStatusInterface        (sizeof 0x618)
    //   +0x61C  BrnResource::GameDataIO::RequestInterface<1024> mGameDataRequestInterface (sizeof 0x410 = 1024+16)
    //   +0xA2C  GuiEventQueue (GuiEventQueueSmall)    mGuiEventQueue          (VariableEventQueue<4096,16>)
    // The five owned accessors (this TU): GetStatusInterface const/non-const (this+4),
    // GetGameDataRequestInterface const/non-const (this+0x61C), GetGuiEventQueue const (this+0xA2C).
    // GROWN from a prior opaque-storage placeholder once this type's accessor TU landed.
    class OutputBuffer_PreSim : public CgsModule::IOBuffer
    {
    public:
        typedef CgsGui::GuiEventQueueSmall GuiEventQueue;   // == CgsModule::VariableEventQueue<4096,16>
        typedef BrnResource::GameDataIO::RequestInterface<1024> GameDataRequestInterface;

        // ARTIST 82652F48: selective status reset and both real queue constructors.
        // Reel names and queue payload bytes are retained in reused IO-stack storage.
        void Construct();
        // ARTIST destroy factory 823AE4F8 uses the shared IOBuffer-only destructor.
        void Destruct();

        // X360 0x823BB080: read-lock (bit 4, "Not locked for reading", :103); returns
        // &mStatusInterface (this+4).
        const StatusInterface* GetStatusInterface() const;
        // X360 0x8264E1D0: write-lock (bit 3, "Not locked for writing", :104); returns
        // &mStatusInterface (this+4).
        StatusInterface* GetStatusInterface();
        // X360 0x823BB128: read-lock; ICF-shared +0x61C accessor, called at 0x823F1F3C.
        const GameDataRequestInterface* GetGameDataRequestInterface() const;
        // X360 0x8264E278: write-lock (bit 3, "Not locked for writing", :108); returns
        // &mGameDataRequestInterface (this+0x61C).
        GameDataRequestInterface* GetGameDataRequestInterface();
        // X360 0x823BB1D0: read-lock (bit 4, "Not locked for reading", :110); returns
        // &mGuiEventQueue (this+0xA2C).
        const GuiEventQueue* GetGuiEventQueue() const;

        static void _AssertLayout();

    private:
        u8                       maStatusPad[3];            // +0x001..+0x003 (force +4 placement)
        StatusInterface          mStatusInterface;          // +0x004
        GameDataRequestInterface mGameDataRequestInterface; // +0x61C
        GuiEventQueue            mGuiEventQueue;             // +0xA2C
    };

    // ---- pre-sim INPUT buffer ------------------------------------------------------
    // DWARF home: BrnReplayModuleIO.h:60 (struct InputBuffer_PreSim : public IOBuffer).
    // The per-frame input the replay module records pre-simulation. Layout: the game-action
    // queue at +4, the timer-status snapshot at +0x3414, plus the per-pad input record.
    //   +0x000   CgsModule::IOBuffer base                            (status byte @+0)
    //   +0x004   GameActionQueue (VariableEventQueue<13312,16>) mGameActionQueue (sizeof 0x3410 = 13312+16)
    //   +0x3414  CgsSystem::TimerStatusInterface mTimerStatusInterface (sizeof 48)
    // X360-vs-DWARF divergence (asm authoritative): the PS3 DWARF declares
    // { mGameActionQueue, mPadInput, mTimerStatusInterface } (h:82..84), but the X360 accessor
    // offsets pin mGameActionQueue @+4 (13328 bytes) and mTimerStatusInterface @+0x3414, and
    // ARTIST allocates and frees sizeof == 0x3444 = 4 + 0x3410 + 0x30
    // (CreateIOBuffer<InputBuffer_PreSim> 0x823AFC14 `li r4,0x3444`). The X360 buffer has no
    // 932-byte mPadInput at all, so it is not declared here.
    class InputBuffer_PreSim : public CgsModule::IOBuffer
    {
    public:
        typedef CgsModule::VariableEventQueue<13312, 16>     GameActionQueue;  // BaseGameActionQueue<13312> base
        typedef CgsInput::InputIO::PadOutputInformation      InputPadInformation;

        // ARTIST 0x82652F08: construct base and game-action queue, clear the timer
        // snapshot. The pad-input payload is deliberately not touched.
        void Construct();
        void Destruct();   // DecFIGS BrnReplayModuleIO.cpp:57, out of line (ARTIST DestroyIOBuffer 0x823AFC48 calls it)

        // X360 0x823C9A38: write-lock (bit 3, "Not locked for writing", :72); bulk-appends the
        // source game-action queue into mGameActionQueue (VariableEventQueue<13312,16>::
        // Append<13312,16>). Returns the Append result.
        void AppendGameActionQueue(const GameActionQueue* lpSourceQueue);   // DWARF h:72 (void)
        // X360 0x8264E128: read-lock (bit 4, "Not locked for reading", :74); returns
        // &mTimerStatusInterface (this+0x3414).
        const CgsSystem::TimerStatusInterface* GetTimerStatusInterface() const;
        // X360 0x823BAF70: write-lock (bit 3, "Not locked for writing", :75); copies the source
        // TimerStatusInterface (48 bytes: game + sim TimerStatus blocks) into
        // mTimerStatusInterface (this+0x3414).
        void SetTimerStatusInterface(const CgsSystem::TimerStatusInterface* lpSource);

        static void _AssertLayout();

    private:
        u8                              maStatusPad[3];        // +0x001..+0x003 (force +4 placement)
        GameActionQueue                 mGameActionQueue;      // +0x004
        CgsSystem::TimerStatusInterface mTimerStatusInterface; // +0x3414 (sizeof 0x3444)
    };

    // ---- post-sim INPUT buffer -----------------------------------------------------
    // DWARF home: BrnReplayModuleIO.h:134 (struct InputBuffer_PostSim : public IOBuffer).
    //   +0x000  CgsModule::IOBuffer base                          (status byte @+0)
    //   +0x004  RequestInterface       mRequestInterface          (sizeof 0x2C = 44)
    //   +0x030  GuiEventQueue          mGuiEventQueue             (GuiEventQueueSmall)
    // The four owned accessors (this TU): GetRequestInterface non-const (this+4),
    // AppendRequestInterface (merges into this+4), GetGuiEvent const + GetGuiEventQueue
    // non-const (this+0x30).
    class InputBuffer_PostSim : public CgsModule::IOBuffer
    {
    public:
        typedef OutputBuffer_PreSim::GuiEventQueue GuiEventQueue;  // same GuiEventQueueSmall typedef

        // ARTIST 0x82652FE0: base flag, eleven named serialiser slots, then GUI queue.
        void Construct();
        void Destruct();   // DecFIGS BrnReplayModuleIO.cpp:115, out of line (ARTIST DestroyIOBuffer 0x823AFDF0 calls it)

        // X360 0x823BB278: write-lock (bit 3, "Not locked for writing", :142); returns
        // &mRequestInterface (this+4).
        RequestInterface* GetRequestInterface();
        // ARTIST 8264E320: read-lock bit4, then return the same named interface.
        const RequestInterface* GetRequestInterface() const;
        // X360 0x823BB320: write-lock (bit 3, "Not locked for writing", :143); merges the source
        // request interface's serialiser slots into mRequestInterface (this+4). Returns the
        // Append result.
        void AppendRequestInterface(const RequestInterface* lpSource);      // DWARF h:147 (void)
        // X360 0x8264E3C8: read-lock (bit 4, "Not locked for reading", :145); returns
        // &mGuiEventQueue (this+0x30).
        const GuiEventQueue* GetGuiEvent() const;
        // X360 0x823BB3D0: write-lock (bit 3, "Not locked for writing", :146); returns
        // &mGuiEventQueue (this+0x30).
        GuiEventQueue* GetGuiEventQueue();

        static void _AssertLayout();

    private:
        u8               maStatusPad[3];      // +0x001..+0x003 (force +4 placement)
        RequestInterface mRequestInterface;   // +0x004
        GuiEventQueue    mGuiEventQueue;       // +0x030
    };

}
}

#ifndef CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE
#define CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\replays\\BrnReplayModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnReplays { namespace ReplayIO {
    // X360 0x8265A798: write-lock the post-sim buffer, then append the source game-event
    // queue into mGameEventQueue (VariableEventQueue<1536,16>::Append<1536,16>). The X360
    // body returns the Append result (int/bool).
    inline void OutputBuffer_PostSim::AppendGameEventQueue(const GameEventQueue* lpSourceQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 176);
        mGameEventQueue.Append(*lpSourceQueue);
    }

    // X360 0x823BB478, called at 0x823E93D0 from DoUpdate_GameStatePostWorld.
    // DecFIGS declares OutputBuffer_PostSim::GetGameEventQueue() const; the ARTIST body
    // is an ICF-shared +4 read accessor.
    inline const OutputBuffer_PostSim::GameEventQueue* OutputBuffer_PostSim::GetGameEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 175);
        return &mGameEventQueue;
    }

    // X360 0x823BB080: read-lock; returns &mStatusInterface (this+4).
    inline const StatusInterface* OutputBuffer_PreSim::GetStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 103);
        return &mStatusInterface;
    }

    // X360 0x8264E1D0: write-lock; returns &mStatusInterface (this+4).
    inline StatusInterface* OutputBuffer_PreSim::GetStatusInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 104);
        return &mStatusInterface;
    }

    // X360 0x823BB128: read-lock; ICF-shared accessor called by DoUpdate at 0x823F1F3C.
    inline const OutputBuffer_PreSim::GameDataRequestInterface* OutputBuffer_PreSim::GetGameDataRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 107);
        return &mGameDataRequestInterface;
    }

    // X360 0x8264E278: write-lock; returns &mGameDataRequestInterface (this+0x61C).
    inline OutputBuffer_PreSim::GameDataRequestInterface* OutputBuffer_PreSim::GetGameDataRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 108);
        return &mGameDataRequestInterface;
    }

    // X360 0x823BB1D0: read-lock; returns &mGuiEventQueue (this+0xA2C).
    inline const OutputBuffer_PreSim::GuiEventQueue* OutputBuffer_PreSim::GetGuiEventQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 110);
        return &mGuiEventQueue;
    }

    // X360 0x823C9A38: write-lock; bulk-append the source game-action queue into
    // mGameActionQueue (VariableEventQueue<13312,16>::Append<13312,16>).
    inline void InputBuffer_PreSim::AppendGameActionQueue(const GameActionQueue* lpSourceQueue)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 72);
        mGameActionQueue.Append(*lpSourceQueue);
    }

    // X360 0x8264E128: read-lock; returns &mTimerStatusInterface (this+0x3414).
    inline const CgsSystem::TimerStatusInterface* InputBuffer_PreSim::GetTimerStatusInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 74);
        return &mTimerStatusInterface;
    }

    // X360 0x823BAF70: write-lock; assign the source TimerStatusInterface (the game and sim TimerStatus
    // blocks) to mTimerStatusInterface (this+0x3414) through CgsSystem::TimerStatusInterface::operator=
    // (DWARF CgsTimerStatusInterface.h:98, header-inline): ARTIST copies it member by member, two 24-byte
    // runs of lwz / lfs / lfs / lbz / lwz / lfs (0x823BB00C..0x823BB074), which a memcpy does not reproduce.
    inline void InputBuffer_PreSim::SetTimerStatusInterface(const CgsSystem::TimerStatusInterface* lpSource)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 75);
        mTimerStatusInterface = *lpSource;
    }

    // X360 0x823BB278: write-lock; returns &mRequestInterface (this+4).
    inline RequestInterface* InputBuffer_PostSim::GetRequestInterface()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 142);
        return &mRequestInterface;
    }

    // ARTIST 8264E320..E3C0, consumed by ReplayModule::Update_PostSim.
    inline const RequestInterface* InputBuffer_PostSim::GetRequestInterface() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 141);   // ARTIST 0x8264E3A0..0x8264E3B0: streamed, line 0x8d, string 0x820062AC
        return &mRequestInterface;
    }

    // X360 0x823BB320: write-lock; merge the source request interface's serialiser slots into
    // mRequestInterface (this+4). The X360 body tail-calls RequestInterface::Append and returns
    // its result; Append is void here, so the merge is performed and 0 returned (parity is the
    // merge behaviour, not the residual return register).
    inline void InputBuffer_PostSim::AppendRequestInterface(const RequestInterface* lpSource)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 143);
        mRequestInterface.Append(lpSource);
    }

    // X360 0x8264E3C8: read-lock; returns &mGuiEventQueue (this+0x30).
    inline const InputBuffer_PostSim::GuiEventQueue* InputBuffer_PostSim::GetGuiEvent() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 145);
        return &mGuiEventQueue;
    }

    // X360 0x823BB3D0: write-lock; returns &mGuiEventQueue (this+0x30).
    inline InputBuffer_PostSim::GuiEventQueue* InputBuffer_PostSim::GetGuiEventQueue()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNREPLAYMODULEIO_H_FILE, 146);
        return &mGuiEventQueue;
    }
}}
