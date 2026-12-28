// =====================================================================================
// rw::audio::core::LowPassButterworth bodies -- the low-pass Butterworth plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch (decode report
// progress/scratch_dossiers/gainfader_lowpassbutterworth_decode_codex.md).
//   GetPlugInDescRunTime         @0x82B97BF0 -- returns the registered "LowPassButterworth" record
//   GetSize                      @0x82B9E4B0 -- Butterworth::GetSize(channels) + header span
//   CreateInstance               @0x82BA2FA0 -- store-for-store
//   Process                      @0x82B97C00 -- branch-for-branch
//   `vector deleting destructor' @0x82BA1908 -- reinstall base vtable, conditional free
// See plugins/LowPassButterworth.h for the layout and the four divergences from the
// committed HighPassButterworth mirror.
// =====================================================================================

#include "rw/audio/core/plugins/LowPassButterworth.h"
#include "rw/audio/core/PlugIn.h"  // PlugInDescRunTime (the real descriptor record)
#include "rw/audio/core/Mixer.h"   // the process context (mpFormat -> mfSampleRate)

#include <cstddef> // offsetof (the host header span in GetSize)

namespace rw
{
namespace audio
{
namespace core
{

// off_8217F444 -- the LowPassButterworth v-table installed at construction; off_820AA810 --
// the base PlugIn v-table the deleting destructor reinstalls. Opaque data symbols in the
// XEX; modelled as honest placeholders so the bodies link without fabricating contents.

// off_82F8D24C -- the "LowPassButterworth" runtime descriptor, REAL (its 52 bytes were
// re-read from the XEX by the decode: 'LPB0', type 4, 0 ctor params, 3 attributes, 0 events).
ChannelMapPair LowPassButterworth::sChannelMaps[] = {
    { CHANNELMAPVALUE_STANDARD, CHANNELMAPVALUE_SAMEASINPUT },
    { CHANNELMAPVALUE_TERMINATOR, CHANNELMAPVALUE_TERMINATOR }
};

ParameterDescRunTime LowPassButterworth::sParameterDescRunTime[] = {
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.0, 96000.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 1.0, 4.0, 0 },
    { PARAMETERDIRECTION_INPUT, PARAMETERTYPE_FLOAT32, 0.1f, 2.0, 0 }
};

PlugInDescRunTime LowPassButterworth::sPlugInDescRunTime = {
    "LowPassButterworth",
    reinterpret_cast<void *>(&LowPassButterworth::GetSize),        // @0x82B9E4B0
    &LowPassButterworth::CreateInstance, // @0x82BA2FA0
    0,
    reinterpret_cast<void *>(&LowPassButterworth::Process),        // @0x82B97C00
    sChannelMaps,
    sParameterDescRunTime,
    0, 0,
    0,
    0x4C504230u,       // 'LPB0'
    4, 0, 3, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B97BF0 -- return &off_82F8D24C.
// -------------------------------------------------------------------------------------
PlugInDescRunTime *LowPassButterworth::GetPlugInDescRunTime()
{
    return &sPlugInDescRunTime;
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B9E4B0
//   return Butterworth::GetSize(config->outputChannels) + 0x60;
//
// The factory passes the stage config to both Butterworth size hooks. The
// channel count at +0x08 sizes the kernel after the plug-in header.
// -------------------------------------------------------------------------------------
u32 LowPassButterworth::GetSize(PlugInConfig *config)
{
    return Butterworth::GetSize(config->outputChannels)
        + sizeof(LowPassButterworth);
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA2FA0 -- placement-init. Seeds the three design attributes and the
// cutoff-history guard, lays the embedded Butterworth kernel out over mButterworth
// (recording its relative offset), then folds this node's decay-tail delta into the owning
// voice's accumulator and parks its own mDecaySamples at 450. Returns 1 (the asm loads
// r3 = 1; it does NOT return self).
// -------------------------------------------------------------------------------------
bool LowPassButterworth::CreateInstance(PlugIn *pPlugIn, void * /*pConstructorParams*/)
{
    LowPassButterworth *const self = static_cast<LowPassButterworth *>(pPlugIn);
    Initialize(self, reinterpret_cast<uintptr_t>(self->mAttribute) - reinterpret_cast<uintptr_t>(self));

    self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 = 96000.0f;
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
// Process @0x82B97C00 -- the mirror of the high-pass body with the band sense inverted.
// r5 (discontinuity) is unused; every exit returns BUFFERSTATUS_AVAILABLE (1).
//
// BELOW the high guard the filter runs: the cutoff is clamped UP into the low guard band,
// the cascade is redesigned when any of the three parameters changed, and the frame is
// filtered. ABOVE it the filter is bypassed entirely -- no Filter call and no buffer swap,
// so the frame passes through untouched -- with the running state flushed on the first frame
// that leaves the band.
// -------------------------------------------------------------------------------------
BufferStatus LowPassButterworth::Process(PlugIn *pPlugIn, Mixer *pMixer, bool /*discontinuity*/)
{
    LowPassButterworth *const self = static_cast<LowPassButterworth *>(pPlugIn);
    Butterworth *const butterworth = reinterpret_cast<Butterworth *>(
        reinterpret_cast<char *>(self) + self->mButterworthOffset);

    const f32 sampleRate = pMixer->mpFormat->mfSampleRate;
    const f32 nyquist = sampleRate * 0.5f;
    const f32 lowGuard = nyquist * 0.01f; // 0x82002138
    const f32 highGuard = nyquist - lowGuard;

    if (self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 > highGuard)
    {
        // Out of band: flush the running state on the first frame that leaves it.
        if (self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 <= highGuard)
            butterworth->ClearBuffer();
        self->mAttributePrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 = self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32;
    }
    else
    {
        if (self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 < lowGuard)
            self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 = lowGuard;

        // ARTIST reads the cutoff again for the call (0x82B97CC8): the comparison reads both tables through pointers. The names are ours.
        Attribute_t *const pAttribute = self->mAttribute;
        Attribute_t *const pPrevious = self->mAttributePrevious;
        if (pAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32 != pPrevious[ATTRIBUTE_CUTOFFFREQUENCY].f32 ||
            pAttribute[ATTRIBUTE_FILTERORDER].f32 != pPrevious[ATTRIBUTE_FILTERORDER].f32 ||
            pAttribute[ATTRIBUTE_PARAM3].f32 != pPrevious[ATTRIBUTE_PARAM3].f32)
        {
            butterworth->CalculateFilterCoefficients(
                self->mAttribute[ATTRIBUTE_CUTOFFFREQUENCY].f32,
                static_cast<u32>(self->mAttribute[ATTRIBUTE_FILTERORDER].f32), sampleRate,
                Butterworth::KFILTER_LOWPASS, self->mAttribute[ATTRIBUTE_PARAM3].f32);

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
