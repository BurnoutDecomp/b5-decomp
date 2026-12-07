#include "CgsMessage.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/core/stdc/util.h"   // rw::core::stdc::Min (DWARF CgsMessage.h GetFrameDiffWrapped16 call list)
#define CGS_ARTIST_CGSMESSAGE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h"
// CgsNetwork frame-wrapping free functions (declared in CgsMessage.h in the
// reference; part of the class:CgsNetwork translation unit).
//
//   GetFrameDiffWrapped16        @ 0x82580760
//   UInt16IsLargerOrEqualWrapped @ 0x82540F28
//   UInt16IsLargerWrapped        @ 0x82540FB8
//
// 16-bit frame numbers wrap modulo 2^16; KU16_INVALID_FRAME (0xFFFF) is reserved
// and asserted against on entry. Store-for-store faithful to the X360 asm.

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameShared\\GameClasses\\Network/Packeting/Messages/CgsMessage.h".

namespace CgsNetwork
{
    const u16 KU16_HALF_OF_FRAMES = 32768;

    // ---- GetFrameDiffWrapped16 @ 0x82580760 -----------------------------------
    // Smallest wrapped distance between two frames, treating them as a ring of
    // 65535 (the 0xFFFF sentinel is excluded). Returns min(|forward|-1, |back|)
    // exactly as the asm computes it.
    u16 GetFrameDiffWrapped16(u16 lu16FrameA, u16 lu16FrameB)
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

    // ---- UInt16IsLargerOrEqualWrapped @ 0x82540F28 ----------------------------
    // True when lu16A is "ahead of or equal to" lu16B on the wrapped ring, i.e.
    // the unsigned forward distance (lu16A - lu16B) is in the near half.
    bool UInt16IsLargerOrEqualWrapped(u16 lu16A, u16 lu16B)
    {
        CGS_ASSERT_AT(lu16A != KU16_INVALID_FRAME,
            "lu16A != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 522 /* ARTIST 0x82540F54 */);

        CGS_ASSERT_AT(lu16B != KU16_INVALID_FRAME,
            "lu16B != KU16_INVALID_FRAME", CGS_ARTIST_CGSMESSAGE_H_FILE, 523 /* ARTIST 0x82540F7C */);

        return static_cast<u16>(lu16A - lu16B) < KU16_HALF_OF_FRAMES;
    }

    // ---- UInt16IsLargerWrapped @ 0x82540FB8 -----------------------------------
    // Strict version: equal frames are not "larger".
    bool UInt16IsLargerWrapped(u16 lu16A, u16 lu16B)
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
}
