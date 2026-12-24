// ---- GameSource/Network/SharedIO/BrnNetworkSharedIO.cpp ----
// Definition home for BrnNetworkSharedIO.h event records.
//
// BrnNetwork::RoadRulesDownloadEvent::Construct  @ 0x8254E678
//   (called by BrnNetwork::NetworkRoadRulesManager::_DownloadRoadRulesCallback)
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX. The X360 body:
//   * a 2-iteration loop (leEnumIndex 0..1) that stores a single 0 byte at +0 and +16, i.e.
//     null-terminates maPlayerNames[0].macName and maPlayerNames[1].macName (stride 0x10 == 16,
//     the PlayerName width). The loop carries the tripwire assert
//     "leEnumIndex <= E_SCORE_TYPE_COUNT" (BrnStreetData::E_SCORE_TYPE_COUNT == 2, the loop's
//     upper sanity bound; fires only if leEnumIndex > 2).
//   * stw 0 at +0x30 (48)  -> mRoadRulesData.mChallengeIndex = 0
//   * XMemSet(&mRoadRulesData (+0x20==32), 0, 8) -> zero mRoadRulesData.maScores[2] (8 bytes)
// (mRoadRulesData.mu64RoadRulesID at +40 is intentionally left untouched by Construct, matching
// the X360 stores.) Reproduced member-by-name; the streamed file-line assert is reduced to the
// project CGS_ASSERT convention.

#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SharedClasses/StreetData/BrnChallengeData.h"   // BrnStreetData::ScoreType + its post-increment operator (:56)

#include <xtl.h>                                          // XMemSet

namespace BrnNetwork
{
    // RoadRulesMessageData::Construct is header-inline (BrnNetworkSharedIO.h).

    void RoadRulesDownloadEvent::Construct()
    {
        // X360: clear the two player-name slots to empty strings (single 0 byte each). DWARF
        // BrnNetworkSharedIO.h:413 `BrnStreetData::ScoreType leScoreType` drives the loop (the bound
        // E_SCORE_TYPE_COUNT == 2 == the number of name slots) through BrnChallengeData.h:56's
        // post-increment operator, which carries the range assert.
        for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
             leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT;
             leScoreType++)
        {
            maPlayerNames[leScoreType].macName[0] = 0;
        }

        mRoadRulesData.Construct();
    }
}

// FOLDED FROM BrnNetworkSharedIO_Telemetry.cpp
// ============================================================================================
// b5-decomp/src/GameSource/Network/SharedIO/BrnNetworkSharedIO_Telemetry.cpp
// ============================================================================================
// [takedown P1 wave 2026-09-03] BrnNetwork::BrnNetworkModuleIO::TelemetryData -- the 20-byte
// record every E_ACTION_SEND_TELEMETRY (228) post carries (DWARF BrnNetworkSharedIO.h:540).
//
//   Construct(hook)          DWARF :548 -- NO standalone X360 symbol; inlined at every producer as
//                            `stw hook, +0 ; stb 0, +4` (GameStateModule::ProcessTakedownEvents
//                            @0x8238FEF8 / 0x8238FF5C and @0x8238FFB0 / 0x8238FFB8).
//   AddParameter(const char*) DWARF :553 -- X360 0x82354010.
//   AddParameter(Vector3)    DWARF :575 -- X360 sub_8236A8B8 (unnamed in the export; identified by
//                            its four "lVector.GetX()/GetZ()" asserts at BrnNetworkSharedIO.h:721..725
//                            and its tail call into the string overload @0x8236AAAC). Callers:
//                            ProcessTakedownEvents @0x8238FF78, BrnGameModule::BridgeWorldToNetwork.
//
// A partfile beside BrnNetworkSharedIO.cpp (unmounted; RoadRulesDownloadEvent::Construct) so the
// telemetry record can be mounted on its own.
// ============================================================================================
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"            // CgsCore::SPrintf / StrCat
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"    // CgsNetwork::KI_MAX_TELEMETRY_DATA_SIZE
#include "GameShared/GameClasses/System/Timer/CgsTime.h"           // CgsSystem::Time (AddParameter(Time))
#include <cstring>                                                  // std::strlen

#define CGS_ARTIST_SHAREDIO_HEADER "..\\..\\..\\GameSource\\Network/SharedIO/BrnNetworkSharedIO.h"

namespace BrnNetwork
{
namespace BrnNetworkModuleIO
{
    // ----------------------------------------------------------------------------------------
    // AddParameter(Vector3) -- X360 sub_8236A8B8. The vector arrives in v1; the X and Z lanes are
    // range-checked against +-10000.0f (flt_82005D9C == 10000.0f, flt_82006C48 == -10000.0f, both
    // read from the image) with `vcmpgtfp.` splats:
    //   0x8236A908  10000 > x   else assert "lVector.GetX() < 10000.0f"   (:721)
    //   0x8236A970  10000 > z   else assert "lVector.GetZ() < 10000.0f"   (:722)
    //   0x8236A9D8  x > -10000  else assert "lVector.GetX() > -10000.0f"  (:724)
    //   0x8236AA38  z > -10000  else assert "lVector.GetZ() > -10000.0f"  (:725)
    // then 0x8236AA6C..0x8236AAA0: `fctiwz` both lanes (truncate toward zero == the C cast) into
    // r6 (x) / r7 (z) and SPrintf(buf, 16, "%i.%i", (int)x, (int)z); 0x8236AAAC hands the string
    // to the overload above. The Y lane is never read.
    // ----------------------------------------------------------------------------------------
    void TelemetryData::AddParameter(Vector3 lVector)
    {
        char lacBuffer[16];   // DWARF BrnNetworkSharedIO.h:688

        // The four range checks compare the VMX lanes (vspltw / vcmpgtfp.): the asserts name the
        // header and its lines 721, 722, 724 and 725 (li r5, 0x2D1 .. 0x2D5).
        CGS_ASSERT_AT(lVector.GetX() < 10000.0f, "lVector.GetX() < 10000.0f",
                      CGS_ARTIST_SHAREDIO_HEADER, 721);
        CGS_ASSERT_AT(lVector.GetZ() < 10000.0f, "lVector.GetZ() < 10000.0f",
                      CGS_ARTIST_SHAREDIO_HEADER, 722);
        CGS_ASSERT_AT(lVector.GetX() > -10000.0f, "lVector.GetX() > -10000.0f",
                      CGS_ARTIST_SHAREDIO_HEADER, 724);
        CGS_ASSERT_AT(lVector.GetZ() > -10000.0f, "lVector.GetZ() > -10000.0f",
                      CGS_ARTIST_SHAREDIO_HEADER, 725);

        CgsCore::SPrintf(lacBuffer, static_cast<u32>(sizeof(lacBuffer)), "%i.%i",
                         static_cast<s32>(lVector.GetX()), static_cast<s32>(lVector.GetZ()));
        AddParameter(lacBuffer);
    }

}
}
