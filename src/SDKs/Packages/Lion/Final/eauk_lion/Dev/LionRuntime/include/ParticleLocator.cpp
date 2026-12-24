// ============================================================================
// SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.cpp
//
// cParticleLocator runtime -- the animated locator transform node for the Lion
// (eauk_lion) particle system.
//
// Reconstructed store-for-store from the X360 asm for:
//   cParticleLocator::Init    @ 0x82909810
//   cParticleLocator::GetMat  @ 0x8290E288   (landed 2026-09-03)
//   cParticleLocator::Update  @ 0x829098D0   (landed 2026-09-03)
//
// ⭐ GetMat WAS PARKED ON A COMMENT, NOT ON A FACT. This file used to say the blend masked
// each rotated basis row "through the un-exported VMX mask blob unk_820FEBD0 ... an
// un-recoverable rodata permute/mask table". tools/re/x360rd.py reads that address in one
// command: { FFFFFFFF, FFFFFFFF, FFFFFFFF, 00000000 }, the ordinary xyz-keep / w-drop
// selector, with 1.0f x4 in the quadword straight after it -- the value vsel puts into the
// translation row's w. What was left was 158 instructions of keyframe blend.
// ============================================================================

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/ParticleLocator.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Common/EAUtils.h"
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/InlineMathsUtils.h"

namespace
{
    inline void SetQuat(cQuat& arQ, f32 aX, f32 aY, f32 aZ, f32 aW)
    {
        arQ.x = aX;
        arQ.y = aY;
        arQ.z = aZ;
        arQ.w = aW;
    }
}

// ----------------------------------------------------------------------------
// cParticleLocator::Init  @ 0x82909810
//
// Resets the locator to its default state:
//   * mMat -> identity 4x4 (asm 0x82909828..0x82909870: f13=1.0 on the diagonal,
//     f0=0.0 elsewhere; flt_82001C98=1.0, flt_82001CC0=0.0),
//   * mVel -> 0 (asm 0x82909874..0x82909880),
//   * mTime / mIndex -> 0, mFlags -> 1, mpPosEvaluator -> null
//     (asm 0x82909884..0x82909890 -- see the ParticleLocator.h banner for why the last
//     two are NOT "mKeyCount = 1; mFlags = 0"),
//   * the two keyframes -> identity rotation (0,0,0,1) + zero translation, and both
//     keyframe timestamps -> 0 (the do-loop @0x82909894, 2 iterations).
// The two-iteration loop is re-rolled here over the keyframe arrays.
// ----------------------------------------------------------------------------
void cParticleLocator::Init()
{
    mMat.xa.Set(1.0f, 0.0f, 0.0f, 0.0f);
    mMat.ya.Set(0.0f, 1.0f, 0.0f, 0.0f);
    mMat.za.Set(0.0f, 0.0f, 1.0f, 0.0f);
    mMat.wa.Set(0.0f, 0.0f, 0.0f, 1.0f);
    mVel.Set(0.0f, 0.0f, 0.0f, 0.0f);

    mTime.BuildZero();
    mIndex = 0;
    mFlags = 1;
    mpPosEvaluator = 0;

    for (u32 luKey = 0; luKey < 2; ++luKey)
    {
        SetQuat(mCacheQuat[luKey], 0.0f, 0.0f, 0.0f, 1.0f);
        mCacheTime[luKey].BuildZero();
        mCachePos[luKey].Set(0.0f, 0.0f, 0.0f, 0.0f);
    }
}

// cParticleLocator::GetMat  @ 0x8290E288 (DWARF ParticleLocator.cpp:115, locals lGameTimeDiff :119, lWeight :120, lIndexCurr :121, lMat0 / lMat1
// :134; PS3 0xD44594): the matrix at aTime, interpolated between the two cached keys and cached itself. mIndex names the older key (Update has just
// moved it on), lIndexCurr the key written last; without two valid keys the last one is used as it is.
const cMatrix& cParticleLocator::GetMat(const cTime& aTime) const
{
    if (aTime != mTime)
    {
        f32 lGameTimeDiff;
        f32 lWeight;
        u32 lIndexCurr;

        lIndexCurr = mIndex ^ 1;
        lGameTimeDiff = mCacheTime[lIndexCurr].GetTimeDiffSeconds(mCacheTime[mIndex]);
        if (lGameTimeDiff > 0.0f && mCacheTime[mIndex].GetTimeMilliSeconds() != 0)
        {
            lWeight = aTime.GetTimeDiffSeconds(mCacheTime[mIndex]) / lGameTimeDiff;
            lWeight = fmin2(lWeight, 1.0f);
            lWeight = fmax2(lWeight, 0.0f);

            prefetch(this);

            cMatrix lMat0;
            cMatrix lMat1;
            mCacheQuat[mIndex].ToMatrix(lMat0);
            mCacheQuat[lIndexCurr].ToMatrix(lMat1);
            lMat0.SetTrans(mCachePos[mIndex].GetX(), mCachePos[mIndex].GetY(), mCachePos[mIndex].GetZ());
            lMat1.SetTrans(mCachePos[lIndexCurr].GetX(), mCachePos[lIndexCurr].GetY(), mCachePos[lIndexCurr].GetZ());
            mMat.Lerp(lMat0, lMat1, lWeight);
        }
        else
        {
            mCacheQuat[lIndexCurr].ToMatrix(mMat);
            mMat.SetTrans(mCachePos[lIndexCurr].GetX(), mCachePos[lIndexCurr].GetY(), mCachePos[lIndexCurr].GetZ());
        }
        mTime = aTime;
    }
    return mMat;
}

