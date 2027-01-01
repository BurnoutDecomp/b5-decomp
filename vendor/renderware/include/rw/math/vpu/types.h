#pragma once

#include <vectorintrinsics.h>
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "SDKs/EATech/include/rw/math/vpu/vector4.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/vector3plus.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar.h"
#include "SDKs/EATech/include/rw/math/vpu/mask3_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/mask4_operation.h"

// Shared rwmath type entry point. Vector3/4 use their genuine SDK class homes above.
// Vector2 remains the separately recovered VPU16 type; packed FPU/Basic2D pairs
// and the existing matrix/quaternion declarations retain their distinct contracts.

namespace rw
{
namespace math
{
namespace vpu
{
    // ARTIST821F0DB0 / DecFIGS vector2.h:45/49/130: genuine VPU register.
    // Copy construction and assignment stay implicit for the native value ABI.
    struct CGS_ALIGN(16) __declspec(passinreg) Vector2
    {
        __vector4 mV;
        typedef const Vector2 InParam;
        Vector2() {}
        // rwmath vector2_type_inline.h:29 (DecFIGS :36, its union local :39) fills x and y of a vector and assigns it;
        // the Xenon fill is the aggregate initialiser, as Vector3's (0x821F0DD8), whose zeroed z/w words go through
        // their own address in one doubleword store (ARTIST's out-of-line copy 0x821F0DB0: addi r11,r1,-8 ...
        // std r10,0(r11)).
        Vector2(float x, float y)
        {
            const VectorIntrinsic lValue = { x, y };
            mV = lValue;
        }
        // DecFIGS vector2.h:55 / vector2_type_inline.h:81 `Vector2(const VecFloat x, const VecFloat y)`: the two
        // splatted scalars assembled by the SDK's two-axis create (vector_intrinsic_operation.h), whose Xenon form is a
        // single vperm against the {X0, Y1, X0, X0} control. ARTIST VectorFont::PrintComplex 0x8281FB38 / 0x8281FB58
        // (vperm v2 / v1 with the control at 0x82CDA350 = 00010203 14151617 00010203 00010203) builds the two stroke
        // endpoints this way.
        Vector2(VecFloat::InParam x, VecFloat::InParam y)
            : mV(_asmCreateVectorAxis<VectorAxisX, VectorAxisY>(x.mV, y.mV))
        {
        }
        // DecFIGS vector2_type_inline.h:97 `Vector2<XSRC, YSRC>(VecFloatRef<XSRC>&, VecFloatRef<YSRC>&)`: the lane-reference
        // form (vector2.h:55's template twin). Two lane references pick their source lanes through the same two-axis
        // create (ARTIST OnlineGameRoomPlayerInfo::Update 0x824B13E8: the <X, Z> control 0x82CDA450 and one vperm); without
        // it a pair of lane references is ambiguous between the float and the VecFloat constructors.
        template<VectorAxis XSRC_INDEX, VectorAxis YSRC_INDEX>
        Vector2(VecFloatRef<XSRC_INDEX> x, VecFloatRef<YSRC_INDEX> y)
            : mV(_asmCreateVectorAxis<XSRC_INDEX, YSRC_INDEX>(x.mV, y.mV))
        {
        }
        // DecFIGS vector2.h:37 `Vector2(const VecFloatRefIndex& x, const VecFloatRefIndex& y)`: each lane selected by the lvsl / vspltw
        // permute of its index, then the two-axis create. ARTIST MainMapComponent::Update 0x824697DC..0x82469810.
        Vector2(VecFloatRefIndex::InParam x, VecFloatRefIndex::InParam y)
        {
            VectorIntrinsic xV, yV;
            { VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(x.mIndex))), 0); xV = __vperm(x.mV, x.mV, permConstant); }
            { VectorIntrinsic permConstant = __vspltw(__lvsl(0, (4*(int)(y.mIndex))), 0); yV = __vperm(y.mV, y.mV, permConstant); }
            mV = _asmCreateVectorAxis<VectorAxisX, VectorAxisY>(xV, yV);
        }
        // rwmath vector2.h / vector2_type_inline.h: the raw-register constructor the
        // vector2 operations return through (e.g. operator+ = Vector2(vaddfp(a, b))).
        Vector2(VectorIntrinsicInParam v) { mV = v; }
        // DecFIGS vector2_type_inline.h:114 `operator=(VectorIntrinsicInParam v)`: a register goes straight into the vector (the SinCosFast
        // result SteeringFan::GenerateFanVectors stores at 0x827796C8).
        Vector2& operator=(VectorIntrinsicInParam v) { mV = v; return *this; }
        // DecFIGS vector2.h:66 / :67 (vector2_type_inline.h:128): the register itself, as Vector3's and Vector4's, so that a Vector2
        // goes to the rw::math::vpl functions as it is (VehiclePhysics::HandleWheelPairFriction 0x825FB458).
        operator VectorIntrinsic&() { return mV; }
        operator const VectorIntrinsic&() const { return mV; }
        void SetZero() { mV = __vspltisw(0); }

