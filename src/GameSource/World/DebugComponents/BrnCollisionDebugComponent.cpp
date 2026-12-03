#define CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/DebugComponents/BrnCollisionDebugComponent.cpp"
#include "GameSource/World/DebugComponents/BrnCollisionDebugComponent.h"

#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModule.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionDebugComponent.h"
#include "SharedClasses/World/BrnCollisionTag.h"
#include "GameSource/AttribSys/Generated/classes/surface.h"

#include <math.h>

namespace BrnWorld
{
// DWARF BrnCollisionDebugComponent.h class statics (cpp:31..:40; the PS3 build names them
// BrnWorld::CollisionDebugComponent::sbDrawTags / spWorldEntityModule, 0x128850).
s32 CollisionDebugComponent::siDrawMode = 0;                 // dword_82FAD30C
bool CollisionDebugComponent::sbDrawTags = false;            // byte_82FAD310
bool CollisionDebugComponent::sbDrawNormals = false;         // byte_82FAD311
s32 CollisionDebugComponent::siSurfaceAlpha = 75;            // dword_82CDB59C
const WorldEntityModule* CollisionDebugComponent::spWorldEntityModule = 0; // dword_82FAD2A0

namespace
{
    // ARTIST 0x822D8D34 indexes dword_82CDB660 with liPolyIndex modulo 16.
    const u32 KAU_ZONE_COLOURS[16] =
    {
        0x208080FFu, 0x2000FFFFu, 0x2080FF80u, 0x20FF0000u,
        0x20400080u, 0x20808040u, 0x20FFFF00u, 0x200080FFu,
        0x20FF0080u, 0x20C0C0C0u, 0x20008000u, 0x200000FFu,
        0x20800040u, 0x20000000u, 0x20FFFFFFu, 0x20C08000u,
    };

