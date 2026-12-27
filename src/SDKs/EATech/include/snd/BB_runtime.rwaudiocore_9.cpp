// BB_runtime.rwaudiocore_9.cpp: the audio library's SND-API bulk-build translation unit.
// Each member also compiles on its own; this file holds only their includes.
// Evidence:
// - The X360 audio reference MAP (another title's link of rwaudiocore) places the SND API (SNDVOICEI_*, SNDSYS_*,
//   SNDPKTPLAY_*, SNDPLATFORM_*, MIX_*, SFILTER_*, the speaker tables), the Snd9::Hal class and the CMpeg / CSign* /
//   CMTBLKDecf / CEAXABLKDecf decoders in one object, rwaudiocore:BB_runtime.rwaudiocore_9.cpp, with the public
//   structures sndgs, snddrv, sndmix, sndfx, sndpps and fxBusesLinkList as its data; the AEMS callbacks are another
//   bulk TU (rwaudiocore_aems), the common classes a third (rwaudiocore_cmn).
// - ARTIST holds those members as one contiguous range of functions, 0x82B72E70-0x82B85E80, whose members interleave at
//   function granularity (the tree's file split is the reconstruction's, not the original's).
// - ARTIST's callers keep their loop and argument values in volatile registers across calls into earlier functions of
//   the object, which the XDK does only for callees whose body it has already seen in the same TU
//   (Snd9::Hal::SetPan 0x82B7F910 across SNDI_aztospkrvol 0x82B73000, SNDPKTPLAYI_voicetopackethandle 0x82B73F90 across
//   SNDVOICEI_get 0x82B72FA8): measured in this TU, SetPan and CMpegLayer3Base::~CMpegLayer3Base become exact and
//   eight more functions score higher (three, none exact, score slightly lower).
// Order: each member at its first function in ARTIST's range; callees of earlier members stay before their callers.
// The constants confirm it: the Huffman tables of CEALayer3.cpp (0x8214BFBC..0x8214D6FF) stand before CMpegLayer3Base.cpp's
// (0x82155B58..), and the filters' allocation names (0x82156154..0x821561FB) before the mixer's (0x821562CC..).
// The AEMS sources (snd/aems/: sndaems.cpp, sndaemssampleplayer.cpp), sndo.cpp and CShortDestDecoder.cpp are not members.

#include "sndvoice.cpp"
#include "sndsys.cpp"
#include "snd_panning_x360.cpp"
#include "sndcontrol.cpp"
#include "CMpegBase.cpp"
#include "sndpacket.cpp"
#include "sndrandom.cpp"
#include "sndservice.cpp"
#include "EALayer3Reorder.cpp"
#include "CEALayer3.cpp"
#include "CMpegLayer3Base.cpp"
#include "CEALayer3DecF.cpp"
#include "CMTBLKDecf.cpp"
#include "CSign16BigIntDecS16.cpp"
#include "CSign16IntDecS16.cpp"
#include "CSign24bIntDecS16.cpp"
#include "CSign24IntDecS16.cpp"
#include "CSign8IntDecS16.cpp"
#include "CUnSign8IntDecS16.cpp"
#include "sndresample.cpp"
#include "sndfir.cpp"
#include "sndstretch.cpp"
#include "sfmixer.cpp"
#include "sndfilter.cpp"
#include "sndfilter_ealayer3.cpp"
#include "sndmix.cpp"
#include "sndmix_audio.cpp"
#include "sndhal.cpp"
#include "snd9_player.cpp"
#include "snd_startup_x360.cpp"
#include "CEAXABLKDecf.cpp"
