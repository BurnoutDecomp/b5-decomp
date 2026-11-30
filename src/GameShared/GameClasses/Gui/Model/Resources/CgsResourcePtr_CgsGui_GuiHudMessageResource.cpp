namespace CgsGui { struct GuiHudMessageResource; }
namespace CgsResource { template <class Type> struct ResourcePtr; }

namespace
{
    // ARTIST 8267A448 uses the relative path. The const accessor at 824FBC90 uses the absolute path.
    inline bool UseRelativeAssertPath(CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource>*)
    {
        return true;
    }

    inline bool UseRelativeAssertPath(const CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource>*)
    {
        return false;
    }
}

#define CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS_FOR(Type) UseRelativeAssertPath(this)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#undef CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS_FOR
#undef CGS_RESOURCE_PTR_MATCH_ABSOLUTE_ASSERTS
// Per-instantiation TU for CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource>
// (the "CgsGui::GuiHudMessageResource>" templated-instance ledger id). The body IS the
// generic non-const accessor inline in CgsResourcePtr.h; this .cpp only forces the
// out-of-line emission of the one symbol the X360 ARTIST build attested.
//
//   operator->()  @ 0x8267A448  (non-const; baked CgsResourcePtr.h line 544 = 0x220)
//
// X360 @0x8267A448 (verified store-for-store against the assembly):
//   lwz  r11, 0(r28)         ; load mpResourceMemory (the +0 word)
//   cmplwi r11, 0            ; null-test it
//   bne  ...skip-assert      ; if non-null, skip
//   <BeginAssert/Clear/FireAssert/EndAssert with msg
//    "Can not instance resource pointer - it has no main memory resource\n",
//    baked file CgsResourcePtr.h line 0x220 (544)>
//   lwz  r3, 0(r28)          ; return mpResourceMemory DIRECTLY (single deref)
// This is the generic ResourcePtr<Type>::operator->() non-const: a SINGLE load of
// offset 0, the "instance" assert at line 544, return the resource pointer. (Contrast
// the Font sibling @0x823C1C20 which double-derefs; this one does not.) The assert
// preserves the original relative path and line.
//
// GuiHudMessageResource stays an INCOMPLETE forward declaration: the accessor only
// static_casts void* mpResourceMemory to GuiHudMessageResource* and returns it, which
// needs only an incomplete class type, never a member access or a dereference. (The
// payload struct's full definition + its FixUp live in CgsGuiHudMessage.cpp.)
template CgsGui::GuiHudMessageResource*
    CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource>::operator->();

// operator->() const  @ 0x824FBC90  (IDA-truncated symbol "CgsGui::GuiHudMessageResourc";
// baked CgsResourcePtr.h line 0x233 = 563 = the CONST operator-> arm). The const sibling of
// the accessor above: the same single load of offset 0 (mpResourceMemory), the same "instance"
// assert at line 563, and a single deref returning the const resource pointer. Verified
// store-for-store against the assembly:
//   lwz  r11, 0(r28)   ; load mpResourceMemory
//   cmpwi r11, 0       ; null-test
//   bne  ...skip       ; non-null -> skip the assert
//   <BeginAssert/Clear/FireAssert(line 563)/EndAssert, msg
//    "Can not instance resource pointer - it has no main memory resource\n">
//   lwz  r3, 0(r28)    ; return mpResourceMemory DIRECTLY (single deref)
// The HudMessageController const getters (GetMessageHashFromIndex / GetMessageParamCount /
// GetMessageParamType / GetNextMessageIdInGroup / ... ) call this const accessor. Its assert preserves
// the original absolute path and line.
template const CgsGui::GuiHudMessageResource*
    CgsResource::ResourcePtr<CgsGui::GuiHudMessageResource>::operator->() const;
