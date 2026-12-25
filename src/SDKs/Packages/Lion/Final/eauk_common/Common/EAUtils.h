#pragma once

// prefetch (DecFIGS eauk_common/Common/PS3/EAUtils.h:22 `extern void prefetch(const void* data)`; the X360 directory is not in DWARF, so
// this path is provisional). The original wrote assembly here: ARTIST keeps one copy, 0x82908220, compiled without optimisation inside an
// optimised unit (argument and zero offset homed on the stack, reloaded, `dcbt`) and called out of line by cParticleLocator::GetMat
// (0x8290E348). The XDK does that to a function that holds an __asm block, and only then; __dcbt would be expanded at the call.
// PROVISIONAL NAME: liOffset.
inline void prefetch(const void* data)
{
    int liOffset = 0;
    __asm { dcbt liOffset, data }
}
