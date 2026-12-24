#include "GameShared/Jobs/TintBlend/TintBlend.h"
#include "SDKs/RenderEngineClub/MAIN/components/src/postfx/src/rwgpfxtint.h"
#include <vectorintrinsics.h>
#include <cstddef>

namespace rw { namespace graphics { namespace postfx {
namespace {

// Vector constants, one object each: the console addresses them from the last one a function uses (SetColour from
// 0x82143260, VMXBlend3 from 0x82143220), never from the start of the run.
// PROVISIONAL NAMES: no DWARF/PS3/SDK name found; ARTIST 0x821431A0..0x8214326F.
CGS_ALIGN(16) const u8 KAU8_ZERO[16] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };   // 0x821431A0
CGS_ALIGN(16) const u8 KAU8_ONES[16] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };   // 0x821431B0
CGS_ALIGN(16) const u8 KAU8_GATHER_0[16] = { 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x13 };   // 0x821431C0
CGS_ALIGN(16) const u8 KAU8_GATHER_1[16] = { 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x15, 0x00, 0x00, 0x00, 0x16, 0x00, 0x00, 0x00, 0x17 };   // 0x821431D0
CGS_ALIGN(16) const u8 KAU8_GATHER_2[16] = { 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x1A, 0x00, 0x00, 0x00, 0x1B };   // 0x821431E0
CGS_ALIGN(16) const u8 KAU8_GATHER_3[16] = { 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x1D, 0x00, 0x00, 0x00, 0x1E, 0x00, 0x00, 0x00, 0x1F };   // 0x821431F0
CGS_ALIGN(16) const u8 KAU8_PACK_0[16] = { 0x00, 0x13, 0x17, 0x1B, 0x04, 0x1F, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F };   // 0x82143200
CGS_ALIGN(16) const u8 KAU8_PACK_1[16] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x13, 0x17, 0x08, 0x1B, 0x1F, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F };   // 0x82143210
CGS_ALIGN(16) const u8 KAU8_PACK_2[16] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x13, 0x0C, 0x17, 0x1B, 0x1F };   // 0x82143220
CGS_ALIGN(16) const u8 KAU8_EXPAND_0[16] = { 0x00, 0x10, 0x11, 0x12, 0x07, 0x13, 0x14, 0x15, 0x0A, 0x16, 0x17, 0x18, 0x0F, 0x19, 0x1A, 0x1B };   // 0x82143230
CGS_ALIGN(16) const u8 KAU8_EXPAND_1[16] = { 0x00, 0x0C, 0x0D, 0x0E, 0x07, 0x0F, 0x10, 0x11, 0x0A, 0x12, 0x13, 0x14, 0x0F, 0x15, 0x16, 0x17 };   // 0x82143240
CGS_ALIGN(16) const u8 KAU8_EXPAND_2[16] = { 0x00, 0x08, 0x09, 0x0A, 0x07, 0x0B, 0x0C, 0x0D, 0x0A, 0x0E, 0x0F, 0x10, 0x0F, 0x11, 0x12, 0x13 };   // 0x82143250
CGS_ALIGN(16) const u8 KAU8_EXPAND_3[16] = { 0x00, 0x14, 0x15, 0x16, 0x07, 0x17, 0x18, 0x19, 0x0A, 0x1A, 0x1B, 0x1C, 0x0F, 0x1D, 0x1E, 0x1F };   // 0x82143260

} // anonymous namespace

