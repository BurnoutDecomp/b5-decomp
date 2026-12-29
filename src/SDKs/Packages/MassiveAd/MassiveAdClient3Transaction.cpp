#include "SDKs/Packages/MassiveAd/MassiveAdClient3Transaction.h"

#include <cstdio>   // sscanf
#include <cstring>  // memcpy, memset, strlen, strtok, strstr

#include "SDKs/Packages/MassiveAd/MassiveAdClient3NetworkManager.h"
#include "SDKs/Packages/MassiveAd/MassiveAdClient3Request.h"

// ===========================================================================
// MassiveAdClient3::CTransactionHTTP -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// SHAPE and BODIES both from the X360 asm (no reference / DecFIGS). The transaction
// wraps an owned CRequestObject in HTTP: ProcessRequest frames the outgoing
// request block (request line + headers), and ProcessResponse re-assembles the
// response into an internal buffer, parses the status/headers, and streams the
// body (chunked or unchunked) back into the request.
//
// The X360 renders the vendor logger (`STUB(level, name, fmt, ...)`) as the
// already-homed CLog::Log(level, GetBaseObjectName(), fmt, ...) -- the +0x18 second
// argument is the CMassiveBaseObject name (mpcName), i.e. GetBaseObjectName(). The heap is
// reached through the MassiveMalloc / MassiveFree hooks; strings are built with
// the C runtime sprintf and _snprintf.
// ===========================================================================

