#include "SharedClasses/Sound/World/BrnStaticSoundMap.h"

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3, Vector4
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

// Assertion file loaded by ARTIST 0x82675578, lines 222 and 223.
#define CGS_ARTIST_STATIC_SOUND_MAP_CPP "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Sound/World/BrnStaticSoundMap.cpp"

namespace BrnSound
{
namespace World
{

// GetSubRegionDescriptor @ 0x8267AF10
//
// Maps a world-space position to its XZ sub-region cell and returns the cell's
// descriptor, or nullptr when out of range. Recovered store-for-store from the
// X360 asm:
//
//   x = pos.x; if (x <  mMin.mV.x) return 0; if (x >= mMax.mV.x) return 0;
//   z = pos.z; if (z <  mMin.mV.y) return 0; if (z >= mMax.mV.y) return 0;
//   numX = miNumSubRegionsX;
//   ix = (int)((pos.x - mMin.mV.x) * (1.0f / mfSubRegionSize));
//   iz = (int)((pos.z - mMin.mV.y) * (1.0f / mfSubRegionSize));
//   if (ix >= numX || iz >= miNumSubRegionsZ) return 0;
//   return &mpSubRegions[numX * iz + ix];
//
// Notes on the recovery:
//  * The grid is in the world XZ plane. The query vector's lane 0 (x) and lane 2
//    (z) are the two coordinates; mMin/mMax store the X/Z bounds in their .x/.y
//    lanes (the X360 reads bounds at +0x00/+0x04 and +0x10/+0x14).
//  * The reciprocal scale uses the shared rodata constant flt_82001C98, which is
//    the literal 1.0f (`lfs f0, flt_82001C98; fdivs f0, f0, mfSubRegionSize` =
//    1.0f / mfSubRegionSize). The same constant resolves to 1.0f at every other
//    use site, so the value is X360-attested, not assumed.
//  * The float-to-int conversion is the X360 `fctiwz` (truncation toward zero),
//    reproduced with a plain C++ cast to s32.
//  * Both bounds tests are half-open: `< min` and `>= max` both reject, matching
//    the `blt`/`bge` branches; ix/iz are only upper-bounded (`>= count`), so a
//    truncated-negative index cannot arise because the `< min` test already
//    rejected sub-minimum coordinates.
const SubRegionDescriptor* StaticSoundMap::GetSubRegionDescriptor(const rw::math::fpu::Vector3Template<float>& lPos) const
{
    // DecFIGS BrnStaticSoundMap.cpp:243-244 names the scalar bounds copies.
    // ARTIST 0x8267AF10-0x8267AF24 reads their X and Y lanes before testing the bounds.
    const rw::math::fpu::Vector2Template<float> lMin(mMin.mV.x, mMin.mV.y);
    const rw::math::fpu::Vector2Template<float> lMax(mMax.mV.x, mMax.mV.y);
    if (lPos.X() >= lMin.x && lPos.X() < lMax.x && lPos.Z() >= lMin.y && lPos.Z() < lMax.y)
    {
        const s32 liSubRegionX = static_cast<s32>((lPos.X() - lMin.x) / mfSubRegionSize);
        const s32 liSubRegionZ = static_cast<s32>((lPos.Z() - lMin.y) / mfSubRegionSize);
        if (liSubRegionX < miNumSubRegionsX && liSubRegionZ < miNumSubRegionsZ)
            return &mpSubRegions[miNumSubRegionsX * liSubRegionZ + liSubRegionX];
    }
    return 0;
}

// GetEntity @ 0x82675578
//
//   if (!mpEntities)                 ASSERT("mpEntities");
//   if (liEntityIndex >= miNumEntities) ASSERT("liEntityIndex < miNumEntities");
//   return &mpEntities[liEntityIndex];   // 16-byte stride (asm: 16 * index + mpEntities)
//
// The X360 asm reads mpEntities @ +0x30, miNumEntities @ +0x34, and forms the result
// as `16 * liEntityIndex + mpEntities` (`slwi r11, r29, 4; add`). StaticSoundEntity is
// now a COMPLETE 16-byte type (DWARF Vector3Plus record, size static_asserted at the
// definition), so the walk is a real subscript — the former hardcoded byte stride is
// retired (2026-08-25, audio-faithfulness wave 2).
const StaticSoundEntity& StaticSoundMap::GetEntity(s32 liEntityIndex) const
{
    CGS_ASSERT_AT(mpEntities != 0,
        "mpEntities", CGS_ARTIST_STATIC_SOUND_MAP_CPP, 222 /* ARTIST 0x826755A8 */);
    CGS_ASSERT_AT(liEntityIndex < miNumEntities,
        "liEntityIndex < miNumEntities", CGS_ARTIST_STATIC_SOUND_MAP_CPP, 223 /* ARTIST 0x826755D0 */);


    return mpEntities[liEntityIndex];
}

// IsInRange @ 0x82677570
//
// Half-open XZ overlap test between a radius-inflated query point (lrPosition's X = lane 0,
// Z = lane 2) and a packed bounds rectangle (lrPackedMinAndMax = {minX, minZ, maxX, maxZ}
// in lanes x/y/z/w). Recovered store-for-store:
//   if (pos.x <  packed.x - radius) return false;   // minX
//   if (pos.x >= packed.z + radius) return false;   // maxX
//   if (pos.z <  packed.y - radius) return false;   // minZ
//   if (pos.z >= packed.w + radius) return false;   // maxZ
//   return true;
// The X360 body never touches `this`; it works purely on its arguments.
bool StaticSoundMap::IsInRange(const rw::math::fpu::Vector3Template<float>& lrPosition, f32 lfRadius,
                               const rw::math::fpu::Vector4Template<float>& lrPackedMinAndMax)
{
    // ARTIST 0x82677580, 0x82677590 and 0x826775A4 share the false exit.
    if (!(lrPosition.X() < lrPackedMinAndMax.X() - lfRadius)
        && lrPosition.X() < lrPackedMinAndMax.Z() + lfRadius
        && !(lrPosition.Z() < lrPackedMinAndMax.Y() - lfRadius)
        && lrPosition.Z() < lrPackedMinAndMax.W() + lfRadius)
    {
        return true;
    }
    return false;
}

}
}
