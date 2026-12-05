#include "GameShared/GameClasses/Network/Time/CgsStartTimeMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Time\\CgsStartTimeMessage.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (CgsNetwork::StartTimeMessage)
//
//   GetName @ 0x827DE0E8:  return "Start Time Message";
//
// GetName is the inline header-homed accessor (CgsStartTimeMessage.h); this .cpp is its
// definition home and pulls in the owning header so the class is the real
// ReliableMessage-derived type rather than a throwaway local shape.

namespace CgsNetwork
{
    // The start time travels as one quantised float over [KF_MIN_START_TIME,
    // KF_MAX_START_TIME] (three days) at KF_MAX_START_TIME_ERROR resolution (DWARF
    // CgsStartTimeMessage.cpp:28-30). ARTIST reads all three from memory (ARTIST 0x828922B4 /
    // 0x828922C4 / 0x828922CC: the minimum from .bss, the others from .data at 0x82F335F4 / F8,
    // not merged with the ping message's equal values): they are copies of the CgsMessage.h
    // defaults, not literals.
    const f32 KF_MIN_START_TIME       = KF_DEFAULT_MIN_TIME;
    const f32 KF_MAX_START_TIME       = KF_DEFAULT_MAX_TIME;
    const f32 KF_MAX_START_TIME_ERROR = KF_DEFAULT_MAX_TIME_ERROR;

    // Size the message with every field at its zero value: the start time, the host id
    // and the eight client ids, then the reliable-message base.
    s32 StartTimeMessage::GetPackedMessageSize()
    {
        mStartTime.mStartTime.SetFloatVal(0.0f);
        mStartTime.mHostID = 0;
        for (s32 liClient = 0; liClient < KI_START_TIME_CLIENT_COUNT; ++liClient)
        {
            maReceivedClientsIDs[liClient] = 0;
        }
        return ReliableMessage::GetPackedMessageSize();
    }

    // The reliable id, the start time (as seconds plus fraction in one float), then the host
    // id and the eight client ids as ints over [-1, INT_MAX]; each status is OR-ed into the
    // result.
    PackOrUnpackResult StartTimeMessage::PackOrUnpack()
    {
        PackOrUnpackResult lxResult = ReliableMessage::PackOrUnpack();

        f32 lfStartTime = mStartTime.mStartTime.GetFloatVal();
        lxResult |= CgsNetwork::Message::PackOrUnpack(&lfStartTime,
                                      KF_MIN_START_TIME, KF_MAX_START_TIME, KF_MAX_START_TIME_ERROR);
        mStartTime.mStartTime.SetFloatVal(lfStartTime);

        lxResult |= CgsNetwork::Message::PackOrUnpack(&mStartTime.mHostID,
                                    -1, 0x7FFFFFFF);
        for (s32 liClient = 0; liClient < KI_START_TIME_CLIENT_COUNT; ++liClient)
        {
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maReceivedClientsIDs[liClient],
                                        -1, 0x7FFFFFFF);
        }
        return lxResult;
    }

    // Copy the start time and the acknowledged-client list in, then queue a reliable
    // send of the start-time message type (3). Always true.
    bool StartTimeMessage::PrepareForSend(u16 lu16Frame,
                                          const StartTime* lpStartTime,
                                          MessageWithPlayerIDs::NetworkPlayerID* lpaReceivedClientsIDs)
    {
        CGS_ASSERT_AT(lu16Frame != KU16_INVALID_FRAME,
            "lu16Frame != KU16_INVALID_FRAME",
                "..\\..\\..\\GameShared\\GameClasses\\Network\\Time\\CgsStartTimeMessage.cpp", 75 /* ARTIST 0x8288A4C8 */);


        mStartTime = *lpStartTime;
        for (s32 liClient = 0; liClient < KI_START_TIME_CLIENT_COUNT; ++liClient)
        {
            maReceivedClientsIDs[liClient] = lpaReceivedClientsIDs[liClient];
        }

        ReliableMessage::PrepareForSend(3, lu16Frame);
        return true;
    }

    // Copy a received message out and consume it. False when nothing is pending.
    bool StartTimeMessage::Retrieve(StartTime* lpStartTime,
                                    MessageWithPlayerIDs::NetworkPlayerID* lpaReceivedClientsIDs)
    {
        // ARTIST 0x8288A570 branches to a trailing `return false` (0x8288A61C): the copy-out is the body
        // of the valid test.
        if (IsMessageValid())
        {
            *lpStartTime = mStartTime;
            for (s32 liClient = 0; liClient < KI_START_TIME_CLIENT_COUNT; ++liClient)
            {
                lpaReceivedClientsIDs[liClient] = maReceivedClientsIDs[liClient];
            }

            SetMessageInvalid();
            CGS_ASSERT_AT(!IsMessageValid(),
                "!IsMessageValid()",
                CGS_ARTIST_FILE, 159 /* ARTIST 0x8288A600 */);
            return true;
        }
        return false;
    }
}
