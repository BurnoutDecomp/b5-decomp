#include "SDKs/EATech/include/snd/sndcontrol.h"
#include "SDKs/EATech/include/snd/sndhal.h"
#include "SDKs/EATech/include/snd/sndsys.h"

// ARTIST 0x82B72E70. No debug information covers the library; the shape below follows the bytes: the voice's own
// record is addressed once (r11, 0x82B72E94) and its clear stores through it (0x82B72F30..0x82B72F40), the primary
// voice's record is addressed through sndgs.chan again for each store (0x82B72F44..0x82B72F68, the stores may alias
// the pointer), and all paths end in the shared timestamp store (0x82B72F9C).
extern "C" void SNDVOICEI_free(s32 aiVoice)
{
    using namespace Snd9;
    CHANPUB& lrVoice = sndgs.chan[aiVoice];
    // The primary index (-1) and the active count (0) are set before the guard (0x82B72E88 / 0x82B72E8C).
    s32 liPrimary = -1;
    s32 liActive = 0;
    if (!lrVoice.patchkey)
    {
        lrVoice.status = 0;
        lrVoice.patchkey = 0;
        lrVoice.ismaster = 0;
        lrVoice.timestamp = sndgs.audiotick;
    }
    else
    {
        // The loop compares the key as an int (cmpw, 0x82B72EBC) after the unsigned guard (cmplwi, 0x82B72E9C).
        const s32 liKey = lrVoice.patchkey;
        for (s32 i = 0; i < sndgs.voicestotal; ++i)
        {
            const CHANPUB& lrOther = sndgs.chan[i];
            if (lrOther.patchkey == liKey && lrOther.handle >= 0 && lrOther.status)
            {
                ++liActive;
                if (lrOther.ismaster)
                    liPrimary = i;
            }
        }

        // Every arm clears the voice itself; ARTIST keeps one merged copy of the stores (0x82B72F90..0x82B72FA0).
        if (liActive == 1)
        {
            lrVoice.status = 0;
            lrVoice.patchkey = 0;
            lrVoice.ismaster = 0;
            lrVoice.timestamp = sndgs.audiotick;
        }
        else if (sndgs.chan[liPrimary].status == 2 && aiVoice != liPrimary && liActive == 2)
        {
            lrVoice.status = 0;
            lrVoice.patchkey = 0;
            lrVoice.ismaster = 0;
            lrVoice.timestamp = sndgs.audiotick;
            sndgs.chan[liPrimary].status = 0;
            sndgs.chan[liPrimary].patchkey = 0;
            sndgs.chan[liPrimary].ismaster = 0;
            sndgs.chan[liPrimary].timestamp = sndgs.audiotick;
        }
        else if (sndgs.chan[liPrimary].status == 1 && aiVoice == liPrimary)
        {
            sndgs.chan[liPrimary].status = 2;
        }
        else
        {
            lrVoice.status = 0;
            lrVoice.patchkey = 0;
            lrVoice.ismaster = 0;
            lrVoice.timestamp = sndgs.audiotick;
        }
    }
}

// The voices an allocation holds while it is being made (the audio MAP's public sndvoicereserved, ARTIST 0x83277610:
// six shorts between sndfx and fxBusesLinkList).
short sndvoicereserved[6];

// The audio MAP's ?SNDVOICEI_isreserved@@YAHHH@Z (the X360 audio PDB's parameters: voice, voicesallocated): is the voice
// among the first voicesallocated voices already held by the allocation? ARTIST keeps no copy; SNDVOICEI_alloc
// expands it at both of its uses (0x82B7F634..0x82B7F658, 0x82B7F6E8..0x82B7F70C).
s32 SNDVOICEI_isreserved(s32 aiVoice, s32 aiVoicesAllocated)
{
    for (s32 i = 0; i < aiVoicesAllocated; ++i)
    {
        if (sndvoicereserved[i] == aiVoice)
            return 1;
    }
    return 0;
}

