#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/BrnPropEntityInstance.h
//
// BrnWorld::PropEntityInstance / PropPartEntityInstance / InstanceIndex and the
// PropEntityRotationParams record + EPropState enum.
//
// Reconstructed from the DecFIGS DWARF (member names/types/order, X360-gated) and
// verified field-by-field against the BURNOUT_X360_ARTIST.XEX asm for the
// PropZoneManager TU that embeds these types by value:
//   - PropEntityInstance: mWorldTransform@0 (Matrix44Affine,64B), muInstanceID@64,
//     muTypeId@68(u16), mu16ZoneIndex@70, mu16PartsIndex@72, mu8Flags@74,
//     mi8RotationParamsIndex@75, mu8PhysicsIndex@76, mu8State@77, mu8NextState@78.
//     The asm reads exactly these offsets (e.g. RemovePropFromScene `lhz r,0x46(prop)`
//     == mu16ZoneIndex@70; RemovePropFromSim `lbz r,0x4D(prop)` == mu8State@77;
//     UnloadZone `lbz ...,74` == mu8Flags, `lbz ...,75` == mi8RotationParamsIndex).
//     sizeof == 80 (16-aligned, Matrix44Affine forces alignas(16)).
//   - PropPartEntityInstance: mWorldTransform@0, muTypeId@64, muPartId@66,
//     mu16ZoneIndex@68, mu8PhysicsIndex@70, mbPhysical@71. sizeof == 80.
//     (UpdateInstance writes `*(part+66)=muPartId`, `*(part+70)=physIndex`,
//     `*(part+71)=mbPhysical`.)
//   - InstanceIndex: a packed { isPart, index } pair the older LegacySrc layout kept
//     in the manager. The shipped X360 build no longer stores a per-instance index
//     table in PropZoneManager (it derives prop/part slots from zone start indices),
//     so InstanceIndex is kept here only as the small helper the GetProp/GetPart
//     accessors used; it is not embedded by the X360 PropZoneManager layout.
//
// Method DECLARATIONS are gated on the X360 ledger (each Class::Fn the recon calls or
// the DWARF attests for this build). Bodies belong to their own TUs; the per-TU
// compile gate needs only the declarations.
#include "types.hpp"
#include "BrnCommonTypes.h"   // Matrix44Affine
// PropInstanceData now has a real home (the DWARF one, alongside BrnPhysicsPropZoneData.h);
// include it rather than forward-declaring, so every consumer of this header reads the
// serialised record through its named members instead of raw offsets.
#include "SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h"   // as in LegacySrc
#include "SharedClasses/Physics/Props/BrnPhysicsPropInstanceData.h"
#include "SharedClasses/Physics/Props/BrnPropEntityID.h"          // PropEntityID (InitialiseFromData takes it by value)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"       // CGS_ASSERT_AT
#include "rw/math/vpu/matrix44affine_operation.h"                 // vpu::TransformVector

// PropTypeData stays a pointer-only forward declaration here: it is reached only through
// a `const PropTypeData*` parameter, and its own header carries a much larger dependency
// tail (rw::collision::Volume et al.).
namespace BrnPhysics { namespace Props { class PropTypeData; } }

namespace BrnWorld
{
    struct PropEntityID;   // packed entity id (declared in the entity-types TU)

    // BrnPropEntityInstance.h:35 (DWARF) -- the prop simulation state machine.
    enum EPropState
    {
        E_NON_PHYSICAL                   = 0,
        E_STATIC                         = 1,
        E_LEANING                        = 2,
        E_PHYSICAL_WITH_EXTRA_COM_OFFSET = 3,
        E_PHYSICAL                       = 4,
        E_MOVED                          = 5,
        E_SMASHED                        = 6,
        E_STATE_COUNT                    = 7
    };

