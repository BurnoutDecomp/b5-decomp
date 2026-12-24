// ===========================================================================
// EATech Apt -- AptMovie::labelToFrame.   DECOMPILED from the PS3 EXTERNAL ELF
// (@0x7F936C). Look the label up in the timeline's label hash and return its
// stored frame index (an AptInteger), or -1 when absent.
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptMovie.h"
#include "SDKs/EATech/include/Apt/AptNativeHash.h"
#include "SDKs/EATech/include/Apt/AptString/EAString.h"

#include "types.hpp"

#include "SDKs/EATech/Apt/DogmaAllocator.h"                  // DOGMA_PoolManager
#include "SDKs/EATech/include/Apt/AptPseudoCIH.h"            // AptPseudoCIH_t, gpAptPseudoDataPool
#include "SDKs/EATech/include/Apt/AptPseudoDisplayList.h"    // AptPseudoDisplayList
#include "SDKs/EATech/include/Apt/AptActionQueue.h"          // AptActionQueueC
#include "SDKs/EATech/include/Apt/AptTarget.h"               // gpAptTarget (the director chain)
#include "SDKs/EATech/include/Apt/AptAnimationTarget.h"      // AptAnimationTarget::mpActionQueue

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"    // AptActionInterpreter
#include "SDKs/EATech/include/Apt/AptScriptFunctionBase.h"   // PushStaticData/PopStaticData (the AS register window)
#include "SDKs/EATech/include/Apt/AptValue/AptInteger.h"     // AptInteger::Create
#include "SDKs/EATech/include/Apt/AptDefine.h"               // gpNonGCPoolManager
#include "SDKs/EATech/include/Apt/AptString/EAString.h"

// ---- native place-command playback ----
#include "SDKs/EATech/include/Apt/AptDisplayList.h"           // AptDisplayList::placeObjectNCXForm (the homed place spine)
#include "SDKs/EATech/include/Apt/AptCIH.h"                   // AptCIH (the parent node + char-inst chain)
#include "SDKs/EATech/include/Apt/AptDisplayListState.h"      // findInst (MOVE tween keyframes + tag-4 removes)
#include "SDKs/EATech/include/Apt/AptCharacterSpriteInstBase.h"
#include "SDKs/EATech/include/Apt/AptPseudoData.h"
#include "SDKs/EATech/include/Apt/AptCharacterInst.h"         // AptCharacterInst::GetRenderItem
#include "SDKs/EATech/include/Apt/AptRenderItem.h"            // AptRenderItem::mpCharacter
#include "SDKs/EATech/include/Apt/AptCharacter.h"             // AptCharacter (the movie character + mpAnimationFile)
#include "SDKs/EATech/include/Apt/AptCharacterAnimationInst.h"
#include "SDKs/EATech/include/Apt/AptCharacterAnimation.h"    // AptCharacterAnimation (charTable / import table)
#include "SDKs/EATech/include/Apt/AptFile.h"                  // AptFile / AptFilePtr (the placed char's file bind)
#include "SDKs/EATech/include/Apt/AptStd/AptCXForm.h"         // AptUint32CXForm (the place record packed colour)
#include "SDKs/EATech/include/Apt/Apt.h"                      // gAptFuncs (tag-5 BackgroundColour -> pfnSetBackgroundColour @+0x10)


// ===========================================================================
// The timeline driver / relocate methods.   DECOMPILED FAITHFULLY from the X360
// ARTIST.XEX (the authoritative spine for this TU; there is no reference/DWARF for it).
//
//   AptMovie::DoTemporaryFrameControls @ 0x82AEEB98
//   AptMovie::doFrameControls          @ 0x82B0B7A0
//   AptMovie::queueFrameActions        @ 0x82AE0228
//   AptMovie::resolve                  @ 0x82AF80B0
//   AptMovie::unresolve                @ 0x82AF4830
//
// The native frame and command records are accessed through their typed fields.
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

// ---------------------------------------------------------------------------
// Sibling-owned globals / callees (all HOMED -- AptGlobals.cpp for the globals,
// noted per symbol for the callees): declared extern so this TU links; the
// single underlying object is shared.
// ---------------------------------------------------------------------------

// off_8324D808 -- the shared Apt DOGMA pool the 20-byte pseudo nodes come from
// (AptPseudoCIH.h declares it as gpAptPseudoDataPool; reused by name).

// off_8324E574 -- the current AS animation target: gpAptTarget (typed AptTarget*,
// declared by AptTarget.h; its director @+0x18 owns the AptActionQueueC* @+0x0C --
// both real members now, read through the types).

