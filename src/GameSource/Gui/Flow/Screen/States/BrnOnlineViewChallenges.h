#pragma once
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiState.h"
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h"
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuToggle.h"
#include "GameSource/Gui/BrnChallengeListComponent.h"
#include "GameSource/Gui/Flow/Shared/Components/BrnAnimationComponent.h"

namespace BrnGui {
class GuiCache;
// DecFIGS BrnOnlineViewChallenges.h:46; ARTIST state at 0x824A1D68.
struct OnlineViewChallenges : public CgsGui::State
{
    // Implicit constructor (DWARF: on the class line h:46): ARTIST emits it, the vtable
    // and GetResourcesToLoad @0x825005C0/0x82500658 where the flow creates the state.
    void OnEnter() ;
    void OnLeave() ;
    void Update() ;
    void GetResourcesToLoad(const CgsGui::sResourceTuple** resources, u32* count) const
    { *resources = maResourceTuplesToLoad; *count = miNumResourcesToLoad; }
private:
    enum ESubState { E_SUBSTATE_LOADING_SCREEN, E_SUBSTATE_LOADING_COMPONENTS, E_SUBSTATE_SELECTING_PARAMS };
    void HandleControllerInput(const s32* event);
    void HandleControllerInputSelectParams(const s32* event);
    void HandleGuiCacheEvent(const CgsModule::Event* event);
    void CheckForCompletedLoads();
    void ShowScreen();
    static const s32 maiEventToObserve[5];
    static const CgsGui::sResourceTuple maResourceTuplesToLoad[];
    static const s32 miNumResourcesToLoad;
    // DWARF BrnOnlineViewChallenges.cpp:67 `extern const char *[2] KAPC_ANIMATION_STATES`: ARTIST's .data table 0x82F26934
    // holds "visible" then "invisible" (the arrows' view states).
    static const char* KAPC_ANIMATION_STATES[2];
    ESubState meSubState;
    MenuToggle mChallengeToggle;
    ChallengeListComponent mChallengeListComponent;
    AnimationComponent mUpArrowAnimation;
    AnimationComponent mDownArrowAnimation;
    GuiCache* mpGuiCache;
};
}
