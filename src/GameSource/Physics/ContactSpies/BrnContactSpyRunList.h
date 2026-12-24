#pragma once

#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Module/CgsEventQueue.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// EEntityTypeID's canonical home is GameSource/World/BrnEntityTypes.h (namespace BrnWorld).
// It is now reconstructed in-tree (DWARF-verbatim), so the former opaque-enum forward
// declaration is replaced by the real include.
#include "GameSource/World/BrnEntityTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#define CGS_ARTIST_BRNCONTACTSPYRUNLIST_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\contactspies\\BrnContactSpyRunList.h"

namespace BrnPhysics
{
    namespace ContactSpy
    {
        // One per-entity run of accumulated contacts. Recovered from
        // BrnContactSpyRunList.h (DecFIGS DWARF, :56). The Vector3 members make it
        // 16-byte aligned, which places the owning queue's inline buffer at +16.
        class CGS_ALIGN(16) ContactSpyRunData
        {
        public:
            CgsSceneManager::EntityId mEntityId;
            Vector3  mTotalFrictionStress;
            Vector3  mAverageStress;
            Vector3  mAverageContactPoint;
            s32      miStartIndex;
            s32      miRunLength;

            // DWARF-real read accessors (BrnContactSpyRunList.h:83/77/80). Trivial inline
            // getters; used by ContactSpyRunList<MaxLength>::GetRunDataWithEntityID and by
            // ContactSpyData::Append/SortQueuesByEntityId.
            CgsSceneManager::EntityId GetEntityId() const   { return mEntityId; }
            s32      GetStartIndex() const { return miStartIndex; }
            s32      GetRunLength() const  { return miRunLength; }

            // DWARF BrnContactSpyRunList.h:71 `void Construct(EntityId, Vector3, Vector3, Vector3,
            // int32_t, int32_t)` (X360 0x8259BA80: r3 = this, the entity id and the two ints in
            // r4 / r5 / r6, the three vectors by value in v1 / v2 / v3). Its asserts name this header
            // at :236 / :237 (BrnContactSpyRunList.cpp defines it).
            void Construct(CgsSceneManager::EntityId lEntityId,
                           Vector3 lTotalFrictionStress,
                           Vector3 lAverageStress,
                           Vector3 lAverageContactPoint,
                           s32 liStartIndex,
                           s32 liRunLength);
        };

        // Fixed-capacity, per-entity-type list of contact runs (DWARF BrnContactSpyRunList.h:143).
        // Derives the inline maEvents[MaxLength] storage from CgsModule::EventQueue and adds the
        // entity-type tag meEntityType (BrnContactSpyRunList.h:199). Instantiated for 8/64/50/100
        // by ContactSpyData. Only the read path needed by the boot trace (GetRunData const,
        // GetLength, GetRunDataWithEntityID) is reconstructed here; the write path (Construct,
        // AddEvent, the non-const GetRunData, GetMaxIndex) is declared for layout/ODR fidelity and
        // will be filled by its own ledger TUs.
        template <s32 MaxLength>
        class ContactSpyRunList : public CgsModule::EventQueue<ContactSpyRunData, MaxLength>
        {
        public:
            // ContactSpyRunList<MaxLength>::Construct(BrnWorld::EEntityTypeID) -- DWARF
            // BrnContactSpyRunList.h (the tag is an ARGUMENT). Same shape as the queue's
            // Construct: chain the base fixed-capacity construction, then stamp the tag.
            // Inlined at every X360 call site (no out-of-line symbol); ContactSpyData::Construct
            // @0x825AE010 shows `bl EventQueue<ContactSpyRunData,N>::Construct` immediately
            // followed by a store at 0x10 + N*80 -- sizeof(ContactSpyRunData) is 80 because the
            // leading EntityId is padded out to the first 16-byte-aligned Vector3. The four
            // instantiations check out exactly: N=8 -> 0x290, 64 -> 0x1410, 50 -> 0xFB0,
            // 100 -> 0x1F50, which are the four store offsets in that asm.
            void Construct(BrnWorld::EEntityTypeID leEntityType)
            {
                CgsModule::EventQueue<ContactSpyRunData, MaxLength>::Construct();
                meEntityType = leEntityType;
            }

            // DWARF BrnContactSpyRunList.h:365, defined after the class: builds the run record and
            // appends it through the base queue's AddEvent (ARTIST inlines it into
            // ContactSpyQueue<T,N>::SortAndCreateRunList, which calls ContactSpyRunData::Construct 0x8259BA80
            // and BaseEventQueue<ContactSpyRunData>::AddEvent 0x8259E738 beside it).
            void AddEvent(CgsSceneManager::EntityId lEntityId,
                          Vector3 lTotalFrictionStress,
                          Vector3 lAverageStress,
                          Vector3 lAverageContactPoint,
                          s32 liStartIndex,
                          s32 liRunLength);

            // Forwards to the base live count (CgsBaseEventQueue::miLength). DWARF lists this as a
            // distinct per-specialisation symbol at BrnContactSpyRunList.h:437.
            s32 GetLength() const
            {
                return CgsModule::EventQueue<ContactSpyRunData, MaxLength>::GetLength();
            }

            // Const checked accessor into the inline run buffer (BrnContactSpyRunList.h:387).
            // ARTIST's assert (li r5,0x185 at 0x82373C7C) names this header, line 389.
            const ContactSpyRunData* GetRunData(int liEventIndex) const
            {
                CGS_ASSERT_AT(liEventIndex < GetLength(), "liEventIndex < GetLength()",
                              CGS_ARTIST_BRNCONTACTSPYRUNLIST_H_FILE, 389);
                return &this->maEvents[liEventIndex];
            }

            // ContactSpyRunList<MaxLength>::GetRunDataWithEntityID  (BrnContactSpyRunList.h:412).
            // For <8> this is the out-of-line symbol @ 0x82373C38. Linear scan returning the first
            // run matching lEntityId, else nullptr. The inlined GetRunData assert survives (0x82373C6C). DWARF locals: liRunIndexLoop:414, lpRunData:415.
            const ContactSpyRunData* GetRunDataWithEntityID(CgsSceneManager::EntityId lEntityId) const
            {
                for (int32_t liRunIndexLoop = 0; liRunIndexLoop < this->GetLength(); ++liRunIndexLoop)
                {
                    const ContactSpyRunData* lpRunData = GetRunData(liRunIndexLoop);
                    if (static_cast<u32>(lpRunData->GetEntityId()) == static_cast<u32>(lEntityId))
                    {
                        return lpRunData;
                    }
                }
                return 0;
            }

        private:
            // Entity-type tag, laid out after the inherited inline maEvents[MaxLength] buffer
            // (BrnContactSpyRunList.h:199). Not touched by GetRunDataWithEntityID.
            BrnWorld::EEntityTypeID meEntityType;
        };

        template <s32 MaxLength>
        inline void ContactSpyRunList<MaxLength>::AddEvent(CgsSceneManager::EntityId lEntityId,
                                                           Vector3 lTotalFrictionStress,
                                                           Vector3 lAverageStress,
                                                           Vector3 lAverageContactPoint,
                                                           s32 liStartIndex,
                                                           s32 liRunLength)
        {
            ContactSpyRunData lRunData;
            lRunData.Construct(lEntityId, lTotalFrictionStress, lAverageStress, lAverageContactPoint,
                               liStartIndex, liRunLength);
            CgsModule::EventQueue<ContactSpyRunData, MaxLength>::AddEvent(lRunData);
        }
    }
}
