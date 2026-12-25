// =============================================================================
// GameSource/Effects/BrnEffectsGlassManager.cpp
//
// BrnEffects::BrnGlassSmashEffect -- one glass-smash VFX slot.
// BrnEffects::BrnEffectsGlassManager -- the owning per-frame manager.
// =============================================================================
#include "GameSource/Effects/BrnEffectsGlassManager.h"
#include "GameSource/Effects/Particles/ParticleModule.h"          // BrnParticle::ParticleModule / LionEffect
#include "GameSource/Effects/Particles/BrnParticleDescription.h"  // BrnParticle::ParticleDescription::HashString
#include "GameSource/Effects/SharedIO/BrnEffectsModuleIO_InputBuffer.h"   // BrnEffects::EffectsIO::InputBuffer
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleOutputInterface.h"  // VehicleOutputInterface::PhysicalTrafficStateQueue
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"           // BrnPhysics::Vehicle::PhysicalTrafficState
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE_BRNEFFECTSGLASSMANAGER_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\BrnEffectsGlassManager.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/BrnEffectsGlassManager.cpp"

namespace BrnEffects
{
    // dword_82CDAFA0 (.data 0xFFFFFFFF, loaded at 0x8228F3D0) is the unity's own copy of the header constant
    // CgsSceneManager::K_INVALID_ENTITY_ID (CgsEntityId.h: `static const EntityId`, a class object the compiler
    // does not fold), stored into mVehicleID on Reset.

    // Reset @ 0x8228F298
    //   Stop any LION effect this slot still owns, then clear the slot to idle:
    //   identity local transform, invalid effect handle, no end-time, inactive,
    //   and the module's reset vehicle id.
    //
    //   luEffectInstance is the manager slot index (asserted < KU_MAX_GLASS_EFFECTS);
    //   it is validated but otherwise unused -- Reset operates on `this`.
    void BrnGlassSmashEffect::Reset(u32 luEffectInstance, BrnParticle::ParticleModule* lpParticleModule)
    {
        CGS_ASSERT_AT(luEffectInstance < KU_MAX_GLASS_EFFECTS,
                   "luEffectInstance < KU_MAX_GLASS_EFFECTS", CGS_ARTIST_FILE_BRNEFFECTSGLASSMANAGER_H, 50);

        // Resolve the slot; GetLionEffect returns NULL unless the stored handle still
        // matches (the X360 build inlines this resolve + its own 'luArrayIndex <
        // KU_MAX_PLAYING_EFFECTS' assert here). Stop it only if ours.
        BrnParticle::LionEffect* lpLionEffect = lpParticleModule->GetLionEffect(mGlassEffectHandle);
        if (lpLionEffect != NULL)
        {
            lpParticleModule->StopLionEffect(lpLionEffect);
        }

        mGlassEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
        mLocalTransform.SetIdentity();
        mGlassEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
        mVehicleID = CgsSceneManager::K_INVALID_ENTITY_ID;        // 0x82CDAFA0
        mfEffectEndTime = 0.0f;
        mbEffectActive = false;
    }

