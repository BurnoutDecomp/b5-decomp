#ifndef BRN_TRAFFIC_HULL_RUNTIME_H
#define BRN_TRAFFIC_HULL_RUNTIME_H

// ============================================================================
// BrnTraffic::HullRuntime -- OWNING HEADER.
//
// The mutable per-ACTIVE-hull scratch the traffic module keeps beside the immutable
// streamed Hull record: which param heads each section's list, which stoplines are red,
// where each junction's light cycle has got to, and how many vehicles occupy each section
// span. TrafficEntityModule owns 72 of these (KU_MAX_ACTIVE_HULLS) and indirects into them
// through mauHullRuntimeDataIndices.
//
// Member list, order and names: DecFIGS DWARF BrnTrafficHullRuntime.h:96..:105.
// Offsets are X360-attested and safe to pin absolutely because the record is POINTER-FREE
// (five plain arrays plus four scalars), so console and host agree:
//   +0x000 mafJunctionStateChangeTimes[16]  (Prepare @0x82751438)
//   +0x040 mauJunctionCurrentStates[16]     (Prepare)
//   +0x050 mauFirstParamInSection[256]      SetFirstParamInSection @0x82706408 indexes
//                                           (luSection + 0x28)*2 == 0x50 + 2*luSection
//   +0x250 mabStoplineRedState[64]          SetStoplineRed @0x82706630 `stb r25, 0x250(r11)`
//   +0x290 mauSectionSpanVehicleCount[256]  (ship-only; absent from the LegacySrc reference)
//   +0x490 muHullIndex                      SetFirstParamInSection `lhz r4, 0x490(r31)`
//   +0x492 mbPrepared                       `lbz r11, 0x492(...)` in both setters
//   +0x493 muNumSectionsInHull              `lbz r11, 0x493(r31)` bounds test
//   +0x494 muNumStoplinesInHull             `lbz r11, 0x494(r29)` bounds test
//   sizeof == 0x498 == 1176. (The reference's CheckClassSize pins ITS build at 664, i.e. exactly
//   1176 - 512: mauSectionSpanVehicleCount is the whole ship delta.)
// ============================================================================

#include "types.hpp"
#include <string.h>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed accessor asserts
#ifndef CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H
#define CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficHullRuntime.h"
#endif

// The original header's __FILE__ as ARTIST bakes it into the accessors below (ARTIST 0x82706408 .. 0x827068A0 name it).
#define BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\world\\entitymodules\\trafficentitymodule\\BrnTrafficHullRuntime.h"

namespace BrnTraffic
{
    struct Hull;   // struct, not class: BrnTrafficHull.h defines it as a struct and MSVC mangles the key

    class HullRuntime
    {
    public:
        // Table widths. The first three carry their LegacySrc spelling from that build's
        // BrnTrafficSharedConstants.h; the fourth is a ship addition. They live here because
        // this tree's BrnTrafficSharedConstants.h does not carry them yet.
        static const u32 KU_MAX_JUNCTIONS_PER_HULL     = 16;
        static const u32 KU_MAX_SECTIONS_PER_HULL      = 256;
        static const u32 KU_MAX_STOP_LINES_PER_HULL    = 64;
        static const u32 KU_MAX_SECTION_SPANS_PER_HULL = 256;

        // DWARF :54 / :60 / :64 / :68. Construct/Prepare/Release are X360-attested at
        // 0x82751428 / 0x82751438 / 0x82751578; Destruct is inlined everywhere on ARTIST
        // and is ported from the LegacySrc body (a lone mbPrepared==false assert).
        void Construct();
        void Prepare(const Hull* lpHull, u16 luHull);
        void Release();
        void Destruct();

        // DWARF :72 / :73 -- X360 @0x82706408 / @0x82706630.
        void SetFirstParamInSection(u32 luSection, u16 luParam, u16 luOldParam);
        void SetStoplineRed(u32 luStopline, bool lbRed);

        // DWARF :75 / :76 -- X360 @0x82706768 / @0x827068A0.
        u16  GetFirstParamInSection(u32 luSection) const;
        bool IsStoplineRed(u32 luStopline) const;

        // DWARF :79 / :80 / :81. Not in the ARTIST ledger; the console inlines each at its
        // call site. UpdateJunctions uses the header path at 0x820BAEF0 and
        // asserts at 0x827240DC and 0x82724100 before reading +0x00 and +0x40.
        f32* GetJunctionStateChangeTimes()
        {
            CGS_ASSERT_AT(mbPrepared, "mbPrepared", CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H, 170);
            return mafJunctionStateChangeTimes;
        }
        u8* GetJunctionCurrentStates()
        {
            CGS_ASSERT_AT(mbPrepared, "mbPrepared", CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H, 178);
            return mauJunctionCurrentStates;
        }
        const u8* GetJunctionCurrentStates() const
        {
            CGS_ASSERT_AT(mbPrepared, "mbPrepared", CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H, 186);
            return mauJunctionCurrentStates;
        }

