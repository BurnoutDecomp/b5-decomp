#ifndef SND_ENDIAN_H
#define SND_ENDIAN_H

// The audio library's ENDIAN helpers: the X360 audio PDB lists the class `ENDIAN` with the member templates CopyU,
// Reverse, Reverse2_2, Reverse2_4, Reverse4_4, Reverse4_8 and Reverse8_8, every one flagged `marked inline`, each
// `void (T&, U&)`: it reads a file field that the file stores as raw bytes (the PDB's CHUNK / WAVECCHUNK members are
// `char[N]`) into a T, in memory order (CopyU) or byte-reversed (Reverse), and the number pair names the byte counts of
// the destination and of the source field (Reverse4_8: the first four of the eight bytes of src, read backwards).
//
// Two readings of the number-less forms show in ARTIST:
// - mp3ParseStreamerChunk 0x82B81AF0 stores each field's bytes into a stack slot as large as the field it reads from (a
//   4-byte `char[4]` field and a 2-byte `char[2]` field share one slot at 0x50, the two reads of the 8-byte CHUNK header
//   take the 8-byte slots 0x58 and 0x60), directly at sp+slot, then loads the T from the slot (CopyU4 and the numbered
//   forms below).
// - wavePlayMem 0x82B84868 (and wavePlayFile 0x82B84290) store the bytes of "fmt " fields through a slot's address
//   register (`addi r11,r1,0x58 ; stb r7,0(r11) ; stb r5,1(r11) ...`, 0x82B84978..0x82B849D0): the shape of a counted
//   byte-copy loop over sizeof(T) that the XDK unrolls after its store-to-load forwarding pass, so the later byte reads
//   of the slot (lbz 0x59(r1) ...) are real loads. That is CopyU (and not a straight-line body: the straight-line form
//   is forwarded through registers, wavePlayMem 78.5 and 1,612 B against ARTIST's 1,728 B; the loop gives 1,728 B).
//
// The plain `Reverse` is the other reading ARTIST shows: wavePlayMem 0x82B84868 copies each field of the "fmt " chunk into
// a local slot, then writes the state's member one byte at a time from that slot, last byte first (0x82B849D8..0x82B84A04:
// lbz from the slot, stb into the member); the destination is not loaded back as one word there.
class ENDIAN
{
public:
    // The first sizeof(T) bytes of src, in memory order, as a byte loop (the PDB's out-of-line copy of CopyU<unsigned long,
    // unsigned long> is four lbz / stb; ARTIST's wavePlayMem 0x82B84978..0x82B849D0 stores through the slot's address register).
    template <class T, class U>
    static inline void CopyU(T& dst, U& src)
    {
        // Only the two- and four-byte destinations the callers need are written out.
        typedef char lacSupportedSize[(sizeof(T) == 2 || sizeof(T) == 4) ? 1 : -1];
        // Byte access to both fields (ARTIST lbz from the chunk, stb into the slot: 0x82B84974..0x82B84998, 0x82B849A0..0x82B849D0).
        unsigned char* lpDst = reinterpret_cast<unsigned char*>(&dst);
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        for (int liIndex = 0; liIndex < static_cast<int>(sizeof(T)); ++liIndex)
            lpDst[liIndex] = lpSrc[liIndex];
    }

