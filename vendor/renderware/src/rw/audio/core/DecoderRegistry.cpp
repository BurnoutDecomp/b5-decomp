// =====================================================================================
// rw::audio::core::DecoderRegistry -- member-function bodies.
//
// EARenderWare "rwaudio" decoder registry: an intrusive singly-linked list of DecoderDesc
// run-time-type records that streaming codecs register into and that the players look a
// codec up in by GUID. Reconstructed from BURNOUT_X360_ARTIST.XEX; the PowerPC asm is
// authoritative for every store/offset (see rw/audio/core/DecoderRegistry.h). No LegacySrc
// reference source and no DecFIGS DWARF exist for this type. Direct sibling of PlugInRegistry.
//
//   CreateInstance                 @0x82B6C728
//   GetDecoderHandle               @0x82B67C80
//   RegisterDecoder                @0x82B67CB0
//   RegisterStandardRunTimeDecoders@0x82B6B538
// =====================================================================================

#include "rw/audio/core/DecoderRegistry.h"
#include "rw/audio/core/Xas1Dec.h"  // Xas1Dec::GetDecoderDesc
#include "rw/audio/core/XasDec.h"   // XasDec::GetDecoderDesc
#include "rw/audio/core/EaXmaDec.h" // EaXmaDec::GetDecoderDesc
#include "rw/audio/core/Decoder.h"  // Decoder / DecoderRequest / DecoderBuffer

#include <cstddef> // offsetof
#include "types.hpp" // uintptr_t

