#include "GameShared/GameClasses/System/GameTalk/X360/CgsGameTalkProtocolX360.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Development/DebugSystem/Core/UI/Windows/CgsLogWindow.h"
#include "GameShared/GameClasses/System/GameTalk/CgsGameTalkDebugComponent.h"

#include <cstring>   // strlen
#include <xtl.h>
#include <ppcintrinsics.h>   // __loadwordbytereverse
#define CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\gametalk\\X360/CgsGameTalkProtocolX360.cpp"
// =====================================================================================
// CgsGameTalk::GameTalkProtocol -- Xbox 360 GameTalk transport backend.
//   Reconstructed from BURNOUT_X360_ARTIST.XEX. Source file (from the asm asserts):
//   d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\system\gametalk\X360\CgsGameTalkProtocolX360.cpp
//
//   Construct                     @ 0x82836E88  (ran in the goal trace)
//   SetListeningMode              @ 0x82837230
//   AcceptIncomingConnection      @ 0x82837120
//   Connect                       @ 0x82838090
//   IsConnected                   @ 0x827DB688
//   Send                          @ 0x82838158
//   Poll                          @ 0x82838690
//   DigestReceivedData            @ 0x82838318
//   OnMessageReceived             @ 0x82838F50
//   SendPingResponseToGameExplorer@ 0x82838978
//   Prepare                       @ 0x82839238
//
//   The protocol listens for a TCP connection from an external authoring tool, then
//   ferries length-prefixed GameTalk messages over the socket. All member offsets and
//   immediate constants were read directly off the asm; members are accessed by name.
// =====================================================================================


namespace
{
    // --- socket / Winsock constants (from the asm immediates) ---
    const int    KI_AF_INET            = 2;            // socket(2,1,0) / sockaddr family 2
    const int    KI_SOCK_STREAM        = 1;            // socket(2,1,0)
    const int    KI_SOL_SOCKET         = 0xFFFF;       // setsockopt level (ori r4,r4,0xFFFF)
    const int    KI_SO_REUSEADDR       = 4;            // setsockopt optname
    const long   KI_FIONBIO            = 0x8004667E;   // ioctlsocket cmd (asm -2147195266)
    const int    KI_LISTEN_BACKLOG     = 1;            // listen(s,1)
    const int    KI_SOCKADDR_LEN       = 16;           // accept/bind addr length
    const int    KI_RECV_BUFFER_SIZE   = 4096;         // recv(...,4096,0)
    const CgsGameTalk::SOCKET KI_INVALID_SOCKET = -1;  // socket()/accept() failure (asm -1)

    // WSA error codes the asm tests (cmpwi 0x2746 / 0x2749).
    const int    KI_WSAECONNRESET      = 10054;        // 0x2746
    const int    KI_WSAENOTCONN        = 10057;        // 0x2749

    // Winsock startup version: MAKEWORD(2,2) == 0x0202 (asm li r3,0x202); the asm asserts
    // the negotiated wVersion came back as 0x202.
    const unsigned short KU_WINSOCK_VERSION = 0x0202;

    // The per-frame timer step (asm flt_820DEEE0) and the default inactivity timeout
    // (asm flt_820DEEE4 == 0x41200000 == 10.0f) Construct arms the protocol with.
    const f32 KF_DEFAULT_UPDATE_STEP       = 0.016666668f;  // 1/60
    const f32 KF_DEFAULT_INACTIVITY_TIMEOUT = 10.0f;

    // The key a ping carries, a writable .data slot (0x82F32FD0).
    static const char* KPAC_PING_REQUEST_KEY = "PingRequest";

}

// File-scope inactivity timer (the asm's &unk_83035760).
CgsSystem::Timer CgsGameTalk::GameTalkProtocol::sInactivityTimer;


