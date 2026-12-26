#ifndef ATTRIBSYS_ENUMS_PRESENTATION_ACTION_H
#define ATTRIBSYS_ENUMS_PRESENTATION_ACTION_H

namespace AttribSys
{
namespace Enums
{
namespace PresentationAction
{

// DWARF GameSource/AttribSys/Enums/PresentationAction.h:12 (values 0..13, :29 / :30).
// The presentation events a PresentationEffect action list is keyed by.
enum PresentationAction
{
    OnEnter       = 0,
    OnExit        = 1,
    OnFocus       = 2,
    OnLoseFocus   = 3,
    OnAccept      = 4,
    OnCancel      = 5,
    OnTick        = 6,
    OnChange      = 7,
    OnUp          = 8,
    OnDown        = 9,
    OnLeft        = 10,
    OnLeftSweep   = 11,
    OnRight       = 12,
    OnRightSweep  = 13,
};

const int KI_NUM_ENUMS = 14;
const int KI_MAX_VALUE = 13;
extern const char* gaNames[KI_NUM_ENUMS];

} // namespace PresentationAction
} // namespace Enums
} // namespace AttribSys

#endif // ATTRIBSYS_ENUMS_PRESENTATION_ACTION_H
