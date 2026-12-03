#pragma once

// Canonical home for BrnPhysics::ContactSpy::ContactSpyQueue<T, N>
// (DWARF home GameSource/Physics/ContactSpies/BrnContactSpyQueue.h:57).
//
// A fixed-capacity contact queue: it IS a CgsModule::EventQueue<T, N> (inline
// maEvents[N] buffer at +0x10) plus one trailing per-queue entity-type tag
// meEntityType (DWARF BrnContactSpyQueue.h:124). Instantiated by ContactSpyData for
//   RaceCarContact,300 / TrafficContact,400 / PhysicalCarPartContact,150 /
//   HingedPartContact,50 / PropContact,100.
//
// Layout (X360-attested via the three DebugGetEntityTypeName getters, and
// cross-validated: ContactSpyData member math places mRaceCarContactRunList at
// exactly 0x198D0, the offset used by ContactSpyInterface::GetRaceCarContactRunList):
//   base EventQueue<T,N>:  mpEvents@0, miMaxLength@4, miLength@8, maEvents[N]@0x10
//   meEntityType @ 0x10 + N*sizeof(T):
//     PhysicalCarPartContact,150 -> 0x10 + 150*128 = 0x4B10 (19216)  [fn @0x8259E428]
//     RaceCarContact,300         -> 0x10 + 300*96  = 0x7090 (28816)  [fn @0x8259E1F0]
//     TrafficContact,400         -> 0x10 + 400*96  = 0x9610 (38416)  [fn @0x8259E308]
//
// The generic DebugGetEntityTypeName() and GetNumUniqueEntities() bodies live
// inline here; each in-scope instantiation is emitted as an explicit
// instantiation line in BrnContactSpyQueue.cpp (mirrors the committed
// EventQueue_*/BaseEventQueue_*/ContactSpyRunList_* pattern in this directory).
//
// DWARF method shapes (BrnContactSpyQueue.h): GetBaseContact(int) const/non-const
// (:155/:142), GetLength() const (:167), DebugGetEntityTypeName() non-const (:105),
// GetNumUniqueEntities() PRIVATE (:176). Construct/SortCompareContacts/
// SortAndCreateRunList/AppendSafe are separate ledger TUs (declared-only elsewhere).

#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Module/CgsEventQueue.h"
#include "GameSource/Physics/ContactSpies/BrnContactSpyEvents.h"

// EEntityTypeID's canonical home is GameSource/World/BrnEntityTypes.h (namespace BrnWorld).
// It is now reconstructed in-tree (DWARF-verbatim), so the former opaque-enum forward
// declaration is replaced by the real include -- Construct() below needs the enumerators'
// type to be complete-ish at its call sites and ContactSpyData::Construct needs the values.
#include "GameSource/World/BrnEntityTypes.h"

namespace BrnPhysics
{
    namespace ContactSpy
    {
        // Fixed-capacity per-entity contact run list (defined in BrnContactSpyRunList.h).
        // Forward-declared here so ContactSpyQueue can declare SortAndCreateRunList<OutMaxLength>
        // taking a ContactSpyRunList<OutMaxLength>* WITHOUT pulling the run-list tree into every
        // consumer of this queue header (the body + explicit instantiations live in the
        // ContactSpyQueue_*_SortAndCreateRunList_* ledger TUs, which include the full definition).
        template <s32 MaxLength>
        class ContactSpyRunList;

        // DWARF: BrnContactSpyQueue.h:57.
        template <typename T, s32 N>
        class ContactSpyQueue : public CgsModule::EventQueue<T, N>
        {
        public:
            // ContactSpyQueue<T,N>::Construct(BrnWorld::EEntityTypeID) -- DWARF
            // BrnContactSpyQueue.h (signature is DWARF-authoritative: the tag is an ARGUMENT,
            // not a separate setter). Chains the base fixed-capacity queue construction, then
            // stamps the per-queue entity-type tag.
            //
            // The X360 has NO out-of-line symbol for this function (the index has only the
            // SortAndCreateRunList/ImportContactSpies instantiations): every call site inlines
            // it, leaving a `bl CgsModule::EventQueue<T,N>::Construct` followed by an immediate
            // `stw <tag>` at the meEntityType offset. ContactSpyData::Construct @0x825AE010 is
            // exactly that pattern ten times over, and each of its store offsets equals
            // 0x10 + N*sizeof(T) for the queue being constructed -- i.e. meEntityType. Defining
            // this inline here reproduces that code shape exactly.
            void Construct(BrnWorld::EEntityTypeID leEntityType)
            {
                CgsModule::EventQueue<T, N>::Construct();
                meEntityType = leEntityType;
            }

