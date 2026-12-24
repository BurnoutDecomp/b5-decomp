#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS // ARTIST 0x82286740 references 0x82007258.
// ============================================================================
// GameSource/Effects/Props/PropCollisions.cpp
//
// The prop-strike VFX, reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   PropCollisions::Initialise                @ 0x822937A8
//   PropCollisions::BuildPropToMaterialTable  @ 0x82288640
//   PropCollisions::UpdateLocatorVfx          @ 0x822993A0
//   VFXRuntimeMaterialLef::CreateEffect       @ 0x822936F0
//   VFXRuntimeMaterialLef::TriggerLocators    @ 0x82299168
//
// ⭐⭐⭐ FX-CRASHVFX 2026-09-25 (item 6). The PropCollisions bodies are new. TriggerLocators is RE-DERIVED from
// the ARTIST words -- the 2026-07-04 body (Niaz, wave40) ran all four rows of the effect's frame through the
// prop transform. The console carries only the locator's POSITION through the prop transform (three fused
// vmaddfp, 0x822992D4..0x822992EC); the basis is the car's velocity direction and the two crosses of it with
// the world up axis, stored as they are. The body also normalised through rw::math::vpu::Normalize; the
// console refines vrsqrtefp twice (RefinedRsqrt) and has no zero guard. CreateEffect is unchanged: it matches
// 0x822936F0 word for word.
// ============================================================================
#define CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Effects/Props/PropCollisions.cpp"
#include "GameSource/Effects/Props/PropCollisions.h"
#include "rw/math/vpu/matrix44affine_operation.h"                               // TransformPoint
#include "GameSource/Effects/Particles/ParticleModule.h"                        // BrnParticle::ParticleModule, LionEffect
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"        // BrnPhysics::Vehicle::RaceCarState
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h" // BrnWorld::PropEntityIO::PropVFXLocatorEvent
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"                    // CgsModule::BaseEventQueue (GetLength / GetEvent)
#include "GameSource/Director/Camera/Camera.h"                                  // BrnDirector::Camera::Camera (GetTransform)
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h"               // BrnPhysics::Props::PropPhysicsDataHeader
#include "GameShared/GameClasses/Numeric/CgsRandom.h"                           // CgsNumeric::Random
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                              // CGS_ASSERT

#include "types.hpp"   // uintptr_t

// Static storage for the effect ring (one definition per TU).
// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\SharedClasses\\Graphics/VFXPropsResourceType.h".

namespace BrnEffects
{
    u32 VFXRuntimeMaterialLef::mNextEffect = 0;
    u32 VFXRuntimeMaterialLef::maEffectHandles[kuSizeOfEffectsArray] = { 0 };
}

namespace BrnEffects
{
namespace
{
    typedef rw::math::vpu::Vector3        Vector3;
    typedef rw::math::vpu::Matrix44Affine Matrix44Affine;
}

    // -----------------------------------------------------------------------
    // VFXRuntimeMaterialLef::Initialise (DWARF PropCollisions.cpp:33), as PropCollisions::Initialise inlines it:
    // five `stw -1` into dword_82FAB624..0x82FAB634, then `stw 0` into dword_82FAB698.
    // -----------------------------------------------------------------------
    void VFXRuntimeMaterialLef::Initialise()
    {
        for (u32 luEffect = 0; luEffect < kuSizeOfEffectsArray; ++luEffect)
            maEffectHandles[luEffect] = BrnParticle::LionEffect::KU_HANDLE_INVALID;
        mNextEffect = 0;
    }

    // -----------------------------------------------------------------------
    // CreateEffect  (X360 0x822936F0)
    //
    // Round-robins one of the five VFX effect slots: when the slot is already
    // playing it is stopped, then a fresh LION effect is started under the given
    // (already-hashed) locator name, its handle is recorded, and the resolved
    // playing slot is returned. mNextEffect advances modulo kuSizeOfEffectsArray
    // (the asm's 0xCCCCCCCD reciprocal-multiply mod-5) whether or not it resolved.
    // -----------------------------------------------------------------------
    BrnParticle::LionEffect* VFXRuntimeMaterialLef::CreateEffect(
        BrnParticle::ParticleModule& lParticleModule,
        u32 lHashName)
    {
        BrnParticle::LionEffect* lpLionEffect = NULL;

        if (lHashName != 0)
        {
            BrnParticle::LionEffect* lpCurrentEffect =
                lParticleModule.GetLionEffect(maEffectHandles[mNextEffect]);
            if (lpCurrentEffect != NULL)
            {
                lParticleModule.StopLionEffect(lpCurrentEffect);
            }

            const u32 lEffectHandle =
                lParticleModule.StartLionEffect(lHashName, "VFXRuntimeMaterialLef StartEffect", 0);   // 0x82293744
            maEffectHandles[mNextEffect] = lEffectHandle;
            lpLionEffect = lParticleModule.GetLionEffect(lEffectHandle);

            mNextEffect = (mNextEffect + 1) % kuSizeOfEffectsArray;
        }

        return lpLionEffect;
    }

