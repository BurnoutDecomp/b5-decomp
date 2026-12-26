#pragma once

#include <cstddef>   // offsetof (the _AssertLayout pins)

#include "types.hpp"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"
#include "SharedClasses/Physics/BrnPhysicsRWTypeData.h"
#include "BrnCommonTypes.h"                                       // Vector3 (alignas(16) {x,y,z,w})
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h" // CgsResource::ID (one u64)
#include "SDKs/EATech/rwcollision/volume_debug_access.h"          // rw::collision::Volume (96-byte record)
#include "rw/rwcore_structs.h"                                    // rw::Resource (the inline FixUp / FixDown read its base)
#include "rw/core/base/rwptr/ptrnative.h"                         // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr

// BrnPhysics::Props::PropTypeData / PropPartTypeData -- the per-prop-type and per-part
// physics descriptor records held by BrnPropPhysicsDataHeader.h.
//
// THESE ARE EXTERNAL SERIALISED RECORDS, NOT FREE-FLOATING C++ OBJECTS.
// PropPhysicsDataHeader::mapPropTypes[] / mapPropPartTypes[] hold offsets INTO the
// serialised PROPS/PROPPHYSICS.BUNDLE blob, which FixUp turns into pointers by adding the
// resource load base -- the records live inside the resource, so their field offsets are a
// native resource contract, pinned by the _AssertLayout() blocks below.
// (An earlier revision of this header claimed the opposite -- "stored BY POINTER ... host
// layout imposes no downstream constraint" -- and reordered mpaPartVolumeGroups behind
// mfLeanCosAngle on that basis. That was wrong: pointer STORAGE says nothing about where
// the pointed-at bytes come from, and these come out of the file.)
//
// SOURCES.
//  * Member set, declaration order, names and types are DecFIGS DWARF ground truth
//    (references/DecFIGS/dwarfdump/SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h and
//    BrnPhysicsPropPartTypeData.h). DWARF spells both `struct`; they are declared `class`
//    here to agree with the forward declarations already committed elsewhere in the tree
//    (BrnPropCellManager.h, BrnPropEntityInstance.h) -- MSVC C4099.
//  * The console offsets those members imply are attested by the X360 ARTIST asm:
//      PropPhysicsDataHeader::FixUp @0x8267F570 relocates PropTypeData +0x3C and +0x40
//      (== maCollisionVolumes, maParts) and PropPartTypeData +0x24 (== maCollisionVolumes);
//      PropTypeData::IsLamppost @0x822A1A00 reads the id at +0x58 (== muSceneUriId);
//      PropZoneManager::UpdateInstance @0x822F0920 reads the whole-prop volume count at
//      +0x5E and walks the part array at a 48-byte console stride with its count at +0x2C;
//      the prop debug renderers (0x822DCBF8 / 0x822DDAE8) read +0x38 mass, +0x3C volumes,
//      +0x44 radius, +0x48 cos, +0x5D parts, +0x5F joint type, +0x60 extra info.
//  * MEASURED against the shipped resource (0xD75C5932, 219 prop types / 131 part types /
//    389 volumes): with 16-aligned Vector3 and a u64 CgsResource::ID every DWARF member
//    lands exactly on its asm-attested console offset, and the three object kinds tile the
//    blob's arena at strides 112 / 48 / 96 with no bytes left over.
//
namespace BrnPhysics
{
namespace Props
{
    // Fixed table bounds of PropPhysicsDataHeader's three arrays. All three are pinned by
    // the array base offsets in PropPhysicsDataHeader::FixUp @0x8267F570 (+0x10, +0x7E0,
    // +0xC90 => 500 and 300 four-byte slots between them) and agree with the DWARF
    // declarations `PropTypeData *[500]` / `PropPartTypeData *[300]`. KU_MAX_PROP_TYPES is
    // independently confirmed by GetType's bounds assert @0x82277C50 (`cmplwi r30, 0x1F4`).
    static const uint32_t KU_MAX_PROP_TYPES      = 500;
    static const uint32_t KU_MAX_PROP_PART_TYPES = 300;

