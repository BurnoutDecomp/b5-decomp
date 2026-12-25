// ParticleModule::SpawnDebris (DWARF ParticleModule.cpp:2019, ARTIST 0x8228A3E8), the update thread's end of the debris chain:
// EffectsModule and JumpStateMachine append records here, PreRenderUpdate posts what is left of the batch, and
// ProcessEventQueue's eParticleEvent_DebrisBatchSpawn case hands each record to BrnDebrisArray::SpawnDebris.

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
    void ParticleModule::SpawnDebris(const Vector3 lPoint, const Vector3 lVelocity, const Native::EDebrisArrayID leType,
                                     const Vector3 lRotationAxis, const f32 lfSize, const f32 lfSpawnTime, const Vector4 lColour)
    {
        f32 lfRotationAmount;
        const f32 lfMinRotation = 1.0f;   // 0x82001C98
        const f32 lfMaxRotation = 4.0f;   // span 3.0f 0x8200DD24
        lfRotationAmount = mRandom.RandomFloat(lfMinRotation, lfMaxRotation);

        CGS_ASSERT_AT(mDebrisSpawnBufferHeader.mu16DebrisCount < KU_NUM_DEBRIS_IN_SPAWN_BUFFER,
                   "mDebrisSpawnBufferHeader.mu16DebrisCount < KU_NUM_DEBRIS_IN_SPAWN_BUFFER", CGS_ARTIST_FILE_PARTICLEMODULE_CPP, 1935);

        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvPositionPlusSize.SetVector3(lPoint);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvPositionPlusSize.SetPlus(lfSize);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvVelocityPlusSpawnTime.SetVector3(lVelocity);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvVelocityPlusSpawnTime.SetPlus(lfSpawnTime);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvRotationAxisPlusRotationAmount.SetVector3(lRotationAxis);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvRotationAxisPlusRotationAmount.SetPlus(lfRotationAmount);
        mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].meType = leType;

        // Only the painted debris takes the caller's colour, randomised; every other type has its preset's.
        if (leType == Native::eDebrisArray_Coloured)
        {
            BrnEffects::Utils::DebrisColourRandomiser lColourRandomiser;
            lColourRandomiser.Prepare(lColour);
            mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvColour = lColourRandomiser.Randomise(mRandom);
        }
        else
        {
            mpDebrisSpawnBuffer[mDebrisSpawnBufferHeader.mu16DebrisCount].mvColour = maDebris[leType].Params()->mColour;
        }

        ++mDebrisSpawnBufferHeader.mu16DebrisCount;

        // A full buffer goes to the dispatch thread at once.
        if (mDebrisSpawnBufferHeader.mu16DebrisCount == KU_NUM_DEBRIS_IN_SPAWN_BUFFER)
        {
            u8* lpData = static_cast<u8*>(mInterThreadEventQueue.AllocateEventSafe(eParticleEvent_DebrisBatchSpawn,
                mDebrisSpawnBufferHeader.mu16DebrisCount * sizeof(DebrisBatchSpawnEvent::DebrisSpawnData) + sizeof(DebrisBatchSpawnEvent)));
            if (lpData != 0)
            {
                CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(lpData) & 0xF) == 0,
                           "(((uint32_t)lpData) & 0xf) == 0", CGS_ARTIST_FILE_PARTICLEMODULE_CPP, 1971);
                memcpy(lpData, &mDebrisSpawnBufferHeader, sizeof(DebrisBatchSpawnEvent));
                memcpy(lpData + sizeof(DebrisBatchSpawnEvent), mpDebrisSpawnBuffer,
                       mDebrisSpawnBufferHeader.mu16DebrisCount * sizeof(DebrisBatchSpawnEvent::DebrisSpawnData));
            }
            mDebrisSpawnBufferHeader.mu16DebrisCount = 0;
        }
    }
}

#undef CGS_ARTIST_FILE_PARTICLEMODULE_CPP
