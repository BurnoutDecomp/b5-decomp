#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameSource/Network/Messages/BrnCrashingTrafficMessage.h"
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/types.h"
#include "rw/math/vpu/vector3_operation.h"
#include <xtl.h>     // XMemCpy (PrepareForSend, Retrieve 0x8257E268)
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Messages/BrnCrashingTrafficMessage.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::CrashingTrafficMessage::GetPackedMessageSize @ 0x8257A7C8
//   BrnNetwork::CrashingTrafficMessage::PackOrUnpack         @ 0x8257A650
//   BrnNetwork::CrashingTrafficMessage::PrepareForSend       @ 0x8257E180
//   BrnNetwork::CrashingTrafficMessage::Retrieve             @ 0x8257E220
// (GetName @ 0x827DE088 is inline in the header.)
//
// A CgsNetwork::Message subclass carrying up to KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE
// crashing-traffic records (vehicle id + affine transform). See the header for the layout.

namespace BrnNetwork
{
    // File-scope constants (DWARF BrnCrashingTrafficMessage.cpp:28-40).
    const s32 KI_CRASHING_TRAFFIC_MATRIX_ROLL_BITS  = 10;
    const s32 KI_CRASHING_TRAFFIC_MATRIX_PITCH_BITS = 11;
    const s32 KI_CRASHING_TRAFFIC_MATRIX_YAW_BITS   = 10;
    const s32 KI_CRASHING_TRAFFIC_POSITIONX_BITS    = 20;
    const s32 KI_CRASHING_TRAFFIC_POSITIONY_BITS    = 20;
    const s32 KI_CRASHING_TRAFFIC_POSITIONZ_BITS    = 20;

    const u16 KU16_CRASHING_TRAFFIC_MIN_VEHICLE_INDEX    = 0;
    const u16 KU16_CRASHING_TRAFFIC_MAX_VEHICLE_INDEX    = 1024;   // li r6,0x400
    const u16 KU16_CRASHING_TRAFFIC_MIN_FRAMES_SINCE_SRT = 0;
    const u16 KU16_CRASHING_TRAFFIC_MAX_FRAMES_SINCE_SRT = 65535;  // 0xFFFF

    static const s32 KI_CRASHING_TRAFFIC_MESSAGE_TYPE = 16;        // li r4,0x10 in PrepareForSend

    s32 CrashingTrafficMessage::GetPackedMessageSize()
    {
        // The X360 build sizes for the worst case: every record slot gets an identity affine
        // (rows {1,0,0,0}/{0,1,0,0}/{0,0,1,0}/{0,0,0,0}) + zero vehicle id, with the count
        // pinned to the array capacity, before deferring to the base packer.
        miCrashingTrafficDataCount = KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE;   // stw 24, +0x20

        for (s32 liIndex = 0; liIndex < miCrashingTrafficDataCount; ++liIndex)
        {
            maCrashingTrafficData[liIndex].mMatrix.SetIdentity();   // rows written via 4 vector stores
            maCrashingTrafficData[liIndex].mu16VehicleID = 0;       // sth 0, rec+0x00
        }

        return CgsNetwork::Message::GetPackedMessageSize();
    }