    // mu8Flags bit indices / masks (DWARF BrnPropEntityInstance.h:232-260).
    static const u16 KU_PHYSICS_ENABLED_FLAG_INDEX   = 0;
    static const u16 KU_ADDED_TO_SCENE_FLAG_INDEX    = 1;
    static const u16 KU_ADDED_TO_CONTACT_GEN_FLAG_INDEX = 2;
    static const u16 KU_SMASHABLE_FLAG_INDEX         = 3;
    static const u16 KU_ANIMATED_DIRECTION           = 4;
    static const u16 KU_MOVED_FLAG_INDEX             = 5;
    static const u16 KU_LAMPPOST_FLAG_INDEX          = 6;

    static const u8 KU_PHYSICS_ENABLED_BIT     = 1;
    static const u8 KU_ADDED_TO_SCENE_BIT      = 2;   // mu8Flags & 2 -> in scene
    static const u8 KU_ADDED_TO_CONTACT_GEN_BIT = 4;  // mu8Flags & 4 -> in contact gen
    static const u8 KU_SMASHABLE_BIT           = 8;
    static const u8 KU_ANIMATED_DIRECTION_BIT  = 16;
    static const u8 KU_MOVED_BIT               = 32;
    static const u8 KU_LAMPPOST_BIT            = 64;

    // BrnPropEntityInstance.h:48 (DWARF) -- per-prop animated-rotation parameters.
    struct PropEntityRotationParams
    {
        s16 miPropIndex;   // :50
        s8  mnRotSpeed;    // :51
        u8  muMinAngle;    // :52
        u8  muMaxAngle;    // :53
    };

    // BrnPropEntityInstance.h:57 (DWARF) -- one loaded prop instance.
    struct CGS_ALIGN(16) PropEntityInstance
    {
    public:
        // Lifecycle / queries the X360 ledger attests (bodies in this type's own TU).
        void Construct();
        bool Prepare();
        bool Release();
        void Destruct();

        // @ 0x822B80E8. Fill this slot from its loaded PropInstanceData record + shared
        // PropTypeData descriptor (zone/flags/transform/instance id + rotation-params range).
        void InitialiseFromData(const BrnPhysics::Props::PropInstanceData* lpInstanceData,
                                const BrnPhysics::Props::PropTypeData*     lpTypeData,
                                PropEntityID                               liEntityID,
                                u16                                        lu16ZoneIndex,
                                s32                                        liRotationParamsIndex);

        u16 GetZone() const { return mu16ZoneIndex; }                 // inline at 0x822F3CF8
        u32 GetTypeId() const { return muTypeId; }
        u32 GetInstanceID() const { return muInstanceID; }            // inline at 0x822F3D7C
        void SetTypeId(u16 luTypeId)           { muTypeId = luTypeId; }                             // DWARF :110; inline at 0x822F36A4
        u16 GetFirstPartIndex() const { return mu16PartsIndex; }
        void SetIndexOfParts(s32 liIndex)      { mu16PartsIndex = static_cast<u16>(liIndex); }      // DWARF :117; inline at 0x822F3A34

        const Matrix44Affine& GetWorldTransform() const { return mWorldTransform; }   // inline at 0x822F3B9C
        Matrix44Affine&       GetWorldTransform() { return mWorldTransform; }

        EPropState GetState() const;
        void       SetState(EPropState leState);
        // ⭐ BODIED 2026-08-18 (wave Q round 2) in BrnPropEntityInstance.cpp. Both were
        // declared-only while PropEntityModule_wQ_05.cpp already called them four times.
        // Fold-only on the console (no out-of-line symbol); folds at 0x822FA714 / 0x822DB2B8
        // (get, assert line 677) and 0x822FA84C / 0x822DB340 (set, assert line 690).
        EPropState GetNextState() const;
        void       SetNextState(EPropState leState);