    rw::RGBA RenderColour(u32 luPacked)
    {
        rw::RGBA lColour;
        lColour.m_rgba = luPacked;
        return lColour;
    }

}

// ARTIST 0x822F9F40. BaseCollisionGenerator::Destruct, called at entry by the
// original body, is the empty function at 0x8284CB38. The remaining stores are the
// mode-list entries and file-static callback state.
void CollisionDebugComponent::Construct(const WorldEntityModule* lpWorldEntityModule)
{
    sbDrawTags = false;
    CgsDev::DebugComponent::Construct();   // ARTIST 0x822F9F68 (folded at 0x8284CB38); PS3 0x128850 order
    spWorldEntityModule = lpWorldEntityModule;
    CgsSceneManager::TriangleCollisionDebugComponent::RegisterDrawCollisionPolyCallback(
        &CollisionDebugComponent::DrawCollisionPolyCallback, 0);

    maDrawModeList[0].miValue = E_DRAWMODE_SURFACES;
    maDrawModeList[0].mpcName = "Surfaces";
    maDrawModeList[1].miValue = E_DRAWMODE_FLAGS;
    maDrawModeList[1].mpcName = "Surface flags";
    maDrawModeList[2].miValue = E_DRAWMODE_ZONES;
    maDrawModeList[2].mpcName = "Collision zones";
    maDrawModeList[3].miValue = E_DRAWMODE_TRAFFIC;
    maDrawModeList[3].mpcName = "Traffic colours";
    maDrawModeList[4].miValue = E_DRAWMODE_AISECTION;
    maDrawModeList[4].mpcName = "AI Sections";
    maDrawModeList[5].miValue = E_DRAWMODE_DRIVABLE;
    maDrawModeList[5].mpcName = "Is Drivable";
}

// ARTIST 0x822A8B80. Four variables in exact original order, including the dropdown's
// option table and both signed integer ranges.
void CollisionDebugComponent::OnActivate()
{
    RegisterVariable(&siDrawMode, "Draw mode");
    SetOptions(&siDrawMode, maDrawModeList);
    SetRange(&siDrawMode, 0, 5);

    RegisterVariable(&sbDrawNormals, "Draw normals");

    RegisterVariable(&siSurfaceAlpha, "Surface alpha");
    SetRange(&siSurfaceAlpha, 0, 255);

    RegisterVariable(&sbDrawTags, "Draw tags");
}

u32 CollisionDebugComponent::GetTrafficColour(f32 lfValue)
{
    // flt_820176A8 == 4/pi; the eight threshold branches are the ARTIST body at 0x822A8C50.
    const f32 lfScaled = lfValue * 1.2732395f;
    if (lfScaled < 1.0f) return 0x200000FFu;
    if (lfScaled < 2.0f) return 0x20000099u;
    if (lfScaled < 3.0f) return 0x2000FFFFu;
    if (lfScaled < 4.0f) return 0x2000FF00u;
    if (lfScaled < 5.0f) return 0x20009900u;
    if (lfScaled < 6.0f) return 0x20FFFF00u;
    if (lfScaled < 7.0f) return 0x20FF0000u;
    return 0x20FF00FFu;
}

u32 CollisionDebugComponent::GetSurfaceRenderColour(u8 luSurfaceId)
{
    Attrib::Gen::surface lSurface;
    spWorldEntityModule->GetSurface(luSurfaceId, &lSurface);
    const f32 (&laColour)[4] = lSurface.DebugRenderColor();

    CGS_ASSERT_AT(laColour[0] >= 0.0f && laColour[0] <= 1.0f,
               "lColour.GetX() >= 0.0f && lColour.GetX() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 529);
    CGS_ASSERT_AT(laColour[1] >= 0.0f && laColour[1] <= 1.0f,
               "lColour.GetY() >= 0.0f && lColour.GetY() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 530);
    CGS_ASSERT_AT(laColour[2] >= 0.0f && laColour[2] <= 1.0f,
               "lColour.GetZ() >= 0.0f && lColour.GetZ() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 531);

    const u32 luRed = static_cast<u8>(laColour[0] * 255.0f);
    const u32 luGreen = static_cast<u8>(laColour[1] * 255.0f);
    const u32 luBlue = static_cast<u8>(laColour[2] * 255.0f);
    return (static_cast<u32>(siSurfaceAlpha) << 24) |
           (luBlue << 16) | (luGreen << 8) | luRed;
}

u32 CollisionDebugComponent::GetFlagsRenderColour(CollisionTag lCollisionTag)
{
    const u16 luMaterialTag = lCollisionTag.GetMaterialTag();
    const bool lbDrivable = (luMaterialTag & KU_COLLISION_FLAG_DRIVEABLE) != 0;
    const bool lbFatal = (luMaterialTag & KU_COLLISION_FLAG_FATAL) != 0;
    const bool lbSuperFatal = (luMaterialTag & KU_COLLISION_FLAG_SUPERFATAL) != 0;

    if (lbDrivable && !lbFatal)
    {
        return 0x80FFFFFFu;
    }
    if (!lbDrivable && !lbFatal)
    {
        return 0x80000000u;
    }
    if (lbSuperFatal)
    {
        return 0xFF00FFFFu;
    }
    if (!lbDrivable && lbFatal)
    {
        return 0x800000FFu;
    }
    return 0;
}

u32 CollisionDebugComponent::GetPolyColour(CollisionTag lCollisionTag,
                                            s32 liPolyIndex)
{
    CGS_ASSERT_AT(siDrawMode >= E_DRAWMODE_SURFACES &&
                   siDrawMode < E_DRAWMODE_COUNT,
               "leDrawMode >= 0 && leDrawMode < E_DRAWMODE_COUNT", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 321);

    switch (siDrawMode)
    {
    case E_DRAWMODE_SURFACES:
    {
        const u8 luSurfaceId = lCollisionTag.GetSurfaceId();
        return (luSurfaceId != 0) ? GetSurfaceRenderColour(luSurfaceId) : 0;
    }
    case E_DRAWMODE_FLAGS:
        return GetFlagsRenderColour(lCollisionTag);
    case E_DRAWMODE_ZONES:
        return KAU_ZONE_COLOURS[liPolyIndex % 16];
    case E_DRAWMODE_TRAFFIC:
    {
        f32 lfTrafficAngle = 0.0f;
        const TrafficDirection leTraffic =
            lCollisionTag.GetTrafficInfo(&lfTrafficAngle);
        if (leTraffic == E_TRAFFIC_DIRECTION_UNKNOWN)
        {
            return 0x20FFFFFFu;
        }
        if (leTraffic == E_TRAFFIC_DIRECTION_NO_LANES)
        {
            return 0x20000000u;
        }
        return GetTrafficColour(lfTrafficAngle);
    }
    case E_DRAWMODE_AISECTION:
    {
        const u16 luSectionIndex = lCollisionTag.GetAISectionIndex();
        if (luSectionIndex == KI_INVALID_SECTION_INDEX)
        {
            return 0x200000FFu;
        }
        switch (luSectionIndex % 4)
        {
        case 0: return 0x20006400u;
        case 1: return 0x20009600u;
        case 2: return 0x2000C800u;
        default: return 0x2000FF00u;
        }
    }
    case E_DRAWMODE_DRIVABLE:
        return lCollisionTag.IsDrivable() ? 0x20006400u : 0x20000064u;
    default:
        CGS_FAIL_AT("\nInvalid collision draw mode", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 437);
        return 0;
    }
}

// ARTIST 0x822EE728. This callback receives up to four polygon vertices. Each is
// offset by the supplied normal*0.05 before drawing, matching the X360 VMX madds.
void CollisionDebugComponent::DrawCollisionPolyCallback(
    CgsDev::Debug3DImmediateRender* lpDisplay,
    void* lpUserData,
    const Vector3* lpaPolyPoints,
    s32 liNumPolyPoints,
    Vector3 lNormal,
    u32 luCollisionTag,
    s32 liPolyIndex)
{
    (void)lpUserData;
    CGS_ASSERT(lpDisplay != 0, "lpDisplay != NULL");
    CGS_ASSERT(lpaPolyPoints != 0, "lpaPolyPoints != NULL");
    CGS_ASSERT(liNumPolyPoints >= 2, "liNumPolyPoints >= 2");

    Vector3 laPoints[4];
    const f32 lfNormalOffset = 0.05f;
    const rw::math::vpu::VectorIntrinsic lvfNormalOffset =
        __vspltw(__lvlx(&lfNormalOffset, 0), 0);
    for (s32 liPoint = 0; liPoint < 4; ++liPoint)
    {
        laPoints[liPoint] = Vector3(__vmaddfp(lNormal.mV, lvfNormalOffset,
                                              lpaPolyPoints[liPoint].mV));
    }

    // ARTIST 0x822EE884/0x822EE8A4 stores the high half at material +2 and
    // the low half at group +0.
    CollisionTag lCollisionTag;
    lCollisionTag.Construct(static_cast<u16>(luCollisionTag >> 16),
                            static_cast<u16>(luCollisionTag));
    const u32 luColour = GetPolyColour(lCollisionTag, liPolyIndex);

    Vector3 lPolyCentre;
    if (liNumPolyPoints == 4)
    {
        if (siSurfaceAlpha != 0)
        {
            lpDisplay->DrawSolidQuad(laPoints[0], laPoints[1], laPoints[3],
                                     laPoints[2], RenderColour(luColour));
        }
        lpDisplay->DrawQuad(laPoints[0], laPoints[1], laPoints[3], laPoints[2],
                            RenderColour(0xFFFFFFFFu));
        const Vector3 lFirstPair(__vaddfp(laPoints[0].mV, laPoints[1].mV));
        const Vector3 lSecondPair(__vaddfp(laPoints[2].mV, laPoints[3].mV));
        const Vector3 lPointSum(__vaddfp(lFirstPair.mV, lSecondPair.mV));
        const f32 lfQuarter = 0.25f;
        lPolyCentre = Vector3(__vmulfp(lPointSum.mV, __vspltw(__lvlx(&lfQuarter, 0), 0)));
    }
    else if (liNumPolyPoints == 3)
    {
        if (siSurfaceAlpha != 0)
        {
            lpDisplay->DrawSolidTriangle(laPoints[0], laPoints[1], laPoints[2],
                                         RenderColour(luColour));
        }
        lpDisplay->DrawHollowTriangle(laPoints[0], laPoints[1], laPoints[2],
                                      RenderColour(0xFFFFFFFFu));
        const Vector3 lFirstPair(__vaddfp(laPoints[0].mV, laPoints[1].mV));
        const Vector3 lPointSum(__vaddfp(lFirstPair.mV, laPoints[2].mV));
        const f32 lfThird = 1.0f / 3.0f;
        lPolyCentre = Vector3(__vmulfp(lPointSum.mV, __vspltw(__lvlx(&lfThird, 0), 0)));
    }
    else
    {
        CGS_FAIL(
                   "Trying to render a polygon that isn't a triangle or quad");
    }

    if (sbDrawNormals)
    {
        const Vector3 lNormalEnd(__vaddfp(lPolyCentre.mV, lNormal.mV));
        lpDisplay->DrawArrow(lPolyCentre, lNormalEnd, RenderColour(0xFFFFFFFFu));
    }

    if (sbDrawTags)
    {
        const Vector3 lFirstPair(__vaddfp(laPoints[0].mV, laPoints[1].mV));
        const Vector3 lPointSum(__vaddfp(lFirstPair.mV, laPoints[2].mV));
        const f32 lfThird = 0.333f;
        const Vector3 lTagPosition(
            __vmulfp(lPointSum.mV, __vspltw(__lvlx(&lfThird, 0), 0)));
        const Vector3 lCameraPosition = lpDisplay->GetCameraPosition();
        const f32 lfDX = lTagPosition.GetX().GetFloat() - lCameraPosition.GetX().GetFloat();
        const f32 lfDY = lTagPosition.GetY().GetFloat() - lCameraPosition.GetY().GetFloat();
        const f32 lfDZ = lTagPosition.GetZ().GetFloat() - lCameraPosition.GetZ().GetFloat();
        if (sqrtf(lfDX * lfDX + lfDY * lfDY + lfDZ * lfDZ) < 20.0f)
        {
            CgsDev::SimpleStrStream lStream;
            lStream << "( " << static_cast<s32>(lCollisionTag.GetAISectionIndex()) << ")";
            lpDisplay->DrawText(lTagPosition, lStream.GetBuffer(), 10.0f);
        }
    }
}
}
