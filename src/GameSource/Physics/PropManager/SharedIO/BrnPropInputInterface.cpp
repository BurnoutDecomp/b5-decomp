#include "GameSource/Physics/PropManager/SharedIO/BrnPropInputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"

// The original defined these four enqueue bodies in BrnPropInputInterface.h (ARTIST bakes that
// header's path and lines into their asserts, e.g. 0x822CCDEC li r5,311); they are emitted out
// of line here.
#define BRN_PROPINPUTINTERFACE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\PropManager/SharedIO/BrnPropInputInterface.h"

// ===========================================================================
// BrnPhysics::Props::PropInputInterface enqueue bodies, reconstructed store-for-
// store from BURNOUT_X360_ARTIST.XEX. Each builds a prop-event payload inline in
// the X360 store order and appends it to the matching embedded EventQueue.
// ===========================================================================

namespace BrnPhysics
{
namespace Props
{

    // PropInputInterface::Append (DWARF h:57) is header-inline now (BrnPropInputInterface.h).
}
}
