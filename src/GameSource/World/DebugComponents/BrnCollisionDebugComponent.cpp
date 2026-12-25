#define CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/DebugComponents/BrnCollisionDebugComponent.cpp"
#include "GameSource/World/DebugComponents/BrnCollisionDebugComponent.h"

#include "GameSource/World/EntityModules/WorldEntityModule/BrnWorldEntityModule.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebug3DImmediateRender.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/SceneManager/TriangleCollision/CgsTriangleCollisionDebugComponent.h"
#include "SharedClasses/World/BrnCollisionTag.h"
#include "GameSource/AttribSys/Generated/classes/surface.h"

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
    // Not const: it stands in the initialised data.
    u32 KAU_ZONE_COLOURS[16] =
    {
        0x208080FFu, 0x2000FFFFu, 0x2080FF80u, 0x20FF0000u,
        0x20400080u, 0x20808040u, 0x20FFFF00u, 0x200080FFu,
        0x20FF0080u, 0x20C0C0C0u, 0x20008000u, 0x200000FFu,
        0x20800040u, 0x20000000u, 0x20FFFFFFu, 0x20C08000u,
    };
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
    const Vector4 lColour = lSurface.DebugRenderColor();

    CGS_ASSERT_AT(lColour.GetX() >= 0.0f && lColour.GetX() <= 1.0f,
               "lColour.GetX() >= 0.0f && lColour.GetX() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 529);
    CGS_ASSERT_AT(lColour.GetY() >= 0.0f && lColour.GetY() <= 1.0f,
               "lColour.GetY() >= 0.0f && lColour.GetY() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 530);
    CGS_ASSERT_AT(lColour.GetZ() >= 0.0f && lColour.GetZ() <= 1.0f,
               "lColour.GetZ() >= 0.0f && lColour.GetZ() <= 1.0f", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 531);

    return rw::RGBA(static_cast<u8>(lColour.GetX() * 255.0f),
                    static_cast<u8>(lColour.GetY() * 255.0f),
                    static_cast<u8>(lColour.GetZ() * 255.0f),
                    static_cast<u8>(siSurfaceAlpha));
}

rw::RGBA CollisionDebugComponent::GetFlagsRenderColour(CollisionTag lCollisionTag)
{
    // DWARF :558 uint8_t luAlpha. ARTIST 0x822A8D44 `lhz r11, 2(tag)`, then the header-inline
    // IsDrivable (cntlzw of the masked bit) and IsFatal / IsSuperFatal (shift-extracts of bits 14 / 12,
    // 0x822A8D64 / 0x822A8DB0). Five rw::RGBA constructions (ARTIST 0x822A8D40..0x822A8E08).
    const u8 luAlpha = 128;
    if (lCollisionTag.IsDrivable() && !lCollisionTag.IsFatal())
    {
        return rw::RGBA(255, 255, 255, luAlpha);
    }
    if (!lCollisionTag.IsDrivable() && !lCollisionTag.IsFatal())
    {
        return rw::RGBA(0, 0, 0, luAlpha);
    }
    if (lCollisionTag.IsSuperFatal())
    {
        return rw::RGBA(255, 255, 0, 255);
    }
    if (!lCollisionTag.IsDrivable() && lCollisionTag.IsFatal())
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
        // DecFIGS BrnCollisionDebugComponent.cpp:329 declares this u8 local; LegacySrc tests it and
        // passes a second GetSurfaceId() (ARTIST 0x822D8CE0-0x822D8CF8: two extractions).
        const u8 luSurfaceId = lCollisionTag.GetSurfaceId();
        if (luSurfaceId != 0)
        {
            lPolyColour = GetSurfaceRenderColour(lCollisionTag.GetSurfaceId());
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

// ARTIST 0x822EE728, DWARF :187. The four vertices are moved 0.05 along the normal before drawing.
void CollisionDebugComponent::DrawCollisionPolyCallback(
    CgsDev::Debug3DImmediateRender* lpDisplay,
    void* lpUserData,
    const Vector3* lpaPolyPoints,
    s32 liNumPolyPoints,
    Vector3 lPolyNormal,
    u32 luPolyTag,
    s32 liPolySoupIndex)
{
    CGS_ASSERT_AT(lpDisplay != 0, "lpDisplay != NULL", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 189);
    CGS_ASSERT_AT(lpaPolyPoints != 0, "lpaPolyPoints != NULL", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 190);
    CGS_ASSERT_AT(liNumPolyPoints >= 2, "liNumPolyPoints >= 2", CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 191);

    // DWARF :194..:202.
    const f32 kvfDisplAlongNormal = 0.05f;   // 0x8201497C
    rw::RGBA lPolyColour;
    Vector3 laDisplPolyPoints[4];
    Vector3 lAvgPoint(0.0f, 0.0f, 0.0f);
    u16 lu16PolySurface;
    u16 lu16PolyGroup;
    CollisionTag lCollisionTag;

    laDisplPolyPoints[0] = lpaPolyPoints[0] + lPolyNormal * kvfDisplAlongNormal;
    laDisplPolyPoints[1] = lpaPolyPoints[1] + lPolyNormal * kvfDisplAlongNormal;
    laDisplPolyPoints[2] = lpaPolyPoints[2] + lPolyNormal * kvfDisplAlongNormal;
    laDisplPolyPoints[3] = lpaPolyPoints[3] + lPolyNormal * kvfDisplAlongNormal;

    // ARTIST 0x822EE858..0x822EE8A4: the high half is the material (+2), the low half the group (+0).
    lu16PolySurface = static_cast<u16>(luPolyTag >> 16);
    lu16PolyGroup = static_cast<u16>(luPolyTag);
    lCollisionTag.Construct(lu16PolySurface, lu16PolyGroup);

    lPolyColour = GetPolyColour(lCollisionTag, liPolySoupIndex);

    if (liNumPolyPoints == 4)
    {
        if (siSurfaceAlpha != 0)
        {
            lpDisplay->DrawSolidQuad(laDisplPolyPoints[0], laDisplPolyPoints[1], laDisplPolyPoints[3],
                                     laDisplPolyPoints[2], lPolyColour);
        }
        lpDisplay->DrawQuad(laDisplPolyPoints[0], laDisplPolyPoints[1], laDisplPolyPoints[3], laDisplPolyPoints[2],
                            rw::RGBA(255, 255, 255, 255));
        lAvgPoint = (laDisplPolyPoints[0] + laDisplPolyPoints[1] + laDisplPolyPoints[2] + laDisplPolyPoints[3]) / 4.0f;
    }
    else if (liNumPolyPoints == 3)
    {
        if (siSurfaceAlpha != 0)
        {
            lpDisplay->DrawSolidTriangle(laDisplPolyPoints[0], laDisplPolyPoints[1], laDisplPolyPoints[2], lPolyColour);
        }
        lpDisplay->DrawHollowTriangle(laDisplPolyPoints[0], laDisplPolyPoints[1], laDisplPolyPoints[2],
                                      rw::RGBA(255, 255, 255, 255));
        lAvgPoint = (laDisplPolyPoints[0] + laDisplPolyPoints[1] + laDisplPolyPoints[2]) / 3.0f;
    }
    else
    {
        CGS_FAIL_STREAM_AT("Trying to render a polygon that isn't a triangle or quad",
                           CGS_ARTIST_UNITY_BRNCOLLISIONDEBUGCOMPONENT_CPP_FILE, 267);
    }

    if (sbDrawNormals)
    {
        lpDisplay->DrawArrow(lAvgPoint, lAvgPoint + lPolyNormal, rw::RGBA(255, 255, 255, 255));
    }

    if (sbDrawTags)
    {
        const Vector3 lCenter = (laDisplPolyPoints[0] + laDisplPolyPoints[1] + laDisplPolyPoints[2]) * 0.333f;   // 0x8201DCE8
        if (rw::math::vpu::Magnitude(lCenter - lpDisplay->GetCameraPosition()) < 20.0f)
        {
            char lacStringBuffer[256];
            CgsDev::StrStream lStream(lacStringBuffer, 256);
            const u16 luAISectionIndex = lCollisionTag.GetAISectionIndex();
            lStream << "( " << luAISectionIndex << ")";
            lpDisplay->DrawText(lCenter, lStream.GetBuffer(), 10.0f);
        }
    }
}
}
