#pragma once
#define CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE "..\\..\\..\\GameSource\\Director/Utils/BrnDirectorAllVehicleData.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                  // Matrix44Affine
#include "GameSource/BurnoutConstants.h"                     // EActiveRaceCarIndex
#include "GameShared/GameClasses/Containers/CgsArray.h"      // Array<T,N>
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<8>
#include "GameShared/GameClasses/Algorithms/CgsBubbleSort.h" // CgsAlgorithms::BubbleSort
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (the inline accessors' tripwires)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Director/Camera/SharedIO/BrnPlayerInfo.h" // BrnDirector::Camera::VehicleInfo (mpRaceCars' real pointee)
#include "GameSource/Director/Camera/Utils/CameraUtils.h"      // Camera::Utils::CreateLookAt (the heading-space frame)
#include "rw/math/vpu/vector3_operation.h"                     // Cross / Normalize (the impact-space basis)
#include "rw/math/fpu/constants.h"                          // rw::math::fpu::MAX_FLOAT (ARTIST loads 0x8200173C)
#include "rw/math/vpu/matrix44affine_operation.h"              // SLerp / IsValid (the heading blend + the NaN cascade)

#include <cfloat>   // FLT_MAX -- the no-opposing-car sentinel (XEX rodata flt_8200173C,
                    // read as 0x7F7FFFFF == 3.4028235e+38 == FLT_MAX)

// BrnDirector::AllVehicleData - the director's per-frame view of every live
// vehicle (player spaces, the race-car table, traffic, and the sorted
// nearest-cars-to-player list). Class shape / member names / method set verbatim
// from the DecFIGS DWARF (BrnDirectorAllVehicleData.h:45/:108/:121-:139); gated
// on the X360 ledger. This TU bodies the two nearest-car distance queries; the
// rest of the surface is declared-only (their own ledger functions).
//
// RECONCILED (2026-07) with the earlier minimal slice this header replaced: the
// slice's NearestCarInfo field names (miVehicleIndex/mfDistanceSquared/
// muTeamValue, roles read off the Update @0x8221D938 caller) are superseded by
// the DWARF names below (same 12-byte element, pinned by the static_asserts);
// its NearestCarInfoArray typedef and the Append-instantiation anchor
// (@0x821FBA48, the BrnDirectorAllVehicleData.cpp FILE TU) are KEPT; its
// GetNearestRaceCarIndexToPlayer (@0x82233380) / GetRaceCar (@0x82205DE8)
// decls fold into the DWARF-typed ones below (the RaceIntro consumer reads the
// race car's +0x220 position lane through the returned record).
namespace BrnTraffic { namespace BrnTrafficIO { struct TrafficDirectorEntity; } }

namespace BrnDirector
{
    // ⛔ RETIRED (2026-08-01) -- A NAMESPACE FORK, not a missing type. This header used to
    // forward-declare `BrnDirector::VehicleInfo`, but no such type exists: the real one is
    // BrnDirector::Camera::VehicleInfo (Camera/SharedIO/BrnPlayerInfo.h, included above).
    // The declared pointee was therefore an incomplete type that could never be completed, so
    // indexing mpRaceCars was a hard C2036 and GetPlayer/GetRaceCar could not be bodied at all.
    // Same fork BrnArbStateCarSelect.cpp documents for ArbStateSharedInfo::mpPlayerCar; fixed
    // once here for the whole surface rather than per call site with a reinterpret_cast.
    // (Spelled out as Camera::VehicleInfo everywhere below rather than typedef'd back into
    // BrnDirector -- a namespace-scope typedef of that name would clash with the surviving
    // `struct VehicleInfo;` forward declarations in the sibling director headers.)

