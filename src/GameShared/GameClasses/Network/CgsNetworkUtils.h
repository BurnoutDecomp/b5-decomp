#pragma once

// ===================================================================================
// CgsNetwork network utilities -- owning header
//   b5-decomp/src/GameShared/GameClasses/Network/CgsNetworkUtils.h
//
// Free helpers in the CgsNetwork namespace for IP-address string<->int conversion,
// username comparison, and CgsID encode/decode. SHAPE from the DecFIGS DWARF
//   (references/DecFIGS/dwarfdump/.../CgsNetworkUtils.h):
//       const char KC_CGS_ID_REPLACE_CHAR = 63;
//       int32_t IPAddressStringToInt(const char*);
//       void    IPAddressIntToString(char*, int32_t);
//       int32_t UsernameCompare(const char*, const char*);
//       void    NetworkEncodeUncompressedCgsID(char*);
//       void    NetworkDecodeUncompressedCgsID(char*);
//
// Ledger func for this TU:
//   IPAddressIntToString @ 0x8286EFF8 -- bodied in CgsNetworkUtils.cpp.
//
// The remaining helpers are declared here (their bodies live in their own TUs or call
// into the DirtySDK lobby API) so the rest of the network code can call them by name.
// ===================================================================================

#include "types.hpp"
#include "lobbyname.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT_AT (IPAddressIntToString)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"  // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsID.h"           // KI_CGSID_STRING_LEN (NetworkEncodeUncompressedCgsID)

namespace CgsNetwork
{
    // DWARF CgsNetworkUtils.h:37 -- the byte a CgsID encode substitutes for an
    // out-of-range character ('?').
    const char KC_CGS_ID_REPLACE_CHAR = 63;

    // A dotted-quad IP string ("255.255.255.255\0") needs 16 bytes.
    const s32 KI_IPADDRESS_STRING_LENGTH = 16;

    // Parse a dotted-quad "a.b.c.d" into a packed big-endian 32-bit address
    // (a<<24 | b<<16 | c<<8 | d).
    s32  IPAddressStringToInt(const char* lpacIPAddress);

    // Format a packed 32-bit address back into "a.b.c.d" in lacIPAddress (16 bytes).
    // Header-inline, as DWARF homes it (CgsNetworkUtils.h:125, local laiIPAddress at :127);
    // ARTIST keeps one out-of-line copy at 0x8286EFF8. The four bytes are signed shifts and
    // masks (ARTIST 0x8286F004: srawi / srwi / clrlwi), each asserted to be 0..255 at header
    // lines 150-157.
    inline void IPAddressIntToString(char* lacIPAddress, s32 liIPAddress)
    {
        s32 laiIPAddress[4];

        laiIPAddress[0] = static_cast<u32>(liIPAddress) >> 24;
        laiIPAddress[1] = (liIPAddress >> 16) & 0xFF;
        laiIPAddress[2] = (liIPAddress >>  8) & 0xFF;
        laiIPAddress[3] =  liIPAddress        & 0xFF;

        CGS_ASSERT_AT(laiIPAddress[0] >= 0,   "laiIPAddress[0] >= 0",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 150);
        CGS_ASSERT_AT(laiIPAddress[0] <= 255, "laiIPAddress[0] <= 255",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 151);
        CGS_ASSERT_AT(laiIPAddress[1] >= 0,   "laiIPAddress[1] >= 0",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 152);
        CGS_ASSERT_AT(laiIPAddress[1] <= 255, "laiIPAddress[1] <= 255",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 153);
        CGS_ASSERT_AT(laiIPAddress[2] >= 0,   "laiIPAddress[2] >= 0",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 154);
        CGS_ASSERT_AT(laiIPAddress[2] <= 255, "laiIPAddress[2] <= 255",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 155);
        CGS_ASSERT_AT(laiIPAddress[3] >= 0,   "laiIPAddress[3] >= 0",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 156);
        CGS_ASSERT_AT(laiIPAddress[3] <= 255, "laiIPAddress[3] <= 255",
                      "..\\..\\..\\GameShared\\GameClasses\\Network/CgsNetworkUtils.h", 157);

        CgsCore::SPrintf(lacIPAddress, KI_IPADDRESS_STRING_LENGTH, "%d.%d.%d.%d",
                         laiIPAddress[0], laiIPAddress[1], laiIPAddress[2], laiIPAddress[3]);
    }

    // DecFIGS declares UsernameCompare at the call site. ARTIST 0x8255ACF0
    // inlines the forwarding helper and calls the DirtySDK comparator directly.
    inline s32 UsernameCompare(const char* lpacName1, const char* lpacName2)
    {
        return ::LobbyNameCmp(lpacName1, lpacName2);
    }

    // DWARF CgsNetworkUtils.h:177: header-inline (no ARTIST or PS3 body; ARTIST's inline copy sits
    // right after CgsIDUnCompress in ServerInterfaceCustomCommands::SetRoadRulesForLocalPlayer
    // 0x8258F5B8: a 13-step loop turning each ' ' into KC_CGS_ID_REPLACE_CHAR). DWARF's
    // SetRoadRulesForLocalPlayer lists it as a callee and declares no loop counter of its own; the
    // helper's own counter is liChar (DWARF CgsNetworkUtils.h:179). SetFreeBurnCarID (0x82541CF0) calls
    // it right after CgsIDUnCompress as well.
    inline void NetworkEncodeUncompressedCgsID(char* lpacCgsID)
    {
        for (s32 liChar = 0; liChar < KI_CGSID_STRING_LEN; ++liChar)
        {
            if (lpacCgsID[liChar] == ' ')
            {
                lpacCgsID[liChar] = KC_CGS_ID_REPLACE_CHAR;
            }
        }
    }

    // In-place decompression of an uncompressed CgsID string (DWARF :199). Body not recovered.
    void NetworkDecodeUncompressedCgsID(char* lpacCgsID);
}