    CgsNetwork::PackOrUnpackResult CrashingTrafficMessage::PackOrUnpack()
    {
        // DWARF BrnCrashingTrafficMessage.cpp:160..164: the wire box is a pair of Vector3 locals built with
        // Vector3::Set (ARTIST 0x8257A680..0x8257A6D4: four stfs/stw per vector; -20000/-2000/-20000 and
        // 20000/2000/20000 from 0x82085680 / 0x820543C8 / 0x820468AC / 0x82004D08), and a single lxResult
        // that every field status is OR-ed into.
        rw::math::vpu::Vector3 lMinPosition;
        rw::math::vpu::Vector3 lMaxPosition;
        s32 liIndex;
        CgsNetwork::PackOrUnpackResult lxResult;

        // Base Message::PackOrUnpack() status seeds the accumulator (0 == KX_PACK_OR_UNPACK_SUCCESS);
        // ARTIST calls it at 0x8257A670, before the box is built.
        lxResult = CgsNetwork::Message::PackOrUnpack();

        lMinPosition.Set(-20000.0f, -2000.0f, -20000.0f);
        lMaxPosition.Set(20000.0f, 2000.0f, 20000.0f);

        lxResult |= CgsNetwork::Message::PackOrUnpack(&miCrashingTrafficDataCount,
                                                      KI_MIN_CRASHING_TRAFFIC_IN_MESSAGE,
                                                      KI_MAX_CRASHING_TRAFFIC_IN_MESSAGE);
        lxResult |= CgsNetwork::Message::PackOrUnpack(&mu16FramesSinceRoundStart,
                                                      KU16_CRASHING_TRAFFIC_MIN_FRAMES_SINCE_SRT,
                                                      KU16_CRASHING_TRAFFIC_MAX_FRAMES_SINCE_SRT);

        for (liIndex = 0; liIndex < miCrashingTrafficDataCount; ++liIndex)
        {
            // Clamp the translation row into the wire box: ARTIST stores after the vminfp and again after
            // the vmaxfp (0x8257A75C / 0x8257A764), so the two clamps are two statements.
            // The PS3 line table has GetW (:135) and SetW (:349) of the affine around the two.
            maCrashingTrafficData[liIndex].mMatrix.SetW(rw::math::vpu::Min(maCrashingTrafficData[liIndex].mMatrix.GetW(), lMaxPosition));
            maCrashingTrafficData[liIndex].mMatrix.SetW(rw::math::vpu::Max(maCrashingTrafficData[liIndex].mMatrix.GetW(), lMinPosition));

            // Quantised affine (roll 10 / pitch 11 / yaw 10 bits; position 20 bits/axis).
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maCrashingTrafficData[liIndex].mMatrix,
                                                       KI_CRASHING_TRAFFIC_MATRIX_ROLL_BITS,
                                                       KI_CRASHING_TRAFFIC_MATRIX_PITCH_BITS,
                                                       KI_CRASHING_TRAFFIC_MATRIX_YAW_BITS,
                                                       lMinPosition, lMaxPosition,
                                                       KI_CRASHING_TRAFFIC_POSITIONX_BITS,
                                                       KI_CRASHING_TRAFFIC_POSITIONY_BITS,
                                                       KI_CRASHING_TRAFFIC_POSITIONZ_BITS);

            // Vehicle id in [0, 1024].
            lxResult |= CgsNetwork::Message::PackOrUnpack(&maCrashingTrafficData[liIndex].mu16VehicleID,
                                                          KU16_CRASHING_TRAFFIC_MIN_VEHICLE_INDEX,
                                                          KU16_CRASHING_TRAFFIC_MAX_VEHICLE_INDEX);
        }

        return lxResult;
    }

    void CrashingTrafficMessage::PrepareForSend(u16 lu16Frame, u16 lu16FramesSinceRoundStart,
                                                s32 liCount, CrashingTrafficData* lpData)
    {
        // Only stamp an unclaimed slot (the send pump re-queues by clearing VALID first).
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            return;
        }

        // Whole fixed-capacity record array copied in (X360 XMemCpy of 24 * 80 = 1920 bytes).
        XMemCpy(maCrashingTrafficData, lpData, sizeof(maCrashingTrafficData));   // +0x30, 1920
        miCrashingTrafficDataCount = liCount;                                   // stw +0x20
        mu16FramesSinceRoundStart  = lu16FramesSinceRoundStart;                 // sth +0x24

        // Stamp the message type (16) + send frame + mark valid through the base.
        CgsNetwork::Message::PrepareForSend(KI_CRASHING_TRAFFIC_MESSAGE_TYPE, lu16Frame);

        // This is an unreliable message: the X360 build asserts it never went reliable.
        CGS_ASSERT_AT(!IsReliable(),
            "!IsReliable()",
            CGS_ARTIST_FILE, 92 /* ARTIST 0x8257E20C */);
    }

    bool CrashingTrafficMessage::Retrieve(s32* lpiCount, CrashingTrafficData* lpData)
    {
        // Nothing to hand back unless a received message is pending in this slot.
        // ARTIST 0x8257E244 branches to a trailing `return false` (0x8257E2BC): the copy-out is the body
        // of the valid test.
        if ((mx8Flags & CgsNetwork::KX8_FLAGS_VALID) != 0)
        {
            *lpiCount = miCrashingTrafficDataCount;   // *a2 = +0x20

            // Copy out exactly the received records (count * 80 bytes; the X360 computes
            // count*80 as (count + count*4) << 4).
            XMemCpy(lpData, maCrashingTrafficData,
                   static_cast<u32>(miCrashingTrafficDataCount) * sizeof(CrashingTrafficData));

            // Consume the slot: clear VALID, then assert it is now invalid.
            mx8Flags &= ~CgsNetwork::KX8_FLAGS_VALID;
            CGS_ASSERT_AT(!IsMessageValid(),
                "!CgsNetwork::Message::IsMessageValid()",
                CGS_ARTIST_FILE, 122 /* ARTIST 0x8257E29C */);
            return true;
        }
        return false;
    }

    // No state of its own to seed: the console body is the shared tail-call to the base
    // initialiser (folded with the other plain message Constructs).
    void CrashingTrafficMessage::Construct()
    {
        CgsNetwork::Message::Construct();
    }
} // namespace BrnNetwork

#undef CGS_ARTIST_FILE
