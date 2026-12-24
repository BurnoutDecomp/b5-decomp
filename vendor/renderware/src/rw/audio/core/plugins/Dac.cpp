// =====================================================================================
// rw::audio::core::Dac -- member-function bodies.
//
// EARenderWare "rwaudio" output plug-in. Reconstructed from BURNOUT_X360_ARTIST.XEX;
// the PowerPC asm is authoritative for every store, and the three exporter-gap bodies
// (StartImmediate / StartHandler / Mix) are decoded from the raw XEX instruction words
// (file_off = 0x3000 + vaddr - 0x82000000, big-endian). Full register-level decode +
// the rodata recovery tables: progress/scratch_dossiers/dac_plugin_decode_codex.md.
// Static names are the X360 audio PDB rw::audio::core::Dac names.
//
// ARTIST owns the XAudio voice, two-packet ring, callbacks and worker when
// the mutable shared-XAudio mode word at 0x8327EE58 is zero.
// =====================================================================================

#include "rw/audio/core/plugins/Dac.h"
#include "rw/audio/core/Mixer.h"           // Mixer / MixerExecuteParams / SampleBuffer
#include "rw/audio/core/CpuLoadBalancer.h" // the CPU-load governor the Dac drives
#include "rw/audio/core/Profiler.h"        // Profiler (spProfiler)

#include <cstring> // memset
#include <xtl.h>   // XMemCpy / XMemSet, the XDK block copy and fill ARTIST calls (0x82B97028, 0x82B97034, 0x82BA26F8)
#include <new> // placement new (the vtable install in the create thunk)
#include <xaudfx.h>
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

CGS_STATIC_ASSERT((sizeof(XAUDIOPACKET) == 0x58), "ARTIST packet stride");
CGS_STATIC_ASSERT((offsetof(XAUDIOPACKET, pContext) == 0x54), "ARTIST packet context");
CGS_STATIC_ASSERT((sizeof(XAUDIOSOURCEVOICEINIT) == 0x5C), "ARTIST voice-init size");

