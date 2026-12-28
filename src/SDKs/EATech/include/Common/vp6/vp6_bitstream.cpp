// On2 VP6 decoder: the raw header bit reader and the frame header (ARTIST 0x82B5AC48-0x82B5AF94).

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

extern "C"
{

void InitHeaderBuffer(HEADER_BUFFER* Header, const unsigned char* Buffer)
{
    Header->buffer = Buffer;
    Header->value = Vp6ReadBigEndian32(Buffer);
    Header->bits_available = 32;
    Header->pos = 4;
}

// Read BitsToRead (up to 32) bits, most significant first.
unsigned int ReadHeaderBits(HEADER_BUFFER* Header, unsigned int BitsToRead)
{
    unsigned int Pos = Header->pos;
    const unsigned char* Buffer = Header->buffer + Pos;
    unsigned int BitsAvailable = Header->bits_available;
    unsigned int Value = Header->value;
    unsigned int HighBits = 0;

    if (BitsAvailable < BitsToRead)
    {
        // Take what is left of the current word, then continue in the next one.
        BitsToRead -= BitsAvailable;
        HighBits = (Value >> (32 - BitsAvailable)) << BitsToRead;
        Value = Vp6ReadBigEndian32(Buffer);
        Pos += 4;
        BitsAvailable = 32;
    }

    Header->pos = Pos;
    Header->bits_available = BitsAvailable - BitsToRead;
    Header->value = Value << BitsToRead;
    return HighBits | (Value >> (32 - BitsToRead));
}

// Parse the frame header: frame type, quantiser and partition offset from the raw bits; on a key
// frame the picture size (re-initialising the instance when it changed), otherwise the golden-frame
// refresh flag; then whether the coefficients are Huffman coded.
static int VP6_LoadFrameHeader(PB_INSTANCE* pbi)
{
    HEADER_BUFFER* lpHeader = &pbi->HeaderBits;

    pbi->FrameType = static_cast<unsigned char>(ReadHeaderBits(lpHeader, 1));
    const unsigned char lucQIndex = static_cast<unsigned char>(ReadHeaderBits(lpHeader, 6));
    pbi->MultiStream = static_cast<unsigned char>(ReadHeaderBits(lpHeader, 1));

    if (pbi->FrameType == 0)
    {
        ReadHeaderBits(lpHeader, 5);   // codec version
        ReadHeaderBits(lpHeader, 2);   // profile
        pbi->Configuration.Interlaced = static_cast<unsigned char>(ReadHeaderBits(lpHeader, 1));

        VP6_StartDecode(&pbi->br, lpHeader->buffer + 4);
        pbi->Buff2Offset = ReadHeaderBits(lpHeader, 16);

        const unsigned int luVFragments = static_cast<unsigned char>(VP6_ReadBits(&pbi->br, 8)) * 2;
        const unsigned int luHFragments = static_cast<unsigned char>(VP6_ReadBits(&pbi->br, 8)) * 2;

        // Displayed size and scaling mode: not used by this decoder.
        VP6_ReadBits(&pbi->br, 8);
        VP6_ReadBits(&pbi->br, 8);
        VP6_ReadBits(&pbi->br, 2);

        if (luVFragments != pbi->VFragments || luHFragments != pbi->HFragments)
        {
            pbi->Configuration.VideoFrameWidth = luHFragments << 3;
            pbi->Configuration.VideoFrameHeight = luVFragments << 3;
            VP6_InitFrameDetails(pbi);
        }
    }
    else
    {
        VP6_StartDecode(&pbi->br, lpHeader->buffer + 3);
        pbi->Buff2Offset = ReadHeaderBits(lpHeader, 16);
        pbi->RefreshGoldenFrame = VP6_DecodeBool(&pbi->br, 128);
    }

    pbi->UseHuffman = VP6_DecodeBool(&pbi->br, 128);

    pbi->quantizer->FrameQIndex = lucQIndex;
    pbi->quantizer->ThisFrameQuantizerValue = VP6_QThreshTable[lucQIndex];
    VP6_UpdateQ(pbi->quantizer);
    return 1;
}

int VP6_LoadFrame(PB_INSTANCE* pbi)
{
    int liResult = 1;
    if (!VP6_LoadFrameHeader(pbi))
        liResult = 0;
    return liResult;
}

void VP6_DMachineSpecificConfig(void)
{
    VP6_BuildQuantIndex = VP6_BuildQuantIndex_Generic;
}

// This target has no processor state to restore after the vector kernels.
void ClearSysState_C(void)
{
}

void UtilMachineSpecificConfig(void)
{
    ClearSysState = ClearSysState_C;
    FilterBlockBil_8 = FilterBlockBil_8_C;
    SubtractBlock = SubtractBlock_C;
}

}
