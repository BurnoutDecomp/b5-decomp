#pragma once

// Deformation output-interface event payloads + the two per-frame output buffers
// (DeformationOutputInterface and DeformationOutputInterfaceForEntityModules).
// Reconstructed from the DecFIGS DWARF (member names/types) + the X360 spine. The
// event structs are 16-byte aligned to match the queues' inline-buffer alignment.
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationEvents.h"  // BrnCommonTypes, EBodyParts, the deformation events (+ DetachedPartRenderEvent)
#include "GameShared/GameClasses/Physics/Deformation/BrnWheelPhysicalStates.h"   // WheelPhysicalStates (AddWheelStates)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnVehicleLocatorData.h" // VehicleLocatorData + VehicleLocatorOutput (both interfaces' maLocatorData, 2026-08-24)
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                          // CgsModule::EventQueue
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h"   // VolumeInstanceId (AddWheelStates)
#define CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H "..\\..\\..\\GameSource\\Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h"

namespace BrnPhysics
{
    namespace Deformation
    {
        struct DeformationState;   // fwd (mpDeformationState)

        enum EGlassState : s32
        {
            E_GLASS_STATE_INTACT  = 0,
            E_GLASS_STATE_CRACKED = 1,
            E_GLASS_STATE_SMASHED = 2,
            NUM_GLASS_STATES      = 3
        };

        // Output event: a detached part's current world transform.
        struct CGS_ALIGN(16) DetachedPartCurrentPositionEvent
        {
            Matrix44Affine mTransform;
            CgsSceneManager::EntityId       mVehicleEntityId;
            EBodyParts     meType;
        };

        // Output event: a glass pane cracked or smashed. sizeof == 0xB1 (177) -> alignas(16) 192.
        // Proven by the X360 copy-assignment spine @0x82279838 (ten quadwords 0x00..0x90 + three
        // dwords 0xA0/0xA4/0xA8 + one f32 0xAC + one byte 0xB0). The implicit member-wise
        // operator= reproduces it (see BaseEventQueue<GlassSmashOrCrackEvent> instantiations).
        struct CGS_ALIGN(16) GlassSmashOrCrackEvent
        {
            Vector3        maCorners[4];          // +0x00 (64)
            Vector3        mNormal;               // +0x40 (16)
            Vector3        mLinearVelocity;       // +0x50 (16)
            Matrix44Affine mTransform;            // +0x60 (64)
            CgsSceneManager::EntityId       mVehicleEntityId;      // +0xA0
            EBodyParts     meGlassPart;           // +0xA4
            EGlassState    meNewState;            // +0xA8
            f32            mfCrackAmount;         // +0xAC
            bool           mbDontPlaySmashEffect; // +0xB0
        };

        // One skinned-model scratch record (DWARF BrnDeformationOutputInterface.h:49). 8 bytes on
        // console: an EntityId dword + a Vector3Plus* scratch pointer. The ForEntityModules copy
        // moves it as one 8-byte unit per the asm. (16 bytes on the host -- the pointer widens;
        // every access is by name.)
        struct SkinData
        {
            CgsSceneManager::EntityId    mEntityId;                // +0x00
            const Vector3Plus* mpSkinOffsets_Scratch;    // +0x04 (DWARF h:215)
        };

        // VehicleLocatorOutput (DWARF :117: EntityId + const VehicleLocatorData*) is HOMED in
        // SharedIO/BrnVehicleLocatorData.h (included above as of 2026-08-24, deform-land wave).
        // Both interfaces' maLocatorData arrays adopt it, replacing the old opaque
        // `LocatorOutputSlot { u64 }` -- the producer (OutputData @0x826225D8 pass 1) and the
        // consumer (readback leg L5 @0x822E9044) read/write the two fields separately, and an
        // opaque u64 cannot carry a widened host pointer.

