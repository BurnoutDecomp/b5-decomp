// =====================================================================================
// rw::audio::core::Voice -- member-function bodies.
//
// EARenderWare "rwaudio" mixing voice. Reconstructed from BURNOUT_X360_ARTIST.XEX; the
// PowerPC asm is authoritative for every store, offset and side-effect (see the byte-layout
// comment in rw/audio/core/Voice.h). No LegacySrc reference source and no DecFIGS DWARF exist for
// this type. Each body is a store-for-store translation of the cited disassembly, with the
// hand-rolled in-block sub-allocation restated through offsetof/sizeof/alignment.
// =====================================================================================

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

// Round `v` up to a multiple of `a` (a power of two).
static inline uintptr_t AlignUp(uintptr_t v, uintptr_t a)
{
    return (v + (a - 1)) & ~(a - 1);
}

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
    f32 mfPriority;           // +0x08
};

// -------------------------------------------------------------------------------------
// Voice::CreateInstance @0x82B6EC50
// -------------------------------------------------------------------------------------
Voice *Voice::CreateInstance(int processingStage, int numPlugIns, PlugInConfig *pPlugInConfigs,
                             PlugIn ***pPlugInPtrs, System *pSystem)
{
    Voice *pThis;

    // The Voice with its plug-in pointer array, the location descriptors, then each plug-in on 16 bytes.
    u32 size = static_cast<u32>(AlignUp(sizeof(Voice) + (numPlugIns - 1) * sizeof(PlugIn *), 8)) +
               numPlugIns * sizeof(VoiceStageData);
    for (int i = 0; i < numPlugIns; ++i)
        size = static_cast<u32>(AlignUp(size, 16)) +
               reinterpret_cast<VoiceStageGetSizeFn>(pPlugInConfigs[i].plugInHandle->pGetSize)(&pPlugInConfigs[i]);

    pSystem->New2<Voice>(&pThis, 0, size, 16, 0);
    if (pThis)
    {
        pThis->muBlockSize = size;
        for (int i = 0; i < numPlugIns; ++i)
            pThis->mpPlugIns[i] = 0;

        uintptr_t memory = AlignUp(reinterpret_cast<uintptr_t>(pThis) + sizeof(Voice) +
                                       (numPlugIns - 1) * sizeof(PlugIn *), 8);
        VoiceStageData *pPlugInLocationDescs = reinterpret_cast<VoiceStageData *>(memory);
        memory += numPlugIns * sizeof(VoiceStageData);

        pThis->mpName = "Unknown";
        pThis->mpSystem = pSystem;
        pThis->mucNumStages = static_cast<u8>(numPlugIns);
        pThis->mucState = 0;
        pThis->mucExpelImmediate = EXPELREASON_NOTEXPELLED;
        pThis->mucPriorityClass = static_cast<u8>(processingStage);
        pThis->mfVolume = 1.0f;
        pThis->mfFadeStart = 0.0f;
        pThis->mfParam2C = 0.0f;
        pThis->mfFadeEnd = 0.0f;
        pThis->muCreateStamp = pSystem->muFrameCounter;
        pThis->mfPriority = PRIORITY_PERMANENT;
        pThis->mucFlag45 = 0;
        pThis->miLastFrameCpuTicks = 0;
        pThis->mfAverageCpuTicks = 800.0f; // ARTIST 0x820FA090
        pThis->mafCpuTickHistory[0] = 800.0f;
        pThis->mafCpuTickHistory[1] = 800.0f;
        pThis->mpStageData = pPlugInLocationDescs;
        pThis->mcSourceStageIndex = 0xFF;

        u8 inputChannels = 0;
        for (int i = 0; i < numPlugIns; ++i)
        {
            PlugInDescRunTime *pDesc = pPlugInConfigs[i].plugInHandle;
            VoiceStageData *pLocation = &pThis->mpStageData[i];

            if (pDesc->mu8PlugInType <= 3)
                pThis->mcSourceStageIndex = static_cast<u8>(i);

            pLocation->muSampleCount = static_cast<u16>(
                reinterpret_cast<VoiceStageGetSizeFn>(pDesc->pGetSize)(&pPlugInConfigs[i]));
            memory = AlignUp(memory, 16);
            pThis->mpPlugIns[i] = PlugIn::CreateInstance(reinterpret_cast<PlugIn *>(memory), pThis, pDesc,
                                                         &pPlugInConfigs[i], inputChannels);
            memory += pLocation->muSampleCount;
            if (pThis->mpPlugIns[i])
            {
                pLocation->mpProcess = pDesc->pProcess;
                pLocation->mpPreProcess = pDesc->pPreProcess;
                inputChannels = pPlugInConfigs[i].outputChannels;
            }
            else
            {
                ReleaseImmediate(pThis, 1);
                return 0;
            }
        }

        *pPlugInPtrs = pThis->mpPlugIns;
        Command *pCom = reinterpret_cast<Command *>(pSystem->mpDeferredRingBase + pSystem->muDeferredRingCursor);
        // ARTIST 0x82B6EE74 advances by 8, the console sizeof(Command).
        pSystem->muDeferredRingCursor += sizeof(Command);
        pCom->handler = &Voice::CreateInstanceHandler;
        pCom->pObject = pThis;
        return pThis;
    }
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
        const u32 oldSize = pVoice->mpSystem->muActiveVoiceCapacity * sizeof(VoiceActiveNode);
        VoiceActiveNode *pNodes = static_cast<VoiceActiveNode *>(pVoice->mpSystem->mpAllocator->Alloc(
            newCapacity * sizeof(VoiceActiveNode), "rw::audio::core::System::mpVoiceListNodes", 1, 16, 0));
        if (pNodes)
        {
            XMemCpy(pNodes, pVoice->mpSystem->mppVoiceListNodes, oldSize);
            pVoice->mpSystem->mpAllocator->Free(pVoice->mpSystem->mppVoiceListNodes, 0);
            pVoice->mpSystem->mppVoiceListNodes = pNodes;
            pVoice->mpSystem->muActiveVoiceCapacity = static_cast<u16>(newCapacity);
        }
        else
        {
            // Allocation failed: mark the voice expelled and park it on the expelled list.
            pVoice->mucState = 2;
            pVoice->mucExpelImmediate = EXPELREASON_ERROR;
            pVoice->mpSystem->mExpelledVoiceList.Push(&pVoice->mExpelLink);
            return sizeof(Command);
        }
    }

    // Insert in processing-stage order, ahead of the first voice at the same or a later stage.
    int i;
    for (i = 0; i < pVoice->mpSystem->muActiveVoiceCount; ++i)
    {
        if (pVoice->mucPriorityClass <= pVoice->mpSystem->mppVoiceListNodes[i].mpVoice->mucPriorityClass)
            break;
    }

    std::memmove(&pVoice->mpSystem->mppVoiceListNodes[i + 1], &pVoice->mpSystem->mppVoiceListNodes[i],
                 (pVoice->mpSystem->muActiveVoiceCount - i) * sizeof(VoiceActiveNode));
    pVoice->mpSystem->mppVoiceListNodes[i].mpVoice = pVoice;
    pVoice->mpSystem->mppVoiceListNodes[i].muKey = pVoice->muBlockSize;
    ++pVoice->mpSystem->muActiveVoiceCount;
    return sizeof(Command); // ARTIST 0x82B6C158: 8
}