    // FireGlassEffect @ 0x82295D50
    //   Claim the next round-robin glass slot, reset it, start the LION
    //   'Glass_shattering' effect at world index 0, and -- only if that effect's
    //   handle resolves to its slot -- seat it: the LION effect's world transform is
    //   lEffectTransform (the shatter's world placement) and the slot caches the shatter
    //   transform RELATIVE to the vehicle (lEffectTransform * the AFFINE inverse of
    //   lVehicleTransform -- see the banner above) plus its end-time / owning vehicle /
    //   active flag, so per-frame updates can re-attach it as the vehicle moves. When
    //   StartLionEffect hands back a stale/recycled handle the slot is left reset (only
    //   Reset ran).
    void BrnEffectsGlassManager::FireGlassEffect(const Matrix44Affine& lEffectTransform,
                                                 const Matrix44Affine& lVehicleTransform,
                                                 CgsSceneManager::EntityId lVehicleEntity,
                                                 f32 lfCurrentTime)
    {
        BrnGlassSmashEffect* lpNextEffect = &maGlassEffects[muNextGlassEffect];
        lpNextEffect->Reset(muNextGlassEffect, mpParticleModule);
        muNextGlassEffect = (muNextGlassEffect + 1) & (KU_MAX_GLASS_EFFECTS - 1);

        lpNextEffect->mGlassEffectHandle = mpParticleModule->StartLionEffect(KPC_GLASS_SHATTER_EFFECT, 0);

        // A recycled handle leaves the slot as Reset did.
        BrnParticle::LionEffect* const lpLionEffect = mpParticleModule->GetLionEffect(lpNextEffect->mGlassEffectHandle);
        if (lpLionEffect != NULL)
        {
            lpLionEffect->SetTransform(lEffectTransform);

            // The slot keeps the shatter in the vehicle's frame, for the updates to put back as the vehicle moves.
            lpNextEffect->mLocalTransform = lEffectTransform * Inverse(Matrix44Affine(lVehicleTransform));
            lpNextEffect->mVehicleID      = lVehicleEntity;
            lpNextEffect->mfEffectEndTime = lfCurrentTime + kfLionGlassFillInEffectTime;
            lpNextEffect->mbEffectActive  = true;
        }
    }

    // UpdateVehicleEffectPositions @ 0x8228D208 (DWARF BrnEffectsGlassManager.cpp:132): stop the effects whose time is up, then move
    // the others with their traffic vehicle or race car.
    void BrnEffectsGlassManager::UpdateVehicleEffectPositions(const EffectsIO::InputBuffer* lpInput,
                                                              f32 lfCurrentTime)
    {
        u32 luEffectLoop;

        for (luEffectLoop = 0; luEffectLoop < KU_MAX_GLASS_EFFECTS; ++luEffectLoop)
        {
            if (maGlassEffects[luEffectLoop].mbEffectActive && maGlassEffects[luEffectLoop].mfEffectEndTime < lfCurrentTime)
            {
                BrnParticle::LionEffect* const lpLionEffect =
                    mpParticleModule->GetLionEffect(maGlassEffects[luEffectLoop].mGlassEffectHandle);
                if (lpLionEffect != NULL)
                {
                    mpParticleModule->StopLionEffect(lpLionEffect);
                }
                maGlassEffects[luEffectLoop].mbEffectActive     = false;
                maGlassEffects[luEffectLoop].mGlassEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
            }
        }

        {
            s32 lnVehicleLoop;
            const BrnPhysics::Vehicle::VehicleOutputInterface::PhysicalTrafficStateQueue* lpVehicleQueue =
                static_cast<const BrnPhysics::Vehicle::VehicleOutputInterface::PhysicalTrafficStateQueue*>(
                    lpInput->GetVehiclePhysicalStateQueue());
            CGS_ASSERT_AT(lpVehicleQueue != NULL, "lpVehicleQueue != NULL", CGS_ARTIST_FILE, 165);

            s32 lnNumVehicles = lpVehicleQueue->GetLength();
            for (lnVehicleLoop = 0; lnVehicleLoop < lnNumVehicles; ++lnVehicleLoop)
            {
                const BrnPhysics::Vehicle::PhysicalTrafficState lpVehicleEvent(lpVehicleQueue->GetEvent(lnVehicleLoop));

                for (luEffectLoop = 0; luEffectLoop < KU_MAX_GLASS_EFFECTS; ++luEffectLoop)
                {
                    if (maGlassEffects[luEffectLoop].mbEffectActive
                        && static_cast<u32>(maGlassEffects[luEffectLoop].mVehicleID) == static_cast<u32>(lpVehicleEvent.mEntityID))
                    {
                        BrnParticle::LionEffect* const lpLionEffect =
                            mpParticleModule->GetLionEffect(maGlassEffects[luEffectLoop].mGlassEffectHandle);
                        if (lpLionEffect != NULL)
                        {
                            const Matrix44Affine lUpdatedTransform = maGlassEffects[luEffectLoop].mLocalTransform * lpVehicleEvent.mTransform;
                            lpLionEffect->SetTransform(lUpdatedTransform);
                        }
                    }
                }
            }
        }

        {
            s32 lnRaceCarLoop;
            const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpRaceCarQueue =
                static_cast<const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*>(
                    lpInput->GetActiveRaceCarInterface());
            CGS_ASSERT_AT(lpRaceCarQueue != NULL, "lpRaceCarQueue != NULL", CGS_ARTIST_FILE, 204);

            for (lnRaceCarLoop = 0; lnRaceCarLoop < 8; ++lnRaceCarLoop)
            {
                EActiveRaceCarIndex leCurrentRaceCarIndex = static_cast<EActiveRaceCarIndex>(lnRaceCarLoop);
                if (lpRaceCarQueue->IsRaceCarActive(leCurrentRaceCarIndex))
                {
                    CgsSceneManager::EntityId lRaceCarEntityId = lpRaceCarQueue->GetRaceCarState(leCurrentRaceCarIndex)->mEntityId;
                    Matrix44Affine lRaceCarMatrix = lpRaceCarQueue->GetRaceCarState(leCurrentRaceCarIndex)->mTransform;

                    for (luEffectLoop = 0; luEffectLoop < KU_MAX_GLASS_EFFECTS; ++luEffectLoop)
                    {
                        if (maGlassEffects[luEffectLoop].mbEffectActive
                            && static_cast<u32>(maGlassEffects[luEffectLoop].mVehicleID) == static_cast<u32>(lRaceCarEntityId))
                        {
                            const u32 lGlassEffectHandle = maGlassEffects[luEffectLoop].mGlassEffectHandle;
                            BrnParticle::LionEffect* lpLionEffect = mpParticleModule->GetLionEffect(lGlassEffectHandle);
                            if (lpLionEffect != NULL)
                            {
                                const Matrix44Affine lUpdatedTransform = maGlassEffects[luEffectLoop].mLocalTransform * lRaceCarMatrix;
                                lpLionEffect->SetTransform(lUpdatedTransform);
                            }
                        }
                    }
                }
            }
        }
    }

