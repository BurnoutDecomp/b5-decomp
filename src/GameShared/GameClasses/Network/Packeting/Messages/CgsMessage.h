#pragma once

#include <cstddef>   // offsetof

#include "types.hpp"
#include "GameSource/Network/MessageTypes.h"
#include <vectorintrinsics.h> // native VMX-register parameter below
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsID.h"
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"                    // NetworkPlayerID
#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsSmartBitStream.h"
#include "rw/math/vpu/types.h"
#include "rw/core/stdc/util.h"                                                      // rw::core::stdc::Min (GetFrameDiffWrapped16)

// CgsNetwork::Message
//
// Canonical class home for the network-message base. Console layout (byte
// offsets the per-function asm dereferences):
//
//   +0x00  vptr             (5 slots: IsReliable, OldMessagesAreValid,
//                           GetPackedMessageSize, GetName, PackOrUnpack)
//   +0x04  mePackOrUnpack   (EPackOrUnpack; used as a 3-state lifecycle marker:
//                           0 = packing, 1 = unpacking, 2 = idle)
//   +0x08  mBitstream       (CgsNetwork::SmartBitStream, by value, 0x10 bytes:
//                           write position, read position, buffer, size)
//   +0x18  mu8GameID        (uint8)
//   +0x19  mx8Flags         (uint8 bit-set: VALID|RELIABLE|ACK|NACK)
//   +0x1A  mi8Type          (int8 EMessageType)
//   +0x1C  mu16Frame        (uint16)
//
// The bitstream holds a buffer pointer, so on a 64-bit host every member from
// mBitstream on sits later than its console offset; members are addressed by
// name only.

// Forward declarations for the Time / DateAndTime field primitives below; the concrete
// classes live in the GameShared/GameClasses/System/Timer headers.
namespace CgsSystem { class Time; class DateAndTime; }

namespace CgsNetwork
{
    // DWARF CgsMessage.h:36: the tolerance (in frames) within which the frame translations are cross-checked
    // against the float reference; ARTIST 0x828806F0.. compares the frame distance with 0x5555.
    const u16 KU16_DEFAULT_TOLERANCE = 21845;

    // DWARF CgsMessage.h:37: the last valid frame number (0xFFFE; 0xFFFF is KU16_INVALID_FRAME). The float
    // frame translations compare 0xFFFE - frame with the tolerance (ARTIST 0x82870430).
    const u16 KU16_MAX_FRAMES = 65534;

    // Flag bits (CgsNetworkConstants.h / CgsMessage.h:40-43).
    const u8 KX8_FLAGS_VALID    = 1;
    const u8 KX8_FLAGS_RELIABLE = 2;
    const u8 KX8_FLAGS_ACK      = 4;
    const u8 KX8_FLAGS_NACK     = 8;

    // Sentinels (CgsMessage.h:45-48).
    const u8  KU8_INVALID_GAME_ID = 255;
    const u16 KU16_INVALID_FRAME  = 65535;

    // Message type bounds (CgsMessage.h). The asm hard-codes the upper bound as
    // 44 (E_MESSAGE_TYPE_COUNT) and a separate < 255 fits-in-int8 guard.
    const s32 KI_E_MESSAGE_TYPE_COUNT = E_MESSAGE_TYPE_COUNT;

    // The time messages' quantiser range (CgsMessage.h:65-67; values from the CgsNetworkUnity CU
    // dump: 0, three days, 0.02 s). The message files derive their own ranges from these by copy
    // (CgsPingMessage.cpp:29-31, CgsStartTimeMessage.cpp:28-30), which is why ARTIST reads each
    // copy from its own data word instead of folding them (DECISIONS D18).
    const f32 KF_DEFAULT_MIN_TIME       = 0.0f;
    const f32 KF_DEFAULT_MAX_TIME       = 259200.0f;
    const f32 KF_DEFAULT_MAX_TIME_ERROR = 0.02f;

    // PackOrUnpack result (CgsMessage.h:85-88). 0 == success.
    typedef u8 PackOrUnpackResult;
    const PackOrUnpackResult KX_PACK_OR_UNPACK_SUCCESS = 0;
    const PackOrUnpackResult KX_PACK_FAILED_NO_SPACE   = 1;