#include "SDKs/Packages/MassiveAd/MassiveAdClient3Objects.h"
namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// CTransactionHTTP::CTransactionHTTP @ 0x82BD8878
//
// Chains the CMassiveBaseObject base ("TransactionHTTP") and zeroes the whole
// per-request HTTP state. (The X360 installs the object's two vftables around the
// base ctor; that is compiler-emitted here by the virtual destructor.)
// ---------------------------------------------------------------------------
CTransactionHTTP::CTransactionHTTP()
    : CTransaction()
    , CMassiveBaseObject("TransactionHTTP")
    , m_pHTTPData(0)       // stw 0, 0x20
    , m_pHTTPDataReadWritePos(0)     // stw 0, 0x24
    , m_i32HTTPDataLength(0)         // stw 0, 0x28
    , m_i32HTTPDataBufferLength(0)     // stw 0, 0x2C
    , m_bHeadersComplete(0)  // stw 0, 0x30
    , m_bIsChunked(0)          // stw 0, 0x34
    , m_i32HTTPExpectedChunkLength(0)      // stw 0, 0x38
    , m_i32HTTPCurrentChunkLength(0)    // stw 0, 0x3C
    , m_i32HTTPExpectedContentLength(0)    // stw 0, 0x40
{
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::~CTransactionHTTP @ 0x82BD8900
//
// Frees the HTTP assembly buffer through the MassiveAd heap hook (when present),
// then chains the base dtor. (The vftable rewrites the X360 dtor performs are
// compiler-emitted by the virtual destructor.)
// ---------------------------------------------------------------------------
CTransactionHTTP::~CTransactionHTTP()
{
    if (m_pHTTPData)
        MassiveFree(m_pHTTPData);
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ProcessRequest @ 0x82BD8980
//
// Wraps the current request's wire block with the outgoing HTTP request, exactly
// once (gated on the request's "HTTP wrapped" flag). Builds the Host string from
// the resolved server host-name (falling back to the dotted address) plus the
// port, formats the header block, prepends it, then prepends the request URL and
// the GET/POST method.
// ---------------------------------------------------------------------------
int CTransactionHTTP::ProcessRequest()
{
    CRequestObject* lpRequest = m_pRequest;
    if (!lpRequest)
    {
        CLog::Log(1, GetBaseObjectName(), "Can not process null request.");
        return -900;
    }

    if (!lpRequest->IsHTTPWrapped())
    {
        CLog::Log(5, GetBaseObjectName(), "Processing Request(Wrapping with HTTP Headers)...");

        int lnContentLength = lpRequest->GetDataLength();

        // ARTIST 0x82BD89EC / 0x82BD89F8: each buffer is cleared by a zero first byte and a memset of
        // the rest (the aggregate initialiser's expansion), not by a memset of the whole array.
        char lacHost[128] = { 0 };
        char lacHeaders[512] = { 0 };

        const char* lpcHostName =
            CNetworkManager::GetServerHostName(lpRequest->GetServerIndex());
        std::sprintf(lacHost, "%s", lpcHostName);
        if (!strlen(lacHost))
        {
            unsigned int u32Address = CNetworkManager::GetServerAddressU32(m_pRequest->GetServerIndex());
            MassiveInet_ntop(2, &u32Address, lacHost, 16);
        }

        unsigned short lnPort =
            CNetworkManager::GetServerPortU16(m_pRequest->GetServerIndex());
        std::sprintf(lacHost, "%s:%d", lacHost, lnPort);

        int lnWritten = _snprintf(lacHeaders, 0x200,
                      " HTTP/1.1\r\n"
                      "Host:%s\r\n"
                      "Content-Length:%d\r\n"
                      "Content-Type:application/massive\r\n"
                      "User-Agent:%s%s\r\n"
                      "\r\n",
                      lacHost, lnContentLength,
                      "Adclient Massive Inc./", "3.3.0.22");
        if (lnWritten < 0)
        {
            CLog::Log(1, GetBaseObjectName(), "HTTP Header Buffer too small");
        }

        m_pRequest->PrependToRequestBuffer(lacHeaders, strlen(lacHeaders));
        CLog::Log(5, GetBaseObjectName(), "HTTP Request Headers:%s", lacHeaders);

        const char* lpcURL = m_pRequest->GetRequestURL();
        m_pRequest->PrependToRequestBuffer(lpcURL, strlen(lpcURL));
        CLog::Log(4, GetBaseObjectName(), "HTTP Request URL:%s", lpcURL);

        if (m_pRequest->GetServerType() == 84)  // 'T' -> GET
        {
            m_pRequest->PrependToRequestBuffer("GET ", 4);
            CLog::Log(5, GetBaseObjectName(), "HTTP Method: GET");
        }
        else
        {
            m_pRequest->PrependToRequestBuffer("POST ", 5);
            CLog::Log(5, GetBaseObjectName(), "HTTP Method: POST");
        }

        m_pRequest->SetHTTPWrapped(1);
        CLog::Log(5, GetBaseObjectName(), "Done Processing Request(Wrapping with HTTP Headers)");
    }

    return 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::SetRequest @ 0x82BD9130
// ---------------------------------------------------------------------------
int CTransactionHTTP::SetRequest(CRequestObject* pRequest)
{
    if (!pRequest)
    {
        m_pRequest = 0;
        CLog::Log(1, GetBaseObjectName(), "Can not set null request");
        return -900;
    }

    if (pRequest != m_pRequest)
    {
        if (!m_pHTTPData || !m_i32HTTPDataBufferLength)
            AllocateHTTPDataBuffer(1024);
        m_pRequest = pRequest;
        Reset();
    }
    return 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ProcessResponse @ 0x82BD9430
//
// Drives one received chunk of the response. A null/zero final call finalises the
// request (content-length verification -> Complete or Error); otherwise the data
// is routed to the header collector or the chunked/unchunked body forwarders.
// ---------------------------------------------------------------------------
int CTransactionHTTP::ProcessResponse(char* pData, int nLength)
{
    CRequestObject* lpRequest = m_pRequest;
    if (!lpRequest)
    {
        CLog::Log(1, GetBaseObjectName(), "Can not process response for null request object.");
        Reset();
        return 1;
    }

    if (lpRequest->GetStatus() != 0x300)
    {
        CLog::Log(1, GetBaseObjectName(), "Trying to process response, but request is not in the proper state.");
        Reset();
        return 1;
    }

    if (!nLength || !pData)
    {
        int lnExpected = m_i32HTTPExpectedContentLength;
        m_bTransactionComplete = 1;
        int lnActual = lpRequest->GetDataLength();
        if (lnActual == lnExpected)
        {
            lpRequest->Complete();
        }
        else
        {
            CLog::Log(1, GetBaseObjectName(),
                       "Expected Content Length(%d) does not match Actual Content Length(%d)",
                       lnExpected, lnActual);
            m_pRequest->Error(6);
        }
        Reset();
        m_pRequest = 0;
        return 1;
    }

    if (!m_bHeadersComplete)
        return ForwardToHTTPData(pData, nLength);
    if (m_bIsChunked)
        return ForwardChunkedToRequest(pData, nLength);
    return ForwardUnChunkedToRequest(pData, nLength);
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ParseHeaders @ 0x82BD8BC0
//
// Tokenises the captured header block by CRLF. The first token is the status
// line ("HTTP/1.1 <code> <reason>"); the remaining tokens are headers, from which
// Content-Length and Transfer-Encoding: chunked are extracted.
// ---------------------------------------------------------------------------
int CTransactionHTTP::ParseHeaders()
{
    if (!m_bHeadersComplete || !m_pHTTPData)
    {
        CLog::Log(1, GetBaseObjectName(), "Can't parse headers if they haven't been fully captured");
        return 0;
    }

    char* lpStatusLine = strtok(m_pHTTPData, "\r\n");
    if (!lpStatusLine)
    {
        CLog::Log(2, GetBaseObjectName(), "Can not read response header");
        return 0;
    }

    int  lnResponseCode = 0;
    // ARTIST 0x82BD8C14..0x82BD8C24: a zero first byte and a memset of the other 255 (the aggregate
    // initialiser), over a 256-byte buffer (frame 0x1b0).
    char lacResponseString[256] = { 0 };
    sscanf(lpStatusLine, "%*s %d %256[ a-zA-Z0-9]", &lnResponseCode, lacResponseString);

    if (lnResponseCode == 200)
    {
        CLog::Log(5, GetBaseObjectName(), "HTTP %d %s", 200, lacResponseString);
        m_bTransactionComplete = 1;
        for (char* lpHeader = strtok(0, "\r\n"); lpHeader; lpHeader = strtok(0, "\r\n"))
        {
            CLog::Log(5, GetBaseObjectName(), "HTTP HEADER %s", lpHeader);
            if (strstr(lpHeader, "Content-Length:"))
                sscanf(lpHeader, "%*s %d", &m_i32HTTPExpectedContentLength);
            if (strstr(lpHeader, "Transfer-Encoding: chunked"))
            {
                m_bIsChunked = 1;
                CLog::Log(4, GetBaseObjectName(), "Response is chunked.", lpHeader);
            }
        }
        return 1;
    }

    // ARTIST 0x82BD8D2C / 0x82BD8D88: two separate range tests (400..499, then 500..599), each
    // entered from the other's failure.
    if (lnResponseCode >= 400 && lnResponseCode < 500)
    {
        CLog::Log(2, GetBaseObjectName(), "Client Error HTTP %d %s", lnResponseCode, lacResponseString);
        m_bTransactionComplete = 1;
        for (char* lpHeader = strtok(0, "\r\n"); lpHeader; lpHeader = strtok(0, "\r\n"))
            CLog::Log(2, GetBaseObjectName(), lpHeader);
        return 0;
    }

    if (lnResponseCode >= 500 && lnResponseCode < 600)
    {
        CLog::Log(2, GetBaseObjectName(), "Server Error HTTP %d %s", lnResponseCode, lacResponseString);
        m_bTransactionComplete = 1;
        for (char* lpHeader = strtok(0, "\r\n"); lpHeader; lpHeader = strtok(0, "\r\n"))
            CLog::Log(2, GetBaseObjectName(), lpHeader);
        return 0;
    }

    CLog::Log(5, GetBaseObjectName(), "Unknown HTTP Status %d %s", lnResponseCode, lacResponseString);
    m_bTransactionComplete = 1;
    return 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::Reset
// ---------------------------------------------------------------------------
void CTransactionHTTP::Reset()
{
    m_bHeadersComplete = 0;
    m_bTransactionComplete = 0;
    std::memset(m_pHTTPData, 0, m_i32HTTPDataBufferLength);
    m_i32HTTPDataLength = 0;
    m_bIsChunked = 0;
    m_i32HTTPExpectedChunkLength = 0;
    m_i32HTTPCurrentChunkLength = 0;
    m_pHTTPDataReadWritePos = m_pHTTPData;
    m_i32HTTPExpectedContentLength = 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ForwardChunkedToRequest @ 0x82BD8E90
//
// Streams a chunked-transfer body: each chunk is preceded by a hex length line;
// the payload is appended to the request, and the terminating zero-length chunk
// completes the request.
// ---------------------------------------------------------------------------
int CTransactionHTTP::ForwardChunkedToRequest(char* pData, int nLength)
{
    const char* lpData = pData;
    int lnOffset = 0;

    if (nLength > 0)
    {
        do
        {
            int lnChunkLen = m_i32HTTPExpectedChunkLength;
            if (lnChunkLen == 0 || m_i32HTTPCurrentChunkLength == lnChunkLen)
            {
                // Start of a new chunk: read its hex length line.
                if (sscanf(lpData + lnOffset, "%x\r\n", &m_i32HTTPExpectedChunkLength) == -1)
                {
                    CLog::Log(1, GetBaseObjectName(), "Could not get chunk length.");
                    break;
                }

                // Skip past the end of the chunk-size line (up to and over the LF).
                for (int lcByte = lpData[lnOffset];
                     lcByte != 10 && lnOffset < nLength;
                     lcByte = lpData[lnOffset])
                    ++lnOffset;
                if (++lnOffset > nLength)
                {
                    CLog::Log(1, GetBaseObjectName(), "Buffer overrun while processing chunked data");
                    break;
                }

                int lnThisChunk = m_i32HTTPExpectedChunkLength;
                m_i32HTTPCurrentChunkLength = 0;
                m_i32HTTPExpectedContentLength += lnThisChunk;
                if (lnThisChunk == 0)
                {
                    // The terminating zero-length chunk: the response is complete.
                    m_pRequest->Complete();
                    Reset();
                    m_pRequest = 0;
                    return 1;
                }
            }
            else
            {
                // Continue the current chunk: append as much as is available.
                int lnAvailable = lnChunkLen - m_i32HTTPCurrentChunkLength;
                if (lnAvailable > nLength - lnOffset)
                    lnAvailable = nLength - lnOffset;

                m_pRequest->AppendToRequestBuffer(lpData + lnOffset, lnAvailable);
                lnOffset += lnAvailable;

                int lnReceived = m_i32HTTPCurrentChunkLength + lnAvailable;
                bool lbChunkDone = (lnReceived == m_i32HTTPExpectedChunkLength);
                m_i32HTTPCurrentChunkLength = lnReceived;
                if (lbChunkDone)
                {
                    // Step over the chunk's trailing CRLF.
                    lnOffset += 2;
                    if (lnOffset > nLength)
                    {
                        CLog::Log(1, GetBaseObjectName(), "Buffer overrun while processing chunked data");
                        break;
                    }
                }
            }
        }
        while (lnOffset < nLength);
    }

    return 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ForwardUnChunkedToRequest @ 0x82BD8FE0
// ---------------------------------------------------------------------------
int CTransactionHTTP::ForwardUnChunkedToRequest(char* pData, int nLength)
{
    m_pRequest->AppendToRequestBuffer(pData, nLength);
    if (m_pRequest->GetDataLength() == m_i32HTTPExpectedContentLength)
    {
        m_pRequest->Complete();
        Reset();
        m_pRequest = 0;
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ForwardToHTTPData @ 0x82BD9288
//
// Accumulates received bytes into the HTTP assembly buffer until the end-of-header
// CRLFCRLF is seen, parses the headers, then streams the body to the chunked or
// unchunked forwarder.
// ---------------------------------------------------------------------------
int CTransactionHTTP::ForwardToHTTPData(char* pData, int nLength)
{
    int lnResult = 0;

    if (!pData
        || nLength < 0
        || ((m_i32HTTPDataLength + nLength > m_i32HTTPDataBufferLength)
            && ReallocateHTTPDataBuff(m_i32HTTPDataLength + nLength) != 0)
        || m_pHTTPDataReadWritePos == 0)
    {
        return 1;
    }

    memcpy(m_pHTTPDataReadWritePos, pData, nLength);
    m_pHTTPDataReadWritePos += nLength;
    m_i32HTTPDataLength += nLength;
    if (m_i32HTTPDataLength <= 0)
        return lnResult;

    // Scan for the "\r\n\r\n" header terminator (ARTIST 0x82BD9310..0x82BD9398: one compare chain over
    // the four states, each arm setting the next state or 0, the index and length re-read per pass).
    unsigned int lnState = 0;
    int          lnIndex;
    for (lnIndex = 0; lnIndex < m_i32HTTPDataLength; ++lnIndex)
    {
        if (lnState == 0)
        {
            if (m_pHTTPData[lnIndex] == 13)
                lnState = 1;
            else
                lnState = 0;
        }
        else if (lnState == 1)
        {
            if (m_pHTTPData[lnIndex] == 10)
                lnState = 2;
            else
                lnState = 0;
        }
        else if (lnState == 2)
        {
            if (m_pHTTPData[lnIndex] == 13)
                lnState = 3;
            else
                lnState = 0;
        }
        else if (lnState == 3)
        {
            if (m_pHTTPData[lnIndex] == 10)
                break;
            lnState = 0;
        }
    }

    if (lnIndex >= m_i32HTTPDataLength)
        return lnResult;

    int lnHeaderEnd  = lnIndex + 1;
    int lnBodyLength = m_i32HTTPDataLength - lnHeaderEnd;
    m_i32HTTPDataLength = lnHeaderEnd;
    m_bHeadersComplete = 1;
    if (lnHeaderEnd > 0)
        m_pHTTPData[lnHeaderEnd - 1] = 0;

    if (!ParseHeaders())
    {
        m_pRequest->Error(6);
        Reset();
        m_pRequest = 0;
        return 1;
    }

    char* lpBody = m_pHTTPData + lnHeaderEnd;
    if (m_bIsChunked)
        lnResult = ForwardChunkedToRequest(lpBody, lnBodyLength);
    else
        lnResult = ForwardUnChunkedToRequest(lpBody, lnBodyLength);
    return lnResult;
}

// ---------------------------------------------------------------------------
// CTransactionHTTP::ReallocateHTTPDataBuff @ 0x82BD91D0
// ---------------------------------------------------------------------------
int CTransactionHTTP::ReallocateHTTPDataBuff(int nNewSize)
{
    if (m_pHTTPData && m_i32HTTPDataBufferLength)
    {
        char* lpBuffer = static_cast<char*>(MassiveMalloc(nNewSize));
        if (lpBuffer)
        {
            memcpy(lpBuffer, m_pHTTPData, m_i32HTTPDataLength);
            MassiveFree(m_pHTTPData);
            m_pHTTPData = lpBuffer;
            m_i32HTTPDataBufferLength = nNewSize;
            m_pHTTPDataReadWritePos = lpBuffer + m_i32HTTPDataLength;
            return 0;
        }

        CLog::Log(1, GetBaseObjectName(), "ALLOCATION Failed, could not reallocate HTTP buffer.");
        return -99;
    }

    return AllocateHTTPDataBuffer(nNewSize);
}


// ---------------------------------------------------------------------------
// CTransactionHTTP::AllocateHTTPDataBuffer @ 0x82BD9048
// ---------------------------------------------------------------------------
int CTransactionHTTP::AllocateHTTPDataBuffer(int nSize)
{
    m_pHTTPData = static_cast<char*>(MassiveMalloc(nSize));

    if (m_pHTTPData)
    {
        m_i32HTTPDataLength = 0;
        m_i32HTTPDataBufferLength = nSize;
        m_pHTTPDataReadWritePos = m_pHTTPData;
        return 0;
    }

    m_pHTTPDataReadWritePos = m_pHTTPData;
    m_i32HTTPDataLength = 0;
    m_i32HTTPDataBufferLength = 0;
    CLog::Log(1, GetBaseObjectName(), "ALLOCATION Failed, could not allocate HTTP buffer.");
    return -99;
}

} // namespace MassiveAdClient3
