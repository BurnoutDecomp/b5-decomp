#ifndef CGS_SOUND_PLAYBACK_CGSCOMMANDQUEUE_H
#define CGS_SOUND_PLAYBACK_CGSCOMMANDQUEUE_H

#include "types.hpp"

#include "types.hpp" // std::uintptr_t
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

namespace Csis { class Class; }

#define CGS_ARTIST_CGSCOMMANDQUEUE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsCommandQueue.h"

// =============================================================================
// GameShared/GameClasses/Sound/Playback/CgsCommandQueue.h  (DWARF home)
//
// CgsSound::Playback::CommandQueue<N, T>: a fixed-capacity single-producer/
// single-consumer ring of N command words, plus the CSIS command-queue family
// (CsisCommand / CsisReleaseCommand / CsisCommandQueue and the free operator<<
// that posts a typed command). Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// This TU's one bodied function is CgsSound::Playback::AemsPlayerVoice::Stop
// @ 0x826DAF10, defined in the sibling CgsCommandQueue.cpp. Stop builds a
// CsisReleaseCommand from the voice's outstanding request handle and posts it onto
// the owning factory's CsisCommandQueue, then clears the handle.
//
// FLAG (CROSS-TU callee): operator<< <CsisReleaseCommand> @ 0x826C66B0 is its own
// (not-yet-done) TU -- it forwards to CommandQueue::PostCommand and asserts on
// overflow. It is DECLARED here (so Stop can call it by name) and resolved at
// consolidation; NOT defined.
//
// FLAG (queue-owner reached BY NAME): the X360 computes the queue address from a
// member of the voice's RWAC base (`*(this+8) - 4 + 104`), an offset/downcast into
// the un-homed GenericRwacVoice/AemsFactory layout. The project rule forbids raw-
// offset member access, so CgsCommandQueue.cpp obtains the queue through a named
// accessor on a minimal modelled owner instead of reproducing that pointer math.
// =============================================================================

namespace CgsSound
{
namespace Playback
{

// CgsCommandQueue.h:45 (DWARF): CommandQueue<255u, std::uintptr_t>. A fixed ring of
// QUEUE_LENGTH command words with separate read/write cursors. Templated on the
// capacity and the stored word type.
template <unsigned int QUEUE_LENGTH, typename T>
struct CommandQueue
{
    // CgsCommandQueue.h:79..81 (DWARF).
    T   mauCommandQueue[QUEUE_LENGTH]; // +0    the command-word ring
    u32 mu32Read;                      // +N    consumer cursor
    u32 mu32Write;                     // +N+4  producer cursor

    // CgsCommandQueue.h:47/50.
    CommandQueue() : mu32Read(0u), mu32Write(0u) {}
    ~CommandQueue() {}

    // CgsCommandQueue.h:53. Advance the read cursor past consumed commands.
    void Update();

