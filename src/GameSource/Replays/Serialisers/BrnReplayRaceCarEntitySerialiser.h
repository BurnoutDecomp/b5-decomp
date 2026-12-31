#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/BurnoutConstants.h"
#include "BrnCommonTypes.h"

namespace BrnReplays
{
    struct RaceCarEntitySerialiserStaticLayout;
    struct RaceCarSerialiserFrame;

    // DWARF home: GameSource/Replays/Serialisers/BrnReplayRaceCarEntitySerialiser.h.
    // Reconstructed 128-byte alignment closes ARTIST's module serialiser+0x18600,
    // invalidation byte+0x186C0 and World embedding+0x280 with one annotation.
    // The exact original C++ attribute spelling is not independently retained.
    class CGS_ALIGN(128) RaceCarEntitySerialiser : public BaseSerialiser
    {
    public:
        // @0x8264C4C0
        void Construct();
        // @0x822A3400 -- returns the static-layout buffer, asserting it is big enough.
        RaceCarEntitySerialiserStaticLayout* GetStaticLayout();
        // The live frame's ids. THE TWO NAMES ARE OURS: no build has them. UpdateReplayStreaming 0x82301BB0 keeps the player index in r31
        // across both GetStaticLayout calls and compares behind them (0x82301EB8), as an expanded accessor leaves it.
        CgsID GetRaceCarModelId(EActiveRaceCarIndex leActiveRaceCarIndex);
        CgsID GetWheelModelId(EActiveRaceCarIndex leActiveRaceCarIndex);
        // @0x82657A48 -- clear both frames once. Its only original caller
        // 0x8230DA90 does not consume the incidental value left in r3.
        void CheckStaticLayoutCleared();
        // @0x8264C518 / @0x8264C618 -- playback / record one frame (top-level dispatch).
        bool Read(void*, s32);          // both arguments unused, see the definition
        bool Write(const void*, s32);   // both arguments unused, see the definition

    private:
        // X360: byte at this+0x5C, cleared by Construct, set by CheckStaticLayoutCleared
        // once both frames have been Clear()ed for this record/playback session.
        bool mbStaticLayoutCleared; // @0x5C
    };

}


namespace BrnReplays {
    // @0x822A3400
    // Assert the static buffer is big enough, then return it. The X360 fires a SINGLE
    // assert (size), unlike the traffic sibling which also asserts non-null.
    inline RaceCarEntitySerialiserStaticLayout* RaceCarEntitySerialiser::GetStaticLayout()
    {
        // asm: `lwz r11,0x24(this)` (miStaticBufferSize) compared `< 0x1B000`; named-member
        // access is what matters on the 64-bit host.
        CGS_ASSERT_STREAM_AT(GetStaticBufferSize() >= 0x1B000, "Static buffer size is too small\n", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayRaceCarEntitySerialiser.h", 151);

        return reinterpret_cast<RaceCarEntitySerialiserStaticLayout*>(GetStaticBuffer());
    }
}
