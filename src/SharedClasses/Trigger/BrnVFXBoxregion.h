#pragma once

// BrnVFXBoxregion.h -- the VFX box trigger region (DecFIGS BrnVFXBoxregion.h:46-54: a TriggerRegion with no member of its
// own; ARTIST walks the table in TriggerData::FixDown 0x8267F800 / FixUp 0x8267FC08).

#include "SharedClasses/Trigger/BrnTriggerBase.h"

namespace BrnTrigger
{
struct VFXBoxRegion : public TriggerRegion
{
public:
    void FixDown();   // :53
    void FixUp();     // :54
};
}
