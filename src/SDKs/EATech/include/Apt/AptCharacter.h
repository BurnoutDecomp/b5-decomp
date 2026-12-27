#pragma once

// ===========================================================================
// EATech Apt -- AptCharacter: the base of the whole .apt character hierarchy.
//
// Every entry in an AptCharacterAnimation's character table is an AptCharacter
// (or a type-tagged subclass). The runtime instances (AptCIH / the AptRenderItem
// family) all hang off it. SHAPE + BODIES from the PS3 EXTERNAL ELF:
//   AptCharacter::GetRefCount               @0x7DEDDC
//   AptCharacter::AddCharacterReference     @0x7E39D8
//   AptCharacter::ReleaseCharacterReference @0x80F2B0
//   AptCharacter::ReleaseAnimationFile      @0x80F204
//   AptCharacter::SetupCharacter            @0x80E894 (post-Fixup per-character init)
//
// ARTIST base layout: four 32-bit fields, no virtual table.
//   +0  mnType          the character tag (the AptCharacterAnimation::Fixup switch:
//                       1, 2, 3, 5, 7, 9, 0xA -> shape/sprite/text/movie/font/...);
//                       subclasses add type-specific fields after the base.
//   +4  mpFixupLink     wired during Fixup to a character-table pointer (a
//                       back-link).
//   +8  mnRefAndFlags   PACKED: high 16 bits = reference count (Add/Release mutate
//                       it with the lwarx/stwcx. +/-0x10000 idiom), low 16 bits =
//                       per-type flags (SetupCharacter twiddles these). The packed
//                       arithmetic is endian-independent on the full 32-bit word;
//                       only halfword *addressing* would be endian-specific, so we
//                       operate on the whole word.
//   +12 mpAnimationFile the owning .apt's AptFilePtr (a counted AptFile*); released
//                       by ReleaseAnimationFile/SetupCharacter.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include <cstddef>   // offsetof (the layout static_asserts below)
#include "SDKs/EATech/include/Apt/AptExport.h"
#include <xtl.h>
#include "types.hpp"

#include "SDKs/EATech/include/Apt/AptSharedPtr.h"   // AptFilePtr
class AptRenderingContext;
enum AptMaskRenderOperation ;

struct AptCharacter
{
    int32_t           mnType;
    AptCharacter*     mpFixupLink;
    union
    {
        volatile uint32_t mnRefAndFlags;
        struct
        {
            uint16_t          mnRenderRefCount;   // ARTIST high halfword at +8
            // The low halfword at +0xA holds bit fields that depend on the type: SetupCharacter reads the halfword again
            // between two of them (0x82AFE5C4, 0x82AFE5D4, 0x82AFE5E0), and every test of one field against 1 is the
            // masked compare 0x82AFE630..0x82AFE634. No build names them.
            union
            {
                uint16_t mnFlags;
                struct   // a shape (type 1)
                {
                    uint16_t mbBindImages : 1;     // its movie's images are bound when it is drawn
                    uint16_t mnShapeFlags : 15;
                };
                struct   // an image (type 7)
                {
                    uint16_t mbTextureLoaded : 1;
                    uint16_t mbTextureBound : 1;   // bound by the file that imports it
                    uint16_t mnImageFlags : 14;
                };
            };
        };
    };
    AptFilePtr        mpAnimationFile;

    // Reference count = the high 16 bits of mnRefAndFlags. @0x7DEDDC
    APT_EXPORT uint32_t GetRefCount() const;

    // Atomically bump / drop the character reference count (high 16 bits). When
    // ReleaseCharacterReference drops it to zero it releases the animation file.
    // The native constructor and setter inline the halfword check and atomic add
    // at 0x82ADA86C and 0x82AE07EC.
    __forceinline void AddCharacterReference() const
    {
        AptCharacter* pCharacter = const_cast<AptCharacter*>(this);
        if (mnRenderRefCount >= 0xFFFFu)
            pCharacter->mnRenderRefCount = 0xFFFFu;
        _InterlockedExchangeAdd(reinterpret_cast<volatile long*>(&pCharacter->mnRefAndFlags), 0x10000);
    }

    void ReleaseCharacterReference() const
    {
        AptCharacter* pCharacter = const_cast<AptCharacter*>(this);
        const unsigned long nPrevious = _InterlockedExchangeAdd(
            reinterpret_cast<volatile long*>(&pCharacter->mnRefAndFlags), -0x10000);
        const unsigned long nCurrent = nPrevious - 0x10000u;
        if ((nCurrent & 0xFFFF0000u) == 0)
            ReleaseAnimationFile();
    }

    // Release mpAnimationFile (AptSharedPtr DecRef/Delete) and null it. @0x80F204
    void ReleaseAnimationFile() const;

    // Post-Fixup per-character init: drop the animation-file ref, clear the count,
    // and set the type-specific low-16 flags. @0x80E894
    void SetupCharacter();

    // Draw a shape character's geometry. @0x810E74 -- for a plain shape (mnType
    // == 1, no imported sub-characters) it hands the shape to the host rasterizer
    // hook; the imported-sub-character resolution path is deferred (see the .cpp).
    void render(AptRenderingContext* pCtx, AptMaskRenderOperation eOp, int nTick);

    // AptCharacter::GetBoundingRect: a shape / static-text character expands the accumulator by its authored bounds.
    // ARTIST keeps no out-of-line copy (AptCIH::GetBoundingRect 0x82AE2B30 expands the type 1 / type 10 test at
    // 0x82AE2BF4..0x82AE2C3C), so the unity inlines it from this definition.
    void GetBoundingRect(AptRenderingContext* pRenderingContext, const struct AptMatrix* pMatrix, struct AptRect* pRect) const;
};

// ARTIST Fixup/SetupCharacter access these slots in the resident character record.
CGS_STATIC_ASSERT((offsetof(AptCharacter, mnType) == 0x00), "ARTIST character type");
CGS_STATIC_ASSERT((offsetof(AptCharacter, mpFixupLink) == 0x04), "ARTIST character backlink");
CGS_STATIC_ASSERT((offsetof(AptCharacter, mnRefAndFlags) == 0x08), "ARTIST character references");
CGS_STATIC_ASSERT((offsetof(AptCharacter, mpAnimationFile) == 0x0C), "ARTIST character file");
CGS_STATIC_ASSERT((sizeof(AptCharacter) == 0x10), "ARTIST character header");
