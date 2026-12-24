#include "types.hpp"
#include "SDKs/EATech/include/snd/sndsys.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "rw/audio/core/PlugIn.h"

using rw::audio::core::System;

namespace Snd9
{
    // These are the original writable configuration and panning table cells.
    f32 gSpeakerPositions[6];            // 0x83277624 (the audio MAP's gSpeakerPositions)
}

u8* sndaztospkr[6];                  // 0x83277700 (the audio MAP's global sndaztospkr)
u8* sndaztospkr_buf;                 // 0x83277C94 (sndaztospkr_buf)

// These polynomial helpers are the native Snd functions, rather than CRT trig.
extern "C" f32 SNDI_sin(f32 x)
{
    while (x > 6.2831854820251465f) x -= 6.2831854820251465f;
    const f32 x2 = x*x;
    const f32 x3 = x2*x;
    const f32 x5 = x3*x2;
    const f32 x7 = x5*x2;
    const f32 x9 = x7*x2;
    const f32 x11 = x9*x2;
    const f32 x13 = x11*x2;
    return x - x3*0.1666666716337204f + x5*0.008333330042660236f
           - x7*0.00019841270113829523f + x9*0.0000027557318844628753f
           - x11*0.000000025052107943679403f + x13*0.00000000016058999963153298f;
}
extern "C" f32 SNDI_cos(f32 x)
{
    while (x > 6.2831854820251465f) x -= 6.2831854820251465f;
    const f32 x2=x*x, x4=x2*x2, x6=x4*x2, x8=x4*x4, x10=x8*x2, x12=x6*x6;
    return 1.0f-x2*0.5f+x4*0.0416666679084301f-x6*0.0013888889225199819f
           +x8*0.000024801587642286904f-x10*0.0000002755731998149713f
           +x12*0.00000000208767581000302f;
}

// ARTIST 0x82B73080.
extern "C" void SNDI_spkrconfig()
{
    using namespace Snd9;
    // The speaker azimuths are .rdata literals (0.0f is 0x82001CC0).
    gSpeakerPositions[0] = 0.0f;
    gSpeakerPositions[1] = 45.0f;  // 0x82009B80
    gSpeakerPositions[2] = 135.0f; // 0x82020A74
    gSpeakerPositions[3] = 225.0f; // 0x82018E3C
    gSpeakerPositions[4] = 315.0f; // 0x821563EC

    sndgs.srcchancfg3d[1][0] = 0xE000;
    sndgs.srcchancfg3d[1][1] = 0x2000;

    sndgs.srcchancfg3d[3][0] = 0xE000;
    sndgs.srcchancfg3d[3][1] = 0x2000;
    sndgs.srcchancfg3d[3][2] = 0xA000;
    sndgs.srcchancfg3d[3][3] = 0x6000;

    sndgs.srcchancfg3d[5][0] = 0xE000;
    sndgs.srcchancfg3d[5][1] = 0;
    sndgs.srcchancfg3d[5][2] = 0x2000;
    sndgs.srcchancfg3d[5][3] = 0xA000;
    sndgs.srcchancfg3d[5][4] = 0x6000;
    sndgs.srcchancfg3d[5][5] = 0;
}

// ARTIST 0x82B73000: the azimuth's high byte selects one of 256 entries of every speaker's row (srawi 8, 0x82B73004,
// then clrlwi 0x18, 0x82B73010).
extern "C" void SNDI_aztospkrvol(int azimuth, float* balance)
{
    azimuth = (azimuth >> 8) & 0xFF;
    for (s32 i = 0; i < sndgs.sso.set.outputchannels; ++i)
        // 1/255, the literal at 0x82010C1C (ARTIST 0x82B73034).
        balance[i] = sndaztospkr[i][azimuth] * 0.003921568859368563f;
    balance[5] = 0.0f;
}

