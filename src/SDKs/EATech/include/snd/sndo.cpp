// ============================================================================
// SDKs/EATech/include/snd/sndo.cpp
//
// Out-of-line definitions for the minimal Snd9 sndo.h surface:
//   - Snd9::IAemsSamplePlayer::~IAemsSamplePlayer  (base scalar-deleting dtor)
//       reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82681950
//   - Snd9::AemsPlayerInputAccessor::GetValueByType
//       reconstructed from BURNOUT_X360_ARTIST.XEX @ 0x82B6FE00
//
// Cited by X360 address only -- no reference-source provenance.
// ============================================================================

#include "SDKs/EATech/include/snd/sndo.h"

namespace Snd9
{
    int AemsPlayerInputAccessor::GetType(unsigned int index) const
    {
        return static_cast<const AemsDef::PLAYERINPUTSTATE*>(mInputStates)[index].settings.type;
    }

    int AemsPlayerInputAccessor::GetValue(unsigned int index) const
    {
        return static_cast<const AemsDef::PLAYERINPUTSTATE*>(mInputStates)[index].value;
    }

    bool AemsPlayerInputAccessor::IsConnected(unsigned int type) const
    {
        if (mNumInputs && mInputStates)
        {
            for (unsigned int luInput = 0; luInput < mNumInputs; ++luInput)
            {
                if (GetType(luInput) == type)
                    return true;
            }
        }
        return false;
    }

    // 0x82B6FE00 (92 B, the only member ARTIST keeps out of line; GetType and GetValue are inlined into it).
    int AemsPlayerInputAccessor::GetValueByType(unsigned int type) const
    {
        if (mNumInputs && mInputStates)
        {
            for (unsigned int luInput = 0; luInput < mNumInputs; ++luInput)
            {
                if (GetType(luInput) == type)
                    return GetValue(luInput);
            }
        }
        return 0;
    }
} // namespace Snd9
