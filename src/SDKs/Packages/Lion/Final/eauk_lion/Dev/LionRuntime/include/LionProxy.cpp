// LIONPROXY (DWARF LionProxy.cpp). ARTIST has the table mKeys at 0x83121DD0 (1024 words, between
// cLionChunkManager::mSingleton 0x83121DC8 and the scaler pool 0x83122DD0) and AppInit expanded in cLionFX::Init.
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionProxy.h"
#include "types.hpp"

namespace LIONPROXY
{
    void* mKeys[1024];   // LionProxy.cpp:24

    // LionProxy.cpp:37 (local i :39)
    void AppInit()
    {
        for (u32 i = 0; i < 1024; ++i)
        {
            mKeys[i] = 0;
        }
    }
}
