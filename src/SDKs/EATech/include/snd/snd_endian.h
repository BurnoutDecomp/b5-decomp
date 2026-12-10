#ifndef SND_ENDIAN_H
#define SND_ENDIAN_H

// The audio library's ENDIAN helpers: the X360 audio PDB lists the class `ENDIAN` with the member templates CopyU,
// Reverse, Reverse2_2, Reverse2_4, Reverse4_4, Reverse4_8 and Reverse8_8, every one flagged `marked inline`, each
// `void (T&, U&)`: it reads a file field that the file stores as raw bytes (the PDB's CHUNK / WAVECCHUNK members are
// `char[N]`) into a T, in memory order (CopyU) or byte-reversed (Reverse), and the number pair names the byte counts of
// the destination and of the source field (Reverse4_8: the first four of the eight bytes of src, read backwards).
//
// The bytes pass through a buffer the size of the source field: ARTIST's callers (Snd9::mp3ParseStreamerChunk 0x82B81AF0)
// store each field's bytes into a stack slot as large as the field they read from (a 4-byte `char[4]` field and a 2-byte
// `char[2]` field share one slot at 0x50, the two reads of the 8-byte CHUNK header take the 8-byte slots 0x58 and 0x60),
// then load the T from the slot. The member bodies here are those readings for the byte counts the callers use.
class ENDIAN
{
public:
    // The first sizeof(T) bytes of src, in memory order.
    template <class T, class U>
    static inline void CopyU(T& dst, U& src)
    {
        // Only the two- and four-byte destinations the callers need are written out.
        typedef char lacSupportedSize[(sizeof(T) == 2 || sizeof(T) == 4) ? 1 : -1];
        unsigned char lacBytes[sizeof(U)];
        // Byte access to the source field (ARTIST loads it with lbz at 0x82B81C40..0x82B81C84, stores to the slot with stb).
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lacBytes[0] = lpSrc[0];
        lacBytes[1] = lpSrc[1];
        if (sizeof(T) == 4)
        {
            lacBytes[2] = lpSrc[2];
            lacBytes[3] = lpSrc[3];
        }
        // The T is loaded from the slot (ARTIST lwz / lhz 0x82B81C88, 0x82B81CB0).
        dst = *reinterpret_cast<T*>(lacBytes);
    }

    // The sizeof(T) bytes at the end of src, read backwards (src's last byte first).
    template <class T, class U>
    static inline void Reverse(T& dst, U& src)
    {
        typedef char lacSupportedSize[(sizeof(T) == 2 || sizeof(T) == 4) ? 1 : -1];
        unsigned char lacBytes[sizeof(U)];
        // Byte access to the source field (ARTIST loads it with lbz at 0x82B81C68..0x82B81C80, stores to the slot with stb).
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lacBytes[0] = lpSrc[sizeof(U) - 1];
        lacBytes[1] = lpSrc[sizeof(U) - 2];
        if (sizeof(T) == 4)
        {
            lacBytes[2] = lpSrc[sizeof(U) - 3];
            lacBytes[3] = lpSrc[sizeof(U) - 4];
        }
        // The T is loaded from the slot (ARTIST lwz / lhz 0x82B81C90, 0x82B81CB0).
        dst = *reinterpret_cast<T*>(lacBytes);
    }
};

#endif
