#pragma once

// BrnReplays::PropSerialiserFrame -- the per-frame snapshot the prop-entity replay
// serialiser records/plays back. No DWARF recovered for this type, so most of it is modelled as an
// opaque fixed-size frame whose named members are the reset-flag bytes that
// PropEntitySerialiser::CheckPreviousFrameCleared @0x822CD650 and ::RemoveAllLoadedZones
// @0x822CD790 zero by hand. Everything else is held as undecoded blocks. All access is BY NAME.
// GROW this home (do not redefine it) when the PropSerialiserFrame TU family is reconstructed.
//
// [2026-08-12 GROW -- the loaded-zone table at frame +0x0000 is now DECODED.] The first
// 0x5E9 bytes are not opaque: they are a BrnReplayArray<PropLoadedZoneRecord, 9>. Four X360
// bodies agree, and between them they pin the element type, the stride, the capacity and
// the count byte:
//   * BrnReplayArray<PropLoadedZoneRecord,9>::operator[] @0x822AA058 -- bounds-checks the
//     index against `lbz 0x5E8(this)` and returns `mulli index,0xA8; add this`. So the
//     element buffer STARTS AT THE FRAME BASE, the stride is 168 (0xA8), and the u8 live
//     count sits at 9*168 == 0x5E8. (Assert: BrnReplayArray.h:93.)
//   * AllocateLoadedZoneRecord @0x822AA150 -- `cmplwi 0x5E8(this), 9` ("Length: <n> is over
//     max length: 9", BrnReplayArray.h:103), returns element[count], post-increments the
//     byte. Capacity N == 9, matching BrnPropZoneManager's KU_NUM_ZONE_SLOTS.
//   * GetZone @0x822BBBB8 -- linear search of [0, count) comparing element word 0 to the
//     zone id, so PropLoadedZoneRecord's first dword is the zone id.
//   * SetPropAddedToScene @0x822BBC28 / IsPropAddedToScene @0x822CD818 /
//     WasPropPreviouslyHit @0x822CD920 -- two DISTINCT 600-bit runs inside the element, at
//     +0x08 and +0x58 (see PropLoadedZoneRecord below).
// Consequence: the byte the recon previously called `mbZonesLoaded` IS that array's
// muLength. RemoveAllLoadedZones' lone `stb 0` at frame +0x5E8 is literally "set the loaded
// zone count to zero", which is why that one write drops every zone at once.
//
// X360 attestation for the frame SIZE and the named flag offsets:
//   * The static layout buffer is 0x7480 (29824) bytes (Construct arg @0x8264C6DC,
//     `li r7,0x7480`). It holds TWO PropSerialiserFrame copies -- the "previous"
//     frame at static-base +0 and the "live" frame at static-base +0x3A20 (14880)
//     -- so each frame is 0x3A20 (14880) bytes. PropEntitySerialiser::operator path
//     copies one whole 14880-byte frame onto the other (operator_ @ PropSerialiserFrame).
//   * CheckPreviousFrameCleared @0x822CD650 / RemoveAllLoadedZones @0x822CD790 write
//     `stb 0` to bytes inside the LIVE frame; offsets below are static-base offsets
//     minus 0x3A20 to make them frame-relative:
//         static 0x4008 -> frame 0x05E8   (also the lone byte RemoveAllLoadedZones clears)
//         static 0x4020 -> frame 0x0600
//         static 0x5010 -> frame 0x15F0
//         static 0x6000 -> frame 0x25E0
//         static 0x620C -> frame 0x27EC
//         static 0x6A10 -> frame 0x2FF0
//         static 0x7220 -> frame 0x3800
//         static 0x7330 -> frame 0x3910
//         static 0x7432 -> frame 0x3A12
//     They are the per-sub-array "added to scene" reset flags the frame keeps; the
//     exact role of each is not separately attested, so they carry generic grounded
//     names indexed by their frame offset.
//
// =============================================================================================
// [2026-08-18 GROW -- THE WHOLE FRAME IS DECODED. The pad ladder is GONE.]  wave Q round 2,
// replay-frame shared-header owner.  PropSerialiserFrame is NINE BrnReplayArray members and
// nothing else; every one of the nine `stb 0` bytes CheckPreviousFrameCleared writes is one of
// those arrays' muLength.  The decode is MEASURED, from four X360 bodies that walk the frame:
//
//   * PropSerialiserFrame::Read @0x82653120 is the roll call.  Its first nine calls are
//     `<array>.Read(lpSerialiser)` on, in order, `this+0` (0x82651058), +0x610 (0x826514F0),
//     +0x1600 (0x82651738), +0x25F0 (0x82651980), +0x27F0 (0x82651BC8), +0x3000 (0x82651E10),
//     +0x3810 (0x82652058), +0x3912 (0x82652058 again -- SAME instantiation, so those two
//     arrays have the same T and N) and +0x5F0 (0x826512A8 == the <u32,4> Read the committed
//     BrnReplayArray.h banner already names).  Nine bases, nine arrays, no other member.
//   * WriteProp @0x822BB528 PushBacks into +0x610 (0x822AA440), +0x1600 (0x822AA5B8) and
//     +0x25F0 (0x822AA730); WritePart @0x822BB718 into +0x27F0 (0x822AA8A8), +0x3000
//     (0x822AAA20), +0x3810 and +0x3912 (both 0x822AAB98).
//   * GetPropTransform @0x822BB920 indexes +0x1600 then +0x610; GetPartTransform @0x822BBA18
//     indexes +0x3000 then +0x27F0; IsCellActive @0x822BBDA0 scans +0x5F0 with the count at
//     +0x600; PropCellManager::RecordPropPositions @0x822E1A64 PushBacks into +0x5F0.
//
//   ELEMENT SIZE / CAPACITY, from each accessor's own guard (all read by me from the asm):
//     +0x610  stride 16, count @+0xFE0, PushBack guard `cmplwi 0xFE`   -> 16-byte T, N = 254
//     +0x1600 stride 16, count @+0xFE0, PushBack guard `cmplwi 0xFE`   -> 16-byte T, N = 254
//     +0x25F0 stride  2, count @+0x1FC, PushBack guard `cmplwi 0xFE`   -> u16,       N = 254
//     +0x27F0 stride 16, count @+0x800, PushBack guard `cmplwi 0x80`   -> 16-byte T, N = 128
//     +0x3000 stride 16, count @+0x800, PushBack guard `cmplwi 0x80`   -> 16-byte T, N = 128
//     +0x3810 stride  2, count @+0x100, PushBack guard `cmplwi 0x80`   -> u16,       N = 128
//     +0x3912 stride  2, count @+0x100, PushBack guard `cmplwi 0x80`   -> u16,       N = 128
//     +0x05F0 stride  4, count @+0x010, PushBack guard `cmplwi 4`      -> u32,       N = 4
//     +0x0000 stride 168, count @+0x5E8, alloc guard `cmplwi 9`        -> the record, N = 9
//
//   MEMBER NAMES: three are ATTESTED VERBATIM by the streamed asserts KeyFrameRead @0x826586B0
//   (and Read @0x82653120 / Write @0x82657FE0) build at BrnReplayPropEntitySerialiser.h:420/:421 --
//   "maPropPositions.GetLength(): ", " maTypes.GetLength(): ", " maPropOrientations.GetLength(): ".
//   The other six names below are DESCRIPTIVE (by role + symmetry), not attested.
//   NOTE for anyone touching BrnReplayArray.h: those asserts also attest the accessor spelling
//   `GetLength()`, which the committed template does not have -- see the report in
//   scratchpad/waveQ2/replays.owner.md.
//
//   ELEMENT TYPES: the two "16-byte T" pairs are a POSITION and an ORIENTATION array.  The
//   position element is the source/destination of the transform's Pos row verbatim
//   (WriteProp `addi r4, r31, 0x30` == &Matrix44Affine::wAxis; GetPropTransform stores the
//   element straight back to out+0x30), so it is a Vector3.  The orientation element is a unit
//   quaternion: GetPropTransform multiplies it by rw::math::vpu::detail::gSqrt2s and expands it
//   with the exact instruction sequence the committed rw::physics::Quaternion::
//   UnitQuaternionToMatrix carries (same permute constants unk_82CDA3D0/450/410, same
//   `vrlimi128 mask=2` rotates 0/3/2, same vpermwi128 0x60/0x84) -- see the .cpp banner.
//
//   HOST-vs-CONSOLE (gotcha 1): NOTHING here is a transcribed console offset.  All nine members
//   are real typed objects and every offset above is reproduced by natural C++ alignment on the
//   x64 host, because every element type is a fixed-width POD with no pointer to widen:
//   BrnReplayArray<T,N> is `T maElements[N]; u8 muLength;`, so alignof is alignof(T) and the
//   16-byte-aligned Vector3/Quaternion arrays round 0x..E1 up to 0x..F0 exactly as the console
//   does.  _AssertLayout below pins all nineteen numbers; if a future edit breaks one, the
//   static_assert fires rather than a silent stride mismatch.
// =============================================================================================

