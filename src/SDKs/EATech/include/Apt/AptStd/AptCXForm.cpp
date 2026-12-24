// XDK size optimization matches ARTIST at 0x82AE2338 and 0x82AE1818.
#if defined(_XBOX) && defined(_MSC_VER)
#endif

#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"

#include <cstring>   // memcpy
#include <new>       // ::operator delete

// ===========================================================================
// AptCXForm copy / construction.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   AptCXForm::AptCXForm                @ 0x82AE2338  (copy ctor)
//   AptCXForm::AptFloatArrayCXFormCopy  @ 0x82AD5C60
//   AptCXForm::AptUint32CXFormCopy      @ 0x82ADC340
//
// SHAPE is the PC DecFIGS DWARF layout (see AptCXForm.h): two 20-byte colour
// helpers (vptr + float[4] ARGB), AptCXForm == 40 bytes.
// ===========================================================================

// Bitwise copy of another AptCXForm over this one. The X360 copy ctor's only
// real call is memcpy(this, src, 40); this method is that flat copy.
void AptCXForm::AptCXFormCopy(const AptCXForm* pCXForm)
{
    if ( pCXForm )
    {
        memcpy(this, pCXForm, sizeof(AptCXForm));   // 40 bytes
    }
}

// Copy from a flat ARGB-as-floats record: scale channels from mafScale,
// translate channels from mafTranslate (X360 @0x82AD5C60 dword copy).
void AptCXForm::AptFloatArrayCXFormCopy(const AptFloatArrayCXForm* pCXForm)
{
    if ( pCXForm )
    {
        scale.CopyFromFloatArray(pCXForm->mafScale);
        translate.CopyFromFloatArray(pCXForm->mafTranslate);
    }
}

// Copy from a packed-ARGB record: unpack each u32 to four clamped float
// channels in ARGB order (X360 @0x82ADC340).
void AptCXForm::AptUint32CXFormCopy(const AptUint32CXForm* pCXForm)
{
    if ( pCXForm )
    {
        const u32 luScale     = pCXForm->muScaleArgb;
        const u32 luTranslate = pCXForm->muTranslateArgb;

        // The scale bytes go through 0..1 and back (0x82010C1C, 0x82010C20).
        f32 lfValue;
        lfValue = static_cast<f32>((luScale >> 24) & 0xFFu) * (1.0f / 255.0f);
        scale.SetValuef(AptColorHelper::Alpha, lfValue * 255.0f);
        lfValue = static_cast<f32>((luScale >> 16) & 0xFFu) * (1.0f / 255.0f);
        scale.SetValuef(AptColorHelper::Red, lfValue * 255.0f);
        lfValue = static_cast<f32>((luScale >> 8) & 0xFFu) * (1.0f / 255.0f);
        scale.SetValuef(AptColorHelper::Green, lfValue * 255.0f);
        lfValue = static_cast<f32>(luScale & 0xFFu) * (1.0f / 255.0f);
        scale.SetValuef(AptColorHelper::Blue, lfValue * 255.0f);
        translate.SetValuef(AptColorHelper::Alpha, static_cast<f32>((luTranslate >> 24) & 0xFFu));
        translate.SetValuef(AptColorHelper::Red, static_cast<f32>((luTranslate >> 16) & 0xFFu));
        translate.SetValuef(AptColorHelper::Green, static_cast<f32>((luTranslate >> 8) & 0xFFu));
        translate.SetValuef(AptColorHelper::Blue, static_cast<f32>(luTranslate & 0xFFu));
    }
}

// Copy constructor: default-construct (sets the two vptrs + zeroes the eight
// channels), then flat-copy the source over the top when one is supplied.
// Mirrors the X360 ctor @0x82AE2338.
AptCXForm::AptCXForm(AptCXForm* pCXForm)
    : scale()
    , translate()
{
    if ( pCXForm )
    {
        memcpy(this, pCXForm, sizeof(AptCXForm));   // 40 bytes
    }
}

AptCXForm::AptCXForm(AptFloatArrayCXForm* pFloatCXForm)
    : scale()
    , translate()
{
    AptFloatArrayCXFormCopy(pFloatCXForm);
}

AptCXForm::AptCXForm(AptUint32CXForm* pUintCXForm)
    : scale()
    , translate()
{
    AptUint32CXFormCopy(pUintCXForm);
}

// ===========================================================================
// Compiler-generated deleting-destructor thunks.
//
// Each is the MSVC `... deleting destructor` for one ColorHelper type. The
// X360 bodies are byte-identical in shape (only the address and the MSVC
// "vector" vs "scalar" spelling differ):
//
//     *this = off_82145590;        // restore the AptColorHelper base vtable
//     if (flags & 1)               // hidden second arg, bit0
//         operator delete(this);   // GLOBAL operator delete
//     return this;
//
// off_82145590 is the shared AptColorHelper vtable; all three thunks restore
// the SAME vtable because the derived helpers add no data and no member
// cleanup -- the four float channels are trivial, so the destructor proper
// does no work and only the conditional free remains. Modeled here as the
// trivial destruct (a no-op for plain floats) followed by the conditional
// `::operator delete(this)`.
// ===========================================================================

// AptColorHelper::`vector deleting destructor' @ 0x82AD4938.
void* AptColorHelper::VectorDeletingDestructor(char flags)
{
    if (flags & 1)              // clrlwi. r10, r4, 31; beq ...
    {
        ::operator delete(this);
    }
    return this;
}

// AptColorHelperScale::`scalar deleting destructor' @ 0x82AE1818.
void* AptColorHelperScale::ScalarDeletingDestructor(char flags)
{
    if (flags & 1)
    {
        ::operator delete(this);
    }
    return this;
}

// AptColorHelperTranslate::`scalar deleting destructor' @ 0x82AE1860.
void* AptColorHelperTranslate::ScalarDeletingDestructor(char flags)
{
    if (flags & 1)
    {
        ::operator delete(this);
    }
    return this;
}