    struct AllVehicleData
    {
        // DWARF :108 -- one sorted nearest-car row. X360-DIVERGENCE NOTE: the PS3
        // DWARF lists only {meRaceCarIndex, mfDistance}, but the X360 element
        // stride is 12 (the Array<...,8> count word sits at +0x60 == 8*12) and
        // SqDistanceOfNearestOpposingTeamMember compares a third word @+8 against
        // the caller-supplied team -- the X360 record carries the row car team id.
        struct NearestCarInfo
        {
            EActiveRaceCarIndex meRaceCarIndex;   // :116  +0x0
            f32                 mfDistance;       // :117  +0x4 (squared distance)
            s32                 miTeam;           // X360 +0x8 (FLAG: name inferred; absent from the PS3 DWARF)

            // :111 -- the sort order BubbleSort uses. BODIED INLINE 2026-08-01: the sort
            // (CgsAlgorithms::BubbleSort<T,N> @0x82213F80) compares element +0x04, i.e.
            // mfDistance, and produces the ASCENDING nearest-first order both distance
            // queries above rely on. It has no standalone X360 symbol -- the console inlines
            // the compare straight into the sort's inner loop -- so a one-line member
            // comparison IS the console shape.
            bool operator>(const NearestCarInfo& lrOther) const
            {
                return mfDistance > lrOther.mfDistance;
            }
        };

        // The 8-slot nearest-car container (inline buffer 8*12 = 0x60 bytes, live
        // count word at +0x60 -- the Append @0x821FBA48 instantiation's element
        // math). Kept from the earlier slice for the .cpp's instantiation anchor.
        typedef CgsContainers::Array<NearestCarInfo, 8u> NearestCarInfoArray;

        // ---- DWARF :54-:103 -- declared-only (their own ledger functions) ----
        // ⭐ Construct @0x8221D760 -- BODIED INLINE 2026-08-01 (junkyard-fire wave), in the
        // header because BrnDirectorAllVehicleData.cpp IS NOT ON THE BUILD LIST (see that
        // file's own banner) and every consumer of this class is a header consumer.
        // The console body builds three 64-byte matrix images on the stack out of two rodata
        // floats -- flt_82001C98 on the diagonal, flt_82001CC0 elsewhere -- and stvx128's them
        // into +0x00 / +0x40 / +0x80, i.e. the three player spaces are seeded to IDENTITY;
        // then it clears the pointer, index, bitset, array and flag fields (`stw r11(0), 0xD0`
        // and the rest of the zero stores).
        void Construct()
        {
            // The members in the order of the PS3 line table (:38..), the matrices last.
            mpTrafficVehicleArray            = 0;
            mpRaceCars                       = 0;
            mePlayerRaceCarIndex             = static_cast<EActiveRaceCarIndex>(0);
            maNearestRaceCarsToPlayer.Clear();
            mUsedRaceCars.UnSetAll();
            mbShouldUpdateNearestRaceCars    = true;
            mbSorteddNearestRaceCarsToPlayer = false;

            mPlayerImpactSpace.SetIdentity();
            mPlayerHeadingSpace.SetIdentity();
            mPlayerLooseHeadingSpace.SetIdentity();
        }

        // @0x8221D938 (DWARF .cpp:59). Its asserts name the .cpp, so its body stands there.
        void Update(CgsContainers::BitArray<8u> lUsedRaceCars,
                    const Camera::VehicleInfo*  lpRaceCars,
                    EActiveRaceCarIndex         lePlayerRaceCarIndex,
                    const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>* lpTrafficVehicleArray,
                    const u32*                  lpaVehicleTeams);

