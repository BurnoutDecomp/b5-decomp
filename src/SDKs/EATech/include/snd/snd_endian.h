#ifndef SND_ENDIAN_H
#define SND_ENDIAN_H

// The audio library's ENDIAN helpers: the X360 audio PDB lists the class `ENDIAN` with the member templates CopyU,
// Reverse, Reverse2_2, Reverse2_4, Reverse4_4, Reverse4_8 and Reverse8_8, every one flagged `marked inline`, each
// `void (T&, U&)`: it reads a file field that the file stores as raw bytes (the PDB's CHUNK / WAVECCHUNK members are
// `char[N]`) into a T, in memory order (CopyU) or byte-reversed (Reverse), and the number pair names the byte counts of
// the destination and of the source field (Reverse4_8: the first four of the eight bytes of src, read backwards).
//
// The bytes pass through a buffer the size of the source field in CopyU and the numbered forms: ARTIST's callers
// (Snd9::mp3ParseStreamerChunk 0x82B81AF0) store each field's bytes into a stack slot as large as the field they read from
// (a 4-byte `char[4]` field and a 2-byte `char[2]` field share one slot at 0x50, the two reads of the 8-byte CHUNK header
// take the 8-byte slots 0x58 and 0x60), then load the T from the slot. The member bodies here are those readings for the
// byte counts the callers use.
//
// The plain `Reverse` is the other reading ARTIST shows: wavePlayMem 0x82B84868 copies each field of the "fmt " chunk into
// a local slot, then writes the state's member one byte at a time from that slot, last byte first (0x82B849D8..0x82B84A04:
// lbz from the slot, stb into the member); the destination is not loaded back as one word there.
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

    // The bytes of src in memory order into dst, one byte at a time: the big-endian AIFF fields, which need no reversal
    // (aiffPlayMem 0x82B832E0..0x82B83310: lbz from the local's slot, stb into the member, first byte first).
    template <class T, class U>
    static inline void Copy(T& dst, U& src)
    {
        typedef char lacSupportedSize[(sizeof(T) == 2 || sizeof(T) == 4) ? 1 : -1];
        // Byte access to both fields (ARTIST lbz from the local's slot at 0x82B832DC / 0x82B832E8, stb into the member at
        // 0x82B832E0 / 0x82B832FC).
        unsigned char* lpDst = reinterpret_cast<unsigned char*>(&dst);
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lpDst[0] = lpSrc[0];
        lpDst[1] = lpSrc[1];
        if (sizeof(T) == 4)
        {
            lpDst[2] = lpSrc[2];
            lpDst[3] = lpSrc[3];
        }
    }

    // The bytes of src read backwards into dst, one byte at a time (wavePlayMem 0x82B849D8..0x82B84A04).
    template <class T, class U>
    static inline void Reverse(T& dst, U& src)
    {
        typedef char lacSupportedSize[(sizeof(T) == 2 || sizeof(T) == 4) ? 1 : -1];
        // Byte access to both fields: ARTIST loads each source byte with lbz from the local's slot and stores it with stb
        // into the member (0x82B849D8..0x82B84A04).
        unsigned char* lpDst = reinterpret_cast<unsigned char*>(&dst);
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lpDst[0] = lpSrc[sizeof(U) - 1];
        lpDst[1] = lpSrc[sizeof(U) - 2];
        if (sizeof(T) == 4)
        {
            lpDst[2] = lpSrc[sizeof(U) - 3];
            lpDst[3] = lpSrc[sizeof(U) - 4];
        }
    }

    // The first sizeof(T) bytes of an eight-byte source (a CHUNK: id then size) read backwards, through a buffer of the
    // source's size, loaded as one T (mp3ParseStreamerChunk's chunk size, ARTIST 0x82B81C68..0x82B81C90).
    template <class T, class U>
    static inline void Reverse4_8(T& dst, U& src)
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
        // The T is loaded from the slot (ARTIST lwz 0x82B81C90).
        dst = *reinterpret_cast<T*>(lacBytes);
    }

    // A two-byte source read backwards (the format tag, ARTIST 0x82B81CA0..0x82B81CB0), buffered the same way.
    template <class T, class U>
    static inline void Reverse2_2(T& dst, U& src)
    {
        typedef char lacSupportedSize[(sizeof(T) == 2 && sizeof(U) == 2) ? 1 : -1];
        unsigned char lacBytes[sizeof(U)];
        // Byte access to the source field (ARTIST lbz 9(r11), 8(r11) at 0x82B81CA0 / 0x82B81CA8, stb into the slot).
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lacBytes[0] = lpSrc[1];
        lacBytes[1] = lpSrc[0];
        // The T is loaded from the slot (ARTIST lhz 0x82B81CB0).
        dst = *reinterpret_cast<T*>(lacBytes);
    }
};

#endif
