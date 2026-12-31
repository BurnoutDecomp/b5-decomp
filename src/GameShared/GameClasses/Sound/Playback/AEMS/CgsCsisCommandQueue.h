#ifndef CGS_SOUND_PLAYBACK_AEMS_CGSCSISCOMMANDQUEUE_H
#define CGS_SOUND_PLAYBACK_AEMS_CGSCSISCOMMANDQUEUE_H

#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/CgsCommandQueue.h"
#include "SDKs/Csis/CsisClassHandle.h"   // Csis::ClassHandle
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed overflow assert

#include "types.hpp" // std::uintptr_t

// =============================================================================
// CgsSound::Playback::CsisCommandQueue -- the typed enqueue (operator<<) family.
//   GameShared/GameClasses/Sound/Playback/aems/CgsAemsFactory.h (DWARF/source home;
//   the X360 overflow assert fires from CgsAemsFactory.h:248) +
//   its template body below.
//
// This TU homes the four explicit instantiations of the free operator<< that posts a
// fixed-size CSIS command record onto a CsisCommandQueue. Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   operator<< <CsisSetClassHandleCommand> @ 0x826C64A0  (posts 5 words)
//   operator<< <CsisUpdateCommand>         @ 0x826C6550  (posts 3 words)
//   operator<< <CsisCreateCommand>         @ 0x826C6600  (posts 4 words)
//   operator<< <CsisReleaseCommand>        @ 0x826C66B0  (posts 2 words)
// Each is the compiler's instantiation of one generic template body: post
// sizeof(T)/sizeof(uintptr_t) words (the X360 emits the literal 4/2/5/3 the sizeof
// folds to) through the queue's CommandQueue<>::PostCommand, and assert on overflow.
//
// REUSE (by name): CsisCommandQueue, CommandQueue<255u,uintptr_t>::PostCommand,
// CsisCommand::AsCommand() and CsisReleaseCommand are the committed types from
// CgsCommandQueue.h (this TU's owning class lives there); they are used, not forked.
//
// FLAG (irreconcilable committed homes -> the three sibling records are mirrored
// here): the other three CSIS command records (CsisCreateCommand /
// CsisSetClassHandleCommand / CsisUpdateCommand) are committed in CgsAemsFactory.h,
// but that header re-declares CsisCommand / CsisReleaseCommand / ECsisCommandType /
// CsisCommandQueue with shapes that differ from CgsCommandQueue.h, so the two headers
// cannot be included together. Because operator<< needs both the CsisCommandQueue ring
// (only in CgsCommandQueue.h) and every command record's size, the three sibling
// records are re-expressed here with the SAME word layout as CgsAemsFactory.h but
// re-parented onto CgsCommandQueue.h's CsisCommand (which carries AsCommand()). This
// duplication mirrors the pre-existing CsisCommand/CsisReleaseCommand duplication
// between the two committed headers; a full reconciliation of the two homes is a
// separate keystone task and is deliberately NOT attempted here.
// =============================================================================

namespace CgsSound
{
namespace Playback
{

// CgsAemsFactory.h:130 (DWARF). Set-class-handle command: 5 words (tag + 4 operands).
// Type tag E_CSIS_COMMAND_SET_CLASS_HANDLE (== 0). Word count posted: 5.
struct CsisSetClassHandleCommand : public CsisCommand
{
    // DWARF CgsAemsFactory.h:142..:145.
    Csis::ClassHandle* mpHandle;   // +0x04
    const char* mpName;            // +0x08
    uintptr_t muSystemCrc;         // +0x0C
    uintptr_t muInterfaceCrc;      // +0x10

    CsisSetClassHandleCommand(Csis::ClassHandle* lpHandle, const char* lpName,
                              uintptr_t luSystemCrc, uintptr_t luInterfaceCrc)   // CgsAemsFactory.h:121
        : CsisCommand(E_CSIS_COMMAND_SET_CLASS_HANDLE),
          mpHandle(lpHandle),
          mpName(lpName),
          muSystemCrc(luSystemCrc),
          muInterfaceCrc(luInterfaceCrc)
    {
    }

    CsisSetClassHandleCommand(uintptr_t luCommandCount, uintptr_t* lpuCommandBuffer);
};

// CgsAemsFactory.h:160 (DWARF). Create command: 4 words (tag + 3 operands).
// Type tag E_CSIS_COMMAND_CREATE (== 1). Word count posted: 4.
struct CsisCreateCommand : public CsisCommand
{
    // DWARF CgsAemsFactory.h:172..:174.
    Csis::ClassHandle* mpHandle;   // +0x04
    u32*               mpData;     // +0x08
    Csis::Class**      mppClass;   // +0x0C

    CsisCreateCommand(Csis::ClassHandle* lpHandle, u32* lpData, Csis::Class** lppClass)
        : CsisCommand(E_CSIS_COMMAND_CREATE),
          mpHandle(lpHandle),
          mpData(lpData),
          mppClass(lppClass)
    {
    }

    CsisCreateCommand(uintptr_t luCommandCount, uintptr_t* lpuCommandBuffer);
};

// CgsAemsFactory.h:212 (DWARF). Update command: 3 words (tag + 2 operands).
// Type tag E_CSIS_COMMAND_UPDATE (== 3). Word count posted: 3.
struct CsisUpdateCommand : public CsisCommand
{
    Csis::Class* mpClass;   // +0x04
    u32*         mpData;    // +0x08