        // ⭐ GetPlayer @0x82205C58 / GetRaceCar @0x82205DE8 -- BODIED INLINE HERE, which is
        // where the CONSOLE had them: every assert in both cites this header
        // (BrnDirectorAllVehicleData.h :157/:158/:159 and :170/:171/:172), and a function whose
        // asserts cite a header was defined in that header. Each is three asserts then one
        // indexed read at the VehicleInfo stride (`mulli rN, rIdx, 0x4F0` + the mpRaceCars
        // base). ⚠️ The two index guards are deliberately DIFFERENT comparisons: the explicit
        // range assert is a SIGNED `cmpwi`, while the third is IsBitSet's OWN inlined
        // CgsBitArray.h:203 tripwire, an UNSIGNED `cmplwi`.
        const Camera::VehicleInfo& GetPlayer() const                             // :57
        {
            CGS_ASSERT_AT(mpRaceCars != 0, "mpRaceCars != NULL", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 157);
            CGS_ASSERT_AT(static_cast<s32>(mePlayerRaceCarIndex) < 8, "mePlayerRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 158);
            CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(mePlayerRaceCarIndex)),
                       "mUsedRaceCars.IsBitSet(mePlayerRaceCarIndex)", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 159);                           // h:159
            return mpRaceCars[static_cast<s32>(mePlayerRaceCarIndex)];
        }
        const Camera::VehicleInfo& GetRaceCar(EActiveRaceCarIndex leIndex) const  // :61
        {
            CGS_ASSERT_AT(mpRaceCars != 0, "mpRaceCars != NULL", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 170);
            CGS_ASSERT_AT(static_cast<s32>(leIndex) < 8, "leRaceCarIndex < BrnPhysics::Vehicle::ku8MaxNumRaceCars", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 171);
            CGS_ASSERT_AT(mUsedRaceCars.IsBitSet(static_cast<u32>(leIndex)),
                       "mUsedRaceCars.IsBitSet(leRaceCarIndex)", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 172);                                 // h:172
            return mpRaceCars[static_cast<s32>(leIndex)];
        }

        // PS3 h:205, header-inline (ARTIST 0x8226E3A4 / 0x8226E3B0).
        const Camera::VehicleInfo& GetNearestRaceCarToPlayer(u32 luRank) const    // :75
        {
            return GetRaceCar(GetNearestRaceCarIndexToPlayer(luRank));
        }

