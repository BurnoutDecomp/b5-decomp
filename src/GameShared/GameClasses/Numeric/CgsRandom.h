#pragma once

// =============================================================================
// CgsRandom.h  (OWNING HEADER for CgsNumeric::Random)
//
// Home for CgsNumeric::Random -- the engine's buffered pseudo-random generator.
// Reconstructed from the DecFIGS DWARF
// (references/DecFIGS/dwarfdump/GameShared/GameClasses/Numeric/CgsRandom.h,
// struct @ line 49) and the X360 inlined Construct/refill block (attested by the
// online-mode Start blocks and previously reconstructed inline in
// BrnGameStateFlybyManager.cpp).
//
// LAYOUT (DWARF-authoritative, asm-confirmed by the +0x260 mRandom embed in
// FlybyManager @ 0x823774C8):
//   +0x00  union { f32 mafFloatBuffer[8]; u32 mauIntegerBuffer[8];
//                  VectorIntrinsic mvVector[2]; }                     (32 bytes)
//   +0x20  u64 muSeed
//   +0x28  u32 muOldestBufferIndex
// sizeof == 0x30, **16-byte aligned**.
//
// ⚠️ CORRECTED 2026-08-03: this class was declared `alignas(8)`. The DWARF union
// (CgsRandom.h:179-183) has a THIRD member the committed banner omitted --
// `VectorIntrinsicUnion::VectorIntrinsic mvVector[2]` -- which makes the whole object
// **16-byte aligned**. sizeof is 0x30 either way (44 rounded to 48 at align 8, or to 48 at
// align 16), so the existing sizeof gate could never have caught it; what catches it is an
// EMBED at a 16-but-not-8 seat. VehicleManager has one: `mRandom` sits at +16 with
// meReleaseStage ending at +8, i.e. eight bytes of pure alignment padding that only exist
// because the type is 16-aligned (X360 VehicleManager::Construct @0x8263BCEC takes
// `addi r11, r31, 0x10` as &mRandom). At alignas(8) the compiler is free to seat it at +8 and
// every member behind it moves. Every other embed in the tree is already at a 16-aligned seat
// (CgsSoundUtils::SelectionHistory +0x10, CameraShake +0x7A0, FlybyManager +0x260), so this
// widening moves nothing that exists today -- it only makes the next embed correct by
// construction.
// The vector member itself is NOT declared below: VectorIntrinsic is an SDK register type this
// minimal home deliberately does not pull in, and no reconstructed body reads the ring through
// it. alignas(16) carries the only observable consequence it has.
//
// The small integer draws live here because ARTIST inlines them into users such as
// Shuffle. The out-of-line methods retain their existing owning translation unit.
// =============================================================================

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/rw/math/vpu/vec_float.h"   // VecFloat -- RandomVecFloat's header-inline body (DWARF CgsRandom.h:94)
#include "SDKs/EATech/include/rw/math/vpu/vec_float_operation.h"   // VecFloat operator-
#include "SDKs/EATech/include/rw/math/vpu/constants.h"             // GetVecFloat_One
#include "rw/math/fpu/scalar_operation.h"                          // fpu::Sqrt -- RandomUnitVector's header-inline body (DWARF CgsRandom.h:81)
#include "rw/math/vpu/vector3_operation.h"                         // Vector3 operator-, GetVector3_One -- RandomVector3's header-inline body (DWARF CgsRandom.h:98)
#include "rw/math/vpu/vector4_operation.h"                         // Vector4 operator-, GetVector4_One -- RandomVector4's header-inline body (DWARF CgsRandom.h:102)

struct cParticleRandomSeed;