    // Per-part physics descriptor. DWARF BrnPhysicsPropPartTypeData.h:52.
    // An earlier recon pass called this PropPartVolumeGroup, having reached it only through
    // PropTypeData's part-array pointer; it is the same record, and the alias below keeps
    // that spelling compiling.
    class PropPartTypeData
    {
    public:
        const Vector3& GetOffset() const           { return mOffset; }
        const Vector3& GetInertia() const          { return mInertia; }
        const f32&     GetMass() const             { return mfMass; }   // 0x822DC994 reads the member in place
        const f32&     GetBoundingRadius() const   { return mfSphereRadius; }   // by reference: ARTIST loads it at the call (0x822E09BC)
        u8             GetNumberOfVolumes() const  { return muNumberOfVolumes; }

        // The luIndex-th collision volume of this part. The serialised volume records are a
        // contiguous run from maCollisionVolumes (proven over every part in the shipped
        // resource), so indexing the array is the whole of the console's `base + 96*i`.
        // Returns a NON-const Volume* (the const applies to the member pointer, not the
        // pointee): the volume is mutable scene state -- FixableVolume::FixUp rewrites its
        // type slot -- and the committed debug/scene callers rely on that.
        ::rw::collision::Volume* GetCollisionVolume(u32 luIndex) const
        {
            return maCollisionVolumes + luIndex;
        }

        // DWARF BrnPhysicsPropPartTypeData.h:72/:75. ARTIST holds no symbol for either: it inlines both into
        // PropPhysicsDataHeader::FixUp/FixDown @0x8267F570/0x8267F658, which relocate this record's single pointer slot
        // (console +0x24) there, so the bodies are header-inline. The slot is rebased through the RwPtr helpers
        // (ptrnative.h) with the resource's base, read through the reference each time.
        void FixUp(const ::rw::Resource& lrBaseResource)
        {
            maCollisionVolumes = ::rw::RwPtrAddBasePtr(maCollisionVolumes, lrBaseResource.GetMemoryResource());
        }
        void FixDown(const ::rw::Resource& lrBaseResource)
        {
            maCollisionVolumes = ::rw::RwPtrSubtractBasePtr(maCollisionVolumes, lrBaseResource.GetMemoryResource());
        }

        static void _AssertLayout();

    private:
        Vector3                  mOffset;              // console +0x00
        Vector3                  mInertia;             // console +0x10
        f32                      mfMass;               // console +0x20
        ::rw::collision::Volume* maCollisionVolumes;   // native +0x24
        f32                      mfSphereRadius;       // native +0x28
        u8                       muNumberOfVolumes;    // native +0x2C
    };

    // The name the first recon pass gave PropPartTypeData, reached only via
    // PropTypeData::GetPartVolumeGroups(). Kept so the committed prop debug/zone code that
    // already spells it that way keeps compiling.
    typedef PropPartTypeData PropPartVolumeGroup;

    // Per-prop-type physics descriptor. DWARF BrnPhysicsPropTypeData.h:51.
    class PropTypeData
    {
    public:
        // -- DWARF-named accessors -------------------------------------------------
        const Vector3&    GetJointLocator() const   { return mJointLocator; }
        const Vector3&    GetCOMOffset() const      { return mCOMOffset; }
        const Vector3&    GetInertia() const        { return mInertia; }
        CgsResource::ID   GetResourceId() const     { return mResourceId; }
        const f32&        GetMass() const           { return mfMass; }   // by reference: ARTIST 0x8262884C loads it in place
        f32               GetLeanThreshold() const  { return mfLeanThreshold; }
        f32               GetMoveThreshold() const  { return mfMoveThreshold; }
        const f32&        GetSmashThreshold() const { return mfSmashThreshold; }   // by reference: ARTIST 0x822FADCC takes its address
        u8                GetMaxState() const       { return muMaxState; }
        u8                GetJointType() const      { return mu8JointType; }
        u8                GetExtraTypeInfo() const  { return mu8ExtraTypeInfo; }

