#ifndef BRN_RACING_LINE_H
#define BRN_RACING_LINE_H

// BrnAI::RacingLine -- the per-driver racing-line working state embedded BY VALUE in
// BrnAI::AIDriver (guest @0xF20 .. @0x1B30, 0xC10 bytes). ClearSectionCache is called from
// AIDriver::Prepare / AIDriver::InitialiseRacingLine; the RacingLineGenerator fills the section
// cache; the AIDriver bodies read the trailing scalars (centre-line samples, traffic-impact
// proximity, spread distance, initialised flags).
//
// SHAPE: DecFIGS DWARF GameSource/World/AI/RacingLine/BrnRacingLine.h:149 (SectionData) and
// :246 (RacingLine), every member gated on the X360 asm:
//   * ClearSectionCache @0x8276E090 walks r11 = this+0xA8 with stride 0xB0 storing
//       stw 9999 @r11-0x08   -> maSectionCache[i].mHardNoGoMap.miSectionIndex (entry+0x90)
//       stb 0    @r11+0x00   -> maSectionCache[i].mHardNoGoMap.mbReady        (entry+0x98)
//       sth 999  @r11+0x10   -> maSectionCache[i].mCachedSectionIndex         (entry+0xA8)
//       stb 0    @r11+0x12   -> maSectionCache[i].mbTargetUpToDate            (entry+0xAA)
//     i.e. maSectionCache[0] sits at this+0x10 and each entry is 0xB0 bytes on the console; then
//     stw 0/-1/0 @0xBC0/0xBC4/0xBC8 -> miSectionToSpread / miBackwardsStep / miHNGLineStart.
//   * AIDriver::Update @0x8279AF0C..AF50 reads mbIsInitialised (this+0xBD0 == driver+0x1AF0) and
//     stores mbCentreLineHereKnown (this+0xBD1); passes &mCentreHere (+0xBE0) / &mCentreAhead
//     (+0xBF0) to RacingLineGenerator::GetCentreCentreLineHere.
//   * AIDriver::ProximitySpeed @0x82770800 reads mfImmediateDistanceToTrafficImpact (+0xB1C) and
//     mfImmmediateApproachSpeedOfTrafficAhead (+0xB20); GenerateRacingLine writes mCarPos (+0xB30),
//     mfDefaultPerpendicularOffset (+0xB10), mbDefiniteDestination (+0xB14), mfRoadPlacement
//     (+0xB24); InitialiseRacingLine writes mfSpreadDistance (+0xBCC) and miLastKnownSectionID
//     (+0xC00); Prepare writes mfCentreLineAhead (+0xC04) / mfCentreLineAheadRecip (+0xC08).
//
// HOST LAYOUT NOTE: SectionData carries two pointers (mpLineSection / mpTargetPortal), so its
// host size is NOT the console 0xB0 and this class is NOT offset-pinned on the host. AIDriver
// therefore keeps the guest span as an opaque pad and holds the usable RacingLine as a host-side
// member (see BrnAIDriver.h). Never carry the console offsets above onto the host.
//
// VISIBILITY: members are public so the AIDriver / RacingLineGenerator bodies reach them by
// name (the DWARF class keeps them private behind inlined accessors).

#include "types.hpp"
#include "BrnCommonTypes.h"                                  // Vector2 / Vector3 / Vector4
#include "GameSource/World/AI/RacingLine/BrnHardNoGoMap.h"   // HardNoGoMap (embedded per section)
#include "SharedClasses/AI/AISectionsResourceType.h"         // AISection (SetFastSectionCorners needs the layout)

namespace BrnAI
{
    struct AISection;   // SharedClasses/AI/AISectionsResourceType.h
    struct Portal;      // BrnAIPortal.h
    class  RacingLineGenerator;

    // DWARF BrnRacingLine.h:4 / :7
    const s32 KI_RACING_LINE_MAX_AVAILABLE_SECTIONS = 16;
    const s32 KI_RACING_LINE_MAX_NODES              = 10;

    // DWARF BrnRacingLine.h:10 / :13 -- the centre-line-ahead lerp bounds AIDriver::Prepare draws
    // between with a per-car random (rodata flt_820C3DDC / 0x820C3DE0, read from the image).
    const f32 KF_CENTRE_LINE_AHEAD_CLOSE = 0.9975f;
    const f32 KF_CENTRE_LINE_AHEAD_FAR   = 0.985f;