namespace rw
{
namespace audio
{
namespace core
{

CGS_STATIC_ASSERT((sizeof(Dac) == 0x3108), "ARTIST Dac size");
CGS_STATIC_ASSERT((offsetof(Dac, mpXAudioVoice) == 0x40), "ARTIST voice offset");
CGS_STATIC_ASSERT((offsetof(Dac, mpPacketEvent) == 0x304C), "ARTIST event offset");
CGS_STATIC_ASSERT((offsetof(Dac, maPacketDesc) == 0x3050), "ARTIST packet offset");
CGS_STATIC_ASSERT((offsetof(Dac, mXAudioPacketStatus) == 0x3100), "ARTIST packet-state offset");

u32 GetCpuCycle();

// Only 48 kHz is populated (0x8215D010).
const f32 Dac::sPossibleSampleRates[7] = { 48000.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
// Mode to channel count (0x8215D078).
const u8 Dac::sDacModeToChannelMap[MODE_MAX] = { 1, 2, 4, 6, 8, 2 };

// =====================================================================================
// The Dac static cluster (the console .data/.bss block at 0x8327A580..0x8327EE8F and
// the rodata tables; PDB names). Console addresses in the comments.
// =====================================================================================
namespace
{
    // ARTIST dword_8327EE58 is a mutable 32-bit shared-XAudio mode word; its
    // initial image is zero. All four observed consumers are in this TU.
    s32 sProcessingMode = 0;

    // ARTIST 0x82108F08 / 0x82108F38, native XAudio effect table.
    const XAUDIOFXTABLEENTRY sEffects[4] = {
        { 0, XAudioQuerySourceEffectSize, XAudioCreateSourceEffect },
        { 1, XAudioQueryRouterEffectSize, XAudioCreateRouterEffect },
        { 2, XAudioQueryNativeRenderEffectSize, XAudioCreateNativeRenderEffect },
        { 3, XAudioQueryReverbEffectSize, XAudioCreateReverbEffect }
    };
    const XAUDIOFXTABLE sEffectTable = { 4, sEffects };

    // dword_8327A580 -- the Profiler CreateInstance caches (a null fetch fails create).
    Profiler *spProfiler = 0;

    // byte_8327A584 -- a start was requested: XenonDownMix applies the 128-frame
    // up-ramp once, then clears it.
    u8 sStartRequested = 0;

    // byte_8327A585 -- the live output channel count (6 == the 5.1 mode).
    u8 sChannels = 0;

    // byte_8327A586 / byte_8327A589 -- the compacted capability counts.
    u8 sCapNumSampleRates = 0;
    u8 sCapNumModes = 0;

    // byte_8327A587 -- started (the DAC is producing).
    u8 sStarted = 0;

    // byte_8327A588 -- the worker-loop run flag (console: XenonThread's lifetime; PC:
    // set/cleared at the same sites, read by the external fill as its "engine up" gate).
    volatile bool gXenonThreadActive = false; // PDB: volatile bool

    // dword_8327EE04 -- the supported-mode list (capacity 6; entry 0 = mode 3 == 5.1).
    int sCapModes[6] = { 0, 0, 0, 0, 0, 0 };

    // flt_8327EE1C -- the supported-rate list (capacity 7; entry 0 = 48000.0).
    f32 sCapSampleRates[7] = { 0, 0, 0, 0, 0, 0, 0 };

    // 0x8327EE40 -- the static MixerExecuteParams block Mix refills every frame.
    MixerExecuteParams sMixerExecuteParams = { 0.0, 0, 0.0f, 0, 0, 0 };

    // unk_8327EE6C -- the static CPU-load governor (Init at create, Reset at start,
    // Balance at mix/stop).
    CpuLoadBalancer sCpuLoadBalancer;

    // unk_8327D600 -- the interleaved output frame (256 frames x 6 channels of f32 ==
    // 0x1800 bytes): XenonDownMix's destination, the external fill's source.
    f32 sInterleaveBuffer[Mixer::KU_FRAME_SIZE * 6];

    // ARTIST 0x82F8C664: the name of each mode.
    const char *sModeNames[Dac::MODE_MAX] = { "Mono", "Stereo", "Quad", "5.1", "7.1", "Dolby Pro Logic II" };
}

// =====================================================================================
// ReOrderRwAudioCoreToWave @0x82B6B590 -- de-interleave the planar SampleBuffer into
// one interleaved frame in WAVE speaker order. Planar channel k lives at
// mpSamples + muStride * k; the 6-channel map is out {FL,FR,C,LFE,BL,BR} = planar
// {0,2,1,5,3,4} (the rw-core planar order is {FL,C,FR,BL,BR,LFE}). 4- and 2-channel
// maps and the 1-channel copy are the console's other switch arms. A core-namespace
// free function; only ARTIST consumer is XenonDownMix.
// =====================================================================================
f32 *ReOrderRwAudioCoreToWave(f32 *apOut, const SampleBuffer *apBuffer, int aiChannels,
                              int aiFrames)
{
    const u32 luStride = apBuffer->muStride;
    f32 *lpPlanar = apBuffer->mpSamples;

    switch (aiChannels)
    {
    case 6:
    {
        const f32 *lpCh0 = lpPlanar;                 // FL
        const f32 *lpCh1 = lpPlanar + luStride;      // C
        const f32 *lpCh2 = lpPlanar + luStride * 2;  // FR
        const f32 *lpCh3 = lpPlanar + luStride * 3;  // BL
        const f32 *lpCh4 = lpPlanar + luStride * 4;  // BR
        const f32 *lpCh5 = lpPlanar + luStride * 5;  // LFE
        const f32 *lpEnd = lpCh2 + aiFrames;         // the console's loop bound (ch2)
        while (lpCh2 < lpEnd)
        {
            apOut[2] = *lpCh1++;   // C
            apOut[1] = *lpCh2++;   // FR
            apOut[5] = *lpCh4++;   // BR
            apOut[4] = *lpCh3++;   // BL
            apOut[0] = *lpCh0++;   // FL
            apOut[3] = *lpCh5++;   // LFE
            apOut += 6;
        }
        break;
    }
    case 4:
    {
        const f32 *lpCh0 = lpPlanar;
        const f32 *lpCh1 = lpPlanar + luStride;
        const f32 *lpCh2 = lpPlanar + luStride * 2;
        const f32 *lpCh3 = lpPlanar + luStride * 3;
        const f32 *lpEnd = lpCh1 + aiFrames;         // the console's loop bound (ch1)
        while (lpCh1 < lpEnd)
        {
            apOut[1] = *lpCh1++;   // FR
            apOut[3] = *lpCh3++;   // BR
            apOut[2] = *lpCh2++;   // BL
            apOut[0] = *lpCh0++;   // FL
            apOut += 4;
        }
        break;
    }
    case 2:
    {
        const f32 *lpCh0 = lpPlanar;
        const f32 *lpCh1 = lpPlanar + luStride;
        const f32 *lpEnd = lpCh1 + aiFrames;
        while (lpCh1 < lpEnd)
        {
            apOut[1] = *lpCh1++;
            apOut[0] = *lpCh0++;
            apOut += 2;
        }
        break;
    }
    case 1:
        // The console tail-calls XMemCpy(out, planar, 4 * frames).
        for (int li = 0; li < aiFrames; ++li)
            apOut[li] = lpPlanar[li];
        break;
    }
    return apOut;
}

// =====================================================================================
// The 'Dac0' runtime descriptor (off_82F8C7A8; raw words + interpretation in
// plugindesc_layout_codex.md). The create slot is the host thunk below -- the console
// body's FIRST store is the Dac vtable install (`*a1 = off_8217F3C4`), which on the
// host IS the placement-construction of Dac over the generic stage memory (default-
// init: vptrs written, every data member left untouched -- the exact console store).
// Metadata pointers (console 0x82F8C67C/0x82F8C680/0x82F8C780) FLAG'd null per the
// descriptor-wave convention (no committed consumer reads them).
// =====================================================================================
static PlugInDescRunTime g_DacDesc = {
    "Dac",                                            // 0x8215D080
    reinterpret_cast<void *>(&Dac::GetSize),          // @0x82B96CB0
    &Dac::CreateInstance,// @0x82BA24A0
    0,
    reinterpret_cast<void *>(&Dac::Process),          // @0x82B97250
    0, 0, 0, 0,
    0,
    0x44616330u,       // 'Dac0'
    4, 0, 3, 5, 0, 0,
    0
};

// GetPlugInDescRunTime @0x82B96DB8 -- return &off_82F8C7A8.
char **Dac::GetPlugInDescRunTime()
{
    return reinterpret_cast<char **>(&g_DacDesc);
}

// GetSize @0x82B96CB0 -- console `li r3, 0x3108` (the console sizeof(Dac)); the host
// returns the naturally-widened host sizeof (the stage carve the host object is
// placement-constructed into -- the RawPuller2::GetSize convention).
int Dac::GetSize()
{
    return static_cast<int>(sizeof(Dac));
}

// =====================================================================================
// CreateInstance @0x82BA24A0 -- the descriptor's create body. Console store order
// preserved; the XAudio/worker block at the tail is the external-DAC-guarded console
// device creation (see the file header).
// =====================================================================================
bool Dac::CreateInstance(PlugIn *pPlugIn, void * /*pConstructorParams*/)
{
    Dac *self = static_cast<Dac *>(pPlugIn);
    XAUDIOENGINEINIT engineInit = {0};
    XAUDIOSOURCEVOICEINIT sourceVoiceInit = {0};

    Initialize(self, offsetof(Dac, mAttribute));

    self->mpMixer = 0;
    sCpuLoadBalancer.mOverheadAverager.mSlotSwitcher = 0;
    sCpuLoadBalancer.Init(self->mpSystemUseGetSystemAccessor);

    spProfiler = self->mpSystemUseGetSystemAccessor->GetProfiler();
    if (!spProfiler)
        return false;

    self->mpMixer = static_cast<Mixer *>(self->mpSystemUseGetSystemAccessor->Alloc(sizeof(Mixer), 0, 128, 0));
    if (self->mpMixer)
        self->mpMixer = Mixer::Mixer_ctor(self->mpMixer);
    if (!self->mpMixer)
        return false;

    self->mpMixer->mpSystem = self->mpSystemUseGetSystemAccessor;

    sStarted = 0;
    sStartRequested = 0;
    self->mAttribute[ATTRIBUTE_GETLATENCY].f32 = 0.0f;
    sCapNumModes = 0;
    sCapNumSampleRates = 0;
    self->mAttribute[ATTRIBUTE_GETSAMPLERATE].f32 = 48000.0f;
    self->mAttribute[ATTRIBUTE_GETMODE].f32 = MODE_5POINT1;
    sChannels = 6;

    // The one supported mode.
    sCapModes[sCapNumModes] = MODE_5POINT1;
    ++sCapNumModes;

    for (int i = 0; i < 7; ++i)
    {
        if (sPossibleSampleRates[i] > 0.0f)
        {
            sCapSampleRates[sCapNumSampleRates] = sPossibleSampleRates[i];
            ++sCapNumSampleRates;
        }
    }

    // One mix frame of 256 samples paces the system timer.
    System *pSystem = self->mpSystemUseGetSystemAccessor;
    const f32 sampleRate = self->mAttribute[ATTRIBUTE_GETSAMPLERATE].f32;
    const f32 period = 256.0f / sampleRate;
    pSystem->mfSampleRate = sampleRate;
    pSystem->mfSystemTimerPeriod = period;
    pSystem->mTimerManager.mfCallbackTime = period;

    gXenonThreadActive = true;

    if (sProcessingMode == 0)
    {
        engineInit.pEffectTable = &sEffectTable;
        XAudioInitialize(&engineInit);

        sourceVoiceInit.Format.SampleType = XAUDIOSAMPLETYPE_FLOAT;
        sourceVoiceInit.Format.ChannelCount = 6;
        sourceVoiceInit.Format.SampleRate = 48000;
        sourceVoiceInit.MaxPacketCount = 2;
        sourceVoiceInit.MaxPitchShift = 0.0f;
        sourceVoiceInit.pContext = self;
        sourceVoiceInit.Flags = 1;
        sourceVoiceInit.pfnPacketCompletionCallback = &Dac::XenonPacketCompleteCb;
        sourceVoiceInit.pfnProcessCallback = &Dac::XenonProcessCb;
        XAudioCreateSourceVoice(&sourceVoiceInit, &self->mpXAudioVoice);

        XMemSet(self->maPacketDesc, 0, sizeof(self->maPacketDesc));
        for (int i = 0; i < 2; ++i)
        {
            self->maPacketDesc[i].pBuffer = self->mau8PacketPcm[i];
            self->maPacketDesc[i].BufferSize = 0x1800;
            self->maPacketDesc[i].pContext = const_cast<PACKET_STATUS *>(&self->mXAudioPacketStatus[i]);
            self->mXAudioPacketStatus[i] = STATUS_FREE;
        }
        XMemSet(self->mau8PacketPcm, 0, sizeof(self->mau8PacketPcm));
        self->miSubmitPacketIndex = 0;
        self->miWritePacketIndex = 0;
        self->mpPacketEvent = XAudioCreateEvent(FALSE, TRUE);

        {
            EA::Thread::Thread xenonThreadObject;
            EA::Thread::ThreadParameters threadParam;
            threadParam.mnPriority = self->mpSystemUseGetSystemAccessor->miThreadPriority;
            threadParam.mnStackSize = self->mpSystemUseGetSystemAccessor->muThreadStackSize;
            threadParam.mnProcessor = self->mpSystemUseGetSystemAccessor->mucThreadProcessor;
            threadParam.mbSuspended = false;
            threadParam.mpName = "RWAudioCore Dac";
            u32 threadId = reinterpret_cast<u32>(xenonThreadObject.Begin(&Dac::XenonThreadFunc, self, &threadParam,
                EA::Thread::Thread::GetGlobalRunnableFunctionUserWrapper()));
            System::SetRwAudioCoreThreadId(self->mpSystemUseGetSystemAccessor, &threadId);
        }

        XAudioSourceVoice_Start(self->mpXAudioVoice, 0);
    }
    return true;
}

// =====================================================================================
// Event (vt[1]) == EventEvent @0x82BA27F0 -- the engine event entry.
// =====================================================================================
void Dac::EventEvent(int event, void *pParameterBuffer)
{
    System *pSystem = mpSystemUseGetSystemAccessor;

    if (event == EVENT_ENUMERATEMODE)
    {
        EnumerateModeParams *pParams = static_cast<EnumerateModeParams *>(pParameterBuffer);
        pParams->pModeName = sModeNames[static_cast<int>(pParams->mode)];
        pParams->isSupported = 0.0f;
        for (int i = 0; i < sCapNumModes; ++i)
        {
            if (pParams->mode == sCapModes[i])
            {
                pParams->isSupported = 1.0f;
                break;
            }
        }
    }
    else if (event == EVENT_SETMODE)
    {
        SetModeCommand *pCommand = static_cast<SetModeCommand *>(pSystem->GetCommandSlot(sizeof(SetModeCommand)));
        pCommand->handler = &Dac::SetModeHandler;
        pCommand->pObject = this;
        *static_cast<SetModeParams *>(pCommand) = *static_cast<SetModeParams *>(pParameterBuffer);
    }
    else if (event == EVENT_SETSAMPLERATE)
    {
        SetSampleRateCommand *pCommand =
            static_cast<SetSampleRateCommand *>(pSystem->GetCommandSlot(sizeof(SetSampleRateCommand)));
        pCommand->handler = &Dac::SetSampleRateHandler;
        pCommand->pObject = this;
        *static_cast<SetSampleRateParams *>(pCommand) = *static_cast<SetSampleRateParams *>(pParameterBuffer);
    }
    else
    {
        if (event == EVENT_START)
        {
            Command *pCommand = pSystem->GetCommandSlot(sizeof(Command));
            pCommand->handler = &Dac::StartHandler;
            pCommand->pObject = this;
        }
        else
        {
            Command *pCommand = pSystem->GetCommandSlot(sizeof(Command));
            pCommand->handler = &Dac::StopHandler;
            pCommand->pObject = this;
        }
    }
}

// =====================================================================================
// StartImmediate @0x82B96DC8 (raw-XEX recovery) / StopImmediate @0x82B96E38.
// =====================================================================================
void Dac::StartImmediate()
{
    if (!sStarted)
    {
        sStartRequested = 1;   // arms the 128-sample ramp
        if (!sProcessingMode)
        {
            if (mpXAudioVoice)
                XAudioSourceVoice_SetVolume(mpXAudioVoice, 1.0f);
        }
        sStarted = 1;
    }
}

void Dac::StopImmediate()
{
    if (sStarted)
    {
        sStarted = 0;
        if (!sProcessingMode)
        {
            if (mpXAudioVoice)
                XAudioSourceVoice_SetVolume(mpXAudioVoice, 0.0f);
        }
    }
}

// =====================================================================================
// The deferred-command handlers (ExecuteCommands replays; each returns its record's
// HOST sizeof, matching its producer's advance -- console literals 8 / 12).
// =====================================================================================
int Dac::StartHandler(Command *apCommand)   // @0x82B9DCF0 (raw-XEX recovery)
{
    if (!sStarted)
    {
        static_cast<Dac *>(apCommand->pObject)->StartImmediate();
        sCpuLoadBalancer.Reset();
        sCpuLoadBalancer.mOverheadCounter.mCpuCycleStart = GetCpuCycle();
    }
    return static_cast<int>(sizeof(Command));   // console li r3, 8
}

int Dac::StopHandler(Command *apCommand)    // @0x82B9DD48
{
    if (sStarted)
    {
        static_cast<Dac *>(apCommand->pObject)->StopImmediate();
        sCpuLoadBalancer.Balance();
    }
    return static_cast<int>(sizeof(Command));   // console li r3, 8
}

// SetModeHandler @0x82B9DB78 -- pick the best supported mode for the request, walking
// the preference order {3, 2, 1, 0} from the requested mode's own preference slot;
// republish the channel count; bounce the output (stop + start) if live.
int Dac::SetModeHandler(Command *pCommand)
{
    SetModeCommand *pSetModeCommand = static_cast<SetModeCommand *>(pCommand);
    Dac *pDac = static_cast<Dac *>(pSetModeCommand->pObject);

    if (sCapNumModes == 0)
    {
        pDac->mAttribute[ATTRIBUTE_GETMODE].f32 = MODE_STEREO;
    }
    else
    {
        Mode preferredModeOrder[4] = { MODE_5POINT1, MODE_QUAD, MODE_STEREO, MODE_MONO };

        // The requested mode's place in the preference order, the first when it has none.
        bool found = false;
        int start = 0;
        for (int i = 0; i < 4; ++i)
        {
            if (pSetModeCommand->mode == preferredModeOrder[i])
            {
                start = i;
                break;
            }
        }

        for (; start < 4 && !found; ++start)
        {
            for (int j = 0; j < sCapNumModes; ++j)
            {
                if (preferredModeOrder[start] == sCapModes[j])
                {
                    pDac->mAttribute[ATTRIBUTE_GETMODE].f32 = preferredModeOrder[start];
                    found = true;
                    break;
                }
            }
        }

        sChannels = sDacModeToChannelMap[static_cast<int>(pDac->mAttribute[ATTRIBUTE_GETMODE].f32)];
        if (sStarted)
        {
            pDac->StopImmediate();
            pDac->StartImmediate();
        }
    }
    return sizeof(SetModeCommand);
}

// SetSampleRateHandler @0x82B9DCE8 -- consume the record (only 48 kHz exists).
int Dac::SetSampleRateHandler(Command * /*apCommand*/)
{
    return sizeof(SetSampleRateCommand);   // console li r3, 0xC
}

// =====================================================================================
// RampOutput @0x82B96CB8 -- linear gain ramp over the first `aiFrames` frames: up
// (counter 0,1,..) after a start, down (counter N,N-1,..) toward a stop; each frame's
// gain = counter / aiFrames. The console re-reads the live channel count every sample
// (it can change under SetModeHandler) -- reproduced. (The console r3 return is
// address-materialisation residue; dropped.)
// =====================================================================================
void Dac::RampOutput(f32 *pData, int numSamples, bool rampUp)
{
    f32 *const pEnd = pData + sChannels * numSamples;
    const f32 step = 1.0f / static_cast<f32>(numSamples);
    f32 sample = rampUp ? 0.0f : static_cast<f32>(numSamples);

    if (rampUp)
    {
        while (pData < pEnd)
        {
            for (int channel = 0; channel < sChannels; ++channel)
                pData[channel] = pData[channel] * (sample * step);
            pData += sChannels;
            sample += 1.0f;
        }
    }
    else
    {
        while (pData < pEnd)
        {
            for (int channel = 0; channel < sChannels; ++channel)
                pData[channel] = pData[channel] * (sample * step);
            pData += sChannels;
            sample -= 1.0f;
        }
    }
}

// =====================================================================================
// XenonDownMix @0x82B97178 -- interleave the mixer's src slot (the latest stage
// output) into the static output frame, apply the armed start ramp once, clip. The
// name is the console's; despite it, NO 6->2 fold happens here -- the fold belongs to
// the platform output leaf.
// =====================================================================================
void Dac::XenonDownMix()
{
    ReOrderRwAudioCoreToWave(sInterleaveBuffer, mpMixer->mpSrcBuffer, sChannels, 256);
    if (sStartRequested)
    {
        RampOutput(sInterleaveBuffer, 128, true);
        sStartRequested = 0;
    }
    ClipFloats(sInterleaveBuffer, -1.0f, 1.0f, 256 * 6);
}

// Process @0x82B97250 -- the descriptor's pProcess (the DAC voice's terminal stage).
int Dac::Process(Dac *self)
{
    self->XenonDownMix();
    return 1;
}

// =====================================================================================
// Mix @0x82B96E80 (raw-XEX recovery) -- one engine mix frame; see Dac.h.
// =====================================================================================
BufferStatus Dac::Mix()
{
    sCpuLoadBalancer.Balance();

    sMixerExecuteParams.mfSystemTime = mpSystemUseGetSystemAccessor->mfSystemTime;
    sMixerExecuteParams.mpVoiceListNodes = mpSystemUseGetSystemAccessor->mppVoiceListNodes;
    sMixerExecuteParams.mfSampleRate = 48000.0f;
    sMixerExecuteParams.muNumVoices = mpSystemUseGetSystemAccessor->muActiveVoiceCount;
    sMixerExecuteParams.mbVerifyFloats = System::GetInstance()->maucDebugFeatures[2] != 0;

    const BufferStatus status = static_cast<BufferStatus>(Mixer::Execute(mpMixer, &sMixerExecuteParams));

    mpSystemUseGetSystemAccessor->muMixerCpuTicks = mpMixer->muMixerCpuCycles;
    System *pSystem = mpSystemUseGetSystemAccessor;
    pSystem->mfSystemTime = pSystem->mfSystemTime + pSystem->mfSystemTimerPeriod;
    sCpuLoadBalancer.mOverheadCounter.mCpuCycleStart = GetCpuCycle();
    return status;
}

// =====================================================================================
// ~Dac (vt[0]) == ReleaseEvent @0x82B9DAE0 -- teardown.
// =====================================================================================
void Dac::ReleaseEvent()
{
    gXenonThreadActive = false;
    if (!sProcessingMode)
    {
        XAudioVoice_Release(mpXAudioVoice);
        mpXAudioVoice = 0;
        XAudioFreeEvent(mpPacketEvent);
        mpPacketEvent = 0;
        XAudioShutDown();
    }
    u32 luZeroThreadId = 0;
    System::SetRwAudioCoreThreadId(mpSystemUseGetSystemAccessor, &luZeroThreadId);
    StopImmediate();
    if (mpMixer)
        mpSystemUseGetSystemAccessor->Free(mpMixer, 0);
}

// ARTIST 82B97208 / 82B97228: XAudio supplies the voice and packet contexts.
void CALLBACK Dac::XenonProcessCb(LPCXAUDIOVOICEPROCESSCALLBACK pData)
{
    if (gXenonThreadActive)
        XAudioSetEvent(static_cast<Dac *>(pData->pVoiceContext)->mpPacketEvent);
}

void CALLBACK Dac::XenonPacketCompleteCb(LPCXAUDIOVOICEPACKETCALLBACK pData)
{
    Dac *self = static_cast<Dac *>(pData->pVoiceContext);
    *static_cast<u32 *>(pData->pPacketContext) = 0;
    if (self->mpPacketEvent)
        XAudioSetEvent(self->mpPacketEvent);
}

intptr_t Dac::XenonThreadFunc(void *pContext)
{
    static_cast<Dac *>(pContext)->XenonThread();
    return 0;
}

// ARTIST 82B96F40: one execute-commands lock around the packet worker.
void Dac::XenonThread()
{
    System *pSystem = mpSystemUseGetSystemAccessor;
    pSystem->ExecuteCommandsLock();

    while (gXenonThreadActive)
    {
        XAudioWaitForSingleObject(mpPacketEvent, static_cast<DWORD>(-1), 0);

        while (mXAudioPacketStatus[miWritePacketIndex] == STATUS_FREE)
        {
            if (!gXenonThreadActive)
                break;

            spProfiler->Start();

            if (!sStarted)
            {
                pSystem->ExecuteCommands();
                if (!gXenonThreadActive)
                    goto xenonterminate;
            }
            else
            {
                sCpuLoadBalancer.mOverheadCounter.mCpuCycleStart = GetCpuCycle();
                pSystem->ExecuteCommands();
                if (!gXenonThreadActive)
                    goto xenonterminate;

                if (sStarted)
                {
                    const BufferStatus status = Mix();
                    void *pBuffer = const_cast<void *>(maPacketDesc[miWritePacketIndex].pBuffer);
                    if (status == BUFFERSTATUS_AVAILABLE)
                        XMemCpy(pBuffer, sInterleaveBuffer, 0x1800);
                    else
                        XMemSet(pBuffer, 0, 0x1800);
                    mXAudioPacketStatus[miWritePacketIndex] = STATUS_READY;

                    while (mXAudioPacketStatus[miSubmitPacketIndex] == STATUS_READY)
                    {
                        XAUDIOSOURCESTATE voiceState;
                        XAudioVoice_GetVoiceState(mpXAudioVoice, &voiceState);
                        if (!(voiceState & XAUDIOSOURCESTATE_READYPACKET))
                            break;

                        mXAudioPacketStatus[miSubmitPacketIndex] = STATUS_SUBMITTED;
                        XAudioSourceVoice_SubmitPacket(mpXAudioVoice, &maPacketDesc[miSubmitPacketIndex], 0);
                        if (++miSubmitPacketIndex == 2)
                            miSubmitPacketIndex = 0;
                    }

                    if (++miWritePacketIndex == 2)
                        miWritePacketIndex = 0;
                }
            }

            if (!sStarted)
            {
                spProfiler->End();
                break;
            }

            sCpuLoadBalancer.mOverheadCounter.mCpuCycles += GetCpuCycle() - sCpuLoadBalancer.mOverheadCounter.mCpuCycleStart;
            spProfiler->End();
        }
    }

xenonterminate: // the audio PDB's label
    pSystem->ExecuteCommandsUnlock();
}

// =====================================================================================
// The external-fill support surface (PC; consumed by CgsDacOutputPC.cpp). These are
// PC-home accessors over this TU's statics -- the console equivalents are the direct
// static reads XenonThread performs in-TU.
// =====================================================================================
u8 DacIsEngineRunning() { return gXenonThreadActive; }
u8 DacIsStarted() { return sStarted; }
const f32 *DacGetInterleaveBuffer() { return sInterleaveBuffer; }
u8 DacGetChannelCount() { return sChannels; }

} // namespace core
} // namespace audio
} // namespace rw
