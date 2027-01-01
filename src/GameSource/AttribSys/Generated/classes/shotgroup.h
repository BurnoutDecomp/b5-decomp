#pragma once

// Attrib::Gen::shotgroup -- generated AttribSys class (a director "shot group": the
// ordered list of camera shots / ICE-anim takes an event intro plays through). The
// generated accessor / `using Instance::...` API is inlined away at the call sites, so
// only the handful of entry points the X360 ledger attests as real functions are
// modelled here (same minimal-recon convention as the sibling generated classes
// iceanim / surfacelist / debrisparams). Derives from Attrib::Instance.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::shotgroup::shotgroup     @ 0x82208620
//   Attrib::Gen::shotgroup::Num_ShotList  @ 0x821F5948
//
//   * the ctor resolves the shotgroup class collection via FindCollection(948423623,
//     owner) and chains Instance(Collection, owner) over it.
//   * Num_ShotList() reads the length of the "ShotList" array attribute (attribute key
//     354708297 / 0x15246B49) out of the instance -- a REAL X360 function, declared
//     here and bodied in the generated AttribSys layer (declaration-only under the
//     per-TU cl /c gate).
//   * the per-shot accessor the arbitrator intro state uses (GetShotListData below)
//     resolves the same "ShotList" attribute's data block; the X360 inlines it to
//     Attrib::Instance::GetAttributePointer (which hands back the collection data block).
#include "types.hpp"                                                          // u32 / s64
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribute.h"   // Attrib::Attribute (Num_ShotList's GetLength)
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection (canonical)
// ⭐ 2026-07-31: this file used to RE-DECLARE `u32 Attrib::StringToKey(const char*)` locally
// instead of including the canonical header. MSVC does not mangle free-function return
// types, so the fork linked happily against the real 64-bit body and simply read EAX --
// truncating the shot-group name key at the call site. Include the real declaration.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/AttributeKey.h" // Attrib::StringToKey (u64)

namespace Attrib
{
namespace Gen
{
    class shotgroup : private Instance
    {
    public:
        // The FULL 64-bit class key Attrib::FindCollection resolves against. The ctor
        // @0x82208620 builds it in r3 as `lis 0x3887 / ori 0xCBC7 / lis 0x38ED /
        // ori 0x2D37 / insrdi r3,r11,32,0`, i.e. high word 0x38ED2D37 over
        // KU_SHOTGROUP_CLASS_KEY. The class registry is keyed by the whole doubleword, so
        // the low word alone MISSES.
        static const u64 KU_SHOTGROUP_CLASS_KEY = 0x38ED2D373887CBC7ULL;

        // The "ShotList" array attribute key (the shot list this group plays through).
        // 0x15246B49 == 354708297; the DecFIGS DWARF spells the same value as
        // Attrib::Hash::shotgroup::ShotList.
        static const u32 KU_SHOTLIST_KEY = 354708297u;

        // The FULL 64-bit "ShotList" attribute key. Both Num_ShotList @0x821F5948 and the
        // indexed element reads build it as `lis 0x1524 / ori 0x6B49 / lis 0x7533 /
        // ori 0xC0E2 / insrdi r5,r11,32,0`. The attribute table hashes the WHOLE
        // doubleword (Collection::GetNode -> HashMap::FindIndex takes it in one register),
        // so the low word alone MISSES -- the same trap the class key had.
        static const u64 KU_SHOTLIST_ATTRIBUTE_KEY = 0x7533C0E215246B49ULL;

        // Construct over the shotgroup collection named by the keyed group name. lpOwner is
        // the optional owning object the AttribSys collection resolve threads through.
        // ⚠️ WIDENED to u64 2026-07-31. Attrib::StringToKey returns the FULL 64-bit
        // hash (@0x82805828 tail-calls the lookup8 hash and returns r3 whole), and
        // Attrib::FindCollection hashes the collection key as a whole doubleword. The
        // 32-bit Attrib::Key spelling here truncated it, so every name-keyed collection
        // resolve missed -- the identical defect the CLASS key had until c27208fc.
        //
        // ⚠️ THE KEY IS NO LONGER DEFAULTED. See the ELEMENT ctor immediately below: the
        // no-argument spelling must NOT resolve a collection.
        explicit shotgroup(u64 luGroupNameKey, void* lpOwner = 0);

