#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameSource/Replays/Serialisers/BrnReplayEffectsSerialiser.h"
#include "GameSource/Physics/PropManager/SharedIO/BrnPropEvents.h"   // slot order: ARTIST 0x82CD1AD0 runs its constant after gTrafficPhysicsCompression (0x82CD1ACC)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   (BrnReplays::EffectsSerialiser)
//
//   Construct       @ 0x8264C9D8:
//       BrnReplays::BaseSerialiser::Construct(
//                  this, 8, 0, 4816, 4784, "Effects", 0);
//   GetStaticLayout @ 0x82278698:
//       asserts miStaticBufferSize >= 4784, then returns mpStaticBuffer.
//   Read            @ 0x82650508:
//       Lock; fetch + assert the static layout; on RECORDING write the static
//       buffer out, on PLAYING read it in (4784 bytes); Unlock.
//   Write           @ 0x82650600:
//       Lock; if the static layout exists, write it out (4784 bytes) on
//       RECORDING or read it in (4784 bytes) on PLAYING; Unlock. (r4/r5 at the
//       Write/Read call sites still hold the static layout ptr + 4784 from the
//       GetStaticLayout call above -- NOT the no-arg overloads.)
//
// EffectsSerialiser is a leaf replay serialiser deriving from the shared
// BaseSerialiser: Construct parameterises BaseSerialiser::Construct with this
// stream's id (8), buffer size (4816), static size (4784) and channel name
// ("Effects"); the rest forward into the shared lock/transfer machinery.
//
// 2026-09-02 (tyre-mark wave): this TU used to carry its OWN 3-member
// `struct BaseSerialiser { meMode; mpStaticBuffer; miStaticBufferSize; }` and a
// private EffectsSerialiser over it -- a fork of the real BrnReplayBaseSerialiser.h
// layout (mpStaticBuffer @+0x18 there, @+0x04 here). The bodies now run on the real
// class the header declares; nothing else changed.
namespace BrnReplays
{
    void EffectsSerialiser::Construct()
    {
        BaseSerialiser::Construct(static_cast<ESerialiserId>(8), E_CONTEXT_NORMAL,
                                 4816, 4784, "Effects", false);
    }

    EffectsSerialiserStaticLayout* EffectsSerialiser::GetStaticLayout()
    {
        CGS_ASSERT_STREAM_AT(miStaticBufferSize >= EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE, "Static buffer size is too small\n", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayEffectsSerialiser.h", 418);

        return reinterpret_cast<EffectsSerialiserStaticLayout*>(mpStaticBuffer);
    }

    // Read / Write return Unlock's bool unconverted (ARTIST 0x82650660 returns r3 as is).
    bool EffectsSerialiser::Read()
    {
        BaseSerialiser::Lock();
        EffectsSerialiserStaticLayout* lpStatic = GetStaticLayout();
        CGS_ASSERT_AT(lpStatic != 0, "lpStatic", "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayEffectsSerialiser.cpp", 69);
        // ARTIST 0x82650558..0x826505C8: the inlined stalled / preparing / restoring predicates,
        // then the recording / playing if-else chain.
        if (!IsStalled() && !IsPreparing() && !IsRestoring())
        {
            if (GetMode() == E_MODE_RECORDING)
            {
                BaseSerialiser::Write(lpStatic, EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE);
            }
            else if (GetMode() == E_MODE_PLAYING)
            {
                BaseSerialiser::Read(lpStatic, EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE);
            }
        }
        return BaseSerialiser::Unlock();
    }

    bool EffectsSerialiser::Write()
    {
        BaseSerialiser::Lock();
        EffectsSerialiserStaticLayout* lpStatic = GetStaticLayout();
        if (lpStatic)
        {
            // ARTIST 0x8265062C..0x8265064C: an if-else chain, recording first.
            if (GetMode() == E_MODE_RECORDING)
            {
                BaseSerialiser::Write(lpStatic, EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE);
            }
            else if (GetMode() == E_MODE_PLAYING)
            {
                BaseSerialiser::Read(lpStatic, EffectsSerialiserStaticLayout::KI_STATIC_LAYOUT_SIZE);
            }
        }
        return BaseSerialiser::Unlock();
    }
}