// ARTIST 82AD2CF0, genuine destination/source-pointer and VMX weight arguments.
void VMXBlend(u8* lpDestination, const u8* lpSource0, const u8* lpSource1, __vector4 lvWeight0, __vector4 lvWeight1)
{
    const __vector4 lvSource00 = __lvx(lpSource0, 0);
    const __vector4 lvSource10 = __lvx(lpSource1, 0);
    const __vector4 lvSource01 = __lvx(lpSource0, 16);
    const __vector4 lvSource11 = __lvx(lpSource1, 16);
    const __vector4 lvSource02 = __lvx(lpSource0, 32);
    const __vector4 lvSource12 = __lvx(lpSource1, 32);
    const __vector4 lvZero = __lvx(KAU8_ZERO, 0);
    const __vector4 lvOnes = __lvx(KAU8_ONES, 0);
    const __vector4 lvGather0 = __lvx(KAU8_GATHER_0, 0);
    const __vector4 lvGather1 = __lvx(KAU8_GATHER_1, 0);
    const __vector4 lvGather2 = __lvx(KAU8_GATHER_2, 0);
    const __vector4 lvGather3 = __lvx(KAU8_GATHER_3, 0);
    const __vector4 lvPack0 = __lvx(KAU8_PACK_0, 0);
    const __vector4 lvPack1 = __lvx(KAU8_PACK_1, 0);
    const __vector4 lvPack2 = __lvx(KAU8_PACK_2, 0);
    __vector4 lvSum3 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather3), 8), lvWeight0);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather3), 8), lvWeight1, lvSum3);
    __vector4 lvSum4 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather0), 8), lvWeight0);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather0), 8), lvWeight1, lvSum4);
    __vector4 lvSum5 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather1), 8), lvWeight0);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather1), 8), lvWeight1, lvSum5);
    __vector4 lvSum6 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather2), 8), lvWeight0);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather2), 8), lvWeight1, lvSum6);
    __vector4 lvSum7 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather3), 8), lvWeight0);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather3), 8), lvWeight1, lvSum7);
    __vector4 lvSum8 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather0), 8), lvWeight0);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather0), 8), lvWeight1, lvSum8);
    __vector4 lvSum9 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather1), 8), lvWeight0);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather1), 8), lvWeight1, lvSum9);
    __vector4 lvSum10 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather2), 8), lvWeight0);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather2), 8), lvWeight1, lvSum10);
    __vector4 lvSum11 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather3), 8), lvWeight0);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather3), 8), lvWeight1, lvSum11);
    __vector4 lvSum0 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather0), 8), lvWeight0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather0), 8), lvWeight1, lvSum0);
    __vector4 lvSum1 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather1), 8), lvWeight0);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather1), 8), lvWeight1, lvSum1);
    __vector4 lvSum2 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather2), 8), lvWeight0);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather2), 8), lvWeight1, lvSum2);
    lvSum3 = __vctuxs(lvSum3, 8);
    lvSum4 = __vctuxs(lvSum4, 8);
    lvSum5 = __vctuxs(lvSum5, 8);
    lvSum6 = __vctuxs(lvSum6, 8);
    lvSum7 = __vctuxs(lvSum7, 8);
    lvSum8 = __vctuxs(lvSum8, 8);
    lvSum9 = __vctuxs(lvSum9, 8);
    lvSum10 = __vctuxs(lvSum10, 8);
    lvSum11 = __vctuxs(lvSum11, 8);
    lvSum0 = __vctuxs(lvSum0, 8);
    lvSum1 = __vctuxs(lvSum1, 8);
    lvSum2 = __vctuxs(lvSum2, 8);
    __vector4 lvOutput1 = __vperm(lvOnes, lvSum3, lvPack0);
    lvOutput1 = __vperm(lvOutput1, lvSum4, lvPack1);
    lvOutput1 = __vperm(lvOutput1, lvSum5, lvPack2);
    __vector4 lvOutput2 = __vperm(lvOnes, lvSum6, lvPack0);
    lvOutput2 = __vperm(lvOutput2, lvSum7, lvPack1);
    lvOutput2 = __vperm(lvOutput2, lvSum8, lvPack2);
    __vector4 lvOutput3 = __vperm(lvOnes, lvSum9, lvPack0);
    lvOutput3 = __vperm(lvOutput3, lvSum10, lvPack1);
    lvOutput3 = __vperm(lvOutput3, lvSum11, lvPack2);
    __vector4 lvOutput0 = __vperm(lvOnes, lvSum0, lvPack0);
    lvOutput0 = __vperm(lvOutput0, lvSum1, lvPack1);
    lvOutput0 = __vperm(lvOutput0, lvSum2, lvPack2);
    __stvx(lvOutput1, lpDestination, 16);
    __stvx(lvOutput2, lpDestination, 32);
    __stvx(lvOutput3, lpDestination, 48);
    __stvx(lvOutput0, lpDestination, 0);
}