    struct Message
    {
        // Lifecycle states stored in mePackOrUnpack during Pack/UnPack.
        enum EPackOrUnpack
        {
            E_PACK_INTO_BITSTREAM   = 0,
            E_UNPACK_FROM_BITSTREAM = 1,
            E_PACK_OR_UNPACK_COUNT  = 2,
        };

        // --- virtual interface (console vtable order, slots 0..4) ---
        // Slot 0: the base reports "not reliable"; ReliableMessage overrides it.
        virtual bool               IsReliable() const;
        // Slot 1: whether messages of this type tolerate older-frame arrivals
        // (ReliableMessageManager::MessageIsDuplicate). The base reports false.
        virtual bool               OldMessagesAreValid() const;
        // Slot 2: packs the message into a scratch buffer of KI_MAX_PACKED_MESSAGE_SIZE
        // bytes and returns the packed length in whole bytes. Subclasses zero their
        // payload first so the size is the same every call.
        virtual s32                GetPackedMessageSize();
        // Slot 3: every concrete message names itself; the base has no body anywhere
        // in the image (no base vtable is ever emitted), so it stays pure.
        virtual const char*        GetName() const = 0;

    protected:
        // Slot 4: the base serialises nothing and reports success. Subclasses
        // override it and OR the per-field statuses together.
        virtual PackOrUnpackResult PackOrUnpack();

    public:
        // --- layout (frozen; the compiler's vptr is +0x00) ---
        EPackOrUnpack  mePackOrUnpack;           // +0x04
        SmartBitStream mBitstream;               // +0x08 (0x10 console bytes)
        u8             mu8GameID;                // +0x18
        u8             mx8Flags;                 // +0x19
        s8             mi8Type;                  // +0x1A
        u16            mu16Frame;                // +0x1C

