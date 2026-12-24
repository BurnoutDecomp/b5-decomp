#pragma once
#include "GameSource/GameState/BrnGameActions.h"
#include "GameSource/GameState/BrnCgsPlayerName.h"
namespace BrnGui {
// ARTIST 0x82504A08 and AddGuiEvent<GuiEventRoadRuleData>: raw 88-byte payload.
class GuiEventRoadRuleData
{
public:
    struct RoadRuleType
    {
        s32 maiScores[3];
        CgsNetwork::PlayerName mFriendName;
        CgsID mRivalId;

        void Construct();   // DWARF BrnGuiEventTypeDefs.h:1142
    };
    CgsID mRoadID;
    RoadRuleType mRules[2];
    s32 GetEventType() const { return 334; }
    void Construct(const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction* lpGamePlayAction);
};
CGS_STATIC_ASSERT((sizeof(GuiEventRoadRuleData) == 88), "ARTIST road-rule data");
}
