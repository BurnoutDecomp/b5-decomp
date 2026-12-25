#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"   // CgsGui::GuiComponent (base)
#include "GameSource/Gui/Flow/Shared/Components/BrnComplexBar.h"      // BrnGui::ComplexBar (embedded)

// BrnGui::PlayerStatsBar - the car-stats bar row (speed/boost/strength) on the
// player-stats panels: a GuiComponent wrapping one ComplexBar ("RedBar_mc").
// DWARF home BrnPlayerStatsBar.h:45. This TU bodies Construct +
// HandleTransitionComplete; Reset/SetCar are their own ledger functions.
namespace BrnGui
{
    struct PlayerStatsBar : public CgsGui::GuiComponent
    {
        // @0x824E5B10 (this TU, DWARF cpp:44) -- base Construct + construct the bar.
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName);

        // @0x824E5B60 (this TU, DWARF cpp:81) -- when the named transition is this
        // bar's, forward it; true when handled.
        bool HandleTransitionComplete(const char* lpcComponentName, s32 liArg);

        // DWARF cpp:63 / h:99 -- their own ledger functions (declaration-only here).
        void Reset(s32 liValue, u32 luMax);
        void SetCar(s32 liValue, u32 luMax);

    private:
        static const s32 KI_MAX_BAR_LENGTH = 10;   // DWARF h:76

        // DWARF cpp:21 -- the bar's component name ("RedBar_mc").
        static const char KAC_CAR_BAR_NAME[10];

        ComplexBar mCarBar;      // DWARF h:80 (X360 +0x8C)
        s32        miCarValue;   // DWARF h:82
    };
}

#ifndef CGS_ARTIST_BRNPLAYERSTATSBAR_H_FILE
#define CGS_ARTIST_BRNPLAYERSTATSBAR_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnPlayerStatsBar.h"   // the header-inline accessors' assert path
#endif

namespace BrnGui {
    // @ 0x824BAD68 -- set the car-stats value: assert non-negative, clamp to the
    // bar's max, latch it, recolour the bar and run it to the new segment. The X360
    // de-inlines the failure path into BeginAssert/StrStream("Invalid car stat : " <<
    // liValue << "\n")/FireAssert/EndAssert; it folds to one CGS_ASSERT (streamed
    // integer and trailing \n dropped, matching the sibling ComplexBar::RunTo idiom).
    inline void PlayerStatsBar::SetCar(s32 liValue, u32 luMax)
    {
        CGS_ASSERT_STREAM_AT(liValue >= 0, "Invalid car stat : " << liValue << "\n", CGS_ARTIST_BRNPLAYERSTATSBAR_H_FILE, 101);

        if (liValue > KI_MAX_BAR_LENGTH)
            liValue = KI_MAX_BAR_LENGTH;

        miCarValue = liValue;
        mCarBar.SetColour(luMax);
        mCarBar.RunTo(miCarValue);
    }
}
