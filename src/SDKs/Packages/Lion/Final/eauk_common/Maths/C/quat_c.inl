#pragma once

// DWARF eauk_common/Maths/C/quat_c.inl, included at the end of the class's header: cParticleLocator::GetMat 0x8290E288
// has ARTIST's bytes only where it sees ToMatrix, and Update 0x829098D0 only while FromMatrix is inline.

#include <math.h>   // sqrtf

// cQuat::FromMatrix @ 0x82908450 and cQuat::ToMatrix @ 0x8290A9D8.
//
// Both are pure scalar FPU routines on the X360 (lfs/stfs/fadds/fsubs/fmuls/fsqrts/
// fdivs) over a 4-float quaternion (lanes x,y,z,w) and a 16-float cMatrix (the four
// 4-float lane rows xa/ya/za/wa). The rodata constants resolve as:
//   flt_82001C98 = 1.0   flt_82001CC0 = 0.0   flt_82001D9C = 2.0
//   flt_82004EF4 = 4.0   flt_82003F40 = 0.25
//
// Matrix float-index -> cMatrix lane map (idx = byte_offset/4):
//   0..3   = xa.{x,y,z,w}   (row 0)
//   4..7   = ya.{x,y,z,w}   (row 1)
//   8..11  = za.{x,y,z,w}   (row 2)
//   12..15 = wa.{x,y,z,w}   (row 3)

// ---------------------------------------------------------------------------------------
// FromMatrix (X360 @ 0x82908450) -- rotation matrix -> quaternion (Shepperd's method).
//
// ASM: builds the four trace candidates
//     t0 = m00 - m11 - m22 + 1     (x largest)
//     t1 = 1 - m00 + m11 - m22     (y largest)
//     t2 = 1 - m00 - m11 + m22     (z largest)
//     t3 = m00 + m11 + m22 + 1     (w largest)
// (m00=xAxis.x=idx0, m11=yAxis.y=idx5, m22=zAxis.z=idx10), picks the max via the
// fcmpu/fmr cascade, then for the winning branch computes s = 1/sqrt(cand*4), sets the
// dominant component to sqrt(cand*4)*0.25 and the other three from the off-diagonal
// sums/differences * s. The off-diagonal terms are read by their exact byte offsets:
//   idx1=xAxis.y idx2=xAxis.z idx4=yAxis.x idx6=yAxis.z idx8=zAxis.x idx9=zAxis.y.
inline void cQuat::FromMatrix(const cMatrix& aMat)
{
    f32 lMax;

    f32 lD0 = aMat.xa.x;
    f32 lD1 = aMat.ya.y;
    f32 lD2 = aMat.za.z;

    f32 lXx = 1.0f + lD0 - lD1 - lD2;
    f32 lYy = 1.0f - lD0 + lD1 - lD2;
    f32 lZz = 1.0f - lD0 - lD1 + lD2;
    f32 lWw = lD0 + lD1 + lD2 + 1.0f;

    lMax = lXx;
    if (lYy > lMax)
    {
        lMax = lYy;
    }
    if (lZz > lMax)
    {
        lMax = lZz;
    }
    if (lWw > lMax)
    {
        lMax = lWw;
    }

    if (lMax == lWw)
    {
        f32 lW4 = 1.0f / sqrtf(lWw * 4.0f);
        x = (aMat.za.y - aMat.ya.z) * lW4;
        y = (aMat.xa.z - aMat.za.x) * lW4;
        z = (aMat.ya.x - aMat.xa.y) * lW4;
        w = sqrtf(lWw * 4.0f) * 0.25f;
    }
    else if (lMax == lXx)
    {
        f32 lX4 = 1.0f / sqrtf(lXx * 4.0f);
        x = sqrtf(lXx * 4.0f) * 0.25f;
        y = (aMat.ya.x + aMat.xa.y) * lX4;
        z = (aMat.za.x + aMat.xa.z) * lX4;
        w = (aMat.za.y - aMat.ya.z) * lX4;
    }
    else if (lMax == lYy)
    {
        f32 lY4 = 1.0f / sqrtf(lYy * 4.0f);
        x = (aMat.ya.x + aMat.xa.y) * lY4;
        y = sqrtf(lYy * 4.0f) * 0.25f;
        z = (aMat.za.y + aMat.ya.z) * lY4;
        w = (aMat.xa.z - aMat.za.x) * lY4;
    }
    else
    {
        f32 lZ4 = 1.0f / sqrtf(lZz * 4.0f);
        x = (aMat.za.x + aMat.xa.z) * lZ4;
        y = (aMat.za.y + aMat.ya.z) * lZ4;
        z = sqrtf(lZz * 4.0f) * 0.25f;
        w = (aMat.ya.x - aMat.xa.y) * lZ4;
    }
}

// ---------------------------------------------------------------------------------------
// ToMatrix (X360 @ 0x8290A9D8) -- quaternion -> 4x4 rotation matrix (row-major).
//
// ASM: loads the quaternion lanes (qx=idx0, qy=idx1, qz=idx2, qw=idx3), forms the
// doubled products 2x*,2y*,2z*,2w* with the 2.0 constant, then writes the standard
// quaternion rotation matrix. The two UNAMBIGUOUS early stores pin the convention:
//   xAxis.y (idx1) <- 2xy - 2wz      xAxis.z (idx2) <- 2xz + 2wy
// which is the row-major R (v' = R*v); the remaining diagonal/off-diagonal terms follow.
//
// One component setter at a time: ARTIST stores the rows y, z and w four times each (0x8290AA6C..0x8290AB94), the other three
// words of the row written back at each call (cMatrix::SetXaxisX and its fifteen neighbours).
inline void cQuat::ToMatrix(cMatrix& aMat) const
{
    f32 lx2, ly2, lz2;
    f32 lxx, lyy, lzz, lwx, lwy, lwz, lxy, lxz, lyz;

    lx2 = x * 2.0f;
    ly2 = y * 2.0f;
    lz2 = z * 2.0f;

    lxx = x * lx2;
    lyy = y * ly2;
    lzz = z * lz2;
    lwx = w * lx2;
    lwy = w * ly2;
    lwz = w * lz2;
    lxy = y * lx2;
    lxz = z * lx2;
    lyz = z * ly2;

    aMat.SetXaxisX(1.0f - (lyy + lzz));
    aMat.SetXaxisY(lxy - lwz);
    aMat.SetXaxisZ(lxz + lwy);
    aMat.SetXaxisW(0.0f);
    aMat.SetYaxisX(lxy + lwz);
    aMat.SetYaxisY(1.0f - (lxx + lzz));
    aMat.SetYaxisZ(lyz - lwx);
    aMat.SetYaxisW(0.0f);
    aMat.SetZaxisX(lxz - lwy);
    aMat.SetZaxisY(lyz + lwx);
    aMat.SetZaxisZ(1.0f - (lxx + lyy));
    aMat.SetZaxisW(0.0f);
    aMat.SetWaxisX(0.0f);
    aMat.SetWaxisY(0.0f);
    aMat.SetWaxisZ(0.0f);
    aMat.SetWaxisW(1.0f);
}