        // --- reconstructed members (this TU) ---
        void Construct();
        u8   GetGameID() const;
        // DecFIGS CgsMessage.h:624, asserts h:633-635: header inline. ARTIST inlines it where the
        // type is a constant (the asserts fold: HostKeepAliveMessage::PrepareForSend 0x82880348
        // `li r10,8 / stb r10,0x1A`) and keeps a copy for the variable callers (0x82579C30).
        void SetType(::EMessageType leType)
        {
            CGS_ASSERT_AT(leType >= 0, "leType >= 0",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h", 633);
            CGS_ASSERT_AT(leType < E_MESSAGE_TYPE_COUNT, "leType < E_MESSAGE_TYPE_COUNT",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h", 634);
            CGS_ASSERT_AT(leType < 255, "leType < 255",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h", 635);
            mi8Type = static_cast<s8>(leType);
        }

        // --- inline flag/scalar accessors (used by the NetworkPlayer send pump) ------------
        // The "valid" flag (KX8_FLAGS_VALID, bit 0 of mx8Flags) marks a message that has been
        // queued for (re)send and not yet consumed. The pump reads it to decide which slots to
        // pack, clears it once an unreliable message is sent, and re-sets it when re-queuing a
        // reliable message for resend.
        // DWARF CgsMessage.h:739; header-inline with its assert at h:748 (ARTIST 0x82899EB4 loads
        // "lu8GameID != KU8_INVALID_GAME_ID" with line 748 and this header's path).
        void SetGameID(u8 lu8GameID)
        {
            CGS_ASSERT_AT(lu8GameID != KU8_INVALID_GAME_ID, "lu8GameID != KU8_INVALID_GAME_ID",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h", 748);
            mu8GameID = lu8GameID;
        }
        // DecFIGS CgsMessage.h:663. ARTIST stores this field at +0x1C.
        void SetU16Frame(u16 lu16Frame)     { mu16Frame = lu16Frame; }
        ::EMessageType GetType() const       { return static_cast<::EMessageType>(mi8Type); }
        u16  GetU16Frame() const            { return mu16Frame; }
        bool IsMessageValid() const         { return (mx8Flags & KX8_FLAGS_VALID) != 0; }
        // UNRESOLVED DIFFERENCE (net r48-r51). DWARF CgsMessage.h:696 / :717 declare IsAck / IsNack as bool accessors
        // header-inline, mx8Flags a uint8_t (h:983), KX8_FLAGS_* plain uint8_t constants (h:10..19); ARTIST keeps no
        // copy. ARTIST's NetworkPlayer::ReceiveAckOrNack 0x82872480, CheckForNack 0x8289A890 and ReceiveMessage
        // 0x8289B670 read each flag as a 0/1 value (rlwinm r10,r11,30,31,31 / 29,31,31, CheckForNack then clrlwi 24),
        // where the XDK tests the bit in place (rlwinm r10,r11,0,29,29) for every form tried: mask != 0, == mask,
        // (f >> 2) & 1, (f & 4) >> 2 [== 1], ternary, !!, static_cast<bool>, a bool local, a u32 copy, a u8:1
        // bit-field, > 0, (f / ACK) % 2. The last two change the size. The original source shape is not recovered;
        // the mask form stays (the faithful reading of the DWARF declaration). STUCK 77.5 / 86.9 / 76.0.
        bool IsAck() const                  { return (mx8Flags & KX8_FLAGS_ACK) != 0; }
        bool IsNack() const                 { return (mx8Flags & KX8_FLAGS_NACK) != 0; }
        // DWARF CgsMessage.h:838 (header-inline, no ARTIST copy); defined after UInt16IsLargerWrapped below.
        bool IsNewerThan(u16 lu16Frame) const;
        void SetMessageValid()              { mx8Flags |=  KX8_FLAGS_VALID; }
        void SetMessageInvalid()            { mx8Flags &= ~KX8_FLAGS_VALID; }
        // DecFIGS CgsMessage.h:585, assert h:594: header inline (ARTIST keeps a copy, 0x8257D5F8,
        // for the callers it does not inline).
        void PrepareForSend(s32 leType, u16 lu16Frame)
        {
            CGS_ASSERT_AT(lu16Frame != KU16_INVALID_FRAME, "lu16Frame != KU16_INVALID_FRAME",
                          "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h", 594);
            SetType(static_cast< ::EMessageType>(leType));
            mu16Frame = lu16Frame;
            mx8Flags |= KX8_FLAGS_VALID;
        }
        void PrepareAck(::EMessageType leType, u16 lu16Frame, u8 lu8GameID);
        void PrepareNack(::EMessageType leType, u16 lu16Frame, u8 lu8GameID);

        // Pack/UnPack attach mBitstream to the caller's buffer, call the virtual
        // PackOrUnpack() through the vtable (slot 4, +0x10), report the bits
        // written / read, and detach the stream again. UnPack also re-derives the
        // VALID and RELIABLE flags (IsReliable, slot 0).
        bool Pack(u8* lpu8Buffer, s32 liBufferOffsetInBits, s32 liBufferLengthInBits,
                  s32* lpiBitsWritten);
        void UnPack(u8* lpu8Buffer, s32 liBufferReadOffsetInBits, s32 liBufferLengthInBits,
                    s32* lpiBitsRead);

        // (De)serialise a raw byte buffer through the message's SmartBitStream:
        // mePackOrUnpack == 0 packs (AddRawData), == 1 unpacks (GetRawData),
        // anything else asserts. KX_PACK_OR_UNPACK_SUCCESS on success.
        PackOrUnpackResult PackOrUnpackBuffer(char* lpcBuffer, s32 liNumBytes);

        // (De)serialise one quantised signed-byte field in [liMin, liMax] through
        // the message's bitstream. mePackOrUnpack == 0 packs (quantise via
        // IntQuantiser::Pack, write via BitStream::AddBits), == 1 unpacks (read the
        // quantised bits back into the field), anything else asserts.
        // KX_PACK_OR_UNPACK_SUCCESS on success.
        PackOrUnpackResult PackOrUnpack(s8* lpi8Field, s32 liMin, s32 liMax);

        PackOrUnpackResult PackOrUnpack(u8* lpu8Field, s32 liMin, s32 liMax);
        PackOrUnpackResult PackOrUnpack(s16* lps16Field, s32 liMin, s32 liMax);
        PackOrUnpackResult PackOrUnpack(u16* lpu16Field, s32 liMin, s32 liMax);
        PackOrUnpackResult PackOrUnpack(s32* lpiField, s32 liMin, s32 liMax);
        PackOrUnpackResult PackOrUnpack(bool* lpbField);
        PackOrUnpackResult PackOrUnpack(NetworkPlayerID* lpNetworkPlayerID);
        PackOrUnpackResult PackOrUnpack(CgsID* lpID);

        // The wider field primitives (DWARF CgsMessage.h:1101..:1119 declares the float, matrix,
        // vector and time overloads as members; ARTIST's unsigned-int overload follows the signed one
        // at CgsMessage.cpp:717). A float is quantised either to liNumBits bits or to lfResolution;
        // a Time is whole seconds in [liMinSeconds, liMaxSeconds - 1] plus its fraction.
        PackOrUnpackResult PackOrUnpack(u32* lpu32Field, s32 liMin, s32 liMax);
        PackOrUnpackResult PackOrUnpack(f32* lpfField, f32 lfMin, f32 lfMax, s32 liNumBits);
        PackOrUnpackResult PackOrUnpack(f32* lpfField, f32 lfMin, f32 lfMax, f32 lfResolution);
        // Matrix: the rotation as three Euler angles (roll/pitch/yaw bit widths), then the
        // translation row per axis into [lPosMin, lPosMax] (per-axis bit widths).
        PackOrUnpackResult PackOrUnpack(rw::math::vpu::Matrix44Affine* lpMatrix,
                                        s32 liRollBits, s32 liPitchBits, s32 liYawBits,
                                        rw::math::vpu::Vector3 lPosMin, rw::math::vpu::Vector3 lPosMax,
                                        s32 liPosXBits, s32 liPosYBits, s32 liPosZBits);
        // Vector: a bounded-magnitude vector as two angles plus a magnitude. The f32 bound
        // sits between the second and third bit widths in the parameter list.
        PackOrUnpackResult PackOrUnpack(rw::math::vpu::Vector3* lpvField,
                                        s32 liXBits, s32 liYBits, f32 lfMagnitudeBound, s32 liZBits);
        PackOrUnpackResult PackOrUnpack(CgsSystem::Time* lpTimeField,
                                        s32 liMinSeconds, s32 liMaxSeconds, f32 lfResolution);
        // DWARF CgsMessage.h:1119 / :1134 (definitions CgsMessage.cpp:1261 / :1278). The two-argument
        // Time form is the seconds range [0, INT_MAX - 1]; DateAndTime packs second, minute, hour,
        // day, month and year as bounded ints.
        PackOrUnpackResult PackOrUnpack(CgsSystem::Time* lpTimeField, f32 lfResolution);
        PackOrUnpackResult PackOrUnpack(CgsSystem::DateAndTime* lpDateAndTime);

        // Build a scaled direction vector from two angles: the X360 build computes
        // (cos(B)*cos(A), sin(B), cos(B)*sin(A), 0) and scales it by lfMagnitude.
        // Static helper (writes the result through the output vector pointer).
        static void GetVectorFromAngles(rw::math::vpu::Vector3* lpvOut,
                                        f32 lfAngleA, f32 lfAngleB, f32 lfMagnitude);

        // The rotation rows of an affine from roll / pitch / yaw (the translation row and
        // every w lane are left as they are), and back. Used by the matrix field primitive.
        static void SetMatrixFromEulerAngles(rw::math::vpu::Matrix44Affine* lpMatrix,
                                             f32 lfRoll, f32 lfPitch, f32 lfYaw);
        // ARTIST 828815B0 receives the matrix address in r3 and outputs in r4-r6.
        // Keep the indirect native contract while the generic matrix wrapper is recovered.
        static void GetEulerAnglesFromMatrix(const rw::math::vpu::Matrix44Affine& lMatrix,
                                             f32* lpfRollOut, f32* lpfPitchOut, f32* lpfYawOut);
        // ARTIST 82881978 receives the vector in v1 and output pointers in r3-r5.
        // A plain four-float aggregate does not use that native register ABI.
        static void GetAnglesFromVector(__vector4 lVector,
                                        f32* lpfAngleAOut, f32* lpfAngleBOut, f32* lpfMagnitudeOut);
        // ARTIST inlines the base reset for signal construction and player message teardown.
        void ResetMessageFields()
        {
            mu8GameID = KU8_INVALID_GAME_ID;
            mi8Type = -1;
            mx8Flags = 0;
            mu16Frame = KU16_INVALID_FRAME;
        }
    };

    // Console layout, checked on a 32-bit build (the vptr is the +0x00 word).
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mePackOrUnpack) == 0x04), "Message::mePackOrUnpack @ +0x04");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mBitstream)     == 0x08), "Message::mBitstream @ +0x08");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mu8GameID)      == 0x18), "Message::mu8GameID @ +0x18");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mx8Flags)       == 0x19), "Message::mx8Flags @ +0x19");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mi8Type)        == 0x1A), "Message::mi8Type @ +0x1A");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(Message, mu16Frame)      == 0x1C), "Message::mu16Frame @ +0x1C");
    CGS_STATIC_ASSERT((sizeof(void*) != 4 || sizeof(Message) == 0x20), "sizeof(Message) == 0x20");

    // 16-bit frame-ring helpers: HEADER-INLINE in the original (DWARF CgsMessage.h:439
    // GetFrameDiffWrapped16, :513 UInt16IsLargerOrEqualWrapped, :535 UInt16IsLargerWrapped), so a
    // caller the optimiser favours sees the body (BrnNetworkPlayer::RetrieveBufferedMessage inlines
    // both comparisons; the other callers call the out-of-line copies at 0x82580760 / 0x82540F28 /
    // 0x82540FB8). 16-bit frame numbers wrap modulo 2^16; KU16_INVALID_FRAME (0xFFFF) is reserved.
    #define CGS_ARTIST_CGSMESSAGE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h"
    const u16 KU16_HALF_OF_FRAMES = 32768;

    // Smallest wrapped distance between two frames, treating them as a ring of 65535 (the
    // 0xFFFF sentinel is excluded): min(|forward|-1, |back|).
    inline u16 GetFrameDiffWrapped16(u16 lu16FrameA, u16 lu16FrameB)
    {
        CGS_ASSERT_AT(lu16FrameA != KU16_INVALID_FRAME, "lu16FrameA != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 451);
        CGS_ASSERT_AT(lu16FrameB != KU16_INVALID_FRAME, "lu16FrameB != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 452);

        u16 lu16Option1;
        u16 lu16Option2;
        if (lu16FrameA < lu16FrameB)
        {
            lu16Option2 = static_cast<u16>(lu16FrameB - lu16FrameA);
            lu16Option1 = static_cast<u16>(lu16FrameA - lu16FrameB + 65535);
        }
        else
        {
            lu16Option2 = static_cast<u16>(lu16FrameA - lu16FrameB);
            lu16Option1 = static_cast<u16>(lu16FrameB - lu16FrameA + 65535);
        }
        return rw::core::stdc::Min(lu16Option2, lu16Option1);
    }

    // True when lu16A is "ahead of or equal to" lu16B on the wrapped ring: the unsigned forward
    // distance (lu16A - lu16B) is in the near half.
    inline bool UInt16IsLargerOrEqualWrapped(u16 lu16A, u16 lu16B)
    {
        CGS_ASSERT_AT(lu16A != KU16_INVALID_FRAME,
            "lu16A != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 522 /* ARTIST 0x82540F54 */);

        CGS_ASSERT_AT(lu16B != KU16_INVALID_FRAME,
            "lu16B != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 523 /* ARTIST 0x82540F7C */);

        return static_cast<u16>(lu16A - lu16B) < KU16_HALF_OF_FRAMES;
    }

    // Strict version: equal frames are not "larger".
    inline bool UInt16IsLargerWrapped(u16 lu16A, u16 lu16B)
    {
        CGS_ASSERT_AT(lu16A != KU16_INVALID_FRAME,
            "lu16A != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 544 /* ARTIST 0x82540FE8 */);

        CGS_ASSERT_AT(lu16B != KU16_INVALID_FRAME,
            "lu16B != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 545 /* ARTIST 0x82541010 */);

        if (lu16A == lu16B)
        {
            return false;
        }
        return UInt16IsLargerOrEqualWrapped(lu16A, lu16B);
    }

    // DWARF CgsMessage.h:838; ARTIST expands it in NetworkPlayer::OnMessageUnpackedCallback 0x82883E18 (0x82884078..0x828840A8):
    // an invalid remembered frame (0xFFFF) counts as older, else UInt16IsLargerWrapped (the out-of-line call at 0x82540FB8).
    inline bool Message::IsNewerThan(u16 lu16Frame) const
    {
        return lu16Frame == KU16_INVALID_FRAME || UInt16IsLargerWrapped(mu16Frame, lu16Frame);
    }

    // Seconds from frame B to frame A (positive when A is later), each a 16-bit frame
    // counter at its own console's rate; liNumWraps counts A's wraps since the start.
    // Homed in CgsMessage.cpp; the float reference version it is cross-checked against
    // lives in CgsOldFrameConversionFunctions.cpp.
    f32  GetTimeDiffWrapped16(u16 lu16FramesA, u16 lu16FramesB, s32 liNumWraps,
                              bool lbFramesAAre50Hz, bool lbFramesBAre50Hz);
    f32  OLDGetTimeDiffWrapped16(u16 lu16FramesA, u16 lu16FramesB, s32 liNumWraps,
                                 bool lbFramesAAre50Hz, bool lbFramesBAre50Hz);

    // 50 Hz <-> 60 Hz translation of a 16-bit frame counter received from a console
    // running the other simulation rate (TrafficManager frame conversion,
    // BrnNetworkPlayer::RetrieveBufferedMessage).
    u16 TranslateFrame50HzTo60Hz(u16 lu16Frame50Hz, u16 lu16CurrentFrame50Hz, u16 lu16NumWraps);
    u16 TranslateFrame60HzTo50Hz(u16 lu16Frame60Hz, u16 lu16CurrentFrame60Hz, u16 lu16NumWraps);
    // The float reference versions the translations are cross-checked against
    // (CgsOldFrameConversionFunctions.cpp).
    u16 OLDTranslateFrame50HzTo60Hz(u16 lu16Frame50Hz, u16 lu16CurrentFrame50Hz, u16 lu16NumWraps);
    u16 OLDTranslateFrame60HzTo50Hz(u16 lu16Frame60Hz, u16 lu16CurrentFrame60Hz, u16 lu16NumWraps);

    // CgsNetwork::MessageWithPlayerIDs and CgsNetwork::ReliableMessage are the next two
    // rungs of the message hierarchy. They now live in their proper home headers
    // (CgsMessageWithPlayerIDs.h / CgsReliableMessage.h), which #include this file --
    // include those when you need a ReliableMessage-derived type. (They used to be a
    // single bare `ReliableMessage : Message` stub here; recovering the real DWARF
    // hierarchy moved them out and gave MessageWithPlayerIDs its two player-id fields.)
}

// CgsNetwork::HostMigrationManager now has its real owning home in
//   GameShared/GameClasses/Network/Players/CgsHostMigrationManager.h
// (full peer-to-peer host-migration manager). The earlier minimal opaque placeholder
// that used to live here -- modelling only mu16HostFrame/mu16AliveWindow so the
// other-TU IsHostAlive body could compile -- was a catch-all stand-in and would
// collide (ODR) with the real definition, so it has been removed in favour of a plain
// forward declaration. IsHostAlive @ 0x82872258 is bodied in CgsMessageSubclasses.cpp
// against the real class; it reads mu16LastHostKeepAliveReceivedTime (the last host
// heartbeat frame, +0x5BA) and mu16HostKeepAliveTimeout (the alive window, +0x5D2).
namespace CgsNetwork
{
    struct HostMigrationManager;   // real home: Network/Players/CgsHostMigrationManager.h
}