        // DecFIGS vector2_type_inline.h:224 (local `VectorIntrinsicUnion u`, :226): the same x/y fill as the
        // two-float constructor above, applied to an existing vector (Debug2DImmediateRender::DrawBox's
        // lPosition/lSize locals, CgsDebug2DImmediateRender.cpp:488/:489).
        void Set(float x, float y)
        {
            const VectorIntrinsic lValue = { x, y };
            mV = lValue;
        }

        // DecFIGS vector2_type_inline.h:153 `Set(const VecFloat x, const VecFloat y)`: the constructor's two-axis create
        // (the vperm against the {X0, Y1, X0, X0} control 0x82CDA350) applied to an existing vector; ARTIST
        // GripCurveDebugWindow::Update 0x825B94D0..0x825B952C builds the graph range with it.
        void Set(VecFloat::InParam x, VecFloat::InParam y)
        {
            mV = _asmCreateVectorAxis<VectorAxisX, VectorAxisY>(x.mV, y.mV);
        }

        // DecFIGS vector2_type_inline.h:172 `Set<XSRC, YSRC>(VecFloatRef<XSRC>&, VecFloatRef<YSRC>&)`: the lane-reference
        // twin of the form above (PVSModule::Update 0x822EE110, the <X, Z> control 0x82CDA450).
        template<VectorAxis XSRC_INDEX, VectorAxis YSRC_INDEX>
        void Set(VecFloatRef<XSRC_INDEX> x, VecFloatRef<YSRC_INDEX> y)
        {
            mV = _asmCreateVectorAxis<XSRC_INDEX, YSRC_INDEX>(x.mV, y.mV);
        }

        // DecFIGS vector2_type_inline.h:175, 241 and 268. A scalar assignment
        // keeps the other lanes of the existing vector.
        void SetComponent(int liComponent, float lfValue)
        {
            detail::VectorIntrinsicUnion lValue;
            lValue.vector = mV;
            lValue.scalarFloat[liComponent] = lfValue;
            mV = lValue.vector;
        }

        void SetX(float lfX) { SetComponent(0, lfX); }
        void SetY(float lfY) { SetComponent(1, lfY); }

        // DecFIGS vector2_type_inline.h:246 `SetX(const VecFloat x)` (local permuteControl :249) and its Y twin: the lane
        // insert from a VecFloat register (every lane holds the value, so no rotate). ARTIST
        // Debug2DImmediateRender::DrawText 0x82823F5C / 0x82823F60: vrlimi128 mask 8 then mask 4 on the corner vector.
        void SetX(VecFloat::InParam x) { mV = __vrlimi(mV, x.mV, (0x8 >> (VectorAxisX)), 0); }
        void SetY(VecFloat::InParam y) { mV = __vrlimi(mV, y.mV, (0x8 >> (VectorAxisY)), 0); }

        // rwmath vector2_type_inline.h:249/:277 (DecFIGS vector2.h:89-97): a constant lane from a lane reference, the
        // Xenon vrlimi128 lane insert as Vector3's (mask 8 >> D, rotate (S - D) & 3; Debug2DImmediateRender::
        // Is2DLineOnScreen 0x8281A39C SetY<VectorAxisY> mask 4 / 0x8281A3DC SetX<VectorAxisX> mask 8, rotate 0).
        template<VectorAxis INDEX>
        void SetX(VecFloatRef<INDEX> x)
        {
            mV = __vrlimi(mV, x.mV, (0x8 >> (VectorAxisX)), (((int)(INDEX)) - (VectorAxisX)) & 3);
        }
        template<VectorAxis INDEX>
        void SetY(VecFloatRef<INDEX> y)
        {
            mV = __vrlimi(mV, y.mV, (0x8 >> (VectorAxisY)), (((int)(INDEX)) - (VectorAxisY)) & 3);
        }