        bool IsPhysical() const;     // mu8State == E_PHYSICAL
        bool IsSmashable() const { return (mu8Flags & KU_SMASHABLE_BIT) != 0; }   // DWARF :161; inline at 0x822EF188
        bool HasMoved() const    { return (mu8Flags & KU_MOVED_BIT) != 0; }       // DWARF :165; inline at 0x822F1540
        void SetMovedTrue()      { mu8Flags |= KU_MOVED_BIT; }                    // DWARF :168; inline at 0x822F1550
        bool IsSmashed() const;      // 0x822B82C8
        // ⚠️ IsAnimated / IsLamppost are DECLARED-ONLY: no body anywhere in
        // the tree and no X360 out-of-line symbol either, because the console folds each of
        // them at every use site (the committed callers read mu8Flags /
        // mi8RotationParamsIndex directly). Body them from a measured fold, not from the name.
        bool IsAddedToScene() const { return (mu8Flags & KU_ADDED_TO_SCENE_BIT) != 0; }   // inline at 0x82303A2C
        // ⭐ BODIED 2026-08-18 (wave Q round 3) in BrnPropEntityInstance.cpp. DWARF
        // BrnPropEntityInstance.h:151. Also fold-only (no X360 symbol); its fold is MEASURED at
        // ProcessContacts 0x822FAAF8 as `lbz 0x4A(prop) ; rlwinm 0,29,29`, i.e.
        // mu8Flags & KU_ADDED_TO_CONTACT_GEN_BIT, with no tripwire.
        bool IsAddedToContactGen() const { return (mu8Flags & KU_ADDED_TO_CONTACT_GEN_BIT) != 0; }

        // DWARF :123..:213, header-inline; each is folded into its callers.
        void EnablePhysics()             { mu8Flags |= KU_PHYSICS_ENABLED_BIT; }                 // :123
        bool IsPhysicsEnabled() const    { return (mu8Flags & KU_PHYSICS_ENABLED_BIT) != 0; }    // :129; 0x822DFFC0
        void SetAddedToSceneTrue()       { mu8Flags |= KU_ADDED_TO_SCENE_BIT; }                  // :134; 0x822E0298
        void SetAddedToSceneFalse()      { mu8Flags &= ~KU_ADDED_TO_SCENE_BIT; }                 // :137; 0x822E0C74
        void SetAddedToContactGenTrue()  { mu8Flags |= KU_ADDED_TO_CONTACT_GEN_BIT; }            // :145; 0x822DF7F0
        void SetAddedToContactGenFalse() { mu8Flags &= ~KU_ADDED_TO_CONTACT_GEN_BIT; }           // :148; 0x822C6368
        void SetSmashableTrue()          { mu8Flags |= KU_SMASHABLE_BIT; }                       // :155
        void SetIsLamppostTrue()         { mu8Flags |= KU_LAMPPOST_BIT; }                        // :213
        // :197; 0x822DFF64..0x822DFF90.
        bool IsAddedToSim() const
        {
            return mu8State == E_STATIC || mu8State == E_LEANING || mu8State == E_PHYSICAL || mu8State == E_SMASHED;
        }
        bool IsAnimated() const { return mi8RotationParamsIndex != -1; }                 // 0x822C562C
        bool IsLamppost() const;

        s32 GetRotationParamsIndex() const { return mi8RotationParamsIndex; }   // inline at 0x82303B28
        // ⭐ BODIED 2026-08-18 (wave Q round 2) in BrnPropEntityInstance.cpp. DWARF :324.
        // Fold-only; MEASURED at ChangePropState 0x822EF818/0x822EF828 as a bare
        // `lbz rN, 0x4C(prop)` with no tripwire.
        s32 GetPhysicsIndex() const { return mu8PhysicsIndex; }
        void SetPhysicsIndex(s32 liIndex);

