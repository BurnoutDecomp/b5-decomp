// GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame_operator_assign.cpp
//
// BrnReplays::PropSerialiserFrame::operator=  @ 0x822BB408
//   (called by PropEntitySerialiser::CheckPreviousFrameCleared / ::Read / ::Write)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The member-by-member copy of the nine BrnReplayArray members (0x822BB428..0x822BB504): the trivially copied arrays through
// memcpy, the quaternion arrays element by element.
//
// WHERE THE TU'S BODIES LIVE (all three files are partfiles of this same TU):
//   BrnReplayPropSerialiserFrame_operator_assign.cpp  operator= (here)
//   BrnReplayPropSerialiserFrame.cpp                  GetZone, WasPropPreviouslyHit,
//                                                     AllocateLoadedZoneRecord, RemoveLoadedZone,
//                                                     SetPropAddedToScene, WriteProp, WritePart,
//                                                     GetPropTransform, GetPartTransform,
//                                                     IsCellActive, IsPropAddedToScene,
//                                                     KeyFrameRead
//   BrnReplayPropSerialiserFrame_serialise.cpp        Read, Write, KeyFrameWrite

#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"

namespace BrnReplays
{
    // @ 0x822BB408
    PropSerialiserFrame& PropSerialiserFrame::operator=(const PropSerialiserFrame& lrSource)
    {
        maLoadedZones = lrSource.maLoadedZones;
        maRecordedCells = lrSource.maRecordedCells;
        maPropPositions = lrSource.maPropPositions;
        maPropOrientations = lrSource.maPropOrientations;
        maTypes = lrSource.maTypes;
        maPartPositions = lrSource.maPartPositions;
        maPartOrientations = lrSource.maPartOrientations;
        maPartTypes = lrSource.maPartTypes;
        maPartIds = lrSource.maPartIds;
        return *this;
    }
}
