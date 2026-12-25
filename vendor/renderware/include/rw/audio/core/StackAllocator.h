#pragma once

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

class System;

// A block taken from the System's scratch stack, and the stack top to put back.
// X360 audio PDB: StackMemoryHandle, 8 bytes.
struct StackMemoryHandle
{
    void *pMem;         // 0x00
    uintptr_t pLastTop; // 0x04
};

// The scratch stack of the audio core. One static instance exists (ARTIST 0x83271930): the System's first word points at
// it, and Mixer::Mixer seeds it over the static scratch arena. Defined in System.cpp.
// X360 audio PDB: class StackAllocator, 16 bytes. ARTIST inlines Alloc and Free in every plug-in (0x82B9EEAC, 0x82B9F06C).
struct StackAllocator
{
    static const int ALLOC_ALIGNMENT_SIZE = 128;

    // Inline in Mixer's constructor (0x82B6D8BC..0x82B6D8F8). The upper limit is null when the arena ends below the
    // first 128-byte boundary (0x82B6D8CC).
    void Init(void *pLowerLimit, void *pUpperLimit, System *pSystem)
    {
        const uintptr_t upper = reinterpret_cast<uintptr_t>(pUpperLimit);
        mpSystem = pSystem;
        mpUpperLimit = reinterpret_cast<u8 *>(upper < ALLOC_ALIGNMENT_SIZE ? 0 : upper & ~(ALLOC_ALIGNMENT_SIZE - 1));
        mpTop = mpUpperLimit;
        SetLowerLimit(pLowerLimit);
    }

    void SetLowerLimit(void *pLowerLimit)
    {
        mpLowerLimit = reinterpret_cast<u8 *>(
            (reinterpret_cast<uintptr_t>(pLowerLimit) + ALLOC_ALIGNMENT_SIZE - 1) & ~(ALLOC_ALIGNMENT_SIZE - 1));
    }

    // stackallocator.h:124
    void Alloc(StackMemoryHandle *pHandle, int size)
    {
        size = (size + ALLOC_ALIGNMENT_SIZE - 1) & ~(ALLOC_ALIGNMENT_SIZE - 1);
        pHandle->pLastTop = reinterpret_cast<uintptr_t>(mpTop);
        pHandle->pMem = mpTop -= size;
    }

    // stackallocator.h:146
    void Free(StackMemoryHandle *pHandle) { mpTop = reinterpret_cast<u8 *>(pHandle->pLastTop); }

    System *mpSystem; // 0x00
    u8 *mpUpperLimit; // 0x04 arena top, aligned down to 128
    u8 *mpLowerLimit; // 0x08 arena bottom, aligned up to 128
    u8 *mpTop;        // 0x0C the live stack top (starts at mpUpperLimit)
};

} // namespace core
} // namespace audio
} // namespace rw
