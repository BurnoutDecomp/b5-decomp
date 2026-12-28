#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"                                  // ::CgsID (u64) for ChallengePlayerScoreEntry::maCarIDs
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<2u> (canonical generic)
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT (ContainsData bounds guard)

// =============================================================================
// BrnChallengeData.h - the SINGLE shared home for the StreetData challenge score-record
// types: BrnStreetData::ScoreType, ScoreList, and ChallengeData (built on the canonical
// CgsContainers::BitArray<2u>). Promoted out of the former file-local definitions in
// SharedClasses/StreetData/BrnChallengeData.cpp and GameSource/GameState/StreetData/
// BrnChallengeHighScoreEntry.h (which both now #include this header) so there is exactly
// one program-wide definition of each (kills the soft ODR fork).
//
// Layout (DWARF SharedClasses/StreetData/BrnChallengeData.h; version-5 + X360 binary
// authoritative): ChallengeData == 24 bytes (mDirty @+0, mValidScores @+8, mScoreList @+16).
// ScoreType has 2 entries (TIME=0, CRASH=1, COUNT=2) -- X360-authoritative over a 5-entry enum.
// =============================================================================

namespace CgsContainers
{
    // FastBitArray<tuNumBits>: used by-pointer only (ChallengeHighScoreEntry::UpdateEntry /
    // AreAnyScoresEqual take FastBitArray<2>*). Forward-declared here; its real home is the
    // CgsContainers TU. No definition needed for the pointer-only params.
    template <int NUMBITS> class FastBitArray;   // CgsFastBitArray.h: an int parameter (DecFIGS FastBitArray<int N>)
}

namespace BrnStreetData
{
    // BrnChallengeData.h:47 (DWARF) -- the score-type index. SetScore/GetScore bounds-check
    // against E_SCORE_TYPE_COUNT.
    enum ScoreType
    {
        E_SCORE_TYPE_START = 0,
        E_SCORE_TYPE_TIME  = 0,
        E_SCORE_TYPE_CRASH = 1,
        E_SCORE_TYPE_COUNT = 2,
    };

    // BrnChallengeData.h:68 (DWARF). maScores int32_t[2] @ :92. Complete type so ChallengeData
    // can embed it by value.
    struct ScoreList
    {
        int32_t maScores[E_SCORE_TYPE_COUNT];   // +0

        // Per-score-type [min,max] range tables backing the ChallengeHighScoreEntry::SetScore
        // guard (DWARF BrnChallengeData.h:70/71). Defined in BrnChallengeData.cpp; the literal
        // values are FLAGGED placeholders pending a .data dump of 0x820A764C / 0x820A7654.
        static const int32_t KAI_MIN_SCORES[E_SCORE_TYPE_COUNT];
        static const int32_t KAI_MAX_SCORES[E_SCORE_TYPE_COUNT];

        void Construct();
        int32_t GetScore( ScoreType leScoreType ) const;
        void SetScore( ScoreType leScoreType, int32_t liScore );

        // Header-inline (below): the per-score swaps are empty on the console.
        void FixUp();
        void FixDown();
    };

    // BrnChallengeData.h:53 (DWARF). Two 2-bit dirty/valid bit arrays + a two-entry ScoreList.
    struct ChallengeData
    {
        // DWARF BrnChallengeData.h:191, `extern const int32_t (*mapComparisonFunctions[2])(int32_t, int32_t)`: the comparator of
        // each score type (ARTIST 0x820A765C), defined in BrnChallengeData.cpp. CompareScores and
        // ChallengeHighScoreEntry::UpdateEntry (0x823368FC) index it.
        typedef int32_t (*ComparisonFunction)( int32_t liScore0, int32_t liScore1 );
        static const ComparisonFunction mapComparisonFunctions[E_SCORE_TYPE_COUNT];

        CgsContainers::BitArray<2u> mDirty;        // +0
        CgsContainers::BitArray<2u> mValidScores;  // +8
        ScoreList                   mScoreList;    // +16

        void    Construct();
        // BrnChallengeData.h:159 (DWARF). Defined in its own TU (different X360 address);
        // declared-only here so derived GetScore/SetScore resolve under cl /c.
        int32_t GetScore( ScoreType leScoreType ) const;
        void    SetScore( ScoreType leScoreType, int32_t liScore );
        void    Copy( const ChallengeData* lpSource );
        void    FixDown();   // :167
        void    FixUp();     // :170

