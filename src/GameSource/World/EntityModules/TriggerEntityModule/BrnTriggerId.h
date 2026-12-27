#pragma once

// =============================================================================
// BrnTriggerId.h -- BrnWorld::TriggerId, the packed 32-bit trigger handle.
//
// DWARF GameSource/World/EntityModules/TriggerEntityModule/BrnTriggerId.h:52 declares
//   struct BrnWorld::TriggerId { u8 GetOwner() const; u32 GetIndex() const; void SetID(u32);
//     void Set(u8, u32); void SetOwner(u8); void SetIndex(u32); operator u32() const;
//     private: u32 mID; };
// BrnTraffic::LightTriggerId derives from it (SharedClasses/Traffic/BrnTrafficLightTrigger.h:55).
//
// The handle is one word: the owner tag in bits 24..31 and a 24-bit index below it (TriggerQuery-
// Manager::PostWorldUpdate 0x82386F54 switches on the owner, 56 == a TriggerData region, 57 == a
// traffic-light line; GuiCache::GetEventStartInfoFromLightTriggerID 0x824F8838 prints
// GetIndex() as `clrlwi r31, r28, 8`, the low 24 bits). ARTIST holds no out-of-line copy of any
// member (every one is inlined at its callers), so all of them are header-inline here, as the
// DWARF line numbers (:56 .. :80) place them.
//
// SetID / Set / SetOwner / SetIndex have no attesting ARTIST site besides LightTriggerId::Set's
// packing (see BrnTrafficLightTrigger.h): they are written as the field arithmetic the member names
// state.
// =============================================================================

#include "types.hpp"

namespace BrnWorld
{
// BrnTriggerId.h:52
struct TriggerId
{
public:
    // :56  the owner tag (bits 24..31).
    u8  GetOwner() const { return static_cast<u8>(mID >> 24); }

    // :59  the 24-bit index (GuiCache::GetEventStartInfoFromLightTriggerID 0x824F8838:
    //      `clrlwi r31, r28, 8`).
    u32 GetIndex() const { return mID & 0x00FFFFFFu; }

    // :64
    void SetID(u32 luID) { mID = luID; }

    // :69
    void Set(u8 luOwner, u32 luIndex)
    {
        mID = (static_cast<u32>(luOwner) << 24) | luIndex;
    }

    // :73
    void SetOwner(u8 luOwner) { mID = (mID & 0x00FFFFFFu) | (static_cast<u32>(luOwner) << 24); }

    // :77. LightTriggerId::SetInvalid passes all ones through it (PS3 body line BrnTriggerId.h:129): the merge then folds to a plain
    // `stw -1`, which GameModeParams::Construct (0x8231C3A4) and StartGameModeParams::Construct (0x8231C29C) keep in statement order.
    void SetIndex(u32 luIndex) { mID = (mID & 0xFF000000u) | luIndex; }

    // :80
    operator u32() const { return mID; }

private:
    u32 mID;   // :84
};
}
