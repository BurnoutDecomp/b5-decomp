// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. ObjectPool<SceneManagerEntity,10000,int>::operator[] 0x828B6C08): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "GameShared/GameClasses/Development/CgsStrStream.h"
// The start-up constants of these three open the unit in this order (ARTIST 0x82CD2F70..0x82CD2F88).
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerTypes.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsDefaultValues.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityManager.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/SceneManager/CgsVolumeManager.h"   // VolumeManager::GetVolumeIndexByID
#include "GameShared/GameClasses/SceneManager/CgsVolumeStore.h"     // KI_INVALID_VOLUME_INDEX
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"   // DebugRenderVolume
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "vendor/renderware/collision/CollisionVolume.hpp"
#include "vendor/renderware/collision/CapsuleVolume.hpp"
#include "rw/math/vpu/matrix44affine_operation.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityManager.cpp"
#define CGS_ARTIST_FILE_CGSENTITYMANAGER_H "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityManager.h"
#define CGS_ARTIST_ENTITY_MANAGER_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityManager.h"
#define KAC_ENTITY_MANAGER_ARTIST_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\CgsEntityManager.h"
// CgsSceneManager::EntityManager -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (DWARF primary file
// GameShared/GameClasses/SceneManager/CgsEntityManager.cpp):
//   EntityManager::Prepare                       @0x828C5FC8
//   EntityManager::AddEntity                     @0x828C6090
//   EntityManager::RemoveEntity                  @0x828CD6F8
//   EntityManager::GetFirstEntityVolumeInstance  @0x828C5DC0
//   EntityManager::GetVolumeInstanceIdByIndex    @0x828B9E10
//   EntityManager::SetVolumeForCollision         @0x828CD658
//   EntityManager::SetVolumeForCollisionByIndex  @0x828B9E80
//   EntityManager::SetVolumeInstanceTransform    @0x828CD580
//   EntityManager::SetVolumePadding              @0x828BA088
//
// ADDED 2026-08-18, wave Q5 cluster A2 (the scene-collision middle) -- the volume
// half, i.e. everything between "a prop/car posted AddVolumeInstance" and "the
// broad phase can see a VolumeInstance":
//   EntityManager::AddVolumeInstance             @0x828CD790  (cpp:189)
//   EntityManager::AddVolumeInstanceToEntity     (inlined @0x828CD930; cpp:274)
//   EntityManager::RemoveVolumeInstanceFromEntity@0x828BA180  (cpp:299)
//   EntityManager::GetVolumeInstanceIndexByID    @0x828CD4B8  (h:324)
//   EntityManager::GetVolumeInstance const       @0x828B9F28  (h:488/493)
//   EntityManager::GetVolumeInstance non-const   @0x828B9FD8  (h:518/523)
//
// ADDED 2026-08-19, wave Q5 cluster RMLEG -- the REMOVAL half (the console inlined every
// one of these, so none has an X360 address of its own; each cites the inline expansions
// it was recovered from in its own banner):
//   EntityManager::RemoveVolumeInstance          (DWARF h:120; inlined @0x828D21C4..0x828D21EC)
//   EntityManager::RemoveVolumeInstanceByIndex   (DWARF h:126; inlined @0x828CDA30..0x828CDA48)
//   EntityManager::GetFirstEntityIndex           (DWARF h:216; pool scan @0x828CDA94)
//   EntityManager::GetNextEntityIndex            (DWARF h:220; pool scan @0x828CDB64)
//
// Asm walk: the two ObjectPool Clear instantiations are real X360 symbols
// (SceneManagerEntity<10000> at this+0, VolumeInstance<5048> at this+0x27600);
// the two IndexedHashTable Clears are inlined bucket loops (541 bins @+0xE7840
// over the shared element array @+0xCA380, then 509 bins @+0x123B20 over
// +0xE91A0), each ending in the one-byte constructed flag; return true.
//
// CONST/NON-CONST DISAMBIGUATION (used throughout below). The X360 export truncates
// the two ObjectPool::operator[] instantiations to distinct symbols, and which one a
// body calls tells us its own constness:
//   VolumeInstance pool: @0x828B71E8 = const operator[], @0x828B7348 = non-const
//   SceneManagerEntity pool: `CgsSceneManager::Scen` = const, `..::SceneManag` @0x828B6D70
//                            = non-const.
// So 0x828B9F28 (calls 0x828B71E8, and is itself called from the const
// GetFirstEntityVolumeInstance @0x828C5E58) is the CONST GetVolumeInstance overload and
// 0x828B9FD8 (calls 0x828B7348) is the non-const one -- which also matches the console's
// own definition-line order, CgsEntityManager.h:488 (DWARF h:175, const) before :518
// (DWARF h:180, non-const).

