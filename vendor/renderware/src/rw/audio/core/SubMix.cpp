// =====================================================================================
// rw::audio::core::SubMix bodies -- the named mix-bus plug-in.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/branch (decode report
// progress/scratch_dossiers/submix_decode_codex.md). The vendor submix.h supplies the
// authoritative names and matches the ARTIST layout field for field.
//   GetPlugInDescRunTime  @0x82B9C370 -- returns the registered "SubMix" descriptor
//   GetSize               @0x82B982F0 -- console 0x90; host sizeof
//   CreateInstance        @0x82BA4680 -- store-for-store
//   CreateInstanceHandler @0x82B9C380 -- the deferred registry push
//   Process               @0x82B9C480 -- branch-for-branch
//   ReleaseEvent          @0x82BA0C18 -- drain / unlink / free (vt[0]; the destructor here)
// See SubMix.h for the layout.
//
// This TU REPLACES SubMix_statics.cpp, whose banner described itself as temporary link
// closure: the two statics it defined are defined here now, and the list is no longer
// permanently empty because the real create handler pushes into it.
// =====================================================================================

#include "rw/audio/core/SubMix.h"
#include "rw/audio/core/Mixer.h"      // the process context + SampleBuffer
#include "rw/audio/core/MixKernels.h" // DeClick

#include <cstddef> // offsetof (the node-to-owner conversion)
#include <xtl.h>
#include <cstring> // std::memcpy / std::memset (the X360 XMemCpy / XMemSet)

