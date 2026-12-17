// ============================================================================
// BrnWorld::TriggerEntityModule -- WORLD/physics-side trigger detector.
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Construct                 0x822D8ED0   Destruct                  0x822C42F8
//   Prepare                   0x822A8E10   Release                   0x822A8EC0
//   ProcessAddTriggerEvents   0x822D8F48   ProcessTriggerQueryEvents 0x82306BB0
//   ProcessSceneQueryResults  0x822EEC78   ProcessLineTestFineResult 0x822D9FF8
//
// Behaviour is from the X360 pseudocode (de-inlined into logical calls); shape is from
// the DecFIGS DWARF. Asserts reproduce the X360 file/line VERBATIM (explicit
// BeginAssert/FireAssert/EndAssert, no baked __FILE__/__LINE__).
// ============================================================================
// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. TriggerEntityModule::ProcessRemoveTriggerEvents 0x822D9A90): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "BrnTriggerEntityModule.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                              // CgsDev::Assert::Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"                     // CgsDev::StrStream
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                // CgsModule::VariableEventQueue
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                    // CgsSceneManager::EntityId
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_SceneUpdate.h"  // InSceneUpdateInterface (Add* producers)
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTest.h"// InEventLineTestFine
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_LineTestFineResult.hpp" // OutEventLineTestFineResult
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // InAddTriggerEvent / InTriggerQueryEvent / KU_TRIGGER_QUERY_EXCLUDE_ENTITY_ID
#include "vendor/renderware/collision/CollisionVolume.hpp"                      // rw::collision::SphereVolume / BoxVolume
#include "rw/rwcore_structs.h"                                                  // rw::Resource (the Initialize block descriptor)
#include "rw/math/vpu/vector2_operation.h"                                      // rw::math::vpu::Magnitude(Vector2)

#include <cstddef>   // offsetof
#include <cmath>     // sqrtf

// includes folded in from the BrnTriggerEntityModule_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                           // CgsModule::IOBuffer lock pair
#include "GameShared/GameClasses/SceneManager/CgsVolumeId.h"                     // CgsSceneManager::VolumeId
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"             // CgsSceneManager::VolumeInstanceId
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerEntityModuleIO.h"

namespace BrnWorld
{
namespace
{
    // The X360-baked source path stamped into every assert in this TU (preserved verbatim).
    const char* const KAC_FILE =
        "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
        "../World/EntityModules/TriggerEntityModule/BrnTriggerEntityModule.cpp";

    // E_ENTITYTYPE_TRIGGER -- the EntityId OWNER stamped on every trigger's scene entity.
    // X360 ProcessLineTestFineResult asserts each hit's owner == 4. FLAG: value pinned == 4 from
    // the asm constant; the named enum (BrnEntityTypes.h E_ENTITYTYPE_TRIGGER) is not homed here.
    const u32 KU_ENTITYTYPE_TRIGGER = 4;

