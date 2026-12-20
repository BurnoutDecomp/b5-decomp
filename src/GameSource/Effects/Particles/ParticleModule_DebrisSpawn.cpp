// =================================================================================================
// GameSource/Effects/Particles/ParticleModule_DebrisSpawn.cpp
//
//   BrnParticle::ParticleModule::SpawnDebris -- THE DEBRIS PRODUCER.
//
// The update-thread end of the debris chain, and the reason nothing ever spawned: every other
// link was written and this one had no body anywhere in the tree.
//
//   <a producer: JumpStateMachine::FireWheelDebris / EffectsModule::HandleCrashingTrail /
//                EffectsModule::BurstAreaEmitParticles>
//     -> ParticleModule::SpawnDebris                  (HERE)
//        -> the 32-entry spawn buffer (mu16SpawnBufferCount / mpSparkSpawnBuffer)
//        -> on the 32nd record: mInterThreadEventQueue.AllocateEventSafe(type 4, 32*80 + 16)
//   ParticleModule::PreRenderUpdate                   -- publishes any part-full remainder
//   ParticleModule::ProcessEventQueue, case 4         -- walks the batch
//     -> BrnDebrisArray::SpawnDebris
//
// THE RECORD is DebrisBatchSpawnEvent::DebrisSpawnData, 80 bytes, and this function writes all
// five of its fields:
//   +0x00 mvPositionPlusSize                {lvPosition.xyz,     lfSize}
//   +0x10 mvVelocityPlusSpawnTime           {lvVelocity.xyz,     lfSpawnTime}
//   +0x20 mvRotationAxisPlusRotationAmount  {lvRotationAxis.xyz, mRandom.RandomFloat(1, 4)}
//   +0x30 mvColour
//   +0x40 meType
// The original spells each of the first three as a read-modify-write pair (insert the xyz lanes,
// store, reload through a stack quad to drop the w scalar in, store again); the net effect is the
// brace-init below -- one 16-byte record write either way.
//
// THE ROTATION AMOUNT IS A RING DRAW, TAKEN FIRST. The original's inlined draw is
// CgsNumeric::Random::RandomFloat(lfMin, lfMax) exactly -- read the current ring slot, refill THAT
// slot, step the LCG, bump the cursor -- with a span of 3.0 over a minimum of 1.0, i.e.
// RandomFloat(1.0f, 4.0f). It runs BEFORE the buffer-space assert and before any record store,
// which is what fixes its place in the module's LCG stream. Note it draws from the ParticleModule's
// own mRandom; JumpStateMachine::FireWheelDebris draws from the EffectsModule's. Two independent
// streams, and the original keeps them that way.
//
// THE COLOUR HAS TWO ARMS, and only one of them uses the caller's lvColour:
//   * type != eDebrisArray_Coloured -> the array's own preset colour (mpParams->mColour, the
//     preset's +0x20). The caller's colour is ignored, which is why FireWheelDebris can pass
//     white for its type-2 burst.
//   * type == eDebrisArray_Coloured -> lvColour DESATURATED TOWARD ITS OWN MEAN and then
//     randomised. The five vectors that shape it are DebrisColourRandomiser's private statics
//     (DWARF BrnEffectsUtils.h:215..:219, defined in BrnEffectsUtils.cpp:31..:35) -- dynamically
//     initialised, so a literal read of their storage returns zero by definition -- and each value
//     was recovered by disassembling its startup initialiser (0x82C49FD8..0x82C4A088):
//         K_VECTOR4_ONETHIRD_ONETHIRD_ONETHIRD_ZERO  (0.33333, 0.33333, 0.33333, 0)  what the 4-lane dot averages
//         K_VECFLOAT_MINSATURATION 0.25              the LOW  saturation fraction
//         K_VECFLOAT_MAXSATURATION 0.75              the HIGH saturation fraction
//         K_VECFLOAT_MINBRIGHTNESS 0.5               the LOW  bound's w lane
//         K_VECFLOAT_MAXBRIGHTNESS 0.9               the HIGH bound's w lane
//     so low  = grey + (colour - grey) * 0.25, with w = 0.5
//        high = grey + (colour - grey) * 0.75, with w = 0.9
//     and DebrisColourRandomiser::Randomise draws inside that pair (its own w lane is a
//     brightness scale; it forces the result's alpha back to 1).
// =================================================================================================

#include "GameSource/Effects/Particles/ParticleModule.h"
#include "GameSource/Effects/BrnEffectsDebrisColourRandomiser.h"   // Utils::DebrisColourRandomiser
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT

