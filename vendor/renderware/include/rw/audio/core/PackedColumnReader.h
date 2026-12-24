#pragma once

// =====================================================================================
// rw::audio::core::PackedColumnReader -- the run-length + delta unpacker that walks one
// column of a PackedTableReader's table (Unpack0's zig-zag signed varints).
//
// Names, member types and signatures: the X360 audio PDB. Behaviour: ARTIST
//   ReadRunInfo 0x82B6B928, ReadSymbol 0x82B6B9A0, GetNextValue 0x82B6B9F8.
//
// A run header N >= 0 means N + 1 values that share one delta symbol per run; N < 0 means
// 1 - N values that each bring their own symbol.
// The bodies follow PackedTableReader in PackedTableReader.h (packedtablereader.h:88..139).
// =====================================================================================

#include "types.hpp" // s32

namespace rw
{
namespace audio
{
namespace core
{

class PackedTableReader;

class PackedColumnReader
{
public:
    PackedColumnReader() : mpTable(0), mPrevSymbol(0), mRunLengthRemaining(0), mIsLikeRun(false) {}

    void Init(PackedTableReader *pTable) { mpTable = pTable; }
    s32 GetNextValue();

private:
    void ReadRunInfo();
    void ReadSymbol();

    PackedTableReader *mpTable; // +0x00
    s32 mPrevSymbol;            // +0x04
    s32 mRunLengthRemaining;    // +0x08
    bool mIsLikeRun;            // +0x0C
};

} // namespace core
} // namespace audio
} // namespace rw