// The X360 audio PDB's SNDI_equalpower, a function of this file with the parameters pair, theta1, theta2 and azimuth: the
// equal-power gains of a source between two speakers. ARTIST keeps no copy; SNDI_precalcaztospkrvol expands it at its
// four uses (0x82B7CD2C..0x82B7CD54 is the first). The literals are pi / 180 (0x821565B4) and pi / 2 (0x82047B38).
static inline void SNDI_equalpower(SNDGAINPAIR* pair, f32 theta1, f32 theta2, f32 azimuth)
{
    theta1 *= 0.01745329424738884f;
    theta2 *= 0.01745329424738884f;
    azimuth *= 0.01745329424738884f;
    azimuth = ((azimuth - theta2) / (theta1 - theta2)) * 1.5707963705062866f;
    pair->gain1 = SNDI_sin(azimuth);
    pair->gain2 = SNDI_cos(azimuth);
}

// ARTIST 0x82B7CBD8: one 256-byte row per direct output. Each gain is stored as a byte, rounded by the library's
// SNDI_ftoiround (255.0f is 0x82010C20).
extern "C" void SNDI_precalcaztospkrvol()
{
    using namespace Snd9;
    System::GetInstance()->Lock();
    sndaztospkr_buf = static_cast<u8*>(SNDMEMI_alloc("Azimuth to Spkr Table", sndgs.sso.set.outputchannels * 256));
    System::GetInstance()->Unlock();

    for (s32 i = 0; i < sndgs.sso.set.outputchannels; ++i)
        sndaztospkr[i] = sndaztospkr_buf + i * 256;

    for (s32 i = 0; i < 256; ++i)
    {
        SNDGAINPAIR pair;
        const f32 azimuth = Util::Az65536To360(static_cast<u16>(i << 8));
        if (sndgs.sso.set.outputchannels == 1)
        {
            sndaztospkr[0][i] = 127;
            continue;
        }

        for (s32 j = 0; j < sndgs.sso.set.outputchannels; ++j)
            sndaztospkr[j][i] = 0;

        if (azimuth <= gSpeakerPositions[0])
        {
            if (sndgs.sso.set.outputchannels >= 5)
            {
                SNDI_equalpower(&pair, gSpeakerPositions[0], gSpeakerPositions[1], azimuth);
                sndaztospkr[0][i] = static_cast<u8>(SNDI_ftoiround(pair.gain1 * 255.0f));
                sndaztospkr[1][i] = static_cast<u8>(SNDI_ftoiround(pair.gain2 * 255.0f));
            }
            else
            {
                // 360.0f is the literal at 0x82004928, -1.0f 0x820037C8.
                SNDI_equalpower(&pair, gSpeakerPositions[0],
                                -1.0f * (360.0f - gSpeakerPositions[sndgs.sso.set.outputchannels - 1]), azimuth);
                sndaztospkr[0][i] = static_cast<u8>(SNDI_ftoiround(pair.gain1 * 255.0f));
                sndaztospkr[sndgs.sso.set.outputchannels - 1][i] = static_cast<u8>(SNDI_ftoiround(pair.gain2 * 255.0f));
            }
        }
        else if (azimuth >= gSpeakerPositions[sndgs.sso.set.outputchannels - 1])
        {
            SNDI_equalpower(&pair, gSpeakerPositions[0],
                            -1.0f * (360.0f - gSpeakerPositions[sndgs.sso.set.outputchannels - 1]),
                            -1.0f * (360.0f - azimuth));
            sndaztospkr[0][i] = static_cast<u8>(SNDI_ftoiround(pair.gain1 * 255.0f));
            sndaztospkr[sndgs.sso.set.outputchannels - 1][i] = static_cast<u8>(SNDI_ftoiround(pair.gain2 * 255.0f));
        }
        else
        {
            for (s32 j = 0; j < sndgs.sso.set.outputchannels; ++j)
            {
                if (azimuth >= gSpeakerPositions[j] && azimuth <= gSpeakerPositions[j + 1])
                {
                    SNDI_equalpower(&pair, gSpeakerPositions[j], gSpeakerPositions[j + 1], azimuth);
                    sndaztospkr[j][i] = static_cast<u8>(SNDI_ftoiround(pair.gain1 * 255.0f));
                    sndaztospkr[j + 1][i] = static_cast<u8>(SNDI_ftoiround(pair.gain2 * 255.0f));
                }
            }
        }
    }
}

// ARTIST 0x82B7CFF8. The original does not clear the global after freeing.
extern "C" void SNDI_freespkrtable()
{
    System::GetInstance()->Lock();
    SNDMEMI_free(sndaztospkr_buf);
    System::GetInstance()->Unlock();
}