#include <cstddef>                                                  // offsetof (uncalled _AssertLayout)

#include "types.hpp"
#include "BrnCommonTypes.h"                                         // Vector3, Matrix44Affine (rw::math::vpu)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"           // CgsContainers::BitArray<600>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/math/vpu/matrix44affine_operation.h"                    // Matrix44AffineFromQuaternion
#include "vendor/renderware/physics/JointFrames.hpp"                 // rw::math::vpu::QuaternionFromMatrix44Affine
#include "GameSource/Replays/BrnReplayArray.h"                       // BrnReplayArray<T,N>
#include "rw/math/vpu/vector4_operation.h"                           // vpu::IsSimilar(Quaternion) (_asmIsSimilarV4)

// The original header's path, as ARTIST's asserts of the inline members load it (0x82016290).
#define CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.h"

namespace BrnReplays
{
    // Forward declaration so the frame methods can take a BaseSerialiser*.
    class BaseSerialiser;

    // Size of one prop-serialiser frame (X360: 0x3A20). Two of these plus a small
    // tail make up the 0x7480 static-layout buffer.
    static const u32 KU_PROP_FRAME_SIZE = 0x3A20;

    // Per-zone prop capacity. 600 == BrnPhysics::Props::KU_MAX_PROP_INSTANCES_PER_ZONE
    // (BrnPropConstants.h:30, mirrored in BrnPropZoneManager.h). Spelled locally rather than
    // pulling the world-module header into the replay layer; the value is independently
    // pinned by this file's own X360 bodies (`cmplwi r28, 0x258` in IsPropAddedToScene /
    // SetPropAddedToScene / WasPropPreviouslyHit, and the streamed "< 600" assert operand).
    static const u32 KU_PROPS_PER_ZONE = 600;

    // Loaded-zone table capacity -- `cmplwi 0x5E8(this), 9` in AllocateLoadedZoneRecord
    // @0x822AA150 ("is over max length: 9"). Same 9 as PropZoneManager's KU_NUM_ZONE_SLOTS.
    static const u8  KU_MAX_LOADED_ZONES = 9;

