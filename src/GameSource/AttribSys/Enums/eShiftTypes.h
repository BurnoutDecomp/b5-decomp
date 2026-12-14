#ifndef ATTRIBSYS_ENUMS_E_SHIFT_TYPES_H
#define ATTRIBSYS_ENUMS_E_SHIFT_TYPES_H

namespace AttribSys
{
namespace Enums
{
namespace eShiftTypes
{

// DecFIGS eShiftTypes.h:12..:20 (DWARF enum eShiftTypes); ShiftControl::Attach reads the vehicle's type through it.
enum eShiftTypes
{
    Slow = 0,
    Medium = 1,
    Fast = 2,
    VeryFast = 3,
    Boost = 4,
    Truck = 5,
    MaxShiftTypes = 6,
};

const int KI_NUM_ENUMS = 7;
const int KI_MAX_VALUE = 6;

} // namespace eShiftTypes
} // namespace Enums
} // namespace AttribSys

// DecFIGS eShiftTypes.h:26.
typedef AttribSys::Enums::eShiftTypes::eShiftTypes EeShiftTypes;

#endif // ATTRIBSYS_ENUMS_E_SHIFT_TYPES_H
