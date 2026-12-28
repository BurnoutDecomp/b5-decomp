#pragma once

#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic_operation.h"   // _asmCreateVectorAxis

namespace rw
{
namespace math
{
namespace vpu
{
    // DecFIGS vector3plus.h:34/59..78/130..174. One real register; self-copy
    // and assignment stay implicit for ARTIST's by-value v1/free-return contract.
    class __declspec(passinreg) Vector3Plus
    {
    public:
        typedef const Vector3Plus InParam;
        typedef Vector3Plus& OutParam;
        typedef Vector3Plus& InOutParam;

        Vector3Plus() {}
        Vector3Plus(float x, float y, float z, float plus)
        {
            detail::VectorIntrinsicUnion u;
            u.scalarFloat[0] = x;
            u.scalarFloat[1] = y;
            u.scalarFloat[2] = z;
            u.scalarFloat[3] = plus;
            mV = u.vector;
        }
        explicit Vector3Plus(const float xyzplus[4])
        {
            VectorIntrinsic value;
            value.v[0] = xyzplus[0]; value.v[1] = xyzplus[1];
            value.v[2] = xyzplus[2]; value.v[3] = xyzplus[3];
            mV = value;
        }
        Vector3Plus(VectorIntrinsicInParam value) { mV = value; }
        Vector3Plus(VecFloat::InParam x, VecFloat::InParam y,
                    VecFloat::InParam z, VecFloat::InParam plus)
        { Set(x, y, z, plus); }
        Vector3Plus(VecFloatRefIndex::InParam x, VecFloatRefIndex::InParam y,
                    VecFloatRefIndex::InParam z, VecFloatRefIndex::InParam plus)
        { Set(x, y, z, plus); }
        template<VectorAxis X, VectorAxis Y, VectorAxis Z, VectorAxis W>
        Vector3Plus(VecFloatRef<X> x, VecFloatRef<Y> y,
                    VecFloatRef<Z> z, VecFloatRef<W> plus)
        { Set(x, y, z, plus); }

        Vector3Plus& operator=(VectorIntrinsicInParam value) { mV = value; return *this; }
        operator VectorIntrinsic&() { return mV; }
        operator const VectorIntrinsic&() const { return mV; }
        void SetVector(VectorIntrinsicInParam value) { mV = value; }
        VectorIntrinsic& GetVector() { return mV; }
        const VectorIntrinsic& GetVector() const { return mV; }

        void Set(float x, float y, float z, float plus)
        {
            detail::VectorIntrinsicUnion u;
            u.scalarFloat[0] = x;
            u.scalarFloat[1] = y;
            u.scalarFloat[2] = z;
            u.scalarFloat[3] = plus;
            mV = u.vector;
        }
        void Set(VecFloat::InParam x, VecFloat::InParam y,
                 VecFloat::InParam z, VecFloat::InParam plus)
        {
            // ARTIST BrnSkyDomeManager::Render 0x8240036C..0x824003E0: the two controls 0x82CDA3C0 / 0x82CDA400.
            {
                VectorIntrinsic temp0, temp1;
                temp0 = __vperm(x.mV, y.mV, *reinterpret_cast<const VectorIntrinsic*>(detail::VectorPermuteConstant<0, 0, VectorAxisX, 4 + VectorAxisY>::value));
                temp1 = __vperm(z.mV, plus.mV, *reinterpret_cast<const VectorIntrinsic*>(detail::VectorPermuteConstant<VectorAxisZ, 4 + VectorAxisW, 0, 0>::value));
                mV = __vsldoi(temp0, temp1, 8);
            }
        }
        void Set(VecFloatRefIndex::InParam x, VecFloatRefIndex::InParam y,
                 VecFloatRefIndex::InParam z, VecFloatRefIndex::InParam plus)
        {
            VectorIntrinsic value;
            value.v[0] = x.mV.v[x.mIndex]; value.v[1] = y.mV.v[y.mIndex];
            value.v[2] = z.mV.v[z.mIndex]; value.v[3] = plus.mV.v[plus.mIndex];
            mV = value;
        }
        template<VectorAxis X, VectorAxis Y, VectorAxis Z, VectorAxis W>
        void Set(VecFloatRef<X> x, VecFloatRef<Y> y,
                 VecFloatRef<Z> z, VecFloatRef<W> plus)
        {
            VectorIntrinsic value;
            value.v[0] = x.mV.v[X]; value.v[1] = y.mV.v[Y];
            value.v[2] = z.mV.v[Z]; value.v[3] = plus.mV.v[W];
            mV = value;
        }
        // DecFIGS records this body's `VectorIntrinsicUnion temp` local: vector3plus_type_inline.h:62, temp at :65
        // (dwarfdump/SDKs/EATech/include/rw/math/vpu/detail/vector3plus_type_inline.h:17-21). ARTIST runs it for SetX / SetY /
        // SetZ / SetPlus(float), 0x825F5008..0x825F5084: lvx128, stvx128 to the stack, stfs the lane, lvx128, stvx128.
        void SetComponent(int i, float value)
        {
            detail::VectorIntrinsicUnion temp;
            temp.vector = mV;
            temp.scalarFloat[i] = value;
            mV = temp.vector;
        }
        void SetComponent(int i, VecFloat::InParam value) { mV.v[i] = value.mV.v[VectorAxisX]; }
        void SetComponent(int i, VecFloatRefIndex::InParam value) { mV.v[i] = value.mV.v[value.mIndex]; }
        template<VectorAxis I>
        void SetComponent(int i, VecFloatRef<I> value) { mV.v[i] = value.mV.v[I]; }