// dword_8324E514 -- the current frame's queued-action sequence id passed as
// AddActionBack's 4th arg.
extern int   gnAptActionFrameId;                // dword_8324E514 (AptGlobals.cpp)

// &dword_8324E760 -- the process-wide AS action interpreter instance.
extern AptActionInterpreter gAptActionInterpreter;   // off_8324E760  (AptGlobals.cpp)

// byte_8324D807 -- the BACKGROUND-COLOUR once-latch: a tag-5 (BackgroundColour)
// frame command fires the host callback at most once per loaded animation
// ("bg color can only be set once" -- the SDK's gbBackgroundColorSet semantics);
// AptLoadAnimation @0x82B07AC8 resets it (stb 0 @0x82B07AF4) so the NEXT loaded
// movie's first tag-5 wins. (The old "back-to-script one-shot" reading of this
// latch was wrong -- RETIRED 2026-07-12. The callee at dword_8324E828 is not a
// standalone hook: 0x8324E828 == &gAptFuncs (dword_8324E818) + 0x10 ==
// gAptFuncs.pfnSetBackgroundColour, the render-family host callback the movie's
// doFrameControls tag-5 arm dispatches the authored colour word through.)
extern unsigned char gbAptBackgroundColourSet;    // byte_8324D807

// The AS register-window globals (off_8324E3D0 / dword_8324E3D4) are
// AptScriptFunctionBase::spRegBlockCurrentFrameBase / snRegBlockCurrentFrameCount;
// save/restore around runStream is the public PushStaticData()/PopStaticData() pair
// (the duplicate gpAptRegisterBase/gnAptRegisterCount externs -- the latter also
// colliding with AptRegister.cpp's config global of the same name -- are retired).

// FLAG (deferred VM / display-list callees -- owned by other TUs, declared with the
// raw-but-faithful call-site signatures so the timeline driver links):
struct AptCIH;
extern AptCIH* _AptGetAnimationAtLevel(int nLevel);                       // _AptGetAnimationAtLevel @0x82B00788 (canonical AptCIH*; void* blob walk binds)
// (The invented 6-arg AptPseudoDisplayListFindInst extern was RETIRED 2026-07-10:
// the console DoTemporaryFrameControls place arm calls the real 3-arg member
// AptPseudoDisplayList::FindInst(key, &existing, &pred) -- asm-verified r4=depth
// key, r5=&pred, r6=&existing. The stub it bound to nulled every lookup, so a
// jumpToFrame replay re-created every already-live pseudo node.)
// AptPseudoDisplayList_Insert retired: the real member AptPseudoDisplayList::Insert is called directly.

// The tag-3 arm's place call is AptDisplayList::placeObject(PlaceObject2 record, parent)
// (0x82B0AE08, AptDisplayList.cpp).
// ---------------------------------------------------------------------------
// runFrameActions @PS3 0x820FA4 -- run frame nFrame's tag-1 ACTION commands
// IMMEDIATELY on the VM singleton (the CallFrame opcode's synchronous sibling of
// queueFrameActions): for each action command, push a fresh register-block window
// (the console's PrepareForExecution is a pure thunk to PushStaticData), runStream
// the command's action stream with pCIH's root-animation character-inst as the run
// scope (GetRootAnimation()[8] on the console), then pop the window back
// (CleanupAfterExecution). The console re-reads the frame record each iteration
// (the stream may mutate the timeline); reproduced. Returns nothing, as in the reference.
// ---------------------------------------------------------------------------
void AptMovie::runFrameActions(AptCIH* pCIH, int nFrame) const
{
    for (int32_t i = 0; i < mpFrames[nFrame].mnCommandCount; ++i)
    {
        AptTimelineAction* command = static_cast<AptTimelineAction*>(mpFrames[nFrame].mpCommands[i]);
        if (command->mnTag != 1) continue;
        AptActionSetup oActionSetup;   // the reference's APT_DEFINE_ACTION_SETUP (empty in this build)
        void* saved = AptScriptFunctionBase::PushStaticData();
        AptCharacterInst* inst = pCIH ? pCIH->GetRootAnimation()->GetAnimationInst() : 0;
        gAptActionInterpreter.runStream(command->mActions.aActionStream, pCIH, -1, inst);
        gAptActionInterpreter.CleanupAfterExecution(saved, &oActionSetup);
    }
}

