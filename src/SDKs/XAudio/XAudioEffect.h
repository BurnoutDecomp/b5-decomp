#pragma once

// ===========================================================================
// XAUDIO::CEffect -- the XAudio effect object in BURNOUT_X360_ARTIST.XEX. This
// header is the canonical OWNING home for:
//
//     XAUDIO::CEffect::GetContext               @ 0x8295F4A8
//     XAUDIO::CEffect::`scalar deleting destructor' @ 0x82961060
//
// There is no reference source and no DWARF for this TU, so the SHAPE is
// reconstructed from the X360 asm. `XAUDIO` is an external middleware boundary,
// so its identifiers are preserved verbatim per the naming convention.
//
// Layout / behaviour from the asm:
//   - Polymorphic: the deleting destructor @ 0x82961060 stores its vtable
//     pointer (off_82108FF4) into *this and, when the deleting flag's low bit
//     is set, releases `this` through the XAudio XMem manager
//     (XMemFree(&unk_83222C40, this, 0x61820000)) -- a class-specific
//     `operator delete`.
//   - GetContext @ 0x8295F4A8: `*a2 = *(this + 8); return 0;` -- reads the
//     context pointer stored at byte offset +8 and writes it through the
//     caller's out-parameter, returning 0 (S_OK). With the vptr at +0 this puts
//     a single 4-byte word at +4 ahead of the context; its role is not used by
//     either function in this TU, so it is modelled as a flagged reserved word
//     to land mpContext at the asm's +8.
// ===========================================================================

#include "types.hpp"

namespace XAUDIO
{

// The leading words every effect's creation parameters start with, as far as CEffect's constructor reads them:
// ARTIST 0x82964444 loads the context pointer at +4 inside the inlined CEffect construction. FLAG: reconstructed
// from that one read; the word at +0 is not read by any function of this TU.
struct SEffectCreateParams
{
    u32   muReserved0;  // +0x00
    void* mpContext;    // +0x04
};
class CEffect
{
public:
    // Header-inline (ARTIST holds no CEffect constructor function): CSourceEffect's constructor
    // (0x82964418) seats the vtable (0x82964428..0x8296443C), `this[1] = 1` (0x82964434 / 0x82964440) and
    // the context word (0x82964444 / 0x82964448, `lwz r11,4(r4) ; stw r11,8(r31)`) before it calls the
    // CSourceStream constructor. FLAG: the creation-parameter record is only known by the word the constructor reads
    // (+4, the context); no DWARF or reference source declares it.
    explicit CEffect(const SEffectCreateParams* apParams) : muReserved4(1), mpContext(apParams->mpContext) {}
    // Out-of-line virtual destructor: anchors the vtable (off_82108FF4); the
    // X360 scalar deleting destructor @ 0x82961060 is its compiler-synthesised
    // thunk.
    virtual ~CEffect();

    // @ 0x8295F4A8 -- write the stored context pointer (+8) through *ppContext
    // and return 0 (S_OK). Signature mirrors the asm out-param store width
    // (a full pointer word).
    s32 GetContext(void** ppContext);

    // Class-specific deallocation routing through the XAudio XMem manager.
    void operator delete(void* pMemory);

protected:
    // +4: a reserved word that precedes mpContext in the X360 layout. This TU's
    // own functions do not read it; the derived CSourceEffect ctor seats it to 1
    // (`this[1] = 1`), so it is protected rather than private.
    u32   muReserved4; // +4

    // +8: the context pointer GetContext returns (lwz r11, 8(r3)). The derived
    // CSourceEffect seats it in its ctor and reads it in CompletePacket, so it is
    // protected rather than private.
    void* mpContext;   // +8
};

// ===========================================================================
// VTABLE NOTE (class:XAUDIO::CEngine asm, wave W40). The engine's teardown does
// NOT dispatch the CEffect vtable: CEngine::~CEngine releases its effect MANAGERS
// through the free function `XAudioEffectManager_Release` (not a CEffect virtual),
// and CEngine never calls a CEffect method directly. So this wave adds NO new
// attested CEffect vtable slot beyond the destructor (slot 0) / operator delete
// already modelled here. The CRoutedVoice per-route effect teardown that DOES
// dispatch a CEffect vtable slot remains deferred in its own TU until that offset
// is attested (see XAudioRoutedVoice.cpp); no slot is fabricated here.
// ===========================================================================

} // namespace XAUDIO
