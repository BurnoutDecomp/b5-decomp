#pragma once

#include "types.hpp"

namespace rw
{
namespace audio
{
namespace core
{

class SeekTableParser
{
public:
    void Parse(void *seekData, s32 targetSample);
    s32 GetStreamSkip() { return mStreamSkip; }
    s32 GetDecoderSkip() { return mDecoderSkip; }
    s32 GetPlayerSkip() { return mPlayerSkip; }
    u32 GetChunkOffset() { return mChunkOffset; }
    bool IsNewFeedChunk() { return mIsNewFeedChunk; }
    void *GetSeekData() { return mpSeekData; }
    s32 GetSeekDataVersion() { return mSeekDataVersion; }

private:
    bool ParseHeader0(void *seekData, s32 targetSample);
    bool ParseChunkSection0(void *records, s32 targetSample);
    bool ParseChunkSection1(void *tableData, s32 targetSample);

    void *mpSeekData;
    s32 mStreamSkip;
    s32 mDecoderSkip;
    s32 mPlayerSkip;
    u32 mChunkOffset;
    s32 mSeekDataVersion;
    s32 mLatency;
    bool mIsNewFeedChunk;
};

} // namespace core
} // namespace audio
} // namespace rw