namespace CgsSceneManager
{

// DWARF CgsEntityManager.cpp:27. 0.5f at 0x820F2708, the first scalar of this unit's own run, in front of CgsLooseOctree.cpp's
// KF_NODE_HEIGHT_OFFSET (0x820F2718): the unit's other 0.5f reads (0x828AAAD4, 0x828BB29C, 0x828BBE40) load this one.
const f32 KF_CAPSULE_RENDER_SPHERE_DISTANCE = 0.5f;

// ===========================================================================
// EntityManager::Construct   (DWARF body CgsEntityManager.cpp:51)
//
// NO X360 SYMBOL: the console folds this into SceneManagerModule::Construct, so it
// is DWARF-derived, not asm-derived. The DWARF call list for cpp:51 is exactly the
// two pooled members' lifecycle-Construct (`ObjectPool<SceneManagerEntity,10000,
// int32_t>::Construct` + `ObjectPool<VolumeInstance,5048,int32_t>::Construct`), and
// the sole parameter is named lpVolumeManager against the sole pointer member
// mpVolumeManager (h:248) -- that binding is the only reason the parameter exists.
//
// Called from SceneManagerModule::Construct's cascade (CgsSceneManagerModule.cpp:
// `mEntityManager.Construct(&mVolumeManager)`).
// ===========================================================================
void EntityManager::Construct(VolumeManager* lpVolumeManager)
{
    // The binding store follows both pool constructs in ARTIST (0x828D0A3C `stwx` after the memsets at 0x828D0A14 / 0x828D0A28).
    mEntityPool.Construct();
    mVolumeInstancePool.Construct();
    mpVolumeManager = lpVolumeManager;
}

// @ 0x828C5FC8
bool EntityManager::Prepare()
{
    mEntityPool.Clear();
    mVolumeInstancePool.Clear();

    mEntityIdToIndex.Init(maEntityIdHashElements);
    mVolumeInstanceIdToIndex.Init(maVolumeInstanceIdHashElements);

    return true;
}

// @ 0x828C5DC0 -- const per DWARF h:189 AND per the asm: it reaches the entity pool
// through the CONST operator[] (`CgsSceneManager::Scen`) and forwards to the CONST
// GetVolumeInstance @0x828B9F28.
const VolumeInstance* EntityManager::GetFirstEntityVolumeInstance(
    u16 lu16EntityIndex, s32* lpiFirstVolumeInstanceIndex) const
{
    CGS_ASSERT_AT(static_cast<s32>(lu16EntityIndex) < KI_MAX_NUM_ENTITIES,
                  "(int32_t)lu16EntityIndex < KI_MAX_NUM_ENTITIES", KAC_ENTITY_MANAGER_ARTIST_HEADER, 439);
    CGS_ASSERT_AT(mEntityPool.IsObjectAllocated(lu16EntityIndex),
                  "mEntityPool.IsObjectAllocated( lu16EntityIndex )", KAC_ENTITY_MANAGER_ARTIST_HEADER, 440);

    const s32 liFirstVolumeInstance = mEntityPool[lu16EntityIndex].miFirstVolumeInstance;
    if (lpiFirstVolumeInstanceIndex != NULL)
    {
        *lpiFirstVolumeInstanceIndex = liFirstVolumeInstance;
    }

    return GetVolumeInstance(liFirstVolumeInstance);
}

// ===========================================================================
// EntityManager::GetVolumeInstanceIndexByID @ 0x828CD4B8
//
// The console emits this from CgsEntityManager.h:324 (the assert's baked file/line),
// i.e. it is an out-of-class inline in the header; bodied in the .cpp here so exactly
// one definition emits across the ~15 includers.
//
// Asm: `IndexedHashTable<VolumeInstanceId,u32,509>::Get(&mVolumeInstanceIdToIndex, id)`
// (the truncated symbol `i` @0x828CBF18, which itself asserts mbInitialised and then
// returns node+8 == &element.mValue), then `lwz r3,0(r3)` -- the stored pool index.
// The miss arm streams "Volume instance not found: " << id into the assert buffer and
// returns -1 (`li r3,-1` @0x828CD568).
// ===========================================================================
s32 EntityManager::GetVolumeInstanceIndexByID(VolumeInstanceId lVolumeInstanceId) const
{
    const u32* lpuIndex = mVolumeInstanceIdToIndex.Get(lVolumeInstanceId);
    if (lpuIndex == NULL)
    {
        CgsDev::Assert::BeginAssert();
        CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
        lMessage << "Volume instance not found: ";
        lMessage << CgsDev::E_PRINTMODE_HEX << lVolumeInstanceId.muId;
        CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                                  CGS_ASSERT_LOCATION(KAC_ENTITY_MANAGER_ARTIST_HEADER, 324));
        CgsDev::Assert::EndAssert();
        return KI_INVALID_VOLUME_INSTANCE_INDEX;
    }
    return static_cast<s32>(*lpuIndex);
}

