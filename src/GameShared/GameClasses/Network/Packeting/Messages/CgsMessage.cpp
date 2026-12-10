#include "CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsSmartBitStream.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsIntQuantiser.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsFloatQuantiser.h"
#include "GameShared/GameClasses/Core/CgsID.h"                          // CgsIDConvertToString
#include "GameShared/GameClasses/System/Timer/CgsTime.h"
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"             // gpDebugPrint
#include "GameShared/GameClasses/Development/CgsStrStream.h"          // CgsDev::StrStream (streamed assert)
#include "rw/math/vpu/vector3_operation.h"                              // Min / Max / Magnitude
#include "rw/math/fpu/scalar_operation.h"                              // rw::math::fpu::Abs (the frame distance)

#include <cmath>   // native CRT sin/cos
#include <xtl.h>
#include <xboxmath.h> // original XMVectorASin/ATan and native VMX intrinsics

// CgsNetwork::Message  -- the reconstructed functions of the
// class:CgsNetwork::Message translation unit.
//
//   GetGameID            @ 0x8286F3E8
//   Pack                 @ 0x82880160
//   PrepareAck           @ 0x8286F488
//   PrepareForSend       @ 0x8257D5F8
//   PrepareNack          @ 0x8286F508
//   SetType              @ 0x82579C30
//   UnPack               @ 0x828801F0
//   Construct            @ 0x82870B90
//   GetVectorFromAngles  @ 0x82870D78
//   PackOrUnpack         @ 0x82880F50
//   PackOrUnpackBuffer   @ 0x8288EA70
//   PackOrUnpack()       (base virtual, folded `return 0` leaf)
//   GetPackedMessageSize
//
// All offsets/stores are store-for-store faithful to the X360 pseudocode + asm.
// Members are referenced by name; asserts use the house CGS_ASSERT machinery.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h".

namespace CgsNetwork
{
    // Largest packed message in bytes (file-scope in this TU).
    const s32 KI_MAX_PACKED_MESSAGE_SIZE = 1400;

    namespace
    {
#define CGS_ARTIST_FILE \
            "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\Messages\\CgsMessage.cpp"
#define CGS_ARTIST_HEADER \
            "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h"

        const f32 KF_ANGLE_PI      = 3.14159274f;
        const f32 KF_ANGLE_HALF_PI = 1.57079637f;

        // A vector shorter than this has no direction worth encoding.
        const f32 KF_MIN_ANGLES_MAGNITUDE = 1.52587890625e-05f;   // 2^-16

        // (No multiply-add helper: SetMatrixFromEulerAngles writes the four products
        // as plain expressions, which the compiler fuses into fmadds/fmsubs as ARTIST
        // 0x82870C64/0x82870C74 shows. An out-of-line helper here had no evidence and
        // collided with CgsOldFrameConversionFunctions.cpp's in CgsNetworkUnity.)
        //
        //

        // ARTIST 82881748..828817E4 and 82881B40..82881BB0: one reciprocal
        // refinement, the original XboxMath arctangent, then VMX quadrant selects.
        // This differs from XMVectorATan2's extra refinement/special-case policy.
        XMVECTOR ATan2(XMVECTOR lvNumerator, XMVECTOR lvDenominator)
        {
            const XMVECTOR lvZero = __vspltisw(0);
            const XMVECTOR lvOne = XMVectorReplicate(1.0f);
            const XMVECTOR lvTrue = __vspltisw(-1);
            const XMVECTOR lvSignMask = __vslw(lvTrue, lvTrue);
            XMVECTOR lvReciprocal = __vrefp(lvDenominator);
            const XMVECTOR lvError = __vnmsubfp(lvReciprocal, lvDenominator, lvOne);
            lvReciprocal = __vmaddfp(lvReciprocal, lvError, lvReciprocal);
            const XMVECTOR lvRatio = __vmaddfp(lvNumerator, lvReciprocal, lvZero);
            const XMVECTOR lvAngle = XMVectorATan(lvRatio);
            const XMVECTOR lvSign = __vand(lvNumerator, lvSignMask);
            const XMVECTOR lvPi = __vor(XMVectorReplicate(KF_ANGLE_PI), lvSign);
            const XMVECTOR lvHalfPi = __vor(XMVectorReplicate(KF_ANGLE_HALF_PI), lvSign);
            const XMVECTOR lvNegative = __vcmpgtfp(lvZero, lvDenominator);
            const XMVECTOR lvIsZero = __vcmpeqfp(lvZero, lvDenominator);
            const XMVECTOR lvQuadrant = __vsel(lvAngle, __vaddfp(lvPi, lvAngle), lvNegative);
            return __vsel(lvQuadrant, lvHalfPi, lvIsZero);
        }

        // ARTIST 828819E4..82881A3C / 82881AB4..82881AE8 performs TWO Newton
        // steps. SDK6534's XMVector3Length/Normalize performs only one.
        XMVECTOR ReciprocalSqrt(XMVECTOR lvLengthSquared)
        {
            const XMVECTOR lvOne = XMVectorReplicate(1.0f);
            const XMVECTOR lvHalf = XMVectorReplicate(0.5f);
            XMVECTOR lvEstimate = __vrsqrtefp(lvLengthSquared);
            XMVECTOR lvSquared = __vmulfp(lvEstimate, lvEstimate);
            XMVECTOR lvHalfEstimate = __vmulfp(lvEstimate, lvHalf);
            XMVECTOR lvError = __vnmsubfp(lvLengthSquared, lvSquared, lvOne);
            lvEstimate = __vmaddfp(lvHalfEstimate, lvError, lvEstimate);
            lvSquared = __vmulfp(lvEstimate, lvEstimate);
            lvHalfEstimate = __vmulfp(lvEstimate, lvHalf);
            lvError = __vnmsubfp(lvLengthSquared, lvSquared, lvOne);
            return __vmaddfp(lvHalfEstimate, lvError, lvEstimate);
        }

        // Time between two frames at each rate, and the wrap of the 16-bit frame counter.
        const f32 KF_TIME_STEP_50HZ   = 0.0199999996f;
        const f32 KF_TIME_STEP_60HZ   = 0.0166666675f;
        const s32 KI_FRAMES_PER_WRAP  = 0xFFFF;
        const s64 KI_HALF_WRAP_FRAMES = 0x8000;

        // The float reference is consulted only while the frames are this close to each
        // other (in either direction).
        const u16 KU16_TIME_DIFF_CHECK_FRAMES = 0x5554;

        // The frame distance the diagnostic reports alongside the arguments.
        const s32 KI_TIME_DIFF_REPORTED_FRAME_RANGE = 0x5555;

        // The float reference drifts with the session length: the allowed error grows
        // from 33 and from 242 wraps on (the errors themselves are literals in
        // GetTimeDiffWrapped16).
        const s32 KI_TIME_DIFF_SHORT_SESSION_WRAPS  = 33;
        const s32 KI_TIME_DIFF_MEDIUM_SESSION_WRAPS = 242;
    }

    // DecFIGS CgsMessage.cpp:355 and ARTIST 82870B90.
    void Message::Construct()
    {
        ResetMessageFields();
    }

