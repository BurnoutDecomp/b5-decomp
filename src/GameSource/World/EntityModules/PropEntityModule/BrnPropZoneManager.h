#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/PropEntityModule/BrnPropZoneManager.h
//
// BrnWorld::PropZoneManager  -- owns the loaded prop/part instance pools and forwards
// per-prop scene/sim/contact operations to its embedded PropCellManager. Also homes
// BrnWorld::PropGraphicsManager (the per-zone prop-graphics reference table).
//
// Reconstructed from:
//   - DecFIGS DWARF (BrnPropZoneManager.h)  -> member set / order / method shapes (X360-gated).
//   - BURNOUT_X360_ARTIST.XEX asm           -> behaviour + member offsets (authoritative).
//
// This is the SHIPPED X360/FIGS layout, which is heavily refactored from the older
// LegacySrc PropZoneManager (that version kept a per-instance InstanceIndex table and a
// single combined instance pool; the shipped version splits prop and part pools into
// per-zone "slots", embeds a PropCellManager, and adds respawn/hit/rotation bookkeeping).
//
// LAYOUT (member offsets are X360-console facts pinned by Construct @0x822F0568 and the
// reconstructed bodies; on our x64 PC compile pointer-width widening shifts absolute
// offsets, so these are provenance, not host asserts -- we model the PC layout and do
// not byte-match).
//
// ⚠️ CONSOLE-vs-HOST (corrected 2026-08-12): every absolute offset in the table below is
// an X360 (4-byte-pointer) fact. The embedded PropCellManager's console sizeof is 2432,
// but its PC form is WIDER (mpaProps/mpaPropParts widen 4->8 each), so on the host
// maProps does NOT start at +2432 and none of the following offsets hold. Nothing in
// this TU may transcribe them: every body indexes by named member / sizeof, and the
// only host-pinned facts are the ones _AssertLayout() below states.
//   mCellManager            @ +0        (PropCellManager, console sizeof 2432; PC wider)
//   maProps[5418]           @ +2432     (PropEntityInstance, 80B each; 9 slots * 602)
//   maParts[4518]           @ +435968   (PropPartEntityInstance, 80B each; 9 slots * 502)
//     ⚠️ CORRECTED 2026-08-12: this line used to read +435872 (== 2432 + 5418*80, i.e. the
//     assumption that maParts starts immediately after maProps). The asm says otherwise --
//     BOTH GetPart overloads build the part address as `80*idx + this + 435968`
//     (0x822A437C / 0x822CDCC0: `addis 7` then `addi -0x5900`), and the very next entry
//     below already agrees (435968 + 4518*80 == 797408 == maUsedProps, whereas the old
//     435872 would leave it 96 short). So there are 96 CONSOLE bytes between the two pools
//     that this table does not model. Harmless here -- nothing in this TU addresses either
//     pool by absolute offset -- but do not "derive" one base from the other.
//   maUsedProps             @ +797408   (BitArray<9>  -- which of the 9 prop-pool slots are in use)
//   maUsedParts             @ +797416   (BitArray<9>  -- which of the 9 part-pool slots are in use)
//   maDontRespawnProps      @ +797424   (BitArray<5400>, 680B)
//   maRespawnDifferentProps @ +798104   (BitArray<5400>, 680B)
//   maPreviouslyHitProps    @ +798784   (Profile::HitPropsBitArray == BitArray<300000>, 37504B)
//   mu16NumberOfLoadedProps @ +836288
//   mauStartIndexOfZone[500]      @ +836290  (u16; KU_UNLOADED_ZONE sentinel)
//   mauNumberOfPropsInZone[500]   @ +837290  (u16)
//   mauStartIndexOfParts[500]     @ +838290  (u16)
//   mauNumberOfPartsInZone[500]   @ +839290  (u16)
//   mUsedRotationParams           @ +840296  (BitArray<100>)
//   maRotationParams[100]         @ +840312  (PropEntityRotationParams)
//   mauTrafficLightsToRestore     @ +841232  (Array<u32,80>)
//
// The four per-zone u16 arrays are indexed by zone id (0..499). Each loaded zone is
// assigned ONE prop-pool slot (start index = slot * KU_SIZE_OF_PROP_ZONE_SLOT) and ONE
// part-pool slot (start index = slot * KU_SIZE_OF_PART_ZONE_SLOT); UnloadZone frees them.
#include <cstddef>               // offsetof (_AssertLayout host pins)

#include "types.hpp"
#include "BrnCommonTypes.h"      // Matrix44Affine, Vector3
#include "GameShared/GameClasses/Containers/CgsBitArray.h"  // CgsContainers::BitArray
#include "GameShared/GameClasses/Containers/CgsArray.h"     // CgsContainers::Array
#include "SharedClasses/Physics/Props/BrnPropEntityID.h"    // PropEntityID, PropVolumeInstanceID
#include "BrnPropEntityInstance.h"   // PropEntityInstance, PropPartEntityInstance, PropEntityRotationParams
#include "BrnPropCellManager.h"      // PropCellManager (embedded by value)

#include "GameShared/GameClasses/SceneManager/CgsSceneManagerModuleIO.h" // InSceneUpdateInterface
#include "SharedClasses/Physics/Props/PropRespawnTypesEnum.h"            // BrnPhysics::Props::eRespawnType (GetRespawnType return)
// ⭐ ADDED 2026-08-18 (wave Q round 2): BrnPhysics::Props::KU_MAX_PHYSICAL_PROP_PARTS, the
// bound IsInPhysicalBudgetForParts compares against (its assert message names the constant).
#include "GameSource/Physics/PropManager/SharedIO/BrnPropInputInterface.h"
#include "BrnPropEntityModuleIO.h"    // OutputBuffer_PrePhysics (SendTrafficLightRestoreEvents)
#include "SharedClasses/Physics/Props/BrnPropGraphicsList.h"            // PropGraphics (AddPropGraphics)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"              // gpDebugPrint (RecordHitProp)
#define CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE "..\\..\\..\\GameSource\\World/EntityModules/PropEntityModule/BrnPropZoneManager.h"

namespace BrnPhysics { namespace Props {
    class  PropPhysicsDataHeader;
    class  PropTypeData;
    struct PropZoneData;
    struct PropInstanceData;
    struct PropGraphics;
    struct PropPartGraphics;
    class  PropInputInterface;
}}

// The shipped X360 build threads the prop-entity replay serialiser through the whole
// load/unload/scene path (LoadZone -> LoadProp -> PropCellManager::AddPropToScene), so
// every one of those signatures carries a PropEntitySerialiser*. Pointer-only here --
// the complete type (GameSource/Replays/Serialisers/BrnReplayPropEntitySerialiser.h) is
// included by the .cpp, which actually calls GetStaticLayout(). Same forward declaration
// BrnPropCellManager.h uses, so the two agree.
namespace BrnReplays { class PropEntitySerialiser; }
namespace CgsResource { template <class Type> struct ResourcePtr; }

namespace BrnWorld
{
    namespace PropEntityIO
    {
        class OutputBuffer_PreScene;
        class OutputBuffer_PrePhysics;
        class OutputBuffer_PostPhysics;
    }

