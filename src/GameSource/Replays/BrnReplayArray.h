#pragma once

// BrnReplays::BrnReplayArray<T, N, TAreDifferent> -- the fixed-capacity, byte-counted array the
// replay serialisers use for their per-frame record buffers. Distinct from
// CgsContainers::Array<T,N> (CgsArray.h): the live-element count here is a single BYTE that sits
// AFTER the inline element buffer (at offset N*sizeof(T)), the bounds-check accessor streams a
// different message, and there is no "unconstructed" -1 sentinel.
//
// The generic bodies below are reconstructed store-for-store from the surviving per-T
// instantiations. Every instantiation shares the same shapes:
//
//   operator[](u8 index)
//     assert index < muLength, streaming "Array index out of bounds: <index> Length: <muLength>\n"
//     via the debug string builder, then return &maElements[index] (stride sizeof(T)).
//     Instantiations read: T=u16 N=254 (muLength @ +0x1FC), T=u32 N=4 (@ +0x10),
//     T=PropLoadedZoneRecord N=9 (@ +0x5E8). The streamed message collapses to one CGS_ASSERT
//     per project convention.
//
//   PushBack(const T&)
//     assert muLength < MaxLength (254, the u8 count domain), "muLength < MaxLength", store the
//     element at &maElements[muLength] and post-increment the count byte. Returns the slot
//     (every caller ignores it).
//
// muLength is a u8; MaxLength is the fixed 254 the u8 count domain allows. N is the element
// capacity, attested per instantiation by muLength's byte offset (== N*sizeof(T)).

// ===== Read / Write : the delta serialisation pair ==============================================
// The prop serialiser records/plays these arrays delta-encoded against the previous frame.
// Wire format (non-key-frame path):
//   [u8 muLength][u8 luNumRecords]( ReplayArrayUpdateRecord<T> x luNumRecords )
// On a key frame the whole element buffer is written/read verbatim (muLength*sizeof(T) bytes).
// The changed set is discovered by comparing the live array against the previous frame's array
// (an inlined CgsContainers::BitArray<N> walked low-to-high via GetFirstNonZeroBit /
// GetNextNonZeroBit); appended tail elements (indices [prevLength, muLength)) are emitted after.
// The bodies are header members below (ARTIST's asserts of both name BrnReplayArray.h, lines 152 / 163 for
// Write and 233 / 247 / 256 for Read, so every unit that drives a frame instantiates them); BrnReplayArray.cpp
// keeps one explicit instantiation per (T, N) pair the prop frame drives, as the ledger's standalone object.
// NO DWARF: BrnReplayArray is X360-only (the PS3 dump has no entry for any of its members), so the locals of
// Read / Write below are the ones ARTIST's frame shows: byte counters and indices (`clrlwi ..,24` after every
// increment in 0x82654118 / 0x826512A8), one temp slot that both Read bytes land in (sp+0x50), and a copy of it
// in an ordinary variable (one `lbz`, then registers).
//
// ⭐ THE UPDATE RECORD IS PER-T, NOT A FIXED 8-BYTE {index,u32} PAIR. An earlier revision of this
// header modelled it as `{u8 index; u8 pad[3]; u32 value;}` and had Read do
// `maElements[i] = static_cast<T>(record.muValue)`. That is the <u32,4> shape ONLY; it does not
// compile for a struct element and it serialises the WRONG WIRE FORMAT for the u16 arrays. Each
// instantiation's own record size and payload offset were measured, and every one of them is
// exactly `struct { u8 mu8Index; T muValue; }` at natural alignment:
//     T=u32   (align 4)   record 8    value @ +4
//     T=u16   (align 2)   record 4    value @ +2
//     T=Vector3 / Quaternion (align 16) record 32  value @ +16
//     T=PropLoadedZoneRecord (align 8, sizeof 168) record 176  value @ +8  (168-byte payload copy)
// so the template below reproduces all four without a single hand-written stride.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (bounds / capacity)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (operator[]'s streamed assert)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"       // the changed-element set Write builds
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"          // BaseSerialiser: Read / Write / IsKeyFrame

namespace BrnReplays
{
    class BaseSerialiser;

