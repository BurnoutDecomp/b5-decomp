#include "SDKs/Packages/Lion/Final/eauk_common/Common/ElfHash.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/KeyTable.h"

#include <cstdio>

void cKeyStringTable::BuildHashes()
{
    for (U32 i = 0; i < mCount; ++i)
    {
        sKeyString& lEntry = mpData[i];
        if (lEntry.mpString)
        {
            lEntry.mHash = ELFHASH::BuildHash(lEntry.mpString, 0);
        }
        else
        {
            std::printf("uh oh\n");
        }
    }
}