namespace rw
{
namespace audio
{
namespace core
{

// The two by-name registry statics (ARTIST off_8327EE68 / dword_8327EE00). Both live in
// BSS on the console and are therefore zero-initialised -- there are no raw bytes in the
// XEX to quote for them, which is why the decode marks their initial values as the static
// initialization contract rather than a recovered word.
ListDStack SubMix::sSubMixList;
ListDNode *SubMix::spSubMixNextNode = 0;

// The allocation tag string the console passes to System::Alloc (rodata @0x8217B098,
// re-read byte-for-byte from the XEX at file_off 0x17E098).
static const char KSZ_SUBMIX_BUFFER_TAG[] = "rw::audio::core::SubMix::mpSubMixBuffer";

enum { KI_FRAME_SAMPLES = 256 };   // MIXER_FRAME_SIZE
enum { KI_BUFFER_ALIGN = 128 };

// off_82F902E0 -- the "SubMix" runtime descriptor, REAL (its 52 bytes were re-read from
// the XEX by the decode: 'Sub0', type 4, ONE constructor parameter, 0 attributes,
// 0 events). Metadata FLAG'd null per the descriptor-wave convention.
static PlugInDescRunTime g_SubMixDesc = {
    "SubMix",
    reinterpret_cast<void *>(&SubMix::GetSize),              // @0x82B982F0
    &SubMix::CreateInstance,    // @0x82BA4680
    0,
    reinterpret_cast<void *>(&SubMix::Process),              // @0x82B9C480
    0, 0, 0, 0,
    0,
    0x53756230u,       // 'Sub0'
    4, 1, 0, 0, 0, 0,
    0
};

// -------------------------------------------------------------------------------------
// GetPlugInDescRunTime @0x82B9C370 -- return &off_82F902E0.
// -------------------------------------------------------------------------------------
char **SubMix::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_SubMixDesc);
}

// -------------------------------------------------------------------------------------
// GetSize @0x82B982F0 -- li r3, 0x90 ; blr
// -------------------------------------------------------------------------------------
int SubMix::GetSize()
{
    // X360-LITERAL TRAP (the stage-carve audit): the console immediate includes 4-byte
    // pointers and under-allocates the derived host object -- GetSize is the stage
    // factory's allocation stride, so return host sizeof.
    return static_cast<int>(sizeof(SubMix));   // X360: li r3, 0x90 (144)
}

// -------------------------------------------------------------------------------------
// CreateInstance @0x82BA4680 -- allocate the bus's accumulation buffer, copy its name, and
// queue the deferred registry push.
//
// The registry insert is DEFERRED rather than done here because the list is walked by the
// audio thread; the command ring is the engine's serialisation point.
// -------------------------------------------------------------------------------------
bool SubMix::CreateInstance(PlugIn* instance, void* context)
{
    SubMix* self = static_cast<SubMix*>(instance);
    ::new (static_cast<void*>(self)) SubMix;                  // the v-table and the empty send list (0x82BA46A4 / A8)
    const ConstructorParams* params = static_cast<const ConstructorParams*>(context);

    // Unconditional, and BEFORE the params test.
    self->mSubMixAdded = 0;                                   // stb +0x8C

    // ⚠️ The name copy is UNBOUNDED: the console copies bytes through the NUL into a
    // 64-byte buffer with no length check, so a name of 64 characters or more overflows.
    // Reproduced faithfully -- adding a bound here would be a silent behavioural
    // divergence, and the only caller supplies short literal bus names.
    if (params)
    {
        const char *lpSrc = params->pName;
        char *lpDst = self->mName;
        while ((*lpDst++ = *lpSrc++) != '\0')
            ;
    }
    else
    {
        self->mName[0] = '\0';                                // the null-params arm
    }

    // The bus buffer: 256 frames per channel. The console forms this with `rotlwi 10` on
    // the zero-extended channel byte, which IS channels * 1024 -- expressed here as the
    // frame maths it actually is, not as a rotate.
    const u32 luBytes = static_cast<u32>(self->mOutputChannels)
                      * KI_FRAME_SAMPLES * sizeof(f32);
    void *lpBuffer = self->mpSystemUseGetSystemAccessor->Alloc(luBytes, KSZ_SUBMIX_BUFFER_TAG, KI_BUFFER_ALIGN, 0);

    // The store happens on BOTH paths -- the console writes r3 to +0x24 before testing it,
    // so a failed allocation explicitly leaves mpSubMixBuffer null rather than stale.
    self->mpSubMixBuffer = static_cast<f32 *>(lpBuffer);       // stw +0x24
    if (!lpBuffer)
        return false;

    XMemSet(lpBuffer, 0, luBytes);                             // 0x82BA4720

    // Queue the deferred registry push.
    System *lpSystem = self->mpSystemUseGetSystemAccessor;
    const u32 luCursor = lpSystem->muDeferredRingCursor;       // lwz +0x10B8
    Command *lpCommand =
        reinterpret_cast<Command *>(lpSystem->mpDeferredRingBase + luCursor);
    // RECORD STRIDE (X360-literal trap): the console `cursor += 8` is ITS sizeof; the host
    // record is larger because both fields widen, and ExecuteCommands advances by the
    // handler's RETURN -- which returns the same host sizeof. No capacity check exists in
    // this body; faithfully reproduced.
    lpSystem->muDeferredRingCursor =
        luCursor + static_cast<u32>(sizeof(Command));
    lpCommand->handler = &SubMix::CreateInstanceHandler;     // stw +0x00 (@0x82B9C380)
    lpCommand->pObject = self;                                // stw +0x04

    // These clears happen ONLY on the successful path (after the allocation test).
    self->mDeClickRequired = 0;                                // stb +0x8D
    for (int liChannel = 0; liChannel < KI_MAX_CHANNELS; ++liChannel)
        self->mDeClickValueTotal[liChannel] = 0.0f;            // six word zeros +0x34..+0x48

    return true;
}

// -------------------------------------------------------------------------------------
// CreateInstanceHandler @0x82B9C380 -- the deferred replay: push this bus onto the head of
// the global by-name registry and mark it added.
//
// The return value is the RING-CURSOR ADVANCE, not a success code (System::ExecuteCommands
// advances the record pointer by whatever this returns).
// -------------------------------------------------------------------------------------
int SubMix::CreateInstanceHandler(Command *apCommand)
{
    SubMix *lpSelf = static_cast<SubMix *>(apCommand->pObject);

    ListDNode *lpNode = &lpSelf->mSubMixListNode;
    lpNode->pnext = sSubMixList.phead;          // stw head -> node+0x00
    lpNode->pprev = 0;                          // stw 0    -> node+0x04
    if (sSubMixList.phead)
        sSubMixList.phead->pprev = lpNode;      // repair the old head's back-link
    sSubMixList.phead = lpNode;                 // publish the new head
    lpSelf->mSubMixAdded = 1;                   // stb +0x8C

    // The console `li r3, 8` is its own record stride; producer and handler must agree, so
    // both use the HOST sizeof.
    return static_cast<int>(sizeof(Command));
}

// -------------------------------------------------------------------------------------
// Process @0x82B9C480 -- publish the bus.
//
// Everything that feeds this bus (the connected Sends and Routes) has already accumulated
// into mpSubMixBuffer by the time this runs, so Process only has to publish that buffer as
// the voice's output and clear it for the next frame. r5 (discontinuity) is unused; the
// single exit returns BUFFERSTATUS_AVAILABLE (1).
//
// NOTE the swap happens FIRST, before the copy: the destination descriptor becomes the
// published source, and the copy then writes into it. This is an assignment, not an
// accumulation -- the accumulation already happened upstream.
// -------------------------------------------------------------------------------------
BufferStatus SubMix::Process(PlugIn *plugIn, Mixer *mixer, bool)
{
    SubMix *self = static_cast<SubMix *>(plugIn);
    SampleBuffer *output = mixer->mpDstBuffer;
    mixer->SwapBuffers();

    for (u32 channel = 0; channel < self->mOutputChannels; ++channel)
        XMemCpy(output->LockChannel(channel), self->mpSubMixBuffer + KI_FRAME_SAMPLES * channel,
                KI_FRAME_SAMPLES * sizeof(f32));

    if (self->mDeClickRequired)
    {
        DeClick(output, self->mDeClickValueTotal, self->mOutputChannels, KI_FRAME_SAMPLES);
        self->mDeClickRequired = 0;
    }

    XMemSet(self->mpSubMixBuffer, 0, self->mOutputChannels * KI_FRAME_SAMPLES * sizeof(f32));
    return BUFFERSTATUS_AVAILABLE;
}

} // namespace core
} // namespace audio
} // namespace rw