    // ---- GetVectorFromAngles @ 0x82870D78 --------------------------------------
    // Builds a scaled direction vector from two angles. The X360 build evaluates
    // sinf/cosf of the two angle args (the asm calls sin/cos on doubles and frsps
    // each result back to f32), assembles the unit direction
    //   ( cos(B)*cos(A), sin(B), cos(B)*sin(A), 0 )
    // on the stack, splats the magnitude across all four lanes, multiplies
    // (vmulfp128) and stores the 16-byte result through the output pointer. The
    // final scale uses the original native VMX multiply, preserving all four lanes
    // (lane0=x .. lane3=w), including the zero fourth lane.
    void Message::GetVectorFromAngles(rw::math::vpu::Vector3* lpvOut,
                                      f32 lfAngleA, f32 lfAngleB, f32 lfMagnitude)
    {
        const f32 lfSinB = static_cast<f32>(sin(static_cast<double>(lfAngleB)));
        const f32 lfSinA = static_cast<f32>(sin(static_cast<double>(lfAngleA)));
        const f32 lfCosBForZ = static_cast<f32>(cos(static_cast<double>(lfAngleB)));
        const f32 lfZ = lfCosBForZ * lfSinA;
        const f32 lfCosA = static_cast<f32>(cos(static_cast<double>(lfAngleA)));
        const f32 lfCosBForX = static_cast<f32>(cos(static_cast<double>(lfAngleB)));
        const XMVECTOR lvDirection = { lfCosBForX * lfCosA, lfSinB, lfZ, 0.0f };
        __stvx(__vmulfp(lvDirection, XMVectorReplicate(lfMagnitude)), lpvOut, 0);
    }

    // ---- SetMatrixFromEulerAngles ---------------------------------------------------
    // Rotation rows from the negated roll / pitch / yaw (cos and sin in double, rounded to
    // single). Only the x, y and z lanes of the three rotation rows are written; the
    // translation row and the w lanes keep their values. The console fuses the four
    // multiply-adds into fmadds/fmsubs (ARTIST 0x82870C64..0x82870C98).
    void Message::SetMatrixFromEulerAngles(rw::math::vpu::Matrix44Affine* lpMatrix,
                                           f32 lfRoll, f32 lfPitch, f32 lfYaw)
    {
        const f32 lfCosRoll  = static_cast<f32>(cos(static_cast<double>(-lfRoll)));
        const f32 lfSinRoll  = static_cast<f32>(sin(static_cast<double>(-lfRoll)));
        const f32 lfCosPitch = static_cast<f32>(cos(static_cast<double>(-lfPitch)));
        const f32 lfSinPitch = static_cast<f32>(sin(static_cast<double>(-lfPitch)));
        const f32 lfCosYaw   = static_cast<f32>(cos(static_cast<double>(-lfYaw)));
        const f32 lfSinYaw   = static_cast<f32>(sin(static_cast<double>(-lfYaw)));

        const f32 lfCosYawSinPitch = lfCosYaw * lfSinPitch;
        const f32 lfSinYawSinPitch = lfSinYaw * lfSinPitch;

        lpMatrix->xAxis.mV.x = lfSinYawSinPitch * lfSinRoll + lfCosYaw * lfCosRoll;
        lpMatrix->xAxis.mV.y = lfCosPitch * lfSinRoll;
        lpMatrix->xAxis.mV.z = lfCosYawSinPitch * lfSinRoll - lfSinYaw * lfCosRoll;

        lpMatrix->yAxis.mV.x = lfSinYawSinPitch * lfCosRoll - lfCosYaw * lfSinRoll;
        lpMatrix->yAxis.mV.y = lfCosPitch * lfCosRoll;
        lpMatrix->yAxis.mV.z = lfCosYawSinPitch * lfCosRoll + lfSinYaw * lfSinRoll;

        lpMatrix->zAxis.mV.x = lfSinYaw * lfCosPitch;
        lpMatrix->zAxis.mV.y = -lfSinPitch;
        lpMatrix->zAxis.mV.z = lfCosYaw * lfCosPitch;
    }

    // ---- quantised-integer field primitives --------------------------------------
    // Every integer PackOrUnpack overload has the same shape: the lifecycle word picks
    // the direction. Packing (0) quantises the widened field into [liMin, liMax] and appends it
    // with SmartBitStream::AddQuantisedInt (header-inline: IntQuantiser::Pack + AddBits; DWARF
    // CgsNetworkUnity.cpp lists the AddQuantisedInt calls and its CgsSmartBitStream.h locals),
    // a full stream reports KX_PACK_FAILED_NO_SPACE; unpacking (1) reads the value back through the
    // SmartBitStream quantised-int reader and narrows it into the field; any other state fires
    // the "called without telling it which it is doing" assert and reports success.
    // The overloads differ only in the field width and the widening (sign- or
    // zero-extension) of the value handed to the quantiser.

