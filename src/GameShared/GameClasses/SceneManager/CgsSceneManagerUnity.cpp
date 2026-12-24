// CgsSceneManagerUnity: one of ARTIST's unity translation units (DWARF compile unit
// CgsSceneManagerUnity.cpp), ARTIST 0x828AA630-0x828D602C.
// Each member also compiles on its own; this file holds only their includes.
// Include form: as ARTIST's other unity TUs' __FILE__ strings show (relative to this directory).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 63/71 transitions forward); first member: the one PS3's static
// constructor names (_GLOBAL__I_). x360 split files follow the member whose functions they hold;
// files marked "in range" have non-template functions inside ARTIST's range but no __FILE__ string.

// ARTIST 0x828B7B98 (ResourcePtr<CollisionMeshData>::operator->) loads the GameShared-relative CgsResourcePtr.h path (0x82007258).
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "CgsEntityManager.cpp"
#include "CgsSceneManagerBridgeFunctions.cpp"
#include "CgsSceneManagerModule.cpp"
#include "CgsSceneManagerModuleIO.cpp"
#include "CgsSceneManagerIO_InputBuffer_Query.cpp"  // holds functions of CgsSceneManagerModuleIO.cpp (x360 tree split)
#include "CgsSceneManagerIO_InputBuffer_Update.cpp"  // holds functions of CgsSceneManagerModuleIO.cpp (x360 tree split)
#include "CgsSceneManagerIO_SceneUpdate.cpp"  // holds functions of CgsSceneManagerModuleIO.cpp (x360 tree split)
#include "CgsSceneManagerIO_TriangleCollisionQueues.cpp"  // holds functions of CgsSceneManagerModuleIO.cpp (x360 tree split)
#include "CgsVolumeManager.cpp"
#include "CgsVolumeStore.cpp"  // in range, 0x828B8EA0
#include "FineIntersectionTestModule/CgsFineIntersectionTestModule.cpp"
#include "FineIntersectionTestModule/CgsFineIntersectionTestModuleIO.cpp"  // in range, 0x828B09E0
#include "SpatialPartitionModule/CgsSpatialPartitionManager.cpp"
#include "SpatialPartitionModule/CgsSpatialPartitionManagerIO.cpp"
#include "SpatialPartitionModule/CgsJobCoarseResultBuffer.cpp"
#include "SpatialPartitionModule/CgsCoarseQueryResultBuffer.cpp"  // in range, 0x828AD8E0
#include "SpatialPartitionModule/SpatialPartitions/CgsLooseOctree.cpp"
#include "SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.cpp"  // in range, 0x828B1078
#include "CacheManager/CgsTriangleCacheManager.cpp"
#include "CacheManager/CgsTriangleCacheManager_Events.cpp"  // holds functions of CgsTriangleCacheManager.cpp (x360 tree split)
#include "CacheManager/CgsTriangleCacheManager_Update.cpp"  // holds functions of CgsTriangleCacheManager.cpp (x360 tree split)
#include "CacheManager/CgsCachedTriangleList.cpp"  // in range, 0x828BE520
#include "TriangleCollision/CgsTriangleCollisionManager.cpp"
#include "TriangleCollision/CgsTriangleCollisionDebugComponent.cpp"
#include "ContactGen/CgsContactGenerator.cpp"  // its five jobs are the unit's last start-up constant (0x82CD2FA4)
#include "ContactGen/CgsIntervalList.cpp"
#include "ContactGen/CgsIntervalStack.cpp"  // in range, 0x828B8C60
#include "ContactGen/CgsOverlapCullingModule.cpp"
#include "ContactGen/CgsOverlapCullingModuleIO.cpp"
#include "ContactGen/CgsOverlapGenerationModule.cpp"
#include "ContactGen/CgsOverlapGenerationModuleIO_InputBuffer.cpp"  // DWARF member ContactGen/CgsOverlapGenerationModuleIO.cpp
#include "ContactGen/CgsOverlapGenerationModuleIO_OutputBuffer.cpp"  // holds functions of the same member (x360 tree split)
#include "ContactGen/CgsSceneSweeper.cpp"
#include "CgsSceneManagerDebugComponent.cpp"
#include "Zones/ZoneList.cpp"
#include "ContactGen/CgsSceneSweeperDebugComponent.cpp"
#include "Zones/Resources/ZoneListResourceType.cpp"
#include "Zones/Zone.cpp"