// ===========================================================================
// EntityManager::GetVolumeInstance -- const @ 0x828B9F28 (h:488/493),
//                                     non-const @ 0x828B9FD8 (h:518/523)
//
// Both bodies are the same four steps, in this order (the branch order is
// load-bearing: the -1 early-out is BETWEEN the two asserts, so an invalid index
// returns NULL quietly while a merely-negative one trips "liViIndex >= 0"):
//     assert( liViIndex < KI_MAX_NUM_VOLUME_INSTANCES );   // blt @0x828B9F48
//     if ( liViIndex == -1 ) return NULL;                  // beq @0x828B9F6C
//     assert( liViIndex >= 0 );                            // bge @0x828B9F80
//     if ( !mVolumeInstancePool.IsObjectAllocated(liViIndex) ) return NULL;
//     return &mVolumeInstancePool[liViIndex];
// ===========================================================================
const VolumeInstance* EntityManager::GetVolumeInstance(s32 liViIndex) const
{
    CGS_ASSERT_AT(liViIndex < KI_MAX_NUM_VOLUME_INSTANCES,
               "liViIndex < KI_MAX_NUM_VOLUME_INSTANCES", KAC_ENTITY_MANAGER_ARTIST_HEADER, 488);

    if (liViIndex == KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        return NULL;
    }

    CGS_ASSERT_AT(liViIndex >= 0, "liViIndex >= 0", KAC_ENTITY_MANAGER_ARTIST_HEADER, 493);

    if (!mVolumeInstancePool.IsObjectAllocated(liViIndex))
    {
        return NULL;
    }

    return &mVolumeInstancePool[liViIndex];
}

VolumeInstance* EntityManager::GetVolumeInstance(s32 liViIndex)
{
    CGS_ASSERT_AT(liViIndex < KI_MAX_NUM_VOLUME_INSTANCES,
                  "liViIndex < KI_MAX_NUM_VOLUME_INSTANCES", KAC_ENTITY_MANAGER_ARTIST_HEADER, 518);

    if (liViIndex == KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        return NULL;
    }

    CGS_ASSERT_AT(liViIndex >= 0, "liViIndex >= 0", KAC_ENTITY_MANAGER_ARTIST_HEADER, 523);

    if (!mVolumeInstancePool.IsObjectAllocated(liViIndex))
    {
        return NULL;
    }

    return &mVolumeInstancePool[liViIndex];
}

// @ 0x828CD658 -- DWARF h:165 returns void; the Hex-Rays `_DWORD *result` is just the
// pool pointer left in r3 by the tail (the asm never builds a return value, and the
// miss arm falls straight out of CgsDev::Assert::EndAssert).
void EntityManager::SetVolumeForCollision(VolumeInstanceId lVolumeInstanceId, bool lbCollidable)
{
    int32_t liIndex = GetVolumeInstanceIndexByID(lVolumeInstanceId);
    if (liIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        mVolumeInstancePool[liIndex].SetCollidable(lbCollidable);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", CGS_ARTIST_FILE_CGSENTITYMANAGER_H, 403);
    }
}