namespace CgsNumeric
{
// DWARF CgsRandom.h:34 `const uint32_t KU_RANDOM_DEFAULT_SEED = 2413850050`: the seed Construct hands to SetSeed. (The tree
// used to carry the seed AFTER the first draw as a u64, 2413850050 * KU_RANDOM_MULTIPLIER + 1 = 0xC87CD8C91AD0891B, which is
// what ARTIST stores once its inlined first draw folds; the DWARF value is the input.)
const u32 KU_RANDOM_DEFAULT_SEED = 2413850050u;

// The 64-bit LCG multiplier the X360 refill block multiplies the seed by each draw.
//
// ⚠️⚠️ CORRECTED 2026-08-02 -- THE TWO HALVES WERE THE WRONG WAY ROUND, and the old comment
// ("0x5851F42D low / 0x4C957F2D high", value 0x4C957F2D5851F42D) described the mistake rather
// than the asm. Every X360 site builds it the same way, and the insert is what settles it:
//     lis  r11, 0x4C95 ; ori r11, r11, 0x7F2D     -> r11 = 0x4C957F2D
//     lis  r9,  0x5851 ; ori r9,  r9,  0xF42D     -> r9  = 0x5851F42D
//     insrdi r11, r9, 32, 0
// `insrdi RA,RS,n,b` inserts the n RIGHTMOST bits of RS at big-endian bit position b, so
// b == 0 puts r9 in the HIGH half:  r11 = 0x5851F42D_4C957F2D.
// Two independent witnesses, both then `mulld` by that register:
//   BehaviourGameplayExternal::UpdateJumping        @0x8220EB74..0x8220EB9C
//   BrnEffects::Utils::Vector3Randomiser::RandomiseXYZ @0x82277ED0..0x82277F08
// And the corrected value is the canonical Knuth MMIX / PCG64 multiplier
// 6364136223846793005; the old one is not a known constant at all.
// ⇒ every draw in the tree (the ring refill below, the three effects randomisers,
// PropCollisions, BrnEffectsUtils) was stepping a DIFFERENT LCG from the console's.
const u64 KU_RANDOM_MULTIPLIER = 0x5851F42D4C957F2Dull;

// IEEE-754 1.0f bit pattern; each draw ORs the high seed bits (>>9) into the
// mantissa to make a float in [1, 2).
const u32 KU_IEEE_754_REPRESENTATION_FLOAT_ONE = 0x3F800000;

// DWARF CgsRandom.h:163. The 8-slot float ring buffer size.
const u32 KU_FLOAT_BUFFER_SIZE = 8;

class Random;
}

// Forward-declared for the bounded RandomVector draws below; the complete types live in
// rw/math/vpu/types.h and are NOT pulled in here (see the note on those declarations).
namespace rw { namespace math { namespace vpu {
class  VecFloat;
struct Vector2;
struct Vector3;
struct Vector4;
} } }

// The effects-system per-call vector randomisers draw straight from a Random's
// internal LCG ring (asm @ 0x82277EC8 / 0x82277FB8 read muSeed @+0x20, the index
// @+0x28, and the f32/u32 ring union at +0). They are granted friend access below
// so they can reconstruct that spine by NAME rather than by raw offset.
namespace BrnEffects { namespace Utils {
struct Vector3Randomiser;
struct Vector4Randomiser;
struct DebrisColourRandomiser;
} }

// Same situation, same grant (2026-09-15): the player-car start-line rev picks one of six
// authored rev performances with a RAW LCG step over muSeed, inlined twice --
// PhysicsControl::Attach's tail @0x826CB6E0.. and the EngRevDataSet picker @0x82684510:
//     lwz    r11, 0x2C(r4)            ; mpLogicModule
//     addis  r11, r11, 1 ; addi r11, r11, 0x3590   ; + 0x13590 == &mRandomGenerator
//     ld     r10, 0x20(r11)           ; muSeed, the OLD value
//     mulld  r8,  r10, r8 ; addi r8, r8, 1         ; * KU_RANDOM_MULTIPLIER + 1
//     std    r8,  0x20(r11)
//     srdi   r6,  r10, 32             ; the OLD seed's HIGH word ...
//     ... % 6                         ; ... indexes the six-entry table
// It does NOT touch the ring buffer, exactly like RandomBool below. The grant lets that
// site name muSeed instead of reaching mpLogicModule + 0x135B0 by raw offset.
namespace BrnSound { namespace Vehicles { namespace Engines {
struct PhysicsControl;
} } }