namespace rw
{
namespace audio
{
namespace core
{

DecoderDesc *DecoderRegistry::GetDecoderDescFromNode(ListNode *node)
{
    return reinterpret_cast<DecoderDesc *>(
        reinterpret_cast<char *>(node) - offsetof(DecoderDesc, listNode));
}

static u32 AlignUpDecoderFactory(u32 value, u32 alignment)
{
    return (value + alignment - 1u) & ~(alignment - 1u);
}

static uintptr_t AlignUpDecoderFactoryPointer(uintptr_t value,
                                                   uintptr_t alignment)
{
    return (value + alignment - 1u) & ~(alignment - 1u);
}

// -------------------------------------------------------------------------------------
// DecoderRegistry::CreateInstance @0x82B6C728
// Allocate a 16-aligned registry via System::New2<DecoderRegistry> and stash the owning
// System back-pointer. The asm passes size=0 / align=16 (li r6,0; li r7,0x10) to New2 --
// reproduced verbatim; the templated allocator resolves the real object size. Only
// mpSystem (+0x0C) is written on the success path; the list state is zero from New2.
// -------------------------------------------------------------------------------------
DecoderRegistry *DecoderRegistry::CreateInstance(System *system)
{
    DecoderRegistry *instance;
    system->New2<DecoderRegistry>(&instance, 0, 0, 16, 0);
    DecoderRegistry *const self = instance;
    if (self)
        self->mpSystem = system; // stw r31 -> 0xC
    return self;
}

// -------------------------------------------------------------------------------------
// DecoderRegistry::GetDecoderHandle @0x82B67C80
DecoderRegistry::DecoderHandle DecoderRegistry::GetDecoderHandle(u32 guid)
{
    ListNode *node = mDecoderDescList.GetHead();
    while (node)
    {
        DecoderDesc *info = GetDecoderDescFromNode(node);
        node = node->GetNext();
        if (info->muId == guid)
            return info;
    }
    return 0;
}

// DecoderRegistry::RegisterDecoder @0x82B67CB0
DecoderRegistry::DecoderHandle DecoderRegistry::RegisterDecoder(DecoderDesc *info)
{
    ListNode *node = mDecoderDescList.GetHead();
    while (node)
    {
        DecoderDesc *existing = GetDecoderDescFromNode(node);
        node = node->GetNext();
        if (existing->muId == info->muId)
            return existing;
    }

    mDecoderDescList.Push(reinterpret_cast<ListNode *>(&info->listNode));
    return info;
}

void DecoderRegistry::RegisterStandardRunTimeDecoders()
{
    RegisterDecoder(Xas1Dec::GetDecoderDesc());
    RegisterDecoder(XasDec::GetDecoderDesc());
    RegisterDecoder(EaXmaDec::GetDecoderDesc());
}

// DecoderFactory @0x82B6C778 -- allocate one codec instance, its inline request ring,
// and (for block codecs) its inline buffer descriptor plus separate sample storage.
// Console record sizes are replaced only where pointer widening requires host sizeof;
// alignment, truncation, callback order and initialization order follow the X360 body.
// -------------------------------------------------------------------------------------
Decoder *DecoderRegistry::DecoderFactory(DecoderHandle decoderHandle,
                                         u32 numChannels, u32 maxRequests, System *pSystem)
{
    DecoderDesc *pDesc = static_cast<DecoderDesc *>(decoderHandle);

    u32 decoderAlignment;
    const u32 decoderSize = pDesc->pGetSize(numChannels, &decoderAlignment);
    const bool isBlockBased = pDesc->muMaxBlockSize != 0;

    u32 alignment = decoderAlignment;
    u32 instanceSize = AlignUpDecoderFactory(decoderSize, 8u) + maxRequests * sizeof(DecoderRequest);
    if (isBlockBased)
    {
        instanceSize = AlignUpDecoderFactory(instanceSize, 16u) + sizeof(DecoderBuffer);
        if (alignment <= 16u)
            alignment = 16u;
    }

    Decoder *pDecoder;
    System::GetInstance()->New2<Decoder>(&pDecoder, 0, instanceSize, alignment, 0);
    if (!pDecoder)
        return 0;

    pDecoder->mpFinaliser = pDesc->pReleaseEvent;
    pDecoder->mpAllocatedBlock = 0;
    pDecoder->mucChannelCount = static_cast<u8>(numChannels);
    pDecoder->mpSystemUseGetSystemAccessor = pSystem;

    if (pDesc->pCreateInstanceEvent(pDecoder))
    {
        pDecoder->mpDecoder = pDecoder;
        pDecoder->mpDecodeCallback = pDesc->pDecodeEvent;
        pDecoder->mGuid = pDesc->muId;
        pDecoder->muInstanceSize = instanceSize;
        pDecoder->muCarrySamples = 0;
        pDecoder->miCurrentSampleOffset = 0;
        pDecoder->mucRequestWriteIndex = 0;
        pDecoder->mucRequestReadIndex = 0;
        pDecoder->mucRequestDecodeIndex = 0;
        pDecoder->mucRequestCount = static_cast<u8>(maxRequests);
        pDecoder->mucUsesSourceBuffer = isBlockBased;

        u8 *pMemory = reinterpret_cast<u8 *>(AlignUpDecoderFactoryPointer(
            reinterpret_cast<uintptr_t>(pDecoder) + decoderSize, 8u));
        pDecoder->muRequestQueueOffset = static_cast<u32>(pMemory - reinterpret_cast<u8 *>(pDecoder));

        if (isBlockBased)
        {
            pMemory += maxRequests * sizeof(DecoderRequest);
            DecoderBuffer *pSampleBuffer = reinterpret_cast<DecoderBuffer *>(
                AlignUpDecoderFactoryPointer(reinterpret_cast<uintptr_t>(pMemory), 16u));
            pDecoder->muSourceBufferOffset =
                static_cast<u16>(reinterpret_cast<u8 *>(pSampleBuffer) - reinterpret_cast<u8 *>(pDecoder));

            pDecoder->mpAllocatedBlock = static_cast<f32 *>(pSystem->mpAllocator->Alloc(
                pDesc->muMaxBlockSize * numChannels * sizeof(f32), "Decoder block storage", 1, 128, 0));
            if (!pDecoder->mpAllocatedBlock)
            {
                pDecoder->Release();
                return 0;
            }

            pSampleBuffer->mpSystem = pSystem;
            pSampleBuffer->muSampleCursor = 0;
            pSampleBuffer->mucChannelCount = static_cast<u8>(numChannels);
            pSampleBuffer->mpData = static_cast<f32 *>(pDecoder->mpAllocatedBlock);
            pSampleBuffer->muStride = pDesc->muMaxBlockSize;
        }

        DecoderRequest *pRequests = reinterpret_cast<DecoderRequest *>(
            reinterpret_cast<u8 *>(pDecoder) + pDecoder->muRequestQueueOffset);
        for (int i = 0; i < pDecoder->mucRequestCount; ++i)
        {
            pRequests[i].mpFedData = 0;
            pRequests[i].miEndSample = 0;
        }
        return pDecoder;
    }

    pDecoder->Release();
    return 0;
}

} // namespace core
} // namespace audio
} // namespace rw
