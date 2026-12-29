#include "SharedClasses/Physics/Deformation/BrnSensorSpec.h"

// BrnPhysics::Deformation::SensorSpec (DWARF BrnSensorSpec.cpp). The game data is read already built, so nothing calls these at
// run time: ARTIST's linker dropped them, and only the constants of the unit still show Prepare (the literal 0.001 is the pooled
// 0x82013F90 in every later function of the unit, RenderControls 0x825CA37C included, although that one names rwmath's TOLERANCE).
// The PS3 build keeps the bodies: Prepare 0x6B511C (its lines are given below).
namespace BrnPhysics
{
namespace Deformation
{
    // DWARF BrnSensorSpec.cpp:118.
    void SensorSpec::Prepare(Vector3 lPosition, u8 lu8Index)
    {
        mInitialOffset = lPosition;                             // :120
        mu8SceneIndex  = lu8Index;                              // :121

        maDirectionParams[0].mCompressionLimits = 0.5f;         // :123
        maDirectionParams[1].mCompressionLimits = 0.5f;
        maDirectionParams[2].mCompressionLimits = 0.001f;       // :125
        maDirectionParams[3].mCompressionLimits = 0.001f;
        maDirectionParams[4].mCompressionLimits = 0.5f;
        maDirectionParams[5].mCompressionLimits = 0.5f;         // :128

        switch (lu8Index)                                       // :132
        {
        case 1:
            maDirectionParams[3].mCompressionLimits = 0.4f;     // :135
            break;

        case 2:
        case 6:
        case 12:
        case 16:
            maDirectionParams[0].mCompressionLimits = 0.001f;   // :141
            maDirectionParams[1].mCompressionLimits = 0.001f;
            maDirectionParams[4].mCompressionLimits = 0.001f;
            maDirectionParams[5].mCompressionLimits = 0.001f;   // :144
            break;
        }

        for (s32 i = 0; i < 6; ++i)                             // :151
        {
            maNextSensor[i] = 0;                                // :153
        }

        mau8NextBoundarySensor[0] = lu8Index - 1;               // :156
        mau8NextBoundarySensor[1] = lu8Index - 1;               // :157
    }
}
}