        void SetX(float value) { SetComponent(0, value); }
        // SetX / SetY / SetZ(VecFloat) are the lane insert, as Vector3's (detail/vector3_type_inline.h:98 / :119 /
        // :140) and SetPlus below: ARTIST RotationBehaviour::Process 0x8290D984 / 0x8290D994 (`vrlimi128` mask 2 of the
        // splatted VecFloat, Z) and SizeBehaviour::Process 0x8290DB38 / 0x8290DB44 (mask 8, X).
        void SetX(VecFloat::InParam value) { mV = __vrlimi(mV, value.mV, 8, 0); }
        void SetX(VecFloatRefIndex::InParam value) { SetComponent(0, value); }
        template<VectorAxis I> void SetX(VecFloatRef<I> value) { SetComponent(0, value); }
        void SetY(float value) { SetComponent(1, value); }
        void SetY(VecFloat::InParam value) { mV = __vrlimi(mV, value.mV, 4, 0); }
        void SetY(VecFloatRefIndex::InParam value) { SetComponent(1, value); }
        template<VectorAxis I> void SetY(VecFloatRef<I> value) { SetComponent(1, value); }
        void SetZ(float value) { SetComponent(2, value); }
        void SetZ(VecFloat::InParam value) { mV = __vrlimi(mV, value.mV, 2, 0); }
        void SetZ(VecFloatRefIndex::InParam value) { SetComponent(2, value); }
        template<VectorAxis I> void SetZ(VecFloatRef<I> value) { SetComponent(2, value); }
        void SetPlus(float value) { SetComponent(3, value); }
        // A lane insert, as SetVector3 below: ARTIST ParamTransform::Update 0x827130F8 /
        // 0x82713114 (`vrlimi128` mask 1 of the splatted VecFloat, then stvx128).
        void SetPlus(VecFloat::InParam value) { mV = __vrlimi(mV, value.mV, 1, 0); }
        void SetPlus(VecFloatRefIndex::InParam value) { SetComponent(3, value); }
        // ARTIST EffectsSerialiserStaticLayout::SetGlassEventData 0x8227EE70 / 0x8227EE94 / 0x8227EEB8: the lane insert with
        // the source lane rotated in, as Vector4's setters.
        template<VectorAxis I> void SetPlus(VecFloatRef<I> value) { mV = __vrlimi(mV, value.mV, 1, (static_cast<int>(I) - 3) & 3); }
        void SetZero() { mV = __vspltisw(0); }

        // The real SDK aliases the complete register as Vector3; the plus lane is
        // retained. Reconstructing a float3 here would incorrectly clear that lane.
        const Vector3& GetVector3() const { return reinterpret_cast<const Vector3&>(*this); }
        void SetVector3(Vector3::InParam value) { mV = __vrlimi(value.mV, mV, 1, 0); }

        VecFloatRefIndex GetComponent(int i) { return VecFloatRefIndex(mV, i); }
        const VecFloatRefIndex GetComponent(int i) const { return VecFloatRefIndex(const_cast<Vector3Plus*>(this)->mV, i); }
        VecFloatRefIndex operator[](int i) { return GetComponent(i); }
        const VecFloatRefIndex operator[](int i) const { return GetComponent(i); }
        VecFloatRefX GetX() { return VecFloatRefX(mV); }
        const VecFloatRefX GetX() const { return VecFloatRefX(const_cast<Vector3Plus*>(this)->mV); }
        VecFloatRefY GetY() { return VecFloatRefY(mV); }
        const VecFloatRefY GetY() const { return VecFloatRefY(const_cast<Vector3Plus*>(this)->mV); }
        VecFloatRefZ GetZ() { return VecFloatRefZ(mV); }
        const VecFloatRefZ GetZ() const { return VecFloatRefZ(const_cast<Vector3Plus*>(this)->mV); }
        VecFloatRefW GetPlus() { return VecFloatRefW(mV); }
        const VecFloatRefW GetPlus() const { return VecFloatRefW(const_cast<Vector3Plus*>(this)->mV); }
        VecFloatRefX X() { return GetX(); }
        const VecFloatRefX X() const { return GetX(); }
        VecFloatRefY Y() { return GetY(); }
        const VecFloatRefY Y() const { return GetY(); }
        VecFloatRefZ Z() { return GetZ(); }
        const VecFloatRefZ Z() const { return GetZ(); }
        VecFloatRefW UserData() { return GetPlus(); }
        const VecFloatRefW UserData() const { return GetPlus(); }

    public:
        VectorIntrinsic mV;
    };
}
}
}
