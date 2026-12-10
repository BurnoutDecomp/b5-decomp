#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/PoolModuleStates/CgsBaseDefragPoolModuleState.h"  // BasePoolModuleState
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"

// CgsResource::DeAllocatePoolModuleState - the pool module's "deallocating" step state. While a
// pool is tearing down a resource, the PoolModule keeps this state active and polls it once per
// frame (CgsResource::PoolModule::UpdateDeAllocating). The state is a tiny machine guarded by a
// settle counter: it sits idle until armed (state 1), counts down a frame budget, and once the
// budget reaches zero clears itself back to idle so the pool can finish the deallocation.
//
// DECOMPILED from BURNOUT_X360_ARTIST.XEX. The polled step is @ 0x828DA830. Member offsets are
// read from that body's loads/stores: the state token is the leading word (lwz r10,0(r11) /
// stw r10,0(r11)) and the frame counter is at +8 (lwz r10,8(r11) / stw r10,8(r11)). We identify
// members by their X360 offsets but do NOT byte-match (PC widths apply). The DWARF home for this
// TU is CgsDeAllocatePoolModuleState.cpp; field +4 is the pool-module owner pointer,
// identified by Construct and DWARF. Native pointer widths determine the host offsets.

namespace CgsResource
{
    class PoolModule;
    class Pool;
    // CgsDeAllocatePoolModuleState.h - one of the PoolModule's step states.
    class DeAllocatePoolModuleState : public BasePoolModuleState
    {
    public:
        // The per-frame poll result the PoolModule acts on.
        //   E_RESULT_SUCCESS (0) - not active (or just finished and reset to idle this frame)
        //   E_RESULT_ERROR (1) - the state token was out of range (asserted)
        //   E_RESULT_PEND (2) - still settling; counter decremented, deallocation not yet done
        enum EDeAllocateResult
        {
            E_RESULT_SUCCESS       = 0,
            E_RESULT_ERROR         = 1,
            E_RESULT_PEND          = 2,
            E_RESULT_GOTO_ALLOCATE = 3,
        };

        // DWARF CgsDeAllocatePoolModuleState.h:50: 0 = idle, 1 = de-allocating (armed, counting down).
        enum EInternalState
        {
            E_STATE_IDLE         = 0,
            E_STATE_DEALLOCATING = 1,
        };

        void Construct(PoolModule* lpPoolModule);
        void Begin(Pool* lpPool, ID lListId); // ARTIST 828F7DC8

        // The polled step @ 0x828DA830 (called by PoolModule::UpdateDeAllocating).
        EDeAllocateResult Update();   // THIS PASS @ 0x828DA830

        // On completion (Update result 3) PoolModule::UpdateDeAllocating forwards the originating
        // allocate request back to DoAllocateResourceListRequest. The X360 inlines the selection
        // (mbHaveRequest ? &mRequest : 0) at +0xC/+0x10 of this state; expose it as a named accessor
        // so the driver never reads this object's layout through console-width offsets.
        Events::AllocateResourceListRequest* GetPendingAllocation()
        {
            return mbGotPendingAllocationRequest ? &mPendingAllocationRequest : 0;
        }
        void CancelPendingAllocation() { mbGotPendingAllocationRequest = false; }

    private:
        EInternalState meState; // +0x00  DWARF h:77 (a signed enum: ARTIST compares it with cmpwi, 0x828F7DFC)
        PoolModule* mpPoolModule; // +0x04, Construct 828FC0B8 and DWARF :78
        s32 miCountDown;        // +0x08  DWARF h:79, signed settle counter (Begin uses cmpw)
        bool mbGotPendingAllocationRequest; // +0x0C, DWARF :81
        // +0x10 on the console; the pending record widens with its native pointer fields.
        Events::AllocateResourceListRequest mPendingAllocationRequest; // DWARF :82
    };
}
