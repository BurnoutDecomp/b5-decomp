// ============================================================================
// ParticleRandomSeed.cpp -- cParticleRandomSeed runtime bodies.
//
// Bodied from the X360 asm: Init @0x82911BE0, Offset @0x8290E8B0,
// Update @0x8290EAB0, BuildLerp @0x8290A7A8. The first three seed the embedded
// CgsNumeric::Random and refill its cache.
//
// The generator is a 64-bit LCG using the MMIX / Knuth multiplier
// 6364136223846793005 (0x5851F42D4C957F2D, built on X360 from the two halves
// 0x4C957F2D and 0x5851F42D via insrdi) with increment 1. Each cache entry is a
// canonical float in [1.0, 2.0): the top 23 bits of the state's high dword are
// stuffed into the mantissa of an IEEE-754 float whose sign/exponent bits are
// 0x3F800000 (the asm does this with `inslwi rD,rHigh,23,9` over a preloaded
// 0x3F800000, i.e. bits = 0x3F800000 | ((state>>32) >> 9)).
//
// DECLARATION SHAPE comes from the DecFIGS DWARF for this very header (see
// ParticleRandomSeed.h's banner): mBaseSeed is the class's static member
// (X360 dword_82F350FC), mSeed the 32-bit reseed value, and the ring/state/index
// spine is the embedded CgsNumeric::Random.
//
// 2026-09-03: the two remaining Build overloads are BODIED HERE now -- FP32
// Build(FP32,FP32) @0x8290A360 and Vector3Plus Build(Vector4,Vector4) @0x8290A648
// (unnamed sub_8290A648 in the X360 idb, named by the DWARF at :117). Both were
// ledger-filed under other TUs; this class is their real home, and
// cParticleEmitter::InitialiseParticle @0x829116A8 calls them fourteen times
// between them, so nothing downstream could link until they landed.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_common/Maths/Matrix.h"   // first: gSelectXYZ / gOneVec (0x820FEBD0) precede every other Lion constant
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleRandomSeed.h"

#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // CgsDev::PerfMonCpu
#include "GameSource/Effects/Particles/LionPerfMon.h"

#include "rw/math/vpu/vector4_operation.h"  // Vector4 operator+/operator*, Splat

#include <cstring>   // memcpy

// DecFIGS ParticleRandomSeed.h:168 declares the shared reseed counter.
// ARTIST stores its initial value at 0x82F350FC.
u32 cParticleRandomSeed::mBaseSeed = 0x12345678u;

// cParticleRandomSeed::Init @ 0x82911BE0
void cParticleRandomSeed::Init()
{
    mBaseSeed += 42;              // dword_82F350FC += 42 (stored WITHOUT the |1)
    mSeed = mBaseSeed | 1u;       // force odd
    mCgsRandom.SetSeed(static_cast<u64>(mSeed) << 32);
}

// cParticleRandomSeed::Offset @ 0x8290E8B0
void cParticleRandomSeed::Offset(u32 auOffset)
{
    mSeed = auOffset + mSeed;
    mCgsRandom.SetSeed(static_cast<u64>(mSeed) << 32);
}

// cParticleRandomSeed::Update @ 0x8290EAB0
void cParticleRandomSeed::Update()
{
    const s32 liMonitor = gLionPerfMon.miRandomSeedUpdate;         // dword_82FAB690, loaded once
    CgsDev::PerfMonCpu::StartMonitor(liMonitor);

    mSeed = mSeed * kuSeedMultication;             // seed *= 69621 (mullw, 32-bit wrap)
    mCgsRandom.SetSeed(static_cast<u64>(mSeed) << 32);

    CgsDev::PerfMonCpu::StopMonitor(liMonitor);
}

// cParticleRandomSeed::BuildLerp @ 0x8290A7A8
//
// Draw ONE cached random t in [0,1) and lerp: every lane of the result is
// base + range*t with the SAME t (the sibling Build @0x8290A648 instead uses
// four independent per-lane randoms -- that is the whole difference).
//
// MEASURED (headless IDA, instruction word @0x8290A860 = 0x17FE04FC): the
// VMX128 FMA `vmaddfp128 v127,v126,v0,v127` decodes VD=v127 VA=v126 VB=v0
// (xop 208's mask-0x3D0 bits check out; the sibling @0x8290A6F4 = 0x17E0F0DF
// genuinely swaps VA/VB, proving the fields are real). The VX128 form has only
// THREE register fields -- the addend is architecturally the destination:
// VD <- VA*VB + VD. So the addend is v127 = v1 = avBase, and the random splat
// v0 is a MULTIPLIER on v126 = v2 = avRange: result = avBase + avRange*t.
// (The old parked reading "t as addend" is refuted by the encoding -- there is
// nowhere to encode a separate addend.)
//
// Draw mechanics, store for store from the asm @0x8290A7E8..0x8290A85C:
//   slot = (muIndex + 3) & 4              (rlwinm ..,0,29,29 -> 0 or 4)
//   t    = mafRandom[slot] - 1.0f         (lvx128 of the 16B-aligned half at
//                                          slot*4 & ~15, vperm-splat of its
//                                          FIRST word == buf[slot], read BEFORE
//                                          the refill store; vsubfp 1.0)
//   mafRandom[slot] = canonical(state)    (inslwi over 0x3F800000, PRE-step hi)
//   state = state * KU64_LCG_MULTIPLIER + 1
//   muIndex = slot + 1                    (addi 1 -- NO &7 wrap here: slot is 0
//                                          or 4, so the index parks at 1 or 5;
//                                          this differs from both RefillCache's
//                                          &7 wrap and Build @0x8290A648's ^= 4)
rw::math::vpu::Vector3Plus cParticleRandomSeed::BuildLerp(rw::math::vpu::Vector4 avBase,
                                                          rw::math::vpu::Vector4 avRange)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miRandomSeedBuild);
    return rw::math::vpu::Vector3Plus((avBase + avRange * mCgsRandom.RandomVecFloat()).GetVector());
}

