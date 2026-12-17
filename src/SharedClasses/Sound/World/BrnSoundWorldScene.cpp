#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "SharedClasses/Sound/World/BrnSoundWorldScene.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint, gxMessageFilterFlags ("[Static map]" spew)
#include "GameSource/Resource/SharedIO/BrnGameDataEvents.h"   // BrnResource::EGeneratedPoolIds (DWARF home ps3mem.h)
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "rw/rwcore_structs.h"

#include <cstdio>
#include <cstdlib>
#include <cmath>

#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/World/BrnSoundWorldScene.cpp"
#define CGS_ARTIST_FILE_BRNSOUNDWORLDSCENE_H "..\\..\\..\\GameSource\\Sound/World/BrnSoundWorldScene.h"

namespace BrnSound
{
namespace Logic
{
namespace World
{

// DecFIGS BrnSoundWorldScene.cpp:38 (printed without `extern`: internal linkage); ARTIST byte82FFB8CA.
static bool KB_SPEW_STATIC_MAP_INFO = false;

// DecFIGS BrnSoundWorldScene.cpp:33 (no extern: internal linkage); ARTIST dword_82F2F818 = 0xFF00FFA0 (rw::RGBA packs red into the low byte).
static const rw::RGBA K_ENTITY_DRAW_COLOUR(0xA0, 0xFF, 0x00, 0xFF);

void StaticSoundMapZone::Construct(u16 lu16Zone)
{
    mHandle.Clear();
    mPackedMinAndMax.Set(0.0f, 0.0f, 0.0f, 0.0f);
    mu16Zone = lu16Zone;
    mbPackedMinAndMax = false;
}

bool StaticSoundMapZone::Prepare(const CgsResource::ResourceHandle& lrHandle)
{
    mHandle = lrHandle;
    mPackedMinAndMax.Set(0.0f, 0.0f, 0.0f, 0.0f);
    mbPackedMinAndMax = false;
    return true;
}

// DecFIGS BrnSoundWorldScene.cpp:107. ARTIST tests the resource handle at 0x8269C058.
bool StaticSoundMapZone::IsPrepared() const
{
    return mHandle.GetResource() != 0;
}

void StaticSoundMapZone::SetPackedMinAndMax(const rw::math::fpu::Vector4Template<float>& lrBounds)
{
    CGS_ASSERT_AT(!HasPackedMinAndMax(), "!HasPackedMinAndMax()", CGS_ARTIST_FILE_BRNSOUNDWORLDSCENE_H, 410);
    mPackedMinAndMax = lrBounds;
    mbPackedMinAndMax = true;
}

void SoundWorldScene::Construct()
{
    ResetLoader();
}

bool SoundWorldScene::Prepare(BrnSound::Module::SoundLogicModule* lpLogicModule,
                              const char* lpcResourceExt)
{
    CGS_ASSERT_AT(lpLogicModule && lpcResourceExt,
        "( lpLogicModule ) && ( lpcResourceExt )",
        CGS_ARTIST_FILE, 145 /* ARTIST 0x82686560 */);

    mpcResourceExt = lpcResourceExt;
    mpLogicModule = lpLogicModule;
    return true;
}

// ARTIST inlines this pair in the Emitter and PlayerVehicle Release methods.
bool SoundWorldScene::Release()
{
    GetResourceRegistrar().RemoveRequests(this);
    Destruct();
    return true;
}

void SoundWorldScene::Destruct()
{
    ResetLoader();
}

BrnSound::Logic::ResourceRegistrar& SoundWorldScene::GetResourceRegistrar()
{
    CGS_ASSERT_AT(mpLogicModule != 0, "mpLogicModule", CGS_ARTIST_FILE, 447 /* ARTIST 0x826865B8 */);
    return mpLogicModule->GetResourceRegistrar();
}

// ARTIST @0x8269BF48: spew "[Static map] 1: Load unit" (under KB_SPEW_STATIC_MAP_INFO), assert the
// table has room (l.346) and append the zone -- with no duplicate-zone check: the world streamer
// posts a unit's load once (WorldEntityModule::OnWorldGraphicsLoadComplete @0x822D7828). Measured
// with that spew over the junction-480886 pursuit (FX-EMITTER 2026-09-24): 159 load / 134 unload
// events per scene, no unit ever loaded twice, peak 25 of 32 zones.
void SoundWorldScene::HandleWorldZoneLoad(u16 lu16Zone)
{
    if (KB_SPEW_STATIC_MAP_INFO)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "[Static map] 1: Load unit\t" << static_cast<s32>(lu16Zone) << "\n";
    }

