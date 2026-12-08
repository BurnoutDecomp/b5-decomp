#include "vendor/renderware/collision/BitTable.hpp"

#include <new>

// ===========================================================================
// rw::BitTable -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   BitTable::Initialize  @ 0x82BA7F38
//
// Faithful transcription of the PPC integer asm (no SIMD): write the
// width/height/word-count header into the caller-supplied backing store, then
// zero-fill the packed bit words. See BitTable.hpp for the store layout.
// ===========================================================================

namespace rw
{

// ---------------------------------------------------------------------------
// BitTable::Initialize @ 0x82BA7F38
//
//   lwz   r11, 0(r3)            -> lpStorage = *lppStorage
//   cmplwi r11, 0 ; beq ...     -> if non-null:
//     mullw r10, r4, r5         -> width * height
//     stw   r4, 0(r11)          ->   muWidth  = width
//     addi  r10, r10, 0x1F      ->   + 31
//     stw   r5, 4(r11)          ->   muHeight = height
//     srwi  r10, r10, 5         ->   wordCount = (width*height + 31) >> 5
//     stw   r10, 8(r11)         ->   muWordCount = wordCount
//   else lpStorage = 0
//   then: zero maBits[0 .. muWordCount-1]   (the do/while at +0xC)
// ---------------------------------------------------------------------------
BitTable::Storage* BitTable::Initialize(const rw::Resource& lrResource, u32 luRows, u32 luColumns)
{
    // DecFIGS bittable.h:111/:150 declares both resource and memory
    // initialization, and 0x82BA7F38-0x82BA7F64 expands the construction.
    Storage* lpStorage = new (lrResource.GetMemoryResource()) Storage(luRows, luColumns);
    lpStorage->ClearTable();
    return lpStorage;
}


} // namespace rw