        // ⭐ @0x82233380 -- BODIED INLINE HERE for the same reason: its own assert cites
        // BrnDirectorAllVehicleData.h:186. (It was previously bodied out-of-line in the
        // .cpp, which is NOT mounted, so every consumer saw it as an unresolved external.)
        // ⚠️ The clamp happens BEFORE the sort and the range compare is UNSIGNED (`cmplw`), so
        // a rank at or past the live count collapses onto the LAST row rather than wrapping.
        // The extra "Array used before Construct/Clear was called" (CgsArray.h:336) asserts in
        // the asm are GetLength()'s own inlined tripwire, one per call -- not separate logic.
        EActiveRaceCarIndex GetNearestRaceCarIndexToPlayer(u32 luRank) const      // :82
        {
            CGS_ASSERT_AT(maNearestRaceCarsToPlayer.GetLength() > 0,
                       "maNearestRaceCarsToPlayer.GetLength() > 0", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 186);                              // h:186

            if (luRank >= maNearestRaceCarsToPlayer.GetLength())
            {
                luRank = maNearestRaceCarsToPlayer.GetLength() - 1u;
            }

            // DWARF lists two operator[] calls below, and ARTIST sets up the array pointer on each path (0x82233458, 0x8223346C).
            if (!mbSorteddNearestRaceCarsToPlayer)
            {
                CgsAlgorithms::BubbleSort(maNearestRaceCarsToPlayer);
                mbSorteddNearestRaceCarsToPlayer = true;
                return maNearestRaceCarsToPlayer.GetItem(luRank).meRaceCarIndex;
            }

            return maNearestRaceCarsToPlayer.GetItem(luRank).meRaceCarIndex;
        }
        // ⭐ BODIED INLINE 2026-08-01 (ICE-anim transform wave). None of the three has a
        // standalone X360 export -- the console inlines all three, and the ONE consumer that
        // proves what they hand back is MainDirector::UpdateCameraBehavioursPostScene
        // @0x8224FD30, which stages the ICE camera-space handler's impact / heading /
        // loose-heading matrices with four `lvx128/stvx128` pairs read straight off
        // `mAllVehicleData + 0x00`, `+ 0x40` and `+ 0x80` (0x8224FFC8..0x82250000). Those are
        // exactly the three members below, in this order, so each getter is the one-line
        // by-value member return the DWARF return type already declares. Nothing is fabricated.
        Matrix44Affine GetPlayerImpactSpace() const       { return mPlayerImpactSpace; }       // :85
        Matrix44Affine GetPlayerHeadingSpace() const      { return mPlayerHeadingSpace; }      // :88
        Matrix44Affine GetPlayerLooseHeadingSpace() const { return mPlayerLooseHeadingSpace; } // :91
        // :94 -- the traffic records Update stored. No standalone X360 export: its two readers,
        // VehicleCollisionPredictor::Update @0x822230D8 and FrustrumCollisionResolver::
        // ResolveVehicleCollisions @0x82223890, each load `lwz 0xD0` off the AllVehicleData
        // pointer themselves (0x822230FC / 0x822238C0) and assert it non-null.
        const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>* GetTraffic() const  // :94
        {
            CGS_ASSERT_AT(mpTrafficVehicleArray != 0, "mpTrafficVehicleArray != NULL", CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE, 96);
            return mpTrafficVehicleArray;
        }
        // [PC diag accessor, NOT in the DWARF] the nearest-car rows as Update built them (car,
        // squared distance, team) -- read only by MainDirector's BRN_DIRECTOR_TRAFFIC_DIAG witness.
        const NearestCarInfoArray& GetNearestRaceCarRowsForDiag() const
        {
            return maNearestRaceCarsToPlayer;
        }
        // BODIED INLINE 2026-08-01, same one-line member read as the two accessors below it
        // (no standalone X360 export; the console inlines every reach of mpRaceCars).
        const Camera::VehicleInfo* GetRaceCars() const { return mpRaceCars; }     // :97
        // BODIED INLINE (2026-07-30). Neither of these two has a standalone X360 export --
        // the console inlines both at every call site (e.g. VehicleRef::IsValid @0x822336A8
        // reads *(world+196) and the 64-bit used-race-car word at world+200 directly, which is
        // exactly mePlayerRaceCarIndex @+0xC4 and mUsedRaceCars @+0xC8 below). An inline
        // one-line member read IS the console shape; nothing is fabricated.
        const CgsContainers::BitArray<8u>& GetUsedRaceCarsBitArray() const        // :100
        {
            return mUsedRaceCars;
        }
        EActiveRaceCarIndex GetPlayerRCIndex() const                             // :103
        {
            return mePlayerRaceCarIndex;
        }

        // ====================================================================
        // ⭐ MOVED HERE FROM BrnDirectorAllVehicleData.cpp (2026-08-01), for the SAME reason
        // the five siblings above were moved: that .cpp is NOT on the build list, so both
        // bodies -- written, and (re)verified against the X360 asm this wave -- were
        // unreachable, and every consumer of them saw an unresolved external for finished
        // code. (Sixth instance of that pattern in this project.)
        //
        // ⚠️ HONEST PROVENANCE, because rule 12's usual test does NOT decide these two.
        // Neither function contains an assert that cites a source file of its own:
        // GetSqDistanceOfNearestCarToPlayer has no assert at all, and the single assert
        // inside SqDistanceOfNearestOpposingTeamMember is GetLength()'s own inlined
        // CgsArray.h:336 tripwire. The header home rests instead on the DecFIGS DWARF's
        // file split for this class: BrnDirectorAllVehicleData.cpp contains EXACTLY TWO
        // definitions there (Construct @cpp:36 and Update @cpp:59) -- every one of the
        // class's twelve accessors is header-defined. Both queries are accessors of that
        // same shape (lazily sort, then read one row), and neither appears anywhere in
        // the PS3 DWARF (they are X360-revision additions), so no DWARF line cites a
        // .cpp for them either. Inline here is behaviourally identical to out-of-line and
        // costs the link nothing; it needs no build-list change.
        // ====================================================================

