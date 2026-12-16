#include "SDKs/EATech/include/Apt/AptPseudoData.h"

// ARTIST @0x82AD9910: conditional captures from the resident place command.
AptPseudoData_t::AptPseudoData_t(const AptPlaceObjectInfo_t* lpSource,
                                 s16                          li16CharacterId,
                                 void*                        lpData)
{
    // ARTIST addi r11,r4,4: the body immediately follows the tag.
    const AptPlaceObjectBody_t* const lpBody = lpSource->GetBody();

    // The frame / clip-depth word (two 16-bit bitfields, see the header) is stored first (0x82AD9914), the
    // record's flags are re-read from the command at each test (0x82AD9918, 0x82AD992C, 0x82AD9944, ...).
    mnFrameCreated  = li16CharacterId;
    muxFlags        = lpBody->muxFlags;
    mpData          = lpData;
    // ARTIST LWZ command+0x38, then STH snapshot+0x1A.
    mnClipDepth     = lpSource->GetBody()->miClipDepth;

    // The snapshot borrows the resident record's words as untyped pointers (ARTIST 0x82AD9930..0x82AD9954
    // stores the record addresses, +0x0C and +0x24); the record is const here only through the command.
    mpMatrix         = (lpBody->muxFlags & 0x04u)
                           ? const_cast<f32*>(lpBody->maMatrix)
                           : 0;
    // Same borrowed untyped word for the colour record (+0x24, ARTIST 0x82AD9940..0x82AD9954).
    mpColorTransform = (lpBody->muxFlags & 0x08u)
                           ? const_cast<AptUint32CXForm*>(&lpBody->maColorTransform)
                           : 0;
    // Borrow the same resident authored handler block as initial placement.
    mpClipActions = (lpBody->muxFlags & 0x80u) ? lpBody->mpClipActions : 0;
    mfRatio           = (lpBody->muxFlags & 0x10u) ? lpBody->mfRatio             : 0.0f;
}