namespace CgsNumeric
{
class CGS_ALIGN(16) Random
{
    // Additive grant only -- does not change Random's own layout or method
    // semantics. The randomisers use their own Vector-slot indexing scheme
    // ((index + 3) & 4) over the same 8-slot ring; that scheme lives in the
    // randomiser bodies, not here.
    friend struct ::cParticleRandomSeed;
    friend struct BrnEffects::Utils::Vector3Randomiser;
    friend struct BrnEffects::Utils::Vector4Randomiser;
    friend struct BrnEffects::Utils::DebrisColourRandomiser;
    friend struct BrnSound::Vehicles::Engines::PhysicsControl;

public:
    // DWARF CgsRandom.h:53 (the declaration five lines above SetSeed :58): Construct is SetSeed of the default seed.
    // ARTIST expands it at every site (FlybyManager::Construct, the online-mode Start blocks, VehicleManager::Construct,
    // the camera behaviours, ...) and holds no out-of-line copy; the XDK keeps it out of line under plain `inline`, so it
    // is __forceinline, as SetSeed is. Expanded this way the first draw folds (seed 0xC87CD8C91AD0891B, slot 0 = 1.0f) and
    // every later draw reloads muSeed and muOldestBufferIndex after the previous ring store, the shape ARTIST has (e.g.
    // OnlineStuntRunMode::Start 0x82339FDC..0x8233A04C); a hand-unrolled body folds all of them.
    __forceinline void Construct()
    {
        SetSeed(KU_RANDOM_DEFAULT_SEED);
    }

    // ADDITIVE 2026-08-02 -- BODIED (it was in the declared-only list below).
    // The console INLINES it, which is why it is inline here rather than in the TU:
    // BehaviourGameplayExternal::UpdateJumping @0x8220EB94..0x8220EBBC is
    //     lwz r11, 0x5D4(r4)        ; the shared info's mpRandom
    //     ld  r10, 0x20(r11)        ; muSeed  (the OLD value)
    //     mulld r9, r10, r9         ; * KU_RANDOM_MULTIPLIER
    //     addi  r9, r9, 1
    //     srdi  r8, r10, 32         ; the OLD seed's high word ...
    //     std   r9, 0x20(r11)       ; ... store the new seed
    //     clrlwi r11, r8, 31        ; ... and test its bit 0  == old muSeed bit 32
    // ⚠️ IT DOES NOT TOUCH THE RING BUFFER. Unlike AddRandomFloatToBuffer below, a bool draw
    // only steps the LCG; muOldestBufferIndex and mauIntegerBuffer are untouched (the asm
    // makes no store other than the seed). And the returned bit comes from the seed BEFORE
    // the step, not after. The DecFIGS PS3 build attributes the same block to
    // CgsRandom.h:273/:284, i.e. it is a header inline there too.
    bool RandomBool()
    {
        return (RandomUInt() & 1) != 0;
    }

