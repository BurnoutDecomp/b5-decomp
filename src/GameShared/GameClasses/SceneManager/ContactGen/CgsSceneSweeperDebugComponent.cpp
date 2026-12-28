#include "GameShared/GameClasses/SceneManager/ContactGen/CgsSceneSweeperDebugComponent.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsIntervalList.h"
#include "GameShared/GameClasses/SceneManager/ContactGen/CgsSceneSweeper.h"
#define CGS_ARTIST_CGSSCENESWEEPERDEBUGCOMPONENT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\scenemanager\\Contactgen/CgsSceneSweeperDebugComponent.cpp"
namespace CgsSceneManager
{
    void SceneSweeperDebugComponent::Destruct()
    {
        CGS_ASSERT(mpSceneSweeper != 0, "mpSceneSweeper != NULL");
        mpSceneSweeper = 0;
        CgsDev::DebugComponent::Destruct();
    }

    // ARTIST 0x828AC240.
    void SceneSweeperDebugComponent::OnActivate()
    {
        RegisterVariable(&mbRenderDynamicBoxes,
                         "Render scene sweeper boxes for dynamic objects");
        RegisterVariable(&mbRenderInactiveBoxes,
                         "Render scene sweeper boxes for frozen objects");
        RegisterVariable(&mfDrawDistance, "Scene sweeper render draw distance");
    }

    // ARTIST 0x828AC2A0. Each min endpoint owns the Y/Z bounds and maps to the
    // matching max endpoint for X max. Only boxes within mfDrawDistance are emitted.
    void SceneSweeperDebugComponent::RenderIntervalList(
        CgsDev::Debug3DImmediateRender* lpDisplay,
        const IntervalList* lpIntervalList,
        rw::RGBA lColour)
    {
        // DWARF locals :99..:114. ARTIST 0x828AC2C4: the interval count is read once; the draw-distance
        // square (0x828AC334 lfs 0x10(r25); fmuls) and the camera (0x828AC330 lvx [display+0x7DB0]) are
        // rebuilt per interval, and the test is MagnitudeSquared (vmsum3fp128) against a VecFloat (vcmpgtfp).
        Vector3 lBoxMinCorner;   // DWARF :99
        Vector3 lBoxMaxCorner;   // DWARF :100
        const s32 liNumIntervals = lpIntervalList->GetNumIntervals();
        for (s32 liCurrentInterval = 0; liCurrentInterval < liNumIntervals; ++liCurrentInterval)
        {
            const Interval* lpCurrentInterval = lpIntervalList->GetInterval(liCurrentInterval);
            if (lpCurrentInterval->mu16Flags != IntervalList::KI_MIN_INDEX)
                continue;

            const Interval* lpMinInterval = lpCurrentInterval;
            lBoxMinCorner.Set(lpMinInterval->mfXInterval, lpMinInterval->mfYMinInterval, lpMinInterval->mfZMinInterval);

            if (!(rw::math::vpu::MagnitudeSquared(lpDisplay->GetCameraPosition() - lBoxMinCorner) <
                  (mfDrawDistance * mfDrawDistance)))   // operator<(VecFloat, const float&): stfs + zero words + lvx/vspltw, ARTIST 0x828AC33C..0x828AC35C
                continue;

            const s32 liObjectIndex = lpMinInterval->mu16ObjectIndex;   // DWARF :105
            const Interval* lpMaxInterval = lpIntervalList->GetObjectInterval(
                liObjectIndex, IntervalList::KI_MAX_INDEX);
            CGS_ASSERT_AT(lpMaxInterval->GetObjectIndex() == lpMinInterval->GetObjectIndex(),
                       "lpMaxInterval->GetObjectIndex() == lpMinInterval->GetObjectIndex()", CGS_ARTIST_CGSSCENESWEEPERDEBUGCOMPONENT_FILE, 133);

            const f32 lfMaxX = lpMaxInterval->mfXInterval;   // DWARF :103
            lBoxMaxCorner = Vector3(lfMaxX,
                                    -lpMinInterval->mfMinusYMaxInterval,
                                    -lpMinInterval->mfMinusZMaxInterval);
            lpDisplay->DrawBox(lBoxMinCorner, lBoxMaxCorner, lColour);
        }
    }

    // ARTIST 0x828B6708.
    void SceneSweeperDebugComponent::RenderWorld(CgsDev::Debug3DImmediateRender* lpDisplay)
    {
        if (mbRenderDynamicBoxes)
        {
            RenderIntervalList(lpDisplay, &mpSceneSweeper->GetDynamicIntervalList(),
                               rw::RGBA(255, 0, 0, 255));
        }
        if (mbRenderInactiveBoxes)
        {
            RenderIntervalList(lpDisplay, &mpSceneSweeper->GetInactiveIntervalList(),
                               rw::RGBA(255, 255, 255, 255));
        }
    }
}
