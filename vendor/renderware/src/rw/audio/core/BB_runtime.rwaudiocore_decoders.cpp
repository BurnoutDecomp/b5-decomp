// BB_runtime.rwaudiocore_decoders.cpp: the rw::audio::core decoders' bulk-build translation unit.
// Each member also compiles on its own; this file holds only their includes.
// Evidence:
// - The X360 audio PDB lists the decoders in one object, BB_runtime.rwaudiocore_decoders.cpp, with their original files
//   (helper_lbmpeg.cpp, helper_mpegl3base.cpp, helper_lbmpeg_ealayer3.cpp, helper_ealayer3decf.cpp, decealayer3.cpp ...).
// - ARTIST holds them as one contiguous range, 0x82B85FE0-0x82B96838, and its callers keep values in volatile registers
//   across calls into earlier functions of the unit (HELPER_CEALayer3::DecodeStereo 0x82B92C88 keeps r3 across
//   HELPER_FrequencyInversionX4, HELPER_CEALayer3DecF::Feed 0x82B95E3C keeps r4..r6 across HELPER_CMpegLayer3Base's
//   constructor), which the XDK does only for a callee whose body it has seen in the same unit.
// Order: that of the constant block: "CEALayer3DecF-rawSamples" 0x8215663C (HELPER_CEALayer3DecF) before the bit rates 0x82156658, "EaLayer3DecodedFrame" 0x8215703C (HELPER_CEALayer3) before HELPER_gHuffTable1 0x82157054.

#include "HELPER_CEALayer3DecF.cpp"
#include "HELPER_CMpegBase.cpp"
#include "HELPER_CEALayer3.cpp"
#include "HELPER_CMpegLayer3Base.cpp"
#include "EaLayer3Dec.cpp"
#include "CMpegBase.cpp"
#include "decoders/Bit_Reserve.cpp"
#include "decoders/EaLayer32Block.cpp"
#include "EALayer3Core.cpp"
#include "Layer3Dec.cpp"
#include "DecEaLayer3Process.cpp"
#include "DecEaLayer3.cpp"
#include "EaLayer31Dec.cpp"
#include "EaLayer32PcmDec.cpp"