#include <cstring>   // memcpy (the batch publish)
#define CGS_ARTIST_FILE_PARTICLEMODULE_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Particles/ParticleModule.cpp"

namespace BrnParticle
{
    // DWARF ParticleModule.cpp:101. The spawn buffer holds KU_NUM_DEBRIS_IN_SPAWN_BUFFER records; the console asserts
    // against it and publishes the moment the count reaches it. Prepare allocates the buffer
    // as 2560 bytes at 16-byte alignment, which is exactly 32 * 80.
    const u16 KU_NUM_DEBRIS_IN_SPAWN_BUFFER = 32;

    // ---------------------------------------------------------------------------------------------
    // SpawnDebris
    // ---------------------------------------------------------------------------------------------
    void ParticleModule::SpawnDebris(Native::EDebrisArrayID leDebrisType,
                                     Vector3 lvPosition,
                                     Vector3 lvVelocity,
                                     Vector3 lvRotationAxis,
                                     Vector4 lvColour,
                                     f32 lfSize,
                                     f32 lfSpawnTime)
    {
        // The ring draw comes first -- before the assert, before any store.
        const f32 lfRotationAmount = mRandom.RandomFloat(1.0f, 4.0f);

        CGS_ASSERT_AT(mu16SpawnBufferCount < KU_NUM_DEBRIS_IN_SPAWN_BUFFER,
                   "mDebrisSpawnBufferHeader.mu16DebrisCount < KU_NUM_DEBRIS_IN_SPAWN_BUFFER", CGS_ARTIST_FILE_PARTICLEMODULE_CPP, 1935);

        DebrisBatchSpawnEvent::DebrisSpawnData* const lpRecord =
            static_cast<DebrisBatchSpawnEvent::DebrisSpawnData*>(mpSparkSpawnBuffer)
            + mu16SpawnBufferCount;

        lpRecord->mvPositionPlusSize.SetVector(lvPosition.GetVector());
        lpRecord->mvPositionPlusSize.SetPlus(lfSize);
        lpRecord->mvVelocityPlusSpawnTime.SetVector(lvVelocity.GetVector());
        lpRecord->mvVelocityPlusSpawnTime.SetPlus(lfSpawnTime);
        lpRecord->mvRotationAxisPlusRotationAmount.SetVector(lvRotationAxis.GetVector());
        lpRecord->mvRotationAxisPlusRotationAmount.SetPlus(lfRotationAmount);
        lpRecord->meType                           = leDebrisType;

        if (leDebrisType != Native::eDebrisArray_Coloured)
        {
            // The array's own preset colour.
            lpRecord->mvColour = maDebris[leDebrisType].Params()->mColour;
        }
        else
        {
            // The caller's colour pushed toward its own RGB mean and randomised inside that window:
            // DebrisColourRandomiser::Prepare(Vector4) (DWARF BrnEffectsUtils.h:183) holds the five constants.
            BrnEffects::Utils::DebrisColourRandomiser lRandomiser;
            lRandomiser.Prepare(lvColour);
            Vector4 lvDebrisColour = lRandomiser.Randomise(mRandom);
            lpRecord->mvColour = lvDebrisColour;
        }

        mu16SpawnBufferCount = static_cast<u16>(mu16SpawnBufferCount + 1);

        // A full buffer publishes itself immediately; a part-full one waits for PreRenderUpdate.
        if (mu16SpawnBufferCount == KU_NUM_DEBRIS_IN_SPAWN_BUFFER)
        {
            const s32 liSize = static_cast<s32>(KU_NUM_DEBRIS_IN_SPAWN_BUFFER) * 80 + 16;
            void* const lpData = mInterThreadEventQueue.AllocateEventSafe(
                                     eParticleEvent_DebrisBatchSpawn, liSize);
            if (lpData != 0)
            {
                CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpData) & 0xF) == 0,
                           "(((uint32_t)lpData) & 0xf) == 0", CGS_ARTIST_FILE_PARTICLEMODULE_CPP, 1971);
                memcpy(lpData, &mu16SpawnBufferCount, 16);
                memcpy(static_cast<u8*>(lpData) + 16, mpSparkSpawnBuffer,
                       static_cast<size_t>(mu16SpawnBufferCount) * 80);
            }
            mu16SpawnBufferCount = 0;
        }
    }
}

#undef CGS_ARTIST_FILE_PARTICLEMODULE_CPP
