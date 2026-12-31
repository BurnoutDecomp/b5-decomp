// ===== Owning header: GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h =====
// DWARF home: BrnTriggerEntityModuleInputInterface.h:92.
// Homes the trigger entity module's pre-scene/post-scene INPUT element + aggregate types:
//   * InRemoveTriggerEvent          -- the element of the remove-trigger input queue (committed).
//   * InAddTriggerEvent             -- the element of the add-trigger input queue (Process* TU grow).
//   * InTriggerQueryEvent           -- the element of the trigger-query input queue (Process* TU grow).
//   * TriggerManagementInputInterface -- the add+remove queue aggregate (Process* TU grow).
//   * KU_TRIGGER_QUERY_EXCLUDE_ENTITY_ID -- the exclude-entity id pushed into the fine line test.
// The sibling LineTest events and the TriggerQueryInputInterface aggregate that also live in this
// DWARF header are NOT reconstructed here (declared-only / left for their own TUs).
#pragma once

#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerId.h"          // BrnWorld::TriggerId
#include "GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerQueryId.h"
#include "BrnCommonTypes.h"                                       // u32, Vector3, Matrix44Affine
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::Event / VariableEventQueue
#include "GameShared/GameClasses/Module/CgsEventQueue.h"          // CgsModule::EventQueue (remove queue)
#include "GameShared/GameClasses/SceneManager/CgsSceneQueryId.h"  // CgsSceneManager::SceneQueryId

#include "SharedClasses/Trigger/BrnGenericRegion.h"               // BrnTrigger::TriggerRegion / GenericRegion / BoxRegion

namespace BrnWorld
{
namespace TriggerEntityModuleIO
{
    // The exclude-entity id pushed into each fine line test (the X360 dword_82CDB5A0 global).
    // X360 ProcessTriggerQueryEvents writes this into InEventLineTestFine.mExcludeEntityId (the
    // entity the line test must NOT report a hit against, i.e. the querying car itself); it is the
    // 3rd field stored after the type-flags constant, NOT the entity-type-flags lane (that lane is
    // the literal 32 == 1<<5). FLAG: the exact id is the X360 dword at 0x82CDB5A0 (not in the
    // exports); modelled as the invalid id (0xFFFFFFFF) so no real entity is wrongly excluded.
    // Replace with the real value when 0x82CDB5A0 is recovered.
    static const u32 KU_TRIGGER_QUERY_EXCLUDE_ENTITY_ID = 0xFFFFFFFFu; // FLAG: rdata @0x82CDB5A0 not in exports

    // BrnTriggerEntityModuleInputInterface.h:92 (DecFIGS DWARF). Element record of the module's
    // "remove trigger" input queue. Derives from the empty CgsModule::Event base (EBO -> sizeof ==
    // 4, matching the X360 4-byte element stride). Owning queue capacity == 256.
    class InRemoveTriggerEvent : public CgsModule::Event
    {
    public:
        TriggerId mTriggerID;   // BrnTriggerEntityModuleInputInterface.h:94
    };

    // DWARF h:55..79; ARTIST822D9428..943C reads the base fields;
    // all three payloads begin at80 (radius822D95B8, box822D94C8,
    // plane822D9700). Matrix alignment pads the base to80 bytes.
    struct InAddTriggerEvent : public CgsModule::Event
    {
        Matrix44Affine mTransform;
        TriggerId mTriggerID;
        s8 miTriggerRegionType;
        s8 miGenericRegionType;
    };
    struct InAddPlaneSegmentTriggerEvent : public InAddTriggerEvent
    {
        Vector2 mDimensions;
        bool mbIsBidirectional;
    };
    struct InAddSphereTriggerEvent : public InAddTriggerEvent
    {
        f32 mfRadius;
    };
    struct InAddBoxTriggerEvent : public InAddTriggerEvent
    {
        Vector3 mDimensions;
    };
    CGS_STATIC_ASSERT((sizeof(InAddTriggerEvent) == 80), "trigger event base");
    CGS_STATIC_ASSERT((sizeof(InAddBoxTriggerEvent) == 96), "box trigger event");