    // int8_t field.
    PackOrUnpackResult Message::PackOrUnpack(s8* lpi8Field, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(*lpi8Field, liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lpi8Field = static_cast<s8>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 518);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // uint8_t field.
    PackOrUnpackResult Message::PackOrUnpack(u8* lpu8Field, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(*lpu8Field, liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lpu8Field = static_cast<u8>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 556);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // DecFIGS CgsMessage.cpp:576, :617. ARTIST 82881198 and 82881250.
    PackOrUnpackResult Message::PackOrUnpack(s16* lps16Field, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(*lps16Field, liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lps16Field = static_cast<s16>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_AT("PackOrUnpack called without telling it which operation to do\n",
                          CGS_ARTIST_FILE, 595);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    PackOrUnpackResult Message::PackOrUnpack(u16* lpu16Field, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(*lpu16Field, liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lpu16Field = static_cast<u16>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 635);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // int32_t field.
    PackOrUnpackResult Message::PackOrUnpack(s32* lpiField, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(*lpiField, liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lpiField = static_cast<s32>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 674);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ARTIST 0x82881BF0. This overload also admits the invalid ID sentinel.
    PackOrUnpackResult Message::PackOrUnpack(NetworkPlayerID* lpNetworkPlayerID)
    {
        return PackOrUnpack(lpNetworkPlayerID, K_INVALID_PLAYER_ID, 0x7FFFFFFF);
    }

    // uint32_t field (the word goes to the quantiser unchanged); ARTIST 0x82881490, CgsMessage.cpp:717.
    PackOrUnpackResult Message::PackOrUnpack(u32* lpu32Field, s32 liMin, s32 liMax)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(static_cast<s32>(*lpu32Field), liMin, liMax))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            *lpu32Field = static_cast<u32>(mBitstream.GetQuantisedInt(liMin, liMax));
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 717);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // bool field: travels as a u8 in [0, 1]. When packing, the flag is normalised into
    // the temporary first; when unpacking, the field becomes (value == 1). The
    // lifecycle word is re-read after the u8 call.
    PackOrUnpackResult Message::PackOrUnpack(bool* lpbField)
    {
        u8 lu8Value; // Packing initializes the value here. The byte overload writes it when unpacking.
        if (mePackOrUnpack == E_PACK_INTO_BITSTREAM)
        {
            lu8Value = (*lpbField != false) ? 1 : 0;
        }

        const PackOrUnpackResult lxResult = PackOrUnpack(&lu8Value, 0, 1);

        if (mePackOrUnpack != E_PACK_INTO_BITSTREAM)
        {
            *lpbField = (lu8Value == 1);
        }
        return lxResult;
    }

    // ---- CgsID field --------------------------------------------------------------
    // A CgsID travels as its low then its high 32-bit half, each a full-range int. Both
    // directions also render the id to text (the result is unused); packing first checks
    // the halves recombine to the id.
    PackOrUnpackResult Message::PackOrUnpack(CgsID* lpu64Field)
    {
        const s32 KI_MIN_INT32 = -0x7FFFFFFF - 1;
        const s32 KI_MAX_INT32 = 0x7FFFFFFF;
        char lacIDString[KI_CGSID_STRING_LEN];

        // ARTIST 0x82881C00 dispatches on the lifecycle word like the integer overloads (0 pack,
        // 1 unpack, anything else the assert).
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            CgsIDConvertToString(*lpu64Field, lacIDString);

            const u64 liLow  = *lpu64Field & 0xFFFFFFFFull;
            const u64 liHigh = *lpu64Field >> 32;
            CGS_ASSERT_AT(*lpu64Field == (liLow | (liHigh << 32)),
                       "*lpValue == (liLow | (liHigh << 32))", CGS_ARTIST_FILE, 1187);

            if (!mBitstream.AddQuantisedInt(static_cast<s32>(liLow), KI_MIN_INT32, KI_MAX_INT32))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedInt(static_cast<s32>(liHigh), KI_MIN_INT32, KI_MAX_INT32))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            break;
        }

        case E_UNPACK_FROM_BITSTREAM:
        {
            const u64 liLow  = static_cast<u32>(mBitstream.GetQuantisedInt(KI_MIN_INT32, KI_MAX_INT32));
            const u64 liHigh = static_cast<u32>(mBitstream.GetQuantisedInt(KI_MIN_INT32, KI_MAX_INT32));
            *lpu64Field = (liHigh << 32) | liLow;
            CgsIDConvertToString(*lpu64Field, lacIDString);
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 1214);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- float field, quantised to a bit count (ARTIST 0x8288DE28, CgsMessage.cpp:759) ----
    PackOrUnpackResult Message::PackOrUnpack(f32* lpfField, f32 lfMin, f32 lfMax, s32 liNumBits)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedFloat(*lpfField, lfMin, lfMax, liNumBits))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            mBitstream.GetQuantisedFloat(lpfField, lfMin, lfMax, liNumBits);
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 759);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- float field, quantised to a resolution (ARTIST 0x8288DF50, CgsMessage.cpp:801) ----
    PackOrUnpackResult Message::PackOrUnpack(f32* lpfField, f32 lfMin, f32 lfMax, f32 lfResolution)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedFloat(*lpfField, lfMin, lfMax, lfResolution))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        }
        case E_UNPACK_FROM_BITSTREAM:
            mBitstream.GetQuantisedFloat(lpfField, lfMin, lfMax, lfResolution);
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 801);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- Time field ----------------------------------------------------------------
    // Whole seconds as an int in [liMinSeconds, liMaxSeconds - 1], then the fraction in
    // [0, 1] at lfResolution. An unpacked fraction that reaches 1 is pulled back one step
    // (1 - resolution). Both directions log the time to the net stream log channel
    // (ServerInterfaceDirtySock::mNetStreamLogChannelOutput, ARTIST 0x82F335C8, loaded as an address
    // at 0x8288E910 / 0x8288EA14; DWARF: Time::GetFloatVal in the unpack log; AddQuantisedInt /
    // AddQuantisedFloat on the pack side). ARTIST 0x8288E7C0 (672 B) is exact with this body: the
    // log through gpDebugPrint (a pointer loaded from memory) had been the whole stack-slot / base
    // register difference.
    PackOrUnpackResult Message::PackOrUnpack(CgsSystem::Time* lpTimeField,
                                             s32 liMinSeconds, s32 liMaxSeconds, f32 lfResolution)
    {
        const f32 KF_MIN_FRACTION = 0.0f;
        const f32 KF_MAX_FRACTION = 1.0f;

        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            if (!mBitstream.AddQuantisedInt(lpTimeField->GetSeconds(), liMinSeconds, liMaxSeconds - 1))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedFloat(lpTimeField->GetFraction(), KF_MIN_FRACTION, KF_MAX_FRACTION,
                                              lfResolution))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Packed Time " << lpTimeField->GetFloatVal() << "\n";
            break;
        }

        case E_UNPACK_FROM_BITSTREAM:
        {
            s32 liSeconds;
            mBitstream.GetQuantisedInt(&liSeconds, liMinSeconds, liMaxSeconds - 1);

            f32 lfFraction;
            mBitstream.GetQuantisedFloat(&lfFraction, KF_MIN_FRACTION, KF_MAX_FRACTION, lfResolution);
            if (!(lfFraction < KF_MAX_FRACTION))
            {
                lfFraction = KF_MAX_FRACTION - lfResolution;
            }

            lpTimeField->SetSeconds(liSeconds);
            lpTimeField->SetFraction(lfFraction);

            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Unpacked Time " << lpTimeField->GetFloatVal() << "\n";
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 1283);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // Seconds in [0, INT_MAX - 1]. ARTIST 0x8288EA60 (DWARF CgsMessage.cpp:1261).
    PackOrUnpackResult Message::PackOrUnpack(CgsSystem::Time* lpTimeField, f32 lfResolution)
    {
        return PackOrUnpack(lpTimeField, 0, 0x7FFFFFFF, lfResolution);
    }

    // ---- DateAndTime field @ 0x82881DF8 ----------------------------------------------
    // Second and minute in [0, 59], hour in [0, 23], day in [1, 31], month in [1, 12] and
    // year in [0, 5000], in that order. A pack stops at the first field that does not fit.
    PackOrUnpackResult Message::PackOrUnpack(CgsSystem::DateAndTime* lpDateAndTime)
    {
        const s32 KI_MAX_SECOND = 59;
        const s32 KI_MAX_MINUTE = 59;
        const s32 KI_MAX_HOUR   = 23;
        const s32 KI_MIN_DAY    = 1;
        const s32 KI_MAX_DAY    = 31;
        const s32 KI_MIN_MONTH  = 1;
        const s32 KI_MAX_MONTH  = 12;
        const s32 KI_MAX_YEAR   = 5000;

        switch (mePackOrUnpack)
        {
        case Message::E_PACK_INTO_BITSTREAM:
        {
            // ARTIST 0x82881F8C-0x828820DC reads each field before quantising it
            // into its own packed value and bit count.
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetSecond(), 0, KI_MAX_SECOND))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetMinute(), 0, KI_MAX_MINUTE))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetHour(), 0, KI_MAX_HOUR))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetDay(), KI_MIN_DAY, KI_MAX_DAY))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetMonth(), KI_MIN_MONTH, KI_MAX_MONTH))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            if (!mBitstream.AddQuantisedInt(lpDateAndTime->GetYear(), 0, KI_MAX_YEAR))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            break;
        }

        case Message::E_UNPACK_FROM_BITSTREAM:
        {
            SmartBitStream& lrStream = mBitstream;
            const s32 liSecond = lrStream.GetQuantisedInt(0, KI_MAX_SECOND);
            const s32 liMinute = lrStream.GetQuantisedInt(0, KI_MAX_MINUTE);
            const s32 liHour   = lrStream.GetQuantisedInt(0, KI_MAX_HOUR);
            const s32 liDay    = lrStream.GetQuantisedInt(KI_MIN_DAY, KI_MAX_DAY);
            const s32 liMonth  = lrStream.GetQuantisedInt(KI_MIN_MONTH, KI_MAX_MONTH);
            const s32 liYear   = lrStream.GetQuantisedInt(0, KI_MAX_YEAR);

            lpDateAndTime->SetSecond(liSecond);
            lpDateAndTime->SetMinute(liMinute);
            lpDateAndTime->SetHour(liHour);
            lpDateAndTime->SetDay(liDay);
            lpDateAndTime->SetMonth(liMonth);
            lpDateAndTime->SetYear(liYear);
            return KX_PACK_OR_UNPACK_SUCCESS;
        }

        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 1377);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- PackOrUnpackBuffer --------------------------------------------------------
    // (De)serialise a raw byte buffer through the message's SmartBitStream
    // (mBitstream, +0x08): 0 packs (AddRawData; a full stream reports
    // KX_PACK_FAILED_NO_SPACE), 1 unpacks (GetRawData), any other state fires the
    // "called without telling it which it is doing" assert.
    PackOrUnpackResult Message::PackOrUnpackBuffer(char* lpcBuffer, s32 liNumBytes)
    {
        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
            if (!mBitstream.AddRawData(lpcBuffer, liNumBytes))
                return KX_PACK_FAILED_NO_SPACE;
            break;
        case E_UNPACK_FROM_BITSTREAM:
            mBitstream.GetRawData(lpcBuffer, liNumBytes);
            break;
        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpackBuffer"
                                         << " called without telling it which it is doing\n",
                                 CGS_ARTIST_FILE, 1417);
            break;
        }
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- GetGameID @ 0x8286F3E8 ------------------------------------------------
    u8 Message::GetGameID() const
    {
        if (mu8GameID == KU8_INVALID_GAME_ID)
        {
            const u8 lu8Type = static_cast<u8>(mi8Type);
            ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "We have received a message with GameID -1, the message is of type ";
            ServerInterfaceDirtySock::mNetStreamLogChannelOutput << static_cast<s32>(lu8Type) << "\n";
        }
        CGS_ASSERT_AT(mu8GameID != KU8_INVALID_GAME_ID, "mu8GameID != KU8_INVALID_GAME_ID",
                      CGS_ARTIST_HEADER, 772);
        return mu8GameID;
    }

    // SetType (h:624) and PrepareForSend @ 0x8257D5F8 (h:585) are header inline (CgsMessage.h).

    // ---- PrepareAck @ 0x8286F488 ----------------------------------------------
    void Message::PrepareAck(::EMessageType leType, u16 lu16Frame, u8 lu8GameID)
    {
        CGS_ASSERT_AT((mx8Flags & KX8_FLAGS_VALID) == 0,
            "!IsMessageValid()", CGS_ARTIST_HEADER, 888 /* ARTIST 0x8286F4BC */);
        mu16Frame = lu16Frame;
        mx8Flags  = KX8_FLAGS_ACK;
        SetType(leType);
        mu8GameID = lu8GameID;
        mx8Flags |= KX8_FLAGS_VALID;
    }

    // ---- PrepareNack @ 0x8286F508 ---------------------------------------------
    void Message::PrepareNack(::EMessageType leType, u16 lu16Frame, u8 lu8GameID)
    {
        CGS_ASSERT_AT((mx8Flags & KX8_FLAGS_VALID) == 0,
            "!IsMessageValid()", CGS_ARTIST_HEADER, 915 /* ARTIST 0x8286F53C */);
        mu16Frame = lu16Frame;
        mx8Flags  = KX8_FLAGS_NACK;
        SetType(leType);
        mu8GameID = lu8GameID;
        mx8Flags |= KX8_FLAGS_VALID;
    }

    // ---- IsReliable ----------------------------------------------------------------
    // Slot 0. A plain message is unreliable; ReliableMessage overrides it. The console
    // folds this `return false` leaf with every other identical leaf in the image.
    bool Message::IsReliable() const
    {
        return false;
    }

    // ---- OldMessagesAreValid -------------------------------------------------------
    // Slot 1. By default a message older than the last one received is stale; the
    // messages whose payload is an event (collectables, checkpoints, images, ...)
    // override it to accept them. Same folded `return false` leaf.
    bool Message::OldMessagesAreValid() const
    {
        return false;
    }

    // ---- PackOrUnpack() ----------------------------------------------------------
    // Slot 4. The base message carries no fields of its own: it serialises nothing
    // and reports success. The console folds this `return 0` leaf with every other
    // identical leaf in the image.
    PackOrUnpackResult Message::PackOrUnpack()
    {
        return KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- Pack --------------------------------------------------------------------
    // Attach mBitstream to the caller's buffer (Prepare is inlined: the byte
    // misalignment of the buffer is folded into both cursors and the length), run the
    // virtual PackOrUnpack() (slot 4), report how far the write cursor
    // advanced, then detach the stream (Release, inlined as four zero stores) and mark
    // the message idle. Returns true when PackOrUnpack reported success.
    bool Message::Pack(u8* lpu8Buffer, s32 liBufferOffsetInBits, s32 liBufferLengthInBits,
                       s32* lpiBitsWritten)
    {
        mePackOrUnpack = E_PACK_INTO_BITSTREAM;
        mBitstream.PrepareCursors(lpu8Buffer, liBufferOffsetInBits, liBufferOffsetInBits,
                                 liBufferLengthInBits);

        const s32 liStartWritePosition = mBitstream.miBitWritePosition;

        const PackOrUnpackResult lxResult = PackOrUnpack();

        *lpiBitsWritten = mBitstream.miBitWritePosition - liStartWritePosition;

        mBitstream.Release();
        mePackOrUnpack = E_PACK_OR_UNPACK_COUNT;

        return lxResult == KX_PACK_OR_UNPACK_SUCCESS;
    }

    // ---- UnPack ------------------------------------------------------------------
    // Symmetric to Pack for an unpack pass: the read cursor starts at
    // liBufferReadOffsetInBits and the write cursor and length both sit at
    // liBufferLengthInBits. The flags are cleared, the virtual PackOrUnpack() (slot 4)
    // deserialises the fields, the message is marked VALID and, when the virtual
    // IsReliable() (slot 0) says so, RELIABLE. The bits consumed are the growth of
    // (read - write) across the call. The stream is then detached, the message marked
    // idle, and a failed unpack asserts.
    void Message::UnPack(u8* lpu8Buffer, s32 liBufferReadOffsetInBits, s32 liBufferLengthInBits,
                         s32* lpiBitsRead)
    {
        mePackOrUnpack = E_UNPACK_FROM_BITSTREAM;
        mBitstream.PrepareCursors(lpu8Buffer, liBufferReadOffsetInBits, liBufferLengthInBits,
                                 liBufferLengthInBits);

        const s32 liInitialBitstreamLength = mBitstream.GetBitLengthRemaining();

        mx8Flags = 0;

        const PackOrUnpackResult lxPackOrUnpackResult = PackOrUnpack();

        mx8Flags |= KX8_FLAGS_VALID;
        if (IsReliable())
        {
            mx8Flags |= KX8_FLAGS_RELIABLE;
        }

        *lpiBitsRead = liInitialBitstreamLength - mBitstream.GetBitLengthRemaining();

        mBitstream.Release();
        mePackOrUnpack = E_PACK_OR_UNPACK_COUNT;

        CGS_ASSERT_AT(lxPackOrUnpackResult == KX_PACK_OR_UNPACK_SUCCESS,
                      "lxPackOrUnpackResult == KX_PACK_OR_UNPACK_SUCCESS",
                      CGS_ARTIST_HEADER, 1031);
    }

    // ---- GetPackedMessageSize ------------------------------------------------------
    s32 Message::GetPackedMessageSize()
    {
        u8 lacTmpBuffer[KI_MAX_PACKED_MESSAGE_SIZE];
        s32 liMessageSizeInBits;
        const bool lbPacked = Pack(lacTmpBuffer, 0, KI_MAX_PACKED_MESSAGE_SIZE * 8,
                                   &liMessageSizeInBits);
        CGS_ASSERT_AT(lbPacked,
                      "Pack(lacTmpBuffer, 0, KI_MAX_PACKED_MESSAGE_SIZE*8, &liMessageSizeInBits)",
                      CGS_ARTIST_FILE, 416);

        const s32 liMessageSizeInBytes = (liMessageSizeInBits + 7) / 8;
        ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << __FUNCTION__ << " returning " << liMessageSizeInBytes << "\n";
        return liMessageSizeInBytes;
    }

    // ---- GetEulerAnglesFromMatrix ---------------------------------------------------
    // Roll, pitch and yaw of the rotation rows (each clamped to [-1, 1] first). Pitch is the
    // arc-sine of the forward row's y; away from straight up / down, yaw comes from the
    // forward row and roll from the side and up rows. At the poles yaw and roll are not
    // separable: roll takes the whole turn and yaw is zero.
    // Native XMVectorASin supplies the console polynomial; ATan2 above restores
    // the original VMX reciprocal and quadrant operations.
    void Message::GetEulerAnglesFromMatrix(const rw::math::vpu::Matrix44Affine& lMatrix,
                                           f32* lpfRollOut, f32* lpfPitchOut, f32* lpfYawOut)
    {
        const XMVECTOR lvMinusOne = { -1.0f, -1.0f, -1.0f, 0.0f };
        const XMVECTOR lvPlusOne = { 1.0f, 1.0f, 1.0f, 0.0f };
        CGS_ASSERT_AT(lpfRollOut && lpfPitchOut && lpfYawOut,
            "lpfRollOut && lpfPitchOut && lpfYawOut",
            CGS_ARTIST_FILE, 828 /* ARTIST 0x82881680 */);
        const XMVECTOR lvZAxis = __vminfp(__vmaxfp(__lvx(&lMatrix.zAxis, 0), lvMinusOne), lvPlusOne);
        const XMVECTOR lvXAxis = __vminfp(__vmaxfp(__lvx(&lMatrix.xAxis, 0), lvMinusOne), lvPlusOne);
        const XMVECTOR lvYAxis = __vminfp(__vmaxfp(__lvx(&lMatrix.yAxis, 0), lvMinusOne), lvPlusOne);
        const f32 lfPitch = XMVectorASin(__vspltw(lvZAxis, 1)).x;
        *lpfPitchOut = lfPitch;
        const XMVECTOR lvTrue = __vspltisw(-1);
        const XMVECTOR lvSign = __vslw(lvTrue, lvTrue);
        if (!(lfPitch < KF_ANGLE_HALF_PI))
        {
            *lpfRollOut = ATan2(__vspltw(lvXAxis, 2), __vxor(__vspltw(lvYAxis, 2), lvSign)).x;
            *lpfYawOut = 0.0f;
        }
        else if (!(lfPitch > -KF_ANGLE_HALF_PI))
        {
            *lpfRollOut = ATan2(__vxor(__vspltw(lvXAxis, 2), lvSign), __vspltw(lvYAxis, 2)).x;
            *lpfYawOut = 0.0f;
        }
        else
        {
            *lpfYawOut = ATan2(__vxor(__vspltw(lvZAxis, 0), lvSign), __vspltw(lvZAxis, 2)).x;
            *lpfRollOut = ATan2(__vxor(__vspltw(lvXAxis, 1), lvSign), __vspltw(lvYAxis, 1)).x;
        }
    }

    // ARTIST 82881978: vmsum3fp, two-step reciprocal-square-root refinement,
    // zero-length select, then normalization/clamp and the native ASin/ATan path.
    void Message::GetAnglesFromVector(__vector4 lVector,
                                      f32* lpfAngleAOut, f32* lpfAngleBOut, f32* lpfMagnitudeOut)
    {
        const XMVECTOR lvVector = lVector;
        const XMVECTOR lvZero = __vspltisw(0);
        const XMVECTOR lvLengthSquared = __vmsum3fp(lvVector, lvVector);
        const XMVECTOR lvLength = __vmulfp(lvLengthSquared, ReciprocalSqrt(lvLengthSquared));
        const XMVECTOR lvZeroLength = __vcmpeqfp(lvZero, lvLengthSquared);
        const f32 lfMagnitude = __vsel(lvLength, lvZero, lvZeroLength).x;
        *lpfMagnitudeOut = lfMagnitude;
        if (!(fabsf(lfMagnitude) > KF_MIN_ANGLES_MAGNITUDE))
        {
            *lpfAngleBOut = 0.0f;
            *lpfAngleAOut = 0.0f;
            return;
        }
        const XMVECTOR lvPlusOne = { 1.0f, 1.0f, 1.0f, 0.0f };
        const XMVECTOR lvTrue = __vspltisw(-1);
        const XMVECTOR lvSign = __vslw(lvTrue, lvTrue);
        const XMVECTOR lvMinusOne = __vxor(lvPlusOne, lvSign);
        const XMVECTOR lvDirection = __vmulfp(lvVector, ReciprocalSqrt(lvLengthSquared));
        const XMVECTOR lvUnit = __vminfp(__vmaxfp(lvDirection, lvMinusOne), lvPlusOne);
        const f32 lfAngleB = XMVectorASin(__vspltw(lvUnit, 1)).x;
        *lpfAngleBOut = lfAngleB;
        if (fabsf(lfAngleB) == KF_ANGLE_HALF_PI)
        {
            *lpfAngleAOut = 0.0f;
            return;
        }
        *lpfAngleAOut = ATan2(__vspltw(lvUnit, 2), __vspltw(lvUnit, 0)).x;
    }

    // ---- GetTimeDiffWrapped16 -------------------------------------------------------
    // Frame A (unwrapped with the wrap count) is moved onto frame B's rate, rounded to the
    // nearest frame, and frame B is unwrapped into the same wrap; when the two land at
    // least half a wrap apart, the one that is behind moves on a wrap. The difference in
    // frames becomes seconds at B's rate. For a live session and frames within a third of
    // a wrap of each other the result is cross-checked against the float reference.
    f32 GetTimeDiffWrapped16(u16 lu16FramesA, u16 lu16FramesB, s32 liNumWraps,
                             bool lbFramesAAre50Hz, bool lbFramesBAre50Hz)
    {
        s64 liFramesA = static_cast<s32>(liNumWraps * KI_FRAMES_PER_WRAP + lu16FramesA);

        CGS_ASSERT_AT(lu16FramesA != KU16_INVALID_FRAME, "lu16FramesA != KU16_INVALID_FRAME", CGS_ARTIST_FILE, 258);
        CGS_ASSERT_AT(lu16FramesB != KU16_INVALID_FRAME, "lu16FramesB != KU16_INVALID_FRAME", CGS_ARTIST_FILE, 259);

        const f32 lfTimeStep = lbFramesBAre50Hz ? KF_TIME_STEP_50HZ : KF_TIME_STEP_60HZ;

        if (lbFramesAAre50Hz && !lbFramesBAre50Hz)
        {
            liFramesA = (liFramesA * 12 + 5) / 10;
        }
        else if (!lbFramesAAre50Hz && lbFramesBAre50Hz)
        {
            liFramesA = (liFramesA * 5 + 3) / 6;
        }

        s64 liFramesB = (liFramesA / KI_FRAMES_PER_WRAP) * KI_FRAMES_PER_WRAP + lu16FramesB;
        if (!(liFramesB < liFramesA + KI_HALF_WRAP_FRAMES))
        {
            liFramesA += KI_FRAMES_PER_WRAP;
        }
        else if (!(liFramesB + KI_HALF_WRAP_FRAMES > liFramesA))
        {
            liFramesB += KI_FRAMES_PER_WRAP;
        }

        const s64 liFramesBMinusA = liFramesB - liFramesA;
        CGS_ASSERT_AT((liFramesBMinusA < KI_HALF_WRAP_FRAMES) || ((liFramesA - liFramesB) < KI_HALF_WRAP_FRAMES),
                   "((liFramesB - liFramesA) < KU16_HALF_WRAP_FRAMES) || ((liFramesA - liFramesB) < KU16_HALF_WRAP_FRAMES)",
                   CGS_ARTIST_FILE, 291);

        f32 lfTimeDiff;
        if (liFramesB > liFramesA)
        {
            lfTimeDiff = -(static_cast<f32>(liFramesBMinusA) * lfTimeStep);
        }
        else
        {
            lfTimeDiff = static_cast<f32>(liFramesA - liFramesB) * lfTimeStep;
        }

        if (liNumWraps >= 0
            && (static_cast<u16>(liFramesBMinusA) < KU16_TIME_DIFF_CHECK_FRAMES
                || static_cast<u16>(liFramesA - liFramesB) < KU16_TIME_DIFF_CHECK_FRAMES))
        {
            const f32 lfOldTimeDiff = OLDGetTimeDiffWrapped16(lu16FramesA, lu16FramesB, liNumWraps,
                                                              lbFramesAAre50Hz, lbFramesBAre50Hz);

            // The three errors are literals: ARTIST loads them from the shared literal pool
            // (0x82009B8C 0.03, 0x820047C8 0.05, 0x8200D528 0.07), not from this file's own
            // constant block that holds the time steps (0x820E8C10/0x820E8C14). DWARF
            // (CgsNetworkUnity, CgsMessage.cpp:308/309) lists no local for the bound.
            f32 lfMaxError;
            if (liNumWraps < KI_TIME_DIFF_SHORT_SESSION_WRAPS)
            {
                lfMaxError = 0.03f;
            }
            else if (liNumWraps < KI_TIME_DIFF_MEDIUM_SESSION_WRAPS)
            {
                lfMaxError = 0.05f;
            }
            else
            {
                lfMaxError = 0.07f;
            }

            const f32 lfError = lfOldTimeDiff - lfTimeDiff;
            // ARTIST 0x82870B00/0x82870B10 stream the two flags through operator<<(bool)
            // (0x8229F668, KAC_TRUE/KAC_FALSE).
            CGS_ASSERT_STREAM_AT(fabsf(lfError) < lfMaxError,
                "GetTimeDiffWrapped16(" << static_cast<s32>(lu16FramesA)
                << "," << static_cast<s32>(lu16FramesB)
                << "," << liNumWraps
                << "," << lbFramesAAre50Hz
                << "," << lbFramesBAre50Hz
                << "," << KI_TIME_DIFF_REPORTED_FRAME_RANGE
                << ") failed. Old time=" << lfOldTimeDiff
                << " new time=" << lfTimeDiff
                << " error=" << fabsf(lfError)
                << " larger than max allowed error of " << lfMaxError,
                CGS_ARTIST_FILE, 334);
        }

        return lfTimeDiff;
    }
}

