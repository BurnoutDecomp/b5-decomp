#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include <basetsd.h>
#include <cstring>

// Native memory copy declared by the XDK in xbox.h.
extern "C" void* __stdcall XMemCpy(void* pDest, const void* pSrc, SIZE_T count);

#define KAC_BASE_EVENT_QUEUE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\module\\CgsBaseEventQueue.h"

namespace CgsModule
{
    // The empty base of every module event record (DWARF CgsBaseEventQueue.h:46). Every record
    // the DWARF declares `: public Event` derives from this one type: no other Event struct exists
    // in any CgsModule IO namespace.
    struct Event {};

    // A non-owning ring of events stored in an externally supplied buffer. The
    // derived EventQueue<T, N> supplies an inline maEvents[N] buffer; other users
    // can point it at storage they manage. Recovered from the X360 spine with
    // member names/types from the DecFIGS DWARF (CgsBaseEventQueue.h).
    template <typename T>
    class BaseEventQueue
    {
    public:
        // The members stand in DWARF's line order (Construct :158 .. GetQueueStartPointer :484): the compiler emits the ones a
        // unit uses in this order, one call level at a time. Which member calls which follows DWARF's list of each unit, where
        // an inline stands behind its first user: Construct is followed by SetEventPointer and Clear, Append by GetLength,
        // GetMaxLength and GetQueueStartPointer, AddEvent, AddEventSafe and AllocateEventSafe by GetLength and GetMaxLength.
        // Append is exact only with the accessors in its second assert (0x827A6488, 0x827A6E20, 0x827A7BA8).
        void Construct(T* lpEventBuffer, s32 liMaxLength)
        {
            CGS_ASSERT_AT(lpEventBuffer != 0,
                "lpEventBuffer != NULL", KAC_BASE_EVENT_QUEUE_FILE, 160);
            SetEventPointer(lpEventBuffer);
            miMaxLength = liMaxLength;
            Clear();
        }

        // Inlined at its call sites as the single length store:
        // PostWorldInputBuffer::Destruct empties its crash-event and traffic-type response
        // queues with exactly that store and nothing else.
        void Destruct() { Clear(); }

        // Drop all live events without touching the backing buffer (X360 sets miLength = 0
        // directly; e.g. inlined into NetworkInputInterface::operator= before each per-car
        // Append). ADDITIVE GROW (flagged): pure miLength reset, no layout/behaviour change to
        // existing users.
        void Clear() { miLength = 0; }

        s32 GetMaxLength() const { return miMaxLength; }

        s32 GetLength() const { return miLength; }

