#ifndef BRN_CRASH_COMBO_ENUM_H
#define BRN_CRASH_COMBO_ENUM_H

// DWARF BrnCrashComboEnum.h: the entry types of the crash combo (:31) and the side of the car that faces up (:88).
namespace BrnWorld
{
    enum EComboEntryType
    {
        eComboEntryIntoWall = 0,
        eComboEntryIntoVehicle = 1,
        eComboEntryRollOver = 2,
        eComboEntryRightSided = 3,
        eComboEntryBarrelRoll = 4,
        eComboEntryFrontFlip = 5,
        eComboEntryBackFlip = 6,
        eComboEntryHelicopter = 7,
        eComboEntryCartwheel = 8,
        eComboEntryRodeo = 9,
        eComboEntryAlleyOop = 10,
        eComboEntryCrazyStyle = 11,
        eComboEntryHeadSpin = 12,
        eComboEntrySunroofSkid = 13,
        eComboEntrySkid = 14,
        eComboEntrySidePanelSkid = 15,
        eComboEntryNoseGrind = 16,
        eComboEntryTailGrind = 17,
        eComboEntryRoofWreck = 18,
        eComboEntryNoseDive = 19,
        eComboEntryExhaustStand = 20,
        eComboEntryWingMirrorCrush = 21,
        eComboEntrySoftLanding = 22,
        eComboEntryPayload = 23,
        eComboEntryAir = 24,
        eComboEntryBurstIntoFlames = 25,
        eComboEntryExploded = 26,
        eComboEntryOverVehicle = 27,
        eComboEntryWheelOff = 28,
        eComboEntryNewRoad = 29,
        eComboEntryTypeCount = 30,
        eComboEntryTypeNone = 31,
    };

    enum ECrashComboSideUp
    {
        eComboSideUpNone = 0,
        eComboSideRightWayUp = 1,
        eComboSideUpsideDown = 2,
        eComboSideNoseUp = 3,
        eComboSideTailUp = 4,
        eComboSideLeftUp = 5,
        eComboSideRightUp = 6,
        eComboSideUpCount = 7,
    };
}

#endif // BRN_CRASH_COMBO_ENUM_H