    // ---- per-zone slot geometry (DWARF BrnPropZoneManager.h:356/361; X360-confirmed) ----
    static const u32 KU_SIZE_OF_PROP_ZONE_SLOT = 602; // maProps span per zone slot (600 + 2 overhead)
    static const u32 KU_SIZE_OF_PART_ZONE_SLOT = 502; // maParts span per zone slot (500 + 2 overhead)
    static const u16 KU_UNLOADED_ZONE          = 65535; // mauStartIndexOfZone sentinel
    static const u32 KU_NUM_ZONE_SLOTS         = 9;     // simultaneously-loadable zones

    // pool / table capacities (BrnPropConstants; KU_MAX_LOADED_PROPS = 5400 etc.)
    static const u32 KU_MAX_ZONES                 = 500;
    static const u32 KU_MAX_PROP_TYPES            = 500;
    static const u32 KU_MAX_LOADED_PART_INSTANCES = 4500;
    static const u32 KU_MAX_PROP_INSTANCES_PER_ZONE = 600; // BrnPropConstants.h:30
    static const u32 KU_MAX_PROP_PARTS_PER_ZONE     = 500; // BrnPropConstants.h:33
    // LoadProp's E_DONT_RESPAWN tripwire names this one explicitly
    // ("liZoneDataIndex < static_cast< int32_t >( BrnPhysics::Props::
    //   KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE ) || !HasPropBeenHit( liZoneId, liZoneDataIndex )",
    // X360 @0x822F375C `cmpwi r14, 0x258`). Same value (600) as the per-zone prop cap.
    static const u32 KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE = 600;
    static const u32 KU_PROPS_POOL_SIZE           = 5418; // 9 * KU_SIZE_OF_PROP_ZONE_SLOT
    static const u32 KU_PARTS_POOL_SIZE           = 4518; // 9 * KU_SIZE_OF_PART_ZONE_SLOT
    static const u32 KU_MAX_ROTATION_PARAMS       = 100;
    static const u32 KU_MAX_TRAFFIC_LIGHTS_TO_RESTORE = 80;

    // Profile::HitPropsBitArray == BitArray<300000> (DWARF BrnProfile.h:555).
    typedef CgsContainers::BitArray<300000u> HitPropsBitArray;

    // DWARF BrnPropZoneManager.h:737: no prop is popped in closer to the player than this plus its own bounding radius
    // (LoadProp). ARTIST 0x82C4B9B8 splats 3.0f (0x82004270) into 0x82FAD760.
    const VecFloat KVF_MIN_DIST_FROM_PLAYER(3.0f);

    // ========================================================================
    // BrnWorld::PropZoneManager
    // ========================================================================
    // DecFIGS type alignment 128; ARTIST 0x827E04EC places this member at +0x280.
    class CGS_ALIGN(128) PropZoneManager
    {
    public:
        typedef BrnPhysics::Props::PropZoneData          PropZoneData;
        typedef BrnPhysics::Props::PropPhysicsDataHeader PropPhysicsDataHeader;
        typedef CgsResource::ResourcePtr<PropPhysicsDataHeader> PropPhysicsResourcePtr;
        typedef BrnPhysics::Props::PropTypeData          PropTypeData;
        typedef CgsSceneManager::SceneManagerIO::InSceneUpdateInterface InSceneUpdateInterface;

        void Construct();        // 0x822F0568
        bool Prepare();          // 0x...  (DWARF; own pass)
        bool Release();          // 0x...
        void Destruct();         // 0x...

        // Header-inline (0x822DD8FC..0x822DD958, 0x822DECB8..0x822DECD4): an unloaded zone has no props.
        u32  GetNumberOfPropsInZone(u16 lu16ZoneId) const
        {
            if (!IsZoneLoaded(lu16ZoneId))
            {
                return 0;
            }
            return mauNumberOfPropsInZone[lu16ZoneId];
        }
        u32  GetNumberOfPartsInZone(u16 lu16ZoneId) const { return mauNumberOfPartsInZone[lu16ZoneId]; }

        // 0x822A41A8 / 0x822A4298 (both emitted OUT OF LINE; DWARF :114 / :124).
        // Resolve the prop / part instance at (zone, index-within-zone).
        //  * GetProp   asserts luZoneId < KU_MAX_ZONES, mauStartIndexOfZone[zone] !=
        //    KU_UNLOADED_ZONE, luPropIndex < mauNumberOfPropsInZone[zone] and
        //    start+index < KU_MAX_LOADED_PROP_INSTANCES, then returns &maProps[start+index].
        //    ⚠️ CORRECTED: the previous banner claimed it "may return null for an empty
        //    slot" -- the X360 body has no null path at all, it always returns the slot
        //    address (the emptiness checks are the asserts).
        //  * GetPart resolves the owning prop first and returns
        //    &maParts[prop->mu16PartsIndex + luPartIndex] -- so it takes THREE ids, not two
        //    (DWARF: GetPart(uint16_t, uint16_t, uint16_t)); the committed 2-arg
        //    declaration did not match either the DWARF or the asm.
        //  * Both are NON-const in the DWARF and in the asm (they hand out mutable slots).
        PropEntityInstance*     GetProp(u16 lu16ZoneId, u32 luPropIndex);
        PropPartEntityInstance* GetPart(u16 lu16ZoneId, u16 lu16PropIndex, u16 lu16PartIndex);

        // 0x822CDA28 / 0x822CDB90 -- the PropEntityID-keyed overloads (both emitted OUT OF
        // LINE, both left unnamed by IDA; identified by their assert texts
        // "!lEntityId.IsPart()" @BrnPropZoneManager.h:534 and
        // "lEntityId.GetEntityIndex() < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES"
        // @:578). Unlike the (zone, index) pair above these take a GLOBAL entity index:
        //   GetProp -> &maProps[ lEntityId.GetEntityIndex() ]
        //              (asm 0x822CDAF8: idx*5 then <<4 == idx*80, added to this + 0x980)
        //   GetPart -> &maParts[ (maProps[idx].mu16PartsIndex
        //                         + lEntityId.GetPartIndex() - 1) & 0xFFFF ]
        //              (asm 0x822CDCA4: addis 1 / addi -1 / clrlwi 16 == (x-1) mod 65536)
        // Both assert the owner byte is E_ENTITYTYPE_PROP and that GetZone(id) != -1 and
        // IsZoneLoaded(zone). Needed by PropEntityModule::GenerateDispatchLists @0x822FB4F0.
        //
        // BODIED 2026-08-12 (link-closure pass). The two index computations above are
        // asm-attested; the strides come from sizeof(), NOT from the console's literal 80
        // (PropEntityInstance is host-laid-out -- see _AssertLayout()).
        PropEntityInstance*     GetProp(PropEntityID lEntityId);
        PropPartEntityInstance* GetPart(PropEntityID lEntityId);

        // ADDITIVE GROW (link-closure pass, 2026-08-12). 0x822C5FF0 -- the entity-id keyed
        // zone lookup, emitted OUT OF LINE and NAMED by IDA. It fires the owner tripwire and
        // then returns maProps[lEntityId.GetEntityIndex()].mu16ZoneIndex as a SIGNED 16-bit
        // value (`lhz r3, 0x9C6(r11)` == maProps base 0x980 + 70; every caller does
        // `extsh r11, r3; cmpwi r11, -1`, so -1 means "no zone"). It is the assert the two
        // id-keyed accessors above run, and RecordHitProp/WasPropPreviouslyHit call it too.
        // Declaration is additive: no member, layout or sizeof change.
        s16 GetZone(PropEntityID lEntityId) const;