        // @0x82233488 -- the squared distance of the nearest OTHER car (sorted row 1; row 0
        // is the player itself). VERIFIED store-for-store against the X360 asm this wave:
        //   lbz +0x138 -> if unsorted: BubbleSort(&maNearest.. @+0xD4), stb 1 @+0x138;
        //   then operator[](array, 1) and `lfs f1, 4(r3)` == the row's mfDistance.
        // CONST + mutable sort state: the committed consumers reach these through a
        // `const AllVehicleData*` (ArbStateSharedInfo +0x38), so the lazy first-use sort is
        // modelled with mutable members.
        f32 GetSqDistanceOfNearestCarToPlayer() const
        {
            if (!mbSorteddNearestRaceCarsToPlayer)
            {
                CgsAlgorithms::BubbleSort(maNearestRaceCarsToPlayer);
                mbSorteddNearestRaceCarsToPlayer = true;
            }
            return maNearestRaceCarsToPlayer.GetItem(1u).mfDistance;
        }

        // @0x822334E0 -- the squared distance of the nearest car on a different team, or
        // FLT_MAX when every listed car shares liMyTeam.
        //
        // ⚠️ CORRECTED THIS WAVE: the count was read with GetCount(), which is the RAW
        // count accessor and fires no tripwire. The asm re-reads the count word at array
        // +0x60 EVERY iteration and each read carries the "Array used before
        // Construct/Clear was called" assert at CgsArray.h line 336 (`li r5, 0x150`) --
        // that is GetLength()'s inlined tripwire, not GetCount()'s (which has none). The
        // file's own comment already claimed the tripwire re-fired per iteration while the
        // code did not do it. GetLength() also returns u32, matching the console's UNSIGNED
        // `cmplw` bound test, where the old `static_cast<u32>(GetCount())` was a cast.
        //
        // The rest is VERIFIED as it stood: the team word is read at element +0x08 and
        // compared SIGNED (`cmpw`) against the argument; a mismatch re-enters operator[] a
        // SECOND time to read mfDistance (the console really does index twice); the
        // fall-through loads flt_8200173C.
        f32 SqDistanceOfNearestOpposingTeamMember(s32 liMyTeam) const
        {
            if (!mbSorteddNearestRaceCarsToPlayer)
            {
                CgsAlgorithms::BubbleSort(maNearestRaceCarsToPlayer);
                mbSorteddNearestRaceCarsToPlayer = true;
            }

            u32 luRow = 1;
            while (luRow < maNearestRaceCarsToPlayer.GetLength())   // CgsArray.h:336 tripwire per pass
            {
                if (maNearestRaceCarsToPlayer.GetItem(luRow).miTeam != liMyTeam)
                {
                    return maNearestRaceCarsToPlayer.GetItem(luRow).mfDistance;
                }
                ++luRow;
            }
            return rw::math::fpu::MAX_FLOAT;   // flt_8200173C
        }