    // ARTIST 0x8236D308 and 0x82911BE0 expand the seed and ring refill in place.
    __forceinline void SetSeed(u64 lu64Seed)
    {
        muSeed = lu64Seed;
        muOldestBufferIndex = 0;
        for (u32 luIndex = 0; luIndex < KU_FLOAT_BUFFER_SIZE; ++luIndex)
        {
            mauIntegerBuffer[muOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(RandomUInt());
            muOldestBufferIndex = (muOldestBufferIndex + 1u) & (KU_FLOAT_BUFFER_SIZE - 1u);
        }
    }
    // ARTIST 0x827537D0 draws the old seed's high word before stepping the LCG.
    u32 RandomUInt()
    {
        const u32 luDraw = static_cast<u32>(muSeed >> 32);
        muSeed = muSeed * KU_RANDOM_MULTIPLIER + 1u;
        return luDraw;
    }

    // DWARF CgsRandom.h:48; defined below the class, forced (see the definition).
    __forceinline u32 RandomUInt(u32 luMin, u32 luMax);

    // ARTIST expands this draw at every attested site, including the four
    // Shuffle instances. An ordinary inline definition still calls out with the
    // XDK, so keep the draw and its bounds checks inline in native callers.
    __forceinline s32 RandomInt(s32 liMin, s32 liMax);
    // ARTIST 0x825F69B4 and 0x8290A3A8 draw the cached scalar before refilling its slot.
    f32 RandomFloat()
    {
        const f32 lfRandomFractionPlusOne = mafFloatBuffer[muOldestBufferIndex];
        mauIntegerBuffer[muOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(RandomUInt());
        muOldestBufferIndex = (muOldestBufferIndex + 1u) & (KU_FLOAT_BUFFER_SIZE - 1u);

        const f32 lfRandomFraction = lfRandomFractionPlusOne - 1.0f;
        return lfRandomFraction;
    }
    // DWARF CgsRandom.h:138 (between RandomFloat() :90 and the vector draws :143): header-inline.
    // ARTIST expands it at every caller (CameraShake::Update 0x82221360, BehaviourFixedCam
    // 0x8222A0C8, ParticleModule 0x82281A90, ClutchControl 0x826CDFBC / 0x826CE078, SqaureWave
    // 0x82691598 / 0x826AB650) and has no out-of-line copy. The expansion is `fsubs` (max - min)
    // then ONE `fmadds D, range, t, min`; the ring slot is read and refilled in place, the
    // cursor bumped afterwards (see CgsRandom.cpp, RandomVecFloat, for the slot arithmetic).
    f32  RandomFloat(f32 lfMin, f32 lfMax)
    {
        return (lfMax - lfMin) * RandomFloat() + lfMin;
    }
    // DWARF CgsRandom.h:94. Header-inline on the console; the vector-slot draw
    // PlaceOnTrackManager::GetValuesForCarSelect @0x822D3470 expands (see CgsRandom.cpp).
    // Returns the [0, 1) fraction, splatted, like RandomFloat().
    // __forceinline: ARTIST expands every draw (DeformableObject::Update 0x826494DC..0x82649554 included) and has no copy; the
    // plain in-class form leaves a call there.
    __forceinline rw::math::vpu::VecFloat RandomVecFloat()
    {
        // DWARF's locals (_compile/Lion_Unity.cpp:4253, CgsRandom.h:432 / :434): luOldestBufferIndex, lvResultPlusOne.
        // ARTIST: the vector slot is (muOldestBufferIndex + 3) & 4, the value lane 0 of the quad already there
        // (`lvx128` + `lvsl` / `vperm` splat of word 0 = VecFloat(const float&), then `vsubfp` by
        // GetVecFloat_One: cParticleRandomSeed::BuildLerp 0x8290A818..0x8290A854, no out-of-line copy), ONE LCG
        // step refills that one lane from the OLD seed's high word, and the cursor becomes slot + 1.
        const u32 luOldestBufferIndex = (muOldestBufferIndex + 3) & 4;
        const rw::math::vpu::VecFloat lvResultPlusOne(mvVector[luOldestBufferIndex >> 2], 0);
        mauIntegerBuffer[luOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(RandomUInt());
        muOldestBufferIndex = luOldestBufferIndex + 1;

        return lvResultPlusOne - rw::math::vpu::GetVecFloat_One();
    }
    // DWARF CgsRandom.h, beside RandomVecFloat: the draw stretched to [-1, 1). ARTIST expands it in RenderTrafficCar.
    __forceinline rw::math::vpu::VecFloat RandomSignedVecFloat();
    // DWARF CgsRandom.h:98 and :102; defined below the class (see the definitions).
    __forceinline rw::math::vpu::Vector3 RandomVector3();
    __forceinline rw::math::vpu::Vector4 RandomVector4();
    // DWARF CgsRandom.h:75; defined below the class.
    __forceinline rw::math::vpu::Vector3 RandomSignedVector3();
    // DWARF CgsRandom.h:81; defined below the class.
    __forceinline rw::math::vpu::Vector3 RandomUnitVector();
    f32  RandomSignedFloat();

    // ADDITIVE 2026-08-01 (DWARF CgsRandom.h:143/:148/:153) -- the bounded VECTOR draws of the
    // RandomVectorN family this header's banner lists but never declared. Declared with a
    // FORWARD-declared rw::math::vpu type so the header keeps standing alone (a declaration
    // may use an incomplete parameter/return type; only definitions and calls need it
    // complete), which is what the banner's "without forking the Vector2/3/4 return types into
    // this minimal home" asked for.
    // FIRST CONSUMER: BrnDirector::Camera::Utils::CameraShake::Update @0x82221310 inlines the
    // Vector3 overload for its wobble impulse. Its draw is attested there store-for-store and
    // is byte-identical to the one BrnEffects::Utils::Vector3Randomiser::RandomiseXYZ
    // @0x82277EC8 already reconstructs (two LCG steps, the two high words packed across three
    // ring slots at the Vector slot ((muOldestBufferIndex + 3) & 4), returning the quad primed
    // by the PREVIOUS call). Bodies land with the full CgsRandom TU.
    rw::math::vpu::Vector2 RandomVector(rw::math::vpu::Vector2 lMin, rw::math::vpu::Vector2 lMax);
    __forceinline rw::math::vpu::Vector3 RandomVector(rw::math::vpu::Vector3 lMin, rw::math::vpu::Vector3 lMax);
    rw::math::vpu::Vector4 RandomVector(rw::math::vpu::Vector4 lMin, rw::math::vpu::Vector4 lMax);

private:
    union
    {
        f32 mafFloatBuffer[KU_FLOAT_BUFFER_SIZE];
        u32 mauIntegerBuffer[KU_FLOAT_BUFFER_SIZE];
        rw::math::vpu::VectorIntrinsic mvVector[2];   // DWARF CgsRandom.h:182 (the third union member)
    };
    u64 muSeed;
    u32 muOldestBufferIndex;

    // DWARF CgsRandom.h:158. Maps a fixed-point u32 into the mantissa of a [1, 2) float.
    static u32 ConvertUnsignedFixed32ToFloatRepresentation(u32 lu32Random)
    {
        return KU_IEEE_754_REPRESENTATION_FLOAT_ONE | (lu32Random >> 9);
    }

    // DWARF CgsRandom.h:161. Advances the LCG one step and writes the new float into
    // the ring buffer's next slot.
    void AddRandomFloatToBuffer()
    {
        muOldestBufferIndex = (muOldestBufferIndex + 1) & (KU_FLOAT_BUFFER_SIZE - 1);
        mauIntegerBuffer[muOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(RandomUInt());
    }
};

// ARTIST 0x8271B18C uses signed bounds and an unsigned modulo of the old seed's
// high word. The diagnostics use the CgsRandom.h filename at 0x82001F94.
#define CGS_ARTIST_CGSRANDOM_FILE "..\\..\\..\\GameShared\\GameClasses\\Numeric/CgsRandom.h"
// DWARF CgsRandom.h:48 declares it in the class; ARTIST has no out-of-line copy and every site
// expands it with the one assert "luMod > 0" on CgsRandom.h:303 (CheckForForcedDetachment 0x8263AE64,
// UpdateSpinningDetachment 0x8263AAE0, SelectionHistory::FindRandomOldest 0x82702974, SelectRoutes::
// GenerateRandomStartPoint 0x82433AE4): the definition sits in the header, below the class. The
// call sites and the arithmetic are documented in CgsRandom.cpp.
// __forceinline under the D19 amendment (the documented baseline): the universe names no
// CgsNumeric::Random method, and ARTIST expands the (min, max) draw in place at every site that
// carries the assert, never a call: the ten `li r5, 0x12F` sites of FaceOffMode::Start 0x82330440
// (0x823305A8), SelectRoutes::GenerateRandomStartPoint 0x824338A0 (0x82433AD8, 0x82433DF8),
// DeformableObject::UpdateSpinningDetachment 0x8263A748 (0x8263AAD0) and CheckForForcedDetachment
// 0x8263AD78 (0x8263AE64), SpeechEffect::PlayRandomSpeechVariation 0x826D3098 (0x826D3180) and
// Attach 0x826F7D48 (0x826F7E60, 0x826F7EF0), SelectionHistory::FindRandomOldest 0x82702840
// (0x82702964), TrafficEntityModule::UpdateParams_UpdatePlan 0x82737CE8 (0x82738158). Under plain
// `inline` the XDK keeps the assert-bearing body out of line (a call ARTIST does not have), as it
// did for RandomInt below, which is __forceinline for the same reason; forced, it makes
// CheckForForcedDetachment exact and FaceOffMode::Start take ARTIST's size.
__forceinline u32 Random::RandomUInt(u32 luMin, u32 luMax)
{
    const u32 luMod = luMax - luMin + 1u;
    CGS_ASSERT_AT(luMod > 0u, "luMod > 0", CGS_ARTIST_CGSRANDOM_FILE, 303);

    return luMin + (RandomUInt() % luMod);
}

__forceinline s32 Random::RandomInt(s32 liMin, s32 liMax)
{
    CGS_ASSERT_AT(liMax >= liMin, "liMax >= liMin", CGS_ARTIST_CGSRANDOM_FILE, 320);

    const u32 luMod = static_cast<u32>(liMax - liMin) + 1u;
    CGS_ASSERT_AT(luMod > 0u, "luMod > 0", CGS_ARTIST_CGSRANDOM_FILE, 323);

    return liMin + static_cast<s32>(RandomUInt() % luMod);
}

// DWARF CgsRandom.h:98 declares RandomVector3 in the class and its body sits below it in the header (locals :379
// lvResultPlusOne, :382 luRandomA, :383 luRandomB, :385 luRandom; _compile/Lion_Unity.cpp:3726). ARTIST has no out-of-line
// copy and expands it in cParticleRandomSeed::Build(Vector3&, Vector3, Vector3) 0x8290A510 (the PS3 body inlines it into
// ParticleBuild, 0xD3BF90). Statements, from the asm (0x8290A57C..0x8290A620): the vector slot (index + 3) & 4 is stored to
// the cursor first, the quad already there is read, two LCG draws A (the old seed's high word) and B (the next one's) feed
// three refilled slots through ConvertUnsignedFixed32ToFloatRepresentation (slot + 0 = B << 11; slot + 1 = A << 22 |
// B >> 10; slot + 2 = A: rlwimi / srwi on the two 32-bit words, 0x8290A5D0 / 0x8290A5E4 / 0x8290A5E8 / 0x8290A5F0),
// the cursor advances by 3, and the result is the old quad minus GetVector3_One. ARTIST reloads the cursor (0x28)
// before each of the slot + 1..2 stores and before the final +3 (0x8290A5F4 / 0x8290A608 / 0x8290A618), as stores
// through mauIntegerBuffer force here. DWARF also lists a u64 luRandom (:385), which this body does not use: pairing
// A:B into a 64-bit value compiles to rldicr / or, which ARTIST does not have (Build 80.5 at 308 B).
// __forceinline is the D19 amendment's baseline, not a faithful lever: plain `inline` keeps the XDK's call (Build 37.0
// at 124 B, a `bl RandomVector3`); forced, Build is the 308 B of ARTIST's body.
__forceinline rw::math::vpu::Vector3 Random::RandomVector3()
{
    muOldestBufferIndex = (muOldestBufferIndex + 3) & 4;
    const rw::math::vpu::Vector3 lvResultPlusOne(mvVector[muOldestBufferIndex >> 2]);
    const u32 luRandomA = RandomUInt();
    const u32 luRandomB = RandomUInt();
    mauIntegerBuffer[muOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(luRandomB << 11);
    mauIntegerBuffer[muOldestBufferIndex + 1] = ConvertUnsignedFixed32ToFloatRepresentation((luRandomA << 22) | (luRandomB >> 10));
    mauIntegerBuffer[muOldestBufferIndex + 2] = ConvertUnsignedFixed32ToFloatRepresentation(luRandomA);
    muOldestBufferIndex += 3;
    return lvResultPlusOne - rw::math::vpu::GetVector3_One();
}

// ARTIST has no copy of it: RenderTrafficCar 0x8272B098..0x8272B0D8 (the sum before the refill's store, the subtraction last).
__forceinline rw::math::vpu::VecFloat Random::RandomSignedVecFloat()
{
    rw::math::vpu::VecFloat lvResult = RandomVecFloat();
    lvResult += lvResult;
    return lvResult - rw::math::vpu::GetVecFloat_One();
}

// DWARF CgsRandom.h:496 (local lvResult :499): RandomVector3 stretched to [-1, 1). ARTIST keeps no copy and expands both calls in
// EffectsModule::HandleCrashingTrail (0x82291124..0x8229115C and 0x822914A0..0x822914D8).
__forceinline rw::math::vpu::Vector3 Random::RandomSignedVector3()
{
    rw::math::vpu::Vector3 lvResult = RandomVector3();
    lvResult += lvResult;
    return lvResult - rw::math::vpu::GetVector3_One();
}

// DWARF CgsRandom.h:148: RandomVector3 scaled into the range. ARTIST keeps no out-of-line copy and expands it at each site
// (Looker::Track 0x82222774..0x822228C4, CameraShake::Update 0x82221528..0x82221628).
__forceinline rw::math::vpu::Vector3 Random::RandomVector(rw::math::vpu::Vector3 lMin, rw::math::vpu::Vector3 lMax)
{
    return RandomVector3() * (lMax - lMin) + lMin;
}

// DWARF CgsRandom.h:102 declares RandomVector4 in the class and its body sits below it in the header (locals :404
// lvResultPlusOne, :407..:409 luRandomA / B / C; _compile/Lion_Unity.cpp:3444). ARTIST has no out-of-line copy (the universe
// holds no CgsNumeric::Random method) and expands it in cParticleRandomSeed::Build(Vector4, Vector4) 0x8290A648..0x8290A784
// (the one caller). The PS3 line sequence (0xD4F67C..0xD4F730) gives the statements: :403 the vector slot
// (index + 3) & 4 is stored to the cursor first, :404 the quad already there is read, three LCG draws feed the four
// refilled slots (:412 slot + 0 = A; :414 slot + 1 = A << 23 | B >> 9; :416 slot + 2 = B << 14 | C >> 18; :418 slot + 3 =
// C << 5, each through ConvertUnsignedFixed32ToFloatRepresentation), :420 the cursor toggles by 4, and the result is the
// old quad minus GetVector4_One. ARTIST reloads the cursor (0x28) before each of the slot + 1..3 stores (0x8290A734 /
// 0x8290A758 / 0x8290A768), as a store through mauIntegerBuffer forces here.
// __forceinline is the D19 amendment's baseline, not a faithful lever: plain `inline`, in the class or below it, keeps
// the XDK's call (Build 20.2 at 128 B, a `bl RandomVector4`); forced, Build is the 348 B of ARTIST's body.
__forceinline rw::math::vpu::Vector4 Random::RandomVector4()
{
    muOldestBufferIndex = (muOldestBufferIndex + 3) & 4;
    const rw::math::vpu::Vector4 lvResultPlusOne(mvVector[muOldestBufferIndex >> 2]);
    const u32 luRandomA = RandomUInt();
    const u32 luRandomB = RandomUInt();
    const u32 luRandomC = RandomUInt();
    mauIntegerBuffer[muOldestBufferIndex] = ConvertUnsignedFixed32ToFloatRepresentation(luRandomA);
    mauIntegerBuffer[muOldestBufferIndex + 1] = ConvertUnsignedFixed32ToFloatRepresentation((luRandomA << 23) | (luRandomB >> 9));
    mauIntegerBuffer[muOldestBufferIndex + 2] = ConvertUnsignedFixed32ToFloatRepresentation((luRandomB << 14) | (luRandomC >> 18));
    mauIntegerBuffer[muOldestBufferIndex + 3] = ConvertUnsignedFixed32ToFloatRepresentation(luRandomC << 5);
    muOldestBufferIndex ^= 4;
    return lvResultPlusOne - rw::math::vpu::GetVector4_One();
}

// DWARF CgsRandom.h:81, body below the class (locals :551..:554): a point of the unit disc by rejection (the test on PS3
// line :558, lfS on :562), lifted onto the unit sphere. ARTIST has no out-of-line copy: EffectsModule::BurstAreaEmitParticles
// 0x822925AC..0x82292688, HandleCrashingTrail 0x822912F0 and 0x8229166C. Forced for the reason given at RandomVector4: under
// plain `inline` the XDK calls it.
__forceinline rw::math::vpu::Vector3 Random::RandomUnitVector()
{
    f32 lfV1;
    f32 lfV2;
    f32 lfS;
    f32 lfAlpha;

    do
    {
        lfV1 = RandomFloat() * 2.0f - 1.0f;
        lfV2 = RandomFloat() * 2.0f - 1.0f;
        lfS = lfV1 * lfV1 + lfV2 * lfV2;
    } while (lfS >= 1.0f);

    lfAlpha = rw::math::fpu::Sqrt(1.0f - lfS) * 2.0f;
    return rw::math::vpu::Vector3(lfAlpha * lfV1, lfAlpha * lfV2, lfS * 2.0f - 1.0f);
}

CGS_STATIC_ASSERT((sizeof(Random) == 0x30), "CgsNumeric::Random layout drift");
CGS_STATIC_ASSERT((__alignof(Random) == 16),
              "CgsNumeric::Random is 16-aligned (the DWARF union's VectorIntrinsic[2] member); "
              "at align 8 an embedder can seat it at +8 and shift everything behind it");
}

#undef CGS_ARTIST_CGSRANDOM_FILE