    // DWARF BrnRacingLine.h:149 -- one cached AI section of the racing line.
    struct SectionData
    {
        Vector4          mA4XCoords;               // :20  (console +0x00)
        Vector4          mA4YCoords;               // :23  (+0x10)
        Vector4          mEdge4X;                  // :26  (+0x20)
        Vector4          mEdge4Y;                  // :29  (+0x30)
        Vector4          mPortalEntranceAndExit;   // :32  (+0x40)  entrance in x/y, exit in z/w
        HardNoGoMap      mHardNoGoMap;             // :35  (+0x50)
        const AISection* mpLineSection;            // :38  (+0xA0 guest)
        const Portal*    mpTargetPortal;           // :41  (+0xA4 guest)
        s16              mCachedSectionIndex;      // :44  (+0xA8 guest)
        bool             mbTargetUpToDate;         // :47  (+0xAA guest)

        // DWARF BrnRacingLine.h:59 `void SetSectionExit(Vector2)` (by value). Inlined by RacingLineGenerator::SetupSectionExit
        // @0x8278F548 as two lane inserts, each stored back (0x8278F5D8 vrlimi128 mask 2 / stvx, 0x8278F5E0 mask 1 / stvx):
        // SetZ<X> then SetW<Y> of the portal vector, x/y untouched.
        void SetSectionExit(const Vector2 lExit)
        {
            mPortalEntranceAndExit.SetZ(lExit.GetX());
            mPortalEntranceAndExit.SetW(lExit.GetY());
        }

        // ---- ADDITIVE (aiwave2 lane R1, 2026-09-05) ------------------------------------
        // DWARF BrnRacingLine.h:170 / :167 / :174. The section portal pair lives packed in
        // mPortalEntranceAndExit -- entrance in the x/y lanes, exit in z/w -- and every
        // console reader is inlined. The exit read is attested by
        // RacingLineGenerator::GenerateInOutVectors @0x82780688
        // (`vpermwi128 v123, v124, 0xBF` == word-select {2,3,3,3}, i.e. the z/w pair pulled
        // down into the x/y lanes) and again at @0x8277099C; the entrance read retains
        // the complete packed value (@0x82780684).
        Vector2 GetSectionEntrance() const
        {
            Vector2 lEntrance;
            lEntrance.mV = mPortalEntranceAndExit.mV;
            return lEntrance;
        }

        Vector2 GetSectionExit() const
        {
            Vector2 lExit;
            lExit.mV = __vpermwi(mPortalEntranceAndExit.mV, 0xBF);
            return lExit;
        }

        // Two lane sets (DWARF SetX<VectorAxisX> / SetY<VectorAxisY>, PS3 line h:233; ARTIST 0x8278F8FC / 0x8278F914).
        void SetSectionEntrance(const Vector2 lEntrance)
        {
            mPortalEntranceAndExit.SetX(lEntrance.GetX());
            mPortalEntranceAndExit.SetY(lEntrance.GetY());
        }

        // DWARF BrnRacingLine.h:182. Recovered from the byte-identical inlined block in
        // RacingLineGenerator::CacheLocalSections @0x8278EE0C..0x8278EE80 (and again at
        // @0x8278F0D8..0x8278F158): the section's four PACKED corners are gathered into two
        // SoA vectors (all four X lanes, all four Z lanes), each is rotated one word right
        // (`vpermwi128 v12, v0, 0xC6` == word-select {3,0,1,2} == "the PREVIOUS corner per
        // edge lane"), the ROTATED sets are stored as mA4XCoords / mA4YCoords, and the
        // difference (corner[i] - corner[i-1]) is stored as mEdge4X / mEdge4Y.
        // That is exactly the SoA half-plane form BrnAI::IsInsideSectionFast walks:
        // per lane i, cross = mEdge4X[i]*(y - mA4YCoords[i]) - mEdge4Y[i]*(x - mA4XCoords[i]).
        // AISection::Vector2 is the PACKED 2-float corner type; its .y lane is the world Z
        // (DWARF AISectionsData.h GetCornerX/GetCornerZ), which is the racing line's 2D y.
        void SetFastSectionCorners(const AISection* lpSection)
        {
            __vector4 lvX, lvY;
            lvX.x = lpSection->mpaCorners[0].x;
            lvX.y = lpSection->mpaCorners[1].x;
            lvX.z = lpSection->mpaCorners[2].x;
            lvX.w = lpSection->mpaCorners[3].x;
            lvY.x = lpSection->mpaCorners[0].y;
            lvY.y = lpSection->mpaCorners[1].y;
            lvY.z = lpSection->mpaCorners[2].y;
            lvY.w = lpSection->mpaCorners[3].y;
            mA4XCoords.mV = __vpermwi(lvX, 0xC6);
            mA4YCoords.mV = __vpermwi(lvY, 0xC6);
            mEdge4X.mV = __vsubfp(lvX, mA4XCoords.mV);
            mEdge4Y.mV = __vsubfp(lvY, mA4YCoords.mV);
        }
    };