// @ 0x828B9E80 -- the by-index twin (no id lookup; -1 is the only rejected input).
void EntityManager::SetVolumeForCollisionByIndex(int32_t liVolumeIndex, bool lbCollidable)
{
    if (liVolumeIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        mVolumeInstancePool[liVolumeIndex].SetCollidable(lbCollidable);
    }
    else
    {
        CGS_FAIL_AT("Volume instance not found", CGS_ARTIST_FILE_CGSENTITYMANAGER_H, 418);
    }
}

// @ 0x828CD580
Vector3 EntityManager::SetVolumeInstanceTransform(VolumeInstanceId lVolumeInstanceId,
                                                  const Matrix44Affine& lTransform)
{
    Vector3 lDisp;

    int32_t liIndex = GetVolumeInstanceIndexByID(lVolumeInstanceId);
    if (liIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        // Movement delta (new translation - old translation) computed BEFORE the
        // world transform is overwritten: ARTIST 0x828CD5E8 `vsubfp128 v127, v13, v0` of the two +0x30
        // rows, with a second pool lookup (0x828CD5EC) for the transform store.
        lDisp = lTransform.Pos() - mVolumeInstancePool[liIndex].mWorldSpaceTransform.Pos();
        mVolumeInstancePool[liIndex].mWorldSpaceTransform = lTransform;
    }
    else
    {
        lDisp.SetZero();
        CGS_FAIL_AT("Volume instance not found", CGS_ARTIST_FILE_CGSENTITYMANAGER_H, 377);
    }

    return lDisp;
}

// ===========================================================================
// EntityManager::AddEntity @ 0x828C6090
//
// Pop a slot out of mEntityPool, stamp the entity record ({ mUserID = the public
// id, mu16NumVolumeInstances = 0, miFirstVolumeInstance = -1 } -- the X360 store
// order is id / count / first), then publish the slot in the id->index table by
// filling the shared hash element at the SAME index (element stride 12 on the X360:
// `12 * (index + 69024) + this`, i.e. &maEntityIdHashElements[index], key then value)
// and inserting it. Returns the slot index, or KU16_INVALID_ENTITY_INDEX when the
// pool is exhausted.
// ===========================================================================
u16 EntityManager::AddEntity(EntityId lEntityId)
{
    const s32 liIndex = mEntityPool.AllocateObject();

    // ARTIST 0x828C60D8 (line 133): the streamed form, index then the public id (0x821F0E50 s32, 0x821F0EC8 u32).
    CGS_ASSERT_STREAM_AT(liIndex < KI_MAX_NUM_ENTITIES, "Out of bounds index coming back from EntityPool.AllocateObject: " << liIndex << " (for entity " << lEntityId << ")", CGS_ARTIST_FILE, 133);

    if (liIndex != -1)
    {
        SceneManagerEntity* lpEntity = &mEntityPool[liIndex];
        lpEntity->mUserID                = lEntityId;
        lpEntity->mu16NumVolumeInstances = 0;
        lpEntity->miFirstVolumeInstance  = KI_INVALID_VOLUME_INSTANCE_INDEX;

        maEntityIdHashElements[liIndex].Set(lEntityId, static_cast<u16>(liIndex));
        mEntityIdToIndex.Insert(&maEntityIdHashElements[liIndex]);
    }
    else
    {
        // ARTIST 0x828C61DC (line 146): out of line after the success path. The id prints through the print-mode store
        // (0x828C6238 `stw 2, 4(stream)`, E_PRINTMODE_HEXONCE) and the count is the pool's used slots (0x828C61F4..0x828C6220:
        // `lwzx +0x27100 ; subfic 0x2710`, N less the free counter).
        CGS_FAIL_STREAM_AT("Failed to allocate entity " << CgsDev::E_PRINTMODE_HEXONCE << "0x" << lEntityId << " Num entities in system =" << mEntityPool.GetNumAllocatedSlots() << "\n", CGS_ARTIST_FILE, 146);
    }

    return static_cast<u16>(liIndex);   // 0x828C61D0 / 0x828C62B4 `clrlwi r3, r31, 16` on both exits (0xFFFF when the pool is exhausted)
}

// ===========================================================================
// EntityManager::RemoveEntity @ 0x828CD6F8
//
// Drop the slot's id->index entry (keyed on the record's own mUserID) and hand the
// slot back to the pool.
// ===========================================================================
void EntityManager::RemoveEntity(u16 lu16Index)
{
    CGS_ASSERT_AT(mEntityPool.IsObjectAllocated(lu16Index),
                  "mEntityPool.IsObjectAllocated( (int32_t)lu16Index )", CGS_ARTIST_FILE, 166);
    mEntityIdToIndex.Remove(mEntityPool[lu16Index].mUserID);
    mEntityPool.FreeObject(lu16Index);
}

