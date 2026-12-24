#pragma once

// =====================================================================================
// rw::audio::core::PackedTableReader -- reads one row at a time out of a packed table by
// pulling the next value from each of its four columns, which share one byte cursor.
//
// Names, member types and signatures: the X360 audio PDB. Behaviour: ARTIST UnpackNextRow
// 0x82B6DC68 and the constructor and Init inlined in SeekTableParser::ParseChunkSection1
// (0x82B6E934..0x82B6E984).
// =====================================================================================

#include "types.hpp"                          // s32
#include "rw/audio/core/PackedColumnReader.h" // PackedColumnReader
#include "rw/audio/core/Unpack0.h"            // Unpack0::UnpackInt32

namespace rw
{
namespace audio
{
namespace core
{

class PackedTableReader
{
public:
    PackedTableReader() : mpPackedTableData(0) {}

    // Seat the shared cursor and point the columns at it. (The columns hold this table's
    // address: do not copy a live PackedTableReader.)
    void Init(int /*columns*/, void *pData)
    {
        mpPackedTableData = static_cast<char *>(pData);
        mColumn[0].Init(this);
        mColumn[1].Init(this);
        mColumn[2].Init(this);
        mColumn[3].Init(this);
    }

    void UnpackNextRow(s32 *pColumnData);

    char *mpPackedTableData; // +0x00

private:
    static const int mNumColumns = 4;
    PackedColumnReader mColumn[mNumColumns]; // +0x04, stride 0x10
};

inline void PackedTableReader::UnpackNextRow(s32 *pColumnData)
{
    pColumnData[0] = mColumn[0].GetNextValue();
    pColumnData[1] = mColumn[1].GetNextValue();
    pColumnData[2] = mColumn[2].GetNextValue();
    pColumnData[3] = mColumn[3].GetNextValue();
}

inline void PackedColumnReader::ReadRunInfo()
{
    int symbol;
    const int size = Unpack0::UnpackInt32(mpTable->mpPackedTableData, &symbol);
    mpTable->mpPackedTableData += size;
    mRunLengthRemaining = symbol + 1;
    mIsLikeRun = true;
    if (symbol < 0)
    {
        mIsLikeRun = false;
        mRunLengthRemaining = 1 - symbol;
    }
}

inline void PackedColumnReader::ReadSymbol()
{
    int symbol;
    const int size = Unpack0::UnpackInt32(mpTable->mpPackedTableData, &symbol);
    mpTable->mpPackedTableData += size;
    mPrevSymbol += symbol;
}

inline s32 PackedColumnReader::GetNextValue()
{
    if (mRunLengthRemaining <= 0)
    {
        ReadRunInfo();
        if (mIsLikeRun)
            ReadSymbol();
    }
    if (!mIsLikeRun)
        ReadSymbol();
    --mRunLengthRemaining;
    return mPrevSymbol;
}

} // namespace core
} // namespace audio
} // namespace rw
