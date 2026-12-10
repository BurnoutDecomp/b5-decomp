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
// DWARF BrnCollisionDebugComponent.cpp:34.
const u8 KU_COLLISION_ALPHA = 32;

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

rw::RGBA CollisionDebugComponent::GetTrafficColour(f32 lfAngle)
{
    // flt_820176A8 == 4/pi; the eight threshold branches are the ARTIST body at 0x822A8C50 (DWARF
    // BrnCollisionDebugComponent.cpp:461 lfAngleRatio, eight rw::RGBA constructions).
    const f32 lfAngleRatio = lfAngle * 1.2732395f;
    if (lfAngleRatio < 1.0f) return rw::RGBA(255, 0, 0, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 2.0f) return rw::RGBA(153, 0, 0, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 3.0f) return rw::RGBA(255, 255, 0, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 4.0f) return rw::RGBA(0, 255, 0, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 5.0f) return rw::RGBA(0, 153, 0, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 6.0f) return rw::RGBA(0, 255, 255, KU_COLLISION_ALPHA);
    if (lfAngleRatio < 7.0f) return rw::RGBA(0, 0, 255, KU_COLLISION_ALPHA);
    return rw::RGBA(255, 0, 255, KU_COLLISION_ALPHA);
}

rw::RGBA CollisionDebugComponent::GetSurfaceRenderColour(u8 luSurfaceId)
{
    Attrib::Gen::surface lSurface;
    spWorldEntityModule->GetSurface(luSurfaceId, &lSurface);
    const Vector4& lColour = lSurface.DebugRenderColor();

    CGS_ASSERT_AT(lColour.GetX() >= 0.0f && lColour.GetX() <= 1.0f,
               "lColour.GetX() >= 0.0f && lColour.GetX() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 529);
    CGS_ASSERT_AT(lColour.GetY() >= 0.0f && lColour.GetY() <= 1.0f,
               "lColour.GetY() >= 0.0f && lColour.GetY() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 530);
    CGS_ASSERT_AT(lColour.GetZ() >= 0.0f && lColour.GetZ() <= 1.0f,
               "lColour.GetZ() >= 0.0f && lColour.GetZ() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 531);

    const u32 luRed = static_cast<u8>(lColour.GetX() * 255.0f);
    const u32 luGreen = static_cast<u8>(lColour.GetY() * 255.0f);
    const u32 luBlue = static_cast<u8>(lColour.GetZ() * 255.0f);
    rw::RGBA lSurfaceColour;
    lSurfaceColour.m_rgba = (static_cast<u32>(siSurfaceAlpha) << 24) |
                            (luBlue << 16) | (luGreen << 8) | luRed;
    return lSurfaceColour;
}

rw::RGBA CollisionDebugComponent::GetFlagsRenderColour(CollisionTag lCollisionTag)
{
    // DWARF :558 uint8_t luAlpha; IsDrivable() is the one CollisionTag call it lists, so the fatal flags
    // are read off the tag directly (CollisionTag befriends this class; ARTIST 0x822A8D44 `lhz r11, 2(tag)`
    // and a shift-extract for each flag, where IsDrivable's bool goes through cntlzw). Five rw::RGBA
    // constructions (ARTIST 0x822A8D40..0x822A8E08).
    const u8 luAlpha = 128;
    if (lCollisionTag.IsDrivable() && !(lCollisionTag.mu16MaterialTag & KU_COLLISION_FLAG_FATAL))
    {
        return rw::RGBA(255, 255, 255, luAlpha);
    }
    if (!lCollisionTag.IsDrivable() && !(lCollisionTag.mu16MaterialTag & KU_COLLISION_FLAG_FATAL))
    {
        return rw::RGBA(0, 0, 0, luAlpha);
    }
    if (lCollisionTag.mu16MaterialTag & KU_COLLISION_FLAG_SUPERFATAL)
    {
        return rw::RGBA(255, 255, 0, 255);
    }
    if (!lCollisionTag.IsDrivable() && (lCollisionTag.mu16MaterialTag & KU_COLLISION_FLAG_FATAL))
    {
        return rw::RGBA(255, 0, 0, luAlpha);
    }
    return rw::RGBA(0, 0, 0, 0);
}

rw::RGBA CollisionDebugComponent::GetPolyColour(CollisionTag lCollisionTag,
                                                 s32 liPolySoup)
{
    // DWARF BrnCollisionDebugComponent.cpp:313 RGBA lPolyColour (the returned object: ARTIST zeroes the
    // hidden return slot first, 0x822D8C70), :314 leDrawMode, :329 luSurfaceId, :353/:354
    // leTrafficDirection / lfTrafficAngle, :383 luAISectionIndex, :421 lbIsDrivable. Each arm stores its
    // colour into the slot (a getter's own hidden temp is copied across with lwz / stw).
    rw::RGBA lPolyColour(0, 0, 0, 0);
    const EDrawMode leDrawMode = static_cast<EDrawMode>(siDrawMode);

    CGS_ASSERT_AT(leDrawMode >= 0 && leDrawMode < E_DRAWMODE_COUNT,
               "leDrawMode >= 0 && leDrawMode < E_DRAWMODE_COUNT", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 321);

    switch (leDrawMode)
    {
    case E_DRAWMODE_SURFACES:
    {
        // DecFIGS BrnCollisionDebugComponent.cpp:329 declares this u8 local.
        // ARTIST 0x822D8CE0-0x822D8CF8 still emits separate surface-ID extractions for the test and argument.
        const u8 luSurfaceId = lCollisionTag.GetSurfaceId();
        if (luSurfaceId != 0)
        {
            lPolyColour = GetSurfaceRenderColour(luSurfaceId);
        }
        break;
    }
    case E_DRAWMODE_FLAGS:
        lPolyColour = GetFlagsRenderColour(lCollisionTag);
        break;
    case E_DRAWMODE_ZONES:
        lPolyColour.m_rgba = KAU_ZONE_COLOURS[liPolySoup % 16];
        break;
    case E_DRAWMODE_TRAFFIC:
    {
        f32 lfTrafficAngle = 0.0f;
        const TrafficDirection leTrafficDirection = lCollisionTag.GetTrafficInfo(&lfTrafficAngle);
        switch (leTrafficDirection)
        {
        case E_TRAFFIC_DIRECTION_VALID:
            lPolyColour = GetTrafficColour(lfTrafficAngle);
            break;
        case E_TRAFFIC_DIRECTION_UNKNOWN:
            lPolyColour = rw::RGBA(255, 255, 255, KU_COLLISION_ALPHA);
            break;
        default:
            lPolyColour = rw::RGBA(0, 0, 0, KU_COLLISION_ALPHA);
            break;
        }
        break;
    }
    case E_DRAWMODE_AISECTION:
    {
        const u16 luAISectionIndex = lCollisionTag.GetAISectionIndex();
        if (luAISectionIndex != KI_INVALID_SECTION_INDEX)
        {
            switch (luAISectionIndex % 4)
            {
            case 0: lPolyColour = rw::RGBA(0, 100, 0, KU_COLLISION_ALPHA); break;
            case 1: lPolyColour = rw::RGBA(0, 150, 0, KU_COLLISION_ALPHA); break;
            case 2: lPolyColour = rw::RGBA(0, 200, 0, KU_COLLISION_ALPHA); break;
            default: lPolyColour = rw::RGBA(0, 255, 0, KU_COLLISION_ALPHA); break;
            }
        }
        else
        {
            lPolyColour = rw::RGBA(255, 0, 0, KU_COLLISION_ALPHA);
        }
        break;
    }
    case E_DRAWMODE_DRIVABLE:
    {
        const bool lbIsDrivable = lCollisionTag.IsDrivable();
        if (lbIsDrivable)
        {
            lPolyColour = rw::RGBA(0, 100, 0, KU_COLLISION_ALPHA);
        }
        else
        {
            lPolyColour = rw::RGBA(100, 0, 0, KU_COLLISION_ALPHA);
        }
        break;
    }
    default:
        CGS_FAIL_AT("\nInvalid collision draw mode", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 437);
        break;
    }

    return lPolyColour;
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
    CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 189);
    CGS_ASSERT_AT(lpaPolyPoints != 0, "lpaPolyPoints != NULL", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 190);
    CGS_ASSERT_AT(liNumPolyPoints >= 2, "liNumPolyPoints >= 2", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 191);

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
    const rw::RGBA lPolyColour = GetPolyColour(lCollisionTag, liPolyIndex);

    Vector3 lPolyCentre;
    if (liNumPolyPoints == 4)
    {
        if (siSurfaceAlpha != 0)
        {
            lpDisplay->DrawSolidQuad(laPoints[0], laPoints[1], laPoints[3],
                                     laPoints[2], lPolyColour);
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
                                         lPolyColour);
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
