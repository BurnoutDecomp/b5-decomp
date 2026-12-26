#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// BrnDirector::DirectorOutputInterface - the director module's per-frame output
// interface (what the game/GUI read back from the camera director). DWARF home
// GameSource/Director/SharedIO/BrnDirectorOutputInterface.h. The rival record
// is pinned by IsIntroCameraStartingToLookAtRival @0x823A7AB8. The four trailing
// bools follow the DecFIGS member order; OutputBuffer::Construct @0x8225C960
// confirms the reset stores at +0x00/+0x0D/+0x0E/+0x0C and the 16-byte stride.
namespace BrnDirector
{
    class DirectorOutputInterface
    {
    public:
        // Header-inline on ARTIST, expanded at 0x8225C9B8..C8. The rival payload
        // and mbPauseRequestState are intentionally retained on buffer reuse.
        void Construct()
        {
            mbIntroCameraStartingToLookAtRival = false;
            mbFinishedPostRacePresentation = false;
            mbPauseRequest = false;
            mbStartRivalPresentation = false;
        }

        // DWARF header-inline (MainDirector::Update 0x82274070 reads the byte at +0x0D).
        bool GetFinishedPostRacePresentation() const { return mbFinishedPostRacePresentation; }

        bool GetStartRivalPresentation() const { return mbStartRivalPresentation; }   // DWARF; ARTIST 0x823DD810

        // ARTIST 0x823E9394/0x823E93B0 reads the pause-request bytes at +0x0E/+0x0F.
        bool GetPauseRequest() const { return mbPauseRequest; }
        bool GetPauseRequestState() const { return mbPauseRequestState; }

        // @0x823A7AB8 (DWARF h:101 / :102, header-inline: both asserts name this header) -- report whether the intro
        // camera has started its look-at-rival move, with the rivalry number and the seconds remaining.
        bool IsIntroCameraStartingToLookAtRival(u32* lpuRivalryNumberOut,
                                                f32* lpfSecsRemaining) const
        {
            CGS_ASSERT_AT(lpuRivalryNumberOut != 0, "lpuRivalryNumberOut != NULL",
                          "..\\..\\..\\GameSource\\Director/SharedIO/BrnDirectorOutputInterface.h", 101);   // ARTIST 0x823A7AE8
            CGS_ASSERT_AT(lpfSecsRemaining != 0, "lpfSecsRemaining != NULL",
                          "..\\..\\..\\GameSource\\Director/SharedIO/BrnDirectorOutputInterface.h", 102);   // ARTIST 0x823A7B0C

            *lpuRivalryNumberOut = muIntroCameraRivalryNumber;
            *lpfSecsRemaining    = mfIntroCameraSecsRemaining;
            return mbIntroCameraStartingToLookAtRival;
        }

        // DWARF h:56, header-inline (ARTIST 0x82273BE0..0x82273BF8).
        void SetIntroCameraStartingToLookAtRival(u32 luRivalryNumber, f32 lfSecsRemaining)
        {
            mbIntroCameraStartingToLookAtRival = true;
            muIntroCameraRivalryNumber = luRivalryNumber;
            mfIntroCameraSecsRemaining = lfSecsRemaining;
        }

        // DWARF h:78, header-inline (PS3 h:169 / :170; ARTIST 0x8226B1C4 / 0x8226B1C8, 0x8226B228 / 0x8226B22C).
        void SetPauseRequest(bool lbPause)
        {
            mbPauseRequest      = true;
            mbPauseRequestState = lbPause;
        }

    private:
        bool mbIntroCameraStartingToLookAtRival;   // +0x00
        u32  muIntroCameraRivalryNumber;           // +0x04
        f32  mfIntroCameraSecsRemaining;           // +0x08
        bool mbStartRivalPresentation;             // +0x0C
        bool mbFinishedPostRacePresentation;       // +0x0D
        bool mbPauseRequest;                       // +0x0E
        bool mbPauseRequestState;                  // +0x0F
    };

    CGS_STATIC_ASSERT((sizeof(DirectorOutputInterface) == 0x10),
                  "DirectorOutputInterface has a pointer-free 16-byte payload");
}
