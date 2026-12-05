// BrnWorld::ShaderLodInfo::Update / Construct. DWARF home: GameSource/World/BrnShaderLodInfo.cpp (Update :28,
// Construct :34; the dump lists VecFloat::operator= for Update and VecFloat::operator= plus VecFloat::VecFloat
// for Construct). ARTIST holds no out-of-line copy of either: Update's broadcast splat is inlined at the top of
// WorldModule::GenerateDispatchLists (0x827D1CE8) and Construct's default block into WorldModule::Construct
// (0x827CFCE4..0x827CFDC8, +6175760..+6175804), so this file is a member of BrnWorldUnity and is exact only
// through it (src/GameSource/Unity/BrnWorldUnity.cpp).
#include "GameSource/World/BrnShaderLodInfo.h"

namespace BrnWorld
{
void
ShaderLodInfo::Update()
{
    mShaderLod1NearDistance = mfShaderLod1NearDistance;
}

void
ShaderLodInfo::Construct()
{
    // The two VecFloat members are built through the two forms DWARF lists. The radius goes through the
    // VecFloat(const float&) constructor (ARTIST 0x827CFD04: one `stfs f0, 0x50(r1)` and the splat of that
    // slot, no lane clearing); the near distance goes through VecFloat::operator=(const float&), whose
    // SetFloat spelling clears the other three lanes (0x827CFD38..0x827CFD48: stw 0 at 0x64/0x68/0x6C(r1)).
    mMaxBelievableRadius = VecFloat( 1000.0f );
    mfShaderLod1NearDistance = 20.0f;
    mbUseShaderLod = false;
    miEnvMapTechnique = 0;
    miOverrideTechnique = -1;
    mShaderLod1NearDistance = 20.0f;
}
}   // namespace BrnWorld
