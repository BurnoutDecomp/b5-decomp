#pragma once

#include <string.h>
#include <ppcintrinsics.h>   // _CountLeadingZeros64 (GetZeroBitInInt)

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// ARTIST bakes two spellings of this header's path into the asserts of the inlined accessors
// below (IsBitSet :203, SetBit :222, UnSetBit :241), one per translation unit, decided by the
// include path through which the unit first reached this header:
//   "..\..\..\GameShared\GameClasses\Containers/CgsBitArray.h" through the GameShared include
//     root (e.g. TrafficEntityModule::RecalculateActiveHulls 0x8274C870, Profile::RecordPropHit
//     0x82361C48);
//   "d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\containers\./CgsBitArray.h" through
//     a nested "./CgsBitArray.h" include from the containers directory (e.g. PropZoneManager::
//     UnloadZone 0x82303790, ObjectPool<VolumeSlot,4608,int>::FreeObject 0x828B9030; the PS3
//     DWARF records the same "Containers/./CgsBitArray.h" path for those units' inlines).
// A source compiled in a unit of the second kind defines CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
// before its first #include, so the path is fixed when this header is first read, as __FILE__ was.
#if defined(CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE)
#define CGS_ARTIST_CGSBITARRAY_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\containers\\./CgsBitArray.h"
#else
#define CGS_ARTIST_CGSBITARRAY_FILE "..\\..\\..\\GameShared\\GameClasses\\Containers/CgsBitArray.h"
#endif

namespace CgsContainers
{
// Reconstructed from the DecFIGS DWARF (CgsBitArray.h). A fixed-capacity bit set
// whose storage is an array of 64-bit fields (one field per 64 bits, rounded up).
// The storage member fixes the type's size so the container can be embedded by
// value. The bit-manipulation methods are header-inline because the X360 build
// inlines every instantiation at its call site (e.g. IsBitSet/UnSetBit folded
// into StreamedVaultAllocator::GetSlotMemory/ReleaseSlot); the semantics here
// match that inlined bit math (field = index / 64, bit = index % 64).
template <u32 tuNumBits>
class BitArray
{
public:
    static const u32 kuNumberOfBitsInBitField = 64;
    static const u32 kuNumberOfBitFields =
        (tuNumBits + kuNumberOfBitsInBitField - 1) / kuNumberOfBitsInBitField;
    static const u32 kuBitsInBitFieldMask = kuNumberOfBitsInBitField - 1;
    static const s32 KI_INVALID_BITINDEX = -1;

    // The members stand in DWARF's declaration order (Construct :342 .. Release :397 before IsBitSet :191): the compiler emits a
    // template's members in that order, and one whose callee follows it waits for the next pass over the unit.
    // DWARF CgsBitArray.h:306 / :324 / :342 / :360 / :378 / :397: SetAll and UnSetAll fill the
    // storage with memset, and the lifecycle methods all clear it through UnSetAll (Prepare reports
    // success). ARTIST inlines them; e.g. VehiclePhysics::Prepare 0x82638080/84 stores one 64-bit
    // zero per single-field array (the PS3 build calls BitArray<4u>/<8u>::Prepare there out of
    // line).
    void Construct()
    {
        UnSetAll();
    }

    void Destruct()
    {
        UnSetAll();
    }

    bool Prepare()
    {
        UnSetAll();
        return true;
    }

    void Release()
    {
        UnSetAll();
    }

    // DWARF CgsBitArray.h:191 / :210 / :229. Each accessor owns its index tripwire (ARTIST lines
    // 203 / 222 / 241). ARTIST inlines all three, with those asserts, at every one of their ~730
    // call sites, and the image holds no out-of-line BitArray method; the XDK declines the streamed
    // bodies under /Ob2, so they are __forceinline.
    __forceinline const bool IsBitSet(const u32 luIndex) const
    {
        CGS_ASSERT_STREAM_AT(luIndex < tuNumBits, "invalid index : " << luIndex << " < " << tuNumBits,
                             CGS_ARTIST_CGSBITARRAY_FILE, 203);
        return (maxBits[luIndex / kuNumberOfBitsInBitField] & ((u64)1 << (luIndex & kuBitsInBitFieldMask))) != 0;
    }

