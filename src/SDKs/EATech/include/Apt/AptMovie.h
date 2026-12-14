#pragma once

// ===========================================================================
// EATech Apt -- AptMovie: a movie clip's timeline.
//
// The timeline embedded in a sprite/animation character (char+16). It is an array
// of frames, each frame a list of display-list commands (place/remove/action/
// label), plus a label->frame-index map. The player walks it each tick to drive
// the clip's display list + run its frame actions.
//
// SHAPE + the clean method from the PS3 EXTERNAL ELF (8AptMovie): labelToFrame
// @0x7F936C. LAYOUT (from AptMovie::resolve @0x80BC30): [0] frame count, [1] frame
// table, [2] label hash (name -> AptInteger frame index).
//
// SCOPE: the timeline data model + label lookup (VM-free). The resolve (the
// timeline relocate/transcode), doFrameControls (drive the display list), and
// runFrameActions/queueFrameActions (run the frame's ActionScript) all need the
// AptActionInterpreter VM and are the follow-on.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptCharacter.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptValue/AptValue.h"
#include "types.hpp"
#include "SDKs/EATech/include/Apt/AptActionBlock.h"

struct AptConstFile;   // the serialised const chunk (the resolve64 parse ctx)

struct AptNativeHash;
class AptValue;
class  EAStringC;
class  AptPseudoDisplayList;
struct AptDisplayList;
struct AptCIH;

// One frame: its display-list commands (place/remove/action/label). The command
// records are part of the serialised .apt timeline (resolved by AptMovie::resolve);
// kept opaque here.
// ARTIST timeline command headers; all pointers are native 32-bit slots.
struct AptTimelineCommand { int32_t mnTag; };
struct AptTimelineAction { int32_t mnTag; AptActionBlock mActions; };
struct AptTimelineLabel { int32_t mnTag; const char* mpLabel; };
struct AptTimelineInitAction { int32_t mnTag; int32_t mnIndicator; unsigned char* mpStream; };
struct AptTimelineWord { int32_t mnTag; int32_t mnValue; };

struct AptMovieFrame
{
    int32_t mnCommandCount;   // [0]
    void**  mpCommands;       // [1] (command records; tag at +0: 1=action/2=label/3=place/...)
};

struct AptMovie
{
    int32_t        mnFrameCount;   // [0]
    AptMovieFrame* mpFrames;       // [1]
    AptNativeHash* mpLabelHash;    // [2] -- label name -> frame index (AptInteger)

    int labelToFrame(const EAStringC* pLabel) const
    {
        if (!pLabel)
            return -1;
        AptValue* pValue = mpLabelHash->Lookup(*pLabel);
        return pValue ? pValue->toInteger() : -1;
    }

    // ---- the timeline driver / relocate pass (X360 ARTIST.XEX) -------------
    // The methods that drive the clip's display list + run its frame actions, and
    // the (un)resolve relocation pass the loader runs over the serialised timeline.
    // The per-frame command records they walk are the in-place .apt blob (no
    // recovered struct yet) -- see the .cpp for the FLAGged opaque-record access
    // and the deferred VM/display-list callees they reach.

    // @0x82AEEB98 -- build the interpreter's pseudo display list for frame nFrame
    // (place/remove commands), for AptCIH::jumpToFrame's skip path.
    void DoTemporaryFrameControls(AptPseudoDisplayList* pPseudoList, int nFrame) const;   // the reference's declaration (AptMovie.h)

    // @0x82B0B7A0 -- run frame nFrame's commands against a live CIH: run its action
    // streams, then apply its place/remove/back-to-script commands. pDisplayList is the
    // owning clip's child display list (a2, the place/remove target); pParent is the
    // owning sprite CIH (a3). Native-8: the frame table + command records are read at the
    // relocated native-8 offsets (mpFrames now a live pointer via resolve64), and the
    // movie char-anim def-base is reached through pParent's named char-inst chain.
    void doFrameControls(AptDisplayList* pDisplayList, AptCIH* pParent, int nFrame);

    // @0x82AE0228 -- queue frame nFrame's action commands onto the director queue.
    void queueFrameActions(AptCIH* pCIH, int nFrame) const;

    // @PS3 0x820FA4 -- run frame nFrame's tag-1 action commands IMMEDIATELY on the
    // VM singleton (push a register-block window, runStream each action stream with
    // pCIH's root-animation character-inst as the run scope, pop the window). The
    // CallFrame opcode's synchronous sibling of queueFrameActions. Body in AptMovie.cpp.
    void runFrameActions(AptCIH* pCIH, int nFrame) const;   // void in the reference (AptMovie.cpp:574); ARTIST returns nothing

    // @0x82AF80B0 -- relocate the just-loaded timeline against the load base (and
    // build the label hash + parse each action stream). Returns the last sub-result.
    void resolve(int nBase, AptConstFile* pConstFile, int32_t* pValueCount);

    // @0x82AF4830 -- the inverse of resolve (un-relocate + tear down the label hash).
    void unresolve(int nBase, int32_t* pValueCount);
};

// Sprite records append the movie after the native character header.
struct AptCharacterSprite : public AptCharacter
{
    AptMovie mMovie;
};
CGS_STATIC_ASSERT((offsetof(AptCharacterSprite, mMovie) == 0x10), "ARTIST sprite movie");
