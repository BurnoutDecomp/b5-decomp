#ifndef GAMESOURCE_EFFECTS_PARTICLEEFFECTHELPER_H
#define GAMESOURCE_EFFECTS_PARTICLEEFFECTHELPER_H

#include "types.hpp"
#include "BrnCommonTypes.h"                                  // Matrix44Affine
#include "GameSource/Effects/BrnEffectsDebugComponent.h"    // SetDevStateBlend
#include "GameSource/Effects/Particles/ParticleModule.h"    // BrnParticle::ParticleModule, LionEffect
#include "GameSource/GameState/BrnGameStateSharedIO.h"        // BrnGameState::GameStateModuleIO::EGameModeType
#include "rw/core/base/ostypes.h"                             // RwRGBAReal

// ============================================================================
// GameSource/Effects/ParticleEffectHelper.h
//
// BrnEffects::ParticleEffectHelper and BrnEffects::RaceCarParticleEffectHelper --
// the thin facades the effects state machines (boost / jump / wheel) use to start,
// stop and tweak playing LION particle effects without touching the particle
// module directly. The base wraps the ParticleModule; the race-car derivation adds
// the per-car context (race-car state, debug component, world index, car colour,
// game mode, vehicle locators) the boost/jump machines consult.
//
// SOURCE-OF-TRUTH: member SET / order / types / accessor signatures from the
// DecFIGS DWARF (GameSource/Effects/ParticleEffectHelper.h), gated on the ARTIST
// ledger. The member offsets used by THIS TU were verified against the
// BoostStateMachine asm (mpRaceCarState / mpDebugComponent / meCurrentGameMode /
// mpVehicleLocators reads in OnDetermineNextState 0x82288230 and OnTick
// 0x82298BE0). Layout is modelled with x64-host widths and accessed BY NAME (not
// console byte offsets) -- the standard recon rule. The SetEffect*/StartEffect/
// StopEffect bodies live in ParticleEffectHelper's own TU; declared-only here.
// ============================================================================

namespace BrnEffects
{
    // Forward declarations -- only used by pointer/reference in the layout below
    // (full types not needed to compile this TU's consumers; bodies own their TUs).
    class ActiveRaceCarData;
    class EffectsModule;
    class EffectsDebugComponent;
}
namespace BrnPhysics { namespace Vehicle { struct RaceCarState; } }
namespace BrnPhysics { namespace Deformation { struct VehicleLocatorOutput; } }

namespace BrnEffects
{
    // ------------------------------------------------------------------------
    // ParticleEffectHelper (base) -- wraps the ParticleModule.
    // ------------------------------------------------------------------------
    class ParticleEffectHelper
    {
    public:
        // DWARF ParticleEffectHelper.h:9 `ParticleEffectHelper(BrnParticle::ParticleModule&)`.
        // EffectsModule::UpdateActiveRaceCars @0x8229DB30 builds one on its stack (the one
        // word at sp+0x78, `v99 = &mParticleModule`) for ActiveRaceCarData::Reset.
        explicit ParticleEffectHelper(BrnParticle::ParticleModule& lrParticleModule)
            : mParticleModule(lrParticleModule) {}

        // DWARF h:46. The race car helper has its own (h:186), which gives the module back for writing.
        const BrnParticle::ParticleModule& ParticleModule() const { return mParticleModule; }

        // The mutate/query surface (DWARF :56..:120). StartEffect / StopEffect are header-inline
        // below; the others have their bodies in ParticleEffectHelper.cpp or at their callers.
        void StartEffect(const char* lpcEffectName, u32& lruHandle, u32 luWorldIndex);
        void StopEffect(u32& lruHandle);
        void SetEffectEnabled(u32 luHandle, bool lbEnabled);
        void SetEffectWorldIndex(u32 luHandle, u32 luWorldIndex);
        void SetEffectTransform(u32& lruHandle, const Matrix44Affine& lTransform);
        void SetEffectStateBlend(u32 luHandle, f32 lfBlend);
        void SetEffectStateBlend(const u32* lpuHandles, u32 luCount, f32 lfBlend);

