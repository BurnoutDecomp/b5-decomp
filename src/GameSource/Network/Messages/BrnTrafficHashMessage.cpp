#include "types.hpp"

#include "GameSource/Network/Messages/BrnTrafficHashMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::TrafficHashMessage::Construct            @ 0x8257A3B8
//   BrnNetwork::TrafficHashMessage::GetPackedMessageSize @ 0x8257A3F8
//   BrnNetwork::TrafficHashMessage::PackOrUnpack         @ 0x8257A410
//   BrnNetwork::TrafficHashMessage::PrepareForSend       @ 0x8257DEB8
//   BrnNetwork::TrafficHashMessage::Retrieve             @ 0x8257DF50
//
// Three 16-bit fields serialised through the shared u16 primitive. The first field's
// pack/unpack status is OR-ed with the base Message::PackOrUnpack() status (a constant
// success: the base virtual serialises nothing). The VALID flag (inherited
// Message::mx8Flags bit) gates send/receive as for the other unreliable messages.

namespace BrnNetwork
{
    void TrafficHashMessage::Construct()
    {
        CgsNetwork::Message::Construct();
        mu16SyncedFrameSinceStart = 0;
        mu16TrafficHash           = 0;
        mu16Update10HzFrame       = 0;
    }

    s32 TrafficHashMessage::GetPackedMessageSize()
    {
        mu16SyncedFrameSinceStart = 0;
        mu16TrafficHash           = 0;
        mu16Update10HzFrame       = 0;
        return CgsNetwork::Message::GetPackedMessageSize();
    }

    CgsNetwork::PackOrUnpackResult TrafficHashMessage::PackOrUnpack()
    {
        CgsNetwork::PackOrUnpackResult lxResult = CgsNetwork::Message::PackOrUnpack();
        lxResult |= CgsNetwork::Message::PackOrUnpack(&mu16SyncedFrameSinceStart, 0, 0xFFFF);
        lxResult |= CgsNetwork::Message::PackOrUnpack(&mu16Update10HzFrame, 0, 0xFFFF);
        lxResult |= CgsNetwork::Message::PackOrUnpack(&mu16TrafficHash, 0, 0xFFFF);
        return lxResult;
    }

    void TrafficHashMessage::PrepareForSend(u16 lu16FrameCount,
                                            u16 lu16SyncedFrameSinceStart,
                                            u16 lu16Update10HzFrame,
                                            u16 lu16TrafficHash)
    {
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) == 0)
        {
            mu16SyncedFrameSinceStart = lu16SyncedFrameSinceStart;
            mu16TrafficHash           = lu16TrafficHash;
            mu16Update10HzFrame       = lu16Update10HzFrame;
            CgsNetwork::Message::PrepareForSend(14, lu16FrameCount);
            CGS_ASSERT_AT(!IsReliable(),
                "!IsReliable()",
                    "..\\..\\..\\GameSource\\Network/Messages/BrnTrafficHashMessage.cpp", 100 /* ARTIST 0x8257DF20 */);

        }
    }

    bool TrafficHashMessage::Retrieve(u16* lpu16SyncedFrameSinceStart,
                                      u16* lpu16Update10HzFrame,
                                      u16* lpu16TrafficHash)
    {
        // ARTIST 0x8257DF68 branches to a trailing `return false` (0x8257DFD0): the copy-out is the body
        // of the valid test.
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            *lpu16SyncedFrameSinceStart = mu16SyncedFrameSinceStart;
            *lpu16Update10HzFrame       = mu16Update10HzFrame;
            *lpu16TrafficHash           = mu16TrafficHash;
            // DWARF calls Message::Release (CgsMessage.h:607), which clears the valid bit (ARTIST 0x8257DF84..0x8257DF94);
            // the assert that follows is this file's line 131 (ARTIST 0x8257DF9C), the same tail as
            // HeadsetStatusMessage::Retrieve.
            SetMessageInvalid();
            CGS_ASSERT_AT(!CgsNetwork::Message::IsMessageValid(),
                "!CgsNetwork::Message::IsMessageValid()",
                    "..\\..\\..\\GameSource\\Network/Messages/BrnTrafficHashMessage.cpp", 131 /* ARTIST 0x8257DF9C */);
            return true;
        }
        return false;
    }

    // An older message is still accepted (slot 1 is the shared `return true` leaf).
    bool TrafficHashMessage::OldMessagesAreValid() const
    {
        return true;
    }
}
