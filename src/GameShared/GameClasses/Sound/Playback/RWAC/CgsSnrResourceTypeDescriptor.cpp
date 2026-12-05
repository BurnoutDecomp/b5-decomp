#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsSnrResourceType.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsSnr.h"
#include "rw/rwcore_structs.h"

// ARTIST 826C21B0; DWARF CgsSnrResourceType.cpp:78 / :81 names `lpSnr` and the result `lSerialSnrDescriptor`: the
// 8-byte header descriptor, to which the Snr data's descriptor (a temporary, (miSnrSize, 1)) is added through the
// out-of-line rw::BaseResourceDescriptors<5>::operator+= (0x826C2238 -> 0x8268D9F8). A named local keeps no entry-0
// seed stores (0x826C21E0..0x826C21F8 seed entries 1..4 only).
CgsResource::ResourceDescriptor CgsResource::SnrResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
{
    const CgsSound::Playback::Snr* lpSnr = static_cast<const CgsSound::Playback::Snr*>(lpResource);
    CgsResource::ResourceDescriptor lSerialSnrDescriptor(8, 1);
    lSerialSnrDescriptor += CgsResource::ResourceDescriptor(lpSnr->miSnrSize, 1);
    return lSerialSnrDescriptor;
}
