#pragma once

// ===========================================================================
// XAUDIO::CSourceStream -- the XAudio streaming-source base that
// XAUDIO::CSourceEffect derives from (its secondary base at +0x0C) in
// BURNOUT_X360_ARTIST.XEX.
//
// This TU (class:XAUDIO::CSourceEffect) does NOT own CSourceStream's bodies --
// its ctor / dtor / Initialize / CompletePacket and its param-accessor virtuals
// live in their own (un-homed) TU. This header is the MINIMAL owning home that
// gives CSourceEffect the base type it needs: the members / virtuals CSourceEffect
// demonstrably touches, reconstructed from the CSourceEffect X360 asm. When the
// CSourceStream TU itself is worked it extends this header (adds the remaining
// members / virtuals and the bodies).
//
// `XAUDIO` is an external middleware boundary, so its identifiers are preserved
// verbatim per the naming convention.
//
// SHAPE (grounded in the CSourceEffect asm @ 0x829641A8 / 0x829641D8 /
// 0x829642D0 / 0x82964418 / 0x82964D18):
//   - Polymorphic: CSourceEffect installs its own secondary vtable (off_82109120)
//     into the CSourceStream subobject and overrides its virtual destructor (the
//     `vector deleting destructor adjustor{12}` thunk adjusts `this` by -0x0C to
//     reach the CSourceEffect object) and CompletePacket.
//   - CSourceEffect::Get/SetParam dispatch through this class's vtable to eight
//     consecutive param-accessor slots at byte offsets 0x34..0x50 (Get/Set
//     pairs). The intervening lower slots (0x00 dtor .. 0x30) are other
//     CSourceStream virtuals NOT reconstructed here, so the C++ vtable slot
//     numbers differ from the X360 image -- this is semantic parity, dispatched
//     by name. FLAG: accessor NAMES are inferred from the dispatch selectors.
// ===========================================================================

#include "types.hpp"

namespace XAUDIO
{

// The packet record CSourceStream::CompletePacket returns on success. Only the
// word at +0x24 (forwarded to the CSourceEffect completion callback -- see
// CSourceEffect::CompletePacket) is attested by this TU; the preceding bytes are
// opaque here. FLAG: minimal reconstruction of an un-homed runtime record.
struct SCompletedPacket
{
    u8  mOpaqueHeader[0x24]; // +0x00 opaque packet header/payload
    u32 muUserData;          // +0x24 -> completion-callback notification word
};

class CSourceStream
{
public:
    CSourceStream();

    // Virtual (secondary-vtable slot 0x00). CSourceEffect overrides it -- its
    // `vector deleting destructor adjustor{12}' thunk lives in this vtable.
    virtual ~CSourceStream();

    // CSourceStream's virtual interface in ARTIST's vtable order. The names are the exported names of the functions
    // the CSourceEffect vtable (off_82109120) holds in these slots; CSourceEffect::Get/SetParam call slots 13..20
    // (0x34..0x50) through the CSourceStream subobject at +0x0C. Only the slot positions are load-bearing for this
    // TU: the parameter lists of the slots it never calls are read from ARTIST's prototypes (pointer out-parameters),
    // and the bodies live in the XAudio library's own TU.
    // Slot 0 is the virtual destructor above; slot 1 is Initialize, called directly (qualified) by CSourceEffect.
    virtual s32 Initialize(void* apConfig, u8 aFlagA, u8 aFlagB, int aParam);       // slot 1,  0x82967608
    virtual s32 SubmitPacket(void* apPacket, int aArg);                              // slot 2,  0x82967B88
    virtual s32 SubmitSourceBuffer(void* apBuffer);                                  // slot 3,  0x82967E50
    virtual s32 FlushPackets();                                                      // slot 4,  0x82967670
    virtual s32 FlushSourceBuffers();                                                // slot 5,  0x82964498
    virtual s32 GetPacketLoopCount(u32* apCount);                                    // slot 6,  0x829644A0
    virtual s32 SetPacketLoopCount(int aCount);                                      // slot 7,  0x829644F0
    virtual s32 GetPacketContext(u32* apContext);                                    // slot 8,  0x82964540
    // PROVISIONAL NAME: no export, DWARF or PS3 name found; ARTIST 0x82964488 (slot 9) stores the byte at
    // this+0x9C through its out pointer and returns 0.
    virtual s32 GetStreamFlag(u8* apFlag);                                           // slot 9,  0x82964488
    virtual s32 Start();                                                             // slot 10, 0x82964980
    virtual s32 Stop(u8 aFlag);                                                      // slot 11, 0x82964A70
    virtual s32 Discontinuity();                                                     // slot 12, 0x82964BA0

    // Slots 13..20: the format, volume, pitch and frequency-scale accessors CSourceEffect::GetParam / SetParam
    // select by (section, type): format = section 2 / type 3, volume = 0 / 1, pitch = 1 / 1, frequency scale = 3 / 1.
    virtual s32 GetFormat(void* apFormat, void* apExtra);                            // slot 13, 0x82964590 (0x34)
    virtual s32 SetFormat(void* apFormat, u32 aExtra);                               // slot 14, 0x82967AE8 (0x38)
    virtual s32 GetVolume(void* apValue);                                            // slot 15, 0x829645F0 (0x3C)
    virtual s32 SetVolume(float afValue);                                            // slot 16, 0x82964600 (0x40)
    virtual s32 GetPitch(void* apValue);                                             // slot 17, 0x82964610 (0x44)
    virtual s32 SetPitch(float afValue);                                             // slot 18, 0x82964658 (0x48)
    virtual s32 GetFrequencyScale(void* apValue);                                    // slot 19, 0x829646A0 (0x4C)
    virtual s32 SetFrequencyScale(float afValue);                                    // slot 20, 0x829646B0 (0x50)
    virtual s32 SetState(u8 aStateA, u8 aStateB);                                    // slot 21, 0x829648B8
    virtual s32 GetCurrentPacket(u32* apPacket);                                     // slot 22, 0x82964780

    // Virtual streaming-completion hook (slot 23, 0x82964D18 is CSourceEffect's override). CSourceEffect chains to
    // this base implementation (a qualified base call in the X360 asm). Returns the completed packet, or null when
    // there is nothing to complete.
    virtual SCompletedPacket* CompletePacket(int aParam1, int aParam2);

private:
    // The subobject spans 0xA0 bytes: CSourceEffect keeps its own members at +0xAC, which is 0xA0 past the subobject's
    // start at +0x0C (ARTIST 0x829641C0 / 0x829641C8 store the callback and parameter at +0xAC / +0xB0; the stream's
    // virtual accessor at 0x82964488 reads its byte at +0x9C of the subobject). The stream's own members are not
    // reconstructed here: only the byte the accessor reads is named.
    // PROVISIONAL NAME: no export, DWARF or PS3 name found for the +0x9C byte; ARTIST 0x82964488.
    u8 mOpaque[0x98];     // +0x04 members the CSourceEffect TU never reads
    u8 muStreamFlag;      // +0x9C
    u8 mPad9D[3];         // +0x9D
};

CGS_STATIC_ASSERT(sizeof(CSourceStream) == 0xA0, "CSourceStream is 0xA0 bytes: CSourceEffect's own members start at +0xAC");


} // namespace XAUDIO