        // DWARF :84 / :88 / :92 -- the ship-only section-span occupancy counters, inlined
        // throughout ARTIST and so absent from the ledger. The array is attested by the
        // 1176-byte record size and by the 0x290 base the traffic logger hashes.
        void ResetSectionSpanVehicleCounts()
        {
            // DWARF _compile/BrnTrafficUnity.cpp lists no locals for this helper.
            // ARTIST 0x8272BC44..0x8272BC50 clears the array directly with memset.
            memset(mauSectionSpanVehicleCount, 0, sizeof(mauSectionSpanVehicleCount));
        }
        void IncrementSectionSpanVehicleCount(u32 luSpanIndex)
        {
            // ARTIST 0x827398C8..0x827398E4 checks only the span index before the increment.
            CGS_ASSERT_AT(luSpanIndex < KU_MAX_SECTIONS_PER_HULL, "luSpanIndex < KU_MAX_SECTIONS_PER_HULL",
                          CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H, 200);
            ++mauSectionSpanVehicleCount[luSpanIndex];
        }
        u16 GetSectionSpanVehicleCount(u32 luSpanIndex) const
        {
            // DrawPressure checks only the span index at ARTIST 0x8275C7E8..0x8275C804.
            CGS_ASSERT_AT(luSpanIndex < KU_MAX_SECTIONS_PER_HULL, "luSpanIndex < KU_MAX_SECTIONS_PER_HULL",
                          CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H, 209);
            return mauSectionSpanVehicleCount[luSpanIndex];
        }

        static void _AssertLayout();   // never called; body in the .cpp

        // Logger::HashState copies the section-span occupancy table whole (a direct member
        // load, no mbPrepared assert).
        friend struct Logger;

    private:
        f32  mafJunctionStateChangeTimes[KU_MAX_JUNCTIONS_PER_HULL];      // :96   +0x000
        u8   mauJunctionCurrentStates[KU_MAX_JUNCTIONS_PER_HULL];         // :97   +0x040
        u16  mauFirstParamInSection[KU_MAX_SECTIONS_PER_HULL];            // :98   +0x050
        bool mabStoplineRedState[KU_MAX_STOP_LINES_PER_HULL];             // :99   +0x250
        u16  mauSectionSpanVehicleCount[KU_MAX_SECTION_SPANS_PER_HULL];   // :100  +0x290
        u16  muHullIndex;                                                 // :102  +0x490
        bool mbPrepared;                                                  // :103  +0x492
        u8   muNumSectionsInHull;                                         // :104  +0x493
        u8   muNumStoplinesInHull;                                        // :105  +0x494
    };

    // DWARF :72 / :73 / :75 / :76 declare the four accessors; ARTIST's asserts name this header (lines 122..130,
    // 141 / 142, 151 / 152, 161 / 162), so the bodies were header-inline (every caller inlines them and ARTIST keeps one
    // out-of-line copy each: 0x82706408 / 0x82706630 / 0x82706768 / 0x827068A0). The bound assert streams the hull, the
    // index and the limit (operator<<(s32) 0x821F0E50 for the u16 / u8 members, operator<<(u32) 0x821F0EC8 for the index).
    inline void HullRuntime::SetFirstParamInSection(u32 luSection, u16 luParam, u16 luOldParam)
    {
        CGS_ASSERT_AT(mbPrepared, "mbPrepared", BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 122);
        CGS_ASSERT_STREAM_AT(luSection < muNumSectionsInHull,
                             "Out of range section in hull runtime for hull " << muHullIndex
                                 << ", section was " << luSection << ", max is " << muNumSectionsInHull,
                             BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 123);
        CGS_ASSERT_STREAM_AT(mauFirstParamInSection[luSection] == luOldParam,
                             "NextParamArray has wrong value for section " << luSection << ", hull " << muHullIndex
                                 << " - should have " << luOldParam << ", actually has " << mauFirstParamInSection[luSection],
                             BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 130);

        mauFirstParamInSection[luSection] = luParam;
    }

    inline void HullRuntime::SetStoplineRed(u32 luStopline, bool lbRed)
    {
        CGS_ASSERT_AT(mbPrepared, "mbPrepared", BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 141);
        CGS_ASSERT_STREAM_AT(luStopline < muNumStoplinesInHull,
                             "Out of range stopline in hull runtime for hull " << muHullIndex
                                 << ", stopline was " << luStopline << ", max is " << muNumStoplinesInHull,
                             BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 142);

        mabStoplineRedState[luStopline] = lbRed;
    }

    inline u16 HullRuntime::GetFirstParamInSection(u32 luSection) const
    {
        CGS_ASSERT_AT(mbPrepared, "mbPrepared", BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 151);
        CGS_ASSERT_STREAM_AT(luSection < muNumSectionsInHull,
                             "Out of range section in hull runtime for hull " << muHullIndex
                                 << ", section was " << luSection << ", max is " << muNumSectionsInHull,
                             BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 152);
        return mauFirstParamInSection[luSection];
    }

    inline bool HullRuntime::IsStoplineRed(u32 luStopline) const
    {
        CGS_ASSERT_AT(mbPrepared, "mbPrepared", BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 161);
        CGS_ASSERT_STREAM_AT(luStopline < muNumStoplinesInHull,
                             "Out of range stopline in hull runtime for hull " << muHullIndex
                                 << ", stopline was " << luStopline << ", max is " << muNumStoplinesInHull,
                             BRN_TRAFFICHULLRUNTIME_H_ASSERT_FILE, 162);
        return mabStoplineRedState[luStopline];
    }
}

#endif // BRN_TRAFFIC_HULL_RUNTIME_H

#undef CGS_ARTIST_FILE_BRNTRAFFICHULLRUNTIME_H