// ARTIST 0x82AE0228: enqueue addresses of each tag-1 stream slot.
void AptMovie::queueFrameActions(AptCIH* pCIH, int nFrame) const
{
    for (int32_t i = 0; i < mpFrames[nFrame].mnCommandCount; ++i)
    {
        AptTimelineAction* command = static_cast<AptTimelineAction*>(mpFrames[nFrame].mpCommands[i]);
        if (command->mnTag == 1)
            GetTargetSim()->GetAnimationTarget()->AddActionBack(&command->mActions, pCIH, gnAptActionFrameId);   // the reference's director call (AptMovie.cpp:599)
    }
}

// ARTIST 0x82B0B7A0: run pending init actions first, then place/remove.
void AptMovie::doFrameControls(AptDisplayList* pDisplayList, AptCIH* pParent, int nFrame)
{
    for (int32_t i = 0; i < mpFrames[nFrame].mnCommandCount; ++i)
    {
        AptTimelineInitAction* command = static_cast<AptTimelineInitAction*>(mpFrames[nFrame].mpCommands[i]);
        if (command->mnTag == 8 && command->mnIndicator >= 0)
        {
            AptActionSetup oActionSetup;   // the reference's APT_DEFINE_ACTION_SETUP (empty in this build)
            void* saved = AptScriptFunctionBase::PushStaticData();
            AptCharacterInst* inst = pParent ? pParent->GetRootAnimation()->GetAnimationInst() : 0;
            gAptActionInterpreter.runStream(command->mpStream, pParent, -1, inst);
            command->mnIndicator = -command->mnIndicator;
            gAptActionInterpreter.CleanupAfterExecution(saved, &oActionSetup);
        }
    }
    for (int32_t i = 0; i < mpFrames[nFrame].mnCommandCount; ++i)
    {
        AptTimelineCommand* command = static_cast<AptTimelineCommand*>(mpFrames[nFrame].mpCommands[i]);
        switch (command->mnTag)
        {
        case 5:
            if (!gbAptBackgroundColourSet)
            {
                gAptFuncs.pfnSetBackgroundColour(reinterpret_cast<AptTimelineWord*>(command)->mnValue);
                gbAptBackgroundColourSet = 1;
            }
            break;
        case 4:
            // The RemoveObject2 record is {tag 4, depth} (AptTimelineWord): ARTIST loads the depth,
            // `lwz r4,4(r30)` at 0x82B0B948, and calls removeObject(int) at 0x82AFD150.
            pDisplayList->removeObject(reinterpret_cast<AptTimelineWord*>(command)->mnValue);
            break;
        case 3:
        {
            // The reference's PlaceObject2 arm (AptMovie.cpp:469..515), ARTIST's older form:
            // the character id is re-read from the control after ExecuteInitActions (0x82B0B978)
            // and the placed record is passed as &pControl->placeObject2 (0x82B0BA0C).
            AptPlaceObjectInfo_t* place = reinterpret_cast<AptPlaceObjectInfo_t*>(command);
            AptCharacterAnimation* pTmpAnim = AptGetMovieCharacterAnimation(
                pParent->GetCharacterInst()->GetRenderItem()->mpCharacter->mpFixupLink);
            pTmpAnim->ExecuteInitActions(pParent, place->GetBody()->mi32CharacterId);
            if (place->GetBody()->mi32CharacterId != -1)
            {
                AptCharacter* pCharacter = pTmpAnim->mpCharacterTable[place->GetBody()->mi32CharacterId];
                if (!pCharacter->mpAnimationFile)
                {
                    const int32_t nImpID = pTmpAnim->IsImport(place->GetBody()->mi32CharacterId);
                    if (nImpID != -1)
                    {
                        // Both slots are AptSharedPtr<AptFile> in the reference (m_pAnimFile, AptMovie.cpp:496 /
                        // :501) and ARTIST assigns them through AptSharedPtr<AptFile>::operator= (bl 0x82AFD548
                        // at 0x82B0BA04, this = &pCharacter->+0xC). AptCharacter::mpAnimationFile is still
                        // declared as a raw AptFile* here (AptCharacter.h:50), so the slot is viewed as the
                        // AptFilePtr it is (the view AptDisplayList.cpp:447 uses too).
                        *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pTmpAnim->mpImportTable[nImpID].mpFile);
                    }
                    else
                    {
                        // The same AptSharedPtr<AptFile> assignment (0x82B0BA04), from the placing character's
                        // own slot (the reference's pInst->GetCharacterInst()->GetCharacterConst()->m_pAnimFile,
                        // AptMovie.cpp:501), read through the chain again after the call (0x82B0B9F4..0x82B0BA00).
                        *reinterpret_cast<AptFilePtr*>(&pCharacter->mpAnimationFile) = *reinterpret_cast<AptFilePtr*>(&pParent->GetCharacterInst()->GetRenderItem()->mpCharacter->mpAnimationFile);
                    }
                }
            }
            pDisplayList->placeObject(place->GetBody(), pParent);
            break;
        }
        }
    }
}

