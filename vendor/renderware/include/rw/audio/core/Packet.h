#pragma once

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

// One block of samples handed to PacketPlayer. The caller owns the packet and its data until the packet is done.
// Declarations and members: X360 audio PDB (plugins/packetplayer.h); offsets confirmed by ARTIST 0x82B9EC88 and 0x82BA3318.
class Packet
{
public:
    u32 GetNumSamples() { return mNumSamples; }
    void *GetData() { return mpData; }
    Packet *GetNext() { return mNext; }
    void SetNext(Packet *next) { mNext = next; }

    u32 mNumSamples;    // 0x00
    void *mUserContext; // 0x04
    void *mpData;       // 0x08

private:
    Packet *mNext;      // 0x0C
};

class PacketQueue
{
public:
    PacketQueue() { Reset(); }

    void Reset()
    {
        pQueueHead = 0;
        pQueueTail = 0;
    }

    Packet *Head() { return pQueueHead; }

    void Enqueue(Packet *packet)
    {
        if (pQueueHead == 0)
            pQueueHead = packet;
        else
            pQueueTail->SetNext(packet);

        pQueueTail = packet;
        packet->SetNext(0);
    }

    Packet *Dequeue()
    {
        Packet *head = pQueueHead;
        Packet *packet = 0;
        if (head)
        {
            packet = head;
            pQueueHead = head->GetNext();
            if (pQueueHead == 0)
                pQueueTail = 0;
            head->SetNext(0);
        }
        return packet;
    }

private:
    Packet *pQueueHead; // 0x00
    Packet *pQueueTail; // 0x04
};

} // namespace core
} // namespace audio
} // namespace rw
