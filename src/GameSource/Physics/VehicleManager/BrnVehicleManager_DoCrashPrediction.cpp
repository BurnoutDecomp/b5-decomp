// GameSource/Physics/VehicleManager/BrnVehicleManager_DoCrashPrediction.cpp
//
// VehicleManager::DoCrashPrediction, ARTIST 0x82645FE0 (DWARF BrnVehicleManager.cpp:2875): the step's potential contacts, turned into
// crashes. PhysicsModule::Update calls it once a step.
#include "GameSource/Physics/VehicleManager/BrnVehicleManager.h"
#include "GameSource/Physics/VehicleManager/BrnPhysicalTrafficManager.h"
#include "GameSource/Physics/VehicleManager/BrnPotentialContactAverager.h"
#include "GameSource/Physics/BrnPhysicsModuleIO_PotentialContactInterface.h"
#include "GameShared/GameClasses/SceneManager/SharedIO/CgsPotentialContact.h"
#include "GameShared/GameClasses/Module/CgsIOBufferStack.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"           // TestLinesAgainstTriangle4
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleInputInterface.h"  // VehicleInputInterface::GetTriangleCacheInterface
#include "GameShared/GameClasses/SceneManager/CgsSceneManagerIO_TriangleCache.h"  // TriangleCacheInterface
#include "GameSource/World/BrnEntityTypes.h"
#define CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/BrnVehicleManager.cpp"

