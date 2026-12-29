#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestExitZone.h"

#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestBuilder.h"

// ===========================================================================
// MassiveAdClient3::CRequestExitZone -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (no reference / DecFIGS).
//
// The wire tags are reproduced verbatim from the `li r4, <tag>` immediates in
// the disassembly, in asm order. The vftable install the X360 ctor / vector
// deleting destructor perform (off_82187850) is modelled by the class virtuals,
// so no vftable store is written by hand. The verbose-trace call sites the X360
// renders as Hex-Rays `STUB(5, mpcName, fmt, ...)` are the MassiveLog hook
// (r3 = level 5, r4 = the base name at +0x0C, r5 = format, then the args).
//
// Parse @ 0x82BDC700 was parked on the `STUB(this, mpSignature, 20)` callee;
// that blocker is now GROUNDED (identically to the sibling
// CRequestImpressionUpdate::Parse in MassiveAdClient3Request_wL_01.cpp): every
// `bl STUB` in this function -- the format-string log calls AND the
// (this, mpSignature, 0x14) digest call -- targets the ONE address 0x82AD5078,
// whose entire body is a single `blr` shared by ~150 call sites across
// unrelated subsystems: an ICF-folded empty debug/trace hook compiled out of
// the retail build. The format-string sites are modelled by the declared
// MassiveLog vendor hook; the digest-dump site (no format string, no name
// survives the fold) is documented at its call site rather than modelled.
// ReadRemoveSignature is meanwhile declared in the committed base header and
// defined in MassiveAdClient3Request.cpp.
// ===========================================================================

#include "SDKs/Packages/MassiveAd/MassiveAdClient3Objects.h"
namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// CRequestExitZone::CRequestExitZone @ 0x82BDC488
//
//   bl CRequestObject::CRequestObject(this, 0x43=67, "RequestExitZone")
//   stw off_82187850, 0(this)             -> install vftable (modelled by vtable)
// ---------------------------------------------------------------------------
CRequestExitZone::CRequestExitZone()
    : CRequestObject(67, "RequestExitZone")
{
}

// ---------------------------------------------------------------------------
// CRequestExitZone::~CRequestExitZone @ 0x82BDC4E0 (vector deleting destructor)
//
// No own teardown -- the X360 vector deleting destructor rewrites the vftable,
// chains ~CRequestObject, and conditionally frees through the base operator
// delete. Modelled by the empty virtual destructor.
// ---------------------------------------------------------------------------
CRequestExitZone::~CRequestExitZone()
{
}

// ---------------------------------------------------------------------------
// CRequestExitZone::WriteExitZoneRequest @ 0x82BDC538
//
// Block body (all appends, bPrepend = 0):
//   [71,string zoneName]
//   [42,u32 m_u32MassivePlayerID]
//   [43,u32 m_u32MassiveSessionID]
//   if (size && time && items):
//     [16,u32 size][17,u32 time][18,u16 items]
//   FinishBaseBlock(207, 1, 1);   return 1;
// ---------------------------------------------------------------------------
int CRequestExitZone::WriteExitZoneRequest(const char* pcZoneName, unsigned int nBandwidthTotalSize,
                                           unsigned int nBandwidthTotalTime,
                                           unsigned short sBandwidthTotalItems)
{
    CLog::Log(5, GetBaseObjectName(), "Writing Request...");

    WriteU8(71, 0);                  // li r4, 0x47
    WriteString(pcZoneName, 0);
    CLog::Log(5, GetBaseObjectName(), "Writing Zone Name: %s", pcZoneName);

    WriteU8(42, 0);                  // li r4, 0x2A
    WriteU32(GetMassivePlayerID(), 0);  // dword_8327F2D0
    CLog::Log(5, GetBaseObjectName(), "Writing Massive Player ID: %d", GetMassivePlayerID());

    WriteU8(43, 0);                  // li r4, 0x2B
    WriteU32(GetMassiveSessionID(), 0); // dword_8327F2CC
    CLog::Log(5, GetBaseObjectName(), "Writing Massive Session ID: %d", GetMassiveSessionID());

    if (nBandwidthTotalSize && nBandwidthTotalTime && sBandwidthTotalItems)
    {
        WriteU8(16, 0);              // li r4, 0x10
        WriteU32(nBandwidthTotalSize, 0);
        CLog::Log(5, GetBaseObjectName(), "Writing Bandwidth Total Size: %d", nBandwidthTotalSize);

        WriteU8(17, 0);              // li r4, 0x11
        WriteU32(nBandwidthTotalTime, 0);
        CLog::Log(5, GetBaseObjectName(), "Writing Bandwidth Total Time: %d", nBandwidthTotalTime);

        WriteU8(18, 0);              // li r4, 0x12
        WriteU16(sBandwidthTotalItems, 0);
        CLog::Log(5, GetBaseObjectName(), "Writing Bandwidth Total Items: %d", sBandwidthTotalItems);
    }

    FinishBaseBlock(207, 1, 1);      // li r4, 0xCF ; li r5, 1 ; li r6, 1
    return 1;
}

