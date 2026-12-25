#pragma once

// Canonical home for BrnPhysics::ContactSpy::ContactSpyInterface (DWARF home
// GameSource/Physics/ContactSpies/BrnContactSpyInterface.h:48).
//
// The by-value contact-spy HANDLE embedded in several IO buffers (PhysicsModuleIO::
// OutputBuffer +998192, WorldModuleIO UpdateOutputBuffer, AIModuleIO / PropEntityModuleIO /
// RaceCarEntityModuleIO InputBuffer_PostPhysics): one pointer at a published ContactSpyData
// aggregate, plus pass-through accessors.
//
// ⭐ PROMOTED 2026-08-06 (bridge de-facade wave): the leading slot is now the DWARF's own
//    `ContactSpyData* mpData` (BrnContactSpyInterface.h:130) instead of the provisional
//    `u32 muField0`. The old spelling was a 4-byte word "to match the committed Construct body
//    verbatim" -- but on this 64-bit host it TRUNCATED the pointer GetRaceCarContactRunList
//    round-tripped through it (reinterpret_cast<const u8*>(static_cast<uintptr_t>(muField0))),
//    a latent defect its own header banner scheduled for exactly this retype ("rename to the
//    typed pointer when ContactSpyData lands"). ContactSpyData has landed; the pointer widens
//    4 -> 8 like every other IO-buffer pointer member (IO buffers are runtime-only, never
//    serialized -- the serialized-slots-stay-32-bit rule does not apply).
//    Embedder ripple, paid explicitly: alignment 4 -> 8 moves the PropEntityModuleIO
//    InputBuffer_PostPhysics member from +0x04 to +0x08; that TU's pin is retyped to the
//    adjacency form (see its banner).
//
// SetData / IsEmpty are DWARF methods (:56 / :71) newly ATTESTED by
// PhysicsModule::BridgeSimulationToOutput @0x825B0448, which inlines both:
//   * IsEmpty  @0x825B04EC..0x825B0514: lwz mpData; NULL -> empty; else bl ContactSpyData::IsEmpty.
//   * SetData  @0x825B05F0..0x825B062C: the "lpData != NULL" FireAssert cites THIS header,
//     line 264 (the console's inline body line), then stores the pointer.
// Both were header-inline on the console (no out-of-line emission in the image) and are
// header-inline here.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT (SetData :264 tripwire)
#include "GameSource/Physics/ContactSpies/BrnContactSpyData.h"     // ContactSpyData (pointee + IsEmpty)
#define CGS_ARTIST_FILE_BRNCONTACTSPYINTERFACE_H "..\\..\\..\\GameSource\\Physics/ContactSpies/BrnContactSpyInterface.h"

// ARTIST bakes this header's path into the inlined accessors' asserts (0x8200F9D8: ..\..\..\GameSource\Physics/ContactSpies/...).
#define BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE "..\\..\\..\\GameSource\\Physics/ContactSpies/BrnContactSpyInterface.h"

namespace BrnPhysics
{
namespace ContactSpy
{
    // DWARF: BrnContactSpyInterface.h:48 (struct BrnPhysics::ContactSpy::ContactSpyInterface).
    struct ContactSpyInterface
    {
        ContactSpyInterface* Construct();

        // DWARF :56. Inline on console -- BridgeSimulationToOutput @0x825B062C carries the
        // body's own "lpData != NULL" tripwire (FireAssert file/line = this header :264).
        void SetData(ContactSpyData* lpData)
        {
            CGS_ASSERT_AT(lpData != 0, "lpData != NULL", CGS_ARTIST_FILE_BRNCONTACTSPYINTERFACE_H, 264);
            mpData = lpData;
        }

        // DWARF :67, header-inline: ARTIST 0x82375EE0 (CacheTakedownManagerPostWorldInputData) has the one store.
        void Clear() { mpData = 0; }

        // DWARF :71. Inline on console (BridgeSimulationToOutput @0x825B04EC..0x825B0514):
        // an unbound interface reads as empty; a bound one defers to the aggregate.
        bool IsEmpty() const
        {
            return mpData == 0 || mpData->IsEmpty();
        }

        // DWARF BrnContactSpyInterface.h:83 `ContactSpyInterface & operator=(const ContactSpyInterface &);`,
        // no out-of-line ARTIST copy (header-inline): the pointer copy is `lwz r11,0(src) ; stw r11,0(dst)`
        // (WorldModule::BridgePhysicsModuleToPropModule_PostPhysics 0x827ABA2C). A user-declared assignment is a
        // member call, so the right-hand side is evaluated first there (ARTIST 0x827ABA18 reads the physics
        // buffer's interface before the prop buffer's getter at 0x827ABA28).
        ContactSpyInterface& operator=(const ContactSpyInterface& lrOther)
        {
            mpData = lrOther.mpData;
            return *this;
        }

