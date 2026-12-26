#ifndef BRN_SOUND_LOGIC_COLLISION_DATA_STRUCTURES_H
#define BRN_SOUND_LOGIC_COLLISION_DATA_STRUCTURES_H

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Sound/CgsSoundUtils.h"
#include "GameSource/AttribSys/Enums/eAction.h"
#include "GameSource/AttribSys/Enums/eImpactTime.h"
#include "GameSource/AttribSys/Enums/eOrientation.h"
#include "GameSource/Sound/Collision/BrnCollisionFrameInformation.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "SharedClasses/World/BrnCollisionTag.h"   // BrnWorld::CollisionTag

// The InputCollision constructors (DWARF BrnCollisionStateManager.h:405..466) take these by
// reference only; their bodies live in BrnCollisionStateManager.cpp, which includes the full types.
namespace BrnPhysics { namespace ContactSpy { struct BaseContact; class PropContact; class PhysicalCarPartContact; class DiscardedContact; } }
namespace BrnPhysics { namespace Deformation {
    enum EBodyParts ;
    struct BrokenJointNotificationEvent;
    struct DetachedPartNotificationEvent;
    struct GlassSmashOrCrackEvent;
} }
namespace BrnSound { namespace Module { namespace Io { struct RootInputBuffer; } } }

// =============================================================================
// BrnSound::Logic::Collision::ScrapeInfo
//   GameSource/Sound/Collision/BrnCollisionDataStructures.h (assert-cited home) +
//   GameSource/Sound/Collision/BrnCollisionDataStructures.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// ScrapeInfo is the per-scrape descriptor the collision sound logic keeps in a
// short history ring: it identifies a scrape by the pair of collision-object
// identifiers it runs between (maObjectId[0..1]) and carries the running scrape
// audio parameters (mfParam0x18, mfParam0x24). The owning state machine compares
// two ScrapeInfos for "same scrape" (operator==, order-insensitive on the object
// pair) and rolls the audio parameters forward (UpdateHistory).
//
// This TU bodies exactly TWO ledger functions (both assert-cited to
// BrnCollisionDataStructures.h):
//   operator==     @ 0x826821F0   (BrnCollisionDataStructures.h:111/112 assert sites)
//   UpdateHistory  @ 0x826822C8   (BrnCollisionDataStructures.h:146 assert site)
//
// LAYOUT (recovered store-for-store from the asm; offsets are this struct's field
// offsets, all reached BY NAME in the .cpp):
//   lwz/cmplw 0x10, 0x14   -> two u32 object identifiers (compared as the scrape
//                             "key"; order-insensitive: {a,b} == {b,a})
//   lfs/stfs  0x18         -> f32 scrape audio parameter (rolled by UpdateHistory)
//   lwz/cmpw  0x20         -> u32 scrape "kind"/material key (must match exactly)
//   lfs/stfs  0x24         -> f32 scrape audio parameter (rolled by UpdateHistory)
//   lbz       0x29         -> u8 mbValid (asserted set in operator==)
//
// FLAG (un-DWARF'd member names/types): no DecFIGS DWARF hint exists for
// BrnCollisionDataStructures.h, so the members are modelled as HONEST named fields
// at the asm-observed offsets/widths. Only the offsets, the store widths
// (lwz=u32, lfs=f32, lbz=u8) and the comparison/copy semantics are X360 facts; the
// field NAMES are descriptive. The gaps (0x00..0x0F, 0x1C, 0x28, 0x2A..) are other
// ScrapeInfo state NOT touched by these two functions and are modelled as honest
// reserved padding so the offsets land exactly.
// =============================================================================

namespace BrnSound
{
namespace Logic
{
namespace Collision
{

enum ESize
{
    E_SIZE_LARGE  = 0,
    E_SIZE_MEDIUM = 1,
    E_SIZE_SMALL  = 2,
};

// DWARF BrnSoundLogicSharedIO.h:54/55: the contact records the collision sound logic imports,
// and the logic input (BrnSoundLogicModuleIo.h:38 `typedef RootInputBuffer LogicInputBuffer`).
typedef BrnPhysics::ContactSpy::BaseContact     InputContactSpy;
typedef BrnPhysics::ContactSpy::PropContact     InputPropSpy;
typedef BrnSound::Module::Io::RootInputBuffer   LogicInputBuffer;

struct CameraInfo;               // BrnCollisionStateManager.h:120
struct GenericEntity;            // BrnCollisionStateManager.h:102
class  CollisionStateManager;    // BrnCollisionStateManager.h:563

// BrnCollisionStateManager.h:280. Per-scrape descriptor.
struct ScrapeInfo
{
    // ARTIST 0x826FFB90..BAC and 0x826FFBBC: the real default ctor clears
    // only validity. Unused values remain indeterminate until a producer sets them.
    ScrapeInfo() : mbValid(false) {}

