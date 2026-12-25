#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceBroadcastMessages.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceEvents.h"
#include "lobbyapi.h"                                 // DirtySDK LobbyApiSetCallback / LobbyApiClearCallback + LobbyApiRefT / LobbyApiMsgT / LobbyApiCallbackT
#include "lobbytagfield.h"                            // DirtySDK TagFieldFind / Get*
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceBroadcastMessages.cpp"
#include <string.h>   // memmove
#define CGS_ARTIST_CGSSERVERINTERFACEDIRTYSOCK_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/ServerInterface\\DirtySock\\CgsServerInterfaceDirtySock.h"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsNetwork::ServerInterfaceBroadcastMessages::Construct     @ 0x828767C0
//   CgsNetwork::ServerInterfaceBroadcastMessages::Destruct      @ 0x828767F8
//   CgsNetwork::ServerInterfaceBroadcastMessages::Release       @ 0x82876818
//   CgsNetwork::ServerInterfaceBroadcastMessages::ChatCallback  @ 0x82876878
//   CgsNetwork::ServerInterfaceBroadcastMessages::Prepare       @ 0x82886030
//   CgsNetwork::ServerInterfaceBroadcastMessages::Update        @ 0x828860C8
//   CgsNetwork::ServerInterfaceBroadcastMessages::OnEvent       @ 0x82886240
//   (the X360 scalar-deleting ~ServerInterfaceBroadcastMessages @ 0x827DE1A8 and the
//    paired trivial constructor are emitted from the C++ dtor/ctor below.)
//
// The component owns a fixed ring of 10 incoming "arbitration" broadcast packets and the
// per-message-type delivery callbacks the game registers. While prepared it holds a
// DirtySock lobby chat callback (LobbyApiSetCallback on channel 1); each arriving 'cast'
// chat message is decoded (ChatCallback) into the next free ring slot, and Update drains
// the ring one packet per call, dispatching each decoded payload to the callback
// registered for its message type.

namespace CgsNetwork
{
    namespace
    {
        // The DirtySock lobby chat channel the component subscribes to.
        const s32 KI_CHAT_CHANNEL = 1;

        // The 'cast' message-kind fourcc (big-endian packed, as the X360 immediate 0x63617374
        // shows). Incoming chat messages of this kind carry a broadcast packet.
        const s32 KI_KIND_CAST = 0x63617374;   // 'cast'

        // The lpMsg->code "self echo" suppression flag the callback skips on (asm:
        // `(code >> 21) & 1`).
        const s32 KI_CODE_SELF_ECHO_SHIFT = 21;

        // OnEvent dispatches on three EServerInterfaceEvent ids (0 / 1 / 5): lobby API
        // created, lobby API destroying, disconnected (CgsServerInterfaceEvents.h,
        // DWARF; the file-local copies of these ids collided in CgsNetworkUnity).

        // No registered chat callback handle.
        const s32 KI_NO_CHAT_CALLBACK = -1;
    }

    // DWARF CgsServerInterfaceBroadcastMessages.cpp:43; ARTIST 0x820E8C64.
    const int ServerInterfaceBroadcastMessages::KAI_ACTION_CODE_MAPPING[E_ACTION_COUNT] = { 'mesg' };

    // ===========================================================================
    // Construct / destruct of the C++ object lifetime
    // ===========================================================================
    //
    // The C++ default constructor just runs the base constructor; the X360 scalar-deleting
    // destructor @ 0x827DE1A8 restores the shared component vtable slot and conditionally
    // frees -- the compiler synthesises that from this trivial body. (The behavioural
    // member init lives in Construct() below, called by the server-interface owner, not in
    // the C++ constructor.)

    // ===========================================================================
    // Lifecycle
    // ===========================================================================

    // @ 0x828767C0 -- bring the base component error slots and our own state to the "no
    // error / idle / no callback" baseline.
    void ServerInterfaceBroadcastMessages::Construct()
    {
        meStatus                = ServerInterfaceDirtySock::E_STATUS_IDLE;   // +0x08 (== 2)
        mpcCurrentAction        = "";                       // +0x04
        miLastError             = 0;                                         // +0x0C
        // ARTIST 0x828767E4..0x828767F0 stores +0x584, +0x588, +0x58C, then +0x580.
        mpServerInterface       = 0;                                         // +0x584
        meCurrentAction         = E_ACTION_COUNT;                           // +0x588 (== 1)
        miChatCallback          = KI_NO_CHAT_CALLBACK;                       // +0x58C (== -1)
        miNumArbPacketsBuffered = 0;                                         // +0x580
    }

    // @ 0x828767F8 -- reset our own state (the base slots are left to the base teardown).
    void ServerInterfaceBroadcastMessages::Destruct()
    {
        mpServerInterface       = 0;                                         // +0x584
        meCurrentAction         = E_ACTION_COUNT;                           // +0x588
        miChatCallback          = KI_NO_CHAT_CALLBACK;                       // +0x58C
        miNumArbPacketsBuffered = 0;                                         // +0x580
    }