        // Checked element accessor, const overload (X360 BaseEventQueue<T>::GetEvent(int) const,
        // CgsBaseEventQueue.h:270). The X360 build emits a per-instantiation out-of-line body
        // (e.g. 0x823ABCD0 for BaseInputEvent stride 8, 0x823ABD78 for BindResult stride 12);
        // modelled here as the generic inline template body. Hex-Rays renders the asserts at
        // source lines 272/274/275 and the return as `8*a2 + *a1` (mpEvents + liIndex*sizeof(T)),
        // i.e. &mpEvents[liIndex]. The DWARF gives the real `const T&` return.
        const T& GetEvent(s32 liIndex) const
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 272);
            CGS_ASSERT_AT(liIndex < GetLength(),
                "liIndex < GetLength()", KAC_BASE_EVENT_QUEUE_FILE, 274);
            CGS_ASSERT_AT(liIndex >= 0,
                "liIndex >= 0", KAC_BASE_EVENT_QUEUE_FILE, 275);
            return mpEvents[liIndex];
        }

        // Checked element accessor (X360 BaseEventQueue<T>::GetEvent(int), non-const overload,
        // CgsBaseEventQueue.h:290). The X360 build emits a per-instantiation out-of-line body;
        // modelled here as the generic inline template body. Hex-Rays renders the return as int
        // because a T& is ABI-returned as a 32-bit pointer; the DWARF gives the real T&.
        T& GetEvent(s32 liIndex)
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 292);
            CGS_ASSERT_AT(liIndex < GetLength(),
                "liIndex < GetLength()", KAC_BASE_EVENT_QUEUE_FILE, 294);
            CGS_ASSERT_AT(liIndex >= 0,
                "liIndex >= 0", KAC_BASE_EVENT_QUEUE_FILE, 295);
            return mpEvents[liIndex];
        }

        // Appends a copy of lEvent (asserting on overflow) and bumps miLength. The X360 build
        // emits a per-instantiation out-of-line body; modelled here as the generic inline
        // template body (each instantiation's ledger TU is an explicit-instantiation .cpp).
        // Appends UNCONDITIONALLY -- the two asserts are non-gating tripwires; the bounds-gated
        // "return false when already full" variant is the separate AddEventSafe below.
        bool AddEvent(const T& lEvent)
        {
            // X360 AddEvent appends UNCONDITIONALLY -- the two asserts are non-gating tripwires
            // (the bounds-gated "return false on full" variant is the separate AddEventSafe).
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 312);
            if (!(GetLength() < GetMaxLength()))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
                // DWARF lists GetMaxLength in this scope; ARTIST loads the capacity before the first stream insertion (0x82368280).
                lStrStream << __FUNCTION__ << "\nReached Max length " << GetMaxLength() << "\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                    CGS_ASSERT_LOCATION(KAC_BASE_EVENT_QUEUE_FILE, 313));
                CgsDev::Assert::EndAssert();
            }
            mpEvents[miLength++] = lEvent;
            return true;
        }

        // Bounds-gated append (X360 BaseEventQueue<T>::AddEventSafe, DWARF CgsBaseEventQueue.h:329):
        // asserts the queue owns a buffer, then returns false WITHOUT appending when already full,
        // otherwise appends a copy of lEvent, bumps miLength and returns true. The X360 build emits
        // a per-instantiation out-of-line body; modelled here as the generic inline template body.
        bool AddEventSafe(const T& lEvent)
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 331);
            // ARTIST 0x825A338C / 0x82367A74: `bge` to the trailing `li r3,0` -- the append sits
            // inside the room test and the false return follows it.
            if (GetLength() < GetMaxLength())
            {
                mpEvents[miLength++] = lEvent;
                return true;
            }
            return false;
        }

        // Reserve a tail slot for the producer (DecFIGS CgsBaseEventQueue.h:356).
        // ARTIST 0x825E5010 asserts the buffer and capacity before incrementing the length
        // and returning the previous tail pointer.
        T* AllocateEvent()
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 360);
            CGS_ASSERT_AT(GetLength() < GetMaxLength(),
                "GetLength() < GetMaxLength()", KAC_BASE_EVENT_QUEUE_FILE, 361);
            T* const lpEvent = &mpEvents[miLength];
            ++miLength;
            return lpEvent;
        }

        // ⭐ ADDED 2026-08-18 (wave Q round 2, shared-header owner). ADDITIVE GROW: a new
        // member on the template, no change to any existing member, layout or behaviour, and
        // (being a member of a class template) only instantiated where it is called.
        //
        // BOUNDS-GATED slot reserve -- the pointer-returning sibling of AddEventSafe.
        // DWARF (authoritative for the shape): `T* AllocateEventSafe();` declared at
        // CgsBaseEventQueue.h:379, in the member list of every BaseEventQueue<T> the DecFIGS
        // dump covers (e.g. references/DecFIGS/dwarfdump/GameShared/GameClasses/Module/
        // CgsBaseEventQueue.h, the InEventSetEntityPosition block).
        //
        // X360 BODY, MEASURED instruction-for-instruction off
        // .ida-exports/BURNOUT_X360_ARTIST.XEX/0x825E3C30.json (the
        // BaseEventQueue<CgsPhysics::PhysicsSimulationIO::InUpdateRigidBody> instantiation;
        // an unnamed `sub_825E3C30`, no identity.json/ledger row -- a naming hole):
        //     lwz r11,0(r31) / cmplwi / bne              -> the "mpEvents != NULL" tripwire,
        //         fired with `li r5,0x17D` == source line 381 (which is why the DWARF's :379
        //         declaration is the right one);
        //     lwz r11,8(r31) / lwz r10,4(r31) / cmpw /
        //         bge -> li r3,0 ; blr                   -> SIGNED miLength >= miMaxLength
        //         returns NULL *without* appending;
        //     slwi r9,r11,1 / add r11,r11,r9 / slwi r11,r11,6 / add r3,r11,r10
        //                                               -> mpEvents + miLength*192;
        //     stw r8,8(r31) (r8 = miLength+1)            -> the slot is consumed.
        // ⚠️ THAT 192 IS THE CONSOLE sizeof(InUpdateRigidBody), NOT a host value -- on LLP64
        // the element carries a RigidBody whose pointer lanes widen. The host spelling indexes
        // mpEvents[liIndex], so the stride is sizeof(T) by construction. The console stride is
        // quoted here as provenance only; it is also the evidence that T is InUpdateRigidBody
        // (192) rather than the address-adjacent InApplyForce family (32).
        //
        // Returns NULL on a full queue. AllocateEvent reserves its slot after the assertions.
        // ⚠️ CORRECTED 2026-08-18 (round 3): this line used to add "and the caller must test
        // it". True as an API contract, FALSE as a statement about the only console consumer,
        // and a lander reading it would insert a guard the X360 build has no counterpart for.
        // NOTE the sole console consumer, PropManager::ReadUpdatedBodies @0x82632918, does NOT
        // test the result -- MEASURED: 0x82633068 `bl sub_825E3C30` -> 0x8263306C `mr r30,r3`
        // -> 0x82633080 `std r11,0(r30)`, with no `cmplwi`/`cmpwi` on r3 or r30 and no branch
        // anywhere between the call and that first dereference. REPRODUCE THAT; do not add a
        // guard. Consumer call site: PropManager::ReadUpdatedBodies @0x82632918
        // (`bl sub_825BCCB8` then `bl sub_825E3C30` at 0x82633064/0x82633068);
        // the DWARF for that function lists AllocateEventSafe in its BrnPropManager.cpp:1096
        // scope, right after InputBuffer::GetUpdateRigidBodyQueue.
        T* AllocateEventSafe()
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 381);
            T* lpResult;
            if (GetLength() < GetMaxLength())
            {
                lpResult = &mpEvents[miLength];
                ++miLength;
            }
            else
            {
                lpResult = 0;
            }
            return lpResult;
        }

        // Merges all live events from lSource onto the tail of this queue (X360
        // BaseEventQueue<T>::Append @ 0x82369DD0). Asserts (non-gating tripwires) that this
        // queue owns a buffer and the combined length will not overflow, then block-copies
        // lSource's events and advances miLength. Returns true.
        bool Append(const BaseEventQueue<T>& lSource)
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 413);
            CGS_ASSERT_AT(lSource.GetLength() + GetLength() <= GetMaxLength(),
                "Base event queue overflow", KAC_BASE_EVENT_QUEUE_FILE, 414);

            XMemCpy(mpEvents + miLength, lSource.GetQueueStartPointer(), sizeof(T) * lSource.GetLength());
            miLength += lSource.GetLength();
            return true;
        }

        // Asserted read of the queue's backing buffer (X360 CgsBaseEventQueue.h:486; called by Append).
        const T* GetQueueStartPointer() const
        {
            CGS_ASSERT_AT(mpEvents != 0,
                "mpEvents != NULL", KAC_BASE_EVENT_QUEUE_FILE, 486);
            return mpEvents;
        }

        // Drop the HEAD event, shifting the remaining ones down. ADDITIVE GROW (flagged):
        // no layout change, no effect on existing users. Added for the PC bundle loader's
        // one-request-per-Update pacing (CgsResourceBundleLoaderModule.cpp), which has to
        // leave the un-serviced tail queued for the next frame the way the console's async
        // loader does.
        void PopFront()
        {
            if (miLength <= 0) return;
            for (s32 liIndex = 1; liIndex < miLength; ++liIndex)
            {
                mpEvents[liIndex - 1] = mpEvents[liIndex];
            }
            --miLength;
        }

    protected:
        // DWARF :468 (body :470), protected.
        void SetEventPointer(T* lpEventBuffer) { mpEvents = lpEventBuffer; }

        T*  mpEvents;
        s32 miMaxLength;
        s32 miLength;
    };
}