    __forceinline void SetBit(const u32 luIndex)
    {
        CGS_ASSERT_STREAM_AT(luIndex < tuNumBits, "Index: " << luIndex << ", Number of bits: " << tuNumBits,
                             CGS_ARTIST_CGSBITARRAY_FILE, 222);
        maxBits[luIndex / kuNumberOfBitsInBitField] |= ((u64)1) << (luIndex & kuBitsInBitFieldMask);
    }

    __forceinline void UnSetBit(const u32 luIndex)
    {
        CGS_ASSERT_AT(luIndex < tuNumBits, "luIndex < NUMBITS", CGS_ARTIST_CGSBITARRAY_FILE, 241);
        maxBits[luIndex / kuNumberOfBitsInBitField] &= ~(((u64)1) << (luIndex & kuBitsInBitFieldMask));
    }

    // DWARF CgsBitArray.h:250. __forceinline like SetBit / UnSetBit / IsBitSet (D19 amendment baseline): ARTIST
    // holds no out-of-line copy and expands it at every caller; CameraState::SetFlag's standalone copy 0x82204368
    // forms `addi r27, r3, 8` before its branch, i.e. the inlined call's `this`, and DoCloseup 0x82208FA4 /
    // ICECamera::SetCameraMatrix expand the set arm as `ld / ori / std`.
    __forceinline void SetBitToBool(const u32 luIndex, bool lbValue)
    {
        if (lbValue)
        {
            SetBit(luIndex);
        }
        else
        {
            UnSetBit(luIndex);
        }
    }

    void SetAll()
    {
        memset(maxBits, 0xFF, sizeof(maxBits));
    }

    void UnSetAll()
    {
        memset(maxBits, 0, sizeof(maxBits));
    }

    // DWARF CgsBitArray.h:276 `int32_t FindFirstZero() const`, local `uint32_t luIndex` (:278): the index of the first
    // clear bit probed one bit at a time through IsBitSet, KI_INVALID_BITINDEX when every bit is set. The DWARF call list
    // of GameStateInviteManager::CheckPreparedForInvite names it (BitArray<2u>); ARTIST holds no out-of-line copy and
    // expands the probe loop, with IsBitSet's :203 assert, at that one site (0x82363FCC..0x82364110), the result tested
    // `cmplwi 2 ; beq` then `cmpwi -1`. Under plain `inline` the XDK keeps a call (the body holds IsBitSet's streamed
    // assert), where ARTIST has no copy to call, so it is __forceinline, the same baseline as IsBitSet (D19 amendment).
    __forceinline s32 FindFirstZero() const
    {
        u32 luIndex = 0;
        while ((luIndex < tuNumBits) && IsBitSet(luIndex))
        {
            luIndex++;
        }
        return (luIndex != tuNumBits) ? static_cast<s32>(luIndex) : KI_INVALID_BITINDEX;
    }

    // Copies the tuCount bits from luStartIndex into a smaller array. X360 only (no DWARF; the name is ours); ARTIST folds it
    // into PropZoneManager::GetHitPropsFromZone, 0x822BCA7C..0x822BCBF4, with this header's asserts at :862, :874 and :914.
    template <u32 tuCount>
    __forceinline void GetBitRange(BitArray<tuCount>* lpResult, const u32 luStartIndex) const
    {
        lpResult->UnSetAll();
        CGS_ASSERT_AT(luStartIndex + tuCount <= tuNumBits, "luStartIndex + luCount <= NUMBITS", CGS_ARTIST_CGSBITARRAY_FILE, 862);

        const u32 luThisBitArrayBitfieldIndex = luStartIndex / kuNumberOfBitsInBitField;
        const u32 luShiftDown = luStartIndex & kuBitsInBitFieldMask;
        const u32 luShiftUp   = kuNumberOfBitsInBitField - luShiftDown;
        CGS_ASSERT_STREAM_AT(luShiftUp <= kuNumberOfBitsInBitField, luShiftUp, CGS_ARTIST_CGSBITARRAY_FILE, 874);

        u32 luField;
        for (luField = 0; tuCount / kuNumberOfBitsInBitField > luField; ++luField)
        {
            // The low word is loaded and shifted first (0x822BCB60..0x822BCB78): one index, two reads.
            const u32 luIndex = luThisBitArrayBitfieldIndex + luField;
            lpResult->SetBitField(luField, (maxBits[luIndex] >> luShiftDown) | (maxBits[luIndex + 1] << luShiftUp));
        }

        const u32 luBitsLeft = tuCount & kuBitsInBitFieldMask;
        u64 lxLastBits = maxBits[luThisBitArrayBitfieldIndex + luField] >> luShiftDown;
        if (luShiftUp < luBitsLeft)
        {
            CGS_ASSERT_AT(luThisBitArrayBitfieldIndex + luField + 1 < kuNumberOfBitFields,
                          "luThisBitArrayBitfieldIndex + 1 < kuNumberOfBitFields", CGS_ARTIST_CGSBITARRAY_FILE, 914);
            lxLastBits |= maxBits[luThisBitArrayBitfieldIndex + luField + 1] << luShiftUp;
        }
        lpResult->SetBitField(luField, lxLastBits & (((u64)1 << luBitsLeft) - 1));
    }

public:

