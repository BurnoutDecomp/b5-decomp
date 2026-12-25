#pragma once

// CgsSceneManager::SceneManagerIO::SceneQueryInterface (DWARF/asserts CgsSceneManagerModuleIO.h
// :995/996 etc.) -- the client-facing scene-query producer the game/physics side calls to
// stage line/sphere/volume test queries onto the scene-manager input queues. It holds a small
// table of BaseEventQueue<T>* pointers (one per query kind); each public test method packs its
// args into a stack-local element record and AddEvent's it onto the matching queue.
//
// MEMBER OFFSETS (X360-attested by the four decompiled members of this class):
//   +0x00  mpFineLineTestQueue          BaseEventQueue<InEventLineTestFine>*        (LineTestFine: lwz r11,0(this); HasData slot 0)
//   +0x04  mpFineLineTestNearestQueue   BaseEventQueue<InEventLineTestNearest>*     (LineTestNearest: lwz r11,4(this); HasData slot 1)
//   +0x08  mpFineLineTestFastDoubleSidedQueue
//   +0x0C  mpFineSphereTestFastQueue
//   +0x10  mpFineVolumeTestDeepestQueue BaseEventQueue<InEventVolumeTestDeepest>*   (VolumeTestDeepest: lwz r11,0x10(this); HasData slot 4)
//   +0x14  mpFineVolumeTestQueue
//   +0x18  mpTriangleCollisionLineTestQueue
//   +0x1C  mpTriangleCollisionLineTestNearestQueue
//   +0x20  mpTriangleCollisionSphereTestQueue
// (HasData @ 0x82204E48 reads slots 0,1,4,5,6,7,8; gaps at +0x08/+0x0C exist in its scan.)
//
// ⭐ ALL NINE SLOTS ATTESTED (scene-query wave 1, 2026-09-02). The six slots that used to be
// "NOT attested / structural stand-ins" are pinned by the ONE writer of this table,
// SceneManagerIO::InputBuffer_Query::Construct @0x828C7BC0 (0x828C7C74..0x828C7C94): it stores
// the addresses of the buffer's nine typed fine/triangle-collision queues into this+4..+36 --
// i.e. into THIS interface, which is InputBuffer_Query's first member (DWARF
// CgsSceneManagerModuleIO.h:540) -- in exactly the order of the buffer's own members
// (DWARF :547..:555): FineLineTest(+28752), FineLineTestNearest(+45152),
// FineLineTestFastDoubleSided(+61552), FineSphereTestFast(+62592), FineVolumeTestDeepest(+63376),
// FineVolumeTest(+120736), TriangleCollisionLineTest(+135088),
// TriangleCollisionLineTestNearest(+147392), TriangleCollisionSphereTest(+159696). The element
// type of each slot is therefore the element type of the queue whose address it holds.
//
// The bodies of LineTestFine / LineTestNearest / VolumeTestDeepest live in their own TUs
// (CgsSceneManagerIO_SceneQueryInterface.cpp, CgsSceneManagerIO_SceneQueryInterface_LineTestNearest.cpp);
// HasData lives in CgsSceneManagerModuleIO.cpp. This header only declares the class + pins offsets.

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "types.hpp"
#include "BrnCommonTypes.h"                                                       // Vector3
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"                      // CgsModule::BaseEventQueue<T>
#include "GameShared/GameClasses/SceneManager/CgsSceneQueryId.h"                  // CgsSceneManager::SceneQueryId
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"                      // CgsSceneManager::EntityId
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTest.h"          // InEventLineTestFine + EExclusionMode
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventLineTestNearest.h"   // InEventLineTestNearest
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventVolumeTestDeepest.h" // InEventVolumeTestDeepest
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventSphereTest.h"                        // InEventSphereTestFast
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventVolumeTestFine.h"                    // InEventVolumeTestFine
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventTriangleCollisionLineTest.h"        // InEventTriangleCollisionLineTest
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventTriangleCollisionLineTestNearest.h" // InEventTriangleCollisionLineTestNearest
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_EventTriangleCollisionSphereTest.h"      // InEventTriangleCollisionSphereTest

namespace rw { namespace collision { class Volume; } }

