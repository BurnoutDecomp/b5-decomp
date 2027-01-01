#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"    // CgsGui::GuiComponent (base)
#include "GameSource/Gui/BrnGuiTextField.h"                     // BrnGui::TextField

namespace BrnGui
{
    // DWARF BrnFractionMetric.h:46: a number out of another one, with a label.
    struct FractionMetric : public CgsGui::GuiComponent
    {
        enum EValueSection   // h:49
        {
            E_VALUE_NUMERATOR     = 0,
            E_VALUE_DENOMINATOR   = 1,
            E_VALUE_SECTION_COUNT = 2,
        };

    private:
        TextField numeratorTextField;     // h:98
        TextField denominatorTextField;   // h:99
        TextField labelTextField;         // h:100

        static const char KAC_NUMERATOR_COMPONENT[20];     // cpp:26
        static const char KAC_DENOMINATOR_COMPONENT[22];   // cpp:27
        static const char KAC_LABEL_COMPONENT[10];         // cpp:28
        static const char KAC_VISIBILITY[12];              // cpp:30

        bool mbVisible;   // h:108

    public:
        virtual void Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface, const char* lpacParentName);   // cpp:53
        void SetValue(s32 liValue, EValueSection leSection);   // cpp:79
        void SetValue(f32 lfValue, EValueSection leSection);   // cpp:105
        void SetLabel(const char* lpacLabel);                  // cpp:177
        bool IsVisible() const;                                // h:127
        void SetVisible(bool lbVisible);                       // cpp:197

    private:
        void SetValueText(const char* lpacText, EValueSection leSection);   // cpp:139
    };
}
