#include "GameShared/GameClasses/Gui/Model/State/CgsGuiComponent.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // StateInterface, GuiAccessPointers
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                       // GuiAccessPointers (mpAptAux)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptAux.h"        // CgsGui::AptAux (UpdateFlashComponent)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                    // CgsCore::SPrintf
#include "GameShared/GameClasses/Containers/CgsHash.h"                     // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"               // CGS_ASSERT_STREAM messages

#include <cstring>   // strncpy, strlen
#define CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/State/CgsGuiComponent.cpp"

// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
// (2026-07-09, step 6: the title-bring-up fallback that mirrored each (key, value)
// through the BrnGui Apt runtime bridge is RETIRED -- the AS framework movie's
// component registration is live, so the faithful chain below IS the drive:
// FillAptViewMessage -> AptAux::UpdateFlashComponent -> AptCommunicator::
// UpdateComponent, flushed per frame by UpdateAllComponents into the movie AS.)
//
// LINE LAYOUT: the definitions sit on their DecFIGS DWARF lines (CgsGuiComponent.h dump:
// AddOutputAptViewState cpp:48, FillAptViewMessage cpp:70, SetName cpp:88, Construct
// cpp:117), in that order; ARTIST bakes the asserts' __LINE__ (AddOutputAptViewState's
// four streamed asserts li r5,0x32..0x35 == 50..53, FillAptViewMessage's li r5,0x48 == 72).

namespace CgsGui
{

















    // @ 0x8285BB48 (an export hole: no IDA JSON; ppcdis). Four streamed asserts on cpp:50-53
    // (texts 0x820E4658/4620/45E8/45A8) then this component's (key, value) apt output
    // through FillAptViewMessage(GetName(), key, value, immediate). The XB1 x64 arbiter
    // inlines the chain to AptCommunicator::UpdateComponent(this->macName, key, value).
    void GuiComponent::AddOutputAptViewState(const char* lpacAptName, const char* lpacViewState, bool lbImmediate)
    {
        CGS_ASSERT_STREAM_AT(GetName() != NULL, "Name not set in GuiComponent::AddOutputAptViewState", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 50);
        CGS_ASSERT_STREAM_AT(lpacAptName != NULL, "Invalid Variable in GuiComponent::AddOutputAptViewState", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 51);
        CGS_ASSERT_STREAM_AT(lpacViewState != NULL, "Invalid value in GuiComponent::AddOutputAptViewState", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 52);
        CGS_ASSERT_STREAM_AT(mpStateInterface != NULL, "Invalid state interface in GuiComponent::AddOutputAptViewState", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 53);
        FillAptViewMessage(GetName(), lpacAptName, lpacViewState, lbImmediate);
    }











    // @ 0x828583A8 - post an apt-view-state transition through the state interface's access
    // pointers: AptAux::UpdateFlashComponent(mpAccessPointers->mpAptAux, ...). ARTIST inlines
    // StateInterface::GetAccessPointers (CgsGuiStateInterface.h:344 assert).
    void GuiComponent::FillAptViewMessage(const char* lpacAptName, const char* lpacViewState, const char* lpacParam, bool lbImmediate)
    {
        CGS_ASSERT_AT(mpStateInterface != 0, "mpStateInterface", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 72);   // cpp:72 (li r5,0x48)
        // GetAccessPointers() reproduces the "mpAccessPointers != NULL" assert and the
        // +4 load the X360 inlined here.
        GuiAccessPointers* lpAccessPointers = mpStateInterface->GetAccessPointers();
        AptAux::UpdateFlashComponent(lpAccessPointers->mpAptAux, lpacAptName, lpacViewState,
                                     lpacParam, lbImmediate);
    }








    // @ 0x828488E8 - build the component name ("<parent>_<name>" or the name) and cache its hash.
    u32 GuiComponent::SetName(const char* lpacName, const char* lpacParentName)
    {
        // DWARF CgsGuiComponent.cpp:90 / :94 / :99 lStrStream (the streamed asserts, ARTIST 0x8284892C / 0x828489E4 / 0x82848A80);
        // the no-parent arm copies through CgsCore::StrnCpy (DWARF call list; its own assert is CgsStringUtils.h:55).
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name sent to GuiComponent::SetName", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 90);

        if (lpacParentName != 0)
        {
            CGS_ASSERT_STREAM_AT((strlen(lpacName) + strlen(lpacParentName) + 2) < 0x80,
                                 "Component name generated is too long", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 94);
            CgsCore::SPrintf(macName, KU_MAX_COMPONENT_NAME_LEN, "%s_%s", lpacParentName, lpacName);
        }
        else
        {
            CGS_ASSERT_STREAM_AT(strlen(lpacName) < 0x7F,
                                 "Component name generated is too long", CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP, 99);
            CgsCore::StrnCpy(macName, lpacName, KU_MAX_COMPONENT_NAME_LEN);
        }

        muHashedName = CgsContainers::CgsHash::CalculateHash(macName);
        return muHashedName;
    }


    // GuiComponent::Construct (DWARF cpp:117): SetName, then SetStateInterface.
    void GuiComponent::Construct(const char* lpacName, StateInterface* lpStateInterface,
                                 const char* lpacParentName)
    {
        SetName(lpacName, lpacParentName);
        SetStateInterface(lpStateInterface);
    }

    // @ 0x82847030 - header-inline in the original (CgsGuiComponent.h:169 assert); ARTIST keeps
    // an out-of-line copy. Assert the incoming state interface, store it at +0x88.
    void GuiComponent::SetStateInterface(StateInterface* lpStateInterface)
    {
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface sent to GuiComponent::SetStateInterface", "..\\..\\..\\GameShared\\GameClasses\\Gui/Model/State/CgsGuiComponent.h", 169);

        mpStateInterface = lpStateInterface;
    }
}

#undef CGS_ARTIST_FILE_CGSGUICOMPONENT_CPP