        // ⭐ WAVE Q KEYSTONE (2026-08-18). @0x822C5608 -- the per-frame swing step for ONE
        // animated prop (a gate, a barrier arm, a swinging sign). A real ledger function that
        // had no declaration anywhere; the ledger files it under the altivec.h catch-all
        // (an inlining artefact), but it is a member of THIS class and its only caller is
        // BrnWorld::PropZoneManager::UpdateAnimation @0x822DF4E8.
        //
        // SIGNATURE is DWARF BrnPropEntityInstance.h:219 --
        //     void Update(float_t, const PropEntityRotationParams *);
        // -- and the call site agrees exactly: `mr r5, r31 ; fmr f1, f31 ; mr r3, r30`, i.e.
        // r3 this, f1 the timestep, r5 the rotation params. r4 is never written because the
        // FLOAT CONSUMES ITS GPR SLOT and leaves it unused (the same rule that reconciles this
        // class's UpdateConstraints, whose r4 is likewise dead -- Hex-Rays renders both as a
        // phantom leading `int` parameter).
        //
        // The body's first act is `if ( mi8RotationParamsIndex == -1 ) assert("IsAnimated()")`
        // (BrnPropEntityInstance.cpp:254); it then derives the frame's angular speed from
        // mnRotSpeed, calls UpdateConstraints + CalculateEaseInSpeedModulation when the swing
        // is bounded, rebuilds mWorldTransform around the axis selected by mnRotSpeed's top
        // two bits, and re-orthonormalises it (rw::math::vpu::OrthoNormalize3x3 @0x82203B28).
        void Update(f32 lfTimeStep, const PropEntityRotationParams* lpRotationParams);

    private:
        // @ 0x822A9D38 -- ease curve slowing an animated prop near its swing limits.
        f32 CalculateEaseInSpeedModulation(f32 lfTrueAngle, f32 lfMinAngle, f32 lfMaxAngle);
        // @ 0x822A9A30 -- re-evaluate swing limits + flip the animated-direction bit at an end stop.
        f32 UpdateConstraints(f32 lfAngularSpeed, f32* lpTrueAngle, f32* lpMinAngle, f32* lpMaxAngle,
                              const PropEntityRotationParams* lpRotationParams);

    public:
        // ---- DWARF-faithful layout (offsets asm-verified for this TU) ----
        Matrix44Affine mWorldTransform;        // +0   (64B, 16-aligned)
        u32            muInstanceID;           // +64
        u16            muTypeId;               // +68
        u16            mu16ZoneIndex;          // +70  zone id (asm: lhz 0x46)
        u16            mu16PartsIndex;         // +72  first part slot
        u8             mu8Flags;               // +74  KU_*_BIT mask
        s8             mi8RotationParamsIndex; // +75  -1 == none
        u8             mu8PhysicsIndex;        // +76
        u8             mu8State;               // +77  EPropState
        u8             mu8NextState;           // +78
        u8             mu8Pad0;                // +79  -> sizeof 80
    };
    CGS_STATIC_ASSERT((sizeof(PropEntityInstance) == 80), "PropEntityInstance sizeof 80");

    // The accessors below carry this header's own assert lines (:369 .. :726), so the original defined them here; ARTIST keeps
    // one copy of each at the addresses given.
#define CGS_ARTIST_BRNPROPENTITYINSTANCE_H "..\\..\\..\\GameSource\\World\\EntityModules\\PropEntityModule\\BrnPropEntityInstance.h"
    // @ 0x822A1A98. Default-construct a loaded prop slot: identity world transform, and
    // every scalar field cleared (rotation-params index defaults to -1 == "none"). Note the
    // X360 body leaves muInstanceID (+64) and mu16PartsIndex (+72) untouched -- they are
    // filled by InitialiseFromData / the zone loader afterwards.
    inline void PropEntityInstance::Construct()
    {
        // Store order from 0x822A1B0C..0x822A1B58.
        mu8NextState           = E_NON_PHYSICAL;
        muTypeId               = 0;
        mu16ZoneIndex          = 0;
        mWorldTransform.SetIdentity();
        mu8Flags               = 0;
        mu8State               = E_NON_PHYSICAL;
        mi8RotationParamsIndex = -1;
        mu8PhysicsIndex        = 0;
    }