        // -- accessors the committed prop code already spells this way --------------
        // (the earlier recon named these from what the asm did with them, before the DWARF
        //  member names were matched up; both spellings are kept so nothing breaks)
        f32  GetBoundingRadius() const  { return mfSphereRadius; }      // mfSphereRadius
        VecFloat GetLeanCosAngle() const { return mfMaxJointAngleCos; }  // mfMaxJointAngleCos
        u32  GetGraphicsId() const      { return muSceneUriId; }        // muSceneUriId
        u32  GetNumberOfParts() const   { return muNumberOfParts; }
        u8   GetNumberOfVolumes() const { return muNumberOfVolumes; }
        u8   GetLeanState() const       { return mu8JointType; }        // mu8JointType

        // DWARF BrnPhysicsPropTypeData.h:104. mu8ExtraTypeInfo == 1 selects the prop types
        // the debug overlay draws as traffic lights (RenderTrafficLights @0x822DD868).
        bool IsTrafficLight() const     { return mu8ExtraTypeInfo == 1; }

        // ⭐ NEW 2026-08-18 (wave Q round 2). DWARF BrnPhysicsPropTypeData.h:95 --
        //     `bool ShouldActivateOnNonRaceCarContact() const;`
        // No out-of-line X360 symbol; the DWARF records it as an INLINED SUBROUTINE inside
        // PropEntityModule::ProcessPotentialContactWithProp (_compile/BrnEntityModuleUnity.cpp
        // :32037). MEASURED there at 0x822DB148..0x822DB194 -- and it reads ONLY this class's
        // own fields, which is what makes it a const method of this class rather than an
        // anonymous expression in the caller:
        //     lfs    f13, 0x50(type)   ; mfMoveThreshold
        //     fcmpu  f13, flt_82001C98 ; 1.0f  (re-dumped from the image as 3f800000)
        //     blt -> continue          ; else result = 0
        //     lbz    r11, 0x5D(type)   ; muNumberOfParts
        //     subfic/subfe/clrlwi 31   ; the standard (x != 0) idiom == IsSmashable()
        //     beq -> result = 1        ; NOT smashable  => activate
        //     lfs    f13, 0x54(type)   ; mfSmashThreshold
        //     fcmpu  f13, 1.0f ; blt -> result = 0 ; else result = 1
        // ⚠️ NaN POLARITY (AGENTS.md gotcha 4): the second compare is deliberately written as
        // the NEGATED ORDERED form `!( GetSmashThreshold() < 1.0f )`, not `>= 1.0f`. The
        // console falls THROUGH the `blt` on an unordered compare, so a NaN smash threshold
        // yields "activate"; `>=` would yield the opposite. Do not "simplify" it.
        // DWARF BrnPhysicsPropTypeData.h:92: a breakable prop whose smash threshold is within 0.1 of its move threshold
        // (ARTIST 0x822FAE74..0x822FAEA8, 0.1f at 0x820147E0).
        bool ShouldAlwaysSmash() const
        {
            return IsSmashable() && GetSmashThreshold() < GetMoveThreshold() + 0.1f;
        }

        bool ShouldActivateOnNonRaceCarContact() const
        {
            // ARTIST 0x822DB148..0x822DB194.
            if ( GetMoveThreshold() >= 1.0f )
            {
                return false;
            }
            if ( IsSmashable() && GetSmashThreshold() < 1.0f )
            {
                return false;
            }
            return true;
        }