        // -------------------------------------------------------------------------
        // DeformationOutputInterface  (DWARF BrnDeformationOutputInterface.h:132)
        //
        // Per-frame output buffer the deformation system fills. Member order + the two scalars
        // recovered from Construct @0x8228F1B0 and the copy-assignment @0x823C8900. The X360 byte
        // offsets (32-bit console pointers) are noted per member; every access is by-name, so the
        // absolute x64 offsets differ harmlessly.
        //   +0x0000 maBaseEntityIDs[28]  (EntityId, stride 4)
        //   +0x0070 mpDeformationState
        //   +0x0074 mJointedPartStateQueue            EventQueue<JointedPartStateEvent,50>
        //   +0x03A0 mDetachedPartNotificationQueue    EventQueue<DetachedPartNotificationEvent,50>
        //   +0x09F0 mBrokenJointNotificationQueue     EventQueue<BrokenJointNotificationEvent,10>
        //   +0x0B40 mDetachedPartCurrentPositionQueue EventQueue<DetachedPartCurrentPositionEvent,50>
        //   +0x1AF0 mGlassSmashOrCrackQueue           EventQueue<GlassSmashOrCrackEvent,20>
        //   +0x2A00 miNumLocatorOutputs
        //   +0x2A04 maLocatorData[28]    (VehicleLocatorOutput, stride 8)
        // -------------------------------------------------------------------------
        class DeformationOutputInterface
        {
        public:
            typedef CgsModule::EventQueue<JointedPartStateEvent, 50>            JointedPartStateQueue;
            typedef CgsModule::EventQueue<DetachedPartNotificationEvent, 50>    DetachedPartNotificationQueue;
            typedef CgsModule::EventQueue<BrokenJointNotificationEvent, 10>     BrokenJointNotificationQueue;
            typedef CgsModule::EventQueue<DetachedPartCurrentPositionEvent, 50> DetachedPartCurrentPositionQueue;
            typedef CgsModule::EventQueue<GlassSmashOrCrackEvent, 20>           GlassSmashOrCrackQueue;

            // DWARF BrnDeformationOutputInterface.h:160 (no out-of-line ARTIST symbol): reset the
            // five queues (in Construct's order), the locator count and the state pointer; Construct
            // ends with it (ARTIST 0x8228F1EC..0x8228F208).
            void Clear()
            {
                mBrokenJointNotificationQueue.Clear();
                mDetachedPartNotificationQueue.Clear();
                mJointedPartStateQueue.Clear();
                mGlassSmashOrCrackQueue.Clear();
                mDetachedPartCurrentPositionQueue.Clear();
                miNumLocatorOutputs = 0;
                mpDeformationState  = 0;
            }

            void Construct();

            // DWARF :137: hand-written copy assignment. X360 emits it out-of-line @ 0x823C8900;
            // the world/sound/effects PostPhysics IO buffers call it directly
            // (SetDeformationOutputInterface: `mDeformationOutputInterface = *lpInterface`).
            DeformationOutputInterface& operator=(const DeformationOutputInterface& lkrOther);

            void SetDeformationState(DeformationState* lpDeformationState) { mpDeformationState = lpDeformationState; }
            const DeformationState* GetDeformationState() const { return mpDeformationState; }   // DWARF :183
            s32 GetNumLocatorOutputs() const { return miNumLocatorOutputs; }
            // DWARF GetLocatorData; ARTIST EffectsModule::UpdateActiveRaceCars 0x8229DF28..0x8229DF44 (assert line 204).
            const VehicleLocatorOutput* GetLocatorData(s32 liIndex) const
            {
                CGS_ASSERT_AT(liIndex < miNumLocatorOutputs, "liIndex < miNumLocatorOutputs", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 204);
                return &maLocatorData[liIndex];
            }

            // Members are public: committed consumers reach the queues by name (e.g.
            // BrnDeformableObject_GlassState.cpp: `lpOut->mGlassSmashOrCrackQueue.AddEventSafe(..)`),
            // matching the original committed header where the whole body was public.
            CgsSceneManager::EntityId                         maBaseEntityIDs[28];               // +0x0000
            const DeformationState*          mpDeformationState;                // +0x0070
            JointedPartStateQueue            mJointedPartStateQueue;            // +0x0074
            // DWARF h:154 (body :446), the event by value: ARTIST PhysicalBodyPart::TestJointForBreaking 0x8260C4E8..0x8260C514.
            void AddDetachedPartNotification(DetachedPartNotificationEvent lEvent) { mDetachedPartNotificationQueue.AddEventSafe(lEvent); }