    // ADDITIVE GROW (Process* TU): element record of the trigger-query input queue
    // (CgsModule::VariableEventQueue<4096,16>). X360 ProcessTriggerQueryEvents (0x82306BB0) reads,
    // for an E_TRIGGERQUERY_LINETEST (event type 3):
    //   mQueryId          = event @ +0   (lwz  r31,0(r30))           -> InEventLineTestFine.mQueryId
    //   mxVolumeTypeFlags = event @ +4   (lbz  r29,4(r30)) one byte  -> InEventLineTestFine.mxVolumeTypeFlags
    //   mLineStart        = event @ +16  (lvx128 r30,r19  r19=0x10)  -> InEventLineTestFine.mLineStart
    //   mLineEnd          = event @ +32  (lvx128 r30,r25  r25=0x20)  -> InEventLineTestFine.mLineEnd
    // FLAG: interior offsets reconstructed from the asm loads (lwz/lbz/lvx128 displacements).
    struct InTriggerQueryEvent : public CgsModule::Event
    {
        CgsSceneManager::SceneQueryId mQueryId;          // +0x00
        u8                            mxVolumeTypeFlags; // +0x04  (volume-type filter byte)
        u8                            maPad0[11];        // +0x05..+0x0F  (pad to the 16-byte line lanes)
        Vector3                       mLineStart;        // +0x10
        Vector3                       mLineEnd;          // +0x20

        CgsSceneManager::SceneQueryId GetQueryId() const        { return mQueryId; }
        u8                            GetVolumeTypeFlags() const { return mxVolumeTypeFlags; }
        Vector3                       GetLineStart() const       { return mLineStart; }
        Vector3                       GetLineEnd() const         { return mLineEnd; }
    };

    // DWARF h:83..88; ARTIST SubmitTriggerQueries82392844..82392858.
    struct InLineTestEvent : public CgsModule::Event
    {
        typedef u8 TriggerTypeFlags;
        BrnWorld::TriggerQueryId mQueryID;
        TriggerTypeFlags mTriggerTypeFlags;
        Vector3 mLineStart;
        Vector3 mLineEnd;
    };
    CGS_STATIC_ASSERT((sizeof(InLineTestEvent) == 48), "line query payload");

    // ADDITIVE GROW (Process* TU): the management input interface aggregate -- the add + remove
    // trigger queues the world bridge fills each frame. The X360 ProcessAddTriggerEvents drains
    // GetAddTriggerEventQueue() (the first embedded member, a VariableEventQueue<131072,16>).
    // ADDITIVE GROW 2 (WorldBridgeInputToEntityModules TU): the remove queue
    // (EventQueue<InRemoveTriggerEvent,256>) is X360-pinned at +131088 -- immediately after the
    // add queue (sizeof(VariableEventQueue<131072,16>) == 16-byte header + 131072 buffer), the
    // offset BridgeInputToEntityModules @0x827ADF88 adds (`addis/ori 0x20010`) before calling
    // BaseEventQueue<InRemoveTriggerEvent>::Append on it. Append() below reproduces the bridge's
    // inlined X360 whole-interface merge (VariableEventQueue<131072,16>::Append<131072,16> on the
    // add queues, then the InRemoveTriggerEvent queue Append at +131088).
    class TriggerManagementInputInterface
    {
    public:
        typedef CgsModule::VariableEventQueue<131072, 16>           AddTriggerQueue;
        typedef CgsModule::EventQueue<InRemoveTriggerEvent, 256>    RemoveTriggerQueue;

        // DWARF BrnTriggerEntityModuleInputInterface.h:115, header-inline (no ARTIST copy): the
        // owners' Construct calls keep &interface in a register and construct both queues off it
        // (TriggerEntityModuleIO::InputBuffer_PreScene::Construct 0x822EED5C..0x822EED74).
        void Construct()
        {
            mAddTriggerEventQueue.Construct();
            mRemoveTriggerEventQueue.Construct();
        }

        const AddTriggerQueue& GetAddTriggerEventQueue() const { return mAddTriggerEventQueue; }
        AddTriggerQueue&       GetAddTriggerEventQueue()       { return mAddTriggerEventQueue; }