namespace CgsSceneManager
{
namespace SceneManagerIO
{
    struct SceneQueryInterface
    {
        // ---- query-queue table (offsets X360-attested; see file header) ----
        // Slot ORDER and element TYPES are pinned by InputBuffer_Query::Construct @0x828C7BC0,
        // the table's only writer (see the file header). Names follow the DWARF names of the
        // queues each slot points at (CgsSceneManagerModuleIO.h:547..:555).
        CgsModule::BaseEventQueue<InEventLineTestFine>*                        mpFineLineTestQueue;                      // +0x00
        CgsModule::BaseEventQueue<InEventLineTestNearest>*                     mpFineLineTestNearestQueue;               // +0x04
        CgsModule::BaseEventQueue<InEventLineTestFastDoubleSided>*             mpFineLineTestFastDoubleSidedQueue;       // +0x08
        CgsModule::BaseEventQueue<InEventSphereTestFast>*                      mpFineSphereTestFastQueue;                // +0x0C
        CgsModule::BaseEventQueue<InEventVolumeTestDeepest>*                   mpFineVolumeTestDeepestQueue;             // +0x10
        CgsModule::BaseEventQueue<InEventVolumeTestFine>*                      mpFineVolumeTestQueue;                    // +0x14
        CgsModule::BaseEventQueue<InEventTriangleCollisionLineTest>*           mpTriangleCollisionLineTestQueue;         // +0x18
        CgsModule::BaseEventQueue<InEventTriangleCollisionLineTestNearest>*    mpTriangleCollisionLineTestNearestQueue;  // +0x1C
        CgsModule::BaseEventQueue<InEventTriangleCollisionSphereTest>*         mpTriangleCollisionSphereTestQueue;       // +0x20

        // CgsSceneManagerModuleIO.h:329. ARTIST inlines the nine pointer stores in
        // InputBuffer_Query::Construct and DirectorIO::SceneQueryOutputBuffer::Construct.
        void Construct(
            CgsModule::BaseEventQueue<InEventLineTestFine>* lpFineLineTestQueue,
            CgsModule::BaseEventQueue<InEventLineTestNearest>* lpFineLineTestNearestQueue,
            CgsModule::BaseEventQueue<InEventLineTestFastDoubleSided>* lpFineLineTestFastDoubleSidedQueue,
            CgsModule::BaseEventQueue<InEventSphereTestFast>* lpFineSphereTestFastQueue,
            CgsModule::BaseEventQueue<InEventVolumeTestDeepest>* lpFineVolumeTestDeepestQueue,
            CgsModule::BaseEventQueue<InEventVolumeTestFine>* lpFineVolumeTestQueue,
            CgsModule::BaseEventQueue<InEventTriangleCollisionLineTest>* lpTriangleCollisionLineTestQueue,
            CgsModule::BaseEventQueue<InEventTriangleCollisionLineTestNearest>* lpTriangleCollisionLineTestNearestQueue,
            CgsModule::BaseEventQueue<InEventTriangleCollisionSphereTest>* lpTriangleCollisionSphereTestQueue)
        {
            mpFineLineTestQueue = lpFineLineTestQueue;
            mpFineLineTestNearestQueue = lpFineLineTestNearestQueue;
            mpFineLineTestFastDoubleSidedQueue = lpFineLineTestFastDoubleSidedQueue;
            mpFineSphereTestFastQueue = lpFineSphereTestFastQueue;
            mpFineVolumeTestDeepestQueue = lpFineVolumeTestDeepestQueue;
            mpFineVolumeTestQueue = lpFineVolumeTestQueue;
            mpTriangleCollisionLineTestQueue = lpTriangleCollisionLineTestQueue;
            mpTriangleCollisionLineTestNearestQueue = lpTriangleCollisionLineTestNearestQueue;
            mpTriangleCollisionSphereTestQueue = lpTriangleCollisionSphereTestQueue;
        }

        // ---- producer methods (bodies in their own TUs) ----
        // @ 0x82216EF0 -- stages an InEventLineTestFine and pushes it onto mpFineLineTestQueue.
        void LineTestFine(SceneQueryId lQueryId,
                          u32 lx32EntityTypeFlags,
                          u8 lxVolumeTypeFlags,
                          Vector3 lLineStart,
                          Vector3 lLineEnd,
                          EntityId lExcludeEntityId,
                          EExclusionMode leExclusionMode);