            DetachedPartNotificationQueue    mDetachedPartNotificationQueue;    // +0x03A0
            BrokenJointNotificationQueue     mBrokenJointNotificationQueue;     // +0x09F0
            DetachedPartCurrentPositionQueue mDetachedPartCurrentPositionQueue; // +0x0B40
            GlassSmashOrCrackQueue           mGlassSmashOrCrackQueue;           // +0x1AF0
            s32                              miNumLocatorOutputs;               // +0x2A00
            VehicleLocatorOutput             maLocatorData[28];                 // +0x2A04 (VehicleLocatorOutput, promoted 2026-08-24)

            // DWARF BrnDeformationOutputInterface.h:158. Console-INLINE on both builds (no
            // standalone symbol): PhysicalBodyPartPool::OutputEvents calls straight through it to
            // BaseEventQueue<DetachedPartCurrentPositionEvent>::AddEventSafe (X360 0x8260DDAC bl
            // 0x825E5B00; PS3 0x6FE148 `if (len < max) {...}` after the :331 tripwire) -- the
            // BOUNDS-GATED append that drops the event silently when the queue is full. (DWARF passes
            // the event by value: OutputEvents 0x8260DD6C..0x8260DDA8 builds the copy at 0xC0(r1).)
            // DWARF h:175, by value: 0x82609C58..0x82609C78 pushes a copy.
            void AddJointedPartStateEvent(JointedPartStateEvent lEvent)
            {
                mJointedPartStateQueue.AddEventSafe(lEvent);
            }
            void AddDetachedPartPosition(DetachedPartCurrentPositionEvent lEvent)
            {
                mDetachedPartCurrentPositionQueue.AddEventSafe(lEvent);
            }

            // Console-INLINE locator push (no standalone X360 symbol -- the producer,
            // DeformationManager::OutputData @0x826225D8, emits the assert + two stores + count
            // bump in line at 0x8260xxxx; the baked assert cite is THIS header's own line 500 on
            // console). Non-gating tripwire, exactly as baked.
            void AddLocatorOutput(CgsSceneManager::EntityId lEntityId, const VehicleLocatorData* lpLocatorData)
            {
                // ARTIST DeformationManager::OutputData 0x82622898 (li r5,0x1f4; path string 0x8200FCC0).
                CGS_ASSERT_AT(miNumLocatorOutputs < 28,
                              "miNumLocatorOutputs < (int32_t)KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 500);
                maLocatorData[miNumLocatorOutputs].mEntityId     = lEntityId;
                maLocatorData[miNumLocatorOutputs].mpLocatorData = lpLocatorData;
                ++miNumLocatorOutputs;
            }
        };

        // -------------------------------------------------------------------------
        // DeformationOutputInterfaceForEntityModules  (DWARF BrnDeformationOutputInterface.h:233)
        //
        // Entity-module-facing per-frame output buffer. operator= (@0x827A96D0) copies the array
        // region through the asm byte offsets (interior element types not fully homed). Members
        // named per DWARF; X360 byte offsets noted.
        //
        // WHEEL-STATE STRIDE (coherence-critical): the asm advances the maWheelStates cursor by
        // 0x190 (400) per element, and miNumSkinnedModels lands at 0xF0 + 400*28 = 0x2CB0 exactly.
        // The committed WheelPhysicalStates home (BrnWheelPhysicalStates.h) is a u8-array struct of
        // sizeof 0x188 (392) -- so a by-name `WheelPhysicalStates maWheelStates[28]` would place
        // miNumSkinnedModels at 0x2BD0, breaking the layout. The DWARF WheelPhysicalStates
        // (WheelPhysicalState[4]{Matrix44Affine + 2xVector3} + 3x bool[4]) has alignment 16 from its
        // Matrix44Affine members, so its true sizeof rounds 392->400; the u8 home lost that. To keep
        // this container's layout exact WITHOUT depending on the home's (currently 392) sizeof, the
        // wheel-state array is declared as a 400-byte asm-authoritative slot. The operator= copies
        // each element by casting the slot to WheelPhysicalStates& and invoking its homed operator=.
        //   +0x0000 muNumEntries
        //   +0x0008 maBaseIDs[28]        (VolumeInstanceId u64, stride 8)
        //   +0x00F0 maWheelStates[28]    (WheelPhysicalStates, stride 0x190 = 400)
        //   +0x2CB0 miNumSkinnedModels
        //   +0x2CB4 maSkinData[28]       (SkinData, stride 8)
        //   +0x2D94 miNumLocatorOutputs
        //   +0x2D98 maLocatorData[28]    (VehicleLocatorOutput, stride 8)
        //   +0x2E80 mDetachedPartRenderQueue  EventQueue<DetachedPartRenderEvent,50>
        //   +0x3E30 mGlassSmashOrCrackQueue   EventQueue<GlassSmashOrCrackEvent,20>
        // -------------------------------------------------------------------------
        struct CGS_ALIGN(16) DeformationOutputInterfaceForEntityModules
        {
            typedef CgsModule::EventQueue<DetachedPartRenderEvent, 50> DetachedPartRenderQueue;