bool EntityManager::IsEntityIndexAllocated(u16 lu16Index) const
{
    return static_cast<s32>(lu16Index) < KI_MAX_NUM_ENTITIES
        && mEntityPool.IsObjectAllocated(lu16Index);
}

// GetEntityIndexByID (DWARF CgsEntityManager.h:90, uint16_t) is header-inline: it is defined in CgsEntityManager.h.

// @ 0x828BA088 -- DWARF h:132 returns void (the X360 leaves the pool pointer in r3
// after the padding store; nothing consumes it). Its asserts name CgsEntityManager.h
// 548-551 (string 0x820F5030): the header-inline body, emitted out of line.
void EntityManager::SetVolumePadding(s32 liIndex, Vector3 lPadding)
{
    CGS_ASSERT_AT(liIndex < KI_MAX_NUM_VOLUME_INSTANCES,
                  "liIndex < KI_MAX_NUM_VOLUME_INSTANCES", CGS_ARTIST_ENTITY_MANAGER_HEADER, 548);
    CGS_ASSERT_AT(liIndex != KI_INVALID_VOLUME_INSTANCE_INDEX,
                  "liIndex != KI_INVALID_VOLUME_INSTANCE_INDEX", CGS_ARTIST_ENTITY_MANAGER_HEADER, 549);
    CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_ENTITY_MANAGER_HEADER, 550);
    CGS_ASSERT_AT(mVolumeInstancePool.IsObjectAllocated(liIndex),
                  "mVolumeInstancePool.IsObjectAllocated( liIndex )", CGS_ARTIST_ENTITY_MANAGER_HEADER, 551);

    mVolumeInstancePool[liIndex].mPadding = lPadding;
}

