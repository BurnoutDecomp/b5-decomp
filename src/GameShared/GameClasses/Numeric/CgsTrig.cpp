#include "GameShared/GameClasses/Numeric/CgsTrig.h"

// The coefficient tables of CgsTrig.h, the first start-up constants of the numeric unity (ARTIST 0x82CD2E74..0x82CD2F14).

namespace CgsNumeric
{
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_ONEOVERTWOPI(rw::math::vpu::VecFloat(0.159154937f));    // DWARF :29, 0x82001C90
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_TWOPI(rw::math::vpu::VecFloat(6.28318548f));            // :30, 0x82001C94
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_HALF_PI(rw::math::vpu::VecFloat(-1.57079637f));   // :31, 0x82005560
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_ONE(rw::math::vpu::VecFloat(1.0f));                     // :32, 0x82001C98
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_QUARTER(rw::math::vpu::VecFloat(-0.25f));         // :33, 0x8200D56C
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_QUARTER_IN_XZ(-0.25f, 0.0f, -0.25f, 0.0f);         // :34, 0x82C6EBC8
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_FOUR(rw::math::vpu::VecFloat(4.0f));                    // :35, 0x82004EF4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_MINUS_ONE(rw::math::vpu::VecFloat(-1.0f));              // :36, 0x820037C8

    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_TAYLOR(rw::math::vpu::VecFloat(-6.28318548f));   // :39, 0x82004980
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_TAYLOR(rw::math::vpu::VecFloat(41.3417015f));   // :40, 0x820F0FA4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_TAYLOR(rw::math::vpu::VecFloat(-81.6052475f));   // :41, 0x820F0FA8
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_TAYLOR(rw::math::vpu::VecFloat(76.7058563f));   // :42, 0x820F0FAC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_TAYLOR(rw::math::vpu::VecFloat(-42.0586929f));   // :43, 0x820F0FB0
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_TAYLOR(rw::math::vpu::VecFloat(15.0946426f));   // :44, 0x820F0FB4

    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_B(rw::math::vpu::VecFloat(-1.57079637f));   // :47, 0x82005560
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_B(rw::math::vpu::VecFloat(0.193741232f));   // :48, 0x820F0FB8
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_B(rw::math::vpu::VecFloat(-0.0796926245f));   // :49, 0x820F0FBC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_B(rw::math::vpu::VecFloat(0.00468175393f));   // :50, 0x820F0FC0
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_B(rw::math::vpu::VecFloat(-0.000160441181f));   // :51, 0x820F0FC4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_B(rw::math::vpu::VecFloat(3.59884325e-06f));   // :52, 0x820F0FC8

    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_CEDRICK(rw::math::vpu::VecFloat(-0.999999583f));   // :55, 0x820F0FCC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_CEDRICK(rw::math::vpu::VecFloat(0.16666545f));   // :56, 0x820F0FD0
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_CEDRICK(rw::math::vpu::VecFloat(-0.00833235402f));   // :57, 0x820F0FD4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_CEDRICK(rw::math::vpu::VecFloat(0.000198073423f));   // :58, 0x820F0FD8
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_CEDRICK(rw::math::vpu::VecFloat(-2.69825864e-06f));   // :59, 0x820F0FDC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_CEDRICK(rw::math::vpu::VecFloat(2.03032275e-08f));   // :60, 0x820F0FE0

    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1_TOBY(rw::math::vpu::VecFloat(-6.28319931f));   // :63, 0x820F0FE4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3_TOBY(rw::math::vpu::VecFloat(41.3421783f));   // :64, 0x820F0FE8
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5_TOBY(rw::math::vpu::VecFloat(-81.6063232f));   // :65, 0x820F0FEC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7_TOBY(rw::math::vpu::VecFloat(76.7513809f));   // :66, 0x820F0FF0
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9_TOBY(rw::math::vpu::VecFloat(-41.8409958f));   // :67, 0x820F0FF4
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11_TOBY(rw::math::vpu::VecFloat(-16.3369904f));   // :68, 0x820F0FF8

    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF1(rw::math::vpu::VecFloat(-6.28318262f));   // :70, 0x820F0FFC
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF3(rw::math::vpu::VecFloat(41.3414001f));   // :71, 0x820F1000
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF5(rw::math::vpu::VecFloat(-81.5956573f));   // :72, 0x820F1004
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF7(rw::math::vpu::VecFloat(76.5746994f));   // :73, 0x820F1008
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF9(rw::math::vpu::VecFloat(-41.1815224f));   // :74, 0x820F100C
    const rw::math::vpu::Vector4 K_TRIG_VECTOR4_COS4_COEFF11(rw::math::vpu::VecFloat(12.2333002f));   // :75, 0x820F1010

    const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF1(rw::math::vpu::VecFloat(-6.27804279f));   // :87, 0x820F1014
    const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF3(rw::math::vpu::VecFloat(40.8973694f));   // :88, 0x820F1018
    const rw::math::vpu::Vector4 K_TRIGFAST_VECTOR4_COS4_COEFF5(rw::math::vpu::VecFloat(-71.1789703f));   // :89, 0x820F101C
}
