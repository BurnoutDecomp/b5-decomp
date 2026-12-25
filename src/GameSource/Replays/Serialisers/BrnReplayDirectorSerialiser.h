#ifndef GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORSERIALISER_H
#define GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORSERIALISER_H

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT (GetStaticLayout's inline tripwires)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h" // BrnReplays::BaseSerialiser

// ============================================================================
// GameSource/Replays/Serialisers/BrnReplayDirectorSerialiser.h
//
// The replay channel carries a 0x180-byte DirectorSerialiserFrame. The camera
// occupies its first 0x160 bytes. ARTIST 0x822754C0..0x82275518 writes the car
// key and responders after the camera, and Read and Write transfer the full frame.
//
// Bodied by this TU (3 ledger functions, class:BrnReplays::DirectorSerialiser):
//   GetStaticLayout @0x821F5C58 (inline here; the X360 exports one copy)
//   Read            @0x82650340   Write @0x82650438   (BrnReplayDirectorSerialiser.cpp)
// The rest of the surface (Construct etc.) is un-attested by this TU's export
// set and not declared.
// ============================================================================

namespace BrnDirector { class DirectorModule; struct DirectorSerialiserFrame; }

namespace BrnReplays
{
    class DirectorSerialiser : public BaseSerialiser
    {
    public:
        // ARTIST 0x82650340 and 0x82650438 transfer the entire static frame.
        static const s32 KI_STATIC_LAYOUT_SIZE = 384;

        // @0x821F5C58 (this TU; header-inline in the original, h:107/:108). The
        // serialiser's static buffer viewed as the replay frame, behind the two
        // inline tripwires (the :107 text is streamed through a stack StrStream
        // into the assert message buffer on the X360; folded static here).
        BrnDirector::DirectorSerialiserFrame* GetStaticLayout()
        {
            CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= KI_STATIC_LAYOUT_SIZE,
                       "Static buffer size is too small\n",
                       "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayDirectorSerialiser.h", 107);   // :107 (non-gating; streamed, 0x821F5CDC)
            CGS_ASSERT_AT(GetStaticBuffer() != 0, "GetStaticBuffer()", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayDirectorSerialiser.h", 108);         // :108 (non-gating)
            return static_cast<BrnDirector::DirectorSerialiserFrame*>(GetStaticBuffer());
        }

        // Inlined into DirectorModule::Construct, which keeps the serialiser's base in r29 across the base call and clears the latch
        // through it (0x8225C684, 0x8225C6AC). No build names it: it hides BaseSerialiser::Construct the way Read and Write extend it.
        void Construct(ESerialiserId leId, ESerialiserContext leContext, s32 liBufferSize, s32 liStaticBufferSize, const char* lpcName, bool lbSkipModuleSerialise)
        {
            BaseSerialiser::Construct(leId, leContext, liBufferSize, liStaticBufferSize, lpcName, lbSkipModuleSerialise);
            mbStaticCameraConstructed = false;
        }

        // @0x82650340 (this TU, cpp:38) -- the per-frame stream step: while
        // RECORDING append the whole camera image to the record buffer; while
        // PLAYING restore it from the playback buffer. The PREPARING / STALLED /
        // RESTORING modes are explicit no-ops (the asm's guard ladder).
        void Read();

        // @0x82650438 (this TU, cpp:69) -- as Read, but first construct the
        // camera in the static buffer exactly once (the mbStaticCameraConstructed
        // latch); the mode dispatch then only acts on RECORDING / PLAYING.
        void Write();

    private:
        // The native module lifecycle clears this owned latch at ARTIST 8225C6AC.
        friend class BrnDirector::DirectorModule;

        // X360 +0x5C (right after the base's mbAllowStreaming @0x5A): raised by
        // Write's one-time in-place Camera::Construct on the static buffer.
        bool mbStaticCameraConstructed;
    };
    CGS_STATIC_ASSERT((sizeof(DirectorSerialiser) == 0x60), "ARTIST DirectorSerialiser native extent");
}

#endif // GAMESOURCE_REPLAYS_SERIALISERS_BRNREPLAYDIRECTORSERIALISER_H