namespace BrnPhysics
{
namespace Vehicle
{

void VehicleManager::DoCrashPrediction(
    CgsModule::IOBufferStack* lpInputBufferStack,
    CgsModule::IOBufferStack* lpOutputBufferStack,
    f32 lfSimTimerTimeStep,
    const VehicleInputInterface* lpInputInterface,
    VehicleOutputInterface* lpVehicleOutputInterface,
    BrnPhysics::Vehicle::VehicleOutputRequestInterface* lpRequestOutputInterface,
    VehicleManagerOutputInterface* lpVehicleManagerOutputInterface,
    BrnPhysics::Deformation::DeformationInputInterface* lpDeformationInterface,
    BrnPhysics::PhysicsModuleIO::PotentialContactInterface* lpPotentialContactQueue)
{
    CGS_ASSERT_AT(lpInputBufferStack != 0,       "lpInputBufferStack != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2880);
    CGS_ASSERT_AT(lpOutputBufferStack != 0,      "lpOutputBufferStack != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2881);
    CGS_ASSERT_AT(lpInputInterface != 0,         "lpInputInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2882);
    CGS_ASSERT_AT(lpVehicleOutputInterface != 0, "lpVehicleOutputInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2883);
    CGS_ASSERT_AT(lpRequestOutputInterface != 0, "lpRequestOutputInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2884);
    CGS_ASSERT_AT(lpVehicleManagerOutputInterface != 0, "lpVehicleManagerOutputInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2885);// :2885
    CGS_ASSERT_AT(lpDeformationInterface != 0,   "lpDeformationInterface != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2886);
    CGS_ASSERT_AT(lpPotentialContactQueue != 0,       "lpPotentialContactQueue != NULL", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2887);

    CgsSceneManager::SceneManagerIO::PotentialContact lContact;
    s32 liContIndex;
    PotentialContactAverager lContactPairAverager;

    ClearCachedCarCarPrediction();
    mPhysicalTrafficManager.AllocateInternalBuffers(lpInputBufferStack, lpOutputBufferStack);

    lContactPairAverager.Construct();
    mDiscardedContacts.Clear();

    for (liContIndex = 0; liContIndex < lpPotentialContactQueue->GetTrafficWithTrafficQueue().GetLength(); ++liContIndex)
    {
        lContact = lpPotentialContactQueue->GetTrafficWithTrafficQueue().GetEvent(liContIndex);

        // Through the entity id, the spelling of the game's own assert texts ("mIDB.GetEntityId().GetOwner() == .."). The PS3 folds each
        // read to one lbz (:2906 / :2907) and DWARF lists no call for it; ARTIST's operand order at 0x82646554 has this form's temporaries.
        u8 luOwnerA = lContact.muVolumeInstanceIdA.GetEntityId().GetOwner();
        u8 luOwnerB = lContact.muVolumeInstanceIdB.GetEntityId().GetOwner();

        CGS_ASSERT_STREAM_AT(!(luOwnerA == 0 && luOwnerB == 1),
                             "Found a race car-world potential contact outside of race car-world queue", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2911);
        CGS_ASSERT_STREAM_AT(!(luOwnerA == 0 && luOwnerB == 2),
                             "Found a traffic-world potential contact outside of traffic-world queue", CGS_ARTIST_BRNVEHICLEMANAGER_CPP_FILE, 2912);

        if (luOwnerA == 2 && luOwnerB == 2)
        {
            HandleTrafficCarTrafficCarPotentialContact(lContact, lpRequestOutputInterface, lpVehicleOutputInterface,
                                                       lpVehicleManagerOutputInterface, lpDeformationInterface, lfSimTimerTimeStep);
        }
    }

    {
        s32 liEvent;
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpRaceCarTrafficContacts =
            &static_cast<const PhysicsModuleIO::PotentialContactInterface*>(lpPotentialContactQueue)->GetRaceCarWithTrafficQueue();
        for (liEvent = 0; liEvent < lpRaceCarTrafficContacts->GetLength(); ++liEvent)
        {
            lContact = lpRaceCarTrafficContacts->GetEvent(liEvent);
            DoCrashPredictionForRaceCarAndTrafficVehicle(&lContactPairAverager, &lContact, lfSimTimerTimeStep, lpVehicleOutputInterface,
                                                         lpRequestOutputInterface, lpVehicleManagerOutputInterface, lpDeformationInterface);
        }
    }

    // The last pair the loop above gathered.
    HandleCrashPredictionForRaceCarAndTrafficVehicle(&lContactPairAverager, lfSimTimerTimeStep, lpVehicleOutputInterface,
                                                     lpRequestOutputInterface, lpVehicleManagerOutputInterface, lpDeformationInterface);

    HandleCrashPredictionForRaceCarAndWorld(lfSimTimerTimeStep, lpPotentialContactQueue, lpInputInterface, lpVehicleOutputInterface,
                                            lpRequestOutputInterface, lpVehicleManagerOutputInterface, lpDeformationInterface);

    // A player who hits traffic with a wall straight ahead gets the slow motion after all: a line of two metres from the car's nose
    // against its cached triangles, and the nearest one has to face the car.
    if (maRaceCarVehicles[mePlayerActiveRaceCarIndex].HasCrashedThisFrame() && mbForceNoSlowMo)
    {
        const CgsSceneManager::SceneManagerIO::TriangleCacheInterface* lpCacheInterface = lpInputInterface->GetTriangleCacheInterface();
        const CgsGeometric::Triangle4* lpCachedTriangles = lpCacheInterface->GetCache(mePlayerActiveRaceCarIndex);
        s32 liNumCachedTri4s = lpCacheInterface->GetNumCachedTriangleBatches(mePlayerActiveRaceCarIndex);

        Vector3 lLineStart;
        Vector3 lLineEnd;
        static const VecFloat KVF_LINE_TEST_START_DIST = 0.75f;   // 0x82004018 -> 0x82FBA360
        // The Z lane comes first: ARTIST loads the forward row before it stores the half extents (0x82646604 / 0x82646608).
        lLineStart = maRaceCarVehicles[mePlayerActiveRaceCarIndex].GetTransform().Pos()
                     + maRaceCarVehicles[mePlayerActiveRaceCarIndex].GetHalfExtent().Z()
                           * maRaceCarVehicles[mePlayerActiveRaceCarIndex].GetTransform().At() * KVF_LINE_TEST_START_DIST;
        lLineEnd = lLineStart + maRaceCarVehicles[mePlayerActiveRaceCarIndex].GetTransform().At() * rw::math::vpu::GetVecFloat_Two();

        bool lbIntersections;
        VecFloat lvfSurfaceTag;
        Vector4 lNormal;
        VecFloat lvfMinLineParam;
        CgsGeometric::TestLinesAgainstTriangle4(lpCachedTriangles, liNumCachedTri4s, 1, &lLineStart, &lLineEnd,
                                                &lvfMinLineParam, &lNormal, &lvfSurfaceTag, &lbIntersections);

        static const VecFloat KVF_NORMAL_DOT_THRESHOLD = 0.7f;    // 0x82004C68 -> 0x82FBA350
        if (lbIntersections
            && rw::math::vpu::Dot(-Vector3(lNormal.mV), maRaceCarVehicles[mePlayerActiveRaceCarIndex].GetTransform().At()) > KVF_NORMAL_DOT_THRESHOLD)
        {
            mbForceNoSlowMo = false;
        }
    }

    {
        s32 liEvent;
        const PhysicsModuleIO::PotentialContactInterface::CustomPotentialContactQueue* lpTrafficWithWorldContacts =
            &static_cast<const PhysicsModuleIO::PotentialContactInterface*>(lpPotentialContactQueue)->GetTrafficWithWorldQueue();
        for (liEvent = 0; liEvent < lpTrafficWithWorldContacts->GetLength(); ++liEvent)
        {
            HandleTrafficCarWorldPotentialContact(lpTrafficWithWorldContacts->GetEvent(liEvent), lpRequestOutputInterface, lpVehicleOutputInterface,
                                                  lpVehicleManagerOutputInterface, lpDeformationInterface, lfSimTimerTimeStep);
        }
    }

    mPhysicalTrafficManager.BridgeArticulatedJointRequestsToSim(lpRequestOutputInterface);
    mPhysicalTrafficManager.DeallocateInternalBuffers(lpInputBufferStack, lpOutputBufferStack);
}

}   // namespace Vehicle
}   // namespace BrnPhysics