// ARTIST 82AD2F38, genuine destination/source-pointer and VMX weight arguments.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82AD2F38 (IDA sub_82AD2F38). The
// 3-source sibling of the ARTIST-named VMXBlend (0x82AD2CF0); its only caller is
// Blend3Cubes. The PS3 build runs this job on the SPU; its embedded job ELF has no symbols.
void VMXBlend3(u8* lpDestination, const u8* lpSource0, const u8* lpSource1, const u8* lpSource2, __vector4 lvWeight0, __vector4 lvWeight1, __vector4 lvWeight2)
{
    const __vector4 lvSource00 = __lvx(lpSource0, 0);
    const __vector4 lvSource10 = __lvx(lpSource1, 0);
    const __vector4 lvSource20 = __lvx(lpSource2, 0);
    const __vector4 lvSource01 = __lvx(lpSource0, 16);
    const __vector4 lvSource11 = __lvx(lpSource1, 16);
    const __vector4 lvSource21 = __lvx(lpSource2, 16);
    const __vector4 lvSource02 = __lvx(lpSource0, 32);
    const __vector4 lvSource12 = __lvx(lpSource1, 32);
    const __vector4 lvSource22 = __lvx(lpSource2, 32);
    const __vector4 lvZero = __lvx(KAU8_ZERO, 0);
    const __vector4 lvOnes = __lvx(KAU8_ONES, 0);
    const __vector4 lvGather0 = __lvx(KAU8_GATHER_0, 0);
    const __vector4 lvGather1 = __lvx(KAU8_GATHER_1, 0);
    const __vector4 lvGather2 = __lvx(KAU8_GATHER_2, 0);
    const __vector4 lvGather3 = __lvx(KAU8_GATHER_3, 0);
    const __vector4 lvPack0 = __lvx(KAU8_PACK_0, 0);
    const __vector4 lvPack1 = __lvx(KAU8_PACK_1, 0);
    const __vector4 lvPack2 = __lvx(KAU8_PACK_2, 0);
    __vector4 lvSum3 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather3), 8), lvWeight0);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather3), 8), lvWeight1, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather3), 8), lvWeight2, lvSum3);
    __vector4 lvSum4 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather0), 8), lvWeight0);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather0), 8), lvWeight1, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather0), 8), lvWeight2, lvSum4);
    __vector4 lvSum5 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather1), 8), lvWeight0);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather1), 8), lvWeight1, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather1), 8), lvWeight2, lvSum5);
    __vector4 lvSum6 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather2), 8), lvWeight0);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather2), 8), lvWeight1, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather2), 8), lvWeight2, lvSum6);
    __vector4 lvSum7 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather3), 8), lvWeight0);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather3), 8), lvWeight1, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather3), 8), lvWeight2, lvSum7);
    __vector4 lvSum8 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather0), 8), lvWeight0);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather0), 8), lvWeight1, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather0), 8), lvWeight2, lvSum8);
    __vector4 lvSum9 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather1), 8), lvWeight0);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather1), 8), lvWeight1, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather1), 8), lvWeight2, lvSum9);
    __vector4 lvSum10 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather2), 8), lvWeight0);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather2), 8), lvWeight1, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather2), 8), lvWeight2, lvSum10);
    __vector4 lvSum11 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather3), 8), lvWeight0);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather3), 8), lvWeight1, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather3), 8), lvWeight2, lvSum11);
    __vector4 lvSum0 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather0), 8), lvWeight0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather0), 8), lvWeight1, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather0), 8), lvWeight2, lvSum0);
    __vector4 lvSum1 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather1), 8), lvWeight0);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather1), 8), lvWeight1, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather1), 8), lvWeight2, lvSum1);
    __vector4 lvSum2 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather2), 8), lvWeight0);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather2), 8), lvWeight1, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather2), 8), lvWeight2, lvSum2);
    lvSum3 = __vctuxs(lvSum3, 8);
    lvSum4 = __vctuxs(lvSum4, 8);
    lvSum5 = __vctuxs(lvSum5, 8);
    lvSum6 = __vctuxs(lvSum6, 8);
    lvSum7 = __vctuxs(lvSum7, 8);
    lvSum8 = __vctuxs(lvSum8, 8);
    lvSum9 = __vctuxs(lvSum9, 8);
    lvSum10 = __vctuxs(lvSum10, 8);
    lvSum11 = __vctuxs(lvSum11, 8);
    lvSum0 = __vctuxs(lvSum0, 8);
    lvSum1 = __vctuxs(lvSum1, 8);
    lvSum2 = __vctuxs(lvSum2, 8);
    __vector4 lvOutput1 = __vperm(lvOnes, lvSum3, lvPack0);
    lvOutput1 = __vperm(lvOutput1, lvSum4, lvPack1);
    lvOutput1 = __vperm(lvOutput1, lvSum5, lvPack2);
    __vector4 lvOutput2 = __vperm(lvOnes, lvSum6, lvPack0);
    lvOutput2 = __vperm(lvOutput2, lvSum7, lvPack1);
    lvOutput2 = __vperm(lvOutput2, lvSum8, lvPack2);
    __vector4 lvOutput3 = __vperm(lvOnes, lvSum9, lvPack0);
    lvOutput3 = __vperm(lvOutput3, lvSum10, lvPack1);
    lvOutput3 = __vperm(lvOutput3, lvSum11, lvPack2);
    __vector4 lvOutput0 = __vperm(lvOnes, lvSum0, lvPack0);
    lvOutput0 = __vperm(lvOutput0, lvSum1, lvPack1);
    lvOutput0 = __vperm(lvOutput0, lvSum2, lvPack2);
    __stvx(lvOutput1, lpDestination, 16);
    __stvx(lvOutput2, lpDestination, 32);
    __stvx(lvOutput3, lpDestination, 48);
    __stvx(lvOutput0, lpDestination, 0);
}