        // ⭐ NEW 2026-08-29 (showtime score wave). DWARF BrnContactSpyInterface.h:59
        //     `bool IsValid() const;`
        // INLINE (attested): the X360 emits no out-of-line symbol; it folds the accessor into
        // BrnGameState::GameStateModule::ProcessContacts @0x8236BC80..0x8236BC8C --
        //     bl      sub_82362988         ; PostWorldInputBuffer::GetContactSpyInterface()
        //     lwz     r11, 0(r3)           ; mpData
        //     cmplwi  cr6, r11, 0
        //     beq     cr6, <the whole body is skipped>
        // i.e. a bare "is this interface bound" test with no tripwire, which is exactly this
        // declaration and NOT IsEmpty(). ⚠️ THE TWO ARE NOT INTERCHANGEABLE HERE: IsEmpty()
        // also consults the five queues, so substituting it would additionally skip the
        // console's two scorer asserts on a bound-but-quiet frame. Spelled as its own method
        // so ProcessContacts reproduces the console test exactly (mpData is private).
        bool IsValid() const
        {
            return mpData != 0;
        }

        // ⭐ NEW 2026-08-29 (showtime score wave). DWARF BrnContactSpyInterface.h:92
        //     `const ContactSpyData::TrafficContactQueue * GetTrafficContacts() const;`
        // OUT-OF-LINE on console at X360 0x82355B90 -- and unlike GetPropContacts it really is
        // emitted: the body is the "mpData != NULL" FireAssert baking THIS header's line 187
        // (0xBB), then `mpData + 0x70A0` == ContactSpyData::mTrafficContactQueue. Its one
        // caller is GameStateModule::ProcessContacts @0x8236BD08, which is the only route to
        // the traffic contacts (mTrafficContactQueue is private) and therefore the only
        // producer CrashModeScoring::DealWithHitTrafficCar can ever have.
        // Kept header-inline here for the same reason GetPropContacts is: the pass-through has
        // no state and the assert is CGS_ASSERT-stamped.
        const ContactSpyData::TrafficContactQueue* GetTrafficContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 187);
            return mpData->GetTrafficContacts();
        }