// ================================================================================================
// cParticleRandomSeed::Build(FP32, FP32)  @ 0x8290A360      (DWARF ParticleRandomSeed.h:71)
//
// The SCALAR draw. Store for store from the asm:
//
//   0x8290A3A8  state   = mu64State                       ld   r11, 0x20(r31)
//   0x8290A3B0  index   = muIndex                         lwz  r10, 0x28(r31)
//   0x8290A3B8  hi      = state >> 32                     srdi r7, r11, 32
//   0x8290A3C4  state'  = state * MULT + 1                mulld / addi 1
//   0x8290A3DC  t_raw   = mafRandom[index]                lfsx f29, r10*4, r31  (read BEFORE refill)
//   0x8290A3E0  mu64State = state'                        std
//   0x8290A3E4  mafRandom[index] = 0x3F800000|(hi>>9)     stwx  (inslwi r8,r11,23,9)
//   0x8290A3F0  muIndex = (index + 1) & 7                 clrlwi r11, r11, 29
//   0x8290A3FC  return  fmadds((base+variance) - base, t_raw - 1.0, base)
//
// The redundant subtraction is the console's and it is kept. `(base + variance) - base` is
// not `variance` in float arithmetic, and the X360 emits all three ops (fadds 0x8290A3FC,
// fsubs 0x8290A40C, fmadds 0x8290A410). Folding it would be a tuning change dressed as a
// simplification. What the shape says is that the ORIGINAL source read Lerp(base,
// base + variance, t) -- i.e. "variance" is an extent, not a +/- radius.
//
// The perf monitor STOPS BEFORE the arithmetic (bl StopMonitor at 0x8290A3F8, the fadds at
// 0x8290A3FC). Reproduced in that order -- the monitor brackets the DRAW, not the lerp.
// ================================================================================================
f32 cParticleRandomSeed::Build(f32 afBase, f32 afVariance)
{
    const s32 liMonitor = gLionPerfMon.miRandomSeedBuild;          // dword_82FAB68C, loaded once
    CgsDev::PerfMonCpu::StartMonitor(liMonitor);

    const f32 lfT = mCgsRandom.RandomFloat();
    CgsDev::PerfMonCpu::StopMonitor(liMonitor);

    return ((afBase + afVariance) - afBase) * lfT + afBase;
}

// ================================================================================================
// cParticleRandomSeed::Build(Vector4, Vector4)  @ 0x8290A648   (DWARF ParticleRandomSeed.h:117)
//
// The PER-LANE draw -- the one cParticleEmitter::InitialiseParticle calls to fill a particle's
// vector channels. Unnamed in the X360 export (sub_8290A648); the DWARF names it.
//
// DWARF's one local is lMonitor (ParticleRandomSeed.h:120, _compile/Lion_Unity.cpp:3479). The draw is
// CgsNumeric::Random::RandomVector4 (CgsRandom.h:102, header-inline: three LCG steps cut into four
// refilled slots, see its comment), so the body is the perf monitor around
//     lvBase + RandomVector4() * lvVariance
// returned as a Vector3Plus: ARTIST's `vmaddfp128 v127,v0,v126` (0x8290A6F4) is the fused multiply-add
// of (quad - 1.0) * lvVariance + lvBase with the random quad as the FIRST factor (the PS3 body 0xD4F6D4
// multiplies the quad in vA by the variance, vector4_operation_inline.h:132, and adds the base, :773; the
// reverse factor order gives the swapped vA / vB at 97.7), and `stvx128 v127,r0,r30` (0x8290A708) is the
// Vector3Plus constructor's store to the return slot, before the slot refills.
// ================================================================================================
rw::math::vpu::Vector3Plus cParticleRandomSeed::Build(rw::math::vpu::Vector4 lvBase,
                                                      rw::math::vpu::Vector4 lvVariance)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miRandomSeedBuild);
    return rw::math::vpu::Vector3Plus((lvBase + mCgsRandom.RandomVector4() * lvVariance).GetVector());
}