// FOLDED FROM CgsMessage_wN1_01.cpp
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// CgsNetwork::TranslateFrame50HzTo60Hz / TranslateFrame60HzTo50Hz.
//
// A 16-bit frame counter from a console running the other simulation rate is placed on
// the local 16-bit ring and rescaled to the local rate. The frame and the local current
// frame are both extended by lu16NumWraps whole rings of KU16_WRAP_FRAMES; the frame is
// then moved one ring up or down when it lies more than half a ring from the current
// frame (a frame below one ring that must move down is mirrored instead and the result
// mirrored back). The rescale is integer and rounds to nearest: 50 -> 60 is
// (12 f + 5) / 10, 60 -> 50 is (5 f + 3) / 6, both modulo one ring.
//
// When the two frames are close, the result is cross-checked against the float
// reference (OLDTranslateFrame*) within a tolerance that grows with the wrap count.
// Kept apart from the mounted CgsMessage.cpp: mount it together with
// CgsOldFrameConversionFunctions.cpp.

namespace CgsNetwork
{
    // DWARF CgsMessage.cpp:34 / :35: file-scope uint16_t constants (internal linkage).
    const u16 KU16_WRAP_FRAMES      = 65535;
    const u16 KU16_HALF_WRAP_FRAMES = 32768;