// ARTIST 0x82B7F580 (the audio MAP: ?SNDVOICEI_alloc@@YAHHHPAHHH@Z; the X360 audio PDB's parameters voicesneeded,
// priority, phandle, minvoicerange, maxvoicerange and the function-scope static `lasthandle`, ARTIST 0x83277DC0). No
// debug information covers the library; the shape below follows the bytes. Reserve voicesneeded free voices from the
// range [minvoicerange, maxvoicerange), the oldest first; when the free voices run out, steal the lowest-priority (then
// oldest) voices below this priority (below or equal when the system steals equal-priority voices). All of them sorted
// by index, the first becomes the primary (its handle is the allocation's handle: the voice number in the low byte and
// a generation count in the high bits) and the rest follow it.
extern "C" s32 SNDVOICEI_alloc(s32 aiVoicesNeeded, s32 aiPriority, s32* apHandle, s32 aiMinVoiceRange,
                               s32 aiMaxVoiceRange)
{
    s32 liResult = -9;
    s32 liFound = 0;
    for (s32 i = 0; i < aiVoicesNeeded; ++i)
        sndvoicereserved[i] = -1;

    static s32 lasthandle;
    lasthandle += 0x100;
    if (lasthandle < 0)
        lasthandle = 0;

    for (s32 n = 0; n < aiVoicesNeeded; ++n)
    {
        s32 liBest = -1;
        u32 luBestStamp = 0xFFFFFFFF;
        for (s32 v = aiMinVoiceRange; v < aiMaxVoiceRange; ++v)
        {
            const CHANPUB& lrVoice = sndgs.chan[v];
            if (lrVoice.status == 0 && !SNDVOICEI_isreserved(v, liFound))
            {
                if (lrVoice.timestamp < luBestStamp)
                {
                    luBestStamp = lrVoice.timestamp;
                    liBest = v;
                }
            }
        }
        if (liBest >= 0)
            sndvoicereserved[liFound++] = liBest;
    }

    for (s32 k = liFound; k < aiVoicesNeeded; ++k)
    {
        s32 liLimit = !sndgs.sso.set.stealequalpriorityvoices ? aiPriority - 1 : aiPriority;
        s32 liBest = -1;
        u32 luBestStamp = 0xFFFFFFFF;
        for (s32 v = aiMinVoiceRange; v < aiMaxVoiceRange; ++v)
        {
            if (!SNDVOICEI_isreserved(v, liFound) && sndgs.chan[v].priority < 101)
            {
                if (sndgs.chan[v].priority < liLimit)
                {
                    luBestStamp = sndgs.chan[v].timestamp;
                    liLimit = sndgs.chan[v].priority;
                    liBest = v;
                }
                else if (sndgs.chan[v].priority == liLimit && sndgs.chan[v].timestamp < luBestStamp)
                {
                    luBestStamp = sndgs.chan[v].timestamp;
                    liBest = v;
                }
            }
        }
        if (liBest >= 0)
        {
            sndvoicereserved[liFound++] = liBest;
            if (liFound >= aiVoicesNeeded)
                break;
        }
    }

    if (liFound == aiVoicesNeeded)
    {
        s32 liSorted;
        do
        {
            liSorted = 1;
            for (s32 i = 0; i < aiVoicesNeeded - 1; ++i)
            {
                const s32 liTemp = sndvoicereserved[i];
                if (liTemp > sndvoicereserved[i + 1])
                {
                    sndvoicereserved[i] = sndvoicereserved[i + 1];
                    sndvoicereserved[i + 1] = liTemp;
                    liSorted = 0;
                }
            }
        } while (!liSorted);

        *apHandle = sndvoicereserved[0] | lasthandle;
        liResult = sndvoicereserved[0];
        for (s32 i = 0; i < liFound; ++i)
        {
            CHANPUB& lrVoice = sndgs.chan[sndvoicereserved[i]];
            s32 liHandle = lrVoice.handle;
            if (lrVoice.status)
            {
                if (liHandle < 0)
                    liHandle = sndgs.chan[lrVoice.masterchan].handle;
                SNDstop(liHandle);
            }
            lrVoice.status = 1;
            lrVoice.timestamp = sndgs.audiotick;
            lrVoice.priority = static_cast<u8>(aiPriority);
        }

        sndgs.chan[sndvoicereserved[0]].handle = *apHandle;
        sndgs.chan[sndvoicereserved[0]].voices[0] = sndvoicereserved[0];
        sndgs.chan[sndvoicereserved[0]].masterchan = -1;
        for (s32 i = 1; i < liFound; ++i)
        {
            sndgs.chan[sndvoicereserved[0]].voices[i] = sndvoicereserved[i];
            sndgs.chan[sndvoicereserved[i]].handle = -1;
            sndgs.chan[sndvoicereserved[i]].masterchan = sndvoicereserved[0];
        }
    }
    return liResult;
}
