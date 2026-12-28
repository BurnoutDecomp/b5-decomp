#pragma once

// Near-miss bookkeeping element type + the NearMissData<A,B> template that owns the
// per-category "remembered vehicle" lists. DWARF home
// GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissData.h.
//
// BrnWorld::NearMissData<A, B> tracks recently near-missed / contacted / crashed /
// taken-down / checked traffic vehicles for a race car. Each "remembered" list is an
// inline Array<VehicleTimePair, N> of (entity-id, time) records that age out over time.
// VehicleTimePair is the per-record element type (DWARF BrnNearMissData.h:122-124): an
// entity id and the timestamp it was logged. The two instantiations the X360 emits are
// <4,7> (the race-car near-miss vein) and <4,8> (the sibling with an 8-slot long-list).
//
// LAYOUT (X360-authoritative, recovered store-for-store from the member accessors of both
// instantiations; A = the "near" capacity, B = the "long" capacity):
//   +0x00  mauCurrentFrameNearTraffic        Array<u32,A>              (count word @ +0x10)
//   +0x14  mauPreviousFrameNearTraffic  Array<u32,A>              (count word @ +0x24)
//   +0x28  maRecentTrafficNearMisses            Array<VehicleTimePair,A>  (count word @ +0x48)
//   +0x4C  maRecentTrafficContacted           Array<VehicleTimePair,A>  (count word @ +0x6C)
//   +0x70  maRecentlyCrashedTraffic             Array<VehicleTimePair,B>  (count word @ +0xA8 for B=7 / +0xB0 for B=8)
//   +0xAC  maRecentlyTakenDownTraffic           Array<VehicleTimePair,B>  (<4,7>) / +0xB4 (<4,8>)
//   +0xE8  maRecentlyCheckedTraffic             Array<VehicleTimePair,B>  (<4,7>) / +0xF8 (<4,8>)
// The two int arrays are proven by BackupNearArray (int_A_::GetItem/Append on +0x00/+0x14),
// while every adder/query calls VehicleTimePair_{A,B}_::Append/operator[] on the record
// lists. The <4,8> instantiation's last three arrays chain 0x70 -> 0xB4 -> 0xF8 exactly
// because Array<VehicleTimePair,8> is 8*8 + 4 = 0x44 wide (count @ buffer+0x40); the <4,7>
// instantiation chains 0x70 -> 0xAC -> 0xE8 because Array<VehicleTimePair,7> is 7*8 + 4 =
// 0x3C wide (count @ buffer+0x38). Both fall straight out of B.
//
// sizeof(VehicleTimePair) == 8 is X360-authoritative: Array<VehicleTimePair,4>::Append
// (@0x822AF0E0, count @ buffer+0x20 == 4*8) and Array<VehicleTimePair,7>::Append
// (@0x822AF2C0, count @ buffer+0x38 == 7*8) index the inline buffer with an 8-byte stride
// (slwi r,count,3) and write two 4-byte stores: id@0 + time@4.
#include "types.hpp"                                     // u32 / s32 / f32
#include "GameShared/GameClasses/Containers/CgsArray.h"  // Array<T,N> (inline generic)

namespace BrnWorld
{
    // Remember-timer seconds, namespace-scope per DWARF (BrnNearMissData.h:39/40): 0.5f for
    // near/contacted/crashed/checked (ARTIST lfs 0x820147FC), 10.0f for taken-down (0x820149B0).
    const f32 KF_INFORMATION_REMEMBER_TIME_GENERAL   = 0.5f;
    const f32 KF_INFORMATION_REMEMBER_TIME_TAKEDOWNS = 10.0f;

    // Per-race-car near-miss/contact/crash/takedown/check bookkeeping. The bodies stand in BrnNearMissData.cpp: DWARF gives every
    // member a line of that file (:44..:545), and ARTIST shows it too: the header's two words (0.5, 10.0) stand in the entity unit's
    // constants only (0x82014800, 0x82014804), not in those of the other units with this header (traffic 0x820BA734: one 0.5, then 100).
    template <u32 A, u32 B>
    class NearMissData
    {
    public:
        // One remembered traffic vehicle and the time it was logged. DWARF nests it in each
        // instantiation (BrnNearMissData.h:122 `struct NearMissData<4u,8u>::VehicleTimePair`),
        // and ARTIST emits one Array instance per outer type: Array<NearMissData<4,8>::
        // VehicleTimePair,4>::Erase @0x822AEE48 beside Array<NearMissData<4,7>::VehicleTimePair,4>
        // ::Erase @0x822AF208. DWARF spells the members miEntityId (uint32_t) and mfTime.
        struct VehicleTimePair
        {
            u32 miEntityId;   // BrnNearMissData.h:123  (record id, elem+0)
            f32 mfTime;       // BrnNearMissData.h:124  (remaining timer, elem+4)
        };

        bool Prepare();   // cpp:44
        void RememberNearMiss(u32 luEntityId);   // cpp:67
        bool HasRecentlyCrashed(u32 luEntityId);   // cpp:101
        bool IsRecentNearMiss(u32 luEntityId) const;   // cpp:124
        bool IsRecentContacted(u32 luEntityId) const;   // cpp:148
        bool IsRecentTrafficCheck(u32 luEntityId) const;   // cpp:172
        bool HasThereBeenARecentNearMiss() const;   // cpp:197
        void AddNear(u32 luEntityId);   // cpp:212
        void AddTakenDown(u32 luEntityId);   // cpp:230
        void AddChecked(u32 luEntityId);   // cpp:264
        bool IsRecentlyTakeDown(u32 luEntityId);   // cpp:299
        void AddContacted(u32 luEntityId);   // cpp:346
        void AddCrashed(u32 luEntityId);   // cpp:381
        void UpdateTimers(f32 lfDeltaTime);   // cpp:420
        void BackupNearArray();   // cpp:494
        bool IsContainedInNearArray(u32 luEntityId);   // cpp:516
        u32 GetPreviousFrameNearElement(u32 luIndex);   // cpp:531
        u32 GetNumPreviousFrameNearElements();   // cpp:545

    private:
        // Head: section-index working list (count @ +0x10) and its backup (count @ +0x24).
        // DWARF h:132/133: Array<BrnAI::AISectionId,4u>, AISectionId = uint32_t
        // (SharedClasses/AI/AISectionsData.h:214); ARTIST compares the elements unsigned
        // (FindFirstInstanceOf 0x822B0258: cmplw).
        CgsContainers::Array<u32, A>             mauCurrentFrameNearTraffic;        // +0x00
        CgsContainers::Array<u32, A>             mauPreviousFrameNearTraffic;  // +0x14
        // Remembered-vehicle record lists.
        CgsContainers::Array<VehicleTimePair, A> maRecentTrafficNearMisses;            // +0x28
        CgsContainers::Array<VehicleTimePair, A> maRecentTrafficContacted;           // +0x4C
        CgsContainers::Array<VehicleTimePair, B> maRecentlyCrashedTraffic;             // +0x70
        CgsContainers::Array<VehicleTimePair, B> maRecentlyTakenDownTraffic;           // +0xAC (<4,7>) / +0xB4 (<4,8>)
        CgsContainers::Array<VehicleTimePair, B> maRecentlyCheckedTraffic;             // +0xE8 (<4,7>) / +0xF8 (<4,8>)
    };

}
