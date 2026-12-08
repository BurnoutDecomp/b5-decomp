// CgsCollisionUnity: one of ARTIST's unity translation units (DWARF compile unit CgsCollisionUnity.cpp),
// ARTIST 0x82810100-0x828149F8 (unity/UNITY_MAP.md link slot #37, between CgsAttribSysUnity and CgsContainersUnity).
// Each member also compiles on its own; this file holds only their includes.
// ARTIST's __FILE__ strings for the members read `d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\scenemanager\collision\...`
// (the includer's directory, lower-cased, plus the include text), so the members are included relative to this directory.
// Members: the six job descriptions and the collision batch, the collision generator, the primitive pair list builder and the
// pair list: ARTIST's range holds nothing else of SceneManager/Collision. The x360 split files follow the member whose
// functions they hold (CgsCollisionGenerator_LineStream.cpp and _CollideStreams.cpp hold functions of CgsCollisionGenerator.cpp).
// Order: ARTIST's address order of each member's first function (0x82810100 SphereListWithTriangleList, 0x82810198
// SphereListWithSphere, 0x82810278 PrimitiveListWithTriangleList, 0x828103E0 SweptSphereListWithTriangleList, 0x82810478
// PrimitivePairList, 0x82810508 CollisionBatch, 0x82810588 CollisionGenerator, 0x82812098 PrimitivePairListBuilder,
// 0x82812128 PrimitivePairList). ARTIST interleaves the generator's and the builder's functions (MSVC emits bottom-up over
// the call graph, each level in definition order); the member order is the include order, which the XDK's single-pass
// inliner follows.
// The two Geometric members sit before the generator: ARTIST's range holds Line::IsValid 0x82812370,
// TestAxisAlignedBoxAxisAlignedBox 0x82812460 and TestLineStartEndAxisAlignedBox 0x82812498 between the generator's functions,
// and DWARF homes them in Geometric/Primitives/CgsLine.cpp and Geometric/Intersection/CgsLineTests.cpp (the generator's
// CollideLineAgainstPolySoupList inlines CgsLineTests.cpp's bodies in the PS3 build), so both compile in this unit.

#include "ContactGenerator/JobDescription/CgsSphereListWithTriangleListJobDesc.cpp"
#include "ContactGenerator/JobDescription/CgsSphereListWithSphereListJobDesc.cpp"
#include "ContactGenerator/JobDescription/CgsPrimitiveListWithTriangleListJobDesc.cpp"
#include "ContactGenerator/JobDescription/CgsSweptSphereListWithTriangleListJobDesc.cpp"
#include "ContactGenerator/JobDescription/CgsPrimitivePairListJobDesc.cpp"
#include "ContactGenerator/CgsCollisionBatch.cpp"
#include "../../Geometric/Primitives/CgsLine.cpp"
#include "../../Geometric/Intersection/CgsLineTests.cpp"
#include "ContactGenerator/CgsCollisionGenerator.cpp"
#include "ContactGenerator/CgsCollisionGenerator_LineStream.cpp"      // holds functions of CgsCollisionGenerator.cpp (x360 tree split)
#include "ContactGenerator/CgsCollisionGenerator_CollideStreams.cpp"  // holds functions of CgsCollisionGenerator.cpp (x360 tree split)
#include "Primitives/CgsPrimitivePairListBuilder.cpp"
#include "Primitives/CgsPrimitivePairList.cpp"