            // DWARF :244 / :247, both header-inline: ARTIST has no out-of-line copy of either.
            // InputBuffer_PostPhysics::Construct @0x822EA838 spells the pair as its two queue
            // Constructs (0x822EA8A4 / 0x822EA8AC) followed by the Clear's five zero stores in
            // member order: muNumEntries (+0), miNumSkinnedModels (+0x2CB0), miNumLocatorOutputs
            // (+0x2D94), then each queue's length (+0x2E88 / +0x3E38 == queue + 8).
            void Clear()                                                                  // :244
            {
                muNumEntries        = 0;
                miNumSkinnedModels  = 0;
                miNumLocatorOutputs = 0;
                mDetachedPartRenderQueue.Clear();
                mGlassSmashOrCrackQueue.Clear();
            }
            void Construct()                                                              // :247
            {
                mDetachedPartRenderQueue.Construct();
                mGlassSmashOrCrackQueue.Construct();
                Clear();
            }
            DeformationOutputInterfaceForEntityModules& operator=(const DeformationOutputInterfaceForEntityModules& lkrOther);  // X360 @0x827A96D0

            // ---- console-inline accessors (2026-08-24, deform-land wave) ----------------
            // None has a standalone X360 symbol: the producer (DeformationManager::OutputData
            // @0x826225D8) and the consumer (RaceCarEntityModule::ReadUpdatedActiveRaceCar-
            // DataFromPhysics @0x822E87B8 legs L3/L4/L5/L6) emit the asserts + loads/stores in
            // line; the baked assert cites are THIS header's console lines (:622 skinned push,
            // :634 locator push, :276 skinned read, :292 locator read). All tripwires non-gating,
            // exactly as baked.