        // ⭐ THE ELEMENT / DEFAULT ctor -- X360 `sub_827DC838`, the one
        // DirectorResourceManager::DirectorResourceManager @0x827DEB98 calls 64 times
        // (offsets 0x238..0x638 at stride 0x10, everything except +0x5D8) with
        // (collection = 0, owner = 0). It is the SAME (Collection*, owner) shape as the
        // already-committed generated siblings (aftertouchcam / audiosurface / ...):
        // chain Instance, class-check, and -- unlike those siblings, and confirmed from
        // the IDA database -- NO DefaultDataArea.
        //
        // ⚠️ THIS OVERLOAD IS WHY THE KEY ctor LOST ITS DEFAULT ARGUMENT. A
        // DirectorResourceManager holds 65 of these BY VALUE and is reached from the
        // file-scope static `gGameModule` (BrnMain.cpp:43), so all 65 default ctors run
        // PRE-MAIN. If the no-argument spelling had stayed bound to the key ctor, every
        // one of them would call Attrib::FindCollection before Attrib::Database exists --
        // the exact pre-main AV the AttribSys wave hit with FindCollection and
        // gGameModule. Default construction must resolve NOTHING.
        explicit shotgroup(Collection* lpCollection = 0, void* lpOwner = 0);

        // The base's validity test, re-exported (the generated classes derive Instance
        // PRIVATELY, so it needs an explicit using-declaration to be reachable through a
        // shotgroup). Attested by DirectorResourceManager::Prepare's own 26
        // "m<Group>.IsValid()" assert strings -- and by the asm behind them, which is a
        // bare mpCollection != 0 test on the slot.
        using Instance::IsValid;
        using Instance::GetCollection;   // PickAppropriateShot prints it (ARTIST 0x8221A318)

        // The number of shots in this group's ShotList (the length of the ShotList array
        // attribute). The intro state asserts this is > 0 before driving the group. REAL
        // X360 function @0x821F5948; declaration-only under the cl /c gate.
        // Header-inline (DWARF shotgroup.h:76 declares it in the class; ARTIST expands it into some callers and keeps one
        // out-of-line copy, 0x821F5948: addi r3,sp / Instance::Get(this, 0x7533C0E215246B49) / Attribute::GetLength / the
        // cursor teardown).
        u32 Num_ShotList() const
        {
            return static_cast<u32>(Get(KU_SHOTLIST_ATTRIBUTE_KEY).GetLength());
        }

        // The data block for this group's ShotList attribute (the per-shot ICE-anim
        // parameter block fed to BehaviourIceAnim::SetParameters). The X360 inlines the
        // generated Get_ShotList accessor down to Instance::GetAttributePointer.
        //
        // ⭐ CORRECTED 2026-07-31. Both of these used to call a no-argument
        // GetAttributePointer() and carried a comment saying the staged 64-bit key
        // (0x7533C0E2_15246B49) and the 0/1 selector "are dead in the called body". They
        // are NOT dead: GetAttributePointer @0x82805880 tail-calls Collection::GetData and
        // leaves r4/r5 untouched, so the key and the index are exactly what select the
        // element. Both forms now resolve the real indexed element, which makes them the
        // same call as GetShotListElement below -- kept as named spellings because the
        // call sites read better with them.
        const void* GetShotListData(bool lbUseSecond) const;

        // The per-shot data block at a given index in this group's ShotList. The rank-up
        // arbitrator state (BrnArbStateRankUp) walks the shots one rival at a time, indexing
        // by (rivalIndex % Num_ShotList()).
        const void* GetShotListData(s32 liShotIndex) const;