// ----------------------------------------------------------------------------
// EVERY cParticleRandomSeed METHOD THE X360 LEDGER ATTESTS NOW HAS A BODY IN THIS FILE:
// Init @0x82911BE0, Offset @0x8290E8B0, Update @0x8290EAB0, BuildLerp @0x8290A7A8,
// Build(FP32,FP32) @0x8290A360, Build(S32,S32) @0x8290A438, Build(Vector3&,Vector3,Vector3)
// @0x8290A510 and Build(Vector4,Vector4) @0x8290A648. The DWARF also declares Set(U32) /
// Get() const / Build(cVector&,const cVector&,const cVector&); none of those has an X360
// body, so per the attestation rule they are neither declared nor written.
// ----------------------------------------------------------------------------

// ================================================================================================
// cParticleRandomSeed::Build(S32, S32)  @0x8290A438      (DWARF ParticleRandomSeed.h:87)
//
// Unnamed in the idb (sub_8290A438); the DWARF names it and cParticleEmitter::Generate
// @0x82915158 is the caller that matters -- it asks this for the particle COUNT of an emission
// burst, twice, from the behaviour's base/variance pair.
//
// Store for store from the asm:
//
//   0x8290A464  liMax = aiBase + aiVariance
//   0x8290A474  assert(liMax >= liMin)                 CgsRandom.h:320
//   0x8290A49C  luMod = liMax - aiBase + 1
//   0x8290A4A4  assert(luMod > 0)                      CgsRandom.h:323
//   0x8290A4C4  state = mu64State
//   0x8290A4E4  hi    = (u32)(state >> 32)             -- the PRE-step high word
//   0x8290A4DC  mu64State = state * 0x5851F42D4C957F2D + 1
//   0x8290A4F0  StopMonitor                            -- BEFORE the modulo, as with Build(f32,f32)
//   0x8290A4F4  return hi % luMod + aiBase             divwu / mullw / subf / add
//
// ⭐ THE MULTIPLIER IS BUILT IN TWO HALVES AND IS THE SAME MMIX CONSTANT the rest of this class
// uses: `lis r9, 0x5851 ; ori r9, r9, 0xF42D` gives the high word and `ori r10, r10, 0x7F2D`
// the low, spliced by `insrdi r10, r9, 32, 0` into 0x5851F42D4C957F2D. It is written as
// KU64_LCG_MULTIPLIER here rather than re-derived.
//
// ⭐ THE HIGH WORD IS TAKEN BEFORE THE STEP, not after (the `srdi` at 0x8290A4E4 reads r11,
// which was loaded at 0x8290A4C4 and is never overwritten -- the stepped value goes to r10).
// The same pre-step convention as Build(f32,f32)'s cache refill.
//
// ⚠ THE PERF MONITOR STOPS BEFORE THE ARITHMETIC, exactly as in the f32 overload: the monitor
// brackets the DRAW, not the range fold. Reproduced in that order.
//
// ⚠ THE MODULO IS UNSIGNED (`divwu`), on a value whose top bit is uniformly random, so the
// result is very slightly biased toward the low end of the range for a luMod that does not
// divide 2^32. That is the console's generator and it is not "improved" here -- a different
// distribution is a different game.
// ================================================================================================
s32 cParticleRandomSeed::Build(s32 aiBase, s32 aiVariance)
{
    const s32 liMonitor = gLionPerfMon.miRandomSeedBuild;          // dword_82FAB68C, loaded once
    CgsDev::PerfMonCpu::StartMonitor(liMonitor);

    const s32 liValue = mCgsRandom.RandomInt(aiBase, aiBase + aiVariance);
    CgsDev::PerfMonCpu::StopMonitor(liMonitor);
    return liValue;
}

// ================================================================================================
// cParticleRandomSeed::Build(Vector3&, Vector3, Vector3)  @0x8290A510   (DWARF ParticleRandomSeed.h:107)
//
// Unnamed in the idb (sub_8290A510); the DWARF names it. cParticleEmitter::ParticleBuild
// @0x82910118 is its only caller: the DO_RADIAL arm hands it splat4(-1) and splat4(2) -- both
// dynamically-initialised .bss splats read out of the image (unk_82FAB7B0 <- 0x82C4A150 <-
// flt_820037C8 == -1.0; unk_82FAC140 <- 0x82C4A178 <- flt_82001D9C == 2.0) -- so it is asking
// for a random direction with each lane uniform in [-1, 1).
//
// DWARF's one local is lMonitor (ParticleRandomSeed.h:107, _compile/Lion_Unity.cpp:3717). The draw is
// CgsNumeric::Random::RandomVector3 (CgsRandom.h:98, header-inline: two LCG steps cut into three
// refilled slots, see its comment), the product's first factor is the random vector as in the
// Vector4 overload (`vmaddfp128 v127,v0,v126` 0x8290A5C0) and the result goes out through the
// destination reference with one `stvx128 v127,r0,r29` (0x8290A624), the last store before the
// monitor stops.
// ================================================================================================
void cParticleRandomSeed::Build(rw::math::vpu::Vector3& lvDest, rw::math::vpu::Vector3 lvBase,
                                rw::math::vpu::Vector3 lvVariance)
{
    CgsDev::PerfMonCpuHelper lMonitor(gLionPerfMon.miRandomSeedBuild);
    lvDest = lvBase + mCgsRandom.RandomVector3() * lvVariance;
}
