// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/BrnPropZoneManager.cpp
//
// BrnWorld::PropZoneManager -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// This TU bodies the 11 X360-emitted functions of the prop zone manager (plus the one
// PropGraphicsManager accessor the X360 emitted out of line, Register):
//
//   PropGraphicsManager::Register              @ 0x822A9DE8
//   PropZoneManager::Construct                 @ 0x822F0568
//   PropZoneManager::LoadZone                  @ 0x822FC168
//   PropZoneManager::UnloadZone                @ 0x82303790
//   PropZoneManager::UpdateInstance            @ 0x822F0920
//   PropZoneManager::AddPropPartsToScene       @ 0x822F06A0
//   PropZoneManager::RemovePropFromScene       @ 0x822F0740
//   PropZoneManager::RemovePropPartsFromScene  @ 0x822F0880
//   PropZoneManager::RemovePropFromSim         @ 0x822F07E0
//   PropZoneManager::DeallocatePropInstancesBlock @ 0x822C5C40
//   PropZoneManager::DeallocatePartInstancesBlock @ 0x822C5E18
//
// Notes on faithfulness:
//   - The X360 build inlines CgsContainers::BitArray<N> bit math and the CgsDev::StrStream
//     "<<" debug-message construction at every call site. We restore the logical calls
//     (BitArray::IsBitSet/UnSetBit, CGS_ASSERT) -- the inlined assert message streams have
//     no run-time effect (the asserts only fire in dev builds), so they collapse to a plain
//     CGS_ASSERT with the original message text. This is the project's standard de-inlining.
//   - LoadZone's per-prop loop is 4x-unrolled by the compiler; re-rolled here into one for.
//   - UpdateInstance's transform-validity checks are emitted as inlined RwMath::IsValid /
//     vcmpgtfp SIMD lane tests; restored to IsValid(...) / scalar component comparisons.
// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PropZoneManager::GetRespawnType 0x822BC4D0): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#define CGS_ARTIST_BRNPROPENTITYINSTANCE_H_FILE "..\\..\\..\\GameSource\\World\\EntityModules\\PropEntityModule\\BrnPropEntityInstance.h"
#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS // ARTIST 0x822CA148 and 0x822CA0A8.
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropZoneManager.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/EntityModules/PropEntityModule/BrnPropZoneManager.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "SharedClasses/Physics/Props/BrnPropPhysicsDataHeader.h" // PropPhysicsDataHeader::GetType, PropTypeData
#include "SharedClasses/Physics/Props/BrnPropConstants.h"        // BrnPhysics::Props::KVF_PROP_FLOOR (NEW 2026-08-18)
#include "SharedClasses/Physics/Props/BrnPhysicsPropZoneData.h"   // PropZoneData, PropCellData, PropCellId
#include "SharedClasses/Physics/Props/BrnPhysicsPropInstanceData.h" // PropInstanceData (the 80B serialised record LoadProp reads)
#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"        // PropGraphics / PropPartGraphics (PropGraphicsManager table)
#include "GameSource/Physics/PropManager/SharedIO/BrnPropInputInterface.h" // PropInputInterface::RemoveAllPropsAndParts
#include "GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h"  // PropEntitySerialiser::GetStaticLayout / PropSerialiserFrame
#include "GameSource/World/EntityModules/PropEntityModule/BrnPropEntityModuleIO.h" // OutputBuffer_PreScene / _PostPhysics / _PrePhysics
#include "GameSource/World/EntityModules/PropEntityModule/SharedIO/BrnPropToTrafficInterface.h" // PropToTrafficInterface (SendTrafficLightRestoreEvents)
#include <vectorintrinsics.h>
#include "rw/math/vpu/matrix44affine_operation.h"   // rw::math::vpu::IsValid(Matrix44Affine), the RwMath::IsValid asserts
#define CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/PropEntityModule/BrnPropZoneManager.cpp"
#define CGS_ARTIST_FILE_CGSENTITYID_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityId.h"


namespace BrnWorld
{
    using BrnPhysics::Props::PropPhysicsDataHeader;
    using BrnPhysics::Props::PropTypeData;
    using BrnPhysics::Props::PropZoneData;
    using BrnPhysics::Props::PropCellData;
    using BrnPhysics::Props::PropCellId;
    using BrnPhysics::Props::PropInstanceData;

