#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndsys.h"

// ARTIST 0x82B72E70. No debug information covers the library; the shape below follows the bytes: the voice's own
// record is addressed once (r11, 0x82B72E94) and its clear stores through it (0x82B72F30..0x82B72F40), the primary
// voice's record is addressed through sndgs.chan again for each store (0x82B72F44..0x82B72F68, the stores may alias
// the pointer), and all paths end in the shared timestamp store (0x82B72F9C).
extern "C" void SNDVOICEI_free(s32 aiVoice)
{
    using namespace Snd9;
    // The primary index (-1) and the active count (0) are set before the guard (0x82B72E88 / 0x82B72E8C).
    s32 liPrimary = -1;
    s32 liActive = 0;
    CHANPUB& lrVoice = sndgs.chan[aiVoice];
    if (lrVoice.patchkey)
    {
        // The loop compares the key as an int (cmpw, 0x82B72EBC) after the unsigned guard (cmplwi, 0x82B72E9C).
        const s32 liKey = lrVoice.patchkey;
        for (s32 i = 0; i < sndgs.voicestotal; ++i)
        {
            const CHANPUB& lrOther = sndgs.chan[i];
            if (lrOther.patchkey == liKey &&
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
                lrVoice.status = 0;
                lrVoice.patchkey = 0;
                lrVoice.ismaster = 0;
                lrVoice.timestamp = sndgs.audiotick;
                sndgs.chan[liPrimary].status = 0;
                sndgs.chan[liPrimary].patchkey = 0;
                sndgs.chan[liPrimary].ismaster = 0;
                sndgs.chan[liPrimary].timestamp = sndgs.audiotick;
                return;
            }
            if (lrPrimary.status == 1 && aiVoice == liPrimary)
            {
                lrPrimary.status = 2;
                return;
            }
        }
    }
    lrVoice.status = 0;
    lrVoice.patchkey = 0;
    lrVoice.ismaster = 0;
    lrVoice.timestamp = sndgs.audiotick;
}
