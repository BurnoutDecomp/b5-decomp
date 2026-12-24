#include "GameSource/Physics/DeformationManager/BrnDeformationManager.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject.h" // DeformableObject (OutputWheelData / UpdateAndOutputJointStates / OutputState)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationOutputInterface.h" // the two output interfaces (pass-1 pushes)
#include "GameSource/Physics/DeformationManager/SharedIO/BrnDeformationState.h"           // DeformationState / CarState (OutputSensorState)

// BrnPhysics::Deformation::DeformationManager -- the per-frame OUTPUT slice.
// ⭐ TU CREATED 2026-08-14 (deformation-mount wave); ⭐⭐ MOUNTED 2026-08-24 (deform-land wave):
// the closure the mount was waiting on is COMPLETE --
//   OutputSensorState            @0x82605618 (X360 export hole; asm pulled headless)  -> HERE
//   UpdateAndOutputJointStates   @0x82609AE8  -> BrnDeformableObject_GlassState.cpp
//   OutputWheelData              @0x82608E28  -> BrnDeformableObject_GlassState.cpp (was landed)
//   DetachedPartManager::OutputEvents -> pool OutputEvents @0x8260DBE8
//                                       -> BrnPhysicalBodyPartPool.cpp / BrnDetachedPartManager.cpp
// The DeformationManager::OutputData conductor gate that stood until then is gone; this is the
// only definition (the link's LNK2005 enforces that).

namespace BrnPhysics
{
namespace Deformation
{
    // -----------------------------------------------------------------------------------
    // OutputData  @0x826225D8
    //
    // Output every live model's deformation/skinned/locator state into the two output interfaces,
    // emit the detached-part events, output every live model's wheel + joint state, then the
    // sensor state.
    // -----------------------------------------------------------------------------------
    void DeformationManager::OutputData(DeformationOutputInterfaceForEntityModules* lpOutputForEntityModules,
                                        DeformationOutputInterface* lpOutput)
    {
        // DWARF :1067, 0x82622664..0x826228E4: every slot is tested against mModelsAdded; the pool pointer is re-read
        // for each push (0x826227B4 / 0x82622814 / 0x8262286C).
        for (u32 liBodyIndex = 0; liBodyIndex < KU_MAX_DEFORMATION_MODELS; ++liBodyIndex)
        {
            if (mModelsAdded.IsBitSet(liBodyIndex))
            {
                lpOutputForEntityModules->AddSkinnedModel(mpaModels[liBodyIndex].GetGlobalEntityId(),
                                                          mpaModels[liBodyIndex].GetOffset_ScratchArray());
                lpOutputForEntityModules->AddLocatorOutput(mpaModels[liBodyIndex].GetGlobalEntityId(),
                                                           mpaModels[liBodyIndex].GetLocatorData());
                lpOutput->AddLocatorOutput(mpaModels[liBodyIndex].GetGlobalEntityId(),
                                           mpaModels[liBodyIndex].GetLocatorData());
            }
        }

        // Emit the detached-PART render + current-position events for every live part.
        mDetachedPartManager.OutputEvents(lpOutputForEntityModules, lpOutput);

        // DWARF :1088, 0x82622914..0x82622B0C.
        for (u32 liBodyIndex = 0; liBodyIndex < KU_MAX_DEFORMATION_MODELS; ++liBodyIndex)
        {
            if (mModelsAdded.IsBitSet(liBodyIndex))
            {
                mpaModels[liBodyIndex].ResetEntitySphereSize();
                mpaModels[liBodyIndex].OutputWheelData(liBodyIndex, lpOutputForEntityModules, &mDetachedWheelManager);
                mpaModels[liBodyIndex].UpdateAndOutputJointStates(lpOutput, &mDetachedPartManager);
            }
        }

        // Finally, output every live model's sensor state into the output interface.
        OutputSensorState(lpOutput);
    }

    // -----------------------------------------------------------------------------------
    // OutputSensorState  @0x82605618  (780 bytes; an X360 EXPORT HOLE -- asm pulled headless
    // from the i64, PS3 twin 0x6F3E10 corroborates the call set. Landed 2026-08-24.)
    //
    // Publish the manager's shared DeformationState:
    //   1. snapshot the live-model mask into the state (raw word copy, 0x82605644 `ld/std`:
    //      manager+75904 (mModelsAdded) -> manager+48096 == mStateOutput.mxLiveSlots);
    //   2. for every live model: maCarIds[i] = the handling-body volume id's ENTITY WORD
    //      (`ld 0x6710(model); srdi 32` -- NOT mGlobalEntityId at +26392), then
    //      DeformableObject::OutputState(&maCarStates[i]) fills the per-car CarState record;
    //   3. lpOutput->mpDeformationState = &mStateOutput (the store at +0x70, done on EVERY
    //      exit path including the no-live-models early-out).
    // The DeformationState members are private; the manager is its befriended owner-writer.
    // -----------------------------------------------------------------------------------

    void DeformationManager::OutputSensorState(DeformationOutputInterface* lpOutput)
    {
        mStateOutput.mxLiveSlots = mModelsAdded;

        for (s32 liModelIndex = mModelsAdded.GetFirstNonZeroBit();
             liModelIndex >= 0;   // ARTIST tests cmpwi r31,0 ; blt at 0x826056AC / 0x82605908 (not != -1)
             liModelIndex = mModelsAdded.GetNextNonZeroBit(liModelIndex))
        {
            mStateOutput.maCarIds[liModelIndex] = static_cast<u32>(
                mpaModels[liModelIndex].GetHandlingBodyVolumeInstanceId().muId >> 32);
            mpaModels[liModelIndex].OutputState(&mStateOutput.maCarStates[liModelIndex]);
        }

        lpOutput->mpDeformationState = &mStateOutput;
    }
}
}
