// DirtySDK dirtysock -- memory group stack (core/source/dirtysock/dirtymem.c).
//
// Allocations are tagged with the group on top of this stack. The lobby pushes a
// caller's group around work it does on that caller's behalf; the bottom entry is the
// default group 'dflt'. DirtyMemAlloc / DirtyMemFree themselves are game-provided.

#include "dirtymem.h"
#include "dirtylib.h"   // NetPrintf

// Group stack (DWARF dirtymem.c:28/:29: _DirtyMem_iGroup and _DirtyMem_iGroupStack[16], both internal). ARTIST's overflow test
// (cmpwi 0x10 at 0x82B2ADE8) lets the index reach 16, one past the array; its overflow message is addressed from the stack's own
// base (0x82B2ADF4: 0x82F7F9D8 + 0x40), i.e. the literal follows the array in .data.
static s32 _DirtyMem_iGroup = 0;
static s32 _DirtyMem_iGroupStack[16] =
{
    ('d' << 24) | ('f' << 16) | ('l' << 8) | 't',
};

void DirtyMemGroupEnter(s32 iGroup)
{
    if (_DirtyMem_iGroup >= 16)
    {
        NetPrintf(("dirtymem: group stack overflow\n"));
        return;
    }
    _DirtyMem_iGroupStack[++_DirtyMem_iGroup] = iGroup;
}

void DirtyMemGroupLeave(void)
{
    if (_DirtyMem_iGroup <= 0)
    {
        NetPrintf(("dirtymem: group stack underflow\n"));
        return;
    }
    --_DirtyMem_iGroup;
}

s32 DirtyMemGroupQuery(void)
{
    return _DirtyMem_iGroupStack[_DirtyMem_iGroup];
}