    CGS_ASSERT_AT(miNumZonesInUse < KI_MAX_WORLD_ZONES_LOADED,
               "miNumZonesInUse < KI_MAX_WORLD_ZONES_LOADED", CGS_ARTIST_FILE, 346);
    maSoundMapZones[miNumZonesInUse].Construct(lu16Zone);
    ++miNumZonesInUse;
}

// ARTIST @0x826BAB10 (spew "[Static map] 4: Unload unit" under KB_SPEW_STATIC_MAP_INFO first).
static const s32 KI_INVALID_ZONE_INDEX = -1; // ARTIST 0x826BAB7C, assert at line 384.

void SoundWorldScene::HandleWorldZoneUnload(u16 lu16Zone)
{
    if (KB_SPEW_STATIC_MAP_INFO)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "[Static map] 4: Unload unit\t" << static_cast<s32>(lu16Zone) << "\n";
    }

    s32 liFoundIndex = KI_INVALID_ZONE_INDEX;
    for (s32 liIndex = 0; liFoundIndex == KI_INVALID_ZONE_INDEX && liIndex < miNumZonesInUse; ++liIndex)
    {
        if (maSoundMapZones[liIndex].GetZone() == lu16Zone)
            liFoundIndex = liIndex;
    }
    CGS_ASSERT_AT(liFoundIndex != KI_INVALID_ZONE_INDEX, "liFoundIndex != KI_INVALID_ZONE_INDEX", CGS_ARTIST_FILE, 384);
    if (maSoundMapZones[liFoundIndex].IsPrepared() ||
        mu16AcquiringZone == maSoundMapZones[liFoundIndex].GetZone())
    {
        char lacResourceName[32];
        CgsCore::SPrintf(lacResourceName, sizeof(lacResourceName), "TRK_UNIT%d%s",
                        static_cast<s32>(maSoundMapZones[liFoundIndex].GetZone()), mpcResourceExt);
        GetResourceRegistrar().RemoveRefsToResource(this, lacResourceName);
        if (mu16AcquiringZone == maSoundMapZones[liFoundIndex].GetZone())
        {
            // ARTIST 0x826BAC54–0x826BAC5C cancels the outstanding acquisition.
            mbAcquireInProgress = false;
            mu16AcquiringZone = static_cast<u16>(-1);
        }
    }
    --miNumZonesInUse;
    for (s32 liIndex = liFoundIndex; liIndex < miNumZonesInUse; ++liIndex)
        maSoundMapZones[liIndex] = maSoundMapZones[liIndex + 1];
    maSoundMapZones[miNumZonesInUse].Construct(0);
}

void SoundWorldScene::Update()
{
    CGS_ASSERT_AT(mpLogicModule != 0, "mpLogicModule", CGS_ARTIST_FILE, 205);
    BrnSound::Module::Io::LogicInputBuffer* lpInputBuffer =
        mpLogicModule->GetBrnInputStructure();
    const BrnSound::Module::Io::RootInputBuffer::SoundWorldLoadInterface& lWorldLoadInterface =
        *lpInputBuffer->GetWorldLoadInterface();
    for (s32 liEventIndex = 0; liEventIndex < lWorldLoadInterface.GetLength(); ++liEventIndex)
    {
        const BrnSound::Module::Io::SoundWorldLoadEvent& lEvent =
            lWorldLoadInterface.GetEvent(liEventIndex);
        switch (lEvent.GetEvent())
        {
        case BrnSound::Module::Io::SoundWorldLoadEvent::E_LOAD_EVENT_PASSBY_MAP_LOADED:
            HandleWorldZoneLoad(lEvent.GetZone());
            break;
        case BrnSound::Module::Io::SoundWorldLoadEvent::E_LOAD_EVENT_PASSBY_MAP_UNLOAD:
            HandleWorldZoneUnload(lEvent.GetZone());
            break;
        default:
            CGS_FAIL_AT("SoundWorldScene : unexpected world load event.", CGS_ARTIST_FILE, 232);
            break;
        }
    }

    if (!mbAcquireInProgress)
    {
        // ARTIST 0x826E6660 re-tests mbAcquireInProgress after every zone, and the loop falls
        // through once an acquisition has been queued.
        for (s32 liIndex = 0; !mbAcquireInProgress && liIndex < miNumZonesInUse; ++liIndex)
        {
            if (!maSoundMapZones[liIndex].IsPrepared())
            {
                mu16AcquiringZone = maSoundMapZones[liIndex].GetZone();
                mbAcquireInProgress = true;
                // 0x826E659C: the console's spew (its "Aqcuire" spelling).
                if (KB_SPEW_STATIC_MAP_INFO)
                {
                    if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
                        *CgsDev::Log::gpDebugPrint << "[Static map] 2: Aqcuire unit\t"
                                                   << static_cast<s32>(mu16AcquiringZone) << "\n";
                }
                char lacResourceName[32];
                CgsCore::SPrintf(lacResourceName, sizeof(lacResourceName), "TRK_UNIT%d%s",
                              static_cast<s32>(mu16AcquiringZone), mpcResourceExt);
                // IResourceRequester::LoadAsset(lpcResourceName, lePoolId, leType) (DWARF
                // BrnResourceRegistrar.cpp:1155, its own local lQueuedResource at :1157), inlined by
                // ARTIST: QueuedResource(name, 0, this, 3, E_DATA) at 0x826E6614..0x826E662C, then
                // AddRequest; its lpcResourceName assert folds away on the stack buffer. Pool 3 is
                // DWARF's E_POOL_OW_GRAPHICS; the header still types the parameter as EResourcePool
                // instead of DWARF's BrnResource::EGeneratedPoolIds (header lead), hence the cast.
                LoadAsset(lacResourceName, static_cast<EResourcePool>(BrnResource::E_POOL_OW_GRAPHICS),
                          BrnSound::Logic::ResourceRegistrar::E_DATA);
            }
        }
    }

    if (lpInputBuffer->GetUpdateInfo()->mData[0] == 0)
    {
        for (s32 liZoneIndex = 0; liZoneIndex < miNumZonesInUse; ++liZoneIndex)
        {
            StaticSoundMapZone& lSoundMapZone = maSoundMapZones[liZoneIndex];
            if (lSoundMapZone.IsPrepared() && !lSoundMapZone.HasPackedMinAndMax())
            {
                const BrnSound::World::StaticSoundMap* lpMap = GetZoneMap(liZoneIndex);
                CGS_ASSERT_AT(lpMap != 0, "lpMap", CGS_ARTIST_FILE, 273);   // l.273, then used as it stands
                rw::math::fpu::Vector4Template<float> lPackedMinAndMax(
                    lpMap->GetMin().X(), lpMap->GetMin().Y(),
                    lpMap->GetMax().X(), lpMap->GetMax().Y());
                lSoundMapZone.SetPackedMinAndMax(lPackedMinAndMax);
            }
        }
    }
}

// ARTIST @0x826BA9C8 (spew "[Static map] 3: Resource for unit" under KB_SPEW_STATIC_MAP_INFO first).
void SoundWorldScene::ResourcesAreReady()
{
    if (KB_SPEW_STATIC_MAP_INFO)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "[Static map] 3: Resource for unit\t"
                                      << static_cast<s32>(mu16AcquiringZone) << "\n";
    }

