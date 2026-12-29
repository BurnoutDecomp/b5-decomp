#define CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/ParticleModule.cpp"
#include "GameSource/Effects/Particles/Native/BrnParticleMath.h"
// =================================================================================================
// GameSource/Effects/Particles/ParticleModule_SparkEvents.cpp
//
// THE DISPATCH-THREAD END OF THE GRINDING-SPARK CHAIN.
//
//   BrnParticle::ParticleModule::ProcessEventQueue                    @0x8229C418  (113 instr)
//   BrnParticle::ParticleModule::HandleSpawnSparksAlongLineEvent      @0x8229A138  (329 instr)
//   BrnParticle::ParticleModule::HandleSpawnSparkShowerFromPointEvent @0x82299CC8  (284 instr)
//   ... and the two remaining sibling handlers, ANNOUNCED (see the bottom of this file).
//
// ⛔⛔ WHICH ROUTE THE CONSOLE ACTUALLY DRAWS (FX-CRASHVFX 2026-09-24). The along-line chain drawn
// below is the console's CODE but not its BEHAVIOUR: its only producer, EffectsModule::
// HandleSparkContacts, returns at its first instruction on the console (byte_82CDB40C, the
// function-local lbDisableThisEffect, is initialised TRUE and never written -- see the note there),
// so no type-3 record is ever posted. The sparks a player sees at a scrape or a crash are the
// SHOWERS: EffectsModule::ProcessRaceCarContacts -> DoSparkShower ->
// ParticleModule::SpawnSparkShowerFromPoint (type 2) -> HandleSpawnSparkShowerFromPointEvent (HERE)
// -> SparkArray::SpawnSpark. The PC build drew the along-line sparks from 6b2d999c until then.
//
// The chain, end to end, and why every link had to exist before one spark could fire from a real
// crash:
//
//   BrnPhysics::ContactSpy  --(RaceCar / PhysicalCarPart / HingedPart queues)-->
//   BrnEffects::EffectsModule::ProcessCarContactQueues @0x8229B7F8
//     -> ProcessRaceCarContacts / ProcessCarDetatchedPartContacts / ProcessHingedPartContacts
//     -> EffectsModule::HandleSparkContacts @0x822906A8
//        -> mParticleModule.mInterThreadEventQueue.AddEventSafe(&rec, 3, 80)
//   ParticleModule::PreRenderUpdate @0x82294760   -- appends that queue into the dispatch buffer
//   ParticleModule::DispatchThreadUpdate @0x8229C5F0
//     -> ProcessEventQueue (HERE)
//        -> HandleSpawnSparksAlongLineEvent (HERE)
//           -> SparkArray::SpawnSpark @0x822955E0
//
// Before this wave the queue in the middle was an asm-sized u8[] placeholder, so the two ends
// could not be joined even though both were partly written: the geometry half (RenderBank, the
// vertex builder) and the device half (SparkRenderer::Dispatch) had been landing since
// 2dac4368/5f23438f/dfb711d7, driven only by the BRN_SPARK_TEST instrument.
// =================================================================================================

#include "GameSource/Effects/Particles/ParticleModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"                       // CGS_ASSERT
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"// StartMonitor / StopMonitor
#include "GameSource/Effects/Particles/ParticleCpuMonitors.h"            // gaCpuMonitors
#include "GameShared/GameClasses/Numeric/CgsTrig.h"                       // TrigFunctions<TrigBaseFunctions5>::SinCos2
#include "GameSource/Effects/BrnEffectsUtils.h"                          // Vector3Randomiser
#include "GameSource/Effects/BrnEffectsDebrisColourRandomiser.h"         // Utils::DebrisColourRandomiser (the burst's colours)

#include <cmath>    // sqrtf
#include <cstdio>   // snprintf (the announcements)
#include <cstdlib>  // getenv (the [debris-burst] witness)

namespace BrnParticle
{
    // ---------------------------------------------------------------------------------------------
    // The literals HandleSpawnSparksAlongLineEvent bakes, each read out of the ARTIST image with
    // tools/re/x360rd.py. Nothing here is tuned; the names describe the role the asm gives them.
    // ---------------------------------------------------------------------------------------------

    // The spread bounds, speed ramp and size of HandleSpawnSparksAlongLineEvent are plain literals at their use
    // (each cited there): ARTIST pools them, and a named file-static of the same value makes the XDK load
    // the unity's other literals relative to it.


    // The spawn-position jitter is EffectsModule.cpp's kvPositionOffset (DWARF EffectsModule.cpp:97), which this file
    // reads through the unity: the PS3 body of HandleSpawnSparksAlongLineEvent loads kvPositionOffset at
    // ParticleModule.cpp:1387, and ARTIST's loads 0x82FAB950 at 0x8229A32C, the global CRT slot 0x82CD02CC sets
    // before EffectsModule.cpp's shower controllers.

