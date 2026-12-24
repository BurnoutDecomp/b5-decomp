#include "GameShared/GameClasses/Network/Packeting/Messages/CgsHeadsetStatusMessage.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#define CGS_ARTIST_FILE_CGSHEADSETSTATUSMESSAGE_CPP "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\Messages\\CgsHeadsetStatusMessage.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (CgsNetwork::HeadsetStatusMessage)
//
//   GetPackedMessageSize @ 0x82882748:
//       *(this + 0x20) = 0;   // stb -- byte store, one byte only
//       return CgsNetwork::Message::GetPackedMessageSize(this);
//
// sizeof(CgsNetwork::Message) rounds up to 0x20 (the base's last field,
// mu16Frame, ends at 0x1C+2 == 0x1E; the base's 4-byte alignment pads it out
// to 0x20). That makes offset 0x20 the derived class's own first byte field
// -- mu8HeadsetStatus (DWARF CgsHeadsetStatusMessage.h:73) -- not a Message
// field. GetPackedMessageSize resets it to 0 before delegating to the base.

namespace CgsNetwork
{
    namespace
    {
        // The headset status message type id.
        // (message type: EMessageType's E_MESSAGE_TYPE_HEADSET_STATUS, MessageTypes.h)
    }

    // The message base fields and no headset. (The voice manager's Construct inlines it.)
    void HeadsetStatusMessage::Construct()
    {
        Message::Construct();
        mu8HeadsetStatus = E_NETWORK_HEADSET_PLAYER_STATUS_NONE;
    }

    // Stamp the status for sending on the frame; the message is unreliable.
    // (The voice manager's status sender inlines it.)
    void HeadsetStatusMessage::PrepareForSend(u16 lu16CurrentFrame, u8 lu8HeadsetStatus)
    {
        // PS3 line :81 holds the test (ARTIST 0x8289936C, inlined): a pending message is left alone.
        if (!IsMessageValid())
        {
            mu8HeadsetStatus = lu8HeadsetStatus;
            Message::PrepareForSend(E_MESSAGE_TYPE_HEADSET_STATUS, lu16CurrentFrame);
            CGS_ASSERT_AT(!IsReliable(), "!IsReliable()", CGS_ARTIST_FILE_CGSHEADSETSTATUSMESSAGE_CPP, 90);
        }
    }

    // Hand out a received status once and consume the message; false when none arrived.
    // (The voice manager's status receiver inlines it.)
    bool HeadsetStatusMessage::Retrieve(u8* lpu8HeadsetStatus)
    {
        if (IsMessageValid())
        {
            *lpu8HeadsetStatus = mu8HeadsetStatus;
            SetMessageInvalid();
            CGS_ASSERT_AT(!Message::IsMessageValid(), "!CgsNetwork::Message::IsMessageValid()", CGS_ARTIST_FILE_CGSHEADSETSTATUSMESSAGE_CPP, 113);
            return true;
        }

        return false;
    }

    s32 HeadsetStatusMessage::GetPackedMessageSize()
    {
        mu8HeadsetStatus = 0;
        return Message::GetPackedMessageSize();
    }

    // The status byte travels as a u8 in [0, 3].
    PackOrUnpackResult HeadsetStatusMessage::PackOrUnpack()
    {
        return CgsNetwork::Message::PackOrUnpack(&mu8HeadsetStatus, 0, 3);
    }
}

#undef CGS_ARTIST_FILE_CGSHEADSETSTATUSMESSAGE_CPP