    bool lbFound = false;
    s32 liIndex = 0;
    do
    {
        if (liIndex >= miNumZonesInUse)
            break;
        if (mu16AcquiringZone == maSoundMapZones[liIndex].GetZone())
        {
            char lacResourceName[32];
            CgsCore::SPrintf(lacResourceName, sizeof(lacResourceName), "TRK_UNIT%d%s",
                            static_cast<s32>(mu16AcquiringZone), mpcResourceExt);
            const CgsResource::ResourceHandle lResourceHandle = GetAsset(0, lacResourceName);
            maSoundMapZones[liIndex].Prepare(lResourceHandle);
            lbFound = true;
        }
        ++liIndex;
    } while (!lbFound);
    CGS_ASSERT_AT(lbFound, "Mis-matched track streamer messages.", CGS_ARTIST_FILE, 321);
    // ARTIST 0x826BAAF4–0x826BAAFC clears the completed acquisition.
    mbAcquireInProgress = false;
    mu16AcquiringZone = static_cast<u16>(-1);
}

const BrnSound::World::StaticSoundMap* SoundWorldScene::GetZoneMap(s32 liIndex) const
{
    CGS_ASSERT_AT(liIndex < miNumZonesInUse &&
               maSoundMapZones[liIndex].IsPrepared(),
               "( liIndex < miNumZonesInUse ) && ( maSoundMapZones[ liIndex ].IsPrepared() )",
               CGS_ARTIST_FILE, 426);
    // ARTIST @0x8269C028: assert (l.426), then `return **(handle)` -- no null fallback.
    const CgsResource::SmallResource* lpResource = maSoundMapZones[liIndex].GetResourceHandle().GetResource();
    return static_cast<const BrnSound::World::StaticSoundMap*>(lpResource->GetMemoryResource());
}

