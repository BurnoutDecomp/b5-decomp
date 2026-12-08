#include "GameShared/GameClasses/SceneManager/SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_CGSSPATIALPARTITION_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.cpp"
// CgsSceneManager::SpatialPartition member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. The partition owns a fixed pool of broad-phase entity
// links (X360 this + 0x80, 8-byte stride) and a parallel pool of bounding spheres
// (X360 this + 0x13900, 16-byte stride); both are named members here (see the header).

#define CGS_ARTIST_ASSERT_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\SpatialPartitionModule/SpatialPartitions/CgsSpatialPartition.h"

namespace CgsSceneManager
{

// 0x828BA3B0 -- AddEntity: fill the entity's pool record, then splice it into the
// broad-phase graph. The X360 passes this(r3) + lu16Id(r4) untouched into AllocEntity
// (sub_828B1078); on a successful allocation it dispatches the virtual
// AddEntityToGraph (vtable slot +0x38) with the same id. A null return trips the assert.
void SpatialPartition::AddEntity(u16 lu16Id, u32 lxTypeFlags, Vector3 lPosition, float32_t lfRadius)
{
    SpatialPartitionEntityNode* lpNewEntity =
        AllocEntity(lu16Id, lxTypeFlags, lPosition, lfRadius);

    if (lpNewEntity == 0)
    {
        CGS_ASSERT_AT(lpNewEntity != 0,
                   "lpNewEntity != NULL", CGS_ARTIST_ASSERT_FILE, 461);
    }
    else
    {
        AddEntityToGraph(lu16Id);
    }
}

// 0x828B1078 -- AllocEntity: stamp the entity's pool record. The record IS the pool
// slot at the caller-supplied index (the entity-manager slot the scene module just
// allocated -- the partition never picks an index of its own), so "allocate" here means
// "initialise": publish the entity-type mask (the word FrustumTestEntities masks the
// query flags against), park the intrusive chain link as unlinked, and write the
// bounding sphere into the parallel pool. Returns the record, or null when the index
// is out of range.
SpatialPartitionEntityNode*
SpatialPartition::AllocEntity(u16 lu16Index, u32 lx32EntityTypeFlags, Vector3 lPosition, float32_t lfRadius)
{
    // DWARF cpp:119 (local :123 lEntity). ARTIST 0x828B10A0..0x828B1150: ONE streamed assert (line 121: the id, " at ", the
    // position through operator<<(Vector3) 0x82203F70) and NO early return -- the body runs on after a failed check, addressing
    // the node by plain index (no header assert of GetEntity), one vector store for the sphere (Sphere::Set) and ONE word store
    // for the type mask (0x828B1188 `stw r26, 0(r3)`); the node address stays in r3 as the return value.
    CGS_ASSERT_STREAM_AT(lu16Index < KI_MAX_NUM_ENTITIES, "Out of bounds entity id: " << lu16Index << " at " << lPosition, CGS_ARTIST_CGSSPATIALPARTITION_FILE, 121);

    SpatialPartitionEntityNode& lEntity = maEntities[lu16Index];                                   // :123

    maEntityBoundingSpheres[lu16Index].Set(lPosition, VecFloat(lfRadius));
    lEntity->mxTypeFlags = lx32EntityTypeFlags;

    return &lEntity;
}

} // namespace CgsSceneManager
#undef CGS_ARTIST_ASSERT_FILE