// ===========================================================================
// EntityManager::AddVolumeInstance @ 0x828CD790   (DWARF body CgsEntityManager.cpp:189)
//
// THE SCENE-SIDE SEAT OF InSceneUpdateInterface::AddVolumeInstance. Until this
// landed, an AddVolumeInstance event drained into nothing: no VolumeInstance record
// ever existed, so the sweeper had no objects and the culler had no pairs -- which is
// why a car could not hit a prop.
//
// Asm spine (r3 = this, r4 = the 64-bit VolumeInstanceId, r5 = the 64-bit VolumeId,
// r6 = &transform; the id and the volume id each occupy ONE 64-bit GPR -- they are
// passed BY VALUE, matching DWARF h:115):
//
//   0x828CD7B8  VolumeInstance<5048,int>::AllocateObject(&mVolumeInstancePool)
//   0x828CD7C4  if (== -1) -> 0x828CD970: assert "liVolumeInstanceIndex != -1"
//                             (CgsEntityManager.cpp:218) and return -1
//   0x828CD7D0  lpVolumeInstance = &mVolumeInstancePool[liVolumeInstanceIndex]   (cpp:194)
//   0x828CD7D8  srdi r11,r27,32   -- the id's embedded 32-bit entity word         (cpp:196)
//   0x828CD7E8  IndexedHashTable<EntityId,u16,541>::Get(&mEntityIdToIndex, thatWord)
//                 -> lu16EntityIndex, or the `li r26,-1` default == 0xFFFF        (cpp:197)
//   0x828CD808  lwzx  mpVolumeManager (this+0x125300)
//   0x828CD814  IndexedHashTable<VolumeId,u32,227>::Get(&mpVolumeManager->mVolumeIdToIndex,
//                 lVolumeId) -> liVolumeIndex, or -1                              (cpp:198)
//                 == VolumeManager::GetVolumeIndexByID, inlined here.
//   0x828CD83C  assert "liVolumeIndex != KI_INVALID_VOLUME_INDEX"                 (cpp:200)
//   0x828CD864  assert "lu16EntityIndex != KU16_INVALID_ENTITY_INDEX"             (cpp:201)
//   0x828CD884  std  id,0x50 / sth entityIdx,0x64 / stw -1,0x60 / 4x stvx transform
//               / stw volIdx,0x5C / stb flags&0xFC,0x6A / stvx zero,0x40
//   0x828CD91C  maVolumeInstanceIdHashElements[idx].Set(id, idx)  (std key,0(e); stw val,8(e))
//   0x828CD924  mVolumeInstanceIdToIndex.Insert(&that element)
//   0x828CD930..0x828CD964  AddVolumeInstanceToEntity(lu16EntityIndex, idx), inlined
//   returns liVolumeInstanceIndex.
//
// The `stb r7 & 0xFC` at 0x828CD8F0 clears mx8Flags bits 0 and 1 in one store; DWARF
// lists the two calls it folds, VolumeInstance::SetCollidable then ::SetCached, so
// they are spelled out here. The padding lane is built from flt_82001CC0 x3 plus a
// zero word (0x828CD8E4/0x828CD8EC/0x828CD8F4/0x828CD8F8) -- Hex-Rays resolves that
// constant to 0.0f, i.e. the zero vector, which is SetZero() here.
// ===========================================================================
s32 EntityManager::AddVolumeInstance(VolumeInstanceId lVolumeInstanceId,
                                     VolumeId lVolumeId,
                                     const Matrix44Affine& lrTransform)
{
    const s32 liVolumeInstanceIndex = mVolumeInstancePool.AllocateObject();   // cpp:191
    if (liVolumeInstanceIndex != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        VolumeInstance& lrVolumeInstance = mVolumeInstancePool[liVolumeInstanceIndex];  // cpp:194

        // cpp:196 -- the entity that owns this placement is named INSIDE the id: its
        // embedded 32-bit EntityId word sits at bit KU_ENTITY_ID_START_INDEX (32).
        // DWARF calls VolumeInstanceId::GetEntityId() here; that accessor does not exist
        // yet in CgsVolumeInstanceId.h (owned by another cluster), so the same shift is
        // spelled through that type's own named constant -- NOT a raw offset poke.
        const EntityId lEntityId(
            static_cast<u32>(lVolumeInstanceId.muId >> VolumeInstanceId::KU_ENTITY_ID_START_INDEX));

        // cpp:197 -- absent is KU16_INVALID_ENTITY_INDEX (the inlined lookup's `li r26,-1` / `lhz r26,0(r3)`).
        const u16 lu16EntityIndex = GetEntityIndexByID(lEntityId);

        // cpp:198 -- the VolumeManager pool index for this volume id.
        const s32 liVolumeIndex = mpVolumeManager->GetVolumeIndexByID(lVolumeId);

        CGS_ASSERT_AT(liVolumeIndex != KI_INVALID_VOLUME_INDEX,
                   "liVolumeIndex != KI_INVALID_VOLUME_INDEX", CGS_ARTIST_FILE, 200);                  // cpp:200
        CGS_ASSERT_AT(lu16EntityIndex != KU16_INVALID_ENTITY_INDEX,
                   "lu16EntityIndex != KU16_INVALID_ENTITY_INDEX", CGS_ARTIST_FILE, 201);              // cpp:201

        lrVolumeInstance.mUserID                     = lVolumeInstanceId;
        lrVolumeInstance.mu16EntityIndex             = lu16EntityIndex;
        lrVolumeInstance.miNextEntityVolumeInstance  = KI_INVALID_VOLUME_INSTANCE_INDEX;
        // PS3 line table: :203 id, :204 entity index, :205 next, :207 volume index, :208 / :209 the two flag setters,
        // :210 the padding vector; ARTIST 0x828CD884..0x828CD914 stores the transform's four rows right after :205.
        lrVolumeInstance.mWorldSpaceTransform        = lrTransform;
        lrVolumeInstance.miVolumeIndex               = liVolumeIndex;
        lrVolumeInstance.SetCollidable(false);
        lrVolumeInstance.SetCached(false);
        lrVolumeInstance.mPadding                    = rw::math::vpu::Vector3(0.0f, 0.0f, 0.0f);

        // Publish the slot in the id->index table through the shared element array (the
        // element index IS the pool index, exactly as AddEntity does on the other table).
        maVolumeInstanceIdHashElements[liVolumeInstanceIndex].Set(
            lVolumeInstanceId, static_cast<u32>(liVolumeInstanceIndex));
        mVolumeInstanceIdToIndex.Insert(&maVolumeInstanceIdHashElements[liVolumeInstanceIndex]);

        AddVolumeInstanceToEntity(lu16EntityIndex, liVolumeInstanceIndex);
    }
    else
    {
        CGS_FAIL_AT("liVolumeInstanceIndex != -1", CGS_ARTIST_FILE, 218);                    // cpp:218
    }

    return liVolumeInstanceIndex;
}

