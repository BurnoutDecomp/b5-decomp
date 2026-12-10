#include "GameSource/Effects/Particles/BrnParticleDescription.h"

#include <cctype>   // std::tolower (X360 calls libc tolower @ each byte)
#include <cstring>

// Out-of-line body for BrnParticle::ParticleDescription::HashString.
//
// Reconstructed store-for-store from the X360 ARTIST asm at 0x82276FF8. Case-insensitive
// FNV-1a over the string's characters: walk to the NUL to measure the length, then fold
// every real character (excluding the terminator) -- each lowercased via tolower -- into
// the running hash with the FNV offset basis 0x811C9DC5 and prime 0x01000193. An empty
// string returns the bare offset basis (the `if ( v2 - a1 != 1 )` guard skips the fold).
// Identical to BrnParticle::TextureNameMap::Entry::HashString (sibling Lion name key).

namespace BrnParticle
{
    u32 ParticleDescription::HashString(const char* lpString)
    {
        // ARTIST 0x82277008..0x82277010 loads the FNV-1a offset basis.
        u32 uHash = 0x811C9DC5u;
        const u32 uLengthOfString = std::strlen(lpString);
        for (u32 uByte = 0; uByte < uLengthOfString; ++uByte)
        {
            // ARTIST 0x82277040..0x82277064 masks the lowercased byte and multiplies by the FNV prime.
            uHash = 0x01000193u * (static_cast<u8>(std::tolower(lpString[uByte])) ^ uHash);
        }
        return uHash;
    }
}
