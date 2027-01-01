#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"    // CgsGui::GuiComponent (base)
#include "GameSource/Gui/BrnGuiTextField.h"                     // BrnGui::TextField

namespace BrnGui
{
    // DWARF BrnSingleMetric.h:45: one number with its label.
    struct SingleMetric : public CgsGui::GuiComponent
    {
    private:
        TextField valueTextField;   // h:82
        TextField labelTextField;   // h:83

        static const char KAC_VALUE_COMPONENT[10];   // cpp:26
        static const char KAC_LABEL_COMPONENT[10];   // cpp:27
        static const char KAC_VISIBILITY[12];        // cpp:29

        bool mbVisible;   // h:90

    public:
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface, const char* lpacParentName);   // cpp:53
        void SetValue(s32 liValue);              // cpp:76
        void SetValue(f32 lfValue);              // cpp:102
        void SetLabel(const char* lpacLabel);    // cpp:135
        bool IsVisible() const;                  // h:109
        void SetVisible(bool lbVisible);         // cpp:155
    };
}
