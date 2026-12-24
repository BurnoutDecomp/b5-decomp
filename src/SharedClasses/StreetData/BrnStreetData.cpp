#include "SharedClasses/StreetData/BrnStreetData.h"

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_STREET_DATA_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/StreetData/BrnStreetData.cpp"

// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//   BrnStreetData::StreetData::FixDown @ 0x8267EDE0
//   BrnStreetData::StreetData::FixUp   @ 0x8267EE90
//
// The walkers use the ARTIST Road/Junction strides of 0x40/0x24 and their +0xC pointer slots.
// DecFIGS BrnStreetData.cpp:403/:455 takes the memory lane (BaseResource, void*).
// The RwPtr base templates are instantiated in BrnSharedClassesUnity.cpp.

namespace BrnStreetData
{
    // Out-of-line definitions for the namespace-scope sentinels the header declares
    // extern (canonical home = this .cpp, per the version-5 DWARF). Values are the
    // DWARF-attested literals reduced to each typedef's width: KI_INVALID_SPAN_INDEX /
    // KI_INVALID_ROAD_INDEX are the all-ones sentinel (-1 in the signed 16-/32-bit
    // types), KI_JUNCTION_START_INDEX is 15000.
    extern const SpanIndex KI_JUNCTION_START_INDEX = 15000;
    extern const SpanIndex KI_INVALID_SPAN_INDEX   = static_cast<SpanIndex>( 0xFFFFFFFFu );
    extern const RoadIndex KI_INVALID_ROAD_INDEX   = static_cast<RoadIndex>( 0xFFFFFFFFu );

    // Asserted road count baked into the code (asm: `cmpwi r7, 0x40`, and the assert
    // message itself prints the same literal via `li r4, 0x40`). Console-faithful.
    static const s32 KI_DESIGN_ROAD_CONST = 64;

    // ---- Element fix-ups. Their field swaps are empty on the console (big-endian data on a big-endian host), so
    // ARTIST keeps only the pointer rebase of each, inlined into StreetData::FixDown / FixUp. The PS3 bodies still
    // hold the element walks (Road::FixDown :90, Junction::FixUp :356) with DWARF's liIndex.

    // DWARF cpp:85.
    void Road::FixDown( void* lpBaseData )
    {
        int32_t liIndex;

        for ( liIndex = 0; liIndex < miSpanCount; ++liIndex )
        {
        }

        mpaSpans = rw::RwPtrSubtractBasePtr(mpaSpans, lpBaseData);
    }

    // DWARF cpp:110.
    void Road::FixUp( void* lpBaseData )
    {
        int32_t liIndex;

        mpaSpans = rw::RwPtrAddBasePtr(mpaSpans, lpBaseData);

        for ( liIndex = 0; liIndex < miSpanCount; ++liIndex )
        {
        }
    }

    // DWARF cpp:157.
    void SpanBase::FixDown()
    {
    }

    // DWARF cpp:164.
    void SpanBase::FixUp()
    {
    }

    // DWARF cpp:196.
    void AIInfo::FixDown()
    {
    }

    // DWARF cpp:201.
    void AIInfo::FixUp()
    {
    }

    // DWARF cpp:241.
    void Street::FixDown()
    {
        SpanBase::FixDown();
        mAIInfo.FixDown();
    }

    // DWARF cpp:249.
    void Street::FixUp()
    {
        SpanBase::FixUp();
        mAIInfo.FixUp();
    }

    // DWARF cpp:320.
    void Junction::FixDown( void* lpBaseData )
    {
        int32_t liIndex;

        SpanBase::FixDown();

        for ( liIndex = 0; liIndex < miExitCount; ++liIndex )
        {
        }

        mpaExits = rw::RwPtrSubtractBasePtr(mpaExits, lpBaseData);
    }

    // DWARF cpp:342.
    void Junction::FixUp( void* lpBaseData )
    {
        int32_t liIndex;

        SpanBase::FixUp();
        mpaExits = rw::RwPtrAddBasePtr(mpaExits, lpBaseData);

        for ( liIndex = 0; liIndex < miExitCount; ++liIndex )
        {
        }
    }

