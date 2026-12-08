#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndsys.h"

namespace Snd9
{
namespace
{
    void ClearVoice(CHANPUB& arChannel)
    {
        arChannel.status = 0;
        arChannel.patchkey = 0;
        arChannel.ismaster = 0;
        arChannel.timestamp = sndgs.audiotick;
    }
}
}

// ARTIST 0x82B72E70.
extern "C" void SNDVOICEI_free(s32 aiVoice)
{
    using namespace Snd9;
    CHANPUB& lrVoice = sndgs.chan[aiVoice];
    if (lrVoice.patchkey)
    {
        s32 liPrimary = -1;
        s32 liActive = 0;
        for (s32 i = 0; i < sndgs.voicestotal; ++i)
        {
            const CHANPUB& lrOther = sndgs.chan[i];
            if (lrOther.patchkey == lrVoice.patchkey &&
                lrOther.handle >= 0 && lrOther.status)
            {
                ++liActive;
                if (lrOther.ismaster)
                    liPrimary = i;
            }
        }

        if (liActive != 1)
        {
            CHANPUB& lrPrimary = sndgs.chan[liPrimary];
            if (lrPrimary.status == 2 && aiVoice != liPrimary && liActive == 2)
            {
                ClearVoice(lrVoice);
                ClearVoice(lrPrimary);
                return;
            }
            if (lrPrimary.status == 1 && aiVoice == liPrimary)
            {
                lrPrimary.status = 2;
                return;
            }
        }
    }
    ClearVoice(lrVoice);
}