    // -----------------------------------------------------------------------
    // TriggerLocators  (X360 0x82299168, DWARF PropCollisions.cpp:56)
    //
    // For each locator of the struck prop's material (a 0x50 stride), CreateEffect on the locator's hash, and
    // when it resolves:
    //   forward = v x rsqrt(|v|^2)   the car's velocity (+0x330); `vmsum3fp128`, `vrsqrtefp` + two refinements,
    //                                `vmulfp128` on all four lanes (0x822991FC..0x82299280). No zero guard.
    //   right   = Y x forward, normalised the same way (the up row unk_82181510, 0x82299284..0x822992D8);
    //   up      = forward x right   (0x822992F0..0x82299300);
    //   w       = ((prop.w + prop.x lx) + prop.y ly) + prop.z lz -- the locator through the prop transform, three
    //             fused vmaddfp on the splatted locator lanes (0x822992CC..0x822992EC);
    // SetTransform(right, up, forward, w), SetVelocity(v) (`ori 0x24`) and SetStateBlendFactor(lRandom.RandomFloat())
    // (0x8229932C..0x8229937C). The two time arguments are never read.
    // -----------------------------------------------------------------------
    void VFXRuntimeMaterialLef::TriggerLocators(
        BrnParticle::ParticleModule&                lParticleModule,
        f32                                         /*lfCurrentTimeStep*/,
        f32                                         /*lfCurrentTime*/,
        const rw::math::vpu::Matrix44Affine&        lPropTransform,
        const BrnParticle::VFXLocator*              lpLocatorArray,
        u32                                         lNumLocators,
        const BrnPhysics::Vehicle::RaceCarState*    lpRaceCarState,
        CgsNumeric::Random&                         lRandom)
    {
        CGS_ASSERT_AT((static_cast<u32>(reinterpret_cast<uintptr_t>(lpLocatorArray)) & 15u) == 0u,
                   "( ( (uint32_t)lpLocatorArray ) & 15 ) == 0", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 59);

        for (u32 i = 0; i < lNumLocators; ++i)
        {
            const BrnParticle::VFXLocator& lLocator = lpLocatorArray[i];                   // :63
            BrnParticle::LionEffect* lpEffect = CreateEffect(lParticleModule, lLocator.GetHash());   // :65
            if (lpEffect != NULL)
            {
                // The effect faces along the car's velocity, upright (0x822991FC..0x82299304).
                const Vector3 lRaceCarVelocity = lpRaceCarState->mLinearVelocity;          // :69
                const Vector3 lZAxis = rw::math::vpu::Normalize(lRaceCarVelocity);         // :77
                const Vector3 lUp    = rw::math::vpu::GetVector3_YAxis();                  // :78
                const Vector3 lCross = rw::math::vpu::Cross(lUp, lZAxis);                  // :79
                const Vector3 lXAxis = rw::math::vpu::Normalize(lCross);                   // :80
                const Vector3 lYAxis = rw::math::vpu::Cross(lZAxis, lXAxis);               // :81
                const Vector3 lWAxis = rw::math::vpu::TransformPoint(lLocator.mPosition, lPropTransform);   // :82
                Matrix44Affine lTransform(lXAxis, lYAxis, lZAxis, lWAxis);                 // :83
                lpEffect->SetTransform(lTransform);
                lpEffect->SetVelocity(lRaceCarVelocity);
                const f32 lfStateBlend = lRandom.RandomFloat();                            // :89
                lpEffect->SetStateBlendFactor(lfStateBlend);
            }
        }
    }

    // -----------------------------------------------------------------------
    // PropCollisions::Initialise  (X360 0x822937A8, DWARF PropCollisions.cpp:144)
    //   BuildPropToMaterialTable, then VFXRuntimeMaterialLef::Initialise and mRandom.Construct() -- the default
    //   seed 0xC87CD8C91AD0891B, the first ring slot 1.0, seven AddRandomFloatToBuffer and the cursor back to 0
    //   (0x822937D8..0x822939CC), all inlined.
    // -----------------------------------------------------------------------
    void PropCollisions::Initialise()
    {
        BuildPropToMaterialTable();
        VFXRuntimeMaterialLef::Initialise();
        mRandom.Construct();

    }