    // The first four bytes of a four- or eight-byte source (a format tag, a CHUNK) in memory order, through a buffer of the source's size
    // (mp3ParseStreamerChunk's riff type and chunk id, ARTIST 0x82B81BE8..0x82B81C14 and 0x82B81C40..0x82B81C64: lbz from the header, stb into the slot, lwz back).
    // PROVISIONAL NAME: no DWARF/PS3/SDK/PDB name found; ARTIST 0x82B81BE8 / 0x82B81C40. The X360 audio PDB lists CopyU and
    // the Reverse* forms only. The shape is the evidence: ARTIST's mp3ParseStreamerChunk reads these fields in memory order
    // (not reversed) through a stack slot as large as the SOURCE field (the 8-byte CHUNK header takes an 8-byte slot, a
    // 4-byte tag a 4-byte one), storing the first four bytes with stb straight to sp+slot and loading the T back with one lwz;
    // CopyU's counted byte loop (the form wavePlayMem uses) does not produce that, and Reverse4_8 is the same form with the
    // bytes read backwards, so this is its non-reversing sibling. Replace the name if the PDB's member for it turns up.
    template <class T, class U>
    static inline void CopyU4(T& dst, U& src)
    {
        typedef char lacSupportedSize[(sizeof(T) == 4 && (sizeof(U) == 4 || sizeof(U) == 8)) ? 1 : -1];
        unsigned char lacBytes[sizeof(U)];
        // Byte access to the source field (ARTIST loads it with lbz at 0x82B81C40..0x82B81C64, stores to the slot with stb).
        const unsigned char* lpSrc = reinterpret_cast<const unsigned char*>(&src);
        lacBytes[0] = lpSrc[0];
        lacBytes[1] = lpSrc[1];
        lacBytes[2] = lpSrc[2];
        lacBytes[3] = lpSrc[3];
        // The T is loaded from the slot (ARTIST lwz 0x82B81C88).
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

    // endian.h:337. Puts src into a big-endian field; on this big-endian console that is the plain byte copy. The X360 audio
    // PDB lists it beside CopyU, and DWARF names it under SndPlayer1's SubmitChunk (ARTIST 0x82BA458C..0x82BA4608: lbz from
    // the chunk header, stb into the local's slot). It picks the width by sizeof: the eight-byte arm is never taken there,
    // but it is why ARTIST gives each of the two int locals an eight-byte slot (0x50 and 0x58).
    template <class T, class U>
    static inline void PutUB(T& dst, U& src)
    {
        if (sizeof(T) == 2)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[0];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[1];
        }
        else if (sizeof(T) == 4)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[0];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[1];
            reinterpret_cast<unsigned char*>(&dst)[2] = reinterpret_cast<const unsigned char*>(&src)[2];
            reinterpret_cast<unsigned char*>(&dst)[3] = reinterpret_cast<const unsigned char*>(&src)[3];
        }
        else if (sizeof(T) == 8)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[0];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[1];
            reinterpret_cast<unsigned char*>(&dst)[2] = reinterpret_cast<const unsigned char*>(&src)[2];
            reinterpret_cast<unsigned char*>(&dst)[3] = reinterpret_cast<const unsigned char*>(&src)[3];
            reinterpret_cast<unsigned char*>(&dst)[4] = reinterpret_cast<const unsigned char*>(&src)[4];
            reinterpret_cast<unsigned char*>(&dst)[5] = reinterpret_cast<const unsigned char*>(&src)[5];
            reinterpret_cast<unsigned char*>(&dst)[6] = reinterpret_cast<const unsigned char*>(&src)[6];
            reinterpret_cast<unsigned char*>(&dst)[7] = reinterpret_cast<const unsigned char*>(&src)[7];
        }
    }

    // endian.h:360. Puts src into a little-endian field: the same with the bytes read backwards. It picks the width by sizeof as
    // PutUB does (ARTIST's wavePlayMem 0x82B84868 gives each of its two- and four-byte locals an eight-byte slot, 0x50 and 0x58).
    template <class T, class U>
    static inline void PutUL(T& dst, U& src)
    {
        if (sizeof(T) == 2)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[1];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[0];
        }
        else if (sizeof(T) == 4)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[3];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[2];
            reinterpret_cast<unsigned char*>(&dst)[2] = reinterpret_cast<const unsigned char*>(&src)[1];
            reinterpret_cast<unsigned char*>(&dst)[3] = reinterpret_cast<const unsigned char*>(&src)[0];
        }
        else if (sizeof(T) == 8)
        {
            reinterpret_cast<unsigned char*>(&dst)[0] = reinterpret_cast<const unsigned char*>(&src)[7];
            reinterpret_cast<unsigned char*>(&dst)[1] = reinterpret_cast<const unsigned char*>(&src)[6];
            reinterpret_cast<unsigned char*>(&dst)[2] = reinterpret_cast<const unsigned char*>(&src)[5];
            reinterpret_cast<unsigned char*>(&dst)[3] = reinterpret_cast<const unsigned char*>(&src)[4];
            reinterpret_cast<unsigned char*>(&dst)[4] = reinterpret_cast<const unsigned char*>(&src)[3];
            reinterpret_cast<unsigned char*>(&dst)[5] = reinterpret_cast<const unsigned char*>(&src)[2];
            reinterpret_cast<unsigned char*>(&dst)[6] = reinterpret_cast<const unsigned char*>(&src)[1];
            reinterpret_cast<unsigned char*>(&dst)[7] = reinterpret_cast<const unsigned char*>(&src)[0];
        }
    }
};

#endif