    // The entity-type-FLAG (a 1<<type bitmask lane, distinct from the EntityId owner) the X360
    // stamps for trigger entities in both ProcessAddTriggerEvents (AddEntity 3rd arg) and
    // ProcessTriggerQueryEvents (InEventLineTestFine.mx32EntityTypeFlags). Both are the literal
    // 32 == 1<<5. FLAG: value pinned == 32 from the asm (li r25,0x20); named home unknown.
    const u32 KU_ENTITYTYPEFLAG_TRIGGER = 32;
}

// offsetof tripwire: pins the layout facts this TU controls (private members, complete class).
// NOTE: the absolute X360 GUEST offsets (mePrepareStage @552, mTriggers @560, mUsedTriggerList
// @66096, mTriggerEntityModuleDebugComponent @66160) are documented in the class header; they are
// NOT static_asserted here because they depend on the size of the CgsModule::ModuleSingleBuffered
// base (552 guest bytes), which is pointer-width-dependent on the PC build. What IS asserted is
// the layout this record owns and that the X360 stride/relative math depends on:
//   * the Trigger record stride is exactly 128 bytes (the array index << 7),
//   * mTriggers precedes mUsedTriggerList by exactly 512 * 128 == 65536 bytes,
//   * the gameplay handle sits at Trigger +8 (the (idx<<7)+568 read-back).
void TriggerEntityModule::_AssertLayout()
{
    CGS_STATIC_ASSERT((sizeof(Trigger) == 128), "Trigger record stride must be 128 (array index << 7)");
    CGS_STATIC_ASSERT((offsetof(TriggerEntityModule, mUsedTriggerList)
                  - offsetof(TriggerEntityModule, mTriggers) == 512 * 128),
                  "mUsedTriggerList must follow mTriggers[512] (stride 128)");
    CGS_STATIC_ASSERT((offsetof(Trigger, mHandle) == 8), "Trigger gameplay handle must be at +8");
    CGS_STATIC_ASSERT((offsetof(Trigger, meType) == 12), "Trigger meType must be at +12");
}

// ---------------------------------------------------------------------------
// Construct -- X360 0x822D8ED0.
// ---------------------------------------------------------------------------
void TriggerEntityModule::Construct()
{
    ModuleSingleBuffered::Construct();

    mePrepareStage = E_PREPARESTAGE_START;  // *(this+552) = 0
    meReleaseStage = E_RELEASESTAGE_DONE;   // *(this+556) = 2

    mTriggerEntityModuleDebugComponent.Construct(this);

    // BitArray::Construct clears the 512-bit used-trigger set (ARTIST: an 8 * std-qword loop).
    mUsedTriggerList.Construct();

    // X360: *(this+4) = 1 -- the base ModuleSingleBuffered "new module" flag (mbIsNewModule),
    // set true so Prepare()/Release() skip the (un)allocation of input/output data structures
    // (this module owns no DataStructure-backed buffers).
    mbIsNewModule = true;
}

// ---------------------------------------------------------------------------
// Destruct -- X360 0x822C42F8.
//   base Destruct; debug component Destruct (the X360 asserts the debug component's
//   back-pointer != NULL, clears it, then tail-calls its BaseCollisionGenerator::Destruct).
// ---------------------------------------------------------------------------
void TriggerEntityModule::Destruct()
{
    ModuleSingleBuffered::Destruct();
    mTriggerEntityModuleDebugComponent.Destruct();
}

// ---------------------------------------------------------------------------
// Prepare -- X360 0x822A8E10. Resumable two-stage machine.
//   mePrepareStage < DONE(2)  -> run the stage (register debug component, base Prepare).
//   mePrepareStage == DONE(2) -> success no-op (the asm gotos the success tail without
//                                re-running base::Prepare).
//   mePrepareStage  > DONE(2) -> corrupt resume point -> assert "Invalid Stage"@110, return false.
// ---------------------------------------------------------------------------
bool TriggerEntityModule::Prepare()
{
    // LegacySrc's shape: a failed base Prepare breaks out to the shared `return false`, the DONE
    // case owns the success tail, and the default case asserts then falls out (ARTIST keeps the
    // failed-Prepare `li r3,0` beside its test at 0x822A8E90, apart from the assert's).
    switch (mePrepareStage)
    {
        case E_PREPARESTAGE_START:
        {
            mTriggerEntityModuleDebugComponent.Register();
        }
        // fall through
        case E_PREPARESTAGE_MANAGER:
        {
            // X360 sets the stage to MANAGER(1) before the base Prepare so a partial Prepare
            // resumes here without re-registering the debug component.
            mePrepareStage = E_PREPARESTAGE_MANAGER;

            if (!ModuleSingleBuffered::Prepare())
            {
                break;
            }
        }
        // fall through
        case E_PREPARESTAGE_DONE:
        {
            mePrepareStage = E_PREPARESTAGE_MANAGER;
            meReleaseStage = E_RELEASESTAGE_START;
            return true;
        }
        break;

        default:
        {
            // Only stage values > DONE(2) are a corrupt resume point.
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid Stage\n", CGS_ASSERT_LOCATION(KAC_FILE, 110));
            CgsDev::Assert::EndAssert();
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Release -- X360 0x822A8EC0. Resumable machine (mirror of Prepare).
//   meReleaseStage < DONE(2)  -> run the stage (base Release).
//   meReleaseStage == DONE(2) -> success no-op (the asm falls through to the success tail
//                                WITHOUT running base::Release). This IS reachable: Construct
//                                sets meReleaseStage = DONE, so a Release() before any Prepare()
//                                (or after a full cycle) must succeed as a no-op, not assert.
//   meReleaseStage  > DONE(2) -> corrupt resume point -> assert "Invalid Stage"@161, return false.
// ---------------------------------------------------------------------------
bool TriggerEntityModule::Release()
{
    // LegacySrc's switch (the same shape as Prepare above).
    switch (meReleaseStage)
    {
        case E_RELEASESTAGE_START:
        {
        }
        // fall through
        case E_RELEASESTAGE_MANAGER:
        {
            meReleaseStage = E_RELEASESTAGE_MANAGER;

            if (!ModuleSingleBuffered::Release())
            {
                break;
            }
        }
        // fall through
        case E_RELEASESTAGE_DONE:
        {
            meReleaseStage = E_RELEASESTAGE_MANAGER;
            mePrepareStage = E_PREPARESTAGE_START;
            return true;
        }
        break;

        default:
        {
            // meReleaseStage > DONE(2) -> invalid resume point.
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid Stage\n", CGS_ASSERT_LOCATION(KAC_FILE, 161));
            CgsDev::Assert::EndAssert();
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// ProcessAddTriggerEvents -- X360 0x822D8F48.
// (See the header + the findings doc for the full per-step narrative.)
//
// For each add-trigger event: allocate the first free slot (first CLEAR bit in
// mUsedTriggerList), fill the Trigger record from the event, build the matching rw::collision
// volume into a 128-byte stage image, and register it with the scene manager.
// Type discriminator (the queue event type id): 0 == plane segment, 1 == sphere, 2 == box.
// The entity-type FLAG passed to AddDynamicVolume is a (1<<type) bitmask: plane 1, sphere 2,
// box 4 (NOT type+1 -- box must be 4).
// ---------------------------------------------------------------------------
void TriggerEntityModule::ProcessAddTriggerEvents(
    const TriggerEntityModuleIO::TriggerManagementInputInterface* lpInputInterface,
    OutputBuffer_PreScene::SceneInputInterface* lpOutSceneInputInterface)
{
    if (!lpInputInterface)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInputInterface", CGS_ASSERT_LOCATION(KAC_FILE, 221));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutSceneInputInterface)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutSceneInputInterface", CGS_ASSERT_LOCATION(KAC_FILE, 222));
        CgsDev::Assert::EndAssert();
    }

    // DWARF locals (BrnTriggerEntityModule.cpp:224-227): the queue, the type, the event and its size;
    // neither out-parameter is pre-initialised (ARTIST stores nothing before GetFirstEvent).
    const TriggerEntityModuleIO::TriggerManagementInputInterface::AddTriggerQueue* lAddTriggerEventQueue =
        &lpInputInterface->GetAddTriggerEventQueue();
    s32 liType;
    const CgsModule::Event* lpEvent;
    s32 liSize;

    liType = lAddTriggerEventQueue->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent)
    {
        CGS_ALIGN(16) u8 lauScratch[256];                       // DWARF :235 (ARTIST 0x822D9930 frame slot 0x210(r1))
        const rw::collision::Volume* lpVolume = 0;              // :236
        f32 lfEntityBoundingSphereRadius = 0.0f;                // :237
        u8  lu8TriggerTypeFlag = 0;                             // :238
        const TriggerEntityModuleIO::InAddTriggerEvent* lpAddTriggerEvent =
            static_cast<const TriggerEntityModuleIO::InAddTriggerEvent*>(lpEvent);   // :241

        // ---- allocate the first free trigger slot (first CLEAR bit) -------------------------
        s32 liIndex = mUsedTriggerList.GetFirstZeroBit();       // :258
        // ARTIST 0x822D9288..0x822D92E0: the streamed assert (li r5,0x104 = :260); execution goes on.
        CGS_ASSERT_STREAM_AT(liIndex != CgsContainers::BitArray<KU_MAX_TRIGGERS>::KI_INVALID_BITINDEX,
                             "All available triggers used.", KAC_FILE, 260);
        mUsedTriggerList.SetBit(static_cast<u32>(liIndex));

        Trigger& lTrigger = mTriggers[liIndex];                 // :265

        // ---- fill the Trigger record from the event ---------------------------------------
        // The event's gameplay handle (event @+64/+68) is copied into the Trigger record (@+8).
        lTrigger.SetHandle(lpAddTriggerEvent->mTriggerID);
        lTrigger.miTriggerRegionType = lpAddTriggerEvent->miTriggerRegionType; //ARTIST822D9434
        lTrigger.miGenericRegionType = lpAddTriggerEvent->miGenericRegionType; //ARTIST822D943C

        switch (liType)
        {
            case E_TRIGGERTYPE_PLANE_SEGMENT:   // 0
            {
                const TriggerEntityModuleIO::InAddPlaneSegmentTriggerEvent* lpAddPlaneSegmentTriggerEvent =
                    static_cast<const TriggerEntityModuleIO::InAddPlaneSegmentTriggerEvent*>(lpAddTriggerEvent);   // :277
                // ARTIST 0x822D9700..0x822D97F0: streamed (li r5,0x11a = :282) after two vector compares.
                CGS_ASSERT_STREAM_AT(lpAddPlaneSegmentTriggerEvent->mDimensions[0] > 0.0f &&
                                     lpAddPlaneSegmentTriggerEvent->mDimensions[1] > 0.0f,
                                     "Invalid plane segment trigger dimensions", KAC_FILE, 282);

                lTrigger.meType = E_TRIGGERTYPE_PLANE_SEGMENT;
                lTrigger.mVolumeInstanceID.muId = 0;
                lTrigger.mVolumeInstanceID.SetEntityIDOwner(KU_ENTITYTYPE_TRIGGER);
                lTrigger.mVolumeInstanceID.SetEntityIDEntityIndex(static_cast<u32>(liIndex));
                lTrigger.mTransform = lpAddTriggerEvent->mTransform;

                // A plane segment is a very thin box. The X360 feeds BoxVolume::Initialize the
                // FULL X/Y dims and a literal Z half-extent of 0.0099999998 (== KF_PLANE_SEGMENT_
                // TRIGGER_DEPTH, 0x82002138; used directly -- NO x0.5 anywhere in the plane branch).
                // DWARF :295 lDimensions; the record keeps it (ARTIST 0x822D98C0 `stvx128 v1,r31,r15` = +0x60).
                Vector3 lDimensions(lpAddPlaneSegmentTriggerEvent->mDimensions[0], lpAddPlaneSegmentTriggerEvent->mDimensions[1],
                                   KF_PLANE_SEGMENT_TRIGGER_DEPTH);
                lTrigger.mDimensions = lDimensions;

                // The console stages a zeroed rw::Resource whose first word is the volume block
                // and hands THAT to the (static) Initialize -- 0x822D98DC..0x822D9900.
                lpVolume = rw::collision::BoxVolume::Initialize(rw::Resource(lauScratch), lDimensions);
                // Bounding sphere radius = 0.5 * sqrt(dimX^2 + dimY^2) over the FULL dims (the asm
                // vmsum is over X^2 + Y^2 only -- Z is dropped -- then x0.5).
                lfEntityBoundingSphereRadius = rw::math::vpu::Magnitude(lpAddPlaneSegmentTriggerEvent->mDimensions) * 0.5f;
                lu8TriggerTypeFlag = 1;   // (1 << E_TRIGGERTYPE_PLANE_SEGMENT) == 1
                break;
            }

            case E_TRIGGERTYPE_SPHERE:          // 1
            {
                const TriggerEntityModuleIO::InAddSphereTriggerEvent* lpAddSphereTriggerEvent =
                    static_cast<const TriggerEntityModuleIO::InAddSphereTriggerEvent*>(lpAddTriggerEvent);   // :323
                // ARTIST 0x822D95B8..0x822D9618: streamed (li r5,0x147 = :327).
                CGS_ASSERT_STREAM_AT(lpAddSphereTriggerEvent->mfRadius > 0.0f, "Invalid sphere trigger radius", KAC_FILE, 327);

                lTrigger.meType = E_TRIGGERTYPE_SPHERE;
                lTrigger.mVolumeInstanceID.muId = 0;
                lTrigger.mVolumeInstanceID.SetEntityIDOwner(KU_ENTITYTYPE_TRIGGER);
                lTrigger.mVolumeInstanceID.SetEntityIDEntityIndex(static_cast<u32>(liIndex));
                lTrigger.mTransform = lpAddTriggerEvent->mTransform;
                // ARTIST 0x822D96A8 `lfs f0,0x50(r29) ; stfs f0,0x70(r31)`: the record keeps the radius.
                lTrigger.mfRadius = lpAddSphereTriggerEvent->mfRadius;

                // Same staged rw::Resource as the two box branches (0x822D96C4..0x822D96EC).
                lpVolume = rw::collision::SphereVolume::Initialize(rw::Resource(lauScratch), lpAddSphereTriggerEvent->mfRadius);
                lfEntityBoundingSphereRadius = lpAddSphereTriggerEvent->mfRadius;
                lu8TriggerTypeFlag = 2;   // (1 << E_TRIGGERTYPE_SPHERE) == 2
                break;
            }

            case E_TRIGGERTYPE_BOX:             // 2
            {
                // Box: BoxVolume::Initialize gets the HALVED dims (the asm vmulfp128 by 0.5).
                const TriggerEntityModuleIO::InAddBoxTriggerEvent* lpAddBoxTriggerEvent =
                    static_cast<const TriggerEntityModuleIO::InAddBoxTriggerEvent*>(lpAddTriggerEvent);   // :361

                lTrigger.meType = E_TRIGGERTYPE_BOX;
                lTrigger.mVolumeInstanceID.muId = 0;
                lTrigger.mVolumeInstanceID.SetEntityIDOwner(KU_ENTITYTYPE_TRIGGER);
                lTrigger.mVolumeInstanceID.SetEntityIDEntityIndex(static_cast<u32>(liIndex));
                lTrigger.mTransform = lpAddTriggerEvent->mTransform;
                // ARTIST 0x822D9500..0x822D9504 `lvx128 v0,r0,r28 ; stvx128 v0,r31,r15`: the record keeps the full dims.
                lTrigger.mDimensions = lpAddBoxTriggerEvent->mDimensions;

                // Staged rw::Resource, 0x822D9520..0x822D9554 (this is the branch whose
                // `vmulfp128 v1, v0, 0.5` builds the halved-extent Vector3 in v1).
                lpVolume = rw::collision::BoxVolume::Initialize(rw::Resource(lauScratch),
                                                                lpAddBoxTriggerEvent->mDimensions * rw::math::vpu::VecFloat(0.5f));
                // Bounding sphere radius = 0.5 * |fullDims| (the asm vmsum3 is over the full dims, the
                // reciprocal-sqrt Newton pass, then `vmulfp128 v0,v0,v127` x0.5 at 0x822D95A8).
                lfEntityBoundingSphereRadius = rw::math::vpu::Magnitude(lpAddBoxTriggerEvent->mDimensions) * rw::math::vpu::VecFloat(0.5f);
                lu8TriggerTypeFlag = 4;   // (1 << E_TRIGGERTYPE_BOX) == 4 (NOT 3)
                break;
            }

            default:
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("Unknown event type.", CGS_ASSERT_LOCATION(KAC_FILE, 394));
                CgsDev::Assert::EndAssert();
                break;
        }

        if (!lpVolume)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lpVolume", CGS_ASSERT_LOCATION(KAC_FILE, 398));
            CgsDev::Assert::EndAssert();
        }
        if (!(lfEntityBoundingSphereRadius > 0.0f))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lfEntityBoundingSphereRadius > 0.0f", CGS_ASSERT_LOCATION(KAC_FILE, 399));
            CgsDev::Assert::EndAssert();
        }
        if (lu8TriggerTypeFlag == 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("lu8TriggerTypeFlag > 0", CGS_ASSERT_LOCATION(KAC_FILE, 400));
            CgsDev::Assert::EndAssert();
        }

        // ---- register the trigger volume + entity with the scene manager -------------------
        // The trigger type FLAG is the (1<<type) bitmask; the entity-type FLAG fed to AddEntity is
        // the literal 32 (== 1<<5 == KU_ENTITYTYPEFLAG_TRIGGER), NOT the EntityId owner 4.
        // ARTIST 0x822D99F8..0x822D9A44: AddDynamicVolume / AddEntity / AddVolumeInstance, all reading the 64-bit id
        // back from the record (`ld r28,0(r31)`); AddEntity gets the event's position (`lvx128 v1,r29,r22`) and
        // AddVolumeInstance the event's transform (`mr r6,r29`).
        const CgsSceneManager::VolumeId lVolumeId(lTrigger.mVolumeInstanceID.muId);   // :403
        lpOutSceneInputInterface->AddDynamicVolume(lVolumeId, lpVolume, lu8TriggerTypeFlag);
        lpOutSceneInputInterface->AddEntity(lTrigger.mVolumeInstanceID.GetEntityId(), KU_ENTITYTYPEFLAG_TRIGGER,
                                            lpAddTriggerEvent->mTransform.Pos(), lfEntityBoundingSphereRadius);
        lpOutSceneInputInterface->AddVolumeInstance(lTrigger.mVolumeInstanceID, lVolumeId, lpAddTriggerEvent->mTransform);

        // advance
        liType = lAddTriggerEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
}

// ---------------------------------------------------------------------------
// ProcessRemoveTriggerEvents -- SEPARATE ledger entry, not bodied in this TU.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// ProcessTriggerQueryEvents -- X360 0x82306BB0.
//
// Drains the post-scene trigger-query input queue (one car line query per event) and, for each
// E_TRIGGERQUERY_LINETEST (type == 3), pushes a fine line-test request into the scene manager's
// fine-line-test queue (AddEvent type id 5). InEventLineTestFine field mapping (asm-verified):
//   mLineStart          = query event @ +16 (lvx128 r30,r19  r19=16)
//   mLineEnd            = query event @ +32 (lvx128 r30,r25  r25=32)
//   mQueryId            = query event @ +0  (lwz   r31,0(r30))
//   mx32EntityTypeFlags = constant 32       (li r25,0x20 -> KU_ENTITYTYPEFLAG_TRIGGER)
//   mExcludeEntityId    = dword_82CDB5A0    (the global exclude-entity id)
//   meExclusionMode     = 0                 (E_EXCLUDE_ENTITY_ONLY)
//   mxVolumeTypeFlags   = query event @ +4 byte (lbz r29,4(r30))
// ---------------------------------------------------------------------------
void TriggerEntityModule::ProcessTriggerQueryEvents(const InputBuffer_PostScene* lpInput,
                                                    OutputBuffer_PostScene* lpOutput)
{
    if (!lpInput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInput", CGS_ASSERT_LOCATION(KAC_FILE, 512));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutput", CGS_ASSERT_LOCATION(KAC_FILE, 513));
        CgsDev::Assert::EndAssert();
    }

    // DWARF locals (BrnTriggerEntityModule.cpp:515-518): the queue, the type, the event and its size;
    // neither out-parameter is pre-initialised (ARTIST stores nothing before GetFirstEvent).
    const TriggerEntityModuleIO::TriggerQueryQueue* lTriggerQueryEventQueue = lpInput->GetQueryInputInterface();
    s32 liType;
    const CgsModule::Event* lpEvent;
    s32 liSize;

    liType = lTriggerQueryEventQueue->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent)
    {
        // E_TRIGGERQUERY_LINETEST == 3 (the only valid trigger-query type).
        if (liType != 3)
        {
            // DWARF :544 lStrStream, the streamed form (ARTIST 0x822D... li r5,0x220).
            CGS_FAIL_STREAM_AT("Unknown trigger query type " << liType, KAC_FILE, 544);
        }
        else
        {
            // DWARF :530 lpInLineTestEvent. The InFineQueryQueue<2048>::LineTestFine wrapper
            // (CgsSceneManagerIO_FineQuery.h:225, its local lEvent) is expanded here: it is a header
            // lead, the wrapper is not declared in the tree.
            const TriggerEntityModuleIO::InLineTestEvent* lpInLineTestEvent =
                static_cast<const TriggerEntityModuleIO::InLineTestEvent*>(lpEvent);

            CgsSceneManager::SceneManagerIO::InEventLineTestFine lEvent;
            lEvent.mLineStart          = lpInLineTestEvent->mLineStart;      // event @ +16
            lEvent.mLineEnd            = lpInLineTestEvent->mLineEnd;        // event @ +32
            lEvent.mQueryId            = CgsSceneManager::SceneQueryId(lpInLineTestEvent->mQueryID);   // event @ +0
            // The entity-type-flags lane is the literal constant 32 (1<<5), NOT the 0x82CDB5A0
            // global.
            lEvent.mx32EntityTypeFlags = KU_ENTITYTYPEFLAG_TRIGGER;
            // The 0x82CDB5A0 global is the EXCLUDE-entity id (so the querying car can't self-hit): it is
            // DWARF's `const EntityId K_INVALID_ENTITY_ID` (CgsEntityId.h:106), read from memory by ARTIST
            // at 0x82306D3C (`lwz r28,-0x4a60(r24)`), image value 0xFFFFFFFF (x360rd).
            lEvent.mExcludeEntityId    = CgsSceneManager::K_INVALID_ENTITY_ID;
            lEvent.meExclusionMode     = CgsSceneManager::SceneManagerIO::E_EXCLUDE_ENTITY_ONLY;
            // The query event's +4 byte carries the volume-type-flags filter.
            lEvent.mxVolumeTypeFlags   = lpInLineTestEvent->mTriggerTypeFlags;

            // event type 5 == InEventLineTestFine's queue id.
            lpOutput->GetSceneFineQueryQueue()->AddEvent<CgsSceneManager::SceneManagerIO::InEventLineTestFine>(lEvent, 5);
        }

        liType = lTriggerQueryEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
}

// ---------------------------------------------------------------------------
// ProcessSceneQueryResults -- X360 0x822EEC78.
// ---------------------------------------------------------------------------
void TriggerEntityModule::ProcessSceneQueryResults(const InputBuffer_PrePhysics* lpInput,
                                                   OutputBuffer_PrePhysics* lpOutput)
{
    if (!lpInput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInput", CGS_ASSERT_LOCATION(KAC_FILE, 587));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutput", CGS_ASSERT_LOCATION(KAC_FILE, 588));
        CgsDev::Assert::EndAssert();
    }

    // DWARF locals (BrnTriggerEntityModule.cpp:592-595): the queue, the type, the event and its
    // size; neither out-parameter is pre-initialised (ARTIST stores nothing before GetFirstEvent).
    const TriggerEntityModuleIO::SceneResultQueue* lpSceneResultQueue = lpInput->GetSceneResultQueue();
    s32 liType;
    const CgsModule::Event* lpEvent;
    s32 liSize;

    liType = lpSceneResultQueue->GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent)
    {
        // E_OUTEVENT_LINETESTFINERESULT == 1.
        if (liType == 1)
        {
            const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult* lpLineTestFineResult =
                reinterpret_cast<const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult*>(lpEvent);
            ProcessLineTestFineResult(lpLineTestFineResult, lpOutput);
        }

        liType = lpSceneResultQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
}

// ---------------------------------------------------------------------------
// ProcessLineTestFineResult -- X360 0x822D9FF8.
// ---------------------------------------------------------------------------
void TriggerEntityModule::ProcessLineTestFineResult(
    const CgsSceneManager::SceneManagerIO::OutEventLineTestFineResult* lpLineTestFineResult,
    OutputBuffer_PrePhysics* lpOutput)
{
    if (!lpLineTestFineResult)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpLineTestFineResult", CGS_ASSERT_LOCATION(KAC_FILE, 629));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutput)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutput", CGS_ASSERT_LOCATION(KAC_FILE, 630));
        CgsDev::Assert::EndAssert();
    }

    if (lpLineTestFineResult->GetNumIntersections() == 0)
        return;

    const CgsSceneManager::SceneQueryId lTriggerQueryID = lpLineTestFineResult->GetQueryId();
    s32 liNumEntities = 0;
    const CgsSceneManager::LineTestIntersection* lpIntersections =
        lpLineTestFineResult->GetIntersections();
    s32 liIndex = 0;

    // Validate every intersection is a trigger entity in range (X360 asserts, lines 650/651).
    for (; liIndex < lpLineTestFineResult->GetNumIntersections(); ++liIndex)
    {
        if (lpIntersections[liIndex].mEntityId.GetOwner() != KU_ENTITYTYPE_TRIGGER)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "lpIntersections[liIndex].mEntityId.GetOwner() == E_ENTITYTYPE_TRIGGER",
                CGS_ASSERT_LOCATION(KAC_FILE, 650));
            CgsDev::Assert::EndAssert();
        }
        if (lpIntersections[liIndex].mEntityId.GetEntityIndex() >= KU_MAX_TRIGGERS)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert(
                "lpIntersections[liIndex].mEntityId.GetEntityIndex() < KU_MAX_TRIGGERS",
                CGS_ASSERT_LOCATION(KAC_FILE, 651));
            CgsDev::Assert::EndAssert();
        }
        ++liNumEntities;
    }

    // ARTIST 0x822DA0FC gets the output queue before the inlined AddLineTestResult.
    // Its two header words (queryId, count) precede the trigger handles.
    TriggerEntityModuleIO::TriggerEntityModuleOutputInterface* lpOutputInterface = lpOutput->GetOutputInterface();
    u32* lpTriggerIDs = static_cast<u32*>(lpOutputInterface->AllocateEvent(
        1, static_cast<s32>(sizeof(u32)) * (liNumEntities + 2)));

    lpTriggerIDs[0] = static_cast<u32>(lTriggerQueryID);
    lpTriggerIDs[1] = static_cast<u32>(liNumEntities);
    lpTriggerIDs += 2;
    for (liIndex = 0; liIndex < lpLineTestFineResult->GetNumIntersections(); ++liIndex)
    {
        lpTriggerIDs[liIndex] = mTriggers[lpIntersections[liIndex].mEntityId.GetEntityIndex()].GetHandle();
    }
}
}

