#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsPlayerVoice.h"

#include "rw/rwcore_structs.h"                                       // rw::ResourceDescriptor, rw::Resource, rw::IResourceAllocator
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"  // CgsResource::ResourceDescriptor (= rw::BaseResourceDescriptors<5>)

// Reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x826C2270
//   CgsSound::Playback::AemsPlayerVoice::operator new(size_t, Factory&, const VoiceSpec&)
//   (DWARF CgsAemsPlayerVoice.h:261). called by AemsFactory::DoCreateVoice.
//
// Placement new for the AEMS player voice: size the client block (fixed part from
// GetClientAllocationSize + a per-parameter/-slot tail), then allocate it through the
// Factory's Environment RenderWare allocator.
//
// X360 behaviour (asm):
//   op   = VoiceSpec::GetOutputParameterCount(spec)
//   pc   = VoiceSpec::GetParameterCount(spec)
//   v7   = lbz *(spec+0xC)                 == GetTailUnitCount()
//   in   = pc - op                          (input parameters)
//   sc   = VoiceSpec::GetSlotCount(spec)
//   tail = 20*(sc + in) + 12*(v7 + op)
//   cas  = GetClientAllocationSize(Factory, spec)
//   total = cas + tail
//   descriptor[0] = { total, 4 }; descriptor[1..4] = { 0, 1 }   (5-entry serialised)
//   return allocator->DoAllocate(descriptor, "AemsPlayerVoice").m_baseResources[0]

namespace CgsSound
{
namespace Playback
{
    void* AemsPlayerVoice::operator new(size_t /*auSize*/, Factory& arFactory, const VoiceSpec& arVoiceSpec)
    {
        const u32 lu32OutputParameterCount = arVoiceSpec.GetOutputParameterCount();
        const u32 lu32InputParameterCount  = arVoiceSpec.GetParameterCount() - lu32OutputParameterCount;
        const u32 lu32SendCount            = arVoiceSpec.GetSendCount();
        const u32 lu32SlotCount            = arVoiceSpec.GetSlotCount();

        // Native counterpart of ARTIST's 20*(slots+inputs)+12*(sends+outputs).
        // Slot contains three pointers on x64, so the console stride must not be
        // carried into the host allocation while Voice::Voice uses sizeof(Slot).
        const size_t luTailSize =
            sizeof(Slot) * lu32SlotCount +
            sizeof(InputParameter) * lu32InputParameterCount +
            sizeof(Send) * lu32SendCount +
            sizeof(OutputParameter) * lu32OutputParameterCount;

        // ARTIST 0x826C22DC..0x826C2344: the client size GetClientAllocationSize returns plus the tail, allocated through
        // the Environment's header-inline Allocate (DWARF CgsEnvironment.h:506): AllocateMemoryResource(size, 4, tag) over
        // the allocator at environment +0x30, which builds the five-entry descriptor ({size, 4}, then {0, 1} x 4) inline.
        return arFactory.GetEnvironment().Allocate(
            static_cast<u32>(GetClientAllocationSize(arFactory, arVoiceSpec) + luTailSize), 4, "AemsPlayerVoice");
    }
}
}
