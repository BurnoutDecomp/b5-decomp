// ARTIST reaches the AI section header through a nested include here, so its asserts carry this spelling (0x826770D4).
#define CGS_ARTIST_AISECTIONSDATA_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\ai\\AISectionsData.h"
#include "rw/core/base/rwptr/ptrnative.h"
#include "rw/rwcore_structs.h"
#include "SharedClasses/AI/AISectionsResourceType.h"   // BrnAI::AISection (mx8Flags @+23, mpaCorners @+8, KI_AI_SECTION_EDGES)

#include "GameSource/World/AI/BrnAIPortal.h"                 // BrnAI::Portal (20-byte stride; GetPortal return)
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CGS_ASSERT + Begin/Fire/End + KI_MESSAGEBUFFERSIZE
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (GetPortal miss message)
#include "GameSource/World/AI/BrnAIBoundaryLine.h"           // BrnAI::BoundaryLine (mpaNoGoLines target)
#include "types.hpp"                                           // uintptr_t (relocation arithmetic)

// BrnAI::AISection member bodies.
//
// BrnAI::AISection::IsUnsuitableForResetOnTrackLink (@0x8276AC18) is header-inline in
//   AISectionsResourceType.h (DWARF AISectionsData.h:374); its out-of-line copy is the world
//   AI unity's.
//
// BrnAI::AISection::GetPortal     @0x8230F5D0
// BrnAI::AISection::IsInside      @0x82677058
// BrnAI::AISection::PassesThrough @0x826772A8

namespace BrnAI
{
    // DecFIGS AISectionsData.cpp:291/:340 declares the resource reference on FixUp
    // and the memory base on FixDown. ARTIST 0x8267D8C8 and 0x8267D978 guard
    // the portal and boundary arrays and always rebase the corner pointer.
    void AISection::FixUp(const rw::Resource& lBaseResource)
    {
        void* lpBaseData = lBaseResource.GetMemoryResource();
        if (mpaPortals != 0)
        {
            mpaPortals = rw::RwPtrAddBasePtr(mpaPortals, lpBaseData);
            for (u8 i = 0; i < mu8NumPortals; ++i)
                mpaPortals[i].FixUp(lBaseResource);
        }

        if (mpaNoGoLines != 0)
        {
            mpaNoGoLines = rw::RwPtrAddBasePtr(mpaNoGoLines, lpBaseData);
            // DecFIGS AISectionsData.cpp:316 names the no-go boundary index.
            for (u32 i = 0; i < muNumNoGoLines; ++i)
                mpaNoGoLines[i].FixUp();
        }

        mpaCorners = rw::RwPtrAddBasePtr(mpaCorners, lpBaseData);
    }

    void AISection::FixDown(void* lpBaseData)
    {
        if (mpaPortals != 0)
        {
            for (u8 i = 0; i < mu8NumPortals; ++i)
                mpaPortals[i].FixDown(lpBaseData);

            mpaPortals = rw::RwPtrSubtractBasePtr(mpaPortals, lpBaseData);
        }

        if (mpaNoGoLines != 0)
        {
            // DecFIGS AISectionsData.cpp:357 walks the lines before rebasing.
            for (u32 i = 0; i < muNumNoGoLines; ++i)
                mpaNoGoLines[i].FixDown();
            mpaNoGoLines = rw::RwPtrSubtractBasePtr(mpaNoGoLines, lpBaseData);
        }

        mpaCorners = rw::RwPtrSubtractBasePtr(mpaCorners, lpBaseData);
    }

    // 0x826771D0 -- the section's representative point: the mean of the four corner
    // positions in the ground plane, lifted to the height of portal 0.
    //
    // asm: the four corner X lanes are read at mpaCorners +0x00/+0x08/+0x10/+0x18 and the
    // four Z lanes at +0x04/+0x0C/+0x14/+0x1C -- i.e. an 8-BYTE corner stride, which is
    // what pins BrnAI::Vector2 as the packed 2-float type rather than the 16-byte SIMD
    // alias. The two sums are multiplied by 0.25 (the rodata quarter splat) and the Y lane
    // is taken verbatim from GetPortal(0)->GetPositionY(), so a section with no portals
    // fires GetPortal's own bounds assert -- reproduced by calling through GetPortal.
    Vector3 AISection::GetMiddle() const
    {
        const f32 lfSumX = mpaCorners[0].x + mpaCorners[1].x
                         + mpaCorners[2].x + mpaCorners[3].x;
        const f32 lfSumZ = mpaCorners[0].y + mpaCorners[1].y
                         + mpaCorners[2].y + mpaCorners[3].y;

        // The pooled literal 0.25f (ARTIST 0x82003F40) averages the four corners; w is left unwritten.
        Vector3 lMiddle;
        lMiddle.SetX(lfSumX * 0.25f);
        lMiddle.SetZ(lfSumZ * 0.25f);
        lMiddle.SetY(GetPortal(0)->GetPositionY());
        return lMiddle;
    }

