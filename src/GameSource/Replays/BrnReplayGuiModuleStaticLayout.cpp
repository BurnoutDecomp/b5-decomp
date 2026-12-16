#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"
#include "GameSource/BurnoutConstants.h"

#include <cstddef>   // offsetof
#include <xtl.h>     // XMemSet

// BrnReplays::GuiModuleStaticLayout member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. The 992-byte GUI replay static-layout block.
//
//   Reset             @ 0x8264CDF0
//   SetupStartOfFrame @ 0x8264CEB0
//   StartMessage      @ 0x8264CF70
//   EndMessage        @ 0x8264CF80
//
// The active-race-car loops use the original checked increment at BurnoutConstants.h:39.

namespace BrnReplays
{
    void GuiModuleStaticLayout::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, mbMessageStart) == 0x0180),
                      "mbMessageStart @0x0180 (StartMessage/Reset store)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, mbMessageActive) == 0x0181),
                      "mbMessageActive @0x0181 (EndMessage byte 0x181)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, maCarRecordsA) == 0x0190),
                      "maCarRecordsA @0x0190 (Reset/SetupStartOfFrame loop base)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, mauCarRecordsC) == 0x0290),
                      "mauCarRecordsC @0x0290 (std qword loop base)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, maCarFlagsBuffer0) == 0x02D0),
                      "maCarFlagsBuffer0 @0x02D0 (parity==0 buffer)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, maCarFlagsBuffer1) == 0x0350),
                      "maCarFlagsBuffer1 @0x0350 (parity==1 buffer)");
        CGS_STATIC_ASSERT((offsetof(GuiModuleStaticLayout, mbFrameParity) == 0x03D0),
                      "mbFrameParity @0x03D0 (SetupStartOfFrame toggle)");
        CGS_STATIC_ASSERT((sizeof(GuiModuleStaticLayout) == 0x03E0),
                      "GuiModuleStaticLayout == 992 bytes (GuiModuleSerialiser static size)");
    }

    // -------- Reset @ 0x8264CDF0 --------
    // Zero the leading 0x180 message region (XMemSet), drop both message flags, clear the
    // frame-parity flag, then per active race car zero CarRecordA, CarRecordC, and BOTH
    // car-flag double-buffers.
    void GuiModuleStaticLayout::Reset()
    {
        XMemSet(maMessageSlots, 0, sizeof(maMessageSlots));  // ARTIST 0x8264CE10
        mbMessageStart  = 0;                                 // +0x180
        mbMessageActive = 0;                                 // +0x181
        mbFrameParity   = 0;                                 // +0x3D0

        for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leIndex)
        {
            maCarRecordsA[leIndex].Clear();
            maCarFlagsBuffer0[leIndex][0] = 0;
            maCarFlagsBuffer1[leIndex][0] = 0;
            mauCarRecordsC[leIndex] = 0;
        }
    }

    // -------- SetupStartOfFrame @ 0x8264CEB0 --------
    // Per-frame flip: drop the message-start flag, toggle the frame-parity flag, then per
    // active race car zero CarRecordA, CarRecordC, and the now-current car-flag buffer
    // (selected by the just-toggled parity).
    void GuiModuleStaticLayout::SetupStartOfFrame()
    {
        mbMessageStart = 0;                       // +0x180
        mbFrameParity  = (u8)(1 - mbFrameParity); // +0x3D0 (subfic r11, r11, 1)

        for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
             leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leIndex)
        {
            maCarRecordsA[leIndex].Clear();
            (mbFrameParity ? maCarFlagsBuffer1 : maCarFlagsBuffer0)[leIndex][0] = 0;
            mauCarRecordsC[leIndex] = 0;
        }
    }

    // -------- StartMessage @ 0x8264CF70 --------
    // Raise both in-game-message flags.
    void GuiModuleStaticLayout::StartMessage()
    {
        mbMessageStart  = 1;   // +0x180
        mbMessageActive = 1;   // +0x181
    }

    // -------- EndMessage @ 0x8264CF80 --------
    // Drop the message-active flag and clear the leading byte of each of the 3 message slots.
    void GuiModuleStaticLayout::EndMessage()
    {
        mbMessageActive = 0;   // +0x181 (X360 result[0x181] = 0)
        for (s32 liSlot = 0; liSlot < KI_NUM_MESSAGE_SLOTS; ++liSlot)
            maMessageSlots[liSlot].maStorage[0] = 0;   // X360 *v1 = 0; v1 += 0x80
    }
}
