#pragma once

// rw/audio/core/ibase.h
//
// Carving objects out of one memory block. The X360 audio PDB gives this header's name, both
// prototypes and the arithmetic (its ibase.h, lines 55 and 64).

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

// Take `size` bytes at the next aligned address of `memBlock`, and move `memBlock` past them.
template<class TAddr, class TMem>
inline void LinearAlloc(TAddr &addr, TMem &memBlock, u32 size, u32 alignment)
{
    addr = (TAddr)((memBlock + (alignment - 1)) & ~(alignment - 1));
    memBlock = (TMem)addr + size;
}

} // namespace core
} // namespace audio
} // namespace rw
