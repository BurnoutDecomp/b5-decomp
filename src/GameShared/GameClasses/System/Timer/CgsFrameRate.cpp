#include "GameShared/GameClasses/System/Timer/CgsFrameRate.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"          // CGS_ASSERT (the console's own assert in this body)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint / gxMessageFilterFlags (the console's own trace)

#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"   // CgsSystem::GetSystemTimerBaseTime / GetSystemTimerFrequency (the PS3 body calls both, 0xCB2270)
#include "rw/core/stdc/util.h"   // rw::core::stdc::Min (DWARF CgsFrameRate.cpp:223)
#include <xtl.h>   // QueryPerformanceCounter / QueryPerformanceFrequency
                       // -- the console calls QueryPerformanceCounter directly at 0x828D778C.
#define CGS_ARTIST_CGSFRAMERATE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\Timer/CgsFrameRate.cpp"
// ARTIST FrameRateManager: Prepare 0x828D7730, StartUpdateFrame 0x828D7760,
// UpdatePostRenderWait 0x828D7770. One simulation step is required per display frame.
namespace CgsSystem
{
    namespace
    {
        s64 PerformanceCounter()
        {
            LARGE_INTEGER lCounter;
            QueryPerformanceCounter(&lCounter);
            return lCounter.QuadPart;
        }

        s64 PerformanceFrequency()
        {
            LARGE_INTEGER lFrequency;
            QueryPerformanceFrequency(&lFrequency);
            return lFrequency.QuadPart;
        }
    }

    // ARTIST 0x828D7688. DWARF CgsFrameRate.cpp:49 Construct(float32_t lrSimulationTimeStep, float32_t
    // lrFramerateToleranceTimeMs) with locals li64Time (:51) and li64Frequency (:52). The counter is read and
    // dropped (no store of it in ARTIST: the call result is overwritten by the frequency in the same stack slot),
    // the two millisecond arguments become counter cycles in single precision (frsp of the frequency, fmuls by the
    // argument, fmuls by 0.001f at 0x82013F90, fctidz), and only the step-count word (-1), the extra-update word and
    // the real-time flag are written besides (0x2C, 0x30, 0x35). The caller (BrnGameModule::Construct
    // @0x823CAE3C-68) passes one step and a tenth of it in milliseconds (16.667 ms and 1.667 ms at 1/60 s).
    void FrameRateManager::Construct(f32 lrSimulationTimeStep, f32 lrFramerateToleranceTimeMs)
    {
        s64 li64Time;
        s64 li64Frequency;
        li64Time = CgsSystem::GetSystemTimerBaseTime();
        li64Frequency = CgsSystem::GetSystemTimerFrequency();

        mi64SimulationTimeStepCycles = static_cast<s64>((static_cast<f32>(li64Frequency) * lrSimulationTimeStep) * 0.001f /* 0x82013F90 */);
        mi64FramerateToleranceCycles = static_cast<s64>((static_cast<f32>(li64Frequency) * lrFramerateToleranceTimeMs) * 0.001f /* 0x82013F90 */);
        miNumSimulationSteps = -1;
        miNumExtraSimulationUpdatesRequested = 0;
        mbIsSimulationRunningInRealTime = true;
    }

    void FrameRateManager::Destruct() {}

    // @ 0x828D7730 -- verbatim. `li r10, 0` then `std r10, 0x10` / `std r10, 8` store the
    // 64-bit ZERO register into both time accumulators (the IDA pseudocode renders the pair
    // as 0x100000000LL by folding in the neighbouring `li r9, 1`; the asm is two zero
    // stores). The two cycle constants at +0x18/+0x20 are NOT touched -- they belong to
    // Construct -- which is why Prepare can be called repeatedly to re-base the timing
    // without losing the step size.
    bool FrameRateManager::Prepare()
    {
        meFramerateType                      = E_FRAMERATEMANAGER_SINGLE;
        mi64TotalTime                        = 0;
        mi64PrevFrameTime                    = 0;
        miNumSimulationSteps                 = 0;
        miPrevNumSimulationStepsRequired     = 0;
        miNumExtraSimulationUpdatesRequested = 0;
        mbIsSimulationRunningInRealTime      = true;

        return true;
    }

    bool FrameRateManager::Release() { return true; }

    // @ 0x828D7760 -- three instructions: `stw r4, 0(r3)` / `stb r5, 0x34(r3)` / `blr`.
    void FrameRateManager::StartUpdateFrame(EFrameRateManagerType leType, bool lbPaused)
    {
        meFramerateType = leType;
        mbPaused        = lbPaused;
    }