    // Per-frame record capacities. Each is the N its own accessors bake (see the frame banner):
    //   254 -- `cmplwi 0xFE` in the PushBacks at 0x822AA440 / 0x822AA5B8 / 0x822AA730, and the
    //          count-byte offsets 0xFE0 (== 254*16) / 0x1FC (== 254*2).
    //   128 -- `cmplwi 0x80` in the PushBacks at 0x822AA8A8 / 0x822AAA20 / 0x822AAB98, and the
    //          count-byte offsets 0x800 (== 128*16) / 0x100 (== 128*2).
    //     4 -- `cmplwi 4` in the PushBack the console folded into PropCellManager::
    //          RecordPropPositions @0x822E1A6C, count byte at +0x10 (== 4*4).
    // The 254/128 pair is also what PropCellManager::RecordPropPositions tests against before
    // streaming its "Prop replay full" / "Prop part replay full" warnings.
    static const u8  KU_MAX_RECORDED_PROPS = 254;
    static const u8  KU_MAX_RECORDED_PARTS = 128;
    static const u8  KU_MAX_RECORDED_CELLS = 4;

    // One loaded-zone record AddLoadedZone @0x822E7738 fills, and the element type of the
    // frame's BrnReplayArray. sizeof == 168 (0xA8), fixed by the `mulli index,0xA8` stride in
    // operator[] @0x822AA058 -- and it stays 168 on the x64 host because every member is a
    // fixed-width POD (no pointers to widen).
    //
    // The two 600-bit runs are the reason AddLoadedZone's "zero the payload" shows up in the
    // asm as TWO 0x50-byte runs of `std 0` (x10 from +0x08, x10 from +0x58) rather than one
    // 0xA0 run: they are two separate CgsContainers::BitArray<600> members, each 10 u64
    // fields == 80 bytes. Which run is which is attested by the callers' index arithmetic:
    //   +0x08 : `8 * ((index >> 6) + 1)`   IsPropAddedToScene @0x822CD818,
    //                                      SetPropAddedToScene @0x822BBC28 (`addi r27,r31,8`)
    //   +0x58 : `8 * ((index >> 6) + 11)`  WasPropPreviouslyHit @0x822CD920
    struct PropLoadedZoneRecord
    {
        s32 miZoneId;        // @0x00 set to the zone id by AddLoadedZone; the GetZone search key
        s32 mPad04;          // @0x04 untouched by AddLoadedZone (alignment before the bit runs)

        // @0x08 "is this prop currently in the scene?" -- the run Set/IsPropAddedToScene drive.
        CgsContainers::BitArray<KU_PROPS_PER_ZONE> maPropsAddedToScene;
        // @0x58 "had this prop already been hit when the replay was recorded?" -- the run
        // WasPropPreviouslyHit tests so a played-back zone respawns exactly what it did live.
        CgsContainers::BitArray<KU_PROPS_PER_ZONE> maPropsPreviouslyHit;

        // The record compare the generic DefaultAreDifferentFunctor negates: the zone id, then each run through
        // BitArray's operator== (ARTIST 0x82653CBC..0x82653D3C: the id word, then the byte loops over +0x08 and +0x58).
        bool operator==(const PropLoadedZoneRecord& lOther) const
        {
            return miZoneId == lOther.miZoneId
                && maPropsAddedToScene == lOther.maPropsAddedToScene
                && maPropsPreviouslyHit == lOther.maPropsPreviouslyHit;
        }

