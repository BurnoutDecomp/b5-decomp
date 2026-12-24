#include "GameSource/World/AI/BrnHNGTest.h"

#include "SharedClasses/AI/AISectionsResourceType.h"   // BrnAI::AISection (mpaNoGoLines @+4, muNumNoGoLines @+18)
#include "GameSource/World/AI/BrnAIBoundaryLine.h"      // BrnAI::BoundaryLine (16-byte packed 2D segment)
#include "GameSource/World/AI/BrnAIDriver.h"            // BrnAI::NearbyVehicles / NearbyVehicle (LineTestTrafficHNG)
#include "GameSource/World/AI/BrnAIUtils.h"             // Calc2DIntersectionEquationData, DistancePointToLine (4-arg)
#include "GameShared/GameClasses/Core/CgsAssert.h"      // CGS_ASSERT
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnHNGTest.cpp"

namespace BrnAI
{
    // 0x8277A650 (DWARF BrnHNGTest.cpp:46). The line against each boundary line of the section: lfR is the parameter along the
    // query line's own direction test, lfS along the boundary, both inside [0, 1] for a hit.
    bool LineTestSectionHNG(const AISection* lpSection, Vector2 lLineStart, Vector2 lLineEnd)
    {
        CGS_ASSERT_AT(lpSection != NULL, "lpSection != NULL", CGS_ARTIST_FILE, 48);

        s32 liHngLineIndex;
        const Vector2 lLineVector = lLineEnd - lLineStart;
        const Vector2 lNegLineNormalVector(-lLineVector.Y(), lLineVector.X());

        for (liHngLineIndex = 0; liHngLineIndex < lpSection->muNumNoGoLines; ++liHngLineIndex)
        {
            const BoundaryLine* lpHNGLine = lpSection->GetHNGLine(static_cast<u16>(liHngLineIndex));
            const Vector2 lBoundaryStart = lpHNGLine->GetStartPos();
            const Vector2 lBoundaryEnd = lpHNGLine->GetEndPos();
            const Vector2 lBoundaryVector = lBoundaryEnd - lBoundaryStart;
            const Vector2 lBoundaryNormalVector(lBoundaryVector.Y(), -lBoundaryVector.X());
            const VecFloat lfDenominator = rw::math::vpu::Dot(lLineVector, lBoundaryNormalVector);
            const Vector2 lLineBoundaryVector = lLineStart - lBoundaryStart;

            if (lfDenominator == rw::math::vpu::GetVecFloat_Zero())
            {
                continue;
            }

            const VecFloat lfR = rw::math::vpu::Dot(lLineBoundaryVector, -lBoundaryNormalVector) / lfDenominator;

            if (lfR < rw::math::vpu::GetVecFloat_Zero() || lfR > rw::math::vpu::GetVecFloat_One())
            {
                continue;
            }

            const VecFloat lfS = rw::math::vpu::Dot(lLineBoundaryVector, lNegLineNormalVector) / lfDenominator;

            if (lfS >= rw::math::vpu::GetVecFloat_Zero() && lfS <= rw::math::vpu::GetVecFloat_One())
            {
                return true;
            }
        }

        return false;
    }

