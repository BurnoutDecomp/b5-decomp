// =====================================================================================
// rw::audio::core::PlugIn -- member-function bodies.
//
// EARenderWare "rwaudio" plug-in base. Reconstructed from BURNOUT_X360_ARTIST.XEX;
// the PowerPC asm is authoritative for every store. No DecFIGS DWARF exists for this type. Each
// body is a store-for-store translation of the disassembly cited in rw/audio/core/PlugIn.h.
// =====================================================================================

#include "rw/audio/core/PlugIn.h"
#include "rw/audio/core/Voice.h" // PlugInConfig (the a4 record CreateInstance reads)
#include "rw/audio/core/Send.h"
namespace rw
{
namespace audio
{
namespace core
{

// -------------------------------------------------------------------------------------
// PlugIn::CreateInstance @0x82B6A818
// Placement-constructs a PlugIn over `self`, wires its links, and runs the factory's
// begin hook; on failure it virtually destroys/cleans up and returns null.
// -------------------------------------------------------------------------------------
PlugIn *PlugIn::CreateInstance(void *memory, Voice *voice, PlugInDescRunTime *pDesc,
                               PlugInConfig *apConfig, int inputChannels)
{
    PlugIn *self = static_cast<PlugIn *>(memory);
    self->mLatencyInSamples = 0.0f;          // stfs flt(0) -> 0x14
    self->mpVoice = voice;                     // stw a2 -> 0x08
    self->mDecaySamples = 0.0f;               // stfs flt(0) -> 0x18
    self->mpPlugInDescRunTime = pDesc;        // stw a3 -> 0x10
    self->mCpuTicks = 0;                      // stw 0 -> 0x1C
    self->mpSystemUseGetSystemAccessor = System::GetInstance(); // lwz off_83271928 ; stw -> 0x04
    self->mInputChannels = static_cast<u8>(inputChannels);             // stb a5 -> 0x20

    self->mOutputChannels =
        apConfig->outputChannels; // lbz 8(a4) -> stb 0x21

    if (!pDesc->CreateInstance(self, apConfig->pConstructorParams))
    {
        // ARTIST 0x82B6A87C..0x82B6A8A4 calls ReleaseEvent before the
        // slot-3 virtual destructor with the placement storage left in place.
        self->ReleaseEvent();
        self->~PlugIn();
        self = 0;
    }
    return self;
}

// -------------------------------------------------------------------------------------
// PlugIn::Event @0x82B6A8F8 forwards through native vtable slot 1.
void PlugIn::Event(int event, void* parameters)
{
    EventEvent(event, parameters);
}

// -------------------------------------------------------------------------------------
// PlugIn::GetAttribute @0x82B6A8C8
// Reads attribute `index` (8-byte stride) from the resolved attribute table.
// -------------------------------------------------------------------------------------
void PlugIn::GetAttribute(int index, f32 *outValue) const
{
    *outValue = mpAttribute[index].f32;
}

void PlugIn::GetAttribute(int index, f64 *outValue) const
{
    *outValue = mpAttribute[index].f64;
}

// -------------------------------------------------------------------------------------
// PlugIn::SetAttribute @0x82B6E848
// Queues a deferred attribute write into the System's command ring (one
// PlugInSetAttributeCommand slot -- 16 bytes on the X360), rather than writing
// immediately. Replayed later by SetAttributeHandler.
// -------------------------------------------------------------------------------------
PlugIn *PlugIn::SetAttribute(PlugIn *self, int index, f32 value)
{
    System *system = self->mpSystemUseGetSystemAccessor;        // lwz 4(self)
    u32 cursor = system->muDeferredRingCursor;                  // lwz 0x10B8
    PlugInSetAttributeCommand *cmd =                            // *(self+0x20)+cursor
        reinterpret_cast<PlugInSetAttributeCommand *>(system->mpDeferredRingBase + cursor);
    // RECORD STRIDE (X360-literal trap): the asm's `addi r9,r9,0x10` IS the console
    // sizeof(PlugInSetAttributeCommand) ({int(*)(Command*), PlugIn*, int, f32} = 4+4+4+4).
    // On the host the widened pointers make the same record 24 bytes, and ExecuteCommands
    // advances the ring by the handler's return -- SetAttributeHandler below likewise
    // returns sizeof(PlugInSetAttributeCommand) -- so the enqueue stride must be the HOST
    // sizeof, never the literal 16. The cursor is advanced before the fields are written,
    // exactly as the asm orders the stores.
    system->muDeferredRingCursor =
        cursor + static_cast<u32>(sizeof(PlugInSetAttributeCommand)); // X360: cursor += 0x10

    cmd->mfValue = value;                                       // stfs f1 -> +0xC
    cmd->handler = &PlugIn::SetAttributeHandler;              // stw &handler -> +0x00
    cmd->pObject = self;                                       // stw self -> +0x04
    cmd->miIndex = index;                                       // stw a2 -> +0x08
    return self;
}

// -------------------------------------------------------------------------------------
// PlugIn::SetAttributeHandler @0x82B6DBA0
// The deferred-command callback: performs the actual attribute store, then returns the
// consumed command size so the ring consumer can advance its cursor.
// -------------------------------------------------------------------------------------
int PlugIn::SetAttributeHandler(Command *cmd)
{
    PlugInSetAttributeCommand *c = static_cast<PlugInSetAttributeCommand *>(cmd);
    static_cast<PlugIn *>(c->pObject)->mpAttribute[c->miIndex].f32 = c->mfValue; // *(8*idx + *(target+0xC)) = value
    // The asm's `li r3,0x10` is the console sizeof(PlugInSetAttributeCommand); it must
    // stay identical to the producer's advance in SetAttribute above, so both sides use
    // the HOST sizeof (24 on x64).
    return static_cast<int>(sizeof(PlugInSetAttributeCommand)); // X360: li r3,0x10
}

// -------------------------------------------------------------------------------------
// off_820AA810 -- the base PlugIn vtable every plug-in's teardown reverts its +0x00
// slot to. ONE shared host sentinel (2026-08-25, audio-faithfulness wave 5): Route.cpp
// and Send.cpp used to each hold their own file-static slot for this SAME console
// object, so the "same vtable" had two distinct host addresses -- any cross-TU vptr
// compare would diverge. The sentinel is store-only today (no committed consumer
// dispatches or compares through it); the null-valued K*_BasePlugInVTable constants in
// the other plug-in TUs are the sibling modelling of the same word.
// -------------------------------------------------------------------------------------
static void* sBasePlugInVTableSlot = 0;
void* const gpBasePlugInVTableSentinel = &sBasePlugInVTableSlot;   // off_820AA810

} // namespace core
} // namespace audio
} // namespace rw