    // DWARF BrnCollisionStateManager.h:299: the scrape a contact describes -- its entity pair and
    // B's collision tag, the orientation it struck at, when, and how hard; no relative velocity
    // yet, not crashing, valid. Inlined by every builder that makes one (e.g. the regular
    // InputCollision @0x826D3A60..0x826D3AD0); body in BrnCollisionStateManager.cpp.
    ScrapeInfo( InputContactSpy lSpy,
                AttribSys::Enums::eOrientation::eOrientation leOrientation,
                f32 lfTimeStamp, f32 lfIntensity );

    // BrnCollisionDataStructures.h:108 (assert-cited region). True iff the two
    // descriptors identify the same scrape: same kind (mu32Kind) and the same
    // unordered pair of object identifiers ({A,B} matches {A,B} or {B,A}). Asserts
    // both operands are valid (h:111/112). @ 0x826821F0.
    bool operator==( const ScrapeInfo& lInfo ) const;

    // BrnCollisionDataStructures.h:146 (assert site). Roll this descriptor's audio
    // parameters forward from a matching descriptor; asserts *this == lInfo first.
    // @ 0x826822C8.
    void UpdateHistory( const ScrapeInfo& lInfo );

    Vector3 mRelativeVelocity;                                      // +0x00
    CgsSceneManager::EntityId mEntityIdA;                                           // +0x10
    CgsSceneManager::EntityId mEntityIdB;                                           // +0x14
    f32 mfTimeStamp;                                                // +0x18
    BrnWorld::CollisionTag mCollisionTagB;                                   // +0x1C
    AttribSys::Enums::eOrientation::eOrientation meOrientation;    // +0x20
    f32 mfIntensity;                                                // +0x24
    bool mbCrashing;                                                // +0x28
    bool mbValid;                                                   // +0x29
};

// BrnCollisionStateManager.h:376. Normalized collision presented to the resolver.
struct InputCollision
{
    enum EPipeline
    {
        E_REGULAR = 0,
        E_PROP = 1,
        E_MAX_PIPELINES = 2,
    };

    // ARTIST 0x826FFBBC..BFF8: only the ScrapeInfo validity byte is cleared;
    // the vector/entity constructors are genuine no-ops. The old audition path
    // intentionally retains its original partially initialized input records.
    InputCollision() {}

    // DWARF BrnCollisionStateManager.h:405 -- a race-car or traffic contact (the regular
    // pipeline): ARTIST sub_826D3850, reached from ImportContactSpies<RaceCarContact>
    // 0x826DD090 and <TrafficContact> 0x826DD128. Body in BrnCollisionStateManager.cpp.
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const InputContactSpy& lSpy, const LogicInputBuffer& lInput,
                   f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:414 -- a prop contact (the prop pipeline): ARTIST
    // sub_826E8B20, reached from ImportContactSpies<PropContact> 0x826EB490.
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const InputPropSpy& lSpy, const LogicInputBuffer& lInput,
                   f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:424 -- a discarded contact (the regular pipeline): ARTIST
    // sub_826BDAE8, reached from ImportContactSpies<EventQueue<DiscardedContact,20>> 0x826DD1C0 on
    // ContactSpyData's discarded queue (which nothing fills on the console -- see UpdateResolver).
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const BrnPhysics::ContactSpy::DiscardedContact& lSpy,
                   const LogicInputBuffer& lInput, f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:433 -- a contact of a physical car part (a detached body
    // part or wheel): ARTIST sub_826BDCB8, reached from ImportContactSpies<PhysicalCarPartContact>
    // 0x826DD388 on ContactSpyData's car-part queue.
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const BrnPhysics::ContactSpy::PhysicalCarPartContact& lContact,
                   const LogicInputBuffer& lInput, f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:442 -- a joint breaking: ARTIST sub_826BE108, reached from
    // ImportContactSpies<BrokenJointNotificationEvent> 0x826DD258 on the deformation output.
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const BrnPhysics::Deformation::BrokenJointNotificationEvent& lEvent,
                   const LogicInputBuffer& lInput, f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:451 -- a part coming off: ARTIST sub_826BE250, reached from
    // ImportContactSpies<DetachedPartNotificationEvent> 0x826DD2F0 on the deformation output.
    InputCollision(const CameraInfo& lCamera, CollisionStateManager& lMgr,
                   const BrnPhysics::Deformation::DetachedPartNotificationEvent& lEvent,
                   const LogicInputBuffer& lInput, f32 lfTimeStamp, f32 lfTimeStep);

    // DWARF BrnCollisionStateManager.h:460 -- a hinged part opening, closing or swinging: ARTIST
    // sub_826BDF60, built by CollisionStateManager::UpdateHingingBodyParts.
    InputCollision(CollisionStateManager& lMgr, BrnPhysics::Deformation::EBodyParts leBodyPart,
                   CgsSceneManager::EntityId lEntityId, const GenericEntity& lEntity,
                   AttribSys::Enums::eAction::eAction leAction, f32 lfVelocity);

    // DWARF BrnCollisionStateManager.h:466 -- a glass pane cracking or smashing: ARTIST
    // sub_826BE398, built by CollisionStateManager::UpdateGlass.
    InputCollision(CollisionStateManager& lMgr,
                   const BrnPhysics::Deformation::GlassSmashOrCrackEvent& lEvent,
                   const GenericEntity& lEntity);

    // DWARF BrnCollisionStateManager.h:474: exchange a contact's two entities and its two
    // contact points (the regular builder's race-car ordering, 0x826D391C..0x826D3944).
    void SwapEntityIds(InputContactSpy& lSpy);
    void DebugPrint(const CollisionStateManager& lCollisionManager) const;

    ScrapeInfo mScrapeInfo;
    VecFloat maParameter[3];
    Vector3 mPosition;
    u64 maMaterial[2];
    CgsSceneManager::EntityId maEntityID[2];
    f32 mfPriorityAddition;
    AttribSys::Enums::eAction::eAction meAction;
    AttribSys::Enums::eOrientation::eOrientation meOrientation;
    EPipeline mePipeline;
    bool mbCull;
};

// BrnCollisionStateManager.h:486. Fully-resolved collision copied into a state.
struct OutputCollision
{
    void DebugPrint(const CollisionStateManager& lCollisionManager) const;
    // ARTIST 826FFC0C..50: only the bin key and embedded scrape validity
    // are initialized; vector/entity default constructors perform no stores. The bin key is
    // cleared in the body: both ARTIST copies store mScrapeInfo's validity (member
    // construction) before mBinKey (0x826FFC40/44, CollisionState::CreateObject 0x826D32BC/C0).
    OutputCollision() { mBinKey = 0; }

