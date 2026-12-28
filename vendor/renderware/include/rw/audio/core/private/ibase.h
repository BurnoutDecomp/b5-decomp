#pragma once

// =====================================================================================
// rwaudiocore's package-private inlines (rwaudiocore/3.03.00/source/cmn/ibase.h).
//
// Names, parameters and lines come from the DecFIGS DWARF for that header. The bodies are
// the ones ARTIST carries inline at each use.
// =====================================================================================

#include "types.hpp"
#include <xtl.h> // XMemCpy

namespace rw
{
namespace audio
{
namespace core
{

// private/pbase.h:129 (X360 audio PDB: AlignUp<unsigned int>( value, alignment )).
template <class T>
inline T AlignUp(T value, unsigned int alignment)
{
    // DWARF pbase.h:130. The local decides the operand order of the additions behind it (Voice::CreateInstance 0x82B6EDCC).
    uintptr_t mask = alignment - 1;
    return (T)((value + mask) & ~mask);
}

// ibase.h:54. ARTIST SndPlayer1::GetSize 0x82BA0250..0x82BA025C: the running size is aligned
// first and the block added after it.
inline void LinearAllocAddSize(unsigned int &totalSize, unsigned int size, unsigned int alignment)
{
    totalSize = AlignUp(totalSize, alignment);
    totalSize += size;
}

// ibase.h:63. ARTIST SndPlayer1::CreateInstance 0x82BA6CC8..0x82BA6D00.
template <class T1, class T2>
inline void LinearAlloc(T1 &addr, T2 &memBlock, unsigned int size, unsigned int alignment)
{
    addr = (T1)AlignUp(memBlock, alignment);
    memBlock = (T2)addr + size;
}

// ibase.h:71. The XDK build copies with XMemCpy (ARTIST 0x82BA43A4).
inline void *MemCpy(void *pDst, const void *pSrc, size_t size)
{
    return XMemCpy(pDst, pSrc, size);
}

// ibase.h:168. ARTIST SndPlayer1::PlayHandler 0x82BA44AC..0x82BA44C0.
template <class T>
inline T IncrementCircularIndex(T index, T maxIndex)
{
    ++index;
    return (index == maxIndex) ? static_cast<T>(0) : index;
}

} // namespace core
} // namespace audio
} // namespace rw
