#pragma once

// ===================================================================================
// CgsNetwork::SignalMessage -- owning header
//   b5-decomp/src/GameShared/GameClasses/Network/Packeting/Messages/CgsSignalMessage.h
//
// SHAPE from the DecFIGS DWARF
//   (references/DecFIGS/dwarfdump/.../CgsSignalMessage.h:46):
//       struct SignalMessage : public CgsNetwork::MessageWithPlayerIDs { ... }
// reusing the committed CgsNetwork::MessageWithPlayerIDs base (CgsMessageWithPlayerIDs.h)
// BY NAME. SignalMessage carries no data members of its own in the DWARF -- it is an
// ack/nack control message whose payload is entirely the inherited sending/receiving
// player-id pair -- so sizeof(SignalMessage) == sizeof(MessageWithPlayerIDs) == 0x28.
//
// GetPackedMessageSize, GetName and PackOrUnpack override the Message virtuals.
//
// Reconstructed here (ledger func for this TU):
//   GetName @ 0x827DDF40 -- header-homed inline accessor; returns the literal
//                           "Signal Message".
//     0x827DDF40  lis  r11, aSignalMessage@ha
//     0x827DDF44  addi r3,  r11, aSignalMessage@l   # "Signal Message"
//     0x827DDF48  blr
// The remaining methods (PrepareAck/PrepareNack/GetPackedMessageSize/PackOrUnpack)
// are bodied in their own TU; declared here so the rest of the hierarchy can call
// them by name.
// ===================================================================================

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessageWithPlayerIDs.h"

namespace CgsNetwork
{
    struct SignalMessage : MessageWithPlayerIDs
    {
        // The ack/nack control payload reuses the committed NetworkPlayerID typedef.
        typedef MessageWithPlayerIDs::NetworkPlayerID NetworkPlayerID;

        // DWARF h:96 / h:124 -- stamp this as an ACK / NACK aimed at a player pair.
        void               PrepareAck(Message* lpMessage,
                                      NetworkPlayerID liSendingPlayerID,
                                      NetworkPlayerID liRecvingPlayerID);
        void               PrepareNack(Message* lpMessage,
                                       NetworkPlayerID liSendingPlayerID,
                                       NetworkPlayerID liRecvingPlayerID);
        s32                GetPackedMessageSize() ;

        // Ledger func @ 0x827DDF40 -- inline header-homed accessor.
        const char* GetName() const  { return "Signal Message"; }

        PackOrUnpackResult PackOrUnpack() ;
    };

    // Console size (no payload beyond the player-id pair), checked on a 32-bit build.
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || sizeof(SignalMessage) == 0x28), "sizeof(SignalMessage) == 0x28");

} // namespace CgsNetwork

#ifndef CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE
#define CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsSignalMessage.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsNetwork {
    // ARTIST 0x8286F658.
    inline void SignalMessage::PrepareAck(Message* lpMessage,
                                   NetworkPlayerID lSendingPlayerID,
                                   NetworkPlayerID lRecvingPlayerID)
    {
        CGS_ASSERT_AT(!IsMessageValid(),
            "!IsMessageValid()", CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE, 98);
        SetSendingPlayerID(lSendingPlayerID);
        SetRecvingPlayerID(lRecvingPlayerID);
        CGS_ASSERT_AT(lpMessage->GetU16Frame() != KU16_INVALID_FRAME,
            "lpMessage->GetU16Frame() != KU16_INVALID_FRAME", CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE, 103);

        Message::PrepareAck(lpMessage->GetType(), lpMessage->GetU16Frame(), lpMessage->GetGameID());
    }

    // ARTIST 0x8286F758.
    inline void SignalMessage::PrepareNack(Message* lpMessage,
                                    NetworkPlayerID lSendingPlayerID,
                                    NetworkPlayerID lRecvingPlayerID)
    {
        CGS_ASSERT_AT(!IsMessageValid(),
            "!IsMessageValid()", CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE, 126);
        CGS_ASSERT_AT(lSendingPlayerID != KI_INVALID_PLAYER_ID,
            "lSendingPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE, 127);
        CGS_ASSERT_AT(lRecvingPlayerID != KI_INVALID_PLAYER_ID,
            "lRecvingPlayerID != K_INVALID_PLAYER_ID", CGS_ARTIST_CGSSIGNALMESSAGE_H_FILE, 128);
        SetSendingPlayerID(lSendingPlayerID);
        SetRecvingPlayerID(lRecvingPlayerID);

        Message::PrepareNack(lpMessage->GetType(), lpMessage->GetU16Frame(), lpMessage->GetGameID());
    }
}