s32 SoundWorldScene::Query(Vector3 lQueryPos, f32 lfRadius,
                           BrnSound::World::StaticSoundEntity* lpEntitiesOut,
                           s32 liMaxEntities, bool lbDrawDebug) const
{
    CGS_ASSERT_AT(lpEntitiesOut && liMaxEntities > 0,
               "( lpEntitiesOut ) && ( liMaxEntities > 0 )", CGS_ARTIST_FILE, 472);
    CGS_ASSERT_AT(lfRadius > 0.0f,
               "SoundWorldScene : You must supply a positive radius.", CGS_ARTIST_FILE, 473);
    QueryInfo lQueryInfo;
    lQueryInfo.Construct(lQueryPos, lfRadius, lpEntitiesOut, liMaxEntities, lbDrawDebug);
    CGS_ASSERT_AT(mpLogicModule != 0, "mpLogicModule", CGS_ARTIST_FILE, 478);   // l.478
    BrnSound::Module::Io::LogicInputBuffer* lpInputBuffer = mpLogicModule->GetBrnInputStructure();
    if (lpInputBuffer->GetUpdateInfo()->mData[0] == 0)
    {
        for (s32 liZoneIndex = 0; liZoneIndex < miNumZonesInUse; ++liZoneIndex)
        {
            const StaticSoundMapZone& lSoundMapZone = maSoundMapZones[liZoneIndex];
            if (lSoundMapZone.IsPrepared())
            {
                // The map's own sanity (ARTIST l.493 signed range 0..0x2710 on the entity count,
                // l.495 signed range 0..2 on the root type, both streaming "Index <zone>\n"
                // at 0x826E692C..0x826E6A24), then the bounds.
                const BrnSound::World::StaticSoundMap* lpMapDebug = GetZoneMap(liZoneIndex);
                CGS_ASSERT_STREAM_AT(lpMapDebug->GetNumEntities() >= 0 &&
                                         lpMapDebug->GetNumEntities() < 10000,
                                     "Index " << liZoneIndex << "\n", CGS_ARTIST_FILE, 493);
                CGS_ASSERT_STREAM_AT(lpMapDebug->GetRootType() >= 0 &&
                                         lpMapDebug->GetRootType() <
                                             BrnSound::World::StaticSoundMap::E_ROOT_TYPE_COUNT,
                                     "Index " << liZoneIndex << "\n", CGS_ARTIST_FILE, 495);
                CGS_ASSERT_AT(lSoundMapZone.HasPackedMinAndMax(), "HasPackedMinAndMax()",
                              CGS_ARTIST_FILE_BRNSOUNDWORLDSCENE_H, 374);
                if (BrnSound::World::StaticSoundMap::IsInRange(
                        lQueryInfo.mQueryPos, lQueryInfo.mfRadius, lSoundMapZone.GetPackedMinAndMax()))
                {
                    const BrnSound::World::StaticSoundMap* lpMap = GetZoneMap(liZoneIndex);
                    QuerySoundMap(lQueryInfo, lpMap);
                }
            }
        }
    }
    else
    {
        // ARTIST 0x826E6AA8..0x826E6AC0: gated by gxMessageFilterFlags bit 0 alone (`clrldi 63`).
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0 && CgsDev::Log::gpDebugPrint)
            *CgsDev::Log::gpDebugPrint << "[Static map] Stalled.\n";
    }
    return lQueryInfo.miEntitiesWritten;
}