    // ========================================================================
    // Host layout tripwires (never called).
    // ------------------------------------------------------------------------
    // Deliberately NOT asserting the console byte offsets in the header banner: pointer
    // widening moves every one of them on x64 (see the banner's CONSOLE-vs-HOST warning).
    // What IS load-bearing is that the per-zone tables have the shapes the bodies index by
    // name, and that PropGraphicsManager's slot stride is the HOST stride (16 on x64), not
    // the console's 8 -- the old header banner claimed 8, which is why this pin exists.
    void PropZoneManager::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(((PropZoneManager*)0)->mauStartIndexOfZone)    == 2 * KU_MAX_ZONES), "mauStartIndexOfZone[500] u16");
        CGS_STATIC_ASSERT((sizeof(((PropZoneManager*)0)->mauNumberOfPropsInZone) == 2 * KU_MAX_ZONES), "mauNumberOfPropsInZone[500] u16");
        CGS_STATIC_ASSERT((sizeof(((PropZoneManager*)0)->mauStartIndexOfParts)   == 2 * KU_MAX_ZONES), "mauStartIndexOfParts[500] u16");
        CGS_STATIC_ASSERT((sizeof(((PropZoneManager*)0)->mauNumberOfPartsInZone) == 2 * KU_MAX_ZONES), "mauNumberOfPartsInZone[500] u16");
        // The pools the X360 addresses as `base + 80*index`: the stride must come from the
        // element type, and it does (both records are pinned at 80 by their own home).
        CGS_STATIC_ASSERT((sizeof(PropEntityInstance)     == 80), "prop pool stride 80");
        CGS_STATIC_ASSERT((sizeof(PropPartEntityInstance) == 80), "part pool stride 80");
        CGS_STATIC_ASSERT((sizeof(PropInstanceData)       == 80), "serialised prop record stride 80");
        // maRotationParams: the X360 strides it by 6 and writes +0/+2/+3/+4. Those four
        // field offsets are pointer-free, so they DO hold on the host.
        CGS_STATIC_ASSERT((offsetof(PropEntityRotationParams, miPropIndex) == 0), "rot params +0");
        CGS_STATIC_ASSERT((offsetof(PropEntityRotationParams, mnRotSpeed)  == 2), "rot params +2");
        CGS_STATIC_ASSERT((offsetof(PropEntityRotationParams, muMinAngle)  == 3), "rot params +3");
        CGS_STATIC_ASSERT((offsetof(PropEntityRotationParams, muMaxAngle)  == 4), "rot params +4");
    }

    void PropGraphicsManager::_AssertLayout()
    {
        // HOST-sized, not console-sized: the reference slot is { pointer, u8 } padded to
        // the pointer's alignment, i.e. 2 * sizeof(void*) (16 on x64, 8 on the X360). All
        // indexing goes through maPropGraphicsReferences[type], so this stride is whatever
        // the host compiler picks -- these pins just make that explicit and stop anyone
        // reintroducing the "8-byte slot" console constant.
        CGS_STATIC_ASSERT((offsetof(PropGraphicsReference, mpPropGraphics) == 0),               "graphics ref slot +0");
        CGS_STATIC_ASSERT((offsetof(PropGraphicsReference, mu8RefCount)    == sizeof(void*)),   "refcount right after the pointer");
        CGS_STATIC_ASSERT((sizeof(((PropGraphicsManager*)0)->maPropGraphicsReferences)
                      == KU_MAX_PROP_TYPES * sizeof(PropGraphicsReference)), "500 slots");
    }

    // ---- UpdateInstance displacement / world-floor thresholds ---------------------------
    // ⭐⭐ BOTH VALUES CORRECTED 2026-08-18 (wave Q round 2). Both constants used to carry a
    // FLAG saying the float "is NOT in .ida-exports (rodata at 0x82FAD840 is not dumped)" and
    // a placeholder magnitude. The claim was wrong about RECOVERABILITY, and both placeholders
    // were wrong about the value -- one by 15x, one by 50x. A per-address FUNCTION export
    // cannot show them because neither address is rodata at all: BOTH are .bss (sixteen zero
    // bytes in the image) filled at run time by unnamed dynamic initialisers. Read out of the
    // IDB with headless idat in this pass:
    //
    //   unk_82FAD840 <- initialiser @0x82C4B478:
    //       lis r11, flt_8200D4F8@ha ; lfs f0, flt_8200D4F8@l(r11)
    //       stfs f0,-0x10(r1) ; lvlx v0 ; vspltw v0,v0,0 ; stvx128 v0 -> unk_82FAD840
    //     flt_8200D4F8 == 0xC47A0000 == -1000.0f     (was modelled as -15000.0f)
    //
    //   unk_82FAD4D0 <- initialiser @0x82C4C2B8 (identical splat shape):
    //     flt_820147FC == 0x3F000000 ==     0.5f     (was modelled as 0.01f)
    //
    // Both are 4-lane splats of a single scalar, which is why a scalar models them exactly.
    //
    // unk_82FAD840 (read @0x822F0B90 here, and by PropEntityModule::ProcessPotentialContact-
    // WithPart @0x822EEE48 and ::ChangePropState @0x822EF5E8): the Y-position floor.
    // UpdateInstance computes `lbBelowWorldFloor = (KVF_PROP_FLOOR > pos.y)` to gate pulling a
    // frozen prop out of the scene. NOW HOMED at its DWARF address
    // (SharedClasses/Physics/Props/BrnPropConstants.h:176, `const VecFloat KVF_PROP_FLOOR`) and
    // used from there so the three consumers cannot drift apart again.
    //
    // unk_82FAD4D0 (read @0x822F150C, this function only): the per-axis threshold compared
    // against the ABSOLUTE VALUE OF THE INCOMING LINEAR VELOCITY -- NOT of the transform.
    //
    // ⭐ OPERAND CORRECTED 2026-08-19 (wave Q6 write-back audit). The previous revision of
    // this comment (and of the gate in UpdateInstance) said the compare was against
    // |lTransform| / the transform's first basis row. The asm says otherwise, unambiguously:
    //   0x822F0948  vmr128   v127, v1        ; v127 latches the FIRST VMX ARGUMENT
    //   0x822F1518  vandc128 v0,  v127, v0   ; |v127|   (v0 = the 0x80000000 sign mask)
    //   0x822F1524  vcmpgtfp. v0, v12, v13   ; |v127| > unk_82FAD4D0
    // lTransform arrives as a hidden POINTER in r5 (every one of its rows is reached with
    // `lvx128 v0, r0, r28` / `r28+0x10` / `+0x20` / `+0x30`), so v1 is not the transform: it
    // is the third source parameter, `Vector3 lLinearVelocity`. Its producer confirms it --
    // PropEntityModule::UpdateProps @0x822FB2A0 loads `lvx128 v1, r30, 0x40`, and
    // UpdatePropEvent::mLinearVelocity is at +0x40 (mAngularVelocity, which rides v2, is at
    // +0x50 and is never read by this function).
    // The old spelling was not merely a mislabel: a basis row of an orthonormal transform has
    // max|component| >= 1/sqrt(3) == 0.577 > 0.5, so the gate was TRUE for every prop on its
    // very first update and KU_MOVED_BIT was set unconditionally.
    // The lane bookkeeping around the compare is `vrlimi128 v12, v0, 1, 1`, which overwrites
    // the w lane with a copy of another lane -- i.e. it removes Vector3's undefined 4th
    // component from the test, leaving exactly "any of |x|,|y|,|z| exceeds the threshold".
    // 0.5 m/s, not the 0.01 the pre-round-2 placeholder assumed.
    // DWARF BrnPropZoneManager.cpp:675 `const VecFloat KVF_VELOCITY_FOR_MOVE` (the file's only VecFloat; its single reader is
    // UpdateInstance, 0x822F150C). A splat of flt_820147FC, filled by the dynamic initialiser 0x82C4C2B8 into 0x82FAD4D0.
    static const VecFloat KVF_VELOCITY_FOR_MOVE( 0.5f );

    // ========================================================================
    // PropGraphicsManager::Register @ 0x822A9DE8
    // ------------------------------------------------------------------------
    // Install a prop-graphics record under its own type id. The X360 reads the type id
    // from the FIRST word of the PropGraphics record (`lwz r30,0(r29)`), bounds-checks it
    // against KU_MAX_PROP_TYPES, then either bumps the slot's ref count (if already
    // populated) or installs the pointer with ref count 1. Always returns true.
    bool PropGraphicsManager::Register(const PropGraphics* lpPropGraphics)
    {
        CGS_ASSERT_AT(lpPropGraphics != 0, "lpPropGraphics", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 986);

        // X360 `lwz r30,0(r29)` -- the record's FIRST word is its prop type id. Read BY
        // NAME now that BrnPropGraphicsList.h homes the layout (muTypeId @ +0), replacing
        // the previous `*reinterpret_cast<const u32*>(lpPropGraphics)` offset-read.
        const u32 luType = lpPropGraphics->muTypeId;
        CGS_ASSERT_AT(luType < KU_MAX_PROP_TYPES,
                   "luType < BrnPhysics::Props::KU_MAX_PROP_TYPES", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 990);

        // ARTIST 0x822A9E64 and the PS3 body (0x129234) both store the record and a count of
        // one straight into the slot they tested: no second index computation, no helper call.
        PropGraphicsReference& lrReference = maPropGraphicsReferences[luType];
        if (lrReference.mpPropGraphics == 0)
        {
            lrReference.mpPropGraphics = lpPropGraphics;
            lrReference.mu8RefCount    = 1;
        }
        else
        {
            ++lrReference.mu8RefCount;
        }
        return true;
    }

    // ========================================================================
    // PropGraphicsManager::AddPropGraphics (DWARF BrnPropZoneManager.h:473)
    // ------------------------------------------------------------------------
    // DWARF-declared install helper. Register @0x822A9DE8 does not call it: ARTIST and the PS3
    // body (0x129234) store into the slot Register already indexed, so Register spells the
    // two stores itself. No ARTIST copy of this helper exists.
    void PropGraphicsManager::AddPropGraphics(const PropGraphics* lpPropGraphics)
    {
        CGS_ASSERT(lpPropGraphics != 0, "lpPropGraphics");

        const u32 luType = lpPropGraphics->muTypeId;
        CGS_ASSERT(luType < KU_MAX_PROP_TYPES, "luType < BrnPhysics::Props::KU_MAX_PROP_TYPES");

        PropGraphicsReference& lrReference = maPropGraphicsReferences[luType];
        lrReference.mpPropGraphics = lpPropGraphics;
        lrReference.mu8RefCount    = 1;
    }

    // ========================================================================
    // PropGraphicsManager::GetPropGraphics (DWARF BrnPropZoneManager.h:455)
    // ------------------------------------------------------------------------
    // The registered graphics record for a prop type, or null when nothing has registered
    // that type yet (an unpopulated slot holds a null pointer -- Register/AddPropGraphics
    // are the only writers, and Construct-time zeroing is the initial state).
    //
    // FLAG (shape-only attestation): the X360 emits no out-of-line body -- this accessor is
    // a header inline folded at its call sites -- so the DWARF gives the signature and the
    // member set gives the body. There is no invented policy here: the table maps type id
    // to slot, which is exactly what Register @0x822A9DE8 builds.
    const PropGraphicsManager::PropGraphics* PropGraphicsManager::GetPropGraphics(u32 luType) const
    {
        CGS_ASSERT_AT(luType < KU_MAX_PROP_TYPES, "luType < BrnPhysics::Props::KU_MAX_PROP_TYPES", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 1034);
        return maPropGraphicsReferences[luType].mpPropGraphics;
    }

    // ========================================================================
    // PropGraphicsManager::GetPropPartGraphics (DWARF BrnPropZoneManager.h:460)
    // ------------------------------------------------------------------------
    // The graphics record for one destructible part of a prop type. PropGraphics::mpParts
    // points at this prop's FIRST PropPartGraphics inside the list's part table (the parts
    // of a prop are stored contiguously, grouped by owning type -- BrnPropGraphicsList.h,
    // and PropGraphicsList::FixUp @0x8267DB38 rebases exactly that per-prop pointer), so
    // part n of the prop is mpParts[n].
    //
    // FLAG (shape-only attestation, as GetPropGraphics above): no out-of-line X360 body.
    const PropGraphicsManager::PropPartGraphics*
    PropGraphicsManager::GetPropPartGraphics(u32 luPropType, u32 luPropPartType) const
    {
        const PropGraphics* lpPropGraphics = GetPropGraphics(luPropType);
        if (lpPropGraphics == 0)
        {
            return 0;
        }
        return &lpPropGraphics->mpParts[luPropPartType];
    }

    // ========================================================================
    // PropZoneManager::Construct @ 0x822F0568
    // ------------------------------------------------------------------------
    // Reset every per-zone tracking array to "unloaded", zero the loaded-prop count,
    // wire the embedded PropCellManager's prop/part pool pointers to maProps/maParts,
    // clear the used-slot/respawn/rotation bit arrays, and Construct the traffic-light
    // restore list.
    void PropZoneManager::Construct()
    {
        mu16NumberOfLoadedProps = 0;

        for (u16 lZoneId = 0; lZoneId < KU_MAX_ZONES; ++lZoneId)
        {
            mauStartIndexOfZone[lZoneId]    = KU_UNLOADED_ZONE;
            mauNumberOfPropsInZone[lZoneId] = 0;
            mauStartIndexOfParts[lZoneId]   = KU_UNLOADED_ZONE;
            mauNumberOfPartsInZone[lZoneId] = 0;
        }

        mUsedRotationParams.Construct();
        mUsedRotationParams.UnSetAll();

        // Construct the embedded cell manager, handing it back-pointers into our prop/part
        // pools (the X360 inlines PropCellManager::Construct here -- it stores
        // mpaProps @ this+0x770 = this+2432 == &maProps[0], and
        // mpaPropParts @ this+0x774, zeroes miNumLoadedCells / the in-sim counters /
        // the in-scene counts, and clears mPhysicalProps/Parts).
        //
        // FINDING (offset reconciliation): the asm computes the stored mpaPropParts as
        // `this + 435968` (0x822F0568: `addis r7,r31,7; addi r7,r7,-0x5900` -> +0x6A700),
        // which is 96 bytes PAST the modelled maParts base (console +435872). The same
        // +offset shows in UpdateInstance's part addressing (`...+435888`). This 96-byte
        // console gap is a layout artifact of the shipped X360 part pool that the PC model
        // (which lays maParts out as a clean PropPartEntityInstance[] right after maProps,
        // and does NOT byte-match console offsets due to pointer widening -- see the .h
        // banner) does not reproduce. Semantically both the asm pointer and `&maParts[0]`
        // address the part pool base, so the faithful reconstruction passes &maParts[0]
        // (named, host-correct) rather than a raw `this+435968` offset hack. Documented,
        // not reproduced: closing the gap would require an un-attested padding member whose
        // size/meaning is not exercised by any bodied function in this pass.
        mCellManager.Construct(&maProps[0], &maParts[0]);

        maUsedProps.UnSetAll();
        maUsedParts.UnSetAll();
        // maDontRespawnProps / maRespawnDifferentProps are cleared per-zone span by Construct
        // (X360 memset(this+797424,0,680) and memset(this+798104,0,680) -- the two 5400-bit
        // arrays). UnSetAll clears the whole array, matching the zeroed span.
        maDontRespawnProps.UnSetAll();
        maRespawnDifferentProps.UnSetAll();

        mauTrafficLightsToRestore.Construct();
    }

    // ========================================================================
    // PropZoneManager::DeallocatePropInstancesBlock @ 0x822C5C40
    // ------------------------------------------------------------------------
    // Free the prop-pool slot a zone occupied: assert the block is a whole slot, derive
    // the slot index (start / KU_SIZE_OF_PROP_ZONE_SLOT), assert that slot is currently
    // marked used, then clear its used bit.
    void PropZoneManager::DeallocatePropInstancesBlock(u32 luStartOfBlock, u32 luSizeOfBlock)
    {
        CGS_ASSERT_AT(luSizeOfBlock < KU_MAX_PROP_INSTANCES_PER_ZONE,
                   "luSizeOfBlock < BrnPhysics::Props::KU_MAX_PROP_INSTANCES_PER_ZONE", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 650);
        CGS_ASSERT_AT(luStartOfBlock % KU_SIZE_OF_PROP_ZONE_SLOT == 0,
                   "luStartOfBlock % KU_SIZE_OF_PROP_ZONE_SLOT == 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 651);

        const u32 luSlotIndex = luStartOfBlock / KU_SIZE_OF_PROP_ZONE_SLOT;
        CGS_ASSERT_AT(maUsedProps.IsBitSet(luSlotIndex), "maUsedProps.IsBitSet(liSlotIndex)", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 653);
        maUsedProps.UnSetBit(luSlotIndex);
    }

    // ========================================================================
    // PropZoneManager::DeallocatePartInstancesBlock @ 0x822C5E18
    // ------------------------------------------------------------------------
    // The part-pool twin of the above (KU_SIZE_OF_PART_ZONE_SLOT slots, maUsedParts).
    void PropZoneManager::DeallocatePartInstancesBlock(u32 luStartOfBlock, u32 luSizeOfBlock)
    {
        CGS_ASSERT_AT(luSizeOfBlock < KU_MAX_PROP_PARTS_PER_ZONE,
                   "luSizeOfBlock < BrnPhysics::Props::KU_MAX_PROP_PARTS_PER_ZONE", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 669);
        CGS_ASSERT_AT(luStartOfBlock % KU_SIZE_OF_PART_ZONE_SLOT == 0,
                   "luStartOfBlock % KU_SIZE_OF_PART_ZONE_SLOT == 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 670);

        const u32 luSlotIndex = luStartOfBlock / KU_SIZE_OF_PART_ZONE_SLOT;
        CGS_ASSERT_AT(maUsedParts.IsBitSet(luSlotIndex), "maUsedParts.IsBitSet(liSlotIndex)", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 672);
        maUsedParts.UnSetBit(luSlotIndex);
    }

    // ========================================================================
    // PropZoneManager::IsZoneLoaded @ 0x822A4390
    // ------------------------------------------------------------------------
    // A zone is loaded iff its prop start index is not the unloaded sentinel.
    bool PropZoneManager::IsZoneLoaded(u16 lu16ZoneId) const
    {
        CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES,
            "luZoneIndex < BrnPhysics::Props::KU_MAX_ZONES",
                CGS_ARTIST_FILE, 645 /* ARTIST 0x822A43BC */);

        return mauStartIndexOfZone[lu16ZoneId] != KU_UNLOADED_ZONE;
    }

    // ========================================================================
    // PropZoneManager::GetNumberOfPropsInZone / GetNumberOfPartsInZone
    // ------------------------------------------------------------------------
    // DWARF BrnPropZoneManager.h:101/:105. Header inlines (the X360 folds the two `lhzx`
    // loads at every call site -- e.g. GetProp @0x822A41A8's own bounds assert loads
    // mauNumberOfPropsInZone the same way), so only the per-zone table read is attested.
    u32 PropZoneManager::GetNumberOfPropsInZone(u16 lu16ZoneId) const
    {
        CGS_ASSERT(lu16ZoneId < KU_MAX_ZONES, "luZoneId < BrnPhysics::Props::KU_MAX_ZONES");
        return mauNumberOfPropsInZone[lu16ZoneId];
    }

    u32 PropZoneManager::GetNumberOfPartsInZone(u16 lu16ZoneId) const
    {
        CGS_ASSERT(lu16ZoneId < KU_MAX_ZONES, "luZoneId < BrnPhysics::Props::KU_MAX_ZONES");
        return mauNumberOfPartsInZone[lu16ZoneId];
    }

    // ========================================================================
    // PropZoneManager::GetProp @ 0x822A41A8
    // ------------------------------------------------------------------------
    // Resolve (zone id, index-within-zone) to its prop-pool slot. Four tripwires, then the
    // slot address -- there is NO null return path in the shipped body.
    PropEntityInstance* PropZoneManager::GetProp(u16 lu16ZoneId, u32 luPropIndex)
    {
        CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES,
            "luZoneId < 500", CGS_ARTIST_FILE, 555 /* ARTIST 0x822A41D8 */);

        const u16 lu16StartIndex = mauStartIndexOfZone[lu16ZoneId];
        CGS_ASSERT_AT(lu16StartIndex != KU_UNLOADED_ZONE,
            "luStartIndex != KU_UNLOADED_ZONE",
                CGS_ARTIST_FILE, 558 /* ARTIST 0x822A420C */);

        CGS_ASSERT_AT(luPropIndex < mauNumberOfPropsInZone[lu16ZoneId],
            "luInstanceId < mauNumberOfPropsInZone[luZoneId]",
                CGS_ARTIST_FILE, 559 /* ARTIST 0x822A4240 */);


        const u32 luPoolIndex = lu16StartIndex + luPropIndex;
        CGS_ASSERT_AT(luPoolIndex < KU_MAX_LOADED_PROP_INSTANCES,
            "luStartIndex + luInstanceId < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES",
                CGS_ARTIST_FILE, 560 /* ARTIST 0x822A4268 */);


        return &maProps[luPoolIndex];
    }

    // ========================================================================
    // PropZoneManager::GetPart @ 0x822A4298
    // ------------------------------------------------------------------------
    // Resolve (zone id, prop-index-within-zone, part-index-within-prop) to its part-pool
    // slot. The X360 resolves the owning prop first (same start-index math as GetProp),
    // reads its first-part slot (`lhz r11, 0x9C8(r11)` == maProps[i].mu16PartsIndex) and
    // adds the part index -- so the part pool is indexed by the PROP's mu16PartsIndex, not
    // by the zone's part start index.
    PropPartEntityInstance* PropZoneManager::GetPart(u16 lu16ZoneId, u16 lu16PropIndex, u16 lu16PartIndex)
    {
        CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES,
            "luZoneId < BrnPhysics::Props::KU_MAX_ZONES",
                                      CGS_ARTIST_FILE, 600 /* ARTIST 0x822A42CC */);

        // u32, as the assert text names it (luStartIndex); ARTIST keeps it in r27.
        const u32 luStartIndex = mauStartIndexOfZone[lu16ZoneId];
        CGS_ASSERT_AT(luStartIndex != KU_UNLOADED_ZONE,
            "luStartIndex != KU_UNLOADED_ZONE",
                                      CGS_ARTIST_FILE, 603 /* ARTIST 0x822A4300 */);
        CGS_ASSERT_AT(lu16PropIndex < mauNumberOfPropsInZone[lu16ZoneId],
            "luPropIndex < mauNumberOfPropsInZone[luZoneId]",
                                      CGS_ARTIST_FILE, 604 /* ARTIST 0x822A4338 */);

        const PropEntityInstance& lrProp = maProps[luStartIndex + lu16PropIndex];
        return &maParts[lrProp.mu16PartsIndex + lu16PartIndex];
    }

    // ========================================================================
    // PropZoneManager::GetZone @ 0x822C5FF0 (24 insns)
    // ------------------------------------------------------------------------
    // The entity-id keyed zone lookup: owner tripwire, then the owning prop slot's zone
    // index. The X360 addresses it as `maProps_base(0x980) + 80*idx + 70`; here that is
    // the named member of the named slot, and the stride is sizeof(PropEntityInstance).
    //
    // Returned SIGNED: every caller sign-extends (`extsh`) and compares against -1, which
    // is how "this entity has no loaded zone" is spelled. (KU_UNLOADED_ZONE is 65535 ==
    // (s16)-1, so the sentinel survives the narrowing intact -- that is the whole trick.)
    s16 PropZoneManager::GetZone(PropEntityID lEntityId) const
    {
        // One tripwire only (ARTIST 0x822C600C): the one inside the inlined GetEntityIndex.
        return static_cast<s16>(maProps[lEntityId.GetEntityIndex()].mu16ZoneIndex);
    }

    // ========================================================================
    // PropZoneManager::GetProp @ 0x822CDA28 (90 insns; unnamed in IDA)
    // ------------------------------------------------------------------------
    // The PropEntityID-keyed overload of GetProp. Unlike the (zone, index-within-zone)
    // pair above, the packed id already carries a GLOBAL prop-pool index, so the body is
    // five tripwires and one array subscript.
    //
    // Identified by its baked assert texts ("!lEntityId.IsPart()" @BrnPropZoneManager.h:534
    // == 0x216, "lEntityId.GetEntityIndex() < ...KU_MAX_LOADED_PROP_INSTANCES" @:537,
    // "GetZone( lEntityId ) != -1" @:540, "IsZoneLoaded( GetZone( lEntityId ) )" @:541).
    // The owner tripwire fires TWICE in the asm (0x822CDA88 and 0x822CDAD8) because the
    // source calls two different id accessors that each assert; reproduced as the two
    // AssertIsProp()-carrying calls that produce it.
    //
    // ⚠️ CONSOLE-CONSTANT TRAP: the asm computes the slot as `idx*5 << 4` (== idx*80) added
    // to `this + 0x980`. Neither number appears here -- 80 is sizeof(PropEntityInstance) on
    // the HOST and 0x980 is where maProps happens to land on the CONSOLE. The subscript
    // below is the faithful form; the pins in _AssertLayout() keep the element stride honest.
    PropEntityInstance* PropZoneManager::GetProp(PropEntityID lEntityId)
    {
        // "!lEntityId.IsPart()" -- a whole-prop id must carry a zero part index
        // (asm 0x822CDA3C: `clrlwi r11, r31, 22` == muValue & KU_PART_INDEX_MASK).
        CGS_ASSERT(lEntityId.GetPartIndex() == 0, "!lEntityId.IsPart()");
        lEntityId.AssertIsProp();

        const u32 luEntityIndex = lEntityId.GetEntityIndex();
        CGS_ASSERT(luEntityIndex < KU_MAX_LOADED_PROP_INSTANCES,
                   "lEntityId.GetEntityIndex() < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES");

        const s16 li16Zone = GetZone(lEntityId);
        CGS_ASSERT(li16Zone != -1, "GetZone( lEntityId ) != -1");
        CGS_ASSERT(IsZoneLoaded(static_cast<u16>(li16Zone)), "IsZoneLoaded( GetZone( lEntityId ) )");

        return &maProps[luEntityIndex];
    }

    // ========================================================================
    // PropZoneManager::GetPart @ 0x822CDB90 (81 insns; unnamed in IDA)
    // ------------------------------------------------------------------------
    // The PropEntityID-keyed overload of GetPart. The part-pool slot is the OWNING PROP's
    // first-part slot plus the id's 1-based part index, minus one:
    //
    //     asm 0x822CDC74  lhz   r30, 0x9C8(r30)   ; maProps[idx].mu16PartsIndex (0x980+72)
    //     asm 0x822CDC98  clrlwi r10, r30, 16     ; (u16) that
    //     asm 0x822CDC9C  clrlwi r11, r31, 22     ; lEntityId.GetPartIndex()
    //     asm 0x822CDCA0  add    r11, r11, r10
    //     asm 0x822CDCA4  addis  r11, r11, 1      ; + 0x10000  )  the two together are
    //     asm 0x822CDCA8  addi   r11, r11, -1     ; - 1        )  "(x - 1) mod 65536",
    //     asm 0x822CDCAC  clrlwi r11, r11, 16     ;               i.e. u16 wraparound
    //
    // The +0x10000/-1/mask triple is the compiler spelling `(u16)(partsIndex + partIndex - 1)`
    // without letting the intermediate go negative -- so the subtraction is done in u16, and
    // that wraparound is REPRODUCED here rather than "cleaned up" into a signed subtract.
    // Part indices are 1-based (0 means "the whole prop"), which is why the -1 is there at all.
    //
    // ⚠️ Same console-constant trap as GetProp: the console's `+435968` part-pool base and
    // its 80-byte stride are absent by design; this indexes maParts by name.
    PropPartEntityInstance* PropZoneManager::GetPart(PropEntityID lEntityId)
    {
        lEntityId.AssertIsProp();

        const u32 luEntityIndex = lEntityId.GetEntityIndex();
        CGS_ASSERT(luEntityIndex < KU_MAX_LOADED_PROP_INSTANCES,
                   "lEntityId.GetEntityIndex() < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES");

        CGS_ASSERT(GetZone(lEntityId) != -1, "GetZone( lEntityId ) != -1");

        const u16 lu16FirstPart = maProps[luEntityIndex].mu16PartsIndex;
        const u16 lu16PartSlot  = static_cast<u16>(lu16FirstPart + lEntityId.GetPartIndex() - 1u);

        return &maParts[lu16PartSlot];
    }

    // ========================================================================
    // PropZoneManager::RecordHitProp @ 0x822BCC00
    // ------------------------------------------------------------------------
    // Flag one prop as hit in the persistent progression bit set. The flat bit index is the
    // same 600*zone + index addressing HasPropBeenHit reads back. The X360 body is mostly
    // the "Recording hit prop. Zone index: ... Prop index: ... array index: ..." debug
    // stream plus the three tripwires; the state change is the single SetBit.
    void PropZoneManager::RecordHitProp(s32 liZoneIndex, s32 liPropIndex)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)                                            // DWARF BrnPropZoneManager.h:707
        {
            *CgsDev::Log::gpDebugPrint << "Recording hit prop. Zone index: " << liZoneIndex << " Prop index: " << liPropIndex
                                       << " array index: " << KU_MAX_PROP_INSTANCES_PER_ZONE * liZoneIndex + liPropIndex << "\n";
        }
        CGS_ASSERT_STREAM_AT(liPropIndex < static_cast<s32>(KU_MAX_PROP_INSTANCES_PER_ZONE),             // :709
                             "Zone: " << liZoneIndex << " Prop index: " << liPropIndex << "\n", CGS_ARTIST_FILE, 763);
        CGS_ASSERT_AT(liZoneIndex < static_cast<s32>(KU_MAX_ZONES),                                      // :710
                      "liZoneIndex < static_cast<int32_t>(BrnPhysics::Props::KU_MAX_ZONES)", CGS_ARTIST_FILE, 764);
        maPreviouslyHitProps.SetBit(KU_MAX_PROP_INSTANCES_PER_ZONE * liZoneIndex + liPropIndex);
    }

    // ========================================================================
    // PropZoneManager::RemoveAllPropsAndParts @ 0x822DEF50
    // ------------------------------------------------------------------------
    // The streaming teardown (PropEntityModule::UpdateInstanceStreaming @0x82308330): drop
    // every loaded prop and part in one shot, without walking them. The X360 body is a flat
    // run of stores because it INLINES the container clears and PropCellManager::Clear; the
    // DecFIGS hint for this function names them all
    // (BitArray<9>::UnSetAll x2, BitArray<5400>::UnSetAll x2, BitArray<100>::UnSetAll,
    //  PropCellManager::Clear, BitArray<15>::UnSetAll, then GetSceneInputInterface ->
    //  RemoveAllEntities and GetPropInputInterface -> RemoveAllPropsAndParts), so they are
    // restored as the named calls / named-member stores here.
    void PropZoneManager::RemoveAllPropsAndParts(PropEntityIO::OutputBuffer_PreScene* lpOutput)
    {
        maUsedProps.UnSetAll();
        maUsedParts.UnSetAll();
        maDontRespawnProps.UnSetAll();
        maRespawnDifferentProps.UnSetAll();
        mUsedRotationParams.UnSetAll();

        mCellManager.Clear();

        // Mark every zone unloaded. The X360 re-stores the (loop-invariant) zero into
        // mu16NumberOfLoadedProps on every iteration; hoisted out here.
        mu16NumberOfLoadedProps = 0;
        for (u32 luZoneId = 0; luZoneId < KU_MAX_ZONES; ++luZoneId)
        {
            mauStartIndexOfZone[luZoneId]    = KU_UNLOADED_ZONE;
            mauNumberOfPropsInZone[luZoneId] = 0;
            mauStartIndexOfParts[luZoneId]   = KU_UNLOADED_ZONE;
            mauNumberOfPartsInZone[luZoneId] = 0;
        }

        // Ask the scene to drop every entity, and the physics side to drop every body.
        // The scene event carries the owner whose entities go (`li 3` / `stb`, 0x822DF030..0x822DF038): the props'.
        lpOutput->GetSceneInputInterface()->RemoveAllEntities(static_cast<u8>(E_ENTITYTYPE_PROP));
        lpOutput->GetPropInputInterface()->RemoveAllPropsAndParts();
    }

    // ========================================================================
    // PropZoneManager::AllocatePropInstancesBlock @ 0x822DF050
    // ------------------------------------------------------------------------
    // Find the first free prop-pool slot (first clear bit of maUsedProps), mark it used, and
    // return its start index (slot * KU_SIZE_OF_PROP_ZONE_SLOT). The X360 inlines
    // BitArray<9>::GetFirstZeroBit (the cntlzd lowest-clear-bit idiom) and SetBit at the call
    // site; restored to the named container methods here.
    s32 PropZoneManager::AllocatePropInstancesBlock(u32 luSizeOfBlock)
    {
        (void)luSizeOfBlock;
        CGS_ASSERT_AT(luSizeOfBlock < KU_MAX_PROP_INSTANCES_PER_ZONE,
                   "luSizeOfBlock < BrnPhysics::Props::KU_MAX_PROP_INSTANCES_PER_ZONE", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 611);

        const s32 liSlotIndex = maUsedProps.GetFirstZeroBit();
        CGS_ASSERT_AT(liSlotIndex != -1, "liSlotIndex != -1", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 613);

        maUsedProps.SetBit(static_cast<u32>(liSlotIndex));

        return static_cast<s32>(KU_SIZE_OF_PROP_ZONE_SLOT) * liSlotIndex;
    }

    // ========================================================================
    // PropZoneManager::AllocatePartInstancesBlock @ 0x822DF1F8
    // ------------------------------------------------------------------------
    // The part-pool twin of the above (maUsedParts, KU_SIZE_OF_PART_ZONE_SLOT slots).
    s32 PropZoneManager::AllocatePartInstancesBlock(u32 luSizeOfBlock)
    {
        (void)luSizeOfBlock;
        CGS_ASSERT_AT(luSizeOfBlock < KU_MAX_PROP_PARTS_PER_ZONE,
                   "luSizeOfBlock < BrnPhysics::Props::KU_MAX_PROP_PARTS_PER_ZONE", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 631);

        const s32 liSlotIndex = maUsedParts.GetFirstZeroBit();
        CGS_ASSERT_AT(liSlotIndex != -1, "liSlotIndex != -1", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 633);

        maUsedParts.SetBit(static_cast<u32>(liSlotIndex));

        return static_cast<s32>(KU_SIZE_OF_PART_ZONE_SLOT) * liSlotIndex;
    }

    // ========================================================================
    // PropZoneManager::HasPropBeenHit @ 0x822BC920
    // ------------------------------------------------------------------------
    // Test whether a given prop (addressed by zone + index-within-zone) has its previously-hit
    // bit set. The flat bit index is KU_MAX_PROP_INSTANCES_PER_ZONE (600) * zoneIndex + propIndex
    // into maPreviouslyHitProps (BitArray<300000>).
    bool PropZoneManager::HasPropBeenHit(u32 luZoneIndex, u32 luPropIndex) const
    {
        CGS_ASSERT_AT(luZoneIndex < KU_MAX_ZONES, "luZoneIndex < BrnPhysics::Props::KU_MAX_ZONES", CGS_ARTIST_FILE, 715);

        const u32 luBitIndex = KU_MAX_PROP_INSTANCES_PER_ZONE * luZoneIndex + luPropIndex;
        return maPreviouslyHitProps.IsBitSet(luBitIndex);
    }

    // ========================================================================
    // PropZoneManager::GetRespawnType @ 0x822BC4D0
    // ------------------------------------------------------------------------
    // Classify how a prop should respawn from its two per-prop respawn bit sets (indexed by the
    // prop's entity index):
    //   E_DONT_RESPAWN    (1) when the prop is flagged "don't respawn"       (maDontRespawnProps set)
    //   E_RESPAWN_CHANGED (2) when the prop is flagged "respawn a different" (maRespawnDifferentProps set)
    //   E_RESPAWN         (0) otherwise (respawn normally)
    // DWARF (BrnPropZoneManager.h:176) attests the return type as BrnPhysics::Props::eRespawnType.
    // The X360 inlines PropEntityID::GetOwner()/GetEntityIndex() (packed-word bit math) and
    // BitArray::IsBitSet at each call site; restored to the named methods. Each branch also fires
    // a cross-check assert (the OTHER set must be clear).
    BrnPhysics::Props::eRespawnType PropZoneManager::GetRespawnType(PropEntityID lId) const
    {
        if (maDontRespawnProps.IsBitSet(lId.GetEntityIndex()))
        {
            CGS_ASSERT_AT(!maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex()),
                       "!maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex())", CGS_ARTIST_FILE, 670);
            return BrnPhysics::Props::E_DONT_RESPAWN;
        }

        if (maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex()))
        {
            CGS_ASSERT_AT(!maDontRespawnProps.IsBitSet(lId.GetEntityIndex()),
                       "!maDontRespawnProps.IsBitSet(lId.GetEntityIndex())", CGS_ARTIST_FILE, 676);
            return BrnPhysics::Props::E_RESPAWN_CHANGED;
        }

        return BrnPhysics::Props::E_RESPAWN;
    }

    // ========================================================================
    // PropZoneManager::GetHitPropsFromZone @ 0x822BCA60
    // ------------------------------------------------------------------------
    // Extract the KU_MAX_PROP_INSTANCES_PER_ZONE(600)-bit run of the previously-hit bit set that
    // belongs to one zone (starting at bit 600*zoneIndex) into a caller-supplied 10-word
    // (10*64 = 640-bit) buffer, LSB-aligned. The X360 inlines BitArray<300000>::GetBitRange -- a
    // cross-field shift-extract with the trailing 24-bit tail masked (600 = 9*64 + 24) -- at the
    // call site; restored to the named container method here (bounds asserts
    // CgsBitArray.h:862/874/914 collapse into it).
    void PropZoneManager::GetHitPropsFromZone(CgsContainers::BitArray<KU_MAX_PROP_INSTANCES_PER_ZONE>* lpHitProps, u32 luZoneIndex) const
    {
        maPreviouslyHitProps.GetBitRange(lpHitProps, KU_MAX_PROP_INSTANCES_PER_ZONE * luZoneIndex);
    }

    // ========================================================================
    // PropZoneManager::SendTrafficLightRestoreEvents @ 0x822CDDE0
    // ------------------------------------------------------------------------
    // Drain the per-load list of traffic-light instance ids that need restoring
    // (mauTrafficLightsToRestore, an Array<u32,80> filled by LoadProp) into the pre-physics
    // output buffer's prop->traffic interface -- one RequestTrafficLightRestore per id -- then
    // clear the list. Called once per frame by PropEntityModule::PrePhysicsUpdate.
    //
    // The X360 fetches the interface via OutputBuffer_PrePhysics::GetPropToTrafficInterface()
    // (write-lock accessor @0x822B9A80, member @+11296 -- returns the opaque storage that we
    // reinterpret to the real interface, the same idiom RemovePropFromSim uses for
    // GetPropInputInterface). It then INLINES PropToTrafficInterface::RequestTrafficLightRestore
    // at the loop body (the `luInstanceID != 0` assert is BrnPropToTrafficInterface.h:163, and
    // the AddEvent targets the interface's mTrafficLightRestoreQueue @ +0x8C). We restore that
    // inlined logical call as an explicit RequestTrafficLightRestore(id) -- matching the sibling
    // RequestTrafficLightKnockDown de-inlining precedent. Re-reading GetLength() each iteration
    // reproduces the X360's per-pass count reload + the container's inlined constructed-check.
    void PropZoneManager::SendTrafficLightRestoreEvents(PropEntityIO::OutputBuffer_PrePhysics* lpOutput)
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_FILE, 1091);

        // Write-lock handle to the prop->traffic hand-off interface (X360 returns this+11296).
        PropEntityIO::PropToTrafficInterface* lpPropToTrafficInterface =
            reinterpret_cast<PropEntityIO::PropToTrafficInterface*>(lpOutput->GetPropToTrafficInterface());
        CGS_ASSERT_AT(lpPropToTrafficInterface != 0, "lpPropToTrafficInterface", CGS_ARTIST_FILE, 1095);

        for (u32 luIndex = 0; luIndex < mauTrafficLightsToRestore.GetLength(); ++luIndex)
        {
            const u32 luInstanceID = mauTrafficLightsToRestore.GetItem(luIndex);
            // Inlined in the X360 as: assert luInstanceID != 0, then AddEvent onto the interface's
            // mTrafficLightRestoreQueue (@+0x8C). Restored as the logical call.
            lpPropToTrafficInterface->RequestTrafficLightRestore(luInstanceID);
        }

        // Reset the pending-restore list (X360 stores 0 into the count word @ this+841232).
        mauTrafficLightsToRestore.Clear();
    }

    // ========================================================================
    // PropZoneManager::AddPropPartsToScene @ 0x822F06A0
    // ------------------------------------------------------------------------
    // Thin forwarder to mCellManager: compute the prop's index within its zone (its volume
    // entity index minus the zone's prop start index), assert it is non-negative, and
    // forward along with the zone id.
    void PropZoneManager::AddPropPartsToScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                              PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                              BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        const u16 lu16ZoneId         = lpProp->mu16ZoneIndex;
        const s32 liPropIndexInZone  =
            lVolumeInstanceID.GetEntityIndex() - GetStartIndexOfZone(lu16ZoneId);
        CGS_ASSERT_AT(liPropIndexInZone >= 0, "liPropIndexInZone >= 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 257);

        mCellManager.AddPropPartsToScene(lpProp, lpType, lVolumeInstanceID, lpScene,
                                         lpSerialiser, lu16ZoneId, liPropIndexInZone);
    }

    // ========================================================================
    // PropZoneManager::RemovePropFromScene @ 0x822F0740
    // ------------------------------------------------------------------------
    void PropZoneManager::RemovePropFromScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                              PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                              BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        const u16 lu16ZoneId         = lpProp->mu16ZoneIndex;
        const s32 liPropIndexInZone  =
            lVolumeInstanceID.GetEntityIndex() - GetStartIndexOfZone(lu16ZoneId);
        CGS_ASSERT_AT(liPropIndexInZone >= 0, "liPropIndexInZone >= 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 399);

        mCellManager.RemovePropFromScene(lpProp, lpType, lVolumeInstanceID, lpScene,
                                         lpSerialiser, lu16ZoneId, liPropIndexInZone);
    }

    // ========================================================================
    // PropZoneManager::RemovePropPartsFromScene @ 0x822F0880
    // ------------------------------------------------------------------------
    void PropZoneManager::RemovePropPartsFromScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                   PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                                   BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        const u16 lu16ZoneId         = lpProp->mu16ZoneIndex;
        const s32 liPropIndexInZone  =
            lVolumeInstanceID.GetEntityIndex() - GetStartIndexOfZone(lu16ZoneId);
        CGS_ASSERT_AT(liPropIndexInZone >= 0, "liPropIndexInZone >= 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 440);

        mCellManager.RemovePropPartsFromScene(lpProp, lpType, lVolumeInstanceID, lpScene,
                                              lpSerialiser, lu16ZoneId, liPropIndexInZone);
    }

    // ========================================================================
    // PropZoneManager::RemovePropFromSim @ 0x822F07E0
    // ------------------------------------------------------------------------
    // Assert the prop is in a valid (physical) state, then forward to mCellManager with
    // the output buffer's prop-input interface.
    void PropZoneManager::RemovePropFromSim(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                            PropVolumeInstanceID lVolumeInstanceID,
                                            PropEntityIO::OutputBuffer_PreScene* lpOutput)
    {
        CGS_ASSERT_AT(lpProp->mu8State < E_STATE_COUNT, "mu8State < E_STATE_COUNT", CGS_ARTIST_BRNPROPENTITYINSTANCE_H_FILE, 653);
        CGS_ASSERT_AT(lpProp->mu8State == E_PHYSICAL, "lpProp->IsPhysical()", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 417);

        PropCellManager::PropInputInterface* lpPropInput =
            reinterpret_cast<PropCellManager::PropInputInterface*>(lpOutput->GetPropInputInterface());
        mCellManager.RemovePropFromSim(lpProp, lpType, lVolumeInstanceID, lpPropInput);
    }

    // ========================================================================
    // ⭐ WAVE Q KEYSTONE (2026-08-18) -- the BREAKABLE-PROP forwarder block.
    // ------------------------------------------------------------------------
    // Every body below is a DecFIGS-declared PropZoneManager method the X360 compiler FOLDED
    // into its caller (which is why IDA shows those callers calling PropCellManager directly
    // with `r3 = module + 0x280` -- &mZoneManager and &mCellManager are the same address,
    // PropCellManager being embedded at offset 0). De-inlined here so the break pipeline never
    // has to reach through the private mCellManager / mauStartIndexOfZone. The header carries
    // the per-method DWARF line and the X360 fold witness.
    //
    // LAYOUT DISCIPLINE: not one console byte offset appears below. The only index arithmetic
    // is `maParts[ lpProp->mu16PartsIndex ]`, which the compiler scales by
    // sizeof(PropPartEntityInstance) -- NOT by the console's literal 80.
    // ========================================================================

    // DWARF :185 -- X360 0x822CDD48 (unnamed `sub_822CDD48`).
    // `return propIndexInZone < KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE && HasPropBeenHit(zone, propIndexInZone);`
    // The `cmplwi r5, 0x258` gate is UNSIGNED, so a negative (below-base) index also fails it.
    bool PropZoneManager::HasPropBeenHit(PropEntityID lEntityId) const
    {
        const s16 li16ZoneId = GetZone(lEntityId);
        // GetEntityIndex() carries the owner tripwire the asm fires here
        // ("mEntityId.GetOwner() == E_ENTITYTYPE_PROP", BrnPropEntityID.h:278) -- it is the
        // SAME check, inlined; do not add a second AssertIsProp().
        const u32 luPropIndexInZone =
            lEntityId.GetEntityIndex() - static_cast<u32>(mauStartIndexOfZone[static_cast<u16>(li16ZoneId)]);
        if (luPropIndexInZone >= KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE)
        {
            return false;
        }
        return HasPropBeenHit(static_cast<u32>(li16ZoneId), luPropIndexInZone);
    }

    // DWARF :189 -- X360 0x822CDCD0 (unnamed `sub_822CDCD0`). Note the asm loads
    // mauStartIndexOfZone[zone] BEFORE the owner tripwire and applies NO 0x258 gate.
    void PropZoneManager::RecordHitProp(PropEntityID lEntityId)
    {
        const s16 li16ZoneId       = GetZone(lEntityId);
        // The asm loads mauStartIndexOfZone[zone] BEFORE the owner tripwire (0x822CDCF4..
        // 0x822CDD04 precede the `beq` at 0x822CDD08), so the read is hoisted here too. The
        // tripwire itself is GetEntityIndex()'s, inlined -- not a second, separate assert.
        const u16 lu16ZoneStart    = mauStartIndexOfZone[static_cast<u16>(li16ZoneId)];

        RecordHitProp(static_cast<s32>(li16ZoneId),
                      static_cast<s32>(lEntityId.GetEntityIndex()) - static_cast<s32>(lu16ZoneStart));
    }

    // DWARF :208 (park P5) -- folded into PreSceneUpdate @0x8230ADF4.
    void PropZoneManager::UpdateCollisionStreaming(Vector3 lv3Position, const PropPhysicsDataHeader* lpTypes,
                                                   PropCellManager::RecentlyBrokenPropsArray* lpRecentlyBroken,
                                                   PropEntityIO::OutputBuffer_PreScene* lpOutput,
                                                   bool lbInReplay,
                                                   BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        mCellManager.Update(lv3Position, lpTypes, lpRecentlyBroken, lpOutput,
                            lbInReplay, lpSerialiser, mauStartIndexOfZone);
    }

    // DWARF :346 (park P4) -- folded into PreSceneUpdate @0x8230AD00.
    void PropZoneManager::ClearPropsNearPosition(Vector3 lv3Position, VecFloat lvClearRadius,
                                                 const PropPhysicsDataHeader* lpTypes,
                                                 PropCellManager::PropInputInterface* lpPropInput,
                                                 InSceneUpdateInterface* lpScene,
                                                 BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        mCellManager.ClearPropsNearPosition(lv3Position, lvClearRadius, lpTypes, lpPropInput,
                                            lpScene, lpSerialiser, mauStartIndexOfZone);
    }

    // DWARF :255 / :269 / :276 -- pure pass-throughs.
    void PropZoneManager::AddPropToContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                     PropVolumeInstanceID lVolumeInstanceID,
                                                     InSceneUpdateInterface* lpScene)
    {
        mCellManager.AddPropToContactGeneration(lpProp, lpType, lVolumeInstanceID, lpScene);
    }

    void PropZoneManager::RemovePropFromContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                          PropVolumeInstanceID lVolumeInstanceID,
                                                          InSceneUpdateInterface* lpScene)
    {
        mCellManager.RemovePropFromContactGeneration(lpProp, lpType, lVolumeInstanceID, lpScene);
    }

    void PropZoneManager::RemovePropPartsFromContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                               PropVolumeInstanceID lVolumeInstanceID,
                                                               InSceneUpdateInterface* lpScene)
    {
        mCellManager.RemovePropPartsFromContactGeneration(lpProp, lpType, lVolumeInstanceID, lpScene);
    }

    // DWARF :262 -- the one forwarder that is NOT a pass-through: it resolves the prop's FIRST
    // part instance. BreakPropIntoParts @0x822FB25C..0x822FB288 is the asm witness (see the
    // header note); the console's literal 80-byte stride is replaced by the array subscript.
    void PropZoneManager::AddPropPartsToContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                          PropVolumeInstanceID lVolumeInstanceID,
                                                          InSceneUpdateInterface* lpScene)
    {
        mCellManager.AddPropPartsToContactGeneration(lpProp, &maParts[lpProp->mu16PartsIndex],
                                                     lpType, lVolumeInstanceID, lpScene);
    }

    // DWARF :283 (park P3) -- pure pass-through.
    void PropZoneManager::RemovePropPartsFromSimIfPhysical(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                           PropVolumeInstanceID lVolumeInstanceID,
                                                           PropEntityIO::OutputBuffer_PreScene* lpOutput)
    {
        mCellManager.RemovePropPartsFromSimIfPhysical(lpProp, lpType, lVolumeInstanceID, lpOutput);
    }

    // The replay record-side snapshot. X360 PostPhysicsUpdate @0x823032F8 calls
    // PropCellManager::RecordPropPositions with `r3 = module + 0x280`.
    void PropZoneManager::RecordPropPositions(BrnReplays::PropEntitySerialiser* lpSerialiser,
                                              const PropPhysicsDataHeader* lpTypes)
    {
        mCellManager.RecordPropPositions(lpSerialiser, lpTypes);
    }

    // ========================================================================
    // PropZoneManager::LoadZone @ 0x822FC168
    // ------------------------------------------------------------------------
    // Allocate one prop-pool slot + one part-pool slot for the zone, record its start
    // indices / counts, register its cells, then load every prop (and its parts) into the
    // pools via LoadProp. Returns the prop start index.
    //
    // The X360 build 4x-unrolls the prop loop and inlines the bit/stream math; re-rolled
    // and de-inlined here.
    //
    // ⚠️ SIGNATURE + INTERFACE CORRECTED 2026-08-12 (prop-spawn wave). Two defects:
    //   1. The declaration modelled only the DWARF's four PS3 parameters, so the replay
    //      flag (r7) and the replay serialiser (r8) the X360 threads down into LoadProp
    //      were both missing -- LoadProp cannot pick between HasPropBeenHit and
    //      PropSerialiserFrame::WasPropPreviouslyHit without them. Both are restored (see
    //      the header for the register evidence), and the return type drops to void
    //      (DWARF :131; the X360 epilogue sets no result register).
    //   2. The scene interface was obtained as
    //         reinterpret_cast<InSceneUpdateInterface*>(lpOutput->GetPropInputInterface())
    //      -- a cast between two UNRELATED interfaces AND the wrong member. The X360 calls
    //      `sub_822B9738(lpOutput)`, whose body is `addi r3, r28, 0x420` == this + 1056 ==
    //      &mSceneInputInterface (the DecFIGS hint for RemoveAllPropsAndParts names that
    //      accessor OutputBuffer_PreScene::GetSceneInputInterface). +819824 -- what
    //      GetPropInputInterface returns -- is a different member entirely. Now fetched
    //      from the correct accessor; the residual cast is only the project's standard
    //      "opaque foreign-type storage -> its real type" idiom that every consumer of
    //      these IO buffers uses, and disappears once BrnPropEntityModuleIO.h names the
    //      member with its real type.
    void PropZoneManager::LoadZone(const PropZoneData* lpZoneData, const PropPhysicsDataHeader* lpTypes,
                                   Vector3 lPlayerPosition, PropEntityIO::OutputBuffer_PreScene* lpOutput,
                                   bool lbReplayActive, BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        s32 liZoneId = lpZoneData->GetZoneId();                                                          // DWARF :130
        s32 liStartIndex;                                                                                // :131
        s32 liZoneDataPropIndex;                                                                         // :132
        s32 liNumPartsInZone;                                                                            // :133
        s32 liPartsStartIndex;                                                                           // :134
        s32 liPartPoolIndex;                                                                             // :135
        s32 liPoolIndex;                                                                                 // :136
        PropVolumeInstanceID lPropVolumeInstanceID;                                                      // :137, never read
        InSceneUpdateInterface* lpSceneInput = lpOutput->GetSceneInputInterface();                       // :138
        s32 liNumberOfPropsInZone = lpZoneData->GetNumberOfProps();                                      // :139

        CGS_ASSERT_AT(!IsZoneLoaded(liZoneId), "!IsZoneLoaded( liZoneId )", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 144);

        // The first instances of the zone are the whole props; the rest are their parts.
        liStartIndex      = AllocatePropInstancesBlock(liNumberOfPropsInZone);
        liNumPartsInZone  = lpZoneData->GetNumberOfInstances() - liNumberOfPropsInZone;
        liPartsStartIndex = AllocatePartInstancesBlock(liNumPartsInZone);
        CGS_ASSERT_AT(liStartIndex != -1, "No free space to load zone", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 154);
        CGS_ASSERT_AT(liPartsStartIndex != -1, "No free space to load zone", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 155);

        liPoolIndex     = liStartIndex;
        liPartPoolIndex = liPartsStartIndex;
        mauNumberOfPropsInZone[liZoneId] = static_cast<u16>(liNumberOfPropsInZone);                      // 0x822FC290..0x822FC2B4
        mauStartIndexOfZone[liZoneId]    = static_cast<u16>(liStartIndex);
        mauNumberOfPartsInZone[liZoneId] = static_cast<u16>(liNumPartsInZone);
        mauStartIndexOfParts[liZoneId]   = static_cast<u16>(liPartsStartIndex);

        mCellManager.AddCells(lpZoneData, liStartIndex);                                                 // :166
        mu16NumberOfLoadedProps += liNumberOfPropsInZone;
        CGS_ASSERT_STREAM_AT(mu16NumberOfLoadedProps < KU_MAX_LOADED_PROP_INSTANCES,                     // :170
                             "Number of props: " << static_cast<s32>(mu16NumberOfLoadedProps) << "\n", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 172);

        // The pools are cleared a cache line ahead of the instance being built.
        {
            uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liStartIndex]);                   // :173
            __dcbz128(0, reinterpret_cast<void*>(luAddress));
        }
        {
            uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maParts[liPartPoolIndex]);                // :174
            __dcbz128(0, reinterpret_cast<void*>(luAddress));
        }
        mauTrafficLightsToRestore.Clear();

        const s32 KI_PROP_LOOP_UNRAVEL = 4;                                                              // :180
        s32 liUnravelIterations = liNumberOfPropsInZone / KI_PROP_LOOP_UNRAVEL;                          // :181
        for (liZoneDataPropIndex = 0; liZoneDataPropIndex < liUnravelIterations; liZoneDataPropIndex += KI_PROP_LOOP_UNRAVEL)   // :182
        {
            {
                uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liPoolIndex]);   // :185
                __dcbz128(128, reinterpret_cast<void*>(luAddress));
            }
            LoadProp(&liPoolIndex, &liPartPoolIndex, liZoneDataPropIndex, lpZoneData, lpTypes, lPlayerPosition,
                     lpSceneInput, lbReplayActive, lpSerialiser);
            {
                uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liPoolIndex]);   // :188
                __dcbz128(128, reinterpret_cast<void*>(luAddress));
            }
            LoadProp(&liPoolIndex, &liPartPoolIndex, liZoneDataPropIndex + 1, lpZoneData, lpTypes, lPlayerPosition,
                     lpSceneInput, lbReplayActive, lpSerialiser);
            {
                uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liPoolIndex]);   // :191
                __dcbz128(128, reinterpret_cast<void*>(luAddress));
            }
            LoadProp(&liPoolIndex, &liPartPoolIndex, liZoneDataPropIndex + 2, lpZoneData, lpTypes, lPlayerPosition,
                     lpSceneInput, lbReplayActive, lpSerialiser);
            {
                uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liPoolIndex]);   // :194
                __dcbz128(128, reinterpret_cast<void*>(luAddress));
            }
            LoadProp(&liPoolIndex, &liPartPoolIndex, liZoneDataPropIndex + 3, lpZoneData, lpTypes, lPlayerPosition,
                     lpSceneInput, lbReplayActive, lpSerialiser);
        }

        CGS_ASSERT_AT(liZoneDataPropIndex - liNumberOfPropsInZone < KI_PROP_LOOP_UNRAVEL,                // :198
                      "liZoneDataPropIndex - liNumberOfPropsInZone < KI_PROP_LOOP_UNRAVEL", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 200);
        for (; liZoneDataPropIndex < liNumberOfPropsInZone; ++liZoneDataPropIndex)                       // :201
        {
            {
                uintptr_t luAddress = reinterpret_cast<uintptr_t>(&maProps[liPoolIndex]);   // :203
                __dcbz128(128, reinterpret_cast<void*>(luAddress));
            }
            LoadProp(&liPoolIndex, &liPartPoolIndex, liZoneDataPropIndex, lpZoneData, lpTypes, lPlayerPosition,
                     lpSceneInput, lbReplayActive, lpSerialiser);
        }

        CGS_ASSERT_STREAM_AT((liPoolIndex - liStartIndex) == liNumberOfPropsInZone,                      // :208
                             "Current instance: " << liPoolIndex << " start index: " << liStartIndex
                                                  << " number of props in zone: " << liNumberOfPropsInZone << "\n",
                             CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 210);
        CGS_ASSERT_AT((liPartPoolIndex - liPartsStartIndex) == liNumPartsInZone,
                      "(liPartPoolIndex - liPartsStartIndex) == liNumPartsInZone", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 211);
    }

    // ========================================================================
    // PropZoneManager::LoadProp @ 0x822F2EF0  (947 instructions -- the core spawner)
    // ------------------------------------------------------------------------
    // Turn ONE serialised PropInstanceData record into a live prop entity, plus its part
    // instances, and hand it to the scene. Called once per prop by LoadZone (4x-unrolled
    // there). Both pool cursors are in/out by pointer: the prop cursor advances by exactly
    // one, the part cursor by the type's part count.
    //
    // The shipped body is large because the compiler inlines: the cell-range validation
    // stream, BitArray<100>::GetFirstZeroBit/SetBit, three BitArray<5400> set/clear pairs,
    // PropVolumeInstanceID::SetEntityIndex's packing, the identity-matrix stores for every
    // part, the VMX distance test, and every CgsDev::StrStream assert/log message. All of
    // those are restored to their named operations. Native debug messages retain their
    // category filter.
    //
    // ASM-LEVEL DECODES worth recording:
    //   * The prop's serialised record is `lpZoneData->GetInstances()[liZoneDataPropIndex]`
    //     (`lwz r10,8(zone)` + `*80`); its world position is the transform's wAxis
    //     (`addi r24, rec, 0x30` feeding GetCellId's f1/f2 = x and z lanes).
    //   * Rotation-slot gate: `lbz r11,0x4A(rec); clrrwi r11,r11,6` then equality against
    //     0 / 0x40 / 0x80 -- i.e. the two-bit axis selector is X, Y or Z. 0xC0
    //     (knNoAngularRotation) is the ONLY encoding that skips the slot. That is exactly
    //     PropInstanceData::IsAnimated().
    //   * The rotation slot's three payload bytes are written to +2/+4/+3 of the 6-byte
    //     PropEntityRotationParams from record bytes 0x4A/0x4B/0x4C -- note the CROSSOVER:
    //     record mn8MaxAngle (0x4B) lands in muMaxAngle (+4) and mn8MinAngle (0x4C) lands
    //     in muMinAngle (+3), so the two are NOT written in address order. Transcribing the
    //     asm's store order without the names would swap them.
    //   * The entity handle is built as `(index << 10) | 0x03000000` (`slwi r11,r26,10;
    //     oris r6,r11,0x300`) -- owner byte E_ENTITYTYPE_PROP, 14-bit entity index, part 0.
    //   * The respawn switch is on GetRespawnTypeForProp's return: 0 == E_RESPAWN clears
    //     BOTH respawn bits; 1 == E_DONT_RESPAWN clears "respawn different" and SETS "don't
    //     respawn"; 2 == E_RESPAWN_CHANGED does the reverse and swaps in the record's
    //     alternative prop type; >=3 asserts "Shouldn't get here".
    //   * The "already hit?" question is answered from the REPLAY frame
    //     (PropSerialiserFrame::WasPropPreviouslyHit, via GetStaticLayout() + 0x3A20 ==
    //     &mLiveFrame) when the replay stage is active, otherwise from the live
    //     progression bit set (HasPropBeenHit). This is the whole reason LoadZone/LoadProp
    //     needed the two extra parameters.
    //   * Every part is stamped with an IDENTITY transform (the four `lvx128` lanes are
    //     built from flt_82001C98 == 1.0f / flt_82001CC0 == 0.0f, with a ZERO w row) and
    //     with the PROP's type id (`lhz r9,0x44(prop)` -> part +0x40), its index within the
    //     prop, and the zone id.
    //   * The proximity gate is `vmsum3fp128` (squared distance player->prop) compared
    //     against `(KVF_MIN_DIST_FROM_PLAYER + type->GetBoundingRadius())^2` with
    //     `vcmpgtfp.`; the CR6 "all lanes true" bit is what the branch reads. Traffic
    //     lights (type +0x60 == 1) and the three overhead-sign graphics ids are exempt.

    void PropZoneManager::LoadProp(s32* lpiPropPoolIndex, s32* lpiPartPoolIndex, s32 liZoneDataPropIndex,
                                   const PropZoneData* lpZoneData, const PropPhysicsDataHeader* lpTypes,
                                   Vector3 lPlayerPosition, InSceneUpdateInterface* lpScene,
                                   bool lbReplayActive, BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        const s32 liPropPoolIndex  = *lpiPropPoolIndex;
        const s32 liFirstPartIndex = *lpiPartPoolIndex;
        const u16 lu16ZoneId       = lpZoneData->GetZoneId();

        const PropInstanceData& lrInstanceData = lpZoneData->GetInstances()[liZoneDataPropIndex];
        const PropTypeData* lpTypeData = lpTypes->GetType(lrInstanceData.GetTypeID());

        PropVolumeInstanceID lVolumeInstanceID;
        lVolumeInstanceID.SetEntityIndex(static_cast<u16>(liPropPoolIndex));

        CGS_ASSERT_AT(liZoneDataPropIndex < static_cast<s32>(KU_MAX_PROP_INSTANCES_PER_ZONE),
                   "liZoneDataIndex < static_cast< int32_t > ( BrnPhysics::Props::KU_MAX_PROP_INSTANCES_PER_ZONE )", CGS_ARTIST_FILE, 823);

        // ---- debug-only cell validation ------------------------------------------------
        // Map the prop's world XZ to its grid cell and prove the zone's cell table agrees
        // that this instance index belongs to that cell. Pure tripwires: no state changes.
        {
            const Vector3& lPropPosition = lrInstanceData.GetWorldTransform().Pos();
            const PropCellId lCellId =
                lpZoneData->GetCellId(lPropPosition.GetX().GetFloat(), lPropPosition.GetZ().GetFloat());
            CGS_ASSERT_AT(lCellId.IsValid(), "lCellId.IsValid()", CGS_ARTIST_FILE, 828);

            bool lbFoundCell = false;
            const s32 liNumCells = lpZoneData->GetNumCells();
            for (s32 liCellIndex = 0; liCellIndex < liNumCells; ++liCellIndex)
            {
                const PropCellData& lrCell = *lpZoneData->GetCellData(liCellIndex);
                if (lrCell.GetId() == lCellId)
                {
                    lbFoundCell = true;
                    const s32 liCellStart = lrCell.GetStartIndex();
                    const s32 liCellEnd   = liCellStart + lrCell.GetCount();
                    if (liZoneDataPropIndex < liCellStart || liZoneDataPropIndex >= liCellEnd)
                    {
                        CgsDev::Assert::BeginAssert();
                        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                                   CgsDev::Assert::giMessageBufferSize);
                        lMessage << " Cellid: " << lCellId << " Prop pos: ";
                        lMessage.AppendFormat("(%f, %f, %f)",
                            lPropPosition.GetX().GetFloat(), lPropPosition.GetY().GetFloat(),
                            lPropPosition.GetZ().GetFloat());
                        lMessage << "\n";
                        CgsDev::Assert::FireAssert(lMessage.GetBuffer(),
                            CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 0x349));
                        CgsDev::Assert::EndAssert();
                    }
                }
            }
            CGS_ASSERT_AT(lbFoundCell, "lbFoundCell", CGS_ARTIST_FILE, 844);
        }

        // ---- claim the prop pool slot --------------------------------------------------
        PropEntityInstance* lpProp = &maProps[liPropPoolIndex];
        lpProp->Construct();

        // ---- claim an animated-rotation parameter slot, if this prop rotates -----------
        s32 liRotationParamsIndex = -1;
        if (lrInstanceData.IsAnimated())
        {
            liRotationParamsIndex = mUsedRotationParams.GetFirstZeroBit();
            if (liRotationParamsIndex != -1 &&
                static_cast<u32>(liRotationParamsIndex) < KU_MAX_ROTATION_PARAMS)
            {
                mUsedRotationParams.SetBit(static_cast<u32>(liRotationParamsIndex));

                PropEntityRotationParams& lrRotationParams = maRotationParams[liRotationParamsIndex];
                lrRotationParams.miPropIndex = static_cast<s16>(liPropPoolIndex);
                lrRotationParams.mnRotSpeed  = lrInstanceData.GetRotVelocity();
                lrRotationParams.muMaxAngle  = lrInstanceData.GetMaxAngle();
                lrRotationParams.muMinAngle  = lrInstanceData.GetMinAngle();
            }
            else
            {
                // The pool is full (GetFirstZeroBit == -1, or the bit index ran past the
                // 100-slot capacity): the prop loads without animation.
                liRotationParamsIndex = -1;
            }
        }

        // ---- initialise the instance ---------------------------------------------------
        CGS_ASSERT_AT(static_cast<u32>(liPropPoolIndex) < (1u << PropEntityID::KU_NUM_BITS_FOR_ENTITY_NUM),
                   "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)", CGS_ARTIST_FILE_CGSENTITYID_H, 116);

        PropEntityID lPropEntityId;
        lPropEntityId.mEntityId =
            (static_cast<u32>(E_ENTITYTYPE_PROP) << PropEntityID::KU_OWNER_BASE)
            | (static_cast<u32>(liPropPoolIndex) << PropEntityID::KU_ENTITY_INDEX_BASE);

        lpProp->InitialiseFromData(&lrInstanceData, lpTypeData, lPropEntityId,
                                   lu16ZoneId, liRotationParamsIndex);

        // ---- respawn classification ----------------------------------------------------
        bool lbLoadProp = true;
        const BrnPhysics::Props::eRespawnType leRespawnType =
            lpZoneData->GetRespawnTypeForProp(liZoneDataPropIndex);

        if (leRespawnType == BrnPhysics::Props::E_RESPAWN)
        {
            // Ordinary prop: it respawns intact, so neither respawn bit is set.
            maDontRespawnProps.UnSetBit(static_cast<u32>(liPropPoolIndex));
            maRespawnDifferentProps.UnSetBit(static_cast<u32>(liPropPoolIndex));
        }
        else if (leRespawnType == BrnPhysics::Props::E_DONT_RESPAWN)
        {
            CGS_ASSERT_AT(liZoneDataPropIndex < static_cast<s32>(KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE)
                       || !HasPropBeenHit(lu16ZoneId, static_cast<u32>(liZoneDataPropIndex)),
                       "liZoneDataIndex < static_cast< int32_t > ( BrnPhysics::Props::"
                       "KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE ) || !HasPropBeenHit( liZoneId, liZoneDataIndex )", CGS_ARTIST_FILE, 919);

            maRespawnDifferentProps.UnSetBit(static_cast<u32>(liPropPoolIndex));
            maDontRespawnProps.SetBit(static_cast<u32>(liPropPoolIndex));

            // A prop that has already been hit and must not respawn is simply not loaded.
            const bool lbPreviouslyHit = lbReplayActive
                ? lpSerialiser->GetStaticLayout()->mLiveFrame.WasPropPreviouslyHit(
                      lu16ZoneId, static_cast<u32>(liZoneDataPropIndex))
                : HasPropBeenHit(lu16ZoneId, static_cast<u32>(liZoneDataPropIndex));
            if (lbPreviouslyHit)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Prop: " << liZoneDataPropIndex << " in zone: "
                        << static_cast<s32>(lu16ZoneId) << " has been previously hit. Not respawning. Instance id: "
                        << lrInstanceData.GetInstanceID() << "\n";
                }
                lbLoadProp = false;
            }
        }
        else if (leRespawnType == BrnPhysics::Props::E_RESPAWN_CHANGED)
        {
            maRespawnDifferentProps.SetBit(static_cast<u32>(liPropPoolIndex));
            maDontRespawnProps.UnSetBit(static_cast<u32>(liPropPoolIndex));

            const PropTypeData* lpAlternativeTypeData = lpTypes->GetType(lrInstanceData.GetAlternativeType());
            CGS_ASSERT_AT(lpAlternativeTypeData != 0, "lpAlternativeTypeData != NULL", CGS_ARTIST_FILE, 894);
            CGS_ASSERT_AT(lpTypeData != lpAlternativeTypeData, "lpTypeData != lpAlternativeTypeData", CGS_ARTIST_FILE, 895);

            const bool lbPreviouslyHit = lbReplayActive
                ? lpSerialiser->GetStaticLayout()->mLiveFrame.WasPropPreviouslyHit(
                      lu16ZoneId, static_cast<u32>(liZoneDataPropIndex))
                : HasPropBeenHit(lu16ZoneId, static_cast<u32>(liZoneDataPropIndex));
            if (lbPreviouslyHit)
            {
                // Respawn as the wreck/alternative variant instead. The X360 stores the
                // record's alternative type as a HALFWORD into the instance's type id
                // (`lhz r11,0x48(rec); sth r11,0x44(prop)`) -- a 32-bit store would clobber
                // mu16ZoneIndex, which InitialiseFromData has already written.
                lpTypeData = lpAlternativeTypeData;
                lpProp->muTypeId = static_cast<u16>(lrInstanceData.GetAlternativeType());
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "Prop: " << liZoneDataPropIndex
                        << "(instance index) in zone: " << static_cast<s32>(lu16ZoneId)
                        << " has been previously hit. Respawning changed. Instance id: "
                        << lrInstanceData.GetInstanceID() << "\n";
                }
            }
        }
        else
        {
            CGS_FAIL_AT("Shouldn't get here", CGS_ARTIST_FILE, 945);
        }

        // ---- build this prop's part instances ------------------------------------------
        const s32 liLastPartIndex = liFirstPartIndex + static_cast<s32>(lpTypeData->GetNumberOfParts());
        lpProp->mu16PartsIndex = static_cast<u16>(liFirstPartIndex);
        CGS_ASSERT_AT(liFirstPartIndex != -1, "liFirstPartIndex != -1", CGS_ARTIST_FILE, 956);

        s32 liPartPoolIndex = liFirstPartIndex;
        while (liPartPoolIndex < liLastPartIndex)
        {
            PropPartEntityInstance& lrPart = maParts[liPartPoolIndex];

            lrPart.mWorldTransform.SetIdentity();
            lrPart.muPartId        = static_cast<u16>(liPartPoolIndex - liFirstPartIndex);
            lrPart.mu16ZoneIndex   = lu16ZoneId;
            lrPart.muTypeId        = lpProp->muTypeId;
            lrPart.mbPhysical      = false;

            ++liPartPoolIndex;
        }

        const __vector4 lvDelta = __vsubfp(lPlayerPosition.mV, lpProp->mWorldTransform.Pos().mV);
        const VecFloat lvBoundingRadius(lpTypeData->GetBoundingRadius());
        const __vector4 lvExclusionRadius = __vaddfp(KVF_MIN_DIST_FROM_PLAYER.mV, lvBoundingRadius.mV);
        unsigned int luCompare;
        __vcmpgtfpR(__vmulfp(lvExclusionRadius, lvExclusionRadius), __vmsum3fp(lvDelta, lvDelta), &luCompare);
        if ((luCompare & 0x80u) != 0 &&
            !lpTypeData->IsTrafficLight() && !lpTypeData->IsOverheadSign())
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                const PropEntityID lEntityId = lVolumeInstanceID.GetPropEntityID();
                *CgsDev::Log::gpDebugPrint << "Not loading prop because its too close to player "
                    << CgsDev::E_PRINTMODE_HEXONCE << static_cast<u32>(lEntityId.mEntityId) << "\n";
            }
            lbLoadProp = false;
        }

        // ---- publish to the scene ------------------------------------------------------
        if (lbLoadProp)
        {
            const u16 lu16PropZoneId = lpProp->mu16ZoneIndex;
            const s32 liPropIndexInZone =
                static_cast<s32>(lVolumeInstanceID.GetEntityIndex()) - mauStartIndexOfZone[lu16PropZoneId];
            CGS_ASSERT_AT(liPropIndexInZone >= 0, "liPropIndexInZone >= 0", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 234);

            mCellManager.AddPropToScene(lpProp, lpTypeData, lVolumeInstanceID, lpScene,
                                        lpSerialiser, lu16PropZoneId, liPropIndexInZone);
        }

        // A traffic light that loads while its knocked-down state is pending needs a
        // restore request; SendTrafficLightRestoreEvents drains this list next frame.
        if (lpTypeData->IsTrafficLight())
        {
            mauTrafficLightsToRestore.Append(lpProp->muInstanceID);
        }

        // ---- advance the caller's pool cursors -----------------------------------------
        *lpiPropPoolIndex = liPropPoolIndex + 1;
        *lpiPartPoolIndex = liPartPoolIndex;
    }

    // ========================================================================
    // PropZoneManager::UnloadZone @ 0x82303790
    // ------------------------------------------------------------------------
    // Remove every prop and part of the zone from scene/sim/contact-generation, free any
    // animated-rotation slots they held, deallocate the zone's prop/part pool slots, mark
    // the zone unloaded, and unlink the zone's traffic-light restore list node.
    void PropZoneManager::UnloadZone(u16 luZoneId, const PropPhysicsResourcePtr lpaTypes,
                                     PropCellManager::RecentlyBrokenPropsArray* lpRecentlyBrokenProps,
                                     PropEntityIO::OutputBuffer_PreScene* lpOutput, bool lbInReplay,
                                     BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        CGS_ASSERT_AT(IsZoneLoaded(luZoneId), "IsZoneLoaded(luZoneId)", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 521);

        u16 luStartIndex     = mauStartIndexOfZone[luZoneId];                                            // DWARF :486
        u16 luInstance;                                                                                  // :487
        s32 liEndIndexOfZone = mauNumberOfPropsInZone[luZoneId] + luStartIndex;                          // :488

        mCellManager.RemoveCells(luZoneId, luStartIndex, lpaTypes.GetMemoryResource(), lpRecentlyBrokenProps,
                                 lpOutput, lbInReplay, lpSerialiser);
        mu16NumberOfLoadedProps -= mauNumberOfPropsInZone[luZoneId];                                     // 0x8230386C

        for (luInstance = mauStartIndexOfZone[luZoneId]; luInstance < liEndIndexOfZone; ++luInstance)
        {
            PropEntityInstance* lpProp = &maProps[luInstance];                                           // :511
            const PropTypeData* lpType = lpaTypes->GetType(lpProp->GetTypeId());                         // :512
            PropVolumeInstanceID lPropVolumeInstanceID;                                                  // :485
            lPropVolumeInstanceID.SetEntityIndex(luInstance);

            if (lpProp->IsAddedToContactGen())
            {
                if (!lpProp->IsSmashed())
                {
                    RemovePropFromContactGeneration(lpProp, lpType, lPropVolumeInstanceID, lpOutput->GetSceneInputInterface());
                }
                else
                {
                    RemovePropPartsFromContactGeneration(lpProp, lpType, lPropVolumeInstanceID, lpOutput->GetSceneInputInterface());
                }
            }

            if (lpProp->IsAddedToScene())
            {
                if (!lpProp->IsSmashed())
                {
                    RemovePropFromScene(lpProp, lpType, lPropVolumeInstanceID, lpOutput->GetSceneInputInterface(), lpSerialiser);
                    if (lpProp->IsPhysical())
                    {
                        RemovePropFromSim(lpProp, lpType, lPropVolumeInstanceID, lpOutput);
                    }
                }
                else
                {
                    RemovePropPartsFromScene(lpProp, lpType, lPropVolumeInstanceID, lpOutput->GetSceneInputInterface(), lpSerialiser);
                    RemovePropPartsFromSimIfPhysical(lpProp, lpType, lPropVolumeInstanceID, lpOutput);
                }
            }

            if (lpProp->GetRotationParamsIndex() != -1)                                                  // 0x82303B28
            {
                CGS_ASSERT_AT(mUsedRotationParams.IsBitSet(lpProp->GetRotationParamsIndex()),
                              "mUsedRotationParams.IsBitSet( lpProp->GetRotationParamsIndex() )", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 581);
                mUsedRotationParams.UnSetBit(lpProp->GetRotationParamsIndex());
            }
        }

        DeallocatePropInstancesBlock(mauStartIndexOfZone[luZoneId], mauNumberOfPropsInZone[luZoneId]);
        DeallocatePartInstancesBlock(mauStartIndexOfParts[luZoneId], mauNumberOfPartsInZone[luZoneId]);

        mauStartIndexOfZone[luZoneId]    = KU_UNLOADED_ZONE;                                             // 0x82303D54..0x82303D64
        mauNumberOfPropsInZone[luZoneId] = 0;
        mauStartIndexOfParts[luZoneId]   = KU_UNLOADED_ZONE;
        mauNumberOfPartsInZone[luZoneId] = 0;
    }

    // ========================================================================
    // PropZoneManager::UpdateInstance @ 0x822F0920
    // ------------------------------------------------------------------------
    // Apply one physics-result for a prop instance: validate the transform, look up the
    // prop, test a "below world floor" predicate (translation Y vs rodata unk_82FAD840) and
    // a per-axis +/-15000 sanity assert, and -- for the non-frozen path -- detect the prop's
    // first move, set KU_MOVED_BIT + publish the move events, then copy the new transform and
    // push the entity + per-volume transforms to the scene-update interface.
    //
    // FAITHFULNESS: the shipped X360 body is extremely large because the compiler inlines
    // RwMath::IsValid (per-lane vcmpeqfp -- restored as IsValid()), the per-axis +/-15000
    // bounds asserts (vcmpgtfp), and the StrStream assert messages (collapsed to CGS_ASSERT).
    // Three predicates are NOT validity checks and are restored from the asm exactly:
    //   * lbBelowWorldFloor = (unk_82FAD840 > pos.y)            [frozen-prop scene removal]
    //   * the first-move gate sets KU_MOVED_BIT only when the compare
    //     vcmpgtfp(|lLinearVelocity|, unk_82FAD4D0) SUCCEEDS (>=1 axis exceeds) and the bit
    //     is unset.  (⭐ the OPERAND is the velocity, not the transform -- see the
    //     KVF_VELOCITY_FOR_MOVE block at the top of this file for the asm that pins it.)
    //   * both per-volume scene-push loops iterate to PropTypeData's volume counts
    //     (whole-prop +0x5E; per-part group +0x2C), NOT a hard-coded 0.
    // The first-move edge publishes THREE events, not two (⭐ Q6 round-1 fix): the first,
    // PropBecamePhysicalEvent (@0x822F1560/0x822F1564), is now BODIED -- its payload type,
    // queue and onward Append to the sound module all exist in the tree. The overhead-sign
    // event is also published below. PropVFXLocatorEvent::AddEventSafe @0x822F15C8 and the
    // ResourcePtr-list tail splice remain FLAGGED (see inline).
    // The prop-index math (entity index -> prop pool slot) and the part-copy loop are
    // reproduced as the X360 performs them.
    //
    // ⚠️⚠️ RE-AUDITED STORE-FOR-STORE against the 1032-instruction body on 2026-08-19 (wave
    // Q6), because this function had never actually executed: its only producer,
    // PropManager::OutputUpdatedProps @0x82627EC8, was an inert conductor gate until this
    // wave. Three real divergences were found and are fixed here, each marked ⭐ Q6 inline:
    //   1. the first-move gate read the transform instead of lLinearVelocity (0x822F1518);
    //   2. the whole-prop arm was missing the `if (!IsSmashed())` guard the console branches
    //      on at 0x822F1414-0x822F1420 -- without it a whole-prop event that arrives for an
    //      already-smashed prop runs the retirement bookkeeping (miNumPropsInSim--,
    //      FreePhysicalPropSlot on a stale slot) and republishes a stale pose;
    //   3. the Y LOWER bound assert (console line 762, " fell out of the world ") was absent,
    //      so the one tripwire that names a runaway prop never fired.
    void PropZoneManager::UpdateInstance(PropEntityID lEntityId, Matrix44Affine::InParam lTransform,
                                         Vector3 lLinearVelocity, Vector3 lAngularVelocity, bool lbFrozen,
                                         const PropPhysicsResourcePtr laTypeData, f32 lfTimeStep,
                                         PropEntityIO::OutputBuffer_PostPhysics* lpOutput,
                                         BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        InSceneUpdateInterface* lpSceneInterface = lpOutput->GetSceneInputInterface();                   // DWARF :687
        PropEntityInstance* lpProp;                                                                      // :688
        const PropTypeData* lpType;                                                                      // :689

        CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMath::IsValid( lTransform )", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 722);

        s32  liPropIndex         = lEntityId.GetEntityIndex();                                           // :694
        bool lbFellOutOfTheWorld = lTransform.Pos().GetY() < BrnPhysics::Props::KVF_PROP_FLOOR;          // :696, 0x822F0B9C

        lpProp = &maProps[liPropIndex];
        lpType = laTypeData->GetType(lpProp->GetTypeId());                                               // :700

        CGS_ASSERT_AT(liPropIndex < static_cast<s32>(KU_MAX_LOADED_PROP_INSTANCES),
                      "liPropIndex < static_cast<int32_t>( BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES )", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 734);
        CGS_ASSERT_STREAM_AT(lpProp->IsAddedToScene(),
                             "Entity id: " << CgsDev::E_PRINTMODE_HEXONCE << lEntityId.GetValue() << "\n", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 735);
        CGS_ASSERT_AT(lpProp->GetState() > E_STATIC, "lpProp->GetState() > E_STATIC", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 736);

        if (!lEntityId.IsPart())                                                                         // :708
        {
            CGS_ASSERT_AT(!lpProp->IsSmashed(), "!lpProp->IsSmashed()", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 741);

            static const f32 KF_MAX_VALID_POSITION_ALONG_AXIS = 15000.0f;                                // :714, 0x8201D2BC (a function static on PS3 too)
            CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "IsValid(lTransform)", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 746);
            CGS_ASSERT_STREAM_AT(lTransform.Pos().GetX() < KF_MAX_VALID_POSITION_ALONG_AXIS,
                                 "Exploding prop, resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                     << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash() << "\n",
                                 CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 747);
            CGS_ASSERT_STREAM_AT(lTransform.Pos().GetY() < KF_MAX_VALID_POSITION_ALONG_AXIS,
                                 "Exploding prop, resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                     << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash() << "\n",
                                 CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 748);
            CGS_ASSERT_STREAM_AT(lTransform.Pos().GetZ() < KF_MAX_VALID_POSITION_ALONG_AXIS,
                                 "Exploding prop, resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                     << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash() << "\n",
                                 CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 749);
            CGS_ASSERT_STREAM_AT(lTransform.Pos().GetX() > -KF_MAX_VALID_POSITION_ALONG_AXIS,
                                 "Exploding prop, resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                     << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash() << "\n",
                                 CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 750);
            CGS_ASSERT_STREAM_AT(lTransform.Pos().GetZ() > -KF_MAX_VALID_POSITION_ALONG_AXIS,
                                 "Exploding prop, resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                     << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash() << "\n",
                                 CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 751);
            if (lTransform.Pos().GetY() < -KF_MAX_VALID_POSITION_ALONG_AXIS)                             // :723
            {
                CGS_FAIL_STREAM_AT("Prop " << liPropIndex                                                // :725
                                       << " with resource id: " << CgsDev::E_PRINTMODE_HEXONCE
                                       << laTypeData->GetType(lpProp->GetTypeId())->GetResourceId().GetHash()
                                       << " instance id: " << lpProp->GetInstanceID()
                                       << " position: " << lTransform.Pos()
                                       << " in zone " << static_cast<s32>(lpProp->GetZone())
                                       << " fell out of the world \n ",
                                   CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 762);
            }

            if (!lpProp->IsSmashed())                                                                    // :737
            {
                if (lbFrozen)                                                                            // :743
                {
                    // The body has come to rest: it leaves the simulation and frees its slot.
                    DecrementNumberOfPropsInSim(1);
                    lpProp->SetState(E_MOVED);
                    mCellManager.FreePhysicalPropSlot(lpProp->GetPhysicsIndex());

                    if (lbFellOutOfTheWorld)                                                             // :750
                    {
                        PropVolumeInstanceID lPropVolumeInstanceID;
                        lPropVolumeInstanceID.Set(lEntityId, 0);
                        if (lpProp->IsAddedToContactGen())                                               // :755
                        {
                            RemovePropFromContactGeneration(lpProp, lpType, lPropVolumeInstanceID,       // :757
                                                            lpOutput->GetSceneInputInterface());
                        }
                        if (lpProp->IsAddedToScene())                                                    // :759
                        {
                            RemovePropFromScene(lpProp, lpType, lPropVolumeInstanceID,                   // :761
                                                lpOutput->GetSceneInputInterface(), lpSerialiser);
                        }
                    }
                }
                else
                {
                    mCellManager.IncrementPropsTimeInSim(lpProp->GetPhysicsIndex(), lfTimeStep);
                }

                if (!lbFrozen)
                {
                    u32 luVolumeIndex;                                                                   // :774

                    // @0x822F1500..0x822F1630: the first real movement of a prop is reported once.
                    if (!rw::math::vpu::IsZero(lLinearVelocity, KVF_VELOCITY_FOR_MOVE) && !lpProp->HasMoved())   // :777
                    {
                        lpProp->SetMovedTrue();

                        PropEntityIO::PropBecamePhysicalEvent* lpEvent =
                            lpOutput->GetPropBecamePhysicalEventQueue()->AllocateEventSafe();
                        if (lpEvent != 0)                                                                // :783
                        {
                            lpEvent->mPosition = lpProp->GetWorldTransform().Pos();
                        }

                        PropEntityIO::PropVFXLocatorEvent lVFXEvent;                                     // 0x822F1580..0x822F15C8
                        lVFXEvent.Construct(lpProp->GetWorldTransform(), lpProp->GetTypeId(),
                                            PropEntityIO::PropVFXLocatorEvent::E_EVENTTYPE_PROPHIT);
                        lpOutput->GetPropVFXLocatorQueue()->AddEventSafe(lVFXEvent);

                        if (lpType->IsOverheadSign())                                                    // 0x822F15D8
                        {
                            BrnGameState::GameStateModuleIO::HitOverheadSignEvent lEvent;
                            lEvent.muRaceCarId = static_cast<u8>(liPropIndex);
                            lpOutput->GetHitOverheadSignQueue()->AddEvent(lEvent);
                        }
                    }

                    lpProp->GetWorldTransform() = lTransform;
                    PropVolumeInstanceID lPropVolumeInstanceID;                                          // :773
                    lPropVolumeInstanceID.Set(lEntityId, 0);
                    lpSceneInterface->SetEntityPosition(lEntityId, lpProp->GetWorldTransform().Pos());

                    if (lpProp->IsAddedToContactGen())                                                   // :813
                    {
                        for (luVolumeIndex = 0; luVolumeIndex < lpType->GetNumberOfVolumes(); ++luVolumeIndex)   // :816
                        {
                            lPropVolumeInstanceID.SetVolumeNumber(static_cast<u8>(luVolumeIndex));
                            lpSceneInterface->SetVolumeInstanceTransform(lPropVolumeInstanceID, lTransform);
                        }
                    }
                }
            }
        }
        else
        {
            PropPartEntityInstance* lpPart;                                                              // :833
            const BrnPhysics::Props::PropPartTypeData* lpPartType;                                       // :834
            u32 luVolumeIndex;                                                                           // :836

            CGS_ASSERT_AT(lpProp->IsSmashed(), "lpProp->IsSmashed()", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 869);

            // The part ids count from one: part 0 is the prop itself.
            lpPart = &maParts[lpProp->GetFirstPartIndex() + lEntityId.GetPartIndex() - 1];
            lpPart->mWorldTransform = lTransform;
            lpPartType = &laTypeData->GetType(lpPart->muTypeId)->GetParts()[lpPart->muPartId];           // :842
            PropVolumeInstanceID lPropVolumeInstanceID;                                                  // :835
            lPropVolumeInstanceID.SetPropEntityId(lEntityId);

            if (lbFrozen)                                                                                // :847
            {
                DecrementNumberOfPartsInSim(1);
                CGS_ASSERT_AT(lpPart->mbPhysical, "lpPart->mbPhysical", CGS_ARTIST_UNITY_BRNPROPZONEMANAGER_CPP_FILE, 881);
                lpPart->mbPhysical = false;
                mCellManager.FreePhysicalPartSlot(lpPart->mu8PhysicsIndex);
            }
            else
            {
                mCellManager.IncrementPartsTimeInSim(lpPart->mu8PhysicsIndex, lfTimeStep);
            }

            if (!lbFrozen)
            {
                lpSceneInterface->SetEntityPosition(lEntityId, lpPart->mWorldTransform.Pos());
                if (lpProp->IsAddedToContactGen())                                                       // :866
                {
                    for (luVolumeIndex = 0; luVolumeIndex < lpPartType->GetNumberOfVolumes(); ++luVolumeIndex)   // :869
                    {
                        lPropVolumeInstanceID.SetVolumeNumber(static_cast<u8>(luVolumeIndex));
                        lpSceneInterface->SetVolumeInstanceTransform(lPropVolumeInstanceID, lTransform);
                    }
                }
            }
        }
    }
    // NOTE (X360 tail @ 0x822F18F0-0x822F191C): the build unlinks the passed
    // PropPhysicsResourcePtr (the 5th register arg `a5`) from its resource's intrusive
    // doubly-linked user list and re-points it at itself:
    //     prev = *(a5+12); if (prev) *(prev+16) = *(a5+16);   // splice next over us
    //     next = *(a5+16); if (next) *(next+12) = *(a5+12);   // splice prev over us
    //     *(a5+16) = a5; *(a5+12) = a5;                       // isolate (self-link)
    // This is CgsResource::ResourcePtr's own copy/destroy bookkeeping (prev@+12 / next@+16),
    // NOT zone-manager logic. This recon takes the already-resolved PropPhysicsDataHeader*
    // (not the ResourcePtr wrapper), so those +12/+16 members are not in this TU's model;
    // the splice is intentionally not reproduced (FLAGGED -- belongs to the ResourcePtr type,
    // recovered by its own TU; reproducing it here would require re-typing the parameter and
    // every call site across TUs).
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_CGSENTITYID_H