    // 0x8230F5D0 -- return the luPortalIndex'th portal of this section.
    //
    // asm: lbz r11, 0x14(r27) reads mu8NumPortals (@+20); if luPortalIndex >= that it
    // fires the dev-assert, building the diagnostic with the StrStream operator<<(int)
    // overloads ("Trying to access portal " << index << " when only " << count <<
    // " available."). The hit path computes 20*index + *this == &mpaPortals[index]
    // (Portal is a 20-byte struct: slwi r11,r28,2 + add r28 + slwi 2 == *20). The
    // X360-baked d:\p4 path/line (AISectionsData.h:880, li r5,0x370) is kept on the
    // FireAssert call, matching the committed AISectionsResourceType::GetMiddle precedent.
    const Portal* AISection::GetPortal(u8 luPortalIndex) const
    {
        if (luPortalIndex >= mu8NumPortals)
        {
            // ARTIST holds the assert mutex while streaming into the shared message buffer.
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStream << "Trying to access portal " << static_cast<s32>(luPortalIndex)
                    << " when only " << static_cast<s32>(mu8NumPortals) << " available.";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION("..\\..\\..\\SharedClasses\\AI/AISectionsData.h", 880)); // ARTIST 0x8230F6AC
            CgsDev::Assert::EndAssert();
        }

        return &mpaPortals[luPortalIndex];
    }

    // @0x82677058 (DWARF AISectionsData.cpp:860): the point is inside when it is on the inner side of all four edges.
    bool AISection::IsInside(f32 lfX, f32 lfY) const
    {
        VecFloat lvPX(lfX);
        VecFloat lvPY(lfY);

        VecFloat lfAX(GetCornerX(KI_AI_SECTION_EDGES - 1));
        VecFloat lfAY(GetCornerZ(KI_AI_SECTION_EDGES - 1));

        for (s32 liCornerIndex = 0; liCornerIndex < KI_AI_SECTION_EDGES; ++liCornerIndex)
        {
            VecFloat lfBX(GetCornerX(liCornerIndex));
            VecFloat lfBY(GetCornerZ(liCornerIndex));

            VecFloat lfEdgeX  = lfBX - lfAX;
            VecFloat lfPointX = lvPX - lfAX;
            VecFloat lfEdgeY  = lfBY - lfAY;
            VecFloat lfPointY = lvPY - lfAY;

            if (lfEdgeX * lfPointY > lfEdgeY * lfPointX)
            {
                return false;
            }

            lfAX = lfBX;
            lfAY = lfBY;
        }

        return true;
    }

    // @0x826772A8 (DWARF AISectionsData.cpp:912): true when either end of the segment is inside, or when the segment C-D
    // meets an edge A-B: R is the parameter along the edge, S the one along the segment. ARTIST tests R in [0, 1] and
    // only S >= 0 (0x826774D4 / 0x826774EC / 0x8267752C).
    bool AISection::PassesThrough(rw::math::vpu::Vector2 lStartPos, rw::math::vpu::Vector2 lEndPos) const
    {
        if (IsInside(lStartPos.GetX(), lStartPos.GetY()))
        {
            return true;
        }
        if (IsInside(lEndPos.GetX(), lEndPos.GetY()))
        {
            return true;
        }

        VecFloat lfCX = lStartPos.GetX();
        VecFloat lfCY = lStartPos.GetY();

        VecFloat lfDX = lEndPos.GetX();
        VecFloat lfDY = lEndPos.GetY();

        VecFloat lfAX(GetCornerX(KI_AI_SECTION_EDGES - 1));
        VecFloat lfAY(GetCornerZ(KI_AI_SECTION_EDGES - 1));

        VecFloat lfBX;
        VecFloat lfBY;

        VecFloat lfR;
        VecFloat lfS;

        for (s32 liCornerIndex = 0; liCornerIndex < KI_AI_SECTION_EDGES; ++liCornerIndex)
        {
            lfBX = GetCornerX(liCornerIndex);
            lfBY = GetCornerZ(liCornerIndex);

            const VecFloat lfDenominator = (lfBX - lfAX) * (lfDY - lfCY) - (lfBY - lfAY) * (lfDX - lfCX);

            if (!rw::math::vpu::IsZero(lfDenominator))
            {
                lfR = ((lfAY - lfCY) * (lfDX - lfCX) - (lfAX - lfCX) * (lfDY - lfCY)) / lfDenominator;

                if (!(lfR < rw::math::vpu::GetVecFloat_Zero()) && !(lfR > rw::math::vpu::GetVecFloat_One()))
                {
                    lfS = ((lfAY - lfCY) * (lfBX - lfAX) - (lfAX - lfCX) * (lfBY - lfAY)) / lfDenominator;

                    if (!(lfS < rw::math::vpu::GetVecFloat_Zero()))
                    {
                        return true;
                    }
                }
            }

            lfAX = lfBX;
            lfAY = lfBY;
        }

        return false;
    }
}