        // ShotList(index) -- the RefSpec for the index'th shot in this group's ShotList
        // (DWARF BrnShotSelector.cpp:169 names the generated accessor). ADDITIVE GROW
        // (ShotSelector::GetCrashShot @0x82239894, which drives it through the REAL
        // indexed Attrib::Instance::GetAttributePointer(key, index) overload -- unlike
        // the two provenance forwarders above -- with the 24-byte DefaultDataArea
        // null-element fallback @0x822398A0).
        // DWARF shotgroup.h:136 `const Attrib::RefSpec& ShotList(unsigned int) const`.
        const Attrib::RefSpec& ShotList(u32 luIndex) const
        {
            const Attrib::RefSpec* resultptr = static_cast<const Attrib::RefSpec*>(GetAttributePointer(KU_SHOTLIST_ATTRIBUTE_KEY, luIndex));
            // The references are chosen, not the pointers: ARTIST 0x8226F398 keeps the shot in r30 and its camera handle in r28.
            return resultptr ? *resultptr : *static_cast<const Attrib::RefSpec*>(DefaultDataArea(sizeof(Attrib::RefSpec)));
        }

        // ADDITIVE GROW (BrnArbStateCarSelect): the SAME indexed element resolve as
        // ShotList() above, handed back untyped. Every arbitrator state that feeds a shot to
        // BehaviourIceAnim::SetParameters/ChangeMovie needs the element as the generated
        // `iceanim` view of the block, not as a RefSpec -- and the X360 site is literally
        // `Attrib::Instance::GetAttributePointer(group, 0x15246B49, index)` returning void*
        // with the 24-byte DefaultDataArea null-element fallback (@0x822398A0), so the untyped
        // form is the faithful one; ShotList() is the typed convenience over it.
        //
        // The fallback is a conditional expression: every ARTIST copy tests the
        // GetAttributePointer result in r3 and merges DefaultDataArea's into r3 before moving
        // it to a saved register (ArbStateOnlineCarSelect::Prepare 0x82271094..0x822710A4,
        // ShotSelector::GetCrashShot 0x82239898..0x822398A8); `if (!p) p = ...` copies it first.
        const void* GetShotListElement(u32 luIndex) const
        {
            const void* lpElement = GetAttributePointer(KU_SHOTLIST_ATTRIBUTE_KEY, luIndex);
            return lpElement ? lpElement : DefaultDataArea(0x18u);
        }
    };

    // X360 ctor @0x82208620:
    //     r3 = 0x38ED2D37_3887CBC7        (the class key -- the ONLY register it writes)
    //     bl Attrib::FindCollection       (r4 = the caller's key, untouched, = collection key)
    //     Attrib::Instance::Instance(this, collection, owner)   (r5 = owner)
    //
    // ⭐ FIXED 2026-07-31. This ctor used to read
    //     `: Instance(FindCollection(KU_SHOTGROUP_CLASS_KEY, lpOwner), lpOwner)`
    // with the group-name key COMMENTED OUT -- so every construction resolved the same
    // collection regardless of which shot group was asked for, and the owner pointer was
    // being passed where the collection key belongs. That is the defect
    // BrnDirectorResourceManager.h:203 flagged: all 65 of the director resource manager's
    // shot-group slots would have bound the wrong collection.
    inline shotgroup::shotgroup(u64 luGroupNameKey, void* lpOwner)
        : Instance(FindCollection(KU_SHOTGROUP_CLASS_KEY, luGroupNameKey), lpOwner)
    {
    }

    // X360 element ctor `sub_827DC838` (the DirectorResourceManager ctor's 64 slot
    // builds): Instance::Instance(this, collection, owner) then the class check against
    // 0x38ED2D37_3887CBC7. No DefaultDataArea (that is the cameradefaults sibling's
    // distinguishing tail). The `GetClass() != 0` arm keeps a null-collection default
    // construction quiet -- Instance::GetClass returns 0 when mpCollection is null, which
    // is the state all 65 of DirectorResourceManager's slots start in.
    inline shotgroup::shotgroup(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        if (GetClass() != KU_SHOTGROUP_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SHOTGROUP_CLASS_KEY, GetCollection());
    }

    inline const void* shotgroup::GetShotListData(bool lbUseSecond) const
    {
        return GetAttributePointer(KU_SHOTLIST_ATTRIBUTE_KEY, lbUseSecond ? 1u : 0u);
    }

    inline const void* shotgroup::GetShotListData(s32 liShotIndex) const
    {
        return GetAttributePointer(KU_SHOTLIST_ATTRIBUTE_KEY, static_cast<u32>(liShotIndex));
    }
}
}
