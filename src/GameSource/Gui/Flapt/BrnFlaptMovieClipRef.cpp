#include <cstring>
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"

#include "GameSource/Gui/Flapt/BrnFlaptMovieClipInstance.h"  // BrnFlapt::MovieClipInstance
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"       // BrnFlapt::TextFieldRef
#include "GameShared/GameClasses/Containers/CgsHash.h"        // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"            // CGS_ASSERT
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h"  // CgsGraphics::Im2dTransform

// ============================================================================
// BrnFlapt::MovieClipRef member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//
// This TU (GameSource/Gui/Flapt/BrnFlaptMovieClipRef.cpp) bodies the navigation,
// named-lookup, timeline-playback and trigger-callback accessors. Every one is a
// thin forwarder onto the referenced live MovieClipInstance (held in the Ref's
// first slot, mpMovieClipInst), guarded by the X360's null-pointer asserts. The
// string-keyed lookups hash the NUL-terminated name first (length excludes the
// terminator, matching the inlined strlen the X360 emits) and pass the hash on.
//
// sret returns are modeled, per this module's house style (see FileRef /
// FlaptFileInstance), as an explicit lpOutRef first parameter that is written by
// the instance method and returned. The X360-baked source file/line cites are
// discarded per project convention; CGS_ASSERT supplies __FILE__/__LINE__.
//
// The transform accessors are inline in the header (DWARF declares them there).
// ============================================================================

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.cpp".

#define CGS_ARTIST_FLAPT_REF_FILE "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.cpp"

namespace BrnFlapt
{

// ---- FindChildMovieClip @ 0x8246C740 -------------------------------------
// Hash the name and ask the clip instance for the named child.
MovieClipRef MovieClipRef::FindChildMovieClip(const char* lpcName) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.cpp", 44);
    CGS_ASSERT_AT(lpcName != 0, "lpcName", "..\\..\\..\\GameSource\\Gui/Flapt/BrnFlaptMovieClipRef.cpp", 45);
    const u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcName), std::strlen(lpcName));
    MovieClipRef lClip;
    mpMovieClipInst->FindChildMovieClip(luHash, &lClip, lpcName);
    return lClip;
}

// ---- FindChildMovieClipOnFrame @ 0x8246C8B0 ------------------------------
// As FindChildMovieClip, but the instance restricts the search to the children
// placed on its current frame.
MovieClipRef MovieClipRef::FindChildMovieClipOnFrame(const char* lpcName) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 94);
    CGS_ASSERT_AT(lpcName != 0, "lpcName", CGS_ARTIST_FLAPT_REF_FILE, 95);

    u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcName),
                                                       std::strlen(lpcName));

    MovieClipRef lResult;
    mpMovieClipInst->FindChildMovieClipOnFrame(luHash, &lResult, lpcName);
    return lResult;
}

// ---- FindChildTextField @ 0x8246C7F8 -------------------------------------
// Hash the name and resolve the child text-field handle through the clip instance.
TextFieldRef MovieClipRef::FindChildTextField(const char* lpcName) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 74);
    CGS_ASSERT_AT(lpcName != 0, "lpcName", CGS_ARTIST_FLAPT_REF_FILE, 75);

    u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcName),
                                                       std::strlen(lpcName));

    TextFieldRef lResult;
    mpMovieClipInst->FindChildTextField(luHash, &lResult, lpcName);
    return lResult;
}