    // @ 0x828D7770. Local names are the DWARF's (CgsFrameRate.cpp:148-150, 170, 196, 231).
    s32 FrameRateManager::UpdatePostRenderWait(s32 liMinSimulationSteps, s32 liMaxSimulationSteps)
    {
        s64 li64Time;
        s64 li64TimeBehind;
        s32 liNumSimulationStepsRequired;

        li64Time = PerformanceCounter();   // asm 0x828D778C

        if (!mbPaused)
        {
            // asm 0x828D77A0-AC: the sum is stored (0x2C) before the early-return test.
            miNumSimulationSteps += miPrevNumSimulationStepsRequired;
            if (miNumSimulationSteps > 0)
            {
                // asm 0x828D77B4-D8 (the accumulate), laid out before the early-return arm as ARTIST has it (0x828D77DC).
                mi64TotalTime += (li64Time - mi64PrevFrameTime);
                s64 li64SimulationTime = mi64SimulationTimeStepCycles * static_cast<s64>(miNumSimulationSteps);
                li64TimeBehind = mi64TotalTime - li64SimulationTime;
            }
            else
            {
                miPrevNumSimulationStepsRequired = liMinSimulationSteps;
                mi64PrevFrameTime = li64Time;
                return liMinSimulationSteps;
            }
        }
        else
        {
            // asm 0x828D77F4: the paused arm pins the debt at -1 so no catch-up is ever requested while paused.
            li64TimeBehind = -1;
        }
        mi64PrevFrameTime = li64Time;   // asm 0x828D7800, taken on both arms

        // ---- how many steps are owed ----------------------------------------------------
        liNumSimulationStepsRequired = liMinSimulationSteps;
        if (li64TimeBehind > mi64FramerateToleranceCycles)
        {
            liNumSimulationStepsRequired = liMinSimulationSteps
                + static_cast<s32>((li64TimeBehind + mi64SimulationTimeStepCycles - mi64FramerateToleranceCycles - 1)
                                   / mi64SimulationTimeStepCycles);
        }

        // ---- the max clamp, and the backlog repair --------------------------------------
        // asm 0x828D783C-8C.
        if (liNumSimulationStepsRequired > liMaxSimulationSteps)
        {
            liNumSimulationStepsRequired    = liMaxSimulationSteps;
            mbIsSimulationRunningInRealTime = false;

            // asm 0x828D7864-84. GIVE UP the time we are not going to simulate, so the debt
            // does not compound frame after frame into a death spiral. Rearranged, this store
            // is `mi64TotalTime = simulated + (max - min) * step`, i.e. the accounting is
            // re-based on the steps this frame is actually about to run. MULTIPLE_UNCAPPED
            // deliberately skips it (it wants the backlog kept).
            if (meFramerateType != E_FRAMERATEMANAGER_MULTIPLE_UNCAPPED && !mbPaused)
            {
                s64 li64RepairedTime = static_cast<s64>(liMaxSimulationSteps - liMinSimulationSteps)
                                           * mi64SimulationTimeStepCycles
                                     - li64TimeBehind;
                mi64TotalTime += li64RepairedTime;
            }
        }
        else
        {
            mbIsSimulationRunningInRealTime = true;   // asm 0x828D7888
        }

        // asm 0x828D7890-98: recorded BEFORE the SINGLE override, and not at all while paused.
        if (!mbPaused)
            miPrevNumSimulationStepsRequired = liNumSimulationStepsRequired;

        // asm 0x828D789C-A8: SINGLE means exactly the minimum, whatever the clock says.
        if (meFramerateType == E_FRAMERATEMANAGER_SINGLE)
            liNumSimulationStepsRequired = liMinSimulationSteps;

        // ---- the requested extra updates ------------------------------------------------
        // asm 0x828D78AC-5C. Only honoured on a frame that is not already catching up.
        if (miNumExtraSimulationUpdatesRequested > 0
            && liNumSimulationStepsRequired == liMinSimulationSteps)
        {
            // DWARF CgsFrameRate.cpp:223..:225 calls rw::core::stdc::Min (util.h:55): ARTIST selects the smaller of the request
            // and the headroom in a register and stores it once (0x828D78B8-D4, `cmpw ; blt ; mr`).
            miNumExtraSimulationUpdatesRequested = rw::core::stdc::Min(
                miNumExtraSimulationUpdatesRequested, liMaxSimulationSteps - liMinSimulationSteps);

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "Inserting an extra "
                                           << miNumExtraSimulationUpdatesRequested
                                           << " simulation updates\n";
            }

            liNumSimulationStepsRequired += miNumExtraSimulationUpdatesRequested;
            CGS_ASSERT_AT(liNumSimulationStepsRequired <= liMaxSimulationSteps,
                       "liNumSimulationStepsRequired <= liMaxSimulationSteps", CGS_ARTIST_CGSFRAMERATE_FILE, 228);

            // asm 0x828D7944-5C: charge the inserted steps to the clock so they are not
            // handed back again next frame.
            s64 li64ExtraTime = mi64SimulationTimeStepCycles * static_cast<s64>(miNumExtraSimulationUpdatesRequested);
            mi64TotalTime += li64ExtraTime;
        }

        miNumExtraSimulationUpdatesRequested = 0;   // asm 0x828D7964

        return liNumSimulationStepsRequired;
    }

    void FrameRateManager::AttemptToInsertExtraSimulationUpdates(s32 liNumUpdates)
    {
        miNumExtraSimulationUpdatesRequested = liNumUpdates;
    }

    void FrameRateManager::SetNumSimulationStepsAchieved(s32 liNumSteps)
    {
        miNumSimulationSteps = liNumSteps;
    }

    bool FrameRateManager::IsSimulationRunningInRealTime()
    {
        return mbIsSimulationRunningInRealTime;
    }
}
