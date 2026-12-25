// CgsGeometricUnity: one of ARTIST's unity translation units (DWARF compile unit CgsGeometricUnity.cpp),
// ARTIST 0x82839550-0x82846524.
// Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820DFA30: ...gameshared\gameclasses\geometric\Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 12/16 transitions forward);
// first member: the one PS3's static constructor names (_GLOBAL__I_ of CgsGeometric::CubicSpline::BuildCatmullRom).

// The path this unit's copies of CgsPolygonSoupList.h's asserts carry (ARTIST 0x820DF728).
#define CGS_ARTIST_FILE_CGSPOLYGONSOUPLIST_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\primitives\\polygonsoup\\CgsPolygonSoupList.h"

#include "Intersection/CgsIntersectionPerfMon.cpp"  // PS3 B54E08 (RegisterPerformanceMonitors), ahead of the first anchor B54E0C
#include "Primitives/CgsHermiteSpline.cpp"  // ARTIST's first two start-up constants (0x82CD2CB0, 0x82CD2CB4)
#include "Primitives/CgsFrustum.cpp"
#include "Primitives/PolygonSoup/CgsPolygonSoupPoly.cpp"  // its five constants follow Frustum's (0x82CD2D00..0x82CD2D10)
#include "Primitives/PolygonSoup/CgsPolygonSoupVertex.cpp"  // 0x82CD2D14, 0x82CD2D18
#include "Primitives/PolygonSoup/CgsPolygonSoupList.cpp"
#include "Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap.cpp"
#include "Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap_Build.cpp"  // holds functions of CgsPolygonSoupListSpatialMap.cpp (x360 tree split)
#include "Primitives/PolygonSoup/CgsPolygonSoupListSpatialMap_Query.cpp"  // holds functions of CgsPolygonSoupListSpatialMap.cpp (x360 tree split)
#include "Intersection/CgsPolygonSoupTests.cpp"
#include "Intersection/CgsPolygonSoupTests_LineNearest.cpp"  // holds functions of CgsPolygonSoupTests.cpp (x360 tree split)
#include "Intersection/CgsTriangleSphere.cpp"
#include "Intersection/CgsTriangleBox.cpp"
#include "Primitives/PolygonSoup/CgsPolygonSoupListResourceType.cpp"