    // The frame and the current frame, lu16CurrentNumFrameWraps rings up, are summed in int and
    // sign-extended into the 64-bit working values (ARTIST 0x828806C8: slwi / subf / add / extsw).
    // DWARF CgsMessage.cpp:63..66 declares the four locals, :68 / :69 assign the two times.

    u16 TranslateFrame50HzTo60Hz(u16 lu16Frame50Hz, u16 lu16CurrentFrame50Hz, u16 lu16CurrentNumFrameWraps50Hz)
    {
        u64 luCurrentTime50Hz;
        u64 luEstimatedTime50Hz;
        u16 lu16Frame60Hz;
        bool lbNegativeTime = false;

        luCurrentTime50Hz   = lu16CurrentFrame50Hz + lu16CurrentNumFrameWraps50Hz * KU16_WRAP_FRAMES;
        luEstimatedTime50Hz = lu16Frame50Hz + lu16CurrentNumFrameWraps50Hz * KU16_WRAP_FRAMES;

        // The arm ARTIST falls into first (0x82880700 blt to the late-frame arm) is the "estimate not before the
        // current time" case, as the PS3 body lays it out too (CgsMessage.cpp:71 .. :79).
        if (luEstimatedTime50Hz >= luCurrentTime50Hz + KU16_HALF_WRAP_FRAMES)
        {
            if (luEstimatedTime50Hz >= KU16_WRAP_FRAMES)
            {
                luEstimatedTime50Hz -= KU16_WRAP_FRAMES;
            }
            else
            {
                lbNegativeTime      = true;
                luEstimatedTime50Hz = KU16_WRAP_FRAMES - luEstimatedTime50Hz;
            }
        }
        else
        {
            if (luEstimatedTime50Hz + KU16_HALF_WRAP_FRAMES <= luCurrentTime50Hz)
            {
                luEstimatedTime50Hz += KU16_WRAP_FRAMES;
            }
        }

        CGS_ASSERT_AT((static_cast<u16>(luEstimatedTime50Hz - luCurrentTime50Hz) < KU16_HALF_WRAP_FRAMES)
                       || (static_cast<u16>(luCurrentTime50Hz - luEstimatedTime50Hz) < KU16_HALF_WRAP_FRAMES),
                   "((uint16_t) (luEstimatedTime50Hz - luCurrentTime50Hz) < KU16_HALF_WRAP_FRAMES) || "
                   "((uint16_t) (luCurrentTime50Hz - luEstimatedTime50Hz) < KU16_HALF_WRAP_FRAMES)", CGS_ARTIST_FILE, 88);

        lu16Frame60Hz = ((luEstimatedTime50Hz * 12 + 5) / 10) % KU16_WRAP_FRAMES;
        if (lbNegativeTime)
        {
            lu16Frame60Hz = KU16_WRAP_FRAMES - lu16Frame60Hz;
        }

        if (rw::math::fpu::Abs(lu16Frame50Hz - lu16CurrentFrame50Hz) < KU16_DEFAULT_TOLERANCE)
        {
            const u16 lu16OldFrame60Hz = OLDTranslateFrame50HzTo60Hz(lu16Frame50Hz, lu16CurrentFrame50Hz,
                                                                    lu16CurrentNumFrameWraps50Hz);
            if (lu16CurrentNumFrameWraps50Hz <= 1000)
            {
                // ARTIST 0x82880760.. fires three streamed asserts, one per tolerance band, at lines 120 / 131 / 140
                // (li r5 0x78 / 0x83 / 0x8C; DWARF CgsMessage.cpp lists a StrStream local at :111 / :124 / :135).
                if (lu16CurrentNumFrameWraps50Hz > 100)
                {
                    CGS_ASSERT_STREAM_AT(lu16Frame60Hz == lu16OldFrame60Hz
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz - 1)
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz - 2)
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz + 1)
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz + 2),
                               "Translate50HzTo60Hz(" << lu16Frame50Hz << "," << lu16CurrentFrame50Hz << ","
                                   << lu16CurrentNumFrameWraps50Hz << "," << KU16_DEFAULT_TOLERANCE
                                   << ") failed. lu16Frame60Hz=" << lu16Frame60Hz
                                   << " lu16OldFrame60Hz=" << lu16OldFrame60Hz,
                               CGS_ARTIST_FILE, 120);
                }
                else if (lu16CurrentNumFrameWraps50Hz > 7)
                {
                    CGS_ASSERT_STREAM_AT(lu16Frame60Hz == lu16OldFrame60Hz
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz - 1)
                                   || lu16Frame60Hz == static_cast<u16>(lu16OldFrame60Hz + 1),
                               "Translate50HzTo60Hz(" << lu16Frame50Hz << "," << lu16CurrentFrame50Hz << ","
                                   << lu16CurrentNumFrameWraps50Hz << "," << KU16_DEFAULT_TOLERANCE
                                   << ") failed lu16Frame60Hz=" << lu16Frame60Hz
                                   << " lu16OldFrame60Hz=" << lu16OldFrame60Hz,
                               CGS_ARTIST_FILE, 131);
                }
                else
                {
                    CGS_ASSERT_STREAM_AT(lu16Frame60Hz == lu16OldFrame60Hz,
                               "Translate50HzTo60Hz(" << lu16Frame50Hz << "," << lu16CurrentFrame50Hz << ","
                                   << lu16CurrentNumFrameWraps50Hz << "," << KU16_DEFAULT_TOLERANCE
                                   << ") failed lu16Frame60Hz=" << lu16Frame60Hz
                                   << " lu16OldFrame60Hz=" << lu16OldFrame60Hz,
                               CGS_ARTIST_FILE, 140);
                }
            }
        }

        return lu16Frame60Hz;
    }

    u16 TranslateFrame60HzTo50Hz(u16 lu16Frame60Hz, u16 lu16CurrentFrame60Hz, u16 lu16CurrentNumFrameWraps60Hz)
    {
        u64 luCurrentTime60Hz;
        u64 luEstimatedTime60Hz;
        u16 lu16Frame50Hz;
        bool lbNegativeTime = false;

        luCurrentTime60Hz   = lu16CurrentFrame60Hz + lu16CurrentNumFrameWraps60Hz * KU16_WRAP_FRAMES;
        luEstimatedTime60Hz = lu16Frame60Hz + lu16CurrentNumFrameWraps60Hz * KU16_WRAP_FRAMES;

        // The arm ARTIST falls into first (0x82880700 blt to the late-frame arm) is the "estimate not before the
        // current time" case, as the PS3 body lays it out too (CgsMessage.cpp:71 .. :79).
        if (luEstimatedTime60Hz >= luCurrentTime60Hz + KU16_HALF_WRAP_FRAMES)
        {
            if (luEstimatedTime60Hz >= KU16_WRAP_FRAMES)
            {
                luEstimatedTime60Hz -= KU16_WRAP_FRAMES;
            }
            else
            {
                lbNegativeTime      = true;
                luEstimatedTime60Hz = KU16_WRAP_FRAMES - luEstimatedTime60Hz;
            }
        }
        else
        {
            if (luEstimatedTime60Hz + KU16_HALF_WRAP_FRAMES <= luCurrentTime60Hz)
            {
                luEstimatedTime60Hz += KU16_WRAP_FRAMES;
            }
        }

        CGS_ASSERT_AT((static_cast<u16>(luEstimatedTime60Hz - luCurrentTime60Hz) < KU16_HALF_WRAP_FRAMES)
                       || (static_cast<u16>(luCurrentTime60Hz - luEstimatedTime60Hz) < KU16_HALF_WRAP_FRAMES),
                   "((uint16_t) (luEstimatedTime60Hz - luCurrentTime60Hz) < KU16_HALF_WRAP_FRAMES) || "
                   "((uint16_t) (luCurrentTime60Hz - luEstimatedTime60Hz) < KU16_HALF_WRAP_FRAMES)", CGS_ARTIST_FILE, 181);

        lu16Frame50Hz = ((luEstimatedTime60Hz * 5 + 3) / 6) % KU16_WRAP_FRAMES;
        if (lbNegativeTime)
        {
            lu16Frame50Hz = KU16_WRAP_FRAMES - lu16Frame50Hz;
        }

        if (rw::math::fpu::Abs(lu16Frame60Hz - lu16CurrentFrame60Hz) < KU16_DEFAULT_TOLERANCE)
        {
            const u16 lu16OldFrame50Hz = OLDTranslateFrame60HzTo50Hz(lu16Frame60Hz, lu16CurrentFrame60Hz,
                                                                    lu16CurrentNumFrameWraps60Hz);
            if (lu16CurrentNumFrameWraps60Hz < 0x8000)
            {
                // ARTIST 0x82880B60.. fires two streamed asserts at lines 211 / 223 (li r5 0xD3 / 0xDF).
                if (lu16CurrentNumFrameWraps60Hz > 100)
                {
                    CGS_ASSERT_STREAM_AT(lu16Frame50Hz == lu16OldFrame50Hz
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz - 1)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz - 2)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz - 3)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz + 1)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz + 2)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz + 3),
                               "Translate60HzTo50Hz(" << lu16Frame60Hz << "," << lu16CurrentFrame60Hz << ","
                                   << lu16CurrentNumFrameWraps60Hz << ") tol=" << KU16_DEFAULT_TOLERANCE
                                   << " new=" << lu16Frame50Hz << " old=" << lu16OldFrame50Hz << " failed",
                               CGS_ARTIST_FILE, 211);
                }
                else
                {
                    CGS_ASSERT_STREAM_AT(lu16Frame50Hz == lu16OldFrame50Hz
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz - 1)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz - 2)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz + 1)
                                   || lu16Frame50Hz == static_cast<u16>(lu16OldFrame50Hz + 2),
                               "Translate60HzTo50Hz(" << lu16Frame60Hz << "," << lu16CurrentFrame60Hz << ","
                                   << lu16CurrentNumFrameWraps60Hz << ") tol=" << KU16_DEFAULT_TOLERANCE
                                   << " new=" << lu16Frame50Hz << " old=" << lu16OldFrame50Hz << " failed",
                               CGS_ARTIST_FILE, 223);
                }
            }
        }

        return lu16Frame50Hz;
    }
}