            // Producer side (OutputData pass 1).
            void AddSkinnedModel(CgsSceneManager::EntityId lEntityId, const Vector3Plus* lpSkinOffsets_Scratch)
            {
                CGS_ASSERT_AT(miNumSkinnedModels < 28,
                           "miNumSkinnedModels < (int32_t)KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 622);
                maSkinData[miNumSkinnedModels].mEntityId             = lEntityId;
                maSkinData[miNumSkinnedModels].mpSkinOffsets_Scratch = lpSkinOffsets_Scratch;
                ++miNumSkinnedModels;
            }
            void AddLocatorOutput(CgsSceneManager::EntityId lEntityId, const VehicleLocatorData* lpLocatorData)
            {
                // ARTIST DeformationManager::OutputData 0x82622838 (li r5,0x27a; path string 0x8200FCC0).
                CGS_ASSERT_AT(miNumLocatorOutputs < 28,
                              "miNumLocatorOutputs < (int32_t)KU_MAX_DEFORMATION_MODELS", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 634);
                maLocatorData[miNumLocatorOutputs].mEntityId     = lEntityId;
                maLocatorData[miNumLocatorOutputs].mpLocatorData = lpLocatorData;
                ++miNumLocatorOutputs;
            }

            // Wheel-state entry writers (OutputWheelData @0x82608E28 -- count/id/state block).
            u32  GetNumEntries() const { return muNumEntries; }
            void SetNumEntries(u32 luNumEntries) { muNumEntries = luNumEntries; }
            // DWARF h:253, asserted at h:593: OutputWheelData expands it (0x826091EC..0x82609250).
            void AddWheelStates(CgsSceneManager::VolumeInstanceId lVolumeInstanceId, const WheelPhysicalStates& lWheelStates)
            {
                CGS_ASSERT_AT(muNumEntries < 28, "muNumEntries < KU_MAX_DEFORMATION_MODELS",
                              CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 593);
                maBaseIDs[muNumEntries] = lVolumeInstanceId.muId;
                *reinterpret_cast<WheelPhysicalStates*>(&maWheelStates[muNumEntries]) = lWheelStates;
                ++muNumEntries;
            }
            void SetBaseId(u32 luEntry, u64 luVolumeInstanceId) { maBaseIDs[luEntry] = luVolumeInstanceId; }
            // The 400-byte slot viewed as the homed WheelPhysicalStates (the operator='s own idiom).
            void* GetWheelStateSlot(u32 luEntry) { return &maWheelStates[luEntry]; }

            // Consumer side (readback legs L3/L4/L5/L6).
            u64 GetBaseId(u32 luEntry) const { return maBaseIDs[luEntry]; }
            // DWARF GetBaseIDs / GetWheelPhysicsStates: the two tables themselves (TrafficEntityModule::ProcessDeformationData 0x8271E344, 0x8271E418).
            const CgsSceneManager::VolumeInstanceId* GetBaseIDs() const
            {
                return reinterpret_cast<const CgsSceneManager::VolumeInstanceId*>(maBaseIDs);
            }
            const WheelPhysicalStates* GetWheelPhysicsStates() const
            {
                return reinterpret_cast<const WheelPhysicalStates*>(maWheelStates);
            }
            const void* GetWheelStateSlot(u32 luEntry) const { return &maWheelStates[luEntry]; }
            s32 GetNumSkinnedModels() const { return miNumSkinnedModels; }
            const SkinData* GetSkinData(s32 liIndex) const
            {
                // ARTIST RaceCarEntityModule::ReadUpdatedActiveRaceCarDataFromPhysics 0x822E8E98 (li r5,0x114 = 276).
                CGS_ASSERT_AT(liIndex < miNumSkinnedModels, "liIndex < miNumSkinnedModels", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 276);
                return &maSkinData[liIndex];
            }
            s32 GetNumLocatorOutputs() const { return miNumLocatorOutputs; }
            const VehicleLocatorOutput& GetLocatorOutput(s32 liIndex) const
            {
                // ARTIST ReadUpdatedActiveRaceCarDataFromPhysics 0x822E8FC0 (li r5,0x124 = 292).
                CGS_ASSERT_AT(liIndex < miNumLocatorOutputs, "liIndex < miNumLocatorOutputs", CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H, 292);
                return maLocatorData[liIndex];
            }
            const DetachedPartRenderQueue& GetDetachedPartRenderQueue() const { return mDetachedPartRenderQueue; }
            DetachedPartRenderQueue&       GetDetachedPartRenderQueue()       { return mDetachedPartRenderQueue; }
            const DeformationOutputInterface::GlassSmashOrCrackQueue& GetGlassSmashOrCrackQueue() const { return mGlassSmashOrCrackQueue; }
            DeformationOutputInterface::GlassSmashOrCrackQueue&       GetGlassSmashOrCrackQueue()       { return mGlassSmashOrCrackQueue; }

        private:
            // 400-byte slot per wheel-state entry (asm stride 0x190); the operator= reinterprets each
            // slot as WheelPhysicalStates& to invoke the homed by-name copy.
            struct CGS_ALIGN(16) WheelStateSlot { u8 mOpaque[0x190]; };  // 400 bytes

            u32                     muNumEntries;                 // +0x0000
            u64                     maBaseIDs[28];                // +0x0008 (VolumeInstanceId)
            WheelStateSlot          maWheelStates[28];            // +0x00F0 (stride 0x190 = 400)
            s32                     miNumSkinnedModels;           // +0x2CB0
            SkinData                maSkinData[28];               // +0x2CB4 console (host: pointers widen; by-name)
            s32                     miNumLocatorOutputs;          // +0x2D94 console
            VehicleLocatorOutput    maLocatorData[28];            // +0x2D98 console (promoted 2026-08-24)
            DetachedPartRenderQueue mDetachedPartRenderQueue;     // +0x2E80 console
            DeformationOutputInterface::GlassSmashOrCrackQueue mGlassSmashOrCrackQueue; // +0x3E30 console
        };
    }
}

#undef CGS_ARTIST_FILE_BRNDEFORMATIONOUTPUTINTERFACE_H
