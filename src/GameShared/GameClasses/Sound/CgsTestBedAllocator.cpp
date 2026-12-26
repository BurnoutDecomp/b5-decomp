#include "GameShared/GameClasses/Sound/CgsTestBedAllocator.h"

// CgsTestBedAllocator.cpp:10/11 - the optional "tag the next allocation" debug string + whether to
// clear it after a single use. Defaults: no pending string, clear-after-use.
const char* gpcDebugAllocString          = 0;
bool        gbRemoveDebugStringAfterUse  = true;