// FOLDED FROM CgsMessage_wN1_02.cpp
#include "GameShared/GameClasses/Network/Packeting/Messages/CgsMessage.h"
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsFloatQuantiser.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/math/vpu/vector3_operation.h"   // Magnitude / operator- (the round-trip checks)
#include "rw/math/fpu/constants.h"           // rw::math::fpu::PI / HALF_PI (the angle ranges)

// CgsNetwork::PackOrUnpackMatrix and PackOrUnpackVector: the affine and bounded-vector field
// primitives. They read the rotation / direction through Message::GetEulerAnglesFromMatrix
// and Message::GetAnglesFromVector (bodied in CgsMessage.cpp).

namespace CgsNetwork
{
    namespace
    {
        // The vector round-trip checks write their bounds as literals (0.05f, 0.1f): the assert text shows them and
        // ARTIST loads them as pooled literals (lis / lfs), not from the constant block. The angle ranges are
        // rw::math::fpu::PI / HALF_PI (ARTIST reads them from the rwmath table 0x820E8A58 / 0x820E8A60, with TWO_PI
        // between them): the Vector overload's two `lfs -8(r30)` loads read -4(r30) here until constants.h
        // carries TWO_PI between PI and HALF_PI (request to the conductor, rwmath header).
    }

    // The rotation travels as roll, pitch and yaw, each in [-pi, pi] over its own bit
    // count (a pack stops at the first angle that does not fit); then the translation
    // row, one axis at a time, in [lPosMin, lPosMax] over the per-axis bit counts, each
    // through a copy written back into the row. An unknown lifecycle state asserts and
    // still runs the translation part.
    PackOrUnpackResult Message::PackOrUnpack(rw::math::vpu::Matrix44Affine* lpMatrix,
                                             s32 liRollBits, s32 liPitchBits, s32 liYawBits,
                                             rw::math::vpu::Vector3 lMinPosition, rw::math::vpu::Vector3 lMaxPosition,
                                             s32 liXPositionBits, s32 liYPositionBits, s32 liZPositionBits)
    {
        // DWARF (CgsMessage.cpp:956..:959, :995): lfRoll / lfPitch / lfYaw / lfCoordinate at function scope, lxResult
        // declared after the angle switch; the translation row goes through Pos() with X() / SetX() (ARTIST
        // 0x8288E078 reads and writes the lanes through VecFloatRef, one shared lfCoordinate).
        f32 lfRoll;
        f32 lfPitch;
        f32 lfYaw;
        f32 lfCoordinate;

        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            Message::GetEulerAnglesFromMatrix(*lpMatrix, &lfRoll, &lfPitch, &lfYaw);

            if (!mBitstream.AddQuantisedFloat(lfRoll, -rw::math::fpu::PI, rw::math::fpu::PI, liRollBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedFloat(lfPitch, -rw::math::fpu::PI, rw::math::fpu::PI, liPitchBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedFloat(lfYaw, -rw::math::fpu::PI, rw::math::fpu::PI, liYawBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }
            break;
        }

        case E_UNPACK_FROM_BITSTREAM:
            mBitstream.GetQuantisedFloat(&lfRoll, -rw::math::fpu::PI, rw::math::fpu::PI, liRollBits);
            mBitstream.GetQuantisedFloat(&lfPitch, -rw::math::fpu::PI, rw::math::fpu::PI, liPitchBits);
            mBitstream.GetQuantisedFloat(&lfYaw, -rw::math::fpu::PI, rw::math::fpu::PI, liYawBits);
            Message::SetMatrixFromEulerAngles(lpMatrix, lfRoll, lfPitch, lfYaw);
            break;

        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 1035);
            break;
        }

        PackOrUnpackResult lxResult;

        lfCoordinate = lpMatrix->Pos().X();
        lxResult = PackOrUnpack(&lfCoordinate, lMinPosition.X(), lMaxPosition.X(), liXPositionBits);
        lpMatrix->Pos().SetX(lfCoordinate);

        lfCoordinate = lpMatrix->Pos().Y();
        lxResult = PackOrUnpack(&lfCoordinate, lMinPosition.Y(), lMaxPosition.Y(), liYPositionBits) | lxResult;
        lpMatrix->Pos().SetY(lfCoordinate);

        lfCoordinate = lpMatrix->Pos().Z();
        lxResult = PackOrUnpack(&lfCoordinate, lMinPosition.Z(), lMaxPosition.Z(), liZPositionBits) | lxResult;
        lpMatrix->Pos().SetZ(lfCoordinate);

        return lxResult;
    }