    // @ 0x822B80E8. Populate this prop instance from its loaded PropInstanceData record and
    // the shared PropTypeData descriptor. Sets the zone index, seeds mu8Flags from the
    // instance-data flags (physics / smashable / lamppost), composes the world transform
    // about the type's centre of mass, copies the instance id / type id, and range-checks
    // the rotation-params index.
    //
    // The PropEntityID argument is passed for the caller's entity-id bookkeeping; the X360
    // body derives the stored instance/type ids from the PropInstanceData record instead and
    // never reads liEntityID, so it is intentionally unused here.
    //
    // Every read below goes through a named member of the real serialised record
    // (BrnPhysicsPropInstanceData.h) -- the earlier raw `(const u8*)lpInstanceData + 0x40`
    // pokes are gone, and so are the two PropTypeData ones (+0x10 / +0x5D).
    inline void PropEntityInstance::InitialiseFromData(const BrnPhysics::Props::PropInstanceData* lpInstanceData,
                                                const BrnPhysics::Props::PropTypeData*     lpTypeData,
                                                PropEntityID                               /*liEntityID*/,
                                                u16                                        lu16ZoneIndex,
                                                s32                                        liRotationParamsIndex)
    {
        mu16ZoneIndex = lu16ZoneIndex;
        muTypeId = static_cast<u16>(lpInstanceData->GetTypeID());
        mu8Flags = 0;
        if ((lpInstanceData->GetFlags() & BrnPhysics::Props::KI_PROP_FLAG_DISABLEPHYSICS) == 0)
        {
            EnablePhysics();
        }

        // The translation moves to the type's centre of mass (0x822B8134..0x822B8198).
        mWorldTransform = lpInstanceData->GetWorldTransform();
        mWorldTransform.Pos() += rw::math::vpu::TransformVector(lpTypeData->mCOMOffset, mWorldTransform);

        muInstanceID = lpInstanceData->GetInstanceID();

        if (lpTypeData->IsSmashable())
        {
            SetSmashableTrue();
        }

        if (lpTypeData->IsLamppost())
        {
            SetIsLamppostTrue();
        }

        mu8State = E_NON_PHYSICAL;

        CGS_ASSERT_AT(liRotationParamsIndex >= -1, "liRotationParamsIndex >= -1", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 369);
        CGS_ASSERT_AT(liRotationParamsIndex < 127, "liRotationParamsIndex < 127", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 370);
        CGS_ASSERT_AT(liRotationParamsIndex < 100,
                   "liRotationParamsIndex < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PROPS_TO_UPDATE )", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 371);

        // ARTIST tests the member before it is assigned (0x822B825C; the store is at 0x822B82B8).
        CGS_ASSERT_AT((mi8RotationParamsIndex == -1) || lpInstanceData->IsAnimated(),
                   "(mi8RotationParamsIndex == -1) || lpInstanceData->IsAnimated()", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 372);

        mi8RotationParamsIndex = static_cast<s8>(liRotationParamsIndex);
        mu8NextState           = E_NON_PHYSICAL;
    }