        // 0x822FC168 -- allocate a prop slot + a part slot for the zone, load every prop
        // (LoadProp, unrolled x4 in the X360 build), and register the zone's cells.
        //
        // ⚠️ SIGNATURE CORRECTED 2026-08-12 (prop-spawn wave). The committed declaration
        // carried only the DWARF's four PS3 parameters and returned s32. The shipped X360
        // build passes SIX GPR args plus one vector, and returns nothing:
        //     r3 = this
        //     r4 = lpZoneData                       (lhz 0x18 == muZoneId, lwz 0x14/0x10)
        //     r5 = lpTypes                          (forwarded verbatim as LoadProp's r8)
        //     r6 = lpOutput                         (`mr r3,r6; bl sub_822B9738` ==
        //                                            OutputBuffer_PreScene::GetSceneInputInterface)
        //     r7 = lbReplayActive                   (forwarded verbatim as LoadProp's r10)
        //     r8 = lpSerialiser                     (`stw r27, var_FC` == LoadProp's stack arg)
        //     v1 = lPlayerPosition                  (`vmr128 v127,v1`, replayed into every
        //                                            LoadProp call as `vmr128 v1,v127`)
        //   and the epilogue sets no return value (DWARF :131 agrees: `void LoadZone(...)`).
        // The Vector3 keeps its DWARF position (3rd); the two extra pointers are appended
        // in GPR order after lpOutput, exactly as LoadProp's own save-area slots show.
        void LoadZone(const PropZoneData* lpZoneData, const PropPhysicsDataHeader* lpTypes,
                      Vector3 lPlayerPosition, PropEntityIO::OutputBuffer_PreScene* lpOutput,
                      bool lbReplayActive, BrnReplays::PropEntitySerialiser* lpSerialiser);

        // 0x82303790 -- remove every prop/part of the zone from scene/sim/contact-gen,
        // free its rotation-params slots, and deallocate its prop/part pool slots.
        // ARTIST 0x82307108 passes a ResourcePtr copy and 0x82303D68 releases it.
        void UnloadZone(u16 lu16ZoneId, PropPhysicsResourcePtr lTypes,
                        PropCellManager::RecentlyBrokenPropsArray* lpRecentlyBrokenProps,
                        PropEntityIO::OutputBuffer_PreScene* lpOutput, bool lbInReplay,
                        BrnReplays::PropEntitySerialiser* lpSerialiser);

        // 0x822F0920 -- per-frame physics-result apply for one prop or part instance.
        // The trailing serialiser is asm-attested: `stw r10, 0x220+arg_74` at the prologue,
        // reloaded as `lwz r8, arg_74` for the RemovePropFromScene forward at 0x822F14CC.
        //
        // DWARF BrnPropZoneManager.h:135: the type data is a ResourcePtr by value (UpdateProps builds it at 0x822FB490,
        // the callee releases it at 0x822F18F0).
        void UpdateInstance(PropEntityID lEntityId, Matrix44Affine::InParam lTransform,
                            Vector3 lLinearVelocity, Vector3 lAngularVelocity, bool lbFrozen,
                            PropPhysicsResourcePtr laTypeData, f32 lfTimeStep,
                            PropEntityIO::OutputBuffer_PostPhysics* lpOutput,
                            BrnReplays::PropEntitySerialiser* lpSerialiser);

        // 0x822A4390. A zone is loaded iff its prop start index is not the unloaded sentinel.
        bool IsZoneLoaded(u16 lu16ZoneId) const
        {
            CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES, "luZoneIndex < BrnPhysics::Props::KU_MAX_ZONES",
                "..\\..\\..\\GameSource\\World/EntityModules/PropEntityModule/BrnPropZoneManager.h", 645);
            return mauStartIndexOfZone[lu16ZoneId] != KU_UNLOADED_ZONE;
        }

        // 0x822BC920 -- has this prop (zone + index-within-zone) already been hit?
        // DWARF BrnPropZoneManager.h:181 overload HasPropBeenHit(uint32_t,uint32_t) const.
        bool HasPropBeenHit(u32 luZoneIndex, u32 luPropIndex) const;

        // 0x822BC4D0 -- classify respawn behaviour for a prop from the two per-prop respawn
        // bit sets. DWARF BrnPropZoneManager.h:176 attests the eRespawnType return.
        BrnPhysics::Props::eRespawnType GetRespawnType(PropEntityID lId) const;

        // 0x822BCA60 -- extract this zone's 600-bit previously-hit run into a 10-word (u64[10])
        // LSB-aligned output buffer. (Private helper in the X360; asm-gated, not in DWARF.)
        void GetHitPropsFromZone(CgsContainers::BitArray<KU_MAX_PROP_INSTANCES_PER_ZONE>* lpHitProps, u32 luZoneIndex) const;

        // 0x822CDDE0 -- drain mauTrafficLightsToRestore into the output buffer's prop->traffic
        // interface as restore requests, then clear the list. Called by
        // PropEntityModule::PrePhysicsUpdate.
        void SendTrafficLightRestoreEvents(PropEntityIO::OutputBuffer_PrePhysics* lpOutput);

