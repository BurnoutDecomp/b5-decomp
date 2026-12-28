#pragma once

// Snd::CEALayer3: the SND API's EALayer3 decoder core over one mono or stereo stream (sizeof 0x1BC; layout, names and
// signatures from the X360 audio PDB). Its bit readers are the twins of rw::audio::core::EALayer3Core's.

#include "CMpegLayer3Base.h"
#include "sndmix.h" // CODANew, CODADelete

namespace Snd
{

// The frame's side information a decoder keeps on its stack while decoding (PDB sizeof 0x0C, both).
struct Layer3SideInfo
{
    u32 mainDataBegin;         // +0x00
    struct
    {
        u8 scfsi[4];
    } ch[2];                   // +0x04
};

struct Layer3Temp
{
    Layer3SideInfo sideInfo;   // +0x00
};

class CEALayer3 : public CMpegLayer3Base
{
public:
    CEALayer3()
    {
        mpDecodedFrame = 0;
    }
    // ARTIST 0x82B80AF8
    virtual ~CEALayer3();

    // ARTIST 0x82B76458
    virtual s32 ProcessHeader(u32 hdr);
    // ARTIST 0x82B76520
    virtual s32 Open(void *mybuf, s32 filesize);
    // ARTIST 0x82B7EB98
    virtual s32 Decode();

protected:
    // PDB: LoadBitRegister and sNumSfbBlock are CMpegBase's, slen is CMpegLayer3Base's; they stay here until those headers
    // take them.
    static const char slen[2][16];           // ARTIST 0x8214D698
    static const u8 sNumSfbBlock[6][3][4];   // ARTIST 0x8214D6B8

    // Refill the accumulator to at least 24 bits (inlined in GetSideInfo 0x82B74D40).
    void LoadBitRegister()
    {
        while (miBitsAvailable < 24)
        {
            muBitBuffer |= static_cast<u32>(*mpBitPointer++) << (24 - miBitsAvailable);
            miBitsAvailable += 8;
        }
    }

    // Inlined everywhere in ARTIST: a zero length reads nothing. Returns int here (PDB; no 16-bit truncation at 0x82B752CC).
    s32 GetBitsSafely(s32 n)
    {
        if (n == 0)
            return 0;
        else
            return GetBits(n);
    }

    // ARTIST 0x82B74D40
    bool GetSideInfo(u32 gr);
    // ARTIST 0x82B75230
    void GetScaleFactors(s32 ch, s32 gr);
    // ARTIST 0x82B75B18
    void GetLsfScaleData(s32 ch, s32 gr, u8 *scaleFacBuf);
    // ARTIST 0x82B75DA8
    void GetLsfScaleFactors(s32 ch, s32 gr);

    // ARTIST 0x82B75F28
    void DecodeHuffman(s32 ch, s32 gr, f32 *output, s32 part2_start);
    // ARTIST 0x82B7E7A8
    s32 DecodeMono(f32 *pOutputSamples);
    // ARTIST 0x82B7E958
    s32 DecodeStereo(f32 *pOutputSamples);

public:
    f32 *mpDecodedFrame;                     // +0x1B8
};

// The sample decoder over it: whole blocks in, any number of frames out (PDB sizeof 0x1D8).
class CEALayer3DecF
{
public:
    static void *operator new(size_t size) { return CODANew(size); }
    static void operator delete(void *ptr) { CODADelete(ptr); }

    CEALayer3DecF()
    {
        Reset();
    }

    s32 Feed(void *pSampleData, s32, s32 numSamples)
    {
        if (mMaxSamples >= 0)
        {
            if (mMaxSamples > 0)
                return -1;
        }
        else if (mInputSize > 0)
        {
            return -1;
        }

        mInputData = static_cast<u8 *>(pSampleData);
        mMaxSamples = numSamples;
        mInputSize = 0x7FFFFFFF;
        mDecodedCount = 0;
        return 0;
    }

    // ARTIST 0x82B803E0
    s32 Decode(f32 **pDstBuf, s32 numSamples);

    void Reset()
    {
        mInputSize = 0;
        mMaxSamples = 0;
        mDecodedCount = 0;
        mReset = true;
    }

private:
    CEALayer3 mDecoder;                      // +0x000
    u8 *mInputData;                          // +0x1BC
    s32 mInputSize;                          // +0x1C0
    s32 mMaxSamples;                         // +0x1C4
    s32 mDecodedCount;                       // +0x1C8
    s32 mDecodedStart;                       // +0x1CC
    s32 mLatency;                            // +0x1D0
    bool mReset;                             // +0x1D4
};

} // namespace Snd
