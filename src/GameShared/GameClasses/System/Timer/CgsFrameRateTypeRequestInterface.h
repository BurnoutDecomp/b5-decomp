#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/Timer/CgsFrameRate.h" // CgsSystem::EFrameRateManagerType
#include "GameShared/GameClasses/Core/CgsAssert.h"

// CgsSystem::FrameRateTypeRequestInterface -- the per-frame request a consumer
// posts to change the game's frame-rate manager type (single / capped-multiple /
// uncapped-multiple). At most one change request may be live per frame; Append
// folds a second request in and asserts when both sides are already flagged. The
// layout and method surface are pinned by the DecFIGS DWARF
// (System/Timer/CgsFrameRateTypeRequestInterface.h) and ARTIST's Append asm @0x823A7D10:
//   +0x00  meRequestedFrameRateType        (EFrameRateManagerType; lwz/stw 0(rN))
//   +0x04  mbIsFrameRateTypeChangeRequested (bool; lbz/stb 4(rN))
// The object is 8 bytes with natural 4-byte alignment. BrnGameStateModuleIO's former
// 12-byte opaque span included four bytes outside this object.
//
// Clear and the direct member accessors preserve the ARTIST stores/loads. Request
// records the enum and then marks it valid. Append @0x823A7D10 folds another pending
// request in and asserts on a genuine conflict (both sides already flagged).
namespace CgsSystem
{
    struct FrameRateTypeRequestInterface
    {
        void Clear();
        bool IsFrameRateTypeChangeRequested() const;
        EFrameRateManagerType GetRequestedFrameRateTypeChange() const;
        void RequestFrameRateTypeChange(EFrameRateManagerType leType);

        // @0x823A7D10 (this TU) -- combine another pending request into this one.
        void Append(const FrameRateTypeRequestInterface& lrOther);

    private:
        EFrameRateManagerType meRequestedFrameRateType;         // +0x00
        bool                  mbIsFrameRateTypeChangeRequested; // +0x04
    };

    // Clear, IsFrameRateTypeChangeRequested, GetRequestedFrameRateTypeChange and RequestFrameRateTypeChange are
    // header-inline (DWARF h:40..:53; ARTIST exports no symbol for any of them, and the assert text
    // "mbIsFrameRateTypeChangeRequested" carries this header's line 113 at its inlined site). Append stays
    // out-of-line (ARTIST 0x823A7D10).
    #define CGS_ARTIST_CGSFRAMERATETYPEREQUESTINTERFACE_FILE "..\\..\\..\\GameShared\\GameClasses\\System/Timer/CgsFrameRateTypeRequestInterface.h"

    // ARTIST's OutputBuffer::Construct @0x8238299C/A0 and UpdateFrameRateType
    // @0x823BD13C/140 both clear the valid byte first, then write SINGLE (enum 0).
    inline void FrameRateTypeRequestInterface::Clear()
    {
        mbIsFrameRateTypeChangeRequested = false;
        meRequestedFrameRateType = E_FRAMERATEMANAGER_SINGLE;
    }

    inline bool FrameRateTypeRequestInterface::IsFrameRateTypeChangeRequested() const
    {
        return mbIsFrameRateTypeChangeRequested;
    }

    // UpdateFrameRateType 0x823BD0FC..0x823BD124: the flag byte is tested (`lbz r11, 4(r30)`) and the assert fires
    // when it is clear, before the enum word is loaded (`lwz r11, 0(r30)`).
    inline EFrameRateManagerType FrameRateTypeRequestInterface::GetRequestedFrameRateTypeChange() const
    {
        CGS_ASSERT_AT(mbIsFrameRateTypeChangeRequested, "mbIsFrameRateTypeChangeRequested",
                      CGS_ARTIST_CGSFRAMERATETYPEREQUESTINTERFACE_FILE, 113);
        return meRequestedFrameRateType;
    }

    // ARTIST's ModeManager::StartGameMode stores the requested enum at +0 and the
    // valid flag at +4. ExitCurrentMode emits the same writes in reverse order; both
    // sites publish the same request to the output buffer before it is consumed.
    inline void FrameRateTypeRequestInterface::RequestFrameRateTypeChange(EFrameRateManagerType leType)
    {
        mbIsFrameRateTypeChangeRequested = true;   // PS3 line h:130, ARTIST 0x82350124
        meRequestedFrameRateType = leType;         // PS3 line h:131, ARTIST 0x82350128
    }

    #undef CGS_ARTIST_CGSFRAMERATETYPEREQUESTINTERFACE_FILE
}