// ===========================================================================
// EntityManager::AddVolumeInstanceToEntity   (DWARF h:227, body CgsEntityManager.cpp:274)
//
// Push the new slot onto the HEAD of the entity's singly-linked instance chain:
//   0x828CD944  liOldFirstVI = lpEntity->miFirstVolumeInstance          (cpp:280)
//   0x828CD94C  lpEntity->miFirstVolumeInstance = liVolumeInstanceIndex
//   0x828CD954  lpVolumeInstance->mu16EntityIndex = lu16EntityIndex
//   0x828CD958  lpVolumeInstance->miNextEntityVolumeInstance = liOldFirstVI
//   0x828CD95C  ++lpEntity->mu16NumVolumeInstances
// Fully inlined into AddVolumeInstance on the X360 (no standalone symbol); DWARF
// declares it and names the two BitArray::IsBitSet probes that are the two pools'
// operator[] slot-allocated tripwires.
// ===========================================================================
void EntityManager::AddVolumeInstanceToEntity(u16 lu16EntityIndex, s32 liVolumeInstanceIndex)
{
    SceneManagerEntity& lrEntity = mEntityPool[lu16EntityIndex];                     // cpp:276
    VolumeInstance& lrVolumeInstance = mVolumeInstancePool[liVolumeInstanceIndex];   // cpp:277

    const s32 liOldFirstVI = lrEntity.miFirstVolumeInstance;                         // cpp:280
    lrEntity.miFirstVolumeInstance = liVolumeInstanceIndex;

    lrVolumeInstance.mu16EntityIndex            = lu16EntityIndex;
    lrVolumeInstance.miNextEntityVolumeInstance = liOldFirstVI;

    ++lrEntity.mu16NumVolumeInstances;
}

// ===========================================================================
// EntityManager::RemoveVolumeInstanceFromEntity @ 0x828BA180
//                                              (DWARF h:231, body CgsEntityManager.cpp:299)
//
// Unlink one volume-instance slot from its owning entity's chain. The owner is read
// off the record itself (mu16EntityIndex), so the caller only supplies the slot index.
//
//   0x828BA1A0  lpVolumeInstance = &mVolumeInstancePool[liVolumeInstanceIndex]  (cpp:301)
//   0x828BA1B0  lpEntity = &mEntityPool[lpVolumeInstance->mu16EntityIndex]      (cpp:302)
//   0x828BA1C8  assert "lpEntity->mu16NumVolumeInstances > 0"                   (cpp:304)
//   0x828BA1E8  liCurrentVI = lpEntity->miFirstVolumeInstance                   (cpp:307)
//   0x828BA1F0  HEAD CASE: chain head is the slot -> relink the head, --count, return
//   0x828BA21C  WALK: lpCurrentVolumeInstance = &mVolumeInstancePool[liCurrentVI] (cpp:319)
//               if its ->miNextEntityVolumeInstance is the slot: splice it out,
//               --count, return; if that next is -1: fall out to the miss assert.
//   0x828BA238  assert "Entity does not contain the specified volume instance"  (cpp:329)
//
// (The `addis r11,r11,1 ; addi r11,r11,-1` pairs at 0x828BA1FC / 0x828BA268 are the
// compiler's 0x10000-1 form of a 16-bit decrement -- only the low halfword is stored
// back, so they are plain `--count`.)
// ===========================================================================
void EntityManager::RemoveVolumeInstanceFromEntity(s32 liVolumeInstanceIndex)
{
    VolumeInstance& lrVolumeInstance = mVolumeInstancePool[liVolumeInstanceIndex];   // cpp:301
    SceneManagerEntity& lrEntity = mEntityPool[lrVolumeInstance.mu16EntityIndex];    // cpp:302

    // ARTIST assertion at 0x828BA1D4.
    CGS_ASSERT_AT(lrEntity.mu16NumVolumeInstances > 0,
        "lpEntity->mu16NumVolumeInstances > 0",
        CGS_ARTIST_FILE, 304);

    s32 liCurrentVI = lrEntity.miFirstVolumeInstance;                                // cpp:307
    if (liCurrentVI == liVolumeInstanceIndex)
    {
        lrEntity.miFirstVolumeInstance = lrVolumeInstance.miNextEntityVolumeInstance;
        --lrEntity.mu16NumVolumeInstances;
        return;
    }

    while (liCurrentVI != KI_INVALID_VOLUME_INSTANCE_INDEX)
    {
        VolumeInstance& lrCurrentVolumeInstance = mVolumeInstancePool[liCurrentVI];  // cpp:319
        if (lrCurrentVolumeInstance.miNextEntityVolumeInstance == liVolumeInstanceIndex)
        {
            lrCurrentVolumeInstance.miNextEntityVolumeInstance =
                lrVolumeInstance.miNextEntityVolumeInstance;
            --lrEntity.mu16NumVolumeInstances;
            return;
        }
        liCurrentVI = lrCurrentVolumeInstance.miNextEntityVolumeInstance;
    }

    // ARTIST assertion at 0x828BA240.
    CGS_FAIL_AT(
        "Entity does not contain the specified volume instance",
        CGS_ARTIST_FILE, 329);
}

