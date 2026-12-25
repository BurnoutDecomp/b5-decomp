#include "SharedClasses/World/BrnEnvironmentTimeLineResourceType.h"

#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "SharedClasses/World/BrnEnvironmentTimeLine.h"   // BrnWorld::EnvironmentSettings::TimeLine (owning header)
#include "GameShared/GameClasses/System/Resource/CgsResourceLoadBase.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#define CGS_ARTIST_ENVIRONMENT_TIMELINE_RESOURCE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/World/BrnEnvironmentTimeLineResourceType.cpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnWorld::EnvironmentSettings::TimeLineResourceType::GetTypeID @ 0x82676390
//   BrnWorld::EnvironmentSettings::TimeLineResourceType::FixDown   @ 0x8267E0C8
//   BrnWorld::EnvironmentSettings::TimeLineResourceType::FixUp     @ 0x8267E128
//
// FixUp/FixDown rebase the TimeLine's location-array pointer and each location's two
// array pointers by the rw::Resource's load base (the relocation delta). FixUp
// validates the on-disk version first and, after rebasing each location, NULLs that
// location's keyframe pointer array (the import pass then fills it).
//
// ⭐ 2026-08-16 (env wave, step 9). The former LOCAL `struct TimeLine` / `TimeLineEntry`
// models -- u32 offset slots walked with the console's 12-byte stride and cast to host
// pointers by a local PointerFromU32 -- are RETIRED in favour of the owning header
// SharedClasses/World/BrnEnvironmentTimeLine.h (DWARF-named members, HOST pointers).
// The console strides/offsets do not hold on x64: LocationData is 24 bytes, not 12, and
// mppKeyframes elements are 8 bytes, not 4. See that header's guest-vs-host table.


namespace BrnWorld
{
namespace EnvironmentSettings
{
    // Resource registry type id for the environment-settings TimeLine resource
    // (65555 = 0x10013). Recovered verbatim from GetTypeID @ 0x82676390.
    static const uint32_t KU_ENVIRONMENT_TIMELINE_RESOURCE_TYPE_ID = 65555;

    uint32_t TimeLineResourceType::GetTypeID() const
    {
        return KU_ENVIRONMENT_TIMELINE_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267D270 (vtable slot 0x820A195C; DWARF .cpp:56): the header with the location records,
    // then each location's times and keyframe pointers, every block padded to 16.
    CgsResource::ResourceDescriptor TimeLineResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const TimeLine* lpData = static_cast<const TimeLine*>(lpResource);   // :58

        u32 luSize = rw::BaseResourceDescriptor::SizeAlign(sizeof(TimeLine), 16);   // :61
        luSize += lpData->muLocationCnt * sizeof(TimeLine::LocationData);
        luSize = rw::BaseResourceDescriptor::SizeAlign(luSize, 16);

        for (u32 luLocation = 0, luLocationCnt = lpData->muLocationCnt; luLocation < luLocationCnt; ++luLocation)   // :69
        {
            const TimeLine::LocationData& lLocationData = lpData->mpLocationDatii[luLocation];   // :74
            luSize += lLocationData.muKeyframeCnt * sizeof(f32);
            luSize = rw::BaseResourceDescriptor::SizeAlign(luSize, 16);
            luSize += lLocationData.muKeyframeCnt * sizeof(Keyframe*);
            luSize = rw::BaseResourceDescriptor::SizeAlign(luSize, 16);
        }

        return CgsResource::ResourceDescriptor(luSize, 16);
    }

    void TimeLineResourceType::FixUp(void* lpResource, const rw::Resource& lBaseResource) const
    {
        TimeLine* lpData = static_cast<TimeLine*>(lpResource);
        CGS_ASSERT_STREAM_AT(lpData->muVersion == KU_ENVIRONMENT_TIMELINE_VERSION,
            "Incorrect version for Environment Settings TimeLine; get latest code/tools and rebuild data \n",
            CGS_ARTIST_ENVIRONMENT_TIMELINE_RESOURCE_FILE, 307);

        // ARTIST 0x8267E1C0-0x8267E1D4 rebases the serialized pointer by lane zero.
        lpData->mpLocationDatii = reinterpret_cast<TimeLine::LocationData*>(
            reinterpret_cast<uintptr_t>(lpData->mpLocationDatii) + reinterpret_cast<uintptr_t>(lBaseResource.GetMemoryResource()));

        for (u32 luLocation = 0, luLocationCnt = lpData->muLocationCnt; luLocation < luLocationCnt; ++luLocation)
        {
            TimeLine::LocationData& lLocationData = lpData->mpLocationDatii[luLocation];
            // ARTIST 0x8267E1E8 and 0x8267E208 reload the base for the two serialized pointers.
            lLocationData.mppKeyframes = reinterpret_cast<Keyframe**>(
                reinterpret_cast<uintptr_t>(lLocationData.mppKeyframes) + reinterpret_cast<uintptr_t>(lBaseResource.GetMemoryResource()));
            // ARTIST 0x8267E208-0x8267E210 loads lane zero and adds it to the times pointer.
            lLocationData.mpfKeyframeTimes = reinterpret_cast<f32*>(
                reinterpret_cast<uintptr_t>(lLocationData.mpfKeyframeTimes) + reinterpret_cast<uintptr_t>(lBaseResource.GetMemoryResource()));

            for (u32 luKeyframe = 0, luKeyframeCnt = lLocationData.muKeyframeCnt; luKeyframe < luKeyframeCnt; ++luKeyframe)
                lLocationData.mppKeyframes[luKeyframe] = 0;
        }
    }

    // FixDown @ 0x8267E0C8. The inverse rebase: while mpLocationDatii is still the
    // runtime pointer, un-rebase each location's two pointers, THEN un-rebase
    // mpLocationDatii after the loop. Does NOT touch the keyframe pointer array (no
    // inverse of the FixUp NULLing). void by contract.
    void TimeLineResourceType::FixDown(void* lpResource, const rw::Resource& lrResource) const
    {
        TimeLine* lpData = static_cast<TimeLine*>(lpResource);
        const u32 luLocationCnt = lpData->muLocationCnt;
        for (u32 luLocation = 0; luLocation < luLocationCnt; ++luLocation)
        {
            TimeLine::LocationData& lLocationData = lpData->mpLocationDatii[luLocation];
            // ARTIST 0x8267E0E0 and 0x8267E100 reload lane zero for the two members.
            lLocationData.mpfKeyframeTimes = reinterpret_cast<f32*>(
                reinterpret_cast<uintptr_t>(lLocationData.mpfKeyframeTimes) - reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource()));
            lLocationData.mppKeyframes = reinterpret_cast<Keyframe**>(
                reinterpret_cast<uintptr_t>(lLocationData.mppKeyframes) - reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource()));
        }

        lpData->mpLocationDatii = reinterpret_cast<TimeLine::LocationData*>(
            reinterpret_cast<uintptr_t>(lpData->mpLocationDatii) - reinterpret_cast<uintptr_t>(lrResource.GetMemoryResource()));
    }
}
}
