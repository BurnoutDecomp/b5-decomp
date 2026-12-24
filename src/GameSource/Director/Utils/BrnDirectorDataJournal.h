#ifndef GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_DATA_JOURNAL_H
#define GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_DATA_JOURNAL_H
#define CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\utils\\BrnDirectorDataJournal.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (the index bounds asserts)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// ============================================================================
// GameSource/Director/Utils/BrnDirectorDataJournal.h
//
// DataJournal<T, N> -- the director's fixed-capacity history ring the vehicle tracker keeps
// for the last N frames of a quantity (position, linear velocity, MPH, timestep). It is a
// circular buffer of N entries with a "current" write cursor: SetCurrent pushes a new most-
// recent sample (advancing the cursor backward one slot so [0] is always the newest), SetAll
// seeds every slot to one value, and operator[](i) reads i frames back ( [0] = newest,
// [1] = previous, ... ). GetCurrent/GetPrevious are the [0]/[1] shorthands.
//
// ----------------------------------------------------------------------------
// LAYOUT (pinned from BrnDirector::VehicleTracker::Update @0x8223B1A8 and
//   ::GetImplicitVelocity @0x82205F70, both of which index these journals directly):
//   the entry array sits first, then the write cursor, then the live count.
//
//   +0                 T   maEntries[N]
//   +N*sizeof(T)       s32 miWriteIndex   (the slot holding [0]; advances backward on push)
//   +N*sizeof(T)+4     s32 miSize         (live entry count, saturating at N)
//
//   For T = rw::math::vpu::Vector3 (16-byte) and N = 8 the entry array is 0x80 bytes, the
//   cursor lands at +0x80 and the count at +0x84 (a2[32]/a2[33] in GetImplicitVelocity); the
//   journal is padded to a 16-byte multiple (0x90) where embedded back-to-back. For
//   T = f32 and N = 8 the entry array is 0x20, the cursor at +0x20 and the count at +0x24.
// ----------------------------------------------------------------------------

// DWARF BrnDirectorDataJournal.h:42 homes the class in namespace BrnDirector
// (`struct BrnDirector::DataJournal<...>`): the out-of-line instances ARTIST keeps are named
// BrnDirector::DataJournal<...>::GetCurrent (0x821FBB80 / 0x821FBBE0).
namespace BrnDirector
{

template <class T, int N>
class DataJournal
{
public:

    enum { KI_SIZE = N };

    // Reset to empty (cursor at 0, no live entries). The tracker calls this via the
    // CgsSystem::Time / ClearData seeding path in Construct; the entries are left for the
    // first SetAll/SetCurrent to populate.
    void Construct()
    {
        miWriteIndex = 0;
        miSize = 0;
    }

    // Seed every slot to one value and mark the journal full (size == N, cursor at 0). The
    // tracker uses this on the first frame so the history reads as if the car had been at
    // rest there for the whole window.
    void SetAll(const T& lValue)
    {
        // PS3 :168 / :172 / :174; ARTIST VehicleTracker::Update 0x8223B450..0x8223B50C: the count first, the write index untouched.
        miSize = N;
        for (int liLoop = 0; liLoop < N; ++liLoop)
        {
            maEntries[liLoop] = lValue;
        }
    }

    // Push a new newest sample. The cursor steps back one slot (modulo N) so the new sample
    // becomes [0]; the live count saturates at N.
    void SetCurrent(const T& lValue)
    {
        miWriteIndex = (miWriteIndex + N - 1) % N;
        maEntries[miWriteIndex] = lValue;
        if (miSize < N)
        {
            ++miSize;
        }
    }

    // The sample i frames back ( [0] newest .. [N-1] oldest ). Asserts the index is live: ARTIST 0x821FBC58 tests
    // liIndex >= 0 first (header line 208, `li r5,0xd0`) then liIndex < miSize (line 209).
    const T& operator[](int liIndex) const
    {
        CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 208);
        CGS_ASSERT_AT(liIndex < miSize, "liIndex < miSize", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 209);
        return maEntries[(miWriteIndex + liIndex) % N];
    }

    // DWARF BrnDirectorDataJournal.h:101 (`const T & GetCurrent() const`; the only GetCurrent), its non-emptiness
    // assert on :103 with the header's own path (ARTIST 0x821FBB80 `li r5,0x67`, string 0x820056E0): the newest slot
    // is read directly, with no modulo. ARTIST keeps one out-of-line copy per instantiation it calls (0x821FBB80
    // EEventState,2 and 0x821FBBE0 Vector3,8).
    const T& GetCurrent() const
    {
        CGS_ASSERT_AT(miSize > 0, "miSize > 0", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 103);
        return maEntries[miWriteIndex];
    }

    const T& GetPrevious() const { return (*this)[1]; }

    // Indexed "previous" accessor: the sample one frame older than `liIndex`
    // ( GetPrevious(i) == (*this)[i+1] ). The X360 emits this out-of-line (e.g.
    // @0x82210C50, attributed to BrnDirector::Camera::ImpactSlomoController::Update):
    // it asserts liIndex >= 0 (BrnDirectorDataJournal.h:114), miSize > 0 (:115) and
    // liIndex < miSize-1 (:116, so liIndex+1 is still live), then returns
    // operator[](liIndex + 1). ADDITIVE GROW (flagged): new overload distinct from
    // the parameterless GetPrevious() above; no layout/sizeof change.
    const T& GetPrevious(int liIndex) const
    {
        CGS_ASSERT_AT(liIndex >= 0, "lIndex >= 0", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 114);
        CGS_ASSERT_AT(miSize > 0, "miSize > 0", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 115);
        CGS_ASSERT_AT(liIndex < miSize - 1, "lIndex < miSize-1", CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE, 116);
        return (*this)[liIndex + 1];
    }

    int GetSize() const { return miSize; }

private:

    T   maEntries[N];     // +0
    s32 miWriteIndex;     // +N*sizeof(T)
    s32 miSize;           // +N*sizeof(T)+4
};

} // namespace BrnDirector

#endif // GAMESOURCE_DIRECTOR_UTILS_BRN_DIRECTOR_DATA_JOURNAL_H

#undef CGS_ARTIST_BRNDIRECTORDATAJOURNAL_FILE