namespace CgsGameTalk
{

// CgsGameTalk.cpp's log window; its stream takes the status text (ARTIST 0x82F3300C).
extern CgsDev::DebugUI::LogWindow sLogWindow;

// -------------------------------------------------------------------------------------
// Construct @ 0x82836E88 -- bring up XNet + Winsock and arm the listening state.
// -------------------------------------------------------------------------------------
void GameTalkProtocol::Construct(bool /*lbInitialiseNetwork*/, s32 liPort)
{
    miListenPort       = liPort;                       // stw a3,0x4020(this)
    mListeningSocket   = KI_INVALID_SOCKET;            // stw -1,0x401C(this)
    muBufferMsgSize    = 0;                             // stw 0,0xC(this)
    muBufferMsgStart   = 0;                             // stw 0,8(this)
    meConnectionState  = E_CONNECTIONSTATE_LISTENING;   // stw 2,0x4014(this)

    sInactivityTimer.Prepare(KF_DEFAULT_UPDATE_STEP);
    mrInactivityTimeout = KF_DEFAULT_INACTIVITY_TIMEOUT; // stfs 10.0f,0x4010(this)

    XNetStartupParams lXNetParams;
    std::memset(&lXNetParams, 0, sizeof(lXNetParams));
    lXNetParams.cfgSizeOfStruct = sizeof(lXNetParams);
    lXNetParams.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    int liXNetError = XNetStartup(&lXNetParams);
    CGS_ASSERT_STREAM_AT(liXNetError == 0, "XNetStartup failed, liError " << liXNetError << "\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 90);

    WSADATA lWinsockData;
    int liWsaError = WSAStartup(KU_WINSOCK_VERSION, &lWinsockData);
    CGS_ASSERT_STREAM_AT(liWsaError == 0, "WSAStartup failed (error " << liWsaError << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 101);

    CGS_ASSERT_STREAM_AT(lWinsockData.wVersion == KU_WINSOCK_VERSION,
                         "Failed to get proper version of Winsock, got " << LOBYTE(lWinsockData.wVersion) << "."
                         << HIBYTE(lWinsockData.wVersion) << "\n",
                         CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 107);

    sInactivityTimer.Prepare(KF_DEFAULT_UPDATE_STEP);
    mrInactivityTimeout = KF_DEFAULT_INACTIVITY_TIMEOUT;
}

// -------------------------------------------------------------------------------------
// SetListeningMode @ 0x82837230 -- create/bind/listen a non-blocking listening socket.
// -------------------------------------------------------------------------------------
void GameTalkProtocol::SetListeningMode(s32 liPort)
{
    switch (meConnectionState)
    {
    case E_CONNECTIONSTATE_OBTAINING_IP:
        return;
    case E_CONNECTIONSTATE_OBTAINED_IP:
        if (closesocket(mClientSocket))
        {
            CGS_FAIL_STREAM_AT("Failed to close active client socket (error " << WSAGetLastError() << ").\n",
                               CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 374);
        }
        break;
    default:
        break;
    }

    sInactivityTimer.Reset();
    sInactivityTimer.Stop();   // asm 0x82837300: disarm the inactivity timer (mbRunning=0)

    sockaddr_in lAddress;
    std::memset(&lAddress, 0, sizeof(lAddress));
    lAddress.sin_family = KI_AF_INET;
    lAddress.sin_port = static_cast<unsigned short>(liPort);
    lAddress.sin_addr.s_addr = 0;

    mListeningSocket = socket(KI_AF_INET, KI_SOCK_STREAM, 0);
    if (mListeningSocket == KI_INVALID_SOCKET)
    {
        CGS_FAIL_STREAM_AT("Failed to create listening socket (error " << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 401);
    }

    char lcReuse = 1;
    if (setsockopt(mListeningSocket, KI_SOL_SOCKET, KI_SO_REUSEADDR, &lcReuse, 1))
    {
        CGS_FAIL_STREAM_AT("Failed to reuse listening socket address (error " << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 410);
    }

    if (bind(mListeningSocket, reinterpret_cast<const sockaddr*>(&lAddress), KI_SOCKADDR_LEN) == KI_INVALID_SOCKET)
    {
        CGS_FAIL_STREAM_AT("Failed to bind listening socket (error " << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 417);
    }

    if (listen(mListeningSocket, KI_LISTEN_BACKLOG) == KI_INVALID_SOCKET)
    {
        CGS_FAIL_STREAM_AT("Listening to client failed.\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 423);
    }

    unsigned long luNonBlocking = 1;
    if (ioctlsocket(mListeningSocket, KI_FIONBIO, &luNonBlocking))
    {
        CGS_FAIL_STREAM_AT("Failed to set non-blocking listening socket (error " << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 433);
    }

    meConnectionState = E_CONNECTIONSTATE_OBTAINING_IP; // stw 0,0x4014(this)
    sLogWindow.mLog << "Listening on port " << lAddress.sin_port << "\n";
}

// -------------------------------------------------------------------------------------
// AcceptIncomingConnection @ 0x82837120 -- accept a pending client, drop the listener.
// -------------------------------------------------------------------------------------
bool GameTalkProtocol::AcceptIncomingConnection()
{
    // asm 0x82837130: return false unless meConnectionState == 0 (OBTAINING_IP / listening).
    if (meConnectionState != E_CONNECTIONSTATE_OBTAINING_IP)
        return false;

    sockaddr lAddress;
    int liAddressLen = KI_SOCKADDR_LEN;
    mClientSocket = accept(mListeningSocket, &lAddress, &liAddressLen);

    if (mClientSocket != KI_INVALID_SOCKET)
    {
        // asm 0x82837174: arm the inactivity timer (mbRunning=1) before resetting it.
        sInactivityTimer.Start();
        sInactivityTimer.Reset();

        if (closesocket(mListeningSocket))
        {
            CGS_FAIL_STREAM_AT("Failed to close listening socket after establishing connection (error "
                         << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 332);
        }

        meConnectionState = E_CONNECTIONSTATE_OBTAINED_IP; // a1[4101] = 1
        sLogWindow.mLog << "Connected to server\n";
    }

    return meConnectionState == E_CONNECTIONSTATE_OBTAINED_IP;
}

// -------------------------------------------------------------------------------------
// Connect @ 0x82838090 -- drive the state machine toward a live connection.
//
//   meConnectionState reads here use the +0x4004 slot (a1[4101]); the asm treats it as a
//   small connection-progress code: 0 -> accept a pending connection; 1 -> connected;
//   2 -> (re)enter listening mode; >=3 -> invalid.
// -------------------------------------------------------------------------------------
bool GameTalkProtocol::Connect()
{
    switch (meConnectionState)
    {
    case E_CONNECTIONSTATE_OBTAINING_IP:
        AcceptIncomingConnection();
        break;
    case E_CONNECTIONSTATE_OBTAINED_IP:
        break;
    case E_CONNECTIONSTATE_LISTENING:
        SetListeningMode(miListenPort);
        break;
    default:
        CGS_FAIL_STREAM_AT("Invalid connection state", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 285);
        break;
    }
    return meConnectionState == E_CONNECTIONSTATE_OBTAINED_IP;
}

// -------------------------------------------------------------------------------------
// IsConnected @ 0x827DB688 -- tailcall to Connect.
// -------------------------------------------------------------------------------------
bool GameTalkProtocol::IsConnected()
{
    return Connect();
}

// -------------------------------------------------------------------------------------
// Send @ 0x82838158 -- push liMsgSize bytes over the active socket.
// -------------------------------------------------------------------------------------
bool GameTalkProtocol::Send(void* lpaBuffer, s32 liMsgSize)
{
    if (Connect())
    {
        char* lpcBuffer = static_cast<char*>(lpaBuffer);
        while (liMsgSize > 0)
        {
            int liSent = send(mClientSocket, lpcBuffer, liMsgSize, 0);
            if (liSent == KI_INVALID_SOCKET)
            {
                if (WSAGetLastError() == KI_WSAECONNRESET)
                {
                    meConnectionState = E_CONNECTIONSTATE_LISTENING;
                    sLogWindow.mLog << "Connection reset, returning listening mode\n";
                    return false;
                }
                else if (WSAGetLastError() == KI_WSAENOTCONN)
                {
                    CGS_FAIL_STREAM_AT("Attempted to send data when not connected (error " << WSAGetLastError() << ").\n",
                                       CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 509);
                }
                return false;
            }
            else
            {
                liMsgSize -= liSent;
                lpcBuffer += liSent;
                if (liMsgSize > 0)
                {
                    fd_set lSocketDescriptors;
                    FD_ZERO(&lSocketDescriptors);
                    FD_SET(mClientSocket, &lSocketDescriptors);
                    CGS_ASSERT_AT(select(0, NULL, &lSocketDescriptors, NULL, NULL),
                                  "select(0, NULL, &lSocketDescriptors, NULL, NULL)",
                                  CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 524);
                }
            }
        }
    }
    return true;
}

// -------------------------------------------------------------------------------------
// Poll @ 0x82838690 -- accept/connect then drain pending received bytes.
// -------------------------------------------------------------------------------------
void GameTalkProtocol::Poll()
{
    if (!Connect())
        return;

    // The receive scratch buffer (asm &unk_830380C8); 4096 bytes per recv.
    static char sacReceiveScratch[KI_RECV_BUFFER_SIZE];
    int liReceived = recv(mClientSocket, sacReceiveScratch, KI_RECV_BUFFER_SIZE, 0);

    if (liReceived > 0 && liReceived != KI_INVALID_SOCKET)
    {
        DigestReceivedData(sacReceiveScratch, static_cast<u32>(liReceived));
    }
    else if (liReceived == KI_INVALID_SOCKET)
    {
        if (WSAGetLastError() == KI_WSAECONNRESET)
        {
            meConnectionState = E_CONNECTIONSTATE_LISTENING;
            sLogWindow.mLog << "Connection reset, returning listening mode\n";
        }
        else if (WSAGetLastError() == KI_WSAENOTCONN)
        {
            CGS_FAIL_STREAM_AT("Attempted to receive data when not connected (error " << WSAGetLastError() << ").\n", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 571);
        }
    }
}

// -------------------------------------------------------------------------------------
// DigestReceivedData @ 0x82838318 -- append received bytes and dispatch each complete
// length-prefixed message (4-byte little-endian length + payload) to the handler.
// -------------------------------------------------------------------------------------
void GameTalkProtocol::DigestReceivedData(const char* lpacReceivedBytes, u32 luNumReceivedBytes)
{
    CGS_ASSERT_AT((luNumReceivedBytes + muBufferMsgSize) < static_cast<u32>(KI_GAMETALK_BUFFER_SIZE),
               "(luNumReceivedBytes + muBufferMsgSize) < KI_GAMETALK_BUFFER_SIZE", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 598);

    XMemCpy(&macReceiveBuffer[muBufferMsgSize], lpacReceivedBytes, luNumReceivedBytes);
    muBufferMsgSize += luNumReceivedBytes;

    // Each message is a 4-byte little-endian length (lwbrx at 0x828383B4 / 0x82838424) and that many bytes. Fewer
    // than four buffered bytes means no complete header yet.
    bool lbHasMessage;
    u32  luMsgSize = 0;
    if (muBufferMsgSize - muBufferMsgStart >= 4)
    {
        luMsgSize = __loadwordbytereverse(0, &macReceiveBuffer[muBufferMsgStart]) + 4;
        lbHasMessage = true;
    }
    else
    {
        lbHasMessage = false;
    }

    while (luMsgSize <= muBufferMsgSize - muBufferMsgStart && lbHasMessage)
    {
        if (mpfnMessageHandler)
            mpfnMessageHandler(&macReceiveBuffer[muBufferMsgStart], luMsgSize);

        muBufferMsgStart += luMsgSize;
        if (muBufferMsgSize - muBufferMsgStart >= 4)
        {
            luMsgSize = __loadwordbytereverse(0, &macReceiveBuffer[muBufferMsgStart]) + 4;
            lbHasMessage = true;
        }
        else
        {
            lbHasMessage = false;
        }
    }

    // Move a partial trailing message to the front of the buffer.
    char lacPartial[KI_GAMETALK_BUFFER_SIZE];
    XMemCpy(lacPartial, &macReceiveBuffer[muBufferMsgStart], muBufferMsgSize - muBufferMsgStart);
    XMemCpy(macReceiveBuffer, lacPartial, muBufferMsgSize - muBufferMsgStart);
    muBufferMsgSize  -= muBufferMsgStart;
    muBufferMsgStart  = 0;
}

// -------------------------------------------------------------------------------------
// OnMessageReceived @ 0x82838F50 -- a "PingRequest" resets the inactivity timer and
// replies with a "PingResponse".
//
//   The X360 walks the message's key array (msg+8) for the msg+12 entries, comparing
//   each entry's key string ([0]) to "PingRequest"; a match resets the timer and sends
//   the entry's value ([8]) back as the ping id.
// -------------------------------------------------------------------------------------
void GameTalkProtocol::OnMessageReceived(EA::GameTalk::GameTalkMessage* lpMsg)
{
    for (s32 liEntry = 0; liEntry < lpMsg->GetNumKeys(); ++liEntry)
    {
        if (strcmp(lpMsg->GetKey(liEntry), KPAC_PING_REQUEST_KEY) == 0)
        {
            sInactivityTimer.Reset();
            SendPingResponseToGameExplorer(static_cast<const char*>(lpMsg->GetContent(liEntry)));
        }
    }
}

// -------------------------------------------------------------------------------------
// Prepare @ 0x82839238 -- arm the inactivity timeout + per-frame step and register the
// message handler with the GameTalk manager.
// -------------------------------------------------------------------------------------
bool GameTalkProtocol::Prepare(f32 lrInactivityTimeout, f32 lrUpdateTimeStep,
                               EA::GameTalk::GameTalkManager* lpGameTalk)
{
    CGS_ASSERT_AT(lpGameTalk != 0,
        "lpGameTalk != NULL", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 137 /* ARTIST 0x82839274 */);
    CGS_ASSERT_AT(lrUpdateTimeStep > 0.0f,
        "lrUpdateTimeStep > 0.0f", CGS_ARTIST_CGSGAMETALKPROTOCOLX360_FILE, 138 /* ARTIST 0x828392A0 */);

    mrInactivityTimeout = lrInactivityTimeout;
    sInactivityTimer.Prepare(lrUpdateTimeStep);

    EA::GameTalk::GameTalkManager::RegisterMessageHandler(
        lpGameTalk,
        reinterpret_cast<EA::GameTalk::MessageHandler>(&GameTalkProtocol::OnMessageReceived),
        KPAC_GAME_EXPLORER_REGISTER);

    return true;
}

} // namespace CgsGameTalk