    protected:
        // DWARF :136.
        BrnParticle::ParticleModule& mParticleModule;   // +0x00
    };

    // StartEffect (DWARF decl h:56) and StopEffect (decl h:61) are header-inline: DWARF has no .cpp dump for this
    // header, ARTIST has no function for StartEffect and expands it at every caller, and the PS3 line table puts the
    // bodies at this header's lines 255 (the handle store of StartEffect) and 263..268 (StopEffect: the module read,
    // GetLionEffect, StopLionEffect at :266, the handle reset at :268). ARTIST's one out-of-line StopEffect copy
    // (0x8228F220) is the XDK's own call-site decision.
    // StartEffect stops the handle's previous effect first: every ARTIST site (Boost::StartEffects 0x8229B920, Jump::
    // OnChangeState 0x82299510) shows the Stop sequence, the handle reset, HashString, StartLionEffect and the handle
    // store in that order after the arguments are evaluated, and the PS3 line table of TaggedEffect::StartEffect
    // (cpp:105..108, a single StartEffect call) interleaves h:263..268 (StopEffect) with h:255 (the store).
    inline void ParticleEffectHelper::StartEffect(const char* lpcEffectName, u32& lruHandle, u32 luWorldIndex)
    {
        StopEffect(lruHandle);
        lruHandle = mParticleModule.StartLionEffect(lpcEffectName, luWorldIndex);
    }

    inline void ParticleEffectHelper::StopEffect(u32& lruHandle)
    {
        BrnParticle::LionEffect* const lpEffect = mParticleModule.GetLionEffect(lruHandle);
        if (lpEffect != NULL)
        {
            mParticleModule.StopLionEffect(lpEffect);
        }
        lruHandle = BrnParticle::LionEffect::KU_HANDLE_INVALID;
    }

    // DWARF h:67, its local at :69.
    inline void ParticleEffectHelper::SetEffectEnabled(u32 luHandle, bool lbEnabled)
    {
        BrnParticle::LionEffect* const lpEffect = mParticleModule.GetLionEffect(luHandle);
        if (lpEffect != NULL)
        {
            lpEffect->SetEnabled(lbEnabled);
        }
    }

    // DWARF h:80, its local at :82.
    inline void ParticleEffectHelper::SetEffectWorldIndex(u32 luHandle, u32 luWorldIndex)
    {
        BrnParticle::LionEffect* const lpEffect = mParticleModule.GetLionEffect(luHandle);
        if (lpEffect != NULL)
        {
            lpEffect->SetWorldIndex(luWorldIndex);
        }
    }

    // DWARF h:106..:113.
    inline void ParticleEffectHelper::SetEffectStateBlend(u32 luHandle, f32 lfBlend)
    {
        BrnParticle::LionEffect* const lpEffect = mParticleModule.GetLionEffect(luHandle);
        if (lpEffect != NULL)
        {
            lpEffect->SetStateBlendFactor(lfBlend);
        }
    }

    // DWARF h:120, its locals at :122, :124 and :125.
    inline void ParticleEffectHelper::SetEffectStateBlend(const u32* lpuHandles, u32 luCount, f32 lfBlend)
    {
        for (u32 luEffect = 0; luEffect < luCount; ++luEffect)
        {
            const u32 luEffectHandle = lpuHandles[luEffect];
            BrnParticle::LionEffect* const lpLionEffect = mParticleModule.GetLionEffect(luEffectHandle);
            if (lpLionEffect != NULL)
            {
                lpLionEffect->SetStateBlendFactor(lfBlend);
            }
        }
    }

