#pragma once

#include "SDKs/EATech/Apt/DogmaAllocator.h"

extern DOGMA_PoolManager* gpAptSingleListPool;  // ARTIST 0x8324D808

struct AptSingleListPolicy
{
    struct Allocator
    {
        static void* Alloc(size_t size) { return gpAptSingleListPool->Allocate(size); }
        static void Free(void* block, size_t size) { gpAptSingleListPool->Deallocate(block, size); }
    };
};
