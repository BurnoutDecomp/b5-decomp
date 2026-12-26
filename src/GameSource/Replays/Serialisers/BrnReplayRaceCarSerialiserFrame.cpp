#include "GameSource/Replays/Serialisers/BrnReplayRaceCarSerialiserFrame.h"
#include <cstring>

namespace BrnReplays
{
    void RaceCarSerialiserFrame::Clear()
    {
        mActiveRaceCars.Clear();
        mGlobalRaceCars.Clear();
        for (s32 liCar = 0; liCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liCar)
        {
            // memset, then only the members that are not zero (0x82657820..0x82657A0C); Reset 0x822E6818 stores the zeros too.
            memset(&maRenderParams[liCar], 0, sizeof(maRenderParams[liCar]));
            for (u32 luWheel = 0; luWheel < 6; ++luWheel)
            {
                maRenderParams[liCar].mWheelScaleTransforms[luWheel].SetIdentity();
                maRenderParams[liCar].mWheelTransforms[luWheel].SetIdentity();
            }
            maRenderParams[liCar].mPaintColour.Set(1.0f, 1.0f, 1.0f, 1.0f);
            maRenderParams[liCar].mPearlescentColour.Set(1.0f, 1.0f, 1.0f, 1.0f);
            maRenderParams[liCar].mBodyTransform.SetIdentity();
            maRenderParams[liCar].mBodyPartVisibility.SetAll();
            maRenderParams[liCar].mbBluesAndTwosCanSwitchState = true;
            maRenderParams[liCar].maDetachedParts.Construct();
            maRenderParams[liCar].mLOD = static_cast<CgsGraphics::Model::State>(4);
            maRaceCarModelIds[liCar] = 0;
            maWheelModelIds[liCar] = 0;
        }
    }
}
