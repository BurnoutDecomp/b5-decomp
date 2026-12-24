#pragma once

#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/BrnReplayGuiModuleStaticLayout.h"

namespace BrnReplays
{
// ARTIST8264CFA8 derives from the complete BaseSerialiser and appends one flag.
class GuiModuleSerialiser : public BaseSerialiser
{
public:
        void Construct();
    // Empty and out of line, as SoundSerialiser::Destruct and its DWARF siblings: ARTIST GuiModule::Destruct
    // 0x825077B0 calls the folded `blr` 0x8284CB38 on this member (+0x18DC64).
    void Destruct();
    GuiModuleStaticLayout* GetStaticLayout();
    bool Read();
    bool Write();
private:
    bool mbStaticLayoutReset;
};
}
