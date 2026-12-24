#include "SharedClasses/World/BrnEnvironmentKeyframeResourceType.h"

#include "GameSource/World/EnvironmentSettings/BrnEnvironmentKeyframe.h"
#include "types.hpp"
#include "rw/rwcore_structs.h"   // rw::BaseResourceDescriptors<5> for the descriptor
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#define CGS_ARTIST_ENVIRONMENT_KEYFRAME_RESOURCE_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/World/BrnEnvironmentKeyframeResourceType.cpp"

namespace BrnWorld
{
namespace EnvironmentSettings
{

// ARTIST 0x82678C54 compares the version as an unsigned word.
static const u32 KU_KEYFRAME_RESOURCE_VERSION = 8;

// Resource registry type id for the environment-settings keyframe resource
// (0x10012). Recovered verbatim from GetTypeID @ 0x82676380.
uint32_t KeyframeResourceType::GetTypeID() const
{
    return 65554;
}

// FLAG: fixed serialised size 0x240 (576) bytes, taken verbatim from the X360
// `li r9, 0x240` immediate. The on-disk keyframe payload is a fixed-size record;
// the descriptor does not depend on the resource contents (lpResource unused).
static const u32 KU_KEYFRAME_SERIALISED_SIZE = 0x240;

// GetSerialisedResourceDescriptor @ 0x8267D220. Returns the five-entry serialised
// resource descriptor with a fixed first-entry size of 0x240 and alignment 16;
// the remaining four entries are {size = 0, alignment = 1}. Returned by value
// (X360 sret in r3); lpResource is not read.
CgsResource::ResourceDescriptor
KeyframeResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
{
    // DecFIGS BrnEnvironmentKeyframeResourceType.cpp:58 names luSize.
    const u32 luSize = KU_KEYFRAME_SERIALISED_SIZE;
    return CgsResource::ResourceDescriptor(luSize, 16); // ARTIST 0x8267D220 and 0x8267D230.
}

// FixUp @ 0x82678C40. The X360 signature is FixUp(this, lpResource); the
// rw::Resource& is part of the virtual contract but this handler performs no
// relocation, so lrResource is unused here.
// Behaviour: assert the on-disk version matches the current keyframe version,
// then unconditionally clear the runtime field at +128 (a2[32] = 0 runs in
// BOTH the matching and the failed-assert X360 branches).
void KeyframeResourceType::FixUp(void* lpResource, const rw::Resource&) const
{
    Keyframe* lpData = static_cast<Keyframe*>(lpResource);
    CGS_ASSERT_STREAM_AT(lpData->muVersion == KU_KEYFRAME_RESOURCE_VERSION,
        "Incorrect version for Environment Settings Keyframe; get latest code/tools and rebuild data \n",
        CGS_ARTIST_ENVIRONMENT_KEYFRAME_RESOURCE_FILE, 180);

    // ARTIST 0x82678CD4 and 0x82678CE4 clear the colour-cube import slot at +0x80.
    lpData->mTintData.mpColourCube = 0;
}

}
}