// ===========================================================================
// EntityManager::DebugRenderVolume (DWARF CgsEntityManager.cpp:375)
//
// No code of it is left in ARTIST: nothing calls it and the linker drops it. The unit still holds its constant (0x820F2708), which
// the unit's other 0.5f reads share. Written from DWARF's locals and calls and the PS3 body (0xC50064).
// ===========================================================================
void EntityManager::DebugRenderVolume(const rw::collision::Volume* lpVolume, const rw::math::vpu::Matrix44Affine& lWorldSpaceTransform)
{
    rw::RGBA lColour(255, 255, 0, 255);
    CgsDev::DebugInterface lDebugInterface;
    CgsDev::DebugRender& lDebugRender = lDebugInterface.GetRender();
    rw::collision::VolumeType lVolumeType = lpVolume->GetType();
    rw::math::vpu::Matrix44Affine lTransform = *lpVolume->GetRelativeTransform() * lWorldSpaceTransform;

    switch (lVolumeType)
    {
    case rw::collision::VOLUMETYPESPHERE:
        {
            const rw::collision::SphereVolume* lpSphereVolume = static_cast<const rw::collision::SphereVolume*>(lpVolume);
            lDebugRender.DrawHollowSphere(lTransform.GetW(), lpSphereVolume->GetRadius(), lColour);
        }
        break;

    case rw::collision::VOLUMETYPECAPSULE:
        {
            const rw::collision::CapsuleVolume* lpCapsuleVolume = static_cast<const rw::collision::CapsuleVolume*>(lpVolume);
            f32 lfHalfHeight = lpCapsuleVolume->GetHalfHeight();
            {
                s32 liNumSteps = static_cast<s32>((lfHalfHeight + lfHalfHeight) / KF_CAPSULE_RENDER_SPHERE_DISTANCE) + 1;
                Vector3 lStart = lTransform.GetW() - lTransform.GetZ() * lfHalfHeight;
                Vector3 lInc = lTransform.GetZ() * KF_CAPSULE_RENDER_SPHERE_DISTANCE;
                Vector3 lPos = lStart;
                for (s32 liI = 0; liI < liNumSteps; ++liI)
                {
                    lDebugRender.DrawHollowSphere(lPos, lpCapsuleVolume->GetRadius(), lColour);
                    lPos += lInc;
                }
            }
        }
        break;

    case rw::collision::VOLUMETYPEBOX:
        {
            const rw::collision::BoxVolume* lpBoxVolume = static_cast<const rw::collision::BoxVolume*>(lpVolume);
            Vector3 lDimensions = lpBoxVolume->GetDimensions();
            lDebugRender.DrawBox(-lDimensions, lDimensions, lTransform, lColour);
        }
        break;

    default:
        break;
    }
}

// EntityManager::GetFirstEntityIndex / GetNextEntityIndex (DWARF h:216 / h:220) are header-inline now:
// the allocated-slot walk over mEntityPool returns -1 when no allocated slot remains, and clearing the
// CURRENT slot mid-walk is safe (GetNextObjectIndex scans strictly ABOVE liCurrentIndex).

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_ENTITY_MANAGER_HEADER
#undef CGS_ARTIST_FILE_CGSENTITYMANAGER_H