        // ---- thin forwarders to mCellManager (with a "prop index in zone" precheck) ----
        // ⚠️ All three scene forwarders carry the replay serialiser in the shipped build
        // (asm 0x822F06A0 / 0x822F0740 / 0x822F0880 all do `mr r24, r8` then `mr r8, r24`
        // straight into the PropCellManager call, whose r8 is the PropEntitySerialiser the
        // cell manager hands to SetPropAddedToScene). RemovePropFromSim does NOT -- it takes
        // only r4..r7 and derives the prop-input interface from lpOutput.
        // DWARF :186, body BrnPropZoneManager.cpp:226. ARTIST keeps no copy: expanded in LoadProp (0x822F3CF8..0x822F3D6C).
        void AddPropToScene(PropEntityInstance* lpProp, const PropTypeData* lpType, PropVolumeInstanceID lPropVolumeInstanceID,
                            InSceneUpdateInterface* lpSceneInput, BrnReplays::PropEntitySerialiser* lpSerialiser);
        void AddPropPartsToScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                 PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                 BrnReplays::PropEntitySerialiser* lpSerialiser); // 0x822F06A0
        void RemovePropFromScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                 PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                 BrnReplays::PropEntitySerialiser* lpSerialiser); // 0x822F0740
        void RemovePropPartsFromScene(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                      PropVolumeInstanceID lVolumeInstanceID, InSceneUpdateInterface* lpScene,
                                      BrnReplays::PropEntitySerialiser* lpSerialiser); // 0x822F0880
        void RemovePropFromSim(PropEntityInstance* lpProp, const PropTypeData* lpType,
                               PropVolumeInstanceID lVolumeInstanceID,
                               PropEntityIO::OutputBuffer_PreScene* lpOutput);    // 0x822F07E0

        // 0x822DEF50 (64 insns; DWARF :248) -- the streaming "drop everything" path
        // (PropEntityModule::UpdateInstanceStreaming). Clears every pool/respawn/rotation
        // bit array, resets the cell manager's live counters, marks all 500 zones unloaded,
        // queues a whole-scene entity flush on the scene-update interface and raises the
        // physics side's remove-all request.
        void RemoveAllPropsAndParts(PropEntityIO::OutputBuffer_PreScene* lpOutput);

        // 0x822BCC00 (DWARF :194 overload RecordHitProp(int32_t,int32_t)) -- flag one prop
        // (zone + index-within-zone) as hit in the persistent 300000-bit progression array.
        void RecordHitProp(s32 liZoneIndex, s32 liPropIndex);

        // ====================================================================
        // ⭐ WAVE Q KEYSTONE (2026-08-18) -- BREAKABLE / PHYSICAL PROPS.
        // Everything below was named as a BLOCKER by the park lists in
        // BrnPropEntityModule_PreScene.cpp (P2/P3/P4/P5) and
        // BrnPropEntityModule_Streaming.cpp, because the break pipeline reaches
        // PropCellManager through the PRIVATE mCellManager and reaches the per-zone
        // tables through the PRIVATE mauStartIndexOfZone.
        //
        // Every one of them is a DecFIGS DWARF declaration of THIS class
        // (references/DecFIGS/dwarfdump/.../BrnPropZoneManager.h, source line in the
        // comment), so this is rung-2 shape, not invention. None is emitted out of line
        // in the ARTIST image -- the X360 compiler folded each forwarder into its caller,
        // which is why the callers appear to call PropCellManager directly with
        // `r3 = module + 0x280` (== &mZoneManager == &mCellManager, PropCellManager being
        // embedded at offset 0). De-inlined here per the project convention, exactly as
        // PropGraphicsManager::Reset and PropCellRecord::Constuct already are, so that no
        // caller has to index a foreign private table. The X360 witness for each fold is
        // named per method. Pure addition: no member, layout or sizeof change.
        // ====================================================================

        // DWARF :161. The zone's base slot in maProps. Folded at every use site as the
        // `lhzx` from mauStartIndexOfZone (e.g. inside HasPropBeenHit(PropEntityID) and
        // RecordHitProp(PropEntityID), both `2*(zone + 418145) + this`).
        // ⚠️ ADDRESSES CORRECTED 2026-08-18 (wave Q round 2): this comment used to cite those
        // two as @0x822CDD9C and @0x822CDD04. Both are INTERIOR addresses -- single
        // instructions inside the two bodies -- and neither has a per-address export
        // (.ida-exports/BURNOUT_X360_ARTIST.XEX/0x822CDD9C.json and 0x822CDD04.json do not
        // exist, while 0x822CDD48.json and 0x822CDCD0.json do). The real entry points are
        // @0x822CDD48 and @0x822CDCD0, as the two declarations further down already say.
        s32 GetStartIndexOfZone(u16 lu16ZoneId) const
        {
            return static_cast<s32>(mauStartIndexOfZone[lu16ZoneId]);
        }

        // DWARF :185. The PropEntityID-keyed overload of HasPropBeenHit. EMITTED OUT OF LINE
        // at X360 0x822CDD48 but left UNNAMED by IDA (`sub_822CDD48`); identified by its body:
        // GetZone(id) -> propIndexInZone = id.GetEntityIndex() - mauStartIndexOfZone[zone] ->
        // `cmplwi r5, 0x258` (== KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE) -> HasPropBeenHit(zone,
        // index). Its only caller is PropEntityModule::ProcessContacts @0x822FA890.
        bool HasPropBeenHit(PropEntityID lEntityId) const;

        // DWARF :189. The PropEntityID-keyed overload of RecordHitProp. EMITTED OUT OF LINE at
        // X360 0x822CDCD0, also unnamed (`sub_822CDCD0`): GetZone(id), then
        // RecordHitProp(zone, id.GetEntityIndex() - mauStartIndexOfZone[zone]). Note it does
        // NOT apply the 0x258 gate its HasPropBeenHit twin does. Caller: ProcessContacts.
        void RecordHitProp(PropEntityID lEntityId);

        // DWARF :198 (park P2). The profile round-trip's whole-array install of the persistent
        // "prop already smashed" progression bits. The X360 folds it into
        // PropEntityModule::PreSceneUpdate @0x82309CA0 as
        // `memcpy( module + 0xC3200, lpInput->GetHitPropsBitArray(), 37504 )`, where
        // module+0xC3200 == this(+0x280) + 798784 == maPreviouslyHitProps and
        // 37504 == sizeof(BitArray<300000>).
        void SetHitPropBitArray(const HitPropsBitArray& lrHitProps) { maPreviouslyHitProps = lrHitProps; }

        // DWARF :172. Advance every animated (swinging) prop by one timestep.
        // X360 0x822DF3A0 (202 insns) -- a REAL out-of-line body.
        // PropEntityModule::UpdateProps @0x822FB4E4 is its only caller
        // (`lfsx f1, module, 0xD3378` == mrTimestep; note the float rides f1 and SKIPS r4).
        // ⚠️ BANNER CORRECTED 2026-08-18 (wave Q round 2). This used to say "currently
        // unbodied in the tree", which went stale within round 1: the body landed in
        // PropEntityModule_wQ_06.cpp (at :181 as of the round-3 fix pass; that file is another
        // lane's and its line numbers move -- grep the symbol), NOT at this class's mirrored home
        // BrnPropZoneManager.cpp. It is the only definition in the tree today (no ODR break),
        // but DO NOT mint a second one here when filling out BrnPropZoneManager.cpp -- `cl /c`
        // cannot see a cross-TU duplicate. Moving it to the mirrored home is the wave-Q2
        // fixer's call, since it owns the partfile.
        void UpdateAnimation(f32 lfTimeStep);

        // DWARF :208 (park P5). The per-frame cell sweep. Folded into
        // PropEntityModule::PreSceneUpdate @0x8230ADF4, which calls PropCellManager::Update
        // with r3 = &mZoneManager and r9 = &mauStartIndexOfZone[0]. The DWARF's four logical
        // parameters plus the two the shipped build threads through (the replay flag in r7 and
        // the serialiser in r8) -- see PropCellManager::Update's own note for the r7 evidence.
        void UpdateCollisionStreaming(Vector3 lv3Position, const PropPhysicsDataHeader* lpTypes,
                                      PropCellManager::RecentlyBrokenPropsArray* lpRecentlyBroken,
                                      PropEntityIO::OutputBuffer_PreScene* lpOutput,
                                      bool lbInReplay,
                                      BrnReplays::PropEntitySerialiser* lpSerialiser);

        // DWARF :346 (park P4). The "do not pop a prop in on top of the player" sweep. Folded
        // into PropEntityModule::PreSceneUpdate @0x8230AD00: r3 = &mZoneManager,
        // r8 = &mauStartIndexOfZone[0], v2 = unk_82FAD760 == KVF_MIN_DIST_FROM_PLAYER.
        // DWARF's five logical parameters plus the shipped build's replay serialiser (r7).
        void ClearPropsNearPosition(Vector3 lv3Position, VecFloat lvClearRadius,
                                    const PropPhysicsDataHeader* lpTypes,
                                    PropCellManager::PropInputInterface* lpPropInput,
                                    InSceneUpdateInterface* lpScene,
                                    BrnReplays::PropEntitySerialiser* lpSerialiser);

        // DWARF :255 / :262 / :269 / :276 -- the four contact-generation forwarders (park P3
        // and BreakPropIntoParts). Pure pass-throughs to mCellManager: the X360 folds each and
        // calls the cell manager with `r3 = module + 0x280`, e.g. BreakPropIntoParts
        // @0x822FB168 (RemovePropFromContactGeneration) and @0x822FB28C
        // (AddPropPartsToContactGeneration).
        //
        // ⚠️ AddPropPartsToContactGeneration takes FOUR parameters here but FIVE on
        // PropCellManager: the first part instance is computed by THIS forwarder. Asm witness
        // BreakPropIntoParts @0x822FB25C..0x822FB288 --
        //   `lhz r11,0x48(prop)` (mu16PartsIndex); `rotlwi r10,r11,2; add r11,r11,r10;
        //    slwi r11,r11,4` (== 80 * index, the CONSOLE PropPartEntityInstance stride);
        //   `add r11,r11,r27` (+ &mZoneManager); `addis r5,r11,7; addi r5,r5,-0x5900`
        //    (+ 435968 == the maParts base)  ==>  &maParts[ lpProp->mu16PartsIndex ].
        // The 80 is a CONSOLE stride and does NOT appear below: the array subscript uses
        // sizeof(PropPartEntityInstance) via the host compiler.
        void AddPropToContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                        PropVolumeInstanceID lVolumeInstanceID,
                                        InSceneUpdateInterface* lpScene);
        void AddPropPartsToContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                             PropVolumeInstanceID lVolumeInstanceID,
                                             InSceneUpdateInterface* lpScene);
        void RemovePropFromContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                             PropVolumeInstanceID lVolumeInstanceID,
                                             InSceneUpdateInterface* lpScene);
        void RemovePropPartsFromContactGeneration(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                  PropVolumeInstanceID lVolumeInstanceID,
                                                  InSceneUpdateInterface* lpScene);

        // DWARF :283 (park P3). The recycled-PART sim removal leg. Pure pass-through.
        void RemovePropPartsFromSimIfPhysical(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                              PropVolumeInstanceID lVolumeInstanceID,
                                              PropEntityIO::OutputBuffer_PreScene* lpOutput);

        // DWARF :293 / :297 / :301 / :305. The in-sim population counters PropCellManager keeps
        // and PropEntityModule::ChangePropState bumps. The X360 folds the whole-prop increment
        // into ChangePropState @0x822EF6F0 as a bare `++*(module + 2948)`, i.e.
        // `++mZoneManager.mCellManager.miNumPropsInSim` (2948 == 0x280 + 2308). The DWARF gives
        // all four an int32_t delta, so the folded form is the delta == 1 case.
        // DWARF :323 / :330 / :334 / :338 -- the physical-slot broker. Same fold as the
        // contact-generation block: PropEntityModule::ChangePropState @0x822EF6C0,
        // ProcessPotentialContactWithPart @0x822EEE68 and ProcessBrokenProps @0x822EF040 all
        // call the PropCellManager entry point with `r3 = module + 0x280` (== &mZoneManager),
        // i.e. through a forwarder the compiler erased. Pure pass-throughs.
        bool GetPhysicalPropSlot(PropEntityID lEntityId, s32& lriSlot,
                                 PropEntityID& lrEvictedId, bool& lrbEvicted)
        {
            return mCellManager.GetPhysicalPropSlot(lEntityId, lriSlot, lrEvictedId, lrbEvicted);
        }
        bool GetPhysicalPartSlot(PropEntityID lEntityId, s32& lriSlot,
                                 PropEntityID& lrEvictedId, bool& lrbEvicted)
        {
            return mCellManager.GetPhysicalPartSlot(lEntityId, lriSlot, lrEvictedId, lrbEvicted);
        }
        void FreePhysicalPropSlot(s32 liPhysicsIndex) { mCellManager.FreePhysicalPropSlot(liPhysicsIndex); }
        void FreePhysicalPartSlot(s32 liPhysicsIndex) { mCellManager.FreePhysicalPartSlot(liPhysicsIndex); }

        void IncrementNumberOfPropsInSim(s32 liCount) { mCellManager.miNumPropsInSim += liCount; }
        void IncrementNumberOfPartsInSim(s32 liCount) { mCellManager.miNumPartsInSim += liCount; }
        void DecrementNumberOfPropsInSim(s32 liCount) { mCellManager.miNumPropsInSim -= liCount; }
        void DecrementNumberOfPartsInSim(s32 liCount) { mCellManager.miNumPartsInSim -= liCount; }

        // ⭐ NEW 2026-08-18 (wave Q round 2). DWARF BrnPropZoneManager.h:312 --
        //     `bool IsInPhysicalBudgetForParts(int32_t) const;`
        // The class exposed Increment/Decrement/Free/GetPhysicalPartSlot but NO READER of the
        // part-in-sim counter, which is the single declaration that kept
        // PropEntityModule::ProcessPotentialContactWithPart parked in round 1.
        //
        // No out-of-line X360 body; FOLDED into that function @0x822EEE70..0x822EEE80, MEASURED:
        //     lwz    r11, 0xB88(module)    ; the counter
        //     addi   r11, r11, 1           ; + liCount, and liCount == 1 at that (only) site
        //     cmpwi  r11, 0x1E             ; 30
        //     li     r11, 1 ; ble -> keep  ; <= 30  =>  true
        // module+0xB88 == (module+0x280)+0x908 == mZoneManager.mCellManager.miNumPartsInSim --
        // proved inside the SAME function by the read-modify-write of that member at
        // 0x822EEF6C, which is spelled `lwz/stw 0x908(r28)` with r28 == module+0x280 (AGENTS.md
        // gotcha 2: one pointer, three classes). The bound 30 is named by the sibling assert
        // three instructions later ("liPhysicalPartIndex < static_cast< int32_t > (
        // BrnPhysics::Props::KU_MAX_PHYSICAL_PROP_PARTS )"), and that constant is the committed
        // BrnPropInputInterface.h:61. De-inlined exactly like the Increment/Decrement/
        // FreePhysical* forwarders above.
        // ⚠️ Deliberately NOT also minting the DWARF sibling `IsInPhysicalBudgetForProps()`
        // @:308 -- it takes no argument and no fold has been grounded for it.
        bool IsInPhysicalBudgetForParts(s32 liCount) const
        {
            return ( mCellManager.miNumPartsInSim + liCount )
                   <= static_cast<s32>( BrnPhysics::Props::KU_MAX_PHYSICAL_PROP_PARTS );
        }

        // NOT DWARF-declared on PropZoneManager -- the X360 calls PropCellManager::
        // RecordPropPositions @0x822E1988 DIRECTLY from PropEntityModule::PostPhysicsUpdate
        // @0x823032F8 with `r3 = module + 0x280` (== &mZoneManager == &mCellManager). Modelled
        // as a forwarder rather than by making mCellManager public or minting a friendship the
        // DWARF does not show; the call it makes is exactly the one in the asm.
        // ⚠️ INFERENCE, clearly marked: the *name* is PropCellManager's (rung-1 attested);
        // the *forwarder* is this port's own de-inlining, matching the sibling block above.
        void RecordPropPositions(BrnReplays::PropEntitySerialiser* lpSerialiser,
                                 const PropPhysicsDataHeader* lpTypes);

        // Never called -- host layout tripwires (offsetof inside a member function is legal
        // for private members). Pins the facts the bodies in this TU actually rely on.
        static void _AssertLayout();

    private:
        // 0x822DF050 / 0x822DF1F8 -- own TU.
        s32  AllocatePropInstancesBlock(u32 luSizeOfBlock);
        s32  AllocatePartInstancesBlock(u32 luSizeOfBlock);
        // 0x822C5C40 / 0x822C5E18 -- defined in this TU.
        void DeallocatePropInstancesBlock(u32 luStartOfBlock, u32 luSizeOfBlock);
        void DeallocatePartInstancesBlock(u32 luStartOfBlock, u32 luSizeOfBlock);
        // 0x822F2EF0 (947 insns) -- turn one serialised PropInstanceData record into a live
        // prop entity: validate its cell, claim a rotation-params slot, InitialiseFromData,
        // apply its respawn class, build its part instances, run the "too close to the
        // player" gate and push it into the scene.
        //
        // SIGNATURE (asm-derived; Hex-Rays renders 32 bogus params). The parameter save
        // area (8-byte slots) pins the C++ order exactly, and it matches DWARF :419 plus
        // the two X360-only replay parameters:
        //     slot0  r3  this
        //     slot1  r4  lpiPropPoolIndex   (`lwz r30,0(r4)` in / `stw v+1,0(r10)` out)
        //     slot2  r5  lpiPartPoolIndex   (`lwz r11,0(r5)` in / `stw r28,0(r11)` out)
        //     slot3  r6  liZoneDataPropIndex
        //     slot4  r7  lpZoneData
        //     slot5  r8  lpTypes
        //     slot6+7    lPlayerPosition    <-- the 16-byte VECTOR arg (v1) consumes TWO
        //                                      slots here; that gap is what proves the
        //                                      Vector3 sits BEFORE the trailing pointers
        //                                      (and why r9/r10 home at 0x50/0x58, not
        //                                      0x40/0x48).
        //     slot8  r9  lpScene            (InSceneUpdateInterface*, DWARF :419's last)
        //     slot9  r10 lbReplayActive     (bool; selects WasPropPreviouslyHit over
        //                                    HasPropBeenHit)
        //     slot10 stk lpSerialiser       (`lwz r3, arg_64` -> GetStaticLayout, and the
        //                                    r8 of PropCellManager::AddPropToScene)
        void LoadProp(s32* lpiInOutPoolIndex, s32* lpiInOutPartPoolIndex, s32 liZoneDataIndex,
                      const PropZoneData* lpZoneData, const PropPhysicsDataHeader* lpTypes,
                      Vector3 lPlayerPosition, InSceneUpdateInterface* lpSceneInput,
                      bool lbReplayActive, BrnReplays::PropEntitySerialiser* lpSerialiser);

    private:
        // ---- DWARF-faithful member layout (see header banner for console offsets) ----
        PropCellManager  mCellManager;                                  // +0
        // ARTIST 0x822F0600/0604: array bases +0x980 and +0x6A700.
        CGS_ALIGN(128) PropEntityInstance     maProps[KU_PROPS_POOL_SIZE];             // +2432
        CGS_ALIGN(128) PropPartEntityInstance maParts[KU_PARTS_POOL_SIZE];            // +435872
        CgsContainers::BitArray<KU_NUM_ZONE_SLOTS> maUsedProps;        // which prop slots loaded
        CgsContainers::BitArray<KU_NUM_ZONE_SLOTS> maUsedParts;        // which part slots loaded
        CgsContainers::BitArray<5400u> maDontRespawnProps;
        CgsContainers::BitArray<5400u> maRespawnDifferentProps;
        HitPropsBitArray maPreviouslyHitProps;                         // BitArray<300000>
        u16  mu16NumberOfLoadedProps;
        u16  mauStartIndexOfZone[KU_MAX_ZONES];
        u16  mauNumberOfPropsInZone[KU_MAX_ZONES];
        u16  mauStartIndexOfParts[KU_MAX_ZONES];
        u16  mauNumberOfPartsInZone[KU_MAX_ZONES];
        CgsContainers::BitArray<100u> mUsedRotationParams;
        PropEntityRotationParams maRotationParams[KU_MAX_ROTATION_PARAMS];
        // Array<T,N> is the project's unqualified fixed-array container (CgsArray.h); the
        // DWARF spells it CgsContainers::Array<u32,80u>.
        CgsContainers::Array<u32, KU_MAX_TRAFFIC_LIGHTS_TO_RESTORE> mauTrafficLightsToRestore;

        friend class PropEntityDebugComponent;
    };

    // ========================================================================
    // BrnWorld::PropGraphicsManager -- a 500-entry table mapping a prop *type id* to its
    // ref-counted PropGraphics record. Reconstructed from the DWARF (BrnPropZoneManager.h:436)
    // and the X360 Register body (0x822A9DE8).
    // ========================================================================
    class PropGraphicsManager
    {
    public:
        typedef BrnPhysics::Props::PropGraphics     PropGraphics;
        typedef BrnPhysics::Props::PropPartGraphics PropPartGraphics;

        // BrnPropZoneManager.h:465 -- one table slot: a graphics pointer + a ref count.
        //
        // ⚠️ BANNER CORRECTED 2026-08-12. The old comment claimed an "8-byte slot (X360
        // `8*type + base`)" and hand-padded to it. 8 is the CONSOLE stride (4-byte pointer
        // + refcount + 3 pad); on our x64 host the pointer is 8 bytes, so the real slot is
        // 16 bytes. The explicit tail padding is therefore wrong on both targets and is
        // dropped -- the compiler's own alignment gives the host stride, indexing goes
        // through maPropGraphicsReferences[type] (i.e. sizeof), and _AssertLayout() below
        // states the host fact instead of a transcribed console constant.
        struct PropGraphicsReference
        {
            const PropGraphics* mpPropGraphics;  // console +0, host +0
            u8                  mu8RefCount;      // console +4, host +sizeof(void*)
        };

        bool Prepare();          // 0x... own pass
        bool Release();          // 0x...

        // ADDITIVE (prop-spawn wave phase 2, 2026-08-12) -- the whole-table reset the X360
        // folds INLINE into the head of PropEntityModule::CachePropGraphicsLists
        // @0x822DBF28: 500 iterations of `stw 0, 0(slot); stb 0, 4(slot); slot += 8` over
        // module+0xD21C4, which is this object. De-inlined here per the project convention
        // so the caller does not index a foreign private table -- and, critically, so the
        // console's 8-byte slot stride does not travel into the host build (the host slot
        // is 16 bytes; the loop below goes through sizeof). Header inline: the console
        // emits no out-of-line body. Pure addition -- no member or layout change.
        void Reset()
        {
            for (u32 luType = 0; luType < KU_MAX_PROP_TYPES; ++luType)
            {
                maPropGraphicsReferences[luType].mpPropGraphics = 0;
                maPropGraphicsReferences[luType].mu8RefCount    = 0;
            }
        }

        // 0x822A9DE8 -- register a prop-graphics record under its type id; bump ref count
        // if the slot is already populated, else install it with ref count 1. Returns true.
        bool Register(const PropGraphics* lpPropGraphics);
        bool UnRegister(u32 luType);  // 0x... own pass

        // DWARF :455 / :460. The X360 emits neither out of line (they are header inlines
        // folded at every call site), so only their DECLARATION SHAPE is attested; the
        // bodies below are the table lookups the shape and the member set force.
        const PropGraphics*     GetPropGraphics(u32 luType) const;
        const PropPartGraphics* GetPropPartGraphics(u32 luPropType, u32 luPropPartType) const;

    private:
        // DWARF :473. The install half of Register @0x822A9DE8, which the X360 folded into
        // its caller (`stw r29,0(slot); li r11,1; stb r11,4(slot)`); de-inlined here per the
        // project convention and called from Register.
        void AddPropGraphics(const PropGraphics* lpPropGraphics);
        // DWARF :477. PARKED -- no body. Its only caller, UnRegister, is not emitted in the
        // X360 image either (nothing in the ledger references it), so the refcount-decrement
        // / slot-clear policy has no attestation at all. Declaration retained (DWARF shape);
        // inventing a body would be fabrication.
        void RemovePropGraphics(u32 luType);

        PropGraphicsReference maPropGraphicsReferences[KU_MAX_PROP_TYPES]; // +0

    public:
        static void _AssertLayout();
    };

    // ========================================================================
    // PropGraphicsManager::AddPropGraphics (DWARF BrnPropZoneManager.h:473)
    // ------------------------------------------------------------------------
    // DWARF-declared install helper. Register @0x822A9DE8 does not call it: ARTIST and the PS3
    // body (0x129234) store into the slot Register already indexed, so Register spells the
    // two stores itself. No ARTIST copy of this helper exists.
    inline void PropGraphicsManager::AddPropGraphics(const PropGraphics* lpPropGraphics)
    {
        CGS_ASSERT(lpPropGraphics != 0, "lpPropGraphics");

        const u32 luType = lpPropGraphics->muTypeId;
        CGS_ASSERT(luType < KU_MAX_PROP_TYPES, "luType < BrnPhysics::Props::KU_MAX_PROP_TYPES");

        PropGraphicsReference& lrReference = maPropGraphicsReferences[luType];
        lrReference.mpPropGraphics = lpPropGraphics;
        lrReference.mu8RefCount    = 1;
    }

    // DWARF :346 (park P4) -- folded into PreSceneUpdate @0x8230AD00.
    inline void PropZoneManager::ClearPropsNearPosition(Vector3 lv3Position, VecFloat lvClearRadius,
                                                 const PropPhysicsDataHeader* lpTypes,
                                                 PropCellManager::PropInputInterface* lpPropInput,
                                                 InSceneUpdateInterface* lpScene,
                                                 BrnReplays::PropEntitySerialiser* lpSerialiser)
    {
        mCellManager.ClearPropsNearPosition(lv3Position, lvClearRadius, lpTypes, lpPropInput,
                                            lpScene, lpSerialiser, mauStartIndexOfZone);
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
    inline PropEntityInstance* PropZoneManager::GetProp(PropEntityID lEntityId)
    {
        CGS_ASSERT_AT(!lEntityId.IsPart(), "!lEntityId.IsPart()", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 534 /* ARTIST 0x822CDA64 */);
        CGS_ASSERT_AT(lEntityId.GetEntityIndex() < KU_MAX_LOADED_PROP_INSTANCES,
                      "lEntityId.GetEntityIndex() < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES",
                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 537 /* ARTIST 0x822CDAC4 */);

        PropEntityInstance* lpProp = &maProps[lEntityId.GetEntityIndex()];
        CGS_ASSERT_AT(GetZone(lEntityId) != -1, "GetZone( lEntityId ) != -1", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 540 /* ARTIST 0x822CDB30 */);
        CGS_ASSERT_AT(IsZoneLoaded(GetZone(lEntityId)), "IsZoneLoaded( GetZone( lEntityId ) )",
                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 541 /* ARTIST 0x822CDB70 */);

        return lpProp;
    }

    // ========================================================================
    // PropZoneManager::GetProp @ 0x822A41A8
    // ------------------------------------------------------------------------
    // Resolve (zone id, index-within-zone) to its prop-pool slot. Four tripwires, then the
    // slot address -- there is NO null return path in the shipped body.
    inline PropEntityInstance* PropZoneManager::GetProp(u16 lu16ZoneId, u32 luPropIndex)
    {
        CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES,
            "luZoneId < 500", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 555 /* ARTIST 0x822A41D8 */);

        const u16 lu16StartIndex = mauStartIndexOfZone[lu16ZoneId];
        CGS_ASSERT_AT(lu16StartIndex != KU_UNLOADED_ZONE,
            "luStartIndex != KU_UNLOADED_ZONE",
                CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 558 /* ARTIST 0x822A420C */);

        CGS_ASSERT_AT(luPropIndex < mauNumberOfPropsInZone[lu16ZoneId],
            "luInstanceId < mauNumberOfPropsInZone[luZoneId]",
                CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 559 /* ARTIST 0x822A4240 */);

        const u32 luPoolIndex = lu16StartIndex + luPropIndex;
        CGS_ASSERT_AT(luPoolIndex < KU_MAX_LOADED_PROP_INSTANCES,
            "luStartIndex + luInstanceId < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES",
                CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 560 /* ARTIST 0x822A4268 */);

        return &maProps[luPoolIndex];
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
    inline PropPartEntityInstance* PropZoneManager::GetPart(PropEntityID lEntityId)
    {
        CGS_ASSERT_AT(lEntityId.GetEntityIndex() < KU_MAX_LOADED_PROP_INSTANCES,
                      "lEntityId.GetEntityIndex() < BrnPhysics::Props::KU_MAX_LOADED_PROP_INSTANCES",
                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 578 /* ARTIST 0x822CDBF8 */);

        PropEntityInstance* lpParentProp = &maProps[lEntityId.GetEntityIndex()];
        CGS_ASSERT_AT(GetZone(lEntityId) != -1, "GetZone( lEntityId ) != -1", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 581 /* ARTIST 0x822CDC60 */);

        u16 luPartIndex = lpParentProp->mu16PartsIndex;
        luPartIndex += lEntityId.GetPartIndex() - 1;
        PropPartEntityInstance* lpPart = &maParts[luPartIndex];
        return lpPart;
    }

    // ========================================================================
    // PropZoneManager::GetPart @ 0x822A4298
    // ------------------------------------------------------------------------
    // Resolve (zone id, prop-index-within-zone, part-index-within-prop) to its part-pool
    // slot. The X360 resolves the owning prop first (same start-index math as GetProp),
    // reads its first-part slot (`lhz r11, 0x9C8(r11)` == maProps[i].mu16PartsIndex) and
    // adds the part index -- so the part pool is indexed by the PROP's mu16PartsIndex, not
    // by the zone's part start index.
    inline PropPartEntityInstance* PropZoneManager::GetPart(u16 lu16ZoneId, u16 lu16PropIndex, u16 lu16PartIndex)
    {
        CGS_ASSERT_AT(lu16ZoneId < KU_MAX_ZONES,
            "luZoneId < BrnPhysics::Props::KU_MAX_ZONES",
                                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 600 /* ARTIST 0x822A42CC */);

        // u32, as the assert text names it (luStartIndex); ARTIST keeps it in r27.
        const u32 luStartIndex = mauStartIndexOfZone[lu16ZoneId];
        CGS_ASSERT_AT(luStartIndex != KU_UNLOADED_ZONE,
            "luStartIndex != KU_UNLOADED_ZONE",
                                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 603 /* ARTIST 0x822A4300 */);
        CGS_ASSERT_AT(lu16PropIndex < mauNumberOfPropsInZone[lu16ZoneId],
            "luPropIndex < mauNumberOfPropsInZone[luZoneId]",
                                      CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 604 /* ARTIST 0x822A4338 */);

        const PropEntityInstance& lrProp = maProps[luStartIndex + lu16PropIndex];
        return &maParts[lrProp.mu16PartsIndex + lu16PartIndex];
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
    inline BrnPhysics::Props::eRespawnType PropZoneManager::GetRespawnType(PropEntityID lId) const
    {
        if (maDontRespawnProps.IsBitSet(lId.GetEntityIndex()))
        {
            CGS_ASSERT_AT(!maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex()),
                       "!maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex())", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 670);
            return BrnPhysics::Props::E_DONT_RESPAWN;
        }

        if (maRespawnDifferentProps.IsBitSet(lId.GetEntityIndex()))
        {
            CGS_ASSERT_AT(!maDontRespawnProps.IsBitSet(lId.GetEntityIndex()),
                       "!maDontRespawnProps.IsBitSet(lId.GetEntityIndex())", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 676);
            return BrnPhysics::Props::E_RESPAWN_CHANGED;
        }

        return BrnPhysics::Props::E_RESPAWN;
    }

    // ========================================================================
    // PropZoneManager::HasPropBeenHit @ 0x822BC920
    // ------------------------------------------------------------------------
    // Test whether a given prop (addressed by zone + index-within-zone) has its previously-hit
    // bit set. The flat bit index is KU_MAX_PROP_INSTANCES_PER_ZONE (600) * zoneIndex + propIndex
    // into maPreviouslyHitProps (BitArray<300000>).
    inline bool PropZoneManager::HasPropBeenHit(u32 luZoneIndex, u32 luPropIndex) const
    {
        CGS_ASSERT_AT(luZoneIndex < KU_MAX_ZONES, "luZoneIndex < BrnPhysics::Props::KU_MAX_ZONES", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 715);

        const u32 luBitIndex = KU_MAX_PROP_INSTANCES_PER_ZONE * luZoneIndex + luPropIndex;
        return maPreviouslyHitProps.IsBitSet(luBitIndex);
    }

    // ========================================================================
    // PropZoneManager::RecordHitProp @ 0x822BCC00
    // ------------------------------------------------------------------------
    // Flag one prop as hit in the persistent progression bit set. The flat bit index is the
    // same 600*zone + index addressing HasPropBeenHit reads back. The X360 body is mostly
    // the "Recording hit prop. Zone index: ... Prop index: ... array index: ..." debug
    // stream plus the three tripwires; the state change is the single SetBit.
    inline void PropZoneManager::RecordHitProp(s32 liZoneIndex, s32 liPropIndex)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)                                            // DWARF BrnPropZoneManager.h:707
        {
            *CgsDev::Log::gpDebugPrint << "Recording hit prop. Zone index: " << liZoneIndex << " Prop index: " << liPropIndex
                                       << " array index: " << KU_MAX_PROP_INSTANCES_PER_ZONE * liZoneIndex + liPropIndex << "\n";
        }
        CGS_ASSERT_STREAM_AT(liPropIndex < static_cast<s32>(KU_MAX_PROP_INSTANCES_PER_ZONE),             // :709
                             "Zone: " << liZoneIndex << " Prop index: " << liPropIndex << "\n", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 763);
        CGS_ASSERT_AT(liZoneIndex < static_cast<s32>(KU_MAX_ZONES),                                      // :710
                      "liZoneIndex < static_cast<int32_t>(BrnPhysics::Props::KU_MAX_ZONES)", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 764);
        maPreviouslyHitProps.SetBit(KU_MAX_PROP_INSTANCES_PER_ZONE * liZoneIndex + liPropIndex);
    }

    // DWARF :189 -- X360 0x822CDCD0 (unnamed `sub_822CDCD0`). Note the asm loads
    // mauStartIndexOfZone[zone] BEFORE the owner tripwire and applies NO 0x258 gate.
    inline void PropZoneManager::RecordHitProp(PropEntityID lEntityId)
    {
        u32 luZone            = GetZone(lEntityId);
        u32 luStartIndex      = GetStartIndexOfZone(luZone);   // read before the owner tripwire (0x822CDD04)
        u32 luPropIndexInZone = lEntityId.GetEntityIndex() - luStartIndex;
        RecordHitProp(luZone, luPropIndexInZone);
    }

    // DWARF :283 (park P3) -- pure pass-through.
    inline void PropZoneManager::RemovePropPartsFromSimIfPhysical(PropEntityInstance* lpProp, const PropTypeData* lpType,
                                                           PropVolumeInstanceID lVolumeInstanceID,
                                                           PropEntityIO::OutputBuffer_PreScene* lpOutput)
    {
        mCellManager.RemovePropPartsFromSimIfPhysical(lpProp, lpType, lVolumeInstanceID, lpOutput);
    }

    // DWARF :185 -- X360 0x822CDD48 (unnamed `sub_822CDD48`).
    // `return propIndexInZone < KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE && HasPropBeenHit(zone, propIndexInZone);`
    // The `cmplwi r5, 0x258` gate is UNSIGNED, so a negative (below-base) index also fails it.
    inline bool PropZoneManager::HasPropBeenHit(PropEntityID lEntityId) const
    {
        u32 luZoneIndex = GetZone(lEntityId);
        u32 luPropIndex = lEntityId.GetEntityIndex() - GetStartIndexOfZone(luZoneIndex);
        return luPropIndex < KU_MAX_NON_PERSISTENT_PROPS_PER_ZONE && HasPropBeenHit(luZoneIndex, luPropIndex);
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
    inline void PropZoneManager::SendTrafficLightRestoreEvents(PropEntityIO::OutputBuffer_PrePhysics* lpOutput)
    {
        CGS_ASSERT_AT(lpOutput != 0, "lpOutput", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 1091);

        // Write-lock handle to the prop->traffic hand-off interface (X360 returns this+11296).
        PropEntityIO::PropToTrafficInterface* lpPropToTrafficInterface =
            reinterpret_cast<PropEntityIO::PropToTrafficInterface*>(lpOutput->GetPropToTrafficInterface());
        CGS_ASSERT_AT(lpPropToTrafficInterface != 0, "lpPropToTrafficInterface", CGS_ARTIST_BRNPROPZONEMANAGER_H_FILE, 1095);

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
}
