#pragma once
// rw/rwcore_types.h with EAThread in front of it. ARTIST's game units hold EAThread's kTimeoutNone (-1) right behind the table of
// resource lane names, ahead of the rwmath constants, in all 97 copies (e.g. 0x820E8A44, 0x82029B68). RenderWare's own core object
// holds the table without it (0x82180EC0), so its files name rw/rwcore_types.h.
#include "rw/core/resource/resourcetarget.h"
#include <eathread/eathread.h>
#include "rw/rwcore_types.h"
