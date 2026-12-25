#include "SharedClasses/Traffic/BrnTrafficLightTrigger.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"           // rw::math::vpu::IsValid (per-lane NaN test) -- canonical home
#include "SharedClasses/Traffic/BrnTrafficSharedMaths.h"
#define CGS_BRN_TRAFFIC_LIGHT_TRIGGER_ASSERT_FILE \
    "..\\..\\..\\SharedClasses\\Traffic/BrnTrafficLightTrigger.h" // ARTIST filename 0x820216C4
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnTraffic::LightTriggerStartData::GetStartPosition  @ 0x8231BB50
//   BrnTraffic::LightTriggerStartData::GetStartDirection @ 0x8231BC68
//
// Both functions are the classic SIMD-return-by-value pattern: the hidden sret
// pointer, _savegprlr/_restgprlr, and lvx128/stvx128 are compiler artifacts and are
// dropped; the three-lane vspltw+vcmpeqfp cascade is the inlined RwMath::IsValid NaN
// test on lanes x/y/z, reversed to a single RwMath::IsValid(...) call. The bounds/NaN
// guards use the project CGS_ASSERT macro (X360-baked file/line discarded per convention).

namespace BrnTraffic
{

// The DWARF endian shims (cpp:44 / :59 LightTrigger::FixUp / FixDown, :95 / :110 LightTriggerStartData::
// FixUp / FixDown) hold no statement and ARTIST has no standalone symbol for any of them: Hull::FixUp
// 0x827620A0 walks the triggers and emits no code. BrnTrafficUnity2 member.
void LightTrigger::FixUp(const void* lpBase)
{
}

void LightTrigger::FixDown(const void* lpBase)
{
}

void LightTriggerStartData::FixUp(const void* lpBase)
{
}

void LightTriggerStartData::FixDown(const void* lpBase)
{
}

}