        // rwmath vector2.h:117-125 / vector2_type_inline.h:219-227 (DecFIGS vector2.h:117-125, inline :230-238):
        // the lane references the rwmath operators take (Debug2DImmediateRender::Is2DPointOnScreen's
        // operator>=<VectorAxisX,VectorAxisX>, DecFIGS CgsDebug2DImmediateRender.cpp:1027).
        VecFloatRefX X() { return VecFloatRefX(mV); }
        const VecFloatRefX X() const { return VecFloatRefX(const_cast<Vector2*>(this)->mV); }
        VecFloatRefY Y() { return VecFloatRefY(mV); }
        const VecFloatRefY Y() const { return VecFloatRefY(const_cast<Vector2*>(this)->mV); }

        VecFloatRefX GetX() { return VecFloatRefX(mV); }
        const VecFloatRefX GetX() const { return VecFloatRefX(const_cast<Vector2*>(this)->mV); }
        VecFloatRefY GetY() { return VecFloatRefY(mV); }
        const VecFloatRefY GetY() const { return VecFloatRefY(const_cast<Vector2*>(this)->mV); }

        // rwmath vector2.h:101-104 / vector2_type_inline.h:193-211: the runtime-lane references
        // (Debug2DImmediateRender::Do2DBoxesIntersect 0x82816E50 compares lBox0Max[liIndex] through them:
        // one lvsl/vspltw permute per index, DecFIGS cpp:1257-1259).
        VecFloatRefIndex GetComponent(int i) { return VecFloatRefIndex(mV, i); }
        const VecFloatRefIndex GetComponent(int i) const { return VecFloatRefIndex(const_cast<Vector2*>(this)->mV, i); }
        VecFloatRefIndex operator[](int i) { return VecFloatRefIndex(mV, i); }
        const VecFloatRefIndex operator[](int i) const { return VecFloatRefIndex(const_cast<Vector2*>(this)->mV, i); }
    };

    // The SDK quaternion: DWARF quaternion.h:27 gives it ONE member, the register `mV` (quaternion.h:158), with w the scalar part;
    // the lane-named floats this tree used to carry were a PC-era stand-in (ARTIST copies a Quaternion with lvx128 / stvx128, as
    // BrnReplayArray<Quaternion, 254>::Write 0x82654ED4 shows). The constructors, assignments and accessors below are the ones DWARF
    // lists (quaternion.h:48-153); the bodies are those of the same-named Vector4 members, DWARF quaternion_type_inline.h:25-392.
    // JointFrames::mQuatA/mQuatB/mQuatL, DriveFrames::mQuatA/mQuatB and RigidBody::mQuat are `Quaternion` in DWARF.
    struct CGS_ALIGN(16) Quaternion
    {
        typedef const Quaternion InParam;

        VectorIntrinsic mV;                                                    // quaternion.h:158

        Quaternion() {}                                                        // quaternion_type_inline.h:218, no body
        Quaternion(const Quaternion& rhs) { mV = rhs.mV; }                      // quaternion.h:49, quaternion_type_inline.h:249
        // quaternion.h:49 / :61 (the copy constructor and operator=(Quaternion), quaternion_type_inline.h:249 / :263) stay IMPLICIT, as Vector4's do (vector4.h:
        // XDK passinreg plus implicit copy/assignment): a user-written pair is kept out of line by the XDK in InAddJoint's copies (BaseEventQueue<InAddJoint>::AddEvent
        // 0x825E40C0 fell 100 -> 54.4 and
        // ArticulatedJointCreateBuffer::FlagJointToBeCreated 0x825C23B0 100 -> 61.9 with them), where ARTIST copies the register inline. MEASURED trade (sdk r54): an explicit,
        // forced-inline operator= makes BrnReplayArray<Quaternion, 254 / 128>::Read (0x82651738 / 0x82651E10, 584 B each) and
        // ProcessUpdateDriveFramesQueue 0x8289FC28 (308 B) exact, but loses those two exact InAddJoint functions: the implicit copy stays the baseline until JointFrames /
        // InAddJoint's own copy shape is settled.
        Quaternion(VectorIntrinsicInParam v) : mV(v) {}                        // :236
        Quaternion(float x, float y, float z, float w)                         // quaternion.h:50
        {
            VectorIntrinsic lValue;
            lValue.v[0] = x;
            lValue.v[1] = y;
            lValue.v[2] = z;
            lValue.v[3] = w;
            mV = lValue;
        }
        // DecFIGS Quaternion(VecFloat, VecFloat, VecFloat, VecFloat): the four-lane create, as Vector4's (two vperm and a
        // vsldoi 8; ARTIST CameraShakeICEController::Update 0x8223F480..0x8223F4B0).
        Quaternion(VecFloat::InParam x, VecFloat::InParam y, VecFloat::InParam z, VecFloat::InParam w)
            : mV(Vector4(x, y, z, w).mV) {}
        explicit Quaternion(const float* xyzw)                                 // quaternion.h:54
        {
            mV.v[0] = xyzw[0];
            mV.v[1] = xyzw[1];
            mV.v[2] = xyzw[2];
            mV.v[3] = xyzw[3];
        }

        Quaternion& operator=(const Quaternion& q) { mV = q.mV; return *this; }   // quaternion.h:61, quaternion_type_inline.h:263
        Quaternion& operator=(VectorIntrinsicInParam v) { mV = v; return *this; } // quaternion.h:64
        operator VectorIntrinsic&() { return mV; }                             // :65
        operator const VectorIntrinsic&() const { return mV; }                 // :66

        void SetVector(VectorIntrinsicInParam v) { mV = v; }                   // :69
        VectorIntrinsic& GetVector() { return mV; }                            // :70
        const VectorIntrinsic& GetVector() const { return mV; }                // :72

        void Set(float x, float y, float z, float w) { *this = Quaternion(x, y, z, w); }   // :76
        void SetZero() { mV = __vspltisw(0); }                                 // :110
        void SetIdentity() { mV = detail::gLVector; }                          // :111, the (0,0,0,1) register

        // Lane references (quaternion.h:137-153); the const forms read through the register as Vector4's do.
        VecFloatRefX GetX() { return VecFloatRefX(mV); }
        // DWARF quaternion.h:%d const accessor; the lane reference reads the register of a const object, as Vector4's const accessors do (vector4_type_inline.h); ARTIST 0x82654ED4 reads the register with lvx128.
        const VecFloatRefX GetX() const { return VecFloatRefX(const_cast<Quaternion*>(this)->mV); }
        VecFloatRefY GetY() { return VecFloatRefY(mV); }
        // DWARF quaternion.h:%d const accessor; the lane reference reads the register of a const object, as Vector4's const accessors do (vector4_type_inline.h); ARTIST 0x82654ED4 reads the register with lvx128.
        const VecFloatRefY GetY() const { return VecFloatRefY(const_cast<Quaternion*>(this)->mV); }
        VecFloatRefZ GetZ() { return VecFloatRefZ(mV); }
        // DWARF quaternion.h:%d const accessor; the lane reference reads the register of a const object, as Vector4's const accessors do (vector4_type_inline.h); ARTIST 0x82654ED4 reads the register with lvx128.
        const VecFloatRefZ GetZ() const { return VecFloatRefZ(const_cast<Quaternion*>(this)->mV); }
        VecFloatRefW GetW() { return VecFloatRefW(mV); }
        // DWARF quaternion.h:%d const accessor; the lane reference reads the register of a const object, as Vector4's const accessors do (vector4_type_inline.h); ARTIST 0x82654ED4 reads the register with lvx128.
        const VecFloatRefW GetW() const { return VecFloatRefW(const_cast<Quaternion*>(this)->mV); }
        VecFloatRefX X() { return GetX(); }
        const VecFloatRefX X() const { return GetX(); }
        VecFloatRefY Y() { return GetY(); }
        const VecFloatRefY Y() const { return GetY(); }
        VecFloatRefZ Z() { return GetZ(); }
        const VecFloatRefZ Z() const { return GetZ(); }
        VecFloatRefW W() { return GetW(); }
        const VecFloatRefW W() const { return GetW(); }

        VecFloatRefIndex GetComponent(int i) { return VecFloatRefIndex(mV, i); }                              // :113
        // DWARF quaternion.h:%d const accessor; the lane reference reads the register of a const object, as Vector4's const accessors do (vector4_type_inline.h); ARTIST 0x82654ED4 reads the register with lvx128.
        const VecFloatRefIndex GetComponent(int i) const { return VecFloatRefIndex(const_cast<Quaternion*>(this)->mV, i); }
        VecFloatRefIndex operator[](int i) { return GetComponent(i); }                                        // :115
        const VecFloatRefIndex operator[](int i) const { return GetComponent(i); }
    };
    // Row-major; the last row of an affine is implicit (0,0,0,1) but still stored.
    struct Matrix44Affine;
    struct CGS_ALIGN(16) Matrix44
    {
        typedef const Matrix44& InParam;
        typedef Matrix44& OutParam;
        typedef Matrix44& InOutParam;
        Vector4 xAxis, yAxis, zAxis, wAxis;
        // DecFIGS matrix44.h:28/31; the nontrivial copy is also required by
        // ARTIST's pointer ABI for Matrix44 values (for example 8227B8A0).
        Matrix44() {}
        // DWARF matrix44_type_inline.h:409 (PS3 lines :413..:416): the rows are assigned in the body.
        Matrix44(const Matrix44& lrMatrix)
        {
            xAxis = lrMatrix.xAxis;
            yAxis = lrMatrix.yAxis;
            zAxis = lrMatrix.zAxis;
            wAxis = lrMatrix.wAxis;
        }
        // DecFIGS matrix44.h:61 and matrix44_type_inline.h:22 declare the
        // original assignment. ARTIST 0x827B0060 copies all four SIMD rows.
        Matrix44& operator=(const Matrix44& lrMatrix)
        {
            xAxis.mV = lrMatrix.xAxis.mV;
            yAxis.mV = lrMatrix.yAxis.mV;
            zAxis.mV = lrMatrix.zAxis.mV;
            wAxis.mV = lrMatrix.wAxis.mV;
            return *this;
        }

        // DWARF matrix44.h: the affine rows with 0, 0, 0 and 1 in their last lanes. Defined below Matrix44Affine.
        explicit Matrix44(const Matrix44Affine& lrMatrix);
        Matrix44(Vector4::InParam x, Vector4::InParam y, Vector4::InParam z, Vector4::InParam w)
            : xAxis(x), yAxis(y), zAxis(z), wAxis(w) {}
        Matrix44(VectorIntrinsicInParam x, VectorIntrinsicInParam y, VectorIntrinsicInParam z, VectorIntrinsicInParam w)
            : xAxis(x), yAxis(y), zAxis(z), wAxis(w) {}
        // DecFIGS matrix44.h:54 (defined matrix44_type_inline.h:462): the sixteen-float constructor, one row of four
        // floats per axis. CgsGui::GetNormalisedToRendererTransform 0x82847580 builds its function-static matrix with it.
        Matrix44(float m0, float m1, float m2, float m3, float m4, float m5, float m6, float m7,
                 float m8, float m9, float m10, float m11, float m12, float m13, float m14, float m15)
            : xAxis(m0, m1, m2, m3), yAxis(m4, m5, m6, m7), zAxis(m8, m9, m10, m11), wAxis(m12, m13, m14, m15) {}
        void SetZero() { xAxis.SetZero(); yAxis.SetZero(); zAxis.SetZero(); wAxis.SetZero(); }
        // rwmath matrix44.h:73-80 / matrix44_type_inline.h:33/:39/:86/:91 (DecFIGS matrix44_type_inline.h:47/:52/:92/:112):
        // a row by index and an element as a runtime lane reference (GlobalIrradianceManager::ComputeIrradianceMatrix
        // 0x827B1160 stores through GetElem: the 0x8327F140 swizzle table + vperm per element; world CR-32b).
        Vector4& GetRow(int i) { return reinterpret_cast<Vector4*>(this)[i]; }
        const Vector4& GetRow(int i) const { return reinterpret_cast<const Vector4*>(this)[i]; }
        // DecFIGS matrix44.h:181 (always_inline in the SDK): lane i of v into the z lane of row i. ARTIST
        // ShadowMap::ComputeTSMMatrix 0x827C0030..0x827C0048, four vrlimi128 with mask 2 and rotations 2, 3, 0, 1.
        __forceinline void SetZColumn(Vector4::InParam v)
        {
            xAxis.mV = __vrlimi(xAxis.mV, v.mV, (0x8 >> (VectorAxisZ)), (((int)(VectorAxisX)) - (VectorAxisZ)) & 3);
            yAxis.mV = __vrlimi(yAxis.mV, v.mV, (0x8 >> (VectorAxisZ)), (((int)(VectorAxisY)) - (VectorAxisZ)) & 3);
            zAxis.mV = __vrlimi(zAxis.mV, v.mV, (0x8 >> (VectorAxisZ)), (((int)(VectorAxisZ)) - (VectorAxisZ)) & 3);
            wAxis.mV = __vrlimi(wAxis.mV, v.mV, (0x8 >> (VectorAxisZ)), (((int)(VectorAxisW)) - (VectorAxisZ)) & 3);
        }
        // DecFIGS matrix44.h SetRow / SetX / SetY / SetZ / SetW: a row by index and by name, as the affine's below. ARTIST
        // Camera::GetViewProjectionMatrixModified stores through the four row addresses, 0x827ECBF4..0x827ECC0C.
        void SetRow(int i, Vector4::InParam v) { GetRow(i) = v; }
        void SetX(Vector4::InParam v) { SetRow(0, v); }
        void SetY(Vector4::InParam v) { SetRow(1, v); }
        void SetZ(Vector4::InParam v) { SetRow(2, v); }
        void SetW(Vector4::InParam v) { SetRow(3, v); }
        // DecFIGS matrix44.h:163 / :166: a column as a vector, two word merges of rows 0 / 2 and 1 / 3, then one of the two. ARTIST
        // expands both in CgsGraphics::Camera::GetViewProjectionMatrixModified, 0x827ECB70..0x827ECBA8 and 0x827ECB90..0x827ECBE4.
        __forceinline Vector4 GetXColumn() const
        {
            return Vector4(__vmrghw(__vmrghw(xAxis.mV, zAxis.mV), __vmrghw(yAxis.mV, wAxis.mV)));
        }
        __forceinline Vector4 GetYColumn() const
        {
            return Vector4(__vmrglw(__vmrghw(xAxis.mV, zAxis.mV), __vmrghw(yAxis.mV, wAxis.mV)));
        }
        VecFloatRefIndex GetElem(int row, int column) { return GetRow(row).GetComponent(column); }
        const VecFloatRefIndex GetElem(int row, int column) const { return GetRow(row).GetComponent(column); }
        // DecFIGS matrix44_type_inline.h:338. ARTIST BrnWorld::GenerateShaderConstantsForQuadricIrradiance 0x827B09E8..0x827B0ADC
        // stores eight elements per colour channel through the swizzle table at 0x8327F140.
        void SetElem(int row, int col, VecFloat::InParam f) { GetRow(row).SetComponent(col, f); }
        // rwmath matrix44_type_inline.h:78 (DecFIGS the same line; always_inline in the SDK): the four
        // rows from the unit axis registers, as ARTIST loads them in Debug3DImmediateRender::
        // SetProjectionMode 0x8281B9F0..0x8281BA6C (lvx from 0x82181500/10/20/30).
        __forceinline void SetIdentity()
        {
            { xAxis.mV = ::rw::math::vpu::detail::gIVector; };
            { yAxis.mV = ::rw::math::vpu::detail::gJVector; };
            { zAxis.mV = ::rw::math::vpu::detail::gKVector; };
            { wAxis.mV = ::rw::math::vpu::detail::gLVector; };
        }
    };
    struct CGS_ALIGN(16) Matrix44Affine
    {
        typedef const Matrix44Affine& InParam;
        typedef Matrix44Affine& OutParam;
        typedef Matrix44Affine& InOutParam;
        Vector3 xAxis, yAxis, zAxis, wAxis;
        // DecFIGS matrix44affine.h:61/63/64. ARTIST 822B33B8 receives
        // this value through r5; the explicit copy preserves all four raw rows.
        // matrix44affine_type_inline.h:383 (DWARF), no body; always_inline as its other members. ARTIST needs it: a matrix built by a plain inline constructor counts as known
        // to other code. BoxRegion::ComputeTransform 0x821F2FD0 writes its result without reading the sine tables and `this` again.
        __forceinline Matrix44Affine() {}
        // DWARF matrix44affine_type_inline.h:388 (PS3 lines :392..:395): the rows are assigned in the body.
        Matrix44Affine(const Matrix44Affine& lrMatrix)
        {
            xAxis = lrMatrix.xAxis;
            yAxis = lrMatrix.yAxis;
            zAxis = lrMatrix.zAxis;
            wAxis = lrMatrix.wAxis;
        }
        // Original SDK matrix44affine_type_inline.h:26 copies all four raw SIMD rows.
        Matrix44Affine& operator=(const Matrix44Affine& lrMatrix)
        {
            xAxis.mV = lrMatrix.xAxis.mV;
            yAxis.mV = lrMatrix.yAxis.mV;
            zAxis.mV = lrMatrix.zAxis.mV;
            wAxis.mV = lrMatrix.wAxis.mV;
            return *this;
        }

        // DWARF matrix44affine.h:31.
        explicit Matrix44Affine(const Matrix44& lrMatrix)
        {
            xAxis.mV = lrMatrix.xAxis.mV;
            yAxis.mV = lrMatrix.yAxis.mV;
            zAxis.mV = lrMatrix.zAxis.mV;
            wAxis.mV = lrMatrix.wAxis.mV;
        }
        Matrix44Affine(Vector3 lxAxis, Vector3 lyAxis, Vector3 lzAxis, Vector3 lwAxis)
            : xAxis(lxAxis), yAxis(lyAxis), zAxis(lzAxis), wAxis(lwAxis) {}
        // DecFIGS matrix44affine_type_inline.h:424 (rwmath 1.02.00 same line): the four raw
        // rows, each stored into its axis's register.
        Matrix44Affine(VectorIntrinsicInParam row0, VectorIntrinsicInParam row1,
                       VectorIntrinsicInParam row2, VectorIntrinsicInParam row3)
        {
            xAxis.mV = row0;
            yAxis.mV = row1;
            zAxis.mV = row2;
            wAxis.mV = row3;
        }
        // DecFIGS matrix44affine.h:43, the twelve-float constructor: DebugRender::Dispatch3D's call list has one of it and
        // four Vector3::Set per transform. ARTIST expands it at 0x8282AA5C..0x8282AB20 (the axis event).
        __forceinline Matrix44Affine(float m0, float m1, float m2, float m3, float m4, float m5,
                                     float m6, float m7, float m8, float m9, float m10, float m11)
        {
            xAxis.Set(m0, m1, m2);
            yAxis.Set(m3, m4, m5);
            zAxis.Set(m6, m7, m8);
            wAxis.Set(m9, m10, m11);
        }
        // DecFIGS matrix44affine.h:67: the four rows (ARTIST BrnTraffic::Vehicle::UpdateMatrix 0x82757B7C..0x82757C24).
        void Set(Vector3::InParam row0, Vector3::InParam row1, Vector3::InParam row2, Vector3::InParam row3)
        {
            SetX(row0);
            SetY(row1);
            SetZ(row2);
            SetW(row3);
        }
        void SetZero() { xAxis.SetZero(); yAxis.SetZero(); zAxis.SetZero(); wAxis.SetZero(); }
        // rwmath matrix44affine_type_inline.h:47 / :72 (DecFIGS matrix44affine.h:64; always_inline in the SDK): the
        // identity is the twelve-float Set, each row a Vector3::Set (ARTIST inlines it, four three-lane fills with
        // their zeroed w words, in ExternallySimulatedBody::Construct 0x8259CF30..).
        __forceinline void Set(float m0, float m1, float m2, float m3, float m4, float m5,
                               float m6, float m7, float m8, float m9, float m10, float m11)
        {
            xAxis.Set(m0, m1, m2);
            yAxis.Set(m3, m4, m5);
            zAxis.Set(m6, m7, m8);
            wAxis.Set(m9, m10, m11);
        }
        void SetIdentity();

        // DWARF matrix44affine.h:94..:98 (SetRow / SetX / SetY / SetZ / SetW) and :109..:120 (GetRow, the
        // by-name GetX / GetY / GetZ / GetW rows); matrix44affine_type_inline.h's bodies are always_inline in the
        // SDK. The rows are the four Vector3 members read by index: the SDK's own GetRow reinterprets the affine
        // as its leading Vector3 rows (the vpu Matrix44 above does the same with its Vector4 rows). World's
        // JumpStateMachine::OnDetermineNextState DWARF call list names SetW.
        Vector3& GetRow(int i) { return reinterpret_cast<Vector3*>(this)[i]; }
        const Vector3& GetRow(int i) const { return reinterpret_cast<const Vector3*>(this)[i]; }
        Vector3& GetX() { return xAxis; }
        Vector3& GetY() { return yAxis; }
        Vector3& GetZ() { return zAxis; }
        Vector3& GetW() { return wAxis; }
        const Vector3& GetX() const { return xAxis; }
        const Vector3& GetY() const { return yAxis; }
        const Vector3& GetZ() const { return zAxis; }
        const Vector3& GetW() const { return wAxis; }
        // DWARF matrix44affine.h:103 / :106 GetElem(int, int) and :109 / :112 operator()(int, int): an element as a
        // runtime lane reference, row then column (the Matrix44 GetElem above). StrStreamBase::operator<<(Matrix44Affine)
        // reads its twelve floats through it: ARTIST 0x821F0FC0 spills the row for each element (the union copy of
        // VecFloatRefIndex::operator float) and loads the lane back.
        // DecFIGS matrix44affine.h:199: the z column of the four rows. ARTIST expands it in
        // CgsGraphics::Camera::GetViewProjectionMatrixModified, 0x827ECB48..0x827ECB7C.
        __forceinline Vector4 GetZColumn() const
        {
            return Vector4(__vmrghw(__vmrglw(xAxis.mV, zAxis.mV), __vmrglw(yAxis.mV, wAxis.mV)));
        }
        VecFloatRefIndex GetElem(int row, int column) { return GetRow(row).GetComponent(column); }
        const VecFloatRefIndex GetElem(int row, int column) const { return GetRow(row).GetComponent(column); }
        VecFloatRefIndex operator()(int row, int column) { return GetElem(row, column); }
        const VecFloatRefIndex operator()(int row, int column) const { return GetElem(row, column); }
        // DWARF matrix44affine.h:143, a column as a vector: Matrix44's word merges. ARTIST expands it in
        // FrustrumCollisionResolver::ResolveVehicleCollision, 0x8220DC6C..0x8220DC84.
        __forceinline Vector4 GetYColumn() const
        {
            return Vector4(__vmrglw(__vmrghw(xAxis.mV, zAxis.mV), __vmrghw(yAxis.mV, wAxis.mV)));
        }
        void SetRow(int i, Vector3::InParam lV) { GetRow(i) = lV; }
        void SetX(Vector3::InParam lV) { SetRow(0, lV); }
        void SetY(Vector3::InParam lV) { SetRow(1, lV); }
        void SetZ(Vector3::InParam lV) { SetRow(2, lV); }
        void SetW(Vector3::InParam lV) { SetRow(3, lV); }

        // DWARF matrix44affine.h: the rows by axis name (RenderTrafficCar's call list has WAxis).
        Vector3& XAxis() { return xAxis; }
        Vector3& YAxis() { return yAxis; }
        Vector3& ZAxis() { return zAxis; }
        Vector3& WAxis() { return wAxis; }
        const Vector3& XAxis() const { return xAxis; }
        const Vector3& YAxis() const { return yAxis; }
        const Vector3& ZAxis() const { return zAxis; }
        const Vector3& WAxis() const { return wAxis; }

        Vector3& Right() { return xAxis; }
        Vector3& Up() { return yAxis; }
        Vector3& At() { return zAxis; }
        Vector3& Pos() { return wAxis; }

        const Vector3& Right() const { return xAxis; }
        const Vector3& Up() const { return yAxis; }
        const Vector3& At() const { return zAxis; }
        const Vector3& Pos() const { return wAxis; }
    };
    // Each row is set through GetRow(i), as DWARF's call lists show (SetIdentity, Vector3::Set, GetRow): ARTIST keeps every later
    // store of Camera::Clear behind the four row stores (0x8223CF3C..0x8223CF64). It is defined
    // behind the class, as the rest of matrix44affine_type_inline.h: a body written before GetRow moves the units' shared constants.
    __forceinline void Matrix44Affine::SetIdentity()
    {
        GetRow(0).Set(1.0f, 0.0f, 0.0f);
        GetRow(1).Set(0.0f, 1.0f, 0.0f);
        GetRow(2).Set(0.0f, 0.0f, 1.0f);
        GetRow(3).Set(0.0f, 0.0f, 0.0f);
    }
    // ARTIST TriangleVolume::CreateGPInstance 0x82BBAA64..0x82BBAA8C: each row with its last lane replaced (vrlimi mask 1).
    inline Matrix44::Matrix44(const Matrix44Affine& lrMatrix)
    {
        const VectorIntrinsic zero = __vspltisw(0);
        const VectorIntrinsic one = __vcfsx(__vspltisw(1), 0);
        xAxis.mV = __vrlimi(lrMatrix.xAxis.mV, zero, 1, 0);
        yAxis.mV = __vrlimi(lrMatrix.yAxis.mV, zero, 1, 0);
        zAxis.mV = __vrlimi(lrMatrix.zAxis.mV, zero, 1, 0);
        wAxis.mV = __vrlimi(lrMatrix.wAxis.mV, one, 1, 0);
    }

}
}
}

// The rwmath operation bodies the SDK keeps in its platform-inline headers. ARTIST's translation units parse all of
// rwmath after rwcore (CgsCore.h includes libcore.h then libmath.h), so every unit that uses a rwmath type carries
// the constants these bodies name; they come last because they use the types above, the trigonometry and the
// constant generators.
#include "SDKs/EATech/include/rw/math/vpu/detail/vector3_operation_platform_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/vector4_operation_platform_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix33_operation_platform_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/quaternion_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/quaternion_operation_platform_inline.h"
