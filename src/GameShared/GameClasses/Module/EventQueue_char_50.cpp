#include "GameShared/GameClasses/Module/CgsEventQueue.h"

// CgsModule::EventQueue<signed char, 50>::Construct
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Fixed-capacity (50) char-buffer event
// queue instantiation: points the base queue at its inline maEvents buffer, sets the
// max length, and clears the live count. (DWARF: EventQueue<int8_t,50>; the exported name "char,50>" is cut in front.)
template void CgsModule::EventQueue<signed char, 50>::Construct();
