#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Development/DebugSystem/Core/CgsDebugComponent.h"  // CgsDev::DebugComponent (real base)

// BrnGameState::PaybackDebugComponent - the in-game debug menu for the payback / dirty-trick
// manager. Derives from the real CgsDev::DebugComponent. Recovered from the DecFIGS DWARF; the
// component owns a back-pointer to its BrnGameState::PaybackManager (first derived member -> +0x0C,
// matching the X360 `*(this + 12)` deref) and, on activation, registers two read-only enum rows
// ("Active Dirty Trick" / "Awarded Dirty Trick") that mirror the manager's meActiveDirtyTrickType /
// meAwardedDirtyTrick fields with the dirty-trick options string list. Incremental: only the
// GetName / OnActivate slice (the two boot-trace functions) is reconstructed here; render / record
// methods, if any, are owned by their own passes.

namespace BrnGameState
{
    struct PaybackManager;   // pointer member only; full definition in BrnPaybackManager.h (the .cpp includes it)

    class PaybackDebugComponent : public CgsDev::DebugComponent
    {
    public:
        PaybackDebugComponent() {}

        // Header-inline like Destruct: PaybackManager::Construct 0x82377494..0x823774A4 calls the base Construct, then
        // stores the manager through the component pointer (`stw r31,0xC(r30)`).
        void Construct(PaybackManager* lpPaybackManager)
        {
            CgsDev::DebugComponent::Construct();
            mpPaybackManager = lpPaybackManager;
        }

        // Header-inline, no out-of-line copy in ARTIST and no DWARF (X360-only class): PaybackManager::Destruct
        // 0x8236D12C..0x8236D134 stores the back-pointer through the component pointer (`addi r3,r31,0x26C /
        // stw r30,0xC(r3)`) and calls the base Destruct with the same r3; written in the manager as
        // `mDebugComponent.mpPaybackManager = 0` the store addresses `0x278(r31)` instead (an `addi` later).
        void Destruct()
        {
            mpPaybackManager = 0;
            CgsDev::DebugComponent::Destruct();
        }

        // PaybackManager owns this component by value and wires the back-pointer during its own
        // Construct (the X360 `*(this+632) = this` store, == &mDebugComponent.mpPaybackManager).
        friend struct PaybackManager;

    protected:
        const char* GetName() const ;   // @ 0x82357B88
        void        OnActivate() ;       // @ 0x82357B98

    private:
        // First derived member -> offset +0x0C (vtable ptr + CgsDev::DebugComponent base subobject =
        // 12 bytes), matching the X360 `*(this + 12)` access in OnActivate.
        PaybackManager* mpPaybackManager;
    };
}
