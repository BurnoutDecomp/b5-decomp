#ifndef CGS_LINE_H
#define CGS_LINE_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 (rw::math::vpu::Vector3)

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsLine.h
//
// CgsGeometric::Line -- a geometric line segment: two Vector3 endpoints. DWARF CgsLine.h:44: private Vector3 mStart (:70) and mEnd (:71); public
// Set (:50), SetStart (:54), SetEnd (:58), GetStart (:61), GetEnd (:64) and IsValid (:67). ARTIST keeps one out-of-line copy of IsValid
// (CgsGeometric::Line::IsValid 0x82812370: the two endpoints' rw::math::vpu::IsValid, each the three-lane vcmpeqfp self-compare) and expands the
// others at every caller; the PS3 line table puts Set's two stores at CgsLine.h:82 / :83 (the handlers' `lLine.Set(start, end)`).
// sizeof == 32: mStart at +0x00, mEnd at +0x10.
// ============================================================================

namespace CgsGeometric
{
    struct Line
    {
        void Set(Vector3 lStart, Vector3 lEnd);   // h:50, body below (:82 / :83)
        void SetStart(Vector3 lStart) { mStart = lStart; }   // h:54
        void SetEnd(Vector3 lEnd) { mEnd = lEnd; }           // h:58
        Vector3 GetStart() const { return mStart; }          // h:61
        Vector3 GetEnd() const { return mEnd; }              // h:64

        // True iff both endpoints are valid (not NaN). Out of line: CgsLine.cpp.
        bool IsValid() const;                                // h:67

    private:
        Vector3 mStart;   // h:70, +0x00
        Vector3 mEnd;     // h:71, +0x10
    };

    inline void Line::Set(Vector3 lStart, Vector3 lEnd)
    {
        mStart = lStart;   // h:82
        mEnd = lEnd;       // h:83
    }
}

#endif // CGS_LINE_H
