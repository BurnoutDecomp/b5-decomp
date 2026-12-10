#ifndef CGS_INTERSECTION_PERF_MON_H
#define CGS_INTERSECTION_PERF_MON_H

namespace CgsGeometric
{
    // DWARF CgsIntersectionPerfMon.h:67. The struct's monitor handles (_miPerfMonExtractTriangles ..
    // _miPerfMonLTNTestTriangles_Pack, h:69..:90) are not read by any ARTIST function, so only the
    // registration entry point exists here: its body is empty on X360 (DWARF CgsIntersectionPerfMon.cpp:54;
    // the PS3 body is a bare return), and ARTIST's one caller, TriangleCollisionDebugComponent::Construct
    // 0x828B355C, calls the shared empty body at 0x8284CB38.
    struct PolygonSoupTestPerformance
    {
        static void RegisterPerformanceMonitors();
    };
}

#endif