// ARTIST 82AD3250, genuine destination/source-pointer and VMX weight arguments.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82AD3250 (IDA sub_82AD3250). The
// 4-source sibling of the ARTIST-named VMXBlend (0x82AD2CF0); its only caller is
// Blend4Cubes. The PS3 build runs this job on the SPU; its embedded job ELF has no symbols.
void VMXBlend4(u8* lpDestination, const u8* lpSource0, const u8* lpSource1, const u8* lpSource2, const u8* lpSource3, __vector4 lvWeight0, __vector4 lvWeight1, __vector4 lvWeight2, __vector4 lvWeight3)
{
    const __vector4 lvSource00 = __lvx(lpSource0, 0);
    const __vector4 lvSource10 = __lvx(lpSource1, 0);
    const __vector4 lvSource20 = __lvx(lpSource2, 0);
    const __vector4 lvSource30 = __lvx(lpSource3, 0);
    const __vector4 lvSource01 = __lvx(lpSource0, 16);
    const __vector4 lvSource11 = __lvx(lpSource1, 16);
    const __vector4 lvSource21 = __lvx(lpSource2, 16);
    const __vector4 lvSource31 = __lvx(lpSource3, 16);
    const __vector4 lvSource02 = __lvx(lpSource0, 32);
    const __vector4 lvSource12 = __lvx(lpSource1, 32);
    const __vector4 lvSource22 = __lvx(lpSource2, 32);
    const __vector4 lvSource32 = __lvx(lpSource3, 32);
    const __vector4 lvZero = __lvx(KAU8_ZERO, 0);
    const __vector4 lvOnes = __lvx(KAU8_ONES, 0);
    const __vector4 lvGather0 = __lvx(KAU8_GATHER_0, 0);
    const __vector4 lvGather1 = __lvx(KAU8_GATHER_1, 0);
    const __vector4 lvGather2 = __lvx(KAU8_GATHER_2, 0);
    const __vector4 lvGather3 = __lvx(KAU8_GATHER_3, 0);
    const __vector4 lvPack0 = __lvx(KAU8_PACK_0, 0);
    const __vector4 lvPack1 = __lvx(KAU8_PACK_1, 0);
    const __vector4 lvPack2 = __lvx(KAU8_PACK_2, 0);
    __vector4 lvSum3 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather3), 8), lvWeight0);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather3), 8), lvWeight1, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather3), 8), lvWeight2, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather3), 8), lvWeight3, lvSum3);
    __vector4 lvSum4 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather0), 8), lvWeight0);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather0), 8), lvWeight1, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather0), 8), lvWeight2, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather0), 8), lvWeight3, lvSum4);
    __vector4 lvSum5 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather1), 8), lvWeight0);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather1), 8), lvWeight1, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather1), 8), lvWeight2, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather1), 8), lvWeight3, lvSum5);
    __vector4 lvSum6 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather2), 8), lvWeight0);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather2), 8), lvWeight1, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather2), 8), lvWeight2, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather2), 8), lvWeight3, lvSum6);
    __vector4 lvSum7 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather3), 8), lvWeight0);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather3), 8), lvWeight1, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather3), 8), lvWeight2, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather3), 8), lvWeight3, lvSum7);
    __vector4 lvSum8 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather0), 8), lvWeight0);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather0), 8), lvWeight1, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather0), 8), lvWeight2, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather0), 8), lvWeight3, lvSum8);
    __vector4 lvSum9 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather1), 8), lvWeight0);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather1), 8), lvWeight1, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather1), 8), lvWeight2, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather1), 8), lvWeight3, lvSum9);
    __vector4 lvSum10 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather2), 8), lvWeight0);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather2), 8), lvWeight1, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather2), 8), lvWeight2, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather2), 8), lvWeight3, lvSum10);
    __vector4 lvSum11 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather3), 8), lvWeight0);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather3), 8), lvWeight1, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather3), 8), lvWeight2, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather3), 8), lvWeight3, lvSum11);
    __vector4 lvSum0 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather0), 8), lvWeight0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather0), 8), lvWeight1, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather0), 8), lvWeight2, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather0), 8), lvWeight3, lvSum0);
    __vector4 lvSum1 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather1), 8), lvWeight0);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather1), 8), lvWeight1, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather1), 8), lvWeight2, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather1), 8), lvWeight3, lvSum1);
    __vector4 lvSum2 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather2), 8), lvWeight0);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather2), 8), lvWeight1, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather2), 8), lvWeight2, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather2), 8), lvWeight3, lvSum2);
    lvSum3 = __vctuxs(lvSum3, 8);
    lvSum4 = __vctuxs(lvSum4, 8);
    lvSum5 = __vctuxs(lvSum5, 8);
    lvSum6 = __vctuxs(lvSum6, 8);
    lvSum7 = __vctuxs(lvSum7, 8);
    lvSum8 = __vctuxs(lvSum8, 8);
    lvSum9 = __vctuxs(lvSum9, 8);
    lvSum10 = __vctuxs(lvSum10, 8);
    lvSum11 = __vctuxs(lvSum11, 8);
    lvSum0 = __vctuxs(lvSum0, 8);
    lvSum1 = __vctuxs(lvSum1, 8);
    lvSum2 = __vctuxs(lvSum2, 8);
    __vector4 lvOutput1 = __vperm(lvOnes, lvSum3, lvPack0);
    lvOutput1 = __vperm(lvOutput1, lvSum4, lvPack1);
    lvOutput1 = __vperm(lvOutput1, lvSum5, lvPack2);
    __vector4 lvOutput2 = __vperm(lvOnes, lvSum6, lvPack0);
    lvOutput2 = __vperm(lvOutput2, lvSum7, lvPack1);
    lvOutput2 = __vperm(lvOutput2, lvSum8, lvPack2);
    __vector4 lvOutput3 = __vperm(lvOnes, lvSum9, lvPack0);
    lvOutput3 = __vperm(lvOutput3, lvSum10, lvPack1);
    lvOutput3 = __vperm(lvOutput3, lvSum11, lvPack2);
    __vector4 lvOutput0 = __vperm(lvOnes, lvSum0, lvPack0);
    lvOutput0 = __vperm(lvOutput0, lvSum1, lvPack1);
    lvOutput0 = __vperm(lvOutput0, lvSum2, lvPack2);
    __stvx(lvOutput1, lpDestination, 16);
    __stvx(lvOutput2, lpDestination, 32);
    __stvx(lvOutput3, lpDestination, 48);
    __stvx(lvOutput0, lpDestination, 0);
}

