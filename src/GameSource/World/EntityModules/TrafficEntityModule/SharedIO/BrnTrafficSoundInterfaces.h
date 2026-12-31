#pragma once

// =============================================================================
// BrnTrafficSoundInterfaces.h  (NEW OWNING HEADER -- partial)
//
// DWARF home (references/DecFIGS/dwarfdump/GameSource/World/EntityModules/
// TrafficEntityModule/SharedIO/BrnTrafficSoundInterfaces.h) of the traffic->sound
// shared-IO types. This slice owns the output interface the traffic module fills
// for the sound system, plus its element record:
//
//   BrnTraffic::BrnTrafficIO::TrafficSoundEntity            (struct @ :46)
//   BrnTraffic::BrnTrafficIO::TrafficSoundOutputInterface   (struct @ :111)
//       -> AddTrafficEntity     @ 0x827107A8   (this slice)
//       -> GetTrafficEntityCount@ 0x82681E70   (this slice)
//   (Construct/Clear/GetTrafficEntity/GetTrafficEntityIndex are attested in the
//    DWARF but bodied by their own TUs; declared here so the home is faithful.)
//
// The X360 bakes this header path into GetTrafficEntityCount's assert string
// ("...SharedIO/BrnTrafficSoundInterfaces.h", line 232), fixing the home.
//
// LAYOUT (DWARF-authoritative, member order + offsets pinned by the AddTrafficEntity
// asm @ 0x827107A8):
//   TrafficSoundEntity (sizeof == 80 / 0x50; the asm element stride is 80):
//     Matrix44Affine mLocalTransform   :90  +0x00 (64B, 4 SIMD lanes -- 4x stvx128)
//     EntityId       mEntityId         :91  +0x40 (stw)
//     f32            mfSpeed           :92  +0x44 (stfs)
//     u16            mu16EntityIndex   :93  +0x48 (sth)
//     u8             muVehicleClass    :94  +0x4A (stb)
//     bool           mbIsEngineOn      :95  +0x4B (stb)
//     bool           mbIsHooting       :96  +0x4C (stb)
//     bool           mbIsCrashed       :97  +0x4D (stb)
//     bool           mbIsPhysical      :98  +0x4E (stb)
//     u8             muAlarmType       :99  +0x4F (stb)
//
//   TrafficSoundOutputInterface (the asm reads the count at +0 and the element array
//   at +0x10; the 16-byte gap is the natural alignment pad the 16-aligned element
//   buffer forces after the u16 count):
//     u16                mu16EntityCount     :138  +0x00
//     TrafficSoundEntity maActiveEntityList[32] :139  +0x10
// =============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"                              // Matrix44Affine, EntityId
#include "GameShared/GameClasses/Core/CgsAssert.h"       // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#define CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\SharedIO/BrnTrafficSoundInterfaces.h"   // ARTIST 0x820AB468

namespace BrnTraffic
{
namespace BrnTrafficIO
{
    // BrnTrafficSoundInterfaces.h:46 -- one traffic vehicle handed to the sound system.
    struct CGS_ALIGN(16) TrafficSoundEntity
    {
        // BrnTrafficSoundInterfaces.h:49 -- alarm flavour for this vehicle.
        enum AlarmType
        {
            E_ALARM_NONE    = 0,
            E_ALARM_CLASSIC = 1,
            E_ALARM_HORN    = 2,
        };

        TrafficSoundEntity() {}   // DWARF default constructor

        // :69. ARTIST keeps no copy; ProcessNearbyTrafficSceneQueryResults expands it (0x82727420..0x82727484).
        TrafficSoundEntity(const Matrix44Affine& lTransform, CgsSceneManager::EntityId lEntityId, f32 lfSpeed, u8 luVehicleClass,
                           u16 lu16EntityIndex, bool lbIsEngineOn, bool lbIsHooting, bool lbIsCrashed, bool lbIsPhysical, AlarmType leAlarmType)
        {
            mLocalTransform = lTransform;
            mEntityId       = lEntityId;
            mfSpeed         = lfSpeed;
            mu16EntityIndex = lu16EntityIndex;
            muVehicleClass  = luVehicleClass;
            mbIsEngineOn    = lbIsEngineOn;
            mbIsHooting     = lbIsHooting;
            mbIsCrashed     = lbIsCrashed;
            mbIsPhysical    = lbIsPhysical;
            muAlarmType     = static_cast<u8>(leAlarmType);
        }

        Matrix44Affine mLocalTransform;  // :90  +0x00
        CgsSceneManager::EntityId       mEntityId;        // :91  +0x40
        f32            mfSpeed;          // :92  +0x44
        u16            mu16EntityIndex;  // :93  +0x48
        u8             muVehicleClass;   // :94  +0x4A
        bool           mbIsEngineOn;     // :95  +0x4B
        bool           mbIsHooting;      // :96  +0x4C
        bool           mbIsCrashed;      // :97  +0x4D
        bool           mbIsPhysical;     // :98  +0x4E
        u8             muAlarmType;      // :99  +0x4F  (TrafficSoundEntity::AlarmType, 1-byte)