// ----------------------------------------------------------------------------
// cParticleLocator::Update  @ 0x829098D0        (DWARF ParticleLocator.h:41)
//
// Push one new keyframe -- arMat's translation and rotation stamped at arTime -- into the
// ping-pong pair, flip mIndex to point at the OTHER slot, and derive mVel from the two
// stamps that now bracket the present.
//
// ⭐ THE INDEX FLIP IS WHY GetMat READS THE WAY IT DOES. Update writes slot mIndex and then
// sets mIndex ^= 1 (asm 0x8290992C / 0x82909938), so after a call mIndex names the OLDER
// key and mIndex^1 the one just written -- which is exactly the FROM / TO pairing GetMat
// interpolates between.
//
// ⭐ THE VELOCITY IS A BACKWARD DIFFERENCE, and the register trace has to be followed to see
// it: 0x829099AC..0x829099D0 build r10 = &mCachePos[newIndex] (the older key) and
// r9 = &mCachePos[oldIndex] (the one just written), and each `fsubs` is
// (just-written - older) / (nowTicks - olderTicks). Only x/y/z are scaled; mVel.w is left
// alone by the velocity path (it is only ever cleared on the reset path below).
//
// mFLAGS: the asm masks two bits, and what each does is read off the branch it guards.
//   bit 1 (0x2, `rlwinm r11,0,30,30` @0x82909930) -- when set, Update stops after storing
//     the key: no velocity is derived and mVel is not even cleared. An externally driven
//     locator.
//   bit 0 (0x1, `clrlwi r11,31` @0x82909940) -- when set, Update ZEROES mVel and clears the
//     bit (`clrrwi r11,r11,1` @0x82909A40). cParticleLocator::Init sets mFlags = 1, so the
//     first Update after a reset publishes no velocity rather than a velocity measured
//     across a discontinuity. The DWARF's Teleport(const cMatrix&, const cTime&) is the
//     obvious other setter; it is not reconstructed, so that is stated as inference, not
//     asserted.
//
// ⚠ THE SAME `divw.` GUARD AS GetMat, TWICE: 0x8290995C and 0x82909970 test both stamps'
// GetTimeMilliSeconds() and take the reset path if either is zero -- i.e. a pair that has
// not been keyed twice yet cannot produce a velocity.
// ----------------------------------------------------------------------------
void cParticleLocator::Update(const cMatrix& aMat, const cTime& aTime)
{
    u32 lIndexCurr;
    f32 lTimeDiff;

    // ARTIST re-reads mIndex (0x9c) before each of the first three stores (0x829098E8, 0x829098FC,
    // 0x82909910): the stores through mCachePos / mCacheTime / mCacheQuat may alias it, so the
    // index is not held in a local until after FromMatrix (0x82909924).
    mCachePos[mIndex]  = aMat.wa;
    mCacheTime[mIndex] = aTime;
    mCacheQuat[mIndex].FromMatrix(aMat);

    lIndexCurr = mIndex;
    mIndex     = lIndexCurr ^ 1u;

    if ((mFlags & E_FLAG_EXTERNAL_VELOCITY) == 0)
    {
        if ((mFlags & E_FLAG_VELOCITY_INVALID) == 0 &&
            mCacheTime[lIndexCurr].GetTimeMilliSeconds() != 0 &&
            mCacheTime[mIndex].GetTimeMilliSeconds() != 0)
        {
            lTimeDiff = mCacheTime[lIndexCurr].GetTimeDiffSeconds(mCacheTime[mIndex]);
            if (lTimeDiff > 0.0f)
            {
                mVel.Sub(mCachePos[lIndexCurr], mCachePos[mIndex]);
                mVel /= lTimeDiff;
            }
        }
        else
        {
            // The reset path: drop the invalid-velocity bit and publish zero (ARTIST 0x82909A3C).
            mFlags &= ~static_cast<u32>(E_FLAG_VELOCITY_INVALID);
            mVel.Zero();
        }
    }
}