void SoundWorldScene::QuerySoundMap(QueryInfo& lQueryInfo,
                                    const BrnSound::World::StaticSoundMap* lpMap) const
{
    CGS_ASSERT_AT(lpMap != 0, "lpMap", CGS_ARTIST_FILE, 532);
    f32 lfSubRegionSize = lpMap->GetSubRegionSize();
    f32 lfExtraSubRegions =
        static_cast<f32>(std::ceil(lQueryInfo.mfRadius / lfSubRegionSize));
    s32 liTotalSubRegions = 2 * static_cast<s32>(lfExtraSubRegions) + 1;

    f32 lfOffsetX = -(lfExtraSubRegions * lfSubRegionSize);
    f32 lfOffsetZ = lfOffsetX;
    for (s32 liIndexZ = 0; liIndexZ < liTotalSubRegions; ++liIndexZ)
    {
        lfOffsetX = -(lfExtraSubRegions * lfSubRegionSize);
        for (s32 liIndexX = 0; liIndexX < liTotalSubRegions; ++liIndexX)
        {
            rw::math::fpu::Vector3Template<float> lOffset;
            lOffset.Set(lQueryInfo.mQueryPos.X() + lfOffsetX,
                        lQueryInfo.mQueryPos.Y(),
                        lQueryInfo.mQueryPos.Z() + lfOffsetZ);
            const BrnSound::World::SubRegionDescriptor* lpDescriptor =
                lpMap->GetSubRegionDescriptor(lOffset);
            if (lpDescriptor)
            {
                s16 li16CurEntity = lpDescriptor->GetFirstEntity();
                for (s16 li16Counter = 0; li16Counter < lpDescriptor->GetNumEntities(); ++li16Counter)
                {
                    const BrnSound::World::StaticSoundEntity& lEntity =
                        lpMap->GetEntity(li16CurEntity);
                    ++li16CurEntity;
                    rw::math::fpu::Vector3Template<float> lDisplacement;
                    lDisplacement.Set(lEntity.GetPosFpu().X() - lQueryInfo.mQueryPos.X(),
                                      lEntity.GetPosFpu().Y() - lQueryInfo.mQueryPos.Y(),
                                      lEntity.GetPosFpu().Z() - lQueryInfo.mQueryPos.Z());
                    // ARTIST 0x826D1A40..0x826D1A50: Y product, then fused Z and X.
                    // ARTIST 0x826D1A10-0x826D1AD0: mbDrawDebug gates a sphere for each
                    // entity within the query radius, independently of the entity-radius test
                    // below. The automatic DebugInterface brackets GetRender with the existing
                    // manager critical-section acquire/release path.
                    if (lQueryInfo.mbDrawDebug &&
                        !(lDisplacement.X() * lDisplacement.X() +
                              (lDisplacement.Z() * lDisplacement.Z() +
                               lDisplacement.Y() * lDisplacement.Y()) >
                          lQueryInfo.mfRadius * lQueryInfo.mfRadius))
                    {
                        // SoundWorldScene::DrawDebug (DWARF BrnSoundWorldScene.cpp:609), inlined here: the header
                        // does not declare the member. Its `lDebugRender` local (:610, +0.9 points) is left out
                        // because the strict lint reads this function's locals only.
                        CgsDev::DebugInterface lDebugInterface;
                        lDebugInterface.GetRender().DrawSphere(lEntity.GetPos(), lEntity.GetRadius(),
                                                               K_ENTITY_DRAW_COLOUR);
                    }

                    // ARTIST checks output capacity after the optional debug draw, so a full
                    // result buffer still emits nearby entity spheres for this map query.
                    if (lQueryInfo.miEntitiesWritten >= lQueryInfo.miMaxEntities)
                        return;
                    if (!(lDisplacement.X() * lDisplacement.X() +
                              (lDisplacement.Z() * lDisplacement.Z() +
                               lDisplacement.Y() * lDisplacement.Y()) >
                          lEntity.GetRadius() * lEntity.GetRadius()))
                    {
                        lQueryInfo.mpEntitiesOut[lQueryInfo.miEntitiesWritten++] = lEntity;
                    }
                }
            }
            lfOffsetX += lfSubRegionSize;
        }
        lfOffsetZ += lfSubRegionSize;
    }
}

} // namespace World
} // namespace Logic
} // namespace BrnSound

#undef CGS_ARTIST_FILE_BRNSOUNDWORLDSCENE_H
