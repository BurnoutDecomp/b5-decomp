#include "types.hpp"
#include "SDKs/EATech/eajobs/job.h"

namespace CgsSceneManager
{
    // DWARF CgsContactGenerator.cpp:43. ARTIST keeps the file's start-up object only (0x82C6F8A8 constructs the five jobs at
    // 0x83084980, the unit's last start-up constant); no function of ContactGenerator survives the link.
    EA::Jobs::Job maJobs[5];
}