    // CgsCommandQueue.h:89. Post a multi-word command (auCount words at apWords);
    // returns false when the ring is full. The single-word overloads below are the
    // common case.
    bool PostCommand(unsigned int auCount, const T* apWords);
    // CgsCommandQueue.h:117. Pop a command: arCount words written through apWords.
    bool GetCommand(u32& lu32CommandCountInOut, T* lpuFirstCommmandOut);
    // CgsCommandQueue.h:148. Post a single-word command.
    bool PostCommand(unsigned int auWord);
    // CgsCommandQueue.h:162. Pop a single-word command.
    bool GetCommand(T& luCommandOut);
};

// CgsCommandQueue.h:117 (X360 0x826A78D0). Pop one command from the ring: the first
// popped word is the payload count; that many payload words are then popped into
// lpuFirstCommmandOut, but no more than the caller's capacity (the incoming count).
// Returns false if the ring underflows mid-pop (the read cursor is then rolled back).
template <unsigned int QUEUE_LENGTH, typename T>
bool CommandQueue<QUEUE_LENGTH, T>::GetCommand(u32& lu32CommandCountInOut, T* lpuFirstCommmandOut)
{
    CGS_ASSERT_AT(lpuFirstCommmandOut != 0, "lpuFirstCommmandOut", CGS_ARTIST_CGSCOMMANDQUEUE_H_FILE, 119);

    u32  lu32OldRead = mu32Read;
    u32  lu32Max     = lu32CommandCountInOut;
    bool lbResult    = GetCommand(lu32CommandCountInOut);

    if (lbResult && lu32Max >= lu32CommandCountInOut)
    {
        for (u32 lu32I = 0; lbResult && lu32I < lu32CommandCountInOut; ++lu32I)
        {
            lbResult = GetCommand(lpuFirstCommmandOut[lu32I]);
        }
    }

    if (!lbResult)
    {
        mu32Read = lu32OldRead;
    }

    return lbResult;
}

// CgsCommandQueue.h:162. Pop a single word; false when the ring is empty.
template <unsigned int QUEUE_LENGTH, typename T>
inline bool CommandQueue<QUEUE_LENGTH, T>::GetCommand(T& luCommandOut)
{
    if (mu32Read == mu32Write)
    {
        return false;
    }

    luCommandOut = mauCommandQueue[mu32Read];
    mu32Read = (mu32Read + 1) % QUEUE_LENGTH;
    return true;
}

// CgsCommandQueue.h:89 (X360 0x826AAAB8). Post a multi-word command: the count word
// auCount is written first, then auCount payload words from apWords. Advancing the
// write cursor onto the read cursor means the ring is full: PostCommand fails and the
// write cursor is rolled back to where it started, discarding the partial command.
template <unsigned int QUEUE_LENGTH, typename T>
bool CommandQueue<QUEUE_LENGTH, T>::PostCommand(unsigned int auCount, const T* apWords)
{
    CGS_ASSERT_AT(apWords != 0, "lpuFirstCommand", CGS_ARTIST_CGSCOMMANDQUEUE_H_FILE, 91);

    const u32 luSavedWrite = mu32Write; // rolled back on overflow

    // Push the count word.
    mauCommandQueue[mu32Write] = auCount;
    mu32Write = (mu32Write + 1) % QUEUE_LENGTH;
    bool lbOk = (mu32Write != mu32Read); // false once the write cursor catches the read

    // ARTIST 0x826AAB44..0x826AABAC: the back edge tests lbOk and jumps to the top, which tests the count
    // (`cmplw r7, r29; bge`): the loop condition is `lbOk && luIndex < auCount`.
    if (lbOk)
    {
        for (u32 luIndex = 0u; lbOk && luIndex < auCount; ++luIndex)
        {
            mauCommandQueue[mu32Write] = apWords[luIndex];
            mu32Write = (mu32Write + 1) % QUEUE_LENGTH;
            lbOk = (mu32Write != mu32Read);
        }
    }

    if (!lbOk)
        mu32Write = luSavedWrite;

    return lbOk;
}

// CgsAemsFactory.h:59 (DWARF). CSIS command discriminants.
enum ECsisCommandType
{
    E_CSIS_COMMAND_SET_CLASS_HANDLE = 0,
    E_CSIS_COMMAND_CREATE           = 1,
    E_CSIS_COMMAND_RELEASE          = 2,
    E_CSIS_COMMAND_UPDATE           = 3,
};

// CgsAemsFactory.h:40 (DWARF). Base of the CSIS command family: just the type word.
struct CsisCommand
{
    uintptr_t muCommandType; // +0

    explicit CsisCommand(ECsisCommandType aeType)
        : muCommandType(static_cast<uintptr_t>(aeType)) {}

    ECsisCommandType GetCommandType() const
    {
        return static_cast<ECsisCommandType>(muCommandType);
    }
    const uintptr_t* AsCommand() const { return &muCommandType; }

protected:
    explicit CsisCommand(u32 auType) : muCommandType(auType) {}
};

// CgsAemsFactory.h:182 (DWARF). "Release a CSIS class instance" command. Carries the
// class handle to release (modelled as a uintptr_t so the by-handle ctor the X360
// uses can store it directly, mirroring the {type, handle} pair Stop builds).
struct CsisReleaseCommand : public CsisCommand
{
    Csis::Class* mpClass; // +4  the class to release

    explicit CsisReleaseCommand(Csis::Class* lpClass)
        : CsisCommand(E_CSIS_COMMAND_RELEASE), mpClass(lpClass) {}

    CsisReleaseCommand(uintptr_t luCommandCount, uintptr_t* lpuCommandBuffer);
};

// CgsAemsFactory.h:230 (DWARF). The CSIS command queue: a 255-deep uintptr_t ring.
struct CsisCommandQueue
{
    static const unsigned int E_QUEUE_LENGTH = 255u;

    CommandQueue<E_QUEUE_LENGTH, uintptr_t> mQueue; // CgsAemsFactory.h:265

    // CgsAemsFactory.h:256. Pop one command's words.
    bool GetCommand(u32& arCount, uintptr_t* apWords) { return mQueue.GetCommand(arCount, apWords); }

    // DWARF CgsAemsFactory.h:240: the member template posting a typed command (ARTIST
    // decorations ??$?6V<Command>@...@CsisCommandQueue@...@QAAAAV012@ABV<Command>@12@@Z,
    // instances 0x826C64A0 / 0x826C6550 / 0x826C6600 / 0x826C66B0). Defined, with its four
    // explicit instantiations, in AEMS/CgsCsisCommandQueue.cpp.
    template <typename T>
    CsisCommandQueue& operator<<(const T& lCommand);
};


} // namespace Playback
} // namespace CgsSound

#endif // CGS_SOUND_PLAYBACK_CGSCOMMANDQUEUE_H
