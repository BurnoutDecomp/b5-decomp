#pragma once

#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"

namespace BrnGui
{
    // DWARF BrnGuiEventTypeDefs.h:1889: the sat-nav view settings the debug component and the profile post
    // (id 200 on the X360; the PS3 build has it at 198). Five bool payload members in this order,
    // BrnGuiEventTypeDefs.h:1891..:1895. MapIconManager::UpdateSatNavParams copies them bool to bool (ARTIST
    // 0x824F44A0..0x824F44E8 is lbz / stbx with no normalisation) and SatNavComponent::RecvEvent keeps
    // mbViewTrajectory / mbRotateSatNav.
    struct GuiEventSatNavParameters : public CgsGui::GuiEvent<200>
    {
        bool mbRivalFovFreeBurn;               // h:1891
        bool mbRivalFovRace;                   // h:1892
        bool mbViewTrajectory;                 // h:1893
        bool mbRotateSatNav;                   // h:1894
        bool mbShowOffLineRivalsOnSatNav;      // h:1895
    };
}
