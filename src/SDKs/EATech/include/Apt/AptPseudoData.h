#pragma once

// ARTIST AptPseudoData_t constructor @0x82AD9910. The source is an in-place
// 32-bit place command; the snapshot borrows its matrix, colour and handler data.
#include <cstddef>
#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptDefine.h"           // gpNonGCPoolManager
#include "SDKs/EATech/Apt/DogmaAllocator.h"
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"   // AptUint32CXForm (the record's packed colour)

struct AptPlaceObjectBody_t
{
    u32 muxFlags;             // +0x00
    s32 mi32Depth;            // +0x04 display depth
    s32 mi32CharacterId;      // +0x08
    f32 maMatrix[6];          // +0x0C six floats
    AptUint32CXForm maColorTransform;   // +0x24 packed scale / translate ARGB
    f32 mfRatio;              // +0x2C
    const char* mpName;       // +0x30
    s32 miClipDepth;          // +0x34: LWZ, then truncated to the snapshot halfword
    void* mpClipActions;      // +0x38
};
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, muxFlags) == 0x00), "ARTIST place flags");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, maMatrix) == 0x0C), "ARTIST place matrix");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, maColorTransform) == 0x24), "ARTIST place colour");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, mfRatio) == 0x2C), "ARTIST place ratio");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, mpName) == 0x30), "ARTIST place name");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, miClipDepth) == 0x34), "ARTIST place clip depth");
CGS_STATIC_ASSERT((offsetof(AptPlaceObjectBody_t, mpClipActions) == 0x38), "ARTIST place handlers");
CGS_STATIC_ASSERT((sizeof(AptPlaceObjectBody_t) == 0x3C), "ARTIST place body");

struct AptPlaceObjectInfo_t
{
    u32 muTag;                // tag 3; body follows at command+4

    const AptPlaceObjectBody_t* GetBody() const
    {
        return reinterpret_cast<const AptPlaceObjectBody_t*>(this + 1);
    }
    AptPlaceObjectBody_t* GetBody()
    {
        return const_cast<AptPlaceObjectBody_t*>(
            static_cast<const AptPlaceObjectInfo_t*>(this)->GetBody());
    }
};
CGS_STATIC_ASSERT((sizeof(AptPlaceObjectInfo_t) == 4), "ARTIST command tag");

struct AptPseudoData_t
{
    void* mpData;             // +0x00
    void* mpMatrix;           // +0x04 borrowed under flag 4
    void* mpColorTransform;   // +0x08 borrowed under flag 8
    void* mpClipActions;      // +0x0C borrowed under flag 0x80
    f32 mfRatio;              // +0x10 captured under flag 0x10
    u32 muxFlags;             // +0x14
    // The reference's AptControlInfo2 packs the frame and the clip depth as two 16-bit bitfields of one
    // int32 (AptDisplayListState.h:102 / :103): ARTIST reads the word with one `lwz 0x18`, takes the clip
    // depth with `extsh` and the frame as the high half (placeObject at 0x82B0B104 / 0x82B0B10C /
    // 0x82B0B128 / 0x82B0B130), and the constructor stores the halves with `sth` (0x82AD9914 / 0x82AD9928).
    s32 mnFrameCreated : 16;  // +0x18 the placing character id / frame
    s32 mnClipDepth : 16;     // +0x1A captured clip depth

    // Pool blocks of 0x1C bytes (0x82AE4804).
    static void* operator new(size_t luSize) { return gpNonGCPoolManager->Allocate(luSize); }
    static void  operator delete(void* lpBlock, size_t luSize) { gpNonGCPoolManager->Deallocate(lpBlock, luSize); }

    AptPseudoData_t(const AptPlaceObjectInfo_t* lpSource,
                    s32 liCharacterId, void* lpData);
};
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, mpData) == 0x00), "ARTIST snapshot data");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, mpMatrix) == 0x04), "ARTIST snapshot matrix");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, mpColorTransform) == 0x08), "ARTIST snapshot colour");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, mpClipActions) == 0x0C), "ARTIST snapshot handlers");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, mfRatio) == 0x10), "ARTIST snapshot ratio");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, muxFlags) == 0x14), "ARTIST snapshot flags");
CGS_STATIC_ASSERT((offsetof(AptPseudoData_t, muxFlags) + sizeof(u32) == 0x18), "ARTIST snapshot frame / clip depth word follows the flags");
CGS_STATIC_ASSERT((sizeof(AptPseudoData_t) == 0x1C), "ARTIST snapshot size");