            // Checked element accessor into the inline maEvents buffer, reinterpreted
            // as the contact's BaseContact sub-object (BrnContactSpyQueue.h:142/155).
            // &GetEvent(i) == &maEvents[i]; the base GetEvent carries the bounds asserts
            // (X360 inlines the index bound check into GetNumUniqueEntities).
            BaseContact* GetBaseContact(int liIndex)
            {
                return static_cast<BaseContact*>(&this->GetEvent(liIndex));
            }
            const BaseContact* GetBaseContact(int liIndex) const
            {
                return static_cast<const BaseContact*>(&this->GetEvent(liIndex));
            }

            // Forwards to the base live count (CgsBaseEventQueue::miLength @+8).
            // Distinct per-specialisation symbol at BrnContactSpyQueue.h:167.
            s32 GetLength() const
            {
                return CgsModule::EventQueue<T, N>::GetLength();
            }

            // ContactSpyQueue<T,N>::DebugGetEntityTypeName @ (per-instantiation).
            // Maps the queue's meEntityType tag to a human-readable string. The X360
            // switch tests the raw value as unsigned (cmplwi; cases 4,5 and >7 fall to
            // default). Rodata strings reproduced verbatim; assert message
            // "Invalid entity type" (X360 rodata).
            const char* DebugGetEntityTypeName()
            {
                switch (static_cast<int>(meEntityType))
                {
                    case 0: return "world";
                    case 1: return "race car";
                    case 2: return "traffic vehicle";
                    case 3: return "prop";
                    case 6: return "race car deformable part";
                    case 7: return "traffic deformable part";
                    default:
                        CGS_FAIL("Invalid entity type");
                        return 0;
                }
            }

            // ContactSpyQueue<T,N>::SortAndCreateRunList<OutMaxLength>  (per-instantiation; its own
            // ledger TU). Sorts the live contacts by colliding entity id, then walks them collapsing
            // each consecutive same-entity run into one ContactSpyRunData (accumulated friction stress
            // + per-run averaged normal stress / contact point) appended to lpOutRunList. Member
            // FUNCTION template: the OutMaxLength arg names the run list's compile-time capacity
            // (PhysicalCarPart -> ContactSpyRunList<50>). Body + explicit instantiations live in the
            // ContactSpyQueue_*_SortAndCreateRunList_* .cpp TUs.
            template <s32 OutMaxLength>
            void SortAndCreateRunList(ContactSpyRunList<OutMaxLength>* lpOutRunList);

        private:
            // ContactSpyQueue<T,N>::GetNumUniqueEntities @ (per-instantiation). PRIVATE
            // (DWARF BrnContactSpyQueue.h:176). Counts distinct runs of consecutive
            // contacts by mEntityIdA (the first 32-bit field of BaseContact). Returns 0
            // for an empty queue, else 1 + (number of times the entity id changes as the
            // contacts are scanned in order). The X360 body reads
            // GetBaseContact(0)->mEntityIdA, then walks indices 1..GetLength()-1 comparing
            // each against the running previous id (element stride sizeof(T)).
            int32_t GetNumUniqueEntities()
            {
                if (GetLength() == 0)
                {
                    return 0;
                }

                int32_t liUniqueCount = 1;
                u32 luPrevEntityId = static_cast<u32>(GetBaseContact(0)->mEntityIdA);

                for (int32_t liIndex = 1; liIndex < GetLength(); ++liIndex)
                {
                    u32 luEntityId = static_cast<u32>(GetBaseContact(liIndex)->mEntityIdA);
                    if (luEntityId != luPrevEntityId)
                    {
                        ++liUniqueCount;
                        luPrevEntityId = luEntityId;
                    }
                }

                return liUniqueCount;
            }

            // Entity-type tag, laid out AFTER the inherited inline maEvents[N] buffer
            // (DWARF BrnContactSpyQueue.h:124).
            BrnWorld::EEntityTypeID meEntityType;
        };
    }
}
