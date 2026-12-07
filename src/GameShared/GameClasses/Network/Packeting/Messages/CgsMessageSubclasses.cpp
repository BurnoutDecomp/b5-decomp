#include "CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "CgsReliableMessage.h"   // CgsNetwork::ReliableMessage (moved out of CgsMessage.h)
#include "GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h"  // real HostMigrationManager (IsHostAlive)
#include "BrnMessageSubclasses.h"
#include "GameSource/Network/Messages/BrnHullSyncMessage.h"   // BrnNetwork::HullSyncMessage (real layout)
#include "GameShared/GameClasses/Network/Players/CgsConnectionStatusMessage.h"
#define CGS_ARTIST_CGSMESSAGE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h"
// Reconstructed bodies for four functions of the CgsMessage.h message hierarchy
// that were previously dropped (a prior pass wrongly folded this TU into
// CgsMessage.cpp, which actually bodies the distinct class:CgsNetwork::Message TU).
//
//   BrnNetwork::HullSyncMessage::Release             @ 0x8257DD40
//   BrnNetwork::UpdateMessage::Release               @ 0x8257D990
//   CgsNetwork::HostMigrationManager::IsHostAlive    @ 0x82872258
//   CgsNetwork::ReliableMessage::PrepareForSend      @ 0x82882100
//
// Store-for-store faithful to the X360 asm; members referenced by name; asserts
// use the house CGS_ASSERT machinery (declared via CgsAssert.h, pulled by
// CgsMessage.h).

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h".

namespace BrnNetwork
{
    // ---- HullSyncMessage::Release @ 0x8257DD40 ---------------------------------
    // lbz r11,0x19(r3) / clrrwi r11,r11,1 / stb r11,0x19(r3)  -> clear VALID bit;
    // li r10,0 / stw r10,0x54(r3)                             -> zero the +0x54 word.
    void HullSyncMessage::Release()
    {
        mx8Flags &= static_cast<u8>(~CgsNetwork::KX8_FLAGS_VALID);
        mBufferedHullActivates.Clear();     // zero the array live-count (+0x54)
    }

    // ---- UpdateMessage::Release @ 0x8257D990 -----------------------------------
    // lbz r11,0x19(r3) / clrrwi r11,r11,1 / stb r11,0x19(r3)  -> clear VALID bit.
    void UpdateMessage::Release()
    {
        mx8Flags &= static_cast<u8>(~CgsNetwork::KX8_FLAGS_VALID);
    }
}

namespace CgsNetwork
{
    // ---- HostMigrationManager::IsHostAlive @ 0x82872258 ------------------------
    // The host-heartbeat frame is mu16LastHostKeepAliveReceivedTime (+0x5BA) and the
    // alive window is mu16HostKeepAliveTimeout (+0x5D2) on the real manager class.
    // return UInt16IsLargerWrapped(mu16LastHostKeepAliveReceivedTime, lu16CurrentFrame)
    //     || mu16HostKeepAliveTimeout >= GetFrameDiffWrapped16(lu16CurrentFrame,
    //                                                          mu16LastHostKeepAliveReceivedTime);
    // The subfc/subfe/addi idiom @0x828722A4-AC is the unsigned >= compare.
    bool HostMigrationManager::IsHostAlive(u16 lu16CurrentFrame) const
    {
        // Two early returns and a final `return false`: ARTIST returns the compare's
        // subfc/subfe/addi result through r3 with no bool truncation (0x828722A4..AC).
        if (UInt16IsLargerWrapped(mu16LastHostKeepAliveReceivedTime, lu16CurrentFrame))
        {
            return true;
        }
        if (mu16HostKeepAliveTimeout >=
            GetFrameDiffWrapped16(lu16CurrentFrame, mu16LastHostKeepAliveReceivedTime))
        {
            return true;
        }
        return false;
    }

    // ---- ReliableMessage::PrepareForSend @ 0x82882100 --------------------------
    // assert !IsMessageValid()            (CgsMessage.h:940)
    // mx8Flags |= RELIABLE                 (ori r11,r11,2 / stb @+0x19, UNCONDITIONAL)
    // assert lu16Frame != KU16_INVALID_FRAME (CgsMessage.h:594)
    // SetType(leType)                      (bl CgsNetwork::Message::SetType)
    // mu16Frame = lu16Frame                (sth r29,0x1C)
    // mx8Flags |= VALID                    (ori r11,r11,1 / stb @+0x19)
    void ReliableMessage::PrepareForSend(s32 leType, u16 lu16Frame)
    {
        CGS_ASSERT_AT((mx8Flags & KX8_FLAGS_VALID) == 0,
            "!IsMessageValid()", CGS_ARTIST_CGSMESSAGE_H_FILE, 940 /* ARTIST 0x82882138 */);
        mx8Flags |= KX8_FLAGS_RELIABLE;
        CGS_ASSERT_AT(lu16Frame != KU16_INVALID_FRAME,
            "lu16Frame != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 594 /* ARTIST 0x8288216C */);

        SetType(static_cast<::EMessageType>(leType));
        mu16Frame = lu16Frame;
        mx8Flags |= KX8_FLAGS_VALID;
    }

    // ---- ConnectionStatusMessage virtuals ----------------------------------------
    // Homed here, beside the rest of the message hierarchy in the mounted build: the
    // players-connection manager embeds the message, so its vtable needs both bodies.

    // Size the message with every slot at its "no player" value: player -1, status
    // E_NOT_STARTED, then the reliable chain zeroes its id and both player ids.
    s32 ConnectionStatusMessage::GetPackedMessageSize()
    {
        for (s32 liSlot = 0; liSlot < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liSlot)
        {
            maConnectionData[liSlot].meConnectionStatus = E_NOT_STARTED;
            maConnectionData[liSlot].mPlayerID          = MessageWithPlayerIDs::KI_INVALID_PLAYER_ID;
        }
        return ReliableMessage::GetPackedMessageSize();
    }

    // The reliable id, then per slot the player id in [-1, 0x7FFFFFFF] and the status in
    // [0, E_CONNECTION_STATUS_COUNT].
    PackOrUnpackResult ConnectionStatusMessage::PackOrUnpack()
    {
        PackOrUnpackResult lxResult = ReliableMessage::PackOrUnpack();
        for (s32 liSlot = 0; liSlot < KI_CONNECTION_STATUS_PLAYER_COUNT; ++liSlot)
        {
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maConnectionData[liSlot].mPlayerID, -1, 0x7FFFFFFF);
            lxResult |= CgsNetwork::Message::PackOrUnpack(reinterpret_cast<s32*>(&maConnectionData[liSlot].meConnectionStatus),
                                       0, E_CONNECTION_STATUS_COUNT);
        }
        return lxResult;
    }
}
