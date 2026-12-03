#pragma once

#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "SharedClasses/World/BrnCollisionTag.h"   // BrnWorld::CollisionTag
#include "GameSource/World/BrnEntityTypes.h"       // BrnWorld::E_ENTITYTYPE_WORLD

// The scene-manager potential-contact record consumed by BaseContact::Construct
// (its canonical home is GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h).
// Forward-declared here so the header does not pull in the SceneManager IO tree; the
// factory .cpp includes the full definition.
namespace CgsSceneManager { namespace SceneManagerIO { class PotentialContact; } }
namespace CgsPhysics { namespace PhysicsSimulationIO { class OutContactSpy; } }

namespace BrnPhysics
{
    namespace ContactSpy
    {
        // Wheel/limb identifier used by the deformable hinged parts.
        // Recovered from BrnIKBodyPart.h (DecFIGS DWARF).
        enum EBodyParts : s32
        {
            E_BODY_PART_NONE = -1
        };

        // Base class of the CgsModule event hierarchy. The X360 layout carries no
        // data members of its own for these contact events; it exists so the
        // queues can treat every contact uniformly.
        struct Event
        {
        };

        // BrnContactSpyEvents.h: a single resolved contact between two entities.
        struct CGS_ALIGN(16) BaseContact : public Event
        {
            CgsSceneManager::EntityId     mEntityIdA;
            CgsSceneManager::EntityId     mEntityIdB;
            BrnWorld::CollisionTag mCollisionTagB;
            Vector3      mFrictionStress;
            Vector3      mNormalStress;
            Vector3      mNormal;
            Vector3      mPointOnA;
            Vector3      mPointOnB;

            // DWARF BrnContactSpyEvents.h:68, a void member (ARTIST 0x8259F6F8 leaves r3 as it
            // came in, so nothing is returned). Copies the spy's five stress/geometry rows and
            // takes the entity words and the tag from the scene-manager potential contact.
            void Construct(
                const CgsPhysics::PhysicsSimulationIO::OutContactSpy* lpInSpy,
                const CgsSceneManager::SceneManagerIO::PotentialContact* lpInPotentialContact);

            // DWARF :71, header-inline. ARTIST reloads the owner byte from mEntityIdB in memory
            // (0x8259F7B0 `lbz r11,4(r31)`), not from the register it was just stored from.
            bool IsContactWithWorld() const
            {
                return mEntityIdB.GetOwner() == BrnWorld::E_ENTITYTYPE_WORLD;
            }

            // DWARF :73, header-inline: the order std::sort puts the queue's contacts in (ARTIST's
            // std::_Sort<RaceCarContact*,int> 0x825AEA98 and its _Insertion_sort1 / _Unguarded_partition /
            // _Med3 instantiations compare `cmplw` of the first word, mEntityIdA, as an unsigned value).
            bool operator<(const BaseContact& lOther) const
            {
                return mEntityIdA < lOther.mEntityIdA;
            }
        };

        // A resolved contact involving a race car. Adds no members of its own over
        // BaseContact (DWARF BrnContactSpyEvents.h:101 `struct RaceCarContact : public
        // BaseContact {}`). The X360 BaseEventQueue<RaceCarContact>::AddEventSafe @ 0x825A3338
        // copies each element as exactly twelve 64-bit block moves (ctr = 12) at a 96-byte
        // (0x60) stride (`v4*3*32`, `slwi ..,5`), i.e. sizeof(RaceCarContact) == 96 -- identical
        // to BaseContact, so no extra storage; sizeof stays 96.
        class CGS_ALIGN(16) RaceCarContact : public BaseContact   // class key: ARTIST's decorated names (VRaceCarContact)
        {
        public:
        };

        class CGS_ALIGN(16) HingedPartContact : public BaseContact
        {
        public:
            EBodyParts meType;
        };

        class CGS_ALIGN(16) PhysicalCarPartContact : public BaseContact   // class key: ARTIST's decorated names (VPhysicalCarPartContact)
        {
        public:
            Vector3    mVelocity;
            EBodyParts meType;
            bool       mbIsHinged;
        };

        // A resolved contact involving a smashable prop (DWARF BrnContactSpyEvents.h:165).
        // The X360 BaseEventQueue<PropContact>::AddEventSafe @ 0x825A3570 copies each element
        // as exactly fourteen 64-bit block moves (ctr = 14) at a 112-byte (0x70) stride
        // (`v4*0x70`), i.e. sizeof(PropContact) == 112: BaseContact(96) + the four trailing
        // small fields below, alignas(16) => 112.
        class CGS_ALIGN(16) PropContact : public BaseContact   // class key: ARTIST's decorated names (VPropContact)
        {
        public:
            static const u16 KU_UNKNOWN_PROP_TYPE = 65535;   // BrnContactSpyEvents.h:167
            static const u8  KU_FLAG_SMASH_GATE   = 1;       // BrnContactSpyEvents.h:169
            static const u8  KU_FLAG_BILLBOARD    = 2;       // BrnContactSpyEvents.h:170

            u16 muType;        // @96
            u8  muState;       // @98
            u8  muFlags;       // @99
            u8  muBeganMoving; // @100
        };

        // A contact that was rejected before becoming a full BaseContact.
        class CGS_ALIGN(16) DiscardedContact   // class key: ARTIST's decorated names (VDiscardedContact)
        {
        public:
            CgsSceneManager::EntityId mEntityIdA;
            CgsSceneManager::EntityId mEntityIdB;
            f32      mfClosingVelocity;
            Vector3  mNormal;
            Vector3  mPointOnA;
            Vector3  mPointOnB;
        };

        // A resolved contact involving a traffic vehicle. The X360
        // BaseEventQueue<TrafficContact>::AddEventSafe @ 0x825A33F8 copies each element as
        // exactly twelve 64-bit block moves (ctr = 12, std loop) at a 96-byte (0x60) stride
        // (`v4*3*32`, `slwi ..,5`), i.e. sizeof(TrafficContact) == 96 -- identical to
        // BaseContact (EntityId@0 + EntityId@4 + CollisionTag@8, then five 16-byte Vector3s
        // @16/32/48/64/80, alignas(16) => 96). The contact carries the same resolved-contact
        // fields as BaseContact and adds no members of its own, so it is modelled as a
        // BaseContact specialisation (no extra storage; sizeof stays 96).
        class CGS_ALIGN(16) TrafficContact : public BaseContact   // class key: ARTIST's decorated names (VTrafficContact)
        {
        public:
        };
    }
}
