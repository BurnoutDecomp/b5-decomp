// =====================================================================================
// rw::audio::core::CpuLoadBalancer bodies -- the audio-core CPU-load governor.
//
// EARenderWare "rwaudio". Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every offset, store width and branch. The Xbox 360 audio PDB
// identifies the nested timing objects and the member APIs.
//   Init                    @0x82B6C6F0
//   Reset                   @0x82B67638
//   Balance                 @0x82B6EF00
//   FindLowestPriorityVoice @0x82B67658
// =====================================================================================

#include "rw/audio/core/CpuLoadBalancer.h"
#include "rw/audio/core/PlugIn.h" // rw::audio::core::System (voice array + CPU-load fields)
#include "rw/audio/core/Voice.h"  // rw::audio::core::Voice / VoiceListNode
#include "rw/audio/core/private/pbase.h" // PRIORITY_PERMANENT, PI, CPU_CLOCK_MULTIPLIER
#include <cfloat>

namespace rw
{
namespace audio
{
namespace core
{

// Shared platform cycle counter at 0x82B64558.
// Numeric rodata immediates from the balancer's asm.
static const f32 KF_CPU_CLOCK_RATE      = 3200000000.0f; // flt_820AA80C -- 3.2 GHz (Init seed)


// -------------------------------------------------------------------------------------
// Init @0x82B6C6F0 -- bind the balancer to its owning System, clear the frame accumulator
// and moving-average state, and publish the CPU clock rate into the System.
// -------------------------------------------------------------------------------------
void CpuLoadBalancer::Init(System *system)
{
    mpSystem = system;
    Reset();
    mpSystem->mfCpuClockRate = KF_CPU_CLOCK_RATE;
}

// -------------------------------------------------------------------------------------
// Reset @0x82B67638 -- clear the frame accumulator + moving-average state (mpSystem intact).
// -------------------------------------------------------------------------------------
void CpuLoadBalancer::Reset()
{
    mOverheadCounter.Reset();
    mOverheadAverager.OverRide(0.0f);
}

// -------------------------------------------------------------------------------------
// Balance @0x82B6EF00 -- the per-frame governor step.
//
// Fold the CPU-cycle span since the previous stamp into the frame accumulator, roll it into
// a three-sample moving average (overwriting one of the two history slots each call, chosen
// by the alternating index), then -- while the System still reports CPU headroom -- project
// the total active-voice cost against the CPU budget and cull if it overruns. Finally fold
// this routine's own overhead back into the accumulator and publish the balance duration.
// -------------------------------------------------------------------------------------
void CpuLoadBalancer::Balance()
{
    const u32 startCycle = GetCpuCycle();
    PauseOverheadCounting();

    // Roll the span into the moving average and count anew.
    mOverheadAverager.Average(static_cast<f32>(mOverheadCounter.GetCycles()));
    mOverheadCounter.Reset();
    ResumeOverheadCounting();

    // The limit is a percentage; ARTIST reads the pooled 100.0 at 0x8214AED0.
    if (mpSystem->mfCpuLoadPercent < 100.0f)
    {
        const f32 budget = mpSystem->mfCpuLoadPercent * 170666.67f; // ARTIST 0x8214B280
        const f32 excess = GetCyclesRequired() - budget;
        if (excess > 0.0f)
            CullVoices(excess);
    }

    PauseOverheadCounting();
    mpSystem->muBalanceCycles = GetCpuCycle() - startCycle;
}

// The X360 audio PDB: the average of the overhead and of every active voice, in cycles. ARTIST carries it inline.
inline f32 CpuLoadBalancer::GetCyclesRequired()
{
    f32 cycles = mOverheadAverager.GetAverage();
    for (int i = 0; i < mpSystem->muActiveVoiceCount; ++i)
        cycles += mpSystem->mppVoiceListNodes[i].pVoice->mCpuCycleAverager.GetAverage();
    return cycles;
}

// -------------------------------------------------------------------------------------
// FindLowestPriorityVoice @0x82B67658 -- pick the culling victim.
//
// Walk the System's active-voice array, skipping already-expelled voices. Track the voice
// with the lowest mPriority; a voice created this very frame (its create stamp == the
// current frame counter minus one) is treated as priority-class index 0, and ties on
// mPriority are broken by the lower priority-class index. Returns the selected voice, or 0
// when none qualifies or the lowest priority is at/above the 100.0 floor.
// -------------------------------------------------------------------------------------
Voice *CpuLoadBalancer::FindLowestPriorityVoice()
{
    System *system = mpSystem;
    u32 luBestIndex = 0xFFFFFFFFu;
    Voice *lpBest = 0;
    f32 lfBestPriority = FLT_MAX; // ARTIST 0x8204F664
    u32 luFreshStamp = system->muFrameCounter - 1;

    // ARTIST 0x82B67678: a signed walk over the active count.
    for (int i = 0; i < system->muActiveVoiceCount; ++i)
    {
        Voice *voice = system->mppVoiceListNodes[i].pVoice;
        if (voice->mState != 2)
        {
            u32 luIndex = voice->mCreationTimeStamp;
            if (luIndex == luFreshStamp)
                luIndex = 0;

            f32 lfPriority = voice->mPriority;
            if (lfPriority < lfBestPriority)
            {
                lfBestPriority = lfPriority;
                luBestIndex = luIndex;
                lpBest = voice;
            }
            else if (lfPriority == lfBestPriority && luIndex < luBestIndex)
            {
                luBestIndex = luIndex;
                lpBest = voice;
            }
        }
    }

    if (lfBestPriority < PRIORITY_PERMANENT)
        return lpBest;
    return 0;
}

// -------------------------------------------------------------------------------------
// CullVoices @0x82B6E410 -- expel lowest-priority voices until the frame cost fits the
// CPU budget. Recovered from the raw ARTIST image, 0x82B6E410..0x82B6E490:
// f1 carries the excess cost, each victim subtracts its average cost * 64,
// and ExpelImmediate receives reason 2. Balance @0x82B6EFFC supplies f1.
// -------------------------------------------------------------------------------------
void CpuLoadBalancer::CullVoices(f32 afExcessCycles)
{
    while (afExcessCycles > 0.0f)
    {
        Voice* lpVoice = FindLowestPriorityVoice();
        if (!lpVoice)
            break;
        afExcessCycles -= lpVoice->mCpuCycleAverager.GetAverage();
        lpVoice->ExpelImmediate(EXPELREASON_CPULIMIT);
    }
}

} // namespace core
} // namespace audio
} // namespace rw