    s32 meBankType;
    InputCollision::EPipeline mePipeline;
    u64 maMaterial[2];
    CgsSceneManager::EntityId maEntityID[2];
    Vector3 mPosition;
    AttribSys::Enums::eAction::eAction meAction;
    AttribSys::Enums::eOrientation::eOrientation meOrientation;
    ESize meSize;
    BrnSound::Logic::EFatalityFlag meFatality;
    AttribSys::Enums::eImpactTime::eImpactTime meImpactTime;
    VecFloat maParameter[3];
    VecFloat mNormalizedImpulse;
    u64 mBinKey;
    ScrapeInfo mScrapeInfo;
    f32 mfPriority;
    s8 miBinIndex;
    s32 miSampleID;
};

} // namespace Collision
} // namespace Logic
} // namespace BrnSound

#ifndef CGS_ARTIST_BRNCOLLISIONDATASTRUCTURES_H_FILE
#define CGS_ARTIST_BRNCOLLISIONDATASTRUCTURES_H_FILE "..\\..\\..\\GameSource\\Sound/Collision/BrnCollisionDataStructures.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnSound { namespace Logic { namespace Collision {
inline bool ScrapeInfo::operator==( const ScrapeInfo& lInfo ) const
{
    // Inline in BrnCollisionDataStructures.h on the original: ARTIST's copy asserts on the
    // header's lines 111/112 (string 0x820AB6B0) and returns the whole comparison as one bool
    // (each exit materialises it: li 1/0 + clrlwi 24 at 0x826822A4 / 0x826822B4).
    CGS_ASSERT_AT( mbValid,       "mbValid",       CGS_ARTIST_BRNCOLLISIONDATASTRUCTURES_H_FILE, 111 );
    CGS_ASSERT_AT( lInfo.mbValid, "lInfo.mbValid", CGS_ARTIST_BRNCOLLISIONDATASTRUCTURES_H_FILE, 112 );

    return lInfo.meOrientation == meOrientation
        && ( ( static_cast<u32>(lInfo.mEntityIdA) == static_cast<u32>(mEntityIdA) &&
               static_cast<u32>(lInfo.mEntityIdB) == static_cast<u32>(mEntityIdB) )
          || ( static_cast<u32>(lInfo.mEntityIdA) == static_cast<u32>(mEntityIdB) &&
               static_cast<u32>(lInfo.mEntityIdB) == static_cast<u32>(mEntityIdA) ) );
}

inline void ScrapeInfo::UpdateHistory( const ScrapeInfo& lInfo )
{
    CGS_ASSERT_AT( *this == lInfo,
        "*this == lInfo",
            "..\\..\\..\\GameSource\\Sound/Collision/BrnCollisionDataStructures.h", 146 /* ARTIST 0x826822FC */);


    mfIntensity = lInfo.mfIntensity;
    mfTimeStamp = lInfo.mfTimeStamp;
}
}}}

#endif // BRN_SOUND_LOGIC_COLLISION_DATA_STRUCTURES_H