        // ⭐ NEW 2026-08-18 (wave Q round 2). DWARF BrnPhysicsPropTypeData.h:114 --
        //     `bool IsOverheadSign() const;`
        // No out-of-line X360 symbol; the DWARF records it as an inlined subroutine THREE
        // times inside ProcessPotentialContactWithProp (_compile/BrnEntityModuleUnity.cpp
        // :32038-32039 and :32057) and again in BrnPropZoneManager.cpp:584. MEASURED at
        // 0x822DB198..0x822DB1E0: `lwz r11, 0x58(type)` (muSceneUriId) compared against
        // 0x7A4D6 / 0x7A4C2 / 0x7B8C2, result 1 on any match.
        // Homed here because the same magic triple is currently hand-spelled in three other
        // places (BrnPropCellManager.cpp:894-896, BrnPropZoneManager.cpp:1204 and :1548) plus
        // a file-local helper in PropEntityModule_wQ_05.cpp -- four copies of one predicate
        // inside one subsystem, which is the divergence gotcha 7 exists to stop. Folding those
        // four onto this method belongs to their own files' owners.
        bool IsOverheadSign() const
        {
            return ( muSceneUriId == 500950u )      // 0x7A4D6
                || ( muSceneUriId == 500930u )      // 0x7A4C2
                || ( muSceneUriId == 506050u );     // 0x7B8C2
        }

        // DWARF BrnPhysicsPropTypeData.h:101. A prop is smashable iff it has parts to shed.
        // Attested by the X360 at the inlined call site in
        // PropEntityInstance::InitialiseFromData @0x822B80E8:
        //   `if ( *(type + 93) != 0 ) *(this + 74) |= 8u;`   (93 == 0x5D == muNumberOfParts)
        bool IsSmashable() const        { return muNumberOfParts > 0; }

        // DWARF BrnPhysicsPropTypeData.h:107, header-inline like its siblings: ARTIST keeps the copy 0x822A1A00 for its two
        // callers, and SetupAndValidatePropContact keeps the contact's normal in a register over its call (0x82628820).
        bool IsLamppost() const
        {
            return muSceneUriId == 0x50F5Bu ||
                   muSceneUriId == 0x68984u ||
                   muSceneUriId == 0x689BDu ||
                   muSceneUriId == 0x68AE4u ||
                   muSceneUriId == 0x689C4u ||
                   muSceneUriId == 0x689CBu ||
                   muSceneUriId == 0x6894Cu ||
                   muSceneUriId == 0x68964u;
        }

        // DWARF BrnPhysicsPropTypeData.h:118 / :122, header-inline (no ARTIST copy). PropManager::
        // CreateContactEvent 0x825A53A0 reads the scene id (+0x58, muSceneUriId) once per test:
        // 0x60B2B (396075) is the smash gate; 0x68894 (428180) and 0x68878 (428152) are the billboards
        // (`ori r11,r11,0xb2b` / `0x8894` / `0x8878` after `lis 6`).
        bool IsSmashGate() const        { return muSceneUriId == 396075u; }
        bool IsBillboard() const
        {
            return ( muSceneUriId == 428180u )
                || ( muSceneUriId == 428152u );
        }

        // ⭐ NEW 2026-08-18 (wave Q round 2). DWARF BrnPhysicsPropTypeData.h:110 --
        //     `bool HACKShouldMoveComOffset() const;`   (no parameters)
        // The X360 emits NO out-of-line symbol; it inlines the helper, and the DWARF records
        // the call INSIDE its caller (references/DecFIGS/dwarfdump/_compile/
        // BrnEntityModuleUnity.cpp:1311 lists it in PropEntityModule::GetDesiredState's body,
        // and dwarfdump/GameSource/Physics/PropManager/BrnPropManager.cpp:277/2069/2073 list
        // three more inlined call sites). Reversed out here rather than left as bare hex
        // literals in each caller -- AGENTS.md "UNDO COMPILER OPTIMIZATIONS / Inlining
        // reversal", and four copies of the same magic pair is exactly the divergence risk
        // gotcha 7 exists to stop.
        //
        // MEASURED at GetDesiredState 0x822A9428..0x822A9460:
        //     lwz    r11, 0x58(type)     ; muSceneUriId
        //     ori    r9, r10, 0x894C     ; 0x6894C == 428364
        //     cmplw  r11, r9 ; beq -> 1
        //     ori    r9, r9,  0x8964     ; 0x68964 == 428388
        //     cmplw  r11, r9 ; bne -> 0
        //     clrlwi r11, r11, 24        ; truncate to a bool RETURN VALUE -- the signature of
        //                                ; an inlined bool-returning accessor, not an inline ||
        //     cmplwi r11, 0 ; beqlr
        // The declaration taking no parameter is what says the speed test is the CALLER's, not
        // part of this helper -- exactly the shape of the asm above.
        //
        // Cross-check (not the grounding): both ids are also two of IsLamppost's eight
        // (BrnPhysicsPropTypeData.cpp:31-32), i.e. these are two lamppost types that get a
        // shifted centre of mass. Header-inline because the console emits no body, matching
        // IsSmashable/IsTrafficLight above rather than the out-of-line IsLamppost.
        bool HACKShouldMoveComOffset() const
        {
            return ( muSceneUriId == 428364u )      // 0x6894C
                || ( muSceneUriId == 428388u );     // 0x68964
        }