// ---- TryFindChildComponentRecursively @ 0x8246C968 -----------------------
// Assert the handle, the out buffer and the name (asm order: mpMovieClipInst,
// lpOutMovieClipRef, lpcName), hash the name, then forward; the instance
// performs the recursive descent and returns whether it found a match.
bool MovieClipRef::TryFindChildComponentRecursively(const char* lpcName,
                                                    MovieClipRef* lpOutMovieClipRef) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 115 /* ARTIST 0x8246C9A8 */);
    CGS_ASSERT_AT(lpOutMovieClipRef != 0, "lpOutMovieClipRef", CGS_ARTIST_FLAPT_REF_FILE, 116 /* ARTIST 0x8246C9CC */);
    CGS_ASSERT_AT(lpcName != 0, "lpcName", CGS_ARTIST_FLAPT_REF_FILE, 117 /* ARTIST 0x8246C9F0 */);

    u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcName),
                                                       std::strlen(lpcName));

    return mpMovieClipInst->TryFindChildComponentRecursively(luHash,
                                                             lpOutMovieClipRef,
                                                             lpcName);
}

// ---- GetParent @ 0x8246CA40 ----------------------------------------------
// Resolve the parent clip through the instance.
MovieClipRef MovieClipRef::GetParent() const
{
    MovieClipRef lResult;
    mpMovieClipInst->GetParent(&lResult);
    return lResult;
}

// ---- GotoAndPlayLabel @ 0x8246F388 ---------------------------------------
// Assert the handle, then forward the pre-hashed label and its debug name to the
// instance.
void MovieClipRef::GotoAndPlayLabel(u32 luLabelHash, const char* lpcDEBUGName) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0,
        "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 149 /* ARTIST 0x8246F3B4 */);

    mpMovieClipInst->GotoAndPlayLabel(luLabelHash, lpcDEBUGName);
}

// ---- GotoAndPlayLabel @ 0x8246F3E8 ---------------------------------------
// The string-keyed overload: assert the handle and the label, hash the label,
// then forward to the instance (which receives both the hash and the original
// string as the debug name).
void MovieClipRef::GotoAndPlayLabel(const char* lpcLabel) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 165);
    CGS_ASSERT_AT(lpcLabel != 0, "lpcLabel", CGS_ARTIST_FLAPT_REF_FILE, 166);

    u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcLabel),
                                                       std::strlen(lpcLabel));

    mpMovieClipInst->GotoAndPlayLabel(luHash, lpcLabel);
}

// ---- GotoAndStopLabel @ 0x8246F498 ---------------------------------------
// Assert the handle and the label, hash the label, then forward to the instance
// (which receives both the hash and the original string).
void MovieClipRef::GotoAndStopLabel(const char* lpcLabel) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0, "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 182 /* ARTIST 0x8246F4D4 */);
    CGS_ASSERT_AT(lpcLabel != 0, "lpcLabel", CGS_ARTIST_FLAPT_REF_FILE, 183 /* ARTIST 0x8246F4F8 */);

    u32 luHash = CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpcLabel),
                                                       std::strlen(lpcLabel));

    mpMovieClipInst->GotoAndStopLabel(luHash, lpcLabel);
}

// ---- SetFrameTriggerCallback @ 0x8246CAB8 --------------------------------
// Assert the handle and the callback, then install it on the instance. The
// callback is declared opaquely (void*) in the header to keep the instance
// type out of the Ref's declaration home; bridge it to the typed signature here.
void MovieClipRef::SetFrameTriggerCallback(void* lpCallback, void* lpUserData) const
{
    CGS_ASSERT_AT(mpMovieClipInst != 0,
        "mpMovieClipInst", CGS_ARTIST_FLAPT_REF_FILE, 229 /* ARTIST 0x8246CAEC */);
    CGS_ASSERT_AT(lpCallback != 0,
        "lpCallback", CGS_ARTIST_FLAPT_REF_FILE, 230 /* ARTIST 0x8246CB10 */);

    mpMovieClipInst->SetFrameTriggerCallback(
        reinterpret_cast<MovieClipInstance::FrameTriggerCallback>(lpCallback),
        lpUserData);
}

// ---- GetTriggerParameters @ 0x8246CAB0 -----------------------------------
// Tail-call forward to the instance; the X360 emits no assert here.
const TriggerParameters* MovieClipRef::GetTriggerParameters()
{
    return mpMovieClipInst->GetTriggerParameters();
}

}