        const RemoveTriggerQueue& GetRemoveTriggerEventQueue() const { return mRemoveTriggerEventQueue; }
        RemoveTriggerQueue&       GetRemoveTriggerEventQueue()       { return mRemoveTriggerEventQueue; }

        // DWARF h:143, header-inline: DWARF's and the PS3's lines put the body in this header (lEvent :274, the statements
        // :277..:287), and the PS3 expands it in TriggerQueryManager::UpdateTriggers. ARTIST keeps that unit's copy at
        // 0x8238ECF8: the owner goes in by TriggerId::Set (0x8238ED4C `or r9, r8, r9`, owner first), the sizes lose their signs (vandc),
        // and every region but one of type 2 gets the byte at +0x36, that one -1 (0x8238EDC8).
        void AddTriggerRegion(s32 lOwner, const BrnTrigger::TriggerRegion* lpTriggerRegion)
        {
            InAddBoxTriggerEvent lEvent;

            lEvent.mTriggerID.Set(static_cast<u8>(lOwner), lpTriggerRegion->GetRegionIndex());
            lEvent.mDimensions         = rw::math::vpu::Abs(lpTriggerRegion->GetBoxRegion()->GetDimensions());
            lEvent.mTransform          = lpTriggerRegion->GetBoxRegion()->ComputeTransform();
            lEvent.miTriggerRegionType = static_cast<s8>(lpTriggerRegion->GetType());

            if (lpTriggerRegion->GetType() != BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
            {
                lEvent.miGenericRegionType =
                    static_cast<s8>(static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion)->GetType());
            }
            else
            {
                lEvent.miGenericRegionType = -1;
            }

            mAddTriggerEventQueue.AddEvent<InAddBoxTriggerEvent>(lEvent, 2);
        }

        // DWARF h:146, header-inline: TrafficEntityModule::ManageTriggers expands it (0x82747800..0x82747878). The
        // dimensions are stored without their signs (vandc with the sign mask), both region types are -1.
        void AddBoxTrigger(TriggerId lTriggerId, Vector3 lDimensions, Matrix44Affine lTransform)
        {
            InAddBoxTriggerEvent lEvent;
            lEvent.mTransform          = lTransform;
            lEvent.mTriggerID          = lTriggerId;
            lEvent.miTriggerRegionType = -1;
            lEvent.miGenericRegionType = -1;
            lEvent.mDimensions         = rw::math::vpu::Abs(lDimensions);
            mAddTriggerEventQueue.AddEvent<InAddBoxTriggerEvent>(lEvent, 2);
        }

        // DWARF BrnTriggerEntityModuleInputInterface.h:147 `void RemoveTrigger(TriggerId)`, header-inline (ARTIST holds no copy):
        // it builds the InRemoveTriggerEvent itself and posts it onto the remove queue at interface +131088 (the callers'
        // `add r3,iface,0x20010` before EventQueue<InRemoveTriggerEvent,256>::AddEvent: TriggerQueryManager::
        // ClearLandmarkIndexesForGameMode 0x823265B4, UpdateTriggers 0x823923C4).
        void RemoveTrigger(TriggerId lTriggerId)
        {
            InRemoveTriggerEvent lRemoveEvent;
            lRemoveEvent.mTriggerID = lTriggerId;
            mRemoveTriggerEventQueue.AddEvent(lRemoveEvent);
        }

        // X360 header-inline (BridgeInputToEntityModules @0x827AE52C/@0x827AE540): merge the
        // source interface's add queue then its remove queue into this one.
        void Append(const TriggerManagementInputInterface& lrSource)
        {
            mAddTriggerEventQueue.Append(lrSource.mAddTriggerEventQueue);
            mRemoveTriggerEventQueue.Append(lrSource.mRemoveTriggerEventQueue);
        }

    private:
        AddTriggerQueue    mAddTriggerEventQueue;      // +0      (X360 GetFirstEvent target)
        RemoveTriggerQueue mRemoveTriggerEventQueue;   // +131088 (X360 bridge Append target)
    };
}
}
