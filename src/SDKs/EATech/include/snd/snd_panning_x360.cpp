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
    gSpeakerPositions[0]=0.0f; gSpeakerPositions[1]=45.0f; // 45.0f: 0x82009B80
    sndgs.srcchancfg3d[1][0]=-8192; sndgs.srcchancfg3d[1][1]=8192;
    sndgs.srcchancfg3d[3][0]=-8192; sndgs.srcchancfg3d[3][1]=8192;
    gSpeakerPositions[2]=135.0f; // 135.0f: 0x82020A74
    gSpeakerPositions[3]=225.0f; // 225.0f: 0x82018E3C
    sndgs.srcchancfg3d[3][2]=-24576; sndgs.srcchancfg3d[3][3]=24576;
    gSpeakerPositions[4]=315.0f; // 315.0f: 0x821563EC
    sndgs.srcchancfg3d[5][0]=-8192; sndgs.srcchancfg3d[5][1]=0; sndgs.srcchancfg3d[5][2]=8192;
    sndgs.srcchancfg3d[5][3]=-24576; sndgs.srcchancfg3d[5][4]=24576; sndgs.srcchancfg3d[5][5]=0;
}

// ARTIST 0x82B73000: azimuth high byte selects one of 256 native entries.
extern "C" void SNDI_aztospkrvol(u16 azimuth, SNDDRVVOICE* volumes)
{
    const u8 index = static_cast<u8>(azimuth >> 8);
    for (s32 i=0; i<sndgs.sso.set.outputchannels; ++i)
        // 1/255, the literal at 0x82010C1C (ARTIST 0x82B73034).
        volumes->balances[i] = static_cast<f32>(sndaztospkr[i][index]) * 0.003921568859368563f;
    volumes->balances[5] = 0.0f;
}

namespace
{
    u8 ToByte(f32 value)
    {
        const f32 scaled=value*255.0f;
        return static_cast<u8>(static_cast<s32>(scaled < 0.0f ? scaled-0.5f : scaled+0.5f));
    }
    void SetPair(s32 index, s32 first, s32 second, f32 angle, f32 firstAngle, f32 secondAngle)
    {
        const f32 rad=0.01745329424738884f;
        const f32 angleRadians=angle*rad;
        const f32 firstRadians=firstAngle*rad;
        const f32 secondRadians=secondAngle*rad;
        const f32 phase=((angleRadians-secondRadians)/(firstRadians-secondRadians))*1.5707963705062866f;
        const f32 sine=SNDI_sin(phase);
        const f32 cosine=SNDI_cos(phase);
        sndaztospkr[first][index]=ToByte(sine);
        sndaztospkr[second][index]=ToByte(cosine);
    }
}

// ARTIST 0x82B7CBD8: one separately allocated 256-byte row per direct output.
extern "C" void SNDI_precalcaztospkrvol()
{
    using namespace Snd9;
    System::GetInstance()->Lock();
    sndaztospkr_buf=static_cast<u8*>(System::GetInstance()->Alloc(
        static_cast<u32>(sndgs.sso.set.outputchannels)*256u, "Azimuth to Spkr Table",16,0));
    System::GetInstance()->Unlock();
    const s32 count=sndgs.sso.set.outputchannels;
    u8* row=sndaztospkr_buf;
    for (s32 i=0;i<count;++i) { sndaztospkr[i]=row; row+=256; }
    for (s32 i=0;i<256;++i)
    {
        const f32 angle=static_cast<f32>((i<<8)&0xff00)*0.0054931640625f;
        if (count==1) { sndaztospkr[0][i]=127; continue; }
        for (s32 j=0;j<count;++j) sndaztospkr[j][i]=0;
        // 360.0f is the literal at 0x82004928.
        if (angle<=gSpeakerPositions[0])
        {
            if (count>=5) SetPair(i,0,1,angle,gSpeakerPositions[0],gSpeakerPositions[1]);
            else SetPair(i,0,count-1,angle,gSpeakerPositions[0],-(360.0f-gSpeakerPositions[count-1])); // 360.0f: 0x82004928
        }
        else if (angle>=gSpeakerPositions[count-1])
            SetPair(i,0,count-1,-(360.0f-angle),gSpeakerPositions[0],-(360.0f-gSpeakerPositions[count-1])); // 360.0f: 0x82004928
        else
            for (s32 j=0;j<count;++j)
                if (angle>=gSpeakerPositions[j] && angle<=gSpeakerPositions[j+1])
                    SetPair(i,j,j+1,angle,gSpeakerPositions[j],gSpeakerPositions[j+1]);
    }
}

// ARTIST 0x82B7CFF8. The original does not clear the global after freeing.
extern "C" void SNDI_freespkrtable()
{
    System::GetInstance()->Lock();
    System::GetInstance()->Free(sndaztospkr_buf,0);
    System::GetInstance()->Unlock();
}