    // The "has this element changed since the previous frame?" policy Write's changed-bit scan
    // runs. It is the array's third template parameter, defaulted -- the mangled instantiation
    // names in the shipped image spell it `DefaultAreDifferentFunctor<T>`, and every surviving
    // instantiation uses that default.
    //
    // The primary template is an exact inequality; that is what the u16 / u32 instantiations do.
    // The float-element instantiations (Vector3, Quaternion) compare with a tolerance instead --
    // those specialisations live in BrnReplayArray.cpp, next to the only code that instantiates
    // them, so this header keeps no dependency on the RenderWare math types.
    template <typename T>
    struct DefaultAreDifferentFunctor
    {
        static bool AreDifferent(const T& lrA, const T& lrB) { return !(lrA == lrB); }
    };

    // One delta record on the wire: a 1-byte element index followed, at T's natural alignment, by
    // the element value. sizeof(ReplayArrayUpdateRecord<T>) IS the console's per-T record stride
    // for every instantiation the prop frame drives (see the banner table above); Read/Write move
    // exactly that many bytes per changed/appended element.
    template <typename T>
    struct ReplayArrayUpdateRecord
    {
        u8 mu8Index;   // @0x00 element index
        T  muValue;    // @alignof(T) element value
    };

    template <typename T, u32 N, typename TAreDifferent = DefaultAreDifferentFunctor<T> >
    struct BrnReplayArray
    {
        // Fixed capacity the u8 length can index; the append guard tests against this.
        static const u8 KU_MAX_LENGTH = 254;

        T   maElements[N];   // @0x0000            inline element buffer
        u8  muLength;        // @N*sizeof(T)       live element count (byte, follows the buffer)

