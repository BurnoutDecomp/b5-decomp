#include "BrnNetworkPlayerInfoData.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::PlayerInfoData::`scalar deleting destructor'  @ 0x8255EA38
//
// Stores the base chain's vptr (off_8207C88C) at this+0 then conditionally calls
// operator delete: compiler-generated from the implicit virtual destructor.

namespace BrnNetwork
{
    // Chain to the platform prepare; true on success.
    bool PlayerInfoData::Prepare()
    {
        if (!CgsNetwork::ServerInterfacePlayerInfoDataX360::Prepare())
        {
            return false;
        }
        return true;
    }

    // The record replicates nothing of its own: an empty pattern and no data (the console slots
    // are the shared empty-string / zero bodies).
    const char* PlayerInfoData::GetPattern() const
    {
        return "";
    }

    u32 PlayerInfoData::GetDataSize() const
    {
        return 0;
    }

    void* PlayerInfoData::GetData()
    {
        return 0;
    }

    const void* PlayerInfoData::GetData() const
    {
        return 0;
    }
}