// ============================================================================
// FOLDED FROM BrnTriggerEntityModule_wG_Stages.cpp (wave G) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// ============================================================================
// BrnWorld::TriggerEntityModule -- the three per-frame WORLD stages, plus the
// remove-trigger drain they need.
//
// Partfile of the class's own TU (BrnTriggerEntityModule.cpp, same directory).
// Reconstructed bodies:
//   PreSceneUpdate             0x822EEBF0   PrePhysicsUpdate           0x822FA018
//   PostSceneUpdate            0x823082E0   ProcessRemoveTriggerEvents 0x822D9A90
//
// The three stage bodies are lock/drain/unlock spines. The lock order is NOT symmetric
// between them and is the console's -- see each body.
// FLAG: asserts carry the baked file/line verbatim via explicit BeginAssert/FireAssert/
// EndAssert like the sibling TU, but the console's StrStream message-building is dropped
// for the project's plain assert convention.
// ============================================================================

namespace BrnWorld
{
namespace
{
// (fold: an identical definition of KAC_FILE was dropped here -- this TU defines it once, above)

// (fold: an identical definition of KU_ENTITYTYPE_TRIGGER was dropped here -- this TU defines it once, above)
}

// ---------------------------------------------------------------------------
// ProcessRemoveTriggerEvents -- 0x822D9A90.
//
// Drains the management input's fixed remove-trigger queue (EventQueue<InRemoveTriggerEvent,
// 256> at interface +131088). For each event: walk the SET bits of mUsedTriggerList looking
// for the slot whose Trigger record carries the event's gameplay handle (record +8), then
// retire that slot's scene registration and free the bit.
//
// Argument WIDTHS: RemoveVolumeInstance and RemoveVolume take the whole 64-bit scene id,
// RemoveEntity takes only the 32-bit entity word out of its high half -- the same split
// InSceneUpdateInterface records for ActiveRaceCar::RemoveFromScene.
//
// Reads the original stored64-bit volume/instance ID (DWARF BrnTrigger.h:46).
// ---------------------------------------------------------------------------
void TriggerEntityModule::ProcessRemoveTriggerEvents(
    const TriggerEntityModuleIO::TriggerManagementInputInterface* lpInputInterface,
    OutputBuffer_PreScene::SceneInputInterface* lpOutSceneInputInterface)
{
    if (!lpInputInterface)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpInputInterface", CGS_ASSERT_LOCATION(KAC_FILE, 436));
        CgsDev::Assert::EndAssert();
    }
    if (!lpOutSceneInputInterface)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::Assert::FireAssert("lpOutSceneInputInterface", CGS_ASSERT_LOCATION(KAC_FILE, 437));
        CgsDev::Assert::EndAssert();
    }

    const TriggerEntityModuleIO::TriggerManagementInputInterface::RemoveTriggerQueue* lRemoveTriggerEventQueue =
        &lpInputInterface->GetRemoveTriggerEventQueue();                                      // DWARF :439

    // The console's loop counter is a plain int re-compared against the queue's live length
    // on every iteration (the length is not cached).
    for (s32 liIndex = 0; liIndex < lRemoveTriggerEventQueue->GetLength(); ++liIndex)
    {
        const TriggerEntityModuleIO::InRemoveTriggerEvent* lpEvent = &lRemoveTriggerEventQueue->GetEvent(liIndex);     // DWARF :447

        // Lowest USED slot, then keep stepping to the next used slot until the handles match.
        // ARTIST 0x822D9CFC..0x822D9ED4: a for-loop over the used slots whose match arm (0x822D9D14 beq ->
        // 0x822D9ED8) removes the trigger and leaves the loop; exhausting the slots jumps straight to the
        // assert (0x822D9F54) while the match arm re-tests the index (0x822D9F3C cmpwi -1).
        s32 liTrigger;
        for (liTrigger = mUsedTriggerList.GetFirstNonZeroBit();
             liTrigger != CgsContainers::BitArray<KU_MAX_TRIGGERS>::KI_INVALID_BITINDEX;
             liTrigger = mUsedTriggerList.GetNextNonZeroBit(liTrigger))
        {
            if (lpEvent->mTriggerID == mTriggers[liTrigger].GetHandle())
            {
                // ARTIST reloads the 64-bit id from the trigger record for each of the three calls
                // (ld r4,0x230(r30) at 0x822D9EE8 / 0x822D9EF0 / 0x822D9F0C); RemoveVolume takes it as a
                // VolumeId (DWARF lVolumeId :462, via VolumeInstanceId::operator u64).
                lpOutSceneInputInterface->RemoveVolumeInstance(mTriggers[liTrigger].mVolumeInstanceID);
                lpOutSceneInputInterface->RemoveEntity(mTriggers[liTrigger].mVolumeInstanceID.GetEntityId(), 0);
                const CgsSceneManager::VolumeId lVolumeId = mTriggers[liTrigger].mVolumeInstanceID;
                lpOutSceneInputInterface->RemoveVolume(lVolumeId);

                mUsedTriggerList.UnSetBit(static_cast<u32>(liTrigger));
                break;
            }
        }

        // ARTIST 0x822D9F54..0x822D9FD0: the streamed "not found" assert (li r5,0x1D7 = :471); the handle is
        // streamed in hex-once mode (li r11,2 stored as the print mode, AppendFormat KAC_HEX, then the mode reset).
        CGS_ASSERT_STREAM_AT(liTrigger != CgsContainers::BitArray<KU_MAX_TRIGGERS>::KI_INVALID_BITINDEX,
                             "Failed to find trigger to remove: " << CgsDev::E_PRINTMODE_HEXONCE << lpEvent->mTriggerID,
                             KAC_FILE, 471);
    }
}