        // ⭐ NEW 2026-08-29 (showtime end wave). DWARF BrnContactSpyInterface.h:30
        //     `const ContactSpyData::RaceCarContactQueue * GetRaceCarContacts() const;`
        // INLINED by the console at its one consumer, RaceCarEntityModule::
        // UpdateCrashingPlayerContacts @0x822E86B8..0x822E86E4:
        //     lwz   r11, 0(r31)             ; mpData
        //     cmplwi/bne                    ; the null test
        //     FireAssert("mpData != NULL", "..\..\..\GameSource\Physics/ContactSpies/…", 0xB3)
        //     lwz   r29, 0(r31)             ; re-read mpData -- and NO further offset,
        //                                   ; because mRaceCarContactQueue is at +0x00000
        // -- the same shape as GetPropContacts below, minus the addend. Kept header-inline for
        // the same reason: the pass-through has no state and the assert is CGS_ASSERT-stamped.
        // 0xB3 == 179 is this header's own line in the console tree.
        const ContactSpyData::RaceCarContactQueue* GetRaceCarContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 179);
            return mpData->GetRaceCarContacts();
        }

        // X360 0x82355BF0 (DWARF BrnContactSpyInterface.h:110): asserts mpData != NULL then
        // returns &mpData->mRaceCarContactRunList (console byte offset 0x198D0 into
        // ContactSpyData). RETYPED with the promotion (was `const void*` over the u32 slot).
        const ContactSpyData::RaceCarContactRunList* GetRaceCarContactRunList() const;

        // ⭐ NEW 2026-08-18 (wave Q round 2). DWARF BrnContactSpyInterface.h:42
        //     `const ContactSpyData::PropContactQueue * GetPropContacts() const;`
        // INLINE (attested): the X360 emits no out-of-line symbol; it folds the accessor into
        // BrnWorld::PropEntityModule::ProcessContacts @0x822FA970..0x822FA9A8 --
        //     lwz     r11, 0(r31)          ; mpData
        //     cmplwi  r11, 0 ; bne         ; the guard
        //     FireAssert("mpData != NULL", "..\..\..\GameSource\Physics/ContactSpies/…", 0xD3)
        //     lwz     r11, 0(r31)          ; re-read mpData
        //     addis   r3, r11, 1 ; addi r3, r3, 0x67E0     ; mpData + 0x167E0
        // -- i.e. the assert this header's own line 211 bakes (0xD3 == 211), then the
        // pass-through to ContactSpyData::GetPropContacts(), whose +0x167E0 IS
        // ContactSpyData::mPropContactQueue in that class's member table. Unblocks
        // ProcessContacts, the only consumer: mpData is private and the interface previously
        // exposed only GetRaceCarContactRunList(), so there was no route to the prop contacts
        // at all.
        const ContactSpyData::PropContactQueue* GetPropContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 211);
            return mpData->GetPropContacts();
        }

        // ⭐⭐ NEW 2026-09-06 (contact-spy wave). The two accessors
        // BrnEffects::EffectsModule::ProcessCarContactQueues @0x8229B7F8 calls, and the reason it
        // could not be written: they did not exist at either level, so the effects side had no
        // route to two of the three car-contact queues it drains (both queue members are private).
        //
        // Unlike GetRaceCarContacts/GetPropContacts these two ARE emitted out-of-line, and each
        // body is the "mpData != NULL" FireAssert baking THIS header's own line number, then the
        // pass-through:
        //     @0x82277958  FireAssert(..., 0xC3 == 195) ; return mpData + 0x106C0
        //     @0x822779B8  FireAssert(..., 0xCB == 203) ; return mpData + 0x151E0
        // -- and 0x106C0 / 0x151E0 are exactly ContactSpyData::mPhysicalCarPartContactQueue and
        // ::mHingedPartContactQueue. ProcessCarContactQueues calls them in that order and hands
        // the results to ProcessCarDetatchedPartContacts and ProcessHingedPartContacts.
        // Kept header-inline for the same reason as the siblings: the pass-through has no state
        // and the assert is CGS_ASSERT-stamped.
        //
        // ⚠️ FOR WHOEVER WIRES THE EFFECTS SIDE: as of this wave both queues have a live producer,
        // but they did NOT start out equal. mPhysicalCarPartContactQueue has been filled all along
        // by PhysicsModule::StoreContact's owner-6/7 and owner-9/10 arms; mHingedPartContactQueue
        // had NO producer anywhere in this build -- PhysicalBodyPart::AddContactSpy, its only one
        // in the whole image, was a log-once stub until it was bodied this wave.
        const ContactSpyData::PhysicalCarPartContactQueue* GetPhysicalCarPartContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 195);
            return mpData->GetPhysicalCarPartContacts();
        }

        const ContactSpyData::HingedCarPartContactQueue* GetHingedPartContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 203);
            return mpData->GetHingedPartContacts();
        }

        // ⭐ NEW 2026-09-24 (FX-TAILS-B). DWARF BrnContactSpyInterface.h:104
        //     `const ContactSpyData::DiscardedContactQueue * GetDiscardedContacts() const;`
        // INLINED by the console at its one consumer, BrnSound CollisionStateManager::UpdateResolver
        // @0x826F93C4..0x826F9404 (the discarded-contact leg):
        //     lwz   r11, 0(r17)             ; mpData
        //     cmplwi/bne                    ; the null test
        //     FireAssert("mpData != NULL", "..\..\..\GameSource\Physics/ContactSpies/…", 0xDB)
        //     lwz   r11, 0(r17)             ; re-read mpData
        //     addis r4, r11, 2 ; addi r4, r4, -0x6C40      ; mpData + 0x193C0
        // -- the assert this header's own line 219 bakes (0xDB == 219), then the pass-through to
        // ContactSpyData::GetDiscardedContacts(), whose +0x193C0 is mDiscardedContactQueue. Kept
        // header-inline for the same reason as the siblings: no state, CGS_ASSERT-stamped.
        // ⚠️ The queue it returns is EMPTY on every frame, on the console too: nothing in the ARTIST
        // image appends to its source, VehicleManager::mDiscardedContacts (see UpdateResolver).
        const ContactSpyData::DiscardedContactQueue* GetDiscardedContacts() const
        {
            CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 219);
            return mpData->GetDiscardedContacts();
        }

    private:
        // DWARF BrnContactSpyInterface.h:130. The single published-aggregate pointer
        // (the console's 32-bit slot; widens to 8 on this host -- see the banner).
        ContactSpyData* mpData;
    };
}
}

#undef CGS_ARTIST_FILE_BRNCONTACTSPYINTERFACE_H


namespace BrnPhysics { namespace ContactSpy {
    // BrnPhysics::ContactSpy::ContactSpyInterface::GetRaceCarContactRunList @ 0x82355BF0
    //   Asserts mpData != NULL, then returns &mpData->mRaceCarContactRunList at byte offset
    //   0x198D0 (104656) into ContactSpyData
    //   (asm: addis r3,r11,2 ; addi r3,r3,-0x6730  ==>  mpData + 0x20000 - 0x6730 = mpData + 0x198D0).
    //   Identity PROVEN by computing ContactSpyData's DWARF member layout (queues then run lists,
    //   batch-attested strides) -- mRaceCarContactRunList lands at exactly 0x198D0.
    //   RETYPED 2026-08-06 (bridge de-facade wave): ContactSpyData is now in-tree, so the raw
    //   `muField0 + 0x198D0` byte math (which TRUNCATED the pointer through a u32 on this host)
    //   becomes the named-member access the console inlined.
    inline const ContactSpyData::RaceCarContactRunList* ContactSpyInterface::GetRaceCarContactRunList() const
    {
        CGS_ASSERT_AT(mpData != 0, "mpData != NULL", BRN_CONTACTSPYINTERFACE_H_ASSERT_FILE, 234);   // h:234
        return mpData->GetRaceCarContactRunList();
    }
}}
