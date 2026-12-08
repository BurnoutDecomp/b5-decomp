#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // GetLanguageManager's body reads the interface's access pointers

// CgsGui::GuiComponent - base of every GUI screen component. Carries its name (and
// hashed name) plus a back-pointer to the StateInterface it outputs through, and the
// apt-view-state helpers components use to drive Flash/apt transitions. Layout/method
// set from the DecFIGS DWARF (CgsGuiComponent.h).
namespace CgsLanguage { class LanguageManager; }

namespace CgsGui
{
    struct StateInterface;   // canonical tag (CgsGuiStateInterface.h) -- keep struct so the
                             // mangled name of every GuiComponent method taking a StateInterface*
                             // matches across TUs (a class/struct split silently breaks the link).

    struct GuiComponent
    {
        static const u8 KU_MAX_COMPONENT_NAME_LEN = 128;

        virtual void Construct(const char* lpacName, StateInterface* lpStateInterface,
                               const char* lpacParentName);

        void AddOutputAptViewState(const char* lpacAptName, const char* lpacViewState, bool lbImmediate);
        const char* GetName() const { return macName; }
        u32 GetNameHash() const { return muHashedName; }
        void FillAptViewMessage(const char* lpacAptName, const char* lpacViewState,
                                const char* lpacParam, bool lbImmediate);
        // Header-inline (DWARF CgsGuiComponent.h:123; the dumps hold no .cpp body for it, and ARTIST keeps no
        // copy: TextField::SetDatabaseText 0x824E5020 and the SetLocalisedText overloads reach the language
        // manager through the out-of-line StateInterface::GetAccessPointers (0x8240E3E0) and a load of its
        // mpLanguageManager word, +4).
        CgsLanguage::LanguageManager* GetLanguageManager() const
        {
            return mpStateInterface->GetAccessPointers()->mpLanguageManager;
        }

    protected:
        // @ 0x828488E8 - out-of-line. Builds "<parent>_<name>" (or copies <name>), caches
        // its hash in muHashedName, and returns that hash. Defined in CgsGuiComponent.cpp.
        u32  SetName(const char* lpacName, const char* lpacParentName);
        // @ 0x82847030 - out-of-line: asserts the interface is non-null before
        // storing it at mpStateInterface (+0x88). Defined in CgsGuiComponent.cpp.
        void SetStateInterface(StateInterface* lpStateInterface);

        char            macName[KU_MAX_COMPONENT_NAME_LEN];
        u32             muHashedName;
        StateInterface* mpStateInterface;
    };
}