// ARTIST 82AD3668, genuine destination/source-pointer and VMX weight arguments.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82AD3668 (IDA sub_82AD3668). The
// 5-source sibling of the ARTIST-named VMXBlend (0x82AD2CF0); its only caller is
// Blend5Cubes. The PS3 build runs this job on the SPU; its embedded job ELF has no symbols.
void VMXBlend5(u8* lpDestination, const u8* lpSource0, const u8* lpSource1, const u8* lpSource2, const u8* lpSource3, const u8* lpSource4, __vector4 lvWeight0, __vector4 lvWeight1, __vector4 lvWeight2, __vector4 lvWeight3, __vector4 lvWeight4)
{
    const __vector4 lvSource00 = __lvx(lpSource0, 0);
    const __vector4 lvSource10 = __lvx(lpSource1, 0);
    const __vector4 lvSource20 = __lvx(lpSource2, 0);
    const __vector4 lvSource30 = __lvx(lpSource3, 0);
    const __vector4 lvSource40 = __lvx(lpSource4, 0);
    const __vector4 lvSource01 = __lvx(lpSource0, 16);
    const __vector4 lvSource11 = __lvx(lpSource1, 16);
    const __vector4 lvSource21 = __lvx(lpSource2, 16);
    const __vector4 lvSource31 = __lvx(lpSource3, 16);
    const __vector4 lvSource41 = __lvx(lpSource4, 16);
    const __vector4 lvSource02 = __lvx(lpSource0, 32);
    const __vector4 lvSource12 = __lvx(lpSource1, 32);
    const __vector4 lvSource22 = __lvx(lpSource2, 32);
    const __vector4 lvSource32 = __lvx(lpSource3, 32);
    const __vector4 lvSource42 = __lvx(lpSource4, 32);
    const __vector4 lvZero = __lvx(KAU8_ZERO, 0);
    const __vector4 lvOnes = __lvx(KAU8_ONES, 0);
    const __vector4 lvGather0 = __lvx(KAU8_GATHER_0, 0);
    const __vector4 lvGather1 = __lvx(KAU8_GATHER_1, 0);
    const __vector4 lvGather2 = __lvx(KAU8_GATHER_2, 0);
    const __vector4 lvGather3 = __lvx(KAU8_GATHER_3, 0);
    const __vector4 lvPack0 = __lvx(KAU8_PACK_0, 0);
    const __vector4 lvPack1 = __lvx(KAU8_PACK_1, 0);
    const __vector4 lvPack2 = __lvx(KAU8_PACK_2, 0);
    __vector4 lvSum3 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather3), 8), lvWeight0);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather3), 8), lvWeight1, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather3), 8), lvWeight2, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather3), 8), lvWeight3, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather3), 8), lvWeight4, lvSum3);
    __vector4 lvSum4 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather0), 8), lvWeight0);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather0), 8), lvWeight1, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather0), 8), lvWeight2, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather0), 8), lvWeight3, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather0), 8), lvWeight4, lvSum4);
    __vector4 lvSum5 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather1), 8), lvWeight0);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather1), 8), lvWeight1, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather1), 8), lvWeight2, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather1), 8), lvWeight3, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather1), 8), lvWeight4, lvSum5);
    __vector4 lvSum6 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather2), 8), lvWeight0);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather2), 8), lvWeight1, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather2), 8), lvWeight2, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather2), 8), lvWeight3, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather2), 8), lvWeight4, lvSum6);
    __vector4 lvSum7 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather3), 8), lvWeight0);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather3), 8), lvWeight1, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather3), 8), lvWeight2, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather3), 8), lvWeight3, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather3), 8), lvWeight4, lvSum7);
    __vector4 lvSum8 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather0), 8), lvWeight0);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather0), 8), lvWeight1, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather0), 8), lvWeight2, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather0), 8), lvWeight3, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather0), 8), lvWeight4, lvSum8);
    __vector4 lvSum9 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather1), 8), lvWeight0);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather1), 8), lvWeight1, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather1), 8), lvWeight2, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather1), 8), lvWeight3, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather1), 8), lvWeight4, lvSum9);
    __vector4 lvSum10 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather2), 8), lvWeight0);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather2), 8), lvWeight1, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather2), 8), lvWeight2, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather2), 8), lvWeight3, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather2), 8), lvWeight4, lvSum10);
    __vector4 lvSum11 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather3), 8), lvWeight0);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather3), 8), lvWeight1, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather3), 8), lvWeight2, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather3), 8), lvWeight3, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather3), 8), lvWeight4, lvSum11);
    __vector4 lvSum0 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather0), 8), lvWeight0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather0), 8), lvWeight1, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather0), 8), lvWeight2, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather0), 8), lvWeight3, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather0), 8), lvWeight4, lvSum0);
    __vector4 lvSum1 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather1), 8), lvWeight0);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather1), 8), lvWeight1, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather1), 8), lvWeight2, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather1), 8), lvWeight3, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather1), 8), lvWeight4, lvSum1);
    __vector4 lvSum2 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather2), 8), lvWeight0);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather2), 8), lvWeight1, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather2), 8), lvWeight2, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather2), 8), lvWeight3, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather2), 8), lvWeight4, lvSum2);
    lvSum3 = __vctuxs(lvSum3, 8);
    lvSum4 = __vctuxs(lvSum4, 8);
    lvSum5 = __vctuxs(lvSum5, 8);
    lvSum6 = __vctuxs(lvSum6, 8);
    lvSum7 = __vctuxs(lvSum7, 8);
    lvSum8 = __vctuxs(lvSum8, 8);
    lvSum9 = __vctuxs(lvSum9, 8);
    lvSum10 = __vctuxs(lvSum10, 8);
    lvSum11 = __vctuxs(lvSum11, 8);
    lvSum0 = __vctuxs(lvSum0, 8);
    lvSum1 = __vctuxs(lvSum1, 8);
    lvSum2 = __vctuxs(lvSum2, 8);
    __vector4 lvOutput1 = __vperm(lvOnes, lvSum3, lvPack0);
    lvOutput1 = __vperm(lvOutput1, lvSum4, lvPack1);
    lvOutput1 = __vperm(lvOutput1, lvSum5, lvPack2);
    __vector4 lvOutput2 = __vperm(lvOnes, lvSum6, lvPack0);
    lvOutput2 = __vperm(lvOutput2, lvSum7, lvPack1);
    lvOutput2 = __vperm(lvOutput2, lvSum8, lvPack2);
    __vector4 lvOutput3 = __vperm(lvOnes, lvSum9, lvPack0);
    lvOutput3 = __vperm(lvOutput3, lvSum10, lvPack1);
    lvOutput3 = __vperm(lvOutput3, lvSum11, lvPack2);
    __vector4 lvOutput0 = __vperm(lvOnes, lvSum0, lvPack0);
    lvOutput0 = __vperm(lvOutput0, lvSum1, lvPack1);
    lvOutput0 = __vperm(lvOutput0, lvSum2, lvPack2);
    __stvx(lvOutput1, lpDestination, 16);
    __stvx(lvOutput2, lpDestination, 32);
    __stvx(lvOutput3, lpDestination, 48);
    __stvx(lvOutput0, lpDestination, 0);
}