    // -----------------------------------------------------------------------
    // PropCollisions::MapPropTypeToMaterial  (DWARF PropCollisions.cpp:272)
    // -----------------------------------------------------------------------
    const PropToVFXMaterialMapping* PropCollisions::MapPropTypeToMaterial(u32 luPropTypeFromSpy) const
    {
        const PropToVFXMaterialMapping* lpMaterial = 0;   // :279
        if (luPropTypeFromSpy < KU_MAX_PROP_TYPE_MAPPINGS)
            lpMaterial = &maPropToMaterialMappings[luPropTypeFromSpy];
        return lpMaterial;
    }

    // -----------------------------------------------------------------------
    // PropCollisions::BuildPropToMaterialTable  (X360 0x82288640, DWARF PropCollisions.cpp:285)
    //
    // Every prop type starts with no material. Then each VFX prop of the collection is matched to the first
    // physics prop type that has its 64-bit id (`ld r11, 0x30(type) ; cmpld`). The matched type takes the
    // prop's unbroken state's material (state 0) and its smashed state's (state 1), when the prop has them.
    // A state may carry no material or exactly one (the asserts at lines 324 / 332).
    // -----------------------------------------------------------------------
    void PropCollisions::BuildPropToMaterialTable()
    {
        typedef BrnPhysics::Props::PropPhysicsDataHeader PropPhysicsDataHeader;
        CGS_STATIC_ASSERT((KU_MAX_PROP_TYPE_MAPPINGS == BrnPhysics::Props::KU_MAX_PROP_TYPES),
                      "maPropToMaterialMappings[500] is KU_MAX_PROP_TYPES");

        CgsResource::ResourcePtr<PropPhysicsDataHeader> lpPhysics(mPropDataResourceHandle);   // :290 0x82288690
        const BrnParticle::VFXPropCollection* const lpPropCollection = mVFXPropCollection.GetMemoryResource();   // :294
        const BrnParticle::VFXProp* const lpaPropArray = lpPropCollection->GetTable();     // :295
        const u32 lNumProps = lpPropCollection->GetTableSize();                            // :296

        CGS_ASSERT_AT(lpPhysics->GetNumberOfPropTypes() <= BrnPhysics::Props::KU_MAX_PROP_TYPES,
                   "lpPhysics->GetNumberOfPropTypes() <= BrnPhysics::Props::KU_MAX_PROP_TYPES", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 298);

        for (u32 j = 0; j < KU_MAX_PROP_TYPE_MAPPINGS; ++j)                                // :300
        {
            maPropToMaterialMappings[j].mpUnBrokenVFXMaterial = NULL;                      // :302
            maPropToMaterialMappings[j].mpSmashingVFXMaterial = NULL;                      // :303
        }

        for (u32 i = 0; i < lNumProps; ++i)                                                // :306
        {
            const BrnParticle::VFXProp& lProp = lpaPropArray[i];                           // :308
            const u32 luNumPropStates = lProp.GetNumStates();                              // :309
            CGS_ASSERT_AT(luNumPropStates <= 2, "luNumPropStates <= 2", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 310);
            CgsResource::ID lID;                                                           // :312
            lID.SetHash(lProp.GetPropID());

            for (u32 j = 0; j < lpPhysics->GetNumberOfPropTypes(); ++j)                    // :315
            {
                if (lpPhysics->GetType(j)->GetResourceId() == lID)                         // :317
                {
                    if (luNumPropStates >= 1)
                    {
                        const BrnParticle::VFXPropState* const lpUnbrokenState = lProp.GetState(0);   // :321
                        CGS_ASSERT_AT(((lpUnbrokenState->muNumVFXMaterials == 0) && (lpUnbrokenState->mpVFXMaterial == 0))
                                   || ((lpUnbrokenState->muNumVFXMaterials == 1) && (lpUnbrokenState->mpVFXMaterial != 0)),
                                   "( ( lpUnbrokenState->muNumVFXMaterials == 0 ) && ( lpUnbrokenState->mpVFXMaterial == NULL ) ) || "
                                   "( ( lpUnbrokenState->muNumVFXMaterials == 1 ) && ( lpUnbrokenState->mpVFXMaterial != NULL ) )", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 324);
                        maPropToMaterialMappings[j].mpUnBrokenVFXMaterial = lpUnbrokenState->GetMaterial();
                    }
                    if (luNumPropStates >= 2)
                    {
                        const BrnParticle::VFXPropState* const lpSmashedState = lProp.GetState(1);    // :329
                        CGS_ASSERT_AT(((lpSmashedState->muNumVFXMaterials == 0) && (lpSmashedState->mpVFXMaterial == 0))
                                   || ((lpSmashedState->muNumVFXMaterials == 1) && (lpSmashedState->mpVFXMaterial != 0)),
                                   "( ( lpSmashedState->muNumVFXMaterials == 0 ) && ( lpSmashedState->mpVFXMaterial == NULL ) ) || "
                                   "( ( lpSmashedState->muNumVFXMaterials == 1 ) && ( lpSmashedState->mpVFXMaterial != NULL ) )", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 332);
                        maPropToMaterialMappings[j].mpSmashingVFXMaterial = lpSmashedState->GetMaterial();
                    }
                    break;
                }
            }
        }
    }