    // =====================================================================================
    // Construct(ParticleModule*) / Destruct  (DWARF BrnEffectsGlassManager.h:63)
    //
    // No X360 export: both are INLINED into EffectsModule::Construct @0x8228FE98 /
    // ::Destruct @0x8227FD78. Construct binds the module the slots start and stop their LION
    // effects through and puts every slot in the idle state -- which is BrnGlassSmashEffect::
    // Reset @0x8228F298 without the StopLionEffect leg, since a fresh slot owns no effect yet
    // (its handle is not KU_HANDLE_INVALID until this runs). The round-robin cursor starts at 0.
    // Destruct has nothing to release: the slot array is embedded and the module pointer is
    // borrowed.
    // =====================================================================================
    void BrnEffectsGlassManager::Construct(BrnParticle::ParticleModule* lpParticleModule)
    {
        mpParticleModule  = lpParticleModule;
        muNextGlassEffect = 0;

        for (u32 luEffect = 0; luEffect < KU_MAX_GLASS_EFFECTS; ++luEffect)
        {
            BrnGlassSmashEffect& lrEffect = maGlassEffects[luEffect];
            lrEffect.mLocalTransform.SetIdentity();
            lrEffect.mGlassEffectHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
            lrEffect.mfEffectEndTime    = 0.0f;
            lrEffect.mbEffectActive     = false;
            lrEffect.mVehicleID = CgsSceneManager::K_INVALID_ENTITY_ID;
        }
    }

    void BrnEffectsGlassManager::Destruct()
    {
    }
}

#undef CGS_ARTIST_FILE_BRNEFFECTSGLASSMANAGER_H
#undef CGS_ARTIST_FILE
