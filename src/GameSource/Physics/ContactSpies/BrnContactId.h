#pragma once

// BrnPhysics::ContactId -- a 32-bit packed contact identity (queue id in the high byte, an
// 8-bit user-data field, and a 16-bit event index), homed at its mirrored DWARF path
// (references/DecFIGS/dwarfdump/GameSource/Physics/ContactSpies/BrnContactId.h, struct @ :66).
//
// StoredImpulseContact (BrnDeformationSensor.h) embeds a ContactId BY VALUE (mContactId), so the
// car-car-impulse group needs the real one-word layout here rather than an opaque blob. The bit
// layout and the queue-type enum are DWARF-authoritative; the pack/unpack method bodies belong to
// the ContactId TU and are declared-only. GROW with the full method set as that TU lands.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (GetQueueId's own :171 tripwire)

// The path ARTIST's GetQueueId assert bakes (string 0x8208C6B8, loaded by the inlined copy in
// PotentialContactInterface::GetEvent(ContactId) 0x825A06A0).
#ifndef CGS_ARTIST_BRNCONTACTID_H_FILE
#define CGS_ARTIST_BRNCONTACTID_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\ContactSpies/BrnContactId.h"
#endif

namespace BrnPhysics
{
namespace PhysicsModuleIO
{
    // DWARF BrnContactId.h:37. The custom contact-queue categories a ContactId tags.
    enum ECustomQueueTypes
    {
        E_QUEUE_TYPE_EXTERNAL_FROM_SCENE_CONTACTS = 0,
        E_QUEUE_TYPE_HINGED_BODYPART_WITH_WORLD   = 1,
        E_QUEUE_TYPE_HINGED_BODYPART_WITH_CAR     = 2,
        E_QUEUE_TYPE_DETACHED_BODYPART_WITH_CAR   = 3,
        E_QUEUE_TYPE_DETACHED_WHEEL_WITH_CAR      = 4,
        E_QUEUE_TYPE_RACECAR_WITH_WORLD           = 5,
        E_QUEUE_TYPE_RACECAR_WITH_WORLD_VALIDATED = 6,
        E_QUEUE_TYPE_RACECAR_WITH_RACECAR         = 7,
        E_QUEUE_TYPE_RACECAR_WITH_TRAFFIC         = 8,
        E_QUEUE_TYPE_TRAFFIC_WITH_WORLD           = 9,
        E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_WORLD    = 10,
        E_QUEUE_TYPE_SIMPLE_TRAFFIC_WITH_CAR      = 11,
        E_QUEUE_TYPE_TRAFFIC_ARTICULATED_JOINTS   = 12,
        E_QUEUE_TYPE_TRAFFIC_WITH_TRAFFIC         = 13,
        E_NUM_CUSTOM_QUEUE_TYPES                  = 14
    };
}

    struct ContactId
    {
        // DWARF BrnContactId.h:104-106. The bit fields packed into the single id word:
        //   bits 24..31 (0xFF000000) -- queue id (ECustomQueueTypes)
        //   bits 16..23 (0x00FF0000) -- user data
        //   bits  0..15 (0x0000FFFF) -- event index
        static const u32 KU_QUEUE_ID_MASK    = 0xFF000000u;
        static const u32 KU_USER_DATA_MASK   = 0x00FF0000u;
        static const u32 KU_EVENT_INDEX_MASK = 0x0000FFFFu;

        // DWARF :98-100. Constructed empty or from a raw packed word; the rest of the pack/unpack
        // surface is owned by the ContactId TU (declared-only). The empty one is the invalid id: DWARF
        // declares `const ContactId K_INVALID_CONTACT_ID;` (h:111) with no initialiser, and ARTIST's
        // StoredImpulseContact default construction in DeformableObject::UpdateContacts stores -1 into
        // mContactId (0x82647CCC `stw -1, 0xBC(r1)`).
        ContactId() : muId(0xFFFFFFFFu) {}
        explicit ContactId(u32 luId) : muId(luId) {}

        // DWARF :73 / :77 / :81 / :85, header-inline: Set checks the index (:122) and fills the three fields through the setters (locals :137,
        // :138, :148, :159). VehicleManager::BridgeSimpleTrafficWithCarContactsToSimulation 0x825C85B8..0x825C8604.
        void Set(PhysicsModuleIO::ECustomQueueTypes leContactQueue, s32 liEventIndex, u8 lu8UserData)
        {
            CGS_ASSERT_AT(liEventIndex >= 0 && liEventIndex < 65535, "liEventIndex >= 0 && liEventIndex < 65535",
                          CGS_ARTIST_BRNCONTACTID_H_FILE, 122);
            SetQueueId(leContactQueue);
            SetEventIndex(static_cast<u16>(liEventIndex));
            SetUserData(lu8UserData);
        }
        void SetQueueId(PhysicsModuleIO::ECustomQueueTypes leContactQueue)
        {
            u8 lu8QueueId = static_cast<u8>(leContactQueue);
            u32 luQueueIdShifted = static_cast<u32>(lu8QueueId) << 24;
            muId = (muId & ~KU_QUEUE_ID_MASK) | luQueueIdShifted;
        }
        void SetEventIndex(u16 lu16EventIndex)
        {
            u32 luEventIndex = lu16EventIndex;
            muId = (muId & ~KU_EVENT_INDEX_MASK) | luEventIndex;
        }
        void SetUserData(u8 lu8UserData)
        {
            u32 luUserDataShifted = static_cast<u32>(lu8UserData) << 16;
            muId = (muId & ~KU_USER_DATA_MASK) | luUserDataShifted;
        }

        // GetQueueId / GetEventIndex: INLINE, newly attested 2026-08-06 by
        // PhysicsModuleIO::PotentialContactInterface::GetEvent(ContactId) @0x825A06A0, which
        // inlines both (srwi r,24 for the queue id, clrlwi 16 for the event index) and carries
        // GetQueueId's own bounds tripwire verbatim -- FireAssert cites THIS header, line 171
        // ("luQueueId < static_cast<uint32_t>( PhysicsModuleIO::E_NUM_CUSTOM_QUEUE_TYPES )"),
        // proving the bodies were header-inline on the console (no out-of-line emission exists).
        // Fire-and-continue, exactly as the caller's asm does.
        PhysicsModuleIO::ECustomQueueTypes GetQueueId() const
        {
            const u32 luQueueId = muId >> 24;
            CGS_ASSERT_AT(luQueueId < static_cast<u32>(PhysicsModuleIO::E_NUM_CUSTOM_QUEUE_TYPES),
                          "luQueueId < static_cast<uint32_t>( PhysicsModuleIO::E_NUM_CUSTOM_QUEUE_TYPES )",
                          CGS_ARTIST_BRNCONTACTID_H_FILE, 171);
            return static_cast<PhysicsModuleIO::ECustomQueueTypes>(luQueueId);
        }
        u16 GetEventIndex() const { u32 luEventIndex = muId & KU_EVENT_INDEX_MASK; return static_cast<u16>(luEventIndex); }
        u8  GetUserData()   const;

        // DWARF :100. Implicit conversion to the raw packed word.
        operator u32() const { return muId; }

    private:
        // DWARF BrnContactId.h:108. The single packed id word.
        u32 muId;
    };
}
