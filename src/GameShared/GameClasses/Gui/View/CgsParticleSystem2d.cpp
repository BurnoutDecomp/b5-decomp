#include "GameShared/GameClasses/Gui/View/CgsParticleSystem2d.h"
#include <cfloat>
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/ParticleSystem2d/CgsParticleSystem2d.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"  // CGS_ASSERT
#include "rw/math/vpu/vector4_operation.h"  // Clamp/Max/Min/operator*/GetVector4_One
#include "SDKs/EATech/include/rw/math/vpu/constants.h"  // GetVector4_Zero

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   CgsGui::ParticleSystem2d::ParticleSystem2d @ 0x827DE758  (default ctor; EXECUTED in the boot trace)
//   CgsGui::ParticleSystem2d::GetRGBA          @ 0x824507B8
//   CgsGui::ParticleSystem2d::Release          @ 0x8284F6B8  (ledger TU GameShared/GameClasses/
//     Gui/View/ParticleSystem2d/CgsParticleSystem2d.cpp -- bodied here in the class home file)
//
// The default ctor primes mfLastTime to -FLT_MAX, zero-fills two small dword groups inside
// the still-unattributed mBillboardRenderer/mRandom span (a compiler clear-loop unroll, gap-
// aware like the sibling BrnGui::BoostBarRenderer / BrnGui::MainMapRenderer constructors),
// nulls mpAllocator and zero-fills the three render-state rw::Resources; the rest of the
// large guest object is untouched by it and stays as explicit padding (see the header).
// GetRGBA clamps a float RGBA colour to [0,1], scales by 255 and packs it to one rw::RGBA --
// the same clamp-then-scale-then-truncate pattern as BrnGui::ProgressBarRenderer::
// RenderQuadUntex's PackChannel, confirmed against rw::RGBA::RGBA's byte-order
// ((a<<24)|(b<<16)|(g<<8)|r). Release hands the three per-particle arrays back to
// mpAllocator and re-primes mfLastTime.

namespace CgsGui
{
namespace
{
    // -FLT_MAX -- the "never updated" time sentinel the ctor and Release write into
    // mfLastTime (X360 rodata flt_82035570).
    const f32 KF_TIME_NEVER = -FLT_MAX;

}

// DWARF CgsParticleSystem2d.h:194 -- ARTIST's 0x8305A950 (a vector object its dynamic initialiser fills).
const rw::math::vpu::VecFloat ParticleSystem2d::KF_COLOURSCALE(255.0f);

// 0x827DE758 -- prime the mfLastTime sentinel (guest +0x9C) to -FLT_MAX and null mpAllocator (guest +0x2150, the
// store at 0x827DE81C). The three render-state Resources (+0x2154 / +0x216C / +0x2184) are the members' own default
// constructors (rw::Resource(): five zero lanes, then lane 0 again, ARTIST 0x827DE7D0..0x827DE814), as are the
// BillboardRenderer / Random members: the body writes nothing else. The state POINTERS between the Resources are the
// clear pattern's gaps -- the guest ctor leaves them uninitialised, so this ctor does too.
ParticleSystem2d::ParticleSystem2d()
{
    mfLastTime = KF_TIME_NEVER;  // guest +0x9C

    mpAllocator = NULL;
}

// 0x8284F6B8 -- release the system's dynamic storage. Asserts the allocator is still bound
// (CgsParticleSystem2d.cpp:160), then for each of the three per-particle arrays
// (mabIsActive/maParticles/maBillboards, in that order) that is non-null: wrap the raw
// allocation in a zeroed temporary rw::Resource whose first slot is the pointer (the asm
// builds each 5-dword X360 Resource on the stack -- handle dword + 4 zeroes), hand it to
// the allocator's virtual Free (X360 vtbl +0x14, the resource-block Free slot -- same slot
// the BrnCoronaManager::SetTextureAtlas site dispatches), and null the member. Finally
// re-prime mfLastTime to -FLT_MAX, marking the system unprepared.
void ParticleSystem2d::Release()
{
    CGS_ASSERT_AT(mpAllocator != NULL, "mpAllocator!=NULL", CGS_ARTIST_FILE, 160);

    // Each array goes back through the allocator's header-inline FreeMemoryResource (DecFIGS resourceallocator.h:188):
    // ARTIST 0x8284F70C..0x8284F73C builds one five-lane Resource (zero stores, then lane 0 = the pointer) and calls
    // vtable slot +0x14 (DoFree).
    if (mabIsActive)
    {
        mpAllocator->FreeMemoryResource(mabIsActive);
        mabIsActive = NULL;
    }

    if (maParticles)
    {
        mpAllocator->FreeMemoryResource(maParticles);
        maParticles = NULL;
    }

    if (maBillboards)
    {
        mpAllocator->FreeMemoryResource(maBillboards);
        maBillboards = NULL;
    }

    mfLastTime = KF_TIME_NEVER;
}

// ParticleSystem2d::GetRGBA (0x824507B8) is a header member: see CgsParticleSystem2d.h.

}

#undef CGS_ARTIST_FILE