        // BrnChallengeData.h:144 (DWARF) -- 0x82325F08. Reports whether mValidScores carries a
        // recorded score. Passing E_SCORE_TYPE_COUNT is the X360 "any score?" probe: it returns
        // true iff ANY valid-score bit is set. A specific ScoreType tests just that bit. The
        // bounds assert the X360 emits (CgsBitArray.h:203) is owned by the BitArray call below:
        // ARTIST's 376 B copy 0x82325F08 holds the GetFirstNonZeroBit scan, then IsBitSet's own
        // streamed assert (`li r5,0xCB`) and nothing else, so the body carries no assert of its own.
        // Header-inline (DWARF h:144 `const bool ContainsData(ScoreType) const`, a 10-line in-class body). ARTIST expands it
        // at constant arguments (BurnoutSkillzManager::PreWorldUpdate 0x8234D964 / 0x8234D9D4) and calls the copy where the
        // argument is a variable (ChallengeManager::HandleRoadRuleScore 0x82334E74 / 0x82334F38 passes its leScoreType).
        const bool ContainsData( ScoreType leScoreType ) const
        {
            if ( leScoreType == E_SCORE_TYPE_COUNT )
            {
                return mValidScores.GetFirstNonZeroBit()
                       != CgsContainers::BitArray<2u>::KI_INVALID_BITINDEX;
            }

            return mValidScores.IsBitSet( static_cast<u32>( leScoreType ) );
        }

        // BrnChallengeData.h:132 (DWARF). The dirty-bit twin of ContainsData: reports whether a score type is marked dirty (needs
        // re-upload). E_SCORE_TYPE_COUNT is the "any dirty?" probe (true iff ANY mDirty bit is set);
        // a specific ScoreType tests just that bit. Header-inline (the twin of ContainsData, whose body
        // fills the next 10 lines, h:144). ARTIST keeps a 364 B copy, 0x82558410, and calls it from
        // NetworkRoadRulesManager::GetRoadRulesDataToUpload (0x8255CF18, `li r4,2`): the copy is
        // ContainsData's shape on mDirty, the GetFirstNonZeroBit scan, then IsBitSet's own streamed
        // assert (`li r5,0xCB`) and no assert of the body's own.
        //
        // __declspec(noinline), the same VERIFIED BASELINE as ContainsData's: ARTIST's only caller calls
        // the 364 B copy (0x8255CF18) where the XDK folds the body in at the constant `COUNT` argument.
        __declspec(noinline) bool IsDirty( ScoreType leScoreType ) const
        {
            if ( leScoreType == E_SCORE_TYPE_COUNT )
            {
                return mDirty.GetFirstNonZeroBit()
                       != CgsContainers::BitArray<2u>::KI_INVALID_BITINDEX;
            }

            return mDirty.IsBitSet( static_cast<u32>( leScoreType ) );
        }

        // BrnChallengeData.h (DWARF). X360 0x8231B6D0. Clears the dirty flag on mDirty:
        // E_SCORE_TYPE_COUNT clears every dirty bit (UnSetAll), a specific ScoreType clears
        // one (UnSetBit). Body in BrnChallengeData.cpp.
        void SetClean( ScoreType leScoreType );

        // BrnChallengeData.h:179 (DWARF). Three-way comparator: dispatches through
        // mapComparisonFunctions[leScoreType] to rank liScore0 vs liScore1 for that score type
        // (negative => liScore0 is the better score, the result GetHighestLobbyRoadRuleScore
        // tests with `< 0`). DECLARE-ONLY: its body + the comparator table live in the
        // BrnChallengeData.cpp TU (it appears only as [external/unknown] from every caller), so
        // it resolves under cl /c without forcing that TU's reconstruction here.
        //
        // STATIC -- MEASURED, and it used to be declared non-static here. The whole X360 body
        // (@0x82676640, dumped with headless IDA into scratchpad/waveJ/comparescores.txt) is
        //     mr r11,r3 / slwi r11,r11,2 / lwzx r11, r11, off_820A765C
        //     mr r3,r4  / mr r4,r5       / mtctr r11 / bctr
        // i.e. r3 is used as the comparator-table INDEX (the ScoreType), not as a `this`
        // pointer, and the two scores arrive in r4/r5 -- three arguments, no object. Every
        // call site agrees: CrashNavMap::UpdateRoadRule @0x824B6EA8 (`mr r3, r28` where r28 is
        // the loop's ScoreType) and StreetManager::ProcessNewRoadScore @0x823498F4 (`mr r3,
        // r27`, the same register it feeds GetScore's ScoreType argument). Declaring it static
        // is source-compatible with the committed callers that already spell it through an
        // object (`lEntry.CompareScores(...)` stays legal), and it lets the call sites that
        // have no ChallengeData in hand -- like UpdateRoadRule -- spell it as the console does.
        static int32_t CompareScores( ScoreType leScoreType, int32_t liScore0, int32_t liScore1 );
    };

