#include "GameSource/GameState/PaybackManager/BrnPaybackDebugComponent.h"
#include "GameSource/GameState/PaybackManager/BrnPaybackManager.h"      // full PaybackManager (named meActiveDirtyTrickType/meAwardedDirtyTrick)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The payback debug menu registers two read-only
// enum rows mirroring the PaybackManager's currently-active / last-awarded dirty trick, shown
// via the dirty-trick options string list (the X360 fed the single shared &unk_8202AC40 to both
// SetOptions calls). The base register/range/options/readonly API is the real CgsDev::
// DebugComponent surface, called by name. The enum fields are BrnNetwork::EPaybackType (4-byte);
// the API is s32*-typed, so the named field address is reinterpret_cast<s32*>.

namespace BrnGameState
{
    namespace
    {
        // The shared dirty-trick options table (X360 &unk_8202AC40 in .rdata): each EPaybackType
        // value paired with its display name. CgsDev::DebugUI::StringList = { s32 miValue; const
        // char* mpcName; }. The fourth pair is {3, 0x8200169C}; that pointer resolves to "None".
        // Keep the original label rather than substituting the enum's descriptive name. The
        // array decays to the const StringList* SetOptions takes.
        const CgsDev::DebugUI::StringList KA_DIRTY_TRICK_OPTIONS[] =
        {
            { BrnNetwork::E_PAYBACK_TYPE_REVERSE_STEERING,                "Reverse steering"   },
            { BrnNetwork::E_PAYBACK_TYPE_BOOST_LOCK,                      "Boost Lock"         },
            { BrnNetwork::E_PAYBACK_TYPE_AGGRESSORS_CONTROLS_AFFECTS_VICTIM, "Aggressor controls victim" },
            { BrnNetwork::E_PAYBACK_TYPE_COUNT,                    "None"                },
        };
    }

    // @ 0x82357B88.
    const char* PaybackDebugComponent::GetName() const
    {
        return "Payback";
    }

    // @ 0x82357B98.
    void PaybackDebugComponent::OnActivate()
    {
        // "Active Dirty Trick": read-only mirror of the manager's currently-active dirty trick,
        // ARTIST 0x82357BBC, 0x82357BCC and 0x82357BE8 pass the active enum storage to the debug API.
        RegisterVariable(reinterpret_cast<s32*>(&mpPaybackManager->meActiveDirtyTrickType), "Active Dirty Trick");
        SetReadOnly(reinterpret_cast<s32*>(&mpPaybackManager->meActiveDirtyTrickType), true);
        SetOptions(reinterpret_cast<s32*>(&mpPaybackManager->meActiveDirtyTrickType), KA_DIRTY_TRICK_OPTIONS);

        // "Awarded Dirty Trick": read-only mirror of the awarded dirty trick, clamped to the valid
        // EPaybackType range [0,3]. ARTIST 0x82357BFC..0x82357C40 passes the awarded enum storage.
        RegisterVariable(reinterpret_cast<s32*>(&mpPaybackManager->meAwardedDirtyTrick), "Awarded Dirty Trick");
        SetRange(reinterpret_cast<s32*>(&mpPaybackManager->meAwardedDirtyTrick), 0, 3);
        SetReadOnly(reinterpret_cast<s32*>(&mpPaybackManager->meAwardedDirtyTrick), true);
        SetOptions(reinterpret_cast<s32*>(&mpPaybackManager->meAwardedDirtyTrick), KA_DIRTY_TRICK_OPTIONS); // ARTIST 0x82357C40
    }
}