        // BrnTrafficSoundInterfaces.h:87 -- header-inline: ARTIST's TrafficHorn::ProcessUpdate
        // 0x826F04A0 reads the 0x4F byte in place (lbz 0x4f; cmplwi 1 / 2), no call and no copy.
        AlarmType GetAlarmType() const { return static_cast<AlarmType>( muAlarmType ); }

    };

    // BrnTrafficSoundInterfaces.h:111 -- the per-frame traffic->sound output buffer.
    struct TrafficSoundOutputInterface
    {
        // BrnTrafficSoundInterfaces.h:113
        static const u32 KU_MAX_ENTITIES = 32;

        // BrnTrafficSoundInterfaces.h:117; inlined by BrnWorldIO::UpdateOutputBuffer::Construct (ARTIST 0x827CA29C).
        void Construct() { mu16EntityCount = 0; }
        // BrnTrafficSoundInterfaces.h:121 / :125 / :128 / :131 -- attested in the
        // DWARF; bodied by their own TUs. Declared-only so the home is faithful.
        void Clear();
        // Header-inline (assert :217; ARTIST TrafficStateManager::UpdateParams 0x8270303C..0x8270306C).
        const TrafficSoundEntity& GetTrafficEntity(u16 lu16Index) const
        {
            CGS_ASSERT_AT(lu16Index < mu16EntityCount, "lu16Index < mu16EntityCount", CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE, 217);
            return maActiveEntityList[lu16Index];
        }
        const TrafficSoundEntity* GetTrafficEntityIndex(u16 lu16Index) const;

        // BrnTrafficSoundInterfaces.h:125 -- AddTrafficEntity @ 0x827107A8 (this slice).
        // asm: if ((mu16EntityCount + 1) < KU_MAX_ENTITIES) {
        //          maActiveEntityList[mu16EntityCount] = lrEntity;   (80-byte memberwise copy)
        //          ++mu16EntityCount;
        //      }
        void AddTrafficEntity(const TrafficSoundEntity& lrEntity);

        // BrnTrafficSoundInterfaces.h:134 -- header-inline: ARTIST keeps one out-of-line copy (0x82681E70) and expands the
        // rest in place (TrafficStateManager::SortEntitiesDistanceFromPosition 0x82702410..0x82702434).
        u16 GetTrafficEntityCount() const
        {
            CGS_ASSERT_AT(mu16EntityCount < KU_MAX_ENTITIES, "mu16EntityCount < KU_MAX_ENTITIES", CGS_ARTIST_BRNTRAFFICSOUNDINTERFACES_H_FILE, 232);
            return mu16EntityCount;
        }

        // X360 0x823A7F18 -- copy-assignment. Copies mu16EntityCount then whole-copies all
        // KU_MAX_ENTITIES TrafficSoundEntity records. Callers: BrnSound / BrnWorldIO output-buffer setters.
        TrafficSoundOutputInterface& operator=(const TrafficSoundOutputInterface& lrSource);

        u16                mu16EntityCount;                       // :138  +0x00
        TrafficSoundEntity maActiveEntityList[KU_MAX_ENTITIES];   // :139  +0x10
    };
}
}

namespace BrnTraffic
{
namespace BrnTrafficIO
{

// X360 @ 0x827107A8. Append-one-entity into the fixed 32-slot list IF there is room
// for one more (the guard tests count+1 < KU_MAX_ENTITIES, i.e. count < 31). The store
// is an 80-byte memberwise copy of the TrafficSoundEntity into maActiveEntityList[count]
// (4x stvx128 for the 64-byte transform + the trailing scalar/u8 fields), then count++.
// The element address it writes is base + count*80 + 0x10, which is &maActiveEntityList[count].
inline void TrafficSoundOutputInterface::AddTrafficEntity(const TrafficSoundEntity& lrEntity)
{
    // ARTIST compares the untruncated count + 1 (addi, no clrlwi) and stores the new count
    // before the copy into the old slot (sth 0x827107BC): a post-increment index.
    if (mu16EntityCount + 1 < KU_MAX_ENTITIES)
    {
        maActiveEntityList[mu16EntityCount++] = lrEntity;
    }
}

// X360 @ 0x82681EC8. Scan of the live entries for the one of this traffic entity; null when none has the index. Header-inline: ARTIST
// has it among the sound unit's functions, and CollisionStateManager::FindEntity 0x826A0398 shows that its unit knew the body.
inline const TrafficSoundEntity* TrafficSoundOutputInterface::GetTrafficEntityIndex(u16 lu16Index) const
{
    for (u16 luIndex = 0; luIndex < mu16EntityCount; ++luIndex)
    {
        if (maActiveEntityList[luIndex].mu16EntityIndex == lu16Index)
        {
            return &maActiveEntityList[luIndex];
        }
    }
    return 0;
}

} // namespace BrnTrafficIO
} // namespace BrnTraffic