    // ------------------------------------------------------------------------
    // RaceCarParticleEffectHelper -- adds the per-race-car context.
    // ------------------------------------------------------------------------
    class RaceCarParticleEffectHelper : public ParticleEffectHelper
    {
    public:
        // DWARF ParticleEffectHelper.h:66 -- the 9-argument constructor, in the DWARF's
        // parameter order. EffectsModule::UpdateActiveRaceCars @0x8229DB30 builds the
        // 12-word record on its stack (v120[0..11]: module, active car, effects module,
        // race-car state, debug component, world index, the 4 colour lanes, the game
        // mode, the vehicle locators).
        RaceCarParticleEffectHelper(EffectsModule& lrEffectsModule,
                                    ActiveRaceCarData& lrActiveRaceCar,
                                    const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState,
                                    BrnParticle::ParticleModule& lrParticleModule,
                                    const EffectsDebugComponent* lpDebugComponent,
                                    u32 luWorldIndex,
                                    const RwRGBAReal& lrCarColour,
                                    BrnGameState::GameStateModuleIO::EGameModeType leCurrentGameMode,
                                    const BrnPhysics::Deformation::VehicleLocatorOutput* lpVehicleLocators)
            : ParticleEffectHelper(lrParticleModule)
            , mActiveRaceCar(lrActiveRaceCar)
            , mEffectsModule(lrEffectsModule)
            , mpRaceCarState(lpRaceCarState)
            , mpDebugComponent(lpDebugComponent)
            , muWorldIndex(luWorldIndex)
            , mCarColour(lrCarColour)
            , meCurrentGameMode(leCurrentGameMode)
            , mpVehicleLocators(lpVehicleLocators)
        {
        }

        // The accessors, by DWARF name and line.
        const EffectsDebugComponent*                     DebugComponent() const { return mpDebugComponent; }   // :166
        ActiveRaceCarData&                               RaceCarData() const    { return mActiveRaceCar; }      // :171
        const BrnPhysics::Vehicle::RaceCarState*         RaceCarState() const   { return mpRaceCarState; }      // :176
        BrnEffects::EffectsModule&                       EffectsModule() const  { return mEffectsModule; }      // :181
        BrnParticle::ParticleModule&                     ParticleModule() const { return mParticleModule; }     // :186
        u32                                              WorldIndex() const     { return muWorldIndex; }        // :192
        const BrnGameState::GameStateModuleIO::EGameModeType CurrentGameMode() const { return meCurrentGameMode; }   // :204
        const BrnPhysics::Deformation::VehicleLocatorOutput* GetLocatorsInterface() { return mpVehicleLocators; }   // :210

        // DWARF ParticleEffectHelper.h:220: SetEffectStateBlend with the debug menu's forced value over the caller's
        // (ARTIST expands it in JumpStateMachine::SetVapourBlend, 0x82288BE4..0x82288C08). PROVISIONAL parameter names.
        void SetDevStateBlend(const u32* lpuHandles, u32 luCount, f32 lfBlend)
        {
            f32 lfValueToUse = lfBlend;
            if (mpDebugComponent->IsForceStateBlend())
            {
                lfValueToUse = mpDebugComponent->ForceStateBlendValue();
            }
            SetEffectStateBlend(lpuHandles, luCount, lfValueToUse);
        }

    private:
        // ---- data members (DWARF :235..:242) -------------------------------
        ActiveRaceCarData&                          mActiveRaceCar;
        BrnEffects::EffectsModule&                  mEffectsModule;
        const BrnPhysics::Vehicle::RaceCarState*    mpRaceCarState;      //    mpRaceCarState
        const EffectsDebugComponent*                mpDebugComponent;    //    mpDebugComponent
        u32                                         muWorldIndex;        //    muWorldIndex
        RwRGBAReal                                  mCarColour;          //    mCarColour
        BrnGameState::GameStateModuleIO::EGameModeType meCurrentGameMode;
        const BrnPhysics::Deformation::VehicleLocatorOutput* mpVehicleLocators; // mpVehicleLocators
    };
}

#endif // GAMESOURCE_EFFECTS_PARTICLEEFFECTHELPER_H