        // Checked indexed accessor. Asserts the index is in range then returns
        // &maElements[luIndex]; the accessor arithmetic is sizeof(T)*index + base.
        // ARTIST keeps it out of line (0x822AA058 and seven more copies, 244 B each) with the
        // streamed h:93 assert: "Array index out of bounds: " (0x820058EC) << index << " Length: "
        // (0x82017DF4) << muLength << "\n", both through operator<<(int32_t) 0x821F0E50.
        T& operator[](u8 luIndex)
        {
            CGS_ASSERT_STREAM_AT(luIndex < muLength,
                                 "Array index out of bounds: " << luIndex << " Length: " << muLength << "\n",
                                 "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 93);
            return maElements[luIndex];
        }

        // Read-only access for the const PropSerialiserFrame::GetPropTransform / GetPartTransform (their bodies are
        // still rewrites, 7.3; ARTIST 0x822BB920 / 0x822BBA18 call the one accessor above for both arrays, and no
        // ARTIST copy of a separate const accessor exists: all eight out-of-line copies assert at h:93). The shim
        // carries the same streamed assert, so it adds no site ARTIST lacks; it goes when those two members are
        // reconstructed on the single accessor.
        const T& operator[](u8 luIndex) const
        {
            CGS_ASSERT_STREAM_AT(luIndex < muLength,
                                 "Array index out of bounds: " << luIndex << " Length: " << muLength << "\n",
                                 "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 93);
            return maElements[luIndex];
        }

        // Append one element. Asserts there is room then stores the element at
        // maElements[muLength] and post-increments the count.
        T& PushBack(const T& lrElement)
        {
            CGS_ASSERT_AT(muLength < KU_MAX_LENGTH, "muLength < MaxLength", "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 98);
            T& lrSlot = maElements[muLength];
            lrSlot = lrElement;
            ++muLength;
            return lrSlot;
        }

        // Record the array to lpSerialiser, delta-encoded against the previous frame's
        // (lpPrevData, lu8PrevLength). ARTIST's asserts of this body name BrnReplayArray.h
        // (lines 152 and 163; the bit-array asserts inside it name CgsBitArray.h), so the body
        // is a header member and every unit that records a frame instantiates it (ARTIST: the
        // eight Write instances 0x82653AE8..0x82656660 of BrnReplayUnity).
        void Write(BaseSerialiser* lpSerialiser, const T* lpPrevData, u8 lu8PrevLength)
        {
            CGS_ASSERT_STREAM_AT(muLength <= N, "Bad array length: " << muLength << "\n",
                                 "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 152);

            lpSerialiser->Write(muLength);

            if (lpSerialiser->IsKeyFrame())
            {
                lpSerialiser->Write(maElements, static_cast<s32>(sizeof(T)) * muLength);
                return;
            }

            CGS_ASSERT_STREAM_AT(lu8PrevLength <= N, "Bad previous array length: " << lu8PrevLength << "\n",
                                 "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 163);

            // Compare the shared prefix of the live and previous arrays; record a "changed" bit
            // for every element the policy calls different. The changed set is an inlined
            // CgsContainers::BitArray<N>. ARTIST clears it twice (0x8265429C and 0x826542A4 store the same
            // zero word to r1+0x58): BitArray::Construct (DWARF: it calls UnSetAll) followed by an explicit
            // UnSetAll, the pair the PS3 line table shows as `bl BitArray<N>::Construct` plus an inline
            // CgsBitArray.h:326 store at other sites (BoostMessageManager::Update).
            CgsContainers::BitArray<N> lChangedBits;
            lChangedBits.Construct();
            lChangedBits.UnSetAll();
            u8 luNumChanged = 0;
            const u8 luCompareCount = (muLength >= lu8PrevLength) ? lu8PrevLength : muLength;
            for (u8 luElement = 0; luElement < luCompareCount; ++luElement)
            {
                if (TAreDifferent::AreDifferent(lpPrevData[luElement], maElements[luElement]))
                {
                    lChangedBits.SetBit(luElement);
                    ++luNumChanged;
                }
            }

            // Record count byte = changed-in-prefix + appended tail (muLength - luCompareCount).
            const u8 lu8NumRecords =
                static_cast<u8>(luNumChanged - luCompareCount + muLength);
            lpSerialiser->Write(lu8NumRecords);

            // Emit one record per set changed bit, walking the mask low-to-high (bounded to N).
            for (s32 liScan = lChangedBits.GetFirstNonZeroBit();
                 liScan != CgsContainers::BitArray<N>::KI_INVALID_BITINDEX;
                 liScan = lChangedBits.GetNextNonZeroBit(liScan))
            {
                ReplayArrayUpdateRecord<T> lRecord;
                lRecord.mu8Index = static_cast<u8>(liScan);
                lRecord.muValue  = maElements[static_cast<u8>(liScan)];   // indexed by the byte (`clrlwi` then `rlwinm ..,2,0x16,0x1d`, 0x82654454..0x8265445C)
                lpSerialiser->Write(&lRecord, static_cast<s32>(sizeof(lRecord)));
            }

            // Append every element beyond the previous length: the index (a byte, ARTIST wraps it with
            // `clrlwi ..,24` after each increment, 0x8265468C..0x82654698) is the record's index and the
            // live element's position.
            for (u8 luElement = lu8PrevLength; luElement < muLength; ++luElement)
            {
                ReplayArrayUpdateRecord<T> lRecord;
                lRecord.mu8Index = luElement;
                lRecord.muValue  = maElements[luElement];
                lpSerialiser->Write(&lRecord, static_cast<s32>(sizeof(lRecord)));
            }
        }

        // Play back the array from lpSerialiser (asserts at BrnReplayArray.h lines 233 / 247 / 256).
        void Read(BaseSerialiser* lpSerialiser)
        {
            u8 lu8Value;
            lpSerialiser->Read(lu8Value);
            const u8 lu8Length = lu8Value;
            CGS_ASSERT_STREAM_AT(lu8Length <= N, "Bad array size: " << lu8Length << "\n",
                                 "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 233);
            muLength = lu8Length;

            if (lpSerialiser->IsKeyFrame())
            {
                lpSerialiser->Read(maElements, static_cast<s32>(sizeof(T)) * lu8Length);
                return;
            }

            lpSerialiser->Read(lu8Value);
            const u8 lu8NumChanged = lu8Value;
            CGS_ASSERT_AT(lu8NumChanged <= muLength, "luNumChangedElements <= muLength",
                          "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 247);

            for (u8 luRecord = 0; luRecord < lu8NumChanged; ++luRecord)
            {
                ReplayArrayUpdateRecord<T> lRecord;
                lpSerialiser->Read(&lRecord, static_cast<s32>(sizeof(lRecord)));

                const u32 luIndex = lRecord.mu8Index;
                CGS_ASSERT_STREAM_AT(luIndex < muLength, "Bad update index: " << luIndex << "\n",
                                     "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 256);
                maElements[luIndex] = lRecord.muValue;
            }
        }
    };
}
