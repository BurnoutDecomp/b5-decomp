#pragma once

#include "types.hpp"
#include "types.hpp"   // uintptr_t (64-bit addresses on the x64 PC build)

// CgsDev::StackUnpickX360 - the captured call-stack the assert/exception systems carry and the map-file
// reader resolves. Decompiled from the X360 build: StackUnpickBase owns the storage + the accessor the
// reader reads (GetStackAddress, 0x82819080) + RemoveFirstItemInStack (0x82817360); StackUnpickX360
// adds Prepare (0x82819118) + ComputeAdjustedStack (0x828173D8). The record holds the running count, an
// ADJUSTED address per frame (rebased into the map's address space - what the reader matches + the
// dialog prints) and the RAW captured address per frame.
//
// Native storage uses two arrays of25addresses. Prepare and ComputeAdjustedStack
// call the actual XDK debug-monitor APIs; no host capture or module fallback is used.

namespace CgsDev
{
    struct StackUnpickBase
    {
        // X360 captures 25 frames (DmCaptureStackBackTrace(25, ...)).
        static const s32 KI_MAX_STACK = 25;

        void Clear();
        void CalcStackSize();

        // DWARF CgsStackUnpick.h:56 / :59; IsStackAvailable is the bool ARTIST materialises (li 1 / cmpwi / li 0) before
        // DisplayCallstack's loop (0x82820108..0x82820128).
        bool      IsStackAvailable() const { return miStackSize > 0; }
        s32       GetStackSize() const { return miStackSize; }

        // 0x82819080 - the adjusted (map-space) address of frame liIndex, or 0 if out of range.
        uintptr_t GetStackAddress(s32 liIndex) const;

        // 0x82817360 - drop frame 0 (the capture frame), shifting both arrays down.
        void      RemoveFirstItemInStack();

        s32       miStackSize;
        uintptr_t maStack[KI_MAX_STACK];   // rebased into the map's address space
        uintptr_t maRawStack[KI_MAX_STACK];           // raw captured return addresses
    };

    // ARTIST names this owner StackUnpickX360 at both capture and rebasing entries.
    struct StackUnpickX360 : public StackUnpickBase
    {
        // 0x82819118 - capture the calling thread's stack, count the frames, rebase them, drop frame 0.
        bool Prepare();

        // 0x828173D8 - copy the raw stack to the adjusted stack and rebase every frame at/above the
        // module load base into the map's address space (adjusted = raw - moduleBase + lBaseAddress).
        bool ComputeAdjustedStack(uintptr_t lBaseAddress);
    };
}
