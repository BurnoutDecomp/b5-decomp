#ifndef GAMESHARED_GAMECLASSES_SYSTEM_TIMER_CGSTIMER_H
#define GAMESHARED_GAMECLASSES_SYSTEM_TIMER_CGSTIMER_H

#include "types.hpp"

// CgsSystem::Timer -- a fractional tick accumulator: Update advances the fraction by
// the base time step times the time-step multiplier each frame, bumping the frame count
// and carrying whole seconds out of the fraction once it reaches 1. Member and method
// names are DecFIGS DWARF's (CgsTimer.h:45..:120). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   CgsSystem::Timer::Prepare @ 0x828D72E0
//   CgsSystem::Timer::Reset   @ 0x828D73A0
//   CgsSystem::Timer::Update  @ 0x828D7320
//
// Extracted to this header (the canonical Timer home) so that callers holding a
// CgsSystem::Timer by value -- e.g. the GameTalk protocol's inactivity timer --
// can name the type. The bodies of Prepare / Update / Reset remain in CgsTimer.cpp.
namespace CgsSystem
{
    class Timer
    {
        s32  miFrameCount;                  // [+0]
        s32  miSecondCount;                 // [+4]
        f32  mfFraction;                    // [+8]
        f32  mfBaseTimeStep;                // [+12]
        f32  mfTimeStepMultiplier;          // [+16]
        f32  mfRequestedTimeStepMultiplier; // [+20]
        bool mbRunning;                     // [+24] (a byte on X360: stb/lbz in Prepare/Update @0x828D72E0/0x828D7320 and ApplyToTimers @0x828D7468)

    public:
        // DWARF CgsTimer.h:49 Construct() and CgsTimer.h:65 Prepare(int32_t, int32_t, float32_t x4, bool) have no ARTIST
        // function of the name; the tree has no caller for either.
        bool Prepare(f32 lfBaseTimeStep);
        Timer* Update();
        Timer* Reset();

        // DWARF CgsTimer.h:75 / :78, header-inline: TimerRequestInterface::ApplyToTimers @0x828D7468 stores the
        // running byte at +0x18 directly (DWARF's ApplyToTimers call list: Start, Stop, SetTimeStepMultiplier).
        void Start() { mbRunning = true; }
        void Stop()  { mbRunning = false; }

        // DWARF CgsTimer.h:82 `float32_t GetTime()`, header-inline (no per-file dump body, no ARTIST function of
        // the name): the whole-second count plus the fraction, as BridgeRendererToWorld 0x823CDDD4..0x823CDDFC
        // reads them (`addis r11,r27,0x9a ; addi 0xad4 ; lwz r10,4(r11) ; lfs f0,8(r11) ; extsw ; fcfid ; frsp ;
        // fadds`).
        f32 GetTime() const { return static_cast<f32>(miSecondCount) + mfFraction; }

        // DWARF CgsTimer.h:86 / :90, header-inline.
        s32 GetFrameCount() const   { return miFrameCount; }
        f32 GetBaseTimeStep() const { return mfBaseTimeStep; }

        // DWARF CgsTimer.h:94. The published frame step is the base time step times the multiplier, which is what
        // BrnGameModule, the main flow states and TimerStatusInterface::GetCurrentTimeStep read.
        f32 GetTimeStep() const { return mfBaseTimeStep * mfTimeStepMultiplier; }

        // DWARF CgsTimer.h:104: StoreTimers' seven locals (liFrameCount, liSecondCount, lfFraction, lfBaseTimeStep,
        // lfMultiplier, lfRequestedTS, lbRunning) are this call's out-parameters.
        void GetState(s32* lpiFrameCount, s32* lpiSecondCount, f32* lpfFraction, f32* lpfBaseTimeStep,
                      f32* lpfTimeStepMultiplier, f32* lpfRequestedTimeStepMultiplier, bool* lpbRunning) const
        {
            *lpiFrameCount                  = miFrameCount;
            *lpiSecondCount                 = miSecondCount;
            *lpfFraction                    = mfFraction;
            *lpfBaseTimeStep                = mfBaseTimeStep;
            *lpfTimeStepMultiplier          = mfTimeStepMultiplier;
            *lpfRequestedTimeStepMultiplier = mfRequestedTimeStepMultiplier;
            *lpbRunning                     = mbRunning;
        }

        // DWARF CgsTimer.h:109, header-inline (TimerRequestInterface::ApplyToTimers @0x828D7468 inlines the store to +0x14).
        void SetTimeStepMultiplier(f32 lfTimeStepMultiplier) { mfRequestedTimeStepMultiplier = lfTimeStepMultiplier; }
    };
}

#endif // GAMESHARED_GAMECLASSES_SYSTEM_TIMER_CGSTIMER_H