    u32 GetCapacity() const
    {
        return tuNumBits;
    }

    // uint32_t CountSetBits() const -- the DWARF-attested name (CgsBitArray.h, alongside
    // GetCapacity/IsZero). The X360 build inlines it at every call site as the textbook SWAR
    // 64-bit population count, one field at a time; PropDebugComponent::RenderStats @0x826131E8
    // carries two verbatim copies of it (on PropManager::mUsedProps @+0x80 and mUsedParts @+0x90),
    // and the constant chain there is exactly this sequence:
    //     x -= (x >> 1) & 0x5555555555555555
    //     x  = (x & 0x3333333333333333) + ((x >> 2) & 0x3333333333333333)
    //     x  = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0F
    //     return (u32)((x * 0x0101010101010101) >> 56)
    // Note the X360 does NOT mask off the bits above tuNumBits: the fields only ever hold bits
    // this container itself set, so the unused high bits are always zero. Reproduced as-is.
    // DWARF CgsBitArray.h:822. ARTIST holds no out-of-line BitArray method (the universe names none) and expands
    // the field loop at every user (RenderStats 0x826131E8 twice, GuiCache::GetOnlineFinishPoint 0x82506940
    // 0x82506998..0x82506A50), so it is __forceinline, the documented baseline of IsBitSet (D19 amendment).
    __forceinline u32 CountSetBits() const
    {
        // DWARF locals: luSetBits :824, luIndex :826 (uint64_t: ARTIST compares it with `cmpldi`), luCount :828.
        u32 luSetBits = 0;
        for (u64 luIndex = 0; luIndex < kuNumberOfBitFields; ++luIndex)
        {
            u64 luCount = maxBits[luIndex];
            luCount -= (luCount >> 1) & 0x5555555555555555ULL;
            luCount  = (luCount & 0x3333333333333333ULL) + ((luCount >> 2) & 0x3333333333333333ULL);
            luCount  = (luCount + (luCount >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
            luSetBits += static_cast<u32>((luCount * 0x0101010101010101ULL) >> 56);
        }
        return luSetBits;
    }

    // Per-field bitwise OR of two arrays into this one (this = lpArrayA | lpArrayB).
    // The exact method the DecFIGS DWARF attests for BitArray<60u> (CgsBitArray.h:491, alongside
    // the symmetric ANDArrays). The X360 build inlines it at its call site
    // (AchievementPopupComponent::Display- NewAchievementNotification folds it into a single
    // ld/or/std over the one 64-bit field); header-inline here, matching that inlined per-field OR.
    // Zero-risk additive (no layout change, no behaviour change to existing users).
    //
    // The first loop is our reading, not proven: no array that is combined has sixteen fields, so no build holds its code. See ANDArrays.
    void ORArrays(const BitArray* lpArrayA, const BitArray* lpArrayB)
    {
        s32 liField;   // DWARF CgsBitArray.h:493
        for (liField = 0; liField + 16 <= static_cast<s32>(kuNumberOfBitFields); liField += 16)
        {
            maxBits[liField] = lpArrayA->maxBits[liField] | lpArrayB->maxBits[liField];
            maxBits[liField + 1] = lpArrayA->maxBits[liField + 1] | lpArrayB->maxBits[liField + 1];
            maxBits[liField + 2] = lpArrayA->maxBits[liField + 2] | lpArrayB->maxBits[liField + 2];
            maxBits[liField + 3] = lpArrayA->maxBits[liField + 3] | lpArrayB->maxBits[liField + 3];
            maxBits[liField + 4] = lpArrayA->maxBits[liField + 4] | lpArrayB->maxBits[liField + 4];
            maxBits[liField + 5] = lpArrayA->maxBits[liField + 5] | lpArrayB->maxBits[liField + 5];
            maxBits[liField + 6] = lpArrayA->maxBits[liField + 6] | lpArrayB->maxBits[liField + 6];
            maxBits[liField + 7] = lpArrayA->maxBits[liField + 7] | lpArrayB->maxBits[liField + 7];
            maxBits[liField + 8] = lpArrayA->maxBits[liField + 8] | lpArrayB->maxBits[liField + 8];
            maxBits[liField + 9] = lpArrayA->maxBits[liField + 9] | lpArrayB->maxBits[liField + 9];
            maxBits[liField + 10] = lpArrayA->maxBits[liField + 10] | lpArrayB->maxBits[liField + 10];
            maxBits[liField + 11] = lpArrayA->maxBits[liField + 11] | lpArrayB->maxBits[liField + 11];
            maxBits[liField + 12] = lpArrayA->maxBits[liField + 12] | lpArrayB->maxBits[liField + 12];
            maxBits[liField + 13] = lpArrayA->maxBits[liField + 13] | lpArrayB->maxBits[liField + 13];
            maxBits[liField + 14] = lpArrayA->maxBits[liField + 14] | lpArrayB->maxBits[liField + 14];
            maxBits[liField + 15] = lpArrayA->maxBits[liField + 15] | lpArrayB->maxBits[liField + 15];
        }
        for (; liField < static_cast<s32>(kuNumberOfBitFields); liField++)
        {
            maxBits[liField] = lpArrayA->maxBits[liField] | lpArrayB->maxBits[liField];
        }
    }

    // Per-field bitwise AND of two arrays into this one (this = lpArrayA & lpArrayB). DWARF
    // attests it for BitArray<32u> at CgsBitArray.h:445 (the symmetric ORArrays above is :491
    // for <60u>). ARTIST has no out-of-line copy and inlines it at its caller as one ld/and/std
    // over the single 64-bit field (BrnDirector::Camera::ValidityAccount::ClearNonFailFlags,
    // inlined in MomentController::UpdateAllMoments 0x82239F78..0x82239F94).
    //
    // Two loops, as in ORArrays above. PS3 gives the only statement a one-field array compiles to line :471 (ORArrays :517),
    // 24 lines below liField (DWARF :447 / :493), and ARTIST loads the second array first (0x82220C44 / 0x82220C48; ORArrays
    // 0x8242C37C / 0x8242C380): the order the XDK gives when a loop that never runs for one field stands before the
    // statement. No caller has more than one field, so no build shows the first loop's code: its sixteen fields a step are
    // read from those line numbers (:451..:466 between its braces, then the loop of :469..:472) and are our reading.
    void ANDArrays(const BitArray* lpArrayA, const BitArray* lpArrayB)
    {
        s32 liField;
        for (liField = 0; liField + 16 <= static_cast<s32>(kuNumberOfBitFields); liField += 16)
        {
            maxBits[liField] = lpArrayA->maxBits[liField] & lpArrayB->maxBits[liField];
            maxBits[liField + 1] = lpArrayA->maxBits[liField + 1] & lpArrayB->maxBits[liField + 1];
            maxBits[liField + 2] = lpArrayA->maxBits[liField + 2] & lpArrayB->maxBits[liField + 2];
            maxBits[liField + 3] = lpArrayA->maxBits[liField + 3] & lpArrayB->maxBits[liField + 3];
            maxBits[liField + 4] = lpArrayA->maxBits[liField + 4] & lpArrayB->maxBits[liField + 4];
            maxBits[liField + 5] = lpArrayA->maxBits[liField + 5] & lpArrayB->maxBits[liField + 5];
            maxBits[liField + 6] = lpArrayA->maxBits[liField + 6] & lpArrayB->maxBits[liField + 6];
            maxBits[liField + 7] = lpArrayA->maxBits[liField + 7] & lpArrayB->maxBits[liField + 7];
            maxBits[liField + 8] = lpArrayA->maxBits[liField + 8] & lpArrayB->maxBits[liField + 8];
            maxBits[liField + 9] = lpArrayA->maxBits[liField + 9] & lpArrayB->maxBits[liField + 9];
            maxBits[liField + 10] = lpArrayA->maxBits[liField + 10] & lpArrayB->maxBits[liField + 10];
            maxBits[liField + 11] = lpArrayA->maxBits[liField + 11] & lpArrayB->maxBits[liField + 11];
            maxBits[liField + 12] = lpArrayA->maxBits[liField + 12] & lpArrayB->maxBits[liField + 12];
            maxBits[liField + 13] = lpArrayA->maxBits[liField + 13] & lpArrayB->maxBits[liField + 13];
            maxBits[liField + 14] = lpArrayA->maxBits[liField + 14] & lpArrayB->maxBits[liField + 14];
            maxBits[liField + 15] = lpArrayA->maxBits[liField + 15] & lpArrayB->maxBits[liField + 15];
        }
        for (; liField < static_cast<s32>(kuNumberOfBitFields); liField++)
        {
            maxBits[liField] = lpArrayA->maxBits[liField] & lpArrayB->maxBits[liField];
        }
    }

    // ADDITIVE GROW (race-car render wave 2026-07-31). Whole-field store/load, for the
    // console's own whole-field `std` stores.
    //
    // ⛔ 2026-09-07: this comment used to cite ActiveRaceCar::RenderParams::Reset
    // @0x822E6818 as seeding the body-part mask with "a single 64-bit LITERAL
    // (0xB80FFFFFFFF)". IT DOES NOT -- that literal is a Hex-Rays fusion of the unrelated
    // `li r6, 0xB80` (a byte offset for mPaintColour) with `li r7, -1`; the asm stores -1.
    // Reset now calls SetAll(). The live user of this setter is
    // PropEntityModule's maPropsPreviouslyHit restore, which really does store whole words.
    void SetBitField(u32 luField, u64 lu64Value)
    {
        maxBits[luField] = lu64Value;
    }
    u64 GetBitField(u32 luField) const
    {
        return maxBits[luField];
    }

    // Whole-array compare. DWARF CgsBitArray.h:754 / :768 (`operator==` / `operator!=`, defined after the class); the body is the
    // inline `memcmp` over the storage, which the XDK expands to ARTIST's byte loop (`lbz` / `lbz` / `subf.` / `bne`, then
    // `cmpwi 0`): BrnReplayArray<PropLoadedZoneRecord,9>::Write 0x82653CD4..0x82653D30 compares both BitArray<600> members so.
    bool operator==(const BitArray& lOther) const
    {
        return memcmp(maxBits, lOther.maxBits, sizeof(maxBits)) == 0;
    }

    bool operator!=(const BitArray& lOther) const
    {
        return !(*this == lOther);
    }

    // True iff no bit is set (the popcount==0 guard).
    bool IsZero() const
    {
        for (u32 luField = 0; luField < kuNumberOfBitFields; ++luField)
        {
            if (maxBits[luField] != 0)
            {
                return false;
            }
        }
        return true;
    }

    // Index of the lowest CLEAR bit, or KI_INVALID_BITINDEX(-1) if every one of the tuNumBits is set. DWARF
    // CgsBitArray.h:588 (BitArray<20u>::GetFirstZeroBit, inlined in DetachedWheelManager::DetachWheel @0x8260E430): walk
    // the 64-bit fields for one that is not all-ones (`cmpdi -1`), take the lowest clear bit (GetZeroBitInInt: `~w`,
    // `v - (v & (v - 1))`, cntlzd -> `64*field + 63 - clz`). ARTIST has no out-of-line copy (the universe names no
    // BitArray method) and expands it at all ~300 users with a SIGNED `cmpwi` of the index against the bit count
    // (DetachWheel 0x8260E7A0 `cmpwi r30, 0x14; bge`, AutoLoginManager::UpdateConnected 0x8255E5F8 `cmpwi r11, 4`; the
    // `cmplwi r30, 0x14` after it is the next SetBit's own `luIndex < NUMBITS` assert). When the bit count is a multiple of 64
    // the compiled body has no return of -1 for an index past the end: it asserts "Got a bit off the end of a bit array"
    // (CgsBitArray.h:611, ARTIST BitArray<512> in TriggerEntityModule::ProcessAddTriggerEvents 0x822D9280, li r5, 0x263; the
    // message streams the index then ", NUMBITS=" and the bit count, operator<<(s32) / (u32) called out of line). Under
    // plain `inline` the XDK keeps it out of line, so it is __forceinline, the same baseline as IsBitSet (D19 amendment).
    // Each half of the split on the bit count has its own index local (DWARF :600 / :606; :553 / :559 below).
    __forceinline s32 GetFirstZeroBit() const
    {
        for (u32 luField = 0; luField < kuNumberOfBitFields; ++luField)
        {
            if (maxBits[luField] != ~static_cast<u64>(0))
            {
                if ((tuNumBits & kuBitsInBitFieldMask) == 0)
                {
                    s32 liFirstZeroBit = GetZeroBitInInt(maxBits[luField]) + static_cast<s32>(luField * kuNumberOfBitsInBitField);
                    CGS_ASSERT_STREAM_AT(liFirstZeroBit < static_cast<s32>(tuNumBits),
                                         "Got a bit off the end of a bit array: " << liFirstZeroBit << ", NUMBITS=" << tuNumBits,
                                         CGS_ARTIST_CGSBITARRAY_FILE, 611);
                    return liFirstZeroBit;
                }
                else
                {
                    s32 liFirstZeroBit = GetZeroBitInInt(maxBits[luField]) + static_cast<s32>(luField * kuNumberOfBitsInBitField);
                    if (liFirstZeroBit >= static_cast<s32>(tuNumBits))
                    {
                        return KI_INVALID_BITINDEX;
                    }
                    return liFirstZeroBit;
                }
            }
        }
        return KI_INVALID_BITINDEX;
    }

    // Index of the lowest set bit, or KI_INVALID_BITINDEX(-1) if none. DWARF CgsBitArray.h:541. Like the accessors
    // above, ARTIST has no out-of-line copy of any BitArray<N>::GetFirstNonZeroBit (the universe names none) and
    // expands it at every user (ChallengeData::ContainsData 0x82325F08, IsDirty 0x82558410, ...): the scan loop, the
    // lowest-set-bit isolation and cntlzd (0x82325F50..0x82325F78), with a SIGNED `cmpwi` of the index against the
    // bit count; a bit count that is a multiple of 64 asserts instead of returning -1 (CgsBitArray.h:564, li r5, 0x234,
    // e.g. InGameMessageRenderer::RequestNewRoadRules 0x82468FA4 on BitArray<64>, the same streamed message as
    // GetFirstZeroBit's). Under plain `inline` the XDK keeps it out of line, so it is __forceinline, the same baseline as
    // IsBitSet (D19 amendment).
    __forceinline s32 GetFirstNonZeroBit() const
    {
        for (u32 luField = 0; luField < kuNumberOfBitFields; ++luField)
        {
            if (maxBits[luField] != 0)
            {
                if ((tuNumBits & kuBitsInBitFieldMask) == 0)
                {
                    s32 liFirstOneBit = GetZeroBitInInt(~maxBits[luField]) + static_cast<s32>(luField * kuNumberOfBitsInBitField);
                    CGS_ASSERT_STREAM_AT(liFirstOneBit < static_cast<s32>(tuNumBits),
                                         "Got a bit off the end of a bit array: " << liFirstOneBit << ", NUMBITS=" << tuNumBits,
                                         CGS_ARTIST_CGSBITARRAY_FILE, 564);
                    return liFirstOneBit;
                }
                else
                {
                    s32 liFirstOneBit = GetZeroBitInInt(~maxBits[luField]) + static_cast<s32>(luField * kuNumberOfBitsInBitField);
                    if (liFirstOneBit >= static_cast<s32>(tuNumBits))
                    {
                        return KI_INVALID_BITINDEX;
                    }
                    return liFirstOneBit;
                }
            }
        }
        return KI_INVALID_BITINDEX;
    }

    // Index of the lowest set bit with index strictly greater than luAfter, or -1 if none. DWARF CgsBitArray.h:634
    // (`int32_t GetNextNonZeroBit(unsigned int) const`). ARTIST expands it at its users (GuiCache::
    // GetOnlineFinishPoint 0x82506940: 0x82506BD0..0x82506D5C and the field scan 0x82506D24..0x82506F20; the
    // universe names no BitArray method): the rest of the current field is probed bit by bit through the inlined
    // IsBitSet (its :203 index assert, `cmplwi 0x100` before each probe), then each following field is tested
    // against zero and its lowest set bit taken with the GetZeroBitInInt idiom (v & (v - 1), cntlzd); that field
    // scan has no end-of-array test, unlike GetFirstNonZeroBit's. __forceinline like the other scans (D19 amendment).
    __forceinline s32 GetNextNonZeroBit(u32 liIndex) const
    {
        // DWARF locals (cpp dump): liEndOfWord :642 / luWordIndex :651 in the first block, :663 / :683 in the second;
        // the two blocks are GetFirstNonZeroBit's split on a bit count that is, or is not, a multiple of 64.
        if ((tuNumBits & kuBitsInBitFieldMask) == 0)
        {
            const u32 liEndOfWord = (liIndex & ~kuBitsInBitFieldMask) + kuNumberOfBitsInBitField;
            for (++liIndex; liIndex < liEndOfWord; ++liIndex)
            {
                if (IsBitSet(liIndex))
                {
                    return static_cast<s32>(liIndex);
                }
            }

            for (u32 luWordIndex = liIndex / kuNumberOfBitsInBitField; luWordIndex < kuNumberOfBitFields; ++luWordIndex)
            {
                if (maxBits[luWordIndex] != 0)
                {
                    return GetZeroBitInInt(~maxBits[luWordIndex]) + static_cast<s32>(luWordIndex * kuNumberOfBitsInBitField);
                }
            }
            return KI_INVALID_BITINDEX;
        }

        // ARTIST (BrnReplayArray<u32,4>::Write 0x82654118..0x826545E0): the probe limit is a stored value clamped to the
        // bit count (`cmplwi 4 ; ble ; li 4`), so the inlined IsBitSet keeps its :203 assert (`cmplwi 4 ; blt` before
        // each probe); an index at or past the bit count then ends the scan (`cmplwi 4 ; bge`), and the field scan
        // returns the lowest set bit without a second clamp.
        u32 liEndOfWord = (liIndex & ~kuBitsInBitFieldMask) + kuNumberOfBitsInBitField;
        if (liEndOfWord > tuNumBits)
        {
            liEndOfWord = tuNumBits;
        }
        for (++liIndex; liIndex < liEndOfWord; ++liIndex)
        {
            if (IsBitSet(liIndex))
            {
                return static_cast<s32>(liIndex);
            }
        }
        if (liIndex >= tuNumBits)
        {
            return KI_INVALID_BITINDEX;
        }

        for (u32 luWordIndex = liIndex / kuNumberOfBitsInBitField; luWordIndex < kuNumberOfBitFields; ++luWordIndex)
        {
            if (maxBits[luWordIndex] != 0)
            {
                return GetZeroBitInInt(~maxBits[luWordIndex]) + static_cast<s32>(luWordIndex * kuNumberOfBitsInBitField);
            }
        }
        return KI_INVALID_BITINDEX;
    }

private:
    // DWARF CgsBitArray.h:785 `int32_t GetZeroBitInInt(long long) const`: the index of the lowest ZERO bit of the
    // value (so GetFirstNonZeroBit passes the complement). ARTIST has no out-of-line copy: every user expands the
    // same sequence, isolate the lowest set bit of the complement (`v - (v & (v - 1))`) and take 63 - cntlzd
    // (ChallengeData::ContainsData 0x82325F58..0x82325F70). DWARF :796 names the count.
    s32 GetZeroBitInInt(s64 liValue) const
    {
        liValue = ~liValue;
        liValue = liValue - (liValue & (liValue - 1));
        u32 liLeadingZeros = static_cast<u32>(_CountLeadingZeros64(liValue));
        return static_cast<s32>(kuBitsInBitFieldMask - liLeadingZeros);
    }

    u64 maxBits[kuNumberOfBitFields];
};
}
