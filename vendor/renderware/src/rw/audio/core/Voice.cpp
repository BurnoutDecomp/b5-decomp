// =====================================================================================
// rw::audio::core::Voice -- member-function bodies.
//
// EARenderWare "rwaudio" mixing voice. Reconstructed from BURNOUT_X360_ARTIST.XEX; the
// PowerPC asm is authoritative for every store, offset and side-effect (see the byte-layout
// comment in rw/audio/core/Voice.h). No DecFIGS DWARF exists for this type. Each body is a
// store-for-store translation of the cited disassembly, with the hand-rolled in-block
// sub-allocation restated through offsetof/sizeof/alignment.
// =====================================================================================

#include "rw/audio/core/ibase.h"
#include "rw/audio/core/Voice.h"

#include "rw/audio/core/private/pbase.h" // PRIORITY_PERMANENT, PI, CPU_CLOCK_MULTIPLIER
#include "rw/audio/core/AiffWriter.h"
#include "rw/audio/core/Rechannel.h"
#include "rw/audio/core/Route.h"
#include "rw/audio/core/Send.h"
#include "rw/audio/core/plugins/HighPassButterworth.h"
#include "rw/audio/core/plugins/Limiter1.h"
#include "rw/audio/core/plugins/LowPassButterworth.h"
#include "rw/audio/core/plugins/Pan2D.h"
#include "rw/audio/core/plugins/Pan2D1.h"
#include "rw/audio/core/plugins/ReverbModel1.h"

#include <cstddef> // offsetof, size_t
#include "types.hpp" // uintptr_t
#include <cstring> // std::memmove

// XMemCpy -- the Xbox 360 platform block copy (defined in the platform CRT; declared here,
// as in Decoder.cpp). Byte-wise copy, dst/src/count.
#include <xtl.h> // XMemCpy (xbox.h: PVOID XMemCpy(PVOID, CONST VOID*, SIZE_T))