    // =============================================================================================
    // BrnAI::LineTestTrafficHNG @ 0x8277A878 (DWARF BrnHNGTest.cpp:104; PS3 twin 0x9B9718).
    // Crash parity G07-D1 (FX-AI-RUMBLE, 2026-09-23) -- it had no body anywhere, so both traffic
    // legs of ResetOnTrackManager::TestCarHNG were parked and a reset pose was never swept off a
    // vehicle standing on it.
    //
    // r3 = lpNearbyTraffic, v1 = lAttemptStartPos (A), v2 = lAttemptEndPos (B). DWARF locals:
    // lfR :106, lfS :107, lfAX :109, lfAY :110, lfBXMinuslfAX :111, lfBYMinuslfAY :112,
    // liTrafficIndex :115; per vehicle lpTraffic :118, lu16HNGIndex :119, lPointOnLine :121,
    // lfDistance :122, KF_TOO_CLOSE_TOO_TRAFFIC :125; per line lpHNGLine :139,
    // lBoundryLineStartPos :141 (C), lBoundryLineEndPos :142 (D), lfCX :147, lfCY :148,
    // lfDYMinusCY :150, lfDXMinusCX :151, lfDenominator :153.
    //
    //   0x8277A8BC/C0      f31 = A.x, f30 = A.y; 0x8277A8C8/DC B - A splatted -> f29 / f28
    //   0x8277A910..74     GetCount() inlined with its two asserts (BrnAIDriver.cpp:2912/:2913),
    //                      re-read every pass; 0x8277A980 i >= count -> return 0 (0x8277AD80)
    //   0x8277A98C..90     DistancePointToLine(mVehicle[i].mCentre (+0x10), A, B, lPointOnLine)
    //                      -- the 4-arg overload @0x827653C0, which returns a SIGNED distance
    //   0x8277A998..AC     lfs flt_82F30698 ; fcmpu ; bge next -- only dist < 5.0 goes on. The
    //                      distance is not fabs'd, so a vehicle on the negative (right-hand) side
    //                      of A->B always passes this gate (console behaviour, kept).
    //   0x8277A9B4..AA04   Dot(lPointOnLine - A, B - A) > 0, else next vehicle
    //   0x8277AA08..AA50   Dot(lPointOnLine - B, B - A) < 0, else next vehicle
    //   0x8277AA54..AD5C   for (u16 j = 0; j < 4; ++j): line = mVehicle[i] + 0x30 + 16*j,
    //                      C = (line.x, line.y), D = (line.z, line.w)
    //     0x8277AB30..44   lfDenominator = (Dy-Cy)*(Bx-Ax) - (Dx-Cx)*(By-Ay); == 0 -> next line
    //     0x8277ABA8..C4   lfR = ((Ay-Cy)*(Dx-Cx) - (Ax-Cx)*(Dy-Cy)) / lfDenominator   (fdivs)
    //     0x8277ABE4       vcmpgtfp. 0 > lfR  -> next line
    //     0x8277AC24       vcmpgtfp. lfR > 1  -> next line      (a NaN lfR passes both, as here)
    //     0x8277ACC8..E4   lfS = ((Ay-Cy)*(Bx-Ax) - (Ax-Cx)*(By-Ay)) / lfDenominator   (fdivs)
    //     0x8277AD04       vcmpgefp. lfS >= 0 -> else next line
    //     0x8277AD3C       vcmpgefp. 1 >= lfS -> return 1 (0x8277AD6C)
    //   0x8277AD60..68     next vehicle (r25 += 1, r30 += 0x70)
    // lfR is the parameter along A->B, lfS the parameter along C->D (the comp.graphics "r and s"
    // segment test, spelled with the console's own local names).
    // =============================================================================================
    bool LineTestTrafficHNG(const NearbyVehicles* lpNearbyTraffic,
                            Vector2 lAttemptStartPos, Vector2 lAttemptEndPos)
    {
        f32 lfR;
        f32 lfS;

        const f32 lfAX = lAttemptStartPos.X();
        const f32 lfAY = lAttemptStartPos.Y();
        const f32 lfBXMinuslfAX = lAttemptEndPos.X() - lAttemptStartPos.X();
        const f32 lfBYMinuslfAY = lAttemptEndPos.Y() - lAttemptStartPos.Y();

        for (s32 liTrafficIndex = 0; liTrafficIndex < lpNearbyTraffic->GetCount(); ++liTrafficIndex)
        {
            const NearbyVehicle* lpTraffic = &lpNearbyTraffic->mVehicle[liTrafficIndex];
            u16 lu16HNGIndex;

            Vector2 lPointOnLine;
            const f32 lfDistance = DistancePointToLine(lpTraffic->mCentre, lAttemptStartPos, lAttemptEndPos, lPointOnLine);

            static f32 KF_TOO_CLOSE_TOO_TRAFFIC = 5.0f;   // 0x82F30698, a writable word: DWARF types it float32_t

            if (lfDistance < KF_TOO_CLOSE_TOO_TRAFFIC)
            {
                // The foot of the perpendicular lies between the two ends.
                if (rw::math::vpu::Dot(lPointOnLine - lAttemptStartPos, lAttemptEndPos - lAttemptStartPos) > 0.0f)
                {
                    if (rw::math::vpu::Dot(lPointOnLine - lAttemptEndPos, lAttemptEndPos - lAttemptStartPos) < 0.0f)
                    {
                        for (lu16HNGIndex = 0; lu16HNGIndex < NearbyVehicle::KI_TRAFFIC_NUM_HNG_LINES; ++lu16HNGIndex)
                        {
                            const BoundaryLine* lpHNGLine = &lpTraffic->maHNGLines[lu16HNGIndex];

                            Vector2 lBoundryLineStartPos;
                            Vector2 lBoundryLineEndPos;
                            lpHNGLine->GetVert(0, lBoundryLineStartPos);
                            lpHNGLine->GetVert(1, lBoundryLineEndPos);

                            const VecFloat lfCX = lBoundryLineStartPos.X();
                            const VecFloat lfCY = lBoundryLineStartPos.Y();

                            const VecFloat lfDYMinusCY = lBoundryLineEndPos.Y() - lBoundryLineStartPos.Y();
                            const VecFloat lfDXMinusCX = lBoundryLineEndPos.X() - lBoundryLineStartPos.X();

                            const VecFloat lfDenominator = lfDYMinusCY * lfBXMinuslfAX - lfDXMinusCX * lfBYMinuslfAY;

                            if (lfDenominator == rw::math::vpu::GetVecFloat_Zero())
                            {
                                continue;
                            }

                            lfR = (lfAY - lfCY) * lfDXMinusCX - (lfAX - lfCX) * lfDYMinusCY;
                            lfR /= lfDenominator;

                            if (lfR < rw::math::vpu::GetVecFloat_Zero() || lfR > rw::math::vpu::GetVecFloat_One())
                            {
                                continue;
                            }

                            lfS = (lfAY - lfCY) * lfBXMinuslfAX - (lfAX - lfCX) * lfBYMinuslfAY;
                            lfS /= lfDenominator;

                            if (lfS >= rw::math::vpu::GetVecFloat_Zero() && lfS <= rw::math::vpu::GetVecFloat_One())
                            {
                                return true;
                            }
                        }
                    }
                }
            }
        }

        return false;
    }
}

#undef CGS_ARTIST_FILE
