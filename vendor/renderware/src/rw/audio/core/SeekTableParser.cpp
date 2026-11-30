#include "rw/audio/core/SeekTableParser.h"
#include "rw/audio/core/PackedTableReader.h"

namespace rw
{
namespace audio
{
namespace core
{

#if defined(_XBOX) && defined(_MSC_VER)
// ARTIST and the independent Xbox 360 SDK keep the same compact section walks.
#pragma optimize("s", on)
#endif
bool SeekTableParser::ParseChunkSection0(void *records, s32 targetSample)
{
    struct ChunkInfo
    {
        s32 chunkOffsetDelta;
        s32 seekOffsetDelta;
        s32 length;
        s32 flag;

        // Both Xbox 360 images call the SDK's unaligned row reader out of line.
        __declspec(noinline) void Read(void *data)
        {
            const u8 *source = static_cast<const u8 *>(data);
            u8 *dest = reinterpret_cast<u8 *>(this);
            dest[0] = source[0];
            dest[1] = source[1];
            dest[2] = source[2];
            dest[3] = source[3];
            dest[4] = source[4];
            dest[5] = source[5];
            dest[6] = source[6];
            dest[7] = source[7];
            dest[8] = source[8];
            dest[9] = source[9];
            dest[10] = source[10];
            dest[11] = source[11];
            dest[12] = source[12];
            dest[13] = source[13];
            dest[14] = source[14];
            dest[15] = source[15];
        }
    };

    s32 seekSample = targetSample - mLatency;
    if (seekSample <= 0)
        seekSample = 0;

    u8 *cursor = static_cast<u8 *>(records);
    ChunkInfo row;
    row.Read(cursor);

    const uintptr_t seekBase = reinterpret_cast<uintptr_t>(mpSeekData);
    u32 chunkOffset = 0;
    s32 seekOffset = 0;
    s32 sample = 0;
    bool unresolved = true;
    while (row.length >= 0)
    {
        const s32 flag = row.flag;
        if ((sample <= seekSample && seekSample < row.length + sample) || flag == 1)
        {
            s32 playerSkip = mLatency;
            const s32 inChunk = targetSample - sample;
            mStreamSkip = sample;
            mpSeekData = reinterpret_cast<void *>(seekBase + seekOffset);
            if (inChunk < playerSkip)
                playerSkip = inChunk;
            mPlayerSkip = playerSkip;
            mChunkOffset = chunkOffset;
            mDecoderSkip = targetSample - playerSkip - sample;
            mIsNewFeedChunk = flag == 1;
        }
        sample += row.length;
        if (targetSample < sample)
        {
            unresolved = false;
            break;
        }
        chunkOffset += row.chunkOffsetDelta;
        seekOffset += row.seekOffsetDelta;
        cursor += sizeof(ChunkInfo);
        row.Read(cursor);
    }
    return unresolved;
}

bool SeekTableParser::ParseChunkSection1(void *tableData, s32 targetSample)
{
    struct ChunkInfo
    {
        enum Column
        {
            CHUNK_OFFSET,
            SEEK_OFFSET,
            LENGTH,
            FLAG,
            COLUMN_COUNT
        };
        s32 values[COLUMN_COUNT];

        void Read(PackedTableReader *reader)
        {
            reader->UnpackNextRow(values);
        }
    };

    s32 seekSample = targetSample - mLatency;
    if (seekSample <= 0)
        seekSample = 0;
    PackedTableReader reader(static_cast<u8 *>(tableData));
    ChunkInfo row;
    row.Read(&reader);

    const uintptr_t seekBase = reinterpret_cast<uintptr_t>(mpSeekData);
    u32 chunkOffset = 0;
    s32 seekOffset = 0;
    s32 sample = 0;
    bool unresolved = true;

    while (row.values[ChunkInfo::LENGTH] >= 0)
    {
        const s32 flag = row.values[ChunkInfo::FLAG];
        if ((sample <= seekSample && seekSample < row.values[ChunkInfo::LENGTH] + sample) || flag == 1)
        {
            s32 playerSkip = mLatency;
            const s32 inChunk = targetSample - sample;
            mStreamSkip = sample;
            mpSeekData = reinterpret_cast<void *>(seekBase + seekOffset);
            if (inChunk < playerSkip)
                playerSkip = inChunk;
            mPlayerSkip = playerSkip;
            mChunkOffset = chunkOffset;
            mDecoderSkip = targetSample - playerSkip - sample;
            mIsNewFeedChunk = flag == 1;
        }
        sample += row.values[ChunkInfo::LENGTH];
        if (targetSample < sample)
        {
            unresolved = false;
            break;
        }
        chunkOffset += row.values[ChunkInfo::CHUNK_OFFSET];
        seekOffset += row.values[ChunkInfo::SEEK_OFFSET];
        row.Read(&reader);
    }
    return unresolved;
}

bool SeekTableParser::ParseHeader0(void *seekData, s32 targetSample)
{
    u8 *base = static_cast<u8 *>(seekData);
    u8 *cursor = base + 1;
    const u8 version = *cursor++;
    mSeekDataVersion = version;
    const u32 section = (static_cast<s8>(version) >> 4) & 0xFF;

    u16 latency;
    u8 *latencyBytes = reinterpret_cast<u8 *>(&latency);
    latencyBytes[0] = cursor[0];
    latencyBytes[1] = cursor[1];
    cursor += sizeof(latency);
    mLatency = latency;

    u32 offset;
    u8 *offsetBytes = reinterpret_cast<u8 *>(&offset);
    offsetBytes[0] = cursor[0];
    offsetBytes[1] = cursor[1];
    offsetBytes[2] = cursor[2];
    offsetBytes[3] = cursor[3];
    cursor += sizeof(offset);
    mpSeekData = offset ? base + offset : 0;

    switch (section)
    {
        case 0:
            return ParseChunkSection0(cursor, targetSample);
        case 1:
            return ParseChunkSection1(cursor, targetSample);
        default:
            return false;
    }
}

void SeekTableParser::Parse(void *seekData, s32 targetSample)
{
    bool unresolved;
    switch (*static_cast<const u8 *>(seekData))
    {
        case 0:
            unresolved = ParseHeader0(seekData, targetSample);
            break;
        default:
            unresolved = true;
            break;
    }

    if (unresolved)
    {
        mpSeekData = 0;
        mStreamSkip = 0;
        mDecoderSkip = 0;
        mChunkOffset = 0;
        mSeekDataVersion = 0;
    }
}

} // namespace core
} // namespace audio
} // namespace rw