    // DWARF BrnChallengeData.h:608 / :619 (liScoreIndex). The walks over maScores are empty on the console; the PS3 build of
    // StreetData::FixDown / FixUp still counts them (:610, :621).
    inline void ScoreList::FixDown()
    {
        for ( int32_t liScoreIndex = 0; liScoreIndex < E_SCORE_TYPE_COUNT; ++liScoreIndex )
        {
        }
    }

    inline void ScoreList::FixUp()
    {
        for ( int32_t liScoreIndex = 0; liScoreIndex < E_SCORE_TYPE_COUNT; ++liScoreIndex )
        {
        }
    }

    inline void ChallengeData::FixDown()
    {
        mScoreList.FixDown();
    }

    // PS3 :449 / :450 and ARTIST 0x8267F084-0x8267F09C: valid bits cleared, dirty bits cleared, then every score valid. All
    // three stores go through one load of the entry's address.
    inline void ChallengeData::FixUp()
    {
        mScoreList.FixUp();
        mValidScores.UnSetAll();
        mDirty.UnSetAll();
        mValidScores.SetAll();
    }

    // DWARF BrnChallengeData.h:164: a header inline in the original (the network unities list it
    // as an instance). ARTIST keeps an out-of-line copy (0x8231B8C8, 8 callers) and inlines it,
    // range tests and all, where the arguments are constants
    // (RoadRulesManagerDebugComponent::TriggerPersonalBest 0x8258AEB0). The score-type assert
    // carries the header's own line (li r5,0x198 at 0x8231B8F8).
#define CGS_ARTIST_BRNCHALLENGEDATA_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\streetdata\\BrnChallengeData.h"
    // Header line 601 (its own assert names this header). ARTIST keeps a copy at 0x8230EC78 and inlines it, the assert folded
    // away, where the score type is constant (StreetManagerDebugComponent: the bare `stw` at 0x82341B94, 0x82341980, 0x82341DA8).
    inline void ScoreList::SetScore( ScoreType leScoreType, int32_t liValue )
    {
        CGS_ASSERT_AT( leScoreType >= 0 && leScoreType < E_SCORE_TYPE_COUNT,
                       "leScoreType >=0 && leScoreType < E_SCORE_TYPE_COUNT",
                       CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 601 );

        maScores[ leScoreType ] = liValue;
    }

    // Header line 592, SetScore's twin.
    inline int32_t ScoreList::GetScore( ScoreType leScoreType ) const
    {
        CGS_ASSERT_AT( leScoreType >= 0 && leScoreType < E_SCORE_TYPE_COUNT,
                       "leScoreType >=0 && leScoreType < E_SCORE_TYPE_COUNT",
                       CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 592 );

        return maScores[ leScoreType ];
    }

    // ARTIST 0x8231B760, a header inline (its assert names this header, line 390): RoadRulesDebugComponent::RenderHUD expands it at a
    // constant score type (0x8233572C..0x82335764). The assert does not gate the read.
    inline int32_t ChallengeData::GetScore( ScoreType leScoreType ) const
    {
        CGS_ASSERT_AT( mValidScores.IsBitSet( static_cast<u32>( leScoreType ) ),
                       "mValidScores.IsBitSet( leScoreType )",
                       CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 390 );

        return mScoreList.GetScore( leScoreType );
    }

    inline void ChallengeData::SetScore( ScoreType leScoreType, int32_t liScore )
    {
        CGS_ASSERT_AT( leScoreType >= 0 && leScoreType < E_SCORE_TYPE_COUNT,
                       "leScoreType >=0 && leScoreType < E_SCORE_TYPE_COUNT",
                       CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 408 );

        if ( liScore <= ScoreList::KAI_MAX_SCORES[ leScoreType ] &&
             liScore >= ScoreList::KAI_MIN_SCORES[ leScoreType ] )
        {
            mValidScores.SetBit( static_cast<u32>( leScoreType ) );
            mDirty.SetBit( static_cast<u32>( leScoreType ) );
            mScoreList.SetScore( leScoreType, liScore );
        }
    }

    // BrnChallengeData.h:225 (DWARF). The local-player challenge record: a ChallengeData plus the
    // pair of car ids that scored it. Promoted out of the former file-local definition in
    // BrnChallengeData.cpp so callers outside that TU (e.g. the network road-rules debug component,
    // which builds one on the stack to inject a fake personal best) compile against the one shared
    // definition. Method bodies stay in BrnChallengeData.cpp.
    struct ChallengePlayerScoreEntry : public ChallengeData
    {
        ::CgsID maCarIDs[2];   // +24

        void Construct();
        void Copy( const ChallengePlayerScoreEntry* lpSource );

