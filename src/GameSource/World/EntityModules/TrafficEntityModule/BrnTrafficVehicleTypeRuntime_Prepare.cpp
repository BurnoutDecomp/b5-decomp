// VehicleTypeRuntime::Construct (DWARF BrnTrafficVehicleTypeRuntime.cpp, ARTIST 0x827521E8) and Prepare (:89, 0x82761B10).

#include "GameSource/World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.h"

#include "GameSource/Math/BrnMathUtils.h"   // IntMin
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"
#include "GameSource/AttribSys/Generated/classes/burnoutcargraphicsasset.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "rw/math/vpu/matrix44affine_operation.h"

#define CGS_ARTIST_FILE_BRNTRAFFICVEHICLETYPERUNTIME_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/EntityModules/TrafficEntityModule/BrnTrafficVehicleTypeRuntime.cpp"

namespace BrnTraffic
{

void VehicleTypeRuntime::Construct()
{
    mBBoxOffset.SetZero();
    mBBoxHalfSize.SetZero();
    mCabPivot_TrailerPivot_BackAxle_FwdAxle.Set(-1.5f, 1.5f, -1.1f, 1.1f);
    mMass_WheelRadius_Z_W.Set(2000.0f, 0.65f, 0.0f, 0.0f);   // 0x82004D08, 0x82097F40

    for (u32 luPaintColour = 0; luPaintColour < KU_NUM_PAINT_COLOURS_PER_VEHICLE; ++luPaintColour)
    {
        maiPaintColours[luPaintColour] = 0;
    }
    miNumPaintColours = 1;
}

// Called once per vehicle type, when its deformation spec has arrived.
void VehicleTypeRuntime::Prepare(const BrnPhysics::Deformation::StreamedDeformationSpec* lpModel, AttribKey lCarAssetAttribKey)
{
    mAttribKey = lCarAssetAttribKey;

    BrnPhysics::Vehicle::VehicleAttribs lVehicleAttribs;
    Attrib::Gen::burnoutcarasset lBaseCarAsset(mAttribKey, NULL);
    Attrib::Gen::physicsvehiclehandling lHandling(
        const_cast<Attrib::Collection*>(lBaseCarAsset.PhysicsVehicleHandlingAsset().GetCollection()), NULL);
    lVehicleAttribs.Construct();
    lVehicleAttribs.SetupAttribs(lHandling);

    u8 luWheelIdx;
    u8 luWheelCount = static_cast<u8>(lpModel->GetNumWheels());
    Vector3 laWheelPositions[6];
    VecFloat lafWheelRadii[6];

    for (luWheelIdx = 0; luWheelIdx < luWheelCount; luWheelIdx++)
    {
        laWheelPositions[luWheelIdx] = lpModel->GetWheelSpec(luWheelIdx)->mPosition;
        lafWheelRadii[luWheelIdx] = lpModel->GetWheelSpec(luWheelIdx)->mScale.GetY() * 0.5f;
        CGS_ASSERT_STREAM_AT(rw::math::vpu::IsSimilar(lafWheelRadii[0], lafWheelRadii[luWheelIdx]),
                             "Traffic wheels must all be the same size", CGS_ARTIST_FILE_BRNTRAFFICVEHICLETYPERUNTIME_CPP, 115);
    }

    mMass_WheelRadius_Z_W.SetY(lafWheelRadii[0]);
    mCabPivot_TrailerPivot_BackAxle_FwdAxle.SetW(laWheelPositions[1].GetZ());
    mCabPivot_TrailerPivot_BackAxle_FwdAxle.SetZ(laWheelPositions[3].GetZ());

    mBBoxOffset = lpModel->GetCollisionOffset();
    mBBoxHalfSize = lpModel->GetHalfExtents();

    CGS_ASSERT_AT(lVehicleAttribs.mBaseAttribs.GetMass() > 0.0f, "lVehicleAttribs.mBaseAttribs.GetMass() > 0.0f",
                  CGS_ARTIST_FILE_BRNTRAFFICVEHICLETYPERUNTIME_CPP, 125);
    VecFloat lfMass = lVehicleAttribs.mBaseAttribs.GetMass();
    mMass_WheelRadius_Z_W.SetX(lfMass);

    Matrix44Affine lTagPointSpaceToModelSpace =
        rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(lpModel->GetCarModelSpaceToHandlingBodySpaceTransform());
    const BrnPhysics::Deformation::LocatorPointSpecList& lTags = lpModel->GetGenericLocators();
    u32 luTag;
    for (luTag = 0; luTag < lTags.GetNumLocatorPoints(); luTag++)
    {
        switch (lTags.GetLocatorType(luTag))
        {
            case BrnPhysics::Deformation::E_TAGPOINT_ARTICULATIONPOINT_FRONT:
            {
                Vector3 lModelSpaceTagPointPos =
                    rw::math::vpu::TransformPoint(lTags.GetLocatorXform(luTag).Pos(), lTagPointSpaceToModelSpace);
                mCabPivot_TrailerPivot_BackAxle_FwdAxle.SetY(lModelSpaceTagPointPos.GetZ());
                break;
            }
            case BrnPhysics::Deformation::E_TAGPOINT_ARTICULATIONPOINT_REAR:
            {
                Vector3 lModelSpaceTagPointPos =
                    rw::math::vpu::TransformPoint(lTags.GetLocatorXform(luTag).Pos(), lTagPointSpaceToModelSpace);
                mCabPivot_TrailerPivot_BackAxle_FwdAxle.SetX(lModelSpaceTagPointPos.GetZ());
                break;
            }
            default:
                break;
        }
    }

    Attrib::Gen::burnoutcargraphicsasset lGraphicsAsset(
        const_cast<Attrib::Collection*>(lBaseCarAsset.GraphicsAsset().GetCollection()), NULL);
    miNumPaintColours = static_cast<s8>(BrnMath::IntMin(lGraphicsAsset.Num_RandomTrafficColours(), KU_NUM_PAINT_COLOURS_PER_VEHICLE));

    for (u8 luTrafficColourIndex = 0; luTrafficColourIndex < miNumPaintColours; luTrafficColourIndex++)
    {
        maiPaintColours[luTrafficColourIndex] = static_cast<s8>(lGraphicsAsset.RandomTrafficColours(luTrafficColourIndex));
    }
}

}

#undef CGS_ARTIST_FILE_BRNTRAFFICVEHICLETYPERUNTIME_CPP