// ARTIST 82AD3AF8, genuine destination/source-pointer and VMX weight arguments.
// PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x82AD3AF8 (IDA sub_82AD3AF8). The
// 6-source sibling of the ARTIST-named VMXBlend (0x82AD2CF0); its only caller is
// Blend6Cubes. The PS3 build runs this job on the SPU; its embedded job ELF has no symbols.
void VMXBlend6(u8* lpDestination, const u8* lpSource0, const u8* lpSource1, const u8* lpSource2, const u8* lpSource3, const u8* lpSource4, const u8* lpSource5, __vector4 lvWeight0, __vector4 lvWeight1, __vector4 lvWeight2, __vector4 lvWeight3, __vector4 lvWeight4, __vector4 lvWeight5)
{
    const __vector4 lvSource00 = __lvx(lpSource0, 0);
    const __vector4 lvSource10 = __lvx(lpSource1, 0);
    const __vector4 lvSource20 = __lvx(lpSource2, 0);
    const __vector4 lvSource30 = __lvx(lpSource3, 0);
    const __vector4 lvSource40 = __lvx(lpSource4, 0);
    const __vector4 lvSource50 = __lvx(lpSource5, 0);
    const __vector4 lvSource01 = __lvx(lpSource0, 16);
    const __vector4 lvSource11 = __lvx(lpSource1, 16);
    const __vector4 lvSource21 = __lvx(lpSource2, 16);
    const __vector4 lvSource31 = __lvx(lpSource3, 16);
    const __vector4 lvSource41 = __lvx(lpSource4, 16);
    const __vector4 lvSource51 = __lvx(lpSource5, 16);
    const __vector4 lvSource02 = __lvx(lpSource0, 32);
    const __vector4 lvSource12 = __lvx(lpSource1, 32);
    const __vector4 lvSource22 = __lvx(lpSource2, 32);
    const __vector4 lvSource32 = __lvx(lpSource3, 32);
    const __vector4 lvSource42 = __lvx(lpSource4, 32);
    const __vector4 lvSource52 = __lvx(lpSource5, 32);
    const __vector4 lvZero = __lvx(KAU8_ZERO, 0);
    const __vector4 lvOnes = __lvx(KAU8_ONES, 0);
    const __vector4 lvGather0 = __lvx(KAU8_GATHER_0, 0);
    const __vector4 lvGather1 = __lvx(KAU8_GATHER_1, 0);
    const __vector4 lvGather2 = __lvx(KAU8_GATHER_2, 0);
    const __vector4 lvGather3 = __lvx(KAU8_GATHER_3, 0);
    const __vector4 lvPack0 = __lvx(KAU8_PACK_0, 0);
    const __vector4 lvPack1 = __lvx(KAU8_PACK_1, 0);
    const __vector4 lvPack2 = __lvx(KAU8_PACK_2, 0);
    __vector4 lvSum3 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather3), 8), lvWeight0);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather3), 8), lvWeight1, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather3), 8), lvWeight2, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather3), 8), lvWeight3, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather3), 8), lvWeight4, lvSum3);
    lvSum3 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource50, lvGather3), 8), lvWeight5, lvSum3);
    __vector4 lvSum4 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather0), 8), lvWeight0);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather0), 8), lvWeight1, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather0), 8), lvWeight2, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather0), 8), lvWeight3, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather0), 8), lvWeight4, lvSum4);
    lvSum4 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource51, lvGather0), 8), lvWeight5, lvSum4);
    __vector4 lvSum5 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather1), 8), lvWeight0);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather1), 8), lvWeight1, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather1), 8), lvWeight2, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather1), 8), lvWeight3, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather1), 8), lvWeight4, lvSum5);
    lvSum5 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource51, lvGather1), 8), lvWeight5, lvSum5);
    __vector4 lvSum6 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather2), 8), lvWeight0);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather2), 8), lvWeight1, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather2), 8), lvWeight2, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather2), 8), lvWeight3, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather2), 8), lvWeight4, lvSum6);
    lvSum6 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource51, lvGather2), 8), lvWeight5, lvSum6);
    __vector4 lvSum7 = __vmulfp(__vcfux(__vperm(lvZero, lvSource01, lvGather3), 8), lvWeight0);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource11, lvGather3), 8), lvWeight1, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource21, lvGather3), 8), lvWeight2, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource31, lvGather3), 8), lvWeight3, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource41, lvGather3), 8), lvWeight4, lvSum7);
    lvSum7 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource51, lvGather3), 8), lvWeight5, lvSum7);
    __vector4 lvSum8 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather0), 8), lvWeight0);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather0), 8), lvWeight1, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather0), 8), lvWeight2, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather0), 8), lvWeight3, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather0), 8), lvWeight4, lvSum8);
    lvSum8 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource52, lvGather0), 8), lvWeight5, lvSum8);
    __vector4 lvSum9 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather1), 8), lvWeight0);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather1), 8), lvWeight1, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather1), 8), lvWeight2, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather1), 8), lvWeight3, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather1), 8), lvWeight4, lvSum9);
    lvSum9 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource52, lvGather1), 8), lvWeight5, lvSum9);
    __vector4 lvSum10 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather2), 8), lvWeight0);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather2), 8), lvWeight1, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather2), 8), lvWeight2, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather2), 8), lvWeight3, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather2), 8), lvWeight4, lvSum10);
    lvSum10 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource52, lvGather2), 8), lvWeight5, lvSum10);
    __vector4 lvSum11 = __vmulfp(__vcfux(__vperm(lvZero, lvSource02, lvGather3), 8), lvWeight0);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource12, lvGather3), 8), lvWeight1, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource22, lvGather3), 8), lvWeight2, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource32, lvGather3), 8), lvWeight3, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource42, lvGather3), 8), lvWeight4, lvSum11);
    lvSum11 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource52, lvGather3), 8), lvWeight5, lvSum11);
    __vector4 lvSum0 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather0), 8), lvWeight0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather0), 8), lvWeight1, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather0), 8), lvWeight2, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather0), 8), lvWeight3, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather0), 8), lvWeight4, lvSum0);
    lvSum0 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource50, lvGather0), 8), lvWeight5, lvSum0);
    __vector4 lvSum1 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather1), 8), lvWeight0);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather1), 8), lvWeight1, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather1), 8), lvWeight2, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather1), 8), lvWeight3, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather1), 8), lvWeight4, lvSum1);
    lvSum1 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource50, lvGather1), 8), lvWeight5, lvSum1);
    __vector4 lvSum2 = __vmulfp(__vcfux(__vperm(lvZero, lvSource00, lvGather2), 8), lvWeight0);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource10, lvGather2), 8), lvWeight1, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource20, lvGather2), 8), lvWeight2, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource30, lvGather2), 8), lvWeight3, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource40, lvGather2), 8), lvWeight4, lvSum2);
    lvSum2 = __vmaddfp(__vcfux(__vperm(lvZero, lvSource50, lvGather2), 8), lvWeight5, lvSum2);
    lvSum3 = __vctuxs(lvSum3, 8);
    lvSum4 = __vctuxs(lvSum4, 8);
    lvSum5 = __vctuxs(lvSum5, 8);
    lvSum6 = __vctuxs(lvSum6, 8);
    lvSum7 = __vctuxs(lvSum7, 8);
    lvSum8 = __vctuxs(lvSum8, 8);
    lvSum9 = __vctuxs(lvSum9, 8);
    lvSum10 = __vctuxs(lvSum10, 8);
    lvSum11 = __vctuxs(lvSum11, 8);
    lvSum0 = __vctuxs(lvSum0, 8);
    lvSum1 = __vctuxs(lvSum1, 8);
    lvSum2 = __vctuxs(lvSum2, 8);
    __vector4 lvOutput1 = __vperm(lvOnes, lvSum3, lvPack0);
    lvOutput1 = __vperm(lvOutput1, lvSum4, lvPack1);
    lvOutput1 = __vperm(lvOutput1, lvSum5, lvPack2);
    __vector4 lvOutput2 = __vperm(lvOnes, lvSum6, lvPack0);
    lvOutput2 = __vperm(lvOutput2, lvSum7, lvPack1);
    lvOutput2 = __vperm(lvOutput2, lvSum8, lvPack2);
    __vector4 lvOutput3 = __vperm(lvOnes, lvSum9, lvPack0);
    lvOutput3 = __vperm(lvOutput3, lvSum10, lvPack1);
    lvOutput3 = __vperm(lvOutput3, lvSum11, lvPack2);
    __vector4 lvOutput0 = __vperm(lvOnes, lvSum0, lvPack0);
    lvOutput0 = __vperm(lvOutput0, lvSum1, lvPack1);
    lvOutput0 = __vperm(lvOutput0, lvSum2, lvPack2);
    __stvx(lvOutput1, lpDestination, 16);
    __stvx(lvOutput2, lpDestination, 32);
    __stvx(lvOutput3, lpDestination, 48);
    __stvx(lvOutput0, lpDestination, 0);
}