// ARTIST 0x82AEEB98: merge move commands into the temporary display list.
void AptMovie::DoTemporaryFrameControls(AptPseudoDisplayList* list, int frameNumber) const
{
    if (frameNumber < 0)
        return;

    AptCIH* owner = list->mpOwner;
    for (int32_t i = 0; i < mpFrames[frameNumber].mnCommandCount; ++i)
    {
        AptTimelineCommand* command = static_cast<AptTimelineCommand*>(mpFrames[frameNumber].mpCommands[i]);
        switch (command->mnTag)
        {
        case 3:
        {
            AptCharacterInfo_t* place = reinterpret_cast<AptCharacterInfo_t*>(command);
            AptCharacter* character = 0;
            AptPlaceObjectBody_t* body = place->GetBody();
            AptPseudoCIH_t* previous;
            AptPseudoCIH_t* existing;
            list->FindInst(place->GetBody()->mi32Depth, &previous, &existing);
            if (place->GetBody()->mi32CharacterId != -1)
                character = AptGetMovieCharacterAnimation(owner->mpCharacterInst->mpRenderItem->mpCharacter->mpFixupLink)->mpCharacterTable[place->GetBody()->mi32CharacterId];

            if (existing && place->GetBody()->mi32CharacterId == -1)
            {
                // A move without a character changes the fields its flags name and keeps the others.
                existing->mpPseudoData->mpMatrix = (body->muxFlags & 4) ? body->maMatrix : existing->mpPseudoData->mpMatrix;
                existing->mpPseudoData->mpColorTransform = (body->muxFlags & 8) ? &body->maColorTransform : existing->mpPseudoData->mpColorTransform;
                existing->mpPseudoData->mpClipActions = (body->muxFlags & 0x80) ? body->mpClipActions : existing->mpPseudoData->mpClipActions;
                existing->mpPseudoData->mfRatio = (body->muxFlags & 0x10) ? body->mfRatio : existing->mpPseudoData->mfRatio;
                existing->mpPseudoData->muxFlags |= body->muxFlags;
            }
            else
            {
                list->Insert(new AptPseudoCIH_t(place, frameNumber, place->GetBody()->mi32Depth, character));
            }
            break;
        }
        case 4:
            list->Insert(new AptPseudoCIH_t(reinterpret_cast<AptCharacterInfo_t*>(command), frameNumber, reinterpret_cast<AptTimelineWord*>(command)->mnValue, 0));
            break;
        }
    }
}

// ===========================================================================
// resolve @ 0x82AF80B0 -- relocate the (just-loaded) timeline against the load base
// nBase: allocate the label hash, add the base to every file-relative pointer slot
// in the timeline (frame table, command list, per-command pointers), and re-parse
// each action stream (AptActionInterpreter::_parseStream) + register each label.
//
// `this`/a1 is the AptMovie*; nBase the relocation base (a2); a3/a4 the parse
// context. Returns the last value cl held in r3 (the last sub-call result), faithful
// to the asm.
// ===========================================================================
namespace
{
    // Native command records: ARTIST 0x82AF80B0 and 0x82AF4830.
    // A file offset becomes an address, and back; a null field stays null (0x82AF810C..0x82AF812C, 0x82AF4ABC..0x82AF4AD4).
    template<class T> T* AptTimelineRelocate(T* p, int nBase)
    {
        return p ? reinterpret_cast<T*>(reinterpret_cast<int>(p) + nBase) : 0;
    }
    template<class T> T* AptTimelineUnrelocate(T* p, int nBase)
    {
        return p ? reinterpret_cast<T*>(reinterpret_cast<int>(p) - nBase) : 0;
    }
}