// ---------------------------------------------------------------------------
// CRequestExitZone::Parse @ 0x82BDC700
//
// Response walker: verify protocol version, expect response block ID 208, read
// the remaining-byte total, then walk the response fields. The one signature
// field (wire tag 30) is pulled back OUT of the buffer by ReadRemoveSignature
// so the closing HMAC check digests the payload without it; every other field
// must SkipField cleanly. Success requires exactly one signature block AND a
// matching HMAC. Unlike the sibling CRequestImpressionUpdate::Parse (same
// walker shape, block ID 212, no logging), this one traces every step through
// the MassiveLog hook (verbose level 5, error level 2).
//
// Register map (measured, 0x82BDC700..0x82BDC898):
//   r31 = this, r27 = signature-block counter (u8: `clrlwi r11, r27, 24`),
//   r30 = the block ID (`clrlwi r30, r11, 24` after ReadU8), then the
//         remaining-byte total from ReadU32,
//   r29 = post-header cursor snapshot (`lwz r29, 0x20(r31)` after ReadU32),
//   r28 = the hoisted "Reading HMAC Signature:" literal,
//   r11 = consumed = mnPosition - r29: `subf r11, r29, r29` (= 0) ahead of the
//         top-entry test, recomputed at the BOTTOM of every iteration
//         (`lwz r11, 0x20(r31) ; subf r11, r29, r11`) and compared UNSIGNED
//         against the total (`cmplw cr6, r11, r30 ; blt loc_82BDC7C4`).
// All the integer literals below are WIRE protocol values (field tags / a
// response-block ID / a serialised field size), not console offsets or strides
// -- nothing here is layout-dependent, and both members are reached BY NAME
// through the protected base (mnPosition at X360 +0x20, mpSignature at X360
// +0x30 -- offsets quoted only in comments).
// ---------------------------------------------------------------------------
int CRequestExitZone::Parse()
{
    unsigned char lnSignatureBlocks = 0;
    mnPosition = 0;
    CLog::Log(5, GetBaseObjectName(), "Reading ExitZone Response...");

    if (!ReadRemoveVerifyProtocolVersion())
        return 0;

    unsigned char lnBlockID = static_cast<unsigned char>(ReadU8());
    CLog::Log(5, GetBaseObjectName(), "Block ID: %d", lnBlockID);
    if (lnBlockID != 208)
    {
        CLog::Log(2, GetBaseObjectName(), "Block ID of %d is not correct. Assuming its an error block.",
                   lnBlockID);
        return 0;
    }

    unsigned int lnRemaining = ReadU32();
    CLog::Log(5, GetBaseObjectName(), "Block Length: %d", lnRemaining);
    int lnBase = mnPosition;

    while (static_cast<unsigned int>(mnPosition - lnBase) < lnRemaining)
    {
        unsigned char lnTag = static_cast<unsigned char>(ReadU8());
        switch (lnTag)
        {
        case 30:
            ReadRemoveSignature();
            CLog::Log(5, GetBaseObjectName(), "Reading HMAC Signature:");
            DumpByteArray(reinterpret_cast<signed char*>(mpSignature), 20);
            ++lnSignatureBlocks;
            lnRemaining -= 22;   // the length and the digest taken out of the buffer
            break;

        default:
            if (!SkipField(lnTag))
                return 0;
            break;
        }
    }

    if (lnSignatureBlocks == 1)
    {
        CLog::Log(5, GetBaseObjectName(), "Response contains all of the required fields.");
    }
    else
    {
        CLog::Log(2, GetBaseObjectName(), "Response does not contain all of the required fields.");
        return 0;
    }

    if (!VerifyHMACSignature())
        return 0;

    CLog::Log(5, GetBaseObjectName(), "Response successfully read and parsed.");
    return 1;
}

// ---------------------------------------------------------------------------
// CRequestExitZone::CreateRequest @ 0x82BDC8A0
//
// Rejects a null builder or a null zone name (-1100). Otherwise chains the base
// CreateRequest(pBuilder, 256, 256), writes the block, marks the request ready
// to submit (SetStatus 2), logs, and returns 0.
// ---------------------------------------------------------------------------
int CRequestExitZone::CreateRequest(CRequestBuilder* pBuilder, const char* pcZoneName,
                                    unsigned int nBandwidthTotalSize, unsigned int nBandwidthTotalTime,
                                    unsigned short sBandwidthTotalItems)
{
    if (!pBuilder || !pcZoneName)
        return -1100;                // li r3, -0x44C

    CRequestObject::CreateRequest(pBuilder, 256, 256); // li r5, 0x100 ; li r6, 0x100
    WriteExitZoneRequest(pcZoneName, nBandwidthTotalSize, nBandwidthTotalTime,
                         sBandwidthTotalItems);
    SetStatus(2);                    // li r4, 2
    CLog::Log(5, GetBaseObjectName(), "Created Request Zone=%s", pcZoneName);
    return 0;
}


// ---------------------------------------------------------------------------
// CRequestExitZone::GetRequestURL
// ---------------------------------------------------------------------------
char* CRequestExitZone::m_szRequestURL = "/adsrv/4/exitZone"; // ARTIST 0x82F91D6C

char* CRequestExitZone::GetRequestURL()
{
    return m_szRequestURL;
}

} // namespace MassiveAdClient3
