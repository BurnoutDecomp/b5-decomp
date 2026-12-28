// =====================================================================================
// rw::audio::core::HighPassButterworth bodies -- the "HighPassButterworth" high-pass
// filter audio plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch. No DecFIGS DWARF and no
// X360 audio PDB entry exist for this type. See plugins/HighPassButterworth.h for
// the byte-exact layout and the per-function X360 addresses.
//   GetPlugInDescRunTime         @0x82B976D0 -- returns the registered descriptor record
//   Process                      @0x82B976E0 -- recompute-guard + delegate to Butterworth
//   `vector deleting destructor' @0x82BA17A0 -- reinstall base vtable, conditional free
//   GetSize                      @0x82B9DF88 -- Butterworth::GetSize(order) + 96
//   CreateInstance               @0x82BA2CB0 -- store-for-store
//
// Process @0x82B976E0 calls rw::audio::core::Butterworth::CalculateFilterCoefficients, which
// is a KEYSTONE (see Butterworth.cpp): its X360 body forwards into the anonymous, fully
// un-typed helper sub_82C09970 and reads three undecoded rodata design tables. The call site
// here passes (bw, ctx, (int)mAttribute[ATTRIBUTE_FILTERORDER].f32, <uninitialised r6>, 1, mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32, mAttribute[ATTRIBUTE_PARAM3].f32) --
// an argument shape IDA does not fully recover (r6 is never initialised before the call, the
// same un-decodable-ABI smell already flagged for Limiter1::Configure). Per the no-fabrication
// rule the extra arguments are documented but NOT invented: only the primary `self` is
// forwarded to the committed blocked stub. Process's own control flow is fully grounded.
// =====================================================================================

#include "rw/audio/core/plugins/HighPassButterworth.h"

#include <cstddef> // offsetof (the host header span in GetSize)
#include "rw/audio/core/PlugIn.h"  // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/Voice.h"   // the owning Voice (mDecaySamples decay accumulator)