        // @ 0x82216FD0 -- stages an InEventLineTestNearest and pushes it onto mpFineLineTestNearestQueue.
        void LineTestNearest(SceneQueryId    lQueryId,
                             u32             lx32EntityTypeFlags,
                             u8              lxVolumeTypeFlags,
                             Vector3         lLineStart,
                             Vector3         lLineEnd,
                             EntityId        lExcludeEntityId,
                             EExclusionMode  leExclusionMode);

        // @ 0x822170B0 -- stages an InEventVolumeTestDeepest and pushes it onto mpFineVolumeTestDeepestQueue.
        void VolumeTestDeepest(SceneQueryId lQueryId,
                               u32 lx32EntityTypeFlags,
                               u8 lxVolumeTypeFlags,
                               const rw::collision::Volume* lpVolume,
                               const Matrix44Affine& lrTransform,
                               EntityId lExcludeEntityId,
                               EExclusionMode leExclusionMode);

        // @ 0x82204E48 -- true iff any tested query queue is non-null and non-empty. Body in
        // CgsSceneManagerModuleIO.cpp.
        bool HasData();

        // @ 0x823C4FF8 (DWARF CgsSceneManagerModuleIO.h:405) -- merge lOther's six FINE query queues
        // onto this interface's, in the console's order: LineTestFine, VolumeTestFine,
        // LineTestFastDoubleSided, SphereTestFast, LineTestNearest, VolumeTestDeepest. Each merge first
        // asserts that this interface HAS the queue whenever lOther does (non-gating tripwires,
        // CgsSceneManagerModuleIO.h:1138/:1144/:1150/:1156/:1162/:1168), then BaseEventQueue<T>::Append's
        // it. The three triangle-collision slots are not merged. Its one caller is
        // BrnGame::BrnGameModule::DoUpdate_Director (the director's queries -> the external query
        // buffer WorldModule::ExternalSceneQueriesUpdate runs). Added 2026-09-25 (FX-DIRECTOR2).
        void Append(const SceneQueryInterface& lOther);
    };
}
}

#ifndef CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE2
#define CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE2 "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsSceneManagerModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif


// CgsSceneManager::SceneManagerIO::SceneQueryInterface::VolumeTestDeepest  @ 0x822170B0
//
// DecFIGS CgsSceneManagerModuleIO.h:390 and the ARTIST caller at 0x82233128.
inline void CgsSceneManager::SceneManagerIO::SceneQueryInterface::VolumeTestDeepest(
    SceneQueryId lQueryId,
    u32 lx32EntityTypeFlags,
    u8 lxVolumeTypeFlags,
    const rw::collision::Volume* lpVolume,
    const Matrix44Affine& lrTransform,
    EntityId lExcludeEntityId,
    EExclusionMode leExclusionMode)
{
#define CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE2 "..\\..\\..\\GameShared\\GameClasses\\SceneManager/CgsSceneManagerModuleIO.h"

    CGS_ASSERT_AT(leExclusionMode == E_EXCLUDE_ALL_CHILD_PARTS || leExclusionMode == E_EXCLUDE_ENTITY_ONLY,
               "leExclusionMode == E_EXCLUDE_ALL_CHILD_PARTS || leExclusionMode == E_EXCLUDE_ENTITY_ONLY",
                                     CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE2, 1094);
    CGS_ASSERT_AT(mpFineVolumeTestDeepestQueue,
               "mpFineVolumeTestDeepestQueue", CGS_ARTIST_CGSSCENEMANAGERMODULEIO_H_FILE2, 1095);

    InEventVolumeTestDeepest lEvent;
    lEvent.mQueryId = lQueryId;
    lEvent.mx32EntityTypeFlags = lx32EntityTypeFlags;
    lEvent.mTransform = lrTransform;
    lEvent.mxVolumeTypeFlags = lxVolumeTypeFlags;
    lEvent.mExcludeEntityId = lExcludeEntityId;
    lEvent.meExclusionMode = leExclusionMode;
    // DecFIGS volume.h:39 aliases the SDK Volume type to rw::collision::Volume.
    lEvent.mVolumeBuffer.SetVolume(lpVolume);
    mpFineVolumeTestDeepestQueue->AddEvent(lEvent);
}