    // -----------------------------------------------------------------------
    // PropCollisions::ContactVisible  (DWARF PropCollisions.cpp:347) -- within 50 m of the camera. `fcmpu ; blt`
    // (0x82299434..0x82299438): an unordered distance is not visible.
    // -----------------------------------------------------------------------
    bool PropCollisions::ContactVisible(Vector3 lPoint, const BrnDirector::Camera::Camera* lpCamera)
    {
        Vector3 lViewVec     = lPoint - lpCamera->GetTransform().wAxis;             // :349
        f32     lViewDistSqr = rw::math::vpu::MagnitudeSquared(lViewVec);           // :351
        return lViewDistSqr < 2500.0f /* 0x8200D510: 50 m */;
    }

    // -----------------------------------------------------------------------
    // PropCollisions::UpdateLocatorVfx  (X360 0x822993A0, DWARF PropCollisions.cpp:165)
    //
    // Every prop VFX locator event of this frame (PropEntityModule::ProcessContacts posts one per prop hit or
    // smash) that happened within 50 m of the camera fires its prop type's material: the smashing one for a
    // SMASH -- or for any event while the car goes faster than 50 mph -- else the unbroken one.
    // -----------------------------------------------------------------------
    void PropCollisions::UpdateLocatorVfx(f32 lfCurrentTimeStep,
                                          f32 lfCurrentTime,
                                          BrnParticle::ParticleModule& lParticleModule,
                                          const PropVFXLocatorQueue& lPropStateQueue,
                                          s32 /*lMaterialOverride*/,
                                          const RaceCarState* lpRaceCarState,
                                          const BrnDirector::Camera::Camera* lpCamera)
    {
        typedef BrnWorld::PropEntityIO::PropVFXLocatorEvent PropVFXLocatorEvent;

        u32 lCount = static_cast<u32>(lPropStateQueue.GetLength());                       // :215
        for (u32 lu32I = 0; lu32I < lCount; ++lu32I)                                      // :216
        {
            const PropVFXLocatorEvent& lEvent = lPropStateQueue.GetEvent(static_cast<s32>(lu32I));   // :218
            const Matrix44Affine& lPropTransform = lEvent.GetTransform();                // :219
            const Vector3 lPropPosition = lPropTransform.wAxis;                          // :220
            if (ContactVisible(lPropPosition, lpCamera))                                 // :222
            {
                const u32 luPropType = lEvent.GetPropType();                             // :224
                PropVFXLocatorEvent::EEventType leEventType = lEvent.GetEventType();      // :226
                CGS_ASSERT_AT((leEventType == PropVFXLocatorEvent::E_EVENTTYPE_PROPSMASH)
                           || (leEventType == PropVFXLocatorEvent::E_EVENTTYPE_PROPHIT),
                           "( leEventType == BrnWorld::PropEntityIO::PropVFXLocatorEvent::E_EVENTTYPE_PROPSMASH ) || "
                           "( leEventType == BrnWorld::PropEntityIO::PropVFXLocatorEvent::E_EVENTTYPE_PROPHIT )", CGS_ARTIST_UNITY_PROPCOLLISIONS_CPP_FILE, 228);
                if (lpRaceCarState->mfSpeedMPH > 50.0f /* 0x820138DC */)                  // :233
                {
                    leEventType = PropVFXLocatorEvent::E_EVENTTYPE_PROPSMASH;
                }

                const PropToVFXMaterialMapping* const lpMaterialMapping = MapPropTypeToMaterial(luPropType);   // :239
                if (lpMaterialMapping != NULL)                                           // :240
                {
                    const BrnParticle::VFXMaterial* const lpMaterial =                   // :242
                        (leEventType == PropVFXLocatorEvent::E_EVENTTYPE_PROPSMASH) ? lpMaterialMapping->mpSmashingVFXMaterial
                                                                                    : lpMaterialMapping->mpUnBrokenVFXMaterial;
                    if (lpMaterial != NULL)                                              // :246
                    {
                        u32 lNumLocators = lpMaterial->mNumLocators;                     // :248
                        if (lNumLocators != 0)                                           // :250
                        {
                            VFXRuntimeMaterialLef::TriggerLocators(lParticleModule, lfCurrentTimeStep, lfCurrentTime, lPropTransform,
                                                                   lpMaterial->GetLocators(), lNumLocators, lpRaceCarState, mRandom);
                        }
                    }
                }
            }
        }
    }
}

