#include "GameSource/Gui/Flow/Screen/Components/BrnCrashNavBorough.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SPrintf
#include "SharedClasses/Gui/SatNav/BrnMapUtils.h"         // MapTransform::WorldToDevice / Unflatten
#include "rw/math/vpu/vector2_operation.h"   // Vector2 operator+
#define CGS_ARTIST_BRNCRASHNAVBOROUGH_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCrashNavBorough.cpp"
// ===================================================================================
// BrnGui::CrashNavBorough
//
// The county rectangles below are written at start-up by the table's dynamic
// initialiser (corner + extent per county, read from the image); the zoom factors are
// the table's static data, and the centre points are left to Construct.
// ===================================================================================

namespace BrnGui
{
    namespace
    {
        // The label buffer the four position/size views are printed into.
        const u32 KU_VIEW_STATE_BUFFER_LENGTH = 32;
    }

    CrashNavBorough::BoroughPositions CrashNavBorough::maBoroughPositions[KI_NUM_BOROUGHS] =
    {
        { Vector2(-0.0f, -3400.0f), Vector2(4350.0f, 4400.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_MEDIUM },
        { Vector2(-3500.0f, -4000.0f), Vector2(5200.0f, 5100.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_LOW    },
        { Vector2(-2000.0f, -1150.0f), Vector2(4300.0f, 4700.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_MEDIUM },
        { Vector2(-4400.0f, -4000.0f), Vector2(8300.0f, 8300.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_LOW    },
        { Vector2(1450.0f, -2800.0f), Vector2(4000.0f, 3900.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_MEDIUM },
        { Vector2(0.0f, 0.0f), Vector2(1.0f, 1.0f), Vector2(0.0f, 0.0f), MainMapComponent::E_ZOOMFACTOR_LOW    },
    };

    const char CrashNavBorough::macIconState[10]    = "apt_label";
    const char CrashNavBorough::macXposVar[3]       = "_x";
    const char CrashNavBorough::macYposVar[3]       = "_y";
    const char CrashNavBorough::macWidthposVar[7]   = "_width";
    const char CrashNavBorough::macHeightposVar[8]  = "_height";

    // ------------------------------------------------------------ Construct
    void CrashNavBorough::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                    const char* lpacParentName)
    {
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name sent to CrashNavBorough::Construct", CGS_ARTIST_BRNCRASHNAVBOROUGH_FILE, 62);
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface sent to CrashNavBorough::Construct", CGS_ARTIST_BRNCRASHNAVBOROUGH_FILE, 63);

        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        meCurrentlySelectedBorough = BrnWorld::E_COUNTY_INVALID;

        for (s32 liBorough = 0; liBorough < KI_NUM_BOROUGHS; ++liBorough)
        {
            BoroughPositions& lrBorough = maBoroughPositions[liBorough];
            lrBorough.mv2CenterPosition.SetX(lrBorough.mv2Position.X() + lrBorough.mv2WidthHeight.X() / 2.0f);
            lrBorough.mv2CenterPosition.SetY(lrBorough.mv2Position.Y() + lrBorough.mv2WidthHeight.Y() / 2.0f);
        }
    }

    // ------------------------------------------------------------ SetCurrentBorough
    void CrashNavBorough::SetCurrentBorough(BrnWorld::ECounty leBorough)
    {
        meCurrentlySelectedBorough = leBorough;

        AddOutputAptViewState(macIconState, BrnWorld::WorldRegion::CountyToString(leBorough), false);

        char lacFloatBuffer[KU_VIEW_STATE_BUFFER_LENGTH];

        Vector2 lv2DevicePosition = MapTransform::WorldToDevice(
            MapTransform::Unflatten(maBoroughPositions[meCurrentlySelectedBorough].mv2Position), false);

        CgsCore::SPrintf(lacFloatBuffer, KU_VIEW_STATE_BUFFER_LENGTH - 1, "%f", static_cast<f32>(lv2DevicePosition.X()));
        lacFloatBuffer[KU_VIEW_STATE_BUFFER_LENGTH - 1] = '\0';
        AddOutputAptViewState(macXposVar, lacFloatBuffer, true);

        CgsCore::SPrintf(lacFloatBuffer, KU_VIEW_STATE_BUFFER_LENGTH - 1, "%f", static_cast<f32>(lv2DevicePosition.Y()));
        lacFloatBuffer[KU_VIEW_STATE_BUFFER_LENGTH - 1] = '\0';
        AddOutputAptViewState(macYposVar, lacFloatBuffer, true);

        Vector2 lv2DeviceWidthHeight = MapTransform::WorldToDevice(
            MapTransform::Unflatten(maBoroughPositions[meCurrentlySelectedBorough].mv2Position
                                    + maBoroughPositions[meCurrentlySelectedBorough].mv2WidthHeight), false) - lv2DevicePosition;

        CgsCore::SPrintf(lacFloatBuffer, KU_VIEW_STATE_BUFFER_LENGTH - 1, "%f", static_cast<f32>(lv2DeviceWidthHeight.X()));
        lacFloatBuffer[KU_VIEW_STATE_BUFFER_LENGTH - 1] = '\0';
        AddOutputAptViewState(macWidthposVar, lacFloatBuffer, true);

        CgsCore::SPrintf(lacFloatBuffer, KU_VIEW_STATE_BUFFER_LENGTH - 1, "%f", static_cast<f32>(lv2DeviceWidthHeight.Y()));
        lacFloatBuffer[KU_VIEW_STATE_BUFFER_LENGTH - 1] = '\0';
        AddOutputAptViewState(macHeightposVar, lacFloatBuffer, true);
    }
}