        // Never called; pins the record layout the console's index arithmetic assumes.
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((offsetof(PropLoadedZoneRecord, miZoneId) == 0x00),
                          "PropLoadedZoneRecord::miZoneId is the GetZone search key at +0");
            CGS_STATIC_ASSERT((offsetof(PropLoadedZoneRecord, maPropsAddedToScene) == 0x08),
                          "added-to-scene bit run at +0x08 (8*((i>>6)+1))");
            CGS_STATIC_ASSERT((offsetof(PropLoadedZoneRecord, maPropsPreviouslyHit) == 0x58),
                          "previously-hit bit run at +0x58 (8*((i>>6)+11))");
            CGS_STATIC_ASSERT((sizeof(PropLoadedZoneRecord) == 0xA8),
                          "168-byte element stride (mulli index,0xA8 @0x822AA058)");
        }
    };

    // The float-element compares each own a tolerance: two f32 0.0001 words side by side in .data, 0x82F2A590 for the Vector3
    // instantiations (read at 0x826548B0 and 0x82655A68) and 0x82F2A594 for the Quaternion ones (0x82654EC0 and 0x82656160),
    // so each is a static of its own compare, and not const (a const would stand in .rdata). ARTIST loads the word with
    // `lvewx` and splats it with `vspltw` (0x826548B0..0x826548BC). The name is not recovered.

    // Position elements: rwmath's three-lane IsSimilar (vsubfp, the 0x80000000 mask through `vandc128`,
    // `vrlimi128` rotating the x magnitude into the w slot, `vcmpgtfp.`: 0x826548C4..0x826548E4), so the
    // vector's unused fourth lane can never make two positions look different. Differing is its negation.
    template <>
    struct DefaultAreDifferentFunctor<Vector3>
    {
        static bool AreDifferent(const Vector3& lrA, const Vector3& lrB)
        {
            static f32 sfTolerance = 0.0001f;   // 0x82F2A590
            return !rw::math::vpu::IsSimilar(lrA, lrB, rw::math::vpu::VecFloat(sfTolerance));
        }
    };

    // Orientation elements: the same tolerance over all FOUR lanes (rwmath's IsSimilar(Quaternion), the
    // sequence without the rotate: 0x82654EA4..0x82654EEC), because w is the quaternion's scalar part and
    // carries real information.
    template <>
    struct DefaultAreDifferentFunctor<rw::math::vpu::Quaternion>
    {
        static bool AreDifferent(const rw::math::vpu::Quaternion& lrA,
                                 const rw::math::vpu::Quaternion& lrB)
        {
            static f32 sfTolerance = 0.0001f;   // 0x82F2A594
            return !rw::math::vpu::IsSimilar(lrA, lrB, rw::math::vpu::VecFloat(sfTolerance));
        }
    };

    // Loaded-zone elements need no specialisation: the generic DefaultAreDifferentFunctor negates the record's own
    // operator== (the zone id word, then both 600-bit runs; the alignment word between them is not compared).

    // A bound-checked frame whose touched flag bytes are named and whose unmodelled
    // regions are explicit padding so the named bytes land at their X360 offsets.
    struct PropSerialiserFrame
    {
        // ---- the nine sub-arrays, in declaration order == console order ------------------
        // Every muLength listed below is one of the nine bytes CheckPreviousFrameCleared
        // @0x822CD650 zeroes ("reset the frame's record arrays"); no separate flag byte exists.

        // @0x0000  the zones this replay has loaded.        muLength @0x05E8
        BrnReplayArray<PropLoadedZoneRecord, KU_MAX_LOADED_ZONES> maLoadedZones;

        // @0x05F0  the cell ids recorded into this frame.   muLength @0x0600
        // The element is the console's PACKED cell WORD, not a PropCellId struct: the producer
        // (PropCellManager::RecordPropPositions) builds `(cellId.GetX() << 16) | cellId.GetZ()`
        // with insrwi and IsCellActive compares it with a 32-bit `cmplw`. Keeping it a u32 that
        // both ends compute ARITHMETICALLY is what makes the record endian-independent -- a
        // by-value PropCellId {u16 muX; u16 muZ} would only reproduce the console word on a
        // big-endian host (gotcha 1).
        BrnReplayArray<u32, KU_MAX_RECORDED_CELLS> maRecordedCells;

        // @0x0610  one recorded prop position per prop.     muLength @0x15F0  [NAME ATTESTED]
        BrnReplayArray<Vector3, KU_MAX_RECORDED_PROPS> maPropPositions;
        // @0x1600  its unit-quaternion orientation.         muLength @0x25E0  [NAME ATTESTED]
        BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PROPS> maPropOrientations;
        // @0x25F0  the prop's type id.                      muLength @0x27EC  [NAME ATTESTED]
        BrnReplayArray<u16, KU_MAX_RECORDED_PROPS> maTypes;

        // @0x27F0  one recorded part position per part.     muLength @0x2FF0
        BrnReplayArray<Vector3, KU_MAX_RECORDED_PARTS> maPartPositions;
        // @0x3000  its unit-quaternion orientation.         muLength @0x3800
        BrnReplayArray<rw::math::vpu::Quaternion, KU_MAX_RECORDED_PARTS> maPartOrientations;
        // @0x3810  the part's owning prop type id (WritePart r5 == PropPartEntityInstance
        //          muTypeId, `lhz 0x40`).                   muLength @0x3910
        BrnReplayArray<u16, KU_MAX_RECORDED_PARTS> maPartTypes;
        // @0x3912  the part index within that type (WritePart r6 == muPartId, `lhz 0x42`).
        //                                                   muLength @0x3A12
        BrnReplayArray<u16, KU_MAX_RECORDED_PARTS> maPartIds;
        // (the frame ends at 0x3A13; alignof == 16 rounds sizeof to the console's 0x3A20)

        // --- methods owned by the PropSerialiserFrame TU (declared for the gate;
        //     bodies live in their own [todo] translation units). Signatures taken
        //     from the X360 call sites in PropEntitySerialiser. ---

        // operator= : copy one whole frame onto this one (PropSerialiserFrame::operator_).
        PropSerialiserFrame& operator=(const PropSerialiserFrame& lrSource);

        // Record this frame into the serialiser stream (delta path / key-frame path).
        void Read(BaseSerialiser* lpSerialiser);
        void KeyFrameRead(BaseSerialiser* lpSerialiser);
        void Write(BaseSerialiser* lpSerialiser, PropSerialiserFrame* lpStaticLayout);
        void KeyFrameWrite(BaseSerialiser* lpSerialiser, PropSerialiserFrame* lpStaticLayout);

        // Zone / scene-membership bookkeeping.
        // AllocateLoadedZoneRecord (X360 sub_822AA150): returns the next free
        // loaded-zone record slot for the caller to populate. Body lives in the
        // frame TU; declared here for the gate. (It is the array's own
        // "append-uninitialised" accessor, BrnReplayArray.h:103 -- guard `muLength < 9`,
        // return &maLoadedZones.maElements[muLength], post-increment muLength.)
        PropLoadedZoneRecord* AllocateLoadedZoneRecord();
        // Swap-remove the zone's record (X360 @0x822BBB10). Body: the .cpp.
        void RemoveLoadedZone(s32 liZoneId);
        // Set/clear this prop's bit in the zone's added-to-scene run (X360 @0x822BBC28).
        // The third argument is the console's `char` boolean, widened to the s32 the
        // committed PropEntitySerialiser forwarder already passes. Body: the .cpp.
        void SetPropAddedToScene(s32 liZoneId, u32 luPropIndex, s32 liAddedToScene);
        // The frame half of PropEntitySerialiser::SetPropsPreviouslyHit; no build gives its name.
        void SetPropsPreviouslyHit(s32 liZoneId, const CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsPreviouslyHit);

        // ADDITIVE GROW (PropZoneManager::LoadProp group, X360 @0x822CD920 -- 66 insns).
        // "Was this prop already hit at the point the replay was recorded?" Looks up the
        // zone's PropLoadedZoneRecord (GetZone(liZoneId); returns false when the zone is
        // not in the replay's loaded set), asserts luPropIndex < 600
        // (KU_PROPS_PER_ZONE), then tests bit luPropIndex of the record's previously-hit
        // run (maPropsPreviouslyHit, PropLoadedZoneRecord +0x58). LoadProp calls this
        // INSTEAD of PropZoneManager::HasPropBeenHit whenever the replay stage is active,
        // so a played-back zone respawns exactly the props it did during recording.
        // Body: BrnReplayPropSerialiserFrame.cpp.
        bool WasPropPreviouslyHit(s32 liZoneId, u32 luPropIndex);   // non-const: calls GetZone

        // X360 @0x822BBBB8 -- the zone's loaded record, or null when the zone is not in the
        // replay's loaded set. Linear search of maLoadedZones for miZoneId == liZoneId.
        // Body: BrnReplayPropSerialiserFrame.cpp.
        //
        // The console GetZone is ONE non-const function: it calls the array's non-const checked
        // accessor (0x822AA058; ARTIST has no const operator[] copy for any BrnReplayArray), and
        // SetPropAddedToScene @0x822BBC28 writes through its result.
        PropLoadedZoneRecord* GetZone(s32 liZoneId);

        // The recorded type of one prop. Header-inline: RenderReplayProp (ARTIST 0x822EF9B4..0x822EF9C0) first forms the frame's
        // own address (static layout + 0x3A20) and then maTypes from it (+0x25F0), as for any method of the frame. No build
        // carries the name (the PS3 build has no prop serialiser); this one follows GetPropTransform.
        u16 GetPropType(u8 lu8PropIndex) { return maTypes[ lu8PropIndex ]; }
        // The same for the parts: a part's owning prop type and its index in it (ReplayUpdatePartsInScene, ARTIST 0x822DBCE0 and 0x822DBE10).
        u16 GetPartType(u8 lu8PartIndex) { return maPartTypes[ lu8PartIndex ]; }
        u16 GetPartId(u8 lu8PartIndex)   { return maPartIds[ lu8PartIndex ]; }

        // ADDITIVE GROW (wave Q round 2). "Is this prop currently in the scene?" -- X360
        // @0x822CD818 (66 insns). Byte-for-byte WasPropPreviouslyHit with `addi r11,r11,1`
        // (+0x08, maPropsAddedToScene) instead of `addi r11,r11,0xB` (+0x58): look the zone
        // up, return false when it is not loaded, assert luPropIndex < 600 (the inlined
        // BitArray::IsBitSet guard, CgsBitArray.h:203) and test the bit.
        // Called by PropEntityModule::GenerateDispatchLists @0x822FB4F0.
        bool IsPropAddedToScene(s32 liZoneId, u32 luPropIndex);   // non-const: calls GetZone

        // ADDITIVE GROW. X360 @0x822BBDA0 (26 insns). Linear scan of maRecordedCells for the
        // packed cell word; the count byte is re-read every iteration on the console (it cannot
        // change inside the loop, so it is hoisted here). luPackedCellId is
        // `(cellId.GetX() << 16) | cellId.GetZ()` -- see maRecordedCells above.
        // Called by PropEntityModule::GenerateDispatchLists @0x822FB4F0.
        bool IsCellActive(u32 luPackedCellId);   // non-const: ARTIST calls the non-const accessor 0x822AA250

        // ADDITIVE GROW. X360 @0x822BB920 / @0x822BBA18 (62 insns each). Rebuild one recorded
        // prop / part transform: expand maProp{Part}Orientations[i] (a unit quaternion) into
        // the rotation rows, then drop maProp{Part}Positions[i] into the Pos row. The console
        // returns the Matrix44Affine BY VALUE -- r3 is the hidden sret pointer, r4 is `this`,
        // r5 the index, narrowed to the accessor's u8 on entry (`clrlwi r29, r5, 24`), and the epilogue does `mr r3, r31`.
        // Callers: PropEntityModule::RenderReplayProp @0x822EF968 (prop) and
        // ::GenerateDispatchLists @0x822FB4F0 (part).
        Matrix44Affine GetPropTransform(u32 luIndex);
        Matrix44Affine GetPartTransform(u32 luIndex);

        // ADDITIVE GROW. X360 @0x822BB528 (124 insns) / @0x822BB718 (129 insns). Append one
        // prop / one prop part to this frame's record arrays: position, orientation (extracted
        // from the transform's 3x3) and the id word(s).
        //
        // The transform parameter is a REFERENCE, not the instance: the console reads exactly
        // the four 16-byte rows at r4+0/+0x10/+0x20/+0x30 and nothing else. Its one caller,
        // PropCellManager::RecordPropPositions @0x822E1988, passes the PropEntityInstance* /
        // PropPartEntityInstance* directly because mWorldTransform is that class's FIRST member
        // (BrnPropEntityInstance.h) -- so pass `lpProp->mWorldTransform` at the call site.
        // [round-3: this line used to say `GetWorldTransform()`, disagreeing with the lander
        //  recipe in scratchpad/waveQ2/replays.owner.md section 7.2. `mWorldTransform` is the
        //  spelling that works for BOTH instance types: PropEntityInstance has the accessor
        //  (BrnPropEntityInstance.h:110-111), PropPartEntityInstance has only the public member
        //  (:200). One spelling, both call sites; the spec now says the same.]
        // [INFERENCE, stated because the asm cannot separate the two readings: taking the
        // transform keeps the replay layer free of a GameSource/World include and matches
        // Get{Prop,Part}Transform's own Matrix44Affine vocabulary.]
        // The ids are wider than the array elements: ARTIST narrows each into a stack u16 at its PushBack (0x822BB704).
        void WriteProp(const Matrix44Affine& lrTransform, u32 luTypeId);
        void WritePart(const Matrix44Affine& lrTransform, u32 luTypeId, u32 luPartId);

        // Never called; pins the frame offsets the console's absolute stores use.
        // Nineteen numbers, every one of them read from the X360 asm (see the banner).
        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maLoadedZones) == 0x0000),
                          "loaded-zone array at the frame base (operator[] @0x822AA058)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maLoadedZones.muLength) == 0x05E8),
                          "loaded-zone count byte at frame +0x5E8 (lbz 0x5E8 in all four bodies)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maRecordedCells) == 0x05F0),
                          "recorded-cell array at +0x5F0 (IsCellActive `addi r30,r28,0x5F0`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maRecordedCells.muLength) == 0x0600),
                          "recorded-cell count at +0x600 (IsCellActive `lbz r11,0x600`)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPropPositions) == 0x0610),
                          "prop positions at +0x610 (WriteProp `addi r3,r30,0x610`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPropPositions.muLength) == 0x15F0),
                          "prop-position count at +0x15F0 (0x610 + 254*16)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPropOrientations) == 0x1600),
                          "prop orientations at +0x1600 (WriteProp `addi r3,r30,0x1600`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPropOrientations.muLength) == 0x25E0),
                          "prop-orientation count at +0x25E0 (0x1600 + 254*16)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maTypes) == 0x25F0),
                          "prop type ids at +0x25F0 (WriteProp `addi r3,r30,0x25F0`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maTypes.muLength) == 0x27EC),
                          "prop type-id count at +0x27EC (0x25F0 + 254*2)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartPositions) == 0x27F0),
                          "part positions at +0x27F0 (WritePart `addi r3,r31,0x27F0`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartPositions.muLength) == 0x2FF0),
                          "part-position count at +0x2FF0 (0x27F0 + 128*16)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartOrientations) == 0x3000),
                          "part orientations at +0x3000 (WritePart `addi r3,r31,0x3000`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartOrientations.muLength) == 0x3800),
                          "part-orientation count at +0x3800 (0x3000 + 128*16)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartTypes) == 0x3810),
                          "part type ids at +0x3810 (WritePart `addi r3,r31,0x3810`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartTypes.muLength) == 0x3910),
                          "part type-id count at +0x3910 (0x3810 + 128*2)");

            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartIds) == 0x3912),
                          "part ids at +0x3912 (WritePart `addi r3,r31,0x3912`)");
            CGS_STATIC_ASSERT((offsetof(PropSerialiserFrame, maPartIds.muLength) == 0x3A12),
                          "part-id count at +0x3A12 (0x3912 + 128*2)");

            CGS_STATIC_ASSERT((sizeof(PropSerialiserFrame) == KU_PROP_FRAME_SIZE),
                          "one frame is 0x3A20 (static layout 0x7480 holds two)");
        }
    };

    // The bodies ARTIST lays out in BrnEntityModuleUnity's range (0x822AA150..0x822CDA28), among the callers in the prop module:
    // header members of the original (their asserts name BrnReplayPropEntitySerialiser.h, lines 952 and 1026, and their bit-array
    // asserts take that unit's nested CgsBitArray.h path, which no function of the replay unit's own range loads).
    inline PropLoadedZoneRecord* PropSerialiserFrame::GetZone(s32 liZoneId)
    {
        // ARTIST 0x822BBBDC..0x822BBC18: an int index narrowed to the u8 accessor argument, the
        // count byte re-read each pass, and the checked accessor called again for the hit.
        for (s32 liIndex = 0; liIndex < maLoadedZones.muLength; ++liIndex)
        {
            if (maLoadedZones[liIndex].miZoneId == liZoneId)
            {
                return &maLoadedZones[liIndex];
            }
        }

        // Zone is not in the replay's loaded set.
        return 0;
    }

    // ---- AllocateLoadedZoneRecord @0x822AA150 (sub_822AA150, 63 insns) --------------------
    // [round-3: the count was 41 in both places above; RECOUNTED from the per-address JSON
    //  `assembly` -- 63 address lines, extent 0x822AA150..0x822AA248 inclusive.]
    // The loaded-zone array's "append uninitialised" accessor (BrnReplayArray.h:103), reached
    // through the frame because the array base IS the frame base:
    //     lbz    r11, 0x5E8(this) ; cmplwi r11, 9 ; blt ok
    //     <assert "Length: " << muLength << " is over max length: " << 9>
    //   ok:
    //     lbz r11,0x5E8 ; mulli r10,r11,0xA8 ; addi r11,r11,1 ; add r3,r10,this
    //     stb r11,0x5E8 ; return r3
    // The capacity assert is a NON-GATING tripwire, exactly like every other assert in this
    // family -- the console falls through and hands out the out-of-range slot anyway. Kept
    // faithful; do not "fix" it into a null return.
    inline PropLoadedZoneRecord* PropSerialiserFrame::AllocateLoadedZoneRecord()
    {
        // ARTIST 0x822AA16C..0x822AA22C: streamed "Length: " << muLength << " is over max length: " << 9 << "\n"
        // (strings 0x82017E18 / 0x82017E00 / 0x82001CC4), file 0x82017DC4 (BrnReplayArray.h), line 0x67.
        CGS_ASSERT_STREAM_AT(maLoadedZones.muLength < KU_MAX_LOADED_ZONES,
                             "Length: " << maLoadedZones.muLength << " is over max length: " << KU_MAX_LOADED_ZONES << "\n",
                             "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 103);

        PropLoadedZoneRecord* lpRecord = &maLoadedZones.maElements[maLoadedZones.muLength];
        ++maLoadedZones.muLength;
        return lpRecord;
    }

    // ---- RemoveLoadedZone @0x822BBB10 (42 insns) -----------------------------------------
    // GetZone's search open-coded, then a SWAP-REMOVE: decrement the count and block-copy the
    // (new) last record over the removed slot.
    //     beq/loop identical to GetZone
    //   hit:
    //     lbz r10,0x5E8 ; mulli r11,index,0xA8 ; addi r10,r10,0xFF (== -1) ; clrlwi (u8)
    //     stb newLength,0x5E8 ; memcpy(this + 0xA8*index, this + 0xA8*newLength, 0xA8)
    //   miss (or empty):
    //     assert "Zone not loaded" (BrnReplayPropEntitySerialiser.h:952) and do nothing.
    // When the hit IS the last slot the console memcpy's the record onto itself; expressed
    // here as a struct assignment, which is well-defined for that case (and is the same
    // 168-byte copy).
    inline void PropSerialiserFrame::RemoveLoadedZone(s32 liZoneId)
    {
        // Same search as GetZone (ARTIST 0x822BBB34..58: int index, count re-read per pass).
        for (s32 liIndex = 0; liIndex < maLoadedZones.muLength; ++liIndex)
        {
            if (maLoadedZones[liIndex].miZoneId == liZoneId)
            {
                --maLoadedZones.muLength;
                maLoadedZones.maElements[liIndex] =
                    maLoadedZones.maElements[maLoadedZones.muLength];
                return;
            }
        }

        CGS_FAIL_AT("Zone not loaded", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 952);
    }

    // ---- SetPropAddedToScene @0x822BBC28 (94 insns) --------------------------------------
    //     bl GetZone ; cmplwi r31,0 ; bne ok
    //     <assert "lpZone != NULL" (BrnReplayPropEntitySerialiser.h:1026)>   -- NON-GATING:
    //     the console falls through and dereferences anyway, so this reconstruction does too.
    //   ok:
    //     addi r27, r31, 8                 ; &maPropsAddedToScene (the FIRST bit run)
    //     if (liAddedToScene != 0)   -- the console tests only the low byte (clrlwi r11,r30,24)
    //         <assert index < 600: "Index: " << i << ", Number of bits: " << 600,
    //          CgsBitArray.h:222 == the inlined BitArray::SetBit guard>
    //         ldx/or/stdx  -> SetBit
    //     else
    //         <assert index < 600: "luIndex < NUMBITS", CgsBitArray.h:241 == UnSetBit's guard>
    //         ldx/andc/stdx -> UnSetBit
    // Both asserts belong to the inlined container, which is why their file is CgsBitArray.h;
    // the bit math itself is BitArray<600>'s, so it is called, not transcribed.
    inline void PropSerialiserFrame::SetPropAddedToScene(s32 liZoneId, u32 luPropIndex, s32 liAddedToScene)
    {
        PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        CGS_ASSERT_AT(lpZone != 0, "lpZone != NULL", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 1026);

        // ARTIST takes the bit array's address once, before the branch (0x822BBC70 addi r27,r31,8),
        // and both arms work through it.
        CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsAddedToScene = lpZone->maPropsAddedToScene;
        if (static_cast<u8>(liAddedToScene) != 0)
        {
            lrPropsAddedToScene.SetBit(luPropIndex);
        }
        else
        {
            lrPropsAddedToScene.UnSetBit(luPropIndex);
        }
    }

    // ARTIST inlines it in PropEntityModule::PostPhysicsUpdate (0x82303434..0x82303488); its assert names the
    // serialiser header's line 1050, right after SetPropAddedToScene's 1026.
    inline void PropSerialiserFrame::SetPropsPreviouslyHit(s32 liZoneId,
        const CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsPreviouslyHit)
    {
        PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        CGS_ASSERT_AT(lpZone != 0, "lpZone != NULL", CGS_ARTIST_BRNREPLAYPROPENTITYSERIALISER_H, 1050);
        lpZone->maPropsPreviouslyHit = lrPropsPreviouslyHit;
    }

    // ---- IsPropAddedToScene @0x822CD818 --------------------------------------------------------
    // The sibling of WasPropPreviouslyHit @0x822CD920 (see BrnReplayPropSerialiserFrame.cpp),
    // identical instruction for instruction except the bit-run offset:
    //     bl GetZone ; cmplwi r27, 0 ; beq -> return 0
    //     cmplwi r28, 0x258 ; blt ok                   ; assert index < 600, streamed as
    //                                                  ;   "invalid index : " << i << " < " << 600
    //                                                  ;   (CgsBitArray.h:203, the inlined
    //                                                  ;    BitArray::IsBitSet guard)
    //   ok:
    //     srwi r11, r28, 6 ; addi r11, r11, 1 ; slwi r11, r11, 3 ; ldx ; sld ; and
    // `addi r11, r11, 1` == +8 bytes == maPropsAddedToScene, where WasPropPreviouslyHit has
    // `addi r11, r11, 0xB` == +0x58 == maPropsPreviouslyHit. Nothing else differs.
    // No console offset is transcribed: the field/bit split lives inside BitArray<600>::IsBitSet
    // and the record is indexed by member name.
    inline bool PropSerialiserFrame::IsPropAddedToScene(s32 liZoneId, u32 luPropIndex)
    {
        const PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        if (lpZone == 0)
        {
            return false;
        }


        return lpZone->maPropsAddedToScene.IsBitSet(luPropIndex);
    }

    inline bool PropSerialiserFrame::WasPropPreviouslyHit(s32 liZoneId, u32 luPropIndex)
    {
        const PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        if (lpZone == 0)
        {
            return false;
        }


        return lpZone->maPropsPreviouslyHit.IsBitSet(luPropIndex);
    }

    // ---- WriteProp @0x822BB528 -----------------------------------------------------------------
    // asm, register-exact: r3 = this (r30), r4 = the transform (r31), r5 = the type id (r29).
    //     addi r3, r30, 0x610 ; addi r4, r31, 0x30 ; bl <PushBack>   ; maPropPositions += Pos()
    //     <the 41-instruction matrix->quaternion block, result staged in var_30>
    //     addi r3, r30, 0x1600 ; addi r4, sp+var_30 ; bl <PushBack>  ; maPropOrientations += quat
    //     sth r29, var_40 ; addi r3, r30, 0x25F0 ; addi r4, sp+var_40 ; bl <PushBack> ; maTypes
    // The three PushBacks carry the console's own capacity tripwire ("muLength < MaxLength",
    // BrnReplayArray.h:98) -- non-gating there and non-gating here.
    inline void PropSerialiserFrame::WriteProp(const Matrix44Affine& lrTransform, u32 luTypeId)
    {
        maPropPositions.PushBack(lrTransform.Pos());

        maPropOrientations.PushBack(rw::math::vpu::QuaternionFromMatrix44Affine(lrTransform));

        maTypes.PushBack(static_cast<u16>(luTypeId));
    }

    // ---- WritePart @0x822BB718 -----------------------------------------------------------------
    // Same shape with the part arrays and one extra id: r3 this (r31), r4 transform (r30),
    // r5 type id (r29), r6 part id (r28). Bases 0x27F0 / 0x3000 / 0x3810 / 0x3912, and the last
    // two PushBacks are literally the same instantiation (sub_822AAB98), which is how the two
    // u16 part arrays are known to share T and N.
    inline void PropSerialiserFrame::WritePart(const Matrix44Affine& lrTransform,
                                               u32                   luTypeId,
                                               u32                   luPartId)
    {
        maPartPositions.PushBack(lrTransform.Pos());

        maPartOrientations.PushBack(rw::math::vpu::QuaternionFromMatrix44Affine(lrTransform));

        maPartTypes.PushBack(static_cast<u16>(luTypeId));
        maPartIds.PushBack(static_cast<u16>(luPartId));
    }

    // ARTIST 822BB920: the affine builder stores all three basis rows, then
    // the checked position accessor supplies the fourth row.
    inline Matrix44Affine PropSerialiserFrame::GetPropTransform(u32 luIndex)
    {
        // ARTIST 0x822BB9E4..0x822BB9EC: the finished matrix is copied once more into the result (its copy constructor), so it is constructed from it.
        Matrix44Affine lTransform = Matrix44Affine(Matrix44AffineFromQuaternion(maPropOrientations[static_cast<u8>(luIndex)]));
        lTransform.Pos() = maPropPositions[static_cast<u8>(luIndex)];
        return lTransform;
    }

    // ARTIST 822BBA18: same expansion with the part arrays.
    inline Matrix44Affine PropSerialiserFrame::GetPartTransform(u32 luIndex)
    {
        // ARTIST 0x822BBADC..0x822BBAE4: the finished matrix is copied once more into the result (its copy constructor), so it is constructed from it.
        Matrix44Affine lTransform = Matrix44Affine(Matrix44AffineFromQuaternion(maPartOrientations[static_cast<u8>(luIndex)]));
        lTransform.Pos() = maPartPositions[static_cast<u8>(luIndex)];
        return lTransform;
    }

    // ---- IsCellActive @0x822BBDA0 --------------------------------------------------------------
    // asm: r3 = this (r28), r4 = the packed cell word (r29).
    //     lbz r11, 0x600(r28) ; beq -> return 0        ; empty array
    //   loop:
    //     clrlwi r4, index, 24 ; bl <operator[]>       ; maRecordedCells[index]
    //     lwz r11, 0(r3) ; cmplw r11, r29 ; beq -> return 1
    //     lbz r11, 0x600(r28) ; addi index,1 ; cmpw ; blt loop
    //     -> return 0
    // The count is re-read every iteration on the console; it cannot change inside the loop, so
    // it is hoisted into the loop condition here (same treatment as the sibling GetZone).
    inline bool PropSerialiserFrame::IsCellActive(u32 luPackedCellId)
    {
        for (s32 liIndex = 0; liIndex < maRecordedCells.muLength; ++liIndex)
        {
            if (maRecordedCells[liIndex] == luPackedCellId)
            {
                return true;
            }
        }

        return false;
    }

    // The static-layout buffer GetStaticLayout returns: a "previous" frame followed by
    // the "live" frame. Sized to the 0x7480 Construct argument; both frames are named.
    struct PropSerialiserStaticLayout
    {
        PropSerialiserFrame mPreviousFrame; // @0x0000  destination of operator_ copies
        PropSerialiserFrame mLiveFrame;     // @0x3A20  the frame the serialiser drives
        // @0x7440 .. @0x7480 : 64-byte undecoded tail (Construct sizes the buffer to 0x7480).
        u8                  maTail[0x7480 - 2 * KU_PROP_FRAME_SIZE];
    };
}