    // @ 0x8267EDE0 — in-memory pointers -> file offsets (subtract the delta).
    void StreetData::FixDown( void* lpBaseData )
    {
        int32_t liIndex;

        // Road loop: relocate each road's span-pointer slot.
        for ( liIndex = 0; liIndex < miRoadCount; ++liIndex )
        {
            mpaRoads[ liIndex ].FixDown( lpBaseData );
        }

        // Streets hold no pointer (PS3 :412, an empty walk).
        for ( liIndex = 0; liIndex < miStreetCount; ++liIndex )
        {
            mpaStreets[ liIndex ].FixDown();
        }

        // Junction loop: relocate each junction's exit-pointer slot.
        for ( liIndex = 0; liIndex < miJunctionCount; ++liIndex )
        {
            mpaJunctions[ liIndex ].FixDown( lpBaseData );
        }

        // Challenge loop (PS3 :420): the swaps are empty, so ARTIST keeps nothing of it.
        for ( liIndex = 0; liIndex < miRoadCount; ++liIndex )
        {
            mpaChallengeParScores[ liIndex ].FixDown();
        }

        // ARTIST 0x8267EE78-0x8267EE84 stores the four rebased pointers in this order.
        mpaRoads              = rw::RwPtrSubtractBasePtr(mpaRoads, lpBaseData);
        mpaStreets            = rw::RwPtrSubtractBasePtr(mpaStreets, lpBaseData);
        mpaJunctions          = rw::RwPtrSubtractBasePtr(mpaJunctions, lpBaseData);
        mpaChallengeParScores = rw::RwPtrSubtractBasePtr(mpaChallengeParScores, lpBaseData);
    }

    // @ 0x8267EE90 — file offsets -> in-memory pointers (add the delta).
    void StreetData::FixUp( void* lpBaseData )
    {
        int32_t liIndex;

        CGS_ASSERT_STREAM_AT(miVersion == KI_VERSION, "StreetData version mismatch",
            CGS_ARTIST_STREET_DATA_FILE, 462); // ARTIST 0x8267EF18/0x8267EF24.

        // Relocate the four array-base pointers (+= the delta) before the element loops.
        mpaRoads              = rw::RwPtrAddBasePtr(mpaRoads, lpBaseData);
        mpaStreets            = rw::RwPtrAddBasePtr(mpaStreets, lpBaseData);
        mpaJunctions          = rw::RwPtrAddBasePtr(mpaJunctions, lpBaseData);
        mpaChallengeParScores = rw::RwPtrAddBasePtr(mpaChallengeParScores, lpBaseData);

        // ARTIST 0x8267EFE0/0x8267EFEC. The text pieces are at 0x820A9028 and 0x820A9008.
        CGS_ASSERT_STREAM_AT(miRoadCount == KI_DESIGN_ROAD_CONST,
            "The number of roads in the design data: " << miRoadCount
                << " doesn't match the code const: " << KI_DESIGN_ROAD_CONST,
            CGS_ARTIST_STREET_DATA_FILE, 484);

        // Road loop: relocate each road's span-pointer slot.
        for ( liIndex = 0; liIndex < miRoadCount; ++liIndex )
        {
            mpaRoads[ liIndex ].FixUp( lpBaseData );
        }

        // Streets hold no pointer (PS3 :492, an empty walk).
        for ( liIndex = 0; liIndex < miStreetCount; ++liIndex )
        {
            mpaStreets[ liIndex ].FixUp();
        }

        // Junction loop: relocate each junction's exit-pointer slot.
        for ( liIndex = 0; liIndex < miJunctionCount; ++liIndex )
        {
            mpaJunctions[ liIndex ].FixUp( lpBaseData );
        }

        // Challenge-par-score loop: re-initialise each entry's dirty/valid bitfields.
        // The asm writes (per 40-byte entry): mValidScores(+8)=0, mDirty(+0)=0,
        // mValidScores(+8)=-1 — i.e. mDirty cleared, all score slots flagged valid.
        //
        // ⚠️ The bound really is miJunctionCount (`lwz r11, 0x1C(r31)` at 0x8267F06C and
        // 0x8267F0A0), NOT the challenge/road count — while the table itself holds
        // miRoadCount entries (StreetData::GetChallengeParScore @0x8230ED48 bounds-checks
        // against miRoadCount). The shipped X360 data proves the console really runs off
        // the end of the table: in the retail STREETDATA.DAT the bytes at
        // challenges + 64*40, +65*40, +66*40 … are already the 8 zero / 8 0xFF pattern
        // these three stores leave behind, baked in by the data compiler's own load pass.
        // Reproduced verbatim rather than "corrected" — see the report note; correcting it
        // would be inventing behaviour the binary does not have.
        for ( liIndex = 0; liIndex < miJunctionCount; ++liIndex )
        {
            mpaChallengeParScores[ liIndex ].FixUp();
        }
    }
}

#undef CGS_ARTIST_STREET_DATA_FILE