    // DWARF BrnRacingLine.h:246
    class RacingLine
    {
    public:
        static const s32 KI_SECTION_CACHE_COUNT = KI_RACING_LINE_MAX_AVAILABLE_SECTIONS;

        // @0x8276E090 -- reset every cached section to its empty sentinels and clear the
        // spread cursor triple. DWARF BrnRacingLine.h:260: void.
        void ClearSectionCache();

        // DWARF hint (BrnAIDriver.cpp:876 InitialiseRacingLine calls RacingLine::SetInitialised);
        // the X360 inlines it to the `stb` at driver+0x1AF0.
        void SetInitialised(bool lbInitialised) { mbIsInitialised = lbInitialised; }
        bool IsInitialised() const              { return mbIsInitialised; }

        // DWARF BrnRacingLine.h:152; inlined in AIDriver::InitialiseRacingLine (0x82792DAC..0x82792DB8)
        // and, with its argument folded, in AICar::OnModeStart (0x8277BEB8..0x8277BEC4).
        void SetCentreLineAhead(f32 lfCentreLineAhead)
        {
            mfCentreLineAhead      = lfCentreLineAhead;
            mfCentreLineAheadRecip = 1.0f / (1.0f - lfCentreLineAhead);
        }

        // ---- storage (DWARF declaration order) ----------------------------------------------
        s32          mFirstSectionInCache;                                   // :70  (+0x00)
        s32          mLastSectionInCache;                                    // :73  (+0x04)
        SectionData  maSectionCache[KI_SECTION_CACHE_COUNT];                 // :76  (+0x10, 16 x 0xB0 guest)
        f32          mfDefaultPerpendicularOffset;                           // :79  (+0xB10)
        bool         mbDefiniteDestination;                                  // :82  (+0xB14)
        f32          mfImmediateTimeToTrafficImpact;                         // :85  (+0xB18)
        f32          mfImmediateDistanceToTrafficImpact;                     // :88  (+0xB1C)
        f32          mfImmmediateApproachSpeedOfTrafficAhead;                // :91  (+0xB20) (sic, DWARF spelling)
        f32          mfRoadPlacement;                                        // :94  (+0xB24)
        Vector3      mCarPos;                                                // :97  (+0xB30)
        f32          maStretchDistanceForHNG[32];                            // :100 (+0xB40)
        s32          miSectionToSpread;                                      // :103 (+0xBC0) ClearSectionCache -> 0
        s32          miBackwardsStep;                                        // :106 (+0xBC4) ClearSectionCache -> -1
        s32          miHNGLineStart;                                         // :109 (+0xBC8) ClearSectionCache -> 0
        f32          mfSpreadDistance;                                       // :112 (+0xBCC)
        bool         mbIsInitialised;                                        // :115 (+0xBD0)
        bool         mbCentreLineHereKnown;                                  // :118 (+0xBD1)
        Vector2      mCentreHere;                                            // :121 (+0xBE0)
        Vector2      mCentreAhead;                                           // :124 (+0xBF0)
        s32          miLastKnownSectionID;                                   // :127 (+0xC00)
        f32          mfCentreLineAhead;                                      // :130 (+0xC04)
        f32          mfCentreLineAheadRecip;                                 // :133 (+0xC08)

        static const u16 KU_COST_EMPTY     = 999;    // ClearSectionCache sth 0x3E7 -> mCachedSectionIndex
        static const s32 KI_DISTANCE_EMPTY = 9999;   // ClearSectionCache stw 0x270F -> mHardNoGoMap.miSectionIndex
    };

    // @0x8276E090, DWARF BrnRacingLine.h:452 (PS3 inlines it from here into AIDriver::Prepare and InitialiseRacingLine);
    // ARTIST keeps one shared copy, called at 0x82792CF8 and 0x82792E64. Per section it writes 9999 / 0 through
    // HardNoGoMap::Prepare (0x8276E0B4 / 0x8276E0BC), 999 at +0xA8 and 0 at +0xAA, and clears the spread cursor on every pass.
    inline void RacingLine::ClearSectionCache()
    {
        int32_t lu32SectionIndex;
        for (lu32SectionIndex = 0; lu32SectionIndex < KI_RACING_LINE_MAX_AVAILABLE_SECTIONS; ++lu32SectionIndex)
        {
            const int32_t KI_CACHE_ENTRY_UNUSED = 999;                       // DWARF h:456
            maSectionCache[lu32SectionIndex].mCachedSectionIndex = KI_CACHE_ENTRY_UNUSED;
            maSectionCache[lu32SectionIndex].mbTargetUpToDate = false;
            maSectionCache[lu32SectionIndex].mHardNoGoMap.Prepare(KI_NO_SECTION);
            miSectionToSpread = 0;
            miBackwardsStep = -1;
            miHNGLineStart = 0;
        }
    }
}

#endif
