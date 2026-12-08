#pragma once

// ===========================================================================
// MassiveAdClient3::CTransactionHTTP -- the MassiveAd client's HTTP transaction
// object (vendor middleware). Reconstructed from the X360 ARTIST.XEX (no reference /
// DecFIGS) as the type CNetworkManager owns by pointer at manager+0x78.
//
// The transaction bodies are their own ledger TU(s); this header is the owning
// home so the CNetworkManager TU can hold it by pointer and drive it BY NAME.
// It is polymorphic; CNetworkManager drives it through its three interface
// virtuals (SetRequest on a freshly popped request, ProcessRequest before the
// block is sent, ProcessResponse with each received chunk) and destroys it.
//
// Layout: on the X360 CNetworkManager::~CNetworkManager deletes the transaction through
// a polymorphic subobject at transaction+0x0C (it forms `transaction+0x0C` and calls that
// vtable's slot-0 scalar deleting destructor), and the export holds a `vector deleting
// destructor`adjustor{12}' thunk (0x82BD90D8): CTransactionHTTP derives from the interface
// CTransaction (vtable at +0x00, 12 bytes) and from CMassiveBaseObject at +0x0C. The
// XDK's own MassiveAd client library (xmassiveadclient.lib, CodeView of
// transactionhttp.obj) declares the same shape: class size 68, bases CTransaction at
// +0x00 and CMassiveBaseObject at +0x0C, the protected members m_pRequest (+0x04) and
// m_bTransactionComplete (+0x08) in CTransaction, and the private HTTP state from +0x20.
// The library is a different build of the client than ARTIST's, so only the layout, names
// and signatures are taken from it, each one checked against ARTIST's offsets. The whole
// object is a MassiveMalloc(68) block.
//
// Per the naming convention the vendor SDK identifiers (the MassiveAdClient3
// namespace and the CTransactionHTTP class name) are PRESERVED VERBATIM --
// external middleware API, not project-owned code.
// ===========================================================================

#include "SDKs/Packages/MassiveAd/MassiveAdClient3.h"

namespace MassiveAdClient3
{

class CRequestObject;

// The transaction interface: the request in flight and a completion flag, three pure virtuals
// (xmassiveadclient.lib CodeView: CTransaction, size 12, the vtable pointer at +0x00).
class CTransaction
{
public:
    // ARTIST holds no out-of-line CTransaction constructor or destructor (the universe has no
    // function of either name): CTransactionHTTP's own copies carry the stores, so they are inline.
    CTransaction() : m_pRequest(0), m_bTransactionComplete(0) {}
    ~CTransaction() {}

    int IsComplete() { return m_bTransactionComplete; }

    virtual int SetRequest(CRequestObject* pRequest) = 0;
    virtual int ProcessRequest() = 0;
    virtual int ProcessResponse(char* pData, int nLength) = 0;

protected:
    CRequestObject* m_pRequest;            // +0x04
    int             m_bTransactionComplete; // +0x08
};

class CTransactionHTTP : public CTransaction, public CMassiveBaseObject
{
public:
    // Constructs the transaction (the CNetworkManager Initialize path bl's this on
    // a fresh MassiveMalloc(68) block). @ 0x82BD8878. Body in the CTransactionHTTP TU.
    CTransactionHTTP();

    // Destroys the transaction. Virtual so `delete` on a CTransactionHTTP* routes
    // teardown through CMassiveBaseObject::operator delete (the X360 heap hook) --
    // see the layout FLAG above. @ 0x82BD8900. Body in the CTransactionHTTP TU.
    virtual ~CTransactionHTTP();

    // @ 0x82BD9130. Binds pRequest as the in-flight request: on a fresh request it
    // (lazily) allocates the 1 KiB HTTP assembly buffer and Reset()s. A null
    // request clears mpRequest, logs, and returns -900; an unchanged request is a
    // no-op. Returns 0 on success.
    virtual int SetRequest(CRequestObject* pRequest);

    // @ 0x82BD8980. Wraps the current request's wire block with the outgoing HTTP
    // request (request line + Host/Content-Length/Content-Type/User-Agent headers),
    // prepending the URL and the GET/POST method, exactly once per request. Returns
    // 0, or -900 when there is no request.
    virtual int ProcessRequest();

    // @ 0x82BD9430. Consumes nLength bytes of received response data (pData). A
    // null/zero final call finalises the request (content-length check -> Complete
    // or Error); otherwise the data is routed to the header collector or the
    // chunked/unchunked body forwarders. Returns non-zero once the response is fully
    // processed.
    virtual int ProcessResponse(char* pData, int nLength);

    // @ 0x82BD9288. Appends received bytes to the HTTP assembly buffer, detects the
    // end-of-headers CRLFCRLF, parses the headers, then forwards the body to the
    // chunked/unchunked path. Returns the forwarder's result (1 when the response
    // completed), or 1 on a rejected/failed input.
    int ForwardToHTTPData(char* pData, int nLength);

    // @ 0x82BD8E90. Forwards a chunked-transfer body: parses each hex chunk-size
    // line, appends the chunk payload to the request, and completes the request on
    // the terminating zero-length chunk. Returns 1 when the response completed,
    // else 0.
    int ForwardChunkedToRequest(char* pData, int nLength);

    // @ 0x82BD8FE0. Forwards an unchunked body: appends the bytes to the request
    // and, once the accumulated length reaches the expected content length,
    // completes the request. Returns 1 when the response completed, else 0.
    int ForwardUnChunkedToRequest(char* pData, int nLength);

    // @ 0x82BD8BC0. Parses the captured HTTP response header block: reads the status
    // line, logs each header, and picks out Content-Length and Transfer-Encoding:
    // chunked. Returns 1 on a 200 response, 0 otherwise (or on a malformed header).
    int ParseHeaders();

    // @ 0x82BD9048. Allocates the HTTP assembly buffer (nSize bytes). Returns 0 on
    // success, -99 on allocation failure.
    int AllocateHTTPDataBuffer(int nSize);

    // @ 0x82BD91D0. Grows the HTTP assembly buffer to nNewSize (copying the live
    // bytes and freeing the old block); falls back to AllocateHTTPDataBuffer when no
    // buffer exists yet. Returns 0 on success, -99 on failure.
    int ReallocateHTTPDataBuff(int nNewSize);

    // Clears the per-request HTTP state: header/status/chunk flags and counters,
    // and empties the assembly buffer (zero-filled, write cursor back at its start).
    void Reset();

private:
    // Per-request HTTP transaction state, from +0x20 (the library's member names).
    char* m_pHTTPData;                    // +0x20  HTTP response assembly buffer (or 0)
    char* m_pHTTPDataReadWritePos;        // +0x24  write cursor (= m_pHTTPData + used)
    int   m_i32HTTPDataLength;            // +0x28  bytes currently in the buffer
    int   m_i32HTTPDataBufferLength;      // +0x2C  allocated buffer capacity
    int   m_bHeadersComplete;             // +0x30  full header block captured
    int   m_bIsChunked;                   // +0x34  Transfer-Encoding: chunked
    int   m_i32HTTPExpectedChunkLength;   // +0x38  current chunk length
    int   m_i32HTTPCurrentChunkLength;    // +0x3C  bytes received in the current chunk
    int   m_i32HTTPExpectedContentLength; // +0x40  expected content length (accumulated)
};

} // namespace MassiveAdClient3