    private:
        // DWARF :121-:139 order (Matrix44Affine members keep the class 16-aligned).
        Matrix44Affine mPlayerImpactSpace;         // :121  X360 +0x00
        Matrix44Affine mPlayerHeadingSpace;        // :122  +0x40
        Matrix44Affine mPlayerLooseHeadingSpace;   // :123  +0x80
        const Camera::VehicleInfo* mpRaceCars;     // :125  +0xC0 (stride 0x4F0 == sizeof(VehicleInfo))
        EActiveRaceCarIndex mePlayerRaceCarIndex;  // :126  +0xC4
        CgsContainers::BitArray<8u> mUsedRaceCars; // :127  +0xC8
        const CgsContainers::Array<BrnTraffic::BrnTrafficIO::TrafficDirectorEntity, 32u>*
                       mpTrafficVehicleArray;      // :129  +0xD0
        // mutable: the two const distance queries lazily sort on first use (the
        // consumers hold a const pointer; see the query comment above).
        mutable NearestCarInfoArray
                       maNearestRaceCarsToPlayer;  // :133  +0xD4 (count word @+0x134)
        mutable bool   mbSorteddNearestRaceCarsToPlayer;   // :134  +0x138 (DWARF spelling)
        // DWARF :136 / :137, defined at BrnDirectorAllVehicleData.cpp:26 / :27: the two per-frame blend rates of
        // UpdatePlayerSpaces. Static, non-const VecFloats initialised at startup (ARTIST CRT 0x82C48538 -> 0x82FAA950,
        // 0x82C48560 -> 0x82FAA6D0); a literal read of either address returns 0.
        static VecFloat KVF_LOOSE_HEADING_SPACE_BLEND_AMOUNT;
        static VecFloat KVF_HEADING_SPACE_BLEND_AMOUNT;
        bool           mbShouldUpdateNearestRaceCars;      // :139
    };

    // Pin the X360 12-byte element (kept from the earlier slice; the Append
    // @0x821FBA48 asm copies exactly three 32-bit words at a 12-byte stride).
    CGS_STATIC_ASSERT((sizeof(AllVehicleData::NearestCarInfo) == 12), "NearestCarInfo is a 12-byte element");

    // ------------------------------------------------------------------------------------
    // ⭐ WHAT GetRaceCar HANDS BACK, PINNED. Added this wave because two consumer families
    // reach the returned record for the car's WORLD POSITION and had been parked waiting for
    // the return type to stop being an opaque `const void*`. It is not opaque and has not
    // been since the namespace fork above was fixed: the record IS
    // BrnDirector::Camera::VehicleInfo, its own committed home, and the position is reached
    // BY NAME as `GetRaceCar(leIndex).mRaceCarState.mTransform.wAxis`.
    //
    // The console leaves no room for doubt -- GetRaceCar's whole body, after its three
    // asserts, is one indexed add off the mpRaceCars base at +0xC0:
    //     lwz   r11, 0xC0(this)          ; mpRaceCars
    //     mulli rN,  rIndex, 0x4F0       ; the element stride
    //     add   r3,  rN, r11             ; &mpRaceCars[leIndex]
    // so the element stride IS sizeof(VehicleInfo) and the returned address IS the array
    // element -- there is no second record type and no director-side copy.
    //
    // The two offsets the position readers care about, in the record's own terms:
    //     +0x000  mRaceCarState                     (the physics publish, first member)
    //     +0x1F0  mRaceCarState.mTransform          (the car-to-world frame)
    //     +0x220  mRaceCarState.mTransform.wAxis    (the world POSITION lane)
    // These are the same offsets UpdatePlayerSpaces above already reads through this class
    // (the +0x44A crashing byte and the +0x1E8 ground-test valid byte land in the same
    // record), so the two agree by construction.
    //
    // Asserted rather than commented because the host record carries no pointers anywhere in
    // its embedded types, so the console strides survive the move to host widths unchanged --
    // and if a future edit ever breaks that, this fires at compile time instead of silently
    // handing every position reader the wrong lane.
    // ------------------------------------------------------------------------------------
    CGS_STATIC_ASSERT((sizeof(Camera::VehicleInfo) == 0x4F0),
                  "GetRaceCar indexes mpRaceCars at the VehicleInfo stride (mulli 0x4F0)");
    CGS_STATIC_ASSERT((offsetof(Camera::VehicleInfo, mRaceCarState) == 0x0),
                  "VehicleInfo leads with mRaceCarState");
    CGS_STATIC_ASSERT((offsetof(BrnPhysics::Vehicle::RaceCarState, mTransform) == 0x1F0),
                  "the returned race car's car-to-world frame sits at +0x1F0");
    CGS_STATIC_ASSERT((offsetof(Matrix44Affine, wAxis) == 0x30),
                  "the world position is the frame's wAxis lane (record +0x220)");
}

#undef CGS_ARTIST_BRNDIRECTORALLVEHICLEDATA_FILE