        // The luIndex-th whole-prop collision volume / part descriptor. Both tables are
        // contiguous runs from the stored base (proven over every record in the shipped
        // resource), which is what the console's `base + 96*i` / `base + 48*i` amounts to.
        ::rw::collision::Volume* GetCollisionVolume(u32 luIndex) const
        {
            return maCollisionVolumes + luIndex;
        }
        const PropPartTypeData* GetPartVolumeGroups() const { return maParts; }
        const PropPartTypeData* GetParts() const            { return maParts; }

        // DWARF BrnPhysicsPropTypeData.h:85/:88. ARTIST holds no symbol for either: both are inlined into
        // PropPhysicsDataHeader::FixUp/FixDown (the two relocations at console +0x3C/+0x40 in that body), so the bodies are
        // header-inline, through the RwPtr helpers. NOTE they relocate this record's own slots ONLY -- the header
        // separately walks mapVolumeTypes and calls FixableVolume::FixUp, so the volumes are not double-relocated
        // through here. Neither slot is null-checked: the console adds the base unconditionally, and a prop type with
        // no parts carries the bake tool's uninitialised sentinel (0xFDD1F800 in the shipped resource, 191 of 219
        // records) in maParts rather than null; the rebased garbage is never dereferenced (the part loops are bounded
        // by the count).
        // ARTIST reads the base once for both slots (`lwz r8, 0(r4)` ahead of the two loads).
        void FixUp(const ::rw::Resource& lrBaseResource)
        {
            void* lpBase = lrBaseResource.GetMemoryResource();
            maCollisionVolumes = ::rw::RwPtrAddBasePtr(maCollisionVolumes, lpBase);
            maParts = ::rw::RwPtrAddBasePtr(maParts, lpBase);
        }
        void FixDown(const ::rw::Resource& lrBaseResource)
        {
            void* lpBase = lrBaseResource.GetMemoryResource();
            maCollisionVolumes = ::rw::RwPtrSubtractBasePtr(maCollisionVolumes, lpBase);
            maParts = ::rw::RwPtrSubtractBasePtr(maParts, lpBase);
        }

        static void _AssertLayout();

        // DWARF declares PropTypeData a struct with public data members (BrnPhysicsPropTypeData.h:51,
        // :124..): callers read them directly, e.g. PropCellManager::CanAddPartVolumes' signed
        // loop over the uint8_t muNumberOfParts (cmpwi/ble at 0x822A9FB0).
    public:
        Vector3                  mJointLocator;        // console +0x00
        Vector3                  mCOMOffset;           // console +0x10
        Vector3                  mInertia;             // console +0x20
        CgsResource::ID          mResourceId;          // console +0x30 (u64)
        f32                      mfMass;               // console +0x38
        ::rw::collision::Volume* maCollisionVolumes;   // native +0x3C
        PropPartTypeData*        maParts;              // native +0x40
        f32                      mfSphereRadius;       // native +0x44
        f32                      mfMaxJointAngleCos;   // native +0x48
        f32                      mfLeanThreshold;      // native +0x4C
        f32                      mfMoveThreshold;      // native +0x50
        f32                      mfSmashThreshold;     // native +0x54
        u32                      muSceneUriId;         // native +0x58
        u8                       muMaxState;           // native +0x5C
        u8                       muNumberOfParts;      // native +0x5D
        u8                       muNumberOfVolumes;    // native +0x5E
        u8                       mu8JointType;         // native +0x5F
        u8                       mu8ExtraTypeInfo;     // native +0x60
    };