// ARTIST 82AD4078: the single-source variant ignores factor[0]. The four
// original permutations also preserve the unused X-byte contents of the middle
// eight cells; do not replace them with a synthetic opaque-alpha fill.
void SetColour(TintBlendParameters& lrParameters)
{
    const u32 luBlocks = lrParameters.size >> 4;
    u8* lpSlice = lrParameters.dst;
    const u8* lpSource = lrParameters.src[0];
    for (u32 z = 0; z < lrParameters.size; ++z)
    {
        u8* lpRow = lpSlice;
        for (u32 y = 0; y < lrParameters.size; ++y)
        {
            u8* lpDestination = lpRow;
            for (u32 b = 0; b < luBlocks; ++b)
            {
                const __vector4 lv0 = __lvx(lpSource, 0);
                const __vector4 lv1 = __lvx(lpSource, 16);
                const __vector4 lv2 = __lvx(lpSource, 32);
                const __vector4 lvOutput0 = __vperm(__lvx(KAU8_ONES, 0), lv0, __lvx(KAU8_EXPAND_0, 0));
                const __vector4 lvOutput1 = __vperm(lv0, lv1, __lvx(KAU8_EXPAND_1, 0));
                const __vector4 lvOutput2 = __vperm(lv1, lv2, __lvx(KAU8_EXPAND_2, 0));
                const __vector4 lvOutput3 = __vperm(__lvx(KAU8_ONES, 0), lv2, __lvx(KAU8_EXPAND_3, 0));
                __stvx(lvOutput0, lpDestination, 0);
                __stvx(lvOutput1, lpDestination, 16);
                __stvx(lvOutput2, lpDestination, 32);
                __stvx(lvOutput3, lpDestination, 48);
                lpSource += 48;
                lpDestination += 64;
            }
            lpRow += lrParameters.dstStride;
        }
        lpSlice += lrParameters.dstSliceStride;
    }
}

}}} // rw::graphics::postfx

// ARTIST 82AD2CE8: use the second EA::Jobs word as the native descriptor.
void TintBlendEntry(EA::Jobs::Param, EA::Jobs::Param lParam1,
                    EA::Jobs::Param, EA::Jobs::Param)
{
    rw::graphics::postfx::TintBlend(
        *static_cast<rw::graphics::postfx::TintBlendParameters*>(lParam1.mpValue));
}