void AptMovie::resolve(int nBase, AptConstFile* pConstFile, int32_t* pValueCount)
{
    mpLabelHash = new AptNativeHash(2);
    mpFrames = AptTimelineRelocate(mpFrames, nBase);

    for (int32_t f = 0; f < mnFrameCount; ++f)
    {
        mpFrames[f].mpCommands = AptTimelineRelocate(mpFrames[f].mpCommands, nBase);
        for (int32_t i = 0; i < mpFrames[f].mnCommandCount; ++i)
        {
            mpFrames[f].mpCommands[i] = AptTimelineRelocate(mpFrames[f].mpCommands[i], nBase);
            switch (static_cast<AptTimelineCommand*>(mpFrames[f].mpCommands[i])->mnTag)
            {
            case 1:
                static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream = AptTimelineRelocate(static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream, nBase);
                AptActionInterpreter::_parseStream(static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream, nBase, pConstFile, pValueCount);
                break;
            case 2:
            {
                static_cast<AptTimelineLabel*>(mpFrames[f].mpCommands[i])->mpLabel = AptTimelineRelocate(static_cast<AptTimelineLabel*>(mpFrames[f].mpCommands[i])->mpLabel, nBase);
                EAStringC name(static_cast<AptTimelineLabel*>(mpFrames[f].mpCommands[i])->mpLabel);
                mpLabelHash->Set(name, AptInteger::Create(f));
                break;
            }
            case 3:
            {
                static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpName = AptTimelineRelocate(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpName, nBase);
                static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions = AptTimelineRelocate(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions, nBase);
                AptClipEventHandlerList* pList = static_cast<AptClipEventHandlerList*>(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions);
                if (pList)
                {
                    pList->mpHandlers = AptTimelineRelocate(pList->mpHandlers, nBase);
                    for (int32_t k = 0; k < pList->mnCount; ++k)
                    {
                        pList->mpHandlers[k].mActions.aActionStream = AptTimelineRelocate(pList->mpHandlers[k].mActions.aActionStream, nBase);
                        AptActionInterpreter::_parseStream(pList->mpHandlers[k].mActions.aActionStream, nBase, pConstFile, pValueCount);
                    }
                }
                break;
            }
            case 8:
                static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream = AptTimelineRelocate(static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream, nBase);
                AptActionInterpreter::_parseStream(static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream, nBase, pConstFile, pValueCount);
                break;
            }
        }
    }
}

// ARTIST uses the size-mode hash deleting thunk at this release site.
void AptMovie::unresolve(int nBase, int32_t* pValueCount)
{
    for (int32_t f = 0; f < mnFrameCount; ++f)
    {
        for (int32_t i = 0; i < mpFrames[f].mnCommandCount; ++i)
        {
            switch (static_cast<AptTimelineCommand*>(mpFrames[f].mpCommands[i])->mnTag)
            {
            case 1:
                AptActionInterpreter::_parseStream(static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream, nBase, 0, pValueCount);
                static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream = AptTimelineUnrelocate(static_cast<AptTimelineAction*>(mpFrames[f].mpCommands[i])->mActions.aActionStream, nBase);
                break;
            case 2:
                static_cast<AptTimelineLabel*>(mpFrames[f].mpCommands[i])->mpLabel = AptTimelineUnrelocate(static_cast<AptTimelineLabel*>(mpFrames[f].mpCommands[i])->mpLabel, nBase);
                break;
            case 3:
            {
                AptClipEventHandlerList* pList = static_cast<AptClipEventHandlerList*>(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions);
                if (pList)
                {
                    for (int32_t k = 0; k < pList->mnCount; ++k)
                    {
                        AptActionInterpreter::_parseStream(pList->mpHandlers[k].mActions.aActionStream, nBase, 0, pValueCount);
                        pList->mpHandlers[k].mActions.aActionStream = AptTimelineUnrelocate(pList->mpHandlers[k].mActions.aActionStream, nBase);
                    }
                    pList->mpHandlers = AptTimelineUnrelocate(pList->mpHandlers, nBase);
                }
                static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpName = AptTimelineUnrelocate(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpName, nBase);
                static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions = AptTimelineUnrelocate(static_cast<AptPlaceObjectInfo_t*>(mpFrames[f].mpCommands[i])->GetBody()->mpClipActions, nBase);
                break;
            }
            case 8:
                AptActionInterpreter::_parseStream(static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream, nBase, 0, pValueCount);
                static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream = AptTimelineUnrelocate(static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mpStream, nBase);
                if (static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mnIndicator < 0)
                    static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mnIndicator = -static_cast<AptTimelineInitAction*>(mpFrames[f].mpCommands[i])->mnIndicator;
                break;
            }
            mpFrames[f].mpCommands[i] = AptTimelineUnrelocate(mpFrames[f].mpCommands[i], nBase);
        }
        mpFrames[f].mpCommands = AptTimelineUnrelocate(mpFrames[f].mpCommands, nBase);
    }
    mpFrames = AptTimelineUnrelocate(mpFrames, nBase);

    if (mpLabelHash)
    {
        mpLabelHash->DestroyGCPointers();
        delete mpLabelHash;
        mpLabelHash = 0;
    }
}