    // Native ARTIST resource layout. FixUp/FixDown use the pointer slots at
    // PropTypeData +0x3C/+0x40 and PropPartTypeData +0x24; UpdateInstance uses
    // the 48-byte part stride. Vector3 alignment supplies the native tail alignment.
    inline void PropPartTypeData::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, mOffset) == 0x0), "PropPartTypeData::mOffset @0x0");
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, mInertia) == 0x10), "PropPartTypeData::mInertia @0x10");
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, mfMass) == 0x20), "PropPartTypeData::mfMass @0x20");
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, maCollisionVolumes) == 0x24), "PropPartTypeData::maCollisionVolumes @0x24");
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, mfSphereRadius) == 0x28), "PropPartTypeData::mfSphereRadius @0x28");
        CGS_STATIC_ASSERT((offsetof(PropPartTypeData, muNumberOfVolumes) == 0x2C), "PropPartTypeData::muNumberOfVolumes @0x2C");
        CGS_STATIC_ASSERT((sizeof(Vector3) == 16), "native Vector3 size");
        CGS_STATIC_ASSERT((sizeof(::rw::collision::Volume) == 96), "native collision Volume size");
        CGS_STATIC_ASSERT((sizeof(PropPartTypeData) == 48), "native part stride");
        CGS_STATIC_ASSERT((__alignof(PropPartTypeData) == 16), "native part alignment");
    }

    inline void PropTypeData::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mJointLocator) == 0x0), "PropTypeData::mJointLocator @0x0");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mCOMOffset) == 0x10), "PropTypeData::mCOMOffset @0x10");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mInertia) == 0x20), "PropTypeData::mInertia @0x20");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mResourceId) == 0x30), "PropTypeData::mResourceId @0x30");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfMass) == 0x38), "PropTypeData::mfMass @0x38");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, maCollisionVolumes) == 0x3C), "PropTypeData::maCollisionVolumes @0x3C");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, maParts) == 0x40), "PropTypeData::maParts @0x40");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfSphereRadius) == 0x44), "PropTypeData::mfSphereRadius @0x44");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfMaxJointAngleCos) == 0x48), "PropTypeData::mfMaxJointAngleCos @0x48");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfLeanThreshold) == 0x4C), "PropTypeData::mfLeanThreshold @0x4C");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfMoveThreshold) == 0x50), "PropTypeData::mfMoveThreshold @0x50");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mfSmashThreshold) == 0x54), "PropTypeData::mfSmashThreshold @0x54");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, muSceneUriId) == 0x58), "PropTypeData::muSceneUriId @0x58");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, muMaxState) == 0x5C), "PropTypeData::muMaxState @0x5C");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, muNumberOfParts) == 0x5D), "PropTypeData::muNumberOfParts @0x5D");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, muNumberOfVolumes) == 0x5E), "PropTypeData::muNumberOfVolumes @0x5E");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mu8JointType) == 0x5F), "PropTypeData::mu8JointType @0x5F");
        CGS_STATIC_ASSERT((offsetof(PropTypeData, mu8ExtraTypeInfo) == 0x60), "PropTypeData::mu8ExtraTypeInfo @0x60");
        CGS_STATIC_ASSERT((sizeof(PropTypeData) == 112), "native prop stride");
        CGS_STATIC_ASSERT((__alignof(PropTypeData) == 16), "native prop alignment");
    }
}
}