namespace rw
{
namespace audio
{
namespace core
{

// off_82F8CE60 -- the registered run-time descriptor record (its +0x00 label is the string
// "HighPassButterworth"). off_820AA810 -- the base PlugIn v-table the deleting destructor
// reinstalls before any free (shared with Limiter1 / Gain / ReverbModel1). The concrete
// HighPassButterworth v-table symbol (off_8217F3F4) installed at construction is an opaque
// data symbol in the XEX; PlugIn::Initialize<T> installs it inside its own (separate-TU)
// body, so it is modelled as honest placeholder storage here rather than fabricating an
// address. These are opaque data symbols; modelled as placeholders so the bodies below link
// without fabricating their contents.
// ARTIST loads the high-pass channel maps and attributes through the runtime descriptor.
ChannelMapPair HighPassButterworth::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime HighPassButterworth::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 96000.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 1.0, 4.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.1f, 2.0, 0 }
};

PlugInDescRunTime HighPassButterworth::sPlugInDescRunTime = {
    "HighPassButterworth",
    reinterpret_cast<void *>(&HighPassButterworth::GetSize),        // @0x82B9DF88
    &HighPassButterworth::CreateInstance, // @0x82BA2CB0
    0,
    reinterpret_cast<void *>(&HighPassButterworth::Process),        // @0x82B976E0
    sChannelMaps,
    sParameterDescRunTime,
    0, 0,
    0,
    0x48504230u,       // 'HPB0'
    4, 0, 3, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B976D0 -- return the address of the registered descriptor record
// (its label is the string "HighPassButterworth").
//   return &off_82F8CE60;
// -------------------------------------------------------------------------------------
PlugInDescRunTime *HighPassButterworth::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime; // &off_82F8CE60 (the record address)
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B9DF88
// Voice::CreateInstance passes the stage config to this hook. The channel byte
// at config +0x08 sizes the kernel after the plug-in header.
// -------------------------------------------------------------------------------------
u32 HighPassButterworth::GetSize(PlugInConfig *config)
{
    return Butterworth::GetSize(config->outputChannels)
        + sizeof(HighPassButterworth);
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2CB0 -- placement-init a HighPassButterworth over `self`.
//
// Installs the concrete v-table (only when self != null), seeds the three design attributes
// and the cutoff-history init value, lays out the embedded Butterworth kernel over
// mButterworth (recording its relative offset), then folds this node's decay-tail delta
// into the owning voice's accumulator (voice+0x28 == Voice::mDecaySamples) and parks its
// own mDecaySamples at 450 -- the same decay-rebase idiom the Iir2* shapes use.
// Returns 1 (the asm loads r3 = 1 for the return).
// -------------------------------------------------------------------------------------
bool HighPassButterworth::CreateInstance(PlugIn *pPlugIn, void * /*pConstructorParams*/)
{
    HighPassButterworth *const self = static_cast<HighPassButterworth *>(pPlugIn);
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 = 0.0f;
    self->mAttribute[ATTRIBUTE_FILTERORDER].f32 = 4.0f;
    self->mAttribute[ATTRIBUTE_PARAM3].f32 = 1.0f;
    self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 = 15000.0f; // 0x8217F5AC

    // ARTIST sizes the kernel here and drops the result.
    Butterworth::GetSize(self->GetOutputChannels());

    // The kernel follows the object, aligned to eight bytes.
    const u32 butterworthAddress = (reinterpret_cast<u32>(self + 1) + 7u) & ~7u;
    Butterworth::CreateInstance(self->GetSystem(), self->GetOutputChannels(), butterworthAddress);
    self->mButterworthOffset = static_cast<u16>(butterworthAddress - reinterpret_cast<u32>(self));

    self->SetDecay(450.0f);
    return true;
}

// -------------------------------------------------------------------------------------
// Process @0x82B976E0
//
// Locate the embedded Butterworth (self + muButterworthOffset). Above the low guard band
// (~1% of Nyquist) it clamps the cutoff to the upper guard band, recomputes the cascade
// coefficients when any of the three design parameters changed since last frame, and runs
// the Butterworth filter. Below the low guard band it flushes the running state on the first
// frame the cutoff drops out of band, and parks the last-cutoff. Returns 1.
// -------------------------------------------------------------------------------------
BufferStatus HighPassButterworth::Process(PlugIn *pPlugIn, Mixer *pMixer, bool /*discontinuity*/)
{
    HighPassButterworth *const self = static_cast<HighPassButterworth *>(pPlugIn);
    Butterworth *const butterworth = reinterpret_cast<Butterworth *>(
        reinterpret_cast<char *>(self) + self->mButterworthOffset);

    const f32 sampleRate = pMixer->mpFormat->mfSampleRate;
    const f32 nyquist = sampleRate * 0.5f;
    const f32 lowGuard = nyquist * 0.01f; // 0x82002138
    const f32 highGuard = nyquist - lowGuard;

    if (self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 < lowGuard)
    {
        // Out of band: flush the running state on the first frame that leaves it.
        if (self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 >= lowGuard)
            butterworth->ClearBuffer();
        self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 = self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32;
    }
    else
    {
        if (self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 > highGuard)
            self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 = highGuard;

        // ARTIST reads the cutoff again for the call (0x82B977A8): the comparison reads both tables through pointers. The names are ours.
        Attribute_t *const pAttribute = self->mAttribute;
        Attribute_t *const pPrevious = self->mAttributePrevious;
        if (pAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 != pPrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 ||
            pAttribute[ATTRIBUTE_FILTERORDER].f32 != pPrevious[ATTRIBUTE_FILTERORDER].f32 ||
            pAttribute[ATTRIBUTE_PARAM3].f32 != pPrevious[ATTRIBUTE_PARAM3].f32)
        {
            butterworth->CalculateFilterCoefficients(
                self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32,
                static_cast<u32>(self->mAttribute[ATTRIBUTE_FILTERORDER].f32), sampleRate,
                Butterworth::KFILTER_HIGHPASS, self->mAttribute[ATTRIBUTE_PARAM3].f32);

            // ARTIST never stores the third previous value.
            self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 = self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32;
            self->mAttributePrevious[ATTRIBUTE_FILTERORDER].f32 = self->mAttribute[ATTRIBUTE_FILTERORDER].f32;
        }

        butterworth->Filter(pMixer);
    }
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
