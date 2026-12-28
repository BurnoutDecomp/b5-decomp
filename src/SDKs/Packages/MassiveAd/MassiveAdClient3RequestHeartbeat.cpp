#include "SDKs/Packages/MassiveAd/MassiveAdClient3RequestHeartbeat.h"

// ===========================================================================
// MassiveAdClient3::CRequestHeartbeat -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (no reference / DecFIGS).
//
// The wire tags are reproduced verbatim from the `li r4, <tag>` immediates in
// the disassembly, in asm order, and every scalar write here carries bPrepend=1
// (r5 = 1) -- the heartbeat block prepends its session/player fields onto the
// front of the request buffer. The vftable install the X360 ctor / vector
// deleting destructor perform (off_82186AD4) is modelled by the class virtuals,
// so no vftable store is written by hand.
//
// Parse @ 0x82BD86B8 was long parked on two collaborators; both are resolved
// in the committed tree, so its body now lives below:
//   - CRequestObject::ReadRemoveSignature @ 0x82BD02D0 is declared in the base
//     header and DEFINED in MassiveAdClient3Request.cpp (headless-dumped body).
//   - The `bl STUB` inside the signature branch targets 0x82AD5078, whose
//     entire body is a single `blr` shared by ~150 callers across unrelated
//     subsystems -- an ICF-folded debug/trace hook compiled out of retail. An
//     attested no-op, documented at the call site rather than modelled.
// ===========================================================================

namespace MassiveAdClient3
{

// ---------------------------------------------------------------------------
// CRequestHeartbeat::CRequestHeartbeat @ 0x82BD8608
//
//   li r4, 0x85=133 ; addi r5, "RequestHeartbeat"
//   bl CRequestObject::CRequestObject(this, 133, "RequestHeartbeat")
//   stw off_82186AD4, 0(this)             -> install vftable (modelled by vtable)
// ---------------------------------------------------------------------------
CRequestHeartbeat::CRequestHeartbeat()
    : CRequestObject(133, "RequestHeartbeat")
{
}

// ---------------------------------------------------------------------------
// CRequestHeartbeat::~CRequestHeartbeat @ 0x82BD8660
//                                        (vector deleting destructor)
//
// No own teardown -- the X360 vector deleting destructor rewrites the vftable,
// chains ~CRequestObject, and conditionally frees through the base operator
// delete. Modelled by the empty virtual destructor.
// ---------------------------------------------------------------------------
CRequestHeartbeat::~CRequestHeartbeat()
{
}

// ---------------------------------------------------------------------------
// CRequestHeartbeat::GetRequestURL @ 0x82BD8650
//
//   lis r11, off_82F91D10@ha ; lwz r3, off_82F91D10@l(r11)  # "/impsrv/4/heartbeat"
//   blr
//
// ---------------------------------------------------------------------------
char* CRequestHeartbeat::m_szRequestURL = "/impsrv/4/heartbeat"; // ARTIST 0x82F91D10

char* CRequestHeartbeat::GetRequestURL()
{
    return m_szRequestURL;
}

// ---------------------------------------------------------------------------
// CRequestHeartbeat::Parse @ 0x82BD86B8
//
// Response walker, the same shape as the committed sibling
// CRequestImpressionUpdate::Parse @ 0x82BD9DA8 (MassiveAdClient3Request_wL_01
// .cpp) with the heartbeat response-type byte 215: verify protocol version,
// expect response type 215 (0xD7), read the remaining-byte total, then walk the
// response fields. The one signature field (wire tag 30) is pulled back OUT of
// the buffer by ReadRemoveSignature so the closing HMAC check digests the
// payload without it; every other field must SkipField cleanly. Success
// requires exactly one signature block AND a matching HMAC.
//
// Register map (measured, 0x82BD86B8..0x82BD8790):
//   r31 = this, r28 = signature-block counter (u8: `clrlwi r11, r28, 24`),
//   r29 = post-header cursor snapshot (`lwz r29, 0x20(r31)` after ReadU32),
//   r30 = remaining-byte total from ReadU32,
//   r11 = consumed = mnPosition - r29, recomputed at the BOTTOM of every
//         iteration (`lwz r11, 0x20(r31) ; subf r11, r29, r11`, loc_82BD8760)
//         and compared UNSIGNED against the total (`cmplw cr6, r11, r30 ; blt`).
// All the integer literals below are WIRE protocol values (field tags / a
// response-type byte / a serialised field size), not console offsets or
// strides; both members are reached BY NAME through the protected base
// (mnPosition at X360 +0x20, mpSignature at X360 +0x30 -- offsets quoted only
// in comments).
// ---------------------------------------------------------------------------
int CRequestHeartbeat::Parse()
{
    unsigned char lnSignatureBlocks = 0;
    mnPosition = 0;

    if (!ReadRemoveVerifyProtocolVersion() ||
        static_cast<unsigned char>(ReadU8()) != 215)
    {
        return 0;
    }

    unsigned int lnRemaining = ReadU32();
    int lnBase = mnPosition;

    while (static_cast<unsigned int>(mnPosition - lnBase) < lnRemaining)
    {
        unsigned char lnTag = static_cast<unsigned char>(ReadU8());
        switch (lnTag)
        {
        case 30:
            ReadRemoveSignature();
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

    if (lnSignatureBlocks != 1)
        return 0;

    return VerifyHMACSignature() != 0;
}

// ---------------------------------------------------------------------------
// CRequestHeartbeat::WriteHeartbeatRequest @ 0x82BD8798
//
// All writes bPrepend=1:
//   WriteU32(m_u32MassiveSessionID);  WriteU8(43);
//   WriteU32(m_u32MassivePlayerID);   WriteU8(42);
//   FinishBaseBlock(214, 1, 1);
// ---------------------------------------------------------------------------
void CRequestHeartbeat::WriteHeartbeatRequest()
{
    WriteU32(GetMassiveSessionID(), 1); // dword_8327F2CC ; li r5, 1
    WriteU8(43, 1);                  // li r4, 0x2B    ; li r5, 1
    WriteU32(GetMassivePlayerID(), 1);  // dword_8327F2D0 ; li r5, 1
    WriteU8(42, 1);                  // li r4, 0x2A    ; li r5, 1
    FinishBaseBlock(214, 1, 1);       // li r4, 0xD6 ; li r5, 1 ; li r6, 1
}

// ---------------------------------------------------------------------------
// CRequestHeartbeat::CreateRequest @ 0x82BD8818
//
// Rejects a null builder (-1100). Otherwise chains the base CreateRequest(
// pBuilder, 256, 256), writes the block, marks the request ready to submit
// (SetStatus 2), and returns 0.
// ---------------------------------------------------------------------------
unsigned long CRequestHeartbeat::CreateRequest(CRequestBuilder* pBuilder)
{
    if (!pBuilder)
        return static_cast<unsigned long>(-1100); // li r3, -0x44C

    CRequestObject::CreateRequest(pBuilder, 256, 256);
    WriteHeartbeatRequest();
    SetStatus(2);
    return 0;
}

} // namespace MassiveAdClient3