// ---------------------------------------------------------------------------
// PreSceneUpdate -- 0x822EEBF0.
//
// Lock order: WRITE the output first, then READ the input; unlock read-then-write.
// The scene-input accessor is called once per drain rather than hoisted, as the console
// does, and the input interface is taken through the CONST getter.
// REMOVE runs BEFORE ADD: a handle retired and re-armed in the same frame must not
// collide with its own stale registration.
// ---------------------------------------------------------------------------
void TriggerEntityModule::PreSceneUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                          CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                          TriggerEntityModuleIO::InputBuffer_PreScene* lpInput,
                                          TriggerEntityModuleIO::OutputBuffer_PreScene* lpOutput,
                                          BrnUpdateSet /*lUpdateSet*/ )
{
    lpOutput->LockForWrite();
    lpInput->LockForRead();

    const TriggerEntityModuleIO::InputBuffer_PreScene* lpConstInput = lpInput;

    ProcessRemoveTriggerEvents(lpConstInput->GetInputInterface(),
                               lpOutput->GetSceneInputInterface());
    ProcessAddTriggerEvents(lpConstInput->GetInputInterface(),
                            lpOutput->GetSceneInputInterface());

    lpInput->UnlockForRead();
    lpOutput->UnlockForWrite();
}

// ---------------------------------------------------------------------------
// PrePhysicsUpdate -- 0x822FA018.
//
// Lock order here is the reverse of the other two stages: READ the input first, then
// WRITE the output. Unlock is read-then-write.
// ---------------------------------------------------------------------------
void TriggerEntityModule::PrePhysicsUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                            CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                            TriggerEntityModuleIO::InputBuffer_PrePhysics* lpInput,
                                            TriggerEntityModuleIO::OutputBuffer_PrePhysics* lpOutput,
                                            BrnUpdateSet /*lUpdateSet*/ )
{
    lpInput->LockForRead();
    lpOutput->LockForWrite();

    ProcessSceneQueryResults(lpInput, lpOutput);

    lpInput->UnlockForRead();
    lpOutput->UnlockForWrite();
}

// ---------------------------------------------------------------------------
// PostSceneUpdate -- 0x823082E0.
//
// Lock order: WRITE the output first, then READ the input; unlock read-then-write.
// ---------------------------------------------------------------------------
void TriggerEntityModule::PostSceneUpdate( CgsModule::IOBufferStack* /*lpInputBufferStack*/,
                                           CgsModule::IOBufferStack* /*lpOutputBufferStack*/,
                                           TriggerEntityModuleIO::InputBuffer_PostScene* lpInput,
                                           TriggerEntityModuleIO::OutputBuffer_PostScene* lpOutput,
                                           BrnUpdateSet /*lUpdateSet*/ )
{
    lpOutput->LockForWrite();
    lpInput->LockForRead();

    ProcessTriggerQueryEvents(lpInput, lpOutput);

    lpInput->UnlockForRead();
    lpOutput->UnlockForWrite();
}
}