    // A vector travels as its two direction angles (angle A in [-pi, pi], angle B in
    // [-pi/2, pi/2]) and its magnitude in [0, lfMagnitudeBound], over the three bit counts
    // (a pack stops at the first value that does not fit). Both directions check the
    // encoding: after packing, the vector rebuilt from the packed angles must be close to
    // the original; after unpacking, the rebuilt vector must survive a second trip.
    PackOrUnpackResult Message::PackOrUnpack(rw::math::vpu::Vector3* lpVector,
                                             s32 liYawBits, s32 liPitchBits, f32 lfMaxMagnitude, s32 liMagnitudeBits)
    {
        // DWARF (CgsMessage.cpp:1032..:1034) declares these three at function scope with no initialiser; the
        // two checks keep their own lTestVector / lDifferenceVector (:1056/:1057, :1076/:1077) and the unpack
        // check its own lfTestYaw / lfTestPitch / lfTestMagnitude (:1078..:1080).
        f32 lfYaw;
        f32 lfPitch;
        f32 lfMagnitude;

        switch (mePackOrUnpack)
        {
        case E_PACK_INTO_BITSTREAM:
        {
            Message::GetAnglesFromVector(__lvx(lpVector, 0), &lfYaw, &lfPitch, &lfMagnitude);

            if (!mBitstream.AddQuantisedFloat(lfYaw, -rw::math::fpu::PI, rw::math::fpu::PI, liYawBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedFloat(lfPitch, -rw::math::fpu::HALF_PI, rw::math::fpu::HALF_PI, liPitchBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            if (!mBitstream.AddQuantisedFloat(lfMagnitude, 0.0f, lfMaxMagnitude, liMagnitudeBits))
            {
                return KX_PACK_FAILED_NO_SPACE;
            }

            rw::math::vpu::Vector3 lTestVector;
            Message::GetVectorFromAngles(&lTestVector, lfYaw, lfPitch, lfMagnitude);
            const rw::math::vpu::Vector3 lDifferenceVector = lTestVector - *lpVector;
            CGS_ASSERT_AT(rw::math::vpu::Magnitude(lDifferenceVector) < 0.05f,
                           "RwMath::Magnitude( lDifferenceVector ) < 0.05f", CGS_ARTIST_FILE, 1104 /* ARTIST 0x8288E790 */);
            break;
        }

        case E_UNPACK_FROM_BITSTREAM:
        {
            mBitstream.GetQuantisedFloat(&lfYaw, -rw::math::fpu::PI, rw::math::fpu::PI, liYawBits);
            mBitstream.GetQuantisedFloat(&lfPitch, -rw::math::fpu::HALF_PI, rw::math::fpu::HALF_PI, liPitchBits);
            mBitstream.GetQuantisedFloat(&lfMagnitude, 0.0f, lfMaxMagnitude, liMagnitudeBits);
            Message::GetVectorFromAngles(lpVector, lfYaw, lfPitch, lfMagnitude);

            f32 lfTestYaw;
            f32 lfTestPitch;
            f32 lfTestMagnitude;
            Message::GetAnglesFromVector(__lvx(lpVector, 0), &lfTestYaw, &lfTestPitch, &lfTestMagnitude);
            CGS_ASSERT_AT(fabsf(lfTestMagnitude - lfMagnitude) < 0.1f,
                           "RwMath::Abs( lfTestMagnitude - lfMagnitude ) < 0.1f", CGS_ARTIST_FILE, 1126 /* ARTIST 0x8288E518 */);

            rw::math::vpu::Vector3 lTestVector;
            Message::GetVectorFromAngles(&lTestVector, lfTestYaw, lfTestPitch, lfTestMagnitude);
            const rw::math::vpu::Vector3 lDifferenceVector = lTestVector - *lpVector;
            CGS_ASSERT_AT(rw::math::vpu::Magnitude(lDifferenceVector) < 0.05f,
                           "RwMath::Magnitude( lDifferenceVector ) < 0.05f", CGS_ARTIST_FILE, 1131 /* ARTIST 0x8288E5E0 */);
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("CgsNetwork::Message::PackOrUnpack"
                               << " called without telling it which it is doing\n",
                               CGS_ARTIST_FILE, 1138 /* ARTIST 0x8288E454 */);
            break;
        }

        return KX_PACK_OR_UNPACK_SUCCESS;
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_HEADER
