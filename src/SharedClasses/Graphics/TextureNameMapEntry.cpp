#include "SharedClasses/Graphics/TextureNameMapResourceType.h"

#include <cctype>   // std::tolower (X360 calls libc tolower @ each byte)
#include <cstring>

// BrnParticle::TextureNameMap::Entry::HashString  @ 0x82277CD0
// Reconstructed from BURNOUT_X360_ARTIST.XEX. Case-insensitive FNV-1a over the string's
// characters: it first walks to the NUL to measure the length, then folds every real
// character (excluding the terminator) — each lowercased via tolower — into the running
// hash with the FNV offset basis 0x811C9DC5 and prime 0x01000193. Empty string returns
// the bare offset basis (the fold loop is skipped). Callers (AcquireTexture /
// TextureRegister / LoadFXBundle) precompute Lion texture-name hashes with this.
namespace BrnParticle
{
    u32 TextureNameMap::Entry::HashString( const char* lpString )
    {
        u32 uHash = 0x811C9DC5u; // ARTIST 0x82277CE0 and 0x82277CE8.
        const u32 uLengthOfString = std::strlen(lpString);
        for (u32 uByte = 0; uByte < uLengthOfString; ++uByte)
        {
            // ARTIST 0x82277D24-0x82277D2C passes a signed char to
            // tolower and takes its low byte. The prime is at 0x82277D18/1C.
            uHash = 0x01000193u * (static_cast<u8>(std::tolower(lpString[uByte])) ^ uHash);
        }

        return uHash;
    }
}