// -------------------------------------------------------------------------------------
// Voice::ExpelAfterDecay @0x82B6BFD8
// -------------------------------------------------------------------------------------
Voice *Voice::ExpelAfterDecay(Voice *self)
{
    if (self->mucState)
        return self;

    self->mfFadeEnd = self->mfFadeStart;
    self->mucState = 1;
    self->mpSystem->mpExpelAfterDecayList[self->mpSystem->muExpelAfterDecayCount] = self;
    ++self->mpSystem->muExpelAfterDecayCount;
    return self;
}

// -------------------------------------------------------------------------------------
// Voice::ExpelImmediate @0x82B6E030
// -------------------------------------------------------------------------------------
void Voice::ExpelImmediate(ExpelReason reason)
{
    if (mucState != 2)
    {
        mucState = 2;
        mucExpelImmediate = static_cast<u8>(reason);
        miLastFrameCpuTicks = 0;
        mfAverageCpuTicks = 0.0f;
        mafCpuTickHistory[0] = 0.0f;
        mafCpuTickHistory[1] = 0.0f;

        // ARTIST 0x82B6E0A0 reloads the stage count each pass and compares unsigned.
        for (u32 i = 0; i < mucNumStages; ++i)
            mpPlugIns[i]->mCpuTicks = 0;

        RemoveActiveVoice(this);
        mpSystem->mExpelledVoiceList.Push(&mExpelLink);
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
    for (int i = 0; i < self->mucNumStages; ++i)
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
        system->mExpelledVoiceList.Remove(&self->mExpelLink);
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
        if (self->mpSystem->mppVoiceListNodes[index].mpVoice == self)
        {
            System::RemoveVoiceFromExpulsionCandidateList(self->mpSystem, self);

            --self->mpSystem->muActiveVoiceCount;
            std::memmove(&self->mpSystem->mppVoiceListNodes[index], &self->mpSystem->mppVoiceListNodes[index + 1],
                         sizeof(VoiceActiveNode) * (self->mpSystem->muActiveVoiceCount - index));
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
    cmd->mfPriority = priority;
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
    static_cast<Voice *>(c->pObject)->mfPriority = c->mfPriority;
    return static_cast<int>(sizeof(VoiceSetPriorityCommand)); // X360: li r3,0xC
}

} // namespace core
} // namespace audio
} // namespace rw