    // ---------------------------------------------------------------------------------------------
    // ProcessEventQueue @0x8229C418 (DWARF ParticleModule.h:576).
    //
    // Walk the dispatch buffer's copy of the inter-thread queue and dispatch each record on its
    // type id. The switch is a real 6-entry jump table (jpt_8229C494) with an "Unhandled Event"
    // assert default at ParticleModule.cpp:938.
    // ---------------------------------------------------------------------------------------------
    void ParticleModule::ProcessEventQueue(
             const CgsModule::VariableEventQueue<
                       KI_PARTICLE_MODULE_INTERTHREAD_COMMAND_QUEUE_MEMSIZE, 16>* lpEventQueue,
             const ParticleRenderData& lRenderData)
    {
        // DWARF's locals (ParticleModule.cpp:897..:899), uninitialised: ARTIST stores no zero words ahead of
        // the GetFirstEvent call.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId;

        liEventId = lpEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != 0)
        {

            switch (liEventId)
            {
            case eParticleEvent_ClearAllDebrisBuckets:
            {
                // `li r31, 5 ; add r30, r27, 0x22818 ; ClearAllBuckets(r30) ; r30 += 0x20` x5 --
                // i.e. maDebris[0..4].ClearAllBuckets().
                // Reached once per crash: EffectsModule::HandlePlayerTriangleCache posts exactly
                // one type-0 record on the frame a crash ENDS.
                for (int lnCount = 0; lnCount < KU_NUM_DEBRIS_ARRAYS; ++lnCount)
                {
                    maDebris[lnCount].ClearAllBuckets();
                }
                break;
            }

            case eParticleEvent_SpawnSparksFromPoint:
                HandleSpawnSparksFromPointEvent(
                    static_cast<const SpawnSparksFromPointEvent*>(lpEvent), lRenderData);
                break;

            case eParticleEvent_SpawnSparkShowerFromPoint:
                HandleSpawnSparkShowerFromPointEvent(
                    static_cast<const SpawnSparkShowerFromPointEvent*>(lpEvent), lRenderData);
                break;

            case eParticleEvent_SpawnSparksAlongLine:
                HandleSpawnSparksAlongLineEvent(
                    static_cast<const SpawnSparksAlongLineEvent*>(lpEvent), lRenderData);
                break;

            case eParticleEvent_DebrisBatchSpawn:
            {
                // The batch is `u16 count` in the record's first 16 bytes, then count 80-byte
                // DebrisSpawnData records. Per record the console asserts
                // "lDebrisData.meType < BrnParticle::Native::eDebrisArray_Max" (ParticleModule.cpp
                // :917) and calls
                //     maDebris[meType].SpawnDebris(mvPositionPlusSize, mvVelocityPlusSpawnTime,
                //                                  mvRotationAxisPlusRotationAmount, mvColour,
                //                                  record+0x2C, record+0x0C, record+0x1C)
                // -- the four vectors loaded whole, the three scalars being the w lanes of the
                // first three, in the register order f1/f2/f3.
                // The count is re-read every iteration, so the walk is written against the
                // event's own header word rather than a cached copy.
                {
                    // DWARF's locals lpSpawnEvent / lpRawBuffer / lpSpawnBuffer (ParticleModule.cpp:968..:972):
                    // the records follow the 16-byte event header (ARTIST 0x8229C514 `addi r26,r28,0x10`), and the
                    // DWARF event type carries the count only, so the buffer is reached through the raw byte pointer.
                    const DebrisBatchSpawnEvent* lpSpawnEvent = static_cast<const DebrisBatchSpawnEvent*>(lpEvent);
                    const u8* lpRawBuffer = reinterpret_cast<const u8*>(lpSpawnEvent) + sizeof(DebrisBatchSpawnEvent);
                    const DebrisBatchSpawnEvent::DebrisSpawnData* lpSpawnBuffer =
                        reinterpret_cast<const DebrisBatchSpawnEvent::DebrisSpawnData*>(lpRawBuffer);
                    for (u16 luDebris = 0; luDebris < lpSpawnEvent->mu16DebrisCount; ++luDebris)
                    {
                        const DebrisBatchSpawnEvent::DebrisSpawnData& lDebrisData = lpSpawnBuffer[luDebris];

                        CGS_ASSERT_AT(lDebrisData.meType < Native::eDebrisArray_Max,
                                   "lDebrisData.meType < BrnParticle::Native::eDebrisArray_Max", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 917);

                        maDebris[lDebrisData.meType].SpawnDebris(
                            lDebrisData.mvPositionPlusSize.GetVector3(),
                            lDebrisData.mvVelocityPlusSpawnTime.GetVector3(),
                            lDebrisData.mvRotationAxisPlusRotationAmount.GetVector3(),
                            lDebrisData.mvColour,
                            lDebrisData.mvRotationAxisPlusRotationAmount.mV.w,
                            lDebrisData.mvPositionPlusSize.mV.w,
                            lDebrisData.mvVelocityPlusSpawnTime.mV.w);
                    }
                }
                break;
            }

            case eParticleEvent_FireDebrisBurst:
                HandleFireDebrisBurstEvent(static_cast<const FireDebrisBurstEvent*>(lpEvent));
                break;

            default:
                CGS_FAIL_AT("Unhandled Event", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 938);
                break;
            }

            liEventId = lpEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ---------------------------------------------------------------------------------------------
    // HandleSpawnSparksAlongLineEvent @0x8229A138 (DWARF ParticleModule.h:591).
    //
    // ⭐ THIS IS WHAT A GRINDING CONTACT LOOKS LIKE. EffectsModule::HandleSparkContacts turned one
    // resolved contact into a SEGMENT -- from the contact point, along the normalised friction
    // stress, for a length drawn out of the sparkeffect vault -- plus the number of sparks to put
    // on it. This walks that segment and launches them.
    //
    // SpawnSparksAlongLine (DWARF ParticleModule.h:566) is INLINED here: the console emits no
    // separate symbol for it, and the whole body below is what that call expanded to.
    //
    // THE FOUR THINGS WORTH KNOWING, all of them the console's own arithmetic:
    //
    //  1. THE SPREAD IS SCALED BY THE CONTACT'S SPEED, not by anything the caller passes. The
    //     event's mvVelocity length is ramped 0 -> 1 over 0..50 m/s and every spread bound is
    //     multiplied by it, so a slow scrape throws sparks nearly straight along the segment and a
    //     fast one throws them wide. (0x8229A1AC..0x8229A23C.)
    //
    //  2. IT SPAWNS mfNumSparks + 1 SPARKS, NOT mfNumSparks. The loop is a do/while on a POST-
    //     decrement (`cmpwi r27, 0 ; addi r27, r27, -1 ; bne`), entered only when the count is
    //     positive -- so a count of N runs N+1 times. That is not an off-by-one to correct: the
    //     step is (end - start)/N, so N+1 samples put one spark on the start point and one exactly
    //     on the end point. Reproduced as the console has it.
    //
    //  3. A CRASHING CONTACT SPAWNS THE WHOLE LINE TWICE -- once into the regular bank and once
    //     into the crash bank (`lbz r11, 0x48(r29) ; cntlzw ; ... ; addi r11, r11, 1` gives 2 when
    //     mbIsCrashing is set, 1 otherwise, and r24 -- SpawnSpark's lbIsCrashSpark -- is 0 on the
    //     first pass and forced to 1 at the bottom of every pass). The crash bank is the one
    //     SparkVertexBufferBuilder::BuildDispatchData renders into the same batch on request.
    //
    //  4. THE SPARK'S BIRTH TIME IS EXPRESSED IN THE MOTION-BLUR RING'S CLOCK. SpawnSpark computes
    //     `(lfCurrentTime - lfTimeSinceEvent) + lfBirthTimeOffset`, and this call site passes the
    //     EVENT's time as lfCurrentTime, the render data's time as lfTimeSinceEvent and the ring's
    //     newest timestamp (+0x250B0 == mParticleRenderJobDataSparks.mSparkFrameDataSet.maFrames[0].mfTimeStamp) as the
    //     offset -- i.e. "how long ago the contact happened, measured back from the ring's now".
    //     Getting that wrong is invisible in a counter and fatal on screen: the ribbon would be
    //     evaluated at an age outside the blur window and cull.
    // ---------------------------------------------------------------------------------------------
    void ParticleModule::HandleSpawnSparksAlongLineEvent(const SpawnSparksAlongLineEvent* lpEvent,
                                                         const ParticleRenderData& lRenderData)
    {
        CGS_ASSERT_AT(lpEvent != 0, "lpEvent != NULL", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1288);

        // PROVISIONAL NAMES, X360-only temporaries as in HandleSpawnSparksFromPointEvent below: ARTIST reads both before the
        // loops (0x8229A19C / 0x8229A1C0).
        const f32 lfRenderTime = lRenderData.mfCurrentTime;
        const f32 lfRingTime   = mParticleRenderJobDataSparks.mSparkFrameDataSet.GetFrame(0).mfTimeStamp;

        BrnEffects::Utils::Vector3Randomiser lPosRandomiser;
        BrnEffects::Utils::Vector3Randomiser lVelRandomiser;
        BrnEffects::Utils::Vector3Randomiser lVelInheritanceRandomiser;
        Vector3 lvStep;
        Vector3 lvRandomisedVelocity;
        Vector3 lvRandomisedSpawnPos;
        Vector3 lvVelocityRandomness;
        Vector3 lvStartPosLoop;
        f32     lrLength;
        f32     lrHeightAboveGroundLoop;
        s32     lnNumSparks;
        s32     lnSparksLoops;
        bool    lbSpawnIntoCrashBank = false;

        // The spread scales with the contact's speed: full width above 50.0f (0x820138DC), linear below it
        // (0.02f = 1/50, 0x82005574).
        lrLength = rw::math::vpu::Magnitude(lpEvent->mvVelocity);
        if (lrLength > 50.0f)   // 0x820138DC
        {
            lvVelocityRandomness = rw::math::vpu::GetVector3_One();
        }
        else
        {
            lvVelocityRandomness = VecFloat(lrLength * 0.02f).mV;   // 0x82005574
        }

        Vector3 lvSparkMinVel;
        Vector3 lvSparkMaxVel;
        if (lpEvent->meSparkType != Native::eSparkArray_BodyPart_Contact)
        {
            lvSparkMinVel.Set(-3.0f, 0.5f, -3.0f);   // 0x820139E8 / 0x82001DA0
            lvSparkMaxVel.Set(3.0f, 13.0f, 3.0f);    // 0x8200DD24 / 0x820139EC
        }
        else
        {
            lvSparkMinVel.Set(-1.7f, 5.9f, -4.6f);   // 0x8200D588 / 0x82013A88 / 0x82013A84
            lvSparkMaxVel.Set(1.8f, 10.0f, -10.0f);  // 0x82013A80 / 0x82004A20 / 0x82013A7C
        }
        lvSparkMinVel *= lvVelocityRandomness;
        lvSparkMaxVel *= lvVelocityRandomness;

        lVelRandomiser.Prepare(lvSparkMinVel, lvSparkMaxVel);
        lPosRandomiser.Prepare(-kvPositionOffset, kvPositionOffset);
        lVelInheritanceRandomiser.Prepare(lpEvent->mvVelocity * lpEvent->mfVelocityInheritanceMin,
                                          lpEvent->mvVelocity * lpEvent->mfVelocityInheritanceMax);

        // A crashing contact spawns the whole line twice: into the regular bank, then into the crash bank.
        for (lnSparksLoops = 0; lnSparksLoops < (lpEvent->mbIsCrashing ? 2 : 1); ++lnSparksLoops)
        {
            lnNumSparks = static_cast<s32>(lpEvent->mfNumSparks);

            if (lnNumSparks > 0)
            {
                lvStep = (lpEvent->mvEndPos - lpEvent->mvStartPos) / VecFloat(static_cast<f32>(lnNumSparks));
                lvStartPosLoop = lpEvent->mvStartPos;
                lrHeightAboveGroundLoop = lpEvent->mfHeightAboveGroundOfStartPos;

                // lnNumSparks steps, so lnNumSparks + 1 sparks: one on each end of the line.
                do
                {
                    lvRandomisedVelocity = lVelRandomiser.RandomiseXYZ(mRandom) + lVelInheritanceRandomiser.RandomInterpolate(mRandom);

                    if (lpEvent->meSparkType == Native::eSparkArray_BodyPart_Contact)
                    {
                        lvRandomisedSpawnPos = lvStartPosLoop;
                    }
                    else
                    {
                        lvRandomisedSpawnPos = lvStartPosLoop + lPosRandomiser.RandomiseXYZ(mRandom);
                    }

                    {
                        const ParticleCpuMonitors& lCpuMonitors =
                            ((lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0)
                                ? gaCpuMonitors[1] : gaCpuMonitors[0];
                        CgsDev::PerfMonCpuHelper lMonitor(lCpuMonitors.miSpawnSpark);

                        maSparks[lpEvent->meSparkType].SpawnSpark(lvRandomisedSpawnPos,
                                                                  lvRandomisedVelocity,
                                                                  mRandom.RandomFloat(0.85f, 1.0f),   // 0x82013A78 / 0x82001C98
                                                                  lpEvent->mfCurrentTime,
                                                                  lfRenderTime,
                                                                  lfRingTime,
                                                                  lrHeightAboveGroundLoop,
                                                                  lbSpawnIntoCrashBank);
                    }

                    lrHeightAboveGroundLoop += lvStep.GetY();
                    lvStartPosLoop += lvStep;
                }
                while (lnNumSparks--);
            }

            lbSpawnIntoCrashBank = true;
        }
    }

    // ---------------------------------------------------------------------------------------------
    // HandleSpawnSparksFromPointEvent @0x82299840 (1,160 B, DWARF ParticleModule.h:585), written from ARTIST's
    // assembly and DWARF's _compile entry (BrnEffectsUnity.cpp:7169). Type 1 comes only from
    // EffectsModule::HandleRaceCarRaceCarSparks @0x82290A48, which is CONSOLE-DEAD (byte_82CDB40D, its
    // lbDisableThisEffect, is initialised TRUE): no type-1 record is posted on the console, so this
    // handler is reached only through ProcessEventQueue's case 1.
    //
    // Per event: the carried fractional spark count (mrSparkAccumulator, +0x23138) gives a regular count
    // and, for a crash, ten times that count again; every spark draws its velocity inheritance share
    // (ScalarRandomiser), a randomised velocity inside a speed-scaled box (Vector3Randomiser) and a size,
    // removes the part of the velocity heading into the surface (dot with the normal scaled by 1.2f,
    // 0x820139F4), and spawns into maSparks[type] inside a PerfMonCpuHelper scope.
    // ---------------------------------------------------------------------------------------------
    void ParticleModule::HandleSpawnSparksFromPointEvent(const SpawnSparksFromPointEvent* lpEvent,
                                                         const ParticleRenderData& lRenderData)
    {
        CGS_ASSERT_AT(lpEvent != 0, "lpEvent != NULL", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1086);

        // PROVISIONAL NAME (lfRingTime, and lfRenderTime below): X360-only temporaries, no DWARF name. DWARF's
        // PS3 SparkArray::SpawnSpark takes one spawn time; ARTIST's takes the event time (f2), the render
        // time (f3) and the ring's newest timestamp (f4) as separate arguments (0x82299C2C / 0x82299C30,
        // the same call in the sibling handlers), and ARTIST reads both before the spark counts and keeps them
        // in f26 / f25 across the whole loop (0x822998C0 `lfsx f26,r24,r9` with r9 = 0x250B0 =
        // mParticleRenderJobDataSparks.mSparkFrameDataSet.maFrames[0].mfTimeStamp; 0x822998F4 `lfs f25,8(r21)`
        // after the accumulator store, which a reference parameter may alias). Evaluated in the call, the
        // XDK reloads them every iteration (86.5 without the two locals, exact with them).
        const f32 lfRingTime   = mParticleRenderJobDataSparks.mSparkFrameDataSet.GetFrame(0).mfTimeStamp;

        BrnEffects::Utils::Vector3Randomiser lVelRandomiser;
        BrnEffects::Utils::ScalarRandomiser  lVelInheritanceScaleRandomiser;
        Vector3  lRandomisedVelocity;
        Vector3  lNormalScaled;
        VecFloat lvVelocityRandomness;
        f32      lrDot;
        f32      lrMagnitude;
        s32      lnNumRegularSparks = 0;
        s32      lnNumCrashSparks = 0;
        s32      lnNumSparks = 0;
        Vector3  lMinVelocity;
        Vector3  lMaxVelocity;

        // The fractional spark count is carried between events in mrSparkAccumulator: the regular count
        // is the whole part of (count + carry), and a crash adds ten times the count for the crash bank
        // (10.0f 0x82004A20, ARTIST 0x822998BC..0x82299938).
        mrSparkAccumulator += lpEvent->mfNumSparks;
        lnNumRegularSparks = static_cast<s32>(mrSparkAccumulator);
        mrSparkAccumulator -= static_cast<f32>(lnNumRegularSparks);
        const f32 lfRenderTime = lRenderData.mfCurrentTime;   // PROVISIONAL NAME, see lfRingTime above
        if (lpEvent->mbIsCrashRelated)
        {
            mrSparkAccumulator += lpEvent->mfNumSparks * 10.0f;   // 0x82004A20
            lnNumCrashSparks = static_cast<s32>(mrSparkAccumulator);
            mrSparkAccumulator -= static_cast<f32>(lnNumCrashSparks);
        }
        // The spread scales with the contact's speed: full width above 50.0f (0x820138DC), linear below
        // it (0.02f = 1/50, 0x82005574).
        lrMagnitude = rw::math::vpu::Magnitude(lpEvent->mvVelocity);
        if (lrMagnitude > 50.0f)   // 0x820138DC
        {
            lvVelocityRandomness = rw::math::vpu::GetVecFloat_One();
        }
        else
        {
            lvVelocityRandomness = VecFloat(lrMagnitude) * VecFloat(0.02f);   // 0x82005574
        }

        lNormalScaled = lpEvent->mvNormal * VecFloat(1.2f);   // 0x820139F4

        if (lpEvent->meSparkType == Native::eSparkArray_GrindingWorld)
        {
            lMinVelocity.Set(-1.0f, 4.5f, -1.0f);   // 0x820037C8 / 0x820139F0
            lMaxVelocity.Set(1.0f, 13.0f, 1.0f);    // 0x82001C98 / 0x820139EC
        }
        else
        {
            lMinVelocity.Set(-3.0f, 1.5f, -3.0f);   // 0x820139E8 / 0x82004D04
            lMaxVelocity.Set(3.0f, 13.0f, 3.0f);    // 0x8200DD24 / 0x820139EC
        }
        lMinVelocity *= lvVelocityRandomness;
        lMaxVelocity *= lvVelocityRandomness;

        lnNumSparks = lnNumCrashSparks + lnNumRegularSparks;

        lVelInheritanceScaleRandomiser.Prepare(lpEvent->mfVelocityInheritMin, lpEvent->mfVelocityInheritMax);
        lVelRandomiser.Prepare(lMinVelocity, lMaxVelocity);

        while (lnNumSparks != 0)
        {
            --lnNumSparks;

            lRandomisedVelocity = lpEvent->mvVelocity;
            lRandomisedVelocity *= lVelInheritanceScaleRandomiser.RandomInterpolate(mRandom);
            lRandomisedVelocity += lVelRandomiser.RandomiseXYZ(mRandom);

            lrDot = rw::math::vpu::Dot(lNormalScaled, lRandomisedVelocity);
            if (lrDot < 0.0f)   // 0x82001CC0
            {
                lRandomisedVelocity -= lNormalScaled * lrDot;
            }

            const ParticleCpuMonitors& lCpuMonitors =
                ((lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0)
                    ? gaCpuMonitors[1] : gaCpuMonitors[0];
            CgsDev::PerfMonCpuHelper lMonitor(lCpuMonitors.miSpawnSpark);

            // size in [0.5f, 1.0f): (RandomFloat + 1.0f) * 0.5f, 0x82001C98 / 0x82001DA0.
            maSparks[lpEvent->meSparkType].SpawnSpark(lpEvent->mvWorldSpacePoint,
                                                      lRandomisedVelocity,
                                                      (mRandom.RandomFloat() + 1.0f) * 0.5f,
                                                      lpEvent->mfCurrentTime,
                                                      lfRenderTime,
                                                      lfRingTime,
                                                      lpEvent->mfHeightAboveGround,
                                                      lpEvent->mbIsCrashRelated);
        }
    }

    // ---------------------------------------------------------------------------------------------
    // HandleSpawnSparkShowerFromPointEvent @0x82299CC8 (284 instr, DWARF ParticleModule.h:594) --
    // FX-CRASHVFX 2026-09-24. ⭐ THE SPARKS A PLAYER SEES AT A SCRAPE OR A CRASH ON THE CONSOLE: the
    // world-grinding, vehicle-grinding and crash showers EffectsModule::DoSparkShower posts.
    //
    // The record carries a FRAME (mTransform: x = the contact normal, y / z across and along it,
    // w = the contact point) and the shower controller's arguments already lerped by the burst size.
    // Per record, once:
    //   * speed scale = min(1, |mVelocityToInherit| / mfVelocityScaleSpeedThreshold) -- a slow car
    //     throws slow sparks (the spawn-speed bounds are multiplied by it);
    //   * direction randomiser (lateral angle, forward angle, spawn speed, inherited share) between
    //     (latMin, fwdMin, velMin*s, inhMin) and (latMax, fwdMax, velMax*s, inhMax), and position
    //     randomiser (x, y, z offset, size) between (-rX, -rYZ, -rYZ, sizeMin) and (rX, rYZ, rYZ,
    //     sizeMax) -- both assembled with vperm / vsldoi from the record (masks 0x82CDA3C0 /
    //     0x82CDA400 / 0x82CDB420 / 0x82CDB440) and stored as base + range, exactly Prepare's form.
    // Per spark (luNumToSpawn of them, asserted > 0):
    //   * two RandomiseXYZW draws, direction first;
    //   * sin / cos of both angles (the TrigBaseFunctions5 polynomial, lanes (sinL, cosL, sinF, cosF));
    //   * direction = (x * sinL + y * cosL) * cosF + z * sinF; velocity = direction * speed +
    //     inherit * share, then the part heading INTO the surface is reflected:
    //     v -= x * (2 * reflection) * min(dot(v, x), 0);
    //   * position = w + x * ox + y * oy + z * oz; height = position.y - ground;
    //   * SparkArray::SpawnSpark into maSparks[type], the regular bank, stamped with the record's time,
    //     which then steps BACK by (1/60) / count per spark.
    // ---------------------------------------------------------------------------------------------
    void ParticleModule::HandleSpawnSparkShowerFromPointEvent(const SpawnSparkShowerFromPointEvent* lpEvent,
                                                              const ParticleRenderData& lRenderData)
    {
        CGS_ASSERT_AT(( lpEvent->meSparkType >= 0 ) && ( lpEvent->meSparkType < Native::eSparkArray_Max ),
                   "( lpEvent->meSparkType >= 0 ) && ( lpEvent->meSparkType < BrnParticle::Native::eSparkArray_Max )", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1190);

        // PROVISIONAL NAMES, X360-only temporaries as in HandleSpawnSparksFromPointEvent above.
        const f32 lfRenderTime = lRenderData.mfCurrentTime;
        const f32 lfRingTime   = mParticleRenderJobDataSparks.mSparkFrameDataSet.GetFrame(0).mfTimeStamp;

        Native::SparkArray& lSparkArray = maSparks[lpEvent->meSparkType];

        const Vector3 lXAxis             = lpEvent->mTransform.GetX();
        const Vector3 lYAxis             = lpEvent->mTransform.GetY();
        const Vector3 lZAxis             = lpEvent->mTransform.GetZ();
        const Vector3 lSpawnCentre       = lpEvent->mTransform.GetW();
        const Vector3 lVelocityToInherit = lpEvent->mVelocityToInherit;
        const Vector3 lReflectionVector  = lXAxis * VecFloat(lpEvent->mfReflectionAmount * 2.0f);   // 0x82001D9C

        const VecFloat lVehicleSpeed       = rw::math::vpu::Magnitude(lVelocityToInherit);
        const VecFloat lSpeedThreshold     = VecFloat(lpEvent->mfVelocityScaleSpeedThreshold);
        const VecFloat lSpawnVelocityScale = rw::math::vpu::Min(rw::math::vpu::GetVecFloat_One(), lVehicleSpeed / lSpeedThreshold);

        const f32 lfGroundPositionY = lpEvent->mfGroundPositionY;

        BrnEffects::Utils::Vector4Randomiser lParamsARandomiser;   // lateral angle, forward angle, speed, inherited share
        lParamsARandomiser.Prepare(
            Vector4(lpEvent->mLateralAngleMinMaxForwardAngleMinMax.X(),
                    lpEvent->mLateralAngleMinMaxForwardAngleMinMax.Z(),
                    lpEvent->mVelocityMinMaxInheritanceMinMax.X() * lSpawnVelocityScale,
                    lpEvent->mVelocityMinMaxInheritanceMinMax.Z()),
            Vector4(lpEvent->mLateralAngleMinMaxForwardAngleMinMax.Y(),
                    lpEvent->mLateralAngleMinMaxForwardAngleMinMax.W(),
                    lpEvent->mVelocityMinMaxInheritanceMinMax.Y() * lSpawnVelocityScale,
                    lpEvent->mVelocityMinMaxInheritanceMinMax.W()));

        BrnEffects::Utils::Vector4Randomiser lParamsBRandomiser;   // x, y, z offset, spark size
        lParamsBRandomiser.Prepare(
            Vector4(-lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.Z(),
                    -lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.W(),
                    -lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.W(),
                    lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.X()),
            Vector4(lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.Z(),
                    lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.W(),
                    lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.W(),
                    lpEvent->mSparkSizeMinMaxSpawnRadiusXSpawnRadiusYZ.Y()));

        const u32 luNumToSpawn = lpEvent->muNumToSpawn;
        CGS_ASSERT_AT(luNumToSpawn > 0, "luNumToSpawn > 0", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1230);

        // The sparks are spread back in time over one 60 Hz frame (1/60, 0x820139F8).
        f32 lfSpawnTime = lpEvent->mfCurrentTime;
        const f32 lfSpawnTimeStep = (1.0f / 60.0f) / static_cast<f32>(luNumToSpawn);

        for (u32 luCount = 0; luCount < luNumToSpawn; ++luCount)
        {
            const Vector4 lParamsA = lParamsARandomiser.RandomiseXYZW(mRandom);
            const Vector4 lParamsB = lParamsBRandomiser.RandomiseXYZW(mRandom);

            // (sin lateral, cos lateral, sin forward, cos forward)
            const Vector4 lSinCosSinCos =
                CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos2(lParamsA.GetVector());
            const Vector3 lEmitterDirection = (lXAxis * lSinCosSinCos.X() + lYAxis * lSinCosSinCos.Y()) * lSinCosSinCos.W()
                                            + lZAxis * lSinCosSinCos.Z();

            const Vector3 lEmitterVelocity   = lEmitterDirection * lParamsA.Z();
            const Vector3 lInheritedVelocity = lVelocityToInherit * lParamsA.W();
            const Vector3 lSpawnVelocity     = lEmitterVelocity + lInheritedVelocity;

            // The part of the velocity heading into the surface is reflected.
            const VecFloat lVelocityDotNormal = rw::math::vpu::Dot(lSpawnVelocity, lXAxis);
            const VecFloat lClampedDot        = rw::math::vpu::Min(lVelocityDotNormal, rw::math::vpu::GetVecFloat_Zero());
            const Vector3  lRestrictedSpawnVelocity = lSpawnVelocity - lReflectionVector * lClampedDot;

            const Vector3 lSpawnPos = lSpawnCentre + lXAxis * lParamsB.X() + lYAxis * lParamsB.Y() + lZAxis * lParamsB.Z();

            const f32 lfHeightAbovePlane = static_cast<f32>(lSpawnPos.Y()) - lfGroundPositionY;
            const f32 lfSparkSize        = lParamsB.W();

            {
                const ParticleCpuMonitors& lCpuMonitors =
                    ((lRenderData.muFlags & ParticleRenderData::eRenderDataFlagReducedFrameRate) != 0)
                        ? gaCpuMonitors[1] : gaCpuMonitors[0];
                CgsDev::PerfMonCpuHelper lMonitor(lCpuMonitors.miSpawnSpark);

                lSparkArray.SpawnSpark(lSpawnPos,
                                       lRestrictedSpawnVelocity,
                                       lfSparkSize,
                                       lfSpawnTime,
                                       lfRenderTime,
                                       lfRingTime,
                                       lfHeightAbovePlane,
                                       false);
            }

            lfSpawnTime -= lfSpawnTimeStep;
        }
    }

    // =============================================================================================
    // ⭐⭐⭐ THE CRASH DEBRIS BURST -- ParticleModule::HandleFireDebrisBurstEvent @0x8229A660 (DWARF
    // ParticleModule.cpp:1477), FX-CRASHVFX 2026-09-25. It consumes the type-5 record
    // ParticleModule::FireDebrisBurst posts for a crashing / taken-down car (EffectsModule::HandleBurstDebris)
    // and throws the car's debris. For each of the four burst arrays -- Coloured (the car's paint), Shiny,
    // Dark, HighDetail (each array's own preset colour, BrnDebrisArrayParams::mColour) -- the debrisparams'
    // particle count times the record's scale factor, truncated, pieces, each
    //   * placed at a random point of the emitter box (RandomFloat(-h, h) per axis, z drawn first);
    //   * thrown either AT THE CAMERA (when a draw falls below the debrisparams' camera-directed
    //     probability): towards 0.5 above the camera at 7 m/s, lifted by half a gravity drop over the
    //     flight time (the lift is a splat, so the console adds it to x, z and w too); or into a CONE: a
    //     random azimuth and a random angle within the emission-angle variance, at a random speed between the
    //     burst velocity bounds, plus 5.1..20% of the car's velocity;
    //   * a random size between the type's bounds, a random spin axis (RandomUnitVector, inlined), a spin
    //     rate in [0.5, 4.0), and a colour 25%..75% of the way from grey to the base colour, alpha 0.5..0.9
    //     (DebrisColourRandomiser);
    // and spawned into the array directly (BrnDebrisArray::SpawnDebris -- this runs on the dispatch thread).
    // Every fused op is fused; the draws are the console's, in its order; every compare keeps the PPC
    // polarity for a NaN.
    // =============================================================================================
    void ParticleModule::HandleFireDebrisBurstEvent(const FireDebrisBurstEvent* lpEvent)
    {

        s32     lnDebrisTypeLoop;
        s32     lnParticlesLoop;
        s32     lnNumberOfParticlesToSpawn = 0;
        f32     lfParticleSizeMin = 0.0f;
        f32     lfParticleSizeMax = 0.0f;
        Vector3 lvInheritedVelocity;
        Vector4 lvDebrisColour;
        lvDebrisColour.SetZero();

        CGS_ASSERT_AT(lpEvent != 0, "Received a Null Event", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1444);

        f32 lfVelocityMin = lpEvent->mDebrisParams.Burst_VelocityMin();
        f32 lfVelocityMax = lpEvent->mDebrisParams.Burst_VelocityMax();
        f32 lfAnglePhi    = rw::math::fpu::DegToRad(lpEvent->mDebrisParams.Burst_EmissionAngleVariance());   // 0x8200D964
        f32 lfAngleTheta;

        for (lnDebrisTypeLoop = 0; lnDebrisTypeLoop < 4; ++lnDebrisTypeLoop)
        {
            switch (lnDebrisTypeLoop)
            {
            case Native::eDebrisArray_Coloured:
                lvDebrisColour = lpEvent->mvCarColour;
                lnNumberOfParticlesToSpawn = lpEvent->mDebrisParams.Burst_NumParticles_Coloured();
                lfParticleSizeMin = lpEvent->mDebrisParams.Burst_ParticleSizeMin_Coloured();
                lfParticleSizeMax = lpEvent->mDebrisParams.Burst_ParticleSizeMax_Coloured();
                break;

            case Native::eDebrisArray_Shiny:
                lvDebrisColour = maDebris[Native::eDebrisArray_Shiny].Params()->mColour;
                lnNumberOfParticlesToSpawn = lpEvent->mDebrisParams.Burst_NumParticles_Shiny();
                lfParticleSizeMin = lpEvent->mDebrisParams.Burst_ParticleSizeMin_Shiny();
                lfParticleSizeMax = lpEvent->mDebrisParams.Burst_ParticleSizeMax_Shiny();
                break;

            case Native::eDebrisArray_Dark:
                lvDebrisColour = maDebris[Native::eDebrisArray_Dark].Params()->mColour;
                lnNumberOfParticlesToSpawn = lpEvent->mDebrisParams.Burst_NumParticles_Dark();
                lfParticleSizeMin = lpEvent->mDebrisParams.Burst_ParticleSizeMin_Dark();
                lfParticleSizeMax = lpEvent->mDebrisParams.Burst_ParticleSizeMax_Dark();
                break;

            case Native::eDebrisArray_HighDetail:
                lvDebrisColour = maDebris[Native::eDebrisArray_HighDetail].Params()->mColour;
                lnNumberOfParticlesToSpawn = lpEvent->mDebrisParams.Burst_NumParticles_HighDetail();
                lfParticleSizeMin = lpEvent->mDebrisParams.Burst_ParticleSizeMin_HighDetail();
                lfParticleSizeMax = lpEvent->mDebrisParams.Burst_ParticleSizeMax_HighDetail();
                break;

            default:
                CGS_FAIL_AT("Unknown Debris Type in ParticleModule !", CGS_ARTIST_UNITY_PARTICLEMODULE_CPP_FILE, 1500);
                break;
            }

            lnNumberOfParticlesToSpawn = static_cast<s32>(static_cast<f32>(lnNumberOfParticlesToSpawn) * lpEvent->mfScaleFactor);

            BrnEffects::Utils::DebrisColourRandomiser lColourRandomiser;
            lColourRandomiser.Prepare(lvDebrisColour);

            for (lnParticlesLoop = 0; lnParticlesLoop < lnNumberOfParticlesToSpawn; ++lnParticlesLoop)
            {
                f32     lfParticleSize;
                f32     lfRotationalVelocity;
                Vector3 lvVelocity;
                Vector3 lvSpawnOffset;
                Vector3 lvSpawnPosition;
                Vector3 lvRotationAxis;
                Vector4 lvSpawnAngles;

                lvSpawnOffset.Set(
                    mRandom.RandomFloat((-lpEvent->mvEmitterHalfExtents.GetX()).GetFloat(), lpEvent->mvEmitterHalfExtents.GetX()),
                    mRandom.RandomFloat((-lpEvent->mvEmitterHalfExtents.GetY()).GetFloat(), lpEvent->mvEmitterHalfExtents.GetY()),
                    mRandom.RandomFloat((-lpEvent->mvEmitterHalfExtents.GetZ()).GetFloat(), lpEvent->mvEmitterHalfExtents.GetZ()));
                lvSpawnPosition = lpEvent->mSpawnPosition + lvSpawnOffset;

                if (mRandom.RandomFloat() < lpEvent->mDebrisParams.Burst_CameraDirectedBurstProbability())
                {
                    // At the camera: towards half a metre above it at 7 m/s (0x820054D0; 1/7 0x82013AB4), less half the
                    // speed gravity (-9.81f, 0x82013AB8) gives over the flight. The lift is a splat, so it reaches x and z too.
                    Vector3 lvTargetPosition =
                        lpEvent->mCameraPosition + rw::math::vpu::GetVector3_YAxis() * rw::math::vpu::GetVecFloat_Half();
                    lvVelocity = lvTargetPosition - lvSpawnPosition;
                    // The way to the camera is formed again for its length: ARTIST's stack slots need the second difference, no build
                    // shows it either way.
                    f32 lfDistanceToCamera = rw::math::vpu::Magnitude(lvTargetPosition - lvSpawnPosition);
                    lvVelocity = lvVelocity * (7.0f / lfDistanceToCamera)
                               - -9.81f * (0.5f * (lfDistanceToCamera / 7.0f));
                }
                else
                {
                    // Into the cone: (sin, cos) of a random azimuth and of a random angle within the emission variance.
                    lfAngleTheta  = mRandom.RandomFloat(-lfAnglePhi, lfAnglePhi);
                    lvSpawnAngles = CgsNumeric::TrigFunctions<CgsNumeric::TrigBaseFunctions5>::SinCos2(
                        Vector2(mRandom.RandomFloat() * rw::math::fpu::TWO_PI, lfAngleTheta));   // 0x8200D970
                    lvVelocity.Set(lvSpawnAngles.GetY() * lvSpawnAngles.GetZ(),
                                   lvSpawnAngles.GetW(),
                                   lvSpawnAngles.GetX() * lvSpawnAngles.GetW());
                    lvVelocity *= VecFloat(mRandom.RandomFloat(lfVelocityMin, lfVelocityMax));
                    lvInheritedVelocity = lpEvent->mvVelocityToInherit * VecFloat(mRandom.RandomFloat(0.051f, 0.2f));   // 0x82013AC0 / span 0x82013ABC
                    lvVelocity += lvInheritedVelocity;
                }

                lfParticleSize       = mRandom.RandomFloat(lfParticleSizeMin, lfParticleSizeMax);
                lvRotationAxis       = mRandom.RandomUnitVector();
                lfRotationalVelocity = mRandom.RandomFloat(0.5f, 4.0f);   // 0x82001DA0 / span 3.5f 0x82009BA0
                const Vector4 lRandomisedColour = lColourRandomiser.Randomise(mRandom);

                maDebris[lnDebrisTypeLoop].SpawnDebris(lvSpawnPosition, lvVelocity, lvRotationAxis, lRandomisedColour,
                                                       lfRotationalVelocity, lfParticleSize, lpEvent->mfCurrentTime);
            }
        }
    }
}
