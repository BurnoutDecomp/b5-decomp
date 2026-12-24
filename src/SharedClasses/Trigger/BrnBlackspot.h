#pragma once

// BrnBlackspot.h -- the blackspot trigger region (DecFIGS BrnBlackspot.h:45-79; ARTIST builds the type's walks in
// TriggerData::FixDown 0x8267F800 / FixUp 0x8267FC08).

#include "SharedClasses/Trigger/BrnTriggerBase.h"

namespace BrnTrigger
{
struct Blackspot : public TriggerRegion
{
public:
    enum ScoreType
    {
        E_SCORE_TYPE_DISTANCE = 0,
        E_SCORE_TYPE_CAR_COUNT = 1,
        E_SCORE_TYPE_COUNT = 2
    };

    void FixDown();   // :65
    void FixUp();     // :68

private:
    uint8_t muScoreType;     // :77
    int32_t miScoreAmount;   // :78
};
}
