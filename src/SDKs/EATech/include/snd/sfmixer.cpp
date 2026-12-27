#include "SDKs/EATech/include/snd/sndmix.h"

#include "SDKs/EATech/include/snd/sndsys.h"

// ============================================================================
// SDKs/EATech/include/snd/sfmixer.cpp  (the audio PDB's file name)
//
// The filter that adds two filter chains. ARTIST's link keeps none of the three functions, since nothing calls
// SFILTER_createMIX, but it keeps the unit's constants: the allocation's name stands at 0x82156154, before the names of the
// EALayer3 and mixer allocations. The bodies follow the compiled copies the X360 audio PDB describes.
// ============================================================================

// PDB: int SFILTER_mixer(void* pstate, int frames, void* psrcp, void* pdstp, int requester).
int SFILTER_mixer(void* apState, int aiFrames, void* apSource, void* apDest, int aiRequester)
{
    MIXERSTATE* lpMixer = static_cast<MIXERSTATE*>(apState);
    float* lpfDest = static_cast<float*>(apDest);
    if (aiFrames > lpMixer->tempbufframes)
    {
        if (lpMixer->ptempbuf)
            SNDMEMI_free(lpMixer->ptempbuf);
        lpMixer->tempbufframes = aiFrames;
        lpMixer->ptempbuf = static_cast<float*>(
            SNDMEMI_alloc("Mixer Filter Buffer", aiFrames * static_cast<int>(sizeof(float)))); // 0x82156154
    }
    int liFrames = lpMixer->sfn.pfnnext->filterfn(lpMixer->sfn.pfnnext, aiFrames, apSource, apDest, 1);
    if (liFrames <= 0)
        return liFrames;
    liFrames = lpMixer->sfn.pfnnext2->filterfn(lpMixer->sfn.pfnnext2, aiFrames, apSource, lpMixer->ptempbuf, 2);
    if (liFrames <= 0)
        return liFrames;
    for (int liFrame = 0; liFrame < aiFrames; ++liFrame)
        lpfDest[liFrame] += lpMixer->ptempbuf[liFrame];
    return aiFrames;
}

void SFILTER_mixerrestore(void* apState)
{
    MIXERSTATE* lpMixer = static_cast<MIXERSTATE*>(apState);
    if (lpMixer->ptempbuf)
        SNDMEMI_free(lpMixer->ptempbuf);
}

int SFILTER_createMIX(MIXERSTATE* apState)
{
    apState->sfn.pfnnext = 0;
    apState->sfn.pfnnext2 = 0;
    apState->sfn.pfnprev1 = 0;
    apState->sfn.pfnprev2 = 0;
    apState->sfn.clean = 0;
    apState->sfn.restorefn = SFILTER_mixerrestore;
    apState->sfn.filterfn = SFILTER_mixer;
    apState->ptempbuf = 0;
    apState->tempbufframes = 0;
    return 0;
}