        // BrnChallengeData.h:225 (DWARF). X360 0x8230EC18. Stores the owning car id for one
        // score type into maCarIDs[leScoreType], bounds-checked against E_SCORE_TYPE_COUNT.
        // Full 64-bit CgsID store (stdx). Header-inline (below): its assert names this header
        // (line 490, li r5,0x1EA at 0x8230EC48), ARTIST keeps one out-of-line copy and inlines the
        // body into NetworkRoadRulesManager::UpdateLocalRoadRulesScoresWithNewPB (0x8255CC3C..0x8255CC54).
        void SetCarID( ScoreType leScoreType, ::CgsID lCarID );

        // The owning car id of a recorded score type (asserts the type holds a valid score).
        // Body in BrnChallengeData.cpp.
        ::CgsID GetCarID( ScoreType leScoreType ) const;
    };

    inline void ChallengePlayerScoreEntry::SetCarID( ScoreType leScoreType, ::CgsID lCarID )
    {
        CGS_ASSERT_AT( leScoreType >= 0 && leScoreType < E_SCORE_TYPE_COUNT,
                       "leScoreType >=0 && leScoreType < E_SCORE_TYPE_COUNT",
                       CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 490 /* ARTIST 0x8230EC48 */ );

        maCarIDs[ leScoreType ] = lCarID;
    }

    // BrnChallengeData.h:244 (DWARF). The compiled par-score record for one challenge road: a
    // ChallengeData plus the pair of per-score-type rival ids. Promoted out of the former
    // file-local definition in BrnChallengeData.cpp (wave-C StreetManager keystone) so the
    // StreetManager callers -- GetChallengeParScore @0x82336168, ProcessScoreRequestEvent
    // @0x8234A240, ProcessNewRoadScore @0x823496C8, SendUpcomingRoadMessage @0x82348798 --
    // can spell Copy/GetScore by name. SharedClasses/StreetData/BrnStreetData.h (whose
    // GetChallengeParScore rows stride over this type) now includes this definition instead
    // of its former byte-identical POD model. Layout: 24-byte ChallengeData base + 16 = 40.
    // The DWARF also declares Construct(Time, CgsID, Time, CgsID, int32_t, CgsID) at :255
    // (the StreetData-compiler filler); its BrnStreetData::Time param type has no committed
    // home yet, so that one declaration is deferred with its TU. Method bodies live in
    // BrnChallengeData.cpp.
    struct ChallengeParScoresEntry : public ChallengeData
    {
        ::CgsID mRivals[2];   // +24

        // BrnChallengeData.h:263 (DWARF). X360 0x8231C7E0. Reads the base score and the
        // per-score rival id; returns void (the X360 r3 return is an ABI artifact).
        void GetScore( ScoreType leScoreType, int32_t* lpiScore, ::CgsID* lpRivalId ) const;

        // BrnChallengeData.h:266 (DWARF). X360 0x82676700.
        void Copy( const ChallengeParScoresEntry* lpSource );
    };

    // BrnChallengeData.h:56 (DWARF). Post-increment ScoreType iterator: advances the referenced
    // enum, asserts it has not exceeded E_SCORE_TYPE_COUNT, returns the prior value by value.
    // ARTIST 0x8230EBB8 and the inlined loop in StreetManager::Construct.
    inline ScoreType operator++( ScoreType& leEnumIndex, int )
    {
        ScoreType leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<ScoreType>( leEnumIndex + 1 );
        CGS_ASSERT_AT( leEnumIndex <= E_SCORE_TYPE_COUNT,
            "leEnumIndex <= E_SCORE_TYPE_COUNT",
                "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\streetdata\\BrnChallengeData.h", 56 /* ARTIST 0x8230EBE4 */);

        return leOldEnumIndex;
    }
}


namespace BrnStreetData {
    // The owning car id of one score type; only a recorded score has one.
    inline ::CgsID ChallengePlayerScoreEntry::GetCarID( ScoreType leScoreType ) const
    {
        // ARTIST 0x8254E604, 0x8254E628 and 0x8254E64C name BrnChallengeData.h.
        CGS_ASSERT_AT( mValidScores.IsBitSet( static_cast<u32>( leScoreType ) ),
            "mValidScores.IsBitSet( leScoreType )", CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 470 );
        CGS_ASSERT_AT( leScoreType >= E_SCORE_TYPE_START,
            "leScoreType >= E_SCORE_TYPE_START", CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 471 );
        CGS_ASSERT_AT( leScoreType < E_SCORE_TYPE_COUNT,
            "leScoreType < E_SCORE_TYPE_COUNT", CGS_ARTIST_BRNCHALLENGEDATA_H_FILE, 472 );
        return maCarIDs[ leScoreType ];
    }
}