    // @ 0x82886030 -- bind the server interface and register the lobby chat callback.
    bool ServerInterfaceBroadcastMessages::Prepare(ServerInterfaceDirtySock* lpServerInterface)
    {
        CGS_ASSERT_AT(miChatCallback == KI_NO_CHAT_CALLBACK,
            "miChatCallback == -1",
                "..\\..\\..\\GameShared\\GameClasses\\Network\\ServerInterface\\DirtySock\\Components\\CgsServerInterfaceBroadcastMessages.cpp", 136 /* ARTIST 0x82886060 */);


        mpServerInterface = lpServerInterface;                              // +0x584
        meCurrentAction   = E_ACTION_COUNT;                                // +0x588 (== 1)
        miChatCallback    = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(),
                                                KI_CHAT_CHANNEL,
                                                &ServerInterfaceBroadcastMessages::ChatCallback,
                                                this);                      // +0x58C
        miNumArbPacketsBuffered = 0;                                        // +0x580
        return true;
    }

    // @ 0x82876818 -- clear the chat callback (if registered) and reset our state.
    bool ServerInterfaceBroadcastMessages::Release()
    {
        if (miChatCallback > KI_NO_CHAT_CALLBACK)
        {
            LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miChatCallback);
            miChatCallback = KI_NO_CHAT_CALLBACK;                          // +0x58C
        }
        mpServerInterface       = 0;                                       // +0x584
        meCurrentAction         = E_ACTION_COUNT;                         // +0x588
        miNumArbPacketsBuffered = 0;                                       // +0x580
        return true;
    }

    // @ 0x82886240 -- the server-interface lifecycle event hook. Re-registers the chat
    // callback on prepare (id 0), clears it on release (id 1), and drops any buffered state
    // on reset (id 5).
    void ServerInterfaceBroadcastMessages::OnEvent(EServerInterfaceEvent leEvent, void* /*lpData*/)
    {
        // A switch, as ARTIST compiles it (0x82886254: unsigned compare against 1, then 5; the three arms).
        switch (leEvent)
        {
            case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_CREATED:
            {
                if (miChatCallback == KI_NO_CHAT_CALLBACK)
                {
                    miChatCallback = LobbyApiSetCallback(mpServerInterface->GetLobbyAPIRef(),
                                                         KI_CHAT_CHANNEL,
                                                         &ServerInterfaceBroadcastMessages::ChatCallback,
                                                         this);                // +0x58C
                }
                break;
            }
            case E_SERVER_INTERFACE_GENERAL_EVENT_LOBBY_API_DESTROYING:
            {
                if (miChatCallback > KI_NO_CHAT_CALLBACK)
                {
                    LobbyApiClearCallback(mpServerInterface->GetLobbyAPIRef(), miChatCallback);
                    miChatCallback = KI_NO_CHAT_CALLBACK;                      // +0x58C
                }
                break;
            }
            case E_SERVER_INTERFACE_CONNECTION_EVENT_DISCONNECTED:
            {
                meCurrentAction         = E_ACTION_COUNT;                     // +0x588
                miNumArbPacketsBuffered = 0;                                   // +0x580
                break;
            }
            default:
                break;
        }
    }

    // ===========================================================================
    // Incoming chat decode
    // ===========================================================================

    // @ 0x82876878 -- DirtySock chat-channel completion. lpData is the component; lpMsg
    // carries one incoming chat message. A 'cast' message that is not our own echo is
    // decoded out of its nested "T" tagfield record { T = type, S = size, D = binary } into
    // the next free ring slot (capacity 10).
    void ServerInterfaceBroadcastMessages::ChatCallback(LobbyApiRefT* /*lpApiRef*/,
                                                        LobbyApiMsgT* lpMsg, void* lpData)
    {
        // DWARF's locals (CgsServerInterfaceBroadcastMessages.cpp:291..:294).
        char*                                 lpcMessageBuffer;
        bool                                  lbMessageIsFromOurselves;
        ServerInterfaceBroadcastMessages*     lpBroadcastMessagesComponent;
        ServerInterfaceBroadcastDataPacket*   lpDataPacket;

        lpBroadcastMessagesComponent = static_cast<ServerInterfaceBroadcastMessages*>(lpData);

        // GetMessageBuffer carries its own assert (CgsServerInterfaceDirtySock.h:719, "mpacMessageBuffer"), fired once as
        // ARTIST 0x82876878 does (0x82876898..0x828768B8); no copy at the call site.

        // Copy the incoming message's "T" field value (a nested broadcast record) into the
        // shared 2 KB message buffer, then parse the broadcast record's sub-fields from it.
        lpcMessageBuffer = lpBroadcastMessagesComponent->mpServerInterface->GetMessageBuffer();
        TagFieldGetString(TagFieldFind(lpMsg->pData, "T"),
                          lpcMessageBuffer, KI_MESSAGE_BUFFER_SIZE, "");

        // Only buffer 'cast' messages, and skip our own echoed broadcast. The echo bit goes into DWARF's bool
        // local lbMessageIsFromOurselves (ARTIST extracts it: rlwinm 11,31,31 / cmplwi at 0x82876904).
        lbMessageIsFromOurselves = (lpMsg->code & (1 << KI_CODE_SELF_ECHO_SHIFT)) != 0;
        if (lpMsg->kind == KI_KIND_CAST && !lbMessageIsFromOurselves)
        {
            const s32 liSlot = lpBroadcastMessagesComponent->miNumArbPacketsBuffered;
            if (liSlot < KI_NUM_BROADCAST_MESSAGES_TO_BUFFER)
            {
                lpDataPacket = &lpBroadcastMessagesComponent->maMessagePacket[liSlot];

                lpDataPacket->meType = static_cast<EBroadcastMessageTypes>(
                    TagFieldGetNumber(TagFieldFind(lpcMessageBuffer, "T"),
                                      E_BROADCAST_MESSAGE_TYPES_COUNT));
                lpDataPacket->miSize =
                    TagFieldGetNumber(TagFieldFind(lpcMessageBuffer, "S"), 0);

                CGS_ASSERT_AT(static_cast<s32>(lpDataPacket->meType) >= 0 &&
                           static_cast<s32>(lpDataPacket->meType) < E_BROADCAST_MESSAGE_TYPES_COUNT,
                           "Invalid message type received", CGS_ARTIST_FILE, 319);
                CGS_ASSERT_AT(lpDataPacket->miSize > 0, "Broadcast message too small!", CGS_ARTIST_FILE, 321);
                CGS_ASSERT_AT(lpDataPacket->miSize <= KI_BROADCAST_MESSAGE_SIZE, "Broadcast message too big!", CGS_ARTIST_FILE, 322);

                TagFieldGetBinary(TagFieldFind(lpcMessageBuffer, "D"),
                                  lpDataPacket->macData, lpDataPacket->miSize);

                ++lpBroadcastMessagesComponent->miNumArbPacketsBuffered;
            }
        }
    }

    // ===========================================================================
    // Drain / dispatch
    // ===========================================================================

    // DWARF CgsServerInterfaceBroadcastMessages.cpp:61 -- the message record starts empty.
    void ServerInterfaceBroadcastMessage::Construct()
    {
        mpData = 0;
        meType = E_BROADCAST_MESSAGE_TYPES_COUNT;
        miSize = 0;
    }

    // Pop the oldest buffered packet into lpMessage and shift the trailing packets down (X360
    // memmoves 9 * 136 == 0x4C8 bytes, 0x82C0CA20). Type and size are read before the shift while
    // mpData points at slot 0's buffer, which the shift has by then overwritten with the next
    // packet's bytes: reproduced faithfully (0x82886130..0x82886158).
    bool ServerInterfaceBroadcastMessages::GetLastMessage(ServerInterfaceBroadcastMessage* lpMessage)
    {
        if (miNumArbPacketsBuffered == 0)
        {
            return false;
        }

        lpMessage->miSize = maMessagePacket[0].miSize;
        lpMessage->meType = maMessagePacket[0].meType;
        lpMessage->mpData = maMessagePacket[0].macData;

        memmove(&maMessagePacket[0], &maMessagePacket[1],
                (KI_NUM_BROADCAST_MESSAGES_TO_BUFFER - 1) * sizeof(ServerInterfaceBroadcastDataPacket));
        --miNumArbPacketsBuffered;
        return true;
    }

    // Both empty: the owning server interface's suspend / resume fan-out reaches the shared
    // empty body for this component.
    void ServerInterfaceBroadcastMessages::Suspend()
    {
    }

    void ServerInterfaceBroadcastMessages::Resume()
    {
    }

    // @ 0x828860C8 -- pop every buffered packet in arrival order, dispatching each decoded
    // payload to the callback registered for its message type. DWARF CgsServerInterfaceBroadcast
    // Messages.cpp:185 lists the local lMessage; GetLastMessage and lMessage.Construct are inlined
    // (ARTIST keeps no copy: the first iteration's state is `li r27,0 / li r30,4 / li r28,0`).
    void ServerInterfaceBroadcastMessages::Update()
    {
        ServerInterfaceBroadcastMessage lMessage;

        lMessage.Construct();
        while (GetLastMessage(&lMessage))
        {
            // ARTIST 0x82886140..0x828861C4 streams the type on the net log channel
            // (ServerInterfaceDirtySock::mNetStreamLogChannelOutput, 0x82F335C8).
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "New arb msg is of type " << static_cast<s32>(lMessage.meType) << "\n";

            CGS_ASSERT_AT(static_cast<s32>(lMessage.meType) >= 0 && static_cast<s32>(lMessage.meType) < E_BROADCAST_MESSAGE_TYPES_COUNT,
                "Broadcast message has invalid type",
                CGS_ARTIST_FILE, 191 /* ARTIST 0x828861FC */);

            if (mapRegisteredCallbacks[lMessage.meType])
                mapRegisteredCallbacks[lMessage.meType](lMessage.mpData, lMessage.miSize, mapRegisteredCallbacksUserData[lMessage.meType]);

            lMessage.Construct();
        }
    }
}