    // @ 0x822B82C8. True once the prop has broken up (state >= E_SMASHED). branchless in the
    // X360 (subfc/subfe carry trick) -> a plain unsigned compare here.
    inline bool PropEntityInstance::IsSmashed() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 653 /* ARTIST 0x822B82F0 */);

        return mu8State >= E_SMASHED;
    }

    // @ 0x822B8338. True when the prop is in the plain physical state (state == E_PHYSICAL).
    inline bool PropEntityInstance::IsPhysical() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 653 /* ARTIST 0x822B8360 */);

        return mu8State == E_PHYSICAL;
    }

    // @ 0x822A1B68. The one accessor the X360 kept out of line -- because of the range
    // tripwire (asm: `lbz r11,0x4D(r3); cmplwi r11,7; blt ...` then the
    // BeginAssert/FireAssert("mu8State < E_STATE_COUNT", BrnPropEntityInstance.h, 653)/
    // EndAssert triple), after which it returns the same byte.
    inline EPropState PropEntityInstance::GetState() const
    {
        CGS_ASSERT_AT(mu8State < E_STATE_COUNT,
            "mu8State < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 653 /* ARTIST 0x822A1B90 */);

        return static_cast<EPropState>(mu8State);
    }

    // @ 0x822A1BC0. Set the prop's simulation state (range-checked against E_STATE_COUNT).
    inline void PropEntityInstance::SetState(EPropState leState)
    {
        CGS_ASSERT_AT(leState < E_STATE_COUNT,
            "leState < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 666 /* ARTIST 0x822A1BEC */);

        mu8State = static_cast<u8>(leState);   // +77
    }

    inline EPropState PropEntityInstance::GetNextState() const
    {
        CGS_ASSERT_AT(mu8NextState < E_STATE_COUNT, "mu8NextState < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 677);
        return static_cast<EPropState>(mu8NextState);
    }

    inline void PropEntityInstance::SetNextState(EPropState leState)
    {
        CGS_ASSERT_AT(leState < E_STATE_COUNT, "leState < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 690);
        mu8NextState = static_cast<u8>(leState);   // +78
    }

    // @ 0x822A1C20. Assign the prop's slot in the physics pool (0 .. KU_MAX_PHYSICAL_PROPS-1).
    inline void PropEntityInstance::SetPhysicsIndex(s32 liPhysicsIndex)
    {
        CGS_ASSERT_AT(liPhysicsIndex >= 0,
            "liPhysicsIndex >= 0", CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 725 /* ARTIST 0x822A1C4C */);
        CGS_ASSERT_AT(liPhysicsIndex < 15,
            "liPhysicsIndex < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PHYSICAL_PROPS )",
                CGS_ARTIST_BRNPROPENTITYINSTANCE_H, 726 /* ARTIST 0x822A1C70 */);

        mu8PhysicsIndex = static_cast<u8>(liPhysicsIndex);   // +76
    }
#undef CGS_ARTIST_BRNPROPENTITYINSTANCE_H

    // BrnPropPartEntityInstance.h:33 (DWARF) -- one loaded prop *part* instance.
    struct CGS_ALIGN(16) PropPartEntityInstance
    {
    public:
        // Inline in LoadProp (0x822F3AA8..0x822F3B6C), its only user; no build keeps a copy.
        void Construct()
        {
            mWorldTransform.SetIdentity();
            muTypeId      = 0;
            mu16ZoneIndex = 0;
            mbPhysical    = false;
        }
        bool Prepare();
        bool Release();
        void Destruct();

    public:
        Matrix44Affine mWorldTransform;  // +0
        u16            muTypeId;          // +64
        u16            muPartId;          // +66
        u16            mu16ZoneIndex;     // +68
        u8             mu8PhysicsIndex;   // +70
        bool           mbPhysical;        // +71
        u8             mu8Pad0[8];        // +72 -> sizeof 80
    };
    CGS_STATIC_ASSERT((sizeof(PropPartEntityInstance) == 80), "PropPartEntityInstance sizeof 80");

    // LegacySrc InstanceIndex helper (kept for GetProp/GetPart shape; not embedded by
    // the shipped X360 PropZoneManager layout). A packed { isPart, index } pair.
    struct InstanceIndex
    {
        void Construct(bool lbIsPart, u16 luIndex)
        {
            mu16IsPartFlag = lbIsPart ? 1 : 0;
            mu16Index = luIndex;
        }
        u16  GetIndex() const          { return mu16Index; }
        void SetIndex(u16 luIndex)     { mu16Index = luIndex; }
        bool IsPart() const            { return mu16IsPartFlag == 1; }
        void SetIsPart(bool lbIsPart)  { mu16IsPartFlag = lbIsPart ? 1 : 0; }

        u16 mu16IsPartFlag;
        u16 mu16Index;
    };
}