namespace rw
{
namespace audio
{
namespace core
{

// (The former VoiceStageDesc local view over the then-opaque PlugInDescRunTime is
// RETIRED -- descriptor-record wave 2026-08-28: PlugIn.h types the record in full,
// and the console-offset pad the view carried would have misread a host-width
// record past the pointer block. Reads below go through the real type BY NAME;
// the GetSize dispatch cast happens at the one call site, exactly where the
// console's generic dispatch is.)
typedef u32 (*VoiceStageGetSizeFn)(const PlugInConfig *config);

// The deferred-command records the Voice methods push into the System ring buffer. Each is
// { handler, voice[, payload] }; replayed later by the matching *Handler.
//
// RECORD-STRIDE RULE (X360-literal trap): for every record below the producer's cursor
// advance and the handler's return are BOTH that record's size. The X360 immediates
// (8 / 8 / 0xC) are the CONSOLE sizeofs, computed with 4-byte pointers; the host records
// are 16 / 16 / 24 because the handler and voice pointers widened. Both sides therefore
// use `sizeof(...)`, never the console literal -- otherwise each enqueue overruns its
// reserved stride and the replay walk dispatches through the previous record's tail.
struct VoiceSetPriorityCommand : Command
{
    f32 mPriority;           // +0x08
};

// -------------------------------------------------------------------------------------
// Voice::CreateInstance @0x82B6EC50
// -------------------------------------------------------------------------------------
Voice *Voice::CreateInstance(int processingStage, int numPlugIns, PlugInConfig *pPlugInConfigs,
                             PlugIn ***pPlugInPtrs, System *pSystem)
{
    Voice *pThis;
    int inputChannels;
    u32 memory;

    // The Voice with its plug-in pointer array, the location descriptors, then each plug-in on 16 bytes.
    u32 arraySize = (numPlugIns - 1) * sizeof(PlugIn *);
    u32 size = sizeof(Voice) + arraySize;
    LinearAllocAddSize(size, numPlugIns * sizeof(PlugInLocationDesc), 8);
    for (int i = 0; i < numPlugIns; ++i)
    {
        PlugInDescRunTime *pDesc = pPlugInConfigs[i].plugInHandle;
        LinearAllocAddSize(size, reinterpret_cast<VoiceStageGetSizeFn>(pDesc->pGetSize)(&pPlugInConfigs[i]), 16);
    }

    pSystem->New2<Voice>(&pThis, 0, size, 16, 0);
    if (!pThis)
        goto abort;

    pThis->mSize = size;
    for (int i = 0; i < numPlugIns; ++i)
        pThis->mpPlugIns[i] = 0;

    pThis->mpName = "Unknown";
    pThis->mpSystem = pSystem;
    pThis->mNumPlugIns = static_cast<u8>(numPlugIns);
    pThis->mState = 0;
    pThis->mExpelReason = EXPELREASON_NOTEXPELLED;
    pThis->mProcessingStage = static_cast<u8>(processingStage);
    pThis->mPitch = 1.0f;
    pThis->mDecaySamples = 0.0f;
    pThis->mDecayEatenSamples = 0.0f;
    pThis->mExpelAfterDecaySamples = 0.0f;
    pThis->mCreationTimeStamp = pSystem->muFrameCounter;
    pThis->mPriority = PRIORITY_PERMANENT;
    pThis->mDiscontinuityPlugIn = 0;
    pThis->mCpuTicks = 0;
    pThis->mCpuCycleAverager.OverRide(51200.0f); // 800 averaged, ARTIST 0x820FA090

    inputChannels = 0;
    memory = reinterpret_cast<u32>(pThis) + sizeof(Voice) + arraySize;
    LinearAlloc(pThis->mpPlugInLocationDescs, memory, numPlugIns * sizeof(PlugInLocationDesc), 8);
    pThis->mInputPlugInStartPoint = 0xFF;

    for (int i = 0; i < numPlugIns; ++i)
    {
        PlugInLocationDesc *pLocation = &pThis->mpPlugInLocationDescs[i];
        PlugInDescRunTime *pDesc = pPlugInConfigs[i].plugInHandle;

        if (pDesc->mu8PlugInType <= 3)
            pThis->mInputPlugInStartPoint = static_cast<u8>(i);

        pLocation->instanceSize = static_cast<u16>(
            reinterpret_cast<VoiceStageGetSizeFn>(pDesc->pGetSize)(&pPlugInConfigs[i]));
        void *pMemory;
        LinearAlloc(pMemory, memory, pLocation->instanceSize, 16);
        pThis->mpPlugIns[i] = PlugIn::CreateInstance(pMemory, pThis, pDesc, &pPlugInConfigs[i], inputChannels);
        if (!pThis->mpPlugIns[i])
            goto abort;

        pLocation->pProcess = pDesc->pProcess;
        pLocation->pPreProcess = pDesc->pPreProcess;
        inputChannels = pPlugInConfigs[i].outputChannels;
    }

    *pPlugInPtrs = pThis->mpPlugIns;
    pSystem->SetHandler(&Voice::CreateInstanceHandler, pThis);

    return pThis;

    // The only label the X360 audio PDB records in this function. Its lines put one shared
    // `return 0` behind the release; ARTIST has both behind the epilogue (0x82B6EE8C).
abort:
    if (pThis)
        ReleaseImmediate(pThis, 1);

    return 0;
}

// -------------------------------------------------------------------------------------
// Voice::CreateInstanceHandler @0x82B6C020
// -------------------------------------------------------------------------------------
int Voice::CreateInstanceHandler(Command *pCom)
{
    Voice *pVoice = static_cast<Voice *>(pCom->pObject);

    if (pVoice->mpSystem->muActiveVoiceCount >= pVoice->mpSystem->muActiveVoiceCapacity)
    {
        // The active-voice array is full: grow it by 32 slots.
        const int newCapacity = pVoice->mpSystem->muActiveVoiceCapacity + 32;
        const u32 newSize = newCapacity * sizeof(VoiceListNode);
        const u32 oldSize = pVoice->mpSystem->muActiveVoiceCapacity * sizeof(VoiceListNode);
        VoiceListNode *pNodes = static_cast<VoiceListNode *>(pVoice->mpSystem->Alloc(
            newSize, "rw::audio::core::System::mpVoiceListNodes", 16, 0));
        if (pNodes)
        {
            XMemCpy(pNodes, pVoice->mpSystem->mppVoiceListNodes, oldSize);
            pVoice->mpSystem->Free(pVoice->mpSystem->mppVoiceListNodes, 0);
            pVoice->mpSystem->mppVoiceListNodes = pNodes;
            pVoice->mpSystem->muActiveVoiceCapacity = static_cast<u16>(newCapacity);
        }
        else
        {
            // Allocation failed: mark the voice expelled and park it on the expelled list.
            pVoice->mState = 2;
            pVoice->mExpelReason = EXPELREASON_ERROR;
            pVoice->mpSystem->mExpelledVoiceList.Push(&pVoice->mExpelNode);
            return sizeof(Command);
        }
    }

    // Insert in processing-stage order, ahead of the first voice at the same or a later stage.
    int i;
    for (i = 0; i < pVoice->mpSystem->muActiveVoiceCount; ++i)
    {
        if (pVoice->mProcessingStage <= pVoice->mpSystem->mppVoiceListNodes[i].pVoice->mProcessingStage)
            break;
    }

    std::memmove(&pVoice->mpSystem->mppVoiceListNodes[i + 1], &pVoice->mpSystem->mppVoiceListNodes[i],
                 (pVoice->mpSystem->muActiveVoiceCount - i) * sizeof(VoiceListNode));
    pVoice->mpSystem->mppVoiceListNodes[i].pVoice = pVoice;
    pVoice->mpSystem->mppVoiceListNodes[i].size = pVoice->mSize;
    ++pVoice->mpSystem->muActiveVoiceCount;
    return sizeof(Command); // ARTIST 0x82B6C158: 8
}

// -------------------------------------------------------------------------------------
// Voice::ExpelAfterDecay @0x82B6BFD8
// -------------------------------------------------------------------------------------
Voice *Voice::ExpelAfterDecay(Voice *self)
{
    if (self->mState)
        return self;

    self->mExpelAfterDecaySamples = self->mDecaySamples;
    self->mState = 1;
    self->mpSystem->mpExpelAfterDecayList[self->mpSystem->muExpelAfterDecayCount] = self;
    ++self->mpSystem->muExpelAfterDecayCount;
    return self;
}

// -------------------------------------------------------------------------------------
// Voice::ExpelImmediate @0x82B6E030
// -------------------------------------------------------------------------------------
void Voice::ExpelImmediate(ExpelReason reason)
{
    if (mState != 2)
    {
        mState = 2;
        mExpelReason = static_cast<u8>(reason);
        mCpuTicks = 0;
        mCpuCycleAverager.OverRide(0.0f);

        // ARTIST 0x82B6E0A0 reloads the stage count each pass and compares unsigned.
        for (u32 i = 0; i < mNumPlugIns; ++i)
            mpPlugIns[i]->mCpuTicks = 0;

        RemoveActiveVoice(this);
        mpSystem->mExpelledVoiceList.Push(&mExpelNode);
    }
}

// -------------------------------------------------------------------------------------
// Voice::Release @0x82B6EEA0 -- queue the release-handler command (one
// Command slot -- 8 bytes on the X360).
// -------------------------------------------------------------------------------------
Voice *Voice::Release(Voice *self)
{
    System *system = self->mpSystem;
    u32 cursor = system->muDeferredRingCursor;
    Command *cmd =
        reinterpret_cast<Command *>(system->mpDeferredRingBase + cursor);
    // X360 `addi r10,r10,8` == console sizeof(Command); host = 16.
    system->muDeferredRingCursor = cursor + static_cast<u32>(sizeof(Command));
    cmd->handler = &Voice::ReleaseHandler;
    cmd->pObject = self;
    return self;
}

// -------------------------------------------------------------------------------------
// Voice::ReleaseHandler @0x82B6E0F8 -- deferred: ReleaseImmediate(voice, 0).
// -------------------------------------------------------------------------------------
int Voice::ReleaseHandler(Command *cmd)
{
    Voice *voice = static_cast<Voice *>(cmd->pObject);
    Voice::ReleaseImmediate(voice, 0);
    return static_cast<int>(sizeof(Command)); // X360: li r3,8
}

// -------------------------------------------------------------------------------------
// Voice::ReleaseImmediate @0x82B6DF38
// -------------------------------------------------------------------------------------
void Voice::ReleaseImmediate(Voice *self, u8 keepInList)
{
    // ARTIST 0x82B6DF4C..0x82B6DFA8: a signed int index (cmpw against the stage count), the slot
    // re-read for each virtual call (ReleaseEvent through slot 0, then the virtual destructor
    // through slot 3 with flags 0).
    for (int i = 0; i < self->mNumPlugIns; ++i)
    {
        if (self->mpPlugIns[i])
        {
            self->mpPlugIns[i]->ReleaseEvent();
            self->mpPlugIns[i]->~PlugIn();
        }
    }

    // If the voice was not on the active list (and we are not asked to keep it linked),
    // unlink it from the expelled list.
    if (!keepInList && !Voice::RemoveActiveVoice(self))
    {
        System *system = self->mpSystem;
        system->mExpelledVoiceList.Remove(&self->mExpelNode);
    }

    // Free the voice block back through the System allocator (the X360 r3 return is the
    // untouched allocator pointer, unused by every caller).
    self->mpSystem->mpAllocator->Free(self, 0);
}

// -------------------------------------------------------------------------------------
// Voice::RemoveActiveVoice @0x82B6C1A8
// -------------------------------------------------------------------------------------
bool Voice::RemoveActiveVoice(Voice *self)
{
    // ARTIST 0x82B6C1B8..0x82B6C238: a signed walk over the active count, and every access
    // after the call re-reads the voice's System pointer.
    for (int index = 0; index < self->mpSystem->muActiveVoiceCount; ++index)
    {
        if (self->mpSystem->mppVoiceListNodes[index].pVoice == self)
        {
            System::RemoveVoiceFromExpulsionCandidateList(self->mpSystem, self);

            --self->mpSystem->muActiveVoiceCount;
            std::memmove(&self->mpSystem->mppVoiceListNodes[index], &self->mpSystem->mppVoiceListNodes[index + 1],
                         sizeof(VoiceListNode) * (self->mpSystem->muActiveVoiceCount - index));
            return true;
        }
    }
    return false;
}

// -------------------------------------------------------------------------------------
// Voice::SetPriority @0x82B6EED0 -- queue the set-priority command (one
// VoiceSetPriorityCommand slot -- 12 bytes on the X360).
// -------------------------------------------------------------------------------------
Voice *Voice::SetPriority(Voice *self, f32 priority)
{
    System *system = self->mpSystem;
    u32 cursor = system->muDeferredRingCursor;
    VoiceSetPriorityCommand *cmd =
        reinterpret_cast<VoiceSetPriorityCommand *>(system->mpDeferredRingBase + cursor);
    // X360 `addi r9,r9,0xC` == console sizeof(VoiceSetPriorityCommand) ({4,4,4}); the host
    // record is 24 (widened pointers + tail padding to the 8-byte alignment).
    system->muDeferredRingCursor = cursor + static_cast<u32>(sizeof(VoiceSetPriorityCommand));
    cmd->mPriority = priority;
    cmd->handler = &Voice::SetPriorityHandler;
    cmd->pObject = self;
    return self;
}

// -------------------------------------------------------------------------------------
// Voice::SetPriorityHandler @0x82B6E128 -- deferred: write the queued priority.
// -------------------------------------------------------------------------------------
int Voice::SetPriorityHandler(Command *cmd)
{
    VoiceSetPriorityCommand *c = static_cast<VoiceSetPriorityCommand *>(cmd);
    static_cast<Voice *>(c->pObject)->mPriority = c->mPriority;
    return static_cast<int>(sizeof(VoiceSetPriorityCommand)); // X360: li r3,0xC
}

} // namespace core
} // namespace audio
} // namespace rw