    CsisUpdateCommand(Csis::Class* lpClass, u32* lpData)
        : CsisCommand(E_CSIS_COMMAND_UPDATE),
          mpClass(lpClass),
          mpData(lpData)
    {
    }

    CsisUpdateCommand(uintptr_t luCommandCount, uintptr_t* lpuCommandBuffer);
};

// DWARF CgsAemsFactory.h:133 / :165 / :192 / :217, header-inline (the asserts name that header): a command read back from
// the queue's words. AemsFactory::DoUpdate keeps what it loads of them in registers across the asserts' calls.
#define CGS_ARTIST_CGSAEMSFACTORY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Aems/CgsAemsFactory.h"
// ARTIST 0x826819E0.
inline CsisSetClassHandleCommand::CsisSetClassHandleCommand(uintptr_t luCommandCount,
                                                     uintptr_t* lpuCommandBuffer)
    : CsisCommand(static_cast<u32>(lpuCommandBuffer[0]))
{
    mpHandle = reinterpret_cast<Csis::ClassHandle*>(lpuCommandBuffer[1]);
    mpName = reinterpret_cast<const char*>(lpuCommandBuffer[2]);
    muSystemCrc = lpuCommandBuffer[3];
    muInterfaceCrc = lpuCommandBuffer[4];

    CGS_ASSERT_AT(sizeof(*this) / sizeof(uintptr_t) == luCommandCount,
        "sizeof(*this) / sizeof(uintptr_t) == luCommandCount",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 137);

    CGS_ASSERT_AT(E_CSIS_COMMAND_SET_CLASS_HANDLE == GetCommandType(),
        "E_CSIS_COMMAND_SET_CLASS_HANDLE == GetCommandType()",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 138);
}

// ARTIST 0x82681A90.
inline CsisCreateCommand::CsisCreateCommand(uintptr_t luCommandCount,
                                     uintptr_t* lpuCommandBuffer)
    : CsisCommand(static_cast<u32>(lpuCommandBuffer[0]))
{
    mpHandle = reinterpret_cast<Csis::ClassHandle*>(lpuCommandBuffer[1]);
    mpData   = reinterpret_cast<u32*>(lpuCommandBuffer[2]);
    mppClass = reinterpret_cast<Csis::Class**>(lpuCommandBuffer[3]);

    CGS_ASSERT_AT(sizeof(*this) / sizeof(uintptr_t) == luCommandCount,
        "sizeof(*this) / sizeof(uintptr_t) == luCommandCount",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 169);

    CGS_ASSERT_AT(E_CSIS_COMMAND_CREATE == GetCommandType(),
        "E_CSIS_COMMAND_CREATE == GetCommandType()",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 170);
}

// ARTIST 0x82681B38.
inline CsisReleaseCommand::CsisReleaseCommand(uintptr_t luCommandCount,
                                       uintptr_t* lpuCommandBuffer)
    : CsisCommand(static_cast<u32>(lpuCommandBuffer[0]))
{
    mpClass = reinterpret_cast<Csis::Class*>(lpuCommandBuffer[1]);

    CGS_ASSERT_AT(sizeof(*this) / sizeof(uintptr_t) == luCommandCount,
        "sizeof(*this) / sizeof(uintptr_t) == luCommandCount",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 195);

    CGS_ASSERT_AT(E_CSIS_COMMAND_RELEASE == GetCommandType(),
        "E_CSIS_COMMAND_RELEASE == GetCommandType()",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 196);
}

// ARTIST 0x82681BD0.
inline CsisUpdateCommand::CsisUpdateCommand(uintptr_t luCommandCount,
                                     uintptr_t* lpuCommandBuffer)
    : CsisCommand(static_cast<u32>(lpuCommandBuffer[0]))
{
    mpClass = reinterpret_cast<Csis::Class*>(lpuCommandBuffer[1]);
    mpData  = reinterpret_cast<u32*>(lpuCommandBuffer[2]);

    CGS_ASSERT_AT(sizeof(*this) / sizeof(uintptr_t) == luCommandCount,
        "sizeof(*this) / sizeof(uintptr_t) == luCommandCount",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 220);

    CGS_ASSERT_AT(E_CSIS_COMMAND_UPDATE == GetCommandType(),
        "E_CSIS_COMMAND_UPDATE == GetCommandType()",
            CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 221);
}

// CgsAemsFactory.h:240: post the record's words on the ring. The body stands in this header as in the original (its assert names it), so the
// callers' unit knows it: AemsPlayerVoice's constructor 0x826DA1E8. ARTIST's copies: SetClassHandle 0x826C64A0 (5 words), Update 0x826C6550
// (3), Create 0x826C6600 (4), Release 0x826C66B0 (2).
template <typename T>
CsisCommandQueue& CsisCommandQueue::operator<<(const T& lCommand)
{
    // DWARF local lbResult (CgsAemsFactory.h:244); the overflow assert streams its message (:248).
    bool lbResult = mQueue.PostCommand(
        static_cast<unsigned int>(sizeof(T) / sizeof(uintptr_t)),
        lCommand.AsCommand());

    CGS_ASSERT_STREAM_AT(lbResult, "Possibly need to increase CsisCommandQueue::E_QUEUE_LENGTH",
                         CGS_ARTIST_CGSAEMSFACTORY_H_FILE, 248);

    return *this;
}
#undef CGS_ARTIST_CGSAEMSFACTORY_H_FILE

} // namespace Playback
} // namespace CgsSound

#endif // CGS_SOUND_PLAYBACK_AEMS_CGSCSISCOMMANDQUEUE_H